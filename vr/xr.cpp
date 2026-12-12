// Native OpenXR, see xr.h and docs/plan_native_openxr.md.
//
// The loader is Khronos' (OpenXR-SDK, Apache-2.0), linked in statically. The session
// runs on the game's own D3D12 device and direct queue; each eye's picture is copied
// out of the back buffer into a swapchain image where FlatVR's add-on takes it today
// (vrcam's replay: the left eye at the hold, the right one before its present), and
// one xrEndFrame a pair hands both to the runtime with the poses they were drawn for.

#define WIN32_LEAN_AND_MEAN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <d3d12.h>
#include <dxgi1_4.h>
#include <psapi.h>
#include <d3dcompiler.h>
#include <sddl.h>
#pragma comment(lib, "advapi32.lib")

#define XR_USE_GRAPHICS_API_D3D12
#define XR_USE_PLATFORM_WIN32
#include <openxr/openxr.h>
#include <openxr/openxr_platform.h>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <string>
#include <thread>
#include <vector>

#include "xr.h"
#include "ui_text.h"           // the map's buttons and the compass in the player's language ([hud] headset_language)
#include "d2r_vr_shared.h"
#include "link.h"
#include "direct_feed.h"
#include "room_walk_wire.h"
#include "afr_eye_shared.h"

// vrcam.cpp: the balls over the belt's bottles a hand is at (x y z in BodyWalk's frame, radius m, alpha, r g b)
int D2rvrHoverSpheres(float (*out)[8], int max);
int D2rvrWristUnitsState();   // vrcam.cpp: engitem::WristUnitsState (shared/wrist_look.h kUnits*)
#include "hud_native.h"
#include "native_d3d12.h"   // natived3d::SetOurs: our submissions marked ours ([stereo] native_replay)
#include "plate_world.h"   // [hud] monster_bar_room: the monster's health bar over its head, in the room (HangPlate)
#include "notice_card.h"   // [hud] notice_card: the game's quest / level-up notice on a card in the room (HangNotice)
#include "rtv_slots.h"     // the render-target views of the interface chains, handed out and given back (EnsureHudOut)
#include "panel_input.h"
#include "typed_keys.h"   // [openxr] laser_typing: the laser's own Ctrl / Shift carry kOwnKeyTag
#include "belt_refill.h"  // [belt] refill_key: the laser's B on the inventory - a tap Shift + clicks at its point, a hold fills the belt
#include "xr_layers.h"
#include "focus_gate.h"
#include "hand_trackers.h"   // [openxr] hand_trackers: no hand trackers on Meta's runtime - they take the controllers' places away (the pure rule)
#include "campfire_unleashed.h"   // [campfire] the creation scene's boards (MPL 2.0, from D2R VR Unleashed)
#include "vr_keyboard_unleashed.h"   // [openxr] name_keyboard (MPL 2.0, from D2R VR Unleashed)
#include "unleashed_cinema_screen.h"   // [cinema] world_screen: the big screen's part of the frame and its place (MPL 2.0, from D2R VR Unleashed)
#include "video3d/video3d.h"   // [cinema] video_3d: the films in 3D on the big screen (vr/video3d: depth network at run time, the eyes from it)
#include "hand_space.h"      // [openxr] hand_space: a grip the room's locate gives no whole pose for, looked for elsewhere (the pure rule)
#include "hand_keep.h"       // [openxr] hands_kept / bare_hand_poses / panels_key: the hands and the panels when the runtime gives no controllers
#include "xr_failure.h"   // when the runtime fails and the session is given up (xr_failure.h)
#include "exit_end.h"   // [openxr] end_session_on_exit: the session ended before the game closes (exit_end.h)
#include <MinHook.h>    // ... and the process's own exit (ntdll!RtlExitUserProcess) - every quit to Windows passes it
#include "bounded_call.h"   // [openxr] busy_guard: xrWaitFrame and xrBeginSession on a thread of their own, waited for with a limit (bounded_call.h)
#include "flatvr_gate.h"    // ... and no session over a FlatVR that holds the headset and cannot be stopped (flatvr_gate.h)
#include "pointer_cache.h"   // the mouse pointer's picture known by what it shows (pointer_cache.h Key)
#include "chain_reaper.h"   // a swapchain made again in a session is destroyed later, once the game's queue was drained, not inside the present (chain_reaper.h)
#include "chain_count.h"    // our swapchains alive, by kind, said when the number changes (SteamVR gives a session 16)
#include "fence_wait.h"     // a fence wait that does not end on a wake meant for an older wait (WaitFence)
#include "prewarm.h"        // [openxr] prewarm: when the menu panel's / notice's swapchain is made ahead, whether the shown-now-and-then ones are kept
#include "sticker_atlas.h"  // the pictures painted once a session, in one swapchain (g_stickers)
#include "gpu_fault.h"   // the D3D12 device lost: told at once, nothing touched after it (vr/gpu_fault.h)
#include "view_gate.h"
#include "auto_tune_run.h"   // [autotune]: each frame counted for the "Auto" graphics tuning; a run's values for the render size and the stereo mode
#include "body_calibration.h"   // StandingEyeY: the standing eyes' height over the floor, from the T-pose measurement
#include "views3d.h"   // [openxr] views_3d: F1 as a window, F3 as the room (the pure maths)
#include "eye_gap.h"   // [openxr] ipd_auto / ipd_mm: the eye distance of the stereo pair - the runtime's or the player's (the pure maths)
#include "turn_warp.h"   // [stereo] turn_warp: by turns, the eye not drawn made on the GPU (turn_math.h the maths)
#include "gpu_spans.h"   // the eye made's passes timed on the graphics card (TurnTell's 10 s line)
#include "effects_layer.h"   // [stereo] turns_keep_own 3, 4: where the game's effects are in the eye drawn
#include "frame_gen_lib.h"   // [openxr] frame_generation: OFXR Bridge, for this process only (shared/frame_gen.h)
#include "eye_frame.h"   // [openxr] canted_eyes: both eyes drawn and submitted in the head's frame when the displays are canted (the pure maths)
#include "eye_fov.h"   // [openxr] runtime_fov / symmetric_fov / fov_crop: the fov each eye is drawn and submitted with (the pure maths)
#include "unleashed_foveation.h"   // [render] foveated: the eyes' gaze sample's freshness (Bear's rule, MPL 2.0)
#include "eye_gaze_ask.h"          // [render] foveated + foveated_gaze: the gaze asked as the ini says at each session's start
#include "foveation.h"   // [render] foveated: variable rate shading here (the headset Video / Render page's rows greyed without it)
#include "session_end.h"   // a live session end off the game's present: the exit asked for, the runtime's handles destroyed on a thread of their own
#include "api_layers_lib.h"   // [openxr] block_listed_layers: implicit OpenXR layers known to break the picture off in this process (shared/api_layers.h)
#include "hset_panel.h"   // the in-headset settings panel ([openxr] headset_settings): vr/xr_headset_settings.h
#include "auto_tune_text.h"   // [autotune]: the Video page's words of an Auto run
#include "weight_wire.h"   // [weight] weapon_grip_no_chord: a grip on the weapon does not arm the settings panel's chord
#include "hset_life.h"
#include "low_hp_game.h"   // its low-life pages show the vignette as a preview (lowhp::SetPreview)
#include "hset_paint.h"
#include "hset_store.h"
#include "calibration.h"
#include "first_start_wire.h"   // the first-start guide asks the settings panel for its Guide page ([onboarding], vr/first_start.cpp)
#include "haptics.h"
#include "hand_inventory.h"   // [openxr] hand_inventory: the inventory's panel on the left hand (where it hangs)
#include "band_icons.h"       // [render] ui_band_corner_icons: the square and the 16:9 icons over a menu's panel (F4)
#include "haptic_stop.h"   // [openxr] haptics_stop: each pulse stopped by an explicit call when its time is up (a thread of its own)
#include "anchor_gate.h"   // [openxr] menus_wait_tracking: the flat picture and the menu panel placed only with the head tracked
#include "frame_trace.h"   // [debug] frame_trace: what the runtime's haptic call costs a pair
#include "laser_tooltip.h"
#include "laser_grip_tap.h"   // [openxr] laser_grip_tap: a grip the laser took, tapped, is the menu's bumper (the tabbed menu's page)
#include "laser_reach.h"      // the laser's point on the picture -> the window's pixel; vrcam keeps the window on its monitor ([openxr] laser_fit_window)
#include "render_resolution.h"
#include "hset_ray.h"   // vectors, a ray against a panel, the pad values, the release gate: for any panel hung in the headset
#include "hset_view.h"   // the settings' view buttons F1 - F4: the controller's own view path
#include "hset_stats_feed.h"   // the settings' Stats page: the strike statistics ([stats] strike_stats)
#include "party_cmd.h"     // the settings' Party page: the game's roster and its Party panel's buttons ([openxr] headset_party)
#include "players_cmd.h"   // the settings' Players row: the game's own /players N ([openxr] headset_players)
#include "gesture_engine_wire.h"   // [gestures] engine_in_game: the gesture engine's trail for the runes layer (vr/xr_runes.h)
#include "rune_flash.h"     // the glyph's "done right" flash over the runes (vr/xr_runes.h)
#include "near_overlay.h"   // [openxr] hands_over_panels: the near pixels (hands, weapon) over the skill panel
#include "skill_wheel.h"   // [openxr] skill_wheel: the skill wheel in the headset (vr/xr_skill_wheel.h is its layer)
#include "game_ui.h"       // [openxr] skill_panel_game_look: the skill panel drawn with the game's own art (vr/tiles_paint.cpp)
#include "keyboard_game_look.h"   // [openxr] keyboard_game_look: the VR keyboard's keys in the game's own art
#include "rune_shader.h"   // [openxr] runes_draw: BodyWalk's gesture runes in the headset (vr/xr_runes.h is their layer; rune_geom.h the maths)
#include "wheel_paint.h"
#include "monitor_layers.h"   // [render] monitor_panels: this frame's quads noted for the monitor's picture (drawn at the window's present)
#include "xr_profiles.h"   // [openxr] frame_profile, index_grip_force: Steam Frame's own layout, the Index grip by force
#include "xr_stick_check.h"   // is the thumbstick bound by the runtime? (the report of 2026-10-18: SteamVR kept a binding saved for the program)
#include "panel_grab.h"  // [openxr] panel_grab: a game panel taken by a grip that starts on it, carried, pulled nearer / pushed farther (PanelGrabStep / Post)
#include "menu_zoom.h"   // [openxr] menu_zoom: the right grip + the right stick bring a game panel nearer / farther (MenuZoomPre / Post)
#include "ini_txn.h"     // ... and its distance written to [screen] menu_distance_m
#include "map_zoom.h"   // [hud] map_stick_zoom: the right stick zooms the map the laser is on (pure, tested)
#include "map_laser.h"   // [hud] map_click_big: the right laser on the map in the hand, a click makes it big (pure, tested)
#include "map_turn.h"   // [hud] map_top_down / map_rotate / map_compass: the map in the hand from above, turned with the look, a compass over it (pure, tested)
#include "banner.h"   // a message that must be seen (the capture key's): a panel before the face (vr/xr_banner.h)
#include "hand_vitals_wire.h"   // [hud] hand_vitals: life and mana on the hand when the palm turns to the face (vr/xr_hand_vitals.h is its layer)
#include "thrust_debug_wire.h"   // [debug] thrust_debug: the thrust's readout over the weapon hand (vr/xr_thrust_debug.h is its layer)
#include "swing_timer_wire.h"   // [hud] swing_timer: the attack's ring (or bar) and its outcome before the eyes (vr/xr_swing_timer.h is its layer)
#include "wrist_status_wire.h"   // [hud] wrist_status: companions and effects over a wrist turned to the eyes (vr/xr_wrist_status.h is its two layers)
#include "ally_portraits_wire.h"   // [hud] ally_portraits: the allies' portraits under the map in the hand (vr/xr_ally_portraits.h is its layer)
#include "headset_shot.h"   // [headset_shot]: the frame's layers as submitted, read back to PNGs (ShotFrame, in CloseFrame)
#include "headset_clip.h"   // [headset_shot] video: 10 s of the eyes as submitted, to an .mp4 (ClipFrame, in CloseFrame)
#include "headset_grid.h"   // [headset_shot] grid: the calibration grid in each eye's picture (GridOnEye, TurnFinishLocked)

namespace gamestate { bool CinemaPlaying(); bool CinemaFilmNow(); }   // [cinema] world_screen: one of the game's cinematics plays, the screen on (vr/gamestate.cpp)
namespace vrc { extern std::atomic<bool> g_inWorld; }   // a game area is loaded (vr/sky/sky_tick.cpp): [openxr] prewarm makes its swapchains only outside one (a loading screen)
namespace gamecmd { void Tap(uint32_t cmd); }   // vr/gamecmd.cpp: one press of a game command, as its key's ([hud] allies_merc_click: 0x36, the Mercenary key)
namespace gamestate { bool MercPanelAlone(); }   // [hud] allies_merc_click: the merc's inventory panel open outside the pad's tabbed menu (vr/gamestate.cpp)
namespace gamestate { void SetStickBits(uint32_t bits); void SetMapBig(bool big); }   // the thumbstick check's verdict for D2R VR Settings (vr/gamestate.cpp, the state block); [hud] map_click_big
namespace gamestate { int CursorHeld(); bool AutoMapOpen(); void SetBigMapZoom(float wanted); float BigMapZoomDrawn(); bool KeyboardShown(); uint32_t KeyboardEpoch(); bool CreatePanelOpen(); bool LoaderPanelOpen(); bool MultiplayerPanelOpen(); }   // [openxr] hand_inventory: 1 an item on the game's cursor, 0 none, -1 not known (vr/gamestate.cpp)

namespace xr {
void GuardSet();
void GuardClear(const char* why);   // the start guard (before LoadSettings)
namespace {

void (*g_log)(const char*) = nullptr;
void Log(const char* s) { if (g_log) g_log(s); }
void LogF(const char* fmt, ...) {
    char b[1024];
    va_list a;
    va_start(a, fmt);
    vsnprintf(b, sizeof b, fmt, a);
    va_end(a);
    Log(b);
}

// [openxr]
struct Cfg {
    bool on = false;          // taken once
    bool stage = false;       // space=stage: the room's floor, else LOCAL (the head at the start)
    bool fovCrop = true;      // fov_crop: each eye's fov narrowed to the window's aspect (sharper, black above and below)
    bool symmetric = true;    // each eye's fov made as wide to the left as to the right (symmetric_fov)
    bool fovOverride = false;   // fov_override: each eye drawn and submitted whole with the angles set by hand (fov_outer / inner / up / down) - vr/eye_fov.h HandAngles
    bool fovOverrideCentred = true;   // fov_override_centred: ... drawn centred, each eye's part cut whole (the interface meets) - vr/eye_fov.h HandCentred; 0 = off-axis
    eyefov::HandAngles hand;
    int runtimeFovMode = 1;   // runtime_fov 0 / 1 / 2 (below); runtimeFov = 1
    bool runtimeFov = true;   // runtime_fov (on): each eye drawn and submitted exactly with the runtime's own fov - symmetric_fov and fov_crop then do nothing (vr/eye_fov.h)
    bool blockLayers = true;  // block_listed_layers: the implicit OpenXR layers on blocked_layers switched off in this process at a session's start, runtime_fov off (shared/api_layers.h)
    bool blockCrashLayers = true;  // block_crash_layers: the implicit OpenXR layers on crash_layers (known to crash the game) switched off in this process, any stereo mode
    float ipdFallbackM = 0.064f;   // ipd_fallback_mm: the gap given to two views the runtime located in one place (0 = none)
    bool ipdAuto = true;           // ipd_auto: the eye distance from the runtime's view poses (1), or the player's own number (0) - vr/eye_gap.h
    float ipdManualM = 0.063f;     // ipd_mm: the player's eye distance, metres (taken when ipd_auto is 0), live
    bool cantedEyes = true;        // canted_eyes: canted displays - both eyes drawn and submitted in the head's frame (vr/eye_frame.h); 0 = as before, live
    bool symmetricProjection = false;   // [render] symmetric_projection: both eyes drawn and submitted with one centred frustum, whatever the route (vr/eye_fov.h CentredPair), live
    bool stopFlatVR = true;   // FlatVR stopped before the session, started again after
    bool stopFlatVrWatch = true;   // stop_flatvr_watch: ... and stopped again when it starts while the session runs (vr/flatvr_gate.h Watch); 0 = only at the start
    bool busyGuard = true;    // busy_guard: the runtime's blocking calls with a limit, no session over a FlatVR that holds the headset (unticked: as before)
    unsigned waitFrameMs = 150;   // wait_frame_ms: how long the draw thread waits for xrWaitFrame (and xrBeginSession) before the VR frame is left out
    bool asleepFree = true;       // asleep_free: a sleeping headset's empty frames on a thread of their own - the game not held at their 10 a second
    bool endOnExit = false;   // end_session_on_exit: the game's quit to Windows ends the session first (vr/exit_end.h); 0 = left to the game's exit, as before. Live
    float quadM = 2.0f;       // outside a pair: the flat picture this far ahead, metres
    float panelM = 1.6f;      // and while a panel is open in a game ([screen] menu_distance_m), 0 = quadM
    float quadWidthM = 2.4f;  // and this wide
    float cinemaDistM = 5.0f, cinemaWidthM = 6.0f;   // [cinema] distance_m, width_m: the big screen of world_screen (vr/unleashed_cinema_screen.h), live
    bool video3d = true;           // [cinema] video_3d: the films in 3D on that screen (d2r_vr_video3d.dll), every VR view; 0 = flat, as before. Live
    float video3dPct = 1.6f;       // [cinema] video_3d_strength_pct: the largest separation between the eyes, % of the film's width
    float video3dConv = 0.4f;      // [cinema] video_3d_convergence: the depth that stays on the screen, 0 far .. 1 near (nearer comes out of it)
    float leanM = 0.10f;      // the head may move this far from the body sideways (lean_m); farther, the body follows
    bool byTurns = false;     // eyes by turns ([stereo] afr without pair_per_tick): one eye a game frame
    bool turnWarp = true;     // [stereo] turn_warp: by turns, the eye not drawn made on the GPU (vr/turn_warp.h); 0 = as last drawn, at its own pose
    bool turnFromDrawn = true;   // [stereo] turn_from_drawn: ... with the eye drawn this frame moved across over it (0: its own last picture alone)
    bool turnOverlayDepth = true;    // [stereo] turn_overlay_hide: the made eye's depth moved with it, its overlays hidden by it (0: hidden by nothing)
    bool turnOverlaysMade = true;    // [stereo] turn_overlays_made: the overlays drawn on the eye made too, from its own camera (0: on the eye drawn alone - a test)
    int turnKeepOwn = turnwarp::kKeepDefault;   // [stereo] turns_keep_own: the eye made keeps its own picture where it shows the same surface (turn_math.h KeepOwn)
    float turnKeepGap = turnwarp::kKeepGapPx, turnKeepReach = turnwarp::kKeepReachPx;          // turns_keep_gap, turns_keep_reach: near things, a 4096-wide eye's pixels
    float turnEffectsLevel = turnwarp::kEffectsLevel, turnEffectsReach = turnwarp::kEffectsReachPx;   // turns_effects_level, turns_effects_reach
    bool turnSharp = true, turnFill = true, turnRims = true;   // [stereo] turns_sharp, turns_fill, turns_rims (turn_warp.h Gpu::Sharpen, Fill, Rims)
    bool eyeGaze = false;     // [render] foveated + foveated_gaze: the eyes' gaze asked of the runtime (XR_EXT_eye_gaze_interaction); taken at a session start
    bool frameProfile = true; // frame_profile: Steam Frame's controllers in their own layout when the runtime offers it (vr/xr_profiles.h); taken at a session start
    bool indexGripForce = false;   // index_grip_force: an Index hand's grip is how hard it squeezes (squeeze/force), not the fingers round the handle
    bool menusWaitTracking = true;   // menus_wait_tracking: the flat picture / menu panel placed only once the head is tracked, again after a focus loss (vr/anchor_gate.h)
    bool bareHands = false;   // bare_hands: a hand without a controller (the runtime's hand tracking) works as one; 0: it presses and places nothing
    int handTrackers = 2;     // hand_trackers: 2 = none on Meta's runtime, 1 = wherever the runtime has hand tracking (0.175), 0 = never (vr/hand_trackers.h); taken at a session start
    int handSpace = 2;        // hand_space: 2 = on Meta's runtime a grip with no whole pose in the room is looked for in LOCAL / by the aim, 1 = on any runtime, 0 = never (vr/hand_space.h); live
    int roomByHead = 2;       // room_by_head: 2 = on Meta's runtime where LOCAL is in the room found by the head, else LOCAL taken as the room when STAGE gives nothing; 1 = any runtime, 0 = never (0.186; vr/hand_space.h PickRoom); live
    float handHoldMs = 1000.0f;   // hand_hold_ms: a controller that loses its place this long is held where it was by the head
    bool handsKept = false;       // hands_kept: past that, a hand with no controller keeps a place by the head, slowly (vr/hand_keep.h Keeper); F4, live
    bool gameFront = false;       // game_front: no controllers, the session focused: the game's window gets the keyboard back, Esc reaches it (vr/input/actions.cpp GameFrontTick); live
    bool bareHandPoses = false;   // bare_hand_poses: a bare hand (hand tracking) places the arm, presses nothing; its pinch only on our panels (vr/hand_keep.h); F4, live
    float brightness = 1.0f;  // brightness: everything in the headset times this (the runtime's colour scale), 1 = as drawn
    bool laser = false;       // laser: a controller pointing at the flat picture's menus is the mouse (docs/plan_laser_menus.md)
    int laserHand = 1;        // laser_hand: 0 left, 1 right; the other hand's trigger and grip are Ctrl and Shift
    bool laserCompareHold = true;   // laser_compare_hold: ... the comparison only while the other hand's trigger is held
    bool laserTooltips = false;   // laser_tooltips: under the laser the game's item tooltip shows at once, with its comparison (vr/laser_tooltip.h)
    bool laserGripTap = true;     // laser_grip_tap: a grip the laser took, tapped over a menu, is the game's bumper - the tabbed menu's page (vr/laser_grip_tap.h)
    bool pointer3d = true;    // pointer_3d: the game's mouse pointer drawn on F1's and F3's ground in 3D (vr/pointer3d.h); clicks and the mouse are not touched
    bool views3d = true;      // views_3d: F1 (a window of the room onto the game) and F3 (the diorama in the room) drawn with the runtime's eyes (vr/views3d.h); 0 = the flat picture
    bool mapTopDown = false;  // [hud] map_top_down: the map in the hand (F4) seen from straight above, rooms square (vr/map_turn.h); live
    bool mapRotate = false;   // [hud] map_rotate: ... and turned so the way you look is up (from above too); live
    bool mapCompass = false;  // [hud] map_compass: a compass strip over the map in the hand (F4); live
    bool mapBigOnHand = false;  // [hud] map_big_on_hand: the big map held on the LEFT hand like the inventory ([openxr] hand_inventory's place and width), a button to the front; live
    bool mapTwoSizes = true;    // [hud] map_two_sizes: only the orb and the big map in front - no middle size on the hand, no button to it (vr/map_laser.h BigOnHand / FrontButton); live
    bool mapBesideInv = false;  // [hud] map_beside_inventory: while the inventory hangs on the left hand, the map in that hand beside it (not under it); live
    bool mapBigFollow = false;  // [hud] map_big_follow: the big map in front kept in the room, coming round after the gaze lazily, its height fixed (vr/map_laser.h Follow); live
    bool mapBigGrab = false;    // [hud] map_big_grab: the right laser + grip drags the big map in front, the stick nearer / farther; kept in map_big_dist_m / side_deg / up_m; live
    bool mapBigKeep = false;    // [hud] map_big_keep: the big map stays up while you fight - the trigger the laser's only on it, else the attack (vr/map_laser.h Keeps); live
    bool mapHandFull = false;   // [hud] map_hand_full: the whole map (the big map) on the left hand all the time, kept (vr/map_laser.h AutoOpen; shared/map_mode.h mode 3); live
    float bigDistM = 1.3f, bigSideDeg = 0.0f, bigUpM = -0.1f;   // [hud] map_big_dist_m, map_big_side_deg, map_big_up_m: where it was let go, relative to the gaze
    bool mapStickZoom = false;  // [hud] map_stick_zoom: the right stick zooms the map the right laser is on (vr/map_zoom.h); live
    bool mapClickBig = false; // [hud] map_click_big: the right laser on the map in the hand, a click makes it the game's big map in front (vr/map_laser.h); live
    bool nameKeyboard = false; // name_keyboard: the VR keyboard under the menu while a new character's name box is up (vr/vr_keyboard_unleashed.h)
    bool multiKeyboard = true; // multiplayer_keyboard: ... and while D2RLoader's Multiplayer window is open (its address, name and password boxes)
    bool keyboardGameLook = true;   // keyboard_game_look: its keys in the game's own art (vr/keyboard_game_look.h); 0 = its own stone plaques
    bool menu3d = true;       // menu_3d: a menu in F4 as a panel of its own, the world in stereo behind it (HangPanel); on since tested (2026-10-13)
    bool bandIcons = false;   // [render] ui_band_corner_icons: a square and a 16:9 icon over that panel's top right corner switch [render] ui_band_16x9 (vr/band_icons.h); live
    bool vrResUi = true;      // [render] vr_resolution_ui: the band needs its hook - no icons without it
    bool menuUnveil = true;  // [render] menu_unveil (on since 0.215): the square layout's menu panel without the game's dark veil (the band always without it); live
    int bandLast = 1;         // [render] ui_band_16x9_last: the band's mode (1, 2) the 16:9 icon gives back, kept by the square's click
    bool menuZoom = true;     // menu_zoom: the right grip + the right stick bring that panel nearer / farther, written to [screen] menu_distance_m (vr/menu_zoom.h)
    float menuZoomSpeed = menuzoom::kSpeedDefault;   // menu_zoom_speed_mps: metres a second at the stick's full travel
    bool panelGrab = false;   // panel_grab: a grip that starts on that panel carries it, the hand in / out (or its stick) nearer / farther; menu_zoom steps aside (vr/panel_grab.h); live
    panelgrab::Kept panelKept;   // panel_grab_dist_m / _side_deg / _up_m: where it was let go, relative to the gaze (dist 0: none kept)
    bool handInv = false;     // hand_inventory: away from town the inventory's panel on the left hand, the left stick walking on (vr/hand_inventory.h)
    bool handInvFront = false;   // hand_inventory_front: the button beside it last put it in front, full size (remembered, written by the button)
    float handInvWidthM = handinv::kWidthDefault;   // hand_inventory_width_m: that panel's width
    int handsOverPanels = 0;        // hands_over_panels: the hands and the weapon drawn over the skill panel on its Gestures tab (vr/near_overlay.h Mode: 0 off, 1 that tab), F4, live
    float nearPanelM = 0.8f;        // ... the panel's distance (skill_wheel_distance_m): nearer than it is over it
    bool headsetSettings = false;   // headset_settings: a settings panel in the headset, opened with the long press of the right stick click (vr/xr_headset_settings.h)
    bool twoGripChord = false;      // [debug] settings_two_grip_chord: the old way in as well - both grips squeezed, then a thumbstick click (off: two grips held mean nothing)
    bool runesDraw = false;   // runes_draw: BodyWalk's gesture runes and the hand's trail drawn in the headset, F4 only (vr/xr_runes.h)
    bool haptics = false;     // haptics: pulses in the controllers (vr/haptics.cpp; the output action is made either way)
    float hapticsScale = 1.0f;   // haptics_scale: their strength times this
    bool hapticsHands = true; // haptics_hand_actions: a vibration action of its own for each hand, no hand filter (taken at a session start)
    bool hapticsStop = true;  // haptics_stop: each pulse stopped by xrStopHapticFeedback when its time is up (live)
    int hapticsIndexHz = xrprofiles::kIndexHapticHzDefault;   // haptics_index_frequency_hz: the frequency an Index hand's pulse is sent with (0: unspecified, as before; live)
    rendersize::Pick vrPick;  // [render] vr_resolution_px / vr_resolution: the render size the game is given (render_size.h); Desktop = the window's own
    bool menuWide = false;    // [render] menu_wide: the game's own menus drawn 16:9 (vr_resolution.h MenuWide), live
};
Cfg g_cfg;
// [render] vr_resolution: what the runtime holds per eye (both eyes' limits and the system's swapchain limit), taken when
// a session starts; and the size of the last back buffer a present showed.
std::atomic<uint64_t> g_vrRecommended{0}, g_vrMaximum{0}, g_outputSize{0};
std::atomic<bool> g_replayAtStart{false};   // [stereo] native_replay's hooks went in at the start (SetReplayAtStart; the Video page's render type)
wchar_t g_headsetPath[MAX_PATH] = L"";   // d2r_vr_headset.ini beside d2r_vr.ini (LoadSettings)
// What the runtime says of the headset, for D2R VR Settings (the render size slider's tip says what the headset recommends, with the
// game closed too): [headset] name, recommended_w/h, max_w/h, in a file beside the ini - not in the ini itself, which vrcam reloads
// whenever it changes. Written when a session starts, only what changed.
void WriteHeadsetInfo(const char* name, vrres::Size recommended, vrres::Size maximum) {
    if (!g_headsetPath[0] || !recommended) return;
    auto put = [](const wchar_t* key, uint32_t v) {
        if (GetPrivateProfileIntW(L"headset", key, -1, g_headsetPath) == (int)v) return;
        wchar_t b[24];
        swprintf_s(b, L"%u", v);
        WritePrivateProfileStringW(L"headset", key, b, g_headsetPath);
    };
    put(L"recommended_w", recommended.w);
    put(L"recommended_h", recommended.h);
    put(L"max_w", maximum.w);
    put(L"max_h", maximum.h);
    wchar_t wname[96] = L"", had[96] = L"";
    MultiByteToWideChar(CP_UTF8, 0, name, -1, wname, 96);
    GetPrivateProfileStringW(L"headset", L"name", L"", had, 96, g_headsetPath);
    if (wname[0] && wcscmp(wname, had) != 0) WritePrivateProfileStringW(L"headset", L"name", wname, g_headsetPath);
}
// D2R VR Settings > Status, the "Native OpenXR" row: why there is no session (2026-10-18: FlatVR holds the headset and nothing can stop it). [session] note in the
// same file; empty = deleted.
void WriteSessionNote(const wchar_t* text) {
    if (!g_headsetPath[0]) return;
    wchar_t had[256] = L"";
    GetPrivateProfileStringW(L"session", L"note", L"", had, 256, g_headsetPath);
    if (wcscmp(had, text ? text : L"") == 0) return;
    WritePrivateProfileStringW(L"session", L"note", text && text[0] ? text : nullptr, g_headsetPath);
}
// [openxr] block_listed_layers: the implicit OpenXR layers this session found (names, comma-separated) - the listed ones turned off, the listed ones
// loading in, and the others - for D2R VR Settings > Status: [session] layers_off / layers_listed_in / layers_in in the same file; empty = deleted.
void WriteLayersNote(const std::string& off, const std::string& listedIn, const std::string& in, const std::string& crashOff, const std::string& crashIn) {
    if (!g_headsetPath[0]) return;
    auto put = [](const wchar_t* key, const std::string& v) {
        wchar_t w[512] = L"", had[512] = L"";
        MultiByteToWideChar(CP_UTF8, 0, v.c_str(), -1, w, 512);
        GetPrivateProfileStringW(L"session", key, L"", had, 512, g_headsetPath);
        if (wcscmp(had, w) != 0) WritePrivateProfileStringW(L"session", key, w[0] ? w : nullptr, g_headsetPath);
    };
    put(L"layers_off", off);
    put(L"layers_listed_in", listedIn);
    put(L"layers_in", in);
    put(L"layers_crash_off", crashOff);   // [openxr] block_crash_layers: on crash_layers and turned off / loading in
    put(L"layers_crash_in", crashIn);
}
// The eye distance the runtime measured (how far apart xrLocateViews' two poses are, before anything of ours), kept for D2R VR Settings to show
// beside the slider: [headset] ipd_mm in d2r_vr_headset.ini, millimetres with one decimal; 0 = the runtime locates both eyes in one place (it
// reports no distance). Written when it moved by 0.3 mm, at most every 2 s (a runtime that follows a headset's IPD wheel moves it in steps).
// [openxr] fov_override: the runtime's own angles of the left eye ([headset] fov_outer / fov_inner / fov_up / fov_down in d2r_vr_headset.ini, degrees with
// two decimals, as the sliders), for D2R VR Settings to show beside the sliders and to copy into them. Written when one moved by 0.01 deg, at most every 2 s.
void NoteRuntimeFov(const XrFovf& left) {
    static eyefov::HandAngles written{-1.0f, -1.0f, -1.0f, -1.0f};
    static ULONGLONG at = 0;
    const eyefov::HandAngles h = eyefov::ToHand(left.angleLeft, left.angleRight, left.angleUp, left.angleDown);
    const ULONGLONG now = GetTickCount64();
    auto moved = [](float a, float b) { return std::fabs(a - b) >= 0.01f; };
    if (!g_headsetPath[0] || !std::isfinite(h.outer + h.inner + h.up + h.down)) return;
    if (!(moved(h.outer, written.outer) || moved(h.inner, written.inner) || moved(h.up, written.up) || moved(h.down, written.down)) ||
        (written.outer >= 0.0f && now - at < 2000))
        return;
    written = h;
    at = now;
    auto put = [](const wchar_t* key, float v) {
        wchar_t s[24];
        swprintf_s(s, L"%.2f", v);
        WritePrivateProfileStringW(L"headset", key, s, g_headsetPath);
    };
    put(L"fov_outer", h.outer);
    put(L"fov_inner", h.inner);
    put(L"fov_up", h.up);
    put(L"fov_down", h.down);
}
void NoteMeasuredIpd(float gapM) {
    static float written = -1.0f;
    static ULONGLONG at = 0;
    const float mm = std::isfinite(gapM) && gapM >= eyegap::kOneSpotM ? gapM * 1000.0f : 0.0f;
    const ULONGLONG now = GetTickCount64();
    if (!g_headsetPath[0] || (written >= 0.0f && (std::fabs(mm - written) < 0.3f || now - at < 2000))) return;
    written = mm;
    at = now;
    wchar_t b[24];
    swprintf_s(b, L"%.1f", mm);
    WritePrivateProfileStringW(L"headset", L"ipd_mm", b, g_headsetPath);
}
// The log: once, which eye distance is used and what the runtime measured; again when the player's choice changes.
void TellIpd(const eyegap::Choice& pick, float measuredM) {
    static int saidWhy = -1;
    static float saidGap = -1.0f;
    if ((int)pick.why == saidWhy && std::fabs(pick.gapM - saidGap) < 0.0005f) return;
    saidWhy = (int)pick.why;
    saidGap = pick.gapM;
    const float mm = measuredM * 1000.0f;
    switch (pick.why) {
    case eyegap::Why::Manual:
        LogF("vrcam: openxr - eye distance: YOURS, %.1f mm ([openxr] ipd_auto=0, ipd_mm); the runtime measured %.1f mm%s", pick.gapM * 1000.0f, mm,
             mm < 20.0f ? " (it locates both eyes in one place)" : "");
        break;
    case eyegap::Why::Fallback:
        LogF("vrcam: openxr - eye distance: the runtime located the eyes %.1f mm apart: %.0f mm is used instead ([openxr] ipd_fallback_mm) - "
             "set your own in D2R VR Authentic Settings > Stereo > Native OpenXR (Eye distance)", mm, pick.gapM * 1000.0f);
        break;
    default:
        LogF("vrcam: openxr - eye distance: automatic, the runtime's %.1f mm ([openxr] ipd_auto=1)", mm);
        break;
    }
}
// The log, once a session: the eyes as the runtime gave them (the gap, the angle between their turns, each eye's turn from the head's frame, each fov)
// and what the pair is drawn and submitted with (vr/eye_frame.h) - the first thing an "eyes crossed, the centre stretched" report needs: are the
// headset's displays canted. Called before the canted frame replaces the turns: `q` are the runtime's own.
bool g_eyesTold = false;
bool g_subTold = false;   // [openxr] runtime_fov: the part of each picture submitted, told once a session (CloseFrame)
// [openxr] frame_generation: this session's instance runs through OFXR Bridge (StartSession).
bool g_bridgeIn = false;
// [openxr] runtime_fov as it is drawn now: off while OFXR Bridge is in. With the bridge making frames the headset went black - with each
// eye's part submitted, and again with the whole centred picture and the centred fov (2026-10-25; the cause not found: the bridge's own
// log was off, and its source checks the submitted fov only for being finite) - while the old symmetric_fov / fov_crop path is the one it
// was measured working with (50-60 -> 80-90 frames a second). So the eyes are drawn and submitted that way then (OpenFrame tells it).
bool RuntimeFovNow() { return g_cfg.runtimeFov && !g_bridgeIn; }
// [openxr] fov_override with fov_override_centred (on): the angles set by hand drawn with one centred frustum that holds both eyes', each eye's
// part cut into its swapchain and submitted whole with exactly its angles (vr/eye_fov.h HandCentred; runtime_fov's cut, CropFor) - the game's
// interface laid out once for both eyes, so it meets. Not with OFXR Bridge (the headset went black with runtime_fov's cut and the bridge).
bool HandCentredNow() { return g_cfg.fovOverride && g_cfg.fovOverrideCentred && !g_bridgeIn; }
// Each eye drawn and submitted whole with exactly its own angles, off-axis (OpenFrame): [openxr] fov_override (the angles set by hand) without
// fov_override_centred, or runtime_fov=2 (the runtime's own - what fov_override with the headset's own numbers did for the Apple Vision Pro on
// ALVR, 2026-10-26).
bool ExactEyes() { return g_cfg.fovOverride ? !HandCentredNow() : g_cfg.runtimeFovMode == 2; }
bool g_routeTold = false;   // which runtime_fov route is in force, told once a session (OpenFrame)
void TellEyes(const XrView views[2], const eyeframe::Quat q[2], const eyeframe::Frame& fr) {
    if (g_eyesTold) return;
    g_eyesTold = true;
    const float k = 57.29578f;
    const XrVector3f &a = views[0].pose.position, &b = views[1].pose.position;
    const float gap = sqrtf((a.x - b.x) * (a.x - b.x) + (a.y - b.y) * (a.y - b.y) + (a.z - b.z) * (a.z - b.z));
    const XrFovf &fl = views[0].fov, &fr2 = views[1].fov;
    LogF("vrcam: openxr - eyes %.1f mm apart, %.2f deg between their views; left fov %.1f %.1f %.1f %.1f, right %.1f %.1f %.1f %.1f (left right up down, deg)%s",
         gap * 1000.0f, fr.cantRad * k, fl.angleLeft * k, fl.angleRight * k, fl.angleUp * k, fl.angleDown * k, fr2.angleLeft * k, fr2.angleRight * k,
         fr2.angleUp * k, fr2.angleDown * k,
         RuntimeFovNow() ? " - submitted exactly so ([openxr] runtime_fov=1)" : g_cfg.fovCrop ? " - cropped to the window's aspect" : "");
    const eyeframe::Quat head = eyeframe::Mean(q[0], q[1]);
    float yl, pl, rl, yr, pr, rr;
    eyeframe::Relative(head, q[0], &yl, &pl, &rl);
    eyeframe::Relative(head, q[1], &yr, &pr, &rr);
    LogF("vrcam: openxr - each eye's own view from the head's frame (the mean of the two turns): left yaw %+.2f pitch %+.2f roll %+.2f, right yaw %+.2f "
         "pitch %+.2f roll %+.2f deg (yaw + = turned to the left, so outward is + for the left eye and - for the right)", yl, pl, rl, yr, pr, rr);
    if (fr.canted)
        LogF("vrcam: openxr - the displays are canted (%.2f deg between the views): both eyes drawn and submitted in the head's frame, fov left %.1f %.1f %.1f %.1f, "
             "right %.1f %.1f %.1f %.1f (left right up down, deg; each covers its own view) - [openxr] canted_eyes",
             fr.cantRad * k, fr.fov[0].l * k, fr.fov[0].r * k, fr.fov[0].u * k, fr.fov[0].d * k, fr.fov[1].l * k, fr.fov[1].r * k, fr.fov[1].u * k, fr.fov[1].d * k);
    else if (fr.cantRad >= eyeframe::kCantMinRad)
        LogF("vrcam: openxr - the displays are canted (%.2f deg between the views) but [openxr] canted_eyes is 0: the camera is turned as the left eye "
             "for both and each eye is submitted with its own turn, as before - the eyes can come out crossed", fr.cantRad * k);
    else
        LogF("vrcam: openxr - the eyes' views are parallel (%.2f deg between them): each eye drawn and submitted as the runtime gave it", fr.cantRad * k);
}
// XR_KHR_composition_layer_color_scale_bias: the runtime scales each layer's colour - the brightness
// slider at no cost of ours. Without it the picture is as the game draws it.
bool g_colorScaleExt = false;
bool g_final = false;                 // the game is closing: no session again
std::atomic<bool> g_stopWanted{false};  // [openxr] on went to 0 while a session runs: the draw thread ends it
std::atomic<uint64_t> g_exitAt{0};
std::atomic<DWORD> g_presentTid{0};     // the thread of the game's presents (OnPresent): a quit that comes on it does not wait for it      // [openxr] end_session_on_exit: when a quit to Windows ended the session (GetTickCount64; 0 none) - no new one while the game closes

// [openxr] busy_guard: xrWaitFrame has no time limit and the headset may be another app's (FlatVR over BodyWalk Lite on SteamVR: it never returned, with the session lock held,
// the game hung until Task Manager, 2026-10-18). The two calls that can block the draw thread - xrWaitFrame, xrBeginSession - run on a thread of their own; the draw thread
// waits for them g_cfg.waitFrameMs and leaves the VR frame out if they have not come (the game goes on flat), and takes the result when they do. One runner each for a
// session: a call stuck in one is left to it (and the session is not destroyed under it: Teardown).
struct WaitOut { XrResult r = XR_ERROR_RUNTIME_FAILURE; XrFrameState fs{XR_TYPE_FRAME_STATE}; };
// [openxr] asleep_free: the headset asleep (off the head for a minute or two) - the runtime then gives a frame only every 100 ms and
// wants none drawn, and run in the game's own frame those empty frames held the WHOLE game at 10 frames a second: the monitor's picture, and
// the game's music with it ("у меня музыка даже тормозит", "падает до 12 фпс", Serg 2026-11-27; his log: 10.0 presents a second for 90 s,
// "not to render 100", begin to end 87 ms, the draw thread at 5 %). While it sleeps the empty frames (xrWaitFrame, xrBeginFrame,
// xrEndFrame with no layer) run on a thread of their own, one after the other, and the game's frame makes no call of the runtime's frame;
// the first of them that is to be drawn again ends it, and the frames are the game's own again from the next one.
struct IdleOut { XrResult wait = XR_ERROR_RUNTIME_FAILURE, begin = XR_ERROR_RUNTIME_FAILURE, end = XR_ERROR_RUNTIME_FAILURE; XrFrameState fs{XR_TYPE_FRAME_STATE}; };
bounded::Runner<IdleOut>* g_idleRunner = nullptr;
bool g_asleep = false;        // the runtime's frames are slow and not to be drawn: they run on g_idleRunner (under g_lock)
int g_asleepSlow = 0;         // slow frames not to be drawn in a row (CloseFrame)
constexpr double kAsleepFrameUs = 40000.0;   // a frame not to be drawn that took this long, wait and all, is a sleeping headset's
// A frame of g_idleRunner's still out is waited for a little (the session about to end or go: its calls done first).
void IdleDrain(unsigned ms) {
    if (!g_idleRunner || !g_idleRunner->Busy()) return;
    IdleOut o;
    g_idleRunner->Run([] { return IdleOut{}; }, ms, &o);   // (nothing started: one runs or waits to be taken)
}
bounded::Runner<WaitOut>* g_waitRunner = nullptr;
bounded::Runner<XrResult>* g_beginRunner = nullptr;
bool g_beginPending = false;       // xrBeginSession asked for and not answered yet
double g_waitPendingAt = 0.0;      // UsNow when xrWaitFrame was first found not back (0 = it came)
double g_waitToldAt = 0.0;
enum State { kIdle, kStarting, kCreated, kFailed };
std::atomic<int> g_state{kIdle};
SRWLOCK g_lock = SRWLOCK_INIT;   // the session's calls: the draw thread's frames against Shutdown

XrInstance g_inst = XR_NULL_HANDLE;
XrSystemId g_sys = XR_NULL_SYSTEM_ID;
XrSession g_session = XR_NULL_HANDLE;
XrSpace g_space = XR_NULL_HANDLE;
XrSessionState g_ss = XR_SESSION_STATE_UNKNOWN;
std::atomic<bool> g_running{false};   // between xrBeginSession and xrEndSession
std::vector<int64_t> g_formats;       // the runtime's swapchain formats, its order of preference
bool g_flatVrStopped = false;
// The runtime had no headset (XR_ERROR_FORM_FACTOR_UNAVAILABLE: Virtual Desktop or Link not
// streaming yet, the headset asleep or off the head) when the game started: the session was
// given up for the whole run, and with FlatVR not running either nothing brought the head and
// the hands to BodyWalk until native was switched off and on again (the user, 2026-10-13: "after
// a restart of the game BodyWalk picks up no movement"). Tried again every 10 s while FlatVR
// does not run (FollowLink) - over a running FlatVR the player is not left without one.
std::atomic<bool> g_headsetAbsent{false};
std::atomic<ULONGLONG> g_retryAt{0};
constexpr ULONGLONG kRetryMs = 10000;

ID3D12Device* g_dev = nullptr;
ID3D12CommandQueue* g_queue = nullptr;

struct Chain {
    XrSwapchain sc = XR_NULL_HANDLE;
    std::vector<XrSwapchainImageD3D12KHR> img;
    uint32_t w = 0, h = 0;
    DXGI_FORMAT bbFmt = DXGI_FORMAT_UNKNOWN;   // the back buffer's it was made for
    int64_t fmt = 0;
    bool bad = false;   // no format the back buffer copies into: not tried again for this size
    uint32_t sx = 0, sy = 0;   // [openxr] runtime_fov's crop: where in the back buffer the chain's box starts (CopyInto copies w x h from there)
    uint32_t pw = 0, ph = 0;   // ... and the whole picture's size (= w, h without a crop): eyes by turns keeps and makes whole pictures
};
Chain g_eyeChain[2], g_quadChain;
// [campfire] pair_one_pose: the left eye's second swapchain - the left eye of a new pair is drawn into one while the other, with its pair's
// right eye, is still what the headset is shown (swapped with g_eyeChain[0] in CopyEye; vr/campfire_unleashed.h PairOnePose)
Chain g_leftSpare;
// [openxr] runtime_fov, both eyes from one game frame: each eye's swapchain holds only its own view's box of the picture (CopyEye) and is
// submitted whole with that box's fov - exactly the headset's own view. A runtime or streamer that ignores the submitted fov and imageRect
// and lays each eye's image over the headset's own projection (ALVR into SteamVR: its driver reads only the texture, its bounds and the
// head's pose - an Apple Vision Pro's world stayed crossed with the box submitted as an imageRect, 0.181) then shows it right.
bool g_cropped[2] = {};    // this pair's eye was copied cropped
XrFovf g_cropFov[2] = {};  // ... with this fov (its box's)
bool g_cropTold = false;   // told once a session
// The mouse pointer's image over the flat picture (PointerQuad), and the game's window it is in.
HWND g_wnd = nullptr;
// Its picture is in g_ptrAtlas (one swapchain, the picture in its corner - not a swapchain for each picture: SteamVR gives a session 16); key: what it shows.
struct Pointer { HCURSOR shape = nullptr; int n = 0, hotX = 0, hotY = 0; bool ok = false; uint64_t key = 0; };
Pointer g_ptr;
// The toolbar and the map hung in the room (HangHud): a swapchain each, and its layer.
struct HudOut {
    XrSwapchain sc = XR_NULL_HANDLE;
    std::vector<ID3D12Resource*> img;
    uint32_t w = 0, h = 0;
    int rtv0 = 0;
    XrCompositionLayerQuad layer{XR_TYPE_COMPOSITION_LAYER_QUAD};
    ULONGLONG usedAt = 0;   // last drawn (DrawHud): the ones shown now and then give their swapchain back when unused (FreeIdle)
};
HudOut g_hudOut[hud::kNativePieces];
// A picture painted once a session, in the stickers' one swapchain (g_stickers, vr/sticker_atlas.h): where it is, the stickers' generation that
// has it, 0 not painted yet / 1 in / -1 no room. Shown once an upload of that generation is done (StickerShown).
struct Sticker { stickers::Rect r; uint32_t gen = 0; int state = 0; };
constexpr int kRtvs = 32;            // the render-target heap of these chains' images (g_rtvHeap) ...
rtvslots::Slots<kRtvs> g_rtvSlots;   // ... its places: a chain takes one for each image and gives them back when it goes (vr/rtv_slots.h)
HudOut g_plateOut;   // the monster's health bar hung over its head (HangPlate): a swapchain of its own, ONE size (plateworld::kChainW x kChainH), made once, kept to the session's end
// [hud] map_compass (vr/map_turn.h, after bearstonem/d2r-pcvr's wrist compass): its strip and marker painted once into the stickers,
// two quads over the map in the hand showing parts of it (HangCompass); painted again in a new session.
Sticker g_compass;
bool g_compassFailed = false;
XrCompositionLayerQuad g_compassLayer[2] = {{XR_TYPE_COMPOSITION_LAYER_QUAD}, {XR_TYPE_COMPOSITION_LAYER_QUAD}};
// [hud] map_click_big (vr/map_laser.h): the map in the hand as HangHud last hung it (in its space, the room's), the big map and its button
// as HangBigMap last hung them (g_space), the click's state, the beam over them (MapLaserStep -> HangMapLaser), the big map's picture and
// the button's two-state image.
maplaser::Quad g_mapQuadRoom;
ULONGLONG g_mapQuadAt = 0;
maplaser::Quad g_bigQuad, g_bigButton;
maplaser::Quad g_bigFrontBtn;   // [hud] map_big_on_hand: the button to the front / back on the hand (the inventory's), as HangBigMap hung it
// [hud] ally_portraits (vr/xr_ally_portraits.h): the map this frame's portraits hang under - the map in the hand as HangHud hung it, or the big map
// as HangBigMap did (that one wins); `widthM` its visible width (the orb: its ball), `halfHM` from its middle down to its visible bottom (the big map in
// front too: its Rotate button is a small icon in its corner now). Used and cleared by HangAllyPortraits.
struct AllyAnchor {
    bool ok = false, big = false;
    XrCompositionLayerQuad map{XR_TYPE_COMPOSITION_LAYER_QUAD};
    float widthM = 0.0f, halfHM = 0.0f;
};
AllyAnchor g_allyAnchor;
// [hud] allies_merc_click (vr/ally_portraits.h MercRect): the picture under the map as HangAllyPortraits last hung it - its quad in its own space (the
// room's for the orb in the hand, g_space under the big map), when, and the merc's tile in it - for the next frame's right laser (MapLaserStep).
struct AllyHung {
    maplaser::Quad quad;
    bool inRoom = false;
    allyportraits::TileRect merc;
    ULONGLONG at = 0;
};
AllyHung g_allyHung;
bool g_bigFront = false;        // ... pressed: the big map in front this time (each opening starts on the hand)
// [hud] map_big_follow / map_big_grab (vr/map_laser.h Spot): the big map's spot in front, in g_space - set at its first frame in front,
// then kept in the room (followed lazily, dragged); and whether the last frame hung it in front (where the grip may take it)
maplaser::Spot g_bigSpot;
double g_bigSpotUs = 0.0;
bool g_bigInFront = false;
struct BigGrab { bool on = false, claimed = false, was = false; float dist = 0.0f; maplaser::V3 offset; double atUs = 0.0; };
BigGrab g_bigGrab;
std::atomic<bool> g_placeSaving{false}, g_placeSaveWant{false};
float g_placeSave[3] = {};   // dist, side (deg), up - written by RotateSaveRun's sibling PlaceSaveRun
bool g_mapQuadInG = false;      // [hud] map_beside_inventory: the hand map was hung in g_space beside the inventory (not the room's)
// [openxr] hand_inventory: the inventory's panel as HangPanel hung it on the left hand this frame (g_space), for the map beside it
struct InvHung { XrPosef pose{}; XrExtent2Df size{}; double atUs = 0.0; };
InvHung g_invHung;
maplaser::Clicker g_mapClick;
ULONGLONG g_fullWaitFrom = 0;   // [hud] map_hand_full: since when the small map has stood in the hand (its return waits half a second: AutoOpen)
// [hud] map_stick_zoom (vr/map_zoom.h): who has the right stick, the map in the hand's magnify (1 - 4, not kept), the big map's zoom wanted
// in the game's units (0 = the game's own; each opening starts there)
mapzoom::Stick g_zoomStick;
float g_handZoom = 1.0f, g_bigZoomWant = 0.0f;
double g_zoomUs = 0.0;
float g_bigYaw = 0.0f;
XrVector3f g_bigEyes{};
struct MapBeam { bool drawn = false, hit = false; XrVector3f from{}, dir{}, at{}; float len = 0.0f; XrQuaternionf surface{0.0f, 0.0f, 0.0f, 1.0f}; };
MapBeam g_mapBeam;
XrCompositionLayerQuad g_mapBeamLayer[2] = {{XR_TYPE_COMPOSITION_LAYER_QUAD}, {XR_TYPE_COMPOSITION_LAYER_QUAD}};
XrCompositionLayerQuad g_bigLayer[2] = {{XR_TYPE_COMPOSITION_LAYER_QUAD}, {XR_TYPE_COMPOSITION_LAYER_QUAD}};
Sticker g_rotIcon;   // the big map's Rotate icon, both states (the stickers)
bool g_rotIconFailed = false;
std::atomic<int> g_rotateSaveWant{-1};   // [hud] map_rotate to write (0 / 1), -1 none
std::atomic<bool> g_rotateSaving{false};
HudOut g_bigTurnOut;  // [hud] map_click_big + map_rotate / map_top_down: the big map turned, a square of its own
HudOut g_nearOut[2];  // [openxr] hands_over_panels: each eye's near pixels (NearMakeLocked), hung over the skill panel (HangNear) - its Gestures tab only
bool g_nearMade[2] = {false, false};   // ... drawn since the tab came up (both before the layer goes)
// ... what the pass cost while the tab was up, logged every 10 s and as it stops
struct NearCost {
    double since = 0;      // the window's start (us)
    double passUs = 0;     // the pass's CPU time summed (record + submit, both eyes)
    uint32_t passes = 0, frames = 0;
};
NearCost g_nearCost;
nearoverlay::Pass g_nearPass;   // (its pipeline and descriptors made as the tab opens, released once its last list is done after it closes: FreeIdle)
UINT64 g_nearFence = 0;         // the copy fence's value after the pass's last list
HudOut g_film3d;     // [cinema] video_3d: the film's two eyes side by side (left half, right half) - what the big screen shows instead of the flat film (DrawFilm3d)
HudOut g_noticeOut;  // the quest / level-up notice's card (HangNotice): a swapchain at the notice's box's size, kept to the session's end
noticecard::Card g_noticeCard;   // when the card comes and goes (draw thread)
XrPosef g_noticePose{{0.0f, 0.0f, 0.0f, 1.0f}, {0.0f, 0.0f, 0.0f}};   // where it stands, set when it comes up
// BodyWalk's gesture zones ticked "VR" (HangZones): one atlas swapchain, a ball in a
// cell of it for each zone, and a quad layer each.
constexpr uint32_t kZoneCell = 256, kZoneCols = 4, kZonesMax = 16;
constexpr uint32_t kRuneLayers = 8;   // BodyWalk's gesture runes (HangRunes, xr_runes.h): a picture and a trail each, four at most
HudOut g_zoneOut;
XrCompositionLayerQuad g_zoneLayer[kZonesMax];
uint32_t g_maxLayers = 16;   // the runtime's most layers a frame (xrGetSystemProperties); 16 is what it must take
std::atomic<float> g_aspect{0.0f};   // the back buffer's width over height, once seen

// The frame open now.
enum Kind { kNone, kPair, kMono };
Kind g_kind = kNone;
XrFrameState g_fs{XR_TYPE_FRAME_STATE};
XrView g_views[2] = {{XR_TYPE_VIEW}, {XR_TYPE_VIEW}};
bool g_viewsOk = false;
XrView g_shotViews[2] = {{XR_TYPE_VIEW}, {XR_TYPE_VIEW}};   // [headset_shot]: the views as the runtime located them, before the eye distance was set
float g_shotIpdM = 0.0f;               // ... and the eye distance drawn with (eye_gap.h's pick)
const char* g_shotIpdWhy = "";
// Each eye's last picture as handed to the runtime: the pose and fov it was drawn with, and its
// swapchain (whose last released image still holds it). Eyes by turns hands the eye not drawn this
// frame in again with these - the runtime turns it to the head as it is (2026-10-11).
// win: [openxr] runtime_fov - the part of the picture that is the runtime's own view, submitted alone (vr/eye_fov.h; whole otherwise).
struct LastEye { XrPosef pose; XrFovf fov; XrSwapchain sc; bool ok; eyefov::Window win; };
LastEye g_lastEye[2] = {};
// [campfire] pair_one_pose: the left eye just drawn waits here for its pair's right eye (only whole pairs go to the projection); the head pose
// both eyes of the pair are drawn at - taken at the left eye's frame, given to the right eye's camera (OpenCampfireFrame, PairEyes, CloseFrame)
LastEye g_leftNext = {};
XrPosef g_pairPose[2] = {};
ULONGLONG g_pairPoseAt = 0;
bool g_pairPoseNow = false;              // this frame's eye is the pair's second: drawn at g_pairPose
std::atomic<int> g_campNextEye{0};       // the eye the menu scene draws next (the last present's other)
const XrPosef& DrawnPose(int e) { return g_pairPoseNow ? g_pairPose[e] : g_views[e].pose; }   // (OpenFrame clears g_pairPoseNow: a world's frame never at the held pose)
// A swapchain image acquired whose wait ran out: waited for again next time (NextImage).
struct PendingImage { XrSwapchain sc; uint32_t idx; };
PendingImage g_pendingImg[16];
bool g_copied[2] = {};
XrFovf g_fovUsed[2] = {};
eyefov::Window g_winUsed[2];   // [openxr] runtime_fov: where the runtime's own view lies in each eye's picture (OpenFrame); whole = the picture
// [render] foveated (vr/foveation.h): each eye's frustum as drawn, its own straight-ahead in that frame (tangents; 0, 0 unless canted) and
// the view the headset shows of it (the runtime's own, or the hand's with fov_override_centred; seenOk false: canted, not known) - OpenFrame
xr::EyeLens g_lens[2];
XrQuaternionf g_lensQ[2] = {{0, 0, 0, 1}, {0, 0, 0, 1}};   // ... the frame each eye is drawn in (the eye's own turn; canted: the head's), in g_space
// [render] foveated + foveated_gaze: the eyes' gaze (XR_EXT_eye_gaze_interaction) - asked for only then. g_gazeExt: the extension enabled;
// g_gazeSys: the system says it has an eye tracker; this frame's gaze in g_space (g_gazeOk: tracked, timed, fresh). No gaze is ever logged,
// only how many samples were usable (vr/foveation.h).
bool g_gazeExt = false, g_gazeSys = false, g_gazeOk = false, g_gazeSeen = false;
// ... the runtime offered the extension at this session's start; the "switched on in a session that did not ask" line said (eye_gaze_ask.h)
std::atomic<bool> g_gazeOffered{false};
bool g_gazeRestartTold = false;
XrAction g_aGaze = XR_NULL_HANDLE;
XrSpace g_gazeSpace = XR_NULL_HANDLE;
XrQuaternionf g_gazeQ = {0, 0, 0, 1};
struct GazeCount { uint32_t usable = 0, inactive = 0, untracked = 0, untimed = 0, stale = 0; } g_gazeN;
ULONGLONG g_gazeLineAt = 0;
// [openxr] views_3d (vr/views3d.h)
int g_viewsMode = 0;      // what vrcam asked the next pair to be (xr.h SetViewsMode): kViewsHead, kViewsWindow, kViewsRoom
PointerAtFn g_pointerAt = nullptr;   // vrcam's: the ground under the game's mouse in F1 / F3 (xr.h)
int g_pairMode = 0;       // what the open pair is (OpenFrame)
// [campfire] character creation's scene in stereo (from D2R VR Unleashed, bearstonem/d2r-pcvr, Kudlatytrue - MPL 2.0; vr/campfire_unleashed.h):
// the menus draw no pair, so the camera opens the headset's frame for the left eye (OpenCampfireFrame) and each present copies its eye,
// the right eye's ending the frame. Never the flat picture meanwhile.
std::atomic<bool> g_campfire{false};
std::atomic<uint32_t> g_campfireNoFrame{0};   // the campfire's presents in a row that found no frame open (CampfireFailing)
std::atomic<bool> g_campfireBoardHit{false};  // the laser on the campfire's menu board (its own click; the hand's pick stays off)
std::atomic<bool> g_campfireBoardFailed{false};   // the board not to be had for 90 frames: the menu stays as the game draws it until the scene is left
int g_campfireBoardMissing = 0;                   // (frames in a row the board wanted but not hung)
std::atomic<bool> g_campfireIdle{false};          // the last open asked for nothing to be drawn (shouldRender false)
std::atomic<bool> g_campfireFresh{false};         // the scene just came up: an eye not drawn in it yet is not shown (CloseFrame)
std::atomic<bool> g_campfireFrame{false};         // the frame open now is one OpenCampfireFrame opened (only that one is ended when the scene goes)
views3d::Anchor g_winAnchor;    // where F1's window stands (held to the gaze first, brought round after a second 60 degrees off)
views3d::Window g_win{};
views3d::WindowEyes g_winEyes{};
views3d::Placed g_winAt{};
bool g_winOk = false;
int g_lastMode = 0;       // the mode of the last pair that was opened (a window comes up in front of the gaze again after another view)
float g_floorY = 0.0f;    // F3: the room's floor in the layer's space, when the runtime's STAGE gave it
bool g_floorOk = false;
// F4: the floor as last seen in the layer's space (g_floorY while it is known, kept through a frame without it; forgotten at a
// recentre, when the space may have moved): with a T-pose measurement in force, the standing eyes stand this far over it (PairEyes).
float g_floorHeldY = 0.0f;
bool g_floorHeldOk = false;
bool g_posHeld = false;   // the runtime gave no place for the eyes this frame: they are held at the recentre's point (rotation only)
uint32_t g_epoch = 0;     // moves each time the layer's space was recentred (the runtime's, ours, F11) or jumped: F3's diorama is put again

// Our own copy list on the game's queue: a ring of allocators behind one fence.
// Sixteen: a pair frame takes up to five lists (two eyes, the toolbar, the map, the belt's balls);
// with four the fifth waited for this frame's first, which the replay can hold on the game's
// queue - 100 ms every frame, 9 frames/s (2026-10-10). A list's allocator comes round again
// only three frames on.
constexpr int kAllocs = 16;
ID3D12CommandAllocator* g_alloc[kAllocs] = {};
UINT64 g_allocDone[kAllocs] = {};
int g_allocAt = 0;
ID3D12GraphicsCommandList* g_list = nullptr;
ID3D12Fence* g_fence = nullptr;
UINT64 g_fenceV = 0;
HANDLE g_fenceEvt = nullptr;

// The flat picture (menus, panels, loading): put in the room where the head looks when it
// comes up - a panel opened in first person stands where it was opened - level, at
// [openxr] flat_distance_m, and stays there.
float g_monoYaw = 0.0f;
XrVector3f g_monoPos{};
bool g_monoAnchored = false;
// [openxr] menus_wait_tracking (vr/anchor_gate.h), the frame loop's: may the flat picture and a menu's panel be placed in the room now
bool g_anchorReady = true;
anchorgate::Ready g_anchorGate;
anchorgate::Refocus g_refocus;
int g_lastDrawn = 0;   // the kind of the last frame that went out
// A panel open in a game (inventory, trade, stash...; vrcam's SetPanelOpen): the flat picture
// stands at FlatVR's "Screen distance while a panel is open" ([screen] menu_distance_m) instead -
// the square window's interface is as wide as the picture, and at the menus' distance its sides
// were out of view (2026-10-12). Eased there and back as FlatVR eases its screen (FlatDistance).
std::atomic<bool> g_panelOpen{false};
// [openxr] laser: what the flat picture shows are menus (vrcam's SetLaserWanted: a panel open in a game,
// or no game), and where the last frame hung it - the laser's surface (CloseFrame; not after a pair).
std::atomic<bool> g_laserWanted{false};
// [openxr] headset_settings: the settings panel is up (xr_headset_settings.h): the laser stands down, the hands are the panel's.
std::atomic<bool> g_hsOpen{false};
wchar_t g_iniPath[MAX_PATH] = L"";   // d2r_vr.ini, as LoadSettings was given it
// crop: what part of the window the quad shows, as fractions of it (l, t, r, b) - all of it but for the inventory cut out on the hand
// ([openxr] hand_inventory), where the laser's point on the quad is the cut's place in the window.
// hole: rows of the quad (its own 0..1, top down) the laser passes through to what lies behind - [campfire] board_as_menus: the creation strip's empty
// middle, where the heroes stand (the hand's pick there, not the board); {-1, -1}: none
struct FlatShown { XrPosef pose; XrExtent2Df size; bool ok; float crop[4] = {0.0f, 0.0f, 1.0f, 1.0f}; float hole[2] = {-1.0f, -1.0f}; };
FlatShown g_flatShown{};
// [openxr] menu_3d: where a menu's panel hangs in a pair's frame (HangPanel) - the flat picture's
// rules, kept apart from it; anchored again at a recentre.
struct PanelPlace { bool anchored = false; float yaw = 0.0f; XrVector3f pos{}; double shownUs = 0.0, offSince = 0.0; bool told = false; };
PanelPlace g_panelPlace;
// [cinema] world_screen (vr/unleashed_cinema_screen.h): while one of the game's cinematics plays the flat picture is a big screen -
// placed once in front at eye height as the cinematic starts, then held in the room (no bringing round to the gaze); placed anew at a
// recentre (F11, g_epoch) and while the head is not yet tracked ([openxr] menus_wait_tracking). The draw thread's (CloseFrame).
struct CinemaPlace { bool placed = false; uint32_t epoch = 0; float yaw = 0.0f; XrVector3f pos{}; };
CinemaPlace g_cinemaPlace;
// [openxr] panel_grab (vr/panel_grab.h): the panel's place in the room while it is carried or once it was put somewhere this opening (or opened
// at the kept place); not ok: HangPanel's own place. g_panelSpotAgain: a recentre / the focus back - placed afresh from the kept place.
panelgrab::Panel g_panelSpot;
bool g_panelSpotAgain = false;
// [openxr] hand_inventory: vrcam says the inventory hangs on the left hand now (SetHandInventory: in force, vr/hand_inventory.h). HangPanel
// puts the panel there; the laser is the right hand's and the left stick never parks it.
std::atomic<bool> g_handInvUp{false};
std::atomic<bool> g_handInvHung{false};   // the last HangPanel put it on the hand (cleared when vrcam takes it off: SetHandInventory(false))
struct HandHeld { XrPosef pose{}; XrExtent2Df size{}; double atUs = 0.0; };
HandHeld g_handHeld;   // its last place on the hand: kept a second while the left controller is not located (a blink of tracking)
uint32_t g_handTold = 0;   // the log's lines of it (at most 40)
std::atomic<bool> g_handFront{false};   // the button beside it put it in front, full size: so it opens until the button again ([openxr] hand_inventory_front)
std::atomic<int> g_frontSaveWant{-1};     // the choice to write to the ini (-1 none), on a thread of its own (FrontSave)
std::atomic<bool> g_frontSaving{false};
std::atomic<bool> g_cutReset{false};    // SetHandInventory(false): the cut is found afresh the next time (the draw thread resets it)
// The inventory window cut out of the interface (handinv::Biggest, the Evil Islands way): a row of every grid cell's height copied from the
// interface's texture into a buffer we read, a second apart, on our list on the game's queue (where the texture is drawn from); the cells'
// transmittance read when the copy is done, frames later - never waited for.
struct HandCut {
    ID3D12Resource* rb = nullptr;
    UINT64 bytes = 0, doneAt = 0;
    uint32_t w = 0, h = 0;
    int gw = 0, gh = 0;
    UINT pitch = 0, stride = 0;
    bool pending = false;
    double askedUs = 0.0, steppedUs = 0.0;
    handinv::Steady steady;
    handinv::Box box;
    uint32_t told = 0;
};
HandCut g_cut;
struct BtnShown { XrPosef pose{}; float side = 0.0f; bool ok = false; };
BtnShown g_btnShown;   // the button as the last frame hung it (the laser's second surface)
struct KbShown { XrPosef pose{}; float w = 0.0f, h = 0.0f; bool ok = false; };
KbShown g_kbShown;     // [openxr] name_keyboard: the keyboard's board as the last frame hung it (the laser's third surface)
bool g_kbClosed = false, g_kbCampfireOpen = false;   // ... Close pressed (until the box comes up anew); [campfire]: the name box clicked
uint32_t g_kbClosedEpoch = 0;
int g_kbLit = -1;                                    // ... the key under the laser (LaserStep), -1 none
framevr::keyboard::Typist g_kbTypist;
XrCompositionLayerQuad g_btnLayer{XR_TYPE_COMPOSITION_LAYER_QUAD};
// [render] ui_band_corner_icons (vr/band_icons.h): the strip of the square and the 16:9 icon as the last frame hung it over the menu's panel (the laser's
// fourth surface), its layer, and the ini write of a click on a thread of its own (BandSave, as the inventory's button's FrontSave)
struct LayShown { XrPosef pose{}; float w = 0.0f, h = 0.0f; bool ok = false; };
LayShown g_layShown;
XrCompositionLayerQuad g_layLayer{XR_TYPE_COMPOSITION_LAYER_QUAD};
std::atomic<int> g_bandSaveWant{-1};   // the mode to write (-1 none)
std::atomic<bool> g_bandSaving{false};

// The body the camera is held to (lean_m): where the head is over the floor, as far as a
// lean goes - the head may lean round it, and walking off in the room drags it along
// instead of taking the camera out of the hero (2026-10-10). Room space, set at the recentre.
float g_bodyX = 0.0f, g_bodyZ = 0.0f;
std::atomic<ULONGLONG> g_bodyHeldAt{0};   // [openxr] roomscale_walk: the room walk holds the body still (HoldBody, a 2.5 s lease: longer than the walker's own 2 s gap,
                                          // so a hitch never lets lean_m drag the body behind its back - the view jumped and the hero chased it)

// Recentre: the yaw and the point between the eyes taken as straight ahead.
std::atomic<bool> g_recentre{true};
// Taken only from a tracked pose on a frame that renders (the first frames after xrBeginSession
// gave the untracked identity: 'yaw -0.0, the head at 0 0 0', 2026-10-10), and after a runtime
// recentre only from its changeTime on: in the new space, not the old one.
XrTime g_recentreAfter = 0;
XrReferenceSpaceType g_spaceType = XR_REFERENCE_SPACE_TYPE_LOCAL;   // what g_space was made as
int g_framesRunning = 0;   // frames since xrBeginSession
// The head's yaw in the last stereo pair's views from the recentre - what PairEyes turns the eyes
// by - for vrcam's body (PairHeadYaw): one zero for the view and the body (2026-10-10).
std::atomic<float> g_pairYaw{0.0f};
std::atomic<ULONGLONG> g_pairYawAt{0};   // GetTickCount64 when taken, 0 = none
std::atomic<bool> g_pairOpen{false};
std::atomic<bool> g_pairMissed{false};   // the last pair asked for did not open: its yaw kept 2 s, as vrcam keeps its eyes
// The pair's frame was opened and closed empty (the runtime said not to render, or no views):
// its presents open no flat frame of their own - a second xrWaitFrame a pair halved the game to
// 45 pairs/s whenever the headset was not showing it (2026-10-10).
bool g_pairSpent = false;     // a native pair's frame is open (BeginPair ok .. EndPair): its yaw holds however long a pass takes
float g_cYaw = 0.0f;
XrVector3f g_cPos{};

// 10 s statistics
struct Stats { uint32_t frames = 0, pairs = 0, monos = 0, noRender = 0, noViews = 0; double waitUs = 0, waitMax = 0, frameUs = 0; ULONGLONG since = 0; } g_st;
double g_lastWaitUs = 0;   // what xrWaitFrame blocked for the frame being made ([autotune]: a frame's own time is its interval less this)
// [autotune]: an int key a run is trying (vr/auto_tune_run.h Forced), else the file's
int IniIntRun(const wchar_t* sec, const wchar_t* key, int def, const wchar_t* ini) {
    float v = 0.0f;
    if (autotunerun::Forced(sec, key, &v)) return (int)std::lround(v);
    return (int)GetPrivateProfileIntW(sec, key, def, ini);
}
double g_beginUs = 0.0;
PairTiming g_clock{};   // the pair's time inside our calls (xr.h LastPairTiming), reset by BeginPair
xrfail::Streak g_failStreak[3];   // xrWaitFrame, xrBeginFrame, xrEndFrame: the runtime's failed frames in a row (xr_failure.h)
xrfail::Restarts g_restarts;      // sessions made again after a failure

double UsNow() {
    static LARGE_INTEGER f = [] { LARGE_INTEGER q; QueryPerformanceFrequency(&q); return q; }();
    LARGE_INTEGER c;
    QueryPerformanceCounter(&c);
    return (double)c.QuadPart * 1e6 / (double)f.QuadPart;
}

const char* Res(XrResult r) {
    static char b[XR_MAX_RESULT_STRING_SIZE];
    if (g_inst && xrResultToString(g_inst, r, b) == XR_SUCCESS) return b;
    snprintf(b, sizeof b, "XrResult %d", (int)r);
    return b;
}
// A failed call to the log, once per call site and result.
// Our swapchains alive in the session, by kind (vr/chain_count.h): each one made is told here, and each destroyed (DestroyChain, the reaper's too).
chaincount::Tally<XrSwapchain> g_chains;
// A live session end (vr/session_end.h): while Teardown runs, a swapchain is not destroyed in the game's present but handed to the end's own thread
// (Virtual Desktop's xrDestroySwapchain waits for the game's queue with no limit - the 2026-10-31 freeze at on=0).
bool g_deferDestroy = false;
std::vector<XrSwapchain> g_goneChains;
void DestroyChain(XrSwapchain sc) {
    if (!sc) return;
    monitorlayers::Forget();   // ([render] monitor_panels: the frame noted may show its image)
    g_chains.Gone(sc);
    if (g_deferDestroy) { g_goneChains.push_back(sc); return; }
    xrDestroySwapchain(sc);
}

bool Ok(XrResult r, const char* what) {
    if (XR_SUCCEEDED(r)) return true;
    gpufault::Check(g_dev, what);   // a call failed: is the device gone? (the first time it is, the report is written)
    static std::vector<std::pair<const char*, int>> told;
    for (const auto& t : told) if (t.first == what && t.second == (int)r) return false;
    if (told.size() < 64) told.push_back({what, (int)r});
    if (r == XR_ERROR_LIMIT_REACHED) {   // the runtime's most swapchains (SteamVR: 16 a session): which of ours hold them
        char b[192];
        g_chains.Describe(b, sizeof b);
        LogF("vrcam: openxr - %s failed: %s - ours alive: %u (%s)", what, Res(r), (unsigned)g_chains.Live(), b);
        return false;
    }
    LogF("vrcam: openxr - %s failed: %s", what, Res(r));
    return false;
}

// The game's D3D12 device is gone (vr/gpu_fault.h): nothing of D3D12 or the runtime is touched again - the game ends in a moment on its own failed check, and a call
// on a removed device only fails (or waits for a runtime that is failing too).
bool DeviceLost() {
    if (!gpufault::Removed()) return false;
    static bool told = false;
    if (!told) {
        told = true;
        g_running.store(false);
        Log("vrcam: openxr - the D3D12 device was removed: no frame is submitted and nothing is copied from now on (the report is just above, and in d2r_vr_gpu_fault.txt in the logs folder)");
    }
    return true;
}

const char* StateName(XrSessionState s) {
    switch (s) {
        case XR_SESSION_STATE_IDLE: return "idle";
        case XR_SESSION_STATE_READY: return "ready";
        case XR_SESSION_STATE_SYNCHRONIZED: return "synchronized";
        case XR_SESSION_STATE_VISIBLE: return "visible";
        case XR_SESSION_STATE_FOCUSED: return "focused";
        case XR_SESSION_STATE_STOPPING: return "stopping";
        case XR_SESSION_STATE_LOSS_PENDING: return "loss pending";
        case XR_SESSION_STATE_EXITING: return "exiting";
        default: return "unknown";
    }
}

const char* FormatName(int64_t f) {
    switch ((DXGI_FORMAT)f) {
        case DXGI_FORMAT_R8G8B8A8_UNORM: return "R8G8B8A8_UNORM";
        case DXGI_FORMAT_R8G8B8A8_UNORM_SRGB: return "R8G8B8A8_UNORM_SRGB";
        case DXGI_FORMAT_B8G8R8A8_UNORM: return "B8G8R8A8_UNORM";
        case DXGI_FORMAT_B8G8R8A8_UNORM_SRGB: return "B8G8R8A8_UNORM_SRGB";
        case DXGI_FORMAT_R10G10B10A2_UNORM: return "R10G10B10A2_UNORM";
        case DXGI_FORMAT_R16G16B16A16_FLOAT: return "R16G16B16A16_FLOAT";
        case DXGI_FORMAT_R11G11B10_FLOAT: return "R11G11B10_FLOAT";
        default: { static char b[32]; snprintf(b, sizeof b, "DXGI format %d", (int)f); return b; }
    }
}

// The copy needs the same family of formats (a plain CopyTextureRegion casts within
// one typeless group). The back buffer's values are already gamma-encoded: an 8-bit
// one goes into the _SRGB format of its family, so the runtime reads them as what
// they are.
int Family(DXGI_FORMAT f) {
    switch (f) {
        case DXGI_FORMAT_R8G8B8A8_TYPELESS: case DXGI_FORMAT_R8G8B8A8_UNORM: case DXGI_FORMAT_R8G8B8A8_UNORM_SRGB: return 1;
        case DXGI_FORMAT_B8G8R8A8_TYPELESS: case DXGI_FORMAT_B8G8R8A8_UNORM: case DXGI_FORMAT_B8G8R8A8_UNORM_SRGB: return 2;
        case DXGI_FORMAT_R10G10B10A2_TYPELESS: case DXGI_FORMAT_R10G10B10A2_UNORM: return 3;
        case DXGI_FORMAT_R16G16B16A16_TYPELESS: case DXGI_FORMAT_R16G16B16A16_FLOAT: return 4;
        default: return 0;
    }
}
int64_t PickFormat(DXGI_FORMAT bb) {
    const int fam = Family(bb);
    if (!fam) return 0;
    const DXGI_FORMAT best = fam == 1 ? DXGI_FORMAT_R8G8B8A8_UNORM_SRGB : fam == 2 ? DXGI_FORMAT_B8G8R8A8_UNORM_SRGB
                           : fam == 3 ? DXGI_FORMAT_R10G10B10A2_UNORM : DXGI_FORMAT_R16G16B16A16_FLOAT;
    for (int64_t f : g_formats) if (f == best) return f;
    for (int64_t f : g_formats) if (Family((DXGI_FORMAT)f) == fam) return f;
    return 0;
}

// -- small rotations (x, y, z, w) ---------------------------------------------
XrVector3f Rot(const XrQuaternionf& q, XrVector3f v) {
    const XrVector3f u{q.y * v.z - q.z * v.y + q.w * v.x, q.z * v.x - q.x * v.z + q.w * v.y, q.x * v.y - q.y * v.x + q.w * v.z};
    return {v.x + 2.0f * (q.y * u.z - q.z * u.y), v.y + 2.0f * (q.z * u.x - q.x * u.z), v.z + 2.0f * (q.x * u.y - q.y * u.x)};
}
XrQuaternionf Mul(const XrQuaternionf& a, const XrQuaternionf& b) {   // b first, then a
    return {a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y, a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x,
            a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w, a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z};
}
XrQuaternionf Yaw(float a) { return {0.0f, sinf(0.5f * a), 0.0f, cosf(0.5f * a)}; }   // about +y: + turns left
float YawOf(const XrQuaternionf& q) {
    const XrVector3f f = Rot(q, {0.0f, 0.0f, -1.0f});
    return atan2f(-f.x, -f.z);
}

// -- FlatVR --------------------------------------------------------------------
// FlatVR's head sample moves while FlatVR runs (D2R VR Settings reads it the same way).
uint32_t FlatVRCounter(bool* running) {
    *running = false;
    HANDLE m = OpenFileMappingW(FILE_MAP_READ, FALSE, FLATVR_HEAD_SAMPLE_NAME);
    if (!m) return 0;
    uint32_t c = 0;
    if (const FlatVRHeadSample* s = (const FlatVRHeadSample*)MapViewOfFile(m, FILE_MAP_READ, 0, 0, sizeof(FlatVRHeadSample))) {
        *running = s->version == FLATVR_HEAD_SAMPLE_VERSION;
        c = s->counter;
        UnmapViewOfFile(s);
    }
    CloseHandle(m);
    return c;
}
// Stopped through Game Link (BodyWalk's request_flatvr_running), then until its
// head sample stands still for half a second (5 s at most): FlatVR holds the headset.
// Does it hold the headset? Its head sample moves (a FlatVR left open with none stands still).
bool FlatVRMoves() {
    bool running = false;
    const uint32_t a = FlatVRCounter(&running);
    for (int i = 0; i < 6; ++i) {
        Sleep(100);
        if (FlatVRCounter(&running) != a) return true;
    }
    return false;
}
// True: the session may start; false: FlatVR holds the headset and nothing can stop it ([openxr] busy_guard).
bool StopFlatVR() {
    bool running = false;
    uint32_t last = FlatVRCounter(&running);
    if (!running) { Log("vrcam: openxr - FlatVR is not running"); return true; }
    uint32_t caps = 0;
    const bool canStop = link::HostAlive(&caps) && (caps & BW_LINK_CAP_FLATVR_RUNNING);
    if (!canStop) {
        const bool moves = g_cfg.busyGuard && FlatVRMoves();
        if (flatgate::Decide(true, false, moves, g_cfg.busyGuard) == flatgate::Act::Refuse) {
            Log("vrcam: openxr - FlatVR runs, holds the headset (its head sample moves) and BodyWalk's Game Link is not there to stop it (BodyWalk Lite?): no session is started "
                "(a second one gets no frames); tried again every 10 s while FlatVR runs");
            return false;
        }
        Log("vrcam: openxr - FlatVR runs but BodyWalk's Game Link is not there to stop it - the session may not get the headset");
        return true;
    }
    link::RequestFlatVR(false);
    g_flatVrStopped = true;
    const ULONGLONG t0 = GetTickCount64();
    ULONGLONG still = t0;
    while (GetTickCount64() - t0 < 5000) {
        Sleep(100);
        const uint32_t c = FlatVRCounter(&running);
        if (c != last) { last = c; still = GetTickCount64(); }
        if (GetTickCount64() - still >= 500) break;
    }
    LogF("vrcam: openxr - FlatVR stopped through Game Link (%.1f s)", (GetTickCount64() - t0) / 1000.0);
    Sleep(300);
    return true;
}

// -- the controllers: our own actions, published for BodyWalk -------------------
// Grip and aim poses, triggers, grips, sticks and the face buttons of both hands,
// suggested for the controllers OpenXR runtimes have. Read once a frame at the
// frame's display time and written into Game Link's XrInput: BodyWalk takes them
// in place of FlatVR's (gestures, the Mapping, the virtual pad).
XrActionSet g_actSet = XR_NULL_HANDLE;
XrAction g_aGrip = XR_NULL_HANDLE, g_aAim = XR_NULL_HANDLE, g_aTrigger = XR_NULL_HANDLE, g_aTriggerClick = XR_NULL_HANDLE,
         g_aSqueeze = XR_NULL_HANDLE, g_aStick = XR_NULL_HANDLE, g_aStickClick = XR_NULL_HANDLE, g_aPrimary = XR_NULL_HANDLE,
         g_aSecondary = XR_NULL_HANDLE, g_aMenu = XR_NULL_HANDLE;
XrAction g_aSqueezeForce = XR_NULL_HANDLE;   // the Index grip's force ([openxr] index_grip_force); bound on Index only
// A spare thumbstick, bound to the same inputs as g_aStick under a name no saved binding knows (vr/xr_stick_check.h): SteamVR keeps bindings per program and per
// action, so a binding saved for D2RLoader.exe by another mod can leave g_aStick with no source. Read in its place only where the runtime says the first has
// none and the spare has (g_stickSpare), nowhere else.
XrAction g_aStickSpare = XR_NULL_HANDLE;
bool g_stickSpare = false;                                  // the spare is the thumbstick (xrstick::UseSpare)
xrstick::Verdict g_stickVerdict = xrstick::Verdict::Unknown;
ULONGLONG g_stickCheckAt = 0;                               // the next look while the verdict is unknown (tick count)
int g_stickChecks = 0;
// The finger ON a control (capacitive touch): bound on the controllers that have it (Touch - PS VR2 on SteamVR is one - and Index), nothing on the others.
// Read into g_touch (vr/direct_input.h TouchBit) for the layout's "<control>_touch" lines; BodyWalk is not given them.
XrAction g_aTouchTrigger = XR_NULL_HANDLE, g_aTouchStick = XR_NULL_HANDLE, g_aTouchPrimary = XR_NULL_HANDLE, g_aTouchSecondary = XR_NULL_HANDLE;
uint32_t g_touch[2] = {};     // the last frame's TouchBit bits of each hand
int g_touchLooked[2] = {};    // frames a controller was in the hand with no touch input reported (told once)
bool g_touchSaid[2] = {};     // this hand's touch inputs told in the log
bool g_frameExt = false;   // XR_VALVE_frame_controller_interaction enabled in this instance ([openxr] frame_profile)
// [render] lens_mask (vr/lens_mask.h): the runtime's hidden-area mesh of each eye (XR_KHR_visibility_mask, enabled whenever offered: asking for it
// changes nothing). Fetched when the session is made and again on XrEventDataVisibilityMaskChangedKHR; read by the draw thread under g_visLock.
bool g_visExt = false;
PFN_xrGetVisibilityMaskKHR g_xrGetVisMask = nullptr;
SRWLOCK g_visLock = SRWLOCK_INIT;
xr::VisMask g_vis[2];
uint32_t g_visGen = 0;
// One view's mesh (eye 0 / 1) asked of the runtime: two calls (the sizes, then the data). False: none (said once a session)
bool FetchVisMask(uint32_t eye, const char* why) {
    if (!g_visExt || !g_xrGetVisMask || !g_session || eye > 1) return false;
    XrVisibilityMaskKHR m{XR_TYPE_VISIBILITY_MASK_KHR};
    XrResult r = g_xrGetVisMask(g_session, XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO, eye, XR_VISIBILITY_MASK_TYPE_HIDDEN_TRIANGLE_MESH_KHR, &m);
    std::vector<XrVector2f> v;
    std::vector<uint32_t> idx;
    if (XR_SUCCEEDED(r) && m.vertexCountOutput && m.indexCountOutput) {
        v.resize(m.vertexCountOutput);
        idx.resize(m.indexCountOutput);
        m.vertexCapacityInput = (uint32_t)v.size();
        m.vertices = v.data();
        m.indexCapacityInput = (uint32_t)idx.size();
        m.indices = idx.data();
        r = g_xrGetVisMask(g_session, XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO, eye, XR_VISIBILITY_MASK_TYPE_HIDDEN_TRIANGLE_MESH_KHR, &m);
        v.resize(XR_SUCCEEDED(r) ? std::min<size_t>(v.size(), m.vertexCountOutput) : 0);
        idx.resize(XR_SUCCEEDED(r) ? std::min<size_t>(idx.size(), m.indexCountOutput) : 0);
    }
    AcquireSRWLockExclusive(&g_visLock);
    xr::VisMask& o = g_vis[eye];
    o.xy.resize(v.size() * 2);
    for (size_t i = 0; i < v.size(); ++i) { o.xy[2 * i] = v[i].x; o.xy[2 * i + 1] = v[i].y; }
    o.idx = idx;
    o.gen = ++g_visGen;
    ReleaseSRWLockExclusive(&g_visLock);
    LogF("vrcam: openxr - lens mask: the runtime's hidden-area mesh of the %s eye (%s): %zu triangles, %zu vertices%s", eye ? "right" : "left", why,
         idx.size() / 3, v.size(), XR_SUCCEEDED(r) ? (idx.empty() ? " - EMPTY: nothing hidden in this eye" : "") : " - the call FAILED: no mask in this eye");
    return !idx.empty();
}
XrAction g_aHaptic = XR_NULL_HANDLE;   // output: a pulse in a controller ([openxr] haptics, vr/haptics.cpp)
// [openxr] haptics_hand_actions: instead of the one action filtered by hand, an action per hand ([0] left, [1] right) with only that
// hand's motor bound - some runtimes routed a hand-filtered pulse to the wrong hand (bearstonem/d2r-pcvr, steamvr/haptic_actions.h).
XrAction g_aHapticHand[2] = {};
// [openxr] haptics_stop: the timer that stops each pulse (vr/haptic_stop.h); kept for the process's life. g_hapticStopLock guards the
// session and actions it uses: Teardown takes it exclusively and clears g_hapticStopOk before they go.
hapticstop::Timer* const g_hapticTimer = new hapticstop::Timer;
SRWLOCK g_hapticStopLock = SRWLOCK_INIT;
bool g_hapticStopOk = false;
XrPath g_handPath[2] = {XR_NULL_PATH, XR_NULL_PATH};   // /user/hand/left, /user/hand/right
XrSpace g_gripSpace[2] = {}, g_aimSpace[2] = {}, g_viewSpace = XR_NULL_HANDLE;
// What BodyWalk gets is in the room's STAGE space, the floor at 0, as FlatVR gives it (its jump
// and squat go by the head's height); no stage: LOCAL.
XrSpace g_roomSpace = XR_NULL_HANDLE;
// Bare hands (XR_EXT_hand_tracking): a hand the runtime tracks itself, no controller in it. A
// runtime may make a controller of it (a pinch for the trigger): its buttons fired the game's
// actions (2026-10-10). Unless [openxr] bare_hands=1 such a hand presses nothing and is no hand
// for BodyWalk. Only with XR_EXT_hand_tracking_data_source, which says a hand is seen free:
// without it a runtime may build the hand from the controller held in it (SteamVR does) and
// every controller would count as a bare hand - then hands are taken as controllers, as before.
bool g_handSourceExt = false;
XrHandTrackerEXT g_handTracker[2] = {};
PFN_xrCreateHandTrackerEXT g_xrCreateHandTracker = nullptr;
PFN_xrDestroyHandTrackerEXT g_xrDestroyHandTracker = nullptr;
PFN_xrLocateHandJointsEXT g_xrLocateHandJoints = nullptr;
int g_bareSaid[2] = {-1, -1};
bool g_actionsOk = false;
bool g_inSent = false;     // XrInput written this session: its end is told too
D2RVR_XrInput g_inNow{};   // the last frame's, for vrcam's own arms
bool g_menuIsOptions = false;   // PS VR2 under the Touch profile: the left menu action is the RIGHT controller's Options button (told in the log; nothing is moved)
char g_runtimeName[XR_MAX_RUNTIME_NAME_SIZE] = {};   // the runtime's own name ("Oculus", "SteamVR/OpenXR"): [openxr] hand_trackers
char g_systemName[XR_MAX_SYSTEM_NAME_SIZE] = {};   // the runtime's name for the headset ("SteamVR/OpenXR : playstation_vr2"): the log's reading of a controller that shows as another

XrPath Path(const char* s) {
    XrPath p = XR_NULL_PATH;
    xrStringToPath(g_inst, s, &p);
    return p;
}
XrAction MakeAction(const char* name, const char* shown, XrActionType type) {
    XrActionCreateInfo ci{XR_TYPE_ACTION_CREATE_INFO};
    strcpy_s(ci.actionName, name);
    strcpy_s(ci.localizedActionName, shown);
    ci.actionType = type;
    ci.countSubactionPaths = 2;
    ci.subactionPaths = g_handPath;
    XrAction a = XR_NULL_HANDLE;
    Ok(xrCreateAction(g_actSet, &ci, &a), "xrCreateAction");
    return a;
}
// One controller's bindings: (action, path) pairs, both hands spelled out. A
// profile the runtime does not know is refused whole: logged, the others go on.
// `touch`: the profile's touch inputs, on top. A runtime that refuses the whole list over them (a path it does not have) is asked again without them, so the
// controller's buttons, sticks and poses never depend on the touch.
void Suggest(const char* profile, std::initializer_list<std::pair<XrAction, const char*>> list,
             std::initializer_list<std::pair<XrAction, const char*>> touch = {}) {
    std::vector<XrActionSuggestedBinding> b;
    for (const auto& [a, path] : list) if (a) b.push_back({a, Path(path)});
    const size_t base = b.size();
    for (const auto& [a, path] : touch) if (a) b.push_back({a, Path(path)});
    XrInteractionProfileSuggestedBinding sb{XR_TYPE_INTERACTION_PROFILE_SUGGESTED_BINDING};
    sb.interactionProfile = Path(profile);
    sb.countSuggestedBindings = (uint32_t)b.size();
    sb.suggestedBindings = b.data();
    XrResult r = xrSuggestInteractionProfileBindings(g_inst, &sb);
    if (XR_FAILED(r) && b.size() > base) {
        LogF("vrcam: openxr - touch inputs for %s refused (%s): the profile goes without them", profile, Res(r));
        sb.countSuggestedBindings = (uint32_t)base;
        r = xrSuggestInteractionProfileBindings(g_inst, &sb);
    }
    if (XR_FAILED(r)) LogF("vrcam: openxr - bindings for %s refused: %s", profile, Res(r));
}

// [render] foveated: the eyes' gaze this frame (after xrSyncActions), located in g_space at the frame's display time - only when tracked,
// timed by the runtime and fresh (shared/unleashed_foveation.h GazeFresh, Bear's rule). A line every 10 s says how many were usable.
void SampleGaze(bool synced) {
    g_gazeOk = false;
    if (!g_gazeSpace || !g_aGaze) return;
    XrActionStatePose st{XR_TYPE_ACTION_STATE_POSE};
    XrActionStateGetInfo gi{XR_TYPE_ACTION_STATE_GET_INFO};
    gi.action = g_aGaze;
    if (!synced || XR_FAILED(xrGetActionStatePose(g_session, &gi, &st)) || !st.isActive) ++g_gazeN.inactive;
    else {
        XrEyeGazeSampleTimeEXT t{XR_TYPE_EYE_GAZE_SAMPLE_TIME_EXT};
        XrSpaceLocation l{XR_TYPE_SPACE_LOCATION};
        l.next = &t;
        const XrSpaceLocationFlags need = XR_SPACE_LOCATION_ORIENTATION_VALID_BIT | XR_SPACE_LOCATION_ORIENTATION_TRACKED_BIT;
        if (XR_FAILED(xrLocateSpace(g_gazeSpace, g_space, g_fs.predictedDisplayTime, &l)) || (l.locationFlags & need) != need) ++g_gazeN.untracked;
        else if (!t.time) ++g_gazeN.untimed;
        else if (!unleashed::foveation::GazeFresh(g_fs.predictedDisplayTime, t.time)) ++g_gazeN.stale;
        else {
            const XrQuaternionf& q = l.pose.orientation;
            const float n2 = q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w;
            if (std::isfinite(n2) && fabsf(n2 - 1.0f) < 0.02f) {
                g_gazeQ = q;
                g_gazeOk = true;
                ++g_gazeN.usable;
                if (!g_gazeSeen) { g_gazeSeen = true; Log("vrcam: openxr - eye gaze: the first tracked sample came - the sharp area follows the eyes"); }
            } else ++g_gazeN.untracked;
        }
    }
    const ULONGLONG now = GetTickCount64();
    if (!g_gazeLineAt) g_gazeLineAt = now;
    if (now - g_gazeLineAt >= 10000) {
        g_gazeLineAt = now;
        LogF("vrcam: openxr - eye gaze, 10 s: %u usable, %u not active, %u not tracked, %u with no time, %u too old%s", g_gazeN.usable, g_gazeN.inactive,
             g_gazeN.untracked, g_gazeN.untimed, g_gazeN.stale,
             g_gazeN.usable ? "" : " - none usable: on PS VR2 / SteamVR switch on PSVR2 Toolkit's eye tracking and SteamVR's 'Share eye tracking data'");
        g_gazeN = GazeCount{};
    }
}

bool MakeActions() {
    g_handPath[0] = Path("/user/hand/left");
    g_handPath[1] = Path("/user/hand/right");
    XrActionSetCreateInfo si{XR_TYPE_ACTION_SET_CREATE_INFO};
    strcpy_s(si.actionSetName, "d2rvr");
    strcpy_s(si.localizedActionSetName, "D2R VR");
    if (!Ok(xrCreateActionSet(g_inst, &si, &g_actSet), "xrCreateActionSet")) return false;
    g_aGrip = MakeAction("grip", "Hand", XR_ACTION_TYPE_POSE_INPUT);
    g_aAim = MakeAction("aim", "Pointer", XR_ACTION_TYPE_POSE_INPUT);
    g_aTrigger = MakeAction("trigger", "Trigger", XR_ACTION_TYPE_FLOAT_INPUT);
    g_aTriggerClick = MakeAction("trigger_click", "Trigger click", XR_ACTION_TYPE_BOOLEAN_INPUT);
    g_aSqueeze = MakeAction("squeeze", "Grip", XR_ACTION_TYPE_FLOAT_INPUT);
    g_aStick = MakeAction("stick", "Thumbstick", XR_ACTION_TYPE_VECTOR2F_INPUT);
    g_aStickSpare = MakeAction("thumbstick_xy", "Thumbstick (spare)", XR_ACTION_TYPE_VECTOR2F_INPUT);
    g_aStickClick = MakeAction("stick_click", "Thumbstick press", XR_ACTION_TYPE_BOOLEAN_INPUT);
    g_aPrimary = MakeAction("primary", "A / X", XR_ACTION_TYPE_BOOLEAN_INPUT);
    g_aSecondary = MakeAction("secondary", "B / Y", XR_ACTION_TYPE_BOOLEAN_INPUT);
    g_aMenu = MakeAction("menu", "Menu", XR_ACTION_TYPE_BOOLEAN_INPUT);
    g_aSqueezeForce = MakeAction("squeeze_force", "Grip force", XR_ACTION_TYPE_FLOAT_INPUT);
    g_aTouchTrigger = MakeAction("touch_trigger", "Trigger touch", XR_ACTION_TYPE_BOOLEAN_INPUT);
    g_aTouchStick = MakeAction("touch_stick", "Thumbstick touch", XR_ACTION_TYPE_BOOLEAN_INPUT);
    g_aTouchPrimary = MakeAction("touch_primary", "A / X touch", XR_ACTION_TYPE_BOOLEAN_INPUT);
    g_aTouchSecondary = MakeAction("touch_secondary", "B / Y touch", XR_ACTION_TYPE_BOOLEAN_INPUT);
    // Made and bound whether [openxr] haptics is ticked or not (it switches live, and an action cannot be
    // added to an attached set): ticked off, nothing is ever played through it.
    g_aHaptic = g_aHapticHand[0] = g_aHapticHand[1] = XR_NULL_HANDLE;
    if (g_cfg.hapticsHands) {   // one per hand, no subaction filter: the binding alone says which motor
        for (int h = 0; h < 2; ++h) {
            XrActionCreateInfo ci{XR_TYPE_ACTION_CREATE_INFO};
            strcpy_s(ci.actionName, h ? "haptic_right" : "haptic_left");
            strcpy_s(ci.localizedActionName, h ? "Right hand vibration" : "Left hand vibration");
            ci.actionType = XR_ACTION_TYPE_VIBRATION_OUTPUT;
            if (!Ok(xrCreateAction(g_actSet, &ci, &g_aHapticHand[h]), "xrCreateAction(haptic hand)")) g_aHapticHand[h] = XR_NULL_HANDLE;
        }
        if (!g_aHapticHand[0] || !g_aHapticHand[1]) g_aHapticHand[0] = g_aHapticHand[1] = XR_NULL_HANDLE;
    }
    if (!g_aHapticHand[0]) g_aHaptic = MakeAction("haptic", "Vibration", XR_ACTION_TYPE_VIBRATION_OUTPUT);
    LogF("vrcam: openxr - vibration: %s", g_aHapticHand[0] ? "an action for each hand ([openxr] haptics_hand_actions)" : "one action, by hand");
#define BOTH(a, p) {a, "/user/hand/left/input/" p}, {a, "/user/hand/right/input/" p}
#define MOTORS(a) {a, "/user/hand/left/output/haptic"}, {a, "/user/hand/right/output/haptic"},                   {g_aHapticHand[0], "/user/hand/left/output/haptic"}, {g_aHapticHand[1], "/user/hand/right/output/haptic"}   // every profile we suggest has a motor (a null action is left out)
    Suggest("/interaction_profiles/oculus/touch_controller",
            {BOTH(g_aGrip, "grip/pose"), BOTH(g_aAim, "aim/pose"), BOTH(g_aTrigger, "trigger/value"), BOTH(g_aSqueeze, "squeeze/value"),
             BOTH(g_aStick, "thumbstick"), BOTH(g_aStickSpare, "thumbstick"), BOTH(g_aStickClick, "thumbstick/click"),
             {g_aPrimary, "/user/hand/left/input/x/click"}, {g_aPrimary, "/user/hand/right/input/a/click"},
             {g_aSecondary, "/user/hand/left/input/y/click"}, {g_aSecondary, "/user/hand/right/input/b/click"},
             {g_aMenu, "/user/hand/left/input/menu/click"}, MOTORS(g_aHaptic)},
            {BOTH(g_aTouchTrigger, "trigger/touch"), BOTH(g_aTouchStick, "thumbstick/touch"),
             {g_aTouchPrimary, "/user/hand/left/input/x/touch"}, {g_aTouchPrimary, "/user/hand/right/input/a/touch"},
             {g_aTouchSecondary, "/user/hand/left/input/y/touch"}, {g_aTouchSecondary, "/user/hand/right/input/b/touch"}});
    Suggest("/interaction_profiles/valve/index_controller",
            {BOTH(g_aGrip, "grip/pose"), BOTH(g_aAim, "aim/pose"), BOTH(g_aTrigger, "trigger/value"), BOTH(g_aTriggerClick, "trigger/click"),
             BOTH(g_aSqueeze, "squeeze/value"), BOTH(g_aStick, "thumbstick"), BOTH(g_aStickSpare, "thumbstick"), BOTH(g_aStickClick, "thumbstick/click"),
             BOTH(g_aPrimary, "a/click"), BOTH(g_aSecondary, "b/click"), BOTH(g_aSqueezeForce, "squeeze/force"), MOTORS(g_aHaptic)},
            {BOTH(g_aTouchTrigger, "trigger/touch"), BOTH(g_aTouchStick, "thumbstick/touch"), BOTH(g_aTouchPrimary, "a/touch"), BOTH(g_aTouchSecondary, "b/touch")});
    Suggest("/interaction_profiles/htc/vive_controller",
            {BOTH(g_aGrip, "grip/pose"), BOTH(g_aAim, "aim/pose"), BOTH(g_aTrigger, "trigger/value"), BOTH(g_aTriggerClick, "trigger/click"),
             BOTH(g_aSqueeze, "squeeze/click"), BOTH(g_aStick, "trackpad"), BOTH(g_aStickSpare, "trackpad"), BOTH(g_aStickClick, "trackpad/click"), BOTH(g_aMenu, "menu/click"), MOTORS(g_aHaptic)});
    Suggest("/interaction_profiles/microsoft/motion_controller",
            {BOTH(g_aGrip, "grip/pose"), BOTH(g_aAim, "aim/pose"), BOTH(g_aTrigger, "trigger/value"), BOTH(g_aSqueeze, "squeeze/click"),
             BOTH(g_aStick, "thumbstick"), BOTH(g_aStickSpare, "thumbstick"), BOTH(g_aStickClick, "thumbstick/click"), BOTH(g_aMenu, "menu/click"), MOTORS(g_aHaptic)});
    Suggest("/interaction_profiles/khr/simple_controller",
            {BOTH(g_aGrip, "grip/pose"), BOTH(g_aAim, "aim/pose"), BOTH(g_aTrigger, "select/click"), BOTH(g_aMenu, "menu/click"), MOTORS(g_aHaptic)});
#undef BOTH
#undef MOTORS
    if (g_frameExt) {   // Steam Frame's own layout (vr/xr_profiles.h): the left hand's D-pad down / up are its face buttons
        std::vector<XrActionSuggestedBinding> b;
        for (const xrprofiles::Binding& fb : xrprofiles::kFrameBindings) {
            using xrprofiles::Act;
            const XrAction a = fb.act == Act::Grip ? g_aGrip : fb.act == Act::Aim ? g_aAim : fb.act == Act::Trigger ? g_aTrigger
                             : fb.act == Act::Squeeze ? g_aSqueeze : fb.act == Act::Stick ? g_aStick : fb.act == Act::StickClick ? g_aStickClick
                             : fb.act == Act::Primary ? g_aPrimary : fb.act == Act::Secondary ? g_aSecondary : fb.act == Act::Menu ? g_aMenu : g_aHaptic;
            if (a) b.push_back({a, Path(fb.path)});
            if (fb.act == Act::Stick && g_aStickSpare) b.push_back({g_aStickSpare, Path(fb.path)});   // the spare thumbstick, same input
        }
        XrInteractionProfileSuggestedBinding sb{XR_TYPE_INTERACTION_PROFILE_SUGGESTED_BINDING};
        sb.interactionProfile = Path(xrprofiles::kFrameProfile);
        sb.countSuggestedBindings = (uint32_t)b.size();
        sb.suggestedBindings = b.data();
        const XrResult r = xrSuggestInteractionProfileBindings(g_inst, &sb);
        LogF("vrcam: openxr - Steam Frame controllers: their own layout %s", XR_SUCCEEDED(r) ? "suggested" : Res(r));
    }
    for (int h = 0; h < 2; ++h) {
        XrActionSpaceCreateInfo ai{XR_TYPE_ACTION_SPACE_CREATE_INFO};
        ai.subactionPath = g_handPath[h];
        ai.poseInActionSpace.orientation.w = 1.0f;
        ai.action = g_aGrip;
        Ok(xrCreateActionSpace(g_session, &ai, &g_gripSpace[h]), "xrCreateActionSpace(grip)");
        ai.action = g_aAim;
        Ok(xrCreateActionSpace(g_session, &ai, &g_aimSpace[h]), "xrCreateActionSpace(aim)");
    }
    if (g_gazeSys) {   // [render] foveated: the eyes' gaze, a pose of its own interaction profile (XR_EXT_eye_gaze_interaction)
        g_aGaze = MakeAction("eye_gaze", "Eye gaze (foveated rendering)", XR_ACTION_TYPE_POSE_INPUT);
        XrResult r = XR_ERROR_HANDLE_INVALID;
        if (g_aGaze) {
            XrActionSuggestedBinding b{g_aGaze, Path("/user/eyes_ext/input/gaze_ext/pose")};
            XrInteractionProfileSuggestedBinding sb{XR_TYPE_INTERACTION_PROFILE_SUGGESTED_BINDING};
            sb.interactionProfile = Path("/interaction_profiles/ext/eye_gaze_interaction");
            sb.countSuggestedBindings = 1;
            sb.suggestedBindings = &b;
            r = xrSuggestInteractionProfileBindings(g_inst, &sb);
        }
        XrActionSpaceCreateInfo gi{XR_TYPE_ACTION_SPACE_CREATE_INFO};
        gi.action = g_aGaze;
        gi.poseInActionSpace.orientation.w = 1.0f;
        if (XR_FAILED(r) || XR_FAILED(xrCreateActionSpace(g_session, &gi, &g_gazeSpace))) g_gazeSpace = XR_NULL_HANDLE;
        LogF("vrcam: openxr - eye gaze: %s", g_gazeSpace ? "bound (/user/eyes_ext/input/gaze_ext/pose) - waiting for tracked samples" : "NOT bound - the lens centre");
    }
    XrReferenceSpaceCreateInfo vs{XR_TYPE_REFERENCE_SPACE_CREATE_INFO};
    vs.referenceSpaceType = XR_REFERENCE_SPACE_TYPE_VIEW;
    vs.poseInReferenceSpace.orientation.w = 1.0f;
    Ok(xrCreateReferenceSpace(g_session, &vs, &g_viewSpace), "xrCreateReferenceSpace(VIEW)");
    vs.referenceSpaceType = XR_REFERENCE_SPACE_TYPE_STAGE;
    if (XR_FAILED(xrCreateReferenceSpace(g_session, &vs, &g_roomSpace))) g_roomSpace = XR_NULL_HANDLE;
    LogF("vrcam: openxr - poses for BodyWalk in the %s space", g_roomSpace ? "stage" : "local (no stage)");
    if (g_xrCreateHandTracker && g_xrLocateHandJoints && !g_handSourceExt)
        Log("vrcam: openxr - bare hands: the runtime cannot tell them from controllers (no XR_EXT_hand_tracking_data_source) - taken as controllers");
    const handtrackers::Why trackers = handtrackers::Decide(handtrackers::ModeOf(g_cfg.handTrackers), g_runtimeName);
    if (g_handSourceExt && g_xrCreateHandTracker && g_xrLocateHandJoints && trackers != handtrackers::Why::Made)
        LogF("vrcam: openxr - bare hands: no hand trackers made (%s) - each hand is taken as a controller", trackers == handtrackers::Why::Off
                 ? "[openxr] hand_trackers=0"
                 : "Meta's runtime tracks hands OR controllers, and its hand tracking took the controllers' places away: [openxr] hand_trackers=2; 1 = made");
    if (g_handSourceExt && g_xrCreateHandTracker && g_xrLocateHandJoints && trackers == handtrackers::Why::Made) {
        for (int h = 0; h < 2; ++h) {
            XrHandTrackerCreateInfoEXT hi{XR_TYPE_HAND_TRACKER_CREATE_INFO_EXT};
            hi.hand = h ? XR_HAND_RIGHT_EXT : XR_HAND_LEFT_EXT;
            hi.handJointSet = XR_HAND_JOINT_SET_DEFAULT_EXT;
            const XrHandTrackingDataSourceEXT both[2] = {XR_HAND_TRACKING_DATA_SOURCE_UNOBSTRUCTED_EXT, XR_HAND_TRACKING_DATA_SOURCE_CONTROLLER_EXT};
            XrHandTrackingDataSourceInfoEXT ds{XR_TYPE_HAND_TRACKING_DATA_SOURCE_INFO_EXT};
            ds.requestedDataSourceCount = 2;
            ds.requestedDataSources = (XrHandTrackingDataSourceEXT*)both;
            hi.next = &ds;
            if (XR_FAILED(g_xrCreateHandTracker(g_session, &hi, &g_handTracker[h]))) g_handTracker[h] = XR_NULL_HANDLE;
        }
        LogF("vrcam: openxr - bare hands: %s", !g_handTracker[0] && !g_handTracker[1] ? "no hand trackers (taken as controllers)"
                                            : g_cfg.bareHands ? "tracked, taken as controllers ([openxr] bare_hands=1)" : "tracked, they press nothing");
    }
    XrSessionActionSetsAttachInfo at{XR_TYPE_SESSION_ACTION_SETS_ATTACH_INFO};
    at.countActionSets = 1;
    at.actionSets = &g_actSet;
    if (!Ok(xrAttachSessionActionSets(g_session, &at), "xrAttachSessionActionSets")) return false;
    Log("vrcam: openxr - controllers: our actions attached, published for BodyWalk (Game Link)");
    return true;
}

// A located pose, only as far as the runtime vouches for it (2026-10-10): its turn finite and of
// unit length (made exactly so), its place only with POSITION_VALID - a hand needs both (else
// none); the head may be a turn alone (valid 2), held at `held`, where it was last located.
struct LocateSeen { XrResult r; XrSpaceLocationFlags flags; XrPosef pose; };
void PoseOut(XrSpace space, D2RVR_XrPose* out, float* held = nullptr, LocateSeen* seen = nullptr) {
    *out = {};
    if (seen) *seen = {XR_ERROR_HANDLE_INVALID, 0, {}};
    if (!space) return;
    XrSpaceLocation l{XR_TYPE_SPACE_LOCATION};
    const XrResult lr = xrLocateSpace(space, g_roomSpace ? g_roomSpace : g_space, g_fs.predictedDisplayTime, &l);
    if (seen) *seen = {lr, XR_SUCCEEDED(lr) ? l.locationFlags : 0, l.pose};
    if (XR_FAILED(lr)) return;
    const bool rot = (l.locationFlags & XR_SPACE_LOCATION_ORIENTATION_VALID_BIT) != 0;
    const XrQuaternionf& q = l.pose.orientation;
    const XrVector3f& p = l.pose.position;
    const float n2 = q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w;
    if (!rot || !std::isfinite(n2) || n2 < 0.5f || n2 > 2.0f) return;
    const bool pos = (l.locationFlags & XR_SPACE_LOCATION_POSITION_VALID_BIT) != 0 && std::isfinite(p.x) && std::isfinite(p.y) && std::isfinite(p.z);
    if (!pos && !held) return;
    const float k = 1.0f / sqrtf(n2);
    out->rot[0] = q.x * k; out->rot[1] = q.y * k; out->rot[2] = q.z * k; out->rot[3] = q.w * k;
    if (pos) {
        out->pos[0] = p.x; out->pos[1] = p.y; out->pos[2] = p.z;
        if (held) memcpy(held, out->pos, sizeof out->pos);
    } else {
        memcpy(out->pos, held, sizeof out->pos);
    }
    out->valid = pos ? 1u : 2u;
}
float FloatOf(XrAction a, int h, bool* active) {
    if (!a) return 0.0f;
    XrActionStateGetInfo gi{XR_TYPE_ACTION_STATE_GET_INFO};
    gi.action = a; gi.subactionPath = g_handPath[h];
    XrActionStateFloat st{XR_TYPE_ACTION_STATE_FLOAT};
    if (XR_FAILED(xrGetActionStateFloat(g_session, &gi, &st)) || !st.isActive) return 0.0f;
    *active = true;
    return st.currentState;
}
bool BoolOf(XrAction a, int h, bool* active) {
    if (!a) return false;
    XrActionStateGetInfo gi{XR_TYPE_ACTION_STATE_GET_INFO};
    gi.action = a; gi.subactionPath = g_handPath[h];
    XrActionStateBoolean st{XR_TYPE_ACTION_STATE_BOOLEAN};
    if (XR_FAILED(xrGetActionStateBoolean(g_session, &gi, &st)) || !st.isActive) return false;
    *active = true;
    return st.currentState != XR_FALSE;
}
// What the runtime bound our actions to, in its own words, per action: "menu: Left Hand Menu Button". A controller that shows as another
// (PS VR2 on SteamVR presents itself as Touch: the log of 2026-10-17 had nothing for its Create / Options buttons) says here whether the
// menu action reached any button at all, and which. One line a change (the profile is read again whenever the runtime says it changed).
std::vector<XrPath> BoundSources(XrAction action) {
    std::vector<XrPath> paths;
    if (!action || !g_session) return paths;
    XrBoundSourcesForActionEnumerateInfo bi{XR_TYPE_BOUND_SOURCES_FOR_ACTION_ENUMERATE_INFO};
    bi.action = action;
    uint32_t n = 0;
    if (XR_SUCCEEDED(xrEnumerateBoundSourcesForAction(g_session, &bi, 0, &n, nullptr)) && n) {
        paths.resize(n);
        if (XR_FAILED(xrEnumerateBoundSourcesForAction(g_session, &bi, n, &n, paths.data()))) paths.clear();
    }
    return paths;
}
std::string g_boundTold;   // the last text of LogBoundSources: a profile read twice with the same bindings is told once - and again in the next session (Teardown clears it)
void LogBoundSources() {
    struct Act { const char* name; XrAction action; };
    const Act acts[] = {{"thumbstick", g_aStick}, {"thumbstick (spare action)", g_aStickSpare}, {"stick click", g_aStickClick},
                        {"menu", g_aMenu}, {"primary (A / X)", g_aPrimary}, {"secondary (B / Y)", g_aSecondary},
                        {"trigger", g_aTrigger}, {"squeeze (grip)", g_aSqueeze}, {"touch of the trigger", g_aTouchTrigger}, {"touch of the stick", g_aTouchStick},
                        {"touch of A / X", g_aTouchPrimary}, {"touch of B / Y", g_aTouchSecondary}};
    std::string& told = g_boundTold;
    std::string text;
    for (const Act& a : acts) {
        if (!a.action) continue;
        text += a.name;
        text += ": ";
        const std::vector<XrPath> paths = BoundSources(a.action);
        if (paths.empty()) text += "nothing bound";
        for (size_t i = 0; i < paths.size(); ++i) {
            XrInputSourceLocalizedNameGetInfo li{XR_TYPE_INPUT_SOURCE_LOCALIZED_NAME_GET_INFO};
            li.sourcePath = paths[i];
            li.whichComponents = XR_INPUT_SOURCE_LOCALIZED_NAME_USER_PATH_BIT | XR_INPUT_SOURCE_LOCALIZED_NAME_COMPONENT_BIT;
            uint32_t len = 0;
            char name[160] = {};
            if (XR_SUCCEEDED(xrGetInputSourceLocalizedName(g_session, &li, 0, &len, nullptr)) && len > 1 && len <= sizeof name)
                xrGetInputSourceLocalizedName(g_session, &li, (uint32_t)sizeof name, &len, name);
            uint32_t pl = 0;
            char path[96] = {};
            xrPathToString(g_inst, paths[i], (uint32_t)sizeof path, &pl, path);
            text += (i ? ", " : "");
            text += name[0] ? name : "(no name)";
            text += " [";
            text += path;
            text += "]";
        }
        text += " | ";
    }
    if (text == told) return;
    told = text;
    LogF("vrcam: openxr - what the runtime bound our actions to (headset %s): %s", g_systemName[0] ? g_systemName : "?", text.c_str());
}
// Did the runtime bind the thumbstick? (vr/xr_stick_check.h): the sources of the stick action against the buttons'. Looked at when the profile is read, and
// again every few seconds until there is a verdict (the first minute: a runtime may bind a moment after it says the profile changed). Told once per change in
// the log, shown in D2R VR Settings (Home > Status, through the state block), and - where the spare thumbstick action has a source and the first has none - the
// spare is the thumbstick (Publish reads g_stickSpare).
void CheckSticks() {
    if (!g_session || !g_actionsOk) return;
    xrstick::Facts f;
    f.stick = (int)BoundSources(g_aStick).size();
    f.stickSpare = (int)BoundSources(g_aStickSpare).size();
    for (XrAction a : {g_aTrigger, g_aSqueeze, g_aPrimary, g_aSecondary, g_aStickClick, g_aMenu}) f.buttons += (int)BoundSources(a).size();
    f.stickExpected = xrprofiles::HasThumbstick(g_inNow.profile[0]) || xrprofiles::HasThumbstick(g_inNow.profile[1]);   // (the simple controller has none to bind)
    const xrstick::Verdict v = xrstick::Decide(f);
    if (v == xrstick::Verdict::Unknown) return;   // no conclusion: nothing (else) is bound yet
    if (v != g_stickVerdict) {
        g_stickVerdict = v;
        LogF("vrcam: openxr - thumbsticks: %s (sources bound: thumbstick %d, spare thumbstick %d, the other controls %d)", xrstick::LogText(v), f.stick, f.stickSpare, f.buttons);
    }
    g_stickSpare = xrstick::UseSpare(v);
    gamestate::SetStickBits(xrstick::Bits(v));
}
// The interaction profile each hand runs now (after the runtime says it changed).
void ReadProfiles() {
    for (int h = 0; h < 2; ++h) {
        XrInteractionProfileState ps{XR_TYPE_INTERACTION_PROFILE_STATE};
        g_inNow.profile[h][0] = 0;
        if (XR_FAILED(xrGetCurrentInteractionProfile(g_session, g_handPath[h], &ps)) || ps.interactionProfile == XR_NULL_PATH) continue;
        uint32_t n = 0;
        xrPathToString(g_inst, ps.interactionProfile, sizeof g_inNow.profile[h], &n, g_inNow.profile[h]);
    }
    LogF("vrcam: openxr - controllers: left %s, right %s", g_inNow.profile[0][0] ? g_inNow.profile[0] : "none",
         g_inNow.profile[1][0] ? g_inNow.profile[1] : "none");
    skillwheel::SetProfiles(g_inNow.profile[0], g_inNow.profile[1]);   // (the skill panel's tiles name the controller's own buttons)
    const bool optionsIsMenu = xrprofiles::MenuIsRightOptions(g_systemName, g_inNow.profile[0]);
    if (optionsIsMenu != g_menuIsOptions) {
        g_menuIsOptions = optionsIsMenu;
        if (optionsIsMenu)
            Log("vrcam: openxr - PS VR2 on SteamVR runs as a Touch controller, and SteamVR's own remapping (playstation_vr2_sense_controller_remapping.json) gives a Touch game the "
                "RIGHT controller's OPTIONS button as the LEFT menu button; the left CREATE button is not delivered at all. So on PS VR2 the menu button of this layout "
                "(a tap: the inventory, held: the pause menu, with the left grip: the map) is the Options button of the right controller");
    }
    if (g_inNow.profile[0][0] || g_inNow.profile[1][0]) {
        LogBoundSources();
        CheckSticks();
    }
}
// This frame's head and hands, at its display time, to Game Link's XrInput.
// `palm` (may be null): the palm joint where the runtime gives it whole, in the space the hands are located in (PoseOut's) -
// [openxr] bare_hand_poses takes it for a bare hand the grip action gives no place for.
bool BareHand(int h, handkeep::Pose* palm = nullptr, bool* palmOk = nullptr) {
    if (palmOk) *palmOk = false;
    if (!g_handSourceExt || !g_handTracker[h] || !g_xrLocateHandJoints) return false;
    XrHandJointLocationEXT j[XR_HAND_JOINT_COUNT_EXT];
    XrHandJointLocationsEXT loc{XR_TYPE_HAND_JOINT_LOCATIONS_EXT};
    loc.jointCount = XR_HAND_JOINT_COUNT_EXT;
    loc.jointLocations = j;
    XrHandTrackingDataSourceStateEXT src{XR_TYPE_HAND_TRACKING_DATA_SOURCE_STATE_EXT};
    loc.next = &src;
    XrHandJointsLocateInfoEXT li{XR_TYPE_HAND_JOINTS_LOCATE_INFO_EXT};
    li.baseSpace = g_roomSpace ? g_roomSpace : g_space;   // (the data source does not depend on it; the palm is wanted where the hands are)
    li.time = g_fs.predictedDisplayTime;
    if (XR_FAILED(g_xrLocateHandJoints(g_handTracker[h], &li, &loc)) || !loc.isActive) return false;
    const bool bare = src.isActive && src.dataSource == XR_HAND_TRACKING_DATA_SOURCE_UNOBSTRUCTED_EXT;
    if (bare && palm && palmOk) {
        const XrHandJointLocationEXT& p = j[XR_HAND_JOINT_PALM_EXT];
        const XrSpaceLocationFlags need = XR_SPACE_LOCATION_POSITION_VALID_BIT | XR_SPACE_LOCATION_ORIENTATION_VALID_BIT;
        if ((p.locationFlags & need) == need) {
            handkeep::Pose o;
            o.p[0] = p.pose.position.x; o.p[1] = p.pose.position.y; o.p[2] = p.pose.position.z;
            o.q[0] = p.pose.orientation.x; o.q[1] = p.pose.orientation.y; o.q[2] = p.pose.orientation.z; o.q[3] = p.pose.orientation.w;
            if (std::isfinite(o.p[0]) && std::isfinite(o.p[1]) && std::isfinite(o.p[2]) && handkeep::math::Normalize(o.q)) { *palm = o; *palmOk = true; }
        }
    }
    return bare;
}

float g_headHeld[3] = {};   // where the head was last located (a frame with its turn alone keeps it there)

// A controller out of the tracking cameras' view for a moment (PS VR2's Sense controllers at the
// belt, behind the back, close to the body: SteamVR gives its turn alone, or nothing) dropped the
// doll's arm at once and reset it - "the hands keep coming off" while the sticks worked
// (2026-10-11). Its last tracked place is kept by the head (in the frame of the head's turn, so
// it turns with the player) for [openxr] hand_hold_ms, with the turn the runtime still gives.
struct HandHold { float rel[3]; float rot[4]; XrTime at; bool ok; };
HandHold g_hold[2][2] = {};   // [hand][grip, aim]
float g_poseHeld[2][2][3] = {};   // PoseOut's last place of each (it then gives the turn alone, valid 2)
uint32_t g_holdTimes = 0;     // poses held so far (the log's count)
// Without the input focus (another app's overlay or the dashboard has it) the runtime's places for
// the controllers are not the controllers' (SteamVR gives them flagged valid, the doll's hands
// jumped and reset): held by the head for as long as the focus is away.
void HoldPose(D2RVR_XrPose& p, HandHold& h, const D2RVR_XrPose& head, bool focused) {
    const XrTime now = g_fs.predictedDisplayTime;
    if (!focused) p.valid = 0;
    if (head.valid == 0) { if (p.valid == 2) p = D2RVR_XrPose{}; return; }
    const XrQuaternionf hq{head.rot[0], head.rot[1], head.rot[2], head.rot[3]};
    const float hy = YawOf(hq);
    if (p.valid == 1) {
        const XrVector3f rel = Rot(Yaw(-hy), {p.pos[0] - head.pos[0], p.pos[1] - head.pos[1], p.pos[2] - head.pos[2]});
        h.rel[0] = rel.x; h.rel[1] = rel.y; h.rel[2] = rel.z;
        memcpy(h.rot, p.rot, sizeof h.rot);
        h.at = now;
        h.ok = true;
        return;
    }
    if (!h.ok || (focused && now - h.at > (XrTime)(g_cfg.handHoldMs * 1e6))) {   // gone for good: no hand, as before
        if (p.valid != 1) p = D2RVR_XrPose{};
        return;
    }
    const XrVector3f w = Rot(Yaw(hy), {h.rel[0], h.rel[1], h.rel[2]});
    p.pos[0] = head.pos[0] + w.x; p.pos[1] = head.pos[1] + w.y; p.pos[2] = head.pos[2] + w.z;
    if (p.valid != 2) memcpy(p.rot, h.rot, sizeof p.rot);   // no turn either: the last one
    p.valid = 1;
    if (++g_holdTimes % 500 == 1)
        LogF("vrcam: openxr - a controller lost its place: held by the head (%u frames so far; [openxr] hand_hold_ms %.0f)", g_holdTimes, g_cfg.handHoldMs);
}

// [openxr] hands_kept / bare_hand_poses (vr/hand_keep.h, docs/notes/no_controllers.md): Quest's hand tracking or Virtual Desktop without
// the controllers ("controllers: left none, right none", 2026-11-06) left no hand past hand_hold_ms, and with it went everything that
// hangs off one (the wrist medallions, the map in the hand, the allies' portraits, the laser). F4 only, each its own key.
handkeep::Keeper g_keep[2];
std::atomic<ULONGLONG> g_frontWantedAt{0};   // [openxr] game_front: Publish's last frame with the key on, the session focused and no controller in either hand
handkeep::PinchGate g_pinch[2];
int g_keptSaid[2] = {-1, -1};
XrTime g_keepAt = 0;   // the last Publish's display time (the keeper's frame time)
handkeep::Pose KeepPose(const D2RVR_XrPose& p) {
    handkeep::Pose o;
    memcpy(o.p, p.pos, sizeof o.p);
    memcpy(o.q, p.rot, sizeof o.q);
    return o;
}
D2RVR_XrPose XrPoseOf(const handkeep::Pose& p) {
    D2RVR_XrPose o{};
    memcpy(o.pos, p.p, sizeof o.pos);
    memcpy(o.rot, p.q, sizeof o.rot);
    o.valid = 1u;
    return o;
}
void KeepTeardown() {
    for (int h = 0; h < 2; ++h) { g_keep[h].Reset(); g_pinch[h].Reset(); g_keptSaid[h] = -1; }
    g_keepAt = 0;
    g_frontWantedAt.store(0);
}

// What the runtime gives for each controller's grip, logged once per change (PS VR2 on SteamVR:
// "the hands come off" while the controllers stay in the cameras' view, 2026-10-11): the locate's
// result, its flags (P/p position valid/tracked, R/r orientation), the display time asked for
// against the last frame's, the session focused or not, how long the last state held.
struct HandSeen { XrResult r = XR_SUCCESS; XrSpaceLocationFlags flags = ~0ull; int focused = -1; double since = 0.0; uint32_t changes = 0; };
HandSeen g_handSeen[2];
XrTime g_lastPublishTime = 0;
void LogHandSeen(int h, const LocateSeen& ls, bool focused, bool active) {
    HandSeen& s = g_handSeen[h];
    if (ls.r == s.r && ls.flags == s.flags && (int)focused == s.focused) return;
    const double now = UsNow();
    const double held = s.since > 0.0 ? (now - s.since) / 1000.0 : 0.0;
    s.r = ls.r; s.flags = ls.flags; s.focused = focused; s.since = now;
    if (++s.changes > 400 && s.changes % 50 != 0) return;   // a flood: every 50th after the first 400
    const XrSpaceLocationFlags f = ls.flags;
    LogF("vrcam: openxr - the %s grip: locate %d, %c%c%c%c (P/p position valid/tracked, R/r orientation), display time %+.2f ms on the last frame's%s, "
         "session %s, actions %s; the last state held %.0f ms (change %u)",
         h ? "right" : "left", (int)ls.r, (f & XR_SPACE_LOCATION_POSITION_VALID_BIT) ? 'P' : '-', (f & XR_SPACE_LOCATION_POSITION_TRACKED_BIT) ? 'p' : '-',
         (f & XR_SPACE_LOCATION_ORIENTATION_VALID_BIT) ? 'R' : '-', (f & XR_SPACE_LOCATION_ORIENTATION_TRACKED_BIT) ? 'r' : '-',
         g_lastPublishTime ? (double)(g_fs.predictedDisplayTime - g_lastPublishTime) / 1e6 : 0.0, g_fs.predictedDisplayTime ? "" : " (NO display time)",
         focused ? "focused" : "NOT focused", active ? "active" : "inactive", held, s.changes);
}

// [openxr] hand_space (vr/hand_space.h): a grip the room's locate gives no whole pose for (Quest 2 over Link, Oculus 1.115: P--r all the
// run, the arms at the belt) is looked for in LOCAL, by the aim, or in the room's own numbers. Only where the rule is on (Meta's runtime by
// default); a whole grip in the room is left exactly as PoseOut gave it.
static_assert(XR_SPACE_LOCATION_ORIENTATION_VALID_BIT == handspace::kOriValid && XR_SPACE_LOCATION_POSITION_VALID_BIT == handspace::kPosValid &&
                  XR_SPACE_LOCATION_ORIENTATION_TRACKED_BIT == handspace::kOriTracked && XR_SPACE_LOCATION_POSITION_TRACKED_BIT == handspace::kPosTracked,
              "hand_space.h's bits are OpenXR's");
handspace::Pose g_localInRoom;      // where LOCAL is in the room (STAGE): a pose located in LOCAL carried into the room
bool g_localInRoomOk = false;       // located whole this session (the last good kept)
bool g_localIsRoom = false;         // [openxr] room_by_head: STAGE gave nothing, LOCAL taken as the room (g_localInRoom no turn, no shift) - no floor
XrTime g_stageDeadSince = 0;        // ... the first focused frame of the run in which STAGE gave the head nothing whole and LOCAL had it (0: not so)
handspace::Pose g_aimToGrip[2];     // each hand's grip in its aim's frame, learned in frames where both were whole
bool g_aimToGripOk[2] = {};
struct SpaceSaid { int source = -1; XrSpaceLocationFlags room = ~0ull, local = ~0ull, aim = ~0ull; uint32_t changes = 0; };
SpaceSaid g_spaceSaid[2];

handspace::Pose PoseOf(const XrPosef& p) {
    handspace::Pose o;
    o.q[0] = p.orientation.x; o.q[1] = p.orientation.y; o.q[2] = p.orientation.z; o.q[3] = p.orientation.w;
    o.p[0] = p.position.x; o.p[1] = p.position.y; o.p[2] = p.position.z;
    return o;
}
bool Usable(handspace::Pose& p) {   // a turn made unit length, a finite place
    return handspace::Normalize(p.q) && std::isfinite(p.p[0]) && std::isfinite(p.p[1]) && std::isfinite(p.p[2]);
}
void PoseIn(const handspace::Pose& p, D2RVR_XrPose* out, float* held) {
    memcpy(out->rot, p.q, sizeof out->rot);
    memcpy(out->pos, p.p, sizeof out->pos);
    out->valid = 1u;
    if (held) memcpy(held, out->pos, sizeof out->pos);
}
// Where LOCAL is in the room, once a frame: LOCAL located in the room, or the room in LOCAL turned about. Both locates' results and
// flags told on change (Quest 2, 0.184: "where LOCAL is in the room not known" for a whole run - the LOCAL fallback could not run).
// [openxr] room_by_head (vr/hand_space.h PickRoom): neither whole, then the head located in STAGE (`head`, Publish's own locate) and
// in LOCAL; STAGE giving the head nothing for a second while LOCAL has it, LOCAL is taken as the room - and the head, not in the room
// itself, is carried from LOCAL into `in.head` (0.186, Quest 2 over Link: every locate against STAGE came back with no flag at all).
void FlagsText(XrSpaceLocationFlags f, char* s);
void LocalInRoomStep(const LocateSeen& head, bool focused, D2RVR_XrPose* inHead) {
    if (!g_roomSpace || !g_space) return;
    using handspace::RoomFrom;
    static XrResult saidR[2] = {XR_SUCCESS, XR_SUCCESS};
    static XrSpaceLocationFlags saidF[2] = {~0ull, ~0ull}, saidH[2] = {~0ull, ~0ull};
    static int saidFrom = -1;
    static bool saidHeadMend = false;
    static uint32_t saidN = 0;
    XrResult r[2] = {XR_ERROR_HANDLE_INVALID, XR_ERROR_HANDLE_INVALID};
    XrSpaceLocationFlags fl[2] = {};
    handspace::RoomFacts rf;
    rf.byHead = handspace::On(handspace::ModeOf(g_cfg.roomByHead), g_runtimeName);
    rf.known = g_localInRoomOk;
    handspace::Pose direct, reverse, headRoom, headLocal;
    XrSpaceLocation l{XR_TYPE_SPACE_LOCATION};
    r[0] = xrLocateSpace(g_space, g_roomSpace, g_fs.predictedDisplayTime, &l);
    if (XR_SUCCEEDED(r[0])) fl[0] = l.locationFlags;
    if (XR_SUCCEEDED(r[0]) && handspace::Whole(l.locationFlags)) { direct = PoseOf(l.pose); rf.direct = Usable(direct); }
    if (!rf.direct) {
        l = {XR_TYPE_SPACE_LOCATION};
        r[1] = xrLocateSpace(g_roomSpace, g_space, g_fs.predictedDisplayTime, &l);
        if (XR_SUCCEEDED(r[1])) fl[1] = l.locationFlags;
        if (XR_SUCCEEDED(r[1]) && handspace::Whole(l.locationFlags)) { reverse = PoseOf(l.pose); rf.reverse = Usable(reverse); }
    }
    XrSpaceLocationFlags hl = 0;   // the head in LOCAL: 0 = not looked at
    if (rf.byHead && !rf.direct && !rf.reverse && g_viewSpace) {
        if (handspace::Whole(head.flags)) { headRoom = PoseOf(head.pose); rf.headRoom = Usable(headRoom); }
        l = {XR_TYPE_SPACE_LOCATION};
        if (XR_SUCCEEDED(xrLocateSpace(g_viewSpace, g_space, g_fs.predictedDisplayTime, &l))) hl = l.locationFlags;
        if (handspace::Whole(hl)) { headLocal = PoseOf(l.pose); rf.headLocal = Usable(headLocal); }
    }
    if (focused && rf.byHead && rf.headLocal && !rf.headRoom && !rf.direct && !rf.reverse) {
        if (!g_stageDeadSince) g_stageDeadSince = g_fs.predictedDisplayTime;
        rf.stageDeadS = (double)(g_fs.predictedDisplayTime - g_stageDeadSince) / 1e9;
    } else {
        g_stageDeadSince = 0;
    }
    const RoomFrom from = handspace::PickRoom(rf);
    switch (from) {
        case RoomFrom::Direct: g_localInRoom = direct; break;
        case RoomFrom::Reverse: g_localInRoom = handspace::Inverse(reverse); break;
        case RoomFrom::Head: g_localInRoom = handspace::LocalInRoomByHead(headRoom, headLocal); break;
        case RoomFrom::LocalIsRoom: g_localInRoom = handspace::Pose{}; break;
        default: break;   // Kept, None
    }
    if (from != RoomFrom::Kept && from != RoomFrom::None) { g_localInRoomOk = true; g_localIsRoom = from == RoomFrom::LocalIsRoom; }
    // the head itself: not in the room, where LOCAL is in the room known by the key's own means (by the head before, or LOCAL as the room)
    const bool headMend = rf.byHead && g_localInRoomOk && !handspace::Whole(head.flags) && rf.headLocal && inHead;
    if (headMend) PoseIn(handspace::Then(g_localInRoom, headLocal), inHead, g_headHeld);
    if (r[0] != saidR[0] || r[1] != saidR[1] || fl[0] != saidF[0] || fl[1] != saidF[1] || head.flags != saidH[0] || hl != saidH[1] ||
        (int)from != saidFrom || headMend != saidHeadMend) {
        saidR[0] = r[0]; saidR[1] = r[1]; saidF[0] = fl[0]; saidF[1] = fl[1]; saidH[0] = head.flags; saidH[1] = hl;
        saidFrom = (int)from; saidHeadMend = headMend;
        if (++saidN <= 100 || saidN % 50 == 0) {   // a flood: every 50th after the first 100
            char a[5], b[5], c[5], d[24];
            FlagsText(fl[0], a); FlagsText(fl[1], b); FlagsText(head.flags, c);
            if (!rf.byHead) strcpy_s(d, "(room_by_head off)"); else if (rf.direct || rf.reverse) strcpy_s(d, "not looked at"); else FlagsText(hl, d);
            LogF("vrcam: openxr - where LOCAL is in the room ([openxr] hand_space): LOCAL in STAGE locate %d %s, STAGE in LOCAL %s%d %s, the head in STAGE %s, "
                 "in LOCAL %s - %s%s; the head %s (change %u)",
                 (int)r[0], a, rf.direct ? "(not needed) " : "", (int)r[1], b, c, d, handspace::Name(from),
                 from == RoomFrom::Kept && g_localIsRoom ? " - LOCAL as the room" : "",
                 headMend ? "located in LOCAL, carried into the room" : handspace::Whole(head.flags) ? "in the room, as the runtime gave it" : "not whole in the room",
                 saidN);
        }
    }
}
// `space` located in LOCAL and carried into the room: its flags (0 = not located), the pose when whole
XrSpaceLocationFlags LocatedLocal(XrSpace space, handspace::Pose* out, bool* ok) {
    *ok = false;
    if (!space || !g_localInRoomOk) return 0;
    XrSpaceLocation l{XR_TYPE_SPACE_LOCATION};
    if (XR_FAILED(xrLocateSpace(space, g_space, g_fs.predictedDisplayTime, &l))) return 0;
    if (handspace::Whole(l.locationFlags)) {
        *out = handspace::Then(g_localInRoom, PoseOf(l.pose));
        *ok = Usable(*out);
    }
    return l.locationFlags;
}
void FlagsText(XrSpaceLocationFlags f, char* s) {   // as LogHandSeen writes them: P/p position valid/tracked, R/r orientation
    s[0] = (f & XR_SPACE_LOCATION_POSITION_VALID_BIT) ? 'P' : '-';
    s[1] = (f & XR_SPACE_LOCATION_POSITION_TRACKED_BIT) ? 'p' : '-';
    s[2] = (f & XR_SPACE_LOCATION_ORIENTATION_VALID_BIT) ? 'R' : '-';
    s[3] = (f & XR_SPACE_LOCATION_ORIENTATION_TRACKED_BIT) ? 'r' : '-';
    s[4] = 0;
}
// This hand's grip (and aim) mended where the room's locate gave no whole pose; the source taken.
handspace::Source MendHand(int h, D2RVR_XrHand& o, const LocateSeen& grip, const LocateSeen& aim) {
    using namespace handspace;
    // the aim: the room's, else LOCAL's carried into the room
    Pose aimPose;
    bool aimOk = false;
    XrSpaceLocationFlags aimLocal = 0;
    if (Whole(aim.flags)) { aimPose = PoseOf(aim.pose); aimOk = Usable(aimPose); }
    if (!aimOk) {
        aimLocal = LocatedLocal(g_aimSpace[h], &aimPose, &aimOk);
        if (aimOk) PoseIn(aimPose, &o.aim, g_poseHeld[h][1]);
    }
    Facts f;
    f.room = grip.flags;
    f.localKnown = g_localInRoomOk;
    f.aim = aimOk;
    f.learned = g_aimToGripOk[h];
    Pose local, repaired = PoseOf(grip.pose);
    bool localOk = false;
    if (!Whole(f.room)) {
        f.local = LocatedLocal(g_gripSpace[h], &local, &localOk);
        if (!localOk) f.local &= ~(XrSpaceLocationFlags)(kOriValid | kPosValid);   // whole flags with numbers that are none: not whole
        f.roomNumbers = Usable(repaired);
        if (f.roomNumbers && aimOk) f.repairedNearAim = Distance(repaired.p, aimPose.p) <= kNearM;
    }
    const Source s = Pick(f);
    switch (s) {
        case Source::Local: PoseIn(local, &o.grip, g_poseHeld[h][0]); break;
        case Source::AimLearned: PoseIn(Then(aimPose, g_aimToGrip[h]), &o.grip, g_poseHeld[h][0]); break;
        case Source::Repaired: PoseIn(repaired, &o.grip, g_poseHeld[h][0]); break;
        case Source::AimRaw: PoseIn(aimPose, &o.grip, g_poseHeld[h][0]); break;
        default: break;   // Room, AsBefore: as PoseOut gave it
    }
    if ((s == Source::Room || s == Source::Local) && o.grip.valid == 1 && aimOk) {   // the grip's offset from the aim, from two whole poses of one controller
        Pose g;
        memcpy(g.q, o.grip.rot, sizeof g.q);
        memcpy(g.p, o.grip.pos, sizeof g.p);
        if (Distance(g.p, aimPose.p) <= kNearM) { g_aimToGrip[h] = Relative(aimPose, g); g_aimToGripOk[h] = true; }
    }
    SpaceSaid& said = g_spaceSaid[h];
    const XrSpaceLocationFlags aimFlags = Whole(aim.flags) ? aim.flags : aimLocal;
    if (said.source == -1 && s == Source::Room) said.source = (int)s;   // a whole grip from the start: nothing to say
    if ((int)s != said.source || f.room != said.room || f.local != said.local || aimFlags != said.aim) {
        said.source = (int)s; said.room = f.room; said.local = f.local; said.aim = aimFlags;
        if (++said.changes <= 400 || said.changes % 50 == 0) {   // a flood: every 50th after the first 400
            char r[5], l[24], a[5];
            FlagsText(f.room, r); FlagsText(aimFlags, a);
            if (Whole(f.room)) strcpy_s(l, "not looked at"); else FlagsText(f.local, l);   // (a whole grip in the room: LOCAL is never located)
            LogF("vrcam: openxr - the %s grip ([openxr] hand_space): in the room %s, in LOCAL %s%s, the aim %s (%s) - the hand from %s (change %u)",
                 h ? "right" : "left", r, l, g_localInRoomOk ? "" : " (where LOCAL is in the room not known)", a,
                 Whole(aim.flags) ? "in the room" : "in LOCAL", Name(s), said.changes);
        }
    }
    return s;
}

// A press held through a loss of the input focus is not a press when the focus returns (vr/focus_gate.h): with the
// focus away every action reads let go, and the first live frame would hand BodyWalk a trigger still down - often the
// very click that closed the dashboard - as a fresh press: an attack at whatever the hand points at. The grip is a
// hold, not a press, and is not held back.
focusgate::Gate g_gate[2];
uint32_t g_gateTimes = 0;
constexpr uint32_t kGatedButtons = BW_LINK_XRB_TRIGGER | BW_LINK_XRB_PRIMARY | BW_LINK_XRB_SECONDARY | BW_LINK_XRB_STICK | BW_LINK_XRB_MENU;

void LaserStep(D2RVR_XrInput& in, bool focused);   // the laser, below
void MapLaserStep(D2RVR_XrInput& in, bool focused);   // [hud] map_click_big: the right laser on the map in the hand, below

// [hud] allies_merc_click: the right B closes the merc's inventory (allyportraits::MercCloser - the game's own B leaves that panel open). Before the
// laser: a B that is ours is not the pad's navigation either.
allyportraits::MercCloser g_mercCloser;
void MercCloseStep(D2RVR_XrInput& in, bool focused) {
    D2RVR_XrHand& r = in.hand[1];
    const bool on = allyportraits::MercKeyOn() && viewgate::F4() && focused && !g_hsOpen.load();
    const bool b = (r.buttons & BW_LINK_XRB_SECONDARY) != 0;
    const allyportraits::MercCloser::Act act = g_mercCloser.Step(on, gamestate::MercPanelAlone(), b, GetTickCount64());
    if (g_mercCloser.takes && b) r.buttons &= ~(uint32_t)BW_LINK_XRB_SECONDARY;
    static uint32_t told = 0;
    if (act == allyportraits::MercCloser::Act::MercKey) {
        gamecmd::Tap(0x36);   // the Mercenary key again: O toggles the panel
        haptics::Play(haptics::Event::MenuClick, 1);
        if (++told <= 10 || told % 50 == 0) LogF("vrcam: openxr - B with the mercenary's inventory open: the game's Mercenary key pressed to close it ([hud] allies_merc_click; %u)", told);
    }
    else if (act == allyportraits::MercCloser::Act::CloseAll) {
        gamecmd::Tap(0x26);   // the game's "close all panels" (Space)
        if (told <= 10 || told % 50 == 0) LogF("vrcam: openxr - the mercenary's inventory still open %u ms after B: the game's Close panels pressed", (unsigned)allyportraits::kCloseRetryMs);
    }
}
void LaserTeardown();
void WheelTeardown();   // the skill wheel's picture, below (xr_skill_wheel.h)
void RunesTeardown();   // the gesture runes' atlas, below (xr_runes.h)
void VitalsTeardown();   // the hand vitals panel's picture, below (xr_hand_vitals.h)
void ThrustDebugTeardown();   // the thrust debug's readout, below (xr_thrust_debug.h)
void SwingTimerTeardown();   // the swing timer's picture, below (xr_swing_timer.h)
void WristStatusTeardown();   // the wrist status panels' pictures, below (xr_wrist_status.h)
void AllyPortraitsTeardown();   // the allies' portraits' picture, below (xr_ally_portraits.h)
void BannerTeardown();   // the banner's picture, below (xr_banner.h)
void HsStep(D2RVR_XrInput& in, bool focused);   // the settings panel, below (xr_headset_settings.h)
uint32_t HangNear(const XrCompositionLayerBaseHeader** layers, uint32_t nl, uint32_t max, const XrCompositionLayerProjectionView eyes[2],
                  XrCompositionLayerProjection& proj, XrCompositionLayerProjectionView pv[2]);   // [openxr] hands_over_panels, below (CopyEye's)
void HsTeardown();
void DropCalibration(bool now);   // the T-pose measurement's picture, below
void StickersTeardown();   // the pointer's and the stickers' pictures, below

// The T-pose measurement (vr/calibration.cpp) gets this frame's head and hands in the room's space, as the runtime located them.
void FeedCalibration(const D2RVR_XrInput& in, const bool located[2], bool focused) {
    calib::Frame f;
    f.time = (double)in.displayTime * 1e-9;
    f.floor = g_roomSpace != XR_NULL_HANDLE && !g_localIsRoom;   // a STAGE space; LOCAL has no floor (nor LOCAL taken as the room: [openxr] room_by_head)
    f.focused = focused;
    f.headTracked = in.head.valid == 1;
    memcpy(f.head, in.head.pos, sizeof f.head);
    memcpy(f.headRot, in.head.rot, sizeof f.headRot);
    for (int h = 0; h < 2; ++h) {
        f.handTracked[h] = located[h] && in.hand[h].active;
        memcpy(f.hand[h], in.hand[h].grip.pos, sizeof f.hand[h]);
        f.trigger[h] = in.hand[h].trigger;
    }
    f.cancel = (in.hand[1].buttons & BW_LINK_XRB_SECONDARY) != 0;   // B on the right controller
    calib::Feed(f);
}

// -- [openxr] menu_zoom: the right grip + the right stick bring a game panel nearer / farther (vr/menu_zoom.h) ---------------
// A game panel hung in front in F4 (HangPanel: the inventory, the stash, a trader, the waypoints...): the right grip held and the
// stick forward brings it nearer, back sends it farther, live (FlatDistance follows at once, no easing); let go, the distance goes
// to [screen] menu_distance_m on a thread of its own (shared/ini_txn) and the panel stays there until the ini reads the same.
// The stick's Y is nobody else's while the grip is held; the grip's own press (the menu's right bumper, where the laser did not
// take it) is a tap on letting go without a zoom - so taking the panel never turns the trader's or the stash's page.
menuzoom::Grab g_zoom;
float g_zoomLiveM = 0.0f;    // > 0: the panel's distance as the grip left it, until the ini says the same (or 3 s pass)
double g_zoomLiveUs = 0.0, g_zoomStepUs = 0.0;
uint32_t g_panelTexW = 0, g_panelTexH = 0;   // the game panel's picture, as HangPanel last hung it
std::atomic<float> g_zoomSaveWant{0.0f};
std::atomic<bool> g_zoomSaving{false};

// A game panel's distance now: the grip's, else the panels' key ([screen] menu_distance_m; 0 there: the menus')
float PanelDistanceM() {
    if (g_zoomLiveM > 0.0f) return g_zoomLiveM;
    return g_cfg.panelM > 0.0f ? g_cfg.panelM : g_cfg.quadM;
}

void ZoomSaveRun() {
    for (;;) {
        const float m = g_zoomSaveWant.exchange(0.0f);
        if (!(m > 0.0f)) {
            g_zoomSaving.store(false);
            if (g_zoomSaveWant.load() > 0.0f && !g_zoomSaving.exchange(true)) continue;   // one came in as this one ended
            return;
        }
        wchar_t v[32];
        swprintf_s(v, L"%.2f", m);
        ini::Result r = ini::Result::Failed;
        std::string why;
        for (int attempt = 0; attempt < 2 && r != ini::Result::Saved; ++attempt) {   // (a conflict: written by someone between the read and the replace - read again)
            const ini::Text now = ini::Read(g_iniPath, L"screen", L"menu_distance_m");
            const ini::Change c{L"screen", L"menu_distance_m", L"1.6", now.present ? now.text : L"1.6", v};
            r = ini::Commit(g_iniPath, {c}, nullptr, &why);
        }
        if (r == ini::Result::Saved) LogF("vrcam: openxr - menu zoom: [screen] menu_distance_m=%.2f written", m);
        else LogF("vrcam: openxr - menu zoom: [screen] menu_distance_m=%.2f NOT written (%s: %s) - the panel goes back to the ini's", m,
                  r == ini::Result::Conflict ? "changed meanwhile" : "failed", why.c_str());
    }
}
void ZoomSave(float m) {
    g_zoomSaveWant.store(m);
    if (!g_zoomSaving.exchange(true)) std::thread(ZoomSaveRun).detach();
}

// [openxr] hand_inventory_front: the button's choice (in front, full size / on the hand) written to the ini, as menu_zoom writes its distance -
// on a thread of its own (shared/ini_txn), read again if someone wrote between; while it is being written a reload keeps the choice made.
void FrontSaveRun() {
    for (;;) {
        const int want = g_frontSaveWant.exchange(-1);
        if (want < 0) {
            g_frontSaving.store(false);
            if (g_frontSaveWant.load() >= 0 && !g_frontSaving.exchange(true)) continue;   // one came in as this one ended
            return;
        }
        const wchar_t* v = want ? L"1" : L"0";
        ini::Result r = ini::Result::Failed;
        std::string why;
        for (int attempt = 0; attempt < 2 && r != ini::Result::Saved; ++attempt) {
            const ini::Text now = ini::Read(g_iniPath, L"openxr", L"hand_inventory_front");
            const ini::Change c{L"openxr", L"hand_inventory_front", L"0", now.present ? now.text : L"0", v};
            r = ini::Commit(g_iniPath, {c}, nullptr, &why);
        }
        if (r == ini::Result::Saved) LogF("vrcam: openxr - [openxr] hand_inventory_front=%d written: the inventory opens %s from now on", want, want ? "in front, full size" : "on the left hand");
        else LogF("vrcam: openxr - [openxr] hand_inventory_front=%d NOT written (%s: %s) - kept for this game only", want, r == ini::Result::Conflict ? "changed meanwhile" : "failed",
                  why.c_str());
    }
}
void FrontSave(bool front) {
    g_frontSaveWant.store(front ? 1 : 0);
    if (!g_frontSaving.exchange(true)) std::thread(FrontSaveRun).detach();
}

// [render] ui_band_corner_icons: a click's [render] ui_band_16x9 written (kept: after a restart too) on a thread of its own (g_bandSaveWant: the mode, and with the square the band's
// mode it left in [render] ui_band_16x9_last - the 16:9 icon gives that one back). Want = mode | (last << 4), last 0: not written.
std::atomic<int> g_bandLast{-1};   // the band's mode the 16:9 icon gives back, as this game's clicks left it (-1: the ini's ui_band_16x9_last)
void BandSaveRun() {
    for (;;) {
        const int want = g_bandSaveWant.exchange(-1);
        if (want < 0) {
            g_bandSaving.store(false);
            if (g_bandSaveWant.load() >= 0 && !g_bandSaving.exchange(true)) continue;   // one came in as this one ended
            return;
        }
        const int mode = want & 15, last = want >> 4;
        // key by key in place, as D2R VR Settings writes it (WritePrivateProfileString: never the whole file rewritten under a running Settings)
        bool ok = WritePrivateProfileStringW(L"render", L"ui_band_16x9", std::to_wstring(mode).c_str(), g_iniPath) &&
                  GetPrivateProfileIntW(L"render", L"ui_band_16x9", -1, g_iniPath) == mode;
        if (ok && last)
            ok = WritePrivateProfileStringW(L"render", L"ui_band_16x9_last", std::to_wstring(last).c_str(), g_iniPath) &&
                 GetPrivateProfileIntW(L"render", L"ui_band_16x9_last", -1, g_iniPath) == last;
        if (ok) LogF("vrcam: openxr - [render] ui_band_16x9=%d written by the icon over the menu - kept from now on%s ([render] ui_band_corner_icons)", mode,
                     last ? (std::string(", the band's mode kept in ui_band_16x9_last=") + std::to_string(last)).c_str() : "");
        else LogF("vrcam: openxr - [render] ui_band_16x9=%d NOT written (error %lu) - the interface goes back to the ini's in a few seconds ([render] ui_band_corner_icons)",
                  mode, GetLastError());
    }
}
// The laser's click on an icon over the menu's panel: the square the whole picture, the 16:9 icon the band as last used - in force at once
// (vrres::PickUiBandMode, the interface laid out again by the next UiBandTick), written to the ini behind it. The lit icon: nothing.
void BandIconClick(bandicons::Icon icon) {
    if (campfire::Frontend()) {   // [frontend] the main menu: its own key, [frontend] menu_16x9 (the square / the 16:9 icon)
        if (icon == bandicons::kNone) return;
        campfire::SetFrontMenuWide(icon != bandicons::kSquare);
        return;
    }
    const int mode = vrres::UiBandMode();
    const int lastNow = g_bandLast.load();
    const int last = bandicons::RectMode(lastNow >= 0 ? lastNow : g_cfg.bandLast);
    const int want = bandicons::ClickMode(icon, mode, last);
    static uint32_t told = 0;
    if (++told <= 40)
        LogF("vrcam: openxr - laser: the %s icon over the menu clicked, ui_band_16x9 %d - %s ([render] ui_band_corner_icons; %u)", icon == bandicons::kSquare ? "square" : "16:9",
             mode, want < 0 ? "already so: nothing done" : want == 0 ? "the interface over the whole picture" : want == 1 ? "the interface in the 16:9 band always" :
             "the interface in the 16:9 band while the inventory is open", told);
    if (want < 0) return;
    const int keep = 0;   // (0.214: the rectangle always gives 2 - nothing kept for it in ui_band_16x9_last any more)
    if (keep) g_bandLast.store(keep);
    vrres::PickUiBandMode(want);
    g_bandSaveWant.store(want | keep << 4);
    if (!g_bandSaving.exchange(true)) std::thread(BandSaveRun).detach();
}

bool PanelGrabApplies(bool focused);   // [openxr] panel_grab, below
// Before the laser: the right hand's raw controls; the stick's Y and a trigger squeezed while zooming are taken out of `in`.
void MenuZoomPre(D2RVR_XrInput& in, bool focused) {
    const double t = UsNow();
    const float dt = g_zoomStepUs > 0.0 ? (float)((t - g_zoomStepUs) * 1e-6) : 0.0f;
    g_zoomStepUs = t;
    D2RVR_XrHand& o = in.hand[1];
    menuzoom::In z;
    z.applies = g_cfg.menuZoom && focused && viewgate::F4() && g_kind == kPair && g_cfg.menu3d && g_flatShown.ok && g_panelOpen.load() && !g_hsOpen.load() &&
                !HandInventoryHung() &&   // ([openxr] hand_inventory: the panel on the hand is as near as the hand holds it)
                !PanelGrabApplies(focused);   // ([openxr] panel_grab: the grip on the panel carries it, its stick is the grab's)
    z.grip = (o.buttons & BW_LINK_XRB_SQUEEZE) ? 1.0f : o.squeeze;
    z.trigger = o.trigger;
    z.triggerClick = (o.buttons & BW_LINK_XRB_TRIGGER) != 0;
    z.stickY = o.stickY;
    z.dtS = dt;
    z.distance = PanelDistanceM();
    z.speed = g_cfg.menuZoomSpeed;
    if (g_viewsOk && g_panelTexW && g_panelTexH) {
        const vrres::Size rec = vrres::Unpack(g_vrRecommended.load());
        menuzoom::Eye eyes[2];
        for (int e = 0; e < 2; ++e) {
            const XrFovf& f = g_views[e].fov;
            eyes[e] = {tanf(f.angleLeft), tanf(f.angleRight), tanf(f.angleUp), tanf(f.angleDown), rec.w, rec.h};
        }
        z.limits = menuzoom::LimitsFor(g_cfg.quadWidthM, g_cfg.quadWidthM * (float)g_panelTexH / (float)g_panelTexW, g_panelTexW, g_panelTexH, eyes);
    }
    const menuzoom::Pre p = g_zoom.StepPre(z);
    if (p.takeY) o.stickY = 0.0f;
    if (p.takeTrigger) { o.trigger = 0.0f; o.buttons &= ~(uint32_t)BW_LINK_XRB_TRIGGER; }
    if (p.zooming) { g_zoomLiveM = p.distance; g_zoomLiveUs = t; }
    if (p.save) {
        g_zoomLiveM = menuzoom::Saved(p.distance);
        g_zoomLiveUs = t;
        ZoomSave(g_zoomLiveM);
        LogF("vrcam: openxr - menu zoom: the panel %.2f -> %.2f m (readable %.2f - %.2f m%s; %.2f m wide, its picture %ux%u)", p.from, g_zoomLiveM,
             z.limits.nearM, z.limits.farM, z.limits.derived ? ": all of it in sight - a display pixel over at most two of its texels" : ": the key's range, the eyes not known",
             g_cfg.quadWidthM, g_panelTexW, g_panelTexH);
    } else if (!p.zooming && g_zoomLiveM > 0.0f &&
               (std::fabs(g_cfg.panelM - g_zoomLiveM) < 0.5f * menuzoom::kSaveStepM || t - g_zoomLiveUs > 3e6)) {
        g_zoomLiveM = 0.0f;   // the ini says the same now (or never will: the panel goes back to what it says)
    }
}

// After the laser: the grip, if it still reaches the game (the laser did not take it), waits while it may be the zoom's.
void MenuZoomPost(D2RVR_XrInput& in) {
    D2RVR_XrHand& o = in.hand[1];
    const menuzoom::Post p = g_zoom.StepPost((o.buttons & BW_LINK_XRB_SQUEEZE) != 0 || o.squeeze > 0.0f, GetTickCount64());
    if (p.hideGrip) { o.squeeze = 0.0f; o.buttons &= ~(uint32_t)BW_LINK_XRB_SQUEEZE; }
    if (p.tapGrip) { o.squeeze = 1.0f; o.buttons |= BW_LINK_XRB_SQUEEZE; }
}

// -- [openxr] panel_grab: a grip that starts on a game panel carries it (vr/panel_grab.h) -------------------------------------------
// A game panel hung in front in F4 (HangPanel: the inventory, the stash, a trader...): either hand's grip squeezed while that hand's ray is
// on it (or the hand at it) holds it; the hand's travel then carries it, coming in / going out pulls it nearer / pushes it farther
// (panelgrab::kPushGain times), that hand's stick forward / back too. Let go, it stays in the room; where (relative to the gaze) goes to
// [openxr] panel_grab_dist_m / _side_deg / _up_m on a thread of its own and is where it opens next time. menu_zoom steps aside meanwhile.
XrQuaternionf FromAxes(XrVector3f x, XrVector3f y, XrVector3f z);   // below
XrVector3f Plus(XrVector3f a, XrVector3f b);
XrVector3f Times(XrVector3f v, float k);
XrVector3f Unit(XrVector3f v);
panelgrab::Grab g_pgrab;
panelgrab::Out g_pgrabOut;   // this frame's (the laser reads `spent`: no page, no Shift from a grab)
double g_pgrabStepUs = 0.0, g_pgrabToldUs = 0.0;
uint32_t g_pgrabTold = 0;
std::atomic<bool> g_pgrabSaving{false}, g_pgrabSaveWant{false};
panelgrab::Kept g_pgrabSave;

bool PanelGrabApplies(bool focused) {
    return g_cfg.panelGrab && focused && viewgate::F4() && g_kind == kPair && g_cfg.menu3d && g_flatShown.ok && g_panelOpen.load() && !g_hsOpen.load() &&
           !HandInventoryHung() && !g_mapClick.Big();
}

// Where a game panel stays readable (menu_zoom.h LimitsFor) at its own width: the near is where panel_grab starts keeping its size in view.
menuzoom::Limits PanelLimits() {
    menuzoom::Limits l;
    if (!g_viewsOk || !g_panelTexW || !g_panelTexH) return l;
    const vrres::Size rec = vrres::Unpack(g_vrRecommended.load());
    menuzoom::Eye eyes[2];
    for (int e = 0; e < 2; ++e) {
        const XrFovf& f = g_views[e].fov;
        eyes[e] = {tanf(f.angleLeft), tanf(f.angleRight), tanf(f.angleUp), tanf(f.angleDown), rec.w, rec.h};
    }
    return menuzoom::LimitsFor(g_cfg.quadWidthM, g_cfg.quadWidthM * (float)g_panelTexH / (float)g_panelTexW, g_panelTexW, g_panelTexH, eyes);
}

void PanelGrabSaveRun() {
    for (;;) {
        if (!g_pgrabSaveWant.exchange(false)) {
            g_pgrabSaving.store(false);
            if (g_pgrabSaveWant.load() && !g_pgrabSaving.exchange(true)) continue;
            return;
        }
        const panelgrab::Kept k = g_pgrabSave;
        wchar_t vd[32], vs[32], vu[32];
        swprintf_s(vd, L"%.2f", k.distM); swprintf_s(vs, L"%.1f", k.sideRad * 57.2957795f); swprintf_s(vu, L"%.2f", k.upM);
        ini::Result r = ini::Result::Failed;
        std::string why;
        for (int attempt = 0; attempt < 2 && r != ini::Result::Saved; ++attempt) {
            const ini::Text a = ini::Read(g_iniPath, L"openxr", L"panel_grab_dist_m"), b = ini::Read(g_iniPath, L"openxr", L"panel_grab_side_deg"),
                            c = ini::Read(g_iniPath, L"openxr", L"panel_grab_up_m");
            const std::vector<ini::Change> ch = {
                ini::Change{L"openxr", L"panel_grab_dist_m", L"0", a.present ? a.text : L"0", vd},
                ini::Change{L"openxr", L"panel_grab_side_deg", L"0", b.present ? b.text : L"0", vs},
                ini::Change{L"openxr", L"panel_grab_up_m", L"0", c.present ? c.text : L"0", vu}};
            r = ini::Commit(g_iniPath, ch, nullptr, &why);
        }
        if (r == ini::Result::Saved) LogF("vrcam: openxr - panel grab: kept %.2f m out, %.1f deg to the side, %+.2f m from the eyes ([openxr] panel_grab_dist_m / _side_deg / _up_m written)",
                                          k.distM, k.sideRad * 57.2957795f, k.upM);
        else LogF("vrcam: openxr - panel grab: its place NOT written (%s: %s) - kept for this game only", r == ini::Result::Conflict ? "changed meanwhile" : "failed", why.c_str());
    }
}

panelgrab::V3 PV(XrVector3f v) { return {v.x, v.y, v.z}; }
XrVector3f XV(panelgrab::V3 v) { return {v.x, v.y, v.z}; }

// Before the laser and menu_zoom: both hands' raw controls; the grabbing hand's stick Y (and its trigger while carrying) taken out of `in`.
void PanelGrabStep(D2RVR_XrInput& in, bool focused) {
    const double t = UsNow();
    const float dt = g_pgrabStepUs > 0.0 ? (float)((t - g_pgrabStepUs) * 1e-6) : 0.0f;
    g_pgrabStepUs = t;
    if (!g_cfg.panelGrab && g_pgrab.state(0) == panelgrab::Grab::State::Idle && g_pgrab.state(1) == panelgrab::Grab::State::Idle) {
        g_pgrabOut = panelgrab::Out{};
        return;   // off, and nothing of it left to end
    }
    panelgrab::In z;
    z.applies = PanelGrabApplies(focused);
    {   // the panel as the last frame hung it (the laser's surface)
        const XrQuaternionf& q = g_flatShown.pose.orientation;
        z.panel.at = PV(g_flatShown.pose.position);
        z.panel.right = PV(Rot(q, {1.0f, 0.0f, 0.0f}));
        z.panel.up = PV(Rot(q, {0.0f, 1.0f, 0.0f}));
        z.panel.front = PV(Rot(q, {0.0f, 0.0f, 1.0f}));
        z.panel.ok = g_flatShown.ok;
        z.widthM = g_flatShown.size.width;
        z.heightM = g_flatShown.size.height;
    }
    z.eyes = g_viewsOk ? PV(Times(Plus(g_views[0].pose.position, g_views[1].pose.position), 0.5f)) : z.panel.at;
    z.dtS = dt;
    const XrSpaceLocationFlags need = XR_SPACE_LOCATION_POSITION_VALID_BIT | XR_SPACE_LOCATION_ORIENTATION_VALID_BIT;
    for (int h = 0; h < 2; ++h) {
        const D2RVR_XrHand& o = in.hand[h];
        panelgrab::Hand& k = z.hand[h];
        XrSpaceLocation aim{XR_TYPE_SPACE_LOCATION};
        k.tracked = o.active && g_aimSpace[h] && XR_SUCCEEDED(xrLocateSpace(g_aimSpace[h], g_space, g_fs.predictedDisplayTime, &aim)) &&
                    (aim.locationFlags & need) == need;
        if (k.tracked) {
            k.at = PV(aim.pose.position);
            k.turn = {aim.pose.orientation.x, aim.pose.orientation.y, aim.pose.orientation.z, aim.pose.orientation.w};
            k.dir = PV(Unit(Rot(aim.pose.orientation, {0.0f, 0.0f, -1.0f})));
        }
        k.grip = (o.buttons & BW_LINK_XRB_SQUEEZE) ? 1.0f : o.squeeze;
        k.trigger = o.trigger;
        k.triggerClick = (o.buttons & BW_LINK_XRB_TRIGGER) != 0;
        k.stickY = o.stickY;
    }
    const panelgrab::Grab::State was[2] = {g_pgrab.state(0), g_pgrab.state(1)};
    const panelgrab::Out r = g_pgrab.Step(z);
    g_pgrabOut = r;
    for (int h = 0; h < 2; ++h) {
        D2RVR_XrHand& o = in.hand[h];
        if (r.takeY[h]) o.stickY = 0.0f;
        if (r.takeTrigger[h]) { o.trigger = 0.0f; o.buttons &= ~(uint32_t)BW_LINK_XRB_TRIGGER; }
        if (was[h] == panelgrab::Grab::State::Idle && g_pgrab.state(h) == panelgrab::Grab::State::Held && ++g_pgrabTold <= 60)
            LogF("vrcam: openxr - panel grab: the %s grip on the menu's panel (%.2f m out) - held; it is carried once the hand moves %.0f cm or the stick does, "
                 "a trigger first makes it a click as before ([openxr] panel_grab; %u)", h ? "right" : "left", panelgrab::Len(panelgrab::Sub(z.panel.at, z.eyes)),
                 panelgrab::kMoveStartM * 100.0f, g_pgrabTold);
        if (was[h] == panelgrab::Grab::State::Held && g_pgrab.state(h) == panelgrab::Grab::State::Spent && ++g_pgrabTold <= 60)
            LogF("vrcam: openxr - panel grab: a trigger came first - the %s grip's hold is the laser's (right click / Shift click), the panel not moved (%u)",
                 h ? "right" : "left", g_pgrabTold);
    }
    if (r.started) {
        haptics::Play(haptics::Event::MenuClick, r.hand);
        g_pgrabToldUs = t;
        LogF("vrcam: openxr - panel grab: the %s hand carries the menu's panel from %.2f m out - the hand in / out moves it %.0fx, its stick forward / back "
             "nearer / farther ([openxr] panel_grab)", r.hand ? "right" : "left", panelgrab::Len(panelgrab::Sub(z.panel.at, z.eyes)), panelgrab::kPushGain);
    }
    if (r.moving) {
        g_panelSpot = r.panel;
        if (t - g_pgrabToldUs > 1e6) {   // once a second while carried
            g_pgrabToldUs = t;
            const menuzoom::Limits l = PanelLimits();
            LogF("vrcam: openxr - panel grab: carried, %.2f m out, %.2f m wide (keeps its size in view nearer than %.2f m)", r.distM,
                 panelgrab::WidthAt(r.distM, g_cfg.quadWidthM, l.derived ? l.nearM : 0.0f), l.derived ? l.nearM : 0.0f);
        }
    }
    if (r.released) {
        g_panelSpot = r.panel;
        const float headYaw = g_viewsOk ? YawOf(g_views[0].pose.orientation) : 0.0f;
        const panelgrab::Kept k = panelgrab::Relative(r.panel.at, z.eyes, headYaw);
        const float d = panelgrab::Len(panelgrab::Sub(r.panel.at, z.eyes));
        LogF("vrcam: openxr - panel grab: let go - the panel %.2f -> %.2f m out (moved %.2f m), %.0f deg to the side, %+.2f m from the eyes%s",
             r.fromM, d, r.travelM, k.sideRad * 57.2957795f, k.upM, z.applies ? "" : " (the panel went from under the hand)");
        if (k.ok && k.distM > 0.0f) {
            g_cfg.panelKept = k;
            g_pgrabSave = k;
            g_pgrabSaveWant.store(true);
            if (!g_pgrabSaving.exchange(true)) std::thread(PanelGrabSaveRun).detach();
        }
    }
}

// After the laser: a grip on the panel that still reaches the game (the laser did not take it) waits while it may be a grab - let go without
// one, its own press (the menu's bumper) as a tap.
void PanelGrabPost(D2RVR_XrInput& in) {
    if (!g_cfg.panelGrab && g_pgrab.state(0) == panelgrab::Grab::State::Idle && g_pgrab.state(1) == panelgrab::Grab::State::Idle) return;
    bool gripFree[2], hide[2], tap[2];
    for (int h = 0; h < 2; ++h) gripFree[h] = (in.hand[h].buttons & BW_LINK_XRB_SQUEEZE) != 0 || in.hand[h].squeeze > 0.0f;
    g_pgrab.Post(gripFree, GetTickCount64(), hide, tap);
    for (int h = 0; h < 2; ++h) {
        D2RVR_XrHand& o = in.hand[h];
        if (hide[h]) { o.squeeze = 0.0f; o.buttons &= ~(uint32_t)BW_LINK_XRB_SQUEEZE; }
        if (tap[h]) { o.squeeze = 1.0f; o.buttons |= BW_LINK_XRB_SQUEEZE; }
    }
}

void Publish(bool focused) {
    if (!g_actionsOk) return;
    if (g_stickVerdict == xrstick::Verdict::Unknown && g_stickChecks < 40 && (g_inNow.profile[0][0] || g_inNow.profile[1][0])) {   // no verdict on the thumbsticks yet: a look every 3 s, for two minutes
        const ULONGLONG now = GetTickCount64();
        if (now >= g_stickCheckAt) { g_stickCheckAt = now + 3000; ++g_stickChecks; CheckSticks(); }
    }
    D2RVR_XrInput& in = g_inNow;
    in.version = D2RVR_XR_INPUT_VERSION;
    in.focused = focused ? 1u : 0u;
    in.displayTime = g_fs.predictedDisplayTime;
    LocateSeen headSeen{};
    PoseOut(g_viewSpace, &in.head, g_headHeld, &headSeen);
    const bool mend = g_roomSpace && handspace::On(handspace::ModeOf(g_cfg.handSpace), g_runtimeName);   // [openxr] hand_space
    if (mend) LocalInRoomStep(headSeen, focused, &in.head);   // (and [openxr] room_by_head: the head too, where STAGE gives it nothing)
    else g_localIsRoom = false;
    bool located[2] = {};   // a controller really located this frame (not a place held by the head): the T-pose measurement
    bool anyController = false;   // [openxr] game_front: a hand with a controller in it this frame (its actions active, not a bare hand)
    for (int h = 0; h < 2; ++h) {
        D2RVR_XrHand& o = in.hand[h];
        bool act = false;
        LocateSeen gripSeen{}, aimSeen{};
        PoseOut(g_gripSpace[h], &o.grip, g_poseHeld[h][0], &gripSeen);
        PoseOut(g_aimSpace[h], &o.aim, g_poseHeld[h][1], &aimSeen);
        const handspace::Source from = mend ? MendHand(h, o, gripSeen, aimSeen) : handspace::Source::Room;
        located[h] = o.grip.valid == 1 && from != handspace::Source::AimRaw;   // (the pointer as it is is no place of the hand to measure by)
        HoldPose(o.grip, g_hold[h][0], in.head, focused);
        HoldPose(o.aim, g_hold[h][1], in.head, focused);
        o.trigger = FloatOf(g_aTrigger, h, &act);
        o.squeeze = FloatOf(g_aSqueeze, h, &act);
        if (g_cfg.indexGripForce) {   // [openxr] index_grip_force: an Index hand's grip by force (vr/xr_profiles.h)
            bool forceActive = false;
            const float force = FloatOf(g_aSqueezeForce, h, &forceActive);
            o.squeeze = xrprofiles::Grip(true, g_inNow.profile[h], o.squeeze, force, forceActive);
        }
        o.stickX = o.stickY = 0.0f;
        {
            XrActionStateGetInfo gi{XR_TYPE_ACTION_STATE_GET_INFO};
            gi.action = g_stickSpare ? g_aStickSpare : g_aStick; gi.subactionPath = g_handPath[h];   // (the spare only where the runtime bound nothing to the first: CheckSticks)
            XrActionStateVector2f st{XR_TYPE_ACTION_STATE_VECTOR2F};
            if (XR_SUCCEEDED(xrGetActionStateVector2f(g_session, &gi, &st)) && st.isActive) { o.stickX = st.currentState.x; o.stickY = st.currentState.y; act = true; }
            directinput::ShapeStick(h, &o.stickX, &o.stickY);   // [direct] stick_deadzone_*_pct / stick_outer_*_pct (vr/stick_shape.h): once, here - every reader below gets it
        }
        uint32_t b = 0;
        if (BoolOf(g_aPrimary, h, &act)) b |= BW_LINK_XRB_PRIMARY;
        if (BoolOf(g_aSecondary, h, &act)) b |= BW_LINK_XRB_SECONDARY;
        if (BoolOf(g_aStickClick, h, &act)) b |= BW_LINK_XRB_STICK;
        if (BoolOf(g_aMenu, h, &act)) b |= BW_LINK_XRB_MENU;
        bool clickBound = false;
        if (BoolOf(g_aTriggerClick, h, &clickBound) || (!clickBound && o.trigger > 0.8f)) b |= BW_LINK_XRB_TRIGGER;
        if (o.squeeze > 0.8f) b |= BW_LINK_XRB_SQUEEZE;
        o.buttons = b;
        {   // the finger on a control (capacitive touch), where the runtime reports it: the layout's "<control>_touch" lines read it (F4 only, once per touch)
            bool tAct = false;
            uint32_t t = 0;
            if (BoolOf(g_aTouchPrimary, h, &tAct)) t |= directinput::kTouchPrimary;
            if (BoolOf(g_aTouchSecondary, h, &tAct)) t |= directinput::kTouchSecondary;
            if (BoolOf(g_aTouchStick, h, &tAct)) t |= directinput::kTouchStick;
            if (BoolOf(g_aTouchTrigger, h, &tAct)) t |= directinput::kTouchTrigger;
            g_touch[h] = t;
            if (tAct && !g_touchSaid[h]) {   // said once per hand: which inputs and which controller
                g_touchSaid[h] = true;
                std::string which;
                const struct { XrAction a; const char* n; } all[] = {{g_aTouchTrigger, "trigger"}, {g_aTouchStick, "thumbstick"}, {g_aTouchPrimary, h ? "A" : "X"}, {g_aTouchSecondary, h ? "B" : "Y"}};
                for (const auto& x : all) { bool active = false; BoolOf(x.a, h, &active); if (active) which += (which.empty() ? "" : ", ") + std::string(x.n); }
                LogF("vrcam: openxr - the %s hand's controller (profile %s) reports touch on: %s ([direct] <control>_touch lines)", h ? "right" : "left",
                     g_inNow.profile[h][0] ? g_inNow.profile[h] : "none", which.c_str());
            } else if (!tAct && o.active && !g_touchSaid[h] && g_touchLooked[h] >= 0 && ++g_touchLooked[h] == 240 && directinput::On()) {
                LogF("vrcam: openxr - the %s hand's controller (profile %s) reports no touch: a [direct] <control>_touch line does nothing for it", h ? "right" : "left",
                     g_inNow.profile[h][0] ? g_inNow.profile[h] : "none");
                g_touchLooked[h] = -1;
            }
        }
        {   // the menu button's presses, told with the profile that carried them: PS VR2 on SteamVR runs as a Touch controller, and whether its
            // Create / Options buttons arrive as the menu button was unknown (2026-10-17). The first 60 presses; a press of the plugin's own
            // long-press pause is told on its own line ("direct input: pause ...").
            static bool menuWas[2] = {};
            static int menuTold = 0;
            const bool menuNow = (b & BW_LINK_XRB_MENU) != 0;
            if (menuNow && !menuWas[h] && menuTold++ < 60)
                LogF("vrcam: openxr - the %s hand's menu button pressed (%s, profile %s, headset %s)", h ? "right" : "left",
                     g_menuIsOptions ? "/user/hand/left/input/menu/click = PS VR2's RIGHT controller's Options button" : h ? "/user/hand/right/input/menu/click" : "/user/hand/left/input/menu/click",
                     g_inNow.profile[h][0] ? g_inNow.profile[h] : "none", g_systemName[0] ? g_systemName : "?");
            menuWas[h] = menuNow;
        }
        o.active = act || o.grip.valid ? 1u : 0u;
        LogHandSeen(h, gripSeen, focused, act);
        handkeep::Pose palm;
        bool palmOk = false;
        const bool bare = BareHand(h, &palm, &palmOk);
        const bool f4 = viewgate::F4();
        anyController = anyController || (act && !bare);
        if (bare && !g_cfg.bareHands) {   // no controller in it: nothing pressed, no hand for BodyWalk
            if (g_cfg.bareHandPoses && f4) {   // [openxr] bare_hand_poses: ... but it places its arm (the grip the runtime gives for it, else its palm joint)
                const float pinch = o.trigger;
                D2RVR_XrPose grip = o.grip, aim = o.aim;
                if (grip.valid != 1 && palmOk && focused) {
                    grip = XrPoseOf(handkeep::GripFromPalm(palm, h));
                    aim = XrPoseOf(handkeep::AimFromPalm(palm));
                }
                o = D2RVR_XrHand{};
                o.grip = grip;
                o.aim = aim;
                o.active = grip.valid == 1 ? 1u : 0u;   // a hand there: the panels' beam may come from it
                // its pinch: the laser hand's, only to a panel of ours that is up (they keep it from the game), never one carried over
                const float t = g_pinch[h].Step(h == g_cfg.laserHand && (g_hsOpen.load() || skillwheel::IsOpen()), pinch);
                if (t > 0.0f) {
                    o.trigger = t;
                    o.buttons = t >= handkeep::kPinchOn ? (uint32_t)BW_LINK_XRB_TRIGGER : 0u;
                }
            } else {
                o = D2RVR_XrHand{};
                g_pinch[h].Reset();
            }
            b = 0;
            g_touch[h] = 0;
        } else {
            g_pinch[h].Reset();
        }
        if (!g_cfg.handsKept) {
            g_keep[h].Reset();
        } else if (f4) {   // [openxr] hands_kept: a hand with no place keeps one by the head, slowly (vr/hand_keep.h) - after the bare hand's reset, before the laser
            if (o.grip.valid == 1) {
                g_keep[h].Live(KeepPose(o.grip), KeepPose(o.aim.valid == 1 ? o.aim : o.grip), KeepPose(in.head));
            } else {
                const float dt = g_keepAt && g_fs.predictedDisplayTime > g_keepAt ? (float)((double)(g_fs.predictedDisplayTime - g_keepAt) * 1e-9) : 0.0f;
                handkeep::Pose kg, ka;
                if (g_keep[h].Keep(KeepPose(in.head), in.head.valid != 0, dt, h, &kg, &ka)) {
                    o.grip = XrPoseOf(kg);
                    o.aim = XrPoseOf(ka);   // (o.active stays as it was: no controller, nothing pressed, no beam for the panels)
                }
            }
            const int kept = g_keep[h].Kept() ? 1 : 0;
            if (g_keptSaid[h] != kept) {
                if (g_keptSaid[h] >= 0 || kept)
                    LogF("vrcam: openxr - the %s hand: %s", h ? "right" : "left",
                         kept ? (g_keep[h].Seen() ? "no controller - kept where it was by the head, following it slowly ([openxr] hands_kept)"
                                                  : "no controller yet - kept at rest below and in front of the head ([openxr] hands_kept)")
                              : "placed by the runtime again");
                g_keptSaid[h] = kept;
            }
        }
        if (g_bareSaid[h] != (int)bare) {
            g_bareSaid[h] = bare;
            LogF("vrcam: openxr - the %s hand: %s", h ? "right" : "left",
                 bare ? (g_cfg.bareHands ? "bare (hand tracking), taken as a controller ([openxr] bare_hands=1)" : "bare (hand tracking) - presses nothing, no hand for BodyWalk")
                      : "a controller (or not tracked)");
        }
        {   // (after the bare hand's reset, before the laser reads the buttons)
            static bool held[2] = {};
            // F4 only (vr/view_gate.h): in the other views the controls go out as they did before this gate (it still follows the hands)
            const bool now = g_gate[h].StepIf(viewgate::F4(), focused, &o.buttons, &o.trigger, kGatedButtons);
            if (now && !held[h] && (++g_gateTimes <= 5 || g_gateTimes % 50 == 0))
                LogF("vrcam: openxr - the %s hand's trigger or button was still down when the input focus came back: not a press until it is let go (%u)",
                     h ? "right" : "left", g_gateTimes);
            held[h] = now;
        }
    }
    g_keepAt = g_fs.predictedDisplayTime;
    if (g_cfg.gameFront && focused && !anyController) g_frontWantedAt.store(GetTickCount64());
    HsStep(in, focused);      // the settings panel, when it is up, has both hands: nothing of them goes on
    FeedCalibration(in, located, focused);
    PanelGrabStep(in, focused);   // [openxr] panel_grab: a grip that starts on a game panel carries it (before the laser: its stick and trigger)
    MenuZoomPre(in, focused);   // [openxr] menu_zoom: the right stick's Y while the right grip holds a game panel is the zoom's (before the laser parks for it)
    MercCloseStep(in, focused);   // [hud] allies_merc_click: the right B closes the merc's inventory (before the laser reads B as the pad's)
    LaserStep(in, focused);   // what the laser takes is not BodyWalk's
    MapLaserStep(in, focused);   // [hud] map_click_big: ... nor what the laser on the map takes (the right trigger, while it points at the map)
    MenuZoomPost(in);           // ... and the grip's own press waits until it is let go without a zoom
    PanelGrabPost(in);          // ... or without a grab ([openxr] panel_grab)
    static D2RVR_XrInput raw;   // the controls before the gestures' takes (BodyWalk recording a gesture is given these: link::PublishXr)
    raw = in;
    directinput::Feed(&in, g_laserWanted.load(), g_touch);   // the gestures' listeners, and [openxr] direct_input's pad, actions, commands and head (and the finger's touch)
    g_lastPublishTime = g_fs.predictedDisplayTime;
    in.stamp = D2RVRStampNow();
    in.counter++;
    link::PublishXr(in, false, &raw);
    g_inSent = true;
}

// [openxr] haptics (vr/haptics.cpp): the pulses that wait, played on the output action - once a frame, after
// the actions are synced. xrApplyHapticFeedback replaces what the motor plays; a session without the input
// focus (the headset off the head, the dashboard open) is not given any: haptics::Flush drops what waits.
XrHapticActionInfo HapticInfo(int hand) {   // the hand's own action ([openxr] haptics_hand_actions), else the shared one filtered by hand
    XrHapticActionInfo ai{XR_TYPE_HAPTIC_ACTION_INFO};
    if (g_aHapticHand[hand & 1]) ai.action = g_aHapticHand[hand & 1];
    else { ai.action = g_aHaptic; ai.subactionPath = g_handPath[hand & 1]; }
    return ai;
}
// The stop timer's call, on its own thread (vr/haptic_stop.h): only while the session and its actions are there.
void StopHaptic(int hand) {
    AcquireSRWLockShared(&g_hapticStopLock);
    if (g_hapticStopOk) {
        const XrHapticActionInfo ai = HapticInfo(hand);
        const XrResult r = xrStopHapticFeedback(g_session, &ai);
        static std::atomic<int> told{0};
        if (told.fetch_add(1) < 2) LogF("vrcam: haptics - the %s hand's pulse stopped by its timer (%s)", hand ? "right" : "left", Res(r));
    }
    ReleaseSRWLockShared(&g_hapticStopLock);
}
bool ApplyHaptic(int hand, float amplitude, int durationMs) {
    const XrHapticActionInfo ai = HapticInfo(hand);
    XrHapticVibration v{XR_TYPE_HAPTIC_VIBRATION};
    v.duration = (XrDuration)durationMs * 1000000;   // ns
    // [openxr] haptics_index_frequency_hz: an Index hand (the physical controller's profile) gets a real frequency - SteamVR plays 0 Hz as silence there
    const int phys = hand & 1;
    const float hz = xrprofiles::HapticFrequency(g_inNow.profile[phys], g_cfg.hapticsIndexHz);
    v.frequency = hz > 0.0f ? hz : XR_FREQUENCY_UNSPECIFIED;
    v.amplitude = amplitude;
    {
        static int toldHz[2] = {-1, -1};   // once per controller and frequency
        if (hz > 0.0f && toldHz[phys] != (int)hz) {
            toldHz[phys] = (int)hz;
            LogF("vrcam: haptics - the %s controller runs the Valve Index profile: its pulses are sent at %d Hz (SteamVR plays an unspecified frequency on an Index as "
                 "0 Hz - silence; [openxr] haptics_index_frequency_hz, 0 = unspecified as before)", phys ? "right" : "left", (int)hz);
        }
    }
    frametrace::Scope trace(frametrace::kHaptic);   // [debug] frame_trace: the runtime's call - some runtimes make a round trip of it
    const XrResult applied = xrApplyHapticFeedback(g_session, &ai, (const XrHapticBaseHeader*)&v);
    const bool ok = Ok(applied, "xrApplyHapticFeedback");
    static std::atomic<int> told{0};
    if (told.fetch_add(1) < 4) {   // the first calls, as the runtime gets them: what a controller that stays still was sent
        char freq[48];
        if (hz > 0.0f) snprintf(freq, sizeof freq, "frequency %d Hz (Index)", (int)hz);
        else snprintf(freq, sizeof freq, "frequency unspecified (the runtime's own)");
        LogF("vrcam: haptics - xrApplyHapticFeedback: %s hand, amplitude %.2f, %d ms, %s -> %s", hand ? "right" : "left", amplitude, durationMs, freq, Res(applied));
    }
    if (ok && g_cfg.hapticsStop && g_hapticTimer->Start(&StopHaptic)) g_hapticTimer->Arm(hand & 1, (uint32_t)std::max(durationMs, 1));
    return ok;
}
void FlushHaptics() {
    const bool can = g_actionsOk && (g_aHaptic || g_aHapticHand[0]) && g_session && g_ss == XR_SESSION_STATE_FOCUSED;
    if (const bool ok = g_actionsOk && g_session && (g_aHaptic || g_aHapticHand[0]); ok != g_hapticStopOk) {
        AcquireSRWLockExclusive(&g_hapticStopLock);
        g_hapticStopOk = ok;
        ReleaseSRWLockExclusive(&g_hapticStopLock);
    }
    haptics::Flush(GetTickCount64(), can, &ApplyHaptic);
}

// -- start: instance, system, session (a worker thread) ------------------------
bool WaitFence(UINT64 v, DWORD ms);   // (the copy list, below)
void PrewarmHudPipeline();   // [openxr] prewarm: the interface's pipeline built on a worker as the session is made (below)
void SweepGraveyard(bool all);
void TurnTeardown();   // eyes by turns' kept pictures and pass (below)
void TurnFrameEnd();   // ... the frame's steps given up: the other eye's image given back if vrcam did not finish (CloseFrame)
void RetireChain(XrSwapchain& sc, const char* what);   // (below, with the swapchains' images: chain_reaper.h)
void ReapAll();
// A live session end's own thread (vr/session_end.h): what Teardown hands it, and how many are under way (a new session waits for none).
struct GoneSession {
    XrSession s = XR_NULL_HANDLE;
    XrInstance i = XR_NULL_HANDLE;
    std::vector<XrSwapchain> chains;
    UINT64 fenceV = 0;       // our fence's value on the game's queue after our last work (0: not waited for)
    bool requestExit = false;
    bool stuck = false;
};
std::atomic<int> g_goneBusy{0};
bool g_requestExit = false;   // Stop(false) sets it for the Teardown that follows: the session ran and we end it (the exit is asked for)
DWORD WINAPI GoneThread(void* p) {
    GoneSession* g = (GoneSession*)p;
    const double t0 = UsNow();
    // 1. the game's queue past our last work - no limit: this is not the game's thread, and the runtime's own flush (xrDestroySwapchain) then finds it run
    if (g->fenceV && g_fence) {
        HANDLE e = CreateEventW(nullptr, FALSE, FALSE, nullptr);
        if (e && SUCCEEDED(g_fence->SetEventOnCompletion(g->fenceV, e))) {
            for (int s = 1; WaitForSingleObject(e, 1000) == WAIT_TIMEOUT; ++s)
                if (s == 3) Log("vrcam: openxr - the session's end waits for the game's queue (3 s so far) - on its own thread, the game goes on");
        }
        if (e) CloseHandle(e);
    }
    // 2. the exit asked for, its STOPPING waited for, then xrEndSession (the spec's order: without it NOT_STOPPING)
    const char* ended = "not asked";
    if (g->s && g->requestExit) {
        ended = "asked, the runtime gave no STOPPING in time";
        if (XR_SUCCEEDED(xrRequestExitSession(g->s))) {
            const double r0 = UsNow();
            int state = sessionend::kUnknown;
            for (;;) {
                XrEventDataBuffer ev{XR_TYPE_EVENT_DATA_BUFFER};
                while (g->i && xrPollEvent(g->i, &ev) == XR_SUCCESS) {
                    if (ev.type == XR_TYPE_EVENT_DATA_SESSION_STATE_CHANGED) {
                        const auto& sc = *(const XrEventDataSessionStateChanged*)&ev;
                        if (sc.session == g->s) state = (int)sc.state;
                    }
                    ev = {XR_TYPE_EVENT_DATA_BUFFER};
                }
                const sessionend::Step step = sessionend::ExitStep(state, (UsNow() - r0) / 1000.0, sessionend::kExitTimeoutMs);
                if (step == sessionend::Step::End) {
                    const XrResult r = xrEndSession(g->s);
                    ended = XR_SUCCEEDED(r) ? "ended at STOPPING" : "xrEndSession at STOPPING failed";
                    break;
                }
                if (step == sessionend::Step::Skip) {
                    if (state == sessionend::kIdle || state == sessionend::kExiting || state == sessionend::kLossPending) ended = "already stopped";
                    break;
                }
                Sleep(5);
            }
        } else {
            ended = "xrRequestExitSession failed";
        }
    }
    // 3. the runtime's handles
    for (XrSwapchain sc : g->chains) xrDestroySwapchain(sc);
    if (g->s) xrDestroySession(g->s);
    if (g->i) xrDestroyInstance(g->i);
    LogF("vrcam: openxr - the session's end on its own thread: the exit %s, %u swapchain(s), the session and the instance destroyed in %.0f ms%s", ended,
         (unsigned)g->chains.size(), (UsNow() - t0) / 1000.0, g->stuck ? " (a runtime call of ours had not returned)" : "");
    delete g;
    g_goneBusy.fetch_sub(1);
    return 0;
}
void Teardown() {   // under g_lock or before the session exists
    g_running.store(false);
    monitorlayers::Forget();   // ([render] monitor_panels: the frame noted shows images about to go)
    gpufault::Note("xr: teardown");
    // a live end (not the game's closing): the runtime's handles go on a thread of their own, never in the game's present (vr/session_end.h)
    IdleDrain(400);   // [openxr] asleep_free: an empty frame out with the runtime comes back first (a sleeping headset's takes 100 ms)
    const bool stuckCall = (g_waitRunner && g_waitRunner->Running()) || (g_beginRunner && g_beginRunner->Running()) || (g_idleRunner && g_idleRunner->Running());
    const sessionend::Plan plan = sessionend::PlanFor(g_final, gpufault::Removed(), stuckCall, g_requestExit);
    g_requestExit = false;
    g_deferDestroy = plan.offThread;
    if (!gpufault::Removed() && g_queue && g_fence) {   // our lists done before the swapchains they draw into go (Poll's loss path had no wait; Stop's is the same one)
        g_queue->Signal(g_fence, ++g_fenceV);
        WaitFence(g_fenceV, 500);
    }
    ReapAll();   // the swapchains retired in the session and not destroyed yet go with it
    SweepGraveyard(true);
    TurnTeardown();   // (after the wait: our lists that read them are done)
    g_hapticTimer->Cancel();   // [openxr] haptics_stop: no stop called on what goes below
    AcquireSRWLockExclusive(&g_hapticStopLock);
    g_hapticStopOk = false;
    ReleaseSRWLockExclusive(&g_hapticStopLock);
    for (PendingImage& q : g_pendingImg) q = PendingImage{};   // their swapchains go now
    g_lastEye[0] = g_lastEye[1] = LastEye{};
    g_eyesTold = false;   // the next session says its eyes again
    g_subTold = false;
    g_cropTold = false;
    StickersTeardown();   // the pointer's picture and the stickers' (the laser, the buttons, the compass): painted again in the next session
    LaserTeardown();   // its buttons and keys let go, its images gone
    HsTeardown();      // the settings panel's picture and its thread
    calib::Stop();     // a T-pose measurement under way ends with the session
    DropCalibration(true);
    WheelTeardown();   // the skill wheel closed, its picture gone
    RunesTeardown();   // the gesture runes' atlas
    VitalsTeardown();  // the hand vitals panel's picture gone
    ThrustDebugTeardown();   // the thrust debug's readout gone
    SwingTimerTeardown();    // the swing timer's picture gone
    WristStatusTeardown();   // the wrist status panels' pictures gone
    AllyPortraitsTeardown();   // the allies' portraits' picture gone
    BannerTeardown();   // the banner's picture gone
    g_panelPlace = PanelPlace{};
    g_panelSpot = panelgrab::Panel{};   // ([openxr] panel_grab: a new session places it afresh)
    g_gate[0] = g_gate[1] = focusgate::Gate{};   // a new session: what is down at its start is held back too
    for (HudOut& o : g_hudOut) { DestroyChain(o.sc); o = HudOut{}; }   // (a menu's panel's too)
    DestroyChain(g_zoneOut.sc);
    g_zoneOut = HudOut{};
    DestroyChain(g_plateOut.sc);   // (the only place the monster bar's chain goes: the session's end)
    g_plateOut = HudOut{};
    DestroyChain(g_noticeOut.sc);   // (the notice card's: here, or unused for a while: FreeIdle)
    DestroyChain(g_bigTurnOut.sc);   // [hud] map_click_big: the turned big map's square
    g_bigTurnOut = HudOut{};
    DestroyChain(g_film3d.sc);   // [cinema] video_3d: the 3D film's (here, or unused for a while: FreeIdle)
    g_film3d = HudOut{};
    g_rotIconFailed = false;
    if (g_mapClick.Big()) { hud::SetMapBig(false); gamestate::SetMapBig(false); }
    g_mapClick.Reset();
    g_mapQuadRoom = g_bigQuad = g_bigButton = maplaser::Quad{};
    g_mapBeam = MapBeam{};
    g_compassFailed = false;
    g_noticeOut = HudOut{};
    g_noticeCard.Reset();
    g_rtvSlots.Reset();   // every chain that held places is gone
    for (Chain* c : {&g_eyeChain[0], &g_eyeChain[1], &g_quadChain, &g_leftSpare}) {
        DestroyChain(c->sc);
        *c = Chain{};
    }
    g_leftNext.ok = false;
    g_chains.Reset();   // (any left go with the session)
    for (int h = 0; h < 2; ++h) {
        if (g_gripSpace[h]) xrDestroySpace(g_gripSpace[h]);
        if (g_aimSpace[h]) xrDestroySpace(g_aimSpace[h]);
        g_gripSpace[h] = g_aimSpace[h] = XR_NULL_HANDLE;
    }
    if (g_viewSpace) { xrDestroySpace(g_viewSpace); g_viewSpace = XR_NULL_HANDLE; }
    if (g_roomSpace) { xrDestroySpace(g_roomSpace); g_roomSpace = XR_NULL_HANDLE; }
    if (g_gazeSpace) { xrDestroySpace(g_gazeSpace); g_gazeSpace = XR_NULL_HANDLE; }
    g_aGaze = XR_NULL_HANDLE;   // (with the action set)
    g_gazeOk = false;
    if (g_actSet) { xrDestroyActionSet(g_actSet); g_actSet = XR_NULL_HANDLE; }   // its actions go with it
    g_aHaptic = g_aHapticHand[0] = g_aHapticHand[1] = XR_NULL_HANDLE;
    g_actionsOk = false;
    g_menuIsOptions = false;
    g_stickSpare = false;                              // a new session: the bindings are the runtime's to say again, and are told again
    g_stickVerdict = xrstick::Verdict::Unknown;
    g_stickCheckAt = 0;
    g_stickChecks = 0;
    g_boundTold.clear();
    g_aStickSpare = XR_NULL_HANDLE;
    gamestate::SetStickBits(0);
    directinput::SessionEnd();
    for (XrHandTrackerEXT& t : g_handTracker) { if (t && g_xrDestroyHandTracker) g_xrDestroyHandTracker(t); t = XR_NULL_HANDLE; }
    g_xrCreateHandTracker = nullptr; g_xrDestroyHandTracker = nullptr; g_xrLocateHandJoints = nullptr;
    g_bareSaid[0] = g_bareSaid[1] = -1;
    KeepTeardown();   // ([openxr] hands_kept: the next session's hands start unseen)
    g_localInRoomOk = false;   // [openxr] hand_space: the next session finds and learns them again
    g_localIsRoom = false;     // ([openxr] room_by_head)
    g_stageDeadSince = 0;
    g_aimToGripOk[0] = g_aimToGripOk[1] = false;
    g_spaceSaid[0] = g_spaceSaid[1] = SpaceSaid{};
    g_pairYawAt.store(0);
    g_pairOpen.store(false);
    if (g_inSent) {   // a last frame that says the session is over: BodyWalk gives the Mapping back at once
        D2RVR_XrInput last{};
        last.version = D2RVR_XR_INPUT_VERSION;
        last.stamp = D2RVRStampNow();
        link::PublishXr(last, true);
        g_inSent = false;
    }
    if (g_space) { xrDestroySpace(g_space); g_space = XR_NULL_HANDLE; }
    g_deferDestroy = false;
    if (plan.offThread && (g_session || g_inst || !g_goneChains.empty())) {   // a live end: handed over, the game's present goes on at once
        GoneSession* gone = new GoneSession;
        gone->s = g_session;
        gone->i = g_inst;
        gone->chains.swap(g_goneChains);
        gone->requestExit = plan.requestExit;
        gone->stuck = stuckCall;
        if (plan.waitQueue && g_queue && g_fence && SUCCEEDED(g_queue->Signal(g_fence, g_fenceV + 1))) gone->fenceV = ++g_fenceV;
        g_goneBusy.fetch_add(1);
        if (HANDLE h = CreateThread(nullptr, 0, GoneThread, gone, 0, nullptr)) {
            CloseHandle(h);
            g_session = XR_NULL_HANDLE;
            g_inst = XR_NULL_HANDLE;
        } else {   // (no thread: as before, here)
            g_goneBusy.fetch_sub(1);
            for (XrSwapchain sc : gone->chains) xrDestroySwapchain(sc);
            delete gone;
        }
    }
    for (XrSwapchain sc : g_goneChains) xrDestroySwapchain(sc);   // (none: a closing end destroys them where they go)
    g_goneChains.clear();
    const bool stuck = stuckCall;
    if (stuck && (g_session || g_inst)) {   // a runtime call of ours has not returned: the session and the instance are destroyed on a thread that may wait for good, not here
        struct Gone { XrSession s; XrInstance i; };
        Gone* gone = new Gone{g_session, g_inst};
        LogF("vrcam: openxr - a runtime call (%s) has not returned: the session is destroyed on a thread of its own, the game does not wait for it",
             g_waitRunner && g_waitRunner->Running() ? "xrWaitFrame" : "xrBeginSession");
        if (HANDLE h = CreateThread(nullptr, 0, [](void* p) -> DWORD {
                Gone* g = (Gone*)p;
                if (g->s) xrDestroySession(g->s);
                if (g->i) xrDestroyInstance(g->i);
                delete g;
                return 0;
            }, gone, 0, nullptr)) CloseHandle(h);
        g_session = XR_NULL_HANDLE;
        g_inst = XR_NULL_HANDLE;
    }
    delete g_waitRunner; g_waitRunner = nullptr;   // (a call still stuck in one finishes on its own, nobody collects it)
    delete g_idleRunner; g_idleRunner = nullptr;
    g_asleep = false; g_asleepSlow = 0;
    delete g_beginRunner; g_beginRunner = nullptr;
    g_beginPending = false; g_waitPendingAt = 0.0;
    if (g_session) { xrDestroySession(g_session); g_session = XR_NULL_HANDLE; }
    if (g_inst) { xrDestroyInstance(g_inst); g_inst = XR_NULL_HANDLE; }
    framegenlib::Ended();
    g_bridgeIn = false;
    g_routeTold = false;
    g_kind = kNone;
    AcquireSRWLockExclusive(&g_visLock);   // [render] lens_mask: no mesh without a session
    for (xr::VisMask& m : g_vis) { m.xy.clear(); m.idx.clear(); m.gen = ++g_visGen; }
    ReleaseSRWLockExclusive(&g_visLock);
    vrres::SessionEnded();   // [render] vr_resolution: the window's own size back (a post - the window's thread does it)
    g_vrRecommended.store(0);
    g_vrMaximum.store(0);
}

bool StartSession() {
    // (the ReShade shield - ReShade64.dll's DXGI factory kept from an adapter call on no adapter - is gone with ReShade in 0.203: the plugin
    // never loads ReShade64.dll, and the shield never covered a player's dxgi.dll ReShade)
    // [openxr] block_listed_layers: the implicit layers known to break the picture ([openxr] blocked_layers) switched off for this process before the
    // loader looks for layers - only while the eyes are drawn our own way (runtime_fov off); every other layer is left as it is (shared/api_layers.h).
    // What was found, for D2R VR Settings' Status ([session] layers_off / layers_listed_in / layers_in in d2r_vr_headset.ini).
    {
        wchar_t def[256] = L"", list[512] = L"";   // (read here: a string is not shared with the ini's thread)
        MultiByteToWideChar(CP_UTF8, 0, apilayers::kDefaultList, -1, def, 256);
        GetPrivateProfileStringW(L"openxr", L"blocked_layers", def, list, 512, g_iniPath);
        char list8[1024] = "";
        WideCharToMultiByte(CP_UTF8, 0, list, -1, list8, (int)sizeof list8, nullptr, nullptr);
        // [openxr] block_crash_layers: the layers on crash_layers (known to CRASH the game - ReShade's OpenXR layer, crash report 278) off in
        // every stereo mode, the same way (shared/api_layers.h)
        wchar_t cdef[256] = L"", clist[512] = L"";
        MultiByteToWideChar(CP_UTF8, 0, apilayers::kDefaultCrashList, -1, cdef, 256);
        GetPrivateProfileStringW(L"openxr", L"crash_layers", cdef, clist, 512, g_iniPath);
        char clist8[1024] = "";
        WideCharToMultiByte(CP_UTF8, 0, clist, -1, clist8, (int)sizeof clist8, nullptr, nullptr);
        const std::vector<apilayers::Found> found = apilayerslib::Apply(g_cfg.blockLayers, g_cfg.runtimeFovMode == 0, list8, g_log,
                                                                        g_cfg.blockCrashLayers, clist8);
        WriteLayersNote(apilayers::Names(found, apilayers::Kind::Off), apilayers::Names(found, apilayers::Kind::ListedIn),
                        apilayers::Names(found, apilayers::Kind::In), apilayers::Names(found, apilayers::Kind::CrashOff),
                        apilayers::Names(found, apilayers::Kind::CrashIn));
    }
    // [openxr] frame_generation: OFXR Bridge named to the loader for this process before it first looks for layers (vr/frame_gen_lib.h)
    const char* frameGenLayer = framegenlib::Offer(g_iniPath);
    // the extensions the runtime has
    uint32_t n = 0;
    if (!Ok(xrEnumerateInstanceExtensionProperties(nullptr, 0, &n, nullptr), "xrEnumerateInstanceExtensionProperties")) return false;
    std::vector<XrExtensionProperties> ext(n, {XR_TYPE_EXTENSION_PROPERTIES});
    xrEnumerateInstanceExtensionProperties(nullptr, n, &n, ext.data());
    bool d3d12 = false, hands = false, handSource = false, colorScale = false, frame = false, eyeGaze = false, visMask = false;
    std::string extNames, fovNames;   // every extension the runtime offers; the ones about foveation
    for (const auto& e : ext) {
        if (!strcmp(e.extensionName, XR_EXT_EYE_GAZE_INTERACTION_EXTENSION_NAME)) eyeGaze = true;   // ([render] foveated: the eyes' gaze)
        if (!extNames.empty()) extNames += ' ';
        extNames += e.extensionName;
        static const char* const kFov[] = {"XR_EXT_eye_gaze_interaction", "XR_FB_eye_tracking_social", "XR_FB_foveation", "XR_FB_foveation_configuration",
                                           "XR_FB_foveation_vulkan", "XR_META_foveation_eye_tracked", "XR_VARJO_quad_views", "XR_VARJO_foveated_rendering",
                                           "XR_ANDROID_eye_tracking", "XR_HTC_foveation", "XR_ML_eye_tracking"};
        for (const char* f : kFov)
            if (!strcmp(e.extensionName, f)) { if (!fovNames.empty()) fovNames += ", "; fovNames += f; }
        if (!strcmp(e.extensionName, XR_KHR_D3D12_ENABLE_EXTENSION_NAME)) d3d12 = true;
        if (!strcmp(e.extensionName, XR_KHR_COMPOSITION_LAYER_COLOR_SCALE_BIAS_EXTENSION_NAME)) colorScale = true;
        if (!strcmp(e.extensionName, XR_EXT_HAND_TRACKING_EXTENSION_NAME)) hands = true;
        if (!strcmp(e.extensionName, XR_EXT_HAND_TRACKING_DATA_SOURCE_EXTENSION_NAME)) handSource = true;
        if (!strcmp(e.extensionName, xrprofiles::kFrameExtension)) frame = true;
        if (!strcmp(e.extensionName, XR_KHR_VISIBILITY_MASK_EXTENSION_NAME)) visMask = true;   // ([render] lens_mask)
    }
    if (!d3d12) { Log("vrcam: openxr - the runtime has no XR_KHR_D3D12_enable: no session"); return false; }
    for (size_t at = 0, part = 1; at < extNames.size(); ++part) {   // every extension the runtime offers, in lines the log takes
        size_t n = std::min<size_t>(700, extNames.size() - at);
        if (at + n < extNames.size()) { const size_t sp = extNames.rfind(' ', at + n); if (sp != std::string::npos && sp > at) n = sp - at; }
        LogF("vrcam: openxr - the runtime's extensions (%zu, part %zu): %s", ext.size(), part, extNames.substr(at, n).c_str());
        at += n + 1;
    }
    // [render] foveated: what this runtime offers for foveated rendering. Its own foveation (XR_FB_foveation and kin) is for Vulkan swapchains,
    // quad views would mean two more passes of the game a frame: we shade the edges coarser ourselves (variable rate shading), centred on the
    // eyes' gaze where the runtime gives it, else on each lens centre.
    // The ask from the file as it is NOW, not as the plugin read it at its load (eye_gaze_ask.h: an ini switched on after that read left the
    // gaze un-asked for the whole session, 0.211.1 on PS VR2).
    {
        const eyegazeask::Keys ask = eyegazeask::Read(g_iniPath);
        g_cfg.eyeGaze = eyegazeask::Wanted(ask);
        g_gazeExt = g_cfg.eyeGaze && eyeGaze;
        g_gazeOffered.store(eyeGaze);
        g_gazeRestartTold = false;
        char why[320];
        eyegazeask::Describe(ask, eyeGaze, why, sizeof why);
        LogF("vrcam: openxr - foveation in this runtime: %s; eye gaze %s", fovNames.empty() ? "nothing" : fovNames.c_str(), why);
    }
    {
        uint32_t nl = 0;
        xrEnumerateApiLayerProperties(0, &nl, nullptr);
        std::vector<XrApiLayerProperties> layers(nl, {XR_TYPE_API_LAYER_PROPERTIES});
        if (nl) xrEnumerateApiLayerProperties(nl, &nl, layers.data());
        std::string names;
        for (const auto& l : layers) { if (!names.empty()) names += ", "; names += l.layerName; }
        LogF("vrcam: openxr - API layers on this PC (implicit ones load with us): %s", names.empty() ? "none" : names.c_str());
    }

    std::vector<const char*> exts{XR_KHR_D3D12_ENABLE_EXTENSION_NAME};
    if (hands) exts.push_back(XR_EXT_HAND_TRACKING_EXTENSION_NAME);
    if (hands && handSource) exts.push_back(XR_EXT_HAND_TRACKING_DATA_SOURCE_EXTENSION_NAME);
    if (g_gazeExt) exts.push_back(XR_EXT_EYE_GAZE_INTERACTION_EXTENSION_NAME);
    if (colorScale) exts.push_back(XR_KHR_COMPOSITION_LAYER_COLOR_SCALE_BIAS_EXTENSION_NAME);
    g_colorScaleExt = colorScale;
    g_visExt = visMask;   // [render] lens_mask: the hidden-area mesh, asked for whenever offered (the key decides whether it is drawn)
    g_xrGetVisMask = nullptr;
    if (visMask) exts.push_back(XR_KHR_VISIBILITY_MASK_EXTENSION_NAME);
    Log(visMask ? "vrcam: openxr - lens mask: XR_KHR_visibility_mask offered - each eye's hidden area known ([render] lens_mask)"
                : "vrcam: openxr - lens mask: the runtime has no XR_KHR_visibility_mask - [render] lens_mask does nothing with it");
    g_frameExt = xrprofiles::WantFrame(g_cfg.frameProfile, frame);
    if (g_frameExt) exts.push_back(xrprofiles::kFrameExtension);
    if (frame) Log(g_frameExt ? "vrcam: openxr - Steam Frame controllers offered: their own layout (left D-pad down / up = X / Y)"
                              : "vrcam: openxr - Steam Frame controllers offered, not taken ([openxr] frame_profile=0): the runtime's stand-in layout");
    Log(colorScale ? "vrcam: openxr - colour scale: yes ([openxr] brightness works)"
                   : "vrcam: openxr - the runtime has no XR_KHR_composition_layer_color_scale_bias: [openxr] brightness does nothing");
    XrInstanceCreateInfo ci{XR_TYPE_INSTANCE_CREATE_INFO};
    strcpy_s(ci.applicationInfo.applicationName, "D2R VR");
    ci.applicationInfo.applicationVersion = 1;
    strcpy_s(ci.applicationInfo.engineName, "D2RLoader");
    ci.applicationInfo.apiVersion = XR_API_VERSION_1_0;
    ci.enabledExtensionCount = (uint32_t)exts.size();
    ci.enabledExtensionNames = exts.data();
    if (frameGenLayer) { ci.enabledApiLayerCount = 1; ci.enabledApiLayerNames = &frameGenLayer; }
    bool withFrameGen = frameGenLayer != nullptr;
    if (withFrameGen && XR_FAILED(xrCreateInstance(&ci, &g_inst))) {   // failed with the bridge: made without it, as if it was not there
        g_inst = XR_NULL_HANDLE;
        ci.enabledApiLayerCount = 0; ci.enabledApiLayerNames = nullptr;
        withFrameGen = false;
    }
    if (!g_inst && !Ok(xrCreateInstance(&ci, &g_inst), "xrCreateInstance")) return false;
    framegenlib::Attach(g_inst, withFrameGen);
    g_bridgeIn = withFrameGen;
    if (g_visExt && XR_FAILED(xrGetInstanceProcAddr(g_inst, "xrGetVisibilityMaskKHR", (PFN_xrVoidFunction*)&g_xrGetVisMask))) g_xrGetVisMask = nullptr;
    XrInstanceProperties ip{XR_TYPE_INSTANCE_PROPERTIES};
    g_runtimeName[0] = 0;
    if (XR_SUCCEEDED(xrGetInstanceProperties(g_inst, &ip))) {
        strcpy_s(g_runtimeName, ip.runtimeName);
        LogF("vrcam: openxr - runtime %s %u.%u.%u", ip.runtimeName, XR_VERSION_MAJOR(ip.runtimeVersion), XR_VERSION_MINOR(ip.runtimeVersion),
             XR_VERSION_PATCH(ip.runtimeVersion));
    }

    // the headset (a few seconds' grace: a runtime may still be waking it)
    XrSystemGetInfo si{XR_TYPE_SYSTEM_GET_INFO};
    si.formFactor = XR_FORM_FACTOR_HEAD_MOUNTED_DISPLAY;
    XrResult r = XR_ERROR_FORM_FACTOR_UNAVAILABLE;
    for (int i = 0; i < 20 && (r = xrGetSystem(g_inst, &si, &g_sys)) == XR_ERROR_FORM_FACTOR_UNAVAILABLE; ++i) Sleep(250);
    g_headsetAbsent.store(r == XR_ERROR_FORM_FACTOR_UNAVAILABLE);
    if (!Ok(r, "xrGetSystem")) return false;
    vrres::Size maxSwapchain;   // [render] vr_resolution: the system's swapchain limit (0 = the query failed)
    XrSystemProperties sp{XR_TYPE_SYSTEM_PROPERTIES};
    XrSystemHandTrackingPropertiesEXT hp{XR_TYPE_SYSTEM_HAND_TRACKING_PROPERTIES_EXT};
    if (hands) sp.next = &hp;
    XrSystemEyeGazeInteractionPropertiesEXT gp{XR_TYPE_SYSTEM_EYE_GAZE_INTERACTION_PROPERTIES_EXT};
    if (g_gazeExt) { gp.next = sp.next; sp.next = &gp; }
    g_gazeSys = false;
    if (XR_SUCCEEDED(xrGetSystemProperties(g_inst, g_sys, &sp))) {
        g_gazeSys = g_gazeExt && gp.supportsEyeGazeInteraction;
        if (g_gazeExt)
            LogF("vrcam: openxr - foveation path: %s", g_gazeSys
                 ? "EYE-TRACKED - the headset says it has an eye tracker (each eye's sharp area follows the gaze; the lens centre while no tracked gaze comes)"
                 : "fixed (each lens centre) - the runtime offers eye gaze but this headset has no eye tracker it gives (PS VR2 on SteamVR: PSVR2 Toolkit's eye tracking on, SteamVR's 'Share eye tracking data' on)");
        else if (g_cfg.eyeGaze)
            Log("vrcam: openxr - foveation path: fixed (each lens centre) - the runtime offers no eye gaze (XR_EXT_eye_gaze_interaction)");
        if (hands && hp.supportsHandTracking) {
            xrGetInstanceProcAddr(g_inst, "xrCreateHandTrackerEXT", (PFN_xrVoidFunction*)&g_xrCreateHandTracker);
            xrGetInstanceProcAddr(g_inst, "xrDestroyHandTrackerEXT", (PFN_xrVoidFunction*)&g_xrDestroyHandTracker);
            xrGetInstanceProcAddr(g_inst, "xrLocateHandJointsEXT", (PFN_xrVoidFunction*)&g_xrLocateHandJoints);
            g_handSourceExt = handSource;
        }
        LogF("vrcam: openxr - hand tracking: %s", !hands ? "not in this runtime" : !hp.supportsHandTracking ? "not on this headset"
                                                 : handSource ? "yes, with its data source (a bare hand told from a controller)" : "yes");
        if (sp.graphicsProperties.maxLayerCount) g_maxLayers = sp.graphicsProperties.maxLayerCount;
        strcpy_s(g_systemName, sp.systemName);
        LogF("vrcam: openxr - headset %s, %u layers at most, swapchains up to %ux%u", sp.systemName, sp.graphicsProperties.maxLayerCount,
             sp.graphicsProperties.maxSwapchainImageWidth, sp.graphicsProperties.maxSwapchainImageHeight);
        haptics::SetHeadset(sp.systemName);   // which motor the controllers have (a PlayStation VR2 Sense needs the gentle pulses lifted: haptics_pattern.h Motor)
        maxSwapchain = {sp.graphicsProperties.maxSwapchainImageWidth, sp.graphicsProperties.maxSwapchainImageHeight};
    }
    {
        uint32_t nv = 0;
        XrViewConfigurationView vv[2] = {{XR_TYPE_VIEW_CONFIGURATION_VIEW}, {XR_TYPE_VIEW_CONFIGURATION_VIEW}};
        if (XR_SUCCEEDED(xrEnumerateViewConfigurationViews(g_inst, g_sys, XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO, 2, &nv, vv)) && nv == 2) {
            LogF("vrcam: openxr - each eye's recommended picture %ux%u (the window keeps its own size)", vv[0].recommendedImageRectWidth,
                 vv[0].recommendedImageRectHeight);
            // [render] vr_resolution: Headset is the larger of the eyes' recommendations; the most, what both eyes and the
            // system's swapchain hold (unknown system limit: none - the window's own size stays)
            g_vrRecommended.store(vrres::Pack({std::max(vv[0].recommendedImageRectWidth, vv[1].recommendedImageRectWidth),
                                               std::max(vv[0].recommendedImageRectHeight, vv[1].recommendedImageRectHeight)}));
            g_vrMaximum.store(maxSwapchain ? vrres::Pack({std::min({vv[0].maxImageRectWidth, vv[1].maxImageRectWidth, maxSwapchain.w}),
                                                         std::min({vv[0].maxImageRectHeight, vv[1].maxImageRectHeight, maxSwapchain.h})})
                                           : 0);
            WriteHeadsetInfo(sp.systemName, vrres::Unpack(g_vrRecommended.load()), vrres::Unpack(g_vrMaximum.load()));
            autotunerun::SetRecommended(vrres::Unpack(g_vrRecommended.load()).w, vrres::Unpack(g_vrRecommended.load()).h);   // ([autotune]: the headset's size, stepped down from)
        }
    }

    // the runtime's GPU must be the game's
    PFN_xrGetD3D12GraphicsRequirementsKHR getReq = nullptr;
    if (!Ok(xrGetInstanceProcAddr(g_inst, "xrGetD3D12GraphicsRequirementsKHR", (PFN_xrVoidFunction*)&getReq), "xrGetInstanceProcAddr(D3D12 requirements)")) return false;
    XrGraphicsRequirementsD3D12KHR req{XR_TYPE_GRAPHICS_REQUIREMENTS_D3D12_KHR};
    if (!Ok(getReq(g_inst, g_sys, &req), "xrGetD3D12GraphicsRequirementsKHR")) return false;
    const LUID mine = g_dev->GetAdapterLuid();
    if (mine.LowPart != req.adapterLuid.LowPart || mine.HighPart != req.adapterLuid.HighPart) {
        LogF("vrcam: openxr - the headset runs on another GPU (LUID %08lX:%08lX, the game's %08lX:%08lX): no session",
             req.adapterLuid.HighPart, req.adapterLuid.LowPart, mine.HighPart, mine.LowPart);
        return false;
    }
    LogF("vrcam: openxr - same GPU as the game (feature level %X at least); device %p, queue %p (the game's own, not ReShade's)",
         (unsigned)req.minFeatureLevel, (void*)g_dev, (void*)g_queue);

    XrGraphicsBindingD3D12KHR gb{XR_TYPE_GRAPHICS_BINDING_D3D12_KHR};
    gb.device = g_dev;
    gb.queue = g_queue;
    XrSessionCreateInfo sci{XR_TYPE_SESSION_CREATE_INFO};
    sci.next = &gb;
    sci.systemId = g_sys;
    if (!Ok(xrCreateSession(g_inst, &sci, &g_session), "xrCreateSession")) return false;
    for (uint32_t e = 0; e < 2; ++e) FetchVisMask(e, "the session made");   // [render] lens_mask

    XrReferenceSpaceCreateInfo rs{XR_TYPE_REFERENCE_SPACE_CREATE_INFO};
    rs.referenceSpaceType = g_cfg.stage ? XR_REFERENCE_SPACE_TYPE_STAGE : XR_REFERENCE_SPACE_TYPE_LOCAL;
    rs.poseInReferenceSpace.orientation.w = 1.0f;
    if (!Ok(xrCreateReferenceSpace(g_session, &rs, &g_space), "xrCreateReferenceSpace")) {
        if (!g_cfg.stage) return false;
        rs.referenceSpaceType = XR_REFERENCE_SPACE_TYPE_LOCAL;   // no stage: the local one
        if (!Ok(xrCreateReferenceSpace(g_session, &rs, &g_space), "xrCreateReferenceSpace(LOCAL)")) return false;
    }
    g_spaceType = rs.referenceSpaceType;

    uint32_t nf = 0;
    xrEnumerateSwapchainFormats(g_session, 0, &nf, nullptr);
    g_formats.resize(nf);
    if (nf) xrEnumerateSwapchainFormats(g_session, nf, &nf, g_formats.data());
    std::string fl;
    for (int64_t f : g_formats) { if (!fl.empty()) fl += ", "; fl += FormatName(f); }
    LogF("vrcam: openxr - session made (%s space); swapchain formats: %s", rs.referenceSpaceType == XR_REFERENCE_SPACE_TYPE_STAGE ? "stage" : "local", fl.c_str());
    g_actionsOk = MakeActions();   // without them: a picture, no controllers
    return true;
}

// Every module's place in memory, once a session runs: a crash report's addresses (D2RLoader's
// last-resort report gives bare ones) can then be put to a module.
void LogModules() {
    HMODULE mods[512];
    DWORD need = 0;
    if (!K32EnumProcessModules(GetCurrentProcess(), mods, sizeof mods, &need)) return;
    std::string line;
    const DWORD n = std::min<DWORD>(need / sizeof(HMODULE), 512);
    for (DWORD i = 0; i < n; ++i) {
        MODULEINFO mi{};
        char name[64] = "";
        if (!K32GetModuleInformation(GetCurrentProcess(), mods[i], &mi, sizeof mi)) continue;
        K32GetModuleBaseNameA(GetCurrentProcess(), mods[i], name, sizeof name);
        char b[128];
        snprintf(b, sizeof b, "%s%s %p+%lX", line.empty() ? "" : ", ", name, mi.lpBaseOfDll, mi.SizeOfImage);
        line += b;
        if (line.size() > 700) { LogF("vrcam: openxr - modules: %s", line.c_str()); line.clear(); }
    }
    if (!line.empty()) LogF("vrcam: openxr - modules: %s", line.c_str());
}

DWORD WINAPI StartThread(void*) {
    const ULONGLONG t0 = GetTickCount64();
    if (g_cfg.stopFlatVR && !StopFlatVR()) {   // FlatVR holds the headset and cannot be stopped: no session over it
        WriteSessionNote(L"FlatVR (BodyWalk) still has the headset - close BodyWalk and restart SteamVR");
        GuardClear("no session started: FlatVR has the headset, the game lives");
        g_retryAt.store(GetTickCount64() + kRetryMs);
        g_state.store(kFailed);
        return 0;
    }
    AcquireSRWLockExclusive(&g_lock);
    const bool ok = StartSession();
    if (!ok) Teardown();
    ReleaseSRWLockExclusive(&g_lock);
    if (!ok) {
        GuardClear("no session, and the game lives");
        const bool again = g_headsetAbsent.load();
        if (again) {
            static int told = 0;
            if (told++ % 30 == 0) Log("vrcam: openxr - no headset yet (is Virtual Desktop or Link streaming?): tried again every 10 s while FlatVR does not run");
        } else {
            Log("vrcam: openxr - no session: FlatVR goes on as always for this run");
        }
        if (g_flatVrStopped) { link::RequestFlatVR(true); g_flatVrStopped = false; }
        g_retryAt.store(again ? GetTickCount64() + kRetryMs : 0);
        g_state.store(kFailed);
        return 0;
    }
    g_retryAt.store(0);
    WriteSessionNote(L"");   // (a note of an earlier refusal goes)
    LogModules();
    if (!directinput::Governing() || directinput::BodyWalkWalks()) link::RequestPresenter(true);   // BodyWalk's Mapping on the game's own headset ("Game Link"; not while direct_input governs (the key set, view F4): it gets no controllers then - except for its walking: [openxr] direct_bodywalk_walk gives it the poses)
    LogF("vrcam: openxr - ready in %.1f s, waiting for the runtime's go", (GetTickCount64() - t0) / 1000.0);
    PrewarmHudPipeline();   // [openxr] prewarm: the interface's shader and pipeline built off the frame while the runtime starts
    g_state.store(kCreated);
    return 0;
}

// -- the draw thread -----------------------------------------------------------
bool MakeCopyList() {
    if (g_list) return true;
    for (int i = 0; i < kAllocs; ++i)
        if (FAILED(g_dev->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT, __uuidof(ID3D12CommandAllocator), (void**)&g_alloc[i]))) return false;
    if (FAILED(g_dev->CreateFence(0, D3D12_FENCE_FLAG_NONE, __uuidof(ID3D12Fence), (void**)&g_fence))) return false;
    g_fenceEvt = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    if (FAILED(g_dev->CreateCommandList(0, D3D12_COMMAND_LIST_TYPE_DIRECT, g_alloc[0], nullptr, __uuidof(ID3D12GraphicsCommandList), (void**)&g_list))) return false;
    g_list->Close();
    for (int i = 0; i < kAllocs; ++i) g_alloc[i]->SetName(L"d2rvr xr copy allocator");   // (the names DRED prints for what the GPU was running)
    g_list->SetName(L"d2rvr xr copy list");
    g_fence->SetName(L"d2rvr xr copy fence");
    return true;
}
// True: v was reached within ms. The event is shared by every wait here (auto-reset): a wait that ran out left its SetEventOnCompletion armed, the event was set
// when that older value came, and the next wait - for a newer value - woke at once on it and went on as if its own value had come (2026-11-25, PC1 on Virtual
// Desktop: the reaper's 200 ms drains "ran out" 7 times in a row without a single 200 ms stall in the frame lines, and from then on every drain did, the same
// stale wake handed from one wait to the next - 64 retired swapchains never destroyed by the end, video memory 7.3 -> 9.7 GB). Now the value is looked at again
// after every wake (fence_wait.h, as the replay's waits) and a stale set event is cleared before the arming.
std::atomic<unsigned> g_fenceStaleWakes{0};   // wakes on an older wait's arming that this wait went past (the 10 s chains line)
bool WaitFence(UINT64 v, DWORD ms) {
    if (!g_fence) return true;
    if (g_fence->GetCompletedValue() >= v) return true;
    const double t = UsNow();
    const bool done = fencewait::WaitValue(
        v, (unsigned)ms, [] { return g_fence->GetCompletedValue(); },
        [](uint64_t x) { ResetEvent(g_fenceEvt); g_fence->SetEventOnCompletion(x, g_fenceEvt); },
        [v](unsigned m) {
            if (WaitForSingleObject(g_fenceEvt, m) == WAIT_OBJECT_0 && g_fence->GetCompletedValue() < v) ++g_fenceStaleWakes;
        },
        [] { return UsNow() / 1000.0; });
    g_clock.fence += UsNow() - t;
    return done;
}

// Before a swapchain of ours goes: the lists we submitted that draw into or copy into its images are done (2026-10-17, the device lost: a
// resource freed under work the GPU had not run yet is a page fault).
void SettleGpu() { if (g_fence && g_fenceV) WaitFence(g_fenceV, 200); }

// A buffer the GPU may still read is not released at once, and not after a wait that may run out: it waits here for the fence of the last
// list submitted so far, and goes when the fence has passed it (every OpenList looks).
struct Grave { ID3D12Resource* r; UINT64 v; };
std::vector<Grave> g_graveyard;
void Retire(ID3D12Resource*& r) {
    if (!r) return;
    gpufault::Note("xr: an upload buffer retired", (uint64_t)(uintptr_t)r, g_fenceV);
    if (g_fence && g_fence->GetCompletedValue() < g_fenceV) g_graveyard.push_back({r, g_fenceV});
    else r->Release();
    r = nullptr;
}
void SweepGraveyard(bool all = false) {
    if (g_graveyard.empty()) return;
    const UINT64 done = g_fence ? g_fence->GetCompletedValue() : ~0ull;
    size_t keep = 0;
    for (const Grave& g : g_graveyard) {
        if (all || done >= g.v) g.r->Release();
        else g_graveyard[keep++] = g;
    }
    g_graveyard.resize(keep);
}

D3D12_RESOURCE_BARRIER Tr(ID3D12Resource* r, D3D12_RESOURCE_STATES from, D3D12_RESOURCE_STATES to) {
    D3D12_RESOURCE_BARRIER b{};
    b.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
    b.Transition.pResource = r;
    b.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
    b.Transition.StateBefore = from;
    b.Transition.StateAfter = to;
    return b;
}

// A swapchain the back buffer's size and family; made again when either changes.
bool EnsureChain(Chain& c, const D3D12_RESOURCE_DESC& full, const char* what, const eyefov::Sub* crop = nullptr) {
    D3D12_RESOURCE_DESC d = full;   // (runtime_fov's crop: the chain only the box's size - the copy starts at its corner)
    if (crop) { d.Width = (UINT64)crop->w; d.Height = (UINT)crop->h; c.sx = (uint32_t)crop->x; c.sy = (uint32_t)crop->y; }
    else c.sx = c.sy = 0;
    c.pw = (uint32_t)full.Width;
    c.ph = full.Height;
    if (c.sc && c.w == (uint32_t)d.Width && c.h == d.Height && c.bbFmt == d.Format) return true;
    if (c.bad && c.w == (uint32_t)d.Width && c.h == d.Height && c.bbFmt == d.Format) return false;
    if (c.sc) {   // (not destroyed here: Virtual Desktop's xrDestroySwapchain waits for the game's queue with no limit - the 2026-10-22 hang, chain_reaper.h)
        gpufault::Note("xr: picture swapchain retired", (uint64_t)(uintptr_t)c.sc, ((uint64_t)c.w << 32) | c.h);
        RetireChain(c.sc, "picture");
        c.img.clear();
    }
    c.w = (uint32_t)d.Width; c.h = d.Height; c.bbFmt = d.Format; c.bad = false;
    g_aspect.store(full.Height ? (float)full.Width / (float)full.Height : 0.0f);   // (the picture's, not a crop's)
    c.fmt = PickFormat(d.Format);
    if (!c.fmt) {
        c.bad = true;
        LogF("vrcam: openxr - the back buffer is %s and the runtime has no format of its family: no %s picture", FormatName(d.Format), what);
        return false;
    }
    if (crop) LogF("vrcam: openxr - making the %s swapchain, %ux%u %s - the box at %u,%u of the %llux%u picture (runtime_fov)", what, c.w, c.h,
                   FormatName(c.fmt), c.sx, c.sy, (unsigned long long)full.Width, full.Height);
    else LogF("vrcam: openxr - making the %s swapchain, %ux%u %s", what, c.w, c.h, FormatName(c.fmt));
    XrSwapchainCreateInfo ci{XR_TYPE_SWAPCHAIN_CREATE_INFO};
    ci.usageFlags = XR_SWAPCHAIN_USAGE_COLOR_ATTACHMENT_BIT | XR_SWAPCHAIN_USAGE_TRANSFER_DST_BIT;
    ci.format = c.fmt;
    ci.sampleCount = 1;
    ci.width = c.w;
    ci.height = c.h;
    ci.faceCount = 1;
    ci.arraySize = 1;
    ci.mipCount = 1;
    if (!Ok(xrCreateSwapchain(g_session, &ci, &c.sc), "xrCreateSwapchain")) {
        c.bad = true; c.sc = XR_NULL_HANDLE;
        vrres::SwapchainMade((uint32_t)full.Width, full.Height, false);   // [render] vr_resolution(_px): a size the runtime refuses falls back to the last good one
        return false;
    }
    uint32_t n = 0;
    const bool eye = &c == &g_eyeChain[0] || &c == &g_eyeChain[1];   // [openxr] frame_generation: the eyes through the bridge, the flat picture below it
    g_chains.Made(c.sc, eye ? chaincount::kEye : chaincount::kFlat);
    if (eye) {
        xrEnumerateSwapchainImages(c.sc, 0, &n, nullptr);
        c.img.assign(n, {XR_TYPE_SWAPCHAIN_IMAGE_D3D12_KHR});
        xrEnumerateSwapchainImages(c.sc, n, &n, (XrSwapchainImageBaseHeader*)c.img.data());
        if (&c == &g_eyeChain[0]) framegenlib::CheckEye(c.sc, c.img);
    } else {
        framegenlib::PanelImages(c.sc, 0, &n, nullptr);
        c.img.assign(n, {XR_TYPE_SWAPCHAIN_IMAGE_D3D12_KHR});
        framegenlib::PanelImages(c.sc, n, &n, (XrSwapchainImageBaseHeader*)c.img.data());
    }
    vrres::SwapchainMade((uint32_t)full.Width, full.Height, true);
    gpufault::Note("xr: picture swapchain made", (uint64_t)(uintptr_t)c.sc, ((uint64_t)c.w << 32) | c.h);
    LogF("vrcam: openxr - %s swapchain %ux%u %s (back buffer %s), %u images", what, c.w, c.h, FormatName(c.fmt), FormatName(d.Format), n);
    if (Family(d.Format) == 3) Log("vrcam: openxr -   a 10-bit back buffer has no sRGB twin: the headset may show it too bright");
    return true;
}

// Our list, opened on the next allocator of the ring / submitted on the game's queue.
int g_openAlloc = 0;
ID3D12GraphicsCommandList* OpenList() {
    if (!MakeCopyList() || gpufault::Removed()) return nullptr;
    SweepGraveyard();
    const int a = g_allocAt;
    // The allocator's last list must be done before it is reset: a reset under a list the GPU still runs removes the device. It used to be
    // waited for 100 ms and reset whether done or not; now a wait that runs out leaves this piece out of the frame, and the ring is asked again next time.
    if (g_fence && g_fence->GetCompletedValue() < g_allocDone[a]) {
        WaitFence(g_allocDone[a], 100);
        if (g_fence->GetCompletedValue() < g_allocDone[a]) {
            static ULONGLONG toldAt = 0;
            const ULONGLONG now = GetTickCount64();
            if (!toldAt || now - toldAt > 10000) {
                toldAt = now;
                LogF("vrcam: openxr - the GPU is more than 100 ms behind our copy list %d (fence %llu of %llu): a piece is left out of this frame, not drawn over a list still running",
                     a, (unsigned long long)g_fence->GetCompletedValue(), (unsigned long long)g_allocDone[a]);
            }
            gpufault::Note("xr: the GPU is behind our copy list: a piece left out", (uint64_t)a, g_allocDone[a]);
            return nullptr;
        }
    }
    if (FAILED(g_alloc[a]->Reset()) || FAILED(g_list->Reset(g_alloc[a], nullptr))) return nullptr;
    g_allocAt = (a + 1) % kAllocs;
    g_openAlloc = a;
    return g_list;
}
void SubmitList() {
    g_list->Close();
    ID3D12CommandList* l = g_list;
    const bool was = natived3d::Ours();
    natived3d::SetOurs(true);   // ([stereo] native_replay's look at the game's queue: ours, never one of the left pass's lists)
    g_queue->ExecuteCommandLists(1, &l);
    g_queue->Signal(g_fence, ++g_fenceV);
    natived3d::SetOurs(was);
    g_allocDone[g_openAlloc] = g_fenceV;
}

// -- the mouse pointer over the flat picture -------------------------------------
// The game's pointer is Windows' own, never in the back buffer (FlatVR drew it into
// its picture). Here: the pointer's image rasterised as Windows draws it (on black
// and on white: what differs is its coverage), in a static swapchain of its own -
// made again when the shape changes - and a small quad laid on the flat picture
// where the pointer is in the game's window.
// A swapchain's next image, acquired and waited for - the wait bounded (2026-10-10). With
// SteamVR's headset asleep (its frames 100 ms apart) an endless wait held the game's draw thread
// for a minute, until the GPU behind it gave up (DXGI_ERROR_DEVICE_HUNG) and the game died. Now
// 20 ms (1 ms once a wait ran out in the last half second): that piece is left out of this frame,
// and its image, acquired already, is waited for again next time rather than another acquired
// (a chain whose images are all acquired gives no more). 1 ready, 0 ran out, -1 failed.
ULONGLONG g_waitRanOutAt = 0;
void ForgetPending(XrSwapchain sc) { for (PendingImage& q : g_pendingImg) if (q.sc == sc) q = PendingImage{}; }
// [headset_shot]: each swapchain's image last acquired and waited for - the one a layer of it shows (the frame's images are all released
// before xrEndFrame; a static image's only one, long ago). Kept for every swapchain whether a shot is on or not: a shot needs the ones before.
struct ShotImage { XrSwapchain sc; uint32_t idx; };
ShotImage g_shotImg[64] = {};
uint32_t g_shotImgAt = 0;
void NoteShotImage(XrSwapchain sc, uint32_t idx) {
    for (ShotImage& s : g_shotImg) if (s.sc == sc) { s.idx = idx; return; }
    g_shotImg[g_shotImgAt++ % 64] = ShotImage{sc, idx};
}

// -- swapchains made again in a session (chain_reaper.h) --------------------------
// Virtual Desktop's xrDestroySwapchain first flushes the game's queue (a Signal on it, then an endless WaitForSingleObject): called inside the game's present it
// held the draw thread until the driver took the device (2026-10-22 17:48, DXGI_ERROR_DEVICE_HUNG). A swapchain we stop using in a session is handed to the
// reaper instead; at a later frame's start, after xrBeginFrame, a fence of ours is put on the game's queue and waited for a while: if it came, the queue
// holds nothing the runtime's flush could wait for and the retired ones are destroyed; if not, the game goes on and it is tried again later. The wait is
// 20 ms, doubled after each drain that ran out up to [openxr] reap_drain_max_ms (chain_reaper.h DrainMs: on SteamVR at 2764x2780 a pair the 20 ms never
// came back, the retired ones piled up to XR_ERROR_LIMIT_REACHED - the inventory with no panel).
chainreap::Reaper<XrSwapchain> g_reaper;
std::atomic<float> g_reapDrainMaxMs{200.0f};   // [openxr] reap_drain_max_ms (LoadSettings); 20 = the same 20 ms every time, as before
chainreap::Limits ReapLimits() {
    chainreap::Limits l;
    l.drainMaxMs = g_reapDrainMaxMs.load();
    return l;
}
void RetireChain(XrSwapchain& sc, const char* what) {
    if (!sc) return;
    ForgetPending(sc);   // (an image of it whose wait ran out is waited for no more)
    g_reaper.Add(sc, UsNow() / 1000.0);
    static int told = 0;
    if (told < 3) { ++told; LogF("vrcam: openxr - the %s swapchain is let go (made again, or unused): destroyed once the game's queue is found drained, not in this present", what); }
    sc = XR_NULL_HANDLE;
}
void DestroyRetired(XrSwapchain sc) {
    gpufault::Note("xr: a retired swapchain destroyed", (uint64_t)(uintptr_t)sc);
    DestroyChain(sc);
}
// At a frame's start (OpenFrame, after xrBeginFrame).
void ReapChains() {
    const double now = UsNow() / 1000.0;
    const chainreap::Limits limits = ReapLimits();
    if (g_reaper.TellSlow(now, limits))
        LogF("vrcam: openxr - %u retired swapchain(s) have waited %.0f s: the game's queue was not found drained (%u tries ran out, the wait now %.0f ms, "
             "at most %.0f: [openxr] reap_drain_max_ms) - kept, not destroyed under it",
             (unsigned)g_reaper.Size(), g_reaper.OldestAgeMs(now) / 1000.0, g_reaper.RanOut(), g_reaper.DrainMs(limits), limits.drainMaxMs);
    if (!g_reaper.Due(now, limits) || gpufault::Removed() || !g_queue || !g_fence) return;
    const double waitMs = g_reaper.DrainMs(limits);
    UINT64 v = 0;
    if (SUCCEEDED(g_queue->Signal(g_fence, g_fenceV + 1))) v = ++g_fenceV;
    const bool drained = v && WaitFence(v, (DWORD)waitMs);
    const unsigned ranOut = g_reaper.RanOut();
    const size_t n = g_reaper.Sweep(drained, now, limits, &DestroyRetired);
    static int told = 0;
    if (drained && ranOut && n && told < 5) {   // a longer wait than the first did it
        ++told;
        LogF("vrcam: openxr - %u retired swapchain(s) destroyed after %u drain(s) that ran out: the game's queue drained within %.0f ms",
             (unsigned)n, ranOut, waitMs);
    }
}
// The 10 s line (OpenFrame): while any wait to be destroyed, or the window destroyed / drained / ran out any, or a fence wait woke on an older wait's arming -
// how many are alive and let go, and what the drains did. Nothing when all is quiet (a log line costs ~1 ms).
struct ReapTold { ULONGLONG at = 0; chainreap::Reaper<XrSwapchain>::Totals t; unsigned stale = 0; } g_reapTold;
void ReapTell() {
    const ULONGLONG now = GetTickCount64();
    if (!g_reapTold.at) { g_reapTold.at = now; return; }
    if (now - g_reapTold.at < 10000) return;
    const auto& t = g_reaper.Total();
    const unsigned stale = g_fenceStaleWakes.load();
    const size_t destroyed = t.destroyed - g_reapTold.t.destroyed, drained = t.drained - g_reapTold.t.drained, ranOut = t.ranOut - g_reapTold.t.ranOut;
    const unsigned staleN = stale - g_reapTold.stale;
    if (g_reaper.Size() || destroyed || drained || ranOut || staleN)
        LogF("vrcam: openxr - swapchains, 10 s: %u alive, %u let go and waiting to be destroyed (the oldest %.0f s); in 10 s destroyed %u after %u drain(s) "
             "that came back, %u ran out; fence waits that woke on an older wait's arming %u (waited on); this session destroyed %u, drains ran out %u",
             (unsigned)g_chains.Live(), (unsigned)g_reaper.Size(), g_reaper.OldestAgeMs(UsNow() / 1000.0) / 1000.0, (unsigned)destroyed, (unsigned)drained,
             (unsigned)ranOut, staleN, (unsigned)t.destroyed, (unsigned)t.ranOut);
    g_reapTold.at = now;
    g_reapTold.t = t;
    g_reapTold.stale = stale;
}
// The session's end: Teardown waited for the queue as it could; every retired one goes with the session, as all the others do.
void ReapAll() { g_reaper.All(&DestroyRetired); }
int NextImage(XrSwapchain sc, uint32_t* idx, const char* what) {
    char b[96];
    PendingImage* p = nullptr;
    for (PendingImage& q : g_pendingImg) if (q.sc && q.sc == sc) { p = &q; break; }
    if (p) {
        *idx = p->idx;
    } else {
        snprintf(b, sizeof b, "xrAcquireSwapchainImage(%s)", what);
        if (!Ok(xrAcquireSwapchainImage(sc, nullptr, idx), b)) return -1;
    }
    const ULONGLONG now = GetTickCount64();
    XrSwapchainImageWaitInfo wi{XR_TYPE_SWAPCHAIN_IMAGE_WAIT_INFO};
    wi.timeout = g_waitRanOutAt && now - g_waitRanOutAt < 500 ? 1000000 : 20000000;   // ns
    const double tw = UsNow();
    const XrResult r = xrWaitSwapchainImage(sc, &wi);
    g_clock.image += UsNow() - tw;
    if (r == XR_TIMEOUT_EXPIRED) {
        if (!p) for (PendingImage& q : g_pendingImg) if (!q.sc) { q = PendingImage{sc, *idx}; break; }
        if (!g_waitRanOutAt || now - g_waitRanOutAt > 10000)
            LogF("vrcam: openxr - the runtime holds the %s's images (the headset asleep?): left out of this frame, not waited for", what);
        g_waitRanOutAt = now;
        return 0;
    }
    if (p) *p = PendingImage{};   // waited for (or gone): acquired anew next time
    snprintf(b, sizeof b, "xrWaitSwapchainImage(%s)", what);
    if (!Ok(r, b)) return -1;
    NoteShotImage(sc, *idx);
    return 1;
}

ULONGLONG g_ptrRetryAt = 0;   // the pointer's picture was not uploaded: made again from then on

#include "xr_quad_atlas.h"         // a CPU-painted picture as a quad layer (the pointer, the stickers, the settings panel, the skill wheel ...)

// The pointer's picture: ONE swapchain for the session, kPtrMax square, the picture in its corner (imageRect n x n) - uploaded when what it shows
// changes. Until 0.192 each picture had a static swapchain of its own and eight were kept (vr/pointer_cache.h): with the panels SteamVR's 16 for a
// session ran out (vr/chain_count.h). The same picture under a new handle (the game makes its pointer anew every ~500 ms in an area change) uploads
// nothing, and no swapchain is made or destroyed for a new one (the 2026-10-27 device removal: chain_reaper.h).
constexpr int kPtrMax = 256;
QuadAtlas g_ptrAtlas;
std::vector<uint32_t> g_ptrPx;

// The pictures painted once a session - the laser's beam and dot, the inventory's two buttons, the map compass, the big map's button - in ONE
// swapchain (vr/sticker_atlas.h); a static swapchain each until 0.192. Each is put in when first needed (StickerPut) and shown once an upload
// that has it is done (StickerShown); the layers name g_stickers.sc and the picture's rectangle.
constexpr int kStickersW = 1600, kStickersH = 320;
stickers::Atlas g_stickerPx(kStickersW, kStickersH);
QuadAtlas g_stickers;
QuadAtlas g_kbAtlas;   // [openxr] name_keyboard: the keyboard's four pictures (HangKeyboard)
bool g_kbPainted = false, g_kbUploaded = false;
uint32_t g_stickersUp = 0;   // the generation the swapchain holds

void StickerPut(Sticker& s, int w, int h, const uint32_t* px, const char* what) {
    if (s.state) return;
    if (g_stickerPx.Put(w, h, px, &s.r)) {
        s.state = 1;
        s.gen = g_stickerPx.Gen();
    } else {
        s.state = -1;
        LogF("vrcam: openxr - %s: no room left in the stickers' picture (%dx%d) - not shown", what, kStickersW, kStickersH);
    }
}
bool StickerShown(const Sticker& s) {
    if (s.state <= 0) return false;
    if (g_stickersUp != g_stickerPx.Gen() && QuadAtlasUpload(g_stickers, (uint32_t)kStickersW, (uint32_t)kStickersH, g_stickerPx.Pixels(), "stickers", chaincount::kStickers))
        g_stickersUp = g_stickerPx.Gen();   // (not this time: its wait ran out or a copy still runs - asked again next frame)
    return g_stickers.shown && g_stickersUp >= s.gen;
}
// A part of a sticker (dx, dy from its corner, w x h), as a layer's imageRect.
XrRect2Di StickerRect(const Sticker& s, int dx, int dy, int w, int h) { return {{s.r.x + dx, s.r.y + dy}, {w, h}}; }
XrRect2Di StickerRect(const Sticker& s) { return StickerRect(s, 0, 0, s.r.w, s.r.h); }

void StickersTeardown() {   // with the session (Teardown): painted again in the next one
    QuadAtlasDestroy(g_ptrAtlas);
    g_ptrPx.clear();
    g_ptr = Pointer{};
    QuadAtlasDestroy(g_stickers);
    QuadAtlasDestroy(g_kbAtlas); g_kbUploaded = false;   // [openxr] name_keyboard
    g_stickerPx.Clear();
    g_stickersUp = 0;
    g_compass = g_rotIcon = Sticker{};
}

bool MakePointerImage(HCURSOR cur) {
    g_ptr.ok = false;
    g_ptr.shape = cur;
    ICONINFO ii{};
    if (!GetIconInfo(cur, &ii)) return false;
    BITMAP bm{};
    GetObjectW(ii.hbmMask, sizeof bm, &bm);
    const int n = std::clamp((int)bm.bmWidth, 16, 256);   // a monochrome cursor's mask is two images tall: its width is the size
    g_ptr.n = n; g_ptr.hotX = (int)ii.xHotspot; g_ptr.hotY = (int)ii.yHotspot;
    if (ii.hbmMask) DeleteObject(ii.hbmMask);
    if (ii.hbmColor) DeleteObject(ii.hbmColor);
    // on black, on white
    std::vector<uint32_t> px[2];
    HDC screen = GetDC(nullptr), dc = CreateCompatibleDC(screen);
    for (int k = 0; k < 2; ++k) {
        BITMAPINFO bi{};
        bi.bmiHeader = {sizeof(BITMAPINFOHEADER), n, -n, 1, 32, BI_RGB};
        void* bits = nullptr;
        HBITMAP dib = CreateDIBSection(dc, &bi, DIB_RGB_COLORS, &bits, nullptr, 0);
        if (!dib || !bits) { if (dib) DeleteObject(dib); continue; }
        HGDIOBJ old = SelectObject(dc, dib);
        memset(bits, k ? 0xFF : 0x00, (size_t)n * n * 4);
        DrawIconEx(dc, 0, 0, cur, 0, 0, 0, nullptr, DI_NORMAL);
        GdiFlush();
        px[k].assign((const uint32_t*)bits, (const uint32_t*)bits + (size_t)n * n);
        SelectObject(dc, old);
        DeleteObject(dib);
    }
    DeleteDC(dc);
    ReleaseDC(nullptr, screen);
    if (px[0].size() != (size_t)n * n || px[1].size() != (size_t)n * n) return false;
    // premultiplied: the colour as drawn on black, alpha = 1 - (white - black)
    std::vector<uint32_t> rgba((size_t)n * n);
    for (size_t i = 0; i < rgba.size(); ++i) {
        const uint32_t b = px[0][i], w = px[1][i];   // BGRA
        const uint32_t cover = 255 - std::clamp((int)(w & 0xFF) - (int)(b & 0xFF), 0, 255);
        rgba[i] = ((b >> 16) & 0xFF) | (b & 0xFF00) | ((b & 0xFF) << 16) | (cover << 24);
    }
    // the same picture under a new handle (the game makes its pointer anew, every ~500 ms in an area change): nothing uploaded
    const uint64_t key = ptrcache::Key(rgba.data(), rgba.size(), n, g_ptr.hotX, g_ptr.hotY);
    if (key == g_ptr.key && g_ptrAtlas.shown) {
        g_ptr.ok = true;
        return true;
    }
    // into the corner, its last column and row repeated past it (the quad reads at its edge what a swapchain of its own read there)
    g_ptrPx.assign((size_t)kPtrMax * kPtrMax, 0u);
    const int e = std::min(n + stickers::kPad, kPtrMax);
    for (int y = 0; y < e; ++y)
        for (int x = 0; x < e; ++x) g_ptrPx[(size_t)y * kPtrMax + x] = rgba[(size_t)std::min(y, n - 1) * n + std::min(x, n - 1)];
    if (!QuadAtlasUpload(g_ptrAtlas, (uint32_t)kPtrMax, (uint32_t)kPtrMax, g_ptrPx, "pointer", chaincount::kPointer)) {
        g_ptr.shape = nullptr;   // (its wait ran out, or a copy still runs: made again in a moment)
        g_ptrRetryAt = GetTickCount64() + 100;
        return false;
    }
    g_ptr.key = key;
    g_ptr.ok = true;
    return true;
}

// The pointer as a quad on the flat picture (pose and size of that picture's quad), or false:
// hidden, outside the game's window, or the game not in front. `crop` (u0 v0 u1 v1 of the window): the part of it the quad shows
// ([render] ui_band_16x9: the band of a menu's panel) - the pointer hidden past it; none: the whole window.
bool PointerQuad(const XrCompositionLayerQuad& pic, XrCompositionLayerQuad* out, const float* crop = nullptr) {
    static int why = -1;   // the reason it is not shown, to the log when it changes
    static ULONGLONG whyAt = 0;   // ... and no oftener than once a second (a pointer crossing a band's edge to and fro; the state said is the one in force then)
    auto no = [&](int w, const char* said) {
        if (w != why && GetTickCount64() - whyAt >= 1000) { why = w; whyAt = GetTickCount64(); LogF("vrcam: openxr - mouse pointer not shown: %s", said); }
        return false;
    };
    if (!g_wnd) return no(1, "no game window known");
    CURSORINFO ci{sizeof ci};
    if (!GetCursorInfo(&ci) || !ci.hCursor) return no(2, "no pointer (GetCursorInfo)");
    if (!(ci.flags & CURSOR_SHOWING)) return no(3, "the game hides it");
    POINT p = ci.ptScreenPos;
    RECT rc{};
    if (!ScreenToClient(g_wnd, &p) || !GetClientRect(g_wnd, &rc) || rc.right <= 0 || rc.bottom <= 0) return no(4, "the window has no size");
    if (p.x < 0 || p.y < 0 || p.x >= rc.right || p.y >= rc.bottom) return no(5, "outside the game's window");
    {   // (the part of the window the quad shows, tested before "shown" is said: said first, a pointer resting below a menu's 16:9 band wrote
        // "shown" and "not shown" at every frame - 300 lines each in his 13:48 run of 2026-11-27, up to 59 a second, a millisecond each
        // with [debug] log_async off)
        static const float kAll[4] = {0.0f, 0.0f, 1.0f, 1.0f};
        const float* cr = crop ? crop : kAll;
        const float qx = (float)p.x / rc.right, qy = (float)p.y / rc.bottom;
        if (qx < cr[0] || qx > cr[2] || qy < cr[1] || qy > cr[3]) return no(6, "outside the part of the window the panel shows (the 16:9 band)");
    }
    if (why != 0 && GetTickCount64() - whyAt >= 1000) { why = 0; whyAt = GetTickCount64(); Log("vrcam: openxr - mouse pointer shown on the flat picture"); }
    if (ci.hCursor != g_ptr.shape && (GetTickCount64() < g_ptrRetryAt || !MakePointerImage(ci.hCursor))) return false;
    if (!g_ptr.ok) return false;
    const float W = pic.size.width, H = pic.size.height, n = (float)g_ptr.n;
    // The pointer's size is its pixels of the picture: with a render size ([render] vr_resolution) the game's, not the window's
    // (the window may be small, the picture is as big as the game draws it). Where it points is the window's fraction either way.
    vrres::Size game;
    const float picW = vrres::GameSize(g_wnd, &game) ? (float)game.w : (float)rc.right, picH = game ? (float)game.h : (float)rc.bottom;
    static const float kWhole[4] = {0.0f, 0.0f, 1.0f, 1.0f};
    const float* c = crop ? crop : kWhole;
    const float cw = std::max(c[2] - c[0], 1e-3f), ch = std::max(c[3] - c[1], 1e-3f);
    const float hx = (float)p.x / rc.right, hy = (float)p.y / rc.bottom;   // the hot spot, as a fraction of the window
    if (hx < c[0] || hx > c[2] || hy < c[1] || hy > c[3]) return no(6, "outside the part of the window the panel shows (the 16:9 band)");
    const float fx = ((hx - c[0]) + (0.5f * n - (float)g_ptr.hotX) / picW) / cw;   // the image's middle, as a fraction of the quad
    const float fy = ((hy - c[1]) + (0.5f * n - (float)g_ptr.hotY) / picH) / ch;
    const XrVector3f off = Rot(pic.pose.orientation, {(fx - 0.5f) * W, (0.5f - fy) * H, 0.003f});   // a hair in front
    *out = pic;
    out->subImage.swapchain = g_ptrAtlas.sc;
    out->subImage.imageRect = {{0, 0}, {g_ptr.n, g_ptr.n}};
    out->pose.position = {pic.pose.position.x + off.x, pic.pose.position.y + off.y, pic.pose.position.z + off.z};
    out->size = {W * n / (picW * cw), H * n / (picH * ch)};
    out->layerFlags = XR_COMPOSITION_LAYER_BLEND_TEXTURE_SOURCE_ALPHA_BIT;
    return true;
}

// F1 and F3 in 3D (pointer_3d): the game's own pointer where its mouse points - the ground point under the mouse's pixel, as the game's mouse
// code sees it (vr/pointer3d.h; vrcam answers). The scene stands in the room, so the pointer is a quad too, hung at that point turned to the eyes,
// its hot spot on the point, as large as the pointer is on the flat picture seen from the same distance: a few centimetres, 2.4 degrees for a
// 32 px cursor. Nothing of the mouse is touched: only the picture of the cursor the game shows. `eyes` is the middle between the eyes (the room).
bool Pointer3dQuad(XrVector3f eyes, XrQuaternionf look, XrCompositionLayerQuad* out) {
    static int why = -1;   // the reason it is not shown, to the log when it changes
    auto no = [&](int w, const char* said) {
        if (w != why) { why = w; LogF("vrcam: openxr - mouse pointer in F%d (3D) not shown: %s", g_pairMode == kViewsWindow ? 1 : 3, said); }
        return false;
    };
    if (!g_cfg.pointer3d || !g_pointerAt) return false;
    if (!g_wnd) return no(1, "no game window known");
    CURSORINFO ci{sizeof ci};
    if (!GetCursorInfo(&ci) || !ci.hCursor) return no(2, "no pointer (GetCursorInfo)");
    if (!(ci.flags & CURSOR_SHOWING)) return no(3, "the game hides it");
    POINT p = ci.ptScreenPos;
    RECT rc{};
    if (!ScreenToClient(g_wnd, &p) || !GetClientRect(g_wnd, &rc) || rc.right <= 0 || rc.bottom <= 0) return no(4, "the window has no size");
    if (p.x < 0 || p.y < 0 || p.x >= rc.right || p.y >= rc.bottom) return no(5, "outside the game's window");
    const float u = ((float)p.x + 0.5f) / (float)rc.right, v = ((float)p.y + 0.5f) / (float)rc.bottom;
    PointerAt at{};
    if (!g_pointerAt(g_pairMode, u, v, &at)) return no(6, "no ground under it (the sky, or the view's camera not built yet)");
    if (ci.hCursor != g_ptr.shape && (GetTickCount64() < g_ptrRetryAt || !MakePointerImage(ci.hCursor))) return false;
    if (!g_ptr.ok) return false;
    XrVector3f point{at.at[0], at.at[1], at.at[2]};
    if (g_pairMode == kViewsWindow) {   // the window's frame into the room
        const XrVector3f r = Rot(Yaw(g_winAt.yaw), point);
        point = {r.x + g_winAt.centre.x, r.y + g_winAt.centre.y, r.z + g_winAt.centre.z};
    }
    const XrVector3f to{point.x - eyes.x, point.y - eyes.y, point.z - eyes.z};
    const float dist = std::max(0.2f, sqrtf(to.x * to.x + to.y * to.y + to.z * to.z));
    const float n = (float)g_ptr.n;
    const float px = std::max(0.0004f, 0.0013f * dist);   // metres a cursor pixel stands for at that distance
    const XrVector3f off = Rot(look, {(0.5f * n - (float)g_ptr.hotX) * px, ((float)g_ptr.hotY - 0.5f * n) * px, 0.004f});   // the hot spot on the point, a hair to the eyes
    *out = XrCompositionLayerQuad{XR_TYPE_COMPOSITION_LAYER_QUAD};
    out->space = g_space;
    out->eyeVisibility = XR_EYE_VISIBILITY_BOTH;
    out->subImage.swapchain = g_ptrAtlas.sc;
    out->subImage.imageRect = {{0, 0}, {g_ptr.n, g_ptr.n}};
    out->pose.orientation = look;
    out->pose.position = {point.x + off.x, point.y + off.y, point.z + off.z};
    out->size = {n * px, n * px};
    out->layerFlags = XR_COMPOSITION_LAYER_BLEND_TEXTURE_SOURCE_ALPHA_BIT;
    if (why != 0) { why = 0; LogF("vrcam: openxr - mouse pointer shown on F%d's ground (3D): the game's mouse at %.3f, %.3f of its window is the ground %.2f m from you, at %.2f %.2f %.2f",
                                  g_pairMode == kViewsWindow ? 1 : 3, u, v, dist, point.x, point.y, point.z); }
    return true;
}

// -- the game's interface in the room ---------------------------------------------
// The toolbar and the map hud.cpp takes out of the picture (NativeHud), hung where
// FlatVR hung them from BodyWalkVR_GameHud - the same anchors, sizes and turns, the
// same look ([hud] in d2r_vr.ini) - as quad layers of our own: each piece drawn every
// headset frame into a swapchain of its own by FlatVR's shader (the toolbar taken
// from premultiplied transmittance to plain premultiplied colour, cut in two if asked;
// the map as a glass orb in the palm), on the game's queue after the pair.
//
// The shader is FlatVR's own, as it is (its author's leave to publish it here).
const char kHudShader[] = R"(
cbuffer Hud : register(b0) {
  float g_encoded; float g_time; float g_aspect; float g_size;
  float g_glow;   // the orb's halo and rim, 0..1 (flat_vr_game_hud_orb_glow)
  float3 g_tint;  // the orb's colour: halo, rim, mist (flat_vr_game_hud_orb_color)
  float g_zoom;   // the map on the orb, 1 = its width across the ball
  float g_alpha;  // the orb's glass, rim and halo (the map's lines keep theirs)
  float g_split;  // the toolbar in two halves side by side: 0 no, 1 the turned half below, 2 above (bar_split)
  float g_opacity;  // the whole picture's opacity, premultiplied (the monster bar's [hud] monster_alpha); 0 = whole - the other callers pass 0
  // [hud] map_top_down / map_rotate (vr/map_turn.h): the map seen from above, turned with the look - a point q of the square picture
  // (-1..1, y down; 1 the circle that fits it, the orb's edge) is the share's uv g_hero + (dot(g_turnM.xy, q), dot(g_turnM.zw, q)).
  // g_turn 0: as before (the other callers pass zeros)
  float g_turn; float2 g_hero; float g_turnPad;   // g_turnPad: > 0 the last v sampled (the big map: above the toolbar's strip), 0 all
  float4 g_turnM;
  // [render] ui_band_16x9 / menu_unveil: > 0.5 the game's veil under the menus taken out, looked for in that many rows from the top - the band, or
  // the whole canvas (a menu's panel; vr/vr_resolution.h UnveilRows / VeilOf / Unveil); the other callers pass 0
  float g_unveil;
};
Texture2D<float4> g_src : register(t0);
SamplerState g_smp : register(s0);

float4 VSMain(uint id : SV_VertexID) : SV_Position {
  float2 uv = float2((id << 1) & 2, id & 2);
  return float4(uv * float2(2.0, -2.0) + float2(-1.0, 1.0), 0.0, 1.0);
}

// The toolbar cut in two (g_split): the output is half as wide and twice as
// tall. The right half (blue orb at its right end) is copied as it is; the left
// half (red orb at its left end) turned end for end beside it, so the red orb
// lands next to the blue one.
int2 SplitSource(int2 p) {
  uint w, h;
  g_src.GetDimensions(w, h);
  const int half = (int(w) + 1) / 2, H = int(h);
  const bool turnedBelow = g_split < 1.5;
  const bool turned = turnedBelow ? p.y >= H : p.y < H;
  const int row = turnedBelow ? (turned ? p.y - H : p.y) : (turned ? p.y : p.y - H);
  if (!turned)
    return int2(int(w) - half + p.x, row);
  return int2(half - 1 - p.x, H - 1 - row);
}

float2 TurnedUv(float2 q) { return g_hero + float2(dot(g_turnM.xy, q), dot(g_turnM.zw, q)); }

// The veil the game lays under a menu (near black, one coverage): the most see-through sample that is veil at all of the band's (g_unveil rows:
// the band, or the whole canvas) corners, side middles and top / bottom middles and 5 points along the canvas's last row below a band; alpha 0:
// none. vr/vr_resolution.h VeilSampleAt / VeilOf, the same points and numbers (the idea d2r-pcvr's ui_blit.cpp Undim, the code ours).
float4 VeilOf() {
  uint w, h;
  g_src.GetDimensions(w, h);
  const uint rows = clamp(uint(g_unveil + 0.5), 1u, h);
  const int r = int(w) - 1, b = int(rows) - 1, mid = int(rows / 2u), cx = int(w / 2u), last = int(h) - 1;
  const int2 at[13] = {int2(0, 0), int2(r, 0), int2(0, b), int2(r, b), int2(0, mid), int2(r, mid), int2(cx, 0), int2(cx, b),
                       int2(int(w / 6u), last), int2(int(w * 2u / 6u), last), int2(int(w * 3u / 6u), last),
                       int2(int(w * 4u / 6u), last), int2(int(w * 5u / 6u), last)};
  const int n = rows < h ? 13 : 8;
  float4 best = 0.0;
  [unroll] for (int i = 0; i < 13; ++i) {
    const float4 p = g_src.Load(int3(at[i], 0));
    const float through = saturate(p.a);
    const bool veil = i < n && through > 0.05 && through < 0.98 && max(p.r, max(p.g, p.b)) < 0.02;
    if (veil && through > best.a) best = float4(max(p.rgb, 0.0), through);
  }
  return best;
}
// A pixel with the veil out: what the game drew alone (nothing where only the veil was); the panels' soft black drop shadows go with it.
float4 Unveil(float4 c, float4 veil) {
  const float t = saturate(saturate(c.a) / veil.a);
  if (t > 1.0 - 1.0 / 512.0) return float4(0.0, 0.0, 0.0, 1.0);
  const float opacity = 1.0 - t;
  const float3 rgb = clamp(c.rgb - veil.rgb * t, 0.0, opacity);
  const float keep = max(smoothstep(0.5, 0.6, opacity), smoothstep(0.04, 0.08, max(rgb.r, max(rgb.g, rgb.b)) / max(opacity, 1e-6)));
  return float4(rgb * keep, 1.0 - opacity * keep);
}

float4 PSMain(float4 pos : SV_Position) : SV_Target {
  const int2 at = g_split > 0.5 ? SplitSource(int2(pos.xy)) : int2(pos.xy);
  float4 c;
  if (g_turn > 1.5) {   // [hud] map_stick_zoom: magnified about g_hero by 1 / g_turnM.x, the picture's own shape (not turned)
    uint sw, sh;
    g_src.GetDimensions(sw, sh);
    const float2 uv = g_hero + (pos.xy / float2(sw, sh) - g_hero) * g_turnM.x;
    if (any(uv < 0.0) || uv.x > 1.0 || uv.y > (g_turnPad > 0.0 ? g_turnPad : 1.0)) return 0.0;
    c = g_src.SampleLevel(g_smp, uv, 0);
  } else if (g_turn > 0.5) {   // the map from above (and turned): a round map, nothing past the circle or the box
    const float2 q = pos.xy / g_size * 2.0 - 1.0;
    const float2 uv = TurnedUv(q);
    const float edge = saturate((1.0 - length(q)) * g_size * 0.5 + 0.5);
    if (edge <= 0.0 || any(uv < 0.0) || uv.x > 1.0 || uv.y > (g_turnPad > 0.0 ? g_turnPad : 1.0)) return 0.0;   // (g_turnPad: the last row, the big map's)
    c = g_src.SampleLevel(g_smp, uv, 0);
    c.a = 1.0 - (1.0 - c.a) * edge;   // (alpha is the world's share: the coverage faded at the rim)
  } else {
    c = g_src.Load(int3(at, 0));
    if (g_unveil > 0.5) {   // the game's veil under the menus out
      const float4 veil = VeilOf();
      if (veil.a >= 0.05) c = Unveil(c, veil);
    }
  }
  float cover = saturate(1.0 - c.a);
  float3 straight = cover > 1e-4 ? saturate(max(c.rgb, 0.0) / cover) : 0.0;
  if (g_encoded > 0.5)
    straight = pow(straight, 2.2);
  const float k = g_opacity > 0.0 ? saturate(g_opacity) : 1.0;
  return float4(straight * cover, cover) * k;
}

float Hash(float2 p) { return frac(sin(dot(p, float2(127.1, 311.7))) * 43758.5453); }
float Noise(float2 p) {
  float2 i = floor(p), f = frac(p);
  f = f * f * (3.0 - 2.0 * f);
  return lerp(lerp(Hash(i), Hash(i + float2(1, 0)), f.x),
              lerp(Hash(i + float2(0, 1)), Hash(i + float2(1, 1)), f.x), f.y);
}

static const float kSpan = 1.6;  // the quad reaches this many radii from the centre (kOrbSpan)

float4 PSOrb(float4 pos : SV_Position) : SV_Target {
  float2 q = (pos.xy / g_size * 2.0 - 1.0) * kSpan;
  q.y = -q.y;
  float r = length(q);
  float px = 2.0 * kSpan / g_size;  // one pixel, in radii

  // The halo round the ball.
  float d = max(r - 1.0, 0.0);
  // Gone to nothing before the quad's edge (inscribed circle), so no square shows.
  float fade = 1.0 - smoothstep(0.0, kSpan - 1.05, d);
  float halo = exp(-d * 6.0) * 0.45 * g_glow * fade * (0.85 + 0.15 * sin(g_time * 1.7));
  halo *= g_alpha;
  float4 outside = float4(g_tint * halo, halo);

  float z = sqrt(saturate(1.0 - r * r));
  float3 n = float3(q, z);

  // The whole map stretched over the front half, its width across the ball,
  // its own shape kept (nothing above and below it on a wide map).
  float2 uv = float2(0.5 + q.x * 0.5, 0.5 - q.y * 0.5 * max(g_aspect, 0.01)) - 0.5;
  uv = uv / max(g_zoom, 0.1) + 0.5;  // zoomed about the middle
  if (g_turn > 1.5) uv = g_hero + (uv - g_hero) * g_turnM.x;   // [hud] map_stick_zoom: magnified about the hero
  else if (g_turn > 0.5) uv = TurnedUv(float2(q.x, -q.y));   // from above and turned: about the hero, the zoom in g_turnM
  float inMap = all(uv >= 0.0) && all(uv <= 1.0) ? 1.0 : 0.0;
  float4 c = g_src.SampleLevel(g_smp, saturate(uv), 0);
  // D2R's automap is thin, half see-through lines: their coverage is raised
  // so they read over the glass instead of drowning in it.
  float cover = saturate((1.0 - c.a) * 2.5) * inMap;
  float3 map = cover > 1e-4 ? saturate(max(c.rgb, 0.0) / cover) : 0.0;
  if (g_encoded > 0.5)
    map = pow(map, 2.2);

  // Glass, mist, rim, highlight.
  float3 col = g_tint * 0.05;
  float mist = Noise(q * 3.0 + float2(g_time * 0.15, -g_time * 0.10)) *
               Noise(q * 5.0 - float2(g_time * 0.20, g_time * 0.07));
  col += g_tint * 0.5 * mist * (1.0 - 0.5 * z);
  float fres = pow(1.0 - z, 3.0);
  col += g_tint * fres * (0.3 + 0.9 * g_glow);
  float3 l = normalize(float3(-0.4, 0.6, 0.7));
  float spec = pow(saturate(dot(n, normalize(l + float3(0, 0, 1)))), 60.0) * 0.9;
  // The glass is see-through - the room shows through it, more at the middle
  // than at the rim - and the map lies over it, nearly opaque where drawn.
  float glass = saturate(0.30 + 0.55 * fres + spec) * g_alpha;
  float mapA = cover * (0.7 + 0.3 * z);
  float a = saturate(glass + mapA * (1.0 - glass));
  float3 lit = saturate(col + spec) * glass * (1.0 - mapA) + map * 1.3 * mapA;
  float4 inside = float4(saturate(lit), a);

  float w = saturate((1.0 - r) / px + 0.5);  // the edge, a pixel wide
  return lerp(outside, inside, w);
}
)";

// A gesture zone's ball (HangZones) in its cell of the zones' atlas: see-through glass
// in the zone's colour, thin at the middle and thick at the rim, a highlight, and a
// halo as strong as its glow. Premultiplied, as the quad layers take it.
const char kBallShader[] = R"(
cbuffer Ball : register(b0) {
  float2 g_cell;   // the cell's top left, pixels
  float g_size;    // the cell's side, pixels
  float g_time;    // seconds, for the halo's breathing
  float3 g_rgb;    // the zone's colour, linear
  float g_alpha;   // its opacity
  float g_glow;    // its halo and rim, 0..1
  float3 g_pad;
};

static const float kSpan = 1.6;  // the quad reaches this many radii from the centre (kOrbSpan)

float4 PSBall(float4 pos : SV_Position) : SV_Target {
  float2 q = ((pos.xy - g_cell) / g_size * 2.0 - 1.0) * kSpan;
  q.y = -q.y;
  float r = length(q);
  float px = 2.0 * kSpan / g_size;  // one pixel, in radii

  // The halo, gone to nothing before the quad's edge.
  float d = max(r - 1.0, 0.0);
  float fade = 1.0 - smoothstep(0.0, kSpan - 1.05, d);
  float halo = exp(-d * 7.0) * 0.5 * g_glow * fade * (0.85 + 0.15 * sin(g_time * 2.1)) * g_alpha;
  float4 outside = float4(g_rgb * halo, halo);

  float z = sqrt(saturate(1.0 - r * r));
  float3 n = float3(q, z);
  float fres = pow(1.0 - z, 2.5);
  float3 l = normalize(float3(-0.4, 0.6, 0.7));
  float spec = pow(saturate(dot(n, normalize(l + float3(0, 0, 1)))), 50.0) * 0.8;
  float a = saturate((0.35 + 0.65 * fres) * g_alpha + 0.6 * spec);
  float3 col = saturate(g_rgb * (0.55 + 0.45 * fres + 0.6 * g_glow * fres) + spec);
  float4 inside = float4(col * a, a);

  float w = saturate((1.0 - r) / px + 0.5);  // the edge, a pixel wide
  return lerp(outside, inside, w);
}
)";

constexpr uint32_t kOrbPx = 512;   // the orb's swapchain, square
constexpr UINT kHudTurn = 8;         // the map's turn's constants (DrawHud's `turn`)
constexpr UINT kHudConstants = 21;   // the Hud cbuffer: the 12 every piece passes, the turn's 8, g_unveil (DrawHud's `unveilRows`)
constexpr float kOrbSpan = 1.6f;   // the orb's quad, in radii from its centre (kSpan in the shader)

ID3D12RootSignature* g_hudRs = nullptr;
ID3D12PipelineState* g_hudPso[3] = {};   // the flat piece, the orb, a gesture zone's ball
ID3D12DescriptorHeap* g_srvHeap = nullptr;   // shader-visible, a ring: two pieces a frame
ID3D12DescriptorHeap* g_rtvHeap = nullptr;
UINT g_srvInc = 0, g_rtvInc = 0;
constexpr int kSrvRing = 64;   // (was 16: as many as the allocators - a slot is rewritten only after the list that read it is done; room to spare now)
uint32_t g_srvAt = 0;
bool g_hudFailed = false;

// [openxr] prewarm (2026-11-25: "FlatVR's shader compiled" inside the first VR frame's layers, a 126 ms hitch): the pipeline is built on a worker
// as the session is made (PrewarmHudPipeline), off every frame - D3DCompile and the device's Create* calls are free-threaded. While it builds,
// the pieces that need it stay out of the frame (MakeHudPipeline false); the globals are the worker's until it says done (g_hudBuild 2, release).
std::atomic<int> g_hudBuild{0};      // 0 not asked, 1 building on the worker, 2 the worker is done (made or failed: MakeHudPipelineNow looks again)
std::atomic<bool> g_prewarm{true};   // [openxr] prewarm (LoadSettings)
bool MakeHudPipelineNow();
bool MakeHudPipeline() {
    if (g_hudBuild.load(std::memory_order_acquire) == 1) return false;   // (being built off the frame: this frame without those pieces)
    return MakeHudPipelineNow();
}
bool MakeHudPipelineNow() {
    if (g_hudPso[0] && g_hudPso[1] && g_hudPso[2]) return true;
    if (g_hudFailed) return false;
    const double builtFrom = UsNow();
    g_hudFailed = true;   // until it is all made
    HMODULE dc = LoadLibraryW(L"d3dcompiler_47.dll");
    const pD3DCompile compile = dc ? (pD3DCompile)GetProcAddress(dc, "D3DCompile") : nullptr;
    using SerializeFn = HRESULT(WINAPI*)(const D3D12_ROOT_SIGNATURE_DESC*, D3D_ROOT_SIGNATURE_VERSION, ID3DBlob**, ID3DBlob**);
    HMODULE d12 = GetModuleHandleW(L"d3d12.dll");
    const SerializeFn serialize = d12 ? (SerializeFn)GetProcAddress(d12, "D3D12SerializeRootSignature") : nullptr;
    if (!compile || !serialize) { Log("vrcam: openxr - interface in the room: no shader compiler (d3dcompiler_47.dll) - the toolbar and the map stay off"); return false; }
    ID3DBlob* blobs[4] = {};
    const char* const entry[4] = {"VSMain", "PSMain", "PSOrb", "PSBall"};
    for (int i = 0; i < 4; ++i) {
        ID3DBlob* err = nullptr;
        const char* const src = i == 3 ? kBallShader : kHudShader;
        if (FAILED(compile(src, strlen(src), "d2rvr_hud", nullptr, nullptr, entry[i], i ? "ps_5_0" : "vs_5_0",
                           D3DCOMPILE_OPTIMIZATION_LEVEL3, 0, &blobs[i], &err))) {
            LogF("vrcam: openxr - interface in the room: %s did not compile: %s", entry[i], err ? (const char*)err->GetBufferPointer() : "?");
            if (err) err->Release();
            return false;
        }
        if (err) err->Release();
    }
    D3D12_DESCRIPTOR_RANGE range{D3D12_DESCRIPTOR_RANGE_TYPE_SRV, 1, 0, 0, 0};
    D3D12_ROOT_PARAMETER rp[2] = {};
    rp[0].ParameterType = D3D12_ROOT_PARAMETER_TYPE_32BIT_CONSTANTS;
    rp[0].Constants = {0, 0, kHudConstants};
    rp[0].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;
    rp[1].ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;
    rp[1].DescriptorTable = {1, &range};
    rp[1].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;
    D3D12_STATIC_SAMPLER_DESC smp{};
    smp.Filter = D3D12_FILTER_MIN_MAG_MIP_LINEAR;
    smp.AddressU = smp.AddressV = smp.AddressW = D3D12_TEXTURE_ADDRESS_MODE_CLAMP;
    smp.MaxLOD = D3D12_FLOAT32_MAX;
    smp.ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;
    const D3D12_ROOT_SIGNATURE_DESC rsd{2, rp, 1, &smp, D3D12_ROOT_SIGNATURE_FLAG_NONE};
    ID3DBlob* rsBlob = nullptr, *rsErr = nullptr;
    const bool rsOk = SUCCEEDED(serialize(&rsd, D3D_ROOT_SIGNATURE_VERSION_1, &rsBlob, &rsErr)) &&
                      SUCCEEDED(g_dev->CreateRootSignature(0, rsBlob->GetBufferPointer(), rsBlob->GetBufferSize(), __uuidof(ID3D12RootSignature), (void**)&g_hudRs));
    if (rsBlob) rsBlob->Release();
    if (rsErr) rsErr->Release();
    bool ok = rsOk;
    for (int k = 0; k < 3 && ok; ++k) {
        D3D12_GRAPHICS_PIPELINE_STATE_DESC d{};
        d.pRootSignature = g_hudRs;
        d.VS = {blobs[0]->GetBufferPointer(), blobs[0]->GetBufferSize()};
        d.PS = {blobs[1 + k]->GetBufferPointer(), blobs[1 + k]->GetBufferSize()};
        d.BlendState.RenderTarget[0].RenderTargetWriteMask = D3D12_COLOR_WRITE_ENABLE_ALL;
        d.SampleMask = UINT_MAX;
        d.RasterizerState.FillMode = D3D12_FILL_MODE_SOLID;
        d.RasterizerState.CullMode = D3D12_CULL_MODE_NONE;
        d.RasterizerState.DepthClipEnable = TRUE;
        d.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
        d.NumRenderTargets = 1;
        d.RTVFormats[0] = DXGI_FORMAT_R8G8B8A8_UNORM_SRGB;
        d.SampleDesc.Count = 1;
        ok = SUCCEEDED(g_dev->CreateGraphicsPipelineState(&d, __uuidof(ID3D12PipelineState), (void**)&g_hudPso[k]));
    }
    for (ID3DBlob* b : blobs) if (b) b->Release();
    if (ok) {
        D3D12_DESCRIPTOR_HEAP_DESC hd{D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV, kSrvRing, D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE, 0};
        ok = SUCCEEDED(g_dev->CreateDescriptorHeap(&hd, __uuidof(ID3D12DescriptorHeap), (void**)&g_srvHeap));
        D3D12_DESCRIPTOR_HEAP_DESC rd{D3D12_DESCRIPTOR_HEAP_TYPE_RTV, kRtvs, D3D12_DESCRIPTOR_HEAP_FLAG_NONE, 0};
        ok = ok && SUCCEEDED(g_dev->CreateDescriptorHeap(&rd, __uuidof(ID3D12DescriptorHeap), (void**)&g_rtvHeap));
        g_srvInc = g_dev->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
        g_rtvInc = g_dev->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_RTV);
        if (ok) {   // every slot a valid (null) view: the gesture zones' balls bind slot 0 and read nothing from it, and a table over a slot nobody wrote is undefined
            D3D12_SHADER_RESOURCE_VIEW_DESC nv{};
            nv.Format = DXGI_FORMAT_R16G16B16A16_FLOAT;
            nv.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
            nv.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
            nv.Texture2D.MipLevels = 1;
            D3D12_CPU_DESCRIPTOR_HANDLE h = g_srvHeap->GetCPUDescriptorHandleForHeapStart();
            for (int i = 0; i < kSrvRing; ++i, h.ptr += g_srvInc) g_dev->CreateShaderResourceView(nullptr, &nv, h);
            g_srvHeap->SetName(L"d2rvr xr srv ring");
            g_rtvHeap->SetName(L"d2rvr xr rtv heap");
        }
    }
    if (!ok) { Log("vrcam: openxr - interface in the room: the pipeline could not be made - the toolbar and the map stay off"); return false; }
    g_hudFailed = false;
    LogF("vrcam: openxr - interface in the room: FlatVR's shader compiled (the toolbar, the map orb; the gesture zones' balls) in %.0f ms%s",
         (UsNow() - builtFrom) / 1000.0, g_hudBuild.load() == 1 ? ", made ahead on a worker as the session started ([openxr] prewarm): no frame waited for it" : "");
    return true;
}
// The session is made (its start thread, before the runtime's go): the pipeline built on a worker, once a process (it stays across sessions).
void PrewarmHudPipeline() {
    if (!g_prewarm.load() || !g_dev) return;
    int none = 0;
    if (!g_hudBuild.compare_exchange_strong(none, 1)) return;
    std::thread([] {
        MakeHudPipelineNow();
        g_hudBuild.store(2, std::memory_order_release);
    }).detach();
}

// Its swapchain handed to the reaper (destroyed later, once the game's queue is drained: chain_reaper.h) and its render-target places given back.
void ReleaseHudOut(HudOut& o) {
    if (!o.sc) return;
    gpufault::Note("xr: interface swapchain retired", (uint64_t)(uintptr_t)o.sc, ((uint64_t)o.w << 32) | o.h);
    RetireChain(o.sc, "interface");
    gpufault::Note("xr: render-target slots given back", (uint64_t)o.rtv0, (uint64_t)o.img.size());
    g_rtvSlots.Give(o.rtv0, (int)o.img.size());
    o.img.clear();
    o.rtv0 = 0;
    o.w = o.h = 0;
}

bool EnsureHudOut(HudOut& o, uint32_t w, uint32_t h, const char* what) {
    if (o.sc && o.w == w && o.h == h) return true;
    if (o.sc) {
        SettleGpu();           // (our lists that draw into its images are done before their views are written over; bounded)
        ReleaseHudOut(o);
    }
    o.w = w; o.h = h;
    bool srgb = false;
    for (int64_t f : g_formats) if (f == DXGI_FORMAT_R8G8B8A8_UNORM_SRGB) srgb = true;
    if (!srgb) return false;
    XrSwapchainCreateInfo ci{XR_TYPE_SWAPCHAIN_CREATE_INFO};
    ci.usageFlags = XR_SWAPCHAIN_USAGE_COLOR_ATTACHMENT_BIT;
    ci.format = DXGI_FORMAT_R8G8B8A8_UNORM_SRGB; ci.sampleCount = 1; ci.width = w; ci.height = h; ci.faceCount = 1; ci.arraySize = 1; ci.mipCount = 1;
    if (!Ok(xrCreateSwapchain(g_session, &ci, &o.sc), "xrCreateSwapchain(interface)")) { o.sc = XR_NULL_HANDLE; return false; }
    g_chains.Made(o.sc, chaincount::kInterface);
    uint32_t n = 0;   // (a panel: listed below the frame-generation bridge, vr/frame_gen.h)
    framegenlib::PanelImages(o.sc, 0, &n, nullptr);
    std::vector<XrSwapchainImageD3D12KHR> img(n, {XR_TYPE_SWAPCHAIN_IMAGE_D3D12_KHR});
    framegenlib::PanelImages(o.sc, n, &n, (XrSwapchainImageBaseHeader*)img.data());
    o.rtv0 = g_rtvSlots.Take((int)n);
    if (o.rtv0 < 0) {   // the heap is full: no view of anybody else's is taken over (that drew into the wrong chain's image)
        RetireChain(o.sc, "interface");
        o.rtv0 = 0;
        static bool told = false;
        if (!told) { told = true; LogF("vrcam: openxr - interface in the room: no room in the render-target heap for the %s's %u images - it stays out", what, n); }
        return false;
    }
    gpufault::Note("xr: interface swapchain made", (uint64_t)(uintptr_t)o.sc, ((uint64_t)w << 32) | h);
    gpufault::Note("xr: render-target slots taken", (uint64_t)o.rtv0, n);
    for (uint32_t i = 0; i < n; ++i) {
        o.img.push_back(img[i].texture);
        D3D12_RENDER_TARGET_VIEW_DESC rv{};
        rv.Format = DXGI_FORMAT_R8G8B8A8_UNORM_SRGB;
        rv.ViewDimension = D3D12_RTV_DIMENSION_TEXTURE2D;
        D3D12_CPU_DESCRIPTOR_HANDLE hnd = g_rtvHeap->GetCPUDescriptorHandleForHeapStart();
        hnd.ptr += (SIZE_T)(o.rtv0 + (int)i) * g_rtvInc;
        g_dev->CreateRenderTargetView(img[i].texture, &rv, hnd);
    }
    LogF("vrcam: openxr - interface in the room: the %s's swapchain %ux%u", what, w, h);
    return true;
}

// One piece drawn into its swapchain's next image, on our list on the game's queue.
// dw x dh: the corner of the image drawn into (0 = all of it): a chain larger than the picture, the monster bar's.
// turn: [hud] map_top_down / map_rotate's 8 constants (g_turn, g_hero, pad, g_turnM), or none (zeros: as before).
bool DrawHud(HudOut& o, ID3D12Resource* src, bool orb, const float cb[12], uint32_t dw = 0, uint32_t dh = 0, const float* turn = nullptr, uint32_t unveilRows = 0) {
    if (!dw || dw > o.w) dw = o.w;
    if (!dh || dh > o.h) dh = o.h;
    o.usedAt = GetTickCount64();
    uint32_t idx = 0;
    XrSwapchainImageReleaseInfo ri{XR_TYPE_SWAPCHAIN_IMAGE_RELEASE_INFO};
    if (NextImage(o.sc, &idx, "interface") <= 0) return false;
    ID3D12GraphicsCommandList* l = OpenList();
    if (!l || idx >= o.img.size()) { xrReleaseSwapchainImage(o.sc, &ri); return false; }
    const uint32_t slot = g_srvAt++ % kSrvRing;
    D3D12_SHADER_RESOURCE_VIEW_DESC sv{};
    sv.Format = DXGI_FORMAT_R16G16B16A16_FLOAT;
    sv.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
    sv.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
    sv.Texture2D.MipLevels = 1;
    D3D12_CPU_DESCRIPTOR_HANDLE cpu = g_srvHeap->GetCPUDescriptorHandleForHeapStart();
    cpu.ptr += (SIZE_T)slot * g_srvInc;
    g_dev->CreateShaderResourceView(src, &sv, cpu);
    D3D12_GPU_DESCRIPTOR_HANDLE gpu = g_srvHeap->GetGPUDescriptorHandleForHeapStart();
    gpu.ptr += (UINT64)slot * g_srvInc;
    D3D12_CPU_DESCRIPTOR_HANDLE rtv = g_rtvHeap->GetCPUDescriptorHandleForHeapStart();
    rtv.ptr += (SIZE_T)(o.rtv0 + (int)idx) * g_rtvInc;
    l->SetDescriptorHeaps(1, &g_srvHeap);
    l->SetGraphicsRootSignature(g_hudRs);
    l->SetPipelineState(g_hudPso[orb ? 1 : 0]);
    static const float kNoTurn[kHudTurn] = {};
    l->SetGraphicsRoot32BitConstants(0, 12, cb, 0);
    l->SetGraphicsRoot32BitConstants(0, kHudTurn, turn ? turn : kNoTurn, 12);
    const float unveilCb = (float)unveilRows;   // (0: none; else the rows the veil is looked for in)
    l->SetGraphicsRoot32BitConstants(0, 1, &unveilCb, 12 + kHudTurn);
    l->SetGraphicsRootDescriptorTable(1, gpu);
    l->OMSetRenderTargets(1, &rtv, FALSE, nullptr);
    const D3D12_VIEWPORT vp{0.0f, 0.0f, (float)dw, (float)dh, 0.0f, 1.0f};
    const D3D12_RECT sc{0, 0, (LONG)dw, (LONG)dh};
    l->RSSetViewports(1, &vp);
    l->RSSetScissorRects(1, &sc);
    l->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    l->DrawInstanced(3, 1, 0, 0);   // the image stays a render target: as the binding wants it back
    SubmitList();
    return Ok(xrReleaseSwapchainImage(o.sc, &ri), "xrReleaseSwapchainImage(interface)");
}

// -- [cinema] video_3d: the film in 3D (vr/video3d/video3d.h) -----------------------
// The film's pixels in the flat picture: the movie player draws at the window's own size in the frame's top left (MovieBand), the film's 16:9 in the middle of
// that (FilmIn). Shared by the drawing below and the big screen in CloseFrame, so both take the same rectangle.
cinema::Crop FilmNow() {
    RECT client{};
    const bool win = g_wnd && GetClientRect(g_wnd, &client) && client.right > 0 && client.bottom > 0;
    return cinema::FilmIn(cinema::MovieBand(g_quadChain.w, g_quadChain.h, win ? (uint32_t)client.right : 0u, win ? (uint32_t)client.bottom : 0u));
}
bool g_film3dShown = false;        // this frame's screen has its two eyes
cinema::Crop g_film3dFilm{};       // ... drawn from this rectangle of the frame
bool g_film3dWasPlaying = false;   // a film played the frame before (a new one forgets the last one's depth)

// While a film plays with [cinema] video_3d on: the film of this back buffer in 3D into g_film3d (vr/video3d). False: the screen stays flat this frame
// (the key off, no pipeline, a format it cannot read, no image) - never an empty screen.
bool DrawFilm3d(ID3D12Resource* bb) {
    const bool playing = g_cfg.video3d && gamestate::CinemaPlaying();
    if (playing && !g_film3dWasPlaying) video3d::Reset();
    g_film3dWasPlaying = playing;
    if (!playing || !bb || !g_dev || !g_queue || gpufault::Removed()) return false;
    if (!video3d::Start(g_dev, g_queue)) return false;
    const D3D12_RESOURCE_DESC bd = bb->GetDesc();
    DXGI_FORMAT view = DXGI_FORMAT_UNKNOWN;
    uint32_t enc = video3d::kSrcLinear;
    switch (Family(bd.Format)) {   // what sampling the back buffer gives: linear light through an _SRGB view; a 10-bit buffer has no such twin
        case 1: view = DXGI_FORMAT_R8G8B8A8_UNORM_SRGB; break;
        case 2: view = DXGI_FORMAT_B8G8R8A8_UNORM_SRGB; break;
        case 3: view = DXGI_FORMAT_R10G10B10A2_UNORM; enc = video3d::kSrcGamma; break;
        case 4: view = DXGI_FORMAT_R16G16B16A16_FLOAT; break;
        default: return false;
    }
    const cinema::Crop film = FilmNow();
    if (film.w < 16 || film.h < 16 || film.x + film.w > bd.Width || film.y + film.h > bd.Height) return false;
    if (!MakeHudPipeline() || !EnsureHudOut(g_film3d, film.w * 2, film.h, "3D film")) return false;
    g_film3d.usedAt = GetTickCount64();
    uint32_t idx = 0;
    XrSwapchainImageReleaseInfo ri{XR_TYPE_SWAPCHAIN_IMAGE_RELEASE_INFO};
    if (NextImage(g_film3d.sc, &idx, "3D film") <= 0) return false;
    ID3D12GraphicsCommandList* l = OpenList();
    if (!l || idx >= g_film3d.img.size()) { xrReleaseSwapchainImage(g_film3d.sc, &ri); return false; }
    D3D12_CPU_DESCRIPTOR_HANDLE rtv = g_rtvHeap->GetCPUDescriptorHandleForHeapStart();
    rtv.ptr += (SIZE_T)(g_film3d.rtv0 + (int)idx) * g_rtvInc;
    video3d::Frame f;
    f.src = bb;
    f.srcState = D3D12_RESOURCE_STATE_PRESENT;
    f.srcViewFormat = view;
    f.srcEncoding = enc;
    f.filmX = film.x; f.filmY = film.y; f.filmW = film.w; f.filmH = film.h;
    f.rtv = rtv.ptr;
    f.rtvFormat = DXGI_FORMAT_R8G8B8A8_UNORM_SRGB;
    f.outW = film.w * 2;
    f.outH = film.h;
    f.strengthPct = g_cfg.video3dPct;
    f.convergence = g_cfg.video3dConv;
    const int r = video3d::Record(l, f);
    SubmitList();   // (an open list is always handed over: the allocator ring counts on it)
    if (r >= 0) video3d::Submitted();
    const bool released = Ok(xrReleaseSwapchainImage(g_film3d.sc, &ri), "xrReleaseSwapchainImage(3D film)");
    if (r < 0 || !released) return false;
    g_film3dFilm = film;
    static int toldDepth = -1;
    if (toldDepth != (r == 1 ? 1 : 0)) {
        toldDepth = r == 1 ? 1 : 0;
        LogF("vrcam: openxr - cinema: the film in 3D on the big screen, %ux%u a side%s ([cinema] video_3d=1, %.1f%%, convergence %.2f)", film.w, film.h,
             r == 1 ? "" : " - flat in both eyes until its depth is ready", g_cfg.video3dPct, g_cfg.video3dConv);
    }
    return true;
}

// -- where a piece hangs (FlatVR's rules) -------------------------------------------
XrVector3f Plus(XrVector3f a, XrVector3f b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
XrVector3f Minus(XrVector3f a, XrVector3f b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
XrVector3f Times(XrVector3f v, float k) { return {v.x * k, v.y * k, v.z * k}; }
float DotV(XrVector3f a, XrVector3f b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
XrVector3f CrossV(XrVector3f a, XrVector3f b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
XrVector3f Unit(XrVector3f v) { const float l = sqrtf(DotV(v, v)); return l > 1e-6f ? Times(v, 1.0f / l) : XrVector3f{0, 0, 1}; }
XrQuaternionf AboutAxis(XrVector3f ax, float deg) { const float h = 0.5f * deg * 0.0174532925f, s2 = sinf(h); return {ax.x * s2, ax.y * s2, ax.z * s2, cosf(h)}; }
// the rotation whose columns are these unit axes
XrQuaternionf FromAxes(XrVector3f x, XrVector3f y, XrVector3f z) {
    const float tr = x.x + y.y + z.z;
    if (tr > 0.0f) { const float k = sqrtf(tr + 1.0f) * 2.0f; return {(y.z - z.y) / k, (z.x - x.z) / k, (x.y - y.x) / k, 0.25f * k}; }
    if (x.x > y.y && x.x > z.z) { const float k = sqrtf(1.0f + x.x - y.y - z.z) * 2.0f; return {0.25f * k, (y.x + x.y) / k, (z.x + x.z) / k, (y.z - z.y) / k}; }
    if (y.y > z.z) { const float k = sqrtf(1.0f + y.y - x.x - z.z) * 2.0f; return {(y.x + x.y) / k, 0.25f * k, (z.y + y.z) / k, (z.x - x.z) / k}; }
    const float k = sqrtf(1.0f + z.z - x.x - y.y) * 2.0f;
    return {(z.x + x.z) / k, (z.y + y.z) / k, 0.25f * k, (x.y - y.x) / k};
}
XrVector3f P3(const float* p) { return {p[0], p[1], p[2]}; }
XrQuaternionf Q4(const float* q) { return {q[0], q[1], q[2], q[3]}; }

// The forearm from a controller: the wrist a little behind the grip, the shoulder from the
// head, the elbow between by a two-bone solve with the elbow down and out; the inside of
// the arm is where the palm faces. An adult's lengths: only the forearm's direction counts.
bool ForearmFromHand(const D2RVR_XrPose& head, const D2RVR_XrPose& aim, int hand, XrVector3f* wrist, XrVector3f* axis, XrVector3f* inside) {
    if (!aim.valid || !head.valid) return false;
    const float side = hand == 1 ? 1.0f : -1.0f;   // right +, left -
    *wrist = Plus(P3(aim.pos), Rot(Q4(aim.rot), {0.0f, -0.02f, 0.09f}));
    const XrVector3f f0 = Rot(Q4(head.rot), {0.0f, 0.0f, -1.0f});
    const XrVector3f fwd = Unit({f0.x, 0.0f, f0.z}), right{-fwd.z, 0.0f, fwd.x}, down{0.0f, -1.0f, 0.0f};
    const XrVector3f shoulder = Plus(P3(head.pos), Plus(Plus(Times(down, 0.23f), Times(right, side * 0.18f)), Times(fwd, -0.05f)));
    constexpr float kUpper = 0.30f, kFore = 0.27f;
    const XrVector3f to = Minus(*wrist, shoulder);
    float d = sqrtf(DotV(to, to));
    if (d < 1e-3f) return false;
    const XrVector3f dir = Times(to, 1.0f / d);
    d = std::min(d, kUpper + kFore - 1e-3f);
    const float a = (kUpper * kUpper - kFore * kFore + d * d) / (2.0f * d), h = sqrtf(std::max(0.0f, kUpper * kUpper - a * a));
    XrVector3f pole = Plus(Plus(down, Times(right, side * 0.5f)), Times(fwd, -0.3f));
    pole = Minus(pole, Times(dir, DotV(pole, dir)));
    if (DotV(pole, pole) < 1e-6f) pole = Minus(down, Times(dir, DotV(down, dir)));
    pole = Unit(pole);
    const XrVector3f elbow = Plus(shoulder, Plus(Times(dir, a), Times(pole, h)));
    *axis = Unit(Minus(*wrist, elbow));
    const XrVector3f palm = Rot(Q4(aim.rot), {hand == 0 ? 1.0f : -1.0f, 0.0f, 0.0f});
    *inside = Minus(palm, Times(*axis, DotV(palm, *axis)));
    if (DotV(*inside, *inside) < 1e-6f) return false;
    *inside = Unit(*inside);
    return true;
}

// Where a piece hangs: on the hero's forearm (the toolbar, from the game's rig), on a hand
// (the forearm from the controller, or the orb in the palm), low in front (3) or at the
// chest (4) turning with the head's yaw only; an orb always faces the eyes.
bool HudPose(const D2RVR_XrInput& in, int anchor, bool map, bool orb, float width, const FlatVRGameHudLook& look,
             const FlatVRGameHudPose* game, XrPosef* out) {
    const D2RVR_XrPose& head = in.head;
    if (!head.valid) return false;
    const XrVector3f hp = P3(head.pos), f0 = Rot(Q4(head.rot), {0.0f, 0.0f, -1.0f});
    const XrQuaternionf yaw = Yaw(atan2f(-f0.x, -f0.z));
    const float back = 0.03f + 0.5f * width + 0.01f * look.bar_along_cm;
    auto along = [&](XrVector3f wrist, XrVector3f axis, XrVector3f inside) {
        out->position = Plus(Minus(wrist, Times(axis, back)), Times(inside, 0.03f));   // back from the wrist, lifted off the inside
        out->orientation = FromAxes(axis, CrossV(inside, axis), inside);
    };
    if (game && game->valid && !orb && (anchor == 1 || anchor == 2) && head.valid == 1) {
        // the hero's own forearm, in the hand frame (from the head, turned by its yaw only)
        const XrVector3f elbow = Plus(hp, Rot(yaw, P3(game->elbow))), wrist = Plus(hp, Rot(yaw, P3(game->wrist)));
        const XrVector3f axis = Unit(Minus(wrist, elbow));
        XrVector3f inside = Rot(yaw, P3(game->across));
        inside = Minus(inside, Times(axis, DotV(inside, axis)));
        if (DotV(inside, inside) > 1e-6f) { along(wrist, axis, Unit(inside)); return true; }
    }
    if (anchor == 1 || anchor == 2) {
        const D2RVR_XrPose& aim = in.hand[anchor - 1].aim;
        if (!aim.valid) return false;
        if (orb) {
            const float palm = anchor == 1 ? 1.0f : -1.0f;
            out->position = Plus(P3(aim.pos), Rot(Q4(aim.rot), {palm * 0.08f, -0.01f, 0.06f}));
        } else {
            XrVector3f wrist, axis, inside;
            if (!ForearmFromHand(head, aim, anchor - 1, &wrist, &axis, &inside)) return false;
            along(wrist, axis, inside);
            return true;
        }
    } else if (anchor == 3 || anchor == 4) {
        const bool chest = anchor == 4;
        const XrVector3f at = chest ? (map ? XrVector3f{0.14f, -0.44f, -0.20f} : XrVector3f{0.0f, -0.46f, -0.20f})
                              : map ? XrVector3f{-0.32f, -0.12f, -0.60f} : XrVector3f{0.0f, -0.32f, -0.55f};
        out->orientation = Mul(yaw, AboutAxis({1, 0, 0}, chest ? -65.0f : map ? -15.0f : -35.0f));
        out->position = Plus(hp, Rot(yaw, at));
        if (!orb) return true;
    } else {
        return false;
    }
    const XrVector3f z = Unit(Minus(hp, out->position)), up = Rot(Q4(head.rot), {0.0f, 1.0f, 0.0f});
    const XrVector3f x = Unit(CrossV(up, z));
    out->orientation = FromAxes(x, CrossV(z, x), z);
    return true;
}

// [hud] map_compass: the compass's image (mapturn::kAtlasW x kAtlasH) - bearstonem/d2r-pcvr's (MIT; steamvr/interaction_ui.cpp compass::Paint,
// their colours and Georgia): a dark strip of two revolutions side by side, a tick every 1/32 turn, N NE E ... every eighth, N gold; under
// it the marker, a small gold wedge pointing down. Premultiplied sRGB, R in the low byte (the stickers); black is see-through.
std::vector<uint32_t> PaintCompass() {
    using namespace mapturn;
    std::vector<uint32_t> out;
    BITMAPINFO bi{};
    bi.bmiHeader = {sizeof(BITMAPINFOHEADER), kAtlasW, -kAtlasH, 1, 32, BI_RGB};
    HDC dc = CreateCompatibleDC(nullptr);
    void* bits = nullptr;
    HBITMAP dib = dc ? CreateDIBSection(dc, &bi, DIB_RGB_COLORS, &bits, nullptr, 0) : nullptr;
    if (!dc || !dib || !bits) { if (dib) DeleteObject(dib); if (dc) DeleteDC(dc); return out; }
    HGDIOBJ old = SelectObject(dc, dib);
    memset(bits, 0, (size_t)kAtlasW * kAtlasH * 4);
    auto fill = [&](RECT r, COLORREF c) { HBRUSH b = CreateSolidBrush(c); FillRect(dc, &r, b); DeleteObject(b); };
    fill({0, 0, kAtlasW, kStripH}, RGB(17, 16, 14));
    for (int y : {1, kStripH - 3}) fill({0, y, kAtlasW, y + 2}, RGB(122, 94, 51));
    fill({0, 4, kAtlasW, 5}, RGB(51, 43, 30));
    // (the points in the player's language - painted once a session, so a language picked later shows at the next start)
    const std::wstring labels[8] = {uitext::TrW("vr.compass.n", "N"),  uitext::TrW("vr.compass.ne", "NE"), uitext::TrW("vr.compass.e", "E"),  uitext::TrW("vr.compass.se", "SE"),
                                    uitext::TrW("vr.compass.s", "S"),  uitext::TrW("vr.compass.sw", "SW"), uitext::TrW("vr.compass.w", "W"),  uitext::TrW("vr.compass.nw", "NW")};
    HFONT major = CreateFontW(34, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY, DEFAULT_PITCH, uitext::Face(L"Georgia"));
    HFONT minor = CreateFontW(25, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY, DEFAULT_PITCH, uitext::Face(L"Georgia"));
    HGDIOBJ oldFont = SelectObject(dc, major);
    SetBkMode(dc, TRANSPARENT);
    for (int x = 0; x <= kAtlasW; x += kPeriod / 32) {
        const int step = StepAt(x);
        const bool cardinal = step % 8 == 0, diagonal = step % 4 == 0;
        fill({x - 1, diagonal ? 63 : 73, x + 1, 85}, cardinal ? RGB(231, 202, 141) : RGB(133, 112, 75));
        if (!diagonal) continue;
        const int index = (step / 4) % 8;
        SelectObject(dc, cardinal ? major : minor);
        SetTextColor(dc, index == 0 ? RGB(240, 209, 139) : cardinal ? RGB(229, 218, 191) : RGB(170, 157, 128));
        RECT r{x - 44, 20, x + 44, 61};
        DrawTextW(dc, labels[index].c_str(), -1, &r, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    }
    for (int y = 0; y < kMarkH; ++y) fill({y, kStripH + y, kMarkW - y, kStripH + y + 1}, RGB(242, 204, 120));
    GdiFlush();
    const uint8_t* b = (const uint8_t*)bits;
    out.resize((size_t)kAtlasW * kAtlasH);
    for (size_t i = 0; i < out.size(); ++i) {
        const uint32_t B = b[4 * i], G = b[4 * i + 1], R = b[4 * i + 2], A = (R | G | B) ? 255u : 0u;
        out[i] = R | G << 8 | B << 16 | A << 24;
    }
    SelectObject(dc, oldFont);
    DeleteObject(major);
    DeleteObject(minor);
    SelectObject(dc, old);
    DeleteObject(dib);
    DeleteDC(dc);
    return out;
}

// [hud] map_compass: the strip's window (the way one looks in its middle) and the marker over it, a gap above the map in the hand -
// `map` its quad (centre, turn, size). Appended to layers[] from nl on, at most max.
uint32_t HangCompass(const XrCompositionLayerBaseHeader** layers, uint32_t nl, uint32_t max, const XrCompositionLayerQuad& map, float bearing, bool orb) {
    using namespace mapturn;
    if (nl + 2 > max || g_compassFailed) return nl;
    if (!g_compass.state) {
        const std::vector<uint32_t> px = PaintCompass();
        if (px.empty()) { g_compassFailed = true; Log("vrcam: openxr - map compass: its picture could not be painted - no compass"); return nl; }
        StickerPut(g_compass, kAtlasW, kAtlasH, px.data(), "map compass");
        if (g_compass.state < 0) { g_compassFailed = true; return nl; }
        Log("vrcam: openxr - map compass: its strip made (painted once; the window moves with the way you look)");
    }
    if (!StickerShown(g_compass)) return nl;   // (not uploaded yet: tried again next frame)
    // as wide as the map (the orb: a little wider than the ball), a gap over its top
    const float ball = map.size.width / kOrbSpan;   // the orb's diameter
    const float w = orb ? 1.2f * ball : map.size.width, h = w * (float)kStripH / (float)kWindow;
    const float top = orb ? 0.5f * ball : 0.5f * map.size.height;
    XrCompositionLayerQuad& q = g_compassLayer[0];
    q = map;   // its space, eyes and flags
    q.subImage.swapchain = g_stickers.sc;
    q.subImage.imageRect = StickerRect(g_compass, Crop(bearing), 0, kWindow, kStripH);
    q.pose.position = Plus(map.pose.position, Rot(map.pose.orientation, {0.0f, top + 0.15f * h + 0.5f * h, 0.0f}));
    q.size = {w, h};
    XrCompositionLayerQuad& m = g_compassLayer[1];
    m = q;
    const float mw = w * (float)kMarkW / (float)kWindow, mh = h * (float)kMarkH / (float)kStripH;
    m.subImage.imageRect = StickerRect(g_compass, 0, kStripH, kMarkW, kMarkH);
    m.pose.position = Plus(q.pose.position, Rot(q.pose.orientation, {0.0f, 0.5f * (h - mh), 0.001f}));   // at the strip's top edge, a mm nearer
    m.size = {mw, mh};
    layers[nl++] = (const XrCompositionLayerBaseHeader*)&q;
    layers[nl++] = (const XrCompositionLayerBaseHeader*)&m;
    return nl;
}

// The pieces out of the picture this frame, drawn and appended to layers[] (from nl on, at most max).
uint32_t HangHud(const XrCompositionLayerBaseHeader** layers, uint32_t nl, uint32_t max) {
    hud::NativePiece piece[hud::kNativePieces];
    FlatVRGameHudLook look{};
    FlatVRGameHudPose barPose{};
    if (!g_actionsOk || !hud::NativeHud(piece, &look, &barPose)) return nl;
    if (!piece[0].visible && !piece[1].visible) return nl;
    if (!MakeHudPipeline()) return nl;
    const float seconds = (float)(GetTickCount64() % 3600000ull) / 1000.0f;   // the orb's mist; wraps hourly
    // [hud] map_top_down / map_rotate / map_compass (vr/map_turn.h): VR F4 only; the way the head looks from vrcam, held while it looks down
    const bool mapF4 = (g_cfg.mapTopDown || g_cfg.mapRotate || g_cfg.mapCompass) && viewgate::F4();
    float gx = 0.0f, gy = 1.0f;
    const bool headingKnown = mapF4 && hud::MapTurnHeading(&gx, &gy);
    const float bearing = mapturn::Bearing(gx, gy);
    const mapturn::Turn turn = mapF4 ? mapturn::For(g_cfg.mapTopDown, g_cfg.mapRotate, headingKnown, bearing) : mapturn::Turn{};
    for (int i = 0; i <= hud::kNativeMap && nl < max; ++i) {   // (a menu's panel: HangPanel)
        const hud::NativePiece& src = piece[i];
        if (!src.visible || !src.w || !src.h) continue;
        const bool map = i == hud::kNativeMap;
        const int anchor = (int)(map ? look.map_anchor : look.bar_anchor);
        if (anchor == 0) continue;
        const bool orb = map && look.map_orb != 0;
        // the map drawn wider than its own shape (F4 in a picture of another shape than the frustum, vr/minimap_box.h Stretch): shown narrowed back
        const float stretch = map ? std::clamp(src.stretch, 0.25f, 4.0f) : 1.0f;
        const float width = std::max(0.03f, orb ? look.orb_size_m * kOrbSpan : map ? look.map_width_m : look.bar_width_m);
        const uint32_t split = !map && look.bar_split <= 2 ? look.bar_split : 0;   // the toolbar in two halves: half as long, twice as wide
        const bool turned = map && turn.Any();   // from above / turned: a round map in a square picture (the orb: on the ball as before)
        const uint32_t turnedPx = std::clamp(std::max(src.w, src.h), 64u, 1024u);
        const uint32_t outW = orb ? kOrbPx : turned ? turnedPx : split ? (src.w + 1) / 2 : src.w, outH = orb ? kOrbPx : turned ? turnedPx : split ? src.h * 2 : src.h;
        HudOut& o = g_hudOut[i];
        XrPosef pose{};
        if (!HudPose(g_inNow, anchor, map, orb, width, look, map ? nullptr : &barPose, &pose) ||
            !EnsureHudOut(o, outW, outH, map ? (orb ? "map orb" : "map") : "toolbar"))
            continue;
        if (!map) {   // turned round the arm, tipped, spun, then lifted off it and moved across, in its own frame
            const XrQuaternionf base = pose.orientation;
            const XrQuaternionf turn = Mul(Mul(AboutAxis({1, 0, 0}, look.bar_roll_deg), AboutAxis({0, 1, 0}, look.bar_tip_deg)), AboutAxis({0, 0, 1}, look.bar_spin_deg));
            pose.orientation = Mul(base, turn);
            pose.position = Plus(pose.position, Rot(base, {0.0f, 0.01f * look.bar_side_cm, 0.01f * look.bar_lift_cm}));
            if (split) {   // the kept half where it lay in the whole strip, the turned one beside it
                const float h = width * (float)src.h / (float)src.w;
                pose.position = Plus(pose.position, Rot(pose.orientation, {0.25f * width, split == 1 ? -0.5f * h : 0.5f * h, 0.0f}));
            }
        }
        const float cb[12] = {look.encoded ? 1.0f : 0.0f, seconds, (float)src.w / ((float)src.h * stretch), (float)outW,
                              std::clamp(look.orb_glow, 0.0f, 1.0f),
                              powf(((look.orb_rgb >> 16) & 0xFF) / 255.0f, 2.2f), powf(((look.orb_rgb >> 8) & 0xFF) / 255.0f, 2.2f),
                              powf((look.orb_rgb & 0xFF) / 255.0f, 2.2f),
                              std::clamp(look.orb_zoom, 0.5f, 4.0f), look.orb_alpha > 0.0f ? std::clamp(look.orb_alpha, 0.0f, 1.0f) : 1.0f,
                              (float)split, 0.0f};
        float turnCb[kHudTurn] = {};
        const float handZoom = map && g_cfg.mapStickZoom && viewgate::F4() ? g_handZoom : 1.0f;   // [hud] map_stick_zoom: magnified about the hero
        if (turned) {
            const mapturn::Map mt = mapturn::MapFor(turn, (float)src.w, (float)src.h, stretch, (orb ? std::clamp(look.orb_zoom, 0.5f, 4.0f) : 1.0f) * handZoom);
            if (mt.ok) {
                const float t[kHudTurn] = {1.0f, mt.hero[0], mt.hero[1], 0.0f, mt.m[0], mt.m[1], mt.m[2], mt.m[3]};
                memcpy(turnCb, t, sizeof turnCb);
            }
        } else if (handZoom > 1.001f) {   // the slanted map, magnified (its own shape; the orb on its ball)
            const float t[kHudTurn] = {2.0f, 0.5f, 0.5f - mapdir::kMarkerUp, 0.0f, 1.0f / handZoom, 0.0f, 0.0f, 0.0f};
            memcpy(turnCb, t, sizeof turnCb);
        }
        if (!DrawHud(o, src.tex, orb, cb, 0, 0, turnCb)) continue;
        XrCompositionLayerQuad& q = o.layer;
        q = {XR_TYPE_COMPOSITION_LAYER_QUAD};
        q.layerFlags = XR_COMPOSITION_LAYER_BLEND_TEXTURE_SOURCE_ALPHA_BIT;   // premultiplied
        q.space = g_roomSpace ? g_roomSpace : g_space;   // where the head and the hands were located
        q.eyeVisibility = XR_EYE_VISIBILITY_BOTH;
        q.subImage.swapchain = o.sc;
        q.subImage.imageRect = {{0, 0}, {(int32_t)outW, (int32_t)outH}};
        q.pose = pose;
        const float quadW = split ? 0.5f * width : width;
        q.size = {quadW, quadW * (float)outH / (float)outW * (orb || turned ? 1.0f : stretch)};
        bool beside = false;
        if (map && anchor == 1 && g_cfg.mapBesideInv && viewgate::F4() && g_invHung.atUs > 0.0 && UsNow() - g_invHung.atUs < 100000.0) {
            // [hud] map_beside_inventory: the inventory's panel on the left hand this frame would cover the map held there - beside its left
            // edge instead, in its plane (g_space, where the panel hangs), the orb's ball (not its quad) a gap from it
            const XrQuaternionf pq = g_invHung.pose.orientation;
            const XrVector3f px = Rot(pq, {1.0f, 0.0f, 0.0f}), py = Rot(pq, {0.0f, 1.0f, 0.0f}), pz = Rot(pq, {0.0f, 0.0f, 1.0f});
            const float vw = orb ? q.size.width / kOrbSpan : q.size.width, vh = orb ? q.size.height / kOrbSpan : q.size.height;
            const maplaser::V3 at = maplaser::BesideLeft({g_invHung.pose.position.x, g_invHung.pose.position.y, g_invHung.pose.position.z}, {px.x, px.y, px.z},
                                                         {py.x, py.y, py.z}, g_invHung.size.width, g_invHung.size.height, vw, vh);
            q.space = g_space;
            q.pose.orientation = pq;
            q.pose.position = Plus({at.x, at.y, at.z}, Times(pz, 0.004f));
            beside = true;
            static uint32_t told = 0;
            if (++told == 1) Log("vrcam: openxr - the map in the hand beside the inventory on the left hand ([hud] map_beside_inventory)");
        }
        layers[nl++] = (const XrCompositionLayerBaseHeader*)&q;
        if (map && allyportraits::UnderMapWanted()) {   // [hud] allies_place=1 / skill_under_map: under this map (the orb: under its ball, not its quad)
            const float vw = orb ? q.size.width / kOrbSpan : q.size.width, vh = orb ? q.size.height / kOrbSpan : q.size.height;
            g_allyAnchor = AllyAnchor{true, false, q, vw, 0.5f * vh};
        }
        if (map && mapF4 && g_cfg.mapCompass && headingKnown) nl = HangCompass(layers, nl, max, q, bearing, orb);
        if (map) g_mapQuadInG = beside;
        if (map) {   // [hud] map_click_big: where the laser finds it next frame (its space: the room's - g_space beside the inventory)
            maplaser::Quad& m = g_mapQuadRoom;
            auto v3 = [](XrVector3f v) { return maplaser::V3{v.x, v.y, v.z}; };
            m.at = v3(q.pose.position);
            m.right = v3(Rot(q.pose.orientation, {1.0f, 0.0f, 0.0f}));
            m.up = v3(Rot(q.pose.orientation, {0.0f, 1.0f, 0.0f}));
            m.front = v3(Rot(q.pose.orientation, {0.0f, 0.0f, 1.0f}));
            m.w = q.size.width; m.h = q.size.height;
            m.round = orb; m.ball = orb ? q.size.width / kOrbSpan : 0.0f;
            m.ok = true;
            g_mapQuadAt = GetTickCount64();
        }
    }
    return nl;
}

// [hud] monster_bar_room (vr/plate_world.h): the game's own health bar and name of the monster you target, cut out of its interface (hud.cpp), hung in
// the room above that monster's head: turned to the head about the vertical (upright), its width by the distance, its foot the player's gap over the head.
// The place comes from vrcam's tick in the head's turn-only frame (metres from the eyes: x right, y up, z back), put in the room the way the belt's balls are.
uint32_t HangPlate(const XrCompositionLayerBaseHeader** layers, uint32_t nl, uint32_t max) {
    if (nl >= max || !g_actionsOk || !g_inNow.head.valid || !plateworld::Active()) return nl;
    hud::NativePiece src;
    bool encoded = true;
    plateworld::Anchor a;
    const float alpha = plateworld::Opacity();   // [hud] monster_alpha: the bar in the room is faded like the plate in the picture
    if (!plateworld::OpacityVisible(alpha)) return nl;
    if (!hud::PlatePiece(&src, &encoded) || !src.visible || !src.w || !src.h || !plateworld::GetAnchor(&a, GetTickCount64())) return nl;
    // ONE swapchain for every bar, made at the first (plateworld::kChainW x kChainH) and kept: the bar is drawn into its corner, the layer's image rect says which
    plateworld::Fit fit;
    if (!plateworld::FitInto(src.w, src.h, &fit)) return nl;
    if (!MakeHudPipeline() || !EnsureHudOut(g_plateOut, plateworld::kChainW, plateworld::kChainH, "monster bar")) return nl;
    const float width = plateworld::WidthM(a.distM, a.sizePct);
    const float height = width * (float)src.h / (float)src.w;
    const XrVector3f hp = P3(g_inNow.head.pos);
    XrVector3f at = Plus(hp, Rot(Yaw(YawOf(Q4(g_inNow.head.rot))), P3(a.head)));
    at.y += a.gapM + 0.5f * height;   // the bar's foot a gap over the head, not its middle
    XrVector3f z = Minus(hp, at);     // turned to the head, but upright
    z.y = 0.0f;
    z = Unit(z);
    const XrVector3f x = Unit(CrossV({0.0f, 1.0f, 0.0f}, z));
    const float seconds = (float)(GetTickCount64() % 3600000ull) / 1000.0f;
    const float cb[12] = {encoded ? 1.0f : 0.0f, seconds, (float)src.w / (float)src.h, (float)fit.w, 0.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0.0f, plateworld::ShaderOpacity(alpha)};
    if (!DrawHud(g_plateOut, src.tex, false, cb, fit.w, fit.h)) return nl;
    XrCompositionLayerQuad& q = g_plateOut.layer;
    q = {XR_TYPE_COMPOSITION_LAYER_QUAD};
    q.layerFlags = XR_COMPOSITION_LAYER_BLEND_TEXTURE_SOURCE_ALPHA_BIT;   // premultiplied, as the toolbar
    q.space = g_roomSpace ? g_roomSpace : g_space;
    q.eyeVisibility = XR_EYE_VISIBILITY_BOTH;
    q.subImage.swapchain = g_plateOut.sc;
    q.subImage.imageRect = {{0, 0}, {(int32_t)fit.w, (int32_t)fit.h}};
    q.pose.orientation = FromAxes(x, {0.0f, 1.0f, 0.0f}, z);
    q.pose.position = at;
    q.size = {width, height};
    layers[nl++] = (const XrCompositionLayerBaseHeader*)&q;
    return nl;
}

// [hud] notice_card (vr/notice_card.h): the game's own quest / level-up notice, cut out of its interface (hud.cpp), on a card in the room - ahead of
// where the head looked when it came up, level, a little under the eyes, leant back to face them - for [hud] notice_card_seconds, then faded. It stays
// where it came up (the room's space), so a turn of the head can leave it. The card's clock runs every frame, drawn or not.
uint32_t HangNotice(const XrCompositionLayerBaseHeader** layers, uint32_t nl, uint32_t max) {
    const uint64_t now = GetTickCount64();
    const noticecard::Frame f = g_noticeCard.Step(now, noticecard::Pokes(), noticecard::PanelOpen(), noticecard::Active(), noticecard::ShowMsNow());
    static uint32_t toldSeq = 0;
    if (nl >= max || !f.show || !g_actionsOk || !g_inNow.head.valid) return nl;
    hud::NativePiece src;
    bool encoded = true;
    if (!hud::NoticePiece(&src, &encoded) || !src.visible || !src.w || !src.h) return nl;
    if (!MakeHudPipeline() || !EnsureHudOut(g_noticeOut, src.w, src.h, "quest / level-up notice")) return nl;
    if (f.place) {
        const XrVector3f hp = P3(g_inNow.head.pos);
        const XrQuaternionf yaw = Yaw(YawOf(Q4(g_inNow.head.rot)));
        g_noticePose.position = Plus(hp, Rot(yaw, {0.0f, -noticecard::kDropM, -noticecard::kDistanceM}));
        g_noticePose.orientation = Mul(yaw, AboutAxis({1.0f, 0.0f, 0.0f}, -noticecard::LeanDeg()));   // its face (+z) turned up to the eyes (as HudPose's bar in front)
    }
    const float seconds = (float)(GetTickCount64() % 3600000ull) / 1000.0f;
    const float cb[12] = {encoded ? 1.0f : 0.0f, seconds, (float)src.w / (float)src.h, (float)src.w, 0.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0.0f,
                          std::clamp(f.alpha, 0.01f, 1.0f)};
    if (!DrawHud(g_noticeOut, src.tex, false, cb)) return nl;
    XrCompositionLayerQuad& q = g_noticeOut.layer;
    q = {XR_TYPE_COMPOSITION_LAYER_QUAD};
    q.layerFlags = XR_COMPOSITION_LAYER_BLEND_TEXTURE_SOURCE_ALPHA_BIT;   // premultiplied, as the toolbar
    q.space = g_roomSpace ? g_roomSpace : g_space;
    q.eyeVisibility = XR_EYE_VISIBILITY_BOTH;
    q.subImage.swapchain = g_noticeOut.sc;
    q.subImage.imageRect = {{0, 0}, {(int32_t)src.w, (int32_t)src.h}};
    q.pose = g_noticePose;
    q.size = {noticecard::kWidthM, noticecard::kWidthM * (float)src.h / (float)src.w};
    layers[nl++] = (const XrCompositionLayerBaseHeader*)&q;
    g_noticeCard.Shown(now);
    if (f.seq != toldSeq) {
        toldSeq = f.seq;
        LogF("vrcam: notice_card - card %u in the room: the game's notice %ux%u, %.0f cm ahead, %.0f cm under the eyes, %.1f s", f.seq, src.w, src.h,
             noticecard::kDistanceM * 100.0f, noticecard::kDropM * 100.0f, (float)noticecard::ShowMsNow() / 1000.0f);
    }
    return nl;
}

// BodyWalk's gesture zones ticked "VR" in its Mapping tab (the belt's potions), handed on
// through Game Link's VrZones: placed by BodyWalk from the head this game gave it, so in
// the space that head was located in (g_roomSpace); none once BodyWalk has sent none for
// half a second.
uint32_t ReadZones(BW_LinkVrZone* out) {
    const uint32_t n = link::VrZones(out, BW_LINK_VRZONES_MAX);
    static bool told = false;
    if (n && !told) { told = true; Log("vrcam: openxr - BodyWalk's gesture zones come (Game Link)"); }
    return n;
}

// The zones as see-through balls, each a quad turned to the head, the nearest kept when
// there are more than the runtime's layers allow, the farthest laid first so a nearer one
// lies over it. Appended to layers[] from nl on, at most max.
uint32_t HangZones(const XrCompositionLayerBaseHeader** layers, uint32_t nl, uint32_t max) {
    BW_LinkVrZone z[BW_LINK_VRZONES_MAX];
    uint32_t n = ReadZones(z);
    // and vrcam's own: a ball on each belt bottle a hand is at (engitem::HoverSpheres, BodyWalk's
    // frame - metres from the head, x right, y up, z back, its turn only), put in the room the
    // way HoldPose puts a held hand back
    float hover[4][8];
    const int nh = g_inNow.head.valid ? D2rvrHoverSpheres(hover, 4) : 0;
    if (nh > 0) {
        const float hy = YawOf(Q4(g_inNow.head.rot));
        for (int i = 0; i < nh && n < BW_LINK_VRZONES_MAX; ++i) {
            const XrVector3f w = Rot(Yaw(hy), {hover[i][0], hover[i][1], hover[i][2]});
            BW_LinkVrZone& b = z[n++];
            b.centre[0] = g_inNow.head.pos[0] + w.x; b.centre[1] = g_inNow.head.pos[1] + w.y; b.centre[2] = g_inNow.head.pos[2] + w.z;
            b.radius = hover[i][3];
            auto byte = [](float v) { return (uint32_t)(std::clamp(v, 0.0f, 1.0f) * 255.0f + 0.5f); };
            b.rgba = byte(hover[i][5]) | byte(hover[i][6]) << 8 | byte(hover[i][7]) << 16 | byte(hover[i][4]) << 24;   // the potion's colour, see-through
            b.glow = 0.5f;
        }
    }
    {   // and the hand poses' zones (vr/pose_zones.h, the skill panel's Gestures tab): round the hand while a pose is taken, at its spots on its review,
        // every live pose's in play with [gestures] show_zones - in the body frame the engine compares in (pelvis from the live head), F4 only
        posezones::Zone pz[posezones::kMaxZones];
        const int np = viewgate::F4() ? skillwheel::PoseZones(pz, posezones::kMaxZones) : 0;
        if (np > 0) {
            posezones::Head hd;
            const XrQuaternionf hq = Q4(g_inNow.head.rot);
            const XrVector3f fw = Rot(hq, {0.0f, 0.0f, -1.0f}), up = Rot(hq, {0.0f, 1.0f, 0.0f});
            for (int k = 0; k < 3; ++k) hd.pos[k] = g_inNow.head.pos[k];
            hd.fwd[0] = fw.x; hd.fwd[1] = fw.y; hd.fwd[2] = fw.z;
            hd.up[0] = up.x; hd.up[1] = up.y; hd.up[2] = up.z;
            hd.ok = g_inNow.head.valid != 0;
            float hands[2][3];
            bool handOk[2];
            for (int h = 0; h < 2; ++h) {
                for (int k = 0; k < 3; ++k) hands[h][k] = g_inNow.hand[h].grip.pos[k];
                handOk[h] = g_inNow.hand[h].grip.valid == 1;
            }
            for (int i = 0; i < np && n < BW_LINK_VRZONES_MAX; ++i) {
                float c[3];
                if (!posezones::CentreOf(pz[i], hd, hands, handOk, c)) continue;
                BW_LinkVrZone& b = z[n++];
                b.centre[0] = c[0]; b.centre[1] = c[1]; b.centre[2] = c[2];
                b.radius = pz[i].radius;
                b.rgba = pz[i].rgba;
                b.glow = 0.6f;
            }
        }
    }
    if (!n || nl >= max || !g_inNow.head.valid || !MakeHudPipeline()) return nl;
    const XrVector3f head = P3(g_inNow.head.pos);
    uint32_t order[BW_LINK_VRZONES_MAX];
    float dist[BW_LINK_VRZONES_MAX];
    uint32_t m = 0;
    for (uint32_t i = 0; i < n; ++i) {
        if (!(z[i].radius > 0.005f && z[i].radius < 1.0f) || !((z[i].rgba >> 24) & 0xFFu)) continue;   // nothing, or not seen
        const XrVector3f d = Minus(P3(z[i].centre), head);
        dist[i] = DotV(d, d);
        if (!(dist[i] < 100.0f)) continue;   // not a number, or off in another room
        order[m++] = i;
    }
    std::sort(order, order + m, [&](uint32_t a, uint32_t b) { return dist[a] < dist[b]; });
    m = std::min({m, kZonesMax, max - nl});
    if (!m) return nl;
    std::reverse(order, order + m);   // the farthest first
    const uint32_t rows = (kZonesMax + kZoneCols - 1) / kZoneCols;
    HudOut& o = g_zoneOut;
    if (!EnsureHudOut(o, kZoneCell * kZoneCols, kZoneCell * rows, "gesture zones")) return nl;
    uint32_t idx = 0;
    XrSwapchainImageReleaseInfo ri{XR_TYPE_SWAPCHAIN_IMAGE_RELEASE_INFO};
    if (NextImage(o.sc, &idx, "gesture zones") <= 0) return nl;
    ID3D12GraphicsCommandList* l = OpenList();
    if (!l || idx >= o.img.size()) { xrReleaseSwapchainImage(o.sc, &ri); return nl; }
    D3D12_CPU_DESCRIPTOR_HANDLE rtv = g_rtvHeap->GetCPUDescriptorHandleForHeapStart();
    rtv.ptr += (SIZE_T)(o.rtv0 + (int)idx) * g_rtvInc;
    l->SetDescriptorHeaps(1, &g_srvHeap);
    l->SetGraphicsRootSignature(g_hudRs);
    l->SetPipelineState(g_hudPso[2]);
    l->SetGraphicsRootDescriptorTable(1, g_srvHeap->GetGPUDescriptorHandleForHeapStart());   // (the ball reads no picture)
    l->OMSetRenderTargets(1, &rtv, FALSE, nullptr);
    l->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    const float seconds = (float)(GetTickCount64() % 3600000ull) / 1000.0f;
    const float cell = (float)kZoneCell;
    for (uint32_t k = 0; k < m; ++k) {
        const BW_LinkVrZone& zone = z[order[k]];
        const float x = (float)(k % kZoneCols) * cell, y = (float)(k / kZoneCols) * cell;
        const D3D12_VIEWPORT vp{x, y, cell, cell, 0.0f, 1.0f};
        const D3D12_RECT sc{(LONG)x, (LONG)y, (LONG)(x + cell), (LONG)(y + cell)};
        l->RSSetViewports(1, &vp);
        l->RSSetScissorRects(1, &sc);
        const float cb[12] = {x, y, cell, seconds,
                              powf((zone.rgba & 0xFF) / 255.0f, 2.2f), powf(((zone.rgba >> 8) & 0xFF) / 255.0f, 2.2f),
                              powf(((zone.rgba >> 16) & 0xFF) / 255.0f, 2.2f), ((zone.rgba >> 24) & 0xFF) / 255.0f,
                              std::clamp(zone.glow, 0.0f, 1.0f), 0.0f, 0.0f, 0.0f};
        l->SetGraphicsRoot32BitConstants(0, 12, cb, 0);
        l->DrawInstanced(3, 1, 0, 0);
        // its quad: kOrbSpan radii each way, turned to the head, kept upright
        const XrVector3f c = P3(zone.centre);
        const XrVector3f zf = Unit(Minus(head, c));
        XrVector3f up{0.0f, 1.0f, 0.0f};
        if (fabsf(DotV(up, zf)) > 0.98f) up = {0.0f, 0.0f, -1.0f};   // straight above or below the head
        const XrVector3f xa = Unit(CrossV(up, zf));
        XrCompositionLayerQuad& q = g_zoneLayer[k];
        q = {XR_TYPE_COMPOSITION_LAYER_QUAD};
        q.layerFlags = XR_COMPOSITION_LAYER_BLEND_TEXTURE_SOURCE_ALPHA_BIT;   // premultiplied
        q.space = g_roomSpace ? g_roomSpace : g_space;
        q.eyeVisibility = XR_EYE_VISIBILITY_BOTH;
        q.subImage.swapchain = o.sc;
        q.subImage.imageRect = {{(int32_t)x, (int32_t)y}, {(int32_t)kZoneCell, (int32_t)kZoneCell}};
        q.pose.orientation = FromAxes(xa, CrossV(zf, xa), zf);
        q.pose.position = c;
        const float side = 2.0f * kOrbSpan * zone.radius;
        q.size = {side, side};
        layers[nl++] = (const XrCompositionLayerBaseHeader*)&q;
    }
    SubmitList();
    if (!Ok(xrReleaseSwapchainImage(o.sc, &ri), "xrReleaseSwapchainImage(zones)")) return nl - m;
    static bool told = false;
    if (!told) { told = true; LogF("vrcam: openxr - BodyWalk's gesture zones in the room: %u ball(s)", m); }
    return nl;
}

// The back buffer (PRESENT) into the chain's next image (RENDER_TARGET, as the D3D12
// binding hands them out and wants them back), on the game's queue.
// -- the laser: a controller pointing at the menus is the mouse ([openxr] laser) -----------
// docs/plan_laser_menus.md, after bearstonem/d2r-pcvr (MIT). Every flat frame, in Publish before
// BodyWalk gets the hands: where the laser hand points on the flat picture as the last frame hung
// it (g_flatShown; with menu_3d a menu's panel in a pair's frame, HangPanel) - the cursor goes there; its trigger is the left button, with its grip held at
// the press the right one; the other hand's trigger is Ctrl, its grip Shift. A press starts only
// on the picture, a drag holds on off it. What the laser has is hidden from BodyWalk (no pad
// button goes with a click), each trigger and grip taken or given back only while it is let go.
// A stick or a face button (BodyWalk's pad navigating the panel) parks the laser until it is
// moved on the picture again. vr/panel_input.cpp keeps the game in its controller layout meanwhile.
struct Laser {
    bool drawn = false;        // this frame: the beam drawn (and the dot, hit)
    bool hit = false;          // it points at the picture
    XrVector3f from{}, dir{}, at{};
    float len = 0.0f;          // to the hit, else the beam's own length
    bool pad = false;          // the pad navigates: the laser waits, the focus is the pad's
    bool anchored = false;     // where the pad last went, it pointed at the picture (padU, padV)
    float padU = 0.0f, padV = 0.0f;
    bool takes[2][2] = {};     // [hand][trigger, grip]: the laser's, hidden from BodyWalk
    bool button[2] = {};       // the left, right mouse button held down by us
    bool key[2] = {};          // Ctrl, Shift held down by us
    bool trigger = false;      // the laser hand's trigger the frame before (a press is its edge)
    bool kb = false;           // [openxr] name_keyboard: it points at the keyboard's board (g_kbShown)
    bool refillTake = false;   // [belt] refill_key: the refill button (B) is ours - hidden from BodyWalk and the game's pad - decided while it is let go
    int said = -1;             // the state last told the log
    uint32_t tellings = 0;
    lasergrip::Tap gripTap[2];   // [openxr] laser_grip_tap: each hand's grip, tapped while the laser had it, given back as the menu's bumper
    uint32_t gripTaps = 0;
    bool btn = false;          // [openxr] hand_inventory: it points at the button beside the inventory (the panel to the front / to the hand)
    int lay = 0;               // [render] ui_band_corner_icons: it points at the square (1) or the 16:9 icon (2) over the menu's panel (bandicons::Icon)
    bool pressIn = false;      // ... the left button went down on the inventory window
    float lastPu = 0.0f, lastPv = 0.0f;   // ... where it last put the cursor, as fractions of the window
    uint32_t drops = 0;
    ULONGLONG closeAt = 0;     // ... the game's own inventory action held since (the drop: the inventory closed with the item on the cursor)
    ULONGLONG checkAt = 0;     // ... when to see whether the game dropped it
};
Laser g_laser;
// The beam and the dot, painted once a session into the stickers.
Sticker g_beamImg, g_dotImg;
Sticker g_btnImg[2];   // [openxr] hand_inventory: the button beside the inventory (ButtonImages)
Sticker g_layImg;      // [render] ui_band_corner_icons: both icons, two rows - the square lit, the 16:9 one lit (BandIconImages)
constexpr float kBeamM = 1.5f, kBeamWidthM = 0.006f, kDotM = 0.022f;

bool SendButton(int b, bool down) {
    INPUT i{};
    i.type = INPUT_MOUSE;
    i.mi.dwFlags = b ? (down ? MOUSEEVENTF_RIGHTDOWN : MOUSEEVENTF_RIGHTUP) : (down ? MOUSEEVENTF_LEFTDOWN : MOUSEEVENTF_LEFTUP);
    return SendInput(1, &i, sizeof i) == 1;
}
bool SendKey(WORD vk, bool down) {
    INPUT i{};
    i.type = INPUT_KEYBOARD;
    i.ki.wScan = (WORD)MapVirtualKeyW(vk, MAPVK_VK_TO_VSC);
    i.ki.dwFlags = KEYEVENTF_SCANCODE | (down ? 0 : KEYEVENTF_KEYUP);
    i.ki.dwExtraInfo = typedkeys::kOwnKeyTag;   // never the player's typing ([openxr] laser_typing)
    return i.ki.wScan && SendInput(1, &i, sizeof i) == 1;
}

// Everything the laser holds let go - the lease kept a moment longer, so the queued release
// still reaches the panel in the pad's layout.
void LaserLetGo() {
    Laser& L = g_laser;
    if (L.button[0] || L.button[1] || L.key[0] || L.key[1]) panelinput::OwnPointer();
    for (int b = 0; b < 2; ++b) if (L.button[b]) { SendButton(b, false); L.button[b] = false; }
    if (L.key[0]) { SendKey(VK_CONTROL, false); L.key[0] = false; }
    if (L.key[1]) { SendKey(VK_SHIFT, false); L.key[1] = false; }
}

void LaserTeardown() {   // under g_lock or before the session exists
    LaserLetGo();
    for (Sticker* i : {&g_beamImg, &g_dotImg, &g_btnImg[0], &g_btnImg[1], &g_layImg}) *i = Sticker{};   // (their picture went with the stickers: StickersTeardown)
    g_laser = Laser{};
    g_flatShown = FlatShown{};
    g_btnShown = BtnShown{};
    g_layShown = LayShown{};
    g_cut.pending = false;   // (a copy of the session gone is not waited for; the buffer is kept)
    directinput::Action(D2RVR_ACT_INVENTORY, false, directinput::kSrcOther6);   // (a drop's inventory action never left held)
}

void LaserTell(int state) {
    Laser& L = g_laser;
    if (state == L.said) return;
    L.said = state;
    if (++L.tellings > 200 && L.tellings % 50 != 0) return;   // a flood (tracking coming and going): every 50th
    static const char* const kWhy[] = {
        "the mouse on the menus: the trigger clicks, with the grip held it right-clicks; the other hand's trigger is Ctrl, its grip Shift",
        "off ([openxr] laser=0)", "no flat picture", "the flat picture is a view (F1, F3), not menus", "the session has no input focus",
        "the game's window is not in front - no clicks", "the laser hand is not tracked (or no controller in it)",
        "the pad navigates the panel - the laser waits until it is moved on the picture",
        "the headset settings panel is open - it has the hands, nothing goes to the game"};
    LogF("vrcam: openxr - laser (%s hand): %s (%u)", g_cfg.laserHand ? "right" : "left", kWhy[state], L.tellings);
}

void LaserStep(D2RVR_XrInput& in, bool focused) {
    Laser& L = g_laser;
    L.drawn = L.hit = false;
    bool holds = L.button[0] || L.button[1] || L.key[0] || L.key[1];
    for (const auto& t : L.takes) holds = holds || t[0] || t[1];
    holds = holds || L.closeAt || L.checkAt;   // ([openxr] hand_inventory: a drop's inventory action is let go, its outcome told)
    if (!g_cfg.laser && !holds) { L.pad = false; L.said = -1; L.refillTake = false; beltrefill::FeedPad(false, false); return; }   // off, and nothing of it left to let go
    const bool onHand = g_handInvUp.load();   // [openxr] hand_inventory (on the hand, or in front by its button): the right hand points, the left stick walks
    const int lh = onHand || g_cfg.laserHand ? 1 : 0, oh = 1 - lh;
    const uint32_t raw[2] = {in.hand[0].buttons, in.hand[1].buttons};   // as pressed, before anything is taken
    int why = 0;
    XrSpaceLocation aim{XR_TYPE_SPACE_LOCATION};
    const XrSpaceLocationFlags need = XR_SPACE_LOCATION_POSITION_VALID_BIT | XR_SPACE_LOCATION_ORIENTATION_VALID_BIT;
    if (!g_cfg.laser) why = 1;
    else if (g_hsOpen.load()) why = 8;   // the settings panel has the hands: no mouse, no keys to the game
    else if ((g_kind != kMono && !(g_kind == kPair && (g_cfg.menu3d || g_campfire.load()))) || !g_flatShown.ok) why = 2;   // (menu_3d: a menu's panel in a pair; [campfire]: its board)
    else if (!g_laserWanted.load()) why = 3;
    else if (!focused) why = 4;
    else if (!g_wnd || GetForegroundWindow() != GetAncestor(g_wnd, GA_ROOT)) why = 5;
    else if (!in.hand[lh].active || !g_aimSpace[lh] || XR_FAILED(xrLocateSpace(g_aimSpace[lh], g_space, g_fs.predictedDisplayTime, &aim)) ||
             (aim.locationFlags & need) != need) why = 6;
    // the ray against the picture: u, v from its top left
    float u = 0.0f, v = 0.0f;
    bool onPlane = false;   // the ray meets the picture's plane (u, v past its edges then: a drag carried off it)
    L.btn = false;
    L.kb = false;
    L.lay = 0;
    if (!why) {
        L.from = aim.pose.position;
        L.dir = Unit(Rot(aim.pose.orientation, {0.0f, 0.0f, -1.0f}));
        auto meet = [&](const XrPosef& s, float* t, XrVector3f* local) {   // the ray against a quad's plane: its distance and the point in the quad's frame
            const XrVector3f n = Rot(s.orientation, {0.0f, 0.0f, 1.0f});   // the front
            const float dn = DotV(L.dir, n);
            *t = dn < -1e-4f ? DotV(Minus(s.position, L.from), n) / dn : -1.0f;
            if (!(*t > 0.0f)) return false;
            const XrQuaternionf back{-s.orientation.x, -s.orientation.y, -s.orientation.z, s.orientation.w};
            *local = Rot(back, Minus(Plus(L.from, Times(L.dir, *t)), s.position));
            return true;
        };
        float t = 0.0f;
        XrVector3f local{};
        if (meet(g_flatShown.pose, &t, &local)) {
            onPlane = true;
            u = local.x / g_flatShown.size.width + 0.5f;
            v = 0.5f - local.y / g_flatShown.size.height;
            L.hit = u >= 0.0f && u < 1.0f && v >= 0.0f && v < 1.0f && !(v >= g_flatShown.hole[0] && v < g_flatShown.hole[1]);
            if (L.hit) { L.at = Plus(L.from, Times(L.dir, t)); L.len = t; }
        }
        float tb = 0.0f;
        XrVector3f lb{};
        if (g_btnShown.ok && g_handInvUp.load() && meet(g_btnShown.pose, &tb, &lb) && fabsf(lb.x) <= 0.5f * g_btnShown.side &&
            fabsf(lb.y) <= 0.5f * g_btnShown.side && (!L.hit || tb < t)) {
            L.btn = true;   // [openxr] hand_inventory: the button beside the inventory
            L.hit = false;
            L.at = Plus(L.from, Times(L.dir, tb));
            L.len = tb;
        }
        float tl = 0.0f;
        XrVector3f ll{};
        if (g_layShown.ok && !L.btn && meet(g_layShown.pose, &tl, &ll) && (!L.hit || tl < t)) {   // [render] ui_band_corner_icons: the square / the 16:9 icon
            L.lay = bandicons::At(ll.x, ll.y, g_layShown.w, g_layShown.h);
            if (L.lay) {   // (above the picture's edge: the game's mouse never goes there - the click is ours alone)
                L.hit = false;
                L.at = Plus(L.from, Times(L.dir, tl));
                L.len = tl;
            }
        }
        float tk = 0.0f;
        XrVector3f lk{};
        g_kbLit = -1;
        if (g_kbShown.ok && !L.btn && !L.lay && meet(g_kbShown.pose, &tk, &lk) && fabsf(lk.x) <= 0.5f * g_kbShown.w && fabsf(lk.y) <= 0.5f * g_kbShown.h &&
            (!L.hit || tk < t)) {   // [openxr] name_keyboard: the keyboard's board, nearer than the picture - the laser is the keyboard's there
            L.kb = true;
            L.hit = false;
            L.at = Plus(L.from, Times(L.dir, tk));
            L.len = tk;
            g_kbLit = framevr::keyboard::KeyAt(lk.x / g_kbShown.w + 0.5f, 0.5f - lk.y / g_kbShown.h);
        }
        if (!L.hit && !L.btn && !L.kb && !L.lay) L.len = g_campfire.load() && !campfire::Frontend() ? std::clamp(campfire::BoardsNow().pointerM, 0.3f, 30.0f) : kBeamM;   // ([campfire]: to where the pick's point lies)
    }
    // the quad's point as the window's: the cut's own place in it ([openxr] hand_inventory), the whole window otherwise
    const float* crop = g_flatShown.crop;
    const float pu = std::clamp(crop[0] + u * (crop[2] - crop[0]), 0.0f, 0.9999f), pv = std::clamp(crop[1] + v * (crop[3] - crop[1]), 0.0f, 0.9999f);
    const bool invUp = g_handInvUp.load();
    auto inInventory = [&](float fu, float fv) {   // a point of the window on the inventory's window (the cut; not known yet: anywhere)
        const handinv::Box& b = g_cut.box;
        return !b.ok() || !g_cut.w || !g_cut.h || b.Has(fu * (float)g_cut.w, fv * (float)g_cut.h);
    };
    // [belt] refill_key (vr/belt_refill.h): with the inventory open and the laser usable, the refill button (B by default) is ours - not BodyWalk's, not the
    // game's pad (its B would close the panel), not the pad's navigation below. Decided while it is let go, as the trigger's and the grip's.
    const beltrefill::Pad refillPad = beltrefill::PadButton();
    const bool refillDown = refillPad.bit && (raw[refillPad.hand] & refillPad.bit) != 0;
    if (!refillDown) L.refillTake = refillPad.bit && beltrefill::PadWanted(!why);
    if (!refillPad.bit) L.refillTake = false;   // (switched off under a press)
    if (L.refillTake) in.hand[refillPad.hand].buttons &= ~refillPad.bit;
    // BodyWalk's pad navigating (a stick off its middle, a face button): the laser waits until the
    // aim moves on the picture again - tracking's tremble does not take the focus back
    bool padNow = false;
    for (int h = 0; h < 2; ++h) {
        const D2RVR_XrHand& o = in.hand[h];
        const bool walks = onHand && h == 0;   // (the left stick walks the hero, it is not the menu's)
        if ((!walks && (fabsf(o.stickX) > 0.35f || fabsf(o.stickY) > 0.35f)) ||
            (o.buttons & (BW_LINK_XRB_PRIMARY | BW_LINK_XRB_SECONDARY | BW_LINK_XRB_STICK | BW_LINK_XRB_MENU))) padNow = true;
    }
    if (g_campfire.load()) padNow = false;   // [campfire]: A is the pick's click and the pad navigates nothing - the laser never waits for it (0.213.6)
    if (why) L.pad = false;
    else if (padNow && !L.button[0] && !L.button[1]) { L.pad = true; L.anchored = L.hit; L.padU = u; L.padV = v; }
    else if (L.pad && !padNow && L.hit && (!L.anchored || hypotf(u - L.padU, v - L.padV) > 0.045f)) L.pad = false;
    const bool acts = !why && !L.pad;   // the laser is the mouse this frame
    L.drawn = acts;
    g_campfireBoardHit.store(g_campfire.load() && acts && L.hit);   // [campfire]: the board has the click, not the hand's pick
    // [belt] refill_key: the button's state while ours, and whether a tap would click where the laser points (the cursor is put there below)
    beltrefill::FeedPad(L.refillTake && refillDown, acts && L.hit && !L.button[0] && !L.button[1]);
    if (why != 1) LaserTell(why ? why : L.pad ? 7 : 0);
    // who has each trigger and grip, decided while it is let go: the laser's while it points at the picture
    const bool claim = acts && (L.hit || L.btn || L.kb || L.lay);
    for (int h = 0; h < 2; ++h) {
        D2RVR_XrHand& o = in.hand[h];
        if (o.trigger < 0.1f && !(raw[h] & BW_LINK_XRB_TRIGGER)) L.takes[h][0] = claim;
        if (o.squeeze < 0.1f && !(raw[h] & BW_LINK_XRB_SQUEEZE)) L.takes[h][1] = claim;
        if (L.takes[h][0]) { o.trigger = 0.0f; o.buttons &= ~(uint32_t)BW_LINK_XRB_TRIGGER; }
        if (L.takes[h][1]) { o.squeeze = 0.0f; o.buttons &= ~(uint32_t)BW_LINK_XRB_SQUEEZE; }
    }
    // [openxr] laser_grip_tap (vr/laser_grip_tap.h, F4): in a menu the grips are the pad's bumpers - the tabbed menu's pages (inventory ... options),
    // the stash's, a trader's. The laser took them above; one tapped with no click (and not the zoom's) is given back now, a short press.
    {
        lasergrip::In gi;
        gi.allowed = g_cfg.laserGripTap && acts && viewgate::F4();
        gi.click = ((raw[0] | raw[1]) & BW_LINK_XRB_TRIGGER) != 0;
        gi.nowMs = GetTickCount64();
        for (int h = 0; h < 2; ++h) {
            gi.claimed = L.takes[h][1];
            gi.grip = (raw[h] & BW_LINK_XRB_SQUEEZE) != 0;
            gi.spent = (h == 1 && g_zoom.state() == menuzoom::Grab::State::Zooming) ||   // [openxr] menu_zoom moved the panel in this hold
                       g_pgrabOut.spent[h];   // ... or [openxr] panel_grab carried it
            const bool was = L.gripTap[h].Step(gi);
            if (!was) continue;
            D2RVR_XrHand& o = in.hand[h];
            o.squeeze = 1.0f;
            o.buttons |= BW_LINK_XRB_SQUEEZE;
            static ULONGLONG toldAt[2] = {};
            if (gi.nowMs - toldAt[h] > 1000 && (++L.gripTaps <= 10 || L.gripTaps % 50 == 0)) {   // once a tap (the pulse spans frames), not a flood
                toldAt[h] = gi.nowMs;
                LogF("vrcam: openxr - laser: the %s grip tapped over the menu - its press given to the game (the menu's %s) ([openxr] laser_grip_tap; %u)",
                     h ? "right" : "left", h ? "RB: the next page" : "LB: the page before", L.gripTaps);
            }
        }
    }
    if (acts) panelinput::OwnPointer();
    else if (L.pad) panelinput::UseController();
    // [openxr] hand_inventory: an item dragged off the inventory - the cursor follows it into the window round the cut, where its release drops it
    const bool dragOff = invUp && acts && onPlane && !L.hit && !L.btn && !L.lay && L.button[0];
    if (acts && (L.hit || dragOff)) {   // the cursor where it points: the picture is the game window's client area
        // (the window's REAL pixels, also with a render size ([render] vr_resolution): the picture is the game's whole output, the
        // window's whole client area is the same picture, and the game's own ScreenToClient maps the one to the other - render_resolution.cpp)
        RECT rc{};
        POINT p{}, now{};
        if (GetClientRect(g_wnd, &rc) && rc.right > 0 && rc.bottom > 0) {
            const laserreach::Pt cp = laserreach::ClientPixel(pu, pv, rc.right, rc.bottom);
            L.lastPu = pu; L.lastPv = pv;
            p = {cp.x, cp.y};
            if (ClientToScreen(g_wnd, &p) && (!GetCursorPos(&now) || now.x != p.x || now.y != p.y)) {
                SetCursorPos(p.x, p.y);
                // Windows keeps the cursor on the desktop, and a click goes to the window on top there: said when the laser's point is not the game's
                // ([openxr] laser_fit_window keeps the window on its monitor - vr/laser_reach.h)
                POINT got{};
                const HWND over = WindowFromPoint(p);
                const bool off = GetCursorPos(&got) && (got.x != p.x || got.y != p.y);
                const bool covered = !off && over && GetAncestor(over, GA_ROOT) != GetAncestor(g_wnd, GA_ROOT);
                static ULONGLONG toldAt = 0;
                static uint32_t told = 0;
                if ((off || covered) && GetTickCount64() - toldAt > 5000 && told < 40) {
                    toldAt = GetTickCount64();
                    ++told;
                    RECT wr{};
                    GetWindowRect(g_wnd, &wr);
                    char cls[64] = "";
                    if (covered) GetClassNameA(GetAncestor(over, GA_ROOT), cls, sizeof cls);
                    LogF("vrcam: openxr - laser: the picture's point %.3f %.3f is the window's pixel %d,%d = screen %ld,%ld - %s%s%s (the game's window %ldx%ld at "
                         "%ld,%ld, client %ldx%ld): out of the laser's reach there (%u)", u, v, cp.x, cp.y, p.x, p.y,
                         off ? "off the desktop, the cursor stopped at " : "another window is over it there: ", off ? "" : cls,
                         off ? (std::to_string(got.x) + "," + std::to_string(got.y)).c_str() : "", wr.right - wr.left, wr.bottom - wr.top,
                         wr.left, wr.top, rc.right, rc.bottom, told);
                }
            }
        }
    }
    const bool trig = (raw[lh] & BW_LINK_XRB_TRIGGER) != 0, grip = (raw[lh] & BW_LINK_XRB_SQUEEZE) != 0;
    for (int b = 0; b < 2; ++b)   // let go with the trigger, or when the laser stops
        if (L.button[b] && (!trig || why)) {
            panelinput::OwnPointer();
            SendButton(b, false);
            L.button[b] = false;
            // [openxr] hand_inventory: pressed on the inventory, let go off it with an item on the game's cursor - the game's own controller drop:
            // its inventory closed with the item held (vr/hand_inventory.h, InventoryItemManager::Update 0x1618A0 drops it the next frame), by the
            // game's own inventory action (the pad's Start, as BodyWalk's 'D2R: Inventory'). Off the panel: off the cut on the hand; in front, off
            // the inventory's window or off the picture.
            const bool hung = HandInventoryHung();
            const bool outside = handinv::ReleasedOff(hung, L.hit, L.btn, inInventory(pu, pv));
            if (b == 0 && invUp && !why && L.pressIn && outside && !L.closeAt) {
                const int held = gamestate::CursorHeld();
                if (held == 1) {
                    directinput::Action(D2RVR_ACT_INVENTORY, true, directinput::kSrcOther6);
                    L.closeAt = GetTickCount64();
                }
                if (++L.drops <= 40)
                    LogF("vrcam: openxr - laser: let go off the inventory (%s) - %s ([openxr] hand_inventory; %u)", hung ? "off the panel on the hand" :
                         L.hit ? "on the picture outside the inventory's window" : "off the picture",
                         held == 1 ? "an item on the game's cursor: the inventory closed by the game's own action - its own drop of the held item" :
                         held == 0 ? "nothing on the game's cursor: nothing done" : "the game's cursor not read: nothing done", L.drops);
            }
        }
    {   // the drop's inventory action: a press of 80 ms (as BodyWalk's), then whether the game dropped the item
        const ULONGLONG now = GetTickCount64();
        if (L.closeAt && now - L.closeAt >= 80) {
            directinput::Action(D2RVR_ACT_INVENTORY, false, directinput::kSrcOther6);
            L.closeAt = 0;
            L.checkAt = now + 700;
        }
        if (L.checkAt && now >= L.checkAt) {
            L.checkAt = 0;
            const int held = gamestate::CursorHeld();
            if (L.drops <= 40)
                LogF("vrcam: openxr - laser: after the inventory closed - %s ([openxr] hand_inventory)",
                     held == 0 ? "the game's cursor is empty: the game dropped the item" : held == 1 ? "the item still on the game's cursor: the game did NOT drop it" :
                     "the game's cursor not read");
        }
    }
    int clicked = -1;   // this frame's press: the button sent (0 left, 1 right), -1 none
    if (acts && L.btn && trig && !L.trigger && L.takes[lh][0]) {   // [openxr] hand_inventory: the button - the panel to the front, or back to the hand
        const bool front = !g_handFront.load();
        g_handFront.store(front);
        FrontSave(front);   // remembered: the next opening (and the next game) the same
        haptics::Play(haptics::Event::MenuClick, lh);
        static uint32_t told = 0;
        if (++told <= 40) LogF("vrcam: openxr - the button beside the inventory: %s ([openxr] hand_inventory; %u)", front ? "in front, full size" : "back on the left hand", told);
    }
    if (acts && L.lay && trig && !L.trigger && L.takes[lh][0]) {   // [render] ui_band_corner_icons: the square - the whole picture; the 16:9 icon - the band
        BandIconClick((bandicons::Icon)L.lay);
        haptics::Play(haptics::Event::MenuClick, lh);
    }
    if (acts && L.kb && trig && !L.trigger && L.takes[lh][0] && g_kbLit >= 0) {   // [openxr] name_keyboard: a pull on a key types it
        const framevr::keyboard::Output typed = g_kbTypist.Press(g_kbLit);
        haptics::Play(haptics::Event::MenuClick, lh);
        if (typed.close) {
            g_kbClosed = true;
            g_kbClosedEpoch = gamestate::KeyboardEpoch();
            Log("vrcam: openxr - the VR keyboard closed until the name box comes up anew");
        } else if (typed.send != framevr::keyboard::Send::None) {
            static bool told = false;
            // (the typing rule's lease from now, not from the key's arrival at the window: the game's own look at the key could come first, and
            // each of the keyboard's keys is a lone press - no second one inside the lease as from a real keyboard)
            panelinput::Typed(framevr::keyboard::KeyboardKeyTag);
            if (!framevr::keyboard::SendKey(typed, g_wnd)) Log("vrcam: openxr - a VR keyboard key could not be sent (not on this keyboard layout, or SendInput refused)");
            else if (!told) { told = true; Log("vrcam: openxr - the VR keyboard typing into the game"); }
        }
    }
    if (acts && L.hit && trig && !L.trigger && L.takes[lh][0] && g_campfire.load() && u > 0.36f && u < 0.64f && gamestate::KeyboardShown())
        g_kbCampfireOpen = true;   // [campfire] the name box on the board pulled on: the keyboard comes up (the heroes stay in reach until then)
    if (acts && L.hit && trig && !L.trigger && L.takes[lh][0]) {   // a fresh press on the picture
        const int b = grip && L.takes[lh][1] ? 1 : 0;
        L.button[b] = SendButton(b, true);
        if (L.button[b]) { clicked = b; haptics::Play(b ? haptics::Event::MenuRightClick : haptics::Event::MenuClick, lh); }   // (lh: 0 left, 1 right, as haptics' hands)
        if (b == 0) L.pressIn = inInventory(pu, pv);
    }
    if (trig && !L.trigger && g_cfg.laser && why != 1) {
        // Every press of the laser hand's trigger, and what it became (a player's video, 0.182: a tab under the laser lit up and did not open -
        // a right click, the grip held, does nothing there): first 40, then every 20th
        static uint32_t presses = 0;
        if (++presses <= 40 || presses % 20 == 0) {
            const char* what = clicked == 0 ? "a LEFT click" : clicked == 1 ? "a RIGHT click (the laser hand's grip was held - a tab or a button does nothing with it)" :
                               why ? "no click - the laser is not the mouse now" : L.pad ? "no click - the laser waits for the pad (a stick or a face button was used): move it on the picture first" :
                               !L.hit ? "no click - it points off the picture" : !L.takes[lh][0] ? "no click - the trigger was already held when the laser came onto the picture: let it go first" :
                               "no click - Windows refused the button";
            LogF("vrcam: openxr - laser: trigger pressed at %.3f %.3f on the picture: %s (%u)", pu, pv, L.btn ? "the button beside the inventory" :
                 L.lay == 1 ? "the square icon over the menu (the whole picture)" : L.lay == 2 ? "the 16:9 icon over the menu (the band)" : what, presses);
        }
    }
    {   // [render] ui_band_16x9 in force over a menu's panel in front (F4): does the laser reach all of the band? A tally told every 60 s and as the
        // band / the panel goes (vr/band_icons.h Reach) - no line a click; it stays in the log (sent only with the player's own "Collect logs")
        static bandicons::Reach reach;
        static ULONGLONG since = 0;
        static uint32_t lines = 0;
        const bool on = viewgate::F4() && g_kind == kPair && g_cfg.menu3d && g_flatShown.ok && vrres::UiBandActive() && !HandInventoryHung() && !g_campfire.load() &&
                        g_panelTexW && g_panelTexH;
        const float share = bandicons::BandShare(g_panelTexW, g_panelTexH);
        if (on && acts) {
            if (L.hit) reach.AddPoint(pu, pv, share);   // (the window's point: the quad shows only the band, its crop)
            if (trig && !L.trigger && !L.btn && !L.lay && !L.kb) reach.AddPress(L.hit, pu, pv, share);
        }
        const ULONGLONG now = GetTickCount64();
        if (on && !since) since = now;
        if ((on ? now - since >= 60000 : since != 0) && reach.Any()) {
            if (++lines <= 200)
                LogF("vrcam: openxr - laser on the 16:9 menu (%s, %.0f s): presses - %u on the band, %u at its very edge, %u below it (outside the band), %u on nothing; "
                     "farthest pointed on the band: left %.0f %%, right %.0f %%, top %.0f %%, bottom %.0f %% (100 %% = the band's far edge; band %ux%u of the picture %ux%u) "
                     "([render] ui_band_16x9; %u)", on ? "the last minute" : "until the panel / the band went", (double)(now - since) / 1000.0,
                     reach.n[bandicons::kOnBand], reach.n[bandicons::kEdge], reach.n[bandicons::kBelow], reach.n[bandicons::kNothing],
                     reach.Pointed() ? 100.0f * (1.0f - reach.left) : 0.0f, reach.Pointed() ? 100.0f * reach.right : 0.0f,
                     reach.Pointed() ? 100.0f * (1.0f - reach.top) : 0.0f, reach.Pointed() ? 100.0f * reach.bottom : 0.0f,
                     g_panelTexW, (uint32_t)(share * (float)g_panelTexH + 0.5f), g_panelTexW, g_panelTexH, lines);
            reach.Clear();
            since = on ? now : 0;
        } else if (!on && since) {
            reach.Clear();
            since = 0;
        } else if (on && now - since >= 60000) {
            since = now;   // (a quiet minute: nothing to tell)
        }
    }
    L.trigger = trig;
    const bool want[2] = {acts && L.takes[oh][0] && (raw[oh] & BW_LINK_XRB_TRIGGER) != 0,
                          acts && L.takes[oh][1] && (raw[oh] & BW_LINK_XRB_SQUEEZE) != 0 && !g_pgrabOut.spent[oh]};   // ([openxr] panel_grab: a grip carrying the panel is no Shift)
    for (int k = 0; k < 2; ++k)
        if (want[k] != L.key[k]) {
            panelinput::OwnPointer();
            if (SendKey(k ? VK_SHIFT : VK_CONTROL, want[k]) || !want[k]) L.key[k] = want[k];
        }
    // the game's own item tooltip and comparison, without their waits ([openxr] laser_tooltips; panel_input.cpp)
    panelinput::ItemHover(lasertip::Hovering(g_cfg.laserTooltips && viewgate::F4(), acts, L.hit, L.button[0] || L.button[1]));   // (F4 only: elsewhere the game's own delay)
    panelinput::CompareHeld(want[0]);   // ([openxr] laser_compare_hold: the comparison while the other hand's trigger - Ctrl - is held)
}

// The beam (soft across, fading to its far end, which is the image's top) and the dot, premultiplied:
// a warm white core in a red glow.
void LaserImages() {
    auto make = [&](Sticker& i, uint32_t w, uint32_t h, const char* what, auto shade) {
        if (i.state != 0) return;
        std::vector<uint32_t> px((size_t)w * h);
        for (uint32_t y = 0; y < h; ++y)
            for (uint32_t x = 0; x < w; ++x) {
                float a = 0.0f, core = 0.0f;
                shade(x, y, &a, &core);
                const float r = 255.0f, g = 70.0f + 170.0f * core, b = 40.0f + 170.0f * core;
                px[(size_t)y * w + x] = (uint32_t)(r * a) | (uint32_t)(g * a) << 8 | (uint32_t)(b * a) << 16 | (uint32_t)(255.0f * a) << 24;
            }
        StickerPut(i, (int)w, (int)h, px.data(), what);
    };
    make(g_beamImg, 16, 128, "laser beam", [](uint32_t x, uint32_t y, float* a, float* core) {
        const float d = fabsf(((float)x + 0.5f) / 8.0f - 1.0f);   // 0 in the middle, 1 at the edges
        const float across = std::max(0.0f, 1.0f - d);
        *a = across * across * (0.35f + 0.65f * (float)y / 127.0f);
        *core = d < 0.3f ? 1.0f - d / 0.3f : 0.0f;
    });
    make(g_dotImg, 32, 32, "laser dot", [](uint32_t x, uint32_t y, float* a, float* core) {
        const float dx = ((float)x + 0.5f) / 16.0f - 1.0f, dy = ((float)y + 0.5f) / 16.0f - 1.0f, r = sqrtf(dx * dx + dy * dy);
        *a = r < 0.6f ? 1.0f : r < 1.0f ? 1.0f - (r - 0.6f) / 0.4f : 0.0f;
        *core = r < 0.35f ? 1.0f : r < 0.55f ? 1.0f - (r - 0.35f) / 0.2f : 0.0f;
    });
}

// What a beam is drawn from: the game's laser (g_laser, over the flat picture) or the settings panel's (xr_headset_settings.h).
struct BeamView {
    bool drawn = false, hit = false;
    XrVector3f from{}, dir{}, at{};
    float len = 0.0f;
    XrQuaternionf surface{0.0f, 0.0f, 0.0f, 1.0f};   // the surface it meets: the dot lies in it
};
// A laser drawn over a surface: the beam from the controller (to where it points, or kBeamM on), turned to the eyes about
// its own line, and the dot a hair in front of the surface.
uint32_t HangBeam(const BeamView& L, const XrCompositionLayerBaseHeader** layers, uint32_t nl, uint32_t max, XrCompositionLayerQuad& beam, XrCompositionLayerQuad& dot) {
    if (!L.drawn) return nl;
    LaserImages();
    if (StickerShown(g_beamImg) && nl < max) {
        const XrVector3f mid = Plus(L.from, Times(L.dir, 0.5f * L.len));
        const XrVector3f eyes = g_viewsOk ? Times(Plus(g_views[0].pose.position, g_views[1].pose.position), 0.5f) : g_cPos;
        XrVector3f z = Minus(eyes, mid);
        z = Minus(z, Times(L.dir, DotV(z, L.dir)));
        if (DotV(z, z) < 1e-8f) z = CrossV(L.dir, fabsf(L.dir.y) < 0.9f ? XrVector3f{0.0f, 1.0f, 0.0f} : XrVector3f{1.0f, 0.0f, 0.0f});
        z = Unit(z);
        beam.space = g_space;
        beam.eyeVisibility = XR_EYE_VISIBILITY_BOTH;
        beam.subImage.swapchain = g_stickers.sc;
        beam.subImage.imageRect = StickerRect(g_beamImg);
        beam.pose.orientation = FromAxes(CrossV(L.dir, z), L.dir, z);   // the quad's height along the ray
        beam.pose.position = mid;
        beam.size = {kBeamWidthM, L.len};
        beam.layerFlags = XR_COMPOSITION_LAYER_BLEND_TEXTURE_SOURCE_ALPHA_BIT;
        layers[nl++] = (const XrCompositionLayerBaseHeader*)&beam;
    }
    if (L.hit && StickerShown(g_dotImg) && nl < max) {
        const XrQuaternionf& q = L.surface;
        dot.space = g_space;
        dot.eyeVisibility = XR_EYE_VISIBILITY_BOTH;
        dot.subImage.swapchain = g_stickers.sc;
        dot.subImage.imageRect = StickerRect(g_dotImg);
        dot.pose.orientation = q;
        dot.pose.position = Plus(L.at, Rot(q, {0.0f, 0.0f, 0.004f}));
        dot.size = {kDotM, kDotM};
        dot.layerFlags = XR_COMPOSITION_LAYER_BLEND_TEXTURE_SOURCE_ALPHA_BIT;
        layers[nl++] = (const XrCompositionLayerBaseHeader*)&dot;
    }
    return nl;
}
// The game's laser over the flat picture.
uint32_t HangLaser(const XrCompositionLayerBaseHeader** layers, uint32_t nl, uint32_t max, XrCompositionLayerQuad& beam, XrCompositionLayerQuad& dot) {
    const Laser& L = g_laser;
    return HangBeam(BeamView{L.drawn, L.hit || L.btn || L.kb || L.lay, L.from, L.dir, L.at, L.len, L.btn ? g_btnShown.pose.orientation : L.kb ? g_kbShown.pose.orientation :
                             L.lay ? g_layShown.pose.orientation : g_flatShown.pose.orientation}, layers, nl, max, beam, dot);
}

// -- [hud] map_click_big: the right laser on the map in the hand, a click makes it big (vr/map_laser.h) ------------------------------
// The big map's Rotate button ([hud] map_rotate; Serg, 2026-12-03: "a small half-transparent one with a rotation icon, up in the corner"): a
// see-through rounded square with a turning arrow, the two states side by side in one static image - left off (a dim grey arrow), right on (a
// warm gold arrow and rim, as the inventory's button beside its panel). No words: nothing to translate.
constexpr int kRotIcon = 64;
std::vector<uint32_t> PaintRotateIcon() {
    constexpr int n = kRotIcon, W = 2 * n;
    std::vector<uint32_t> px((size_t)W * n);
    const float c15 = 0.96592583f, s15 = 0.25881905f;   // the arrow's head at 15 degrees, the ring open from there to 70 (top right)
    const float P[2] = {0.24f * c15, 0.24f * s15}, t[2] = {-s15, c15}, u[2] = {c15, s15};   // its foot on the ring, the way round, outward
    const float tri[3][2] = {{P[0] + 0.15f * t[0], P[1] + 0.15f * t[1]},
                             {P[0] - 0.01f * t[0] + 0.11f * u[0], P[1] - 0.01f * t[1] + 0.11f * u[1]},
                             {P[0] - 0.01f * t[0] - 0.11f * u[0], P[1] - 0.01f * t[1] - 0.11f * u[1]}};
    const float area = (tri[1][0] - tri[0][0]) * (tri[2][1] - tri[0][1]) - (tri[1][1] - tri[0][1]) * (tri[2][0] - tri[0][0]);
    const float turn = area > 0.0f ? 1.0f : -1.0f;
    for (int k = 0; k < 2; ++k) {
        const bool on = k == 1;
        const float cr = on ? 240.0f : 150.0f, cg = on ? 209.0f : 145.0f, cb = on ? 139.0f : 135.0f, ca = on ? 1.0f : 0.8f;
        for (int y = 0; y < n; ++y)
            for (int x = 0; x < n; ++x) {
                const float fx = ((float)x + 0.5f) / n, fy = ((float)y + 0.5f) / n;   // 0..1, y down
                const float ex = fabsf(fx - 0.5f) - 0.40f, ey = fabsf(fy - 0.5f) - 0.40f;   // the rounded square
                const float d = sqrtf(std::max(ex, 0.0f) * std::max(ex, 0.0f) + std::max(ey, 0.0f) * std::max(ey, 0.0f)) + std::min(std::max(ex, ey), 0.0f) - 0.08f;
                const float inSq = std::clamp(0.5f - d * n, 0.0f, 1.0f);
                const float bgA = inSq * 0.45f;   // dark, half see-through: the map shows through
                const float X = fx - 0.5f, Y = 0.5f - fy;   // from the middle, y up
                const float deg = atan2f(Y, X) * 57.2957795f;
                float m = (deg > 15.0f && deg < 70.0f) ? 0.0f : std::clamp(0.5f - (fabsf(sqrtf(X * X + Y * Y) - 0.24f) - 0.035f) * n, 0.0f, 1.0f);
                float inTri = 1e9f;
                for (int e = 0; e < 3; ++e) {
                    const float* a = tri[e];
                    const float* b = tri[(e + 1) % 3];
                    const float ux = b[0] - a[0], uy = b[1] - a[1], len = sqrtf(ux * ux + uy * uy);
                    inTri = std::min(inTri, turn * (ux * (Y - a[1]) - uy * (X - a[0])) / len);
                }
                m = std::max(m, std::clamp(0.5f + inTri * n, 0.0f, 1.0f));
                if (on && d > -0.035f) m = std::max(m, inSq);   // the rim, lit
                const float am = std::min(m * ca, inSq);
                const float A = am + bgA * (1.0f - am);
                const float R = cr * am + 22.0f * bgA * (1.0f - am), G = cg * am + 18.0f * bgA * (1.0f - am), B = cb * am + 14.0f * bgA * (1.0f - am);
                px[(size_t)y * W + (size_t)k * n + x] = (uint32_t)R | (uint32_t)G << 8 | (uint32_t)B << 16 | (uint32_t)(255.0f * A) << 24;
            }
    }
    return px;
}

// [hud] map_rotate flipped by the button: written on a thread of its own (shared/ini_txn), as the menu zoom's distance.
void RotateSaveRun() {
    for (;;) {
        const int v = g_rotateSaveWant.exchange(-1);
        if (v < 0) {
            g_rotateSaving.store(false);
            if (g_rotateSaveWant.load() >= 0 && !g_rotateSaving.exchange(true)) continue;
            return;
        }
        ini::Result r = ini::Result::Failed;
        std::string why;
        for (int attempt = 0; attempt < 2 && r != ini::Result::Saved; ++attempt) {
            const ini::Text now = ini::Read(g_iniPath, L"hud", L"map_rotate");
            const ini::Change c{L"hud", L"map_rotate", L"0", now.present ? now.text : L"0", v ? L"1" : L"0"};
            r = ini::Commit(g_iniPath, {c}, nullptr, &why);
        }
        if (r == ini::Result::Saved) LogF("vrcam: openxr - the big map's button: [hud] map_rotate=%d written", v);
        else LogF("vrcam: openxr - the big map's button: [hud] map_rotate=%d NOT written (%s: %s)", v,
                  r == ini::Result::Conflict ? "changed meanwhile" : "failed", why.c_str());
    }
}

// [hud] map_big_grab: where the big map was let go, written on a thread of its own (shared/ini_txn), three keys in one go.
void PlaceSaveRun() {
    for (;;) {
        if (!g_placeSaveWant.exchange(false)) {
            g_placeSaving.store(false);
            if (g_placeSaveWant.load() && !g_placeSaving.exchange(true)) continue;
            return;
        }
        const float d = g_placeSave[0], side = g_placeSave[1], up = g_placeSave[2];
        wchar_t vd[32], vs[32], vu[32];
        swprintf_s(vd, L"%.2f", d); swprintf_s(vs, L"%.1f", side); swprintf_s(vu, L"%.2f", up);
        ini::Result r = ini::Result::Failed;
        std::string why;
        for (int attempt = 0; attempt < 2 && r != ini::Result::Saved; ++attempt) {
            const ini::Text a = ini::Read(g_iniPath, L"hud", L"map_big_dist_m"), b = ini::Read(g_iniPath, L"hud", L"map_big_side_deg"),
                            c = ini::Read(g_iniPath, L"hud", L"map_big_up_m");
            const std::vector<ini::Change> ch = {
                ini::Change{L"hud", L"map_big_dist_m", L"1.30", a.present ? a.text : L"1.30", vd},
                ini::Change{L"hud", L"map_big_side_deg", L"0", b.present ? b.text : L"0", vs},
                ini::Change{L"hud", L"map_big_up_m", L"-0.10", c.present ? c.text : L"-0.10", vu}};
            r = ini::Commit(g_iniPath, ch, nullptr, &why);
        }
        if (r == ini::Result::Saved) LogF("vrcam: openxr - the big map let go: kept %.2f m out, %.1f deg to the side, %+.2f m from the eyes ([hud] map_big_dist_m / side_deg / up_m)", d, side, up);
        else LogF("vrcam: openxr - the big map let go: its place NOT written (%s: %s)", r == ini::Result::Conflict ? "changed meanwhile" : "failed", why.c_str());
    }
}

// Each frame, after the menus' laser: the right controller's aim against the map in the hand (or, while big, the big map and its button),
// the click's step, the trigger taken out of `in` while it is the laser's. Everything in g_space (the hand map converted from the room's).
void MapLaserStep(D2RVR_XrInput& in, bool focused) {
    MapBeam& B = g_mapBeam;
    B.drawn = B.hit = false;
    const bool full = g_cfg.mapHandFull;   // [hud] map_hand_full: the whole map on the left hand all the time (vr/map_laser.h AutoOpen)
    const bool mercOn = allyportraits::MercClick();   // [hud] allies_merc_click: the merc's tile under the map a button to his inventory
    const bool want = g_cfg.mapClickBig || full || g_mapClick.Big() || mercOn;
    D2RVR_XrHand& r = in.hand[1];
    const bool trig = (r.buttons & BW_LINK_XRB_TRIGGER) != 0;
    if (!want && !trig) { g_mapClick.Step(false, false, false, false, false); allyportraits::SetMercLit(false); return; }
    XrSpaceLocation aim{XR_TYPE_SPACE_LOCATION};
    const XrSpaceLocationFlags need = XR_SPACE_LOCATION_POSITION_VALID_BIT | XR_SPACE_LOCATION_ORIENTATION_VALID_BIT;
    const bool aimOk = r.active && g_aimSpace[1] && XR_SUCCEEDED(xrLocateSpace(g_aimSpace[1], g_space, g_fs.predictedDisplayTime, &aim)) &&
                       (aim.locationFlags & need) == need;
    const ULONGLONG now = GetTickCount64();
    const bool big = g_mapClick.Big();
    const bool keepKey = g_cfg.mapBigKeep || full;
    const bool keep = maplaser::Keeps(keepKey, big);   // [hud] map_big_keep (map_hand_full too): the big map up while the trigger attacks elsewhere
    const bool clickBig = g_cfg.mapClickBig || full;   // (the map itself a button: without it only the merc's tile may be one)
    const bool base = (clickBig || mercOn) && viewgate::F4() && g_kind == kPair && focused && !g_hsOpen.load() && !g_laser.drawn && !g_panelOpen.load();
    const bool handMap = g_mapQuadRoom.ok && g_mapQuadAt && now - g_mapQuadAt < 300;   // the small map is in the hand (HangHud hung it just now)
    const bool allowed = base && (aimOk || !maplaser::NeedsAim(keepKey, big)) && (big || handMap) &&
                         (!big || gamestate::AutoMapOpen());   // the game's map closed while big (its key, the stick's click): the whole big map down with it
    auto v3 = [](XrVector3f v) { return maplaser::V3{v.x, v.y, v.z}; };
    maplaser::Hit onMap, onBig, onButton, onFront;
    const XrVector3f from = aim.pose.position, dir = Unit(Rot(aim.pose.orientation, {0.0f, 0.0f, -1.0f}));
    XrQuaternionf mapTurn{0.0f, 0.0f, 0.0f, 1.0f};
    if (allowed && !big) {   // the hand map's quad from the room's space into g_space
        maplaser::Quad q = g_mapQuadRoom;
        XrPosef room{{0.0f, 0.0f, 0.0f, 1.0f}, {0.0f, 0.0f, 0.0f}};
        XrSpaceLocation rl{XR_TYPE_SPACE_LOCATION};
        if (!g_mapQuadInG && g_roomSpace && XR_SUCCEEDED(xrLocateSpace(g_roomSpace, g_space, g_fs.predictedDisplayTime, &rl)) && (rl.locationFlags & need) == need)
            room = rl.pose;   // (beside the inventory it was hung in g_space already)
        auto P = [&](maplaser::V3 v) { return v3(Plus(Rot(room.orientation, {v.x, v.y, v.z}), room.position)); };
        auto D = [&](maplaser::V3 v) { return v3(Rot(room.orientation, {v.x, v.y, v.z})); };
        q.at = P(q.at); q.right = D(q.right); q.up = D(q.up); q.front = D(q.front);
        if (clickBig) onMap = maplaser::RayQuad(v3(from), v3(dir), q, 2.0f);
        const XrVector3f x{q.right.x, q.right.y, q.right.z}, y{q.up.x, q.up.y, q.up.z}, z{q.front.x, q.front.y, q.front.z};
        mapTurn = FromAxes(x, y, z);
    }
    if (allowed && big && aimOk) {   // (a kept big map with the hand's aim lost a moment: pointing at nothing)
        onButton = maplaser::RayQuad(v3(from), v3(dir), g_bigButton, 4.0f);
        onFront = maplaser::RayQuad(v3(from), v3(dir), g_bigFrontBtn, 4.0f);
        onBig = maplaser::RayQuad(v3(from), v3(dir), g_bigQuad, 4.0f);
    }
    if (!maplaser::FrontButton(g_cfg.mapBigOnHand, g_cfg.mapTwoSizes, full)) onFront = maplaser::Hit{};   // ([hud] map_two_sizes / map_hand_full: no button to the hand counts)
    // [hud] allies_merc_click: the merc's tile in the picture under the map, as HangAllyPortraits hung it the frame before (the room's space for the
    // orb in the hand, g_space under the big map); a hit outside his tile is no hit (the other tiles are only pictures)
    maplaser::Hit onAlly;
    XrQuaternionf allyTurn{0.0f, 0.0f, 0.0f, 1.0f};
    const AllyHung& hung = g_allyHung;
    if (allowed && aimOk && mercOn && hung.quad.ok && hung.merc.ok && hung.at && now - hung.at < 300) {
        maplaser::Quad q = hung.quad;
        if (hung.inRoom) {
            XrSpaceLocation rl{XR_TYPE_SPACE_LOCATION};
            if (g_roomSpace && XR_SUCCEEDED(xrLocateSpace(g_roomSpace, g_space, g_fs.predictedDisplayTime, &rl)) && (rl.locationFlags & need) == need) {
                auto P = [&](maplaser::V3 v) { return v3(Plus(Rot(rl.pose.orientation, {v.x, v.y, v.z}), rl.pose.position)); };
                auto D = [&](maplaser::V3 v) { return v3(Rot(rl.pose.orientation, {v.x, v.y, v.z})); };
                q.at = P(q.at); q.right = D(q.right); q.up = D(q.up); q.front = D(q.front);
            } else {
                q.ok = false;
            }
        }
        const maplaser::Hit a = maplaser::RayQuad(v3(from), v3(dir), q, 4.0f);
        if (a.hit && hung.merc.Has(a.u, a.v)) {
            onAlly = a;
            allyTurn = FromAxes({q.right.x, q.right.y, q.right.z}, {q.up.x, q.up.y, q.up.z}, {q.front.x, q.front.y, q.front.z});
        }
    }
    allyportraits::SetMercLit(onAlly.hit);   // (the next picture draws his tile lit)
    const maplaser::Frame f = g_mapClick.Step(allowed, onMap.hit, onBig.hit, onButton.hit, onFront.hit, trig, keep, full, onAlly.hit);
    if (f.claim) { r.trigger = 0.0f; r.buttons &= ~(uint32_t)BW_LINK_XRB_TRIGGER; }
    {   // [hud] map_big_grab: the right grip on the big map in front takes it; the laser drags it, the stick nearer / farther (as menu_zoom: forward nearer)
        BigGrab& G = g_bigGrab;
        const bool grip = (r.buttons & BW_LINK_XRB_SQUEEZE) != 0;
        const bool can = allowed && big && g_cfg.mapBigGrab && g_bigInFront && g_bigSpot.ok;
        if (!grip) G.claimed = can && onBig.hit;   // whose the grip is: decided while it is let go
        if (G.claimed) { r.squeeze = 0.0f; r.buttons &= ~(uint32_t)BW_LINK_XRB_SQUEEZE; }
        const double us = UsNow();
        const float dt = G.atUs > 0.0 ? (float)std::min(0.1, (us - G.atUs) * 1e-6) : 0.0f;
        G.atUs = us;
        const XrVector3f eyes = g_viewsOk ? Times(Plus(g_views[0].pose.position, g_views[1].pose.position), 0.5f) : from;
        const float headYaw = g_viewsOk ? YawOf(g_views[0].pose.orientation) : 0.0f;
        if (G.claimed && grip && !G.was && can && onBig.hit) {
            G.on = true;
            G.dist = onBig.t;
            G.offset = maplaser::Sub(g_bigSpot.at, onBig.at);
            haptics::Play(haptics::Event::MenuClick, 1);
        }
        if (G.on && (!grip || !can)) {   // let go: kept where it is, relative to the gaze
            G.on = false;
            float d = 0.0f, side = 0.0f, up = 0.0f;
            maplaser::Relative(g_bigSpot, v3(eyes), headYaw, &d, &side, &up);
            g_cfg.bigDistM = std::clamp(d, 0.3f, 4.0f);
            g_cfg.bigSideDeg = std::clamp(side * 57.2957795f, -180.0f, 180.0f);
            g_cfg.bigUpM = std::clamp(up, -1.5f, 1.5f);
            g_placeSave[0] = g_cfg.bigDistM; g_placeSave[1] = g_cfg.bigSideDeg; g_placeSave[2] = g_cfg.bigUpM;
            g_placeSaveWant.store(true);
            if (!g_placeSaving.exchange(true)) std::thread(PlaceSaveRun).detach();
        }
        if (G.on) {
            G.dist = std::clamp(G.dist - r.stickY * 1.5f * dt, 0.4f, 4.0f);   // (the stick's Y is the drag's while it holds: not the game's)
            r.stickY = 0.0f;
            g_bigSpot = maplaser::Drag(v3(from), v3(dir), G.dist, G.offset, v3(eyes));
        }
        G.was = grip;
    }
    {   // [hud] map_stick_zoom: the laser on the map (in the hand, or the big map) + the right stick up / down - in / out; the stick the zoom's
        // from a push begun there to its return to the middle (no turn, no walk / run meanwhile). Not while the grip drags the big map.
        const double us = UsNow();
        const float dt = g_zoomUs > 0.0 ? (float)std::min(0.1, (us - g_zoomUs) * 1e-6) : 0.0f;
        g_zoomUs = us;
        const bool on = g_cfg.mapStickZoom && allowed && !g_bigGrab.on && (big ? onBig.hit : onMap.hit);
        const mapzoom::Frame z = g_zoomStick.Step(on, r.stickX, r.stickY, dt);
        if (z.take) { r.stickX = 0.0f; r.stickY = 0.0f; }
        if (z.factor != 1.0f) {
            if (big) {
                const float drawn = gamestate::BigMapZoomDrawn();
                const float from = g_bigZoomWant > 0.0f ? g_bigZoomWant : drawn > 0.0f ? drawn : mapzoom::kGameOwn;
                g_bigZoomWant = mapzoom::Clamp(from * z.factor, mapzoom::kGameMin, mapzoom::kGameMax);
                gamestate::SetBigMapZoom(g_bigZoomWant);
            } else {
                g_handZoom = mapzoom::Clamp(g_handZoom * z.factor, mapzoom::kHandMin, mapzoom::kHandMax);
            }
            static uint32_t told = 0;
            if (++told == 1 || told % 600 == 0)
                LogF("vrcam: openxr - map zoom by the stick: the %s %.2f ([hud] map_stick_zoom; %u frames of zoom)", big ? "big map at game zoom" : "map in the hand at",
                     big ? g_bigZoomWant : g_handZoom, told);
        }
    }
    const maplaser::Hit& h = onButton.hit ? onButton : onFront.hit ? onFront : onAlly.hit ? onAlly : onBig.hit ? onBig : onMap;
    B.drawn = f.beam || g_bigGrab.on;
    B.hit = h.hit;
    B.from = from; B.dir = dir;
    B.len = h.hit ? h.t : kBeamM;
    B.at = {h.at.x, h.at.y, h.at.z};
    B.surface = &h == &onAlly ? allyTurn : big ? g_bigLayer[0].pose.orientation : mapTurn;   // (the big map's turn as hung: in front or on the hand)
    auto openBig = [&]() {   // the big map up: by a click on the small map, or by itself ([hud] map_hand_full)
        g_bigEyes = g_viewsOk ? Times(Plus(g_views[0].pose.position, g_views[1].pose.position), 0.5f) : from;
        g_bigYaw = g_viewsOk ? YawOf(g_views[0].pose.orientation) : YawOf(aim.pose.orientation);
        g_bigQuad = g_bigButton = g_bigFrontBtn = maplaser::Quad{};   // (hung by HangBigMap once the game draws its big map)
        g_bigFront = false;   // ([hud] map_big_on_hand: on the hand at each opening)
        g_bigSpot = maplaser::Spot{};   // ([hud] map_big_follow / map_big_grab: placed afresh at its first frame in front)
        g_bigGrab = BigGrab{};
        g_bigZoomWant = 0.0f;   // ([hud] map_stick_zoom: the game's own zoom at each opening)
        gamestate::SetBigMapZoom(0.0f);
        hud::SetMapBig(true);
        gamestate::SetMapBig(true);
    };
    switch (f.event) {
        case maplaser::Event::Open: {
            openBig();
            haptics::Play(haptics::Event::MenuClick, 1);
            Log("vrcam: openxr - the map in the hand clicked: the game's big map in front ([hud] map_click_big; a click on it or away puts it back)");
            break;
        }
        case maplaser::Event::Close:
            hud::SetMapBig(false);
            gamestate::SetMapBig(false);
            gamestate::SetBigMapZoom(0.0f);
            if (allowed) haptics::Play(haptics::Event::MenuClick, 1);
            Log(allowed ? "vrcam: openxr - the big map clicked: back in the hand"
                        : !gamestate::AutoMapOpen() ? "vrcam: openxr - the game's map closed: the big map down with it, the interface back in its place"
                                                    : "vrcam: openxr - the big map back in the hand (a menu, another view, or the laser cannot act)");
            break;
        case maplaser::Event::Rotate: {
            g_cfg.mapRotate = !g_cfg.mapRotate;   // live at once; the ini follows
            g_rotateSaveWant.store(g_cfg.mapRotate ? 1 : 0);
            if (!g_rotateSaving.exchange(true)) std::thread(RotateSaveRun).detach();
            haptics::Play(haptics::Event::MenuClick, 1);
            LogF("vrcam: openxr - the big map's button: the map in the hand %s ([hud] map_rotate=%d)",
                 g_cfg.mapRotate ? "turns so the way you look is up" : "keeps the map's up up", (int)g_cfg.mapRotate);
            break;
        }
        case maplaser::Event::Ally: {   // [hud] allies_merc_click: the game's own Mercenary key (O, command 0x36): it opens his inventory panel
            gamecmd::Tap(0x36);
            haptics::Play(haptics::Event::MenuClick, 1);
            static uint32_t told = 0;
            if (++told <= 5 || told % 50 == 0)
                LogF("vrcam: openxr - the mercenary's tile under the %s clicked: the game's Mercenary key pressed - his inventory ([hud] allies_merc_click; %u times)",
                     big ? "big map" : "map in the hand", told);
            break;
        }
        case maplaser::Event::Front:
            g_bigFront = !g_bigFront;
            g_bigSpot = maplaser::Spot{};   // (in front again: placed afresh, from the gaze now)
            g_bigEyes = g_viewsOk ? Times(Plus(g_views[0].pose.position, g_views[1].pose.position), 0.5f) : g_bigEyes;
            g_bigYaw = g_viewsOk ? YawOf(g_views[0].pose.orientation) : g_bigYaw;
            haptics::Play(haptics::Event::MenuClick, 1);
            LogF("vrcam: openxr - the big map's button: %s ([hud] map_big_on_hand)", g_bigFront ? "in front, big" : "back on the left hand");
            break;
        default:
            break;
    }
    // [hud] map_hand_full: the whole map back on the left hand by itself once the small map has been in the hand half a second (a menu, the settings
    // panel, another view took it down) - not while the game's own map is closed (its key: the player's choice)
    const bool canOpen = base && handMap;
    if (!canOpen || g_mapClick.Big()) g_fullWaitFrom = now;
    if (maplaser::AutoOpen(full, g_mapClick.Big(), canOpen, gamestate::AutoMapOpen(), (double)(now - g_fullWaitFrom)) && g_mapClick.Open()) {
        openBig();
        static uint32_t told = 0;
        if (++told <= 3 || told % 100 == 0)
            LogF("vrcam: openxr - the whole map on the left hand: up by itself ([hud] map_hand_full; %u times)", told);
    }
}

// While big: the game's whole-screen map (the interface hud.cpp took out, kNativePanel) hung in front where the head looked at the click,
// its button under it; where they hang kept for the next frame's laser. Appended to layers[] from nl on, at most max.
uint32_t HangHandButton(const XrCompositionLayerBaseHeader** layers, uint32_t nl, uint32_t max, const XrCompositionLayerQuad& panel, bool onHand);   // below
uint32_t HangBigMap(const XrCompositionLayerBaseHeader** layers, uint32_t nl, uint32_t max) {
    if (!g_mapClick.Big() || nl >= max || !g_actionsOk) return nl;
    hud::NativePiece piece[hud::kNativePieces];
    FlatVRGameHudLook look{};
    FlatVRGameHudPose barPose{};
    if (!hud::NativeHud(piece, &look, &barPose)) return nl;
    const hud::NativePiece& src = piece[hud::kNativePanel];
    if (!src.visible || !src.w || !src.h || !MakeHudPipeline()) return nl;
    const uint32_t rows = src.mapRows ? src.mapRows : src.h;   // the whole-screen map above the toolbar's strip (hud.cpp): the toolbar is not on it
    // [hud] map_rotate / map_top_down (the big map's Rotate button flips the first): turned as the map in the hand is - from above, about the
    // hero (the canvas's middle: the whole-screen map is centred on him), round in a square of its own; else the game's map as it draws it
    float gx = 0.0f, gy = 1.0f;
    const bool headingKnown = hud::MapTurnHeading(&gx, &gy);
    const float bearing = mapturn::Bearing(gx, gy);
    const mapturn::Turn turn = mapturn::For(g_cfg.mapTopDown, g_cfg.mapRotate, headingKnown, bearing);
    const float hu = std::clamp(src.heroU, 0.0f, 1.0f), hv = std::clamp(src.heroV, 0.0f, 1.0f);
    const float halfW = std::min(hu, 1.0f - hu) * (float)src.w, halfH = std::min(hv * (float)src.h, (float)rows - hv * (float)src.h);
    // [hud] map_stick_zoom: the zoom wanted past what the game drew (its whole 1/8 steps; all of it while its zoom is not steered) magnified
    const float bigDrawn = gamestate::BigMapZoomDrawn();
    const float bigRest = g_cfg.mapStickZoom && g_bigZoomWant > 0.0f ? mapzoom::Remainder(g_bigZoomWant, bigDrawn > 0.0f ? bigDrawn : mapzoom::kGameOwn) : 1.0f;
    const mapturn::Map mt = turn.Any() ? mapturn::MapAround(turn, (float)src.w, (float)src.h, src.stretch, hu, hv, halfW, halfH, bigRest) : mapturn::Map{};
    const bool turned = mt.ok;
    const uint32_t side = std::clamp(std::min(src.w, rows), 256u, 2048u);
    HudOut& o = turned ? g_bigTurnOut : g_hudOut[hud::kNativePanel];   // (a menu's panel's chain: never both at once - a menu puts the map back)
    if (!EnsureHudOut(o, turned ? side : src.w, turned ? side : src.h, turned ? "big map, turned" : "big map")) return nl;
    const float cb[12] = {look.encoded ? 1.0f : 0.0f, 0.0f, (float)src.w / (float)src.h, turned ? (float)side : (float)src.w, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 1.0f, 0.0f, 0.0f};
    float turnCb[kHudTurn] = {};
    if (turned) {
        const float t[kHudTurn] = {1.0f, mt.hero[0], mt.hero[1], (float)rows / (float)src.h, mt.m[0], mt.m[1], mt.m[2], mt.m[3]};
        memcpy(turnCb, t, sizeof turnCb);
    } else if (bigRest > 1.001f) {
        const float t[kHudTurn] = {2.0f, hu, hv, (float)rows / (float)src.h, 1.0f / bigRest, 0.0f, 0.0f, 0.0f};
        memcpy(turnCb, t, sizeof turnCb);
    }
    if (!DrawHud(o, src.tex, false, cb, 0, 0, turnCb)) return nl;
    const float aspect = turned ? 1.0f : (float)src.w / (float)rows;   // (turned: a round map in a square)
    // in front: its spot in the room (vr/map_laser.h) - the standard place, or the one kept ([hud] map_big_grab) when it is in view; then
    // left where it is ([hud] map_big_follow: it comes round after the gaze lazily), or dragged by the laser and the grip
    {
        const double us = UsNow();
        const float dt = g_bigSpotUs > 0.0 ? (float)((us - g_bigSpotUs) * 1e-6) : 0.0f;
        g_bigSpotUs = us;
        const maplaser::V3 eyesAt{g_bigEyes.x, g_bigEyes.y, g_bigEyes.z};
        if (!g_bigSpot.ok) {
            float d = maplaser::kDistM, side = maplaser::kSideRad, up = maplaser::kUpM;
            if (g_cfg.mapBigGrab) {
                const float ks = g_cfg.bigSideDeg * 0.0174532925f;
                if (maplaser::InView(g_cfg.bigDistM, ks, g_cfg.bigUpM)) { d = g_cfg.bigDistM; side = ks; up = g_cfg.bigUpM; }
                else LogF("vrcam: openxr - the big map's kept place (%.2f m, %.0f deg, %+.2f m) is out of view: in front instead", g_cfg.bigDistM, g_cfg.bigSideDeg, g_cfg.bigUpM);
            }
            g_bigSpot = maplaser::SpotFor(eyesAt, g_bigYaw, d, side, up);
        } else if (g_cfg.mapBigFollow && !g_bigGrab.on && g_viewsOk) {
            const XrVector3f e = Times(Plus(g_views[0].pose.position, g_views[1].pose.position), 0.5f);
            g_bigSpot = maplaser::Follow(g_bigSpot, {e.x, e.y, e.z}, YawOf(g_views[0].pose.orientation), dt);
        }
    }
    maplaser::Place pl = maplaser::PlaceAt(g_bigSpot, aspect);
    XrQuaternionf q = Yaw(g_bigSpot.yaw);
    bool onHand = false;
    if (maplaser::BigOnHand(g_cfg.mapBigOnHand, g_cfg.mapTwoSizes, g_bigFront, g_cfg.mapHandFull) && g_viewsOk) {
        // [hud] map_big_on_hand: held over the left controller like the inventory ([openxr] hand_inventory's place, hand_inventory_width_m wide),
        // turned to the eyes; the Rotate icon in its top left corner. The controller not located: in front this frame. [hud] map_two_sizes: never.
        XrSpaceLocation grip{XR_TYPE_SPACE_LOCATION};
        const XrSpaceLocationFlags need = XR_SPACE_LOCATION_POSITION_VALID_BIT | XR_SPACE_LOCATION_ORIENTATION_VALID_BIT;
        if (g_gripSpace[0] && XR_SUCCEEDED(xrLocateSpace(g_gripSpace[0], g_space, g_fs.predictedDisplayTime, &grip)) && (grip.locationFlags & need) == need) {
            const XrVector3f& a = g_views[0].pose.position, &b = g_views[1].pose.position;
            const XrVector3f& hp = grip.pose.position;
            const handinv::Place hand = handinv::OnHand({hp.x, hp.y, hp.z}, {0.5f * (a.x + b.x), 0.5f * (a.y + b.y), 0.5f * (a.z + b.z)}, g_cfg.handInvWidthM,
                                                        1.0f / aspect);
            if (hand.ok) {
                float hq[4];
                handinv::Orientation(hand, hq);
                q = {hq[0], hq[1], hq[2], hq[3]};
                pl.at = {hand.center.x, hand.center.y, hand.center.z};
                pl.w = hand.w; pl.h = hand.h;
                onHand = true;
            }
        }
    }
    auto quad = [&](XrCompositionLayerQuad& l, XrSwapchain sc, XrRect2Di rect, maplaser::V3 at, float w, float h) {
        l = {XR_TYPE_COMPOSITION_LAYER_QUAD};
        l.layerFlags = XR_COMPOSITION_LAYER_BLEND_TEXTURE_SOURCE_ALPHA_BIT;   // premultiplied: the world through what the map leaves
        l.space = g_space;
        l.eyeVisibility = XR_EYE_VISIBILITY_BOTH;
        l.subImage.swapchain = sc;
        l.subImage.imageRect = rect;
        l.pose.orientation = q;
        l.pose.position = {at.x, at.y, at.z};
        l.size = {w, h};
    };
    auto keep = [&](maplaser::Quad& m, maplaser::V3 at, float w, float h) {
        const XrVector3f x = Rot(q, {1.0f, 0.0f, 0.0f}), y = Rot(q, {0.0f, 1.0f, 0.0f}), z = Rot(q, {0.0f, 0.0f, 1.0f});
        m.at = at; m.right = {x.x, x.y, x.z}; m.up = {y.x, y.y, y.z}; m.front = {z.x, z.y, z.z};
        m.w = w; m.h = h; m.round = false; m.ok = true;
    };
    g_bigInFront = !onHand;   // ([hud] map_big_grab: the grip takes it only in front)
    quad(g_bigLayer[0], o.sc, turned ? XrRect2Di{{0, 0}, {(int32_t)side, (int32_t)side}} : XrRect2Di{{0, 0}, {(int32_t)src.w, (int32_t)rows}}, pl.at, pl.w, pl.h);
    layers[nl++] = (const XrCompositionLayerBaseHeader*)&g_bigLayer[0];
    keep(g_bigQuad, pl.at, pl.w, pl.h);
    if (allyportraits::UnderMapWanted())   // [hud] allies_place=1 / skill_under_map: under the big map, from its bottom edge (in front and on the hand)
        g_allyAnchor = AllyAnchor{true, true, g_bigLayer[0], pl.w, 0.5f * pl.h};
    if (g_cfg.mapCompass && headingKnown) {   // [hud] map_compass over the big map too, at most half a metre wide
        XrCompositionLayerQuad cq = g_bigLayer[0];
        cq.size.width = std::min(pl.w, 0.5f);
        nl = HangCompass(layers, nl, max, cq, bearing, false);
    }
    if (!g_rotIcon.state && !g_rotIconFailed) {
        const std::vector<uint32_t> px = PaintRotateIcon();
        StickerPut(g_rotIcon, 2 * kRotIcon, kRotIcon, px.data(), "the big map's Rotate icon");
        if (g_rotIcon.state < 0) { g_rotIconFailed = true; Log("vrcam: openxr - the big map's Rotate icon: no room for its image - no icon this session"); }
    }
    if (StickerShown(g_rotIcon) && nl < max) {   // the Rotate button: a small icon in the top left corner (maplaser::IconCorner), 2 mm nearer
        const XrVector3f rx = Rot(q, {1.0f, 0.0f, 0.0f}), ry = Rot(q, {0.0f, 1.0f, 0.0f}), rz = Rot(q, {0.0f, 0.0f, 1.0f});
        const float side = maplaser::IconSide(pl.w);
        const maplaser::V3 at = maplaser::Add(maplaser::IconCorner(pl.at, {rx.x, rx.y, rx.z}, {ry.x, ry.y, ry.z}, pl.w, pl.h, side),
                                              maplaser::Mul({rz.x, rz.y, rz.z}, 0.002f));
        quad(g_bigLayer[1], g_stickers.sc, StickerRect(g_rotIcon, g_cfg.mapRotate ? kRotIcon : 0, 0, kRotIcon, kRotIcon), at, side, side);
        layers[nl++] = (const XrCompositionLayerBaseHeader*)&g_bigLayer[1];
        keep(g_bigButton, at, side, side);
    }
    g_bigFrontBtn = maplaser::Quad{};
    if (maplaser::FrontButton(g_cfg.mapBigOnHand, g_cfg.mapTwoSizes, g_cfg.mapHandFull) && nl < max) {   // the inventory's own button beside its top right corner: to the front, or back on the hand
        nl = HangHandButton(layers, nl, max, g_bigLayer[0], onHand);
        if (g_btnShown.ok) {
            keep(g_bigFrontBtn, {g_btnShown.pose.position.x, g_btnShown.pose.position.y, g_btnShown.pose.position.z}, g_btnShown.side, g_btnShown.side);
            g_btnShown.ok = false;   // (the inventory's laser does not take it: the inventory is not up)
        }
    }
    static int told = -1;
    if (told != ((int)onHand | (int)turned << 1)) {
        told = (int)onHand | (int)turned << 1;
        LogF("vrcam: openxr - the big map %s: the game's whole-screen map, %ux%u of the interface's %ux%u (above the toolbar's strip), %.2f m wide, %s, its "
             "Rotate icon in its top left corner", onHand ? "on the left hand" : "in front", src.w, rows, src.w, src.h, pl.w,
             turned ? "from above about the hero (canvas middle)" : "as the game draws it");
    }
    return nl;
}

// The beam and dot over the map in the hand / the big map (MapLaserStep's), in g_space as the menus' laser.
uint32_t HangMapLaser(const XrCompositionLayerBaseHeader** layers, uint32_t nl, uint32_t max) {
    const MapBeam& B = g_mapBeam;
    return HangBeam(BeamView{B.drawn, B.hit, B.from, B.dir, B.at, B.len, B.surface}, layers, nl, max, g_mapBeamLayer[0], g_mapBeamLayer[1]);
}

#include "xr_headset_settings.h"   // the settings panel in the headset ([openxr] headset_settings): uses what is above
#include "xr_skill_wheel.h"         // the skill wheel in the headset ([openxr] skill_wheel): uses what is above
#include "xr_runes.h"               // BodyWalk's gesture runes in the headset ([openxr] runes_draw): uses what is above
#include "xr_hand_vitals.h"        // the hand vitals panel ([hud] hand_vitals): uses what is above
#include "xr_thrust_debug.h"       // the thrust debug's readout ([debug] thrust_debug): uses what is above
#include "xr_swing_timer.h"        // the swing timer before the eyes ([hud] swing_timer): uses what is above
#include "xr_wrist_status.h"       // the wrist status panels ([hud] wrist_status): uses what is above
#include "xr_ally_portraits.h"     // the allies' portraits under the map ([hud] ally_portraits): uses what is above
#include "xr_banner.h"              // the banner before the face (vr/banner.h, the capture key's message): uses what is above

// [headset_shot] grid (vr/headset_grid.h): over an eye's picture of a pair through the head's camera, on the list that copied it, before the
// image is released. g_gridTan: the tangents of that image's edges (CopyEye: the box's with runtime_fov's crop, else the fov it was drawn with).
eyefov::Tan g_gridTan[2] = {};
void GridOnEye(const Chain& c, ID3D12Resource* dst, ID3D12GraphicsCommandList* list) {
    const int eye = &c == &g_eyeChain[0] ? 0 : &c == &g_eyeChain[1] ? 1 : -1;
    if (eye < 0 || !headgrid::On() || g_kind != kPair || g_pairMode != kViewsHead) return;
    const eyefov::Tan& t = g_gridTan[eye];
    headgrid::Draw(list, dst, (DXGI_FORMAT)c.fmt, c.w, c.h, t.l, t.r, t.u, t.d, eye);
}

bool CopyInto(Chain& c, ID3D12Resource* bb) {
    if (!MakeCopyList()) return false;
    uint32_t idx = 0;
    if (NextImage(c.sc, &idx, "picture") <= 0) return false;
    ID3D12Resource* dst = c.img[idx].texture;
    if (!OpenList()) {   // (the image acquired is given back, or the chain runs out of images)
        XrSwapchainImageReleaseInfo none{XR_TYPE_SWAPCHAIN_IMAGE_RELEASE_INFO};
        xrReleaseSwapchainImage(c.sc, &none);
        return false;
    }
    D3D12_RESOURCE_BARRIER b[2] = {Tr(bb, D3D12_RESOURCE_STATE_PRESENT, D3D12_RESOURCE_STATE_COPY_SOURCE),
                                   Tr(dst, D3D12_RESOURCE_STATE_RENDER_TARGET, D3D12_RESOURCE_STATE_COPY_DEST)};
    const int span = gpuspans::Begin(g_list, "a picture into its swapchain");
    g_list->ResourceBarrier(2, b);
    D3D12_TEXTURE_COPY_LOCATION to{}, from{};
    to.pResource = dst; to.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX; to.SubresourceIndex = 0;
    from.pResource = bb; from.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX; from.SubresourceIndex = 0;
    D3D12_BOX box{c.sx, c.sy, 0, c.sx + c.w, c.sy + c.h, 1};   // (the whole picture, or runtime_fov's box of it)
    g_list->CopyTextureRegion(&to, 0, 0, 0, &from, &box);
    gpuspans::End(g_list, span);
    D3D12_RESOURCE_BARRIER e[2] = {Tr(bb, D3D12_RESOURCE_STATE_COPY_SOURCE, D3D12_RESOURCE_STATE_PRESENT),
                                   Tr(dst, D3D12_RESOURCE_STATE_COPY_DEST, D3D12_RESOURCE_STATE_RENDER_TARGET)};
    g_list->ResourceBarrier(2, e);
    GridOnEye(c, dst, g_list);   // [headset_shot] grid
    SubmitList();
    XrSwapchainImageReleaseInfo ri{XR_TYPE_SWAPCHAIN_IMAGE_RELEASE_INFO};
    return Ok(xrReleaseSwapchainImage(c.sc, &ri), "xrReleaseSwapchainImage");
}

void EndSessionNow(const char* why, bool callEnd = true);

// The runtime failed (xr_failure.h; 2026-10-17: Virtual Desktop's xrBeginFrame answered XR_ERROR_RUNTIME_FAILURE for as long as the game lived): the session is
// given up - nothing more is submitted, the game goes on flat (FlatVR started again where it was ours to stop), and with the device alive a new session is made after
// 5 s (FollowLink: while FlatVR does not run), at most three times in ten minutes. A lost device is not a runtime to ask again: nothing of D3D12 or the runtime
// is touched after it. Under g_lock, with no frame open.
void GiveUp(const char* what, XrResult r) {
    const bool lost = gpufault::Check(g_dev, what);   // was it the device? (the report is written if so)
    LogF("vrcam: openxr - %s failed with %s: the runtime cannot go on - the session is given up and nothing more is submitted%s", what, Res(r),
         lost ? "; the D3D12 device is gone with it" : "");
    for (xrfail::Streak& s : g_failStreak) s.Reset();
    if (lost) {
        g_running.store(false);
        g_state.store(kFailed);
        g_retryAt.store(0);
        return;
    }
    EndSessionNow("the runtime failed");
    Teardown();
    g_state.store(kFailed);
    if (g_flatVrStopped) { link::RequestFlatVR(true); g_flatVrStopped = false; Log("vrcam: openxr - FlatVR started again"); }
    if (g_restarts.Allow(GetTickCount64())) {
        g_retryAt.store(GetTickCount64() + 5000);
        Log("vrcam: openxr - the game is flat until a new session is made in 5 s (not over a running FlatVR)");
    } else {
        g_retryAt.store(0);
        Log("vrcam: openxr - the runtime has failed three times in ten minutes: no new session this run, the game stays flat (switching [openxr] on off and on again tries once more)");
    }
}

// callEnd false: a live end of ours (Stop(false)) - xrEndSession comes after the exit was asked for and the session is STOPPING, on the end's own thread
// (Teardown, GoneThread); called on a running session it only failed with XR_ERROR_SESSION_NOT_STOPPING (2026-10-31).
void EndSessionNow(const char* why, bool callEnd) {
    directinput::SessionEnd();   // what the session held in the game is let go
    g_pairYawAt.store(0);
    const bool wasRunning = g_running.exchange(false);
    if (wasRunning) IdleDrain(400);   // [openxr] asleep_free: the empty frame out with the runtime done before the session ends
    if (wasRunning && g_session && callEnd) {
        if ((g_waitRunner && g_waitRunner->Running()) || (g_beginRunner && g_beginRunner->Running()) || (g_idleRunner && g_idleRunner->Running()))
            Log("vrcam: openxr - xrEndSession left out: a runtime call of ours has not returned");
        else
            Ok(xrEndSession(g_session), "xrEndSession");
    }
    LogF("vrcam: openxr - session ended (%s)", why);
}

// xrBeginSession when the runtime says ready. [openxr] busy_guard (on): on a thread of its own, waited for g_cfg.waitFrameMs; if the runtime does not answer, the draw thread
// goes on (flat) and the answer is taken at a later Poll. Off: the call is made here, as before.
void BeginSession() {
    XrSessionBeginInfo bi{XR_TYPE_SESSION_BEGIN_INFO};
    bi.primaryViewConfigurationType = XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO;
    XrResult r;
    if (g_cfg.busyGuard) {
        if (!g_beginRunner) g_beginRunner = new bounded::Runner<XrResult>();
        if (!g_beginPending) Log("vrcam: openxr - xrBeginSession (on a thread of its own: the game does not wait for it for good)");
        const XrSession s = g_session;
        const double t0 = UsNow();
        if (g_beginRunner->Run([s, bi]() mutable { return xrBeginSession(s, &bi); }, g_beginPending ? 0u : g_cfg.waitFrameMs, &r) == bounded::Wait::Pending) {
            static double pendingSince = 0.0;
            if (!g_beginPending) {
                pendingSince = UsNow();
                LogF("vrcam: openxr - xrBeginSession has not answered in %u ms: the game goes on flat, the answer is taken when it comes (is another app - FlatVR, "
                     "BodyWalk Lite - holding the headset?)", g_cfg.waitFrameMs);
            } else if (UsNow() - pendingSince > 15e6) {
                GuardClear("the runtime does not start the session, the game lives");   // (a kill after this is not a crash of the start)
            }
            g_beginPending = true;
            return;
        }
        if (g_beginPending) LogF("vrcam: openxr - xrBeginSession answered (%s)", Res(r));
        else LogF("vrcam: openxr - xrBeginSession answered in %.0f ms (%s)", (UsNow() - t0) / 1000.0, Res(r));
        g_beginPending = false;
    } else {
        Log("vrcam: openxr - xrBeginSession");
        r = xrBeginSession(g_session, &bi);
    }
    if (Ok(r, "xrBeginSession")) {
        directinput::SessionBegin();
        g_running.store(true); g_recentre.store(true); g_recentreAfter = 0; g_framesRunning = 0; g_st = Stats{};
        g_monoAnchored = false; g_lastDrawn = kNone;   // the flat picture comes up anew, held to the gaze at first
        g_anchorGate.Reset(); g_refocus.Reset();
    }
}

// The runtime's events: begin when it says ready, end when it says stopping, give
// the headset back to FlatVR when the session or the instance is lost.
// [openxr] stop_flatvr_watch (vr/flatvr_gate.h Watch): a FlatVR that starts while the native session runs is stopped again through Game Link -
// before it, one not running at the session's start ran beside it for the rest of the game. A look a second, on the game thread (Poll).
flatgate::Watch g_flatWatch;
void WatchFlatVR() {
    static ULONGLONG at = 0;
    const ULONGLONG now = GetTickCount64();
    if (now - at < 1000) return;
    at = now;
    const bool on = g_cfg.stopFlatVR && g_cfg.stopFlatVrWatch && g_running.load() && !g_stopWanted.load();
    bool present = false;
    const uint32_t c = on ? FlatVRCounter(&present) : 0;
    uint32_t caps = 0;
    const bool canStop = on && present && link::HostAlive(&caps) && (caps & BW_LINK_CAP_FLATVR_RUNNING);
    switch (g_flatWatch.Look(on, present, c, canStop, now)) {
        case flatgate::Watch::Do::Stop:
            link::RequestFlatVR(false);
            g_flatVrStopped = true;   // started again when native ends, as the one stopped at the session's start
            Log("vrcam: openxr - FlatVR runs beside the native session (its head sample moves - started after the session began): stopped again through "
                "Game Link ([openxr] stop_flatvr_watch)");
            break;
        case flatgate::Watch::Do::CannotStop:
            Log("vrcam: openxr - FlatVR runs beside the native session (its head sample moves) and BodyWalk's Game Link is not there to stop it (BodyWalk "
                "Lite?): stop FlatVR in BodyWalk - both share the headset's frames");
            break;
        default: break;
    }
}

void Poll() {
    WatchFlatVR();
    if (g_beginPending && !g_running.load() && g_session) BeginSession();   // asked for earlier and not answered: has it come?
    XrEventDataBuffer ev{XR_TYPE_EVENT_DATA_BUFFER};
    while (g_inst && xrPollEvent(g_inst, &ev) == XR_SUCCESS) {
        if (ev.type == XR_TYPE_EVENT_DATA_SESSION_STATE_CHANGED) {
            const auto& sc = *(const XrEventDataSessionStateChanged*)&ev;
            const XrSessionState was = g_ss;
            g_ss = sc.state;
            LogF("vrcam: openxr - session %s", StateName(g_ss));
            {   // input focus taken away again and again (PS VR2 on SteamVR: 39 times in 20 minutes, the
                // doll's hands dropping each time, 2026-10-11) - said once a minute, with who may take it
                static ULONGLONG minuteAt = 0;
                static uint32_t lost = 0;
                if (was == XR_SESSION_STATE_FOCUSED && g_ss == XR_SESSION_STATE_VISIBLE) ++lost;
                const ULONGLONG now = GetTickCount64();
                if (!minuteAt) minuteAt = now;
                if (now - minuteAt >= 60000) {
                    if (lost >= 3)
                        LogF("vrcam: openxr - the input focus went to something else %u times in the last minute: SteamVR's dashboard, "
                             "the headset's own menu or another app's overlay takes it (the hands are held by the head meanwhile, "
                             "the buttons let go)", lost);
                    minuteAt = now;
                    lost = 0;
                }
            }
            if (g_ss == XR_SESSION_STATE_READY) {
                BeginSession();
            } else if (g_ss == XR_SESSION_STATE_STOPPING) {
                EndSessionNow("the runtime stopped it");
            } else if (g_ss == XR_SESSION_STATE_EXITING || g_ss == XR_SESSION_STATE_LOSS_PENDING) {
                EndSessionNow(g_ss == XR_SESSION_STATE_EXITING ? "exiting" : "the headset is lost");
                Teardown();
                g_state.store(kFailed);
                if (g_flatVrStopped) { link::RequestFlatVR(true); g_flatVrStopped = false; Log("vrcam: openxr - FlatVR started again"); }
                return;
            }
        } else if (ev.type == XR_TYPE_EVENT_DATA_INSTANCE_LOSS_PENDING) {
            EndSessionNow("the runtime is going away");
            Teardown();
            g_state.store(kFailed);
            if (g_flatVrStopped) { link::RequestFlatVR(true); g_flatVrStopped = false; }
            return;
        } else if (ev.type == XR_TYPE_EVENT_DATA_INTERACTION_PROFILE_CHANGED) {
            if (g_actionsOk) ReadProfiles();
        } else if (ev.type == XR_TYPE_EVENT_DATA_VISIBILITY_MASK_CHANGED_KHR) {   // [render] lens_mask: the runtime changed an eye's hidden area
            const auto& vm = *(const XrEventDataVisibilityMaskChangedKHR*)&ev;
            if (vm.session == g_session && vm.viewConfigurationType == XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO) FetchVisMask(vm.viewIndex, "changed by the runtime");
        } else if (ev.type == XR_TYPE_EVENT_DATA_REFERENCE_SPACE_CHANGE_PENDING) {
            // The runtime recentred: ours follows - in the new space, from the change's moment on
            // when it is our space that moves (the yaw was taken in the old one: the view 108 deg
            // off after the headset's recentre, 2026-10-10); any other space's change still
            // recentres, at once (the headset's button may move only LOCAL or only STAGE).
            const auto& rc = *(const XrEventDataReferenceSpaceChangePending*)&ev;
            const bool ours = rc.referenceSpaceType == g_spaceType;
            if (ours) g_recentreAfter = std::max(g_recentreAfter, std::min<XrTime>(rc.changeTime, g_fs.predictedDisplayTime + 1000000000LL));
            g_recentre.store(true);
            LogF("vrcam: openxr - the %s space changes (the runtime's recentre) %.1f ms after the last frame, turned %.1f deg%s",
                 rc.referenceSpaceType == XR_REFERENCE_SPACE_TYPE_LOCAL ? "local" : rc.referenceSpaceType == XR_REFERENCE_SPACE_TYPE_STAGE ? "stage" : "view",
                 (double)(rc.changeTime - g_fs.predictedDisplayTime) / 1e6, rc.poseValid ? YawOf(rc.poseInPreviousSpace.orientation) * 57.29578f : 0.0f,
                 ours ? " - ours: recentred from then on" : " - not ours: recentred now");
        }
        ev = {XR_TYPE_EVENT_DATA_BUFFER};
    }
}

// The fov each eye is drawn with (vr/eye_fov.h). [openxr] symmetric_fov (on): as wide to the left as to the
// right, the wider side's - a headset's eyes are mirrored (each wider on its outer side), and
// the game's interface, drawn once and the same in both eyes, then put the labels over the
// monsters left in the left eye and right in the right one, apart beyond the infinite
// (2026-10-10). The runtime crops what is not shown. Then narrowed to the window's aspect about
// its own middle with fov_crop. [openxr] runtime_fov (off): neither - the runtime's own, as a typical app draws.
XrFovf Cropped(XrFovf f) {
    const eyefov::Tan t = eyefov::Drawn(eyefov::FromAngles(f.angleLeft, f.angleRight, f.angleUp, f.angleDown),
                                        {RuntimeFovNow(), g_cfg.symmetric, g_cfg.fovCrop, g_aspect.load()});
    return {atanf(t.l), atanf(t.r), atanf(t.u), atanf(t.d)};
}

// [render] symmetric_projection (off): both eyes drawn and submitted with one centred frustum holding both (vr/eye_fov.h CentredPair) - the
// game's light binning ignores the projection's off-axis terms, so an off-axis eye lights the wrong tiles (patches of ground detail riding
// with the hero on one side of the view). Already centred: runtime_fov=1 on parallel displays, fov_override_centred - nothing changes. Off-axis
// before it: symmetric_fov / fov_crop (runtime_fov=0, or frame generation's bridge: up and down as the runtime has them, the crop about its own
// middle), canted displays (each eye reframed into the head's), runtime_fov=2 and fov_override without centred (each eye exactly its angles).
// Those now hand in each eye's WHOLE picture with the centred fov (OpenXR takes a submitted fov other than the recommended one; the
// compositor shows the headset's own part of it) - a little softer, the same pixels on a wider angle. F1's window (each eye's frustum the
// window's edges seen from the eye) is not touched. Told once per change - on / off, centred or not, the frustum moved by over 0.05 deg -
// and off-axis pairs with the key off too, so a player's log says whether the binning can miss.
void CentrePair(eyeframe::Frame& fr) {
    static int said = -1;            // what was told: 0 off and centred anyway, 1 on and centred here, 2 on and already centred, 3 off and off-axis
    static eyefov::Angles saidFov{};
    const eyefov::Angles was[2] = {{fr.fov[0].l, fr.fov[0].r, fr.fov[0].u, fr.fov[0].d}, {fr.fov[1].l, fr.fov[1].r, fr.fov[1].u, fr.fov[1].d}};
    const eyefov::PairAngles p = eyefov::CentredPair(was[0], was[1]);
    const bool on = g_cfg.symmetricProjection;
    if (on)
        for (int e = 0; e < 2; ++e) fr.fov[e] = {p.e[e].l, p.e[e].r, p.e[e].u, p.e[e].d};
    const int now = on ? (p.changed ? 1 : 2) : (p.changed ? 3 : 0);
    const float k = 57.29578f, moved = 0.05f / k;
    const eyefov::Angles& shown = on ? p.e[0] : was[0];
    const bool fovMoved = now != 0 && (std::fabs(shown.l - saidFov.l) > moved || std::fabs(shown.r - saidFov.r) > moved ||
                                       std::fabs(shown.u - saidFov.u) > moved || std::fabs(shown.d - saidFov.d) > moved);
    static ULONGLONG saidAt = 0;   // (a runtime whose fov moves every frame - eye-tracked foveation - told at most every 5 s)
    if (now == said && (!fovMoved || GetTickCount64() - saidAt < 5000)) return;
    saidAt = GetTickCount64();
    const bool quiet = said < 0 && now == 0;   // (off and centred from the start: nothing to say)
    said = now;
    saidFov = shown;
    if (quiet) return;
    const eyefov::Proj pl = eyefov::Projection(eyefov::FromAngles(was[0].l, was[0].r, was[0].u, was[0].d)),
                       pr = eyefov::Projection(eyefov::FromAngles(was[1].l, was[1].r, was[1].u, was[1].d));
    if (now == 0)
        Log("vrcam: openxr - [render] symmetric_projection=0: both eyes centred anyway (this route draws one centred frustum)");
    else if (now == 3)
        LogF("vrcam: openxr - each eye drawn OFF-AXIS: left %.2f %.2f %.2f %.2f, right %.2f %.2f %.2f %.2f deg (left right up down), off-axis x %+.3f / "
             "%+.3f, y %+.3f / %+.3f (left / right) - the game's light binning takes the picture as centred: lit patches beside their lights can "
             "show; [render] symmetric_projection=1 draws both eyes centred",
             was[0].l * k, was[0].r * k, was[0].u * k, was[0].d * k, was[1].l * k, was[1].r * k, was[1].u * k, was[1].d * k, pl.offX, pr.offX, pl.offY, pr.offY);
    else
        LogF("vrcam: openxr - [render] symmetric_projection=1: both eyes drawn and submitted with one centred frustum %.2f %.2f %.2f %.2f deg (left right "
             "up down)%s - the route's own: left %.2f %.2f %.2f %.2f, right %.2f %.2f %.2f %.2f deg, off-axis x %+.3f / %+.3f, y %+.3f / %+.3f",
             p.e[0].l * k, p.e[0].r * k, p.e[0].u * k, p.e[0].d * k,
             now == 2 ? " - already centred, nothing changes" : g_bridgeIn ? " - with frame generation's bridge (if the headset goes black, untick it)" : "",
             was[0].l * k, was[0].r * k, was[0].u * k, was[0].d * k, was[1].l * k, was[1].r * k, was[1].u * k, was[1].d * k, pl.offX, pr.offX, pl.offY, pr.offY);
}

// [openxr] views_3d, F1 (vr/views3d.h): the game's view from above is a WINDOW of the room - the flat picture's place, width and
// distance, put where the head looked when F1 came up - with the hero on its middle. Each eye sees the world through the window
// from where it really is: the frustum is the window's four edges seen from the eye, so the window itself shows the same in
// both eyes and the rest has depth, and a head moved sideways sees round things. An eye's picture is therefore the window's
// own texture (the plane maps to the same pixel from every eye): CloseFrame hangs it on the window as a quad per eye
// (eyeVisibility LEFT / RIGHT) - the compositor draws it with the head as it is when shown, as it does the flat picture.
// The eyes never come nearer the window's plane than kWindowMinZ.
constexpr float kWindowMinZ = 0.25f;
void PlaceWindow() {
    g_win = views3d::MakeWindow(g_cfg.quadWidthM, g_cfg.quadM, g_aspect.load());
    const XrVector3f &a = g_views[0].pose.position, &b = g_views[1].pose.position;
    const views3d::Vec mid{0.5f * (a.x + b.x), 0.5f * (a.y + b.y), 0.5f * (a.z + b.z)};
    const bool put = g_winAnchor.Step(YawOf(g_views[0].pose.orientation), mid, UsNow());
    g_winAt = views3d::Place(g_win, g_winAnchor.Yaw(), g_winAnchor.Pos());
    g_winEyes = views3d::ThroughWindow(g_win, g_winAt, {a.x, a.y, a.z}, {b.x, b.y, b.z}, kWindowMinZ);
    g_winOk = true;
    static ULONGLONG toldAt = 0;
    if (put && (GetTickCount64() - toldAt > 1500)) {
        toldAt = GetTickCount64();
        LogF("vrcam: openxr - F1 in 3D: the window %.2f x %.2f m, %.2f m ahead of where you looked (gaze yaw %.0f deg), its middle at %.2f %.2f %.2f",
             g_win.width, g_win.height, g_win.dist, g_winAnchor.Yaw() * 57.29578f, g_winAt.centre.x, g_winAt.centre.y, g_winAt.centre.z);
    }
}

// xrWaitFrame (the runtime's pacing: it blocks), xrBeginFrame, the views at the moment
// this frame will be shown, and the actions synced (BodyWalk's OpenXR layer reads the
// controllers on that).
bool OpenFrame(Kind kind) {
    if (g_kind != kNone || !g_session) return false;
    g_pairPoseNow = false;   // ([campfire] pair_one_pose: only OpenCampfireFrame sets it, after this; a world's frame never draws at the held pose)
    Poll();
    if (!g_running.load() || !g_session) return false;
    // [openxr] asleep_free: the sleeping headset's empty frames, on their own thread - none of the runtime's frame calls here meanwhile
    if (g_idleRunner && !g_cfg.asleepFree && !g_idleRunner->Busy()) g_asleep = false;   // (switched off: the frames the game's own again)
    if ((g_asleep && g_cfg.asleepFree) || (g_idleRunner && g_idleRunner->Busy())) {
        if (!g_idleRunner) g_idleRunner = new bounded::Runner<IdleOut>();
        const XrSession s = g_session;
        IdleOut o;
        const bounded::Wait got = g_idleRunner->Run([s]() {
            IdleOut w;
            XrFrameWaitInfo wi{XR_TYPE_FRAME_WAIT_INFO};
            w.wait = xrWaitFrame(s, &wi, &w.fs);
            if (XR_FAILED(w.wait)) return w;
            XrFrameBeginInfo bi{XR_TYPE_FRAME_BEGIN_INFO};
            w.begin = xrBeginFrame(s, &bi);
            if (XR_FAILED(w.begin)) return w;
            XrFrameEndInfo ei{XR_TYPE_FRAME_END_INFO};
            ei.displayTime = w.fs.predictedDisplayTime;
            ei.environmentBlendMode = XR_ENVIRONMENT_BLEND_MODE_OPAQUE;
            w.end = xrEndFrame(s, &ei);
            return w;
        }, 0u, &o);
        if (got == bounded::Wait::Pending) return false;   // out with the runtime: the game goes on, flat on the monitor
        ++g_st.frames;
        ++g_st.noRender;
        const bool failed = XR_FAILED(o.wait) || XR_FAILED(o.begin) || XR_FAILED(o.end);
        if (g_asleep && (failed || o.fs.shouldRender || !g_cfg.asleepFree)) {
            g_asleep = false;
            g_asleepSlow = 0;
            LogF("vrcam: openxr - the headset %s: the frames are the game's own again ([openxr] asleep_free)",
                 failed ? "gave a frame call back failed while asleep (the game's own frame deals with it)" : o.fs.shouldRender ? "is awake" : "- asleep_free switched off");
        }
        if (g_asleep) return false;   // still asleep: the next call starts the next empty frame
    }
    static int crumbs = 0;   // the first frames' calls to the log as they are made: a crash there says where
    const bool crumb = crumbs < 3;
    if (crumb) LogF("vrcam: openxr - frame %d (%s): xrWaitFrame", ++crumbs, kind == kPair ? "pair" : "flat");
    const double t0 = UsNow();
    g_fs = {XR_TYPE_FRAME_STATE};
    XrResult wr;
    if (g_cfg.busyGuard) {
        // [openxr] busy_guard: the call on a thread of its own; not back in g_cfg.waitFrameMs - this frame is left out and the game goes on flat (a call that is still out is only
        // looked at, not waited for again: the game would stand 150 ms in every present)
        if (!g_waitRunner) g_waitRunner = new bounded::Runner<WaitOut>();
        const bool out = g_waitRunner->Running();
        const XrSession s = g_session;
        WaitOut o;
        if (g_waitRunner->Run([s]() { WaitOut w; XrFrameWaitInfo wi{XR_TYPE_FRAME_WAIT_INFO}; w.r = xrWaitFrame(s, &wi, &w.fs); return w; },
                              out ? 0u : g_cfg.waitFrameMs, &o) == bounded::Wait::Pending) {
            const double now = UsNow();
            if (!g_waitPendingAt) {
                g_waitPendingAt = out ? now : t0;
                g_waitToldAt = now;
                LogF("vrcam: openxr - xrWaitFrame has not returned in %u ms (session %s): the VR frame is left out and the game goes on flat; the call is waited for on a thread of its own "
                     "(is another app - FlatVR, BodyWalk Lite - holding the headset?)", g_cfg.waitFrameMs, StateName(g_ss));
            } else if (now - g_waitToldAt > 10e6) {
                g_waitToldAt = now;
                LogF("vrcam: openxr - xrWaitFrame has still not returned after %.0f s: the game runs flat", (now - g_waitPendingAt) / 1e6);
                if (now - g_waitPendingAt > 15e6) GuardClear("the runtime gives no frames, the game lives");   // (a kill after this is not a crash of the start)
            }
            return false;
        }
        if (g_waitPendingAt) {
            LogF("vrcam: openxr - xrWaitFrame returned after %.1f s: VR frames again", (UsNow() - g_waitPendingAt) / 1e6);
            g_waitPendingAt = 0.0;
        }
        wr = o.r;
        g_fs = o.fs;
    } else {
        XrFrameWaitInfo wi{XR_TYPE_FRAME_WAIT_INFO};
        wr = xrWaitFrame(g_session, &wi, &g_fs);
    }
    const bool waitGone = g_failStreak[0].Note(wr, GetTickCount64());
    if (!Ok(wr, "xrWaitFrame")) { if (waitGone) GiveUp("xrWaitFrame", wr); return false; }
    if (++g_framesRunning == 90) GuardClear("the session runs: 90 frames");
    const double t1 = UsNow();
    g_st.waitUs += t1 - t0;
    g_lastWaitUs = t1 - t0;
    g_st.waitMax = std::max(g_st.waitMax, t1 - t0);
    if (kind == kPair) g_clock.wait = t1 - t0;
    if (crumb) LogF("vrcam: openxr -   should render %d, display period %.2f ms; xrBeginFrame", (int)g_fs.shouldRender, g_fs.predictedDisplayPeriod / 1e6);
    XrFrameBeginInfo bi{XR_TYPE_FRAME_BEGIN_INFO};
    const XrResult br = xrBeginFrame(g_session, &bi);
    const bool beginGone = g_failStreak[1].Note(br, GetTickCount64());
    if (br != XR_FRAME_DISCARDED && !Ok(br, "xrBeginFrame")) { if (beginGone) GiveUp("xrBeginFrame", br); return false; }
    ReapChains();   // swapchains retired earlier, destroyed only if the game's queue drains in a few ms (chain_reaper.h)
    ReapTell();     // ... and while any wait, a line every 10 s with what the drains did
    g_beginUs = t1;
    g_kind = kind;
    g_copied[0] = g_copied[1] = false;
    g_cropped[0] = g_cropped[1] = false;
    g_viewsOk = false;
    g_pairMode = 0;   // (set again once the views are located)
    g_winOk = false;
    XrViewLocateInfo li{XR_TYPE_VIEW_LOCATE_INFO};
    li.viewConfigurationType = XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO;
    li.displayTime = g_fs.predictedDisplayTime;
    li.space = g_space;
    XrViewState vs{XR_TYPE_VIEW_STATE};
    uint32_t n = 0;
    g_views[0] = g_views[1] = {XR_TYPE_VIEW};
    // views that are views: finite, their turns of unit length (broken ones are no views - vrcam
    // keeps the last good pair's then, 2026-10-10)
    auto sane = [&vs](const XrView& v) {
        const XrQuaternionf& q = v.pose.orientation;
        const XrVector3f& p = v.pose.position;
        const float n2 = q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w;
        return std::isfinite(n2) && fabsf(n2 - 1.0f) < 0.05f &&
               (!(vs.viewStateFlags & XR_VIEW_STATE_POSITION_VALID_BIT) || (std::isfinite(p.x) && std::isfinite(p.y) && std::isfinite(p.z)));
    };
    if (Ok(xrLocateViews(g_session, &li, &vs, 2, &n, g_views), "xrLocateViews") && n == 2 &&
        (vs.viewStateFlags & XR_VIEW_STATE_ORIENTATION_VALID_BIT) && sane(g_views[0]) && sane(g_views[1])) {
        g_viewsOk = true;
        g_posHeld = !(vs.viewStateFlags & XR_VIEW_STATE_POSITION_VALID_BIT);
        if (g_posHeld)
            for (XrView& v : g_views) v.pose.position = g_cPos;   // rotation only: the head held where it was taken
        {   // The eye distance (vr/eye_gap.h). Auto: the runtime's poses as they are - but two views in one place are no stereo: a runtime
            // that locates both eyes at the same point (no position for the eyes, only the head's turn - what a Meta Air Link player's log
            // showed, 2026-10-14: "eyes 0 mm apart", a double image that never merged) gets the eyes' own gap, about the middle, along each
            // view's right ([openxr] ipd_fallback_mm, default 64; 0 = off). Manual ([openxr] ipd_auto=0, ipd_mm): the player's number over
            // whatever the runtime says, for a headset whose IPD was not taken up. The eyes keep their midpoint and their turns. What the
            // runtime measured is kept for the settings (d2r_vr_headset.ini [headset] ipd_mm) and the log.
            const XrVector3f &a = g_views[0].pose.position, &b = g_views[1].pose.position;
            const float measured = sqrtf((a.x - b.x) * (a.x - b.x) + (a.y - b.y) * (a.y - b.y) + (a.z - b.z) * (a.z - b.z));
            NoteMeasuredIpd(measured);
            const eyegap::Choice pick = eyegap::Choose(measured, g_cfg.ipdAuto, g_cfg.ipdManualM, g_cfg.ipdFallbackM);
            g_shotViews[0] = g_views[0];
            g_shotViews[1] = g_views[1];
            g_shotIpdM = pick.place ? pick.gapM : measured;
            g_shotIpdWhy = pick.why == eyegap::Why::Manual ? "yours ([openxr] ipd_auto=0, ipd_mm)" : pick.why == eyegap::Why::Fallback ? "the fallback ([openxr] ipd_fallback_mm): the runtime's was not a stereo gap" : "the runtime's ([openxr] ipd_auto=1)";
            if (pick.place) {
                float pos[2][3], right[2][3];
                for (int e = 0; e < 2; ++e) {
                    const XrVector3f& p = g_views[e].pose.position;
                    const XrVector3f r = Rot(g_views[e].pose.orientation, {1.0f, 0.0f, 0.0f});
                    pos[e][0] = p.x; pos[e][1] = p.y; pos[e][2] = p.z;
                    right[e][0] = r.x; right[e][1] = r.y; right[e][2] = r.z;
                }
                eyegap::Place(pos, right, pick.gapM);
                for (int e = 0; e < 2; ++e) g_views[e].pose.position = {pos[e][0], pos[e][1], pos[e][2]};
            }
            TellIpd(pick, measured);
        }
        {   // The frame both eyes are drawn and submitted in (vr/eye_frame.h). vrcam builds the game's camera from ONE turn - the first eye's - so an
            // eye submitted with its own turn on a headset whose displays are canted came out turned wrong by the angle between them (the eyes read
            // as crossed, the centre stretched). Canted ([openxr] canted_eyes): both eyes carry the head's turn (the mean of the two) and the frustum
            // of their own view as seen from it; parallel eyes: as they always were.
            eyeframe::Quat q[2];
            eyeframe::Fov want[2];
            for (int e = 0; e < 2; ++e) {
                const XrQuaternionf& o = g_views[e].pose.orientation;
                q[e] = eyeframe::Normalized({o.x, o.y, o.z, o.w});
                const XrFovf c = Cropped(g_views[e].fov);
                want[e] = {c.angleLeft, c.angleRight, c.angleUp, c.angleDown};
            }
            if (RuntimeFovNow()) {   // [openxr] runtime_fov: one centred frustum that holds both eyes' views, the same for both (vr/eye_fov.h Centred)
                const XrFovf &a = g_views[0].fov, &b = g_views[1].fov;
                const eyefov::Tan t = eyefov::Centred(eyefov::FromAngles(a.angleLeft, a.angleRight, a.angleUp, a.angleDown),
                                                      eyefov::FromAngles(b.angleLeft, b.angleRight, b.angleUp, b.angleDown));
                want[0] = want[1] = {atanf(t.l), atanf(t.r), atanf(t.u), atanf(t.d)};
            }
            NoteRuntimeFov(g_views[0].fov);   // (the runtime's own, for D2R VR Settings beside fov_override's sliders)
            if (HandCentredNow()) {   // [openxr] fov_override + fov_override_centred: one centred frustum holding both hands' views (each eye's part cut below)
                const eyefov::Tan c = eyefov::HandCentred(g_cfg.hand).drawn;
                want[0] = want[1] = {atanf(c.l), atanf(c.r), atanf(c.u), atanf(c.d)};
            } else if (g_cfg.fovOverride)   // [openxr] fov_override: exactly the angles set by hand - not centred, not cropped, not canted; each eye's whole image
                for (int e = 0; e < 2; ++e) {
                    const eyefov::Angles h = eyefov::FromHand(g_cfg.hand, e);
                    want[e] = {h.l, h.r, h.u, h.d};
                }
            else if (g_cfg.runtimeFovMode == 2)   // [openxr] runtime_fov=2: exactly the runtime's own angles - each eye's whole image (canted displays as always)
                for (int e = 0; e < 2; ++e) want[e] = {g_views[e].fov.angleLeft, g_views[e].fov.angleRight, g_views[e].fov.angleUp, g_views[e].fov.angleDown};
            eyeframe::Frame fr = eyeframe::Make(q, want, g_cfg.cantedEyes && !g_cfg.fovOverride);
            CentrePair(fr);   // [render] symmetric_projection: one centred frustum for both eyes, whatever drew them (below: what is submitted follows g_fovUsed)
            TellEyes(g_views, q, fr);
            for (int e = 0; e < 2; ++e) g_fovUsed[e] = {fr.fov[e].l, fr.fov[e].r, fr.fov[e].u, fr.fov[e].d};
            // [openxr] runtime_fov: drawn with the centred frustum that holds both runtime views (above), each eye's own view is the part of
            // the picture submitted (CloseFrame) - not for canted displays, whose eyes are drawn turned (each eye's whole picture, as above)
            // fov_override_centred: each eye's part is its hand's view (fov_override is never canted). Angles both (WindowOf: the cut in tangents)
            for (int e = 0; e < 2; ++e) {
                const XrFovf& rt = g_views[e].fov;
                const eyefov::Angles drawn{fr.fov[e].l, fr.fov[e].r, fr.fov[e].u, fr.fov[e].d};
                g_winUsed[e] = HandCentredNow() ? eyefov::WindowOf(drawn, eyefov::FromHand(g_cfg.hand, e))
                             : RuntimeFovNow() && !fr.canted && !ExactEyes() ? eyefov::WindowOf(drawn, {rt.angleLeft, rt.angleRight, rt.angleUp, rt.angleDown})
                                                                             : eyefov::Window{};
            }
            for (int e = 0; e < 2; ++e) {   // [render] foveated: the lens centre and the shown part of each eye's picture
                EyeLens& L = g_lens[e];
                L.drawn[0] = tanf(fr.fov[e].l); L.drawn[1] = tanf(fr.fov[e].r); L.drawn[2] = tanf(fr.fov[e].u); L.drawn[3] = tanf(fr.fov[e].d);
                L.fwd[0] = L.fwd[1] = 0.0f;
                if (fr.canted) {   // the eye drawn turned: where its own straight-ahead lies in the frame it is drawn in
                    const float ahead[3] = {0.0f, 0.0f, -1.0f};
                    float v[3];
                    eyeframe::Rotate(eyeframe::Mul(eyeframe::Conj(fr.ref), q[e]), ahead, v);
                    if (v[2] < -1e-3f) { L.fwd[0] = v[0] / -v[2]; L.fwd[1] = v[1] / -v[2]; }
                }
                const XrFovf& rt = g_views[e].fov;
                const eyefov::Angles seen = HandCentredNow() ? eyefov::FromHand(g_cfg.hand, e) : eyefov::Angles{rt.angleLeft, rt.angleRight, rt.angleUp, rt.angleDown};
                L.seen[0] = tanf(seen.l); L.seen[1] = tanf(seen.r); L.seen[2] = tanf(seen.u); L.seen[3] = tanf(seen.d);
                L.seenOk = !fr.canted;
                L.ok = true;
                g_lensQ[e] = fr.canted ? XrQuaternionf{fr.ref.x, fr.ref.y, fr.ref.z, fr.ref.w} : g_views[e].pose.orientation;
            }
            if (g_cfg.runtimeFov && !g_cfg.fovOverride && !ExactEyes() && !g_routeTold) {
                g_routeTold = true;
                Log(g_bridgeIn ? "vrcam: openxr - runtime_fov is ON but OFXR Bridge (frame generation) is in this session: the eyes are drawn and submitted the "
                                 "old way (symmetric_fov / fov_crop) - the headset went black with runtime_fov and the bridge together; switch frame "
                                 "generation off for runtime_fov (a streamer that shows only the headset's own view, ALVR, needs runtime_fov)"
                    : fr.canted ? "vrcam: openxr - runtime_fov: the displays are canted - each eye's whole picture submitted (no part of it can be the runtime's view)"
                                : "vrcam: openxr - runtime_fov: each eye's own part of the centred picture submitted with exactly its fov");
            }
            if (fr.canted) {   // (the eyes on the head's right, as the game's camera puts them)
                const float one[3] = {1.0f, 0.0f, 0.0f};
                float axis[3], pos[2][3];
                eyeframe::Rotate(fr.ref, one, axis);
                for (int e = 0; e < 2; ++e) {
                    const XrVector3f& p = g_views[e].pose.position;
                    pos[e][0] = p.x; pos[e][1] = p.y; pos[e][2] = p.z;
                }
                if (eyegap::PlaceAlong(pos, axis, eyegap::Gap(pos[0], pos[1])))
                    for (int e = 0; e < 2; ++e) g_views[e].pose.position = {pos[e][0], pos[e][1], pos[e][2]};
                for (int e = 0; e < 2; ++e) g_views[e].pose.orientation = {fr.ref.x, fr.ref.y, fr.ref.z, fr.ref.w};
            }
        }
        {   // [openxr] menus_wait_tracking: placing waits for a tracked head with the focus; the focus back after a while places anew
            const bool tracked = (vs.viewStateFlags & XR_VIEW_STATE_POSITION_TRACKED_BIT) && (vs.viewStateFlags & XR_VIEW_STATE_ORIENTATION_TRACKED_BIT);
            const bool focused = g_ss == XR_SESSION_STATE_FOCUSED;
            const ULONGLONG now = GetTickCount64();
            const bool ready = g_anchorGate.Step(tracked, focused, now);
            const bool again = g_refocus.Step(focused, now);
            const bool was = g_anchorReady;
            g_anchorReady = !g_cfg.menusWaitTracking || ready;
            if (g_cfg.menusWaitTracking && was != g_anchorReady)
                LogF("vrcam: openxr - the flat picture and menu panels: %s", g_anchorReady ? (tracked && focused ? "placed (the head is tracked)" :
                     "placed without tracking after 3 s (the runtime never says the head is tracked)") : "follow the gaze until the head is tracked");
            if (g_cfg.menusWaitTracking && again) {
                g_monoAnchored = false;
                g_panelPlace.anchored = false;
                g_panelSpotAgain = true;
                Log("vrcam: openxr - the input focus is back after a while: the flat picture and a menu's panel come up in front again");
            }
        }
        if (kind == kMono) {
            // Put where the head looks when it comes up; held to the gaze for the session's first
            // half second (the runtime's first poses may not be the head's yet - it came up behind
            // the player, 2026-10-10); then world-locked, but brought round in front again once
            // it has been more than 60 deg off the gaze for a second.
            static int framesIn = 0;
            static double offSince = 0.0;
            framesIn = g_lastDrawn == kNone && !g_monoAnchored ? 0 : framesIn + 1;
            const float yawNow = YawOf(g_views[0].pose.orientation);
            float off = yawNow - g_monoYaw;
            off = atan2f(sinf(off), cosf(off));
            bool anchor = g_lastDrawn != kMono || !g_monoAnchored || framesIn < 45 || !g_anchorReady;
            if (!anchor && fabsf(off) > 1.05f) {
                if (offSince <= 0.0) offSince = t1;
                else if (t1 - offSince > 1e6) { anchor = true; Log("vrcam: openxr - the flat picture brought round in front of the gaze"); }
            } else {
                offSince = 0.0;
            }
            if (anchor) {
                g_monoAnchored = true;
                offSince = 0.0;
                g_monoYaw = yawNow;
                const XrVector3f& a = g_views[0].pose.position, &b = g_views[1].pose.position;
                g_monoPos = {0.5f * (a.x + b.x), 0.5f * (a.y + b.y), 0.5f * (a.z + b.z)};
            }
        }
        {   // A recentre the runtime never told: SteamVR (PS VR2) moved LOCAL from the floor to the
            // head - the head 1.7 m lower from one frame to the next, no REFERENCE_SPACE_CHANGE_PENDING,
            // and the camera, held to the old recentre's height, fell to the ground (2026-10-11). A
            // head moves no faster than ~5 m/s or turns ~1500 deg/s: a jump beyond that is the space.
            static XrVector3f lastMid{};
            static float lastYaw = 0.0f;
            static XrTime lastT = 0;
            const bool posOk = (vs.viewStateFlags & XR_VIEW_STATE_POSITION_VALID_BIT) != 0;
            const XrVector3f& a = g_views[0].pose.position, &b = g_views[1].pose.position;
            const XrVector3f m{0.5f * (a.x + b.x), 0.5f * (a.y + b.y), 0.5f * (a.z + b.z)};
            const float yawNow = YawOf(g_views[0].pose.orientation);
            const double dt = (double)(g_fs.predictedDisplayTime - lastT) / 1e9;
            if (lastT && posOk && dt > 0.0 && dt < 0.1) {
                const float dx = m.x - lastMid.x, dy = m.y - lastMid.y, dz = m.z - lastMid.z;
                const float moved = sqrtf(dx * dx + dy * dy + dz * dz);
                float turned = yawNow - lastYaw;
                turned = fabsf(atan2f(sinf(turned), cosf(turned)));
                const double t = std::max(dt, 0.011);
                if (moved > std::max(0.25, 5.0 * t) || turned > std::max(0.79, 26.0 * t)) {
                    g_recentre.store(true);
                    LogF("vrcam: openxr - the head jumped %.2f m (%.2f %.2f %.2f) and %.1f deg in %.1f ms: the runtime moved our space "
                         "without a word - recentred", moved, dx, dy, dz, turned * 57.29578f, dt * 1000.0);
                }
            }
            lastT = posOk ? g_fs.predictedDisplayTime : 0;   // (no place: no jump to judge after it)
            lastMid = m;
            lastYaw = yawNow;
        }
        const bool tracked = (vs.viewStateFlags & XR_VIEW_STATE_ORIENTATION_TRACKED_BIT) != 0;
        if (g_fs.shouldRender && (tracked || g_framesRunning > 45) && g_fs.predictedDisplayTime >= g_recentreAfter &&
            g_recentre.exchange(false)) {   // (the request waits until then: the exchange last)
            g_monoAnchored = false;   // the flat picture comes up ahead again
            g_panelPlace.anchored = false;   // and a menu's panel
            g_panelSpotAgain = true;         // ([openxr] panel_grab: from its kept place, or ahead)
            g_winAnchor.Reset();   // and F1's window
            ++g_epoch;             // and F3's diorama (it stands in this space)
            g_floorHeldOk = false;  // and the floor F4's standing height is taken from: seen again in the space as it is now
            g_cYaw = YawOf(g_views[0].pose.orientation);
            const XrVector3f& a = g_views[0].pose.position, &b = g_views[1].pose.position;
            g_cPos = {0.5f * (a.x + b.x), 0.5f * (a.y + b.y), 0.5f * (a.z + b.z)};
            g_bodyX = g_cPos.x; g_bodyZ = g_cPos.z;
            LogF("vrcam: openxr - recentred: yaw %.1f deg, the head at %.2f %.2f %.2f m", g_cYaw * 57.29578f, g_cPos.x, g_cPos.y, g_cPos.z);
        }
        {   // what this pair is (vr/views3d.h): the head's camera, F3's room, or F1's window
            g_pairMode = kind == kPair && g_cfg.views3d && !g_campfire.load() ? g_viewsMode : 0;   // ([campfire]: the head's camera, whatever the view)
            g_winOk = false;
            if (g_pairMode == 1) {
                if (g_lastMode != 1) g_winAnchor.Reset();   // coming from another view: in front of the gaze again
                PlaceWindow();
            }
            if (kind == kPair && g_pairMode != g_lastMode)
                LogF("vrcam: openxr - pairs are drawn as %s now", g_pairMode == kViewsWindow ? "F1's window (views_3d)" : g_pairMode == kViewsRoom ? "F3's room (views_3d)" : "the head's camera (F4, F2)");
            if (kind == kPair) g_lastMode = g_pairMode;
        }
    } else {
        ++g_st.noViews;
    }
    if (crumb) LogF("vrcam: openxr -   views %s; xrSyncActions", g_viewsOk ? "located" : "NOT located");
    XrActionsSyncInfo sync{XR_TYPE_ACTIONS_SYNC_INFO};
    XrActiveActionSet active{g_actSet, XR_NULL_PATH};
    if (g_actionsOk) { sync.countActiveActionSets = 1; sync.activeActionSets = &active; }
    const XrResult sr = xrSyncActions(g_session, &sync);
    if (sr != XR_SESSION_NOT_FOCUSED && sr != XR_ERROR_ACTIONSET_NOT_ATTACHED) Ok(sr, "xrSyncActions");
    SampleGaze(sr == XR_SUCCESS);   // [render] foveated: the eyes' gaze at this frame's display time
    Publish(sr == XR_SUCCESS);
    FlushHaptics();   // after Publish: a click the laser made this frame is felt this frame
    // F3: the floor in the space the pair is drawn in. The runtime's STAGE has it (the head's height over it is Publish's head);
    // the eyes' middle in our space less that is the floor there. A head that is not a standing height over it, or no STAGE: not known.
    g_floorOk = false;
    if (kind == kPair && g_viewsOk && g_roomSpace && g_actionsOk && g_inNow.head.valid == 1 && g_inNow.head.pos[1] > 0.4f && g_inNow.head.pos[1] < 2.6f) {
        const float midY = 0.5f * (g_views[0].pose.position.y + g_views[1].pose.position.y);
        g_floorY = midY - g_inNow.head.pos[1];
        g_floorOk = std::isfinite(g_floorY);
    }
    if (g_floorOk) { g_floorHeldY = g_floorY; g_floorHeldOk = true; }
    if (!g_fs.shouldRender) ++g_st.noRender;
    return true;
}

// The flat picture's distance now: the panels' while one is open, else the menus'. A change
// while it is shown is eased over 0.4 s (smoothstep, as FlatVR's screen goes back for a panel);
// fresh = the picture comes up now: there at once.
float FlatDistance(bool fresh) {
    static float from = 0.0f, to = 0.0f, now = 0.0f;
    static double since = 0.0;
    const float target = g_panelOpen.load() && g_cfg.panelM > 0.0f ? g_cfg.panelM : g_cfg.quadM;
    const double t = UsNow();
    if (g_panelOpen.load() && g_zoomLiveM > 0.0f) { from = to = now = g_zoomLiveM; since = t; return now; }   // [openxr] menu_zoom: where the grip puts it, at once
    if (fresh || !(now > 0.0f)) { from = to = now = target; since = t; return now; }
    if (target != to) { from = now; to = target; since = t; }
    const float k = (float)std::min(1.0, (t - since) / 400000.0);
    now = from + (to - from) * k * k * (3.0f - 2.0f * k);
    return now;
}

// [openxr] hand_inventory (vr/hand_inventory.h): the menu's panel - the same picture - held over the left controller like a tablet by its lower
// edge, turned to the eyes, [openxr] hand_inventory_width_m wide. The controller and the eyes in g_space, where the laser casts. False: the
// left controller not located this frame (the panel then hangs in front, as without the key - it never vanishes).
// The cut: the copy read when done, the next asked for when due (at once while none is known yet). The draw thread.
void HandCutStep(const hud::NativePiece& src) {
    HandCut& c = g_cut;
    if (g_cutReset.exchange(false)) { c.steady.Reset(); c.box = handinv::Box{}; c.told = 0; }
    const double t = UsNow();
    if (c.pending && g_fence && g_fence->GetCompletedValue() >= c.doneAt) {
        c.pending = false;
        uint8_t* m = nullptr;
        const D3D12_RANGE all{0, (SIZE_T)c.bytes};
        if (c.rb && SUCCEEDED(c.rb->Map(0, &all, (void**)&m)) && m) {
            std::vector<uint8_t> drawn((size_t)c.gw * c.gh);
            for (int y = 0; y < c.gh; ++y)
                for (int x = 0; x < c.gw; ++x) {
                    uint16_t a = 0;
                    memcpy(&a, m + (size_t)y * c.stride + (size_t)handinv::SampleAt(x, c.gw, c.w) * 8 + 6, 2);
                    drawn[(size_t)y * c.gw + x] = handinv::Drawn(a) ? 1 : 0;
                }
            const D3D12_RANGE none{0, 0};
            c.rb->Unmap(0, &none);
            const float dt = c.steppedUs > 0.0 ? (float)((t - c.steppedUs) * 1e-6) : handinv::kFindEveryS;
            c.steppedUs = t;
            const handinv::Box found = handinv::Biggest(drawn.data(), c.gw, c.gh, c.w, c.h), was = c.box;
            c.box = c.steady.Step(found, dt);
            if (!(c.box == was) && ++c.told <= 30)
                LogF("vrcam: openxr - the inventory window cut out of the interface: %d,%d - %d,%d of %ux%u (found %d,%d - %d,%d; [openxr] hand_inventory)",
                     c.box.x0, c.box.y0, c.box.x1, c.box.y1, c.w, c.h, found.x0, found.y0, found.x1, found.y1);
        }
    }
    if (c.pending || t - c.askedUs < (c.box.ok() ? handinv::kFindEveryS * 1e6 : 150000.0)) return;
    if (!c.rb || c.w != src.w || c.h != src.h) {
        if (c.rb) { c.rb->Release(); c.rb = nullptr; }   // (nothing in flight: not pending)
        c.w = src.w; c.h = src.h;
        c.gw = handinv::kGridW; c.gh = handinv::GridH(c.w, c.h);
        c.pitch = (c.w * 8 + D3D12_TEXTURE_DATA_PITCH_ALIGNMENT - 1) & ~(UINT)(D3D12_TEXTURE_DATA_PITCH_ALIGNMENT - 1);
        c.stride = (c.pitch + D3D12_TEXTURE_DATA_PLACEMENT_ALIGNMENT - 1) & ~(UINT)(D3D12_TEXTURE_DATA_PLACEMENT_ALIGNMENT - 1);
        c.bytes = (UINT64)c.stride * (UINT64)c.gh;
        c.steady.Reset(); c.box = handinv::Box{};
        D3D12_HEAP_PROPERTIES hp{}; hp.Type = D3D12_HEAP_TYPE_READBACK;
        D3D12_RESOURCE_DESC rd{}; rd.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER; rd.Width = c.bytes; rd.Height = 1;
        rd.DepthOrArraySize = 1; rd.MipLevels = 1; rd.SampleDesc.Count = 1; rd.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
        if (!c.gh || FAILED(g_dev->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &rd, D3D12_RESOURCE_STATE_COPY_DEST, nullptr, __uuidof(ID3D12Resource), (void**)&c.rb))) {
            c.rb = nullptr;
            c.askedUs = t + 10e6;   // (again in 10 s; the whole interface shows meanwhile)
            if (++c.told <= 30) Log("vrcam: openxr - the inventory window cannot be cut out (no buffer to read the interface into): the whole interface on the hand");
            return;
        }
    }
    ID3D12GraphicsCommandList* l = OpenList();
    if (!l) return;
    constexpr D3D12_RESOURCE_STATES kRead = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE | D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE;   // as hud.cpp leaves it
    D3D12_RESOURCE_BARRIER b = Tr(src.tex, kRead, D3D12_RESOURCE_STATE_COPY_SOURCE);
    l->ResourceBarrier(1, &b);
    for (int y = 0; y < c.gh; ++y) {
        const UINT row = handinv::SampleAt(y, c.gh, c.h);
        D3D12_TEXTURE_COPY_LOCATION dst{}; dst.pResource = c.rb; dst.Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
        dst.PlacedFootprint.Offset = (UINT64)y * c.stride;
        dst.PlacedFootprint.Footprint = {DXGI_FORMAT_R16G16B16A16_FLOAT, c.w, 1, 1, c.pitch};
        D3D12_TEXTURE_COPY_LOCATION from{}; from.pResource = src.tex; from.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX; from.SubresourceIndex = 0;
        const D3D12_BOX box{0, row, 0, c.w, row + 1, 1};
        l->CopyTextureRegion(&dst, 0, 0, 0, &from, &box);
    }
    b = Tr(src.tex, D3D12_RESOURCE_STATE_COPY_SOURCE, kRead);
    l->ResourceBarrier(1, &b);
    SubmitList();
    c.doneAt = g_fenceV;
    c.pending = true;
    c.askedUs = t;
}

// The button beside the panel ([openxr] hand_inventory): 0 on the hand ("to the front": a frame), 1 in front ("to the hand": a small panel low left).
void ButtonImages() {
    for (int k = 0; k < 2; ++k) {
        Sticker& i = g_btnImg[k];
        if (i.state != 0) continue;
        constexpr uint32_t n = 64;
        std::vector<uint32_t> px((size_t)n * n);
        for (uint32_t y = 0; y < n; ++y)
            for (uint32_t x = 0; x < n; ++x) {
                const float fx = ((float)x + 0.5f) / n, fy = ((float)y + 0.5f) / n;   // 0..1, y down
                const float ex = fabsf(fx - 0.5f) - 0.40f, ey = fabsf(fy - 0.5f) - 0.40f;   // a rounded square
                const float d = sqrtf(std::max(ex, 0.0f) * std::max(ex, 0.0f) + std::max(ey, 0.0f) * std::max(ey, 0.0f)) + std::min(std::max(ex, ey), 0.0f) - 0.08f;
                float a = std::clamp(0.5f - d * n, 0.0f, 1.0f) * 0.82f, r = 22.0f, g = 18.0f, bl = 14.0f;   // dark, see-through
                const bool rim = d > -0.035f && d <= 0.0f;
                bool mark = false;
                if (k == 0) {   // a frame: the panel full size
                    const float mx = fabsf(fx - 0.5f), my = fabsf(fy - 0.5f);
                    mark = std::max(mx, my) < 0.30f && std::max(mx, my) > 0.22f;
                } else {        // a small panel low left: back on the hand
                    mark = fx > 0.20f && fx < 0.52f && fy > 0.48f && fy < 0.80f;
                    mark = mark || (fabsf(fx - fy) < 0.05f && fx > 0.48f && fx < 0.78f);   // an arrow's shaft toward it
                }
                if (rim || mark) { r = 225.0f; g = 200.0f; bl = 150.0f; a = std::max(a, 0.95f * std::clamp(0.5f - d * n, 0.0f, 1.0f)); }
                px[(size_t)y * n + x] = (uint32_t)(r * a) | (uint32_t)(g * a) << 8 | (uint32_t)(bl * a) << 16 | (uint32_t)(255.0f * a) << 24;
            }
        StickerPut(i, (int)n, (int)n, px.data(), "hand inventory button");
    }
}
// The button hung beside a panel just placed (its top right corner, in the panel's plane), and kept for the laser.
uint32_t HangHandButton(const XrCompositionLayerBaseHeader** layers, uint32_t nl, uint32_t max, const XrCompositionLayerQuad& panel, bool onHand) {
    g_btnShown.ok = false;
    if (nl >= max) return nl;
    ButtonImages();
    const Sticker& i = g_btnImg[onHand ? 0 : 1];
    if (!StickerShown(i)) return nl;
    float bx = 0.0f, by = 0.0f;
    handinv::ButtonAt(panel.size.width, panel.size.height, &bx, &by);
    const float side = handinv::ButtonSide(panel.size.width);
    XrCompositionLayerQuad& q = g_btnLayer;
    q = {XR_TYPE_COMPOSITION_LAYER_QUAD};
    q.layerFlags = XR_COMPOSITION_LAYER_BLEND_TEXTURE_SOURCE_ALPHA_BIT;
    q.space = panel.space;
    q.eyeVisibility = XR_EYE_VISIBILITY_BOTH;
    q.subImage.swapchain = g_stickers.sc;
    q.subImage.imageRect = StickerRect(i);
    q.pose.orientation = panel.pose.orientation;
    q.pose.position = Plus(panel.pose.position, Rot(panel.pose.orientation, {bx, by, 0.002f}));
    q.size = {side, side};
    layers[nl++] = (const XrCompositionLayerBaseHeader*)&q;
    g_btnShown = BtnShown{q.pose, side, true};
    return nl;
}

// [render] ui_band_corner_icons: both icons in one sticker, two rows of two tiles - row 0 the square lit, row 1 the 16:9 one lit. Each tile a dark,
// see-through rounded square (as the inventory's button) with its shape: a square, a 16:9 rectangle; the lit one filled, a warm rim, the other dim.
constexpr int kLayTile = 48;
void BandIconImages() {
    Sticker& i = g_layImg;
    if (i.state != 0) return;
    constexpr int n = kLayTile, W = 2 * n, H = 2 * n;
    std::vector<uint32_t> px((size_t)W * H);
    for (int row = 0; row < 2; ++row)
        for (int tile = 0; tile < 2; ++tile) {
            const bool lit = tile == row;   // (row 0: the square lit; row 1: the 16:9 one)
            for (int y = 0; y < n; ++y)
                for (int x = 0; x < n; ++x) {
                    const float fx = ((float)x + 0.5f) / n, fy = ((float)y + 0.5f) / n;   // 0..1, y down
                    const float ex = fabsf(fx - 0.5f) - 0.40f, ey = fabsf(fy - 0.5f) - 0.40f;   // a rounded square
                    const float d = sqrtf(std::max(ex, 0.0f) * std::max(ex, 0.0f) + std::max(ey, 0.0f) * std::max(ey, 0.0f)) + std::min(std::max(ex, ey), 0.0f) - 0.08f;
                    const float inside = std::clamp(0.5f - d * n, 0.0f, 1.0f);
                    float a = inside * (lit ? 0.88f : 0.70f), r = 22.0f, g = 18.0f, bl = 14.0f;
                    const bool rim = d > -0.045f && d <= 0.0f;
                    const float hx = tile == 0 ? 0.24f : 0.32f, hy = tile == 0 ? 0.24f : 0.18f;   // the shape's half sizes: a square, 16:9
                    const float sx = fabsf(fx - 0.5f), sy = fabsf(fy - 0.5f);
                    const bool in = sx < hx && sy < hy;
                    const bool edge = in && (sx > hx - 0.06f || sy > hy - 0.06f);
                    if (lit && rim) { r = 235.0f; g = 190.0f; bl = 90.0f; a = std::max(a, 0.95f * inside); }   // the lit tile's warm rim
                    else if (rim) { r = 120.0f; g = 110.0f; bl = 95.0f; a = std::max(a, 0.75f * inside); }
                    if (lit && in) { r = edge ? 255.0f : 235.0f; g = edge ? 225.0f : 190.0f; bl = edge ? 160.0f : 90.0f; a = std::max(a, 0.97f * inside); }
                    else if (edge) { r = 150.0f; g = 140.0f; bl = 120.0f; a = std::max(a, 0.85f * inside); }
                    px[(size_t)(row * n + y) * W + tile * n + x] =
                        (uint32_t)(r * a) | (uint32_t)(g * a) << 8 | (uint32_t)(bl * a) << 16 | (uint32_t)(255.0f * a) << 24;
                }
        }
    StickerPut(i, W, H, px.data(), "menu layout icons");
}
// The strip hung over the top right corner of the menu's panel just placed (in its plane, above its top edge - outside the game's picture), and kept for
// the laser. F4, the panel in front, the key on (vr/band_icons.h Shown).
uint32_t HangBandIcons(const XrCompositionLayerBaseHeader** layers, uint32_t nl, uint32_t max, const XrCompositionLayerQuad& panel, uint32_t w, uint32_t h) {
    g_layShown.ok = false;
    bandicons::Facts f;
    f.keyOn = g_cfg.bandIcons;
    const bool front = campfire::Frontend();   // [frontend] the main menu: the icons switch its [frontend] menu_16x9
    f.f4 = viewgate::F4() || front;
    f.inFront = true;   // (HangPanel's own place, never the hand's cut)
    f.vrResUi = g_cfg.vrResUi;
    f.campfire = g_campfire.load() && !front;
    f.w = w; f.h = h;
    if (nl >= max || !bandicons::Shown(f)) return nl;
    BandIconImages();
    const Sticker& i = g_layImg;
    if (!StickerShown(i)) return nl;
    const bandicons::Strip s = bandicons::Place(panel.size.width, panel.size.height);
    const int row = (front ? !campfire::FrontMenuWide() : bandicons::Lit(vrres::UiBandMode()) == bandicons::kSquare) ? 0 : 1;
    XrCompositionLayerQuad& q = g_layLayer;
    q = {XR_TYPE_COMPOSITION_LAYER_QUAD};
    q.layerFlags = XR_COMPOSITION_LAYER_BLEND_TEXTURE_SOURCE_ALPHA_BIT;
    q.space = panel.space;
    q.eyeVisibility = XR_EYE_VISIBILITY_BOTH;
    q.subImage.swapchain = g_stickers.sc;
    q.subImage.imageRect = StickerRect(i, 0, row * kLayTile, 2 * kLayTile, kLayTile);
    q.pose.orientation = panel.pose.orientation;
    q.pose.position = Plus(panel.pose.position, Rot(panel.pose.orientation, {s.x, s.y, 0.002f}));
    q.size = {s.w, s.h};
    layers[nl++] = (const XrCompositionLayerBaseHeader*)&q;
    g_layShown = LayShown{q.pose, s.w, s.h, true};
    static bool told = false;
    if (!told) {
        told = true;
        LogF("vrcam: openxr - the layout icons over the menu's top right corner: %.3f x %.3f m, the %s lit ([render] ui_band_corner_icons)", s.w, s.h, row ? "16:9 one" : "square");
    }
    return nl;
}

bool HangPanelOnHand(const hud::NativePiece& src, const HudOut& o, const handinv::Box& cut, XrCompositionLayerQuad& panel) {
    XrSpaceLocation grip{XR_TYPE_SPACE_LOCATION};
    const XrSpaceLocationFlags need = XR_SPACE_LOCATION_POSITION_VALID_BIT | XR_SPACE_LOCATION_ORIENTATION_VALID_BIT;
    const double t = UsNow();
    handinv::Place pl;
    if (g_gripSpace[0] && XR_SUCCEEDED(xrLocateSpace(g_gripSpace[0], g_space, g_fs.predictedDisplayTime, &grip)) && (grip.locationFlags & need) == need) {
        const XrVector3f& a = g_views[0].pose.position, &b = g_views[1].pose.position;
        const XrVector3f& hp = grip.pose.position;
        pl = handinv::OnHand({hp.x, hp.y, hp.z}, {0.5f * (a.x + b.x), 0.5f * (a.y + b.y), 0.5f * (a.z + b.z)}, g_cfg.handInvWidthM, (float)cut.h() / (float)cut.w());
    }
    XrPosef pose{};
    XrExtent2Df size{};
    if (pl.ok) {
        float q[4];
        handinv::Orientation(pl, q);
        pose.orientation = {q[0], q[1], q[2], q[3]};
        pose.position = {pl.center.x, pl.center.y, pl.center.z};
        size = {pl.w, pl.h};
        g_handHeld = HandHeld{pose, size, t};
    } else if (g_handInvHung.load() && g_handHeld.atUs > 0.0 && t - g_handHeld.atUs < 1e6) {
        pose = g_handHeld.pose;   // the controller not located this frame: where it was, for a second
        size = g_handHeld.size;
    } else {
        if (g_handInvHung.exchange(false) && ++g_handTold <= 40)
            Log("vrcam: openxr - the inventory's panel in front: the left controller is not located ([openxr] hand_inventory - back on the hand when it is)");
        return false;
    }
    panel = {XR_TYPE_COMPOSITION_LAYER_QUAD};
    panel.layerFlags = XR_COMPOSITION_LAYER_BLEND_TEXTURE_SOURCE_ALPHA_BIT;   // premultiplied, as in front
    panel.space = g_space;
    panel.eyeVisibility = XR_EYE_VISIBILITY_BOTH;
    panel.subImage.swapchain = o.sc;
    panel.subImage.imageRect = {{cut.x0, cut.y0}, {cut.w(), cut.h()}};   // the inventory window alone
    panel.pose = pose;
    panel.size = {size.width, size.width * (float)cut.h() / (float)cut.w()};   // (held through a blink: the cut's own shape)
    if (!g_handInvHung.exchange(true) && ++g_handTold <= 40)
        LogF("vrcam: openxr - the inventory on the LEFT hand, away from town: its window %dx%d of the interface's %ux%u, %.2f m wide, its lower edge over the "
             "controller, turned to the eyes; the right hand's laser picks, the left stick walks, the button beside it puts it in front ([openxr] hand_inventory)",
             cut.w(), cut.h(), src.w, src.h, size.width);
    return true;
}

// [openxr] name_keyboard (vr/vr_keyboard_unleashed.h, MPL 2.0 from D2R VR Unleashed - Kudlatytrue 29d29b0; transport.cpp's keyboard quads
// and MenuPointer's keyboard): while a new character's name box is up, the keyboard on its own board hinged under the surface the laser
// points at (the flat picture, a menu's panel, the campfire's board) - small letters, or capitals while Shift waits, the key under the
// laser lit a hair in front of it. The laser hits the board itself (LaserStep): no game cursor there, a pull on a key types it. Close
// hides it until the box comes up anew. In the 3D character creation it comes up only once the name box on the board was clicked.
bool KeyboardWanted() {
    // The keyboard's two places and no other (Serg 2026-11-27: "она должна показываться только в 2 местах"):
    //   1. character creation - a new character's name box (flat: the creation panel with a hero picked; the 3D scene: the creation panel up
    //      at all - typing waits for no pick there, 0.213.7);
    //   2. D2RLoader's Multiplayer window ([openxr] multiplayer_keyboard: a room's name, Direct Join's address, a game's name and password).
    // Neither up: hidden at once. And never in a game (a panel's name left behind by a message that never came cannot raise it there) nor
    // under a cinematic (a new character's intro plays with the creation panel still loaded: "клавиатура висит даже в синематик").
    const bool creation = g_cfg.nameKeyboard && (gamestate::KeyboardShown() || (g_campfire.load() && gamestate::CreatePanelOpen()));
    const bool multiplayer = g_cfg.multiKeyboard && gamestate::MultiplayerPanelOpen();
    const bool place = (creation || multiplayer) && !vrc::g_inWorld.load() && !gamestate::CinemaFilmNow();
    if (!place) { g_kbCampfireOpen = false; return false; }
    if (g_kbClosed && gamestate::KeyboardEpoch() != g_kbClosedEpoch) g_kbClosed = false;
    return !g_kbClosed;   // ([campfire] too: as soon as a hero is picked - the board's name box was hard to hit, 0.213.6)
}
uint32_t HangKeyboard(const XrCompositionLayerBaseHeader** layers, uint32_t nl, uint32_t max, XrCompositionLayerQuad& board,
                      XrCompositionLayerQuad& lit) {
    namespace kb = framevr::keyboard;
    static bool was = false;
    const bool want = KeyboardWanted() && g_flatShown.ok && nl + 2 <= max;
    if (want != was) {
        was = want; g_kbTypist.Reset();
        Log(!want ? "vrcam: openxr - the VR keyboard hidden" : gamestate::MultiplayerPanelOpen() ? "vrcam: openxr - the VR keyboard shown (the Multiplayer window is up; [openxr] multiplayer_keyboard)"
                                                                                                    : "vrcam: openxr - the VR keyboard shown (the name box is up; [openxr] name_keyboard)");
    }
    if (!want) { g_kbShown.ok = false; g_kbLit = -1; return nl; }
    static std::vector<uint32_t> px;
    static bool paintedLook = false;
    if (g_kbPainted && paintedLook != g_cfg.keyboardGameLook) g_kbPainted = false;   // (the look changed in Settings: painted anew)
    if (!g_kbPainted) {
        g_kbPainted = true;
        paintedLook = g_cfg.keyboardGameLook;
        g_kbUploaded = false;
        // [openxr] keyboard_game_look: the keys in the game's own art (the player's game's, from the cache beside the plugin); none: its own look
        std::vector<uint8_t> rgba;
        if (paintedLook) {
            rgba = kblook::PaintAtlas();
            Log(rgba.empty() ? "vrcam: openxr - the VR keyboard's game look: the game's art is not beside the plugin (d2r_vr_game_ui, made by D2R VR Authentic Settings) - its own look"
                             : "vrcam: openxr - the VR keyboard painted in the game's look ([openxr] keyboard_game_look)");
        }
        if (rgba.empty()) rgba = kb::PaintAtlas();
        px.clear();
        if (rgba.empty()) Log("vrcam: openxr - the VR keyboard could not be painted (GDI): it stays hidden");
        else { px.resize(rgba.size() / 4); memcpy(px.data(), rgba.data(), rgba.size()); }
    }
    if (px.empty()) { g_kbShown.ok = false; return nl; }
    if ((!g_kbUploaded || !g_kbAtlas.sc) && QuadAtlasUpload(g_kbAtlas, (uint32_t)kb::TexelWidth, (uint32_t)kb::TexelHeight * 4, px, "keyboard", chaincount::kPanel))
        g_kbUploaded = true;
    if (!g_kbAtlas.sc || !g_kbAtlas.shown) { g_kbShown.ok = false; return nl; }
    const XrPosef& s = g_flatShown.pose;
    const kb::Board b = kb::Place({s.position.x, s.position.y, s.position.z}, {s.orientation.x, s.orientation.y, s.orientation.z, s.orientation.w},
                                  g_flatShown.size.width, g_flatShown.size.height);
    if (!(b.width > 0.0f)) { g_kbShown.ok = false; return nl; }
    const bool capitals = g_kbTypist.Shifted();
    hset::Pose pose;
    pose.p = {b.position.x, b.position.y, b.position.z};
    pose.q = {b.orientation.x, b.orientation.y, b.orientation.z, b.orientation.w};
    pose.valid = true;
    QuadLayerOf(board, g_kbAtlas, pose, b.width, b.height);
    board.layerFlags = XR_COMPOSITION_LAYER_BLEND_TEXTURE_SOURCE_ALPHA_BIT;   // premultiplied
    board.subImage.imageRect = {{0, (capitals ? 2 : 0) * kb::TexelHeight}, {kb::TexelWidth, kb::TexelHeight}};
    layers[nl++] = (const XrCompositionLayerBaseHeader*)&board;
    g_kbShown = KbShown{board.pose, b.width, b.height, true};
    // [openxr] multiplayer_keyboard: under the Multiplayer window the game is let into its mouse layout and sees no pad (vr/panel_input.h)
    if (g_cfg.multiKeyboard && gamestate::MultiplayerPanelOpen()) panelinput::TextBoxesOpen();
    if (g_kbLit >= 0) {
        const kb::Spot spot = kb::KeySpot(b, g_kbLit);
        const kb::Rect r = kb::KeyTexelRect(g_kbLit);
        const kb::Vec at = b.position + kb::Rotate(b.orientation, {spot.x, spot.y, 0.004f});
        lit = board;
        lit.pose.position = {at.x, at.y, at.z};
        lit.size = {spot.width, spot.height};
        lit.subImage.imageRect = {{r.x, r.y + (capitals ? 3 : 1) * kb::TexelHeight}, {r.w, r.h}};
        layers[nl++] = (const XrCompositionLayerBaseHeader*)&lit;
    }
    return nl;
}

// [campfire] (from D2R VR Unleashed PR #518, steamvr/transport.cpp's campfire board and caption - MPL 2.0, Kudlatytrue / bearstonem;
// vr/campfire_unleashed.h): the creation screen's menu taken out of the picture (hud.cpp, the same copy as menu_3d's panel) and laid in the
// scene as two boards cut from it. The game lays the interface in a 16:9 band at the top of each eye's picture ([render] ui_band_16x9,
// forced while the scene runs): the band's lower strip (from menu_top of it: the name box, Create, Back, the checkboxes) on a board low
// before you, between you and the heroes, tilted up to the eyes (menu_width / menu_distance / menu_drop); the picked hero's class and
// words (caption_left..bottom, shares of the band) on a board of its own over the heroes (caption_width / distance / rise). Both placed
// where the head is as the scene's boards first come up, then held in the room. The laser points at the board (g_flatShown and its crop).
struct CampfirePlace { bool placed = false; XrPosef board{}, caption{}; uint32_t gen = 0; };
CampfirePlace g_campfirePlace;
std::atomic<uint32_t> g_campfireGen{0};   // moves at every start of the scene: the boards placed afresh
uint32_t HangCampfire(const XrCompositionLayerBaseHeader** layers, uint32_t nl, uint32_t max, XrCompositionLayerQuad& board,
                      XrCompositionLayerQuad& caption, XrCompositionLayerQuad& pointer) {
    const campfire::Boards b = campfire::BoardsNow();
    hud::NativePiece piece[hud::kNativePieces];
    FlatVRGameHudLook look{};
    FlatVRGameHudPose barPose{};
    if (b.menuBoard && ++g_campfireBoardMissing > 90 && !g_campfireBoardFailed.exchange(true))   // (set back to 0 below once hung)
        Log("vrcam: campfire - the menu's picture not captured in 90 frames: it stays as the game draws it in this visit");
    if (!b.menuBoard || nl >= max || !g_viewsOk || !hud::NativeHud(piece, &look, &barPose)) return nl;
    const hud::NativePiece& src = piece[hud::kNativePanel];
    if (!src.visible || !src.w || !src.h || !MakeHudPipeline()) {
        static ULONGLONG told = 0;
        if (GetTickCount64() - told > 5000) { told = GetTickCount64(); Log("vrcam: campfire - the menu's picture not captured yet: its board waits"); }
        return nl;
    }
    HudOut& o = g_hudOut[hud::kNativePanel];
    if (!EnsureHudOut(o, src.w, src.h, "campfire board")) return nl;
    const float cb[12] = {look.encoded ? 1.0f : 0.0f, 0.0f, (float)src.w / (float)src.h, (float)src.w,
                          0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 1.0f, 0.0f, 0.0f};   // PSMain, whole (no split)
    if (!DrawHud(o, src.tex, false, cb)) return nl;
    CampfirePlace& P = g_campfirePlace;
    if (!P.placed || P.gen != g_campfireGen.load()) {
        const XrVector3f& ea = g_views[0].pose.position, &eb = g_views[1].pose.position;
        const XrVector3f head{0.5f * (ea.x + eb.x), 0.5f * (ea.y + eb.y), 0.5f * (ea.z + eb.z)};
        const XrQuaternionf q = Yaw(YawOf(g_views[0].pose.orientation));
        // ([campfire] board_as_menus: the whole 16:9 band where our menus' panel shows it - their width and distance, its middle at the eyes, upright)
        const float distance = b.asMenus ? FlatDistance(false) : b.menuDistance;
        const float drop = b.asMenus ? 0.0f : b.menuDrop;
        const float a = b.asMenus ? 0.0f : -atan2f(drop, distance);   // tilted up to the eyes (as our menus: upright)
        P.board.orientation = Mul(q, XrQuaternionf{sinf(0.5f * a), 0.0f, 0.0f, cosf(0.5f * a)});
        P.board.position = Plus(head, Rot(q, {0.0f, -drop, -distance}));
        P.caption.orientation = q;
        P.caption.position = Plus(head, Rot(q, {0.0f, b.captionRise, -b.captionDistance}));
        P.placed = true;
        P.gen = g_campfireGen.load();
        LogF("vrcam: campfire - the menu's board %.2f m ahead, %.2f m below the eyes; the caption %.1f m ahead, %.1f m up", distance, drop,
             b.captionDistance, b.captionRise);
    }
    const float band = std::clamp((float)src.w * 9.0f / 16.0f / (float)src.h, 0.1f, 1.0f);   // the band's height, a share of the picture's
    const int bandBottom = std::clamp((int)(band * (float)src.h), 2, (int)src.h);
    // ([campfire] board_as_menus: the whole band - the game-type selector at its top, the hero's words, the name box, Create and Back; Serg 2026-11-27:
    // the strip alone was "очень маленькое, сплющенное", the selector cut off)
    const int y0 = b.asMenus ? 0 : std::clamp((int)(band * b.menuTop * (float)src.h), 0, bandBottom - 2);
    board = {XR_TYPE_COMPOSITION_LAYER_QUAD};
    board.layerFlags = XR_COMPOSITION_LAYER_BLEND_TEXTURE_SOURCE_ALPHA_BIT;
    board.space = g_space;
    board.eyeVisibility = XR_EYE_VISIBILITY_BOTH;
    board.subImage.swapchain = o.sc;
    board.subImage.imageRect = {{0, y0}, {(int32_t)src.w, bandBottom - y0}};
    board.pose = P.board;
    const float boardW = b.asMenus ? g_cfg.quadWidthM : b.menuWidth;   // ([campfire] board_as_menus: our menus' width)
    board.size = {boardW, boardW * (float)(bandBottom - y0) / (float)src.w};
    layers[nl++] = (const XrCompositionLayerBaseHeader*)&board;
    g_campfireBoardMissing = 0;
    FlatShown s{board.pose, board.size, true};   // the laser points at it: its point is the strip's place in the window
    s.crop[0] = 0.0f; s.crop[1] = (float)y0 / (float)src.h; s.crop[2] = 1.0f; s.crop[3] = (float)bandBottom / (float)src.h;
    if (b.asMenus) {   // the band's empty middle (below the hero's words, above the name box): the laser through to the heroes - the hand's pick
        s.hole[0] = std::clamp(b.captionRect[3], 0.0f, 1.0f);
        s.hole[1] = std::clamp(b.menuTop, s.hole[0], 1.0f);
    }
    g_flatShown = s;
    g_panelTexW = src.w; g_panelTexH = src.h;
    if (b.caption && nl < max) {
        const float l = std::clamp(b.captionRect[0], 0.0f, 1.0f), t = std::clamp(b.captionRect[1], 0.0f, 1.0f);
        const float r = std::clamp(b.captionRect[2], 0.0f, 1.0f), bt = std::clamp(b.captionRect[3], 0.0f, 1.0f);
        const int x0 = (int)(l * (float)src.w), x1 = (int)(r * (float)src.w);
        const int cy0 = (int)(t * (float)bandBottom), cy1 = (int)(bt * (float)bandBottom);
        if (x1 - x0 >= 2 && cy1 - cy0 >= 2) {
            caption = {XR_TYPE_COMPOSITION_LAYER_QUAD};
            caption.layerFlags = XR_COMPOSITION_LAYER_BLEND_TEXTURE_SOURCE_ALPHA_BIT;
            caption.space = g_space;
            caption.eyeVisibility = XR_EYE_VISIBILITY_BOTH;
            caption.subImage.swapchain = o.sc;
            caption.subImage.imageRect = {{x0, cy0}, {x1 - x0, cy1 - cy0}};
            caption.pose = P.caption;
            caption.size = {b.captionWidth, b.captionWidth * (float)(cy1 - cy0) / (float)(x1 - x0)};
            layers[nl++] = (const XrCompositionLayerBaseHeader*)&caption;
        }
    }
    // (the pointer on the board's own crop: on the whole picture it stood elsewhere than the laser - Serg 2026-11-27 "кружочек ... не попадает туда, куда идет луч")
    // ([campfire] board_as_menus: only while the laser is on the board - through its middle the pick moves the game's cursor onto the heroes as the game's
    // camera sees them, and drawn on the board that point stood beside the beam, Serg 2026-11-27)
    if (nl < max && (!b.asMenus || g_campfireBoardHit.load()) && PointerQuad(board, &pointer, s.crop)) layers[nl++] = (const XrCompositionLayerBaseHeader*)&pointer;
    return nl;
}

// [openxr] menu_3d (docs/plan_laser_menus.md step 2): a menu open in F4 as a panel of its own in the
// pair's frame - the interface hud.cpp took out of the picture (kNativePanel), drawn by the toolbar's
// shader into a swapchain of the layer's size and hung where the flat picture would have stood: as
// wide, at the panels' distance, turned to where the head looked when it came up (not again for a
// menu gone a moment, as the tabbed menu's page changes are), brought round in front after a second
// more than 60 deg off the gaze, as the flat picture is - the player's pick over d2r-pcvr's "placed
// once, never moved" (2026-10-13); a recentre places it again. The world goes on in stereo behind
// it, and the laser points at it (g_flatShown).
uint32_t HangPanel(const XrCompositionLayerBaseHeader** layers, uint32_t nl, uint32_t max, XrCompositionLayerQuad& panel, XrCompositionLayerQuad& pointer) {
    PanelPlace& P = g_panelPlace;
    hud::NativePiece piece[hud::kNativePieces];
    FlatVRGameHudLook look{};
    FlatVRGameHudPose barPose{};
    if (nl >= max || !g_viewsOk || !hud::NativeHud(piece, &look, &barPose)) return nl;
    const hud::NativePiece& src = piece[hud::kNativePanel];
    if (!src.visible || !src.w || !src.h || !MakeHudPipeline()) return nl;
    HudOut& o = g_hudOut[hud::kNativePanel];
    if (!EnsureHudOut(o, src.w, src.h, "menu panel")) return nl;
    const float cb[12] = {look.encoded ? 1.0f : 0.0f, 0.0f, (float)src.w / (float)src.h, (float)src.w,
                          0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 1.0f, 0.0f, 0.0f};   // PSMain, whole (no split)
    // [render] ui_band_16x9 in force on a canvas taller than 16:9: the game's veil over its whole interface taken out (vr/vr_resolution.h VeilOf) and,
    // in front, only the band shown (below) - the dark backing round the menus gone (Serg, 0.214.1). The square layout (the whole canvas): the veil
    // taken out too with [render] menu_unveil (0.214.4; never cropped - its panels reach anywhere), as the game draws it without.
    // [frontend] the main menu in 3D: laid out as the player's own [render] ui_band_16x9 says, like every menu of ours in the game (forcing the band
    // without a render size left the character list empty; Serg 2026-11-26), and no veil hunted - the main menu lays none, and its own dark art was
    // taken for one and divided out
    const bool frontMenu = campfire::Frontend();
    // ... but a panel of D2RLoader's own (the D2R Rooms window, the cog's) is laid out on the whole picture: then the whole canvas, lowered so the
    // menu's band stays where it was (vrres::BandLowerShare); the laser maps the same canvas (the rooms plugin learns its clicks from the presses)
    // (not with [frontend] band_all: then D2RLoader's panels lay out in the band as well - measured 2026-11-27, its Multiplayer window in its frame)
    const bool frontWhole = frontMenu && gamestate::LoaderPanelOpen() && !vrres::BandForHelpers();
    const uint32_t bandRows = vrres::BandRows({src.w, src.h});
    const bool band = !frontWhole && vrres::UiBandActive() && bandRows && bandRows < src.h;
    const uint32_t unveilRows = frontMenu ? 0u : vrres::UnveilRows({src.w, src.h}, vrres::UiBandActive(), g_cfg.menuUnveil);
    if (!DrawHud(o, src.tex, false, cb, 0, 0, nullptr, unveilRows)) return nl;
    {
        static int told = -1;
        const int now = band ? 2 : unveilRows ? 1 : 0;
        if (told != now) {
            told = now;
            if (band) LogF("vrcam: openxr - the menu's panel in a 16:9 band: the game's veil taken out, in front only the band shown (%ux%u of %ux%u) ([render] ui_band_16x9)",
                           src.w, bandRows, src.w, src.h);
            else LogF("vrcam: openxr - the menu's panel over the whole canvas (%ux%u): %s", src.w, src.h,
                      unveilRows ? "the game's veil taken out ([render] menu_unveil=1)" : "as the game draws it ([render] menu_unveil=0)");
        }
    }
    const double t = UsNow();
    const bool invUp = g_handInvUp.load();   // [openxr] hand_inventory: away from town, the inventory open
    if (invUp) HandCutStep(src);
    else g_btnShown.ok = false;
    const handinv::Box cut = g_cut.box.ok() && g_cut.w == src.w && g_cut.h == src.h ? g_cut.box : handinv::Box{0, 0, (int)src.w, (int)src.h};
    if (invUp && !g_handFront.load() && HangPanelOnHand(src, o, cut, panel)) {   // on the left hand: the inventory window cut out
        P.shownUs = 0.0;   // (back in front - in town, the button, or the key unticked with it open - it is placed ahead afresh)
        g_invHung = InvHung{panel.pose, panel.size, t};   // [hud] map_beside_inventory: the map in that hand goes beside it (HangHud, later this frame)
        layers[nl++] = (const XrCompositionLayerBaseHeader*)&panel;
        FlatShown s{panel.pose, panel.size, true};   // the laser points at it there: its point is the cut's place in the window
        s.crop[0] = (float)cut.x0 / src.w; s.crop[1] = (float)cut.y0 / src.h; s.crop[2] = (float)cut.x1 / src.w; s.crop[3] = (float)cut.y1 / src.h;
        g_flatShown = s;
        g_panelTexW = src.w; g_panelTexH = src.h;
        return HangHandButton(layers, nl, max, panel, true);   // (no pointer quad: the laser's dot is the pointer on the cut)
    }
    const bool fresh = !(P.shownUs > 0.0) || t - P.shownUs > 500000.0;   // came up now: placed ahead
    const float yawNow = YawOf(g_views[0].pose.orientation);
    // [openxr] panel_grab (vr/panel_grab.h): carried by a grip (PanelGrabStep set the spot), put somewhere this opening, or opened at the place
    // kept from the last grab - hung there, turned to the eyes. A fresh opening (or a recentre) starts from the kept place when it is in view.
    if (g_cfg.panelGrab && viewgate::F4()) {
        static double spotOffSince = 0.0;
        static uint32_t told = 0;
        const XrVector3f& ea = g_views[0].pose.position, &eb = g_views[1].pose.position;
        const panelgrab::V3 eyes{0.5f * (ea.x + eb.x), 0.5f * (ea.y + eb.y), 0.5f * (ea.z + eb.z)};
        const panelgrab::Kept& k = g_cfg.panelKept;
        auto fromKept = [&](const char* why) {
            g_panelSpot = panelgrab::Panel{};
            if (panelgrab::InView(k)) {
                g_panelSpot = panelgrab::PlaceKept(eyes, yawNow, k);
                if (++told <= 40) LogF("vrcam: openxr - panel grab: the menu's panel %s at its kept place, %.2f m out, %.0f deg to the side, %+.2f m from the eyes ([openxr] panel_grab; %u)",
                                       why, k.distM, k.sideRad * 57.2957795f, k.upM, told);
            } else if (k.ok && k.distM > 0.0f && ++told <= 40) {
                LogF("vrcam: openxr - panel grab: the kept place (%.2f m, %.0f deg, %+.2f m) is out of view - the menu's panel %s in front as without the key (%u)",
                     k.distM, k.sideRad * 57.2957795f, k.upM, why, told);
            }
        };
        if (g_pgrab.Carrying()) {
            spotOffSince = 0.0;
        } else if (fresh || g_panelSpotAgain) {
            fromKept(fresh ? "opens" : "placed again (recentre)");
            spotOffSince = 0.0;
        } else if (g_panelSpot.ok) {   // brought round as the panel in front is: more than 60 deg off the gaze for a second
            const float offS = panelgrab::Wrap(yawNow - panelgrab::YawTo(eyes, g_panelSpot.at));
            if (fabsf(offS) <= 1.05f) spotOffSince = 0.0;
            else if (spotOffSince <= 0.0) spotOffSince = t;
            else if (t - spotOffSince > 1e6) { fromKept("brought round in front of the gaze"); spotOffSince = 0.0; P.anchored = false; }
        }
        g_panelSpotAgain = false;
    } else if (!g_pgrab.Carrying()) {
        g_panelSpot = panelgrab::Panel{};   // (the key unticked: HangPanel's own place again)
    }
    const bool atSpot = !frontMenu && g_cfg.panelGrab && viewgate::F4() && g_panelSpot.ok;
    float off = yawNow - P.yaw;
    off = atan2f(sinf(off), cosf(off));
    bool anchor = fresh || !P.anchored || !g_anchorReady;   // ([openxr] menus_wait_tracking: held to the gaze until the head is tracked)
    // [frontend]: the panel stands between you and the hero - placed once as the scene faces you toward its hero (campfire::FaceGen: the
    // arrival, and the title screen's camera turning to character select's), never brought round nor moved while the menu is up (Serg
    // 2026-11-26: "не перескакивало пусть всегда стоит между зрителем и персонажем")
    static uint32_t frontFaced = ~0u;
    if (frontMenu) {
        const uint32_t gen = campfire::FaceGen();
        if (!g_anchorReady) anchor = true;   // (the head not tracked yet: held to the gaze, as every menu; placed for good once it is)
        else {
            anchor = gen != frontFaced || !P.anchored;
            if (anchor) frontFaced = gen;
        }
    }
    if (!frontMenu && !anchor && fabsf(off) > 1.05f && !atSpot) {
        if (P.offSince <= 0.0) P.offSince = t;
        else if (t - P.offSince > 1e6) { anchor = true; Log("vrcam: openxr - the menu's panel brought round in front of the gaze"); }
    } else {
        P.offSince = 0.0;
    }
    if (anchor) {
        P.anchored = true;
        P.offSince = 0.0;
        P.yaw = yawNow;
        const XrVector3f& a = g_views[0].pose.position, &b = g_views[1].pose.position;
        P.pos = {0.5f * (a.x + b.x), 0.5f * (a.y + b.y), 0.5f * (a.z + b.z)};
    }
    P.shownUs = t;
    const XrQuaternionf q = Yaw(P.yaw);
    const XrVector3f ahead = Rot(q, {0.0f, 0.0f, -FlatDistance(fresh)});
    panel = {XR_TYPE_COMPOSITION_LAYER_QUAD};
    panel.layerFlags = XR_COMPOSITION_LAYER_BLEND_TEXTURE_SOURCE_ALPHA_BIT;   // premultiplied: the world through what the menu leaves
    panel.space = g_space;
    panel.eyeVisibility = XR_EYE_VISIBILITY_BOTH;
    panel.subImage.swapchain = o.sc;
    panel.subImage.imageRect = {{0, 0}, {(int32_t)src.w, (int32_t)src.h}};
    panel.pose.orientation = q;
    panel.pose.position = Plus(P.pos, ahead);
    panel.size = {g_cfg.quadWidthM, g_cfg.quadWidthM * (float)src.h / (float)src.w};
    if (frontWhole && vrres::UiBandActive())   // [frontend] a D2RLoader panel: the whole canvas, its top band where the band stood
        panel.pose.position = Plus(panel.pose.position, Rot(q, {0.0f, -panel.size.height * vrres::BandLowerShare({src.w, src.h}), 0.0f}));
    if (atSpot) {   // [openxr] panel_grab: at its spot, turned to the eyes; nearer than all of it in sight, its size in view kept (narrower)
        const XrVector3f& ea = g_views[0].pose.position, &eb = g_views[1].pose.position;
        const panelgrab::V3 eyes{0.5f * (ea.x + eb.x), 0.5f * (ea.y + eb.y), 0.5f * (ea.z + eb.z)};
        const menuzoom::Limits l = PanelLimits();
        const float w = panelgrab::WidthAt(panelgrab::Len(panelgrab::Sub(g_panelSpot.at, eyes)), g_cfg.quadWidthM, l.derived ? l.nearM : 0.0f);
        panel.pose.orientation = FromAxes(XV(g_panelSpot.right), XV(g_panelSpot.up), XV(g_panelSpot.front));
        panel.pose.position = XV(g_panelSpot.at);
        panel.size = {w, w * (float)src.h / (float)src.w};
    }
    // [render] ui_band_16x9: the interface fills only the 16:9 band at the canvas's top - only that band shown, centred where the whole canvas's centre
    // would be (as the whole canvas lowered by d2r-pcvr's UpperBandOffset put it, vrres::BandLowerShare): nothing below it, no dark backing (0.214.2).
    // The laser takes the same quad and its crop (g_flatShown), so its point on the band is unchanged; past the band it points at nothing.
    FlatShown shown{panel.pose, panel.size, true};
    if (band) {
        panel.subImage.imageRect = {{0, 0}, {(int32_t)src.w, (int32_t)bandRows}};
        panel.size.height = panel.size.width * (float)bandRows / (float)src.w;
        shown.size = panel.size;
        shown.crop[3] = (float)bandRows / (float)src.h;
    }
    layers[nl++] = (const XrCompositionLayerBaseHeader*)&panel;
    g_flatShown = shown;                                     // where the next frame's laser points
    g_panelTexW = src.w; g_panelTexH = src.h;                // ... and how readable it is nearer / farther ([openxr] menu_zoom)
    if (nl < max && PointerQuad(panel, &pointer, shown.crop)) layers[nl++] = (const XrCompositionLayerBaseHeader*)&pointer;
    if (!P.told) {
        P.told = true;
        LogF("vrcam: openxr - a menu as a panel in front, the world in stereo behind it: %ux%u, %.2f m wide at %.2f m ([openxr] menu_3d)",
             src.w, src.h, panel.size.width, FlatDistance(false));
    }
    if (invUp) nl = HangHandButton(layers, nl, max, panel, false);   // [openxr] hand_inventory: in front by the button - the button back to the hand
    nl = HangBandIcons(layers, nl, max, panel, src.w, src.h);   // [render] ui_band_corner_icons: the square and the 16:9 icon over its top right corner
    return nl;
}

// Which of a frame's layers a slot is, for the log: 0 projection, 1 the flat picture or a menu's panel,
// 2 the pointer, 3 the beam, 4 the dot, 5.. the toolbar and the map, 8.. the gesture zones, then the gesture runes' pictures and trails.
constexpr int kLayerSlotZone0 = 8, kLayerSlotRune0 = kLayerSlotZone0 + (int)kZonesMax, kLayerSlots = kLayerSlotRune0 + (int)kRuneLayers + 1;
const char* LayerSlotName(int slot, bool pair, char* b, size_t cap) {
    static const char* const fixed[kLayerSlotZone0] = {"projection layer", "flat picture", "mouse pointer", "laser beam", "laser dot", "toolbar", "map", "interface"};
    if (slot < 0 || slot >= kLayerSlots - 1) return "layer";
    if (slot >= kLayerSlotRune0) { const int k = slot - kLayerSlotRune0; snprintf(b, cap, "gesture rune %s %d", k < (int)runes::kMax ? "picture" : "trail", k % (int)runes::kMax); return b; }
    if (slot >= kLayerSlotZone0) { snprintf(b, cap, "gesture zone %d", slot - kLayerSlotZone0); return b; }
    return slot == 1 && pair ? "menu panel" : fixed[slot];
}

// -- [headset_shot]: this frame's layers as submitted, read back (vr/headset_shot.h) -----------------------------------------------------
// A layer's image: its swapchain's last image (NoteShotImage), from the chain's own list (the eyes', the flat picture's) or listed as a panel's
// maker lists it (below the frame-generation bridge, vr/frame_gen_lib.h). *fmt the swapchain's format where known (0: the texture's own).
ID3D12Resource* ShotTexture(XrSwapchain sc, int64_t* fmt) {
    *fmt = 0;
    uint32_t idx = UINT32_MAX;
    for (const ShotImage& s : g_shotImg) if (sc && s.sc == sc) { idx = s.idx; break; }
    if (idx == UINT32_MAX) return nullptr;
    for (const Chain* c : {&g_eyeChain[0], &g_eyeChain[1], &g_quadChain})
        if (c->sc == sc) { *fmt = c->fmt; return idx < c->img.size() ? c->img[idx].texture : nullptr; }
    uint32_t n = 0;
    if (XR_FAILED(framegenlib::PanelImages(sc, 0, &n, nullptr)) || idx >= n) return nullptr;
    std::vector<XrSwapchainImageD3D12KHR> img(n, {XR_TYPE_SWAPCHAIN_IMAGE_D3D12_KHR});
    if (XR_FAILED(framegenlib::PanelImages(sc, n, &n, (XrSwapchainImageBaseHeader*)img.data())) || idx >= n) return nullptr;
    return img[idx].texture;
}
// Every layer's picture offered (each eye's projection image as its imageRect gives it: "left", "right"; F1's window a quad per eye: the same;
// the flat picture: "flat"; any other quad "layer<n>_<name>"), and the frame described for the shot's text. On the draw thread, under g_lock,
// right before xrEndFrame: the copies run on the game's queue after the images were drawn and before anything the runtime does with them.
void ShotFrame(const XrCompositionLayerBaseHeader* const* layers, uint32_t nl, const std::vector<std::string>& names, bool turns, float bright) {
    const float k = 57.29578f;
    std::string t;
    char b[640];
    auto add = [&](const char* fmt, ...) {
        va_list a;
        va_start(a, fmt);
        vsnprintf(b, sizeof b, fmt, a);
        va_end(a);
        t += b;
    };
    auto poseText = [](const XrPosef& p, char* out, size_t cap) {
        snprintf(out, cap, "at %.4f %.4f %.4f m, turn %.4f %.4f %.4f %.4f (x y z w)", p.position.x, p.position.y, p.position.z, p.orientation.x,
                 p.orientation.y, p.orientation.z, p.orientation.w);
        return out;
    };
    auto gapMm = [](const XrPosef& a, const XrPosef& c) {
        const float dx = a.position.x - c.position.x, dy = a.position.y - c.position.y, dz = a.position.z - c.position.z;
        return sqrtf(dx * dx + dy * dy + dz * dz) * 1000.0f;
    };
    const char* mode = g_pairMode == kViewsWindow ? "F1's window in the room (views_3d)" : g_pairMode == kViewsRoom ? "F3's room (views_3d)" : "the head's camera";
    add("Path: native OpenXR - runtime %s, headset %s, at most %u layers a frame, the headset's frame every %.2f ms\n", g_runtimeName[0] ? g_runtimeName : "?",
        g_systemName[0] ? g_systemName : "?", g_maxLayers, g_fs.predictedDisplayPeriod / 1e6);
    add("Settings in force: [openxr] runtime_fov %d%s, symmetric_fov %d, fov_crop %d, fov_override %d (centred %d), canted_eyes %d, ipd_auto %d (ipd_mm %.1f); "
        "[stereo] eyes by turns %d, turn_warp %d; [headset_shot] grid %d, video recording now %d\n",
        g_cfg.runtimeFovMode, RuntimeFovNow() ? "" : " (not in force: the frame-generation bridge)", g_cfg.symmetric ? 1 : 0, g_cfg.fovCrop ? 1 : 0,
        g_cfg.fovOverride ? 1 : 0, HandCentredNow() ? 1 : 0, g_cfg.cantedEyes ? 1 : 0, g_cfg.ipdAuto ? 1 : 0, g_cfg.ipdManualM * 1000.0f, g_cfg.byTurns ? 1 : 0,
        g_cfg.turnWarp ? 1 : 0, headgrid::On() ? 1 : 0, headclip::Wanted() ? 1 : 0);
    if (g_kind == kPair)
        add("The eyes this frame: left %s%s, right %s%s; each eye's picture %ux%u of the game's %ux%u\n",
            g_copied[0] ? "drawn" : "its last picture", g_cropped[0] ? " (runtime_fov's box)" : "", g_copied[1] ? "drawn" : "its last picture",
            g_cropped[1] ? " (runtime_fov's box)" : "", g_eyeChain[0].w, g_eyeChain[0].h, g_eyeChain[0].pw, g_eyeChain[0].ph);
    if (g_kind == kPair)
        add("This frame: a STEREO PAIR drawn as %s - %s\n", mode,
            turns ? "eyes by turns: one eye drawn this frame, the other handed in with its last picture" : "both eyes drawn this frame");
    else
        add("This frame: the FLAT PICTURE (not a stereo pair: a menu, a load or the flat fallback) - one quad in front, the same for both eyes\n");
    if (g_viewsOk) {
        char p0[160], p1[160];
        add("The runtime's views (xrLocateViews)%s:\n", g_posHeld ? " - no position from the runtime this frame: the head held where it was" : "");
        for (int e = 0; e < 2; ++e) {
            const XrView& v = g_shotViews[e];
            add("  %s eye %s, fov %.2f %.2f %.2f %.2f deg (left right up down)\n", e ? "right" : "left", poseText(v.pose, e ? p1 : p0, 160),
                v.fov.angleLeft * k, v.fov.angleRight * k, v.fov.angleUp * k, v.fov.angleDown * k);
        }
        add("  eye distance (IPD): the runtime's %.1f mm; drawn with %.1f mm - %s\n", gapMm(g_shotViews[0].pose, g_shotViews[1].pose), g_shotIpdM * 1000.0f,
            g_shotIpdWhy);
    } else {
        add("The runtime's views: not located this frame\n");
    }
    add("Colour scale (brightness): %.2f\n", bright);
    add("Layers handed to xrEndFrame: %u (back to front)\n", nl);
    for (uint32_t i = 0; i < nl; ++i) {
        const XrCompositionLayerBaseHeader* l = layers[i];
        const char* name = i < names.size() ? names[i].c_str() : "layer";
        auto offer = [&](XrSwapchain sc, const XrRect2Di& r, const char* part, bool opaque, const char* who) {
            int64_t fmt = 0;
            ID3D12Resource* tex = ShotTexture(sc, &fmt);
            const D3D12_RESOURCE_DESC d = tex ? tex->GetDesc() : D3D12_RESOURCE_DESC{};
            add("    %s: swapchain %llux%u %s, the part x %d y %d %dx%d -> %s\n", who, (unsigned long long)d.Width, d.Height,
                FormatName(fmt ? fmt : (int64_t)d.Format), r.offset.x, r.offset.y, r.extent.width, r.extent.height,
                tex ? part : "its image not found (not read)");
            if (!tex) return;
            headshot::Picture p;
            p.tex = tex;
            p.state = D3D12_RESOURCE_STATE_RENDER_TARGET;   // (a released colour image, as the runtime takes it)
            p.x = (uint32_t)std::max(0, r.offset.x);
            p.y = (uint32_t)std::max(0, r.offset.y);
            p.w = (uint32_t)std::max(0, r.extent.width);
            p.h = (uint32_t)std::max(0, r.extent.height);
            p.format = (DXGI_FORMAT)(fmt ? fmt : (int64_t)d.Format);
            p.part = part;
            p.opaque = opaque;
            headshot::Offer(g_dev, g_queue, p);
        };
        if (l->type == XR_TYPE_COMPOSITION_LAYER_PROJECTION) {
            const XrCompositionLayerProjection& pr = *(const XrCompositionLayerProjection*)l;
            add("  %u: %s, %u views, flags 0x%llx\n", i, name, pr.viewCount, (unsigned long long)pr.layerFlags);
            for (uint32_t v = 0; v < pr.viewCount && v < 2 && pr.views; ++v) {
                const XrCompositionLayerProjectionView& pv = pr.views[v];
                char ps[160];
                add("    %s view %s, fov %.2f %.2f %.2f %.2f deg\n", v ? "right" : "left", poseText(pv.pose, ps, sizeof ps), pv.fov.angleLeft * k,
                    pv.fov.angleRight * k, pv.fov.angleUp * k, pv.fov.angleDown * k);
                offer(pv.subImage.swapchain, pv.subImage.imageRect, v ? "right" : "left", true, v ? "right image" : "left image");
            }
            if (pr.viewCount == 2 && pr.views)
                add("    the eyes submitted %.1f mm apart%s\n", gapMm(pr.views[0].pose, pr.views[1].pose),
                    pr.views[0].subImage.swapchain == pr.views[1].subImage.swapchain ? " - ONE SWAPCHAIN FOR BOTH EYES" : "");
        } else if (l->type == XR_TYPE_COMPOSITION_LAYER_QUAD) {
            const XrCompositionLayerQuad& q = *(const XrCompositionLayerQuad*)l;
            char ps[160], part[64];
            const char* eyes = q.eyeVisibility == XR_EYE_VISIBILITY_LEFT ? "left eye only" : q.eyeVisibility == XR_EYE_VISIBILITY_RIGHT ? "right eye only" : "both eyes";
            add("  %u: %s, quad %.3f x %.3f m %s, %s, flags 0x%llx\n", i, name, q.size.width, q.size.height, poseText(q.pose, ps, sizeof ps), eyes,
                (unsigned long long)q.layerFlags);
            if (g_kind == kPair && g_pairMode == kViewsWindow && q.eyeVisibility != XR_EYE_VISIBILITY_BOTH && i < 2)
                snprintf(part, sizeof part, "%s", q.eyeVisibility == XR_EYE_VISIBILITY_LEFT ? "left" : "right");   // F1 in 3D: each eye's picture on the window
            else if (g_kind == kMono && i == 0)
                snprintf(part, sizeof part, "flat");
            else
                snprintf(part, sizeof part, "layer%u_%s", i, name);
            offer(q.subImage.swapchain, q.subImage.imageRect, part, i == 0, "image");
        } else {
            add("  %u: %s, a layer of type %d (not read)\n", i, name, (int)l->type);
        }
    }
    headshot::FrameDone(t);
}
// [headset_shot] video (vr/headset_clip.h): this frame's main picture into the clip - each eye's projection image (its imageRect), F1's
// window (a quad per eye), or the flat picture into both halves. The panels are not in it (the screenshot has them). As ShotFrame: before xrEndFrame.
void ClipFrame(const XrCompositionLayerBaseHeader* const* layers, uint32_t nl, bool turns) {
    const char* kind = "none";
    for (uint32_t i = 0; i < nl; ++i) {
        const XrCompositionLayerBaseHeader* l = layers[i];
        int64_t fmt = 0;
        if (l->type == XR_TYPE_COMPOSITION_LAYER_PROJECTION) {
            const XrCompositionLayerProjection& pr = *(const XrCompositionLayerProjection*)l;
            for (uint32_t v = 0; v < pr.viewCount && v < 2 && pr.views; ++v) {
                const XrRect2Di& r = pr.views[v].subImage.imageRect;
                if (ID3D12Resource* tex = ShotTexture(pr.views[v].subImage.swapchain, &fmt))
                    headclip::Eye(g_queue, tex, D3D12_RESOURCE_STATE_RENDER_TARGET, (uint32_t)std::max(0, r.offset.x), (uint32_t)std::max(0, r.offset.y),
                                  (uint32_t)std::max(0, r.extent.width), (uint32_t)std::max(0, r.extent.height), (int)v);
            }
            kind = turns ? "turns" : "pair";
            break;
        }
        if (l->type != XR_TYPE_COMPOSITION_LAYER_QUAD || i > 1) break;   // (the main picture is the first layer, or F1's first two)
        const XrCompositionLayerQuad& q = *(const XrCompositionLayerQuad*)l;
        const int half = q.eyeVisibility == XR_EYE_VISIBILITY_LEFT ? 0 : q.eyeVisibility == XR_EYE_VISIBILITY_RIGHT ? 1 : 2;
        const XrRect2Di& r = q.subImage.imageRect;
        if (ID3D12Resource* tex = ShotTexture(q.subImage.swapchain, &fmt))
            headclip::Eye(g_queue, tex, D3D12_RESOURCE_STATE_RENDER_TARGET, (uint32_t)std::max(0, r.offset.x), (uint32_t)std::max(0, r.offset.y),
                          (uint32_t)std::max(0, r.extent.width), (uint32_t)std::max(0, r.extent.height), half);
        kind = half == 2 ? "flat" : "window";
        if (half == 2) break;
    }
    headclip::FrameDone(kind);
}

// [render] monitor_panels (vr/monitor_layers.h): this frame's quads, for the monitor's picture - each one's image (its swapchain's last, as
// ShotFrame reads it), where it hangs, its size, its eyes and its own fade; and each eye's view as its picture was drawn: the projection
// view's pose, the fov of the whole back buffer (from the submitted image rect's: runtime_fov's box or part). F1's window (a quad per eye)
// and the flat picture have no eye view: nothing noted, the monitor as before. As ShotFrame: right before xrEndFrame, on the draw thread.
void NoteMonitorLayers(const XrCompositionLayerBaseHeader* const* layers, uint32_t nl, float bright, const void* brightScale,
                       const char* (*nameOf)(const XrCompositionLayerBaseHeader*, char*, size_t, void*), void* ctx) {
    static monitorlayers::Frame f;   // (big: kept off the stack)
    f = monitorlayers::Frame{};
    f.queue = g_queue;
    uint32_t first = nl;   // the quads over the eyes' pictures: after the projection layer
    XrSpace eyeSpace = XR_NULL_HANDLE;   // the space the eyes' views are in
    for (uint32_t i = 0; i < nl; ++i) {
        if (layers[i]->type != XR_TYPE_COMPOSITION_LAYER_PROJECTION) continue;
        const XrCompositionLayerProjection& pr = *(const XrCompositionLayerProjection*)layers[i];
        eyeSpace = pr.space;
        for (uint32_t e = 0; e < pr.viewCount && e < 2 && pr.views; ++e) {
            const XrCompositionLayerProjectionView& v = pr.views[e];
            const Chain& c = g_eyeChain[e];
            if (v.subImage.swapchain != c.sc || !c.pw || !c.ph) continue;
            const XrRect2Di& r = v.subImage.imageRect;
            const monitorlayers::Tan sub{tanf(v.fov.angleLeft), tanf(v.fov.angleRight), tanf(v.fov.angleUp), tanf(v.fov.angleDown)};
            f.tan[e] = monitorlayers::WholePicture(sub, r.offset.x + (int)c.sx, r.offset.y + (int)c.sy, r.extent.width, r.extent.height, (int)c.pw, (int)c.ph);
            f.eye[e] = {{v.pose.position.x, v.pose.position.y, v.pose.position.z}, {v.pose.orientation.x, v.pose.orientation.y, v.pose.orientation.z, v.pose.orientation.w}};
            f.eyeOk[e] = true;
        }
        first = i + 1;
        break;
    }
    // A quad hung in another space (the room's - the stage: the toolbar, the map's orb, the monster's bar, the notice card) is put into the
    // eyes' space as the runtime does for the headset (monitorlayers::InSpace): taken as it was, the map's orb in the hand was drawn on
    // the monitor ~1.1 m over the eyes and turned by the local space's recentre (0.201.2). Each space located once a frame; one that
    // cannot be located now leaves its quads off the monitor this frame rather than in the wrong place.
    struct Located { XrSpace space; bool ok; monitorlayers::Pose pose; };
    Located located[4] = {};
    int nLocated = 0;
    auto spaceInEyes = [&](XrSpace s, monitorlayers::Pose* out) {
        for (int k = 0; k < nLocated; ++k)
            if (located[k].space == s) { *out = located[k].pose; return located[k].ok; }
        XrSpaceLocation l{XR_TYPE_SPACE_LOCATION};
        const XrSpaceLocationFlags need = XR_SPACE_LOCATION_POSITION_VALID_BIT | XR_SPACE_LOCATION_ORIENTATION_VALID_BIT;
        const bool ok = XR_SUCCEEDED(xrLocateSpace(s, eyeSpace, g_fs.predictedDisplayTime, &l)) && (l.locationFlags & need) == need;
        const monitorlayers::Pose p{{l.pose.position.x, l.pose.position.y, l.pose.position.z},
                                    {l.pose.orientation.x, l.pose.orientation.y, l.pose.orientation.z, l.pose.orientation.w}};
        if (nLocated < 4) located[nLocated++] = {s, ok, p};
        static uint32_t toldMissing = 0;
        if (!ok && toldMissing++ < 3) Log("vrcam: monitor panels - a panel's space could not be located in the eyes' this frame: its panels left off the monitor");
        *out = p;
        return ok;
    };
    for (uint32_t i = first; i < nl && f.n < monitorlayers::kMaxQuads; ++i) {
        if (layers[i]->type != XR_TYPE_COMPOSITION_LAYER_QUAD) continue;
        const XrCompositionLayerQuad& q = *(const XrCompositionLayerQuad*)layers[i];
        monitorlayers::Pose inEyes{};
        const bool other = eyeSpace && q.space && q.space != eyeSpace;
        if (other && !spaceInEyes(q.space, &inEyes)) continue;
        monitorlayers::Quad& m = f.quad[f.n];
        int64_t fmt = 0;
        m.tex = ShotTexture(q.subImage.swapchain, &fmt);
        m.format = (int)fmt;
        const D3D12_RESOURCE_DESC d = m.tex ? m.tex->GetDesc() : D3D12_RESOURCE_DESC{};
        const XrRect2Di& r = q.subImage.imageRect;
        if (d.Width && d.Height) {
            m.u0 = (float)r.offset.x / (float)d.Width;
            m.v0 = (float)r.offset.y / (float)d.Height;
            m.u1 = (float)(r.offset.x + r.extent.width) / (float)d.Width;
            m.v1 = (float)(r.offset.y + r.extent.height) / (float)d.Height;
        }
        m.pose = {{q.pose.position.x, q.pose.position.y, q.pose.position.z}, {q.pose.orientation.x, q.pose.orientation.y, q.pose.orientation.z, q.pose.orientation.w}};
        if (other) m.pose = monitorlayers::InSpace(inEyes, m.pose);
        m.width = q.size.width;
        m.height = q.size.height;
        m.eyes = q.eyeVisibility == XR_EYE_VISIBILITY_LEFT ? 1 : q.eyeVisibility == XR_EYE_VISIBILITY_RIGHT ? 2 : 0;
        m.blend = (q.layerFlags & XR_COMPOSITION_LAYER_BLEND_TEXTURE_SOURCE_ALPHA_BIT) != 0;
        m.unpremultiplied = (q.layerFlags & XR_COMPOSITION_LAYER_UNPREMULTIPLIED_ALPHA_BIT) != 0;
        const XrCompositionLayerColorScaleBiasKHR* sb = (const XrCompositionLayerColorScaleBiasKHR*)q.next;
        if (sb && sb->type == XR_TYPE_COMPOSITION_LAYER_COLOR_SCALE_BIAS_KHR && sb != brightScale) {   // a fade of its own (the brightness alone: none on the monitor)
            const float k[4] = {sb->colorScale.r, sb->colorScale.g, sb->colorScale.b, sb->colorScale.a};
            monitorlayers::ScaleWithoutBrightness(k, bright, m.scale);
        }
        nameOf(layers[i], m.name, sizeof m.name, ctx);
        ++f.n;
    }
    monitorlayers::Note(f);
}

// -- the T-pose measurement's prompt (vr/calibration.cpp, calibration_panel.cpp) -----------------------------------------
// A panel hung before the face, level, turning with the head's yaw only: the steps and what to do now, painted when the message
// changes into ONE swapchain (g_calibAtlas: the panel, and under it a strip of the fill's green), with that green laid on its bar's
// track as wide as the hold has come. Only while a measurement is under way; its swapchain goes with it. Until 0.192 each message had a
// static swapchain of its own, all kept until the measurement ended (up to 23 - SteamVR gives a session 16: vr/chain_count.h). The text
// is a quad of ours, not a BodyWalk menu and not the game's: the measurement needs nothing but the headset and the controllers.
constexpr uint32_t kCalibFillH = 8;   // the green strip under the panel; the fill shows 4 x 4 from its middle
QuadAtlas g_calibAtlas;
std::vector<uint32_t> g_calibPx;
int g_calibPainted = -1, g_calibUp = -1;   // the message painted into g_calibPx, and the one the swapchain holds
ULONGLONG g_calibRetryAt = 0;
XrCompositionLayerQuad g_calibLayer[2];

// now: the session's end (the game's queue was waited for); otherwise to the reaper (chain_reaper.h), not destroyed in this present
void DropCalibration(bool now) {
    if (now) QuadAtlasDestroy(g_calibAtlas);
    else QuadAtlasRetire(g_calibAtlas, "calibration");
    g_calibPx.clear();
    g_calibPx.shrink_to_fit();
    g_calibPainted = g_calibUp = -1;
    g_calibRetryAt = 0;
}

// Message i in the swapchain: true once it is there.
bool CalibImageUp(int i) {
    if (g_calibUp == i && g_calibAtlas.shown) return true;
    const ULONGLONG now = GetTickCount64();
    if (now < g_calibRetryAt) return false;
    const uint32_t w = calib::kPanelW, h = calib::kPanelH + kCalibFillH;
    if (g_calibPainted != i) {
        g_calibPx.assign((size_t)w * h, 0xFF000000u | (100u << 16) | (215u << 8) | 60u);   // the fill: opaque green
        if (!calib::PaintPanel(i, g_calibPx.data())) {
            g_calibRetryAt = now + 30000;
            LogF("vrcam: openxr - the measurement's panel %d could not be painted", i);
            return false;
        }
        g_calibPainted = i;
    }
    if (!QuadAtlasUpload(g_calibAtlas, w, h, g_calibPx, "calibration", chaincount::kCalibration)) return false;   // (its wait ran out, a copy still runs: next frame)
    g_calibUp = i;
    return true;
}

uint32_t HangCalibration(const XrCompositionLayerBaseHeader** layers, uint32_t nl, uint32_t max) {
    const calib::Panel p = calib::PanelNow();
    if (!p.show) {
        if (g_calibAtlas.sc || g_calibPainted >= 0) DropCalibration(false);
        return nl;
    }
    const D2RVR_XrPose& head = g_inNow.head;
    if (nl + 2 > max || head.valid != 1 || !g_actionsOk || !CalibImageUp(p.image)) return nl;
    const XrQuaternionf face = Yaw(YawOf(Q4(head.rot)));
    const XrVector3f at = Plus(P3(head.pos), Rot(face, {0.0f, -0.04f, -calib::kPanelDistanceM}));
    const float wM = calib::kPanelWidthM, hM = wM * (float)calib::kPanelH / (float)calib::kPanelW, pxM = wM / (float)calib::kPanelW;
    XrCompositionLayerQuad& q = g_calibLayer[0];
    q = {XR_TYPE_COMPOSITION_LAYER_QUAD};
    q.layerFlags = XR_COMPOSITION_LAYER_BLEND_TEXTURE_SOURCE_ALPHA_BIT;   // premultiplied
    q.space = g_roomSpace ? g_roomSpace : g_space;   // where the head was located
    q.eyeVisibility = XR_EYE_VISIBILITY_BOTH;
    q.subImage.swapchain = g_calibAtlas.sc;
    q.subImage.imageRect = {{0, 0}, {(int32_t)calib::kPanelW, (int32_t)calib::kPanelH}};
    q.pose = {face, at};
    q.size = {wM, hM};
    layers[nl++] = (const XrCompositionLayerBaseHeader*)&q;
    // the bar: its fill from the track's left end, a few pixels in from the track's edge
    const float full = (float)calib::kTrackW - 6.0f, width = std::clamp(p.progress, 0.0f, 1.0f) * full;
    if (width >= 2.0f) {
        XrCompositionLayerQuad& b = g_calibLayer[1];
        b = q;
        b.subImage.imageRect = {{0, (int32_t)calib::kPanelH + 2}, {4, 4}};   // (the green strip's middle: green all round it)
        const float cx = ((float)calib::kTrackX + 3.0f + 0.5f * width) - 0.5f * (float)calib::kPanelW;
        const float cy = 0.5f * (float)calib::kPanelH - ((float)calib::kTrackY + 0.5f * (float)calib::kTrackH);
        b.pose.position = Plus(at, Rot(face, {cx * pxM, cy * pxM, 0.0f}));
        b.size = {width * pxM, ((float)calib::kTrackH - 6.0f) * pxM};
        layers[nl++] = (const XrCompositionLayerBaseHeader*)&b;
    }
    return nl;
}

// The pictures shown now and then - the quest notice's card, the big map turned, the settings panel, the skill wheel, the hand vitals and
// the wrist status - give their swapchain back once unused for kIdleFreeMs (to the reaper: chain_reaper.h), and make one again when shown next:
// SteamVR gives a session 16 (vr/chain_count.h), and each was kept to the session's end once shown. Before this frame's layers: none of
// these is named by one. The pictures the painters handed over are kept and uploaded again. (Not the flat picture: a refused make of it is
// taken for a render size the runtime refuses - vrres::SwapchainMade - and the size falls back.)
constexpr ULONGLONG kIdleFreeMs = 10000;
// [openxr] prewarm (vr/prewarm.h: the 2026-11-25 hitches of the waypoint panel's, the big map's and the quest notice's swapchains made on first use):
// the menu panel's swapchain made at the picture's size on a loading screen or in the game's own resize, the notice card's on a loading screen once
// its size is known; one a frame. The panel's size is the game's interface canvas = its picture (the flat chain's whole size); a canvas of another
// size (rare) is made again at first use, as before.
prewarm::Plan g_prewarmPlan;
void PrewarmChains() {
    if (!g_prewarm.load() || g_hudBuild.load(std::memory_order_acquire) == 1 || !g_session || gpufault::Removed()) return;
    const ULONGLONG now = GetTickCount64();
    HudOut& panel = g_hudOut[hud::kNativePanel];
    hud::NativePiece notice;
    prewarm::In in;
    in.now = now;
    in.pw = g_quadChain.pw;
    in.ph = g_quadChain.ph;
    in.loading = !vrc::g_inWorld.load();
    in.panelMade = panel.sc != XR_NULL_HANDLE;
    in.panelW = panel.w;
    in.panelH = panel.h;
    in.panelUsedAt = panel.usedAt;
    in.noticeMade = g_noticeOut.sc != XR_NULL_HANDLE;
    if (!in.noticeMade && in.loading && hud::NoticePiece(&notice, nullptr)) { in.noticeW = notice.w; in.noticeH = notice.h; }
    const prewarm::Make make = g_prewarmPlan.Step(in);
    if (make == prewarm::Make::None || !MakeHudPipeline()) return;
    static int told = 0;
    const double t0 = UsNow();
    const bool loading = in.loading;
    const uint32_t pw = in.pw, ph = in.ph;
    if (make == prewarm::Make::Panel) {
        if (EnsureHudOut(panel, pw, ph, "menu panel") && told++ < 6)
            LogF("vrcam: openxr - the menu panel's swapchain %ux%u made ahead (%s, %.0f ms; [openxr] prewarm): the first menu opens without it",
                 pw, ph, loading ? "a loading screen" : "in the game's own resize", (UsNow() - t0) / 1000.0);
        return;   // (one a frame)
    }
    if (!EnsureHudOut(g_noticeOut, notice.w, notice.h, "quest / level-up notice")) return;
    g_noticeOut.usedAt = now;   // (FreeIdle counts its idle time from here)
    if (told++ < 6) {
        LogF("vrcam: openxr - the quest / level-up notice's swapchain %ux%u made ahead (a loading screen, %.0f ms; [openxr] prewarm)", notice.w, notice.h,
             (UsNow() - t0) / 1000.0);
    }
}

void FreeIdle() {
    const ULONGLONG now = GetTickCount64();
    auto idle = [&](ULONGLONG usedAt) { return now - usedAt > kIdleFreeMs; };
    // [openxr] prewarm: the notice card's and the turned big map's are kept while our swapchains are few (each was made again at every notice: 7
    // times in one session, 70-110 ms each); SteamVR's 16 a session stays the reason they go when there are many (prewarm::kKeepUnder)
    const bool keepShown = prewarm::KeepShown(g_prewarm.load(), g_chains.Live());
    for (HudOut* o : {&g_noticeOut, &g_bigTurnOut})
        if (o->sc && idle(o->usedAt) && !keepShown) ReleaseHudOut(*o);
    if (g_film3d.sc && idle(g_film3d.usedAt)) ReleaseHudOut(g_film3d);   // ([cinema] video_3d: the film's eye pair goes when idle, never kept)
    {   // [openxr] hands_over_panels: only while the skill panel is up on its Gestures tab - as it closes its two swapchains go back at once and the
        // pass's pipeline and descriptors once the GPU is past its last list; elsewhere nothing of it exists (vr/near_overlay.h)
        const bool want = NearOverlayWanted();
        static bool was = false;
        if (want != was) {
            was = want;
            LogF("vrcam: openxr - hands over the Gestures tab: %s", want ? "started - the tab is up: what is nearer than the window (the hands, the weapon) is drawn over "
                                                                            "it; one small pass a frame and two swapchains while it stays up"
                                                                          : "stopped - the tab closed: its swapchains and pass given back, nothing of it runs elsewhere");
        }
        if (!want) {
            if (g_nearOut[0].sc || g_nearOut[1].sc) {
                ReleaseHudOut(g_nearOut[0]);
                ReleaseHudOut(g_nearOut[1]);
            }
            g_nearMade[0] = g_nearMade[1] = false;
            if (g_nearPass.Ready() && (!g_fence || g_fence->GetCompletedValue() >= g_nearFence)) g_nearPass.Release();
        }
    }
    if (g_hsAtlas.sc && !g_hsOpen.load() && idle(g_hsAtlas.usedAt)) QuadAtlasRetire(g_hsAtlas, "headset settings");   // (painted again when opened: HsPaint)
    if (g_wheelAtlas.sc && idle(g_wheelAtlas.usedAt)) {
        QuadAtlasRetire(g_wheelAtlas, "skill wheel");
        g_wheelPxPending = !g_wheelPx.empty();
    }
    if (g_vitalsAtlas.sc && idle(g_vitalsAtlas.usedAt)) {
        QuadAtlasRetire(g_vitalsAtlas, "hand vitals");
        g_vitalsPxPending = !g_vitalsPx.empty();
    }
    for (int side = 0; side < 2; ++side)
        if (g_wsAtlas[side].sc && idle(g_wsAtlas[side].usedAt)) {
            QuadAtlasRetire(g_wsAtlas[side], "wrist status");
            g_wsPxPending[side] = !g_wsPx[side].empty();
        }
    if (g_bannerAtlas.sc && idle(g_bannerAtlas.usedAt)) {   // the banner (vr/banner.h): painted again with the next message
        QuadAtlasRetire(g_bannerAtlas, "banner");
        g_bannerUp = 0;
    }
    for (ApOut& o : g_ap)   // [hud] allies_place / skill_under_map
        if (o.atlas.sc && idle(o.atlas.usedAt)) {
            QuadAtlasRetire(o.atlas, "ally portraits");
            o.pending = !o.px.empty();
        }
    if (g_chains.Changed()) {   // once when the number changes, not each frame (a log line costs ~1 ms)
        char b[192];
        g_chains.Describe(b, sizeof b);
        LogF("vrcam: openxr - our swapchains alive: %u (%s), %u of them let go and waiting to be destroyed; the most this session %u", (unsigned)g_chains.Live(), b,
             (unsigned)g_reaper.Size(), (unsigned)g_chains.Peak());
    }
}

void CloseFrame() {
    if (g_kind == kNone) return;
    FreeIdle();
    PrewarmChains();   // [openxr] prewarm: the menu panel's / notice's swapchain made where no frame is seen waiting
    TurnFrameEnd();   // eyes by turns: an image acquired for the eye made goes back before the frame's layers (normally TurnFinish did)
    const double closeUs = UsNow();   // the layers built from here, xrEndFrame from endUs (g_clock)
    XrCompositionLayerProjectionView pv[2] = {{XR_TYPE_COMPOSITION_LAYER_PROJECTION_VIEW}, {XR_TYPE_COMPOSITION_LAYER_PROJECTION_VIEW}};
    XrCompositionLayerProjection proj{XR_TYPE_COMPOSITION_LAYER_PROJECTION};
    XrCompositionLayerProjectionView nearPv[2] = {{XR_TYPE_COMPOSITION_LAYER_PROJECTION_VIEW}, {XR_TYPE_COMPOSITION_LAYER_PROJECTION_VIEW}};
    XrCompositionLayerProjection nearProj{XR_TYPE_COMPOSITION_LAYER_PROJECTION};   // [openxr] hands_over_panels (HangNear)
    XrCompositionLayerQuad winQuad[2] = {{XR_TYPE_COMPOSITION_LAYER_QUAD}, {XR_TYPE_COMPOSITION_LAYER_QUAD}};   // F1 in 3D (views_3d): the window, a quad per eye
    XrCompositionLayerQuad quad{XR_TYPE_COMPOSITION_LAYER_QUAD}, pointer{XR_TYPE_COMPOSITION_LAYER_QUAD};
    XrCompositionLayerQuad ptr3d{XR_TYPE_COMPOSITION_LAYER_QUAD};   // F1 / F3 in 3D (pointer_3d): the game's pointer on the ground
    XrCompositionLayerQuad beam{XR_TYPE_COMPOSITION_LAYER_QUAD}, dot{XR_TYPE_COMPOSITION_LAYER_QUAD};
    XrCompositionLayerQuad campfireCaption{XR_TYPE_COMPOSITION_LAYER_QUAD};   // [campfire] the caption's board (HangCampfire)
    XrCompositionLayerQuad kbBoard{XR_TYPE_COMPOSITION_LAYER_QUAD}, kbLit{XR_TYPE_COMPOSITION_LAYER_QUAD};   // [openxr] name_keyboard (HangKeyboard)
    XrCompositionLayerQuad hsPanel{XR_TYPE_COMPOSITION_LAYER_QUAD}, hsBeam{XR_TYPE_COMPOSITION_LAYER_QUAD}, hsDot{XR_TYPE_COMPOSITION_LAYER_QUAD};
    const uint32_t hsRoom = (g_hsOpen.load() ? 3 : 0) + (calib::PanelNow().show ? 2 : 0) + (skillwheel::Enabled() ? 3 : 0) + (handvitals::PanelOn() ? 1 : 0) + (wriststatus::Enabled() ? 2 : 0) + (thrustdebugwire::Wanted() ? 1 : 0) + (swingtimer::Wanted() ? 1 : 0) + (banner::g_until.load() > GetTickCount64() ? 1 : 0);   // the settings panel's three layers, the T-pose prompt's two, the skill wheel's three, the hand vitals' one and the wrist status' two, hung last
    XrCompositionLayerQuad wheelPanel{XR_TYPE_COMPOSITION_LAYER_QUAD}, wheelBeam{XR_TYPE_COMPOSITION_LAYER_QUAD}, wheelDot{XR_TYPE_COMPOSITION_LAYER_QUAD};
    XrCompositionLayerQuad vitalsPanel{XR_TYPE_COMPOSITION_LAYER_QUAD};   // [hud] hand_vitals: one layer over the hand
    XrCompositionLayerQuad thrustPanel{XR_TYPE_COMPOSITION_LAYER_QUAD};   // [debug] thrust_debug: one layer over the weapon hand
    XrCompositionLayerColorScaleBiasKHR vitalsScale{XR_TYPE_COMPOSITION_LAYER_COLOR_SCALE_BIAS_KHR};
    XrCompositionLayerQuad wsPanel[2] = {{XR_TYPE_COMPOSITION_LAYER_QUAD}, {XR_TYPE_COMPOSITION_LAYER_QUAD}};   // [hud] wrist_status: one layer over each wrist
    XrCompositionLayerColorScaleBiasKHR wsScale[2] = {{XR_TYPE_COMPOSITION_LAYER_COLOR_SCALE_BIAS_KHR}, {XR_TYPE_COMPOSITION_LAYER_COLOR_SCALE_BIAS_KHR}};
    const XrCompositionLayerBaseHeader* layers[10 + kZonesMax + kRuneLayers] = {};
    const uint32_t most = std::min<uint32_t>(10 + kZonesMax + kRuneLayers, g_maxLayers);
    uint32_t nl = 0;
    if (g_kind == kPair) g_flatShown.ok = false;   // the laser's surface is gone with the flat picture (a menu's panel: HangPanel)
    g_layShown.ok = false;   // ([render] ui_band_corner_icons: hung again by HangPanel, over a menu's panel in front only)
    // [campfire] pair_one_pose: a left eye alone waits for its right one (g_leftNext); the right eye brings it in - the projection is a whole pair
    const bool onePose = g_kind == kPair && g_campfire.load() && campfire::PairOnePose() && g_pairMode == kViewsHead;
    if (g_kind == kPair && g_viewsOk) {
        for (int e = 0; e < 2; ++e)
            if (g_copied[e]) {   // drawn with these (runtime_fov's crop: the swapchain is the box - whole, with the box's fov)
                const LastEye le = g_cropped[e] ? LastEye{DrawnPose(e), g_cropFov[e], g_eyeChain[e].sc, true, eyefov::Window{}}
                                                : LastEye{DrawnPose(e), g_fovUsed[e], g_eyeChain[e].sc, true, g_winUsed[e]};
                if (onePose && e == 0 && !g_copied[1]) g_leftNext = le;
                else g_lastEye[e] = le;
            }
        if (onePose && g_copied[1] && !g_copied[0] && g_leftNext.ok) { g_lastEye[0] = g_leftNext; g_leftNext.ok = false; }
        if (!onePose || (g_copied[0] && g_copied[1])) g_leftNext.ok = false;
    }
    // ([campfire]: the scene just come up - an eye not drawn in it yet has another scene's picture in its swapchain: not shown; with pair_one_pose
    // neither shown eye is of the new scene until its first whole pair)
    if (g_campfireFresh.exchange(false))
        for (int e = 0; e < 2; ++e) if (!g_copied[e] || onePose) g_lastEye[e].ok = false;
    // eyes by turns: this frame's eye and the other's last, still in its swapchain ([campfire] frame_per_eye: the menu scenes so in every mode)
    const bool turns = (g_cfg.byTurns || (g_campfire.load() && campfire::FramePerEye())) && (g_copied[0] || g_copied[1]) && g_lastEye[0].ok && g_lastEye[1].ok &&
                       (g_lastEye[0].sc == g_eyeChain[0].sc ||
                        (g_lastEye[0].sc == g_leftSpare.sc && g_leftSpare.w == g_eyeChain[0].w && g_leftSpare.h == g_eyeChain[0].h)) &&   // (pair_one_pose: the pair's left in the spare)
                       g_lastEye[1].sc == g_eyeChain[1].sc;
    if (g_fs.shouldRender && g_kind == kPair && ((g_copied[0] && g_copied[1]) || turns) && g_viewsOk) {
        if (g_pairMode == kViewsWindow && g_winOk) {
            // F1 in 3D (views_3d): each eye's picture is the game seen through the window from that eye, i.e. the window's own
            // texture (vr/views3d.h) - hung on the window, left eye's on the left eye only and right's on the right
            const XrQuaternionf turn = Yaw(g_winAt.yaw);
            for (int e = 0; e < 2; ++e) {
                XrCompositionLayerQuad& q = winQuad[e];
                q.space = g_space;
                q.eyeVisibility = e == 0 ? XR_EYE_VISIBILITY_LEFT : XR_EYE_VISIBILITY_RIGHT;
                q.subImage.swapchain = g_eyeChain[e].sc;
                q.subImage.imageRect = {{0, 0}, {(int32_t)g_eyeChain[e].w, (int32_t)g_eyeChain[e].h}};
                q.pose.orientation = turn;
                q.pose.position = {g_winAt.centre.x, g_winAt.centre.y, g_winAt.centre.z};
                q.size = {g_win.width, g_win.height};
                layers[nl++] = (const XrCompositionLayerBaseHeader*)&q;
            }
        } else {
        for (int e = 0; e < 2; ++e) {
            pv[e].pose = g_lastEye[e].pose;   // the poses and fovs the eyes were drawn with
            pv[e].fov = g_lastEye[e].fov;
            pv[e].subImage.swapchain = g_lastEye[e].sc;   // (the chain it was drawn into: [campfire] pair_one_pose's left may be the spare)
            pv[e].subImage.imageRect = {{0, 0}, {(int32_t)g_eyeChain[e].w, (int32_t)g_eyeChain[e].h}};
            if (!g_lastEye[e].win.Whole()) {   // [openxr] runtime_fov: only the runtime's own view, with the fov of exactly those pixels (vr/eye_fov.h)
                const XrFovf& d = g_lastEye[e].fov;
                const eyefov::Sub s = eyefov::Pixels(eyefov::FromAngles(d.angleLeft, d.angleRight, d.angleUp, d.angleDown), g_lastEye[e].win,
                                                     (int)g_eyeChain[e].w, (int)g_eyeChain[e].h);
                if (s.w > 0 && s.h > 0) {
                    pv[e].fov = {atanf(s.tan.l), atanf(s.tan.r), atanf(s.tan.u), atanf(s.tan.d)};
                    pv[e].subImage.imageRect = {{s.x, s.y}, {s.w, s.h}};
                    if (!g_subTold && e == 1) {
                        g_subTold = true;
                        const float k = 57.29578f;
                        LogF("vrcam: openxr - runtime_fov: each eye drawn %ux%u with fov %.1f %.1f %.1f %.1f, submitted the part x %d-%d y %d-%d (left eye) / x %d-%d "
                             "(right) with fov %.1f %.1f %.1f %.1f / %.1f %.1f (left right up down, deg)", g_eyeChain[e].w, g_eyeChain[e].h,
                             d.angleLeft * k, d.angleRight * k, d.angleUp * k, d.angleDown * k, pv[0].subImage.imageRect.offset.x,
                             pv[0].subImage.imageRect.offset.x + pv[0].subImage.imageRect.extent.width, s.y, s.y + s.h, s.x, s.x + s.w,
                             pv[0].fov.angleLeft * k, pv[0].fov.angleRight * k, pv[0].fov.angleUp * k, pv[0].fov.angleDown * k,
                             pv[1].fov.angleLeft * k, pv[1].fov.angleRight * k);
                    }
                }
            }
        }
        proj.space = g_space;
        proj.viewCount = 2;
        proj.views = pv;
        layers[nl++] = (const XrCompositionLayerBaseHeader*)&proj;
        }
        // F1 / F3 in 3D: the game's own pointer on the ground where its mouse points
        if (g_pairMode != kViewsHead && nl < most && g_viewsOk) {
            const XrVector3f eyes{0.5f * (g_views[0].pose.position.x + g_views[1].pose.position.x), 0.5f * (g_views[0].pose.position.y + g_views[1].pose.position.y),
                                  0.5f * (g_views[0].pose.position.z + g_views[1].pose.position.z)};
            if (Pointer3dQuad(eyes, g_views[0].pose.orientation, &ptr3d)) layers[nl++] = (const XrCompositionLayerBaseHeader*)&ptr3d;
        }
        // a menu in front, the world in stereo behind it (menu_3d); what is nearer lies over it, in this order
        if (g_campfire.load() && !campfire::Frontend()) nl = HangCampfire(layers, nl, most, quad, campfireCaption, pointer);   // [campfire]: the menu's board and the caption in the scene
        // [frontend] the main menu in 3D: its menu as every menu of ours in the game - the menu_3d panel (placed, sized and followed as they
        // are, its 16:9 band, the laser and the pointer on it; Serg 2026-11-26: the campfire's low board was at his feet, cut, the laser off it)
        else if ((g_cfg.menu3d || campfire::Frontend()) && !g_mapClick.Big()) nl = HangPanel(layers, nl, most, quad, pointer);   // (the big map has the interface's picture: HangBigMap)
        const bool laser = (g_cfg.menu3d || g_campfire.load()) && g_flatShown.ok;   // (the beam and the dot only over a menu's panel, or the campfire's board)
        const uint32_t zonesMax = most - std::min<uint32_t>(most - nl, (laser ? 4 : 2) + hsRoom);   // room kept for those below
        nl = HangZones(layers, nl, zonesMax);   // the belt's balls
        const bool runesOverPanel = skillwheel::GestureRecording();   // ([openxr] gesture_overlay: a recording from the skill panel - the trail over the panel, below)
        if (!runesOverPanel) nl = HangRunes(layers, nl, zonesMax);   // BodyWalk's gesture runes and the hand's trail (F4, [openxr] runes_draw)
        if (!campfire::Now()) {   // ([campfire] / [frontend]: a menu scene - none of a game's pieces; the menu whole on its panel, hud::SetMenuScene)
            nl = HangHud(layers, nl, most);   // the toolbar and the map, where FlatVR hung them
            nl = HangBigMap(layers, nl, most);   // [hud] map_click_big: the game's big map in front, its Rotate button
            nl = HangAllyPortraits(layers, nl, most);   // [hud] ally_portraits: the allies' portraits under the map (F4)
            nl = HangMapLaser(layers, nl, most);   // ... and the laser on the map / the big map
        }
        nl = HangPlate(layers, nl, most);   // the targeted monster's health bar over its head ([hud] monster_bar_room)
        nl = HangNotice(layers, nl, most);  // the game's quest / level-up notice on a card ([hud] notice_card)
        if (g_flatShown.ok) nl = HangKeyboard(layers, nl, most, kbBoard, kbLit); else g_kbShown.ok = false;   // [openxr] name_keyboard under a menu's panel / the campfire's board
        if (laser) nl = HangLaser(layers, nl, most, beam, dot);
        nl = HangVitals(layers, nl, most, vitalsPanel);   // life and mana over the hand turned to the face (F4)
        nl = HangThrustDebug(layers, nl, most, thrustPanel);   // [debug] thrust_debug: the last thrust's numbers over the weapon hand (F4)
        nl = HangSwingTimer(layers, nl, most);   // [hud] swing_timer: the attack's ring (or bar) and its outcome before the eyes (F4)
        nl = HangWristStatus(layers, nl, most, wsPanel);   // companions and effects over a wrist turned to the eyes (F4)
        nl = HangCalibration(layers, nl, most);   // the T-pose measurement's prompt
        nl = HangBanner(layers, nl, most);        // a message that must be seen (the capture key's)
        nl = HangSettings(layers, nl, most, hsPanel, hsBeam, hsDot);   // the settings panel, nearest of all
        nl = HangWheel(layers, nl, most, wheelPanel, wheelBeam, wheelDot);   // the skill wheel, nearest of all
        if (proj.views == pv) nl = HangNear(layers, nl, most, pv, nearProj, nearPv);   // [openxr] hands_over_panels: ... but the hands and the weapon over them
        if (runesOverPanel) nl = HangRunes(layers, nl, most);   // ... but the trail drawn for the Gestures tab lies over it (the window keeps its place)
        g_cinemaPlace.placed = false;   // [cinema] world_screen: the world again - the next cinematic's screen placed in front anew
        g_film3dWasPlaying = false;     // ([cinema] video_3d: ... and the next film's depth starts afresh)
        ++g_st.pairs;
    } else if (g_fs.shouldRender && g_kind == kMono && g_copied[0]) {
        const bool cinemaNow = gamestate::CinemaPlaying();   // [cinema] world_screen: the flat picture is the big screen (false with the key off)
        if (cinemaNow) {
            // The film only: the movie player draws at the window's own size in the frame's top left (MovieBand), the film's 16:9 in the
            // middle of that (FilmIn). Its rows and columns as the swapchain's, the laser's point mapped into them (the crop).
            RECT client{};
            const bool win = g_wnd && GetClientRect(g_wnd, &client) && client.right > 0 && client.bottom > 0;
            const cinema::Crop band = cinema::MovieBand(g_quadChain.w, g_quadChain.h, win ? (uint32_t)client.right : 0u, win ? (uint32_t)client.bottom : 0u);
            const cinema::Crop film = g_film3dShown ? g_film3dFilm : cinema::FilmIn(band);   // ([cinema] video_3d: the rectangle its eyes were drawn from)
            const cinema::Size size = cinema::ScreenSize(film, g_cfg.cinemaWidthM);
            const XrVector3f& ea = g_views[0].pose.position, &eb = g_views[1].pose.position;
            const bool again = !g_cinemaPlace.placed || g_cinemaPlace.epoch != g_epoch || !g_anchorReady;
            if (again) {   // in front at eye height, level, at [cinema] distance_m - not FlatDistance's easing nor the menus' limits
                g_cinemaPlace.placed = true;
                g_cinemaPlace.epoch = g_epoch;
                g_cinemaPlace.yaw = YawOf(g_views[0].pose.orientation);
                const cinema::Point c = cinema::Place({0.5f * (ea.x + eb.x), 0.5f * (ea.y + eb.y), 0.5f * (ea.z + eb.z)}, g_cinemaPlace.yaw, g_cfg.cinemaDistM);
                g_cinemaPlace.pos = {c.x, c.y, c.z};
            }
            quad.space = g_space;
            quad.eyeVisibility = XR_EYE_VISIBILITY_BOTH;
            quad.subImage.swapchain = g_quadChain.sc;
            quad.subImage.imageRect = {{(int32_t)film.x, (int32_t)film.y}, {(int32_t)film.w, (int32_t)film.h}};
            quad.pose.orientation = Yaw(g_cinemaPlace.yaw);
            quad.pose.position = g_cinemaPlace.pos;
            quad.size = {size.width, size.height};
            if (g_film3dShown && g_film3d.sc && nl + 2 <= most) {
                // [cinema] video_3d: the same screen, a quad for each eye from its half of the 3D film's swapchain
                for (int e = 0; e < 2; ++e) {
                    XrCompositionLayerQuad& q = winQuad[e];
                    q = quad;
                    q.eyeVisibility = e == 0 ? XR_EYE_VISIBILITY_LEFT : XR_EYE_VISIBILITY_RIGHT;
                    q.subImage.swapchain = g_film3d.sc;
                    q.subImage.imageRect = {{(int32_t)(e * film.w), 0}, {(int32_t)film.w, (int32_t)film.h}};
                    layers[nl++] = (const XrCompositionLayerBaseHeader*)&q;
                }
            } else {
                layers[nl++] = (const XrCompositionLayerBaseHeader*)&quad;
            }
            FlatShown shown{quad.pose, quad.size, true};
            cinema::Fractions(film, g_quadChain.w, g_quadChain.h, shown.crop);
            g_flatShown = shown;   // where the next frame's laser points: the film's own pixels of the window
            if (PointerQuad(quad, &pointer, shown.crop)) layers[nl++] = (const XrCompositionLayerBaseHeader*)&pointer;
            if (again && g_anchorReady)
                LogF("vrcam: openxr - cinema: the big screen placed %.1f m ahead at eye height %.2f m, %.2f x %.2f m, showing the frame's %ux%u at %u,%u "
                     "(the window's %ux%u of the %ux%u frame, the film's 16:9 in its middle) ([cinema] world_screen=1)", g_cfg.cinemaDistM,
                     g_cinemaPlace.pos.y, size.width, size.height, film.w, film.h, film.x, film.y, band.w, band.h, g_quadChain.w, g_quadChain.h);
        } else {
        g_cinemaPlace.placed = false;   // (the next cinematic placed in front anew)
        // the picture where the head looked when it came up, level, world-locked
        const XrQuaternionf q = Yaw(g_monoAnchored ? g_monoYaw : g_cYaw);
        const XrVector3f at = g_monoAnchored ? g_monoPos : g_cPos;
        const XrVector3f ahead = Rot(q, {0.0f, 0.0f, -FlatDistance(g_lastDrawn != kMono)});
        quad.space = g_space;
        quad.eyeVisibility = XR_EYE_VISIBILITY_BOTH;
        quad.subImage.swapchain = g_quadChain.sc;
        quad.subImage.imageRect = {{0, 0}, {(int32_t)g_quadChain.w, (int32_t)g_quadChain.h}};
        quad.pose.orientation = q;
        quad.pose.position = {at.x + ahead.x, at.y + ahead.y, at.z + ahead.z};
        const float a = g_quadChain.h ? (float)g_quadChain.w / (float)g_quadChain.h : 16.0f / 9.0f;
        quad.size = {g_cfg.quadWidthM, g_cfg.quadWidthM / a};
        layers[nl++] = (const XrCompositionLayerBaseHeader*)&quad;
        g_flatShown = FlatShown{quad.pose, quad.size, true};   // where the next frame's laser points
        if (PointerQuad(quad, &pointer)) layers[nl++] = (const XrCompositionLayerBaseHeader*)&pointer;
        }
        nl = HangKeyboard(layers, nl, most, kbBoard, kbLit);   // [openxr] name_keyboard under the flat picture (the character screen)
        nl = HangLaser(layers, nl, most, beam, dot);
        const uint32_t zonesMax = most - std::min<uint32_t>(most - nl, hsRoom);
        nl = HangZones(layers, nl, zonesMax);   // the belt's balls stay where they are over a panel too
        const bool runesOverWheel = skillwheel::GestureRecording();
        if (!runesOverWheel) nl = HangRunes(layers, nl, zonesMax);   // and the gesture runes
        nl = HangCalibration(layers, nl, most);   // the T-pose measurement's prompt
        nl = HangBanner(layers, nl, most);        // a message that must be seen (the capture key's)
        nl = HangSettings(layers, nl, most, hsPanel, hsBeam, hsDot);   // the settings panel, nearest of all
        nl = HangZones(layers, nl, most);   // the belt's balls stay where they are over a panel too
        nl = HangWheel(layers, nl, most, wheelPanel, wheelBeam, wheelDot);   // the skill wheel, nearest of all
        if (runesOverWheel) nl = HangRunes(layers, nl, most);   // (the Gestures tab's recording: the trail over the panel)
        ++g_st.monos;
    }
    // A layer the runtime would refuse (a turn off unit length, a place or size that is not a number)
    // takes the whole frame with it - XR_ERROR_POSE_INVALID, the world dropped for a belt ball: the ones
    // that cannot be made right are left out, a turn is made unit length, and the layer is named in the
    // log (xr_layers.h; after bearstonem/d2r-pcvr's motionQuad).
    auto slotOf = [&](const XrCompositionLayerBaseHeader* l) -> int {
        const void* p = l;
        if (p == &proj) return 0;
        if (p == &quad || p == &winQuad[0] || p == &winQuad[1]) return 1;
        if (p == &pointer || p == &ptr3d) return 2;
        if (p == &beam) return 3;
        if (p == &dot) return 4;
        for (int i = 0; i < hud::kNativePieces; ++i) if (p == &g_hudOut[i].layer) return 5 + i;
        for (uint32_t k = 0; k < kZonesMax; ++k) if (p == &g_zoneLayer[k]) return kLayerSlotZone0 + (int)k;
        for (uint32_t k = 0; k < kRuneLayers; ++k) if (p == &g_runeLayer[k]) return kLayerSlotRune0 + (int)k;
        return kLayerSlots - 1;
    };
    static xrlayers::Telling told;
    nl = xrlayers::Sanitize(layers, nl, [&](uint32_t, XrCompositionLayerBaseHeader* l, const xrlayers::Check& c) {
        const bool drop = c.verdict == xrlayers::Verdict::Drop;
        if (drop && l == (const void*)&quad) g_flatShown.ok = false;   // nothing to point the laser at
        if (!drop && std::fabs(c.norm2 - 1.0f) <= xrlayers::kToldOff) return;   // float noise, set right quietly
        const int slot = slotOf(l);
        uint32_t times = 0;
        if (!told.Due((uint32_t)slot * 2 + (drop ? 1u : 0u), GetTickCount64(), 10000, &times)) return;
        char nm[32], num[256];
        const char* name = LayerSlotName(slot, g_kind == kPair, nm, sizeof nm);
        xrlayers::Describe(num, sizeof num, l);
        if (drop)
            LogF("vrcam: openxr - the %s was left out of the frame, %s (%s) - the runtime would have refused the whole frame (%u time(s) since last told)",
                 name, xrlayers::WhyName(c.why), num, times);
        else
            LogF("vrcam: openxr - the %s%s had a turn off unit length (|q|^2 %.6f): made unit length (%u time(s) since last told)", name,
                 c.view >= 0 ? (c.view ? " (right view)" : " (left view)") : "", c.norm2, times);
    });
    // [openxr] brightness: every layer's colour scaled by the runtime (the HUD's too, so it sits in
    // the picture as before). The layers' own structs live on between frames: their link is set
    // every frame, to it or to nothing.
    static XrCompositionLayerColorScaleBiasKHR scale{XR_TYPE_COMPOSITION_LAYER_COLOR_SCALE_BIAS_KHR};
    const float bright = g_cfg.brightness;
    const bool scaled = g_colorScaleExt && std::fabs(bright - 1.0f) > 0.001f;
    scale.colorScale = {bright, bright, bright, 1.0f};
    scale.colorBias = {0.0f, 0.0f, 0.0f, 0.0f};
    for (uint32_t i = 0; i < nl; ++i) ((XrCompositionLayerBaseHeader*)layers[i])->next = scaled ? &scale : nullptr;
    VitalsScale(vitalsPanel, vitalsScale, bright);   // (the hand vitals' layer has its own: the fade and the soft pulse)
    WristStatusScale(wsPanel, wsScale, bright);       // (so have the wrist status' two: the fade)
    if (headshot::Wanted()) {   // [headset_shot]: this frame's layers, as they go to xrEndFrame below
        std::vector<std::string> names;
        for (uint32_t i = 0; i < nl; ++i) { char nm[32]; names.push_back(LayerSlotName(slotOf(layers[i]), g_kind == kPair, nm, sizeof nm)); }
        ShotFrame(layers, nl, names, turns, scaled ? bright : 1.0f);
    }
    if (headclip::Wanted()) ClipFrame(layers, nl, turns);   // [headset_shot] video: this frame's eyes into the clip
    if (monitorlayers::On()) {   // [render] monitor_panels: this frame's quads for the monitor's picture (drawn at the window's present)
        struct Names {
            decltype(slotOf)* slot;
            const void* hs[3];
            const void* wheel[3];
            const void *vitals, *thrust, *ws0, *ws1, *ptr3d;
        } names{&slotOf, {&hsPanel, &hsBeam, &hsDot}, {&wheelPanel, &wheelBeam, &wheelDot}, &vitalsPanel, &thrustPanel, &wsPanel[0], &wsPanel[1], &ptr3d};
        NoteMonitorLayers(layers, nl, bright, scaled ? &scale : nullptr, [](const XrCompositionLayerBaseHeader* l, char* b, size_t cap, void* ctx) -> const char* {
            const Names& n = *(const Names*)ctx;
            const void* p = l;
            const char* nm = nullptr;
            if (p == n.hs[0]) nm = "settings panel";
            else if (p == n.hs[1] || p == n.hs[2]) nm = "settings laser";
            else if (p == n.wheel[0]) nm = "skill wheel";
            else if (p == n.wheel[1] || p == n.wheel[2]) nm = "skill wheel laser";
            else if (p == n.vitals) nm = "hand vitals";
            else if (p == n.thrust) nm = "thrust debug";
            else if (p == n.ws0 || p == n.ws1) nm = "wrist status";
            else if (p == n.ptr3d) nm = "ground pointer";
            else if (p == &g_plateOut.layer) nm = "monster bar";
            else if (p == &g_noticeOut.layer) nm = "notice card";
            else if (p == &g_swingLayer) nm = "swing timer";
            else if (p == &g_ap[0].layer || p == &g_ap[1].layer) nm = "ally portraits";
            else if (p == &g_bigLayer[0] || p == &g_bigLayer[1]) nm = "big map";
            else if (p == &g_compassLayer[0] || p == &g_compassLayer[1]) nm = "compass";
            else if (p == &g_mapBeamLayer[0] || p == &g_mapBeamLayer[1]) nm = "map laser";
            else if (p == &g_calibLayer[0] || p == &g_calibLayer[1]) nm = "T-pose prompt";
            else if (p == &g_btnLayer) nm = "hand button";
            else if (p == &g_layLayer) nm = "band icons";
            if (nm) { snprintf(b, cap, "%s", nm); return b; }
            char tmp[32];
            snprintf(b, cap, "%s", LayerSlotName((*n.slot)(l), true, tmp, sizeof tmp));
            return b;
        }, &names);
    }
    static int ends = 0;
    if (ends < 3) LogF("vrcam: openxr - frame %d: xrEndFrame with %u layer(s)", ++ends, nl);
    XrFrameEndInfo ei{XR_TYPE_FRAME_END_INFO};
    ei.displayTime = g_fs.predictedDisplayTime;
    ei.environmentBlendMode = XR_ENVIRONMENT_BLEND_MODE_OPAQUE;
    ei.layerCount = nl;
    ei.layers = nl ? layers : nullptr;
    const double endUs = UsNow();
    const XrResult ended = xrEndFrame(g_session, &ei);
    g_clock.layers = endUs - closeUs;
    g_clock.submit = UsNow() - endUs;
    Ok(ended, "xrEndFrame");
    {   // [openxr] frame_generation: once a second, the settings to the bridge and its state to the log (vr/frame_gen_lib.h)
        static ULONGLONG frameGenAt = 0;
        const ULONGLONG now = GetTickCount64();
        if (now - frameGenAt >= 1000) {
            frameGenAt = now;
            framegenlib::Tick(g_fs.predictedDisplayPeriod > 0 ? 1e9f / (float)g_fs.predictedDisplayPeriod : 0.0f);
            // switched on while running (its instance has no bridge), or it failed a live request: the session is made again, as [openxr] on off and on
            if (framegenlib::TakeNewSession()) g_stopWanted.store(true);
        }
    }
    const bool endGone = g_failStreak[2].Note(ended, GetTickCount64());
    if (ended == XR_ERROR_POSE_INVALID) {   // the runtime names no layer: each one's numbers, so the log does (every 5 s at most)
        static xrlayers::Telling diag;
        uint32_t times = 0;
        if (diag.Due(0, GetTickCount64(), 5000, &times)) {
            LogF("vrcam: openxr - xrEndFrame refused the frame (XR_ERROR_POSE_INVALID, %u time(s) since last told) with %u layer(s), none of them off unit "
                 "length or not a number by our check - each one's numbers:", times, nl);
            for (uint32_t i = 0; i < nl; ++i) {
                char nm[32], num[256];
                xrlayers::Describe(num, sizeof num, layers[i]);
                LogF("vrcam: openxr -   layer %u, %s: %s", i, LayerSlotName(slotOf(layers[i]), g_kind == kPair, nm, sizeof nm), num);
            }
        }
    }
    g_lastDrawn = g_kind;
    const double now = UsNow();
    g_st.frameUs += now - g_beginUs;
    ++g_st.frames;
    // [openxr] asleep_free: three frames in a row not to be drawn and slow (the runtime's 100 ms of a sleeping headset) - the next ones go
    // on a thread of their own (OpenFrame)
    if (!g_fs.shouldRender && now - g_beginUs + g_lastWaitUs > kAsleepFrameUs) {
        if (++g_asleepSlow >= 3 && g_cfg.asleepFree && !g_asleep) {
            g_asleep = true;
            LogF("vrcam: openxr - the headset is asleep: the runtime gives a frame every %.0f ms and wants none drawn - those empty frames now run on a thread of "
                 "their own, the game at its own rate on the monitor ([openxr] asleep_free; in the game's frame they held it at %.0f frames a second)",
                 (now - g_beginUs + g_lastWaitUs) / 1000.0, 1e6 / (now - g_beginUs + g_lastWaitUs));
        }
    } else g_asleepSlow = 0;
    autotunerun::OnFrame(now, g_lastWaitUs, g_clock.submit, (double)g_fs.predictedDisplayPeriod, viewgate::F4());   // ([autotune]: nothing unless a run measures)
    g_kind = kNone;
    if (!g_st.since) g_st.since = GetTickCount64();
    if (GetTickCount64() - g_st.since >= 10000) {
        const double s = (GetTickCount64() - g_st.since) / 1000.0, k = 1.0 / std::max<uint32_t>(1, g_st.frames);
        LogF("vrcam: openxr - %.1f frames/s (%u pairs, %u flat), the headset's every %.2f ms; xrWaitFrame blocked %.2f ms a frame (longest %.1f), "
             "begin to end %.2f ms; not to render %u, no views %u",
             g_st.frames / s, g_st.pairs, g_st.monos, g_fs.predictedDisplayPeriod / 1e6, g_st.waitUs * k * 0.001, g_st.waitMax * 0.001,
             g_st.frameUs * k * 0.001, g_st.noRender, g_st.noViews);
        g_st = Stats{};
        g_st.since = GetTickCount64();
    }
    if (endGone) GiveUp("xrEndFrame", ended);   // (the frame is closed: nothing of it is open to tear down under)
}

}  // namespace

// [hud] map_compass_flat: the same compass picture for the flat map's strip (vr/render/effects/effects.cpp uploads it into D2R_DepthFog.fx).
std::vector<uint32_t> CompassPixels() { return PaintCompass(); }

void SetLogger(void (*log)(const char*)) { g_log = log; framegenlib::SetLog(log); video3d::SetLog(log); directinput::SetLogger(log); roomwalkwire::SetLogger(log); haptics::SetLogger(log); vrres::SetLogger(log); }
void SetWindow(HWND wnd) { g_wnd = wnd; }

// The start guard (2026-10-10): players' games died starting native OpenXR - their runtime's own
// D3D11 work went through ReShade's DXGI hooks (an int3 in dxgi.dll under ReShade64.dll), at
// every start, so the game "crashed on startup" until on=0 was found by hand. A file beside the
// ini while a session starts, gone once 90 frames ran or the session ended cleanly: found at the
// next load with on=1, the last start died in it - native is switched off ([openxr] on=0, the
// log says why) and the game starts on FlatVR. Switched on again in D2R VR Settings.
wchar_t g_guardPath[MAX_PATH] = L"";
bool g_guardSet = false;
void GuardSet() {
    if (!g_guardPath[0] || g_guardSet) return;
    HANDLE h = CreateFileW(g_guardPath, GENERIC_WRITE, FILE_SHARE_READ, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return;
    const char text[] = "D2R VR: a native OpenXR session is starting. If the game dies before it runs, this file stays and the next start turns native OpenXR off.\r\n";
    DWORD w = 0;
    WriteFile(h, text, sizeof text - 1, &w, nullptr);
    CloseHandle(h);
    g_guardSet = true;
}
void GuardClear(const char* why) {
    if (!g_guardSet) return;
    g_guardSet = false;
    DeleteFileW(g_guardPath);
    LogF("vrcam: openxr - start guard cleared (%s)", why);
}

void LoadSettings(const wchar_t* ini) {
    wcscpy_s(g_iniPath, ini);   // (the settings panel's thread reads and writes the same file)
    auto f = [&](const wchar_t* key, float def) {
        wchar_t b[64], d[64];
        swprintf_s(d, L"%g", def);
        GetPrivateProfileStringW(L"openxr", key, d, b, 64, ini);
        wchar_t* end = nullptr;
        const float v = wcstof(b, &end);
        return end != b && std::isfinite(v) ? v : def;
    };
    auto fs = [&](const wchar_t* key, float def) {   // the same from [stereo]
        wchar_t b[64], d[64];
        swprintf_s(d, L"%g", def);
        GetPrivateProfileStringW(L"stereo", key, d, b, 64, ini);
        wchar_t* end = nullptr;
        const float v = wcstof(b, &end);
        return end != b && std::isfinite(v) ? v : def;
    };
    // on: live - switched on, the session starts at the next first-person pair (after a
    // failure too: it is tried again); switched off, it ends and FlatVR comes back
    static int was = -1;
    // Flat mode ([mode] platform=0, "Flat: on the monitor, mouse and keyboard"): no session, no render size, no square window - the
    // game stays on the monitor whatever [openxr] on says (the shipped ini has on=1, for VR). A switch of the platform is live.
    const bool vrMode = GetPrivateProfileIntW(L"mode", L"platform", 1, ini) != 0;
    bool on = vrMode && f(L"on", 0.0f) != 0.0f;
    {
        static int saidFlat = -1;
        const int flatWithOn = !vrMode && f(L"on", 0.0f) != 0.0f ? 1 : 0;
        if (flatWithOn != saidFlat) {
            saidFlat = flatWithOn;
            if (flatWithOn) Log("vrcam: openxr - flat mode ([mode] platform=0): [openxr] on=1 is not used - the game stays on the monitor, no headset session, no render size, no square window");
        }
    }
    if (!g_guardPath[0]) {   // the first read: did the last start die starting a session?
        wcscpy_s(g_guardPath, ini);
        if (wchar_t* slash = wcsrchr(g_guardPath, L'\\')) slash[1] = 0;
        wcscat_s(g_guardPath, L"d2r_vr_openxr_starting.txt");
        if (GetFileAttributesW(g_guardPath) != INVALID_FILE_ATTRIBUTES) {
            DeleteFileW(g_guardPath);
            if (on) {
                WritePrivateProfileStringW(L"openxr", L"on", L"0", ini);
                SYSTEMTIME t;
                GetLocalTime(&t);
                wchar_t when[48];
                swprintf_s(when, L"%04d-%02d-%02d %02d:%02d", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute);
                WritePrivateProfileStringW(L"openxr", L"off_after_crash", when, ini);
                on = false;
                was = 0;
                Log("vrcam: openxr - THE LAST START DIED while native OpenXR was starting (the start guard was still there): "
                    "native OpenXR is switched OFF ([openxr] on=0) - the game goes on FlatVR. Switch it on again in D2R VR Authentic Settings > "
                    "Home > 3D in the headset; if it dies again, send Collect logs");
            }
        }
    }
    if ((int)on != was) {
        if (on) Log("vrcam: openxr - [openxr] on=1: the game shows itself in the headset, in stereo from the first pair in first person");
        else if (was == 1) Log("vrcam: openxr - [openxr] on=0: back to FlatVR");
        if (!on && was == 1) g_stopWanted.store(true);
        if (on && g_state.load() == kFailed && !g_final) g_state.store(kIdle);
        was = on;
    }
    g_cfg.on = on;
    wchar_t sp[32];
    GetPrivateProfileStringW(L"openxr", L"space", L"local", sp, 32, ini);
    g_cfg.stage = _wcsicmp(sp, L"stage") == 0;   // (taken when a session starts)
    g_cfg.stopFlatVR = f(L"stop_flatvr", 1.0f) != 0.0f;
    g_cfg.stopFlatVrWatch = f(L"stop_flatvr_watch", 1.0f) != 0.0f;   // (live)
    g_cfg.busyGuard = f(L"busy_guard", 1.0f) != 0.0f;   // the runtime's blocking calls with a limit; no session over a FlatVR that cannot be stopped
    g_cfg.waitFrameMs = (unsigned)std::clamp(f(L"wait_frame_ms", 150.0f), 20.0f, 2000.0f);
    g_cfg.asleepFree = f(L"asleep_free", 1.0f) != 0.0f;   // [openxr] asleep_free
    g_cfg.endOnExit = f(L"end_session_on_exit", 0.0f) != 0.0f;   // (live: read when the game quits)
    g_reapDrainMaxMs.store(std::clamp(f(L"reap_drain_max_ms", 200.0f), 20.0f, 500.0f));   // (chain_reaper.h DrainMs; 20 = as before)
    g_prewarm.store(f(L"prewarm", 1.0f) != 0.0f);   // [openxr] prewarm: the interface's shader / swapchains made ahead (live; the shader at a session's start)
    g_cfg.fovCrop = f(L"fov_crop", 1.0f) != 0.0f;   // on: sharper (square pixels), black above and below (2026-10-10)
    g_cfg.symmetric = f(L"symmetric_fov", 1.0f) != 0.0f;
    {   // [openxr] runtime_fov: each eye exactly as the runtime gives it (off: symmetric_fov / fov_crop as before); live, told when it changes
        static int said = -1;
        g_cfg.runtimeFovMode = std::clamp((int)f(L"runtime_fov", 1.0f), 0, 2);
        g_cfg.runtimeFov = g_cfg.runtimeFovMode == 1;
        if (on && said != g_cfg.runtimeFovMode) {
            if (said >= 0 || g_cfg.runtimeFovMode)
                Log(g_cfg.runtimeFovMode == 1 ? "vrcam: openxr - each eye submitted as the runtime's own view: drawn with one centred frustum that holds both eyes' views, each eye's part "
                                                "of the picture in a swapchain of its own with exactly its fov ([openxr] runtime_fov=1; symmetric_fov and fov_crop do nothing)"
                    : g_cfg.runtimeFovMode == 2 ? "vrcam: openxr - each eye drawn off-axis with exactly the runtime's own angles and submitted whole with them ([openxr] runtime_fov=2; "
                                                  "symmetric_fov and fov_crop do nothing; the game's interface, drawn once for both eyes, may come apart)"
                                                : "vrcam: openxr - each eye drawn with symmetric_fov / fov_crop again ([openxr] runtime_fov=0)");
            said = g_cfg.runtimeFovMode;
        }
    }
    {   // [openxr] fov_override: the angles set by hand (vr/eye_fov.h HandAngles); live, told when they change
        static int said = -1;
        static eyefov::HandAngles saidHand{};
        g_cfg.fovOverride = f(L"fov_override", 0.0f) != 0.0f;
        g_cfg.fovOverrideCentred = f(L"fov_override_centred", 1.0f) != 0.0f;   // ... drawn centred, each eye's part cut whole (1), or off-axis (0); live
        g_cfg.hand = {f(L"fov_outer", 50.0f), f(L"fov_inner", 45.0f), f(L"fov_up", 50.0f), f(L"fov_down", 50.0f)};
        const eyefov::HandAngles& h = g_cfg.hand;
        const int now = g_cfg.fovOverride ? (g_cfg.fovOverrideCentred ? 2 : 1) : 0;
        const bool changed = said != now ||
                             (g_cfg.fovOverride && (h.outer != saidHand.outer || h.inner != saidHand.inner || h.up != saidHand.up || h.down != saidHand.down));
        if (on && changed) {
            if (g_cfg.fovOverride) {
                const eyefov::Angles l = eyefov::FromHand(h, 0);
                const float k = 57.29578f;
                if (g_cfg.fovOverrideCentred) {
                    const eyefov::HandDraw d = eyefov::HandCentred(h);
                    LogF("vrcam: openxr - fov_override ON: each eye submitted whole with the angles set by hand - outer %.2f, inner %.2f, up %.2f, down %.2f "
                         "deg (left eye's fov %.2f %.2f %.2f %.2f, the right eye's its mirror) - both drawn with one centred frustum %.2f %.2f %.2f %.2f, "
                         "each eye's part cut (left x %.3f-%.3f y %.3f-%.3f of the picture), so the game's interface meets in both eyes "
                         "([openxr] fov_override_centred=1; not with frame generation); runtime_fov, symmetric_fov and fov_crop do nothing",
                         -l.l * k, l.r * k, l.u * k, -l.d * k, l.l * k, l.r * k, l.u * k, l.d * k, atanf(d.drawn.l) * k, atanf(d.drawn.r) * k,
                         atanf(d.drawn.u) * k, atanf(d.drawn.d) * k, d.win[0].x0, d.win[0].x1, d.win[0].y0, d.win[0].y1);
                } else {
                    LogF("vrcam: openxr - fov_override ON: both eyes drawn off-axis and submitted whole with the angles set by hand - outer %.2f, inner %.2f, "
                         "up %.2f, down %.2f deg (left eye's fov %.2f %.2f %.2f %.2f, the right eye's its mirror; [openxr] fov_override_centred=0: the "
                         "game's interface, drawn once, comes apart between the eyes; runtime_fov, symmetric_fov and fov_crop do nothing)",
                         -l.l * k, l.r * k, l.u * k, -l.d * k, l.l * k, l.r * k, l.u * k, l.d * k);
                }
            } else if (said >= 0) {
                Log("vrcam: openxr - fov_override off: the runtime's angles again");
            }
            said = now;
            saidHand = h;
        }
    }
    g_cfg.blockLayers = f(L"block_listed_layers", 1.0f) != 0.0f;   // (taken when a session starts, with runtime_fov as it is then)
    g_cfg.blockCrashLayers = f(L"block_crash_layers", 1.0f) != 0.0f;   // (taken when a session starts; any stereo mode)
    g_cfg.ipdFallbackM = std::clamp(f(L"ipd_fallback_mm", 64.0f), 0.0f, 80.0f) * 0.001f;   // eyes located in one place: this gap (0 = off)
    g_cfg.ipdAuto = f(L"ipd_auto", 1.0f) != 0.0f;                                          // the eye distance: the runtime's (1) or the player's own (0), live
    g_cfg.ipdManualM = eyegap::ClampGap(f(L"ipd_mm", eyegap::kDefaultM * 1000.0f) * 0.001f);
    g_cfg.cantedEyes = f(L"canted_eyes", 1.0f) != 0.0f;   // canted displays: both eyes in the head's frame (1), or the old way (0)
    g_cfg.symmetricProjection = GetPrivateProfileIntW(L"render", L"symmetric_projection", 0, ini) != 0;   // (live: OpenFrame centres the pair, CentrePair tells it)
    {   // the menus' distance ([openxr] flat_distance_m; unset, FlatVR's panel distance as before) and the
        // panels': FlatVR's "Screen distance while a panel is open" ([screen] menu_distance_m, D2R VR
        // Settings > UI: F4 body, its default as link.cpp's), 0 = the menus' - it never reached native
        // while flat_distance_m was set, so its slider moved nothing there (2026-10-12)
        wchar_t b[32];
        GetPrivateProfileStringW(L"screen", L"menu_distance_m", L"", b, 32, ini);
        const float menuM = b[0] ? wcstof(b, nullptr) : 1.6f;
        g_cfg.quadM = std::clamp(f(L"flat_distance_m", b[0] && std::isfinite(menuM) && menuM > 0.3f ? menuM : 2.0f), 0.5f, 10.0f);
        g_cfg.panelM = std::isfinite(menuM) && menuM > 0.0f ? std::clamp(menuM, 0.5f, 20.0f) : 0.0f;
    }
    g_cfg.quadWidthM = std::clamp(f(L"flat_width_m", 2.4f), 0.3f, 20.0f);
    {   // [cinema] distance_m, width_m: where world_screen's big screen stands and how wide it is (its height the film's); the key itself is gamestate's
        wchar_t b[32];
        GetPrivateProfileStringW(L"cinema", L"distance_m", L"5", b, 32, ini);
        const float d = wcstof(b, nullptr);
        GetPrivateProfileStringW(L"cinema", L"width_m", L"6", b, 32, ini);
        const cinema::Screen s = cinema::Clamped(d, wcstof(b, nullptr));
        g_cfg.cinemaDistM = s.distance;
        g_cfg.cinemaWidthM = s.width;
        g_cfg.video3d = GetPrivateProfileIntW(L"cinema", L"video_3d", 1, ini) != 0;   // (on since 0.224.1: Serg checked it in the headset)
        GetPrivateProfileStringW(L"cinema", L"video_3d_strength_pct", L"1.6", b, 32, ini);   // (1.6: Serg 2026-11-25, 80% of the first 2 - less depth)
        const float pct = wcstof(b, nullptr);
        g_cfg.video3dPct = std::isfinite(pct) ? std::clamp(pct, 0.0f, 6.0f) : 2.0f;
        GetPrivateProfileStringW(L"cinema", L"video_3d_convergence", L"0.4", b, 32, ini);
        const float conv = wcstof(b, nullptr);
        g_cfg.video3dConv = std::isfinite(conv) ? std::clamp(conv, 0.0f, 1.0f) : 0.4f;
    }
    {
        static float said[3] = {};
        if (on && (g_cfg.quadM != said[0] || g_cfg.panelM != said[1] || g_cfg.quadWidthM != said[2])) {
            said[0] = g_cfg.quadM; said[1] = g_cfg.panelM; said[2] = g_cfg.quadWidthM;
            char panel[96];
            if (g_cfg.panelM > 0.0f) snprintf(panel, sizeof panel, "%.2f m ([screen] menu_distance_m)", g_cfg.panelM);
            else snprintf(panel, sizeof panel, "the same ([screen] menu_distance_m=0)");
            LogF("vrcam: openxr - the flat picture %.2f m wide: menus, loading, F1 and F3 at %.2f m ([openxr] flat_distance_m), a panel open in a game at %s",
                 g_cfg.quadWidthM, g_cfg.quadM, panel);
        }
    }
    g_cfg.leanM = std::clamp(f(L"lean_m", 0.10f), 0.0f, 5.0f);
    g_cfg.handHoldMs = std::clamp(f(L"hand_hold_ms", 1000.0f), 0.0f, 10000.0f);
    {   // eyes by turns (D2R VR Settings > Performance > 3D in the headset > Native OpenXR - eyes by turns)
        static int said = -1;
        const bool turns = IniIntRun(L"stereo", L"afr", 0, ini) != 0 && IniIntRun(L"stereo", L"pair_per_tick", 0, ini) == 0;
        if (on && (int)turns != said) {
            said = turns;
            Log(turns ? "vrcam: openxr - eyes by turns: one eye a game frame, the other as it was last drawn"
                      : "vrcam: openxr - both eyes from one game frame");
        }
        g_cfg.byTurns = turns;
        // [openxr] frame_generation (experimental, OFXR Bridge): Off / FidelityFX / NVIDIA and NVIDIA's options, live into a loaded bridge; on / off at the next start
        framegenlib::Configure(framegen::Read((int)f(L"frame_generation", 0.0f), (int)f(L"frame_generation_preset", 1.0f), (int)f(L"frame_generation_scale", 2.0f)), !turns);
        // the eye not drawn made from pictures already drawn (bearstonem/d2r-pcvr's by turns), live
        const bool warp = IniIntRun(L"stereo", L"turn_warp", 1, ini) != 0;   // (IniIntRun: [autotune]'s eyes-by-turns rung tries these too)
        const bool fromDrawn = IniIntRun(L"stereo", L"turn_from_drawn", 1, ini) != 0;
        static int saidWarp = -1;
        if (on && turns && (int)warp * 2 + (int)fromDrawn != saidWarp) {
            saidWarp = (int)warp * 2 + (int)fromDrawn;
            Log(!warp ? "vrcam: openxr - eyes by turns: the eye not drawn as it was last drawn, the runtime turns it ([stereo] turn_warp=0)"
                : fromDrawn ? "vrcam: openxr - eyes by turns: the eye not drawn made on the GPU - the eye drawn this frame moved across with its depth, "
                              "its own last picture moved with its depth under it ([stereo] turn_warp=1, turn_from_drawn=1)"
                            : "vrcam: openxr - eyes by turns: the eye not drawn made on the GPU from its own last picture moved with its depth "
                              "([stereo] turn_warp=1, turn_from_drawn=0)");
        }
        g_cfg.turnWarp = warp;
        g_cfg.turnFromDrawn = fromDrawn;
        // The made eye's overlays hidden by its own depth, moved with its picture ([stereo] turn_overlay_hide, 1). Off (0.175's
        // turn_overlay_depth=0) nothing hid them there: the medallions showed through the hands every second frame of each eye (the author,
        // test-0176). With it on they had come out doubled (2026-10-20) - by causes since gone: the made depth was the drawn eye's at 4-pixel
        // cells cut at the hand's edges (now to the pixel, turn_warp.cpp), and the eye made's flag was a uniform the next frame overwrote
        // (now its technique, D2R_OverlayMade). The older key turn_overlay_depth is no longer read.
        const bool overlayDepth = GetPrivateProfileIntW(L"stereo", L"turn_overlay_hide", 1, ini) != 0;
        static int saidOv = -1;
        if (on && turns && warp && (int)overlayDepth != saidOv) {
            saidOv = overlayDepth;
            Log(overlayDepth ? "vrcam: openxr - eyes by turns: the made eye's overlays hidden by its own depth, moved with its picture ([stereo] turn_overlay_hide=1)"
                             : "vrcam: openxr - eyes by turns: the made eye's overlays hidden by nothing of the scene ([stereo] turn_overlay_hide=0)");
        }
        g_cfg.turnOverlayDepth = overlayDepth;
        // the author's idea ("draw them only on their native frames", 2026-10-20): the overlays on the eye drawn this frame alone - a
        // test of where a second medallion comes from (vrcam's 10 s overlay line); 1: each eye's own, the eye made's from its camera
        const bool overlaysMade = GetPrivateProfileIntW(L"stereo", L"turn_overlays_made", 1, ini) != 0;
        static int saidMade = -1;
        if (on && turns && warp && (int)overlaysMade != saidMade) {
            saidMade = overlaysMade;
            Log(overlaysMade ? "vrcam: openxr - eyes by turns: the overlays drawn on each eye's own picture, the eye made's from its own camera ([stereo] turn_overlays_made=1)"
                             : "vrcam: openxr - eyes by turns: the overlays drawn on the eye drawn this frame alone, none on the eye made - a test ([stereo] turn_overlays_made=0)");
        }
        g_cfg.turnOverlaysMade = overlaysMade;
        // bearstonem/d2r-pcvr v0.3.24 (MIT): the eye made keeps its own picture where it shows the same surface as the eye drawn - the
        // game's glow round a blade, hair and its effects (spells, flames, Tyrael's wings) have no depth and, moved across from the eye
        // drawn, stood where that eye saw them; live
        const int keepOwn = std::clamp((int)GetPrivateProfileIntW(L"stereo", L"turns_keep_own", turnwarp::kKeepDefault, ini), 0, 4);
        static int saidKeep = -1;
        if (on && turns && warp && fromDrawn && keepOwn != saidKeep) {
            saidKeep = keepOwn;
            static const char* const kSaid[5] = {
                "vrcam: openxr - eyes by turns: the eye made takes the eye drawn's picture wherever it reaches ([stereo] turns_keep_own=0)",
                "vrcam: openxr - eyes by turns: the eye made keeps its own picture where it shows the same surface, round near things ([stereo] turns_keep_own=1)",
                "vrcam: openxr - eyes by turns: the eye made keeps its own picture wherever it shows the same surface ([stereo] turns_keep_own=2)",
                "vrcam: openxr - eyes by turns: the eye made keeps its own picture where it shows the same surface, where the game's effects are ([stereo] turns_keep_own=3)",
                "vrcam: openxr - eyes by turns: the eye made keeps its own picture where it shows the same surface, round near things and where the game's effects are "
                "([stereo] turns_keep_own=4)"};
            Log(kSaid[keepOwn]);
        }
        g_cfg.turnKeepOwn = keepOwn;
        g_cfg.turnKeepGap = std::clamp(fs(L"turns_keep_gap", turnwarp::kKeepGapPx), 1.0f, 1000.0f);
        g_cfg.turnKeepReach = std::clamp(fs(L"turns_keep_reach", turnwarp::kKeepReachPx), 16.0f, 1024.0f);
        g_cfg.turnEffectsLevel = std::clamp(fs(L"turns_effects_level", turnwarp::kEffectsLevel), 1e-4f, 100.0f);
        g_cfg.turnEffectsReach = std::clamp(fs(L"turns_effects_reach", turnwarp::kEffectsReachPx), 0.0f, 512.0f);
        effectslayer::SetWanted(on && turns && warp && fromDrawn && keepOwn >= turnwarp::kKeepEffects);
        // bearstonem/d2r-pcvr v0.3.25-v0.3.28 (MIT), against the doubled picture in the eye made; each on by default, live
        struct TurnFix { const wchar_t* key; bool* to; const char* on; const char* off; };
        const TurnFix fixes[] = {
            {L"turns_sharp", &g_cfg.turnSharp, "vrcam: openxr - eyes by turns: the eye made read sharper (Catmull-Rom) ([stereo] turns_sharp=1)",
             "vrcam: openxr - eyes by turns: the eye made read bilinear, as before ([stereo] turns_sharp=0)"},
            {L"turns_fill", &g_cfg.turnFill, "vrcam: openxr - eyes by turns: no frame-old ghosts in the strips beside near things ([stereo] turns_fill=1)",
             "vrcam: openxr - eyes by turns: the strips beside near things keep the eye's own older picture, as before ([stereo] turns_fill=0)"},
            {L"turns_rims", &g_cfg.turnRims, "vrcam: openxr - eyes by turns: the dark rims round things against the sky go with them ([stereo] turns_rims=1)",
             "vrcam: openxr - eyes by turns: the dark rims round things against the sky stay with the sky, as before ([stereo] turns_rims=0)"}};
        static int saidFix[3] = {-1, -1, -1};
        for (int i = 0; i < 3; ++i) {
            const bool v = IniIntRun(L"stereo", fixes[i].key, 1, ini) != 0;
            if (on && turns && warp && (int)v != saidFix[i]) {
                saidFix[i] = v;
                Log(v ? fixes[i].on : fixes[i].off);
            }
            *fixes[i].to = v;
        }
    }
    g_cfg.bareHands = f(L"bare_hands", 0.0f) != 0.0f;
    {   // the hands without controllers (vr/hand_keep.h, docs/notes/no_controllers.md): each its own key, off by default, live
        static int saidKept = -1, saidBare = -1, saidKey = -1;
        g_cfg.handsKept = f(L"hands_kept", 0.0f) != 0.0f;
        g_cfg.bareHandPoses = f(L"bare_hand_poses", 0.0f) != 0.0f;
        static int saidFront = -1;
        g_cfg.gameFront = f(L"game_front", 0.0f) != 0.0f;
        if (on && (int)g_cfg.gameFront != saidFront) {
            saidFront = g_cfg.gameFront;
            Log(g_cfg.gameFront ? "vrcam: openxr - the game keeps the keyboard without controllers ([openxr] game_front=1): with no controller in either hand and the headset "
                                  "session focused, another program that took the keyboard for 2 s gives it back to the game's window (not D2R VR Settings), and Esc pressed "
                                  "meanwhile is posted to the game's window - the pause menu (Save and Exit) can always be had"
                                : "vrcam: openxr - [openxr] game_front=0: the keyboard stays where Windows puts it, as before");
        }
        const int key = std::clamp((int)f(L"panels_key", 0.0f), 0, 3);
        directinput::SetPanelKey(handkeep::KeyVk(key));
        if (on && (int)g_cfg.handsKept != saidKept) {
            saidKept = g_cfg.handsKept;
            Log(g_cfg.handsKept ? "vrcam: openxr - hands without controllers: kept ([openxr] hands_kept=1, F4) - a hand whose controller is gone keeps its place by the head, "
                                  "following it at most 0.5 m/s, so the wrist medallions, the map in the hand, the allies' portraits and the laser stay; it presses nothing"
                                : "vrcam: openxr - hands without controllers: none ([openxr] hands_kept=0) - a hand with no controller is no hand, as before");
        }
        if (on && (int)g_cfg.bareHandPoses != saidBare) {
            saidBare = g_cfg.bareHandPoses;
            Log(g_cfg.bareHandPoses ? "vrcam: openxr - bare hands place the arms ([openxr] bare_hand_poses=1, F4): a hand the runtime tracks with no controller in it places its arm and "
                                      "what hangs off it (its pose, or its palm joint), presses nothing in the game; its pinch reaches only the headset settings and the skill panel while one is up"
                                    : "vrcam: openxr - bare hands place nothing ([openxr] bare_hand_poses=0), as before");
        }
        if (on && key != saidKey) {
            saidKey = key;
            LogF("vrcam: openxr - the panels' key ([openxr] panels_key): %s%s", handkeep::KeyName(key),
                 key ? " - with the game in front it asks for the skill panel / the headset settings as the right stick's long press does" : "");
        }
    }
    g_cfg.handTrackers = (int)f(L"hand_trackers", 2.0f);   // (taken at the next session start)
    g_cfg.handSpace = (int)f(L"hand_space", 2.0f);   // live
    g_cfg.roomByHead = (int)f(L"room_by_head", 2.0f);   // live
    g_cfg.frameProfile = f(L"frame_profile", 1.0f) != 0.0f;   // (taken at the next session start)
    {   // [render] foveated + foveated_gaze: asked of the runtime when a session starts (read again there, eye_gaze_ask.h); switched on during a
        // session that did not ask, the log says it waits for the next one
        const eyegazeask::Keys now = eyegazeask::Read(ini);
        g_cfg.eyeGaze = eyegazeask::Wanted(now);
        if (g_session && eyegazeask::RestartNeeded(now, g_gazeOffered.load(), g_gazeExt, &g_gazeRestartTold))
            Log("vrcam: openxr - eye gaze: [render] foveated and foveated_gaze are on now, but this headset session started without them - the runtime "
                "offers the gaze, it is asked only when a session starts: restart the game for the sharp area to follow the eyes (until then, the lens centre)");
    }
    {
        g_cfg.indexGripForce = f(L"index_grip_force", 0.0f) != 0.0f;   // live
        static int said = 0;   // (off at the start: not a word)
        if (on && (int)g_cfg.indexGripForce != said) {
            said = g_cfg.indexGripForce;
            Log(g_cfg.indexGripForce ? "vrcam: openxr - Valve Index: the grip is how hard you squeeze ([openxr] index_grip_force)"
                                     : "vrcam: openxr - Valve Index: the grip is the fingers round the handle, as before");
        }
    }
    g_cfg.menusWaitTracking = f(L"menus_wait_tracking", 1.0f) != 0.0f;   // live
    {   // the laser on the menus (D2R VR Settings > Stereo > Native OpenXR), live
        g_cfg.laser = f(L"laser", 0.0f) != 0.0f;
        g_cfg.laserHand = f(L"laser_hand", 1.0f) != 0.0f ? 1 : 0;
        static int said = 0;   // (off at the start: not a word)
        const int now = g_cfg.laser ? 1 + g_cfg.laserHand : 0;
        if (on && now != said) {
            said = now;
            LogF("vrcam: openxr - laser on the menus and panels: %s ([openxr] laser, laser_hand)",
                 !g_cfg.laser ? "off" : g_cfg.laserHand ? "the right hand" : "the left hand");
        }
        // the game's item tooltip at once under the laser: its hooks go in with the laser's (panelinput::Install), unticked they pass through
        g_cfg.laserTooltips = false;   // 0.197.1: off whatever [openxr] laser_tooltips says - the tooltip hooks left out while a freeze in the game's text layout is looked into (was: f(L"laser_tooltips", 0.0f) != 0.0f)
        g_cfg.laserCompareHold = f(L"laser_compare_hold", 1.0f) != 0.0f;
        {   // [hud] map_top_down / map_rotate / map_compass: the map in the hand (F4), live
            g_cfg.mapTopDown = GetPrivateProfileIntW(L"hud", L"map_top_down", 0, ini) != 0;
            g_cfg.mapRotate = GetPrivateProfileIntW(L"hud", L"map_rotate", 0, ini) != 0;
            g_cfg.mapCompass = GetPrivateProfileIntW(L"hud", L"map_compass", 0, ini) != 0;
            g_cfg.mapClickBig = GetPrivateProfileIntW(L"hud", L"map_click_big", 1, ini) != 0;
            g_cfg.mapStickZoom = GetPrivateProfileIntW(L"hud", L"map_stick_zoom", 1, ini) != 0;
            static int saidZoom = 0;
            if ((int)g_cfg.mapStickZoom != saidZoom) {
                saidZoom = g_cfg.mapStickZoom;
                Log(g_cfg.mapStickZoom ? "vrcam: openxr - the map (F4): the right laser on it + the right stick up / down zooms it in / out ([hud] map_stick_zoom=1)"
                                       : "vrcam: openxr - the map (F4): no zoom by the stick ([hud] map_stick_zoom=0)");
            }
            g_cfg.mapBigOnHand = GetPrivateProfileIntW(L"hud", L"map_big_on_hand", 0, ini) != 0;
            g_cfg.mapTwoSizes = GetPrivateProfileIntW(L"hud", L"map_two_sizes", 1, ini) != 0;
            g_cfg.mapBesideInv = GetPrivateProfileIntW(L"hud", L"map_beside_inventory", 0, ini) != 0;
            g_cfg.mapBigFollow = GetPrivateProfileIntW(L"hud", L"map_big_follow", 0, ini) != 0;
            g_cfg.mapBigGrab = GetPrivateProfileIntW(L"hud", L"map_big_grab", 0, ini) != 0;
            g_cfg.mapBigKeep = GetPrivateProfileIntW(L"hud", L"map_big_keep", 0, ini) != 0;
            static int saidKeep = 0;
            if ((int)g_cfg.mapBigKeep + 1 != saidKeep) {
                saidKeep = (int)g_cfg.mapBigKeep + 1;
                Log(g_cfg.mapBigKeep ? "vrcam: openxr - the big map (F4): stays up while you fight - the right trigger is the laser's only on it, pointed away it attacks; a click on it closes it ([hud] map_big_keep=1)"
                                     : "vrcam: openxr - the big map (F4): any trigger press but its Rotate button puts it back in the hand ([hud] map_big_keep=0)");
            }
            g_cfg.mapHandFull = GetPrivateProfileIntW(L"hud", L"map_hand_full", 0, ini) != 0;
            static int saidFull = 0;
            if ((int)g_cfg.mapHandFull + 1 != saidFull) {
                saidFull = (int)g_cfg.mapHandFull + 1;
                Log(g_cfg.mapHandFull ? "vrcam: openxr - the map (F4): the whole map on the left hand all the time, kept while you fight; a menu takes it down, it comes back ([hud] map_hand_full=1)"
                                      : "vrcam: openxr - the map (F4): the small map in the hand ([hud] map_hand_full=0)");
            }
            auto hf = [&](const wchar_t* key, float def) {
                wchar_t b[64], d[64];
                swprintf_s(d, L"%g", def);
                GetPrivateProfileStringW(L"hud", key, d, b, 64, ini);
                wchar_t* end = nullptr;
                const float v = wcstof(b, &end);
                return end != b && std::isfinite(v) ? v : def;
            };
            g_cfg.bigDistM = std::clamp(hf(L"map_big_dist_m", maplaser::kDistM), 0.3f, 4.0f);
            g_cfg.bigSideDeg = std::clamp(hf(L"map_big_side_deg", 0.0f), -180.0f, 180.0f);
            g_cfg.bigUpM = std::clamp(hf(L"map_big_up_m", maplaser::kUpM), -1.5f, 1.5f);
            static int saidPlace = 0;
            const int placeNow = (g_cfg.mapBigFollow ? 1 : 0) | (g_cfg.mapBigGrab ? 2 : 0);
            if (placeNow != saidPlace) {
                saidPlace = placeNow;
                LogF("vrcam: openxr - the big map in front: %s; %s ([hud] map_big_follow %d, map_big_grab %d; kept %.2f m, %.0f deg, %+.2f m)",
                     g_cfg.mapBigFollow ? "kept in the room, it comes round after the gaze lazily, its height fixed" : "put where the gaze was at the click",
                     g_cfg.mapBigGrab ? "the right laser + grip moves it, the stick nearer / farther, kept where it is let go" : "not moved by hand",
                     (int)g_cfg.mapBigFollow, (int)g_cfg.mapBigGrab, g_cfg.bigDistM, g_cfg.bigSideDeg, g_cfg.bigUpM);
            }
            static int saidHand = 0;
            const int handNow = (g_cfg.mapBigOnHand ? 1 : 0) | (g_cfg.mapBesideInv ? 2 : 0) | (g_cfg.mapTwoSizes ? 4 : 0) | 8;
            if (handNow != saidHand) {
                saidHand = handNow;
                const bool held = maplaser::FrontButton(g_cfg.mapBigOnHand, g_cfg.mapTwoSizes, g_cfg.mapHandFull);
                LogF("vrcam: openxr - the map and the left hand (F4): the big map %s; with the inventory on the hand the map %s ([hud] map_big_on_hand %d, "
                     "map_two_sizes %d, map_beside_inventory %d)",
                     held ? "held on the left hand, a button to the front" : g_cfg.mapTwoSizes ? "in front at the orb's click, a click on it back to the orb (two sizes)" : "in front",
                     g_cfg.mapBesideInv ? "beside it" : "where it always is", (int)g_cfg.mapBigOnHand, (int)g_cfg.mapTwoSizes, (int)g_cfg.mapBesideInv);
            }
            static int saidBig = 0;
            if ((int)g_cfg.mapClickBig != saidBig) {
                saidBig = g_cfg.mapClickBig;
                Log(g_cfg.mapClickBig ? "vrcam: openxr - the map in the hand (F4): the right laser points at it, a click shows the game's big map in front ([hud] map_click_big=1)"
                                      : "vrcam: openxr - the map in the hand (F4): no laser on it ([hud] map_click_big=0)");
            }
            static int said = 0;   // (all off at the start: not a word)
            const int now = (g_cfg.mapTopDown ? 1 : 0) | (g_cfg.mapRotate ? 2 : 0) | (g_cfg.mapCompass ? 4 : 0);
            if (now != said) {
                said = now;
                LogF("vrcam: openxr - the map in the hand (F4): %s, %s ([hud] map_top_down %d, map_rotate %d, map_compass %d)",
                     g_cfg.mapRotate ? "from above, turned so the way you look is up" : g_cfg.mapTopDown ? "from above, the map's up up" : "as the game draws it",
                     g_cfg.mapCompass ? "a compass over it" : "no compass", (int)g_cfg.mapTopDown, (int)g_cfg.mapRotate, (int)g_cfg.mapCompass);
            }
        }
        panelinput::WantTooltips(g_cfg.laserTooltips);
        panelinput::WantCompareHold(g_cfg.laserCompareHold);
        static int saidTip = 0;
        if (on && g_cfg.laser && (int)g_cfg.laserTooltips != saidTip) {
            saidTip = g_cfg.laserTooltips;
            LogF("vrcam: openxr - laser: the game's item tooltip %s ([openxr] laser_tooltips)",
                 g_cfg.laserTooltips ? "at once, with the equipped-item comparison and no Shift" : "after the game's own delay");
        }
        // a real key lets the game take its keyboard layout for a moment, so its text boxes take typed letters (vr/typed_keys.h; after
        // bearstonem/d2r-pcvr 34f20a8, MIT); live
        const bool typing = f(L"laser_typing", 1.0f) != 0.0f;
        panelinput::WantTyping(typing);
        static int saidTyping = -1;
        if (on && g_cfg.laser && (int)typing != saidTyping) {
            saidTyping = typing;
            LogF("vrcam: openxr - laser: a key typed on the keyboard %s ([openxr] laser_typing)",
                 typing ? "lets the game take its keyboard layout, its text boxes take the letters"
                        : "is held in the controller layout like the laser's mouse, as before (text boxes take nothing)");
        }
        // a grip the laser took, tapped, is the menu's own bumper (the tabbed menu's page): vr/laser_grip_tap.h
        g_cfg.laserGripTap = f(L"laser_grip_tap", 1.0f) != 0.0f;
        static int saidGrip = -1;
        if (on && g_cfg.laser && (int)g_cfg.laserGripTap != saidGrip) {
            saidGrip = g_cfg.laserGripTap;
            LogF("vrcam: openxr - laser: a grip tapped over a menu %s ([openxr] laser_grip_tap, F4)",
                 g_cfg.laserGripTap ? "is the game's bumper - LB / RB turn the tabbed menu's page, the stash's, a trader's" : "is the laser's only, as before");
        }
    }
    {   // F1 and F3 in real 3D (D2R VR Settings > Stereo > Native OpenXR), live: unticked the flat picture, as before
        g_cfg.views3d = f(L"views_3d", 1.0f) != 0.0f;
        static int said = -1;
        if (on && (int)g_cfg.views3d != said) {
            said = g_cfg.views3d;
            Log(g_cfg.views3d ? "vrcam: openxr - F1 (a window onto the game) and F3 (the game on your floor) in 3D with the headset's own eyes ([openxr] views_3d=1)"
                              : "vrcam: openxr - F1 and F3 as the flat picture ([openxr] views_3d=0)");
        }
    }
    {   // the game's pointer on F1's and F3's ground (D2R VR Settings > Stereo > Native OpenXR), live; only drawn - the mouse is not touched
        g_cfg.pointer3d = f(L"pointer_3d", 1.0f) != 0.0f;
        static int said = -1;
        if (on && (int)g_cfg.pointer3d != said) {
            said = g_cfg.pointer3d;
            Log(g_cfg.pointer3d ? "vrcam: openxr - F1 and F3 in 3D: the game's mouse pointer is drawn on the ground where its mouse points ([openxr] pointer_3d=1)"
                                : "vrcam: openxr - F1 and F3 in 3D: no pointer drawn ([openxr] pointer_3d=0)");
        }
    }
    {   // a menu in F4 as a panel, the world in stereo (D2R VR Settings > UI: F4 body > Menus), live
        g_cfg.menu3d = f(L"menu_3d", 1.0f) != 0.0f;
        g_cfg.vrResUi = GetPrivateProfileIntW(L"render", L"vr_resolution_ui", 1, ini) != 0;
        g_cfg.bandIcons = GetPrivateProfileIntW(L"render", L"ui_band_corner_icons", 1, ini) != 0;   // [render] ui_band_corner_icons (live)
        static int saidIcons = -1;   // (said once at the start either way)
        if ((int)g_cfg.bandIcons != saidIcons) {
            saidIcons = g_cfg.bandIcons;
            Log(g_cfg.bandIcons ? "vrcam: openxr - a menu's panel in F4: a square and a 16:9 icon over its top right corner - the laser's click switches the interface between "
                                  "the whole picture and the 16:9 band ([render] ui_band_corner_icons=1, writes [render] ui_band_16x9)"
                                : "vrcam: openxr - no layout icons over a menu's panel ([render] ui_band_corner_icons=0)");
        }
        g_cfg.menuUnveil = GetPrivateProfileIntW(L"render", L"menu_unveil", 1, ini) != 0;   // [render] menu_unveil (live; on since 0.215)
        static int saidUnveil = -1;   // (said once at the start either way)
        if ((int)g_cfg.menuUnveil != saidUnveil) {
            saidUnveil = g_cfg.menuUnveil;
            Log(g_cfg.menuUnveil ? "vrcam: openxr - a menu's panel over the whole canvas without the game's dark veil round its panels ([render] menu_unveil=1)"
                                 : "vrcam: openxr - a menu's panel over the whole canvas as the game draws it, its dark veil kept ([render] menu_unveil=0)");
        }
        g_cfg.nameKeyboard = f(L"name_keyboard", 0.0f) != 0.0f;   // [openxr] name_keyboard (live)
        g_cfg.multiKeyboard = f(L"multiplayer_keyboard", 1.0f) != 0.0f;   // [openxr] multiplayer_keyboard (live)
        g_cfg.keyboardGameLook = f(L"keyboard_game_look", 1.0f) != 0.0f;  // [openxr] keyboard_game_look (live)
        static int said = -1;
        if (on && (int)g_cfg.menu3d != said) {
            said = g_cfg.menu3d;
            Log(g_cfg.menu3d ? "vrcam: openxr - menus in F4 as a panel in front, the world in stereo behind it ([openxr] menu_3d=1)"
                             : "vrcam: openxr - menus in F4 as the flat picture ([openxr] menu_3d=0)");
        }
    }
    {   // the right grip + the right stick bring a game panel nearer / farther (D2R VR Settings > UI: F4 body > Menus), live
        g_cfg.menuZoom = f(L"menu_zoom", 1.0f) != 0.0f;
        g_cfg.menuZoomSpeed = std::clamp(f(L"menu_zoom_speed_mps", menuzoom::kSpeedDefault), menuzoom::kSpeedMin, menuzoom::kSpeedMax);
        static int said = -1;
        if (on && (int)g_cfg.menuZoom != said) {
            said = g_cfg.menuZoom;
            if (g_cfg.menuZoom)
                LogF("vrcam: openxr - a game panel in F4 (inventory, stash, trader...): the right grip held + the right stick forward / back bring it nearer / farther "
                     "at %.2f m/s, written to [screen] menu_distance_m on letting go ([openxr] menu_zoom=1)", g_cfg.menuZoomSpeed);
            else
                Log("vrcam: openxr - the right grip + stick leave a game panel's distance alone ([openxr] menu_zoom=0)");
        }
    }
    {   // a grip that starts on a game panel carries it, nearer / farther by the hand in / out (D2R VR Settings > UI: F4 body > Menus), live
        g_cfg.panelGrab = f(L"panel_grab", 0.0f) != 0.0f;
        if (!g_pgrabSaving.load()) {   // (while a let-go is being written, the place in hand is the newer one)
            panelgrab::Kept k;
            k.distM = std::clamp(f(L"panel_grab_dist_m", 0.0f), 0.0f, panelgrab::kMaxM);
            k.sideRad = std::clamp(f(L"panel_grab_side_deg", 0.0f), -180.0f, 180.0f) / 57.2957795f;
            k.upM = std::clamp(f(L"panel_grab_up_m", 0.0f), -2.0f, 2.0f);
            k.ok = k.distM > 0.0f;
            g_cfg.panelKept = k;
        }
        static int said = -1;
        if (on && (int)g_cfg.panelGrab != said) {
            said = g_cfg.panelGrab;
            if (g_cfg.panelGrab)
                LogF("vrcam: openxr - a game panel in F4 (inventory, stash, trader...): a grip that starts on it carries it, the hand in / out (or its stick) "
                     "brings it nearer / farther %.0fx; kept %s ([openxr] panel_grab=1; menu_zoom steps aside)", panelgrab::kPushGain,
                     g_cfg.panelKept.ok ? "where it was let go last" : "nowhere yet - it opens in front");
            else
                Log("vrcam: openxr - game panels stay where they hang, no grip carries them ([openxr] panel_grab=0)");
        }
    }
    {   // the inventory on the left hand away from town (D2R VR Settings > UI: F4 body > Menus), live
        g_cfg.handInv = f(L"hand_inventory", 0.0f) != 0.0f;
        g_cfg.handInvWidthM = handinv::Width(f(L"hand_inventory_width_m", handinv::kWidthDefault));
        g_cfg.handInvFront = f(L"hand_inventory_front", 0.0f) != 0.0f;
        if (!g_frontSaving.load() && g_frontSaveWant.load() < 0) g_handFront.store(g_cfg.handInvFront);   // (the button's own write under way: its choice stands)
        static int said = -1;
        static float saidW = 0.0f;
        if (on && ((int)g_cfg.handInv != said || (g_cfg.handInv && g_cfg.handInvWidthM != saidW))) {
            said = g_cfg.handInv;
            saidW = g_cfg.handInvWidthM;
            if (g_cfg.handInv)
                LogF("vrcam: openxr - away from town the inventory hangs on the LEFT hand (%.2f m wide), the right hand's laser picks, the left stick walks on; "
                     "in town in front as before ([openxr] hand_inventory=1, F4)", g_cfg.handInvWidthM);
            else
                Log("vrcam: openxr - the inventory in front everywhere ([openxr] hand_inventory=0)");
        }
    }
    directinput::LoadSettings(ini);   // [openxr] direct_input and the [direct] layout: the plugin's own controls
    roomwalkwire::LoadSettings(ini);  // [openxr] roomscale_walk: your steps in the room walk the hero (vr/room_walk.h)
    {   // a settings panel in the headset (the long press of the right stick click), live
        g_cfg.headsetSettings = f(L"headset_settings", 0.0f) != 0.0f;
        // [debug] settings_two_grip_chord (off): the old both-grips + click chord. The author (2026-10-23): "no combinations with the two grips, they must be ignored" - a
        // two-hander is held by both grips, and the armed chord took both stick clicks from the game
        g_cfg.twoGripChord = ini && GetPrivateProfileIntW(L"debug", L"settings_two_grip_chord", 0, ini) != 0;
        skillwheel::SetTwoGripChord(g_cfg.twoGripChord);
        static int said = -1;
        const int now = g_cfg.headsetSettings ? (g_cfg.twoGripChord ? 2 : 1) : 0;
        if (on && now != said) {
            said = now;
            Log(now == 2 ? "vrcam: openxr - settings in the headset: the long press of the right stick click opens them; both grips squeezed + a thumbstick click too ([debug] settings_two_grip_chord=1)"
                : now == 1 ? "vrcam: openxr - settings in the headset: the long press of the right stick click opens them; both grips held mean nothing ([openxr] headset_settings=1)"
                           : "vrcam: openxr - settings panel in the headset: off ([openxr] headset_settings=0)");
        }
    }
    {   // BodyWalk's gesture runes and the hand's trail in the headset (D2R VR Settings > Controls > Gestures), live; F4 only
        g_cfg.runesDraw = f(L"runes_draw", 0.0f) != 0.0f;
        static int said = 0;   // (off at the start: not a word)
        if (on && (int)g_cfg.runesDraw != said) {
            said = g_cfg.runesDraw;
            Log(g_cfg.runesDraw ? "vrcam: openxr - gesture runes: BodyWalk's runes and the hand's trail are drawn in the headset, F4 only ([openxr] runes_draw=1)"
                                : "vrcam: openxr - gesture runes: off ([openxr] runes_draw=0)");
        }
    }
    {   // controller vibration (D2R VR Settings > Stereo > Native OpenXR), live; only with a session of ours, so only with [openxr] on
        g_cfg.haptics = f(L"haptics", 0.0f) != 0.0f;
        const float sc = f(L"haptics_scale", 1.0f);
        g_cfg.hapticsScale = std::isfinite(sc) ? std::clamp(sc, 0.1f, 2.0f) : 1.0f;
        haptics::Configure(on && g_cfg.haptics, g_cfg.hapticsScale);
        g_cfg.hapticsHands = f(L"haptics_hand_actions", 1.0f) != 0.0f;   // (taken at the next session start)
        g_cfg.hapticsStop = f(L"haptics_stop", 1.0f) != 0.0f;            // live
        haptics::SetMotorChoice((int)f(L"haptics_motor", 0.0f));         // live: 0 by the headset's name, 1 plain, 2 weak (the low-life beat lifted for the PlayStation VR2 Sense)
        {   // live: the frequency of an Index hand's pulses (0 = unspecified, as before; other controllers always unspecified)
            const float hz = f(L"haptics_index_frequency_hz", (float)xrprofiles::kIndexHapticHzDefault);
            g_cfg.hapticsIndexHz = std::isfinite(hz) ? (int)std::clamp(hz, 0.0f, (float)xrprofiles::kIndexHapticHzMax) : xrprofiles::kIndexHapticHzDefault;
        }
        haptics::Extras x;   // the Vibration tab's extra pulses (vr/haptics.h), each off by default, live
        x.touch = f(L"haptics_touch", 0.0f) != 0.0f;
        x.hitLong = f(L"haptics_hit_long", 0.0f) != 0.0f;
        x.spell = f(L"haptics_spell", 0.0f) != 0.0f;
        x.lowMana = f(L"haptics_low_mana", 0.0f) != 0.0f;
        x.lowManaPct = f(L"haptics_low_mana_pct", 10.0f);
        x.gameRumble = f(L"haptics_game_rumble", 0.0f) != 0.0f;
        x.gameRumbleScale = f(L"haptics_game_rumble_scale", 1.0f);
        x.padMute = on && f(L"haptics_pad_mute", 0.0f) != 0.0f;   // (only with a session of ours: the controllers are then the game's)
        haptics::ConfigureExtras(x);
    }
    {   // [render] vr_resolution_px (a square's side) and vr_resolution (the older mode), live: render_size.h reads the two together
        const int mode = IniIntRun(L"render", L"vr_resolution", 0, ini);
        const int px = IniIntRun(L"render", L"vr_resolution_px", 0, ini);
        g_cfg.vrPick = rendersize::FromIni(mode, px);
        g_cfg.menuWide = GetPrivateProfileIntW(L"render", L"menu_wide", 1, ini) != 0;   // [render] menu_wide (live)
        // [render] vram_guard (vr/vram_guard.h, live, off = as before): the render size lowered when the game's video memory runs over its budget
        // [render] vram_guard_game_scale: with it the guard runs in the flat game too (no size of ours there: only the game's Resolution Scale)
        const bool guardScale = GetPrivateProfileIntW(L"render", L"vram_guard_game_scale", 0, ini) != 0;
        vrres::SetVramGuardOptions(GetPrivateProfileIntW(L"render", L"vram_guard_early", 1, ini) != 0, guardScale,
                                   GetPrivateProfileIntW(L"render", L"vram_guard_small_floor", 1, ini) != 0,
                                   GetPrivateProfileIntW(L"render", L"vram_guard_precheck", 1, ini) != 0);
        vrres::SetVramGuard((on || guardScale) && GetPrivateProfileIntW(L"render", L"vram_guard", 1, ini) != 0);
        if (!g_headsetPath[0]) {   // what the runtime says of the headset goes beside the ini for D2R VR Settings (WriteHeadsetInfo)
            wcscpy_s(g_headsetPath, ini);
            if (wchar_t* slash = wcsrchr(g_headsetPath, L'\\')) slash[1] = 0;
            wcscat_s(g_headsetPath, L"d2r_vr_headset.ini");
        }
    }
    // [openxr] skill_wheel: the controller's eight skill slots as a wheel in the headset (vr/skill_wheel.h), live; its panel's place is tunable
    {
        const bool wheelOn = on && f(L"skill_wheel", 0.0f) != 0.0f;
        // [openxr] skill_panel_game_look: the tiles' window in the game's own art (read by the panel's painter from d2r_vr_game_ui beside the plugin,
        // which D2R VR Authentic Settings makes from the player's game); off, or no such folder: our look. Live (the next picture of the panel).
        gameui::SetLog(&Log);
        gameui::SetOn(wheelOn && f(L"skill_panel_game_look", 0.0f) >= 0.5f);   // (before Configure: the window's layout asks for it)
        {   // [openxr] hands_over_panels: what is nearer than the skill panel (the hands, the weapon) drawn over it on its Gestures tab, by the scene's depth (vr/near_overlay.h)
            const int asked = nearoverlay::ModeOf(f(L"hands_over_panels", 1.0f));
            const int want = wheelOn ? asked : 0;   // (the Gestures tab is the skill panel's)
            const float dist = f(L"skill_wheel_distance_m", 0.8f);
            g_cfg.nearPanelM = std::isfinite(dist) ? std::clamp(dist, 0.4f, 3.0f) : 0.8f;
            static int said = -1;
            if (on && want != said) {
                said = want;
                Log(want == nearoverlay::kGesturesTab
                        ? "vrcam: openxr - hands over the panel: the Gestures tab only ([openxr] hands_over_panels=1) - while the skill panel is up on its Gestures tab "
                          "in F4, what is nearer than the window (the hands, the weapon) is drawn over it by the scene's depth; the other tabs, every other menu and "
                          "play: nothing of it (no pass, no swapchains)"
                        : "vrcam: openxr - hands over the panel: off - the panels lie over the hands");
            }
            g_cfg.handsOverPanels = want;
        }
        skillwheel::Configure(wheelOn, g_cfg.laserHand, wheelOn ? f(L"skill_wheel_distance_m", 0.8f) : 0.8f, wheelOn ? f(L"skill_wheel_width_m", 0.8f) : 0.8f,
                              wheelOn && f(L"skill_panel_style", 0.0f) >= 0.5f ? 1 : 0, wheelOn ? f(L"skill_tiles_width_m", 0.9f) : 0.9f, ini,
                              g_cfg.headsetSettings);   // ([openxr] headset_settings with the tiles' look: the panel has the Settings tab)
    }
    {
        const float b = f(L"brightness", 1.0f);
        g_cfg.brightness = std::isfinite(b) ? std::clamp(b, 0.2f, 2.0f) : 1.0f;
        static float said = 1.0f;
        if (on && g_cfg.brightness != said) {
            said = g_cfg.brightness;
            LogF("vrcam: openxr - brightness %.2f%s", said, g_colorScaleExt || g_state.load() == kIdle ? "" : " (the runtime cannot: no colour scale)");
        }
    }
}

bool On() { return g_cfg.on && g_state.load() != kFailed; }
bool Views3dOn() { return On() && g_cfg.views3d; }
void SetPointerAt(PointerAtFn fn) { g_pointerAt = fn; }
void SetViewsMode(int mode) { g_viewsMode = mode >= kViewsHead && mode <= kViewsRoom ? mode : kViewsHead; }
bool Running() { return g_running.load(); }
float LeanM() { return g_cfg.leanM; }
void HoldBody() { g_bodyHeldAt.store(GetTickCount64()); }
bool ByTurns() { return g_cfg.on && g_cfg.byTurns; }
void SetReplayAtStart(bool in) { g_replayAtStart.store(in); }
bool StopPending() { return g_stopWanted.load() && g_state.load() != kIdle; }
void Recenter() { g_recentre.store(true); }
void SetLaserWanted(bool menus) { g_laserWanted.store(menus); }
bool LaserOn() { return g_cfg.on && g_cfg.laser; }
bool Menu3dOn() { return g_cfg.on && g_cfg.menu3d; }
bool Menu3dWanted() { return g_cfg.menu3d; }
bool HandInventoryOn() { return g_cfg.on && g_cfg.handInv && g_cfg.menu3d; }
void SetHandInventory(bool up) {
    if (!g_handInvUp.exchange(up) || up) return;
    g_handInvHung.store(false);   // (the next time it hangs there is told again; in front or on the hand as the button last left it)
    g_cutReset.store(true);       // and its window found afresh
}
bool HandInventoryHung() { return g_handInvUp.load() && g_handInvHung.load(); }
bool HeadsetSettingsOpen() { return g_hsOpen.load(); }
bool KeepGameInFront() {
    const ULONGLONG at = g_frontWantedAt.load();
    return g_cfg.gameFront && at && GetTickCount64() - at < 500;
}
bool LaserWanted(int* hand) {
    *hand = g_cfg.laserHand;
    return g_cfg.laser;
}
void MenuPanelSize(float* widthM, float* distanceM) {
    *widthM = g_cfg.quadWidthM;
    *distanceM = g_cfg.panelM > 0.0f ? g_cfg.panelM : g_cfg.quadM;
}
void SetPanelOpen(bool open) {
    if (g_panelOpen.exchange(open) == open || !g_cfg.on || !(g_cfg.panelM > 0.0f) || g_cfg.panelM == g_cfg.quadM) return;
    LogF("vrcam: openxr - %s: the flat picture to %.2f m", open ? "a panel open" : "the panel closed", open ? g_cfg.panelM : g_cfg.quadM);
}

void Stop(bool final);
void HookProcessExit();
// The stop asked for, taken now - not while a start is under way (it holds g_lock inside the runtime: vr/exit_end.h TakeStopNow); it stays asked for then.
bool TakeStop() {
    if (!g_stopWanted.load()) return false;
    if (!exitend::TakeStopNow(g_state.load() == kStarting)) {
        static std::atomic<ULONGLONG> told{0};
        const ULONGLONG now = GetTickCount64();
        if (now - told.load() > 5000) { told.store(now); Log("vrcam: openxr - a stop is asked for while the session is still starting: taken once the start is through"); }
        return false;
    }
    return g_stopWanted.exchange(false);
}
// The session started on the game's device and queue (a worker thread), once.
void Start(ID3D12Device* dev, ID3D12CommandQueue* queue) {
    if (g_state.load() != kIdle || !dev || !queue) return;
    if (g_cfg.endOnExit) HookProcessExit();   // [openxr] end_session_on_exit: the process's exit ends what is left of the runtime's (exit_end.h)
    if (const uint64_t at = g_exitAt.load()) {   // [openxr] end_session_on_exit: the game is closing - its presents go on a while, no session over them
        if (exitend::HoldStart(at, GetTickCount64())) {
            static uint64_t told = 0;
            if (told != at) { told = at; Log("vrcam: openxr - no new session: the game is closing (end_session_on_exit)"); }
            return;
        }
        if (g_exitAt.exchange(0)) Log("vrcam: openxr - the game did not close in 30 s after its quit (a dialog cancelled?): a session again");
    }
    if (g_goneBusy.load() > 0) {   // the last session's end still on its own thread: one instance at a time - tried again at the next present
        static ULONGLONG told = 0;
        if (GetTickCount64() - told > 5000) { told = GetTickCount64(); Log("vrcam: openxr - a new session waits for the last one's end to finish"); }
        return;
    }
    gpufault::Watch(dev);   // (vrcam does it from every present; here too, for a session that starts first)
    g_dev = dev;
    g_queue = queue;
    g_state.store(kStarting);
    GuardSet();   // gone once the session runs (90 frames) or ends cleanly
    Log("vrcam: openxr - starting the session");
    if (HANDLE h = CreateThread(nullptr, 0, StartThread, nullptr, 0, nullptr)) CloseHandle(h);
    else g_state.store(kFailed);
}

bool BeginPair(ID3D12Device* dev, ID3D12CommandQueue* queue) {
    if (TakeStop()) Stop(false);
    if (!On()) return false;
    if (gpufault::Check(g_dev, "the start of a pair") && DeviceLost()) { g_pairOpen.store(false); return false; }   // (one call a pair into the runtime: is the device there?)
    if (g_state.load() == kIdle) { if (dev && queue) Start(dev, queue); return false; }
    if (g_state.load() != kCreated) { g_pairYawAt.store(0); return false; }
    // Two passes before the replay is on (or without it): it has no device and queue yet - the
    // session's are the game's (OnPresent started it with them). Stereo from the first pair, not
    // 240 pairs later as the flat picture, eye after eye (2026-10-10).
    if (!dev) dev = g_dev;
    if (!queue) queue = g_queue;
    g_pairSpent = false;
    if (dev != g_dev || queue != g_queue) {
        static bool told = false;
        if (!told) { told = true; LogF("vrcam: openxr - the pair's queue %p is not the session's %p: no stereo pairs, the flat picture only", (void*)queue, (void*)g_queue); }
        return false;
    }
    g_clock = PairTiming{};
    const double b0 = UsNow();
    AcquireSRWLockExclusive(&g_lock);
    const bool open = OpenFrame(kPair);
    const bool ok = open && g_viewsOk && g_fs.shouldRender;
    if (open && !ok) CloseFrame();   // nothing to draw for: an empty frame
    g_pairSpent = open && !ok;
    if (ok) {   // the head these eyes are turned by (PairEyes' Yaw(-g_cYaw) * q), for vrcam's body
        const float r = YawOf(g_views[0].pose.orientation) - g_cYaw;
        g_pairYaw.store(atan2f(sinf(r), cosf(r)));
        g_pairYawAt.store(GetTickCount64());
        g_pairOpen.store(true);
        g_pairMissed.store(false);
    } else {
        // the last good pair's yaw kept while vrcam keeps that pair's eyes (NativeEyes): the
        // body did not go to BodyWalk's zero for a frame and back (2026-10-10)
        g_pairMissed.store(true);
        g_pairOpen.store(false);
    }
    ReleaseSRWLockExclusive(&g_lock);
    g_clock.begin = UsNow() - b0;
    return ok;
}

bool VisibilityMask(int eye, VisMask* out) {   // [render] lens_mask: any thread
    if (eye < 0 || eye > 1 || !out) return false;
    AcquireSRWLockShared(&g_visLock);
    *out = g_vis[eye];
    ReleaseSRWLockShared(&g_visLock);
    return !out->idx.empty();
}
const char* RuntimeName() { return g_runtimeName; }

bool PairLens(int eye, EyeLens* out) {   // [render] foveated: the draw thread, after BeginPair (OpenFrame wrote them)
    if (eye < 0 || eye > 1 || g_kind != kPair || !g_viewsOk || g_pairMode != kViewsHead || !g_lens[eye].ok) return false;
    *out = g_lens[eye];
    out->gazeAvail = g_gazeSys && g_gazeSpace;
    out->gazeOk = false;
    if (g_gazeOk) {   // the gaze's straight-ahead, turned into the frame this eye is drawn in
        const XrQuaternionf& q = g_lensQ[eye];
        const XrVector3f d = Rot({-q.x, -q.y, -q.z, q.w}, Rot(g_gazeQ, {0.0f, 0.0f, -1.0f}));
        if (d.z < -1e-3f && std::isfinite(d.x) && std::isfinite(d.y)) { out->gaze[0] = d.x / -d.z; out->gaze[1] = d.y / -d.z; out->gazeOk = true; }
    }
    return true;
}

bool PairEyes(Eyes* out) {
    if (g_kind != kPair || !g_viewsOk) return false;
    *out = Eyes{};
    out->mode = g_pairMode;
    if (g_pairMode == kViewsWindow) {   // F1: the window's frame (vr/views3d.h) - the camera is the game's, the head only looks through
        if (!g_winOk) return false;
        for (int e = 0; e < 2; ++e) {
            out->pos[e][0] = g_winEyes.mid.x + (e == 0 ? -g_winEyes.half : g_winEyes.half);
            out->pos[e][1] = g_winEyes.mid.y;
            out->pos[e][2] = g_winEyes.mid.z;
            out->quat[e][3] = 1.0f;
            out->tanL[e] = g_winEyes.tanL[e];
            out->tanR[e] = g_winEyes.tanR[e];
            out->tanU[e] = g_winEyes.tanU[e];
            out->tanD[e] = g_winEyes.tanD[e];
        }
        out->winW = g_win.width; out->winH = g_win.height; out->winD = g_win.dist;
        return true;
    }
    if (g_pairMode == kViewsRoom) {   // F3: the eyes as the runtime has them, in the space the layer is submitted in
        for (int e = 0; e < 2; ++e) {
            const XrPosef& p = g_views[e].pose;
            out->pos[e][0] = p.position.x; out->pos[e][1] = p.position.y; out->pos[e][2] = p.position.z;
            out->quat[e][0] = p.orientation.x; out->quat[e][1] = p.orientation.y; out->quat[e][2] = p.orientation.z; out->quat[e][3] = p.orientation.w;
            out->tanL[e] = tanf(g_fovUsed[e].angleLeft);
            out->tanR[e] = tanf(g_fovUsed[e].angleRight);
            out->tanU[e] = tanf(g_fovUsed[e].angleUp);
            out->tanD[e] = tanf(g_fovUsed[e].angleDown);
        }
        out->floorY = g_floorY; out->floorOk = g_floorOk; out->epoch = g_epoch;
        return true;
    }
    const XrQuaternionf back = Yaw(-g_cYaw);
    out->epoch = g_epoch;   // (the room walk starts fresh at a recentre)
    // The height the eyes have standing - where the camera puts the hero's bind-pose eyes. The recentre's height was it always,
    // and a recentre is taken wherever the head happens to be (the session's first frame, F11, the runtime's own): seated there,
    // the player who stood up to measure saw the hero's eyes half a metre under their own - "the character ends up small under
    // me". With a T-pose measurement in force (F4) and the floor known, it is the floor plus the measured eye height: the same
    // floor and the same head the measurement read (vr/body_calibration.h StandingEyeY). Else the recentre's, as before.
    // Played seated ([calibration] seated=1): always the recentre's - sit, recentre (F11, the runtime's, the panel's), and the view is
    // back at the hero's eyes ("I look from the middle of the hero, and recenter does not lift the view", the author, 2026-10-20).
    // (No place for the eyes this frame - held at the recentre's point: the recentre's height, so the camera stays the hero's eyes.)
    const float measuredEye = calib::MeasuredEyeM();
    const bool seated = calib::Seated();
    out->standMeasured = bodycal::StandsOnFloor(g_floorHeldOk, g_floorHeldY, measuredEye, seated);
    out->standSeated = seated;
    const float standY = g_posHeld ? g_cPos.y : bodycal::StandingEyeY(g_cPos.y, g_floorHeldOk, g_floorHeldY, measuredEye, seated);
    if (GetTickCount64() - g_bodyHeldAt.load() >= 2500) {   // the body follows the head once it leans farther than lean_m (unless the room walk holds it)
        const float mx = 0.5f * (g_views[0].pose.position.x + g_views[1].pose.position.x);
        const float mz = 0.5f * (g_views[0].pose.position.z + g_views[1].pose.position.z);
        const float dx = mx - g_bodyX, dz = mz - g_bodyZ, d = sqrtf(dx * dx + dz * dz);
        if (d > g_cfg.leanM && d > 1e-6f) { const float k = 1.0f - g_cfg.leanM / d; g_bodyX += dx * k; g_bodyZ += dz * k; }
    }
    for (int e = 0; e < 2; ++e) {
        const XrPosef& p = DrawnPose(e);   // ([campfire] pair_one_pose: the pair's second eye at the first's head pose)
        // from the body (over the floor) and the standing eyes' height: a lean or a crouch moves the eyes, a walk does not
        const XrVector3f rel = Rot(back, {p.position.x - g_bodyX, p.position.y - standY, p.position.z - g_bodyZ});
        const XrQuaternionf q = Mul(back, p.orientation);
        out->pos[e][0] = rel.x; out->pos[e][1] = rel.y; out->pos[e][2] = rel.z;
        out->quat[e][0] = q.x; out->quat[e][1] = q.y; out->quat[e][2] = q.z; out->quat[e][3] = q.w;
        out->tanL[e] = tanf(g_fovUsed[e].angleLeft);
        out->tanR[e] = tanf(g_fovUsed[e].angleRight);
        out->tanU[e] = tanf(g_fovUsed[e].angleUp);
        out->tanD[e] = tanf(g_fovUsed[e].angleDown);
    }
    return true;
}

void PairOver() { g_pairSpent = false; }   // the draw thread, after a pair's last present

// [campfire] (vr/campfire_unleashed.h)
void SetCampfire(bool on) {
    if (g_campfire.exchange(on) == on) return;
    if (on) { g_campfireGen.fetch_add(1); g_campfireBoardMissing = 0; g_campfireBoardFailed.store(false); g_campfireFresh.store(true); }   // the boards placed afresh
    else g_campfireBoardHit.store(false);
    g_campfireNoFrame.store(0);
    if (!on && g_campfireFrame.exchange(false)) EndPair();   // a frame the scene left open: ended (never a world's pair)
}
bool CampfireOn() { return g_campfire.load(); }
bool CampfireBoardHit() { return g_campfire.load() && g_campfireBoardHit.load(); }
bool CampfireBoardFailed() { return g_campfireBoardFailed.load(); }
uint32_t CampfireNoFrame() { return g_campfireNoFrame.load(); }
bool CampfireWaiting() { return g_campfireIdle.load() || g_ss != XR_SESSION_STATE_FOCUSED || !g_anchorReady; }
bool OpenCampfireFrame() {
    if (!g_campfire.load() || !On() || g_state.load() != kCreated || !g_running.load() || DeviceLost()) return false;
    if (g_stopWanted.load()) return false;
    AcquireSRWLockExclusive(&g_lock);
    bool ok = g_kind == kPair && g_viewsOk;   // open already (the right eye's camera, or a left eye whose present never came)
    if (g_kind == kNone) {
        g_clock = PairTiming{};
        const bool open = OpenFrame(kPair);
        ok = open && g_viewsOk && g_fs.shouldRender;
        g_campfireIdle.store((open && !g_fs.shouldRender) || g_asleep);   // (the headset off, asleep or the session not shown: no failure of the scene's)
        if (open && !ok) { CloseFrame(); g_kind = kNone; }   // nothing to draw for: an empty frame
        if (ok) { g_pairOpen.store(true); g_pairMissed.store(false); g_campfireFrame.store(true); }
        // [campfire] pair_one_pose: the left eye's frame takes the pair's head pose, the right eye's draws at it (not older than 150 ms: a lost
        // present starts a new pair)
        g_pairPoseNow = false;
        if (ok && campfire::PairOnePose() && g_pairMode == kViewsHead) {
            const ULONGLONG now = GetTickCount64();
            if (g_campNextEye.load() == 1 && g_pairPoseAt && now - g_pairPoseAt < 150) {
                g_pairPoseNow = true;
            } else {
                for (int e = 0; e < 2; ++e) g_pairPose[e] = g_views[e].pose;
                g_pairPoseAt = now;
            }
        }
    }
    ReleaseSRWLockExclusive(&g_lock);
    return ok;
}
// The right hand's aim (or `hand`'s), trigger and buttons, in the frame PairEyes gives the head's eyes in (kViewsHead): the campfire's
// pick lays its ray into the scene as it lays the eyes. False: no frame open, or no pose for the hand.
bool CampfireAim(int hand, float o[3], float d[3], float* trigger, uint32_t* buttons) {
    // ([campfire] frame_per_eye: no frame stays open between a present and the next eye's camera, where the pick asks - the last frame's time
    // and input then, a frame old at most)
    const bool lately = g_campfire.load() && campfire::FramePerEye() && g_running.load() && g_session && !DeviceLost() && g_fs.predictedDisplayTime > 0;
    if ((g_kind != kPair && !lately) || !g_viewsOk) return false;
    if (hand < 0) hand = g_cfg.laserHand ? 1 : 0;   // the laser's hand ([openxr] laser_hand): its beam is the one drawn
    if (hand > 1) return false;
    const D2RVR_XrHand& h = g_inNow.hand[hand];
    if (trigger) *trigger = h.trigger;
    if (buttons) *buttons = h.buttons;
    // The aim located where the eyes are (g_space, as LaserStep does): g_inNow's poses are the room's (STAGE) - laid in with the eyes'
    // transform, the ray stood a floor's height off the hand (0.213.6: the pointer at the picture's top, the fire's clicks 50-1500 units off).
    XrSpaceLocation aim{XR_TYPE_SPACE_LOCATION};
    const XrSpaceLocationFlags need = XR_SPACE_LOCATION_POSITION_VALID_BIT | XR_SPACE_LOCATION_ORIENTATION_VALID_BIT;
    const XrSpace sp = g_aimSpace[hand];
    if (!sp || XR_FAILED(xrLocateSpace(sp, g_space, g_fs.predictedDisplayTime, &aim)) || (aim.locationFlags & need) != need) return false;
    const XrVector3f& ap = aim.pose.position;
    const XrQuaternionf& aq = aim.pose.orientation;
    const XrQuaternionf back = Yaw(-g_cYaw);
    const float measuredEye = calib::MeasuredEyeM();
    const bool seated = calib::Seated();
    const float standY = g_posHeld ? g_cPos.y : bodycal::StandingEyeY(g_cPos.y, g_floorHeldOk, g_floorHeldY, measuredEye, seated);
    const XrVector3f rel = Rot(back, {ap.x - g_bodyX, ap.y - standY, ap.z - g_bodyZ});
    const XrQuaternionf q = Mul(back, aq);
    const XrVector3f f = Rot(q, {0.0f, 0.0f, -1.0f});
    o[0] = rel.x; o[1] = rel.y; o[2] = rel.z;
    d[0] = f.x; d[1] = f.y; d[2] = f.z;
    return std::isfinite(o[0] + o[1] + o[2] + d[0] + d[1] + d[2]);
}

PairTiming LastPairTiming() { return g_clock; }

bool PairHeadYaw(float* rad) {
    const ULONGLONG at = g_pairYawAt.load();
    const ULONGLONG keep = g_pairMissed.load() ? 2000 : 250;
    if (!at || !g_running.load() || (!g_pairOpen.load() && GetTickCount64() - at > keep)) return false;
    *rad = g_pairYaw.load();
    return true;
}

bool PairInput(D2RVR_XrInput* out) {
    if (g_kind != kPair || !g_actionsOk || !g_inNow.counter) return false;
    *out = g_inNow;
    return true;
}

// -- eyes by turns: the eye not drawn this frame made on the GPU ([stereo] turn_warp, vr/turn_warp.h) -------------------
// bearstonem/d2r-pcvr's (MIT, steamvr/transport.cpp KeepTurn / KeepDepth / TurnEye, 2026-10-19), written for our frame: the eye drawn
// (CopyEye) is kept beside its swapchain - its picture, the depth it was drawn with and its camera - and the other eye, drawn a frame
// ago, goes to the runtime made from those: its own last picture moved with its depth to where it is now, the eye drawn this frame
// moved across with its own depth over it. Handed in at its older pose instead (as before), the runtime turned it - rotation only,
// so a step or a moving monster showed a frame behind in one eye.
namespace {
SRWLOCK g_turnLock = SRWLOCK_INIT;   // what vrcam hands in (SetTurnView, SetTurnDepth), read by CopyEye
TurnView g_turnView{};
struct TurnDepthIn { ID3D12Resource* res; DXGI_FORMAT view; float scale[2]; bool ok; };
TurnDepthIn g_turnDepthIn{};
struct TurnKept {
    ID3D12Resource* image = nullptr;   // the eye's picture as drawn (PIXEL_SHADER_RESOURCE), the swapchain's format
    ID3D12Resource* depth = nullptr;   // the depth it was drawn with (PIXEL_SHADER_RESOURCE | NON_PIXEL_SHADER_RESOURCE)
    DXGI_FORMAT depthView = DXGI_FORMAT_UNKNOWN;
    float scale[2] = {1.0f, 1.0f};
    bool imageOk = false, depthOk = false;
    turnwarp::Camera cam;                // where it was drawn from, with the fov it was drawn with
    turnwarp::Vec hero;
    float body = 0.0f, nearPlane = 0.0f;
    ULONGLONG at = 0;                    // when (a picture older than kTurnOldMs is not made into a frame: pairs or a pause came between)
};
constexpr ULONGLONG kTurnOldMs = 100;
TurnKept g_turnKept[2];
turnwarp::Gpu g_turnGpu;
UINT64 g_turnSlotDone[turnwarp::kSlots] = {};   // our fence when the list that used each descriptor set was submitted
int g_turnSlot = 0;
// The frame's steps under way (TurnKeep / TurnMake / TurnFinish, below): open = the next may go on; acquired = the other eye's swapchain
// image is ours until TurnFinish (CloseFrame gives it back if vrcam did not).
struct TurnFrame { bool open = false; bool acquired = false; bool turned = false; int o = 0; uint32_t idx = 0; };
TurnFrame g_turnFrame;
ID3D12Resource* g_turnTarget = nullptr;   // the eye made, before it goes to its swapchain: the back buffer's size, its typeless family (RENDER_TARGET)
struct TurnCounts { uint32_t moved = 0, turned = 0, drawnOver = 0, left = 0, keptOwn = 0, effects = 0, building = 0, sharp = 0, filled = 0, rimmed = 0; ULONGLONG since = 0; };
TurnCounts g_turnCounts;

void TurnLog(const char* s) { Log(s); }
void TurnRetire(ID3D12Resource* r) { Retire(r); }   // a texture of the warp's made again at another size: the GPU may still read the old one
// A descriptor set the GPU is done with (a list reads its set when it runs); -1: still in use after the wait.
int TurnTakeSlot() {
    const int slot = g_turnSlot;
    g_turnSlot = (g_turnSlot + 1) % turnwarp::kSlots;
    if (g_fence && g_fence->GetCompletedValue() < g_turnSlotDone[slot]) WaitFence(g_turnSlotDone[slot], 100);
    return !g_fence || g_fence->GetCompletedValue() >= g_turnSlotDone[slot] ? slot : -1;
}
const D3D12_RESOURCE_STATES kReadable = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE | D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE;

void TurnForget() {   // nothing kept is used again (another view, the session's end)
    for (TurnKept& k : g_turnKept) { k.imageOk = k.depthOk = false; k.cam.ok = false; }
}
void TurnTeardown() {   // the session's end: after Teardown's wait for our lists
    for (TurnKept& k : g_turnKept) {
        if (k.image) k.image->Release();
        if (k.depth) k.depth->Release();
        k = TurnKept{};
    }
    g_turnGpu.Release();
    if (g_turnTarget) { g_turnTarget->Release(); g_turnTarget = nullptr; }
    g_turnFrame = TurnFrame{};
    for (UINT64& v : g_turnSlotDone) v = 0;
    AcquireSRWLockExclusive(&g_turnLock);
    g_turnView = TurnView{};
    g_turnDepthIn = TurnDepthIn{};
    ReleaseSRWLockExclusive(&g_turnLock);
}

turnwarp::Tan TanOf(const XrFovf& f) { return {tanf(f.angleLeft), tanf(f.angleRight), tanf(f.angleDown), tanf(f.angleUp)}; }
turnwarp::Camera CameraNow(const TurnView& v, int e) {
    turnwarp::Camera c;
    c.at = {v.at[e][0], v.at[e][1], v.at[e][2]};
    c.turn = {v.turn[0], v.turn[1], v.turn[2], v.turn[3]};
    c.tan = TanOf(g_fovUsed[e]);
    c.ok = v.ok;
    return c;
}

// A texture of ours, made again when what it must hold changes; the old one retired (the GPU may still read it).
bool TurnTexture(ID3D12Resource*& r, const D3D12_RESOURCE_DESC& want, D3D12_RESOURCE_STATES state, const wchar_t* name) {
    if (r) {
        const D3D12_RESOURCE_DESC d = r->GetDesc();
        if (d.Width == want.Width && d.Height == want.Height && d.Format == want.Format) return true;
        Retire(r);
    }
    D3D12_HEAP_PROPERTIES hp{};
    hp.Type = D3D12_HEAP_TYPE_DEFAULT;
    D3D12_RESOURCE_DESC d = want;
    d.Alignment = 0;
    d.Flags = D3D12_RESOURCE_FLAG_NONE;
    d.MipLevels = 1;
    d.DepthOrArraySize = 1;
    if (FAILED(g_dev->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &d, state, nullptr, __uuidof(ID3D12Resource), (void**)&r))) {
        r = nullptr;
        return false;
    }
    r->SetName(name);
    return true;
}

// The frame's steps (vrcam's present, XrPresent, in order): TurnKeep - the eye drawn kept as its picture is now, before what has no
// depth of the scene is drawn over it (the effect's overlays: vrcam draws them after, OverlaysApart); TurnMake - the other eye made
// into g_turnTarget, a picture of ours (vrcam draws that eye's overlays over it); TurnFinish - into its swapchain. Under g_lock, the draw thread.

// [openxr] runtime_fov's crop for this eye of this pair (g_cropped): the head's camera or F3's room (F1's window hangs the whole picture), and a
// part of the picture that is the runtime's view (OpenFrame's g_winUsed: not with OFXR Bridge, not on canted displays, not with ExactEyes).
// Both eyes from one game frame and eyes by turns alike (by turns keeps and makes whole pictures, TurnFinish copies the box). The box in the
// picture's pixels (`w` x `h` the whole picture), and its fov.
bool CropFor(int eye, uint32_t w, uint32_t h, eyefov::Sub* out) {
    if (!(RuntimeFovNow() || HandCentredNow()) || g_pairMode == kViewsWindow || g_winUsed[eye].Whole()) return false;
    const XrFovf& f = g_fovUsed[eye];
    *out = eyefov::Pixels(eyefov::FromAngles(f.angleLeft, f.angleRight, f.angleUp, f.angleDown), g_winUsed[eye], (int)w, (int)h);
    return out->w > 0 && out->h > 0;
}
// The eye's swapchain for a back buffer of `bd`: the whole picture, or runtime_fov's box of it (`crop` set then).
bool EnsureEye(int eye, const D3D12_RESOURCE_DESC& bd, eyefov::Sub* crop, bool* cropped) {
    *cropped = CropFor(eye, (uint32_t)bd.Width, bd.Height, crop);
    return EnsureChain(g_eyeChain[eye], bd, eye ? "right eye's" : "left eye's", *cropped ? crop : nullptr);
}

DXGI_FORMAT TypelessOf(DXGI_FORMAT f) {
    switch (Family(f)) {
        case 1: return DXGI_FORMAT_R8G8B8A8_TYPELESS;
        case 2: return DXGI_FORMAT_B8G8R8A8_TYPELESS;
        case 3: return DXGI_FORMAT_R10G10B10A2_TYPELESS;
        case 4: return DXGI_FORMAT_R16G16B16A16_TYPELESS;
        default: return DXGI_FORMAT_UNKNOWN;
    }
}

void CopyPicture(ID3D12GraphicsCommandList* list, ID3D12Resource* from, D3D12_RESOURCE_STATES fromState, ID3D12Resource* to,
                 D3D12_RESOURCE_STATES toState, uint32_t w, uint32_t h, uint32_t sx = 0, uint32_t sy = 0) {
    D3D12_RESOURCE_BARRIER b[2] = {Tr(from, fromState, D3D12_RESOURCE_STATE_COPY_SOURCE), Tr(to, toState, D3D12_RESOURCE_STATE_COPY_DEST)};
    list->ResourceBarrier(2, b);
    D3D12_TEXTURE_COPY_LOCATION t{}, f{};
    t.pResource = to; t.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
    f.pResource = from; f.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
    const D3D12_BOX box{sx, sy, 0, sx + w, sy + h, 1};   // (from (sx, sy): runtime_fov's box of a whole picture)
    list->CopyTextureRegion(&t, 0, 0, 0, &f, &box);
    D3D12_RESOURCE_BARRIER e[2] = {Tr(from, D3D12_RESOURCE_STATE_COPY_SOURCE, fromState), Tr(to, D3D12_RESOURCE_STATE_COPY_DEST, toState)};
    list->ResourceBarrier(2, e);
}

void TurnTell() {   // the 10 s line
    const ULONGLONG now = GetTickCount64();
    if (!g_turnCounts.since) g_turnCounts.since = now;
    if (now - g_turnCounts.since >= 10000) {
        LogF("vrcam: openxr - eyes by turns, 10 s: the eye not drawn made %u times with the depth (the eye drawn laid over it %u, its own picture "
             "kept where the same %u, the game's effects read %u), turned only %u, left as last drawn %u (its passes still building %u); "
             "read sharper %u, its strips filled %u, its rims moved %u ([stereo] turns_sharp / turns_fill / turns_rims)",
             g_turnCounts.moved, g_turnCounts.drawnOver, g_turnCounts.keptOwn, g_turnCounts.effects, g_turnCounts.turned, g_turnCounts.left,
             g_turnCounts.building, g_turnCounts.sharp, g_turnCounts.filled, g_turnCounts.rimmed);
        unsigned frames = 0;
        const std::string spans = gpuspans::Take(&frames);
        if (frames)
            LogF("vrcam: openxr - eyes by turns, 10 s, on the graphics card (ms a frame, %u frames): %s", frames, spans.c_str());
        g_turnCounts = TurnCounts{};
        g_turnCounts.since = now;
    }
}

// 1. The eye drawn this frame (`d`) kept: its picture (the back buffer as it is now), the depth our effects copied for its present,
// and the camera it was drawn from.
void TurnKeepLocked(int d, ID3D12Resource* bb) {
    TurnView v;
    TurnDepthIn din;
    AcquireSRWLockExclusive(&g_turnLock);
    v = g_turnView;
    din = g_turnDepthIn;
    g_turnDepthIn.ok = false;   // one present's
    ReleaseSRWLockExclusive(&g_turnLock);
    g_turnFrame = TurnFrame{};
    if (!v.ok || g_pairMode != kViewsHead) { TurnForget(); return; }   // not a first-person pair: nothing kept goes on
    eyefov::Sub crop;
    bool cropped = false;
    if (!EnsureEye(d, bb->GetDesc(), &crop, &cropped)) return;
    const Chain& cd = g_eyeChain[d];
    // The passes are built on a worker first (turnwarp::Warm; pcvr v0.3.24, 84f560d): built here at the first eye made of a session
    // they held the draw thread 0.1-0.2 s. Till then the eye not drawn goes as it was last drawn, as with turn_warp=0.
    if ((!g_turnGpu.Ready() || g_turnGpu.Format() != (DXGI_FORMAT)cd.fmt) && !turnwarp::Warm(g_dev, (DXGI_FORMAT)cd.fmt)) {
        ++g_turnCounts.building;
        return;
    }
    if (!g_turnGpu.Init(g_dev, (DXGI_FORMAT)cd.fmt, &TurnLog, &TurnRetire)) return;
    ID3D12GraphicsCommandList* list = OpenList();
    if (!list) return;
    if (gpuspans::Setup(g_dev, g_queue)) gpuspans::FrameStart();   // (this frame's spans: the eye kept, its copy, the other made, its copy)
    const int keepSpan = gpuspans::Begin(list, "made: the eye drawn kept (copies)");
    TurnKept& kd = g_turnKept[d];
    D3D12_RESOURCE_DESC idesc = bb->GetDesc();
    idesc.Width = cd.pw;   // (the whole picture, also with runtime_fov's box in the swapchain)
    idesc.Height = cd.ph;
    idesc.Format = (DXGI_FORMAT)cd.fmt;
    kd.imageOk = TurnTexture(kd.image, idesc, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, L"d2rvr eyes by turns kept eye");
    if (kd.imageOk) CopyPicture(list, bb, D3D12_RESOURCE_STATE_PRESENT, kd.image, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, cd.pw, cd.ph);
    kd.depthOk = false;
    if (din.ok && din.res && g_turnGpu.DepthReady()) {
        const D3D12_RESOURCE_DESC dd = din.res->GetDesc();
        if (TurnTexture(kd.depth, dd, kReadable, L"d2rvr eyes by turns kept depth")) {
            D3D12_RESOURCE_BARRIER b[2] = {Tr(din.res, kReadable, D3D12_RESOURCE_STATE_COPY_SOURCE), Tr(kd.depth, kReadable, D3D12_RESOURCE_STATE_COPY_DEST)};
            list->ResourceBarrier(2, b);
            list->CopyResource(kd.depth, din.res);
            D3D12_RESOURCE_BARRIER e[2] = {Tr(din.res, D3D12_RESOURCE_STATE_COPY_SOURCE, kReadable), Tr(kd.depth, D3D12_RESOURCE_STATE_COPY_DEST, kReadable)};
            list->ResourceBarrier(2, e);
            kd.depthView = din.view;
            kd.scale[0] = din.scale[0];
            kd.scale[1] = din.scale[1];
            kd.depthOk = true;
        }
    }
    gpuspans::End(list, keepSpan);
    // Where the game's effects are in this eye ([stereo] turns_keep_own 3, 4): its effects layer read into its blocks now, while it is this
    // frame's - the eye made next keeps its own picture there, and so does this eye when it is made next frame.
    bool fx = false;
    if (kd.depthOk && g_cfg.turnFromDrawn && g_cfg.turnKeepOwn >= turnwarp::kKeepEffects && g_turnGpu.EffectsReady()) {
        effectslayer::Layer layer;
        if (effectslayer::Latest(layer)) {
            const int slot = TurnTakeSlot();
            const int span = gpuspans::Begin(list, "made: the game's effects read");
            const bool fxDone = slot >= 0 && g_turnGpu.Effects(list, layer.targets, layer.states, d, g_cfg.turnEffectsReach * float(layer.width) / turnwarp::kKeepWidthPx, slot);
            gpuspans::End(list, span);
            if (fxDone) {
                g_turnSlotDone[slot] = g_fenceV + 1;   // the fence SubmitList signals for this list
                fx = true;
                ++g_turnCounts.effects;
            }
        }
    }
    if (!fx) g_turnGpu.ForgetEffects(d);
    SubmitList();
    kd.cam = CameraNow(v, d);
    kd.hero = {v.hero[0], v.hero[1], v.hero[2]};
    kd.body = v.body;
    kd.nearPlane = v.nearPlane;
    kd.at = GetTickCount64();
    g_turnFrame.open = true;   // TurnMake may go on
    g_turnFrame.o = d ^ 1;
}

// 2. The other eye made for where it is now, into g_turnTarget: its own last picture moved with its depth, the eye drawn now moved across
// over it - or, when the pass cannot run, its last picture as it was drawn (it then goes at that pose). Its swapchain image acquired now.
ID3D12Resource* TurnMakeLocked() {
    if (!g_turnFrame.open) return nullptr;
    g_turnFrame.open = false;
    const int o = g_turnFrame.o, d = o ^ 1;
    const Chain& cd = g_eyeChain[d];
    const Chain& co = g_eyeChain[o];
    TurnKept& kd = g_turnKept[d];
    const TurnKept& ko = g_turnKept[o];
    const bool canTurn = co.sc && co.pw == cd.pw && co.ph == cd.ph && co.fmt == cd.fmt && ko.imageOk && ko.cam.ok && kd.at - ko.at <= kTurnOldMs;
    if (!canTurn) return nullptr;   // its last image goes again (CloseFrame, as before)
    // our picture of it: the back buffer's size, viewable as the swapchain's format (the warp) and the back buffer's (ReShade)
    D3D12_RESOURCE_DESC tdesc{};
    tdesc.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
    tdesc.Width = co.pw;
    tdesc.Height = co.ph;
    tdesc.DepthOrArraySize = tdesc.MipLevels = 1;
    tdesc.Format = TypelessOf(co.bbFmt);
    tdesc.SampleDesc.Count = 1;
    if (tdesc.Format == DXGI_FORMAT_UNKNOWN) { ++g_turnCounts.left; return nullptr; }
    if (g_turnTarget) {
        const D3D12_RESOURCE_DESC t = g_turnTarget->GetDesc();
        if (t.Width != tdesc.Width || t.Height != tdesc.Height || t.Format != tdesc.Format) Retire(g_turnTarget);
    }
    if (!g_turnTarget) {
        D3D12_HEAP_PROPERTIES hp{};
        hp.Type = D3D12_HEAP_TYPE_DEFAULT;
        tdesc.Flags = D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET;
        if (FAILED(g_dev->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &tdesc, D3D12_RESOURCE_STATE_RENDER_TARGET, nullptr, __uuidof(ID3D12Resource),
                                                  (void**)&g_turnTarget))) {
            g_turnTarget = nullptr;
            ++g_turnCounts.left;
            return nullptr;
        }
        g_turnTarget->SetName(L"d2rvr eyes by turns made eye");
    }
    uint32_t idx = 0;
    if (NextImage(co.sc, &idx, "picture") <= 0) { ++g_turnCounts.left; return nullptr; }
    ID3D12GraphicsCommandList* list = OpenList();
    if (!list) {
        XrSwapchainImageReleaseInfo none{XR_TYPE_SWAPCHAIN_IMAGE_RELEASE_INFO};
        xrReleaseSwapchainImage(co.sc, &none);
        ++g_turnCounts.left;
        return nullptr;
    }
    TurnView v;
    AcquireSRWLockShared(&g_turnLock);
    v = g_turnView;
    ReleaseSRWLockShared(&g_turnLock);
    const turnwarp::Camera now = CameraNow(v, o);
    const auto h = turnwarp::Homography(ko.cam.turn, ko.cam.tan, now.turn, now.tan);
    turnwarp::Grid own, over;
    const turnwarp::Grid* ownP = nullptr;
    const turnwarp::Grid* overP = nullptr;
    if (ko.depthOk && ko.nearPlane > 0.0f) {   // its own last picture, moved with its depth (what is near stays with the camera)
        own.image = ko.image; own.depth = ko.depth; own.depthView = ko.depthView;
        own.scale[0] = ko.scale[0]; own.scale[1] = ko.scale[1];
        own.nearPlane = ko.nearPlane;
        own.drawnTan = ko.cam.tan; own.nowTan = now.tan;
        own.move = turnwarp::Move(ko.cam.at, ko.cam.turn, now.at, now.turn);
        own.carry = turnwarp::Held();   // first person: what is near (the doll, the hands, the weapon) is posed from the head - it stays in the picture
        own.nearW = turnwarp::kCarriedNearM * v.upm;
        own.farW = turnwarp::kCarriedFarM * v.upm;
        ownP = &own;
    }
    if (g_cfg.turnFromDrawn && kd.imageOk && kd.depthOk && kd.nearPlane > 0.0f) {   // the eye drawn now, moved across over it
        over.image = kd.image; over.depth = kd.depth; over.depthView = kd.depthView;
        over.scale[0] = kd.scale[0]; over.scale[1] = kd.scale[1];
        over.nearPlane = kd.nearPlane;
        over.drawnTan = kd.cam.tan; over.nowTan = now.tan;
        over.move = turnwarp::Move(kd.cam.at, kd.cam.turn, now.at, now.turn);
        over.carry = over.move;
        over.edgeScale = turnwarp::EdgeScale(co.pw, now.tan, turnwarp::Length(kd.cam.at - now.at), kd.nearPlane);
        // its own picture kept where it shows the same surface ([stereo] turns_keep_own; pcvr v0.3.24)
        over.keep = turnwarp::KeepOf(g_cfg.turnKeepOwn, co.pw, g_cfg.turnKeepGap, g_cfg.turnKeepReach, g_cfg.turnEffectsLevel);
        overP = &over;
    }
    bool turned = false;
    const int slot = TurnTakeSlot();
    if (slot >= 0) {
        bool kept = false;
        g_turnGpu.Sharpen(g_cfg.turnSharp);
        g_turnGpu.Fill(g_cfg.turnFill);
        g_turnGpu.Rims(g_cfg.turnRims);
        const int span = gpuspans::Begin(list, "made: all its passes");
        turned = g_turnGpu.Render(list, g_turnTarget, co.pw, co.ph, ko.image, h, ownP, overP, slot, g_cfg.turnOverlayDepth, o, &kept);
        gpuspans::End(list, span);
        if (turned) {
            g_turnSlotDone[slot] = g_fenceV + 1;   // the fence SubmitList signals for this list
            if (ownP || overP) ++g_turnCounts.moved; else ++g_turnCounts.turned;
            if (overP) ++g_turnCounts.drawnOver;
            if (g_cfg.turnSharp) ++g_turnCounts.sharp;   // (Sharpen above: every pass of this Render read Catmull-Rom)
            if (g_turnGpu.Filled()) ++g_turnCounts.filled;
            if (g_turnGpu.Rimmed()) ++g_turnCounts.rimmed;
            if (kept) ++g_turnCounts.keptOwn;
        }
    }
    if (!turned) {
        CopyPicture(list, ko.image, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, g_turnTarget, D3D12_RESOURCE_STATE_RENDER_TARGET, co.pw, co.ph);
        g_turnGpu.ClearMadeDepth(list);   // its depth is not this picture's (an older frame's, or the other eye's): nothing hides its overlays
    }
    SubmitList();
    g_turnFrame.open = true;   // TurnFinish takes it on
    g_turnFrame.acquired = true;
    g_turnFrame.turned = turned;
    g_turnFrame.idx = idx;
    return g_turnTarget;
}

// 3. The picture made (and the overlays vrcam drew over it) into the other eye's swapchain image.
void TurnFinishLocked() {
    if (!g_turnFrame.open || !g_turnFrame.acquired) return;
    g_turnFrame.open = g_turnFrame.acquired = false;
    const int o = g_turnFrame.o;
    const Chain& co = g_eyeChain[o];
    if (ID3D12GraphicsCommandList* list = OpenList()) {
        const int span = gpuspans::Begin(list, "made: into its swapchain");
        CopyPicture(list, g_turnTarget, D3D12_RESOURCE_STATE_RENDER_TARGET, co.img[g_turnFrame.idx].texture, D3D12_RESOURCE_STATE_RENDER_TARGET, co.w, co.h,
                    co.sx, co.sy);   // (runtime_fov: the box of the whole picture made)
        if (headgrid::On()) {   // [headset_shot] grid: over the eye made too (made for this frame's head, with this frame's fov - or its box)
            eyefov::Sub crop;
            const XrFovf& f = g_fovUsed[o];
            const bool boxed = co.w != co.pw || co.h != co.ph;
            if (!boxed || CropFor(o, co.pw, co.ph, &crop))
                g_gridTan[o] = boxed ? crop.tan : eyefov::FromAngles(f.angleLeft, f.angleRight, f.angleUp, f.angleDown);
            GridOnEye(co, co.img[g_turnFrame.idx].texture, list);
        }
        gpuspans::End(list, span);
        gpuspans::Resolve(list);   // (the frame's last list of ours)
        SubmitList();
    }
    XrSwapchainImageReleaseInfo ri{XR_TYPE_SWAPCHAIN_IMAGE_RELEASE_INFO};
    const bool released = Ok(xrReleaseSwapchainImage(co.sc, &ri), "xrReleaseSwapchainImage");
    // made for this frame's head: it goes at this frame's pose (CloseFrame); else the last picture as drawn, at the pose it was drawn with
    if (released && g_turnFrame.turned) {
        g_copied[o] = true;
        // runtime_fov's box: this frame's box of the eye made must be the chain's (made for this frame's head, with this frame's fov)
        eyefov::Sub crop;
        if (CropFor(o, co.pw, co.ph, &crop) && (uint32_t)crop.x == co.sx && (uint32_t)crop.y == co.sy && (uint32_t)crop.w == co.w &&
            (uint32_t)crop.h == co.h) {
            g_cropped[o] = true;
            g_cropFov[o] = {atanf(crop.tan.l), atanf(crop.tan.r), atanf(crop.tan.u), atanf(crop.tan.d)};
        } else if (co.w != co.pw || co.h != co.ph) {
            g_copied[o] = false;   // (the box moved since the chain was made: its last image goes again, CloseFrame)
            ++g_turnCounts.left;
        }
    } else {
        ++g_turnCounts.left;
    }
    TurnTell();
}
void TurnFrameEnd() {
    if (g_turnFrame.acquired) TurnFinishLocked();
    g_turnFrame = TurnFrame{};
}

}  // namespace

void SetTurnView(const TurnView& v) {
    AcquireSRWLockExclusive(&g_turnLock);
    g_turnView = v;
    ReleaseSRWLockExclusive(&g_turnLock);
}
void SetTurnDepth(void* resource, uint32_t viewFormat, float scaleX, float scaleY) {
    AcquireSRWLockExclusive(&g_turnLock);
    g_turnDepthIn = TurnDepthIn{(ID3D12Resource*)resource, (DXGI_FORMAT)viewFormat, {scaleX, scaleY}, resource != nullptr};
    ReleaseSRWLockExclusive(&g_turnLock);
}

bool TurnWarpOn() { return g_cfg.on && g_cfg.byTurns && g_cfg.turnWarp; }
bool TurnOverlaysMade() { return g_cfg.turnOverlaysMade; }
TurnView TurnViewNow() {
    AcquireSRWLockShared(&g_turnLock);
    const TurnView v = g_turnView;
    ReleaseSRWLockShared(&g_turnLock);
    return v;
}
void* TurnMadeDepth(uint32_t* gen) {
    if (gen) *gen = g_turnGpu.MadeDepthGen();
    return g_cfg.turnOverlayDepth ? g_turnGpu.MadeDepth() : nullptr;
}
bool TurnsNow() { return g_kind == kPair && g_cfg.byTurns && g_cfg.turnWarp && g_pairMode == kViewsHead && g_session && !DeviceLost() && !g_campfire.load(); }
void TurnKeep(int eye, ID3D12Resource* bb) {
    if (!TurnsNow() || !bb || eye < 0 || eye > 1 || g_copied[0] || g_copied[1]) return;
    AcquireSRWLockExclusive(&g_lock);
    if (g_session) TurnKeepLocked(eye, bb);
    ReleaseSRWLockExclusive(&g_lock);
}
ID3D12Resource* TurnMake() {
    if (!TurnsNow()) return nullptr;
    AcquireSRWLockExclusive(&g_lock);
    ID3D12Resource* r = g_session ? TurnMakeLocked() : nullptr;
    ReleaseSRWLockExclusive(&g_lock);
    return r;
}
void TurnFinish() {
    AcquireSRWLockExclusive(&g_lock);
    if (g_session) TurnFinishLocked();
    ReleaseSRWLockExclusive(&g_lock);
}

// [openxr] hands_over_panels: this present's depth, for the eye copied next (SetNearDepth) - under g_turnLock as the turn path's.
struct NearIn {
    ID3D12Resource* res = nullptr;
    DXGI_FORMAT view = DXGI_FORMAT_UNKNOWN;
    float scale[2] = {1, 1};
    float nearPlane = 0, upm = 1;
    bool ok = false;
};
NearIn g_nearIn;

bool NearOverlayWanted() {   // (only while the skill panel is up on its Gestures tab - vr/near_overlay.h Wanted)
    return nearoverlay::Wanted(g_cfg.handsOverPanels, g_session != XR_NULL_HANDLE, g_kind == kPair, viewgate::F4(), skillwheel::GesturesTabOpen());
}

// [openxr] hands_over_panels: what the pass cost while the Gestures tab was up - every 10 s while it runs, and once as it stops (the CPU time of the pass on
// the present, both eyes; the headset's frames in that time - compare with the key at 0 to see the GPU's share: our own timestamps under-read).
void NearCostTick(bool ran, double passUs) {
    NearCost& c = g_nearCost;
    const double now = UsNow();
    if (!ran && c.since <= 0) { c.frames = 0; return; }   // (idle: nothing counted)
    if (ran) {
        if (c.since <= 0) c.since = now;
        c.passUs += passUs;
        ++c.passes;
    }
    const bool due = c.since > 0 && (now - c.since >= 10e6 || (!ran && c.passes > 0));
    if (!due) return;
    const double secs = (now - c.since) / 1e6;
    const Chain& e = g_eyeChain[0];
    LogF("vrcam: openxr - hands over the Gestures tab cost: %u passes in %.1f s (%.0f a second), %.0f us CPU each on the present; two "
         "swapchains %ux%u held; %.0f headset frames a second meanwhile (compare with hands_over_panels=0 for the GPU's share)%s",
         c.passes, secs, c.passes / std::max(secs, 0.001), c.passes ? c.passUs / c.passes : 0.0, e.w, e.h,
         c.frames / std::max(secs, 0.001), ran ? "" : " - stopped (the tab closed)");
    c = NearCost{};
    if (ran) c.since = now;
}

void SetNearDepth(void* resource, uint32_t viewFormat, float scaleX, float scaleY, float nearPlane, float upm) {
    AcquireSRWLockExclusive(&g_turnLock);
    g_nearIn = NearIn{(ID3D12Resource*)resource, (DXGI_FORMAT)viewFormat, {scaleX, scaleY}, nearPlane, upm, resource != nullptr && nearPlane > 0.0f && upm > 0.0f};
    ReleaseSRWLockExclusive(&g_turnLock);
}

// The eye just copied (its back buffer `bb` still in PRESENT): its near pixels - nearer than the panel by this present's depth - into its near swapchain,
// premultiplied, alpha the mask (vr/near_overlay.cpp). Under g_lock, from CopyEye.
void NearMakeLocked(int eye, ID3D12Resource* bb) {
    if (eye == 1) ++g_nearCost.frames;
    if (!NearOverlayWanted()) {
        g_nearMade[0] = g_nearMade[1] = false;
        if (eye == 1) NearCostTick(false, 0.0);
        return;
    }
    const double costT0 = UsNow();
    AcquireSRWLockExclusive(&g_turnLock);
    const NearIn din = g_nearIn;
    g_nearIn.ok = false;   // (one present's)
    ReleaseSRWLockExclusive(&g_turnLock);
    static int told = -1;
    const int state = din.ok ? 1 : 0;
    if (state != told) {   // (a word when the depth comes or goes)
        told = state;
        LogF("vrcam: openxr - hands over the panel: %s", din.ok ? "the scene's depth is there - what is nearer than the panel is drawn over it ([openxr] hands_over_panels)"
                                                               : "no scene depth this present - the panel lies over the hands as before");
    }
    if (!din.ok) return;
    std::string why;
    if (!g_nearPass.Init(g_dev, DXGI_FORMAT_R8G8B8A8_UNORM_SRGB, &why)) {
        static bool failTold = false;
        if (!failTold) { failTold = true; LogF("vrcam: openxr - hands over the panel: the pass could not be made (%s) - the panel lies over the hands", why.c_str()); }
        return;
    }
    const Chain& c = g_eyeChain[eye];
    HudOut& o = g_nearOut[eye];
    if (!EnsureHudOut(o, c.w, c.h, "hands over the panel")) return;
    uint32_t idx = 0;
    if (NextImage(o.sc, &idx, "hands over the panel") <= 0) return;
    XrSwapchainImageReleaseInfo ri{XR_TYPE_SWAPCHAIN_IMAGE_RELEASE_INFO};
    ID3D12GraphicsCommandList* l = OpenList();
    if (!l || idx >= o.img.size()) { xrReleaseSwapchainImage(o.sc, &ri); return; }
    const D3D12_RESOURCE_DESC bd = bb->GetDesc();
    D3D12_CPU_DESCRIPTOR_HANDLE rtv = g_rtvHeap->GetCPUDescriptorHandleForHeapStart();
    rtv.ptr += (SIZE_T)(o.rtv0 + (int)idx) * g_rtvInc;
    nearoverlay::Params p;
    p.ox = (int)c.sx;
    p.oy = (int)c.sy;
    p.pictureW = (float)bd.Width;
    p.pictureH = (float)bd.Height;
    p.depthScale[0] = din.scale[0];
    p.depthScale[1] = din.scale[1];
    p.nearPlane = din.nearPlane;
    p.upm = din.upm;
    p.maxM = nearoverlay::MaxFor(g_cfg.nearPanelM);
    p.decodeSrgb = nearoverlay::IsSrgb((DXGI_FORMAT)c.fmt);   // (the eye's swapchain shows the picture as sRGB: the same here)
    D3D12_RESOURCE_BARRIER b = Tr(bb, D3D12_RESOURCE_STATE_PRESENT, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
    l->ResourceBarrier(1, &b);
    const bool drawn = g_nearPass.Record(l, bb, nearoverlay::PictureView(bd.Format), din.res, din.view, rtv, c.w, c.h, p);
    b = Tr(bb, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, D3D12_RESOURCE_STATE_PRESENT);
    l->ResourceBarrier(1, &b);
    SubmitList();
    g_nearFence = g_fenceV;   // (the pass's pipeline is let go only once the GPU is past this: FreeIdle)
    xrReleaseSwapchainImage(o.sc, &ri);
    o.usedAt = GetTickCount64();
    g_nearMade[eye] = drawn;
    static double pairUs = 0;   // (both eyes' pass, one tick a frame)
    pairUs = eye == 0 ? UsNow() - costT0 : pairUs + (UsNow() - costT0);
    if (eye == 1) NearCostTick(true, pairUs);
}

// The near pixels hung over the skill panel: a projection layer of both eyes' near images, with the eyes' own poses, fovs and parts (`eyes`), blended
// by its alpha. Only while wanted and both eyes have one. (In the file's unnamed namespace, where CloseFrame declares it.)
namespace {
uint32_t HangNear(const XrCompositionLayerBaseHeader** layers, uint32_t nl, uint32_t max, const XrCompositionLayerProjectionView eyes[2],
                  XrCompositionLayerProjection& proj, XrCompositionLayerProjectionView pv[2]) {
    if (nl >= max || !NearOverlayWanted() || !g_nearMade[0] || !g_nearMade[1] || !g_nearOut[0].sc || !g_nearOut[1].sc) return nl;
    for (int e = 0; e < 2; ++e) {
        pv[e] = eyes[e];
        pv[e].subImage.swapchain = g_nearOut[e].sc;   // (the same size as the eye's: the same part of it)
    }
    proj = XrCompositionLayerProjection{XR_TYPE_COMPOSITION_LAYER_PROJECTION};
    proj.layerFlags = XR_COMPOSITION_LAYER_BLEND_TEXTURE_SOURCE_ALPHA_BIT;
    proj.space = g_space;
    proj.viewCount = 2;
    proj.views = pv;
    layers[nl++] = (const XrCompositionLayerBaseHeader*)&proj;
    return nl;
}
}  // namespace

void CopyEye(int eye, ID3D12Resource* bb) {
    if (g_kind != kPair || !bb || eye < 0 || eye > 1 || g_copied[eye] || DeviceLost()) return;
    AcquireSRWLockExclusive(&g_lock);
    eyefov::Sub crop;
    const D3D12_RESOURCE_DESC bd = bb->GetDesc();
    bool cropNow = false;
    // [campfire] pair_one_pose: a new pair's left eye goes into the other left swapchain - the one shown (with its pair's right eye) stays as it is
    if (g_session && eye == 0 && g_campfire.load() && campfire::PairOnePose() && g_pairMode == kViewsHead && g_lastEye[0].ok &&
        g_lastEye[0].sc == g_eyeChain[0].sc)
        std::swap(g_eyeChain[0], g_leftSpare);
    if (g_session && EnsureEye(eye, bd, &crop, &cropNow)) {
        const double t0 = UsNow();
        g_gridTan[eye] = cropNow ? crop.tan : eyefov::FromAngles(g_fovUsed[eye].angleLeft, g_fovUsed[eye].angleRight, g_fovUsed[eye].angleUp,
                                                                  g_fovUsed[eye].angleDown);   // [headset_shot] grid: this image's edges
        g_copied[eye] = CopyInto(g_eyeChain[eye], bb);
        g_cropped[eye] = cropNow && g_copied[eye];
        if (g_copied[eye]) NearMakeLocked(eye, bb);   // [openxr] hands_over_panels: its near pixels, while the skill panel is up
        if (g_cropped[eye]) {
            g_cropFov[eye] = {atanf(crop.tan.l), atanf(crop.tan.r), atanf(crop.tan.u), atanf(crop.tan.d)};
            if (!g_cropTold && eye == 1) {
                g_cropTold = true;
                const float k = 57.29578f;
                LogF("vrcam: openxr - runtime_fov: each eye's swapchain holds only its own view - the right eye's box x %d-%d y %d-%d of the %llux%u picture, "
                     "submitted whole with fov %.1f %.1f %.1f %.1f (left right up down, deg); the copy is the one each eye always had, %.0f %% of its "
                     "pixels (%.2f ms on the CPU to record and submit it)", crop.x, crop.x + crop.w, crop.y, crop.y + crop.h, (unsigned long long)bd.Width,
                     bd.Height, g_cropFov[eye].angleLeft * k, g_cropFov[eye].angleRight * k, g_cropFov[eye].angleUp * k, g_cropFov[eye].angleDown * k,
                     100.0 * crop.w * crop.h / ((double)bd.Width * bd.Height), (UsNow() - t0) / 1000.0);
            }
        }
        // eyes by turns ([stereo] turn_warp): the eye was kept before (TurnKeep), the other is made after (TurnMake, TurnFinish)
        if (g_cfg.byTurns && !g_cfg.turnWarp) TurnForget();
    }
    ReleaseSRWLockExclusive(&g_lock);
}

void EndPair() {
    if (g_kind != kPair) return;
    g_pairOpen.store(false);
    if (g_pairYawAt.load()) g_pairYawAt.store(GetTickCount64());   // the timer's 250 ms from the pair's end
    AcquireSRWLockExclusive(&g_lock);
    if (g_session && !DeviceLost()) CloseFrame();   // (a removed device: the frame is not ended - the runtime fails too, and the game is on its way out)
    g_kind = kNone;
    ReleaseSRWLockExclusive(&g_lock);
}

void OnPresent(ID3D12Device* dev, ID3D12CommandQueue* queue, ID3D12Resource* bb, int pairEye) {
    {   // [render] vr_resolution: the render size the game is asked for (a post, never a wait), on every present
        if (bb) { const D3D12_RESOURCE_DESC d = bb->GetDesc(); g_outputSize.store(vrres::Pack({(uint32_t)d.Width, d.Height})); }
        vrres::Update(g_wnd, g_running.load() && g_state.load() == kCreated, vrres::Unpack(g_vrRecommended.load()), vrres::Unpack(g_vrMaximum.load()),
                      vrres::Unpack(g_outputSize.load()), g_cfg.on ? g_cfg.vrPick : rendersize::Pick{}, g_cfg.on && g_cfg.menuWide && !g_campfire.load() && !campfire::MenusKeepSize());   // ([campfire]: the eyes' own size; [frontend]: kept through creation too)
    }
    g_presentTid.store(GetCurrentThreadId(), std::memory_order_relaxed);
    if (DeviceLost()) return;
    if (g_kind != kPair && TakeStop()) Stop(false);
    if (g_campfire.load() && pairEye >= 0) {   // [campfire]: this present is one eye of the frame the camera opened; the right one ends it
        g_campNextEye.store(pairEye == 0 ? 1 : 0);   // ([campfire] pair_one_pose: the next camera's eye)
        if (g_kind == kPair) {
            if (bb) CopyEye(pairEye, bb);
            // ([campfire] frame_per_eye: either eye ends it - a frame to the headset at every game frame, the other eye as last drawn (CloseFrame's
            // turns); the next eye's camera opens the next frame, with its own fresh poses)
            if (pairEye == 1 || campfire::FramePerEye()) { g_campfireFrame.store(false); EndPair(); }
            g_campfireNoFrame.store(0);
        } else {
            if (!g_campfireIdle.load() && g_ss == XR_SESSION_STATE_FOCUSED) g_campfireNoFrame.fetch_add(1);   // (an idle or unfocused headset is no failure)
        }
        return;
    }
    // inside a pair: its own frame - and a pass of two presents its own eye (the replay copied it already)
    if (g_kind == kPair) { if (pairEye >= 0 && bb) CopyEye(pairEye, bb); return; }
    if (On() && g_state.load() == kIdle) { Start(dev, queue); return; }   // from the first present: menus too
    if (g_state.load() == kCreated && !g_running.load()) {   // waiting for the runtime's go
        AcquireSRWLockExclusive(&g_lock);
        if (g_session) Poll();
        ReleaseSRWLockExclusive(&g_lock);
    }
    if (!g_running.load()) return;
    if (pairEye == 0) return;   // a pair's left eye not as a picture of its own: the flat picture is one a pair, never eye after eye
    if (pairEye >= 0 && g_pairSpent) return;   // this pair had its frame already
    AcquireSRWLockExclusive(&g_lock);
    if (OpenFrame(kMono)) {
        g_pairYawAt.store(0);   // a flat frame: the body goes the game's way again
        if (g_fs.shouldRender && bb && EnsureChain(g_quadChain, bb->GetDesc(), "flat picture's")) g_copied[0] = CopyInto(g_quadChain, bb);
        g_film3dShown = g_fs.shouldRender && g_copied[0] && DrawFilm3d(bb);   // [cinema] video_3d: the film's two eyes for the big screen
        CloseFrame();
    }
    ReleaseSRWLockExclusive(&g_lock);
}

// BodyWalk come after the session was made (BodyWalk started later): the wish for its
// Mapping made again - the one at the start found no BodyWalk to take it (2026-10-10).
void FollowLink() {
    // a start that found no headset, again once its time has come - not over a running FlatVR
    if (const ULONGLONG at = g_retryAt.load(); at && g_state.load() == kFailed && GetTickCount64() >= at) {
        bool flatvr = false;
        FlatVRCounter(&flatvr);
        if (!g_cfg.on || g_final) g_retryAt.store(0);
        else if (flatvr) g_retryAt.store(GetTickCount64() + kRetryMs);
        else { g_retryAt.store(0); WriteSessionNote(L""); g_state.store(kIdle); }   // the next present starts it
    }
    static bool had = false;
    if (g_state.load() != kCreated) { had = false; return; }
    uint32_t caps = 0;
    const bool alive = link::HostAlive(&caps) && (caps & BW_LINK_CAP_XR_INPUT);
    // (direct_input governing - the key set AND the view F4: BodyWalk gets no controllers. In F1, F2, F3 it gets them as if the key were 0.
    // [openxr] direct_bodywalk_walk: its Mapping stays on the game's headset in F4 too - it walks the hero by the poses it is given there)
    const bool have = alive && (!directinput::Governing() || directinput::BodyWalkWalks());
    if (have && !had) {
        link::RequestPresenter(true);
        Log("vrcam: openxr - BodyWalk's Game Link is there: its Mapping on the game's headset (Game Link)");
    } else if (had && alive && !have) {
        link::RequestPresenter(false);   // F4 with direct_input again: BodyWalk's Mapping off the game's headset, as at the session's start
        Log("vrcam: openxr - F4 with direct_input: BodyWalk's Mapping off the game's headset again");
    }
    had = have;
}

// The session and the instance gone, FlatVR started again; final: the game is closing.
void Stop(bool final) {
    if (g_state.load() == kStarting) Sleep(200);   // (a start under way finishes under the lock)
    if (final)   // the DLL goes after this: a live end still destroying on its own thread is given a short while (vr/session_end.h)
        for (unsigned waited = 0; g_goneBusy.load() > 0 && waited < sessionend::kCloseWaitMs; waited += 10) Sleep(10);
    if (final) {   // the game's end: the lock waited for a bounded time - a start stuck inside the runtime keeps it (vr/exit_end.h kFinalLockMs)
        bool got = false;
        for (unsigned waited = 0; !(got = TryAcquireSRWLockExclusive(&g_lock) != 0) && waited < exitend::kFinalLockMs; waited += 10) Sleep(10);
        if (!got) {
            g_final = true;
            g_state.store(kFailed);
            LogF("vrcam: openxr - the game closes while the session is still starting inside the runtime (the lock not free in %u ms): the plugin goes without "
                 "destroying the runtime's handles", exitend::kFinalLockMs);
            return;
        }
    } else {
        AcquireSRWLockExclusive(&g_lock);
    }
    if (final) g_final = true;
    const bool had = g_session || g_inst;
    if (had) {
        if (g_kind != kNone) CloseFrame();
        // a live switch-off: the exit asked for and the session ended on the end's own thread (Teardown); the game closing: here, as before
        if (!final) g_requestExit = g_running.load() && g_session;
        if (g_running.load()) EndSessionNow(final ? "the game is closing" : "switched off", final);
        if (g_queue && g_fence) { g_queue->Signal(g_fence, ++g_fenceV); WaitFence(g_fenceV, 500); }   // our copies done before the images go
        Teardown();
        Log("vrcam: openxr - session and instance gone");
    }
    GuardClear(final ? "the game closes" : "switched off");
    g_state.store(final ? kFailed : kIdle);
    if (had) link::RequestPresenter(false);   // the Mapping back on FlatVR (if it was the game's)
    if (g_flatVrStopped) { link::RequestFlatVR(true); g_flatVrStopped = false; Log("vrcam: openxr - FlatVR started again"); }
    ReleaseSRWLockExclusive(&g_lock);
}

void Shutdown() { Stop(true); }

// [openxr] end_session_on_exit (vr/exit_end.h): the game's quit to Windows ends the headset session before the game tears its D3D12 device down - the way a live
// switch-off does it (the draw thread between two frames, or our own thread if no present takes it; the runtime's handles on the end's own thread,
// vr/session_end.h), waited for a bounded time.
namespace {
DWORD WINAPI ExitEndThread(void* p) {
    const exitend::Trigger t = (exitend::Trigger)(intptr_t)p;
    const double t0 = UsNow();
    const char* how = "the draw thread ended it between two frames";
    for (;;) {
        exitend::Progress pr;
        pr.stopTaken = !g_stopWanted.load();
        const int st = g_state.load();
        pr.sessionGone = st == kIdle || st == kFailed;
        pr.endsBusy = g_goneBusy.load();
        pr.starting = st == kStarting;
        const double ms = (UsNow() - t0) / 1000.0;
        switch (exitend::WaitStep(ms, pr)) {
            case exitend::Step::Done:
                LogF("vrcam: openxr - the game quits (%s): the headset session ended before the game's device goes, in %.0f ms (%s)", exitend::Name(t), ms, how);
                return 0;
            case exitend::Step::GiveUp:
                LogF("vrcam: openxr - the game quits (%s): the session's end not through in %.0f ms (%s) - the game goes on closing, as before", exitend::Name(t), ms,
                     pr.starting ? "the session still starting inside the runtime" : !pr.stopTaken ? "the stop was not taken" : !pr.sessionGone ? "the session still ending" : "the runtime's handles still being destroyed");
                return 0;
            case exitend::Step::StopHere:
                if (TakeStop()) {
                    how = "ended on our own thread - no present took it";
                    Stop(false);
                    continue;
                }
                break;
            case exitend::Step::Wait:
                break;
        }
        Sleep(5);
    }
}
}  // namespace

// [openxr] end_session_on_exit: d3d11.dll kept loaded to the process's end once a quit ends the session (exit_end.h: Serg's 0.203.2 exit - the instance's end let the
// runtime go and d3d11.dll with it, then the game's own DXGI teardown called a module that still read d3d11.dll's data). Pinned: no FreeLibrary unloads it.
void KeepD3D11(const char* why) {
    static std::atomic<bool> kept{false};
    if (kept.load()) return;
    HMODULE m = nullptr;
    if (GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_PIN, L"d3d11.dll", &m)) {
        if (!kept.exchange(true)) LogF("vrcam: openxr - d3d11.dll kept loaded to the game's end (%s; end_session_on_exit)", why);
        return;
    }
    static std::atomic<bool> told{false};
    if (!told.exchange(true)) LogF("vrcam: openxr - d3d11.dll not loaded (%s): nothing to keep", why);
}

void EndOnExit(int trigger) {
    const exitend::Trigger t = (exitend::Trigger)trigger;
    const uint64_t now = GetTickCount64();
    const int st = g_state.load();
    const uint64_t at = g_exitAt.load();
    switch (exitend::Decide(g_cfg.endOnExit, st == kStarting || st == kCreated, exitend::HoldStart(at, now))) {
        case exitend::Begin::Off: {
            static bool told = false;
            if (!told && (st == kStarting || st == kCreated)) {
                told = true;
                LogF("vrcam: openxr - the game quits (%s): the headset session is left to the game's exit, as before ([openxr] end_session_on_exit=0)", exitend::Name(t));
            }
            return;
        }
        case exitend::Begin::NoSession: {
            static bool told = false;
            if (!told) { told = true; LogF("vrcam: openxr - the game quits (%s): no headset session to end", exitend::Name(t)); }
            return;
        }
        case exitend::Begin::Already:
            return;
        case exitend::Begin::End:
            break;
    }
    g_exitAt.store(now ? now : 1);   // no new session while the game closes (Start)
    LogF("vrcam: openxr - the game quits (%s): the headset session is ended first ([openxr] end_session_on_exit)", exitend::Name(t));
    KeepD3D11(exitend::Name(t));   // the instance's end lets the runtime go - d3d11.dll must not go with it while the game's DXGI teardown is to come
    HookProcessExit();             // (the key turned on after the session started)
    g_stopWanted.store(true);   // the draw thread takes it at its next present, between two frames
    // On the present's own thread (a quit inside a present): it cannot wait for itself - its next present ends the session, or the DLL's detach does.
    if (GetCurrentThreadId() == g_presentTid.load(std::memory_order_relaxed)) return;
    HANDLE h = CreateThread(nullptr, 0, &ExitEndThread, (void*)(intptr_t)trigger, 0, nullptr);
    if (!h) return;   // (the draw thread still takes the stop)
    // The quit's thread (the game's window or UI thread) waits for the end: the game tears nothing down meanwhile. Messages sent to it are taken while it waits
    // (a present that sends one to the game's window must not wait on us); the wait has a limit of its own past the end's budget.
    const ULONGLONG until = GetTickCount64() + (ULONGLONG)exitend::kBudgetMs + 250;
    for (;;) {
        const ULONGLONG n = GetTickCount64();
        if (n >= until) break;
        const DWORD r = MsgWaitForMultipleObjects(1, &h, FALSE, (DWORD)(until - n), QS_SENDMESSAGE);
        if (r != WAIT_OBJECT_0 + 1) break;   // the end's thread done, the limit, or a failure
        MSG m;
        PeekMessageW(&m, nullptr, 0, 0, PM_NOREMOVE | PM_QS_SENDMESSAGE);   // (sent messages are handled inside the peek)
    }
    CloseHandle(h);
}

// [openxr] end_session_on_exit: the process's own exit (exit_end.h, 2026-11-06). Every quit to Windows passes ntdll!RtlExitUserProcess before Windows detaches a
// DLL - the title screen's confirm box and a game left straight to Windows too, which no message above sees. Virtual Desktop's runtime destroys what is left of
// ours in its own DLL_PROCESS_DETACH, after its LibOVRRT was detached: a freed D3D11 texture, 0xC0000409. So here - other threads still running, the loader lock
// free - the session, its swapchains and the instance are destroyed on a thread of ours (Stop(true), as the DLL's detach would have; the instance's end lets the
// runtime go now, its detach with nothing left to destroy), and the exit waits for it kExitStopMs at most. The key 0: straight on, as before.
namespace {
using ExitUserProcessFn = void(NTAPI*)(LONG);
ExitUserProcessFn g_exitUserProcess = nullptr;

DWORD WINAPI ProcessExitStopThread(void*) {
    Stop(true);
    return 0;
}

void EndOnProcessExit() {
    static std::atomic<bool> once{false};
    if (once.exchange(true)) return;
    const int st = g_state.load();
    const bool alive = st == kStarting || st == kCreated || g_session != XR_NULL_HANDLE || g_inst != XR_NULL_HANDLE;   // (a hint, read unlocked: Stop takes the lock)
    const int busy = g_goneBusy.load();
    switch (exitend::AtProcessExit(g_cfg.endOnExit, alive, busy)) {
        case exitend::AtExit::Off:
            if (alive) Log("vrcam: openxr - the game's process exits: the headset session is left to the DLLs' detach, as before ([openxr] end_session_on_exit=0)");
            return;
        case exitend::AtExit::Nothing:
            Log("vrcam: openxr - the game's process exits: nothing of the runtime's left to destroy (end_session_on_exit)");
            return;
        case exitend::AtExit::End:
            break;
    }
    const uint64_t now = GetTickCount64();
    g_exitAt.store(now ? now : 1);   // no new session meanwhile
    g_stopWanted.store(false);       // ended here, not by a present
    KeepD3D11(exitend::Name(exitend::Trigger::ProcessExit));
    LogF("vrcam: openxr - the game's process exits (%s%s): the headset session, its swapchains and the instance destroyed first, before Windows unloads the runtime "
         "(end_session_on_exit)", alive ? "a session or an instance there" : "no session", busy > 0 ? ", an earlier end still destroying" : "");
    const double t0 = UsNow();
    HANDLE h = CreateThread(nullptr, 0, &ProcessExitStopThread, nullptr, 0, nullptr);
    if (!h) { Log("vrcam: openxr - the game's process exits: no thread for the end - left to the DLLs' detach, as before"); return; }
    const DWORD r = WaitForSingleObject(h, (DWORD)exitend::kExitStopMs);
    CloseHandle(h);
    const double ms = (UsNow() - t0) / 1000.0;
    if (r == WAIT_OBJECT_0) LogF("vrcam: openxr - the game's process exits: the runtime's handles gone in %.0f ms - the exit goes on", ms);
    else LogF("vrcam: openxr - the game's process exits: the end not through in %.0f ms - the exit goes on as before", ms);
}

void NTAPI ExitUserProcessDetour(LONG code) {
    EndOnProcessExit();
    g_exitUserProcess(code);
}
}  // namespace

// Once, from a session's start with the key on (or a quit that ended a session): the detour reads the key live.
void HookProcessExit() {
    static std::atomic<bool> tried{false};
    if (tried.exchange(true)) return;
    void* fn = (void*)GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "RtlExitUserProcess");
    const MH_STATUS init = MH_Initialize();
    const bool ok = fn && (init == MH_OK || init == MH_ERROR_ALREADY_INITIALIZED) &&
                    MH_CreateHook(fn, (void*)&ExitUserProcessDetour, (void**)&g_exitUserProcess) == MH_OK && MH_EnableHook(fn) == MH_OK;
    if (ok) Log("vrcam: openxr - the process's exit watched (ntdll!RtlExitUserProcess): what is left of the runtime's is destroyed before its DLL goes (end_session_on_exit)");
    else LogF("vrcam: openxr - the process's exit NOT watched (%s): a quit no message shows is left to the DLLs' detach, as before", fn ? "the hook failed" : "no RtlExitUserProcess");
}

void DeviceGone(ID3D12Device* dev) {
    if (dev && dev == g_dev && g_state.load() != kIdle) Shutdown();
}

// FlatVR there to take the pictures: its head sample moved within the last 1.5 s (looked at twice a second at most - the
// mapping is opened each time). For pace::Tick ([stereo] pace_flatvr_only): with nothing to hand the pictures to, nothing to
// pace them to. One caller, the present's thread.
bool FlatVrRunning() {
    static ULONGLONG at = 0, movedAt = 0;
    static uint32_t last = 0;
    static bool state = false;
    const ULONGLONG now = GetTickCount64();
    if (at && now - at < 500) return state;
    at = now;
    bool running = false;
    const uint32_t c = FlatVRCounter(&running);
    if (running && c != last) movedAt = now;
    last = c;
    state = running && movedAt && now - movedAt < 1500;
    return state;
}
}  // namespace xr
