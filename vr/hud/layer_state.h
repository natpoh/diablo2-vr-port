// vr/hud/layer_state.h - [hud] layer_state_kept: the state the game's own barriers left its interface layer in, on the list that draws it.
//
// The D3D12 debug layer (Serg's run 2026-12-16, [debug] d3d12_validation=1) said, every frame: "ResourceBarrier: Before state (RENDER_TARGET)
// of resource 'Offscreen UI' ... does not match with the state (PIXEL_SHADER_RESOURCE) specified in the previous call to ResourceBarrier", and
// at the next frame's "Initial Setup" the game's own barrier did not match either. vr/hud.cpp works on the layer (its copies for FlatVR, the
// wrists, the labels and the fog's mask; its clears) when the list binds another target - and by then the game has already moved the layer to
// PIXEL_SHADER_RESOURCE. Ours took it for a render target and left it one: the game then read it in a state it did not know.
//
// On (1): the game's barriers on the layer are followed per list; where the game left it in another state, ours moves it to RENDER_TARGET
// before that work and back to the game's state after. 0 = as before (taken for a render target, left one).
//
// Pure: tested in cleanroom/tests/hud_layer_state_test.cpp.
#pragma once

#include <cstdint>

namespace layerstate {

constexpr uint32_t kRenderTarget = 0x4;   // D3D12_RESOURCE_STATE_RENDER_TARGET (ReShade's resource_usage::render_target has the same value)

// One of the game's transitions as recorded on a list (D3D12_RESOURCE_BARRIER's transition, flattened)
struct Transition {
    uint64_t res = 0;
    uint32_t after = 0;
    bool beginOnly = false;   // D3D12_RESOURCE_BARRIER_FLAG_BEGIN_ONLY: the transition begun, the resource unusable until its end
    bool endOnly = false;     // D3D12_RESOURCE_BARRIER_FLAG_END_ONLY
};

// The layer on one list: bound as a render target, so a render target until a barrier of the game's says otherwise
struct State {
    uint32_t state = kRenderTarget;
    bool splitOpen = false;   // a split barrier begun and not ended: nothing of ours may touch it
};

inline void Follow(State& s, uint64_t layer, const Transition& t) {
    if (!layer || t.res != layer) return;
    if (t.beginOnly) { s.splitOpen = true; return; }
    s.splitOpen = false;
    s.state = t.after;
}

// What ours does around its work on the layer: move it to a render target first (and back after), work on it as it is, or not at all
enum class Wrap { kNone, kAround, kSkip };

inline Wrap Around(bool on, const State& s) {
    if (!on) return Wrap::kNone;               // (as before: taken for a render target)
    if (s.splitOpen) return Wrap::kSkip;       // (in the middle of the game's own transition)
    return s.state == kRenderTarget ? Wrap::kNone : Wrap::kAround;
}

}  // namespace layerstate
