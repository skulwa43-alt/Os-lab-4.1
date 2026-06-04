#include "Shared.h"
#include <cstring>
int main(int argc, char* argv[])
{
    const std::string role = "writer";
    const std::string logFile = MakeLogFileName(role);
    const int iterations = (argc >= 2) ? std::max(1, std::atoi(argv[1])) : DEFAULT_ITERATIONS;

    MemoryLayout layout = GetMemoryLayout();

    std::cout << "Writer PID=" << GetCurrentProcessId() << " started\n";
    std::cout << "Student number: " << STUDENT_NUMBER << "\n";
    std::cout << "Pages: " << PAGE_COUNT << "\n";
    std::cout << "Physical page size: " << layout.pageSize << " bytes\n";

    // Create or open shared mapped memory.
    HANDLE hMap = CreateFileMappingW(
        INVALID_HANDLE_VALUE,
        nullptr,
        PAGE_READWRITE,
        static_cast<DWORD>((layout.totalSize >> 32) & 0xFFFFFFFF),
        static_cast<DWORD>(layout.totalSize & 0xFFFFFFFF),
        MAPPING_NAME
    );

    if (!hMap)
    {
        std::cerr << "CreateFileMappingW failed. Error=" << GetLastError() << "\n";
        LogEvent(logFile, role, "ERROR", -1, "CreateFileMappingW failed");
        return 1;
    }

    LPVOID base = MapViewOfFile(hMap, FILE_MAP_ALL_ACCESS, 0, 0, layout.totalSize);
    if (!base)
    {
        std::cerr << "MapViewOfFile failed. Error=" << GetLastError() << "\n";
        CloseHandle(hMap);
        LogEvent(logFile, role, "ERROR", -1, "MapViewOfFile failed");
        return 1;
    }

    auto* metadata = static_cast<SharedMetadata*>(base);
    char* pages = static_cast<char*>(base) + layout.dataOffset;

    HANDLE hInitMutex = CreateMutexW(nullptr, FALSE, INIT_MUTEX_NAME);
    HANDLE hPageMutex = CreateMutexW(nullptr, FALSE, PAGE_MUTEX_NAME);

    if (!hInitMutex || !hPageMutex)
    {
        std::cerr << "CreateMutexW failed. Error=" << GetLastError() << "\n";
        UnmapViewOfFile(base);
        CloseHandle(hMap);
        return 1;
    }

    // Initialize shared metadata once.
    WaitForSingleObject(hInitMutex, INFINITE);
    if (metadata->magic != SHARED_MAGIC || metadata->pageSize != layout.pageSize)
    {
        metadata->magic = SHARED_MAGIC;
        metadata->pageSize = layout.pageSize;
        for (int i = 0; i < PAGE_COUNT; ++i)
        {
            metadata->pageStates[i] = PAGE_FREE;
            metadata->writeCount[i] = 0;
            metadata->readCount[i] = 0;
            std::memset(pages + static_cast<size_t>(i) * layout.pageSize, 0, layout.pageSize);
        }
        LogEvent(logFile, role, "INITIALIZED", -1, "Shared memory initialized");
    }
    ReleaseMutex(hInitMutex);

    LockBufferPages(pages, layout.pageSize, role, logFile);

    for (int iteration = 1; iteration <= iterations; ++iteration)
    {
        int page = -1;
        LogEvent(logFile, role, "WAITING", -1, "Waiting for a free page");

        while (page == -1)
        {
            WaitForSingleObject(hPageMutex, INFINITE);
            page = FindAndReservePage(metadata, PAGE_FREE, PAGE_WRITING);
            ReleaseMutex(hPageMutex);

            if (page == -1)
            {
                std::this_thread::sleep_for(std::chrono::milliseconds(WAIT_TIMEOUT_MS));
            }
        }

        std::ostringstream message;
        message << "Writer PID=" << GetCurrentProcessId()
                << " iteration=" << iteration
                << " wrote to page=" << page;

        char* pageAddress = pages + static_cast<size_t>(page) * layout.pageSize;
        std::snprintf(pageAddress, layout.pageSize, "%s", message.str().c_str());

        LogEvent(logFile, role, "WRITING", page, message.str());
        std::this_thread::sleep_for(std::chrono::milliseconds(RandomDelayMs()));

        WaitForSingleObject(hPageMutex, INFINITE);
        metadata->pageStates[page] = PAGE_READY_TO_READ;
        metadata->writeCount[page]++;
        ReleaseMutex(hPageMutex);

        LogEvent(logFile, role, "RELEASING", page, "Page is ready to read");
    }

    UnlockBufferPages(pages, layout.pageSize);
    UnmapViewOfFile(base);
    CloseHandle(hPageMutex);
    CloseHandle(hInitMutex);
    CloseHandle(hMap);

    std::cout << "Writer PID=" << GetCurrentProcessId() << " finished\n";
    return 0;
}
