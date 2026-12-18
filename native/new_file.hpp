// Publish a complete new file without replacing an existing name.
#pragma once
#include <windows.h>
#include <atomic>
#include <string>

namespace nickel {
inline bool SaveNewFile(const std::wstring& target, const void* data, size_t size) {
    if (size > MAXDWORD) return false;
    static std::atomic<unsigned> serial{0};
    const auto temp = target + L"." + std::to_wstring(GetCurrentProcessId()) + L"." + std::to_wstring(++serial) + L".pending";
    HANDLE file = CreateFileW(temp.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) return false;
    DWORD written = 0;
    const bool complete = WriteFile(file, data, static_cast<DWORD>(size), &written, nullptr)
                       && written == size && FlushFileBuffers(file);
    const bool closed = CloseHandle(file) != 0;
    if (complete && closed && MoveFileExW(temp.c_str(), target.c_str(), MOVEFILE_WRITE_THROUGH)) return true;
    DeleteFileW(temp.c_str());
    return false;
}
}
