#include "mem.h"
#include <tlhelp32.h>
#include <psapi.h>
#include <algorithm>

bool Memory::Attach(const std::wstring& procName) {
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) return false;
    PROCESSENTRY32W pe = { sizeof(pe) };
    bool found = false;
    if (Process32FirstW(snap, &pe)) {
        do {
            if (procName == pe.szExeFile) {
                m_handle = OpenProcess(PROCESS_ALL_ACCESS, FALSE, pe.th32ProcessID);
                if (m_handle) {
                    HMODULE mods[1024];
                    DWORD needed;
                    if (EnumProcessModules(m_handle, mods, sizeof(mods), &needed))
                        m_base = (uintptr_t)mods[0];
                    found = true;
                }
                break;
            }
        } while (Process32NextW(snap, &pe));
    }
    CloseHandle(snap);
    return found;
}

void Memory::Detach() {
    if (m_handle) CloseHandle(m_handle);
    m_handle = nullptr;
    m_base = 0;
}

std::string Memory::ReadString(uintptr_t addr, size_t maxLen) const {
    char buf[256] = { 0 };
    size_t len = (maxLen < 255) ? maxLen : 255;
    ReadProcessMemory(m_handle, (LPCVOID)addr, buf, len, nullptr);
    return std::string(buf);
}