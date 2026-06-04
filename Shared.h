#ifndef LAB4_SHARED_H
#define LAB4_SHARED_H

#define NOMINMAX
#include <windows.h>
#include <mmsystem.h>
#include <iostream>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
#include <algorithm>
#include <numeric>
#include <random>
#include <chrono>
#include <thread>
#include <cstdio>

// =============================================================
// Lab 4.1 — Readers/Writers problem
// Student number: 431520
// Page count = 3 + 1 + 5 + 2 + 0 = 11
// =============================================================

constexpr int STUDENT_NUMBER = 431520;
constexpr int PAGE_COUNT = 11;
constexpr int DEFAULT_ITERATIONS = 8;
constexpr DWORD WAIT_TIMEOUT_MS = 100;
constexpr DWORD MIN_OPERATION_TIME_MS = 500;
constexpr DWORD MAX_OPERATION_TIME_MS = 1500;

// Named Windows objects. Local namespace is enough for processes in one user session.
const wchar_t* const MAPPING_NAME    = L"Local\\Lab4_1_Mapping_431520";
const wchar_t* const PAGE_MUTEX_NAME = L"Local\\Lab4_1_PageMutex_431520";
const wchar_t* const INIT_MUTEX_NAME = L"Local\\Lab4_1_InitMutex_431520";

// Page lifecycle:
// Free -> Writing -> ReadyToRead -> Reading -> Free
enum PageState : LONG
{
    PAGE_FREE = 0,
    PAGE_WRITING = 1,
    PAGE_READY_TO_READ = 2,
    PAGE_READING = 3
};

struct SharedMetadata
{
    DWORD magic;
    DWORD pageSize;
    LONG pageStates[PAGE_COUNT];
    DWORD writeCount[PAGE_COUNT];
    DWORD readCount[PAGE_COUNT];
};

constexpr DWORD SHARED_MAGIC = 0x43152041;

inline DWORD GetPhysicalPageSize()
{
    SYSTEM_INFO info;
    GetSystemInfo(&info);
    return info.dwPageSize;
}

inline size_t AlignUp(size_t value, size_t alignment)
{
    return ((value + alignment - 1) / alignment) * alignment;
}

struct MemoryLayout
{
    DWORD pageSize;
    size_t metadataSize;
    size_t dataOffset;
    size_t totalSize;
};

inline MemoryLayout GetMemoryLayout()
{
    MemoryLayout layout{};
    layout.pageSize = GetPhysicalPageSize();
    layout.metadataSize = sizeof(SharedMetadata);
    layout.dataOffset = AlignUp(layout.metadataSize, layout.pageSize);
    layout.totalSize = layout.dataOffset + static_cast<size_t>(PAGE_COUNT) * layout.pageSize;
    return layout;
}

inline void CreateLogsDirectory()
{
    CreateDirectoryA("logs", nullptr);
}

inline std::string ToNarrow(const std::wstring& value)
{
    return std::string(value.begin(), value.end());
}

inline std::string MakeLogFileName(const std::string& role)
{
    CreateLogsDirectory();
    std::ostringstream out;
    out << "logs/" << role << "_" << GetCurrentProcessId() << ".csv";
    return out.str();
}

inline void EnsureCsvHeader(const std::string& filename)
{
    DWORD attributes = GetFileAttributesA(filename.c_str());
    if (attributes == INVALID_FILE_ATTRIBUTES)
    {
        std::ofstream file(filename, std::ios::out);
        file << "time_ms,process_type,pid,state,page,message\n";
    }
}

inline void LogEvent(const std::string& filename,
                     const std::string& role,
                     const std::string& state,
                     int page,
                     const std::string& message = "")
{
    EnsureCsvHeader(filename);

    std::ofstream file(filename, std::ios::app);
    if (!file)
    {
        std::cerr << "Cannot open log file: " << filename << "\n";
        return;
    }

    // Escape commas in message by replacing them with semicolons.
    std::string safeMessage = message;
    std::replace(safeMessage.begin(), safeMessage.end(), ',', ';');

    file << timeGetTime() << ','
         << role << ','
         << GetCurrentProcessId() << ','
         << state << ','
         << page << ','
         << safeMessage << '\n';
}

inline int RandomDelayMs()
{
    static thread_local std::mt19937 generator(
        static_cast<unsigned int>(
            std::chrono::high_resolution_clock::now().time_since_epoch().count()
        ) ^ GetCurrentProcessId()
    );

    std::uniform_int_distribution<int> distribution(
        static_cast<int>(MIN_OPERATION_TIME_MS),
        static_cast<int>(MAX_OPERATION_TIME_MS)
    );

    return distribution(generator);
}

inline std::vector<int> RandomPageOrder()
{
    std::vector<int> indices(PAGE_COUNT);
    std::iota(indices.begin(), indices.end(), 0);

    static thread_local std::mt19937 generator(
        static_cast<unsigned int>(
            std::chrono::high_resolution_clock::now().time_since_epoch().count()
        ) ^ (GetCurrentProcessId() << 1)
    );

    std::shuffle(indices.begin(), indices.end(), generator);
    return indices;
}

inline bool LockBufferPages(char* pages, DWORD pageSize, const std::string& role, const std::string& logFile)
{
    bool allLocked = true;

    for (int i = 0; i < PAGE_COUNT; ++i)
    {
        if (!VirtualLock(pages + static_cast<size_t>(i) * pageSize, pageSize))
        {
            allLocked = false;
            std::ostringstream msg;
            msg << "VirtualLock failed for page " << i << "; error=" << GetLastError();
            LogEvent(logFile, role, "VIRTUAL_LOCK_FAILED", i, msg.str());
        }
    }

    return allLocked;
}

inline void UnlockBufferPages(char* pages, DWORD pageSize)
{
    for (int i = 0; i < PAGE_COUNT; ++i)
    {
        VirtualUnlock(pages + static_cast<size_t>(i) * pageSize, pageSize);
    }
}

inline int FindAndReservePage(SharedMetadata* metadata, PageState requiredState, PageState reservedState)
{
    std::vector<int> indices = RandomPageOrder();

    for (int page : indices)
    {
        if (metadata->pageStates[page] == requiredState)
        {
            metadata->pageStates[page] = reservedState;
            return page;
        }
    }

    return -1;
}

#endif // LAB4_SHARED_H
