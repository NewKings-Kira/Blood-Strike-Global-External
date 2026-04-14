#pragma once
#include <windows.h>
#include <string>

class Memory {
public:
    bool Attach(const std::wstring& processName);
    void Detach();
    uintptr_t Base() const { return m_base; }
    HANDLE Handle() const { return m_handle; }

    template<typename T>
    T Read(uintptr_t addr) const {
        T buf{};
        ReadProcessMemory(m_handle, (LPCVOID)addr, &buf, sizeof(T), nullptr);
        return buf;
    }

    template<typename T>
    void Write(uintptr_t addr, T val) const {
        WriteProcessMemory(m_handle, (LPVOID)addr, &val, sizeof(T), nullptr);
    }

    std::string ReadString(uintptr_t addr, size_t maxLen = 64) const;

private:
    HANDLE m_handle = nullptr;
    uintptr_t m_base = 0;
};