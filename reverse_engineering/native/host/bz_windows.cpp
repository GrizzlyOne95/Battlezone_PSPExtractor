// Windows only: a log file, and a line in it when the program crashes.
//
// Started by double click the program has only a console window that closes
// with it. What it prints goes to "Battlezone log.txt" beside the program
// instead (the run before is kept as "Battlezone log (previous).txt"), or to
// the file BZPSP_LOG names. Runs with arguments, like --adhoc-server, print
// to their console unless BZPSP_LOG is set.
#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <shellapi.h>

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <string>

namespace {

LONG WINAPI report_crash(EXCEPTION_POINTERS *info) {
    const auto &record = *info->ExceptionRecord;
    HMODULE module = nullptr;
    GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                       static_cast<LPCSTR>(record.ExceptionAddress), &module);
    char name[MAX_PATH] = "?";
    if (module != nullptr) GetModuleFileNameA(module, name, MAX_PATH);
    const char *base = name;
    for (const char *p = name; *p != '\0'; ++p)
        if (*p == '\\') base = p + 1;
    std::fprintf(stderr, "CRASH: exception %08lx at %s+0x%llx", record.ExceptionCode, base,
                 static_cast<unsigned long long>(reinterpret_cast<std::uintptr_t>(record.ExceptionAddress) -
                                                 reinterpret_cast<std::uintptr_t>(module)));
    if (record.ExceptionCode == EXCEPTION_ACCESS_VIOLATION && record.NumberParameters >= 2)
        std::fprintf(stderr, ", %s address 0x%llx", record.ExceptionInformation[0] == 1 ? "writing" : "reading",
                     static_cast<unsigned long long>(record.ExceptionInformation[1]));
    std::fprintf(stderr, "\n");
    // The return addresses within this program, for finding the function.
    const auto self = reinterpret_cast<std::uintptr_t>(GetModuleHandleA(nullptr));
    const auto *dos = reinterpret_cast<const IMAGE_DOS_HEADER *>(self);
    const auto size = reinterpret_cast<const IMAGE_NT_HEADERS *>(self + dos->e_lfanew)->OptionalHeader.SizeOfImage;
    const auto *stack = reinterpret_cast<const std::uintptr_t *>(info->ContextRecord->Rsp);
    std::fprintf(stderr, "CRASH: stack");
    for (int i = 0, found = 0; i < 2048 && found < 24; ++i) {
        if (IsBadReadPtr(stack + i, 8)) break;
        if (stack[i] > self && stack[i] < self + size) {
            std::fprintf(stderr, " %llx", static_cast<unsigned long long>(stack[i] - self));
            ++found;
        }
    }
    std::fprintf(stderr, "\n");
    std::fflush(stderr);
    return EXCEPTION_CONTINUE_SEARCH;
}

const bool ready = [] {
    SetUnhandledExceptionFilter(&report_crash);
    const wchar_t *named = _wgetenv(L"BZPSP_LOG");
    std::filesystem::path log;
    if (named != nullptr && *named != L'\0') {
        log = named;
    } else {
        int count = 0;
        LPWSTR *arguments = CommandLineToArgvW(GetCommandLineW(), &count);
        if (arguments != nullptr) LocalFree(arguments);
        // Output someone redirected or a parent program reads stays there.
        DWORD mode = 0;
        if (count > 1 || !GetConsoleMode(GetStdHandle(STD_OUTPUT_HANDLE), &mode)) return true;
        wchar_t program[32768];
        GetModuleFileNameW(nullptr, program, 32768);
        log = std::filesystem::path(program).parent_path() / L"Battlezone log.txt";
    }
    std::error_code ec;
    std::filesystem::path previous = log;
    previous.replace_filename(log.stem().wstring() + L" (previous)" + log.extension().wstring());
    std::filesystem::rename(log, previous, ec);
    // A folder that cannot be written keeps the console.
    if (FILE *probe = _wfopen(log.c_str(), L"w"); probe == nullptr) return true;
    else std::fclose(probe);
    if (_wfreopen(log.c_str(), L"a", stdout) != nullptr) std::setvbuf(stdout, nullptr, _IONBF, 0);
    if (_wfreopen(log.c_str(), L"a", stderr) != nullptr) std::setvbuf(stderr, nullptr, _IONBF, 0);
    return true;
}();

} // namespace
#endif
