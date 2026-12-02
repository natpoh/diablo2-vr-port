// cleanroom/sigscan/foreign_hook.h: an entry another hooked before us, and the hook's tries.
// The live bytes are the ones read from D2RLoader 1.4.0-beta's game image on 2026-12-02 (the UI
// dispatch, RVA 0x843D90, image at 0x140000000): E9 to a relay below the image, then the function's own.
//
//   foreign_hook_test

#include "../sigscan/foreign_hook.h"

#include <cstdio>
#include <cstring>

namespace {

int g_fails = 0, g_checks = 0;
#define EXPECT(c)                                         \
    do {                                                  \
        ++g_checks;                                       \
        if (!(c)) {                                       \
            ++g_fails;                                    \
            std::printf("  FAIL line %d: %s\n", __LINE__, #c); \
        }                                                 \
    } while (0)

using namespace d2rsig::foreign;

constexpr uint64_t kBase = 0x140000000ull, kEnd = kBase + 0x64A5000ull, kAt = kBase + 0x843D90ull;
// what 3.3.93787 under D2RLoader 1.3.1 has there (vr/panel_input.cpp kSigUiDispatch)
const uint8_t kExpected[16] = {0x40, 0x53, 0x56, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x4C, 0x89, 0x7C, 0x24, 0x58, 0x4C, 0x8B, 0xF9};
// what D2RLoader 1.4.0-beta has there: jmp 0x13FFF09D6 (its relay: FF 25 into D2RCore.dll), then the function's own bytes
const uint8_t kLoader14[16] = {0xE9, 0x41, 0xCC, 0x7A, 0xFF, 0x83, 0xEC, 0x20, 0x4C, 0x89, 0x7C, 0x24, 0x58, 0x4C, 0x8B, 0xF9};

void TestClassify() {
    EXPECT(Classify(kExpected, kExpected, nullptr, 16, kAt, kBase, kEnd) == Entry::Expected);
    EXPECT(Classify(kLoader14, kExpected, nullptr, 16, kAt, kBase, kEnd) == Entry::JumpsOut);
    // the relay really is below the image: the jump's target
    int32_t rel = 0;
    std::memcpy(&rel, kLoader14 + 1, 4);
    EXPECT(static_cast<uint64_t>(static_cast<int64_t>(kAt) + 5 + rel) == 0x13FFF09D6ull);

    // a jump inside the image is the game's own code (a thunk, a tail call): not someone's hook
    uint8_t inside[16];
    std::memcpy(inside, kLoader14, 16);
    const int32_t back = -0x1000;   // 4 KB back: still in the image
    std::memcpy(inside + 1, &back, 4);
    EXPECT(Classify(inside, kExpected, nullptr, 16, kAt, kBase, kEnd) == Entry::Other);

    // the jump out, but the bytes after it are not the function's: other code behind a hook
    uint8_t wrongTail[16];
    std::memcpy(wrongTail, kLoader14, 16);
    wrongTail[9] ^= 0xFF;
    EXPECT(Classify(wrongTail, kExpected, nullptr, 16, kAt, kBase, kEnd) == Entry::Other);

    // a mask leaves out the bytes that move with the code - after the jump as well
    uint8_t mask[16] = {};
    mask[9] = 1;
    EXPECT(Classify(wrongTail, kExpected, mask, 16, kAt, kBase, kEnd) == Entry::JumpsOut);

    // a short expectation proves nothing after the jump: never taken for the function
    EXPECT(Classify(kLoader14, kExpected, nullptr, 5 + kMinAfterJump - 1, kAt, kBase, kEnd) == Entry::Other);
    EXPECT(Classify(kLoader14, kExpected, nullptr, 5 + kMinAfterJump, kAt, kBase, kEnd) == Entry::JumpsOut);

    // CC padding or a patched entry: other code, as before
    uint8_t cc[16];
    std::memset(cc, 0xCC, 16);
    EXPECT(Classify(cc, kExpected, nullptr, 16, kAt, kBase, kEnd) == Entry::Other);

    // jmp [rip+0] with an absolute target out of the image (a 14-byte hook), the function's bytes after it
    uint8_t expected24[24], abs24[24];
    for (int k = 0; k < 24; ++k) expected24[k] = static_cast<uint8_t>(0x10 + k);
    std::memcpy(abs24, expected24, 24);
    abs24[0] = 0xFF;
    abs24[1] = 0x25;
    std::memset(abs24 + 2, 0, 4);
    const uint64_t far = 0x7FFA23F70000ull;
    std::memcpy(abs24 + 6, &far, 8);
    EXPECT(Classify(abs24, expected24, nullptr, 24, kAt, kBase, kEnd) == Entry::JumpsOut);
    const uint64_t in = kBase + 0x2000;
    std::memcpy(abs24 + 6, &in, 8);
    EXPECT(Classify(abs24, expected24, nullptr, 24, kAt, kBase, kEnd) == Entry::Other);
    std::memcpy(abs24 + 6, &far, 8);
    EXPECT(Classify(abs24, expected24, nullptr, 14 + kMinAfterJump - 1, kAt, kBase, kEnd) == Entry::Other);
}

void TestTries() {
    Tries t;
    EXPECT(MayTry(t));
    EXPECT(!Failed(t));   // 1
    EXPECT(MayTry(t));
    EXPECT(!Failed(t));   // 2
    EXPECT(Failed(t));    // 3: given up now - the one line
    EXPECT(!MayTry(t));
    EXPECT(!Failed(t));   // never told twice
    EXPECT(t.failed == kHookTries);
    Tries one;   // on top of another's hook: the loader's shared hook engine says no every time - one ask
    EXPECT(Failed(one, kHookTriesOverForeign) && !MayTry(one));
    EXPECT(kHookTriesOverForeign == 1 && kHookTries == 3);
}

}   // namespace

int main() {
    TestClassify();
    TestTries();
    std::printf(g_fails ? "foreign_hook_test: %d of %d FAILED\n" : "foreign_hook_test: all %d checks passed\n", g_fails ? g_fails : g_checks, g_checks);
    return g_fails ? 1 : 0;
}
