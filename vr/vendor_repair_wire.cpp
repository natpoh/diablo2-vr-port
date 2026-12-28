// vendor_repair_wire.cpp - the hook on the "Yes" of the vendor's "repair all?" window (vr/vendor_repair.h: what and why).
// No ini key: as the hover label's net (InstallLabelWidthGuard) it only acts where the game would crash.
#include "vrcam_headers.h"

#include <atomic>

#include "vendor_repair.h"
#include "vendor_repair_wire.h"

using namespace vrc;

namespace vendorrepair {
namespace {

AnswerFn g_yes = nullptr;
std::atomic<AnswerFn> g_no{nullptr};
std::atomic<const int32_t*> g_kind{nullptr};
std::atomic<uint32_t> g_mended{0};

// The game's draw thread, as every button of its windows.
bool HookYes(uint8_t how) {
    const int32_t* at = g_kind.load(std::memory_order_acquire);
    const AnswerFn no = g_no.load(std::memory_order_acquire);
    const int32_t kind = at && no ? *at : (int32_t)kRepair;
    bool mended = false;
    const bool r = Yes(how, kind, g_yes, no, &mended);
    if (mended)
        LogF("vrcam: vendor - \"repair all\" answered Yes with another deal pending (kind %d, not the repair's %d): the game would crash on it - "
            "the window is closed as by No, nothing bought or repaired (%u this run)", kind, (int)kRepair, g_mended.fetch_add(1) + 1);
    return r;
}

}   // namespace

void Install() {
    static bool in = false, failed = false;
    if (in || failed) return;
    for (uint64_t rva : {RVA_YES, RVA_NO, RVA_KIND})
        if (d2rsig::NotInBuild(rva)) {
            failed = true;
            Log("vrcam: vendor - the \"repair all\" window's code is not in this build as known: no net under its Yes");
            return;
        }
    const uintptr_t no = d2rsig::Addr(RVA_NO), kind = d2rsig::Addr(RVA_KIND);
    if (!no || !kind || !d2rsig::Addr(RVA_YES)) return;   // (its code may still be encrypted: asked again)
    if (d2rsig::Check(RVA_NO, kSigNo, sizeof kSigNo)) {
        g_no.store(reinterpret_cast<AnswerFn>(no), std::memory_order_release);
        g_kind.store(reinterpret_cast<const int32_t*>(kind), std::memory_order_release);
        in = d2rsig::Hook(RVA_YES, kSigYes, sizeof kSigYes, (void*)&HookYes, (void**)&g_yes);
    }
    if (!in) failed = true;
    Log(in ? "vrcam: vendor - the \"repair all\" window is watched: Yes with another deal pending closes it, not the game"
           : "vrcam: vendor - the \"repair all\" window's Yes could not be hooked: no net under it");
}

}   // namespace vendorrepair
