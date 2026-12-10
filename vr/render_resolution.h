#pragma once
// [render] vr_resolution: the render size the headset is given, apart from the monitor's window.
// The plan: the session notes' "vr-resolution". The pieces: vr_resolution.h (sizes, when to ask),
// render_window.h (the game's window). Idea and shape after bearstonem/d2r-pcvr (MIT, steamvr/render_resolution.*).

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include "vr_resolution.h"

namespace vrres {

void SetLogger(void (*log)(const char*));

// vrcam, once its window procedure is the game window's: the window a size may be asked for.
void Attach(HWND window);
// vrcam's window procedure, first thing. True: the message is done (`result`); false: go on with it (`l` may be changed).
bool Handle(HWND window, UINT message, WPARAM w, LPARAM& l, WNDPROC original, LRESULT& result);

// vrcam, a few times a second: the hero has stood in a world long enough (the game died when its screen grew while it
// built one, so a size is asked for only then; once asked it stays through the menus).
void SetHeroReady(bool ready);
// [render] menu_wide (vr_resolution.h MenuWide): vrcam, a few times a second - the game's menus' scene (its frontend biome) has stood
// a while, no hero in a world.
void SetFrontendReady(bool ready);
// vrcam: ReShade drives the game's present (not [render] no_reshade) - [render] menu_wide stands down (vr_resolution.h MenuWideApplies).
void SetReShade(bool on);

// xr.cpp, every present on the draw thread: the headset's session (`running`), what the runtime holds (`recommended`,
// `maximum`: 0 = unknown), the size of the game's output now and [render] vr_resolution / vr_resolution_px (render_size.h);
// `menuWide` [render] menu_wide.
void Update(HWND window, bool running, Size recommended, Size maximum, Size output, const rendersize::Pick& pick, bool menuWide);

// xr.cpp (the draw thread): the runtime made - or refused - swapchains of this size. A refused render size falls back to the
// last one the runtime took (the window's own size when there was none), told once.
void SwapchainMade(uint32_t width, uint32_t height, bool ok);

// gamestate.cpp (the UI thread): the game's own graphics Apply.
void OptionsApplied();
// xr.cpp: the session is gone (or the game is closing) - the window's own size back.
void SessionEnded();

// [render] vr_resolution_ui: vrcam's hook on the game's own client-size query asks here what to answer `asker` (vr_resolution.h
// CanvasAnswer: the interface a 16:9 band of the game's picture, the cursor clamp the whole picture, while a size is in force;
// `native` is the query's own answer, `on` the ini key). Any thread.
uint64_t ClientSizeAnswer(Asker asker, uint64_t native, bool on);
// The hook went in after a size was already in force: the game is told it once more, so its interface is laid out again.
void ClientSizeReflow();
// [render] ui_band_16x9 (live): the interface a 16:9 band at the picture's top (vr_resolution.h UiCanvas); a change lays it out again (ClientSizeReflow).
void SetUiBand(bool on);
// [render] ui_band_16x9: 0 never, 1 always, 2 only while the inventory is open (UiBandTick, every frame on the draw thread: the band follows it).
void SetUiBandMode(int mode);
// [frontend] / [campfire]: the band reaches the game's layout without a render size in force too (the menu scene round you)
void SetBandWithoutSize(bool on);
// [frontend] scene_3d: the menu scenes asked the size picked as soon as they have stood a while (as in a game); a render size in force now
void SetMenusAtPickedSize(bool on);
bool RenderSizeInForce();
// The size requests sent again because the game's window procedure did not answer one (render_window.h Request) - hud/window.cpp CheckOurWndProc.
uint32_t SizeUnanswered();
// Our window procedure went in again: the size in force asked for anew (a request stuck in flight dropped, the retries begun again).
void AskAgain();
// [frontend] band_all: while the main menu is laid out in the 16:9 band, the client-size query's interface <-> client helpers answered the band too
void SetBandForHelpers(bool on);
bool BandForHelpers();
void UiBandTick(bool inventoryOpen);
// [render] ui_band_corner_icons (xr.cpp, the laser on the icons over a menu's panel): `mode` in force at once, held over the ini's older value until the
// ini says it too (5 s at most: the write failed) - the next UiBandTick lays the interface out for it.
void PickUiBandMode(int mode);
// The mode in force (0, 1, 2): which icon is lit.
int UiBandMode();
// The interface is laid out in the 16:9 band now (xr.cpp HangPanel: the menu's panel lowered so the band, not the canvas, is centred where it hangs).
bool UiBandActive();

// [render] vram_guard (vr/vram_guard.h; live, off = as before): xr.cpp's ini read. Off clears a cap it made (the size picked again).
void SetVramGuard(bool on);
bool VramGuardOn();
// [render] vram_guard_early and vram_guard_game_scale (vr/vram_guard.h, live, off = as before): xr.cpp's ini read.
// [render] vram_guard_small_floor and vram_guard_precheck too (vram_guard.h Floor, PreCap).
void SetVramGuardOptions(bool early, bool gameScale, bool smallFloor, bool precheck);
// The 10 s line's thread (vr/render/effects/effects.cpp), every vramguard::kSampleMs while the guard is on: the process's video memory use
// and its budget (bytes, the local segment, QueryVideoMemoryInfo). Over the budget a few readings in a row with a size of ours in force: the
// render size lowered a step (or more), logged. dedicatedBytes: the game's graphics card's own memory (0 not known) - [render] vram_guard_early
// judges a card under 7 GiB at 90 % of the budget. Returns > 0 when the game's own Resolution Scale must go down ([render] vram_guard_game_scale,
// no size of ours in force): the share of a side the pixels must shrink to (vramguard::ScaleTarget) - the caller hands it to the game's setter.
double VramSample(uint64_t usage, uint64_t budget, uint64_t dedicatedBytes);
// The cap on the render size's long side the guard holds now (0 = none). Any thread.
uint32_t VramCap();

// A size is in force (asked for; the game may still be taking it) - the depth pick must not take a shadow map for the picture.
bool Active();
// The size in force ({} = none): [render] apply_keep_size (vr/apply_keep_size.h). Any thread.
Size InForce();
// The game's pixel space for this window while a size is in force (the window's real client area is another size).
bool GameSize(HWND window, Size* out);

}  // namespace vrres
