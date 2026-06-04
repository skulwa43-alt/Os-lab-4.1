#define NOMINMAX
#include <windows.h>
#include <iostream>
#include <vector>
#include <string>

bool StartProcess(const std::wstring& commandLine)
{
    STARTUPINFOW si{};
    PROCESS_INFORMATION pi{};
    si.cb = sizeof(si);

    std::wstring mutableCommand = commandLine;
    BOOL ok = CreateProcessW(
        nullptr,
        mutableCommand.data(),
        nullptr,
        nullptr,
        FALSE,
        CREATE_NEW_CONSOLE,
        nullptr,
        nullptr,
        &si,
        &pi
    );

    if (!ok)
    {
        std::wcerr << L"Failed to start: " << commandLine
                   << L" Error=" << GetLastError() << L"\n";
        return false;
    }

    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return true;
}

int main()
{
    constexpr int WRITER_COUNT = 6;
    constexpr int READER_COUNT = 6;
    constexpr int ITERATIONS = 8;

    std::wcout << L"Launching Lab 4.1 experiment\n";
    std::wcout << L"Student number: 431520\n";
    std::wcout << L"Pages: 11\n";
    std::wcout << L"Writers: " << WRITER_COUNT << L"\n";
    std::wcout << L"Readers: " << READER_COUNT << L"\n";
    std::wcout << L"Total processes: " << WRITER_COUNT + READER_COUNT << L"\n";

    // Start one writer first to create and initialize shared memory.
    StartProcess(L"Writer.exe 8");
    Sleep(800);

    for (int i = 1; i < WRITER_COUNT; ++i)
    {
        StartProcess(L"Writer.exe 8");
        Sleep(100);
    }

    Sleep(1000);

    for (int i = 0; i < READER_COUNT; ++i)
    {
        StartProcess(L"Reader.exe 8");
        Sleep(100);
    }

    std::wcout << L"All processes started. Check logs folder after they finish.\n";
    std::wcout << L"Press Enter to close launcher...";
    std::wstring line;
    std::getline(std::wcin, line);
    return 0;
}
