// vr/diag/first_exceptions_rule.h - the rules of [debug] first_exceptions (vr/diag/first_exceptions.cpp), no Windows calls: which exceptions are
// written, which are ours caught on purpose (a __try of D2R VR's own around a read), and the C++ exception's type read from its throw info.
//
// Why (crash batches 2026-11-29 / 12-01, groups P, R, H): games ended with 0xC00000FF STATUS_BAD_FUNCTION_TABLE in ntdll after the Act 5 end
// screen / YouDiedModal, or a stack overflow inside ntdll's unwinder - the exception the process dies of is raised WHILE an earlier one is
// dispatched, through a frame with no (or a broken) unwind table. Our top-level filter never runs then, and D2RLoader's two last-resort slots were
// mostly taken by our own caught reads (gamefog::ScanRegion, skel::SafeCopy). A vectored handler, first in the chain, sees every exception before
// any unwinding: it writes the first ones of each thread (not ours caught on purpose) with their stack, so the next report names where it began.
#pragma once

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cstring>

namespace firstexc {

constexpr int kPerThread = 3;      // distinct places a thread (its first exceptions)
constexpr int kMaxRecords = 16;    // records a run (each ~1 KB)
constexpr int kMaxSevere = 8;      // ... and these on top, always: the codes a process dies of (Severe), each with the thread's exception before it
constexpr int kThreads = 64;       // threads followed (one more after that: nothing written for it)
constexpr int kFrames = 12;        // a record's stack
constexpr int kGuardFrames = 8;    // frames looked at for a __try of ours (a game function called from inside one faults a few frames down)

// Never written: the debugger's and the logging calls' notifications, a thread's name (MSVC's 0x406D1388), single steps, and the Win32 error
// codes RPC raises as exceptions (below 0x40000000: not an NTSTATUS warning or error, not a C++ exception).
inline bool Skipped(uint32_t code) {
    if (code < 0x40000000u) return true;
    switch (code) {
    case 0x406D1388u:   // MS_VC_EXCEPTION: SetThreadName
    case 0x40010005u:   // DBG_CONTROL_C
    case 0x40010006u:   // DBG_PRINTEXCEPTION_C (OutputDebugStringA)
    case 0x40010008u:   // DBG_CONTROL_BREAK
    case 0x4001000Au:   // DBG_PRINTEXCEPTION_WIDE_C (OutputDebugStringW)
    case 0x80000004u:   // single step
    case 0xC00000FDu:   // stack overflow: little stack left for us - vr/diag/crash.cpp writes it (d2r_vr_crash.txt)
        return true;
    default:
        return false;
    }
}

// The codes a process dies of: written even when the run's records are used up, with the exception that came before on the thread.
inline bool Severe(uint32_t code) {
    switch (code) {
    case 0xC00000FFu:   // STATUS_BAD_FUNCTION_TABLE: the unwinder met a frame with a broken table (group P)
    case 0xC0000028u:   // STATUS_BAD_STACK
    case 0xC0000026u:   // STATUS_INVALID_DISPOSITION
    case 0xC0000025u:   // STATUS_NONCONTINUABLE_EXCEPTION
    case 0xC0000374u:   // heap corruption
    case 0xC0000409u:   // stack buffer overrun (raised, not a fast fail - a fast fail passes no handler)
        return true;
    default:
        return false;
    }
}

// The place of an exception: its code and its first three frames (a C++ throw's first frame is always RaiseException: the callers tell them apart).
inline uint64_t SiteKey(uint32_t code, const uint64_t* pcs, int n) {
    uint64_t h = 1469598103934665603ull ^ code;
    for (int i = 0; i < n && i < 3; ++i) {
        h ^= pcs[i];
        h *= 1099511628211ull;
    }
    return h ? h : 1;   // (0 is an empty key)
}

// What a thread had before: kept in memory for each exception looked at (not written), told with the next record of that thread.
struct Prev {
    uint32_t code = 0;
    uint64_t pc = 0, target = 0, at = 0;   // target: an access violation's address; at: GetTickCount64
    int8_t ours = 0;                        // 1: one of ours caught on purpose, 0: not, -1: not looked at (no record could be written then)
};

// The run's book: each thread's slot (its id, the places written, the exception before), the counts. Lock-free: a slot is taken by a CAS of its id
// and only its own thread writes it after that (a vectored handler runs on the faulting thread).
struct Slot {
    std::atomic<uint32_t> tid{0};
    int count = 0;
    uint64_t keys[kPerThread] = {};
    Prev prev;
};
struct Book {
    Slot slots[kThreads];
    std::atomic<int> records{0}, severe{0};
    std::atomic<uint32_t> looked{0}, ours{0};   // exceptions looked at, of them ours caught on purpose (for the log's line)
};

// This thread's slot, taken now if it has none; nullptr: every slot is taken.
inline Slot* SlotOf(Book& b, uint32_t tid) {
    if (!tid) return nullptr;
    for (int i = 0; i < kThreads; ++i) {
        Slot& s = b.slots[(tid / 4 + (uint32_t)i) % kThreads];   // (thread ids are multiples of 4)
        uint32_t t = s.tid.load(std::memory_order_acquire);
        if (t == tid) return &s;
        if (t == 0) {
            if (s.tid.compare_exchange_strong(t, tid)) return &s;
            if (t == tid) return &s;
        }
    }
    return nullptr;
}

// Whether a record could still be written for this thread (before the walk's cost): its own places and the run's records not used up.
inline bool Room(const Book& b, const Slot* s, bool severe) {
    if (!s) return false;
    if (severe) return b.severe.load(std::memory_order_relaxed) < kMaxSevere;
    return s->count < kPerThread && b.records.load(std::memory_order_relaxed) < kMaxRecords;
}

enum class Take { Write, Seen, Full };
// A record of this place: written (counted), already written for this thread, or no room.
inline Take Claim(Book& b, Slot* s, uint64_t key, bool severe) {
    if (!s) return Take::Full;
    for (int i = 0; i < s->count && i < kPerThread; ++i)
        if (s->keys[i] == key) return Take::Seen;
    if (severe) return b.severe.fetch_add(1) < kMaxSevere ? Take::Write : Take::Full;
    if (s->count >= kPerThread) return Take::Full;
    if (b.records.fetch_add(1) >= kMaxRecords) return Take::Full;
    s->keys[s->count++] = key;
    return Take::Write;
}

// ---- a __try of ours: the x64 unwind data of the function the frame is in ----------------------------------------------------------------
// The image is read as bytes (`image`, `size`: the module's mapped image); every read is checked against its size.
inline bool U32(const uint8_t* image, size_t size, uint64_t rva, uint32_t* v) {
    if (!image || rva + 4 > size || rva + 4 < rva) return false;
    memcpy(v, image + rva, 4);
    return true;
}

// The function's language handler and the RVA of its data, following chained unwind info (UNW_FLAG_CHAININFO) to the primary. False: none.
inline bool HandlerOf(const uint8_t* image, size_t size, uint32_t unwindRva, uint32_t* handler, uint32_t* data) {
    for (int chain = 0; chain < 8; ++chain) {
        if ((uint64_t)unwindRva + 4 > size) return false;
        const uint8_t flags = image[unwindRva] >> 3, codes = image[unwindRva + 2];
        const uint64_t after = (uint64_t)unwindRva + 4 + (uint64_t)((codes + 1u) & ~1u) * 2;   // the codes, padded to an even count
        if (flags & 4) {   // UNW_FLAG_CHAININFO: a RUNTIME_FUNCTION follows - its UnwindData (the third ULONG) is the primary's
            uint32_t next = 0;
            if (!U32(image, size, after + 8, &next)) return false;
            unwindRva = next;
            continue;
        }
        if (!(flags & 1)) return false;   // UNW_FLAG_EHANDLER: an exception handler (a __try's or a C++ try's)
        if (!U32(image, size, after, handler)) return false;
        *data = (uint32_t)(after + 4);
        return true;
    }
    return false;
}

// A filter that is only "return 1": what MSVC makes of __except (EXCEPTION_EXECUTE_HANDLER) in a function under #pragma optimize("", off)
// (skel::SafeCopy, crash.cpp's CopyStack) - a funclet "push rbp; mov rbp, rdx; mov eax, 1; pop rbp; ret" instead of the constant 1 an optimized
// function's table holds (seen 2026-12-01, MSVC 19.50), or with a frame of its own ("push rbp; sub rsp, 20h; mov rbp, rdx; mov eax, 1;
// add rsp, 20h; pop rbp; ret" - a __try calling out). Also the bare "mov eax, 1; ret".
inline bool ReturnsOne(const uint8_t* image, size_t size, uint32_t rva) {
    if (!image || (uint64_t)rva + 24 > size) return false;
    const uint8_t* p = image + rva;
    size_t i = 0;
    if (p[i] == 0x40 && p[i + 1] == 0x55) i += 2;          // push rbp (REX form)
    else if (p[i] == 0x55) i += 1;                          // push rbp
    const bool pushed = i > 0;
    int frame = -1;
    if (pushed && p[i] == 0x48 && p[i + 1] == 0x83 && p[i + 2] == 0xEC) { frame = p[i + 3]; i += 4; }   // sub rsp, imm8
    if (pushed && p[i] == 0x48 && p[i + 1] == 0x8B && p[i + 2] == 0xEA) i += 3;                         // mov rbp, rdx
    if (!(p[i] == 0xB8 && p[i + 1] == 1 && p[i + 2] == 0 && p[i + 3] == 0 && p[i + 4] == 0)) return false;   // mov eax, 1
    i += 5;
    if (frame >= 0) {   // add rsp, the same imm8
        if (!(p[i] == 0x48 && p[i + 1] == 0x83 && p[i + 2] == 0xC4 && p[i + 3] == frame)) return false;
        i += 4;
    }
    if (pushed) {
        if (p[i] != 0x5D) return false;   // pop rbp
        ++i;
    }
    return p[i] == 0xC3;   // ret
}

// A C scope table (__C_specific_handler's data: a count, then {begin, end, filter, target} RVAs): a __except (EXCEPTION_EXECUTE_HANDLER) - filter
// 1 (or a funclet that returns 1), target set (target 0 is a __finally) - whose range holds `pcRva`. The table is checked for sense first (count
// 1..64, begin < end).
inline bool InCatchAll(const uint8_t* image, size_t size, uint32_t data, uint32_t pcRva) {
    uint32_t count = 0;
    if (!U32(image, size, data, &count) || count == 0 || count > 64) return false;
    for (uint32_t i = 0; i < count; ++i) {
        uint32_t r[4];
        for (int k = 0; k < 4; ++k)
            if (!U32(image, size, (uint64_t)data + 4 + (uint64_t)i * 16 + (uint64_t)k * 4, &r[k])) return false;
        if (r[0] >= r[1] || r[1] > size) return false;   // not a scope table (a C++ function's data read as one)
        if (r[3] != 0 && pcRva >= r[0] && pcRva < r[1] && (r[2] == 1 || ReturnsOne(image, size, r[2]))) return true;
    }
    return false;
}

// The frame at `pcRva`, in a function whose unwind info is at `unwindRva`, is inside a __try (EXCEPTION_EXECUTE_HANDLER) of its own. (A caller's
// frame: its return address less one - a call that ends the __try returns to the first byte after it.)
// `handlers`: the image's SEH handlers (__C_specific_handler, __GSHandlerCheck_SEH - found by probes of functions with a __try); n = 0: any handler
// whose data reads as a sensible scope table.
inline bool Guarded(const uint8_t* image, size_t size, uint32_t unwindRva, uint32_t pcRva, const uint32_t* handlers, int n) {
    uint32_t handler = 0, data = 0;
    if (!HandlerOf(image, size, unwindRva, &handler, &data)) return false;
    if (n > 0) {
        bool known = false;
        for (int i = 0; i < n; ++i) known = known || handlers[i] == handler;
        if (!known) return false;
    }
    return InCatchAll(image, size, data, pcRva);
}

// ---- a C++ exception's type (0xE06D7363) -------------------------------------------------------------------------------------------------
// Reads go through `read` (the plugin: a guarded copy; the test: a buffer). x64 throw info: ExceptionInformation[0] magic 0x1993052x, [1] the
// object, [2] the ThrowInfo, [3] the image base its RVAs are from. ThrowInfo +12: the CatchableTypeArray (a count, then RVAs); a CatchableType
// +4: its TypeDescriptor, whose decorated name is at +16 (".?AVruntime_error@std@@").
using ReadFn = bool (*)(uint64_t addr, void* out, size_t n, void* ctx);

constexpr uint64_t kMsvcMagic[3] = {0x19930520u, 0x19930521u, 0x19930522u};

// The decorated names of the types the throw can be caught as (the thrown type first), up to `most`; how many.
inline int CxxNames(const uint64_t* info, int nInfo, ReadFn read, void* ctx, char (*names)[96], int most) {
    if (nInfo < 4 || !read) return 0;
    if (info[0] != kMsvcMagic[0] && info[0] != kMsvcMagic[1] && info[0] != kMsvcMagic[2]) return 0;
    const uint64_t throwInfo = info[2], base = info[3];
    if (!throwInfo || !base) return 0;
    int32_t cta = 0, count = 0;
    if (!read(throwInfo + 12, &cta, 4, ctx) || cta <= 0) return 0;
    if (!read(base + (uint32_t)cta, &count, 4, ctx) || count <= 0) return 0;
    int got = 0;
    for (int i = 0; i < count && i < 16 && got < most; ++i) {
        int32_t ct = 0, td = 0;
        if (!read(base + (uint32_t)cta + 4 + 4u * (uint32_t)i, &ct, 4, ctx) || ct <= 0) break;
        if (!read(base + (uint32_t)ct + 4, &td, 4, ctx) || td <= 0) break;
        char* out = names[got];
        size_t k = 0;
        for (; k + 1 < sizeof names[0]; ++k) {   // byte by byte: the name may end near the end of a page
            char ch = 0;
            if (!read(base + (uint32_t)td + 16 + k, &ch, 1, ctx)) break;
            if (!ch) break;
            out[k] = (ch >= 32 && ch < 127) ? ch : '?';
        }
        out[k] = 0;
        if (k) ++got;
    }
    return got;
}

// ".?AVruntime_error@std@@" -> "std::runtime_error", ".?AUpoint@@" -> "point"; a template's or anything else's name as it is.
inline void Undecorate(const char* dec, char* out, size_t cap) {
    if (!out || !cap) return;
    out[0] = 0;
    if (!dec) return;
    const bool plain = (!strncmp(dec, ".?AV", 4) || !strncmp(dec, ".?AU", 4)) && !strstr(dec, "?$") && strstr(dec + 4, "@@");
    if (!plain) {
        size_t n = strlen(dec);
        if (n >= cap) n = cap - 1;
        memcpy(out, dec, n);
        out[n] = 0;
        return;
    }
    const char* parts[8];
    size_t lens[8];
    int np = 0;
    for (const char* p = dec + 4; *p && *p != '@' && np < 8;) {   // name@ns1@ns2@@: the innermost first
        const char* at = strchr(p, '@');
        if (!at) break;
        parts[np] = p;
        lens[np++] = (size_t)(at - p);
        p = at + 1;
    }
    size_t n = 0;
    for (int i = np - 1; i >= 0; --i) {
        if (i != np - 1)
            for (const char* s = "::"; *s && n + 1 < cap; ++s) out[n++] = *s;
        for (size_t k = 0; k < lens[i] && n + 1 < cap; ++k) out[n++] = parts[i][k];
    }
    out[n] = 0;
}

// A std::exception's message: MSVC's layout - the vtable, then __std_exception_data {const char* what; bool free} - when one of the names is
// std::exception. Printable ASCII, up to cap-1. False: not one, or not readable.
inline bool CxxWhat(uint64_t object, const char (*names)[96], int nNames, ReadFn read, void* ctx, char* out, size_t cap) {
    if (!out || !cap || !object || !read) return false;
    out[0] = 0;
    bool isExc = false;
    for (int i = 0; i < nNames; ++i) isExc = isExc || !strcmp(names[i], ".?AVexception@std@@");
    if (!isExc) return false;
    uint64_t what = 0;
    if (!read(object + 8, &what, 8, ctx) || !what) return false;
    size_t k = 0;
    for (; k + 1 < cap; ++k) {
        char ch = 0;
        if (!read(what + k, &ch, 1, ctx) || !ch) break;
        out[k] = (ch >= 32 && ch < 127) ? ch : '?';
    }
    out[k] = 0;
    return k > 0;
}

}  // namespace firstexc
