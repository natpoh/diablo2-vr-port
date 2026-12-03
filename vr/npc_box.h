// npc_box.h - [hud] npc_dialog_box_middle: the hook that places an NPC's talk box in the middle of the view while the stereo view is kept
// for it (vr/npc_box_place.h: why and where; vr/npc_box.cpp: the hook).
#pragma once

#include <cstdint>

namespace D2RL { struct PluginContext; }

namespace npcbox {

// Every frame (vrcam's tick): whether the box is placed now (npcview::BoxToMiddle) and where its middle goes: percent across, percent down.
void SetWanted(bool want, float acrossPct, float downPct);
// Once the key is on: the placement found and hooked (tried again while its code is still encrypted). uiSize: the client-size query's
// answer to the interface now (vrcam.cpp UiClientSizeNow: width | height << 32), called on the game's UI thread inside the hook.
void Install(const D2RL::PluginContext* ctx, uint64_t (*uiSize)());
bool Hooked();
// [hud] npc_dialog_box_depth: where the box was placed (uv l, t, r, b of the interface's picture) by a placement in the last 150 ms while
// wanted - the game places it every frame it is open. False: no box now.
bool PlacedUv(float uv[4]);

}  // namespace npcbox
