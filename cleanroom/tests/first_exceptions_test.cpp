// first_exceptions_test.cpp - [debug] first_exceptions' rules (vr/diag/first_exceptions_rule.h): the codes left out, the places a thread and a run,
// a __try of ours read from x64 unwind data (a made-up image), and a C++ exception's type and message read from made-up throw info. No game.
//   first_exceptions_test.exe
#include "diag/first_exceptions_rule.h"

#include <cstdio>
#include <cstring>
#include <memory>
#include <vector>

using namespace firstexc;

static int g_fail = 0, g_n = 0;
#define CHECK(c) do { ++g_n; if (!(c)) { ++g_fail; std::printf("FAIL line %d: %s\n", __LINE__, #c); } } while (0)

static void Put32(std::vector<uint8_t>& im, size_t at, uint32_t v) { memcpy(im.data() + at, &v, 4); }

// An UNWIND_INFO at `at`: version 1, `flags`, one unwind code (padded to two); returns where the handler (or chained function) goes.
static size_t PutUnwind(std::vector<uint8_t>& im, size_t at, uint8_t flags) {
    im[at] = (uint8_t)(1 | (flags << 3));
    im[at + 1] = 4;   // prolog size
    im[at + 2] = 1;   // one code
    im[at + 3] = 0;
    return at + 4 + 4;   // the code and its pad
}

// A made-up process memory for the C++ throw info: [base, base + size).
struct Mem { uint64_t base; std::vector<uint8_t> bytes; };
static bool ReadMem(uint64_t addr, void* out, size_t n, void* ctx) {
    const Mem& m = *(const Mem*)ctx;
    if (addr < m.base || addr + n > m.base + m.bytes.size()) return false;
    memcpy(out, m.bytes.data() + (addr - m.base), n);
    return true;
}
static void MemPut32(Mem& m, uint64_t addr, uint32_t v) { memcpy(m.bytes.data() + (addr - m.base), &v, 4); }
static void MemPut64(Mem& m, uint64_t addr, uint64_t v) { memcpy(m.bytes.data() + (addr - m.base), &v, 8); }
static void MemPutStr(Mem& m, uint64_t addr, const char* s) { memcpy(m.bytes.data() + (addr - m.base), s, strlen(s) + 1); }

int main() {
    {   // the codes never written, and the ones a game dies of
        CHECK(Skipped(0x406D1388u));   // a thread's name
        CHECK(Skipped(0x40010006u) && Skipped(0x4001000Au));   // OutputDebugString
        CHECK(Skipped(0x000006BAu));   // RPC_S_SERVER_UNAVAILABLE raised by RPC
        CHECK(Skipped(0xC00000FDu));   // stack overflow: crash.cpp's
        CHECK(!Skipped(0xC0000005u) && !Skipped(0xE06D7363u) && !Skipped(0xC00000FFu) && !Skipped(0x80000003u));
        CHECK(Severe(0xC00000FFu) && Severe(0xC0000374u) && Severe(0xC0000028u));
        CHECK(!Severe(0xC0000005u) && !Severe(0xE06D7363u));
    }
    {   // a place: the code and the first three frames
        const uint64_t a[4] = {0x1000, 0x2000, 0x3000, 0x4000}, b[4] = {0x1000, 0x2000, 0x3000, 0x9999}, c[4] = {0x1000, 0x2000, 0x3001, 0x4000};
        CHECK(SiteKey(5, a, 4) == SiteKey(5, b, 4));   // the fourth frame does not count
        CHECK(SiteKey(5, a, 4) != SiteKey(5, c, 4));
        CHECK(SiteKey(5, a, 4) != SiteKey(6, a, 4));
        CHECK(SiteKey(0, nullptr, 0) != 0);
    }
    {   // each thread its slot; the 65th thread none
        auto b = std::make_unique<Book>();
        Slot* s1 = SlotOf(*b, 100);
        CHECK(s1 && SlotOf(*b, 100) == s1);
        Slot* s2 = SlotOf(*b, 104);
        CHECK(s2 && s2 != s1);
        CHECK(SlotOf(*b, 0) == nullptr);
        for (uint32_t t = 1; t <= (uint32_t)kThreads; ++t) SlotOf(*b, 1000 + 4 * t);   // 62 more fill the table
        CHECK(SlotOf(*b, 100) == s1);   // (known ones still found)
        CHECK(SlotOf(*b, 999996) == nullptr);
    }
    {   // a thread's places: three distinct, a repeat is seen, a fourth no room
        auto b = std::make_unique<Book>();
        Slot* s = SlotOf(*b, 8);
        CHECK(Room(*b, s, false));
        CHECK(Claim(*b, s, 11, false) == Take::Write);
        CHECK(Claim(*b, s, 11, false) == Take::Seen);
        CHECK(Claim(*b, s, 12, false) == Take::Write);
        CHECK(Claim(*b, s, 13, false) == Take::Write);
        CHECK(!Room(*b, s, false));
        CHECK(Claim(*b, s, 14, false) == Take::Full);
        CHECK(b->records.load() == 3);
        CHECK(Room(*b, s, true));   // the codes a game dies of: still room
        CHECK(Claim(*b, s, 15, true) == Take::Write);
        CHECK(Claim(*b, s, 11, true) == Take::Seen);   // (a place written before: not again)
        CHECK(!Room(*b, nullptr, false) && Claim(*b, nullptr, 1, false) == Take::Full);
    }
    {   // the run's records: 16 over all threads, then the severe ones alone, 8 of them
        auto b = std::make_unique<Book>();
        int written = 0;
        for (uint32_t t = 0; t < 10; ++t) {
            Slot* s = SlotOf(*b, 400 + 4 * t);
            for (uint64_t k = 1; k <= 3; ++k)
                if (Room(*b, s, false) && Claim(*b, s, t * 10 + k, false) == Take::Write) ++written;
        }
        CHECK(written == kMaxRecords);
        Slot* late = SlotOf(*b, 9000);
        CHECK(!Room(*b, late, false));
        int severe = 0;
        for (uint64_t k = 0; k < 20; ++k)
            if (Room(*b, late, true) && Claim(*b, late, 500 + k, true) == Take::Write) ++severe;
        CHECK(severe == kMaxSevere);
    }

    // ---- a __try of ours, from unwind data -----------------------------------------------------------------------------------------------
    std::vector<uint8_t> im(0x1000, 0);
    {
        const size_t h = PutUnwind(im, 0x100, 1);   // UNW_FLAG_EHANDLER
        Put32(im, h, 0x500);                         // the handler (as if __C_specific_handler)
        Put32(im, h + 4, 3);                         // three scopes
        const uint32_t recs[3][4] = {{0x200, 0x220, 1, 0x230},      // __except (EXCEPTION_EXECUTE_HANDLER)
                                     {0x240, 0x260, 0, 0},          // __finally
                                     {0x270, 0x290, 0x700, 0x2A0}}; // __except (a filter function)
        for (int i = 0; i < 3; ++i)
            for (int k = 0; k < 4; ++k) Put32(im, h + 8 + (size_t)i * 16 + (size_t)k * 4, recs[i][k]);
        // a chained entry at 0x300 whose primary is 0x100
        const size_t c = PutUnwind(im, 0x300, 4);   // UNW_FLAG_CHAININFO
        Put32(im, c, 0x200); Put32(im, c + 4, 0x2F0); Put32(im, c + 8, 0x100);
        // a C++ function: its handler's data is one RVA (FuncInfo) - read as a count it is far too big
        const size_t x = PutUnwind(im, 0x400, 1);
        Put32(im, x, 0x500);
        Put32(im, x + 4, 0x2A1B30);
        // no handler at all
        PutUnwind(im, 0x480, 0);
        // a "scope table" whose ranges make no sense
        const size_t y = PutUnwind(im, 0x600, 1);
        Put32(im, y, 0x500); Put32(im, y + 4, 1);
        Put32(im, y + 8, 0x300); Put32(im, y + 12, 0x200); Put32(im, y + 16, 1); Put32(im, y + 20, 0x310);
        // __except (EXCEPTION_EXECUTE_HANDLER) under #pragma optimize("", off): a filter funclet that returns 1 (MSVC 19.50's bytes), the bare
        // form, and one that returns 0 (not a catch-all)
        const uint8_t unopt[12] = {0x40, 0x55, 0x48, 0x8B, 0xEA, 0xB8, 0x01, 0x00, 0x00, 0x00, 0x5D, 0xC3};
        const uint8_t bare[6] = {0xB8, 0x01, 0x00, 0x00, 0x00, 0xC3};
        const uint8_t zero[6] = {0xB8, 0x00, 0x00, 0x00, 0x00, 0xC3};
        memcpy(im.data() + 0x800, unopt, sizeof unopt);
        memcpy(im.data() + 0x820, bare, sizeof bare);
        memcpy(im.data() + 0x840, zero, sizeof zero);
        const uint8_t framed[20] = {0x40, 0x55, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0xEA, 0xB8, 0x01, 0x00, 0x00, 0x00, 0x48, 0x83, 0xC4, 0x20, 0x5D, 0xC3};
        const uint8_t unbalanced[20] = {0x40, 0x55, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0xEA, 0xB8, 0x01, 0x00, 0x00, 0x00, 0x48, 0x83, 0xC4, 0x28, 0x5D, 0xC3};
        memcpy(im.data() + 0x860, framed, sizeof framed);
        memcpy(im.data() + 0x880, unbalanced, sizeof unbalanced);
        const size_t z = PutUnwind(im, 0x900, 1);
        Put32(im, z, 0x500);
        Put32(im, z + 4, 3);
        const uint32_t fr[3][4] = {{0x200, 0x210, 0x800, 0x210}, {0x210, 0x220, 0x820, 0x220}, {0x220, 0x230, 0x840, 0x230}};
        for (int i = 0; i < 3; ++i)
            for (int k = 0; k < 4; ++k) Put32(im, z + 8 + (size_t)i * 16 + (size_t)k * 4, fr[i][k]);
    }
    const uint32_t known[2] = {0x510, 0x500}, other[1] = {0x600};
    {
        uint32_t handler = 0, data = 0;
        CHECK(HandlerOf(im.data(), im.size(), 0x100, &handler, &data) && handler == 0x500 && data == 0x10C);
        CHECK(HandlerOf(im.data(), im.size(), 0x300, &handler, &data) && handler == 0x500);   // through the chain
        CHECK(!HandlerOf(im.data(), im.size(), 0x480, &handler, &data));
        CHECK(!HandlerOf(im.data(), im.size(), 0xFFE, &handler, &data));   // past the image
    }
    CHECK(Guarded(im.data(), im.size(), 0x100, 0x200, known, 2));   // the range's first byte
    CHECK(Guarded(im.data(), im.size(), 0x100, 0x21F, known, 2));
    CHECK(!Guarded(im.data(), im.size(), 0x100, 0x220, known, 2));  // its end is outside
    CHECK(!Guarded(im.data(), im.size(), 0x100, 0x250, known, 2));  // a __finally catches nothing
    CHECK(!Guarded(im.data(), im.size(), 0x100, 0x280, known, 2));  // a filter may say no: not counted as ours
    CHECK(!Guarded(im.data(), im.size(), 0x100, 0x210, other, 1));  // another handler (a C++ one): not a scope table
    CHECK(Guarded(im.data(), im.size(), 0x100, 0x210, nullptr, 0)); // handlers not known: the table's sense alone
    CHECK(Guarded(im.data(), im.size(), 0x300, 0x210, known, 2));   // a chained part of the function
    CHECK(!Guarded(im.data(), im.size(), 0x400, 0x210, nullptr, 0)); // a C++ function's data
    CHECK(!Guarded(im.data(), im.size(), 0x480, 0x210, nullptr, 0)); // no handler
    CHECK(!Guarded(im.data(), im.size(), 0x600, 0x250, nullptr, 0)); // begin > end
    CHECK(!Guarded(nullptr, 0, 0x100, 0x210, nullptr, 0));
    CHECK(ReturnsOne(im.data(), im.size(), 0x800) && ReturnsOne(im.data(), im.size(), 0x820));
    CHECK(ReturnsOne(im.data(), im.size(), 0x860) && !ReturnsOne(im.data(), im.size(), 0x880));   // with a frame (MSVC 19.50); its rsp not given back the same: no
    CHECK(!ReturnsOne(im.data(), im.size(), 0x840) && !ReturnsOne(im.data(), im.size(), 0x700) && !ReturnsOne(im.data(), im.size(), 0xFF8));
    CHECK(Guarded(im.data(), im.size(), 0x900, 0x205, known, 2));   // the unoptimized function's funclet
    CHECK(Guarded(im.data(), im.size(), 0x900, 0x215, known, 2));   // the bare one
    CHECK(!Guarded(im.data(), im.size(), 0x900, 0x225, known, 2));  // a filter that returns 0

    // ---- a C++ exception's type ---------------------------------------------------------------------------------------------------------
    {
        Mem m{0x7FF600000000ull, std::vector<uint8_t>(0x400, 0)};
        const uint64_t base = m.base, throwInfo = base + 0x40, object = base + 0x200;
        MemPut32(m, throwInfo + 12, 0x80);   // the CatchableTypeArray
        MemPut32(m, base + 0x80, 2);
        MemPut32(m, base + 0x84, 0xA0);
        MemPut32(m, base + 0x88, 0xC0);
        MemPut32(m, base + 0xA0 + 4, 0x100);   // each CatchableType's TypeDescriptor
        MemPut32(m, base + 0xC0 + 4, 0x140);
        MemPutStr(m, base + 0x100 + 16, ".?AVruntime_error@std@@");
        MemPutStr(m, base + 0x140 + 16, ".?AVexception@std@@");
        MemPut64(m, object + 8, base + 0x300);
        MemPutStr(m, base + 0x300, "map/at: key not found");
        const uint64_t info[4] = {0x19930520u, object, throwInfo, base};
        char names[3][96];
        const int got = CxxNames(info, 4, &ReadMem, &m, names, 3);
        CHECK(got == 2);
        CHECK(got >= 1 && !strcmp(names[0], ".?AVruntime_error@std@@"));
        char what[64];
        CHECK(CxxWhat(object, names, got, &ReadMem, &m, what, sizeof what) && !strcmp(what, "map/at: key not found"));
        CHECK(!CxxWhat(object, names, 1, &ReadMem, &m, what, sizeof what));   // runtime_error alone named: not read
        char small[8];
        CHECK(CxxWhat(object, names, got, &ReadMem, &m, small, sizeof small) && !strcmp(small, "map/at:"));   // cut to fit
        CHECK(CxxNames(info, 3, &ReadMem, &m, names, 3) == 0);   // too few parameters
        const uint64_t notMsvc[4] = {0x12345678u, object, throwInfo, base};
        CHECK(CxxNames(notMsvc, 4, &ReadMem, &m, names, 3) == 0);
        const uint64_t gone[4] = {0x19930520u, object, base + 0x10000, base};   // the throw info not readable
        CHECK(CxxNames(gone, 4, &ReadMem, &m, names, 3) == 0);
        CHECK(CxxNames(info, 4, &ReadMem, &m, names, 1) == 1);   // `most`
    }
    {
        char out[64];
        Undecorate(".?AVruntime_error@std@@", out, sizeof out);
        CHECK(!strcmp(out, "std::runtime_error"));
        Undecorate(".?AUpoint@@", out, sizeof out);
        CHECK(!strcmp(out, "point"));
        Undecorate(".?AVfilesystem_error@filesystem@std@@", out, sizeof out);
        CHECK(!strcmp(out, "std::filesystem::filesystem_error"));
        Undecorate(".?AV?$basic_string@DU?$char_traits@D@std@@@std@@", out, sizeof out);   // a template: as it is
        CHECK(!strncmp(out, ".?AV?$basic_string", 18));
        Undecorate("int", out, sizeof out);
        CHECK(!strcmp(out, "int"));
        char tiny[6];
        Undecorate(".?AVruntime_error@std@@", tiny, sizeof tiny);
        CHECK(!strcmp(tiny, "std::"));
        Undecorate(nullptr, out, sizeof out);
        CHECK(out[0] == 0);
    }

    std::printf("%s: %d checks, %d failed\n", g_fail ? "FAIL" : "ok", g_n, g_fail);
    return g_fail ? 1 : 0;
}
