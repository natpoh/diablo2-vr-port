// first_exceptions_live_test.cpp - [debug] first_exceptions (vr/diag/first_exceptions.cpp) for real, in this process: its vectored handler
// installed, exceptions raised and caught as the game and the plugin do, then its file read back. No game: the test exe stands for the plugin
// (its module is "ours"), kernel32's lstrlenA for a game function that catches its own fault. The file goes to %TEMP%\fe_live_<pid>\logs.
//   first_exceptions_live_test.exe
#include "diag/diag.h"

#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <stdexcept>
#include <string>
#include <thread>

// the plugin's pieces first_exceptions.cpp uses, stood in for
namespace vrc {
wchar_t g_iniPath[MAX_PATH] = L"";
static std::string g_log;
void Log(const char* text) { g_log += text; g_log += "\n"; std::printf("  log: %s\n", text); }
void LogF(const char* fmt, ...) {
    char b[1024];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(b, sizeof b, fmt, ap);
    va_end(ap);
    Log(b);
}
namespace pairtime { std::atomic<DWORD> g_drawThread{0}; }
}  // namespace vrc

static int g_fail = 0, g_n = 0;
#define CHECK(c) do { ++g_n; if (!(c)) { ++g_fail; std::printf("FAIL line %d: %s\n", __LINE__, #c); } } while (0)

#pragma optimize("", off)
// ours caught on purpose: a read in a __try of its own function (gamefog::ScanRegion's way)
static __declspec(noinline) int OurRead(uintptr_t a) {
    __try { return *(volatile int*)a; } __except (EXCEPTION_EXECUTE_HANDLER) { return -1; }
}
// ... and a memcpy inside one (skel::SafeCopy's way): the fault a frame down, in the copy
static __declspec(noinline) bool OurCopy(void* dst, const void* src, size_t n) {
    __try { memcpy(dst, src, n); return true; } __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}
// a game function called inside a __try of ours (the attack path's way): its own fault, caught by its own handler, ours further up
static __declspec(noinline) int OurCallOfGame() {
    __try { return lstrlenA((LPCSTR)(uintptr_t)16); } __except (EXCEPTION_EXECUTE_HANDLER) { return -1; }
}
static LONG Decline(DWORD) { return EXCEPTION_EXECUTE_HANDLER; }
// an exception caught by a filter (it may say no: not counted as ours)
static __declspec(noinline) void Raise(DWORD code) {
    __try { RaiseException(code, 0, 0, nullptr); } __except (Decline(GetExceptionCode())) {}
}
#pragma optimize("", on)
// ... and the same read in an optimized function (its table holds the constant 1, not a funclet)
static __declspec(noinline) int OurReadOptimized(uintptr_t a) {
    __try { return *(volatile int*)a; } __except (EXCEPTION_EXECUTE_HANDLER) { return -1; }
}

static std::string ReadAll(const std::wstring& path) {
    std::string s;
    HANDLE f = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, 0, nullptr);
    if (f == INVALID_HANDLE_VALUE) return s;
    char b[8192];
    DWORD got = 0;
    while (ReadFile(f, b, sizeof b, &got, nullptr) && got) s.append(b, got);
    CloseHandle(f);
    return s;
}
static int Count(const std::string& s, const char* what) {
    int n = 0;
    for (size_t at = s.find(what); at != std::string::npos; at = s.find(what, at + 1)) ++n;
    return n;
}
static bool HasI(const std::string& s, const char* what) {   // case-blind (module names)
    std::string a = s, b = what;
    for (char& c : a) c = (char)tolower((unsigned char)c);
    for (char& c : b) c = (char)tolower((unsigned char)c);
    return a.find(b) != std::string::npos;
}

int main() {
    setvbuf(stdout, nullptr, _IONBF, 0);
    wchar_t tmp[MAX_PATH];
    GetTempPathW(MAX_PATH, tmp);
    const std::wstring root = std::wstring(tmp) + L"fe_live_" + std::to_wstring(GetCurrentProcessId());
    CreateDirectoryW(root.c_str(), nullptr);
    CreateDirectoryW((root + L"\\plugins").c_str(), nullptr);
    CreateDirectoryW((root + L"\\logs").c_str(), nullptr);
    const std::wstring file = root + L"\\logs\\d2r_vr_first_exceptions.txt", prev = root + L"\\logs\\d2r_vr_first_exceptions_prev.txt";
    {   // a file of a run before: moved aside
        HANDLE f = CreateFileW(file.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr);
        DWORD w = 0;
        WriteFile(f, "old run\r\n", 9, &w, nullptr);
        CloseHandle(f);
    }
    wcscpy_s(vrc::g_iniPath, (root + L"\\plugins\\d2r_vr.ini").c_str());

    vrc::firstexc_run::Install("test", false);   // off: nothing installed
    CHECK(vrc::g_log.find("off ([debug] first_exceptions=0)") != std::string::npos);
    CHECK(ReadAll(file) == "old run\r\n");
    vrc::firstexc_run::Install("test", true);
    CHECK(ReadAll(prev) == "old run\r\n");
    CHECK(vrc::g_log.find("SEH handler(s) of ours known") != std::string::npos && vrc::g_log.find(" 0 SEH handler") == std::string::npos);
    vrc::pairtime::g_drawThread.store(GetCurrentThreadId());   // this thread plays the game's draw thread

    // ours caught on purpose: none of them written
    CHECK(OurRead(8) == -1);
    CHECK(OurReadOptimized(12) == -1);
    char dst[16];
    CHECK(!OurCopy(dst, (const void*)(uintptr_t)24, sizeof dst));
    for (int i = 0; i < 50; ++i) OurRead(8 + (uintptr_t)i * 4);   // (many: no slot taken by them)
    CHECK(OurCallOfGame() == 0 || OurCallOfGame() == -1);
    OutputDebugStringA("first_exceptions_live_test: a debug string (its exception is never written)\n");
    std::string s = ReadAll(file);
    CHECK(Count(s, "====") == 0);

    // a game function's own caught fault: written - the first place of this thread
    CHECK(lstrlenA((LPCSTR)(uintptr_t)16) == 0);
    // a C++ exception, thrown and caught: its type and message
    try { throw std::runtime_error("boom 42"); } catch (const std::exception&) {}
    // an exception a filter caught
    Raise(0xE0001234u);
    s = ReadAll(file);
    CHECK(Count(s, "==== ") == 3);
    CHECK(s.find("(the game's draw thread)") != std::string::npos);
    CHECK(s.find("exception 0xC0000005 access violation at ") != std::string::npos && HasI(s, "kernelbase.dll+0x"));
    CHECK(s.find("reading 0x10") != std::string::npos);
    CHECK(s.find("C++ type: std::runtime_error, std::exception - what(): \"boom 42\"") != std::string::npos);
    CHECK(s.find("exception 0xE0001234") != std::string::npos);
    CHECK(s.find("(a frame of D2R VR's own is in this stack)") != std::string::npos);   // (the test exe stands for the plugin)
    CHECK(HasI(s, "first_exceptions_live_test.exe+0x"));   // its frames in the stacks
    CHECK(s.find("one of D2R VR's own caught reads") != std::string::npos);   // the thread's exception before the lstrlenA one: OurCallOfGame's

    // the same places again, and a fourth: nothing more for this thread
    lstrlenA((LPCSTR)(uintptr_t)16);
    Raise(0xE0001234u);
    Raise(0xE0005678u);
    s = ReadAll(file);
    CHECK(Count(s, "==== ") == 3);
    CHECK(s.find("0xE0005678") == std::string::npos);

    // a code a game dies of: written all the same, with the exception before it on this thread (only noted, not looked at)
    Raise(0xC00000FFu);
    s = ReadAll(file);
    CHECK(Count(s, "==== ") == 4);
    CHECK(s.find("exception 0xC00000FF bad function table") != std::string::npos && s.find("an exception a game dies of") != std::string::npos);
    CHECK(s.find("the exception before on this thread") != std::string::npos && s.find("0xE0005678") != std::string::npos);

    // another thread: its own first places
    std::thread([] { lstrlenA((LPCSTR)(uintptr_t)32); }).join();
    s = ReadAll(file);
    CHECK(Count(s, "==== ") == 5);
    CHECK(s.find("reading 0x20") != std::string::npos);

    vrc::firstexc_run::Uninstall();
    CHECK(vrc::g_log.find("4 written (+1 of the codes a game dies of)") != std::string::npos);
    Raise(0xE0009999u);   // the handler is out: nothing more
    s = ReadAll(file);
    CHECK(s.find("0xE0009999") == std::string::npos);

    std::printf("---- the file ----\n%s------------------\n", s.c_str());
    DeleteFileW(file.c_str());
    DeleteFileW(prev.c_str());
    RemoveDirectoryW((root + L"\\logs").c_str());
    RemoveDirectoryW((root + L"\\plugins").c_str());
    RemoveDirectoryW(root.c_str());
    std::printf("%s: %d checks, %d failed\n", g_fail ? "FAIL" : "ok", g_n, g_fail);
    return g_fail ? 1 : 0;
}
