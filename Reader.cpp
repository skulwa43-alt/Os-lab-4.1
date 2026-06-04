#include "Shared.h"
#include <cstring>

int main(int argc, char* argv[])
{
    const std::string role = "reader";
    const std::string logFile = MakeLogFileName(role);
    const int iterations = (argc >= 2) ? std::max(1, std::atoi(argv[1])) : DEFAULT_ITERATIONS;

    MemoryLayout layout = GetMemoryLayout();

    std::cout << "Reader PID=" << GetCurrentProcessId() << " started\n";
    std::cout << "Pages: " << PAGE_COUNT << "\n";
    std::cout << "Physical page size: " << layout.pageSize << " bytes\n";

    // Readers open existing shared memory. Start at least one Writer before Readers.
    HANDLE hMap = OpenFileMappingW(FILE_MAP_ALL_ACCESS, FALSE, MAPPING_NAME);
    if (!hMap)
    {
        std::cerr << "OpenFileMappingW failed. Start Writer first. Error=" << GetLastError() << "\n";
        LogEvent(logFile, role, "ERROR", -1, "OpenFileMappingW failed. Start Writer first.");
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

    if (metadata->magic != SHARED_MAGIC)
    {
        std::cerr << "Shared memory is not initialized yet. Start Writer first.\n";
        UnmapViewOfFile(base);
        CloseHandle(hMap);
        LogEvent(logFile, role, "ERROR", -1, "Shared memory is not initialized");
        return 1;
    }

    HANDLE hPageMutex = OpenMutexW(SYNCHRONIZE, FALSE, PAGE_MUTEX_NAME);
    if (!hPageMutex)
    {
        std::cerr << "OpenMutexW failed. Error=" << GetLastError() << "\n";
        UnmapViewOfFile(base);
        CloseHandle(hMap);
        LogEvent(logFile, role, "ERROR", -1, "OpenMutexW failed");
        return 1;
    }

    LockBufferPages(pages, layout.pageSize, role, logFile);

    for (int iteration = 1; iteration <= iterations; ++iteration)
    {
        int page = -1;
        LogEvent(logFile, role, "WAITING", -1, "Waiting for a readable page");

        while (page == -1)
        {
            WaitForSingleObject(hPageMutex, INFINITE);
            page = FindAndReservePage(metadata, PAGE_READY_TO_READ, PAGE_READING);
            ReleaseMutex(hPageMutex);

            if (page == -1)
            {
                std::this_thread::sleep_for(std::chrono::milliseconds(WAIT_TIMEOUT_MS));
            }
        }

        char* pageAddress = pages + static_cast<size_t>(page) * layout.pageSize;
        std::string messageFromPage(pageAddress);

        std::ostringstream logMessage;
        logMessage << "Read message: " << messageFromPage;

        std::cout << "Reader PID=" << GetCurrentProcessId()
                  << " read page " << page
                  << ": " << messageFromPage << "\n";

        LogEvent(logFile, role, "READING", page, logMessage.str());
        std::this_thread::sleep_for(std::chrono::milliseconds(RandomDelayMs()));

        WaitForSingleObject(hPageMutex, INFINITE);
        metadata->pageStates[page] = PAGE_FREE;
        metadata->readCount[page]++;
        std::memset(pageAddress, 0, layout.pageSize);
        ReleaseMutex(hPageMutex);

        LogEvent(logFile, role, "RELEASING", page, "Page is free again");
    }

    UnlockBufferPages(pages, layout.pageSize);
    UnmapViewOfFile(base);
    CloseHandle(hPageMutex);
    CloseHandle(hMap);

    std::cout << "Reader PID=" << GetCurrentProcessId() << " finished\n";
    return 0;
}
