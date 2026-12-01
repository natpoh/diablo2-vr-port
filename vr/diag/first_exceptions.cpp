// vr/diag/first_exceptions.cpp - [debug] first_exceptions: a vectored exception handler, first in the chain, that writes the first exceptions of
// each thread - not D2R VR's own caught reads - to d2rloader\logs\d2r_vr_first_exceptions.txt (the run before's: _prev). The rules and why:
// vr/diag/first_exceptions_rule.h.
//
// It never handles anything (always EXCEPTION_CONTINUE_SEARCH) and writes nothing to the log from inside the handler (a log line costs ~1 ms and
// may take a lock the faulting thread holds): only to its own file, through a handle opened at the start, from static memory under a spin lock,
// with no heap. After the run's records are used up an exception costs the handler a few compares; before, a walk of up to 12 frames.
// The crash reporter and Collect logs take every .txt of the logs folder written during the run, this one with them.
#include "diag.h"
#include "first_exceptions_rule.h"

#include <psapi.h>

#include <algorithm>
#include <atomic>
#include <cstdarg>
#include <cstdio>
#include <cstring>

namespace vrc {
// (vrcam_internal.h's, declared here alone: tools/first_exceptions_live_test.cpp builds this file with stand-ins for them)
void Log(const char* text);
void LogF(const char* fmt, ...);
extern wchar_t g_iniPath[MAX_PATH];

namespace firstexc_run {

using namespace firstexc;

static Book g_book;
static HANDLE g_file = INVALID_HANDLE_VALUE;
static void* g_veh = nullptr;
static ULONGLONG g_t0 = 0;
static const char* g_version = "?";
static uint64_t g_selfBase = 0, g_selfEnd = 0;
static uint32_t g_handlers[4] = {};   // the plugin's SEH handlers' RVAs (probes below)
static int g_nHandlers = 0;
static thread_local bool t_in = false;   // this thread is inside the handler (a fault in the walk comes back here: let through)

// ---- the modules: whose a frame is, and whether it is ours (the plugin, d2r_vr_*.dll) -------------------------------------------------
struct Mod { std::atomic<uint64_t> base{0}; uint64_t end = 0; bool ours = false; char name[48] = ""; std::atomic<bool> ready{false}; };
static Mod g_mods[64];

static const Mod* ModOf(uint64_t pc) {
    void* b = nullptr;
    if (!pc || !RtlPcToFileHeader((void*)pc, &b) || !b) return nullptr;
    const uint64_t base = (uint64_t)b;
    for (Mod& m : g_mods) {
        uint64_t have = m.base.load(std::memory_order_acquire);
        if (have == base) return m.ready.load(std::memory_order_acquire) ? &m : nullptr;
        if (have) continue;
        if (!m.base.compare_exchange_strong(have, base)) {
            if (have == base) return m.ready.load(std::memory_order_acquire) ? &m : nullptr;
            continue;
        }
        MODULEINFO mi{};   // psapi reads the loader's list in place: no loader lock, no heap
        if (K32GetModuleInformation(GetCurrentProcess(), (HMODULE)b, &mi, sizeof mi)) m.end = base + mi.SizeOfImage;
        if (!K32GetModuleBaseNameA(GetCurrentProcess(), (HMODULE)b, m.name, sizeof m.name)) strcpy_s(m.name, "?");
        m.ours = base == g_selfBase || !_strnicmp(m.name, "d2r_vr", 6) || !_strnicmp(m.name, "d2rl-vrcam", 10);
        m.ready.store(true, std::memory_order_release);
        return &m;
    }
    return nullptr;
}

// ---- the walk: frames from the faulting context (the live stack, guarded) --------------------------------------------------------------
static int Walk(const CONTEXT& from, uint64_t* pcs, int most) noexcept {
    CONTEXT c = from;
    int n = 0;
    __try {
        for (int d = 0; d < most && c.Rip; ++d) {
            pcs[n++] = c.Rip;
            const DWORD64 sp = c.Rsp;
            DWORD64 imageBase = 0;
            PRUNTIME_FUNCTION f = RtlLookupFunctionEntry(c.Rip, &imageBase, nullptr);
            if (!f) {   // a leaf: the return address on top
                c.Rip = *(DWORD64*)c.Rsp;
                c.Rsp += 8;
            } else {
                void* handlerData = nullptr;
                DWORD64 establisher = 0;
                RtlVirtualUnwind(UNW_FLAG_NHANDLER, imageBase, c.Rip, f, &c, &handlerData, &establisher, nullptr);
            }
            if (c.Rsp <= sp) break;   // a broken stack goes no further
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
    }
    return n;
}

// One of ours caught on purpose: a frame in our modules inside a __try (EXCEPTION_EXECUTE_HANDLER) of its function - the fault itself (the
// fog's scan) or a frame or more up (a guarded memcpy, a game function called inside a __try).
static bool OursCaught(const uint64_t* pcs, int n) noexcept {
    __try {
        for (int i = 0; i < n && i < kGuardFrames; ++i) {
            const Mod* m = ModOf(pcs[i]);
            if (!m || !m->ours || !m->end) continue;
            const uint64_t base = m->base.load(std::memory_order_relaxed);
            DWORD64 imageBase = 0;
            PRUNTIME_FUNCTION f = RtlLookupFunctionEntry(pcs[i], &imageBase, nullptr);
            if (!f || imageBase != base) continue;
            const bool self = base == g_selfBase;   // the plugin: its own handlers known; another of ours: any table that reads as one
            // a caller's frame is its return address - right after the call, which may be the __try's last instruction: one byte back (as the
            // dispatcher looks at an unwound frame)
            const uint32_t at = (uint32_t)(pcs[i] - base) - (i ? 1u : 0u);
            if (Guarded((const uint8_t*)base, (size_t)(m->end - base), f->UnwindData, at, g_handlers, self ? g_nHandlers : 0))
                return true;
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
    }
    return false;
}

// ---- the record ------------------------------------------------------------------------------------------------------------------------
static char g_buf[4096];
static size_t g_len = 0;
static std::atomic<bool> g_writing{false};
static void Add(const char* fmt, ...) {
    if (g_len >= sizeof g_buf - 1) return;
    va_list ap;
    va_start(ap, fmt);
    const int n = vsnprintf(g_buf + g_len, sizeof g_buf - g_len, fmt, ap);
    va_end(ap);
    if (n > 0) g_len = std::min(g_len + (size_t)n, sizeof g_buf - 1);
}
static void AddWhere(uint64_t pc) {
    const Mod* m = ModOf(pc);
    if (m) Add("%s+0x%llX", m->name, (unsigned long long)(pc - m->base.load(std::memory_order_relaxed)));
    else Add("0x%llX (in no module)", (unsigned long long)pc);
}
static const char* Name(uint32_t c) {
    switch (c) {
    case 0xC0000005u: return "access violation";
    case 0xC00000FFu: return "bad function table (the unwinder met a frame with a broken table)";
    case 0xE06D7363u: return "C++ exception";
    case 0xC0000374u: return "heap corruption";
    case 0xC000001Du: return "illegal instruction";
    case 0xC0000096u: return "privileged instruction";
    case 0xC0000006u: return "in-page error";
    case 0xC0000094u: return "integer divide by zero";
    case 0xC0000409u: return "stack buffer overrun";
    case 0xC0000028u: return "bad stack";
    case 0xC0000026u: return "invalid disposition";
    case 0xC0000025u: return "noncontinuable exception";
    case 0x80000003u: return "breakpoint";
    case 0x80000001u: return "guard page";
    case 0xC000008Fu: case 0xC0000090u: case 0xC0000091u: case 0xC0000092u: case 0xC0000093u: case 0xC00002B4u: case 0xC00002B5u: return "floating point";
    default: return "";
    }
}
static bool GuardedRead(uint64_t addr, void* out, size_t n, void*) {
    SIZE_T got = 0;   // (ReadProcessMemory: a page gone is a failed read, not a fault inside the handler)
    return ReadProcessMemory(GetCurrentProcess(), (const void*)addr, out, n, &got) && got == n;
}

static void Write(const EXCEPTION_RECORD& r, const uint64_t* pcs, int n, const Prev& prev, bool severe, bool ours) {
    bool expect = false;
    for (int i = 0; !g_writing.compare_exchange_weak(expect, true); ++i) {   // another thread writing: a moment, then this one goes unwritten
        expect = false;
        if (i > 2000) return;
        YieldProcessor();
    }
    g_len = 0;
    SYSTEMTIME t;
    GetLocalTime(&t);
    const DWORD tid = GetCurrentThreadId();
    const ULONGLONG now = GetTickCount64();
    Add("==== %02d:%02d:%02d.%03d - thread %lu%s, %.1f s after the plugin loaded - %s ====\r\n", t.wHour, t.wMinute, t.wSecond, t.wMilliseconds,
        tid, tid == pairtime::g_drawThread.load() ? " (the game's draw thread)" : "", (now - g_t0) / 1000.0,
        severe ? "an exception a game dies of" : "one of this thread's first exceptions");
    Add("exception 0x%08lX %s at ", r.ExceptionCode, Name(r.ExceptionCode));
    AddWhere((uint64_t)r.ExceptionAddress);
    if (r.ExceptionCode == 0xC0000005u && r.NumberParameters >= 2)
        Add(" - %s 0x%llX", r.ExceptionInformation[0] == 1 ? "writing" : r.ExceptionInformation[0] == 8 ? "running code at" : "reading",
            (unsigned long long)r.ExceptionInformation[1]);
    if (r.ExceptionFlags & EXCEPTION_NONCONTINUABLE) Add(" (noncontinuable)");
    if (r.ExceptionRecord) {
        Add(" (raised while dispatching 0x%08lX at ", r.ExceptionRecord->ExceptionCode);
        AddWhere((uint64_t)r.ExceptionRecord->ExceptionAddress);
        Add(")");
    }
    Add("\r\n");
    if (r.ExceptionCode == 0xE06D7363u && r.NumberParameters >= 4) {
        uint64_t info[4];
        for (int i = 0; i < 4; ++i) info[i] = r.ExceptionInformation[i];
        char names[3][96];
        const int got = CxxNames(info, 4, &GuardedRead, nullptr, names, 3);
        if (got) {
            char plain[128];
            Add("C++ type:");
            for (int i = 0; i < got; ++i) { Undecorate(names[i], plain, sizeof plain); Add("%s %s", i ? "," : "", plain); }
            char what[160];
            if (CxxWhat(info[1], names, got, &GuardedRead, nullptr, what, sizeof what)) Add(" - what(): \"%s\"", what);
            Add("\r\n");
        } else {
            Add("C++ type: not readable\r\n");
        }
    }
    if (ours) Add("(a frame of D2R VR's own is in this stack)\r\n");
    Add("stack:");
    for (int i = 0; i < n; ++i) { Add(i ? ", " : " "); AddWhere(pcs[i]); }
    Add("\r\n");
    if (prev.code) {
        Add("the exception before on this thread, %.1f s earlier: 0x%08lX %s at ", (now - prev.at) / 1000.0, (unsigned long)prev.code, Name(prev.code));
        AddWhere(prev.pc);
        if (prev.code == 0xC0000005u) Add(" (0x%llX)", (unsigned long long)prev.target);
        if (prev.ours > 0) Add(" - one of D2R VR's own caught reads");
        else if (prev.ours < 0) Add(" (not looked at: whether one of D2R VR's own caught reads)");
        Add("\r\n");
    }
    Add("\r\n");
    DWORD w = 0;
    if (g_file != INVALID_HANDLE_VALUE) WriteFile(g_file, g_buf, (DWORD)g_len, &w, nullptr);
    g_writing.store(false);
}

static void Look(EXCEPTION_POINTERS* ep, Slot* s, bool severe) noexcept {
    const EXCEPTION_RECORD& r = *ep->ExceptionRecord;
    const uint32_t code = r.ExceptionCode;
    Prev now;
    now.code = code;
    now.pc = (uint64_t)r.ExceptionAddress;
    now.target = code == 0xC0000005u && r.NumberParameters >= 2 ? (uint64_t)r.ExceptionInformation[1] : 0;
    now.at = GetTickCount64();
    now.ours = -1;
    if (!Room(g_book, s, severe)) {   // nothing more to write for this thread: only noted (no walk), for a severe one's "before"
        s->prev = now;
        return;
    }
    g_book.looked.fetch_add(1, std::memory_order_relaxed);
    uint64_t pcs[kFrames];
    pcs[0] = (uint64_t)r.ExceptionAddress;
    int n = 1;
    bool ours = OursCaught(pcs, 1);   // the fault inside a __try of its own (the fog's scan): no walk needed
    if (!ours) {
        if (ep->ContextRecord) n = std::max(1, Walk(*ep->ContextRecord, pcs, kFrames));
        ours = OursCaught(pcs, n);
    }
    now.ours = ours ? 1 : 0;
    if (ours) {
        g_book.ours.fetch_add(1, std::memory_order_relaxed);
    } else if (Claim(g_book, s, SiteKey(code, pcs, n), severe) == Take::Write) {
        bool anyOurs = false;
        for (int i = 0; i < n && !anyOurs; ++i)
            if (const Mod* m = ModOf(pcs[i])) anyOurs = m->ours;
        Write(r, pcs, n, s->prev, severe, anyOurs);
    }
    s->prev = now;
}

static LONG WINAPI Vectored(EXCEPTION_POINTERS* ep) {
    if (!ep || !ep->ExceptionRecord || t_in) return EXCEPTION_CONTINUE_SEARCH;
    const uint32_t code = ep->ExceptionRecord->ExceptionCode;
    if (Skipped(code)) return EXCEPTION_CONTINUE_SEARCH;
    Slot* s = SlotOf(g_book, GetCurrentThreadId());
    if (!s) return EXCEPTION_CONTINUE_SEARCH;
    t_in = true;
    Look(ep, s, Severe(code));
    t_in = false;
    return EXCEPTION_CONTINUE_SEARCH;   // never handled here: the search goes on as if this handler were not there
}

// ---- probes: the plugin's own SEH handlers, by functions with a __try (the compiler's: __C_specific_handler, __GSHandlerCheck_SEH) ----------
#pragma optimize("", off)
static __declspec(noinline) int ProbePlain(volatile int* p) {
    __try { return *p; } __except (EXCEPTION_EXECUTE_HANDLER) { return -1; }
}
static __declspec(noinline) int ProbeGs(volatile int* p, int i) {
    volatile char buf[64];   // a buffer: /GS gives the function its cookie check, and its handler becomes __GSHandlerCheck_SEH
    buf[i & 63] = (char)i;
    __try { return *p + buf[(i + 1) & 63]; } __except (EXCEPTION_EXECUTE_HANDLER) { return -1; }
}
#pragma optimize("", on)
static void AddHandlerOf(void* fn) {
    DWORD64 base = 0;
    PRUNTIME_FUNCTION f = RtlLookupFunctionEntry((DWORD64)fn, &base, nullptr);
    if (!f || base != g_selfBase) return;
    uint32_t h = 0, d = 0;
    if (!HandlerOf((const uint8_t*)base, (size_t)(g_selfEnd - g_selfBase), f->UnwindData, &h, &d)) return;
    for (int i = 0; i < g_nHandlers; ++i)
        if (g_handlers[i] == h) return;
    if (g_nHandlers < 4) g_handlers[g_nHandlers++] = h;
}

void Install(const char* version, bool on) {
    if (!on || g_veh) {
        if (!on) Log("vrcam: first exceptions - off ([debug] first_exceptions=0): no d2rloader\\logs\\d2r_vr_first_exceptions.txt");
        return;
    }
    g_version = version;
    g_t0 = GetTickCount64();
    HMODULE self = nullptr;
    GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCWSTR)&Install, &self);
    MODULEINFO mi{};
    if (self && K32GetModuleInformation(GetCurrentProcess(), self, &mi, sizeof mi)) {
        g_selfBase = (uint64_t)mi.lpBaseOfDll;
        g_selfEnd = g_selfBase + mi.SizeOfImage;
    }
    AddHandlerOf((void*)&ProbePlain);
    AddHandlerOf((void*)&ProbeGs);
    wchar_t dir[MAX_PATH], a[MAX_PATH], b[MAX_PATH];
    wcscpy_s(dir, g_iniPath);
    if (wchar_t* slash = wcsrchr(dir, L'\\')) slash[1] = 0;
    wcscat_s(dir, L"..\\logs\\");
    wcscpy_s(a, dir); wcscat_s(a, L"d2r_vr_first_exceptions.txt");
    wcscpy_s(b, dir); wcscat_s(b, L"d2r_vr_first_exceptions_prev.txt");
    MoveFileExW(a, b, MOVEFILE_REPLACE_EXISTING);   // only ever this run's; the run before's beside it
    // opened now, written by WriteFile alone from the handler (no path to resolve then: CreateFile takes the heap)
    g_file = CreateFileW(a, FILE_APPEND_DATA | SYNCHRONIZE, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, CREATE_ALWAYS,
                         FILE_ATTRIBUTE_NORMAL, nullptr);
    if (g_file == INVALID_HANDLE_VALUE) {
        LogF("vrcam: first exceptions - d2rloader\\logs\\d2r_vr_first_exceptions.txt could not be made (error %lu): not recorded", GetLastError());
        return;
    }
    char head[400];
    const int len = snprintf(head, sizeof head,
                             "D2R VR vrcam %s - each thread's first exceptions (up to %d places a thread, %d a run, and up to %d of the codes a game dies of), "
                             "not D2R VR's own caught reads ([debug] first_exceptions; vr/diag/first_exceptions.cpp)\r\n\r\n",
                             version, kPerThread, kMaxRecords, kMaxSevere);
    DWORD w = 0;
    if (len > 0) WriteFile(g_file, head, (DWORD)std::min<int>(len, (int)sizeof head - 1), &w, nullptr);
    g_veh = AddVectoredExceptionHandler(1, &Vectored);   // first: before anyone handles it, before any unwinding
    LogF("vrcam: first exceptions - each thread's first exceptions (not ours caught on purpose; %d SEH handler(s) of ours known) go to "
         "d2rloader\\logs\\d2r_vr_first_exceptions.txt ([debug] first_exceptions)", g_nHandlers);
}

void Uninstall() {
    if (g_veh) { RemoveVectoredExceptionHandler(g_veh); g_veh = nullptr; }
    while (g_writing.exchange(true)) YieldProcessor();   // (a write under way finishes first)
    const HANDLE h = g_file;
    g_file = INVALID_HANDLE_VALUE;
    g_writing.store(false);
    if (h != INVALID_HANDLE_VALUE) {
        LogF("vrcam: first exceptions - %u looked at this run, %u of them ours caught on purpose; %d written (+%d of the codes a game dies of)",
             g_book.looked.load(), g_book.ours.load(), std::min(g_book.records.load(), kMaxRecords), std::min(g_book.severe.load(), kMaxSevere));
        CloseHandle(h);
    }
}

}  // namespace firstexc_run
}  // namespace vrc
