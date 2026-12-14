// Original read-only Windows process probe. No injection, writes, or game hooks.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <tlhelp32.h>
#include <cstdint>
#include <cwchar>
#include <iostream>
#include <string>
#include <array>
#include <cmath>
#include <vector>

struct Handle {
    HANDLE value = nullptr;
    explicit Handle(HANDLE h) : value(h) {}
    ~Handle() { if (value && value != INVALID_HANDLE_VALUE) CloseHandle(value); }
    bool valid() const { return value && value != INVALID_HANDLE_VALUE; }
    Handle(const Handle&) = delete;
    Handle& operator=(const Handle&) = delete;
};

template<class T> bool readExact(HANDLE process, uintptr_t address, T& result) {
    SIZE_T count = 0;
    return ReadProcessMemory(process, reinterpret_cast<LPCVOID>(address), &result, sizeof(result), &count)
        && count == sizeof(result);
}

int fail(const wchar_t* message) {
    std::wcerr << message << L" (Win32 error " << GetLastError() << L")\n";
    return 1;
}

int selfTest() {
    const std::array<float,3> original = {12.5f, -2.0f, 7.25f};
    Handle process(OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION | PROCESS_VM_READ, FALSE, GetCurrentProcessId()));
    std::array<float,3> result{};
    if (!process.valid() || !readExact(process.value, reinterpret_cast<uintptr_t>(&original), result) || result != original)
        return fail(L"read-only self-test failed");
    std::wcout << L"self-test: OK (" << sizeof(void*) * 8 << L"-bit)\n";
    return 0;
}

// A controlled child process provides an original synthetic coordinate vector.
// This tests actual cross-process reads without reading any game memory.
int fixtureChild() {
    const std::array<float,3> position = {19.5f, -3.0f, 42.25f};
    const uint64_t address = reinterpret_cast<uintptr_t>(&position);
    DWORD written = 0;
    if (!WriteFile(GetStdHandle(STD_OUTPUT_HANDLE), &address, sizeof(address), &written, nullptr)
        || written != sizeof(address)) return 1;
    // Keep the stack object live until the parent completes its read.
    Sleep(3000);
    return position[0] == 19.5f ? 0 : 1;
}

int crossProcessTest() {
    SECURITY_ATTRIBUTES sa{sizeof(sa), nullptr, TRUE};
    HANDLE readerRaw = nullptr, writerRaw = nullptr;
    if (!CreatePipe(&readerRaw, &writerRaw, &sa, 0)) return fail(L"CreatePipe");
    Handle reader(readerRaw), writer(writerRaw);
    if (!SetHandleInformation(reader.value, HANDLE_FLAG_INHERIT, 0)) return fail(L"SetHandleInformation");
    wchar_t executable[32768]{};
    if (!GetModuleFileNameW(nullptr, executable, static_cast<DWORD>(std::size(executable)))) return fail(L"GetModuleFileName");
    std::wstring command = L"\"" + std::wstring(executable) + L"\" --fixture-child";
    std::vector<wchar_t> mutableCommand(command.begin(), command.end()); mutableCommand.push_back(0);
    STARTUPINFOW startup{}; startup.cb = sizeof(startup); startup.dwFlags = STARTF_USESTDHANDLES;
    startup.hStdInput = GetStdHandle(STD_INPUT_HANDLE); startup.hStdOutput = writer.value; startup.hStdError = writer.value;
    PROCESS_INFORMATION pi{};
    if (!CreateProcessW(executable, mutableCommand.data(), nullptr, nullptr, TRUE, CREATE_NO_WINDOW, nullptr, nullptr, &startup, &pi)) return fail(L"CreateProcess fixture");
    Handle child(pi.hProcess), thread(pi.hThread);
    CloseHandle(writer.value); writer.value = nullptr;
    uint64_t address = 0; DWORD count = 0;
    if (!ReadFile(reader.value, &address, sizeof(address), &count, nullptr) || count != sizeof(address)) return fail(L"Read fixture address");
    Handle readOnly(OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION | PROCESS_VM_READ, FALSE, pi.dwProcessId));
    std::array<float,3> result{};
    const std::array<float,3> expected = {19.5f, -3.0f, 42.25f};
    if (!readOnly.valid() || !readExact(readOnly.value, static_cast<uintptr_t>(address), result) || result != expected) return fail(L"Cross-process position read");
    if (WaitForSingleObject(child.value, 5000) != WAIT_OBJECT_0) return fail(L"Fixture exit timeout");
    std::wcout << L"cross-process position test: OK (" << sizeof(void*) * 8 << L"-bit)\n";
    return 0;
}

int inspect(DWORD pid) {
    Handle process(OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION | PROCESS_VM_READ, FALSE, pid));
    if (!process.valid()) return fail(L"OpenProcess read-only");
    wchar_t path[32768] = {};
    DWORD length = static_cast<DWORD>(std::size(path));
    if (!QueryFullProcessImageNameW(process.value, 0, path, &length)) return fail(L"QueryFullProcessImageName");
    const wchar_t* slash = std::wcsrchr(path, L'\\');
    const wchar_t* name = slash ? slash + 1 : path;
    if (_wcsicmp(name, L"StarWarsG.exe") != 0 && _wcsicmp(name, L"BattlefrontII.exe") != 0) {
        std::wcerr << L"Refusing unknown process image\n"; return 2;
    }
    USHORT processMachine = 0, nativeMachine = 0;
    if (!IsWow64Process2(process.value, &processMachine, &nativeMachine)) return fail(L"IsWow64Process2");
    const USHORT machine = processMachine ? processMachine : nativeMachine;
    if ((machine == IMAGE_FILE_MACHINE_AMD64 && sizeof(void*) != 8) ||
        (machine != IMAGE_FILE_MACHINE_AMD64 && machine != IMAGE_FILE_MACHINE_I386)) {
        std::wcerr << L"Unsupported target architecture; use the x64 probe for x64 targets.\n"; return 2;
    }
    Handle modules(CreateToolhelp32Snapshot(TH32CS_SNAPMODULE | TH32CS_SNAPMODULE32, pid));
    if (!modules.valid()) return fail(L"Module snapshot");
    MODULEENTRY32W entry{}; entry.dwSize = sizeof(entry);
    if (!Module32FirstW(modules.value, &entry)) return fail(L"Module32First");
    if (_wcsicmp(entry.szModule, name) != 0 || _wcsicmp(entry.szExePath, path) != 0) {
        std::wcerr << L"Unexpected main module\n"; return 2;
    }
    const uintptr_t base = reinterpret_cast<uintptr_t>(entry.modBaseAddr);
    IMAGE_DOS_HEADER dos{};
    DWORD signature = 0;
    IMAGE_FILE_HEADER header{};
    if (!readExact(process.value, base, dos) || dos.e_magic != IMAGE_DOS_SIGNATURE ||
        dos.e_lfanew < 64 || dos.e_lfanew > 65536 ||
        static_cast<DWORD>(dos.e_lfanew) + sizeof(signature) + sizeof(header) > entry.modBaseSize ||
        !readExact(process.value, base + dos.e_lfanew, signature) || signature != IMAGE_NT_SIGNATURE ||
        !readExact(process.value, base + dos.e_lfanew + sizeof(signature), header) || header.Machine != machine)
        return fail(L"Read-only PE header validation failed");
    std::wcout << L"pid=" << pid << L"\nimage=" << path << L"\narchitecture="
        << (machine == IMAGE_FILE_MACHINE_I386 ? L"x86" : L"x64")
        << L"\nmodule_base=0x" << std::hex << base << std::dec
        << L"\nmodule_size=" << entry.modBaseSize
        << L"\nread_only_pe_header=verified\n";
    return 0;
}

int wmain(int argc, wchar_t** argv) {
    if (argc == 2 && std::wcscmp(argv[1], L"--self-test") == 0) return selfTest();
    if (argc == 2 && std::wcscmp(argv[1], L"--cross-process-test") == 0) return crossProcessTest();
    if (argc == 2 && std::wcscmp(argv[1], L"--fixture-child") == 0) return fixtureChild();
    if (argc == 3 && std::wcscmp(argv[1], L"--inspect") == 0) {
        wchar_t* end = nullptr;
        unsigned long pid = std::wcstoul(argv[2], &end, 10);
        if (!pid || !end || *end) return 2;
        return inspect(static_cast<DWORD>(pid));
    }
    std::wcerr << L"Usage: probe --self-test | --cross-process-test | --inspect PID\n"; return 2;
}

