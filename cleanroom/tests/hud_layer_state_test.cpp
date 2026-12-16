// [hud] layer_state_kept (vr/hud/layer_state.h): the game's interface layer followed through its barriers on the list that draws it - bound, a
// render target; moved to PIXEL_SHADER_RESOURCE by the game before the next target (as the D3D12 debug layer saw on Serg's PC, 2026-12-16):
// ours moves it to a render target and back; another resource's barriers change nothing; a split barrier begun leaves it alone until it ends;
// unticked: as before (nothing around).
#include "hud/layer_state.h"

#include <cstdio>

static int g_fail = 0;
static void Check(bool ok, const char* what) {
    std::printf("%s: %s\n", ok ? "ok" : "FAIL", what);
    if (!ok) ++g_fail;
}

using namespace layerstate;

int main() {
    constexpr uint64_t kLayer = 0x19831CCF0ull, kOther = 0x1234ull;
    constexpr uint32_t kPsr = 0x80, kCopySrc = 0x800;

    State s;   // bound as a render target
    Check(s.state == kRenderTarget && !s.splitOpen, "a layer just bound is a render target");
    Check(Around(true, s) == Wrap::kNone, "still a render target: nothing around ours");

    Follow(s, kLayer, Transition{kOther, kPsr});
    Check(s.state == kRenderTarget, "another resource's barrier changes nothing");

    Follow(s, kLayer, Transition{kLayer, kPsr});
    Check(s.state == kPsr, "the game moved the layer to PIXEL_SHADER_RESOURCE");
    Check(Around(true, s) == Wrap::kAround, "ours moves it to a render target first, and back after");
    Check(Around(false, s) == Wrap::kNone, "unticked: as before, nothing around");

    Follow(s, kLayer, Transition{kLayer, kRenderTarget});
    Check(Around(true, s) == Wrap::kNone, "moved back to a render target by the game: nothing around");

    Follow(s, kLayer, Transition{kLayer, kCopySrc, true, false});
    Check(s.splitOpen && Around(true, s) == Wrap::kSkip, "a split barrier begun: ours leaves the layer alone");
    Follow(s, kLayer, Transition{kLayer, kCopySrc, false, true});
    Check(!s.splitOpen && s.state == kCopySrc && Around(true, s) == Wrap::kAround, "the split ended: its state, ours around it");

    State z;
    Follow(z, 0, Transition{0, kPsr});
    Check(z.state == kRenderTarget, "no layer known: nothing followed");

    std::printf(g_fail ? "%d FAILED\n" : "all passed\n", g_fail);
    return g_fail ? 1 : 0;
}
