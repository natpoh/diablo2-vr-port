#pragma once
// vendor_repair.h - "Yes" in the vendor's "repair all?" window when the deal behind it is no longer the repair: the game's own crash, closed.
//
// The game keeps one pending deal for the vendor's panel (npcmenu.cpp): its kind, its item, its price. "Repair all" (0x10D160 with its "all" flag)
// makes it a repair with no item and opens the RepairAllConfirmation window. A buy asked while that window is open (the same 0x10D160, from the
// vendor's grid: in VR the pad and the pointer work side by side, so an A press can reach the grid past the window) writes its own kind over it and
// opens nothing. "Yes" (0x111070) then goes on with "all" - no item - in the BUY branch, which reads the item: D2R+0x11225A reading 0.
// Crash reports 277 (0.205.0) and 547 (0.233.6).
//
// So: "Yes" with anything but a repair pending is answered as the window's "No" (0x110740): the window closes, nothing is bought, sold or sent, and
// the player asks for the repair again. With a repair pending the game's own "Yes" runs untouched. 0x111070 is this window's "Yes" only (one
// reference in the game's code: vendor_repair_test checks it against the snapshot).
//
// The decision is here, tested by tools/vendor_repair_test.cpp; the hook is vr/vendor_repair_wire.cpp.
#include <cstdint>

namespace vendorrepair {

constexpr uint64_t RVA_YES = 0x111070;      // the window's "Yes" (how: cl) -> al = 1, hooked
constexpr uint64_t RVA_NO = 0x110740;       // the window's "No" (how: cl) -> al = 1, called
constexpr uint64_t RVA_KIND = 0x2A48768;    // int32: the pending deal's kind, read only

// push rbx; sub rsp, 20h; movzx ebx, cl
constexpr uint8_t kSigYes[9] = {0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x0F, 0xB6, 0xD9};
// mov [rsp+18h], rbx; push rbp; lea rbp, [rsp-220h]; sub rsp, 320h
constexpr uint8_t kSigNo[21] = {0x48, 0x89, 0x5C, 0x24, 0x18, 0x55, 0x48, 0x8D, 0xAC, 0x24, 0xE0, 0xFD, 0xFF, 0xFF, 0x48, 0x81, 0xEC, 0x20, 0x03, 0x00, 0x00};

enum Kind : int32_t { kBuy = 1, kSell = 2, kRepair = 3 };   // (4 and 5: the game's others)

using AnswerFn = bool (*)(uint8_t how);

// The window's "Yes" with `kind` pending: the game's own while it is the repair, else its "No". *mended: answered as "No".
inline bool Yes(uint8_t how, int32_t kind, AnswerFn yes, AnswerFn no, bool* mended) {
    *mended = kind != kRepair;
    return *mended ? no(how) : yes(how);
}

}   // namespace vendorrepair
