#pragma once

#include <windows.h>
#include <iostream>
#include <string>
#include <vector>

class Process {
public:
    HANDLE process = nullptr;
    HANDLE thread = nullptr;

    HANDLE stdinWrite = nullptr;
    HANDLE stdoutRead = nullptr;

    std::string childOutBuffer;

    Process(const std::wstring& command) {
        SECURITY_ATTRIBUTES sa{};
        sa.nLength = sizeof(sa);
        sa.bInheritHandle = TRUE;

        HANDLE stdinRead = nullptr;
        HANDLE stdoutWrite = nullptr;

        // Create stdin pipe
        CreatePipe(&stdinRead, &stdinWrite, &sa, 0);

        // Parent must not inherit the write end of stdin
        SetHandleInformation(stdinWrite,
            HANDLE_FLAG_INHERIT, 0);

        // Create stdout pipe
        CreatePipe(&stdoutRead, &stdoutWrite, &sa, 0);

        // Parent must not inherit the read end of stdout
        SetHandleInformation(stdoutRead,
            HANDLE_FLAG_INHERIT, 0);

        STARTUPINFOW si{};
        si.cb = sizeof(si);
        si.dwFlags = STARTF_USESTDHANDLES;
        si.hStdInput = stdinRead;
        si.hStdOutput = stdoutWrite;
        si.hStdError = stdoutWrite;

        PROCESS_INFORMATION pi{};

        std::vector<wchar_t> cmd(
            command.begin(), command.end()
        );
        cmd.push_back(L'\0');

        BOOL success = CreateProcessW(
            nullptr,
            cmd.data(),
            nullptr,
            nullptr,
            TRUE,
            CREATE_NO_WINDOW,
            nullptr,
            nullptr,
            &si,
            &pi
        );

        CloseHandle(stdinRead);
        CloseHandle(stdoutWrite);

        if (!success) {
            CloseHandle(stdinWrite);
            CloseHandle(stdoutRead);
            throw std::runtime_error("CreateProcess failed");
        }

        process = pi.hProcess;
        thread = pi.hThread;
    }

    void write(const std::string& input) {
        DWORD written;
        WriteFile(
            stdinWrite,
            input.data(),
            (DWORD)input.size(),
            &written,
            nullptr
        );
    }

    //Reads the child's output stread until first encounter of str. 
    //Once it is found, returns the resultant string and adjusts internal buffer to remove it from there. 
    //The returned string will always end with str
    std::string readUntil(const std::string& str)
    {
        while (true)
        {
            size_t foundPos = this->childOutBuffer.find(str);
            if (foundPos == std::string::npos)
            {
                this->childOutBuffer += read();
            }
            else
            {
                std::string ret = this->childOutBuffer.substr(0, foundPos + str.length());
                this->childOutBuffer = this->childOutBuffer.substr(foundPos + str.length());
                return ret;
            }
        }
    }

    ~Process() {
        if (stdinWrite) CloseHandle(stdinWrite);
        if (stdoutRead) CloseHandle(stdoutRead);
        if (thread) CloseHandle(thread);
        if (process) CloseHandle(process);
    }

private:
    std::string read() {
        char buffer[4096];
        DWORD bytesRead;

        if (!ReadFile(
            stdoutRead,
            buffer,
            sizeof(buffer),
            &bytesRead,
            nullptr
        )) {
            return "";
        }

        return std::string(buffer, bytesRead);
    }
};
