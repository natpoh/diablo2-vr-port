// patch_hunt_wire.h - [debug] patch_hunt, the plugin's side (vr/patch_hunt.cpp): the step from the ini (LoadSettings) or Ctrl+F8, the game's own
// graphics settings put to the step's values and given back (its setting objects and their own setter, on the UI thread - vr/patch_hunt.h has the
// places), a line at the top of the flat picture (D2RLoader's overlay) and a line in the log at every change. The steps: vr/patch_hunt.h.
#pragma once

#include <D2RLPlugin/context.h>

#include <cstdint>

namespace patchhunt {

// What the other suspects are as the ini has them (the log's line at a change tells them beside the step).
struct Suspects {
    int depthFixMode = 0;            // [render] depth_fix_mode as read (before the step)
    bool lightBoundsFix = false, lightBoundsFlat = false;
    bool fog = false, sky = false, gameSky = false, ceiling = false, gameCeiling = false, blur = false;
    int platform = 0;                // [mode] platform
    float flatShiftX = 0.0f, flatShiftY = 0.0f;
};

// From D2RLoaderLoadPlugin: the overlay (D2RLoader takes a frame callback only at the load) and the UI thread's service.
void Init(const D2RL::PluginContext* ctx, const wchar_t* iniPath);
// From LoadSettings, every read of the ini: the step ([debug] patch_hunt), the pipeline's K ([debug] patch_hunt_pipe) and the rest as read.
void Configure(int step, int pipeK, const Suspects& s);
// From LoadSettings, every read of the ini: [render] preset_game_options and the Quality preset the keys match (shared/quality_presets.h Match;
// kCount = Custom). Ticked and the preset not the one put last (d2r_vr_game_options.txt): its game options (kGameOptions) go through the game's
// own setter once, on the UI thread, one log line with the old and new values. Unticked: nothing, and the file removed.
// weakGpuRule ([render] preset_game_options_weak_gpu): on a weak graphics card (vr/adapter_class.h Weak, from the game's own device - not
// known: the same) at most Low's values and never above the game's own now (shared/quality_presets.h GameOptionTo). flatAlone ([render]
// preset_game_options_flat_alone) with flat ([mode] platform=0): nothing put, `served` not written - the preset goes in at the first VR start.
void PresetGameOptions(bool on, int preset, bool weakGpuRule, bool flatAlone, bool flat);
// The step in force (the update thread, the draw thread: one atomic load).
int Step();
// vrcam's update thread, every 1 ms: Ctrl+F8 next step, Ctrl+Shift+F8 back, Ctrl+Alt+F8 / Ctrl+Alt+Shift+F8 the next / last pipeline of step 8 -
// written to the ini (the reload brings them back through Configure); and the game's settings due to the UI thread.
void KeyTick(bool focus);
void Tick();
// The game's graphics options now (AO, shadows, lights, anti aliasing, DLSS, resolution scale - vr/patch_hunt.h's order), -1 not known. Any thread
// but the picture's (it takes the lock the UI thread's run holds).
void GameValues(int out[6]);
// [render] vram_guard_game_scale (vr/vram_guard.h): the game's own Resolution Scale down a step (vramguard::ScaleTarget of the value now and
// `factor`), through its setter on the UI thread - the game keeps it in its Settings.json as the player's pick in its menu. One log line and a
// short line on the flat picture. Already at the game's least (50): said once, nothing put. Any thread.
void LowerResolutionScale(double factor);
// A short line at the top left of the flat picture for `ms` (the capture key's "capture saved").
void Notice(const char* text, unsigned ms);

}  // namespace patchhunt
