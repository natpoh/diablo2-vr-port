// npc_box_place.h - [hud] npc_dialog_box_middle: an NPC's talk box (Talk / Trade / Cancel) placed in the middle of the view while the stereo
// view is kept for it ([hud] npc_dialog_keep_view, vr/npc_dialog_view.h). Pure: where the box goes; the hook is vr/npc_box.cpp
// (cleanroom/tests/npc_box_place_test.cpp).
//
// Why it sat so high (martin039383 on 0.228.0, Serg 2026-12-03 in VR F3 at Charsi: "the dialogue is displayed so high up that you can
// barely see anything"). The game hangs the box over the NPC by the flat game's own picture: NpcDialogPanel (data\global\ui\Layouts\
// NpcDialogPanelHD.json: rect 0 x 0, verticalOffset 20) keeps the NPC's point on the classic screen, taken when the talk opens, and its
// placement (0x2BC740 in 3.3.93787) turns it into the HD screen, lifts it by verticalOffset, centres the box on it across, and clamps it
// to the screen. In the flat game the hero stands in the screen's middle, so the box sits over the NPC near him - in the upper third.
// In VR F1 - F3 the interface is laid over each eye's picture as it is, but the eyes look elsewhere: in F3 the hero stands on the floor
// far below the view's middle (behind the toolbar when you look ahead) - the box stayed in the upper third of the view over the sky,
// over nothing.
//
// What this does: after the game's own placement, the box is placed again by the game's own call (the widget's SetPosition) with its
// middle npc_dialog_box_x percent across the screen and npc_dialog_box_y percent down it (50 / 50: the screen's middle; Serg 2026-12-04:
// two plain shift sliders, "and I'll set it myself"), kept on the screen as the game's clamp keeps it. The game draws it there and takes
// its clicks there - the mouse, the laser and the pad alike; nothing else of the game's is changed. Live: while the box is open the game
// places it every frame (its update, 0x2BBCB0, calls the placement while panel+0x239 is set), and each time it is placed again here.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace npcbox {

constexpr float kPctDefault = 50.0f;           // [hud] npc_dialog_box_x / npc_dialog_box_y: the box's middle, percent across / down the screen
constexpr float kPctMin = 0.0f, kPctMax = 100.0f;   // the whole screen (the box itself is kept on it by the clamp)

inline float ClampPct(float pct) { return std::isfinite(pct) ? std::clamp(pct, kPctMin, kPctMax) : kPctDefault; }

// rect: the box as the game laid it (x, y, width, height in the layout's units: the widget's GetRect). screenW, screenH: the picture the
// interface is laid out on (pixels: the client-size query's answer to the interface, [render] vr_resolution_ui's canvas - not the
// window, which may be smaller); scale: the interface's (UiScale, pixels a layout unit); offX, offY: the interface root's offset (pixels),
// which the game's placement takes off a screen point before it divides by the scale (0x8462A0) - a point P of the screen is (P - off) / scale.
// out: the WHOLE rect the widget's SetPosition is given (x, y, width, height: that call copies all four into the widget - it is a
// set-rect; the game's placement hands it its GetRect with x, y changed): x, y the box's top left (layout units) with its middle at the
// screen acrossPct across and downPct down, clamped as the game clamps it (x into 0 .. the screen's width in units less the box's, the
// same down) and into the picture seen (the root's offset taken off); width, height the box's own, unchanged. False: nothing sane to place (the game's place kept).
//
// 0.228.2 (Serg 2026-12-04, "she moved to the left"): the hook handed SetPosition x, y only - its width and height were read from the
// hook's stack next to them (the screen's width in units less the box's, and 0): the box's rect became 985, 958, 2509 x 0. The next
// frame the game placed that rect over Akara again (x = her point less half of 2509, clamped into 0 .. 191; y the game's own) and, its
// height 0, it was not placed again: the box was drawn at 62, 407 layout units = 236, 481 px of 1920 - left and as high as before (and
// the height slider of then did nothing: the box was never placed again).
inline bool Place(const int32_t rect[4], int32_t screenW, int32_t screenH, float scale, float acrossPct, float downPct, int32_t out[4],
                  int32_t offX = 0, int32_t offY = 0) {
    if (!rect || !out || screenW <= 0 || screenH <= 0 || !(std::isfinite(scale) && scale > 0.01f && scale < 100.0f)) return false;
    const int32_t w = rect[2], h = rect[3];
    if (w <= 0 || h <= 0) return false;
    // the screen in layout units, truncated as the game's clamp does (cvttss2si of the pixels over the scale)
    const int32_t sw = static_cast<int32_t>(static_cast<float>(screenW) / scale), sh = static_cast<int32_t>(static_cast<float>(screenH) / scale);
    const float x = (ClampPct(acrossPct) / 100.0f * static_cast<float>(screenW) - static_cast<float>(offX)) / scale - 0.5f * static_cast<float>(w);
    const float y = (ClampPct(downPct) / 100.0f * static_cast<float>(screenH) - static_cast<float>(offY)) / scale - 0.5f * static_cast<float>(h);
    // kept on the screen: inside the game's clamp (0 .. the screen in units less the box) AND inside the picture seen - the root's offset
    // moves the picture's far edges to (screen - off) / scale and its near ones to -off / scale (the game's clamp alone let a box at 100 %
    // hang half over the right edge with a root offset)
    auto keep = [](float v, int32_t screen, int32_t off, float sc, int32_t units, int32_t size) {
        const int32_t lo = std::max(0, static_cast<int32_t>(std::ceil(-static_cast<float>(off) / sc)));
        const int32_t hi = std::max(lo, std::min(units, static_cast<int32_t>((static_cast<float>(screen) - static_cast<float>(off)) / sc)) - size);
        return std::clamp(static_cast<int32_t>(std::lround(v)), lo, hi);
    };
    out[0] = keep(x, screenW, offX, scale, sw, w);
    out[1] = keep(y, screenH, offY, scale, sh, h);
    out[2] = w;
    out[3] = h;
    return true;
}

// [hud] npc_dialog_box_depth - the box nearer or farther in stereo (Serg 2026-12-04 on 0.228.3: "the box is in the middle but too close,
// push it further away, add a distance slider"). What sets its depth now: nothing of its own - the game draws it into its interface layer,
// and in VR F1 - F3 that layer lies on both eyes' pictures at the same pixels (centred eyes: the same direction in both), so the box has no
// disparity at all: optically at infinity, the sky's depth, over a world that is nearer. Moved: as the toolbar is ([hud_*] bar_near): the box
// cut out of the layer (vr/hud.cpp CutTalkBox) and drawn back by D2R_DepthFog.fx (GameTalk*) moved apart per eye - + nearer, - farther,
// in the toolbar's units (0.005 of the picture's width each eye a step). Only the box: the toolbar, the map and the rest stay as they are.
// 0: nothing cut, as before. The game's widget stays where it is: the mouse, the laser and the pad click it as before (the two eyes' pictures
// of it move apart by the same amount each way, so where it is seen between them is unchanged).
constexpr float kDepthDefault = 0.0f, kDepthMin = -10.0f, kDepthMax = 10.0f;
inline float ClampDepth(float d) { return std::isfinite(d) ? std::clamp(d, kDepthMin, kDepthMax) : kDepthDefault; }
// The effect's shift (uv each eye, + nearer) for a slider's value; 0 within 0.01 (nothing to cut).
inline float DepthShiftUv(float d) { const float c = ClampDepth(d); return std::fabs(c) > 0.01f ? 0.005f * c : 0.0f; }

// The box's rect (layout units, as SetPosition got it) on the picture the interface is laid out on: uv l, t, r, b (a point P of the screen
// is P = units * scale + off, Place's mapping turned round). False: nothing sane.
inline bool BoxUv(const int32_t rect[4], int32_t screenW, int32_t screenH, float scale, int32_t offX, int32_t offY, float uv[4]) {
    if (!rect || !uv || screenW <= 0 || screenH <= 0 || !(std::isfinite(scale) && scale > 0.01f && scale < 100.0f) || rect[2] <= 0 || rect[3] <= 0)
        return false;
    uv[0] = (static_cast<float>(rect[0]) * scale + static_cast<float>(offX)) / static_cast<float>(screenW);
    uv[1] = (static_cast<float>(rect[1]) * scale + static_cast<float>(offY)) / static_cast<float>(screenH);
    uv[2] = (static_cast<float>(rect[0] + rect[2]) * scale + static_cast<float>(offX)) / static_cast<float>(screenW);
    uv[3] = (static_cast<float>(rect[1] + rect[3]) * scale + static_cast<float>(offY)) / static_cast<float>(screenH);
    return uv[2] > 0.0f && uv[3] > 0.0f && uv[0] < 1.0f && uv[1] < 1.0f;
}
// The pixels of a w x h layer to cut for a box at uv: grown by `margin` px each way (its frame's soft edge), whole pixels, kept in the layer.
// out: l, t, r, b. False: nothing left.
inline bool CutRectPx(const float uv[4], uint32_t w, uint32_t h, int32_t margin, int32_t out[4]) {
    if (!uv || !out || !w || !h) return false;
    const float W = static_cast<float>(w), H = static_cast<float>(h);
    out[0] = std::clamp(static_cast<int32_t>(std::floor(uv[0] * W)) - margin, 0, static_cast<int32_t>(w));
    out[1] = std::clamp(static_cast<int32_t>(std::floor(uv[1] * H)) - margin, 0, static_cast<int32_t>(h));
    out[2] = std::clamp(static_cast<int32_t>(std::ceil(uv[2] * W)) + margin, 0, static_cast<int32_t>(w));
    out[3] = std::clamp(static_cast<int32_t>(std::ceil(uv[3] * H)) + margin, 0, static_cast<int32_t>(h));
    return out[2] > out[0] && out[3] > out[1];
}

// NpcDialogPanel's placement in 3.3.93787 (game_sigs.h "NpcBoxPlace") and the bytes it starts with there: mov [rsp+8], rbx;
// mov [rsp+10h], rsi; mov [rsp+18h], rdi; push rbp; mov rbp, rsp; sub rsp, 50h; lea rdx, [rbp-30h]; movaps [rsp+40h], xmm6; mov rbx, rcx -
// then the GetRect call (kGetRectAt[0])
constexpr uint64_t kPlaceRva = 0x2BC740;
constexpr uint8_t kSigPlace[35] = {0x48,0x89,0x5C,0x24,0x08,0x48,0x89,0x74,0x24,0x10,0x48,0x89,0x7C,0x24,0x18,0x55,0x48,0x8B,0xEC,
                                   0x48,0x83,0xEC,0x50,0x48,0x8D,0x55,0xD0,0x0F,0x29,0x74,0x24,0x40,0x48,0x8B,0xD9};
// The calls the placement makes, at their offsets from its start in 3.3.93787 (each an E8 call): read there to find the game's own
// functions, each checked against its twin call. Another build that moved any of them: the feature stays off (the game's place).
constexpr uint32_t kGetRectAt[2] = {0x23, 0x111};          // Widget::GetRect(widget, int32_t out[4])
constexpr uint32_t kSetPosAt[2] = {0xD3, 0x149};           // Widget::SetPosition(widget, const int32_t rect[4]): copies x, y, w, h
constexpr uint32_t kUiScaleAt[4] = {0x7A, 0x92, 0xE4, 0xFD};   // the interface's scale (float)
constexpr uint32_t kRootOffAt = 0x5F;                      // the interface root's offset (pixels: x | y << 32)
constexpr uint32_t kPlaceSize = 0x168;                     // the placement's length (0x2BC740 .. 0x2BC8A7)

}  // namespace npcbox
