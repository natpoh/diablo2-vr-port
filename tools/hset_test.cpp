// Tests for the settings panel in the headset ([openxr] headset_settings): its keys and model, the hit test
// on the painted atlas, the chord and the lasers with made-up poses, the release gate, the ini transaction
// (backup, conflict) on files in a temp folder, the ini thread and the picture. No headset, no game.
//
//   build\Release\hset_test.exe        (exit code 0 = all passed)

#define WIN32_LEAN_AND_MEAN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <intrin.h>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <set>
#include <sstream>
#include <string>
#include <vector>

#include "hset_panel.h"
#include "patch_hunt.h"   // the game's graphics options the Quality presets put ([render] preset_game_options)
#include "hset_life.h"
#include "hset_scene.h"
#include "low_hp.h"
#include "view_gate.h"
#include "hset_paint.h"
#include "hset_store.h"
#include "ini_txn.h"
#include "turn_mode.h"
#include "f2_map.h"   // [hud_third] map_x / map_y / map_size: the F2 page's ranges are the plugin's clamps

using namespace hset;

static int g_fail = 0, g_checks = 0;
#define CHECK(c, msg)                                                       \
    do {                                                                    \
        ++g_checks;                                                         \
        if (!(c)) { ++g_fail; std::printf("FAIL line %d: %s\n", __LINE__, msg); } \
    } while (0)

// -- helpers ----------------------------------------------------------------------------
static Q Mul(const Q& a, const Q& b) {
    return {a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y, a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x,
            a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w, a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z};
}
// An aim pose at `from` pointing at the world point `to`.
static Pose Aim(V3 from, V3 to) {
    const V3 d = Unit(Sub(to, from));
    const float yaw = std::atan2(-d.x, -d.z);
    const float pitch = std::asin(d.y);
    const Q pq{std::sin(0.5f * pitch), 0.0f, 0.0f, std::cos(0.5f * pitch)};   // about +x: + looks up
    Pose p;
    p.p = from;
    p.q = Mul(YawQ(yaw), pq);
    p.valid = true;
    return p;
}
// The world point at (u, v) of a panel.
static V3 PanelPoint(const Pose& panel, float u, float v) {
    return Add(panel.p, Rot(panel.q, {(u - 0.5f) * kWidthM, (0.5f - v) * kHeightM, 0.0f}));
}
// A tab the headset shows (walking in place closed, Serg 2026-11-22: no Walk tab, walk_in_place.h kOpen); the next one shown after i (kTabCount: none).
static bool TabOpen(int i) { return TabShown(i, 0); }
static int NextOpenTab(int i) { int j = i + 1; while (j < kTabCount && !TabOpen(j)) ++j; return j; }
static void Centre(const Rect& r, float* u, float* v) {
    *u = (r.x + 0.5f * r.w) / kW;
    *v = (r.y + 0.5f * r.h) / kH;
}
static Snapshot Snap(bool ready = true) {
    Snapshot s;
    s.ready = ready;
    return s;
}
static Pose Head(float y = 1.6f) {
    Pose p;
    p.p = {0.0f, y, 0.0f};
    p.valid = true;
    return p;
}

// A scripted session: frames of 11 ms.
struct Rig {
    Controller c;
    double ms = 1000.0;
    Snapshot snap = Snap();
    Pose head = Head();
    Pose aim[2];
    bool present[2] = {true, true};
    Pad pad[2];
    bool enabled = true, focused = true;
    bool calibrating = false;
    video::Env env;
    int view = 4;
    int openGuide = -1;            // the first-start guide asks for the panel on its Guide page (the page to start on)
    bool gripTaken[2] = {false, false};   // [weight] weapon_grip_no_chord: the grip holds the weapon
    bool chordOn = true;           // [debug] settings_two_grip_chord (the plugin passes it; off by default - the chord tests below keep it on)
    bool toggle = false;           // the long press of the right stick click
    party::View party;             // the game's roster (the Party page)
    FrameOut last;
    FrameOut Step(double dt = 11.0) {
        FrameIn f;
        ms += dt;
        f.ms = ms;
        f.enabled = enabled;
        f.focused = focused;
        f.calibrating = calibrating;
        f.env = env;
        f.view = view;
        f.openGuide = openGuide;
        f.head = head;
        for (int h = 0; h < 2; ++h) { f.aim[h] = aim[h]; f.present[h] = present[h]; f.pad[h] = pad[h]; f.gripTaken[h] = gripTaken[h]; }
        f.chordOn = chordOn;
        f.toggle = toggle;
        toggle = false;   // (a request: one frame)
        f.snapshot = snap;
        f.party = party;
        last = c.Step(f);
        if (last.action.what == Do::Calibrate) calibrating = true;   // the glue asks the plugin, whose measurement is running from the next frame
        return last;
    }
    void Run(double totalMs) {
        for (double t = 0; t < totalMs; t += 11.0) Step();
    }
    void Grips(bool on) {
        for (int h = 0; h < 2; ++h) {
            pad[h].squeeze = on ? 0.9f : 0.0f;
            if (on) pad[h].buttons |= kSqueeze; else pad[h].buttons &= ~kSqueeze;
        }
    }
    void StickDown(int hand, bool on) { if (on) pad[hand].buttons |= kStick; else pad[hand].buttons &= ~kStick; }
    // a click of a thumbstick: down for two frames
    FrameOut ClickStick(int hand) {
        StickDown(hand, true);
        FrameOut o = Step();
        Step();
        StickDown(hand, false);
        Step();
        return o;
    }
    // the chord: both grips squeezed, a beat, a click (the grips let go after)
    void Open() {
        Grips(true);
        Run(400);
        ClickStick(1);
        Grips(false);
        Step();
    }
    void Point(int hand, float u, float v) { aim[hand] = Aim({hand ? 0.25f : -0.25f, 1.3f, 0.0f}, PanelPoint(c.PanelPose(), u, v)); }
    void PullTrigger(int hand, bool on) { pad[hand].trigger = on ? 1.0f : 0.0f; if (on) pad[hand].buttons |= kTrigger; else pad[hand].buttons &= ~kTrigger; }
    // one click on a button, the trigger of `hand`
    FrameOut Click(int hand, const Rect& r) {
        float u, v;
        Centre(r, &u, &v);
        Point(hand, u, v);
        Step();
        PullTrigger(hand, true);
        FrameOut o = Step();
        PullTrigger(hand, false);
        Step();
        return o;
    }
};

// -- 1. the table of keys ----------------------------------------------------------------------
static void TestDefs() {
    std::set<std::wstring> seen;
    int perPage[kMaxPages] = {};
    for (int i = 0; i < kCount; ++i) {
        const Def& d = kDefs[i];
        CHECK(seen.insert(std::wstring(d.section) + L"/" + d.key).second, "a key twice in the table");
        CHECK(d.page == kNoPage || (d.page >= 0 && d.page < kMaxPages), "page in range, or no row (a hand-drawn page's key)");
        if (d.page >= 0 && d.page < kMaxPages) ++perPage[d.page];
        if (d.type == DefType::Choice) {   // a pick of the key bindings' list: 0 .. Custom, whatever the table's range columns say (TestKeys)
            CHECK(IsBindKey(i) && d.page != kNoPage && d.label[0] && d.detail[0], "a choice is a binding row, with a label and a detail");
            CHECK(Normalize(i, NAN) == d.def && Normalize(i, -5.0f) == 0.0f && Normalize(i, 1000.0f) == (float)keys::CustomPick(), "a pick is clamped to the list and Custom");
            continue;
        }
        CHECK(d.min <= d.def && d.def <= d.max, "default inside its range");
        CHECK(d.max > d.min && d.step > 0.0f, "range and step make sense");
        CHECK(Normalize(i, d.def) == d.def || std::fabs(Normalize(i, d.def) - d.def) < 1e-4f, "the default is on the grid");
        CHECK(Normalize(i, Normalize(i, 1.2345f)) == Normalize(i, 1.2345f), "Normalize is idempotent");
        CHECK(Normalize(i, NAN) == d.def && Normalize(i, INFINITY) == d.def, "not a number is the default");
        CHECK(std::fabs(Normalize(i, d.min - 100.0f) - d.min) < 1e-4f && std::fabs(Normalize(i, d.max + 100.0f) - d.max) < 1e-4f, "clamped to the range");
        if (IsToggle(d)) CHECK(d.off[0] && d.on[0], "a toggle has two faces");
        else CHECK(d.fmt[0] == '%', "a stepper has a format");
        CHECK(d.label[0] && d.detail[0], "label and detail");
    }
    for (int p = 0; p < kMaxPages; ++p)
        CHECK(perPage[p] <= kRowsTight && (perPage[p] <= kRowsMax || TightRows(p)) && (perPage[p] <= kRowsPerPage || CloseRows(p)),
              "no more rows than the page has room for (a seventh: the rows closer; an eighth: closest)");
    CHECK(perPage[kPageView] <= kRowsPerPage - 1, "the first page keeps its last row for the game view buttons");
    CHECK(RowsOn(kPageView) > 0 && RowsOn(kPageOptions) > 0, "the two table pages have rows");
    CHECK(RowsOn(kPageGuide) == 0 && RowsOn(kPageCoop) == 0, "the Co-op and Guide pages have no table rows (they draw their own)");
    CHECK(RowsOn(kPageVideo) == 7, "the Video page: its slider by hand, seven table rows under it (the Quality preset, the Draw distance, 3D in the headset, Sky / Fog drawn by, the Potato light's two brightnesses)");
    CHECK(RowsOn(kPageBody) == 1 && KeyAt(kPageBody, 0) == kKeySeated, "the Body page: one table row on top, how you play ([calibration] seated)");
    CHECK(PageCount() == 28 && PageCount() <= kMaxPages && kTabCount == 17,
          "twenty-eight pages under seventeen tabs (Controls' two, Melee's two, World's four, Party under Co-op, Render under Video, F1, F2 and F3 under View, Map under HUD; F5 its own)");
    {   // F5 (Serg 2026-11-19: "и так же во внутреннем оврелее" "для ф5"): a tab of its own after View - VR F5's five keys as D2R VR Settings > F5 has
        // them, the same ini keys, live; shown in every view (F5 is switched on from another); in VR F5 (view 5) the pages are F1 - F3's
        CHECK(RowsOn(kPageF5) == 7 && CloseRows(kPageF5) && !TightRows(kPageF5) && StartsTab(kPageF5) && TabOf(kPageF5) == TabOf(kPageView) + 1 && TabPage(TabOf(kPageF5)) == kPageF5,
              "F5: seven rows (stood closer), its own tab after View; no camera-on-the-head row (Settings' only)");
        const char* const keys[7] = {"f5_ar_view", "f5_toolbar", "f5_toolbar_below_cm", "f5_toolbar_ahead_cm", "f5_map", "f5_map_size", "f5_aim_tilt_pct"};
        const wchar_t* const secs[7] = {L"mode", L"hud", L"hud", L"hud", L"hud", L"hud", L"body"};
        const float defs[7] = {0.0f, 0.0f, 33.0f, 32.0f, 0.0f, 100.0f, 60.0f};   // (the toolbar's: Serg's 33 / 32; the map's size 100 = as now; the arms 60 %)
        for (int r = 0; r < 7; ++r) {
            const int k = KeyAt(kPageF5, r);
            char name[48] = {};
            if (k >= 0) snprintf(name, sizeof name, "%ls", kDefs[k].key);
            CHECK(k >= 0 && !wcscmp(kDefs[k].section, secs[r]) && !strcmp(name, keys[r]) && kDefs[k].def == defs[r] && kDefs[k].live &&
                      IsToggle(kDefs[k]) == (r < 2 || r == 4) && Normalize(k, defs[r]) == defs[r],
                  "an F5 row: its ini key, the plugin's default (on the grid), live");
            if (k >= 0) CHECK(std::strlen(kDefs[k].label) <= 30 && std::strlen(kDefs[k].detail) <= 52, "the texts fit the row");
        }
        const int below = KeyAt(kPageF5, 2), ahead = KeyAt(kPageF5, 3);
        CHECK(IndexOf(L"mode", L"f5_head_look") < 0, "f5_head_look: not in the headset's table (Settings' F5 tab only)");
        const int msize = KeyAt(kPageF5, 5);
        CHECK(kDefs[msize].min >= 30.0f && kDefs[msize].max <= 300.0f, "the map's size inside the plugin's clamp (vr/f5_hud.h)");
        CHECK(kDefs[below].min >= 5.0f && kDefs[below].max <= 90.0f && kDefs[ahead].min >= 15.0f && kDefs[ahead].max <= 120.0f,
              "inside the plugin's clamps (vr/f5_toolbar.h)");
        for (int view = 0; view <= kViewF5; ++view) CHECK(PageShown(kPageF5, view) && TabShown(TabOf(kPageF5), view), "every view shows it");
        CHECK(FlatView(kViewF5) && !PageShown(kPageBody, kViewF5) && !PageShown(kPageF1, kViewF5) && !PageShown(kPageF3, kViewF5) &&
                  ViewSubPage(kViewF5) < 0 && PageShown(kPageHud, kViewF5),
              "VR F5: F1 - F3's pages (no F4 body, no F1 / F3 page)");
        CHECK(!std::strcmp(kPageNames[kPageF5], "F5") && !std::strcmp(kTabNames[TabOf(kPageF5)], "F5"), "the page's and the tab's name");
        Snapshot s;
        s.ready = true;
        Model m;
        m.Open(s);
        m.SetView(kViewF5);
        CHECK(m.View() == kViewF5, "the panel takes view 5");
        m.Click({Kind::Tab, kPageF5, 0});
        CHECK(m.page == kPageF5, "the page opens");
        m.Click({Kind::Change, ahead, 1});
        CHECK(std::fabs(m.Get()[ahead] - 33.0f) < 1e-3f, "+ 1 cm farther");
    }
    {   // Walk (Serg 2026-11-19): [walk_in_place] - the tick, the source (2026-11-22), then the three trims and the run point; a tab of its own before the
        // Guide, F4 only, live
        const int on = IndexOf(L"walk_in_place", L"on");
        CHECK(RowsOn(kPageWalk) == 6 && KeyAt(kPageWalk, 0) == on && KeyAt(kPageWalk, 1) == kKeyWalkSource && StartsTab(kPageWalk) &&
                  TabOf(kPageWalk) + 1 == TabOf(kPageGuide),
              "Walk: its tick first, then the source, six rows, its own tab just before the Guide");
        CHECK(IsToggle(kDefs[kKeyWalkSource]) && kDefs[kKeyWalkSource].def == 0.0f && !strcmp(kDefs[kKeyWalkSource].off, "Built-in") &&
                  !strcmp(kDefs[kKeyWalkSource].on, "BodyWalk"),
              "Walk by: Built-in / BodyWalk, the built-in library as shipped (as before)");
        CHECK(std::strlen(kDefs[kKeyWalkSource].label) <= 30 && std::strlen(kDefs[kKeyWalkSource].detail) <= 52, "the source's texts fit the row");
        int library = 0;
        for (int r = 0; r < RowsOn(kPageWalk); ++r) {
            const int k = KeyAt(kPageWalk, r);
            library += WalkLibraryKey(k) ? 1 : 0;
            CHECK(!WalkLibraryRowIdle(k, 0.0f), "with the built-in library every row works");
            CHECK(WalkLibraryRowIdle(k, 1.0f) == (k != on && k != kKeyWalkSource), "with BodyWalk the four library rows are greyed, the tick and the source not");
        }
        CHECK(library == 4, "four library rows: the three trims and the run point");
        if (wip::kOpen) {   // a click on a greyed row changes nothing; on the source it does, and back (the tab hidden while walking is closed)
            Snapshot s;
            for (int i = 0; i < kCount; ++i) s.values[i] = s.file[i] = kDefs[i].def;
            s.ready = true;
            Model m;
            m.Open(s);
            m.SetView(4);
            m.Click({Kind::Tab, kPageWalk, 0});
            const int sens = IndexOf(L"walk_in_place", L"sensitivity");
            m.Click({Kind::Change, sens, 1});
            CHECK(std::fabs(m.Get()[sens] - 55.0f) < 1e-3f, "built-in: + moves the sensitivity");
            m.Click({Kind::Change, kKeyWalkSource, 1});
            CHECK(m.Get()[kKeyWalkSource] > 0.5f, "the source flips to BodyWalk");
            m.Click({Kind::Change, sens, 1});
            CHECK(std::fabs(m.Get()[sens] - 55.0f) < 1e-3f, "BodyWalk: the sensitivity's + does nothing (greyed)");
            m.Click({Kind::Change, kKeyWalkSource, 1});
            CHECK(m.Get()[kKeyWalkSource] < 0.5f, "and back to the built-in library");
        }
        CHECK(on >= 0 && IsToggle(kDefs[on]) && kDefs[on].def == 0.0f, "Move by walking: a tick, off as shipped (everything as before)");
        for (const wchar_t* k : {L"sensitivity", L"speed", L"smoothing"}) {
            const int i = IndexOf(L"walk_in_place", k);
            CHECK(i >= 0 && kDefs[i].def == 50.0f && kDefs[i].min == 0.0f && kDefs[i].max == 100.0f && kDefs[i].page == kPageWalk, "a trim: 0 - 100 %, 50 = BodyWalk's profile as it is");
        }
        const int run = IndexOf(L"walk_in_place", L"run_at");
        CHECK(run >= 0 && kDefs[run].def == 80.0f && kDefs[run].min == 20.0f && kDefs[run].max == 100.0f, "the run point: 20 - 100 % (100 never), 80 as walk by lean");
        for (int r = 0; r < 6; ++r) CHECK(kDefs[KeyAt(kPageWalk, r)].live && F4OnlyKey(KeyAt(kPageWalk, r)), "each row live, F4 only");
        CHECK(F4OnlyPage(kPageWalk) && !PageShown(kPageWalk, 1) && !PageShown(kPageWalk, 3) && PageShown(kPageWalk, 4) == wip::kOpen && PageShown(kPageWalk, 0) == wip::kOpen,
              "the tab: F4 (and view 0), not VR F1 - F3; hidden everywhere while walking in place is closed (Serg 2026-11-22)");
        CHECK(wip::kOpen || (!TabShown(TabOf(kPageWalk), 4) && TabRect(TabOf(kPageWalk), 4).w == 0 &&
                             TabRect(TabOf(kPageGuide), 4).x == TabRect(TabOf(kPageWalk) - 1, 4).x + TabRect(TabOf(kPageWalk) - 1, 4).w + 8),
              "closed: no Walk tab in F4, the Guide right after the tab before it (no gap)");
    }
    {   // F1 (Serg 2026-11-13): the View tab's second page in VR F1 - [top] perspective, tilt, distance as D2R VR Settings > UI: F1 above > "View from
        // above" has them, live; VR F1 only (and Settings' own / a test); the bottom bar's F1 / View
        CHECK(RowsOn(kPageF1) == 5 && !CloseRows(kPageF1) && TabOf(kPageF1) == TabOf(kPageView) && !StartsTab(kPageF1) && LeadOf(kPageF1) == kPageView,
              "F1: five rows under the View tab (and [top] sky / fog since Serg's \"F1 also needs the fog and sky tick\")");
        const int persp = KeyAt(kPageF1, 0), tilt = KeyAt(kPageF1, 1), dist = KeyAt(kPageF1, 2);
        CHECK(persp >= 0 && !wcscmp(kDefs[persp].section, L"top") && !wcscmp(kDefs[persp].key, L"perspective") && IsToggle(kDefs[persp]) &&
                  kDefs[persp].def == 0.0f && kDefs[persp].live,
              "Real geometry: [top] perspective, a tick, off when the key is missing (the plugin's default), live");
        CHECK(tilt >= 0 && !wcscmp(kDefs[tilt].section, L"top") && !wcscmp(kDefs[tilt].key, L"tilt") && !IsToggle(kDefs[tilt]) && kDefs[tilt].def == 0.0f &&
                  kDefs[tilt].min == -40.0f && kDefs[tilt].max == 60.0f && kDefs[tilt].live && Normalize(tilt, -15.0f) == -15.0f,
              "Camera tilt: [top] tilt, -40 - 60 degrees as the plugin clamps it, the shipped -15 a step, live");
        CHECK(dist >= 0 && !wcscmp(kDefs[dist].section, L"top") && !wcscmp(kDefs[dist].key, L"distance") && !IsToggle(kDefs[dist]) &&
                  kDefs[dist].def == 100.0f && kDefs[dist].min == 50.0f && kDefs[dist].max == 300.0f && kDefs[dist].live && Normalize(dist, 100.0f) == 100.0f,
              "Camera distance: [top] distance, 50 - 300 % as the plugin clamps it, 100 = the game's own, live");
        const int sky = KeyAt(kPageF1, 3), fog = KeyAt(kPageF1, 4);
        CHECK(sky == kKeyTopSky && fog == kKeyTopFog && IsToggle(kDefs[sky]) && IsToggle(kDefs[fog]) && kDefs[sky].def == 0.0f && kDefs[fog].def == 0.0f &&
                  kDefs[sky].live && kDefs[fog].live,
              "Game's sky / Game's fog: [top] sky and fog, ticks, off as before, live");
        for (int k : {persp, tilt, dist, sky, fog}) CHECK(std::strlen(kDefs[k].label) <= 30 && std::strlen(kDefs[k].detail) <= 60, "the texts fit the row");
        CHECK(PageShown(kPageF1, 1) && PageShown(kPageF1, 0) && !PageShown(kPageF1, 2) && !PageShown(kPageF1, 3) && !PageShown(kPageF1, 4),
              "VR F1 only (and Settings' own)");
        float u = (kPreviewBtn.x + 0.5f * kPreviewBtn.w) / kW, v = (kPreviewBtn.y + 0.5f * kPreviewBtn.h) / kH;
        CHECK((HitTest(kPageView, u, v, 1) == Hit{Kind::Tab, kPageF1, 0}) && (HitTest(kPageF1, u, v, 1) == Hit{Kind::Tab, kPageView, 0}),
              "View's F1 button in VR F1, F1's View button");
        CHECK((HitTest(kPageView, u, v, 0) == Hit{Kind::Tab, kPageF3, 0}) && (HitTest(kPageView, u, v, 2) == Hit{Kind::Tab, kPageF2, 0}),
              "view 0 keeps the F3 button; VR F2 its F2 one");
        CHECK(!std::strcmp(kPageNames[kPageF1], "F1"), "the page's name");
        Snapshot s;
        s.ready = true;
        Model m;
        m.Open(s);
        m.Click({Kind::Tab, kPageF1, 0});
        CHECK(m.page == kPageF1, "the page opens");
        m.Click({Kind::Change, dist, 1});
        CHECK(std::fabs(m.Get()[dist] - 110.0f) < 1e-3f && (kLiveMask & Bit(dist)) && (kLiveMask & Bit(tilt)) && (kLiveMask & Bit(persp)),
              "+ zooms out 10 %; all three keys live");
        for (int i = 0; i < 30; ++i) m.Click({Kind::Change, dist, -1});
        CHECK(std::fabs(m.Get()[dist] - 50.0f) < 1e-3f, "- stops at 50 %");
        m.Click({Kind::Change, tilt, -1});
        CHECK(std::fabs(m.Get()[tilt] + 5.0f) < 1e-3f, "tilt steps by 5 degrees");
        // what the camera rows need, under their names in amber: Real geometry, and for the sky / fog the game drawing it
        m.Click({Kind::Change, persp, 1});
        const float persp1 = m.Get()[persp], gameSky = m.Get()[kKeyGameSky], gameFog = m.Get()[kKeyGameFog];
        CHECK(TopViewMissing(m, persp) == nullptr, "Real geometry's own line: no need");
        if (persp1 < 0.5f) CHECK(TopViewMissing(m, dist) && std::strstr(TopViewMissing(m, dist), "Real geometry"), "off: tilt / distance say they need it");
        else {
            CHECK(TopViewMissing(m, dist) == nullptr && TopViewMissing(m, tilt) == nullptr, "on: the camera rows need nothing more");
            CHECK((TopViewMissing(m, sky) != nullptr) == (gameSky < 0.5f) && (TopViewMissing(m, fog) != nullptr) == (gameFog < 0.5f),
                  "the sky / fog say so while the game does not draw that sky / fog");
        }
        m.Click({Kind::Change, persp, 1});   // (a tick flips)
        CHECK((m.Get()[persp] < 0.5f) != (persp1 < 0.5f) && (TopViewMissing(m, sky) != nullptr || persp1 < 0.5f), "the other way round");
    }
    {   // F2 (a player 2026-11-25 via Serg: "its always too far in top right corner"): the View tab's second page in VR F2 - [hud_third] map_x / map_y /
        // map_size as D2R VR Settings > UI: F2 behind has them (vr/f2_map.h), live; VR F2 only (and Settings' own / a test); the bottom bar's F2 / View
        CHECK(RowsOn(kPageF2) == 3 && !CloseRows(kPageF2) && TabOf(kPageF2) == TabOf(kPageView) && !StartsTab(kPageF2) && LeadOf(kPageF2) == kPageView,
              "F2: three rows under the View tab");
        const int mx = KeyAt(kPageF2, 0), my = KeyAt(kPageF2, 1), ms = KeyAt(kPageF2, 2);
        const wchar_t* const keys[3] = {L"map_x", L"map_y", L"map_size"};
        const float defs[3] = {0.0f, 0.0f, 100.0f};
        for (int r = 0; r < 3; ++r) {
            const int k = KeyAt(kPageF2, r);
            CHECK(k >= 0 && !wcscmp(kDefs[k].section, L"hud_third") && !wcscmp(kDefs[k].key, keys[r]) && !IsToggle(kDefs[k]) && kDefs[k].def == defs[r] &&
                      kDefs[k].live && Normalize(k, defs[r]) == defs[r],
                  "an F2 row: [hud_third]'s key, the plugin's default (as now, on the grid), live");
            if (k >= 0) CHECK(std::strlen(kDefs[k].label) <= 30 && std::strlen(kDefs[k].detail) <= 52, "the texts fit the row");
        }
        CHECK(kDefs[mx].min == f2map::kShiftMin && kDefs[mx].max == f2map::kShiftMax && kDefs[my].min == f2map::kShiftMin && kDefs[my].max == f2map::kShiftMax &&
                  kDefs[ms].min == f2map::kSizeMin && kDefs[ms].max == f2map::kSizeMax,
              "the plugin's clamps (vr/f2_map.h)");
        CHECK(PageShown(kPageF2, 2) && PageShown(kPageF2, 0) && !PageShown(kPageF2, 1) && !PageShown(kPageF2, 3) && !PageShown(kPageF2, 4) && !PageShown(kPageF2, kViewF5),
              "VR F2 only (and Settings' own)");
        float u = (kPreviewBtn.x + 0.5f * kPreviewBtn.w) / kW, v = (kPreviewBtn.y + 0.5f * kPreviewBtn.h) / kH;
        CHECK((HitTest(kPageView, u, v, 2) == Hit{Kind::Tab, kPageF2, 0}) && (HitTest(kPageF2, u, v, 2) == Hit{Kind::Tab, kPageView, 0}),
              "View's F2 button in VR F2, F2's View button");
        CHECK(ViewSubPage(2) == kPageF2 && ViewSubPage(1) == kPageF1 && ViewSubPage(3) == kPageF3 && ViewSubPage(0) == kPageF3 && ViewSubPage(4) < 0,
              "each view its own page; view 0 keeps F3's");
        CHECK(!std::strcmp(kPageNames[kPageF2], "F2"), "the page's name");
        Snapshot s;
        s.ready = true;
        Model m;
        m.Open(s);
        m.Click({Kind::Tab, kPageF2, 0});
        CHECK(m.page == kPageF2, "the page opens");
        m.Click({Kind::Change, mx, 1});
        CHECK(std::fabs(m.Get()[mx] - 5.0f) < 1e-3f && (kLiveMask & Bit(mx)) && (kLiveMask & Bit(my)) && (kLiveMask & Bit(ms)), "+ moves it 5 %; all three keys live");
        for (int i = 0; i < 40; ++i) m.Click({Kind::Change, mx, 1});
        CHECK(std::fabs(m.Get()[mx] - 90.0f) < 1e-3f, "+ stops at 90 %");
        for (int i = 0; i < 60; ++i) m.Click({Kind::Change, ms, -1});
        CHECK(std::fabs(m.Get()[ms] - 30.0f) < 1e-3f, "- stops at 30 %");
    }
    {   // F3 (Serg 2026-11-08, "Yes, add them"): the View tab's second page - [table] full_width and draw_distance as D2R VR Settings > Camera > "F3 The
        // game on your floor" has them, live; VR F3 only (and Settings' own / a test); the bottom bar's F3 / View
        CHECK(RowsOn(kPageF3) == 2 && !CloseRows(kPageF3) && TabOf(kPageF3) == TabOf(kPageView) && !StartsTab(kPageF3) && LeadOf(kPageF3) == kPageView,
              "F3: two rows under the View tab");
        const int full = KeyAt(kPageF3, 0), dist = KeyAt(kPageF3, 1);
        CHECK(full >= 0 && !wcscmp(kDefs[full].section, L"table") && !wcscmp(kDefs[full].key, L"full_width") && IsToggle(kDefs[full]) && kDefs[full].def == 1.0f &&
                  kDefs[full].live,
              "Full width: [table] full_width, a tick, on as shipped (since 0.216), live");
        CHECK(dist >= 0 && !wcscmp(kDefs[dist].section, L"table") && !wcscmp(kDefs[dist].key, L"draw_distance") && !IsToggle(kDefs[dist]) &&
                  kDefs[dist].def == 0.0f && kDefs[dist].min == 0.0f && kDefs[dist].max == 8.0f && kDefs[dist].step == 1.0f && kDefs[dist].live,
              "F3 draw distance: [table] draw_distance, 0 (as the other views) - 8, the Draw distance slider's stops, live as the Settings slider");
        CHECK(!std::strcmp(kDefs[full].label, "Full width") && !std::strcmp(kDefs[dist].label, "F3 draw distance"), "Settings' words");
        for (int k : {full, dist}) CHECK(std::strlen(kDefs[k].label) <= 30 && std::strlen(kDefs[k].detail) <= 52, "the texts fit the row");
        CHECK(PageShown(kPageF3, 3) && PageShown(kPageF3, 0) && !PageShown(kPageF3, 1) && !PageShown(kPageF3, 2) && !PageShown(kPageF3, 4),
              "VR F3 only (and Settings' own)");
        CHECK(KeyAt(kPageView, kViewRow - 1) >= 0 && RowsOn(kPageView) == kViewRow, "the View page as it was: five rows, the game view's buttons");
        float u = (kPreviewBtn.x + 0.5f * kPreviewBtn.w) / kW, v = (kPreviewBtn.y + 0.5f * kPreviewBtn.h) / kH;
        CHECK((HitTest(kPageView, u, v, 3) == Hit{Kind::Tab, kPageF3, 0}) && (HitTest(kPageF3, u, v, 3) == Hit{Kind::Tab, kPageView, 0}),
              "View's F3 button, F3's View button");
        CHECK(HitTest(kPageView, u, v, 4).kind == Kind::None && (HitTest(kPageView, u, v, 1) == Hit{Kind::Tab, kPageF1, 0}),
              "no F3 button in VR F1 (its F1 one) or F4");
        CHECK(!std::strcmp(kPageNames[kPageF3], "F3"), "the page's name");
        // a change on the page: written by itself (live), no Apply - as D2R VR Settings' slider
        Snapshot s;
        s.ready = true;
        Model m;
        m.Open(s);
        m.Click({Kind::Tab, kPageF3, 0});
        CHECK(m.page == kPageF3, "the page opens");
        m.Click({Kind::Change, dist, 1});
        CHECK(std::fabs(m.Get()[dist] - 1.0f) < 1e-4f && (kLiveMask & Bit(dist)) && (kLiveMask & Bit(full)), "+ steps to stop 1; both keys live");
        m.Click({Kind::Change, dist, -1});
        m.Click({Kind::Change, dist, -1});
        CHECK(std::fabs(m.Get()[dist]) < 1e-4f, "- stops at 0 (as the other views)");
    }
    {   // Render (Serg 2026-11-08): the Video tab's second page - seven rows, stood closer, above the status line; F4 only; the bottom bar's Render / Video
        CHECK(RowsOn(kPageRender) == 7 && CloseRows(kPageRender) && TabOf(kPageRender) == TabOf(kPageVideo) && !StartsTab(kPageRender),
              "Render: seven rows under the Video tab");
        static const wchar_t* const keys[7] = {L"foveated", L"foveated_strength", L"foveated_gaze", L"foveated_fullscreen", L"grass_lighting_coarse",
                                               L"shadows_once_a_pair", L"lens_mask"};
        for (int r = 0; r < 7; ++r)
            CHECK(KeyAt(kPageRender, r) >= 0 && std::wstring(kDefs[KeyAt(kPageRender, r)].section) == L"render" &&
                      std::wstring(kDefs[KeyAt(kPageRender, r)].key) == keys[r], "Render's rows in D2R VR Settings' order");
        CHECK(RowY(6, kPageRender) + RowStep(kPageRender) - 5 <= kStatus.y, "its last row above the status line");
        CHECK(!PageShown(kPageRender, 1) && !PageShown(kPageRender, 3) && PageShown(kPageRender, 4) && PageShown(kPageRender, 0), "F4 only (and Settings' own)");
        float u = (kPreviewBtn.x + 0.5f * kPreviewBtn.w) / kW, v = (kPreviewBtn.y + 0.5f * kPreviewBtn.h) / kH;
        CHECK((HitTest(kPageVideo, u, v, 4) == Hit{Kind::Tab, kPageRender, 0}) && (HitTest(kPageRender, u, v, 4) == Hit{Kind::Tab, kPageVideo, 0}),
              "Video's Render button, Render's Video button");
        CHECK(HitTest(kPageVideo, u, v, 2).kind == Kind::None, "no Render button in VR F2 (the page is F4's)");
        CHECK(!std::strcmp(kPageNames[kPageRender], "Render"), "the page's name");
    }
    {   // Map (Serg 2026-11-18): the HUD tab's second page - the map's mode on top (shared/map_mode.h), the big map's keep under it; F4 only;
        // the bottom bar's Map / HUD; a step of the mode writes its keys into the draft, all of them live (written by themselves)
        CHECK(RowsOn(kPageMap) == 3 && KeyAt(kPageMap, 0) == kKeyMapMode && KeyAt(kPageMap, 1) == kKeyMapBigKeep && KeyAt(kPageMap, 2) == IndexOf(L"hud", L"map_rotate") && TabOf(kPageMap) == TabOf(kPageHud) &&
                  !StartsTab(kPageMap) && LeadOf(kPageMap) == kPageHud && IsDerived(kKeyMapMode),
              "Map: the mode, the keep and the map turning (2026-12-03) under the HUD tab");
        CHECK(!PageShown(kPageMap, 1) && !PageShown(kPageMap, 2) && !PageShown(kPageMap, 3) && PageShown(kPageMap, 4) && PageShown(kPageMap, 0), "F4 only (and Settings' own)");
        float u = (kPreviewBtn.x + 0.5f * kPreviewBtn.w) / kW, v = (kPreviewBtn.y + 0.5f * kPreviewBtn.h) / kH;
        CHECK((HitTest(kPageHud, u, v, 4) == Hit{Kind::Tab, kPageMap, 0}) && (HitTest(kPageMap, u, v, 4) == Hit{Kind::Tab, kPageHud, 0}), "HUD's Map button, Map's HUD button");
        CHECK(HitTest(kPageHud, u, v, 2).kind == Kind::None, "no Map button in VR F2 (the page is F4's)");
        for (const int k : {kKeyMapOn, kKeyMapOrb, kKeyMapPlace, kKeyMapClickBig, kKeyMapTwoSizes, kKeyMapBigOnHand, kKeyMapBigKeep, kKeyMapHandFull})
            CHECK((kLiveMask & Bit(k)) != 0 && (k == kKeyMapBigKeep || kDefs[k].page == kNoPage), "the mode's keys: live, no rows of their own (but the keep)");
        CHECK(kDefs[kKeyMapOn].def == 0.0f && kDefs[kKeyMapOrb].def == 1.0f && kDefs[kKeyMapPlace].def == 1.0f && kDefs[kKeyMapClickBig].def == 1.0f &&
                  kDefs[kKeyMapTwoSizes].def == 1.0f && kDefs[kKeyMapBigOnHand].def == 0.0f && kDefs[kKeyMapBigKeep].def == 0.0f && kDefs[kKeyMapHandFull].def == 0.0f,
              "the defaults: the plugin's for a key missing from the file (shared/map_mode.h Keys)");
        Model mm;
        mm.Open(Snap());
        mm.Click({Kind::Tab, kPageMap, 0});
        CHECK(mm.page == kPageMap && MapModeOf(mm.Get()) == mapmode::kInPicture, "no keys in the file: the map in the picture (map=0)");
        mm.Click({Kind::Change, kKeyMapMode, 1});
        CHECK(MapModeOf(mm.Get()) == mapmode::kOrb && mm.Get()[kKeyMapOn] == 1.0f && mm.Get()[kKeyMapOrb] == 1.0f && mm.Get()[kKeyMapTwoSizes] == 1.0f,
              "a step: Orb in the hand (map 1, orb 1, two sizes)");
        CHECK(mm.Dirty() && mm.LiveOnly(), "only live keys changed: written by themselves, no Apply needed");
        mm.Click({Kind::Change, kKeyMapMode, 1});
        mm.Click({Kind::Change, kKeyMapMode, 1});
        CHECK(MapModeOf(mm.Get()) == mapmode::kBigOnHand && mm.Get()[kKeyMapTwoSizes] == 0.0f && mm.Get()[kKeyMapBigOnHand] == 1.0f && mm.Get()[kKeyMapBigKeep] == 1.0f,
              "two more: the big map on the left hand, kept");
        mm.Click({Kind::Change, kKeyMapMode, 1});
        CHECK(MapModeOf(mm.Get()) == mapmode::kWholeOnHand && mm.Get()[kKeyMapHandFull] == 1.0f, "then the whole map on the left hand");
        mm.Click({Kind::Change, kKeyMapMode, -1});
        CHECK(MapModeOf(mm.Get()) == mapmode::kBigOnHand && mm.Get()[kKeyMapHandFull] == 0.0f, "back one: map_hand_full off again");
        CHECK(!std::strcmp(ValueName(mm.Get(), kKeyMapMode), "Big map on the left hand"), "the value box names the mode");
        CHECK(!std::strcmp(kPageNames[kPageMap], "Map"), "the page's name");
    }
    CHECK(RowsOn(kPageVibration) == 7 && CloseRows(kPageVibration) && !std::strcmp(kPageNames[kPageVibration], "Vibration"), "the Vibration page: seven rows, stood closer");
    // the keys the hand-drawn pages work on are in the table, with no row, named as the plugin reads them
    const int hidden[6] = {kKeyMode, kKeyPx, kKeyUse, kKeyVersion, kKeyEye, kKeySpan};
    for (int k : hidden) CHECK(k >= 0 && k < kCount && kDefs[k].page == kNoPage, "a hand-drawn page's key has no row");
    CHECK(!wcscmp(kDefs[kKeyMode].section, L"render") && !wcscmp(kDefs[kKeyMode].key, L"vr_resolution") &&
              !wcscmp(kDefs[kKeyPx].section, L"render") && !wcscmp(kDefs[kKeyPx].key, L"vr_resolution_px"), "the render size's two keys");
    CHECK(!wcscmp(kDefs[kKeyUse].section, L"calibration") && !wcscmp(kDefs[kKeyUse].key, L"use") && !wcscmp(kDefs[kKeyVersion].key, L"version") &&
              !wcscmp(kDefs[kKeyEye].key, L"eye_height_m") && !wcscmp(kDefs[kKeySpan].key, L"arm_span_m"), "the measurement's four keys");
    CHECK(kDefs[kKeyPx].max == (float)rendersize::kSideMax, "the side's range ends where the plugin's does");
    CHECK(!std::strcmp(kPageNames[kPageVideo], "Video") && !std::strcmp(kPageNames[kPageBody], "Body"), "the tabs are called Video and Body");
    // keys exist in the shipped ini names the game reads
    bool has[5] = {};
    for (const Def& d : kDefs) {
        if (!wcscmp(d.key, L"menu_distance_m")) has[0] = true;
        if (!wcscmp(d.key, L"flat_width_m")) has[1] = true;
        if (!wcscmp(d.key, L"brightness")) has[2] = true;
        if (!wcscmp(d.key, L"user_height_m")) has[3] = true;
        if (!wcscmp(d.key, L"laser")) has[4] = true;
    }
    CHECK(has[0] && has[1] && has[2] && has[3] && has[4], "the starting keys are offered");
    // a step lands on the grid: 1.6 + 0.1 and back
    const int md = KeyAt(0, 0);
    CHECK(std::fabs(Normalize(md, 1.6f + 0.1f) - 1.7f) < 1e-4f, "a step of 0.1");
    CHECK(Changed(Defaults(), Defaults()) == 0, "no change between equals");
}

// -- 2. the buttons' places ---------------------------------------------------------------------
static bool Inside(const Rect& r) { return r.x >= 0 && r.y >= 0 && r.x + r.w <= kW && r.y + r.h <= kH; }
static bool Overlap(const Rect& a, const Rect& b) { return a.x < b.x + b.w && b.x < a.x + a.w && a.y < b.y + b.h && b.y < a.y + a.h; }

static void TestHitTest() {
    CHECK(Inside(kApply) && Inside(kClose) && Inside(kRecentre) && Inside(kStatus), "bottom buttons inside the atlas");
    CHECK(!Overlap(kApply, kClose) && !Overlap(kClose, kRecentre) && !Overlap(kApply, kRecentre), "bottom buttons apart");
    CHECK(!Overlap(kStatus, kApply) && !Overlap(kStatus, kClose) && !Overlap(kStatus, kRecentre), "the status line is clear of the buttons");
    for (int i = 0; i < kTabCount; ++i) CHECK(!TabOpen(i) || Inside(kTab(i)), "tabs inside the atlas");
    for (int i = 0; i + 1 < kTabCount; ++i) CHECK(!Overlap(kTab(i), kTab(i + 1)), "tabs apart");
    for (int r = 0; r < kRowsMax; ++r) {   // the Melee page's seven, closer
        const int p = kPageMelee;
        CHECK(CloseRows(p) && Inside(kDec(r, p)) && Inside(kInc(r, p)) && Inside(kVal(r, p)) && Inside(kToggle(r, p)), "a close row inside the atlas");
        CHECK(!Overlap(kDec(r, p), kVal(r, p)) && !Overlap(kVal(r, p), kInc(r, p)) && !Overlap(kToggle(r, p), kStatus), "a close row's buttons apart, above the status line");
        if (r + 1 < kRowsMax) CHECK(!Overlap(kToggle(r, p), kToggle(r + 1, p)), "close rows apart");
    }
    for (int r = 0; r < kRowsPerPage; ++r) {
        CHECK(Inside(kDec(r)) && Inside(kInc(r)) && Inside(kVal(r)) && Inside(kToggle(r)), "row inside the atlas");
        CHECK(!Overlap(kDec(r), kVal(r)) && !Overlap(kVal(r), kInc(r)) && !Overlap(kDec(r), kInc(r)), "a row's buttons apart");
        CHECK(!Overlap(kDec(r), kStatus) && !Overlap(kToggle(r), kStatus), "rows end above the status line");
        if (r + 1 < kRowsPerPage) CHECK(!Overlap(kToggle(r), kToggle(r + 1)), "rows apart");
    }
    for (int p = 0; p < PageCount(); ++p) {
        if (!PageShown(p, 0)) continue;   // (the Walk page while walking in place is closed)
        for (int r = 0; r < RowsOn(p); ++r) {
            const int key = KeyAt(p, r);
            float u, v;
            if (IsToggle(kDefs[key])) {
                Centre(kToggle(r, p), &u, &v);
                CHECK((HitTest(p, u, v) == Hit{Kind::Change, key, 1}), "a toggle's centre toggles");
            } else {
                Centre(kDec(r, p), &u, &v);
                CHECK((HitTest(p, u, v) == Hit{Kind::Change, key, -1}), "minus");
                Centre(kInc(r, p), &u, &v);
                CHECK((HitTest(p, u, v) == Hit{Kind::Change, key, 1}), "plus");
                Centre(kVal(r, p), &u, &v);
                CHECK(HitTest(p, u, v).kind == Kind::None, "the value box is not a button");
            }
        }
        float u, v;
        Centre(kTab(TabOf(p)), &u, &v);
        CHECK((HitTest(p, u, v) == Hit{Kind::Tab, TabPage(TabOf(p)), 0}), "a tab (a World page's: the World tab, its first page)");
        Centre(kApply, &u, &v);
        CHECK(HitTest(p, u, v).kind == Kind::Apply, "Apply");
        Centre(kClose, &u, &v);
        CHECK(HitTest(p, u, v).kind == Kind::Close, "Close");
        Centre(kRecentre, &u, &v);
        CHECK(HitTest(p, u, v).kind == Kind::Recentre, "Recentre");
        // a row the page does not have is nothing
        const int rows = p == kPageCoop ? kCoopRows + 1 : RowsOn(p);   // (the Co-op page's rows are its own, hset_coop.h; the fourth its map row)
        if (rows < kRowsPerPage && !(p == kPageView && rows == kViewRow) && p != kPageStats) {   // (the first page's last row is the view buttons; Stats draws its own)
            Centre(kToggle(rows, p), &u, &v);
            CHECK(HitTest(p, u, v).kind == Kind::None, "past the last row is nothing");
        }
    }
    CHECK(HitTest(0, -0.01f, 0.5f).kind == Kind::None && HitTest(0, 1.0f, 0.5f).kind == Kind::None &&
          HitTest(0, 0.5f, 1.0f).kind == Kind::None && HitTest(0, NAN, 0.5f).kind == Kind::None, "outside the atlas is nothing");
    // a key of the other page is not hit on this one
    if (PageCount() > 1) {
        float u, v;
        Centre(kToggle(0), &u, &v);
        const Hit a = HitTest(0, u, v), b = HitTest(1, u, v);
        CHECK(a != b, "the same place is a different key on another page");
    }
}

// -- 3. the model ---------------------------------------------------------------------------------
static void TestModel() {
    Snapshot s = Snap();
    s.values[0] = s.file[0] = 2.5f;   // menu distance as shipped
    Model m;
    m.Open(s);
    CHECK(m.open && m.ready && !m.Dirty() && m.page == 0, "opens clean on page 0");
    const int md = 0;
    Action a = m.Click({Kind::Change, md, 1});
    CHECK(a.what == Do::Nothing && m.Dirty() && std::fabs(m.Get()[md] - 2.6f) < 1e-4f, "plus is one step");
    CHECK(m.Click({Kind::Apply, -1, 0}).what == Do::Save, "Apply on a dirty draft saves");
    CHECK(m.Busy() && m.result == Result::Saving, "busy while saving");
    CHECK(m.Click({Kind::Change, md, 1}).what == Do::Nothing && std::fabs(m.Get()[md] - 2.6f) < 1e-4f, "no edits while saving");
    CHECK(m.Click({Kind::Apply, -1, 0}).what == Do::Nothing, "no second Apply while saving");

    Model n;
    n.Open(s);
    n.Click({Kind::Change, md, -1});
    n.Click({Kind::Change, md, -1});
    Action sv = n.Click({Kind::Apply, -1, 0});
    CHECK(sv.what == Do::Save && sv.request.changed == Bit(md), "only the changed key goes");
    CHECK(std::fabs(sv.request.base[md] - 2.5f) < 1e-4f && std::fabs(sv.request.values[md] - 2.3f) < 1e-4f, "base is the file's, values the draft");
    CHECK(sv.request.sequence != 0, "a sequence number");
    // the answer
    Snapshot ans = s;
    ans.values[md] = ans.file[md] = 2.3f;
    ans.sequence = sv.request.sequence;
    ans.result = Result::Saved;
    n.Observe(ans);
    CHECK(!n.Busy() && n.result == Result::Saved && !n.Dirty(), "Saved: clean again");
    // a conflict reloads
    Model c;
    c.Open(s);
    c.Click({Kind::Change, md, 1});
    Action cs = c.Click({Kind::Apply, -1, 0});
    Snapshot theirs = s;
    theirs.values[md] = theirs.file[md] = 4.0f;
    theirs.sequence = cs.request.sequence;
    theirs.result = Result::Conflict;
    c.Observe(theirs);
    CHECK(c.result == Result::Conflict && std::fabs(c.Get()[md] - 4.0f) < 1e-4f && !c.Dirty(), "conflict: the outside value is shown, nothing of ours kept");
    // a wrong sequence is not our answer
    Model w;
    w.Open(s);
    w.Click({Kind::Change, md, 1});
    Action ws = w.Click({Kind::Apply, -1, 0});
    Snapshot other = s;
    other.sequence = ws.request.sequence + 5;
    other.result = Result::Saved;
    w.Observe(other);
    CHECK(w.Busy(), "another sequence's answer is not ours");
    w.SubmitFailed(ws.request.sequence);
    CHECK(!w.Busy() && w.result == Result::Failed && w.Dirty(), "a refused hand-over: failed, edits kept");
    // an outside edit while clean is taken over, while dirty it is not
    Model o;
    o.Open(s);
    Snapshot out = s;
    out.values[md] = out.file[md] = 3.1f;
    o.Observe(out);
    CHECK(std::fabs(o.Get()[md] - 3.1f) < 1e-4f && !o.Dirty(), "a clean panel follows an outside edit");
    o.Click({Kind::Change, md, 1});
    Snapshot out2 = out;
    out2.values[md] = out2.file[md] = 5.0f;
    o.Observe(out2);
    CHECK(std::fabs(o.Get()[md] - 3.2f) < 1e-4f, "a dirty draft is not overwritten");
    // not ready: nothing to edit
    Model nr;
    nr.Open(Snap(false));
    CHECK(nr.Click({Kind::Change, md, 1}).what == Do::Nothing && !nr.Dirty(), "no ini, no edits");
    CHECK(nr.Click({Kind::Apply, -1, 0}).what == Do::Nothing, "no ini, no Apply");
    // limits
    Model lim;
    lim.Open(s);
    for (int i = 0; i < 200; ++i) lim.Click({Kind::Change, md, 1});
    CHECK(lim.Get()[md] == kDefs[md].max, "stops at the top");
    for (int i = 0; i < 400; ++i) lim.Click({Kind::Change, md, -1});
    CHECK(lim.Get()[md] == kDefs[md].min, "stops at the bottom");
    // toggles
    const int tg = KeyAt(1, 0);
    Model t;
    Snapshot ts = Snap();
    t.Open(ts);
    t.Click({Kind::Change, tg, 1});
    CHECK(t.Get()[tg] != ts.values[tg], "a toggle flips");
    t.Click({Kind::Change, tg, 1});
    CHECK(!t.Dirty(), "and flips back: clean");
    // tabs and the buttons that are not edits
    CHECK(t.Click({Kind::Tab, 1, 0}).what == Do::Nothing && t.page == 1, "a tab changes the page");
    CHECK(t.Click({Kind::Tab, 99, 0}).what == Do::Nothing && t.page == 1, "a tab that is not there does nothing");
    CHECK(t.Click({Kind::Close, -1, 0}).what == Do::Close, "Close is asked for");
    CHECK(t.Click({Kind::Recentre, -1, 0}).what == Do::Recentre, "Recentre is asked for");
    Model closed;
    CHECK(closed.Click({Kind::Close, -1, 0}).what == Do::Nothing, "a closed panel does nothing");
}

// -- 4. rays ---------------------------------------------------------------------------------------
static void TestRay() {
    Pose panel;
    panel.p = {0.0f, 1.5f, -1.0f};
    panel.valid = true;
    PanelHit h = IntersectPanel({0, 1.5f, 0}, {0, 0, -1}, panel, kWidthM, kHeightM);
    CHECK(h.hit && std::fabs(h.u - 0.5f) < 1e-4f && std::fabs(h.v - 0.5f) < 1e-4f && std::fabs(h.dist - 1.0f) < 1e-4f, "straight at the middle");
    h = IntersectPanel({0.3f, 1.5f, 0}, {0, 0, -1}, panel, kWidthM, kHeightM);
    CHECK(h.hit && std::fabs(h.u - (0.5f + 0.3f / kWidthM)) < 1e-4f, "right of the middle is right in u");
    h = IntersectPanel({0, 1.7f, 0}, {0, 0, -1}, panel, kWidthM, kHeightM);
    CHECK(h.hit && h.v < 0.5f, "above the middle is up in v");
    h = IntersectPanel({0, 1.5f, 0}, {0, 0, 1}, panel, kWidthM, kHeightM);
    CHECK(!h.hit, "pointing away");
    h = IntersectPanel({0, 1.5f, -2.0f}, {0, 0, 1}, panel, kWidthM, kHeightM);
    CHECK(!h.hit, "from behind the panel it is not hit");
    h = IntersectPanel({0, 1.5f, 0}, {1, 0, 0}, panel, kWidthM, kHeightM);
    CHECK(!h.hit, "parallel");
    h = IntersectPanel({5.0f, 1.5f, 0}, {0, 0, -1}, panel, kWidthM, kHeightM);
    CHECK(!h.hit && (h.u > 1.0f || h.u < 0.0f), "beside it");
    Pose none;
    CHECK(!IntersectPanel({0, 0, 0}, {0, 0, -1}, none, kWidthM, kHeightM).hit, "an unplaced panel is never hit");
    // a turned panel
    panel.q = YawQ(0.7f);
    panel.p = {-1.0f, 1.5f, -1.0f};
    const V3 target = PanelPoint(panel, 0.25f, 0.75f);
    const Pose aim = Aim({0.0f, 1.4f, 0.0f}, target);
    h = IntersectPanel(aim.p, Unit(Rot(aim.q, {0, 0, -1})), panel, kWidthM, kHeightM);
    CHECK(h.hit && std::fabs(h.u - 0.25f) < 2e-3f && std::fabs(h.v - 0.75f) < 2e-3f, "a turned panel is hit where it was aimed");
}

// -- 5. the chord, the clicks, the gate --------------------------------------------------------------
static void TestChord() {
    {   // both grips, a beat, a click
        Rig r;
        r.Grips(true);
        r.Run(200);
        CHECK(!r.last.open, "grips alone open nothing");
        r.Run(250);
        r.StickDown(1, true);
        FrameOut o = r.Step();
        CHECK(o.open && r.c.Open() && o.justOpened, "a click after 0.35 s of both grips opens it");
        CHECK(!(o.pad[1].buttons & kStick), "and is not the game's");
        for (int h = 0; h < 2; ++h) CHECK(o.pad[h].buttons == 0 && o.pad[h].trigger == 0 && o.pad[h].squeeze == 0, "all zero while open");
        CHECK(r.c.PanelPose().valid, "the panel stands somewhere");
        // 1 m ahead of the eyes (the head looks down -z), 5 cm below
        CHECK(std::fabs(r.c.PanelPose().p.z + kAheadM) < 1e-3f && std::fabs(r.c.PanelPose().p.y - (1.6f - kBelowM)) < 1e-3f, "placed ahead of the head");
        CHECK(r.c.Open(), "still open on the next frame");
        r.Step();
        CHECK(r.c.Open(), "the click that opened it does not close it");
    }
    {   // a click inside the 0.35 s is the game's, as always (swap weapons, Alt, recentre live there)
        Rig r;
        r.Grips(true);
        r.Run(150);
        r.StickDown(1, true);
        FrameOut o = r.Step();
        CHECK(!o.open && (o.pad[1].buttons & kStick), "a click right after the grips passes through");
    }
    {   // one grip + a click: the game's
        Rig r;
        r.pad[0].squeeze = 0.9f;
        r.Run(1000);
        FrameOut o = r.ClickStick(1);
        CHECK(!o.open && (o.pad[1].buttons & kStick), "one grip does not arm it");
        CHECK(!r.c.Open(), "closed");
    }
    {   // no grips: both sticks, however long, are the game's
        Rig r;
        r.StickDown(0, true);
        r.StickDown(1, true);
        bool passed = true;
        for (double t = 0; t < 2000; t += 11) {
            FrameOut o = r.Step();
            if (!(o.pad[0].buttons & kStick) || !(o.pad[1].buttons & kStick) || o.open) passed = false;
        }
        CHECK(passed, "both stick clicks alone are the game's (its layout has them)");
    }
    {   // armed: no stick click reaches the game, with the panel open or not
        Rig r;
        r.head.valid = false;   // it cannot open: the clicks are still taken
        r.Grips(true);
        r.Run(500);
        bool leaked = false;
        for (int h = 0; h < 2; ++h) {
            r.StickDown(h, true);
            FrameOut o = r.Step();
            if (o.pad[h].buttons & kStick) leaked = true;
            r.Run(60);
            if (r.last.pad[h].buttons & kStick) leaked = true;
            r.StickDown(h, false);
            r.Step();
        }
        CHECK(!leaked, "while both grips are squeezed (past the beat) the clicks are not the game's");
        CHECK(!r.c.Open(), "no head, no panel");
        r.head = Head();
        r.ClickStick(0);
        CHECK(r.c.Open(), "once the head is there the next click opens it (either stick)");
    }
    {   // [weight] weapon_grip_no_chord: a two-hander held by both grips (the grips are the weapon's) arms nothing - both stick clicks stay the game's, their bindings work
        Rig r;
        r.gripTaken[0] = r.gripTaken[1] = true;
        r.Grips(true);
        r.Run(1000);
        FrameOut o = r.ClickStick(0);
        CHECK(!o.open && !r.c.Open() && (o.pad[0].buttons & kStick), "the weapon's grips: the left click is the game's");
        o = r.ClickStick(1);
        CHECK(!o.open && !r.c.Open() && (o.pad[1].buttons & kStick), "... and the right one");
        CHECK(o.pad[0].squeeze > 0.5f && o.pad[1].squeeze > 0.5f, "the grips themselves go on to the rest of the mod (the weapon reads them)");
        r.gripTaken[0] = false;   // one free grip and the weapon's: still no chord (both grips must be free)
        r.Run(1000);
        o = r.ClickStick(1);
        CHECK(!o.open && (o.pad[1].buttons & kStick), "one free grip + the weapon's: the game's");
        r.gripTaken[1] = false;   // the weapon let go, both grips free: the chord as ever
        r.Run(400);
        r.ClickStick(1);
        CHECK(r.c.Open(), "both free grips: the chord opens it, as before");
    }
    {   // the author (2026-10-23): "no combinations with the two grips, they must be ignored" - the chord off (the shipped default): both grips held, however long, take
        // nothing; the long press opens and closes the panel
        Rig r;
        r.chordOn = false;
        r.Grips(true);
        r.Run(1000);
        CHECK(!r.c.Busy(), "both grips held: nothing of the panel is going on");
        FrameOut o = r.ClickStick(0);
        CHECK(!o.open && (o.pad[0].buttons & kStick), "both grips + the left click: the game's");
        o = r.ClickStick(1);
        CHECK(!o.open && !r.c.Open() && (o.pad[1].buttons & kStick), "both grips + the right click: the game's");
        r.Grips(false);
        r.toggle = true;
        o = r.Step();
        CHECK(o.open && o.justOpened, "the long press opens it");
        r.Run(100);
        CHECK(r.c.Open(), "and it stays");
        r.toggle = true;
        o = r.Step();
        CHECK(!o.open && !r.c.Open(), "the long press again closes it");
    }
    {   // a click already down when the grips arm is not a new click
        Rig r;
        r.StickDown(1, true);
        r.Step();
        r.Grips(true);
        r.Run(800);
        CHECK(!r.c.Open(), "a stick held from before is no chord click");
        CHECK(!(r.last.pad[1].buttons & kStick), "but it is held back once the chord is armed");
        r.StickDown(1, false);
        r.Step();
        r.ClickStick(0);
        CHECK(r.c.Open(), "a fresh click does");
    }
    {   // the panel placed where the head looks
        Rig r;
        r.head.q = YawQ(1.0f);
        r.head.p = {1.0f, 1.7f, 2.0f};
        r.Open();
        const Pose p = r.c.PanelPose();
        const V3 want = Add(r.head.p, Rot(YawQ(1.0f), {0.0f, -kBelowM, -kAheadM}));
        CHECK(std::fabs(p.p.x - want.x) < 1e-3f && std::fabs(p.p.z - want.z) < 1e-3f, "in front of a turned head");
        CHECK(std::fabs(YawOf(p.q) - 1.0f) < 1e-3f, "facing the player");
    }
    {   // disabled: nothing, and nothing held back
        Rig r;
        r.enabled = false;
        r.Grips(true);
        r.Run(500);
        bool kept = true;
        for (int h = 0; h < 2; ++h) { r.StickDown(h, true); FrameOut o = r.Step(); if (!(o.pad[h].buttons & kStick) || o.open) kept = false; r.StickDown(h, false); }
        CHECK(kept, "off: clicks pass, nothing opens");
        r.Grips(false);
        r.Step();
        CHECK(!r.c.Busy(), "off: nothing going on");
    }
    {   // the chord closes it, and what was held stays the panel's until let go
        Rig r;
        r.Open();
        CHECK(r.c.Open(), "open");
        r.Grips(true);
        r.Run(400);
        CHECK(r.c.Open(), "grips alone do not close it");
        r.StickDown(0, true);
        FrameOut o = r.Step();
        CHECK(!r.c.Open() && o.justClosed, "the chord closes it");
        CHECK(!(o.pad[0].buttons & kStick) && o.pad[0].squeeze == 0.0f && o.pad[1].squeeze == 0.0f, "the click and the grips that closed it are not the game's");
        r.Run(200);
        CHECK(r.c.Busy() && r.last.pad[0].squeeze == 0.0f, "held back while held");
        r.StickDown(0, false);
        r.Grips(false);
        r.Step();
        CHECK(!r.c.Busy(), "all let go: free");
        r.StickDown(0, true);
        FrameOut again = r.Step();
        CHECK(again.pad[0].buttons & kStick, "a stick click after that is the game's again");
        r.StickDown(0, false);
        r.Step();
    }
    {   // the same chord can open it again (a click is a toggle)
        Rig r;
        r.Open();
        r.Grips(true);
        r.Run(400);
        r.ClickStick(0);
        CHECK(!r.c.Open(), "closed by the click");
        r.ClickStick(1);
        CHECK(r.c.Open(), "opened again by the next one, the grips still squeezed");
    }
}

static void TestClicks() {
    {   // a click on a stepper's plus; Apply asks to save; Close closes and the held trigger stays released
        Rig r;
        r.Open();
        const int md = KeyAt(0, 0);
        const float before = r.c.model.Get()[md];
        r.Click(1, kInc(0));
        CHECK(std::fabs(r.c.model.Get()[md] - (before + kDefs[md].step)) < 1e-4f, "plus moved the draft by a step");
        CHECK(r.c.model.Dirty(), "dirty");
        FrameOut o = r.Click(1, kApply);
        CHECK(o.action.what == Do::Save && o.action.request.changed == Bit(md), "Apply hands over only the changed key");
        CHECK(r.c.model.Busy(), "waiting for the answer");
        // the trigger's down state never reaches the game
        r.PullTrigger(1, true);
        r.Step();
        CHECK(r.last.pad[1].trigger == 0.0f && !(r.last.pad[1].buttons & kTrigger), "no trigger goes on while open");
        r.PullTrigger(1, false);
        r.Step();
    }
    {   // tabs
        Rig r;
        r.Open();
        r.Click(1, kTab(TabOf(kPageOptions)));
        CHECK(r.c.model.page == kPageOptions, "tab 2: Options (F3 is the View tab's second page, F5 a tab before it)");
        const int tg = KeyAt(kPageOptions, 0);
        r.Click(1, kToggle(0));
        CHECK(r.c.model.Get()[tg] != r.snap.values[tg], "toggle on page 1");
    }
    {   // Close with the trigger still held: the release gate
        Rig r;
        r.Open();
        float u, v;
        Centre(kClose, &u, &v);
        r.Point(1, u, v);
        r.Step();
        r.PullTrigger(1, true);
        r.pad[1].squeeze = 0.9f;
        r.pad[1].buttons |= kSqueeze;
        FrameOut o = r.Step();
        CHECK(!o.open && !r.c.Open(), "Close closed it");
        CHECK(o.pad[1].trigger == 0.0f && !(o.pad[1].buttons & kTrigger), "the trigger that closed it is not a click in the game");
        CHECK(o.pad[1].squeeze == 0.0f && !(o.pad[1].buttons & kSqueeze), "nor the grip held with it");
        r.Run(200);
        CHECK(r.last.pad[1].trigger == 0.0f, "still held back while held");
        r.PullTrigger(1, false);
        r.pad[1].squeeze = 0.0f;
        r.pad[1].buttons &= ~kSqueeze;
        r.Step();
        r.PullTrigger(1, true);
        r.Step();
        CHECK(r.last.pad[1].trigger == 1.0f, "after it was let go the trigger is the game's again");
        r.PullTrigger(1, false);
        r.Step();
        CHECK(!r.c.Busy(), "nothing held back at the end");
    }
    {   // B / Y / Menu close it; a press already down when it opened does not
        for (int hand = 0; hand < 2; ++hand)
            for (uint32_t button : {(uint32_t)kSecondary, (uint32_t)kMenu}) {
                Rig r;
                r.pad[hand].buttons |= button;   // held while the chord is made
                r.Open();
                CHECK(r.c.Open(), "a button held at the opening does not close it");
                r.pad[hand].buttons &= ~button;
                r.Step();
                CHECK(r.c.Open(), "nor letting it go");
                r.pad[hand].buttons |= button;
                FrameOut o = r.Step();
                CHECK(!r.c.Open() && !(o.pad[hand].buttons & button), "a fresh press closes it and is not the game's");
                r.pad[hand].buttons &= ~button;
                r.Step();
                CHECK(!r.c.Busy(), "released: free");
            }
    }
    {   // a trigger held at the opening is not a click
        Rig r;
        float u, v;
        Centre(kApply, &u, &v);
        r.PullTrigger(1, true);   // held from before / during the chord
        r.Grips(true);
        r.Run(400);
        r.ClickStick(0);
        CHECK(r.c.Open(), "open");
        r.Grips(false);
        r.Point(1, u, v);
        r.Run(100);
        CHECK(r.last.action.what == Do::Nothing, "a trigger held from before clicks nothing");
        r.PullTrigger(1, false);
        r.Step();
        r.PullTrigger(1, true);
        r.Step();
        CHECK(r.c.hover.kind == Kind::Apply, "hover is the button under the beam");
    }
    {   // not focused: no clicks
        Rig r;
        r.Open();
        r.focused = false;
        float u, v;
        Centre(kInc(0), &u, &v);
        r.Point(1, u, v);
        r.Step();
        r.PullTrigger(1, true);
        r.Step();
        r.PullTrigger(1, false);
        r.Step();
        CHECK(!r.c.model.Dirty(), "no focus, no click");
        CHECK(!r.last.beam, "no beam without the focus");
    }
    {   // a click beside the buttons does nothing
        Rig r;
        r.Open();
        r.Point(1, 0.5f, 0.02f);
        r.Step();
        r.PullTrigger(1, true);
        r.Step();
        CHECK(r.c.hover.kind == Kind::None && !r.c.model.Dirty(), "nothing under the beam");
        r.PullTrigger(1, false);
        r.Step();
        // pointing past the panel's edge
        r.aim[1] = Aim({0, 1.3f, 0}, {3.0f, 1.3f, -1.0f});
        r.Step();
        CHECK(r.last.beam && !r.last.hit && r.last.len == kBeamM, "a beam that meets nothing is its own length");
    }
    {   // the other hand takes the beam when its trigger is pulled on the panel
        Rig r;
        r.Open();
        float u, v;
        Centre(kInc(0), &u, &v);
        r.Point(1, 0.5f, 0.3f);
        r.Point(0, u, v);
        r.Step();
        CHECK(r.last.hand == 1, "the right hand by default");
        r.PullTrigger(0, true);
        r.Step();
        CHECK(r.last.hand == 0, "the hand that pulls its trigger takes the beam");
        CHECK(r.c.model.Dirty(), "and its click counts");
        r.PullTrigger(0, false);
        r.Step();
    }
    {   // holding the trigger on plus repeats
        Rig r;
        r.Open();
        const int md = KeyAt(0, 0);
        const float before = r.c.model.Get()[md];
        float u, v;
        Centre(kInc(0), &u, &v);
        r.Point(1, u, v);
        r.Step();
        r.PullTrigger(1, true);
        r.Step();
        CHECK(std::fabs(r.c.model.Get()[md] - (before + kDefs[md].step)) < 1e-4f, "one step at the press");
        r.Run(300);
        CHECK(std::fabs(r.c.model.Get()[md] - (before + kDefs[md].step)) < 1e-4f, "none before the first repeat time");
        r.Run(1000);
        const float steps = (r.c.model.Get()[md] - before) / kDefs[md].step;
        CHECK(steps >= 5.0f && steps <= 10.0f, "then a step every ~110 ms while held");
        r.PullTrigger(1, false);
        const float held = r.c.model.Get()[md];
        r.Run(500);
        CHECK(std::fabs(r.c.model.Get()[md] - held) < 1e-4f, "none after the release");
        // a toggle does not repeat
        r.Click(1, kTab(TabOf(kPageOptions)));
        float tu, tv;
        Centre(kToggle(0), &tu, &tv);
        r.Point(1, tu, tv);
        r.Step();
        const float tgBefore = r.c.model.Get()[KeyAt(kPageOptions, 0)];
        r.PullTrigger(1, true);
        r.Run(2000);
        CHECK(r.c.model.Get()[KeyAt(kPageOptions, 0)] != tgBefore, "a toggle flipped once");
        CHECK(std::fabs(r.c.model.Get()[KeyAt(kPageOptions, 0)] - (1.0f - tgBefore)) < 1e-4f, "and stayed (no repeat)");
        r.PullTrigger(1, false);
        r.Step();
    }
    {   // switched off while open: closed, held controls released first
        Rig r;
        r.Open();
        r.PullTrigger(0, true);
        r.Step();
        r.enabled = false;
        FrameOut o = r.Step();
        CHECK(!r.c.Open() && o.justClosed, "switching it off closes it");
        CHECK(o.pad[0].trigger == 0.0f, "the trigger held then stays held back");
        r.PullTrigger(0, false);
        r.Step();
        CHECK(!r.c.Busy(), "free again");
    }
    {   // F4 only (vr/view_gate.h): the glue (xr_headset_settings.h) passes enabled = key && F4() - the view changes while it is open
        static bool f4 = true;
        viewgate::Set([] { return f4; });
        const bool key = true;
        Rig r;
        r.enabled = key && viewgate::F4();
        r.Open();
        CHECK(r.c.Open(), "F4: the chord opens it");
        r.PullTrigger(0, true);
        r.Step();
        f4 = false;
        r.enabled = key && viewgate::F4();
        FrameOut o = r.Step();
        CHECK(!r.c.Open() && o.justClosed, "F4 -> another view: the panel closes at once");
        CHECK(o.pad[0].trigger == 0.0f && !o.open, "the trigger held then stays held back, nothing is the panel's");
        r.PullTrigger(0, false);
        r.Step();
        CHECK(!r.c.Busy(), "free again");
        // in another view the chord arms nothing and the clicks are the game's
        r.Grips(true);
        r.Run(500);
        r.StickDown(1, true);
        o = r.Step();
        CHECK(!o.open && (o.pad[1].buttons & kStick), "another view: both grips and a click - the click is the game's, no panel");
        r.StickDown(1, false);
        r.Grips(false);
        r.Step();
        CHECK(!r.c.Busy(), "another view: nothing going on");
        // back in F4: it starts fresh
        f4 = true;
        r.enabled = key && viewgate::F4();
        r.Open();
        CHECK(r.c.Open(), "back in F4: the chord opens it again");
        viewgate::Set(nullptr);
    }
    {   // the poses are not in a Pad: the panel does not touch them (nothing to check but the shape of the output)
        FrameOut o;
        CHECK(sizeof(o.pad) == sizeof(Pad) * 2, "the output carries buttons, triggers and sticks only");
    }
}

// -- 6. the release gate on its own -------------------------------------------------------------------
static void TestGate() {
    ReleaseGate g;
    Pad held[2];
    held[0].buttons = kSecondary | kTrigger;
    held[0].trigger = 0.9f;
    held[1].stickX = 0.9f;
    held[1].squeeze = 0.8f;
    g.Arm(held);
    CHECK(g.Active(), "armed");
    Pad now[2] = {held[0], held[1]};
    g.Apply(now);
    CHECK(now[0].buttons == 0 && now[0].trigger == 0.0f && now[1].stickX == 0.0f && now[1].squeeze == 0.0f, "all held controls zero");
    Pad part[2] = {};
    part[0].buttons = kTrigger;
    part[0].trigger = 0.9f;   // B let go, trigger still down
    g.Apply(part);
    CHECK(part[0].buttons == 0 && part[0].trigger == 0.0f, "what is still down stays zero");
    Pad fresh[2] = {};
    fresh[0].buttons = kSecondary;   // B pressed again: a new press passes
    g.Apply(fresh);
    CHECK(fresh[0].buttons == kSecondary, "a control let go and pressed again is free");
    Pad up[2] = {};
    g.Apply(up);
    CHECK(!g.Active(), "all let go: the gate is spent");
}

// -- 7. the ini transaction -----------------------------------------------------------------------------
static std::wstring g_dir;
static std::string Slurp(const std::wstring& p) {
    std::ifstream f(p, std::ios::binary);
    std::stringstream s;
    s << f.rdbuf();
    return s.str();
}
static void Spit(const std::wstring& p, const std::string& t) {
    std::ofstream f(p, std::ios::binary | std::ios::trunc);
    f << t;
}
static bool Exists(const std::wstring& p) { return GetFileAttributesW(p.c_str()) != INVALID_FILE_ATTRIBUTES; }
static int TmpFiles() {
    int n = 0;
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW((g_dir + L"\\*.tmp").c_str(), &fd);
    if (h != INVALID_HANDLE_VALUE) { do ++n; while (FindNextFileW(h, &fd)); FindClose(h); }
    return n;
}
static const char kIni[] =
    "; a comment the editor must keep\r\n"
    "[openxr]\r\n"
    "on=1\r\n"
    "; about the laser\r\n"
    "laser=0\r\n"
    "flat_width_m=2.4\r\n"
    "[screen]\r\n"
    "menu_distance_m=2.5\r\n"
    "[stereo]\r\n"
    "user_height_m=1.75\r\n";

static Request Req(std::initializer_list<std::pair<int, float>> edits, const Snapshot& s) {
    Request r;
    r.base = s.file;
    r.values = s.values;
    for (auto& e : edits) { r.values[e.first] = e.second; r.changed |= Bit(e.first); }
    r.sequence = 1;
    return r;
}
static int KeyOf(const wchar_t* key) {
    for (int i = 0; i < kCount; ++i) if (!wcscmp(kDefs[i].key, key)) return i;
    return -1;
}

static void TestIni() {
    CHECK(ini::SameValue(L"2.5", L"2.50") && ini::SameValue(L" 1 ", L"1.0") && !ini::SameValue(L"1", L"1.01") && ini::SameValue(L"Right", L"right") &&
              !ini::SameValue(L"a", L"b"), "values compare as numbers, else as text");

    const std::wstring path = g_dir + L"\\d2r_vr.ini";
    const std::wstring backup = path + L".before-headset-menu";
    DeleteFileW(backup.c_str());
    Spit(path, kIni);
    Snapshot s = store::LoadSnapshot(path.c_str());
    CHECK(s.ready, "the ini is read");
    const int md = KeyOf(L"menu_distance_m"), lw = KeyOf(L"flat_width_m"), br = KeyOf(L"brightness"), la = KeyOf(L"laser"), uh = KeyOf(L"user_height_m");
    CHECK(std::fabs(s.values[md] - 2.5f) < 1e-4f && std::fabs(s.values[lw] - 2.4f) < 1e-4f && std::fabs(s.values[uh] - 1.75f) < 1e-4f && s.values[la] == 0.0f, "values as the file has them");
    CHECK(s.values[br] == kDefs[br].def, "a key that is not in the file is its default");
    CHECK(!store::LoadSnapshot((g_dir + L"\\nothing.ini").c_str()).ready, "no file: not ready");
    // a value outside the range is shown clamped, the file value kept apart
    Spit(path, "[screen]\r\nmenu_distance_m=9\r\n");
    Snapshot big = store::LoadSnapshot(path.c_str());
    CHECK(big.values[md] == kDefs[md].max && std::fabs(big.file[md] - 9.0f) < 1e-4f, "shown clamped, parsed value kept for the conflict check");
    Spit(path, kIni);
    s = store::LoadSnapshot(path.c_str());

    // 1. a save: only the changed key, comments kept, the original backed up
    std::string why;
    Result r = store::SaveRequest(path.c_str(), Req({{md, 3.0f}}, s), &why);
    CHECK(r == Result::Saved, "saved");
    const std::string after = Slurp(path);
    CHECK(after.find("; a comment the editor must keep") != std::string::npos && after.find("; about the laser") != std::string::npos, "comments kept");
    Snapshot s2 = store::LoadSnapshot(path.c_str());
    CHECK(std::fabs(s2.values[md] - 3.0f) < 1e-4f, "the new value is in the file");
    CHECK(std::fabs(s2.values[lw] - 2.4f) < 1e-4f && s2.values[la] == 0.0f && std::fabs(s2.values[uh] - 1.75f) < 1e-4f, "the other keys untouched");
    CHECK(Exists(backup) && Slurp(backup) == std::string(kIni), "the original is kept, byte for byte");
    CHECK(TmpFiles() == 0, "no temp file left behind");

    // 2. a second save does not replace the backup
    r = store::SaveRequest(path.c_str(), Req({{md, 3.5f}}, s2));
    CHECK(r == Result::Saved && Slurp(backup) == std::string(kIni), "the backup stays the first original");

    // 3. a key that was not in the file is added
    Snapshot s3 = store::LoadSnapshot(path.c_str());
    r = store::SaveRequest(path.c_str(), Req({{br, 0.8f}}, s3));
    CHECK(r == Result::Saved && std::fabs(store::LoadSnapshot(path.c_str()).values[br] - 0.8f) < 1e-4f, "a missing key is written");

    // 4. a conflict: the key was changed outside after the panel read it - nothing written
    Spit(path, kIni);
    DeleteFileW(backup.c_str());
    Snapshot s4 = store::LoadSnapshot(path.c_str());
    std::string edited = kIni;
    edited.replace(edited.find("laser=0"), 7, "laser=1");
    Spit(path, edited);
    r = store::SaveRequest(path.c_str(), Req({{la, 1.0f}}, s4), &why);
    CHECK(r == Result::Conflict, "an outside edit of the same key is a conflict");
    CHECK(Slurp(path) == edited, "and nothing was written");
    CHECK(!Exists(backup), "and no backup made for it");
    CHECK(TmpFiles() == 0, "no temp file after a conflict");

    // 5. an outside edit of ANOTHER key is no conflict, and is kept
    Spit(path, kIni);
    Snapshot s5 = store::LoadSnapshot(path.c_str());
    std::string other = kIni;
    other.replace(other.find("user_height_m=1.75"), 18, "user_height_m=1.90");
    Spit(path, other);
    r = store::SaveRequest(path.c_str(), Req({{md, 2.0f}}, s5));
    CHECK(r == Result::Saved, "an outside edit of another key is no conflict");
    Snapshot s6 = store::LoadSnapshot(path.c_str());
    CHECK(std::fabs(s6.values[uh] - 1.9f) < 1e-4f && std::fabs(s6.values[md] - 2.0f) < 1e-4f, "both edits are in the file");

    // 6. the same key written the same way outside (2.5 -> 2.50) is not a conflict
    Spit(path, kIni);
    Snapshot s7 = store::LoadSnapshot(path.c_str());
    std::string same = kIni;
    same.replace(same.find("menu_distance_m=2.5"), 19, "menu_distance_m=2.50");
    Spit(path, same);
    CHECK(store::SaveRequest(path.c_str(), Req({{md, 2.2f}}, s7)) == Result::Saved, "2.5 and 2.50 are the same value");

    // 7. no file
    CHECK(store::SaveRequest((g_dir + L"\\gone.ini").c_str(), Req({{md, 2.0f}}, s7)) == Result::Failed, "no file: failed");
    CHECK(!Exists(g_dir + L"\\gone.ini"), "and none made");

    // 8. a request with nothing changed is saved at once and touches nothing
    Spit(path, kIni);
    Request none;
    none.base = s7.file;
    none.values = s7.values;
    none.sequence = 9;
    CHECK(store::SaveRequest(path.c_str(), none) == Result::Saved && Slurp(path) == std::string(kIni), "nothing changed, nothing written");

    // 9. the raw ini library: a key whose text is empty is present, a missing key is not
    Spit(path, "[a]\r\nk=\r\nx=1\r\n");
    CHECK(ini::Read(path.c_str(), L"a", L"k").present && !ini::Read(path.c_str(), L"a", L"nope").present && ini::Read(path.c_str(), L"a", L"x").text == L"1", "present and missing");
}

// -- 8. the ini's thread -------------------------------------------------------------------------------
static void TestStore() {
    const std::wstring path = g_dir + L"\\thread.ini";
    Spit(path, kIni);
    DeleteFileW((path + L".before-headset-menu").c_str());
    store::Start(path.c_str());
    Snapshot s = store::Read();
    CHECK(s.ready, "the first reading is there at once");
    const int md = KeyOf(L"menu_distance_m");
    CHECK(std::fabs(s.values[md] - 2.5f) < 1e-4f, "with the file's values");
    Request r = Req({{md, 3.3f}}, s);
    r.sequence = 7;
    CHECK(store::Submit(r), "an Apply is taken");
    Snapshot a;
    for (int i = 0; i < 80; ++i) {
        a = store::Read();
        if (a.sequence == 7 && a.result != Result::Saving) break;
        Sleep(50);
    }
    CHECK(a.sequence == 7 && a.result == Result::Saved && std::fabs(a.values[md] - 3.3f) < 1e-4f, "the answer arrives with the new values");
    CHECK(!store::Submit(Request{}), "an empty Apply is refused");
    // an outside edit shows up within a couple of seconds
    std::string text = Slurp(path);
    text.replace(text.find("flat_width_m=2.4"), 16, "flat_width_m=4.0");
    Spit(path, text);
    bool seen = false;
    const int lw = KeyOf(L"flat_width_m");
    for (int i = 0; i < 60 && !seen; ++i) {
        seen = std::fabs(store::Read().values[lw] - 4.0f) < 1e-4f;
        if (!seen) Sleep(50);
    }
    CHECK(seen, "an outside edit is picked up by the thread");
    // a conflict arriving through the thread
    Snapshot stale = store::Read();
    text = Slurp(path);
    text.replace(text.find("menu_distance_m=3.3"), 19, "menu_distance_m=1.1");
    Spit(path, text);
    Request c = Req({{md, 5.0f}}, stale);
    c.sequence = 8;
    CHECK(store::Submit(c), "taken");
    for (int i = 0; i < 80; ++i) {
        a = store::Read();
        if (a.sequence == 8 && a.result != Result::Saving) break;
        Sleep(50);
    }
    CHECK(a.sequence == 8 && a.result == Result::Conflict && std::fabs(a.values[md] - 1.1f) < 1e-4f, "a conflict through the thread reloads the outside value");
    store::Stop();
    store::Join(3000);
    CHECK(!store::Submit(Req({{md, 2.0f}}, store::Read())), "a stopped thread takes nothing");
    // started again after a stop
    store::Start(path.c_str());
    Request again = Req({{md, 2.0f}}, store::Read());
    again.sequence = 9;
    CHECK(store::Submit(again), "started again, it takes an Apply");
    for (int i = 0; i < 80; ++i) {
        a = store::Read();
        if (a.sequence == 9 && a.result != Result::Saving) break;
        Sleep(50);
    }
    CHECK(a.result == Result::Saved, "and saves it");
    store::Stop();
    store::Join(3000);
}

// -- 9. the picture -------------------------------------------------------------------------------------
static void TestPaint() {
    Model m;
    m.Open(Snap());
    std::vector<uint32_t> a, b;
    const auto t0 = std::chrono::steady_clock::now();
    CHECK(Paint(m, {}, a), "painted");
    const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    std::printf("  one paint: %.2f ms (the first, fonts included)\n", ms);
    CHECK(a.size() == (size_t)kW * kH, "the atlas' size");
    bool opaque = true;
    std::set<uint32_t> colours;
    for (size_t i = 0; i < a.size(); i += 97) { if ((a[i] >> 24) != 0xFF) opaque = false; colours.insert(a[i]); }
    CHECK(opaque, "every pixel opaque");
    CHECK(colours.size() > 6, "more than a flat colour");
    float u, v;
    Centre(kInc(0), &u, &v);
    CHECK(Paint(m, HitTest(0, u, v), b) && a != b, "the hovered button looks different");
    m.Click({Kind::Change, 0, 1});
    std::vector<uint32_t> c;
    Paint(m, {}, c);
    CHECK(a != c, "a changed value is painted");
    m.Click({Kind::Tab, 1, 0});
    std::vector<uint32_t> d;
    Paint(m, {}, d);
    CHECK(d != c, "the other page looks different");
    Model nr;
    nr.Open(Snap(false));
    CHECK(Paint(nr, {}, b) && std::strlen(StatusText(nr)) > 10, "no ini: painted with its reason");
    const auto t1 = std::chrono::steady_clock::now();
    for (int i = 0; i < 10; ++i) Paint(m, {}, b);
    std::printf("  ten more paints: %.2f ms each\n", std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t1).count() / 10.0);
}

// -- 10. the Video page ------------------------------------------------------------------------------------
static Snapshot SnapWith(std::initializer_list<std::pair<int, double>> v, bool ready = true) {
    Snapshot s = Snap(ready);
    for (auto& e : v) s.values[e.first] = s.file[e.first] = (float)e.second;
    return s;
}
static Model OnPage(const Snapshot& s, int page) {
    Model m;
    m.Open(s);
    m.Click({Kind::Tab, page, 0});
    return m;
}

static void TestVideoPure() {
    using namespace hset::video;
    CHECK(kPresetCount == 8 && kPresets[0].kind == rendersize::Kind::Desktop && kPresets[kPresetCount - 1].kind == rendersize::Kind::Headset,
          "the window's own size first, the headset's own last");
    int last = 0;
    for (int i = 1; i < kPresetCount - 1; ++i) {
        const Preset& p = kPresets[i];
        CHECK(p.kind == rendersize::Kind::Square && p.side > last, "squares, small to large");
        CHECK(p.side >= rendersize::kSideMin && p.side <= rendersize::kSideMax && (p.side - rendersize::kSideMin) % rendersize::kSideStep == 0 &&
                  p.side % 2 == 0, "on the slider's grid");
        CHECK(std::to_string(p.side) == p.label, "named by its side");
        last = p.side;
    }
    CHECK(kPresets[1].side == 1024 && kPresets[2].side == 1536 && kPresets[3].side == 2048 && kPresets[4].side == 2560 && kPresets[5].side == 3072,
          "1024 / 1536 / 2048 / 2560 / 3072, as asked");
    CHECK(PickOfPreset(-1) == Pick{} && PickOfPreset(kPresetCount) == Pick{}, "a preset that is not there is the window's");

    // the two keys together, as the plugin reads them (shared/render_size.h)
    CHECK(PickOf(0, 0) == Pick{} && PickOf(NAN, NAN) == Pick{}, "nothing written: the window's own size");
    CHECK(PickOf(1, 0).kind == rendersize::Kind::Headset && PickOf(1, 2048).kind == rendersize::Kind::Headset, "mode 1 is the headset's, whatever the side");
    CHECK(PickOf(0, 2560) == Square(2560) && PickOf(4, 0) == Square(2560) && PickOf(2, 0) == Square(1536), "a side, or an older square mode");
    CHECK(PickOf(0, 99999) == Square(4096) && PickOf(0, 500) == Square(1024), "clamped as the plugin clamps");
    CHECK(PickOf(0, 3001) == Square(3000), "made even");

    // an Apply writes what reads back as the choice, and what the PC window's slider and box write
    for (float px : {0.0f, 1024.0f, 2048.0f, 3071.0f, 4096.0f})
        for (int i = 0; i < kPresetCount; ++i) {
            const Pick want = PickOfPreset(i);
            const Keys k = KeysFor(want, px);
            CHECK(PickOf(k.mode, k.px) == want, "what is written reads back as the choice");
        }
    for (int stop = 0; stop < kStops; ++stop) {
        const Keys k = KeysFor(Square(SideOfStop(stop)), 0.0f);
        CHECK(PickOf(k.mode, k.px) == Square(SideOfStop(stop)) && k.mode == 0.0f, "a slider stop reads back, with mode 0");
    }
    CHECK(KeysFor(Pick{}, 2048).mode == 0.0f && KeysFor(Pick{}, 2048).px == 0.0f, "the window's own size clears both keys");
    CHECK(KeysFor(PickOfPreset(7), 2048).mode == 1.0f && KeysFor(PickOfPreset(7), 2048).px == 2048.0f, "the headset's own is mode 1 and keeps the side (the PC box does the same)");
    CHECK(KeysFor(PickOfPreset(7), NAN).px == 0.0f && KeysFor(PickOfPreset(7), -5.0f).px == 0.0f, "no side to keep");
    CHECK(rendersize::ModeAfterSlider(4) == (int)KeysFor(Square(2048), 0).mode && rendersize::ModeAfterSlider(0) == (int)KeysFor(Square(2048), 0).mode,
          "a square clears an older square mode, as moving the PC slider does");

    // the slider
    CHECK(kStops == 49 && SideOfStop(0) == 1024 && SideOfStop(kStops - 1) == 4096 && SideOfStop(-5) == 1024 && SideOfStop(99) == 4096, "49 stops, 1024 to 4096");
    bool grid = true;
    for (int i = 0; i < kStops; ++i) {
        const int side = SideOfStop(i);
        if (StopOfSide(side) != i || side % 2 != 0 || SideAtFraction(FractionOfSide(side)) != side) grid = false;
    }
    CHECK(grid, "every stop: its side, back to the stop, the fraction of it, back to the side");
    CHECK(SideAtFraction(0.0f) == 1024 && SideAtFraction(1.0f) == 4096 && SideAtFraction(0.5f) == 2560 && SideAtFraction(-3.0f) == 1024 &&
              SideAtFraction(7.0f) == 4096 && SideAtFraction(NAN) == 1024, "the track's ends, its middle, off the ends, not a number");
    int prev = 0;
    bool monotone = true;
    for (int i = 0; i <= 1000; ++i) {
        const int side = SideAtFraction((float)i / 1000.0f);
        if (side < prev) monotone = false;
        prev = side;
    }
    CHECK(monotone, "further right is never a smaller side");
    CHECK(StepSide(2048, 1) == 2112 && StepSide(2048, -1) == 1984 && StepSide(4096, 1) == 4096 && StepSide(1024, -1) == 1024, "a step is 64, held at the ends");

    // the lines
    Env none;
    CHECK(SizeText({}) == "not known yet" && SizeText({2496, 2688}) == "2496 x 2688", "a size as text");
    CHECK(PickText(Pick{}, none) == "Window's own size" && PickText(Square(2560), none) == "2560 x 2560" && PickText(PickOfPreset(7), none) == "Headset's own size",
          "a choice as text, the headset's size not known");
    Env e;
    e.now = {2048, 2048};
    e.recommended = {2496, 2688};
    e.maximum = {4096, 4096};
    CHECK(PickText(PickOfPreset(7), e) == "Headset's own: 2496 x 2688", "the headset's own with its size");
    CHECK(CostText(Square(2048), e) == "Draws 1.00 x the pixels of 2048 x 2048." && CostText(Square(4096), e).find("4.00") != std::string::npos, "the cost against 2048 x 2048");
    CHECK(CostText(PickOfPreset(7), e).find("1.60") != std::string::npos, "the headset's own costs 2496 x 2688 / 2048 x 2048");
    CHECK(CostText(Pick{}, e).find("Nothing changes") != std::string::npos, "the window's own size costs nothing new");
    CHECK(CostText(PickOfPreset(7), none).find("first starts") != std::string::npos, "the headset's size not known yet is said");
    CHECK(LimitText(Square(4096), e).empty() && LimitText(Square(4096), none).empty(), "within the limits, or no limits known: nothing said");
    e.maximum = {2400, 2688};
    CHECK(LimitText(Square(4096), e) == "Your headset takes 2400 at most: shrunk to that." && LimitText(Square(2304), e).empty() &&
              LimitText(PickOfPreset(7), e).empty() && LimitText(Pick{}, e).empty(), "a square over what the headset takes is told");
    CHECK(NowText(e) == "The game draws 2048 x 2048 now. Your headset recommends 2496 x 2688." && NowText(none).find("not known") != std::string::npos, "the sizes now");
    Env ea = e, eb = e;
    eb.now = {2560, 2560};
    CHECK(ea == e && !(ea == eb), "an Env compares");
}

static void TestVideoModel() {
    using namespace hset::video;
    const Mask both = Bit(kKeyMode) | Bit(kKeyPx);
    {   // the window's own size -> 2048: only the side changes (the mode is 0 already)
        Model m = OnPage(Snap(), kPageVideo);
        CHECK(m.page == kPageVideo && m.DraftPick() == Pick{} && !m.Dirty() && !m.VideoEdited(), "opens on the file's choice");
        m.Click({Kind::Preset, 3, 0});
        CHECK(m.DraftPick() == Square(2048) && m.Dirty() && m.VideoEdited() && m.Get()[kKeyPx] == 2048.0f && m.Get()[kKeyMode] == 0.0f, "2048 chosen");
        Action a = m.Click({Kind::Apply, -1, 0});
        CHECK(a.what == Do::Save && a.request.changed == both, "the two keys are one value: both go, so an outside change of either is a conflict");
        CHECK(a.request.values[kKeyPx] == 2048.0f && a.request.base[kKeyPx] == 0.0f && a.request.values[kKeyMode] == 0.0f, "from the file's value to the new one");
    }
    {   // from the headset's own size to a square: both keys change
        Model m = OnPage(SnapWith({{kKeyMode, 1}, {kKeyPx, 3072}}), kPageVideo);
        CHECK(m.DraftPick().kind == rendersize::Kind::Headset && !m.Dirty(), "the box's state reads as the headset's own");
        m.Click({Kind::Preset, 3, 0});
        Action a = m.Click({Kind::Apply, -1, 0});
        CHECK(a.request.changed == both && a.request.values[kKeyMode] == 0.0f && a.request.values[kKeyPx] == 2048.0f, "mode back to 0 and the side");
    }
    {   // an older square mode (4 = 2560) chosen again is no change; another size clears the mode
        Model m = OnPage(SnapWith({{kKeyMode, 4}}), kPageVideo);
        CHECK(m.DraftPick() == Square(2560), "mode 4 is 2560");
        const uint64_t rev = m.revision;
        m.Click({Kind::Preset, 4, 0});
        CHECK(!m.Dirty() && m.revision == rev, "the size it already is: nothing");
        m.Click({Kind::Preset, 3, 0});
        Action a = m.Click({Kind::Apply, -1, 0});
        CHECK(a.request.changed == both && a.request.values[kKeyMode] == 0.0f && a.request.values[kKeyPx] == 2048.0f, "the old mode is cleared with the new side");
    }
    {   // the headset's own size keeps the side; the window's own size clears it
        Model h = OnPage(SnapWith({{kKeyPx, 2048}}), kPageVideo);
        h.Click({Kind::Preset, 7, 0});
        Action a = h.Click({Kind::Apply, -1, 0});
        CHECK(a.request.changed == both && a.request.values[kKeyMode] == 1.0f && a.request.values[kKeyPx] == 2048.0f, "the headset's own: mode 1, the side kept");
        Model w = OnPage(SnapWith({{kKeyPx, 2048}}), kPageVideo);
        w.Click({Kind::Preset, 0, 0});
        a = w.Click({Kind::Apply, -1, 0});
        CHECK(a.request.changed == both && a.request.values[kKeyPx] == 0.0f && a.request.values[kKeyMode] == 0.0f, "the window's own size: the side cleared");
    }
    {   // choosing back what the file has is clean again
        Model m = OnPage(SnapWith({{kKeyPx, 2048}}), kPageVideo);
        m.Click({Kind::Preset, 5, 0});
        CHECK(m.Dirty(), "changed");
        m.Click({Kind::Preset, 3, 0});
        CHECK(!m.Dirty() && !m.VideoEdited(), "and back: clean");
    }
    {   // the slider: a place on the track, the same place again, the steppers
        Model m = OnPage(Snap(), kPageVideo);
        m.Click(SliderAt((float)kSlX0));
        CHECK(m.DraftPick() == Square(1024), "the left end of the track");
        m.Click(SliderAt((float)kSlX1));
        CHECK(m.DraftPick() == Square(4096), "the right end");
        m.Click({Kind::Slider, 3008, 0});
        const uint64_t rev = m.revision;
        m.Click({Kind::Slider, 3008, 0});
        CHECK(m.revision == rev && m.Get()[kKeyPx] == 3008.0f, "the same place again changes nothing (a held trigger asks every frame)");
        m.Click({Kind::Slider, -1, -1});
        CHECK(m.Get()[kKeyPx] == 2944.0f, "minus is one stop");
        m.Click({Kind::Slider, -1, 1});
        CHECK(m.Get()[kKeyPx] == 3008.0f, "plus is one stop");
        for (int i = 0; i < 100; ++i) m.Click({Kind::Slider, -1, 1});
        CHECK(m.Get()[kKeyPx] == 4096.0f, "held at the top");
        for (int i = 0; i < 100; ++i) m.Click({Kind::Slider, -1, -1});
        CHECK(m.Get()[kKeyPx] == 1024.0f, "held at the bottom");
        m.Click({Kind::Slider, 100, 0});
        CHECK(m.Get()[kKeyPx] == 1024.0f, "a side that is not on the track is nothing (index under the range is not a place)");
    }
    {   // the steppers from a choice that is not a square: the first press takes the side the slider rests at
        Model m = OnPage(SnapWith({{kKeyMode, 1}, {kKeyPx, 3072}}), kPageVideo);
        m.Click({Kind::Slider, -1, 1});
        CHECK(m.DraftPick() == Square(3072) && m.Get()[kKeyMode] == 0.0f, "the first press: the remembered side, a square now");
        m.Click({Kind::Slider, -1, 1});
        CHECK(m.Get()[kKeyPx] == 3136.0f, "the next steps from it");
        Model w = OnPage(Snap(), kPageVideo);
        w.Click({Kind::Slider, -1, -1});
        CHECK(w.DraftPick() == Square(2048), "nothing remembered: 2048");
    }
    {   // not ready, saving, closed: no edits
        Model nr = OnPage(Snap(false), kPageVideo);
        nr.Click({Kind::Preset, 3, 0});
        nr.Click({Kind::Slider, 3008, 0});
        CHECK(!nr.Dirty() && nr.Click({Kind::Apply, -1, 0}).what == Do::Nothing, "no ini, no edits");
        Model b = OnPage(Snap(), kPageVideo);
        b.Click({Kind::Preset, 4, 0});
        b.Click({Kind::Apply, -1, 0});
        b.Click({Kind::Preset, 3, 0});
        b.Click({Kind::Slider, 3008, 0});
        CHECK(b.DraftPick() == Square(2560), "no edits while saving");
        Model c;
        c.Click({Kind::Preset, 3, 0});
        CHECK(!c.Dirty(), "a closed panel does nothing");
        Model bad = OnPage(Snap(), kPageVideo);
        bad.Click({Kind::Preset, -1, 0});
        bad.Click({Kind::Preset, 99, 0});
        CHECK(!bad.Dirty(), "a preset that is not there does nothing");
    }
    {   // the answer, a conflict, the PC window changing the size while the panel is open
        Model m = OnPage(Snap(), kPageVideo);
        m.Click({Kind::Preset, 4, 0});
        Action a = m.Click({Kind::Apply, -1, 0});
        Snapshot ans = SnapWith({{kKeyPx, 2560}});
        ans.sequence = a.request.sequence;
        ans.result = Result::Saved;
        m.Observe(ans);
        CHECK(!m.Dirty() && m.result == Result::Saved && m.DraftPick() == Square(2560) && m.FilePick() == Square(2560), "Saved: the size is the file's now");

        Model c = OnPage(Snap(), kPageVideo);
        c.Click({Kind::Preset, 4, 0});
        Action ca = c.Click({Kind::Apply, -1, 0});
        Snapshot theirs = SnapWith({{kKeyPx, 3072}});
        theirs.sequence = ca.request.sequence;
        theirs.result = Result::Conflict;
        c.Observe(theirs);
        CHECK(c.result == Result::Conflict && c.DraftPick() == Square(3072) && !c.Dirty(), "a conflict shows the size the PC window set");

        Model o = OnPage(Snap(), kPageVideo);
        o.Observe(SnapWith({{kKeyPx, 3072}}));
        CHECK(o.DraftPick() == Square(3072) && !o.Dirty(), "a clean panel follows a change made in the PC window");
        o.Click({Kind::Preset, 1, 0});
        o.Observe(SnapWith({{kKeyPx, 4096}}));
        CHECK(o.DraftPick() == Square(1024), "an unapplied choice is not overwritten");
    }
    {   // the sizes the page shows follow the plugin
        Model m = OnPage(Snap(), kPageVideo);
        const uint64_t r0 = m.revision;
        Env e;
        e.now = {2048, 2048};
        m.SetEnv(e);
        CHECK(m.revision != r0 && m.Env().now.w == 2048, "a new size now repaints");
        const uint64_t r1 = m.revision;
        m.SetEnv(e);
        CHECK(m.revision == r1, "the same sizes do not");
    }
}

// the places of the new pages
static void TestPagesHit() {
    using namespace hset::video;
    {   // Serg 2026-11-08: the size presets' buttons are gone - nowhere on any page is one hit (the slider is the size choice)
        int presetHits = 0;
        for (int p = 0; p < kPageCount; ++p)
            for (float y = 0.01f; y < 1.0f; y += 0.02f)
                for (float x = 0.01f; x < 1.0f; x += 0.02f) presetHits += HitTest(p, x, y).kind == Kind::Preset;
        CHECK(presetHits == 0, "no preset button left on any page");
    }
    {   // a row's name never on the grey line of the row above it (Serg's 0.209.18 shot of the Video page: seven rows 39 apart, each name on the
        // line above), every page; the name and its line inside the row's band, the name beside its buttons
        bool clear = true, inBand = true, beside = true;
        for (int p = 0; p < kPageCount; ++p)
            for (int r = 0; r < RowsOn(p); ++r) {
                const Rect band = RowBand(r, p), name = RowLabel(r, p), line = RowDetailRect(r, p);
                if (line.h > 0 && r + 1 < RowsOn(p) && Overlap(line, RowLabel(r + 1, p))) clear = false;
                if (r > 0 && Overlap(name, RowBand(r - 1, p))) clear = false;
                if (name.y < band.y || (line.h > 0 && line.y + line.h > band.y + band.h + 6) || (line.h == 0 && name.y + name.h > band.y + band.h)) inBand = false;
                if (name.x + name.w > kDec(r, p).x || name.y + name.h < kDec(r, p).y || name.y > kDec(r, p).y + kDec(r, p).h) beside = false;
            }
        CHECK(clear, "no row's name overlaps the line under the row above it (or the row above)");
        CHECK(inBand && beside, "each row's name and line inside its band, the name left of its buttons and level with them");
        CHECK(!RowDetail(kPageVideo) && RowDetailRect(0, kPageVideo).h == 0 && RowDetail(kPageRender) && RowDetail(kPageWorld),
              "the Video page's rows are a name alone (seven: no room for a line under it); the other pages keep their line");
        const Rect n = RowLabel(3, kPageVideo), dec = kDec(3, kPageVideo);
        CHECK(n.y == dec.y && n.h == dec.h, "a Video row's name centred on its buttons");
    }
    {   // the Video page's three rows: under the slider and its ends, above the cost line; each row's control hit
        CHECK(RowsOn(kPageVideo) == 7 && KeyAt(kPageVideo, 0) == kKeyPreset && KeyAt(kPageVideo, 1) == kKeyDistance && KeyAt(kPageVideo, 2) == kKeyPairPerTick &&
                  KeyAt(kPageVideo, 3) == kKeyGameSky && KeyAt(kPageVideo, 4) == kKeyGameFog,
              "Video: the Quality preset, Draw distance, Render type, Sky drawn by, Fog drawn by");
        {   // the Potato light's brightness (Serg 2026-11-08), the Settings' Render cost slider's key and range
            const Def& d = kDefs[KeyAt(kPageVideo, 5)];
            CHECK(!wcscmp(d.section, L"render") && !wcscmp(d.key, L"potato_light_brightness") && d.min == 0.3f && d.max == 5.0f && d.def == 1.0f,
                  "Video's sixth row: the Potato light's brightness, 0.3 - 5.0, 1 by default");
            const Def& c = kDefs[KeyAt(kPageVideo, 6)];
            CHECK(!wcscmp(c.section, L"render") && !wcscmp(c.key, L"potato_light_brightness_caves") && c.min == 0.3f && c.max == 5.0f && c.def == 1.0f,
                  "Video's seventh row: the Potato light's brightness in caves, the same range");
        }
        CHECK(RowY(0, kPageVideo) - 5 >= kSlTrack.y + kSlTrack.h && RowY(6, kPageVideo) + RowH(kPageVideo) <= kVidCost.y && !Overlap(kAutoBtn, {32, RowY(0, kPageVideo) - 5, 960, 4}),
              "the rows between the slider (and Auto beside it) and the line under them");
        CHECK(kVidCost.y + kVidCost.h <= kStatus.y && kVidLimit.y == kVidCost.y && kVidNote.y == kVidCost.y && kVidLimit.h == kVidCost.h,
              "one line under the rows (the limit's warning, the Apply note or the cost), above the status line");
        float u, v;
        for (int r = 0; r < 7; ++r) {   // (the render type a stepper too since its five entries; the preset and the draw distance too)
            Centre(kDec(r, kPageVideo), &u, &v);
            CHECK((HitTest(kPageVideo, u, v) == Hit{Kind::Change, KeyAt(kPageVideo, r), -1}), "a Video row's <");
            Centre(kInc(r, kPageVideo), &u, &v);
            CHECK((HitTest(kPageVideo, u, v) == Hit{Kind::Change, KeyAt(kPageVideo, r), 1}), "a Video row's >");
        }
    }
    CHECK(Inside(kSlDec) && Inside(kSlInc) && Inside(kSlTrack) && !Overlap(kSlDec, kSlTrack) && !Overlap(kSlInc, kSlTrack) && !Overlap(kSlDec, kSlInc), "the slider's parts");
    CHECK(!Overlap(kSlTrack, kStatus) && !Overlap(kVidNote, kStatus) && !Overlap(kVidNote, kApply) && Inside(kVidNote) && Inside(kVidCost) && Inside(kVidLimit) && Inside(kVidNow) && Inside(kVidTitle),
          "the page's lines clear of the status line and the buttons");
    CHECK(kSlX0 > kSlTrack.x && kSlX1 < kSlTrack.x + kSlTrack.w, "the thumb's travel is inside the track");
    float u, v;
    Centre(kSlDec, &u, &v);
    CHECK((HitTest(kPageVideo, u, v) == Hit{Kind::Slider, -1, -1}), "slider minus");
    Centre(kSlInc, &u, &v);
    CHECK((HitTest(kPageVideo, u, v) == Hit{Kind::Slider, -1, 1}), "slider plus");
    const float mid = (kSlTrack.y + 0.5f * kSlTrack.h) / kH;
    CHECK((HitTest(kPageVideo, (float)kSlX0 / kW, mid) == Hit{Kind::Slider, 1024, 0}) && (HitTest(kPageVideo, (float)kSlX1 / kW, mid) == Hit{Kind::Slider, 4096, 0}),
          "the track's ends");
    CHECK((HitTest(kPageVideo, 0.5f, mid) == Hit{Kind::Slider, SideAtFraction(((0.5f * kW) - kSlX0) / (kSlX1 - kSlX0)), 0}), "and a place on it");
    CHECK(HitTest(kPageVideo, (kSlTrack.x + 1.0f) / kW, mid).index == 1024 && HitTest(kPageVideo, (kSlTrack.x + kSlTrack.w - 1.0f) / kW, mid).index == 4096, "the track's very edges are the ends");
    CHECK(HitTest(kPageVideo, 0.5f, (kVidNow.y + 5.0f) / kH).kind == Kind::None, "a line of text is not a button");
    CHECK(Repeats({Kind::Slider, -1, 1}) && Repeats({Kind::Change, KeyAt(0, 0), 1}) && !Repeats({Kind::Slider, 2048, 0}) && !Repeats({Kind::Preset, 2, 0}) &&
              !Repeats({Kind::Change, KeyAt(1, 0), 1}) && !Repeats({Kind::Calibrate, -1, 0}), "what goes on pressing while the trigger is held");

    CHECK(Inside(kCalibrate) && Inside(kForget) && !Overlap(kCalibrate, kForget) && Inside(kBodyStored) && Inside(kBodyUse) && Inside(kBodyStep(3)), "the Body page's parts");
    CHECK(!Overlap(kBodyStep(3), kStatus) && !Overlap(kBodyStep(3), kApply) && !Overlap(kBodyUse, kBodyStep(0)) && !Overlap(kBodyStored, kCalibrate) && !Overlap(kBodyStored, kBodyUse), "and clear of each other");
    Centre(kCalibrate, &u, &v);
    CHECK(HitTest(kPageBody, u, v).kind == Kind::Calibrate && HitTest(kPageVideo, u, v).kind != Kind::Calibrate, "Calibrate body, on its page");
    Centre(kForget, &u, &v);
    CHECK(HitTest(kPageBody, u, v).kind == Kind::Forget, "Forget measurement");
    CHECK(Inside(kGuideBtn) && !Overlap(kGuideBtn, kCalibrate) && !Overlap(kGuideBtn, kForget) && !Overlap(kGuideBtn, kBodyStored), "the first-start guide's button, beside them");
    Centre(kGuideBtn, &u, &v);
    CHECK(HitTest(kPageBody, u, v).kind == Kind::Guide && HitTest(kPageVideo, u, v).kind != Kind::Guide, "First-start guide, on the Body page only");
    CHECK(HitTest(kPageBody, 0.5f, (kBodyStep(1).y + 5.0f) / kH).kind == Kind::None, "the steps are text");
    for (int t = 0; t < kTabCount; ++t) {
        if (!TabOpen(t)) continue;
        Centre(kTab(t), &u, &v);
        CHECK((HitTest(kPageBody, u, v) == Hit{Kind::Tab, TabPage(t), 0}) && (HitTest(kPageVideo, u, v) == Hit{Kind::Tab, TabPage(t), 0}), "all the tabs from the new pages too");
    }
}

// -- 11. the Body page ---------------------------------------------------------------------------------------
static void TestBodyModel() {
    using namespace hset::body;
    {   // what the keys say
        const Stored none = Of(0, 0, 0, 0);
        CHECK(!none.any && !none.valid && MeasuredText(none) == "Not measured yet", "nothing stored");
        const Stored good = Of(1, 1, 1.62f, 1.71f);
        CHECK(good.any && good.valid && good.use && MeasuredText(good) == "Eye height 1.62 m, arm span 1.71 m", "a stored measurement");
        CHECK(UseText(good).find("In use") == 0, "in use");
        const Stored off = Of(0, 1, 1.62f, 1.71f);
        CHECK(off.valid && !off.use && UseText(off).find("unticked") != std::string::npos, "stored but the box is unticked");
        const Stored bad = Of(1, 1, 1.62f, 0.5f);
        CHECK(bad.any && !bad.valid && MeasuredText(bad).find("not usable") != std::string::npos, "a span that is not a person's");
        const Stored eyeBad = Of(1, 1, 0.5f, 1.71f);
        CHECK(eyeBad.valid && !eyeBad.eyeValid && MeasuredText(eyeBad).find("eye height: not measured") != std::string::npos, "an eye height not a person's: the span alone");
        CHECK(!Of(1, 0, 1.62f, 1.71f).valid && Of(1, 0, 1.62f, 1.71f).any, "no version: not valid, but there is something to forget");
        CHECK(!Of(NAN, NAN, NAN, NAN).any && !Of(INFINITY, 1, INFINITY, INFINITY).valid, "not numbers");
        CHECK(!Of(1, 1, 1.62f, 0.5f).valid && !Of(1, 1, 1.62f, 2.7f).valid, "a span out of the plugin's range: nothing");
        CHECK(Of(1, 1, 2.5f, 1.71f).valid && !Of(1, 1, 2.5f, 1.71f).eyeValid && Of(1, 1, 1.0f, 2.0f).valid && !Of(1, 1, 1.0f, 2.0f).eyeValid,
              "a height (or the ratio) out of range: the span alone (2026-10-25: a span set by hand counts by itself)");
        CHECK(UseText(none).find("BodyWalk") != std::string::npos, "until measured, the old height applies");
    }
    const Snapshot stored = SnapWith({{kKeyUse, 1}, {kKeyVersion, 1}, {kKeyEye, 1.6234f}, {kKeySpan, 1.71f}});
    {   // Calibrate asks for the measurement; the panel does not decide the rest
        Model m = OnPage(Snap(), kPageBody);
        CHECK(m.Click({Kind::Calibrate, -1, 0}).what == Do::Calibrate, "Calibrate body asks for the measurement");
        CHECK(!m.Dirty() && !m.Busy(), "and changes nothing in the draft");
        Model nr = OnPage(Snap(false), kPageBody);
        CHECK(nr.Click({Kind::Calibrate, -1, 0}).what == Do::Nothing, "no ini, nowhere to put the result: no");
        Model busy = OnPage(Snap(), kPageVideo);
        busy.Click({Kind::Preset, 3, 0});
        busy.Click({Kind::Apply, -1, 0});
        CHECK(busy.Click({Kind::Calibrate, -1, 0}).what == Do::Nothing, "not while an Apply is in flight");
        Model closed;
        CHECK(closed.Click({Kind::Calibrate, -1, 0}).what == Do::Nothing, "a closed panel does nothing");
    }
    {   // First-start guide: its own page, in the same panel (TestGuide has the rest); nothing of the ini, so even without one
        Model m = OnPage(Snap(), kPageBody);
        CHECK(m.Click({Kind::Guide, -1, 0}).what == Do::Nothing && m.page == kPageGuide && !m.Dirty() && !m.Busy(), "First-start guide opens the Guide page, the draft untouched");
        Model nr = OnPage(Snap(false), kPageBody);
        nr.Click({Kind::Guide, -1, 0});
        CHECK(nr.page == kPageGuide, "with no ini too (the guide needs none to show)");
        Model closed;
        CHECK(closed.Click({Kind::Guide, -1, 0}).what == Do::Nothing, "a closed panel does nothing");
    }
    {   // Forget clears the three keys the PC window's button clears, and nothing else
        Model m = OnPage(stored, kPageBody);
        CHECK(m.Measured().valid && std::fabs(m.Measured().eye - 1.6234f) < 1e-3f && std::fabs(m.Measured().span - 1.71f) < 1e-3f, "the page reads the measurement");
        Action a = m.Click({Kind::Forget, -1, 0});
        CHECK(a.what == Do::Save && a.request.changed == (Bit(kKeyVersion) | Bit(kKeyEye) | Bit(kKeySpan)), "version, eye height, arm span - not the box");
        CHECK(a.request.values[kKeyVersion] == 0.0f && a.request.values[kKeyEye] == 0.0f && a.request.values[kKeySpan] == 0.0f, "to zero");
        CHECK(std::fabs(a.request.base[kKeyEye] - 1.6234f) < 1e-4f && a.request.base[kKeyVersion] == 1.0f, "from what the panel saw");
        CHECK(m.Busy() && m.result == Result::Saving && !m.Dirty(), "saving; the draft has nothing of it");
        CHECK(m.Click({Kind::Forget, -1, 0}).what == Do::Nothing && m.Click({Kind::Calibrate, -1, 0}).what == Do::Nothing, "once at a time");
        Snapshot ans = stored;
        ans.values[kKeyVersion] = ans.file[kKeyVersion] = ans.values[kKeyEye] = ans.file[kKeyEye] = ans.values[kKeySpan] = ans.file[kKeySpan] = 0.0f;
        ans.sequence = a.request.sequence;
        ans.result = Result::Saved;
        m.Observe(ans);
        CHECK(!m.Busy() && m.result == Result::Saved && !m.Measured().any && !m.Dirty() && m.Measured().use == true, "Saved: not measured, the box left as it is");
    }
    {   // nothing to forget: nothing happens
        Model m = OnPage(Snap(), kPageBody);
        CHECK(m.Click({Kind::Forget, -1, 0}).what == Do::Nothing && !m.Busy(), "nothing stored, nothing to forget");
        Model nr = OnPage(Snap(false), kPageBody);
        CHECK(nr.Click({Kind::Forget, -1, 0}).what == Do::Nothing, "no ini");
    }
    {   // a Forget does not drop what was picked and not applied on another page
        Model m = OnPage(stored, kPageView);
        m.Click({Kind::Change, 0, 1});
        const float md = m.Get()[0];
        m.Click({Kind::Tab, kPageVideo, 0});
        m.Click({Kind::Preset, 4, 0});
        m.Click({Kind::Tab, kPageBody, 0});
        Action a = m.Click({Kind::Forget, -1, 0});
        CHECK(a.what == Do::Save && a.request.changed == (Bit(kKeyVersion) | Bit(kKeyEye) | Bit(kKeySpan)), "Forget carries only its own keys");
        Snapshot ans = stored;
        ans.values[kKeyVersion] = ans.file[kKeyVersion] = ans.values[kKeyEye] = ans.file[kKeyEye] = ans.values[kKeySpan] = ans.file[kKeySpan] = 0.0f;
        ans.sequence = a.request.sequence;
        ans.result = Result::Saved;
        m.Observe(ans);
        CHECK(!m.Measured().any, "forgotten");
        CHECK(m.Dirty() && m.Get()[0] == md && m.DraftPick() == video::Square(2560), "and the unapplied distance and size are still in the draft");
        Action ap = m.Click({Kind::Apply, -1, 0});
        CHECK(ap.what == Do::Save && ap.request.changed == (Bit(0) | Bit(kKeyMode) | Bit(kKeyPx)), "and Apply still writes exactly those (the size is its two keys)");
    }
    {   // a conflict on Forget reloads
        Model m = OnPage(stored, kPageBody);
        Action a = m.Click({Kind::Forget, -1, 0});
        Snapshot theirs = SnapWith({{kKeyUse, 1}, {kKeyVersion, 1}, {kKeyEye, 1.7f}, {kKeySpan, 1.8f}});
        theirs.sequence = a.request.sequence;
        theirs.result = Result::Conflict;
        m.Observe(theirs);
        CHECK(m.result == Result::Conflict && std::fabs(m.Measured().eye - 1.7f) < 1e-3f && m.Measured().valid, "measured again elsewhere meanwhile: the new numbers are shown, nothing erased");
    }
    {   // the measurement is followed live, also with an edit pending (the plugin writes it, it is not the draft's)
        Model m = OnPage(Snap(), kPageVideo);
        m.Click({Kind::Preset, 3, 0});
        const uint64_t rev = m.revision;
        m.Observe(stored);
        CHECK(m.Measured().valid && m.revision != rev && m.DraftPick() == video::Square(2048), "a new measurement shows at once, the draft stays");
        CHECK(m.Dirty() && m.Click({Kind::Apply, -1, 0}).request.changed == (Bit(kKeyMode) | Bit(kKeyPx)), "and the Apply still carries only the size");
    }
    {   // Resume: the Body page; a fresh draft when clean, the old one when not
        Model m;
        m.Open(Snap());
        m.Close();
        m.Resume(stored);
        CHECK(m.open && m.page == kPageBody && !m.Dirty() && m.Measured().valid && m.result == Result::None, "back on the Body page with the new measurement");
        Model d;
        d.Open(Snap());
        d.Click({Kind::Change, 0, 1});
        const float md = d.Get()[0];
        d.Close();
        d.Resume(stored);
        CHECK(d.open && d.page == kPageBody && d.Dirty() && d.Get()[0] == md && d.Measured().valid, "an unapplied edit survives it");
    }
}

// -- 11b. the Body page's row: how you play, standing / seated ([calibration] seated; the author, 2026-10-20) ---------------------------
static void TestBodyPlay() {
    using namespace hset::body;
    const Def& d = kDefs[kKeySeated];
    CHECK(!wcscmp(d.section, L"calibration") && !wcscmp(d.key, L"seated") && IsToggle(d) && d.def == 0.0f && d.live && d.page == kPageBody,
          "seated: [calibration] seated, a toggle, standing by default, live, the Body page's");
    CHECK(!std::strcmp(d.off, "Standing") && !std::strcmp(d.on, "Seated"), "seated: its two faces");
    // the row is where every page's first row is, above the hand-drawn part, and clear of it
    CHECK(!Overlap(kToggle(0), kBodyWhy) && !Overlap(kToggle(0), kCalibrate) && !Overlap(kToggle(0), kForget) && !Overlap(kToggle(0), kGuideBtn),
          "seated: the row clear of the page's text and buttons");
    CHECK(kBodyWhy.y >= kRowY0 + kRowStep - 5 && !Overlap(kBodyWhy, kCalibrate), "seated: the page's text under the row's band");
    float u, v;
    Centre(kToggle(0), &u, &v);
    CHECK((HitTest(kPageBody, u, v) == Hit{Kind::Change, kKeySeated, 1}), "seated: the row toggles on the Body page");
    CHECK(HitTest(kPageVideo, u, v).kind != Kind::Change || HitTest(kPageVideo, u, v).index != kKeySeated, "seated: and not on the Video page");
    Centre(kCalibrate, &u, &v);
    CHECK(HitTest(kPageBody, u, v).kind == Kind::Calibrate, "seated: Calibrate body still where it is drawn");
    // what the page reads: seated, the span alone counts, and the stored eye height goes with it when it is a person's
    {
        const Stored both = Of(1, 1, 1.6917f, 1.5101f, 1);
        CHECK(both.valid && both.seated && both.eyeValid && MeasuredText(both) == "Eye height 1.69 m, arm span 1.51 m", "seated: a standing measurement stored - both shown");
        const Stored span = Of(1, 1, 0, 1.5101f, 1);
        CHECK(span.valid && !span.eyeValid && MeasuredText(span).find("Arm span 1.51 m") == 0 && UseText(span).find("arms") != std::string::npos,
              "seated: a span alone - in use for the arms, the eye height not measured");
        CHECK(Of(1, 1, 0, 1.5101f, 0).valid && !Of(1, 1, 0, 1.5101f, 0).eyeValid, "standing: a span alone (set by hand, a seated one) - the arms', the eye height not measured");
        CHECK(!Of(1, 1, 1.6917f, 0.5f, 1).valid && MeasuredText(Of(0, 0, 0, 0, 1)) == "Arm span not measured yet", "seated: a bad span, nothing stored");
        CHECK(std::string(WhyText(true)).find("arm span only") != std::string::npos && std::string(WhyText(false)).find("eye height") != std::string::npos,
              "seated: the line under the row says what Calibrate reads");
    }
    // a click: the draft is seated at once (the page's words follow), written by itself; Calibrate waits until it is in the file
    {
        const Snapshot spanOnly = SnapWith({{kKeyUse, 1}, {kKeyVersion, 1}, {kKeySpan, 1.5101}});
        Model m = OnPage(spanOnly, kPageBody);
        CHECK(m.Measured().valid && !m.Measured().eyeValid && !m.PlayPending(), "seated: standing, a span alone - the arms' by itself");
        Centre(kToggle(0), &u, &v);
        m.Click(HitTest(kPageBody, u, v));
        CHECK(m.Get()[kKeySeated] == 1.0f && m.Measured().seated && m.Measured().valid && m.PlayPending() && m.LiveOnly(),
              "seated: clicked - the draft seated, the span usable, waiting to be written");
        CHECK(m.Click({Kind::Calibrate, -1, 0}).what == Do::Nothing, "seated: Calibrate waits while standing / seated is on its way to the file");
        CHECK(m.Live(1000.0).what == Do::Nothing, "seated: not written at once");
        const Action a = m.Live(2000.0);
        CHECK(a.what == Do::Save && a.request.changed == Bit(kKeySeated) && a.request.values[kKeySeated] == 1.0f, "seated: written by itself, that key alone");
        CHECK(m.Click({Kind::Calibrate, -1, 0}).what == Do::Nothing, "seated: ... and not while it is being written");
        Snapshot ans = spanOnly;
        ans.values[kKeySeated] = ans.file[kKeySeated] = 1.0f;
        ans.sequence = a.request.sequence;
        ans.result = Result::Saved;
        m.Observe(ans);
        CHECK(!m.PlayPending() && !m.Dirty() && m.Measured().valid, "seated: in the file");
        CHECK(m.Click({Kind::Calibrate, -1, 0}).what == Do::Calibrate, "seated: Calibrate body now (the plugin measures the arm span only)");
    }
    {   // the page paints both ways, and they differ
        Model st = OnPage(Snap(), kPageBody), se = OnPage(Snap(), kPageBody);
        Centre(kToggle(0), &u, &v);
        se.Click(HitTest(kPageBody, u, v));
        std::vector<uint32_t> a, b;
        CHECK(Paint(st, {}, a) && Paint(se, {}, b) && a != b, "seated: the Body page paints standing and seated, differently");
    }
}

// -- 11c. the Body page's Arm span by hand, right under Calibrate (the author, 2026-10-25: «ползунок, который можно вручную подвинуть»;
//    «если человек перекалибровал замер, то ползунок должен сдвинуться на новый замер») ---------------------------------------------
static void TestBodySpan() {
    using namespace hset::body;
    // where it is: under the three buttons, above the stored line, clear of all of it
    for (const Rect& r : {kSpanDec, kSpanVal, kSpanInc, kSpanNote}) {
        CHECK(Inside(r), "span: on the panel");
        for (const Rect& o : {kCalibrate, kForget, kGuideBtn, kBodyStored, kBodyUse, kBodyStep(0)}) CHECK(!Overlap(r, o), "span: clear of the page's buttons and text");
    }
    CHECK(kSpanDec.y >= kCalibrate.y + kCalibrate.h && kSpanDec.y - (kCalibrate.y + kCalibrate.h) < 20, "span: right under Calibrate");
    CHECK(!Overlap(kSpanDec, kSpanVal) && !Overlap(kSpanVal, kSpanInc) && !Overlap(kSpanInc, kSpanNote), "span: its parts side by side");
    CHECK(!Overlap(kBodyStep(3), kStatus) && Inside(kBodyStep(3)), "span: the steps still fit above the status line");
    float u, v;
    Centre(kSpanDec, &u, &v);
    CHECK((HitTest(kPageBody, u, v) == Hit{Kind::Span, -1, -1}), "span: - on the Body page");
    CHECK(HitTest(kPageVideo, u, v).kind != Kind::Span, "span: not on another page");
    Centre(kSpanInc, &u, &v);
    CHECK((HitTest(kPageBody, u, v) == Hit{Kind::Span, -1, 1}), "span: +");
    Centre(kSpanVal, &u, &v);
    CHECK(HitTest(kPageBody, u, v).kind == Kind::None, "span: its value is text");
    CHECK(Repeats({Kind::Span, -1, 1}) && Repeats({Kind::Span, -1, -1}), "span: a held trigger goes on stepping");
    // the steps: a centimetre, within a person's span; nothing known - from 1.60
    CHECK(std::fabs(StepSpan(1.68f, 1) - 1.69f) < 1e-5f && std::fabs(StepSpan(1.68f, -1) - 1.67f) < 1e-5f, "span: a centimetre a press");
    CHECK(std::fabs(StepSpan(0.0f, 1) - 1.61f) < 1e-5f && std::fabs(StepSpan(NAN, -1) - 1.59f) < 1e-5f, "span: nothing known - from 1.60");
    CHECK(StepSpan(2.6f, 1) == 2.6f && std::fabs(StepSpan(0.85f, -1) - 0.85f) < 1e-5f, "span: held at its ends");
    CHECK(SpanText(1.6797f, true) == "1.68 m" && SpanText(1.66f, false) == "1.66 m (auto)" && SpanText(0.0f, false) == "Auto", "span: its words");
    const Snapshot stored = SnapWith({{kKeyUse, 1}, {kKeyVersion, 1}, {kKeyEye, 1.7484f}, {kKeySpan, 1.6797f}});
    {   // a measurement stored: the stepper shows it, + makes it a centimetre longer, written by itself, that key alone
        Model m = OnPage(stored, kPageBody);
        CHECK(m.SpanStored() && std::fabs(m.SpanShown() - 1.6797f) < 1e-4f, "span: shows the measured span");
        m.Click({Kind::Span, -1, 1});
        CHECK(std::fabs(m.Get()[kKeySpan] - 1.69f) < 1e-4f && std::fabs(m.SpanShown() - 1.69f) < 1e-4f && m.LiveOnly(), "span: + - 1.69, live");
        m.Click({Kind::Span, -1, 1});
        CHECK(std::fabs(m.SpanShown() - 1.70f) < 1e-4f, "span: + again - 1.70");
        CHECK(m.Live(100.0).what == Do::Nothing, "span: not written at once");
        const Action a = m.Live(1200.0);
        CHECK(a.what == Do::Save && a.request.changed == Bit(kKeySpan) && std::fabs(a.request.values[kKeySpan] - 1.70f) < 1e-4f,
              "span: written by itself, the span alone (stored and in use already)");
        Snapshot ans = stored;
        ans.values[kKeySpan] = ans.file[kKeySpan] = 1.70f;
        ans.sequence = a.request.sequence;
        ans.result = Result::Saved;
        m.Observe(ans);
        CHECK(!m.Dirty() && std::fabs(m.SpanShown() - 1.70f) < 1e-4f && std::fabs(m.Measured().span - 1.70f) < 1e-4f, "span: in the file");
        // a new measurement moves it: the stepper shows the new one (the author: the slider moves to the new measurement)
        Snapshot again = stored;
        again.values[kKeySpan] = again.file[kKeySpan] = 1.6512f;
        m.Observe(again);
        CHECK(std::fabs(m.SpanShown() - 1.6512f) < 1e-4f && std::fabs(m.Get()[kKeySpan] - 1.6512f) < 1e-4f && !m.Dirty(), "span: a new measurement - the stepper moves to it");
    }
    {   // ... also with an edit waiting on another page: the new measurement is taken for the span, the edit stays, Apply carries only it
        Model m = OnPage(stored, kPageVideo);
        m.Click({Kind::Preset, 3, 0});
        Snapshot again = stored;
        again.values[kKeySpan] = again.file[kKeySpan] = 1.7312f;
        m.Observe(again);
        CHECK(std::fabs(m.SpanShown() - 1.7312f) < 1e-4f && std::fabs(m.Get()[kKeySpan] - 1.7312f) < 1e-4f && m.DraftPick() == video::Square(2048),
              "span: a new measurement with a size picked - the stepper moves, the size stays");
        const Action a = m.Click({Kind::Apply, -1, 0});
        CHECK(a.what == Do::Save && a.request.changed == (Bit(kKeyMode) | Bit(kKeyPx)), "span: and Apply still carries only the size");
        CHECK(m.Live(100.0).what == Do::Nothing && m.Live(1200.0).what == Do::Nothing, "span: nothing of the span to write (it is the file's)");
    }
    {   // nothing stored: the span in use (the plugin's: the default for the eye height) shown as auto; a press starts from it, stored and in use
        Model m = OnPage(Snap(), kPageBody);
        CHECK(!m.SpanStored() && m.SpanShown() == 0.0f, "span: nothing stored, nothing known - Auto");
        m.SetSpanInUse(1.6610f);
        CHECK(!m.SpanStored() && std::fabs(m.SpanShown() - 1.661f) < 1e-4f && !m.Dirty(), "span: the span in use shown (auto), nothing in the draft");
        m.Click({Kind::Span, -1, -1});
        CHECK(m.SpanStored() && std::fabs(m.SpanShown() - 1.65f) < 1e-4f && m.Get()[kKeyVersion] == 1.0f && m.Get()[kKeyUse] == 1.0f && m.LiveOnly(),
              "span: - from the span in use: 1.65, stored and in use");
        m.Live(100.0);
        const Action a = m.Live(1200.0);
        CHECK(a.what == Do::Save && (a.request.changed & Bit(kKeySpan)) && (a.request.changed & Bit(kKeyVersion)) && (a.request.changed & Bit(kKeyUse)) &&
              !(a.request.changed & Bit(kKeyEye)), "span: the span, version and use written; the eye height left");
        const Stored st = Of(a.request.values[kKeyUse], a.request.values[kKeyVersion], a.request.values[kKeyEye], a.request.values[kKeySpan], 0.0f);
        CHECK(st.valid && st.use && !st.eyeValid && std::fabs(st.span - 1.65f) < 1e-4f, "span: what is written is in force standing - the arms', the old height");
    }
    {   // not while an Apply is in flight, nor with no ini; a closed panel does nothing
        Model busy = OnPage(stored, kPageVideo);
        busy.Click({Kind::Preset, 3, 0});
        busy.Click({Kind::Apply, -1, 0});
        busy.Click({Kind::Span, -1, 1});
        CHECK(std::fabs(busy.Get()[kKeySpan] - 1.6797f) < 1e-4f, "span: not while an Apply is in flight");
        Model nr = OnPage(Snap(false), kPageBody);
        nr.Click({Kind::Span, -1, 1});
        CHECK(!nr.Dirty(), "span: no ini, nothing");
        Model closed;
        CHECK(closed.Click({Kind::Span, -1, 1}).what == Do::Nothing && !closed.Dirty(), "span: a closed panel does nothing");
    }
    {   // the page paints it, and the value shows
        Model a = OnPage(stored, kPageBody), b = OnPage(stored, kPageBody);
        b.Click({Kind::Span, -1, 1});
        std::vector<uint32_t> pa, pb;
        CHECK(Paint(a, {}, pa) && Paint(b, {}, pb) && pa != pb, "span: painted, the value changes the picture");
    }
}

// -- 12. the hands: Calibrate body, coming back, the slider drag --------------------------------------------------
static void TestPagesHands() {
    {   // First-start guide: the panel stays, on the Guide page (the panel still has both hands)
        Rig r;
        r.Open();
        r.Click(1, kTab(TabOf(kPageBody)));
        FrameOut o = r.Click(1, kGuideBtn);
        CHECK(o.open && !o.justClosed && o.action.what == Do::Nothing && r.c.model.page == kPageGuide, "First-start guide shows the guide's page in the panel");
        CHECK(o.pad[1].trigger == 0.0f && !(o.pad[1].buttons & kTrigger), "the trigger that pressed it is not the game's");
        CHECK(r.c.Open() && !r.c.Resuming(), "nothing waits to come back");
    }
    {   // the button hands the hands to the measurement; the panel comes back when it ends
        Rig r;
        r.Open();
        r.Click(1, kTab(TabOf(kPageBody)));
        CHECK(r.c.model.page == kPageBody, "on the Body page");
        float u, v;
        Centre(kCalibrate, &u, &v);
        r.Point(1, u, v);
        r.Step();
        r.PullTrigger(1, true);
        FrameOut o = r.Step();
        CHECK(o.action.what == Do::Calibrate && !o.open && o.justClosed, "Calibrate body closes the panel and asks for the measurement");
        CHECK(o.pad[1].trigger == 0.0f && !(o.pad[1].buttons & kTrigger), "the trigger that pressed it is not the game's");
        CHECK(!r.c.Open() && r.c.Resuming() && r.c.Busy(), "it waits to come back");
        r.Step();
        CHECK(r.last.pad[1].trigger == 0.0f, "still held back while the trigger is down");
        r.PullTrigger(1, false);
        r.Step();
        r.calibrating = true;   // the plugin's prompt is up
        r.Run(2000);
        CHECK(!r.c.Open() && r.c.Resuming(), "closed while the measurement runs");
        r.pad[0].trigger = r.pad[1].trigger = 1.0f;   // the T-pose's triggers are the plugin's own business: nothing here touches them
        r.Step();
        CHECK(r.last.pad[0].trigger == 1.0f && r.last.pad[1].trigger == 1.0f, "the triggers of the T-pose pass through");
        r.pad[0].trigger = r.pad[1].trigger = 0.0f;
        r.Grips(true);
        r.Run(500);
        r.StickDown(1, true);
        FrameOut c = r.Step();
        CHECK(!c.open && (c.pad[1].buttons & kStick), "the chord does nothing during the measurement: the click is the game's");
        r.StickDown(1, false);
        r.Grips(false);
        r.Step();
        r.calibrating = false;
        FrameOut back = r.Step();
        CHECK(back.open && back.justOpened && r.c.Open() && !r.c.Resuming() && r.c.model.page == kPageBody, "the measurement is over: the panel is back, on the Body page");
        for (int h = 0; h < 2; ++h) CHECK(back.pad[h].buttons == 0 && back.pad[h].trigger == 0.0f, "and has the hands again");
        r.Step();
        CHECK(r.c.Open(), "and stays");
    }
    {   // what was not applied is still in the draft
        Rig r;
        r.Open();
        r.Click(1, kInc(0));
        CHECK(r.c.model.Dirty(), "an edit");
        const float md = r.c.model.Get()[KeyAt(0, 0)];
        r.Click(1, kTab(TabOf(kPageBody)));
        r.Click(1, kCalibrate);
        r.calibrating = true;
        r.Run(300);
        r.calibrating = false;
        r.Step();
        CHECK(r.c.Open() && r.c.model.Dirty() && r.c.model.Get()[KeyAt(0, 0)] == md && r.c.model.page == kPageBody, "back with the unapplied edit");
    }
    {   // the key switched off (or another view than F4) meanwhile: it does not come back
        Rig r;
        r.Open();
        r.Click(1, kTab(TabOf(kPageBody)));
        r.Click(1, kCalibrate);
        r.calibrating = true;
        r.Run(200);
        CHECK(r.c.Resuming(), "waiting");
        r.enabled = false;
        r.Step();
        CHECK(!r.c.Resuming(), "switched off: no longer waiting");
        r.enabled = true;
        r.calibrating = false;
        r.Run(300);
        CHECK(!r.c.Open() && !r.c.Resuming(), "and it does not open on its own later");
    }
    {   // the head not tracked when the measurement ends: it waits for it
        Rig r;
        r.Open();
        r.Click(1, kTab(TabOf(kPageBody)));
        r.Click(1, kCalibrate);
        r.calibrating = true;
        r.Run(200);
        r.calibrating = false;
        r.head.valid = false;
        r.Run(200);
        CHECK(!r.c.Open() && r.c.Resuming(), "no head, no panel yet");
        r.head = Head();
        r.Step();
        CHECK(r.c.Open(), "and there it is");
    }
    {   // a measurement started from D2R VR Settings while the panel is up: the panel closes, and does not come back on its own
        Rig r;
        r.Open();
        r.calibrating = true;
        FrameOut o = r.Step();
        CHECK(!o.open && o.justClosed && !r.c.Open() && !r.c.Resuming(), "closed for it");
        r.calibrating = false;
        r.Run(300);
        CHECK(!r.c.Open(), "and not reopened: the player did not ask from here");
    }
    {   // no ini: the button does nothing
        Rig r;
        r.snap = Snap(false);
        r.Open();
        r.Click(1, kTab(TabOf(kPageBody)));
        FrameOut o = r.Click(1, kCalibrate);
        CHECK(o.action.what == Do::Nothing && r.c.Open() && !r.c.Resuming(), "no ini, no measurement");
    }
    {   // the chord closes the panel as before, whatever page it is on, and does not come back
        Rig r;
        r.Open();
        r.Click(1, kTab(TabOf(kPageBody)));
        r.Grips(true);
        r.Run(400);
        r.ClickStick(0);
        CHECK(!r.c.Open() && !r.c.Resuming(), "closed by the chord from the Body page");
    }
    {   // the slider follows the beam while the trigger is held, also off the track, and stays where it was let go
        Rig r;
        r.Open();
        r.Click(1, kTab(TabOf(kPageVideo)));
        const float mid = (kSlTrack.y + 0.5f * kSlTrack.h) / kH;
        r.Point(1, (float)kSlX0 / kW, mid);
        r.Step();
        r.PullTrigger(1, true);
        r.Step();
        CHECK(r.c.model.Get()[kKeyPx] == 1024.0f, "pressed on the left end: 1024");
        r.Point(1, (float)kSlX1 / kW, mid);
        r.Step();
        CHECK(r.c.model.Get()[kKeyPx] == 4096.0f, "dragged to the right end: 4096");
        r.Point(1, 1.06f, 0.2f);   // past the panel's edge, above the track
        r.Step();
        CHECK(r.c.model.Get()[kKeyPx] == 4096.0f && r.c.model.DraftPick() == video::Square(4096), "past the panel's edge: the end");
        r.Point(1, -0.06f, 0.9f);
        r.Step();
        CHECK(r.c.model.Get()[kKeyPx] == 1024.0f, "past the other edge: the other end");
        r.Point(1, 0.5f * (kSlX0 + kSlX1) / kW, mid);
        r.Step();
        CHECK(r.c.model.Get()[kKeyPx] == 2560.0f, "the middle");
        r.PullTrigger(1, false);
        r.Step();
        r.Point(1, (float)kSlX1 / kW, mid);
        r.Run(100);
        CHECK(r.c.model.Get()[kKeyPx] == 2560.0f, "let go: the beam moving does not move the thumb");
        CHECK(r.c.Open() && r.c.model.Dirty(), "the panel is still up with the draft");
    }
    {   // a press elsewhere on the panel and a drag over the slider does not touch it
        Rig r;
        r.Open();
        r.Click(1, kTab(TabOf(kPageVideo)));
        float u = (kSlX0 + video::FractionOfSide(2048) * (kSlX1 - kSlX0)) / kW, v = (kSlTrack.y + 0.5f * kSlTrack.h) / kH;   // (the slider's 2048)
        r.Point(1, u, v);
        r.Step();
        r.PullTrigger(1, true);
        r.Step();
        r.PullTrigger(1, false);
        r.Step();
        CHECK(r.c.model.DraftPick() == video::Square(2048), "the slider at 2048");
        r.Point(1, 0.7f, (kSlTrack.y + 0.5f * kSlTrack.h) / kH);
        r.Run(100);
        CHECK(r.c.model.DraftPick() == video::Square(2048), "held and dragged over the slider: it is not a slider drag");
        r.PullTrigger(1, false);
        r.Step();
    }
    {   // the steppers at the slider's ends repeat while the trigger is held
        Rig r;
        r.Open();
        r.Click(1, kTab(TabOf(kPageVideo)));
        float u, v;
        Centre(kSlInc, &u, &v);
        r.Point(1, u, v);
        r.Step();
        r.PullTrigger(1, true);
        r.Step();
        CHECK(r.c.model.Get()[kKeyPx] == 2048.0f, "the first press takes the resting side");
        r.Run(300);
        CHECK(r.c.model.Get()[kKeyPx] == 2048.0f, "no repeat before the first repeat time");
        r.Run(600);
        CHECK(r.c.model.Get()[kKeyPx] > 2048.0f, "held: it goes on stepping");
        r.PullTrigger(1, false);
        r.Step();
    }
    {   // the sizes reach the model through the frame
        Rig r;
        r.env.now = {2048, 2048};
        r.env.recommended = {2496, 2688};
        r.Open();
        CHECK(r.c.model.Env().now.w == 2048 && r.c.model.Env().recommended.h == 2688, "the picture's sizes are the model's");
        r.env.now = {2560, 2560};
        r.Step();
        CHECK(r.c.model.Env().now.w == 2560, "and follow");
    }
}

// -- 13. the ini for the new pages ---------------------------------------------------------------------------
static const char kIni2[] =
    "; a comment the editor must keep\r\n"
    "[openxr]\r\n"
    "on=1\r\n"
    "laser=0\r\n"
    "[render]\r\n"
    "; about the render size\r\n"
    "vr_resolution=1\r\n"
    "vr_resolution_px=2048\r\n"
    "other=7\r\n"
    "[calibration]\r\n"
    "use=1\r\n"
    "version=1\r\n"
    "eye_height_m=1.6234\r\n"
    "arm_span_m=1.7100\r\n";

static void TestIniPages() {
    const std::wstring path = g_dir + L"\\pages.ini";
    const std::wstring backup = path + L".before-headset-menu";
    DeleteFileW(backup.c_str());
    Spit(path, kIni2);
    Snapshot s = store::LoadSnapshot(path.c_str());
    CHECK(s.ready && s.values[kKeyMode] == 1.0f && s.values[kKeyPx] == 2048.0f, "the render size's keys are read");
    CHECK(s.values[kKeyUse] == 1.0f && s.values[kKeyVersion] == 1.0f && std::fabs(s.values[kKeyEye] - 1.6234f) < 1e-4f && std::fabs(s.values[kKeySpan] - 1.71f) < 1e-4f,
          "and the measurement's");
    Model m;
    m.Open(s);
    CHECK(m.DraftPick().kind == rendersize::Kind::Headset && m.Measured().valid && !m.Dirty(), "the model reads them");

    // 1. a size from the Video page: only the two render keys are written, the rest stays as it was
    m.Click({Kind::Tab, kPageVideo, 0});
    m.Click({Kind::Preset, 4, 0});
    Action a = m.Click({Kind::Apply, -1, 0});
    CHECK(a.what == Do::Save && a.request.changed == (Bit(kKeyMode) | Bit(kKeyPx)), "headset's own -> 2560: both keys");
    std::string why;
    CHECK(store::SaveRequest(path.c_str(), a.request, &why) == Result::Saved, "saved");
    const std::string after = Slurp(path);
    CHECK(after.find("; a comment the editor must keep") != std::string::npos && after.find("; about the render size") != std::string::npos && after.find("other=7") != std::string::npos,
          "comments and other keys kept");
    Snapshot s2 = store::LoadSnapshot(path.c_str());
    CHECK(s2.values[kKeyMode] == 0.0f && s2.values[kKeyPx] == 2560.0f && video::PickOf(s2.values[kKeyMode], s2.values[kKeyPx]) == video::Square(2560), "the file says 2560 now, as the plugin will read it");
    CHECK(s2.values[kKeyVersion] == 1.0f && std::fabs(s2.values[kKeyEye] - 1.6234f) < 1e-4f && s2.values[kKeyUse] == 1.0f, "the measurement untouched");
    CHECK(Exists(backup) && Slurp(backup) == std::string(kIni2), "the original is kept, byte for byte");
    Snapshot ans = s2;
    ans.sequence = a.request.sequence;
    ans.result = Result::Saved;
    m.Observe(ans);
    CHECK(!m.Dirty() && m.FilePick() == video::Square(2560), "the panel took the answer");

    // 2. Forget: the three keys, the box and everything else stay
    m.Click({Kind::Tab, kPageBody, 0});
    Action f = m.Click({Kind::Forget, -1, 0});
    CHECK(f.what == Do::Save, "Forget saves");
    CHECK(store::SaveRequest(path.c_str(), f.request, &why) == Result::Saved, "Forget saved");
    Snapshot s3 = store::LoadSnapshot(path.c_str());
    CHECK(s3.values[kKeyVersion] == 0.0f && s3.values[kKeyEye] == 0.0f && s3.values[kKeySpan] == 0.0f && s3.values[kKeyUse] == 1.0f, "version, eye height and span are 0, the box is as it was");
    CHECK(s3.values[kKeyPx] == 2560.0f && s3.values[kKeyMode] == 0.0f, "the render size untouched");
    CHECK(Slurp(path).find("other=7") != std::string::npos, "and the rest");
    CHECK(!body::Of(s3.values[kKeyUse], s3.values[kKeyVersion], s3.values[kKeyEye], s3.values[kKeySpan]).valid, "the plugin would not use it");

    // 3. the PC window changed the size after the panel read it: a conflict, nothing written
    Spit(path, kIni2);
    Snapshot s4 = store::LoadSnapshot(path.c_str());
    Model c;
    c.Open(s4);
    c.Click({Kind::Tab, kPageVideo, 0});
    c.Click({Kind::Preset, 3, 0});
    Action ca = c.Click({Kind::Apply, -1, 0});
    std::string edited = kIni2;
    edited.replace(edited.find("vr_resolution_px=2048"), 21, "vr_resolution_px=3072");
    Spit(path, edited);
    CHECK(store::SaveRequest(path.c_str(), ca.request, &why) == Result::Conflict, "the size was changed in the PC window meanwhile: a conflict");
    CHECK(Slurp(path) == edited, "and nothing was written");

    // 4. a missing [render] section: the keys are added
    Spit(path, "[openxr]\r\non=1\r\n");
    Snapshot s5 = store::LoadSnapshot(path.c_str());
    CHECK(s5.values[kKeyMode] == 0.0f && s5.values[kKeyPx] == 0.0f && !body::Of(s5.values[kKeyUse], s5.values[kKeyVersion], s5.values[kKeyEye], s5.values[kKeySpan]).any, "missing keys: the window's own size, nothing measured");
    Model n;
    n.Open(s5);
    n.Click({Kind::Tab, kPageVideo, 0});
    n.Click({Kind::Preset, 3, 0});
    Action na = n.Click({Kind::Apply, -1, 0});
    CHECK(store::SaveRequest(path.c_str(), na.request, &why) == Result::Saved, "saved into a file with no [render]");
    Snapshot s6 = store::LoadSnapshot(path.c_str());
    CHECK(s6.values[kKeyPx] == 2048.0f && video::PickOf(s6.values[kKeyMode], s6.values[kKeyPx]) == video::Square(2048), "the side is in the file");

    // 5. through the ini's thread: the requests pass its sanity check, and the answer is the panel's
    const std::wstring tpath = g_dir + L"\\pages_thread.ini";
    Spit(tpath, kIni2);
    store::Start(tpath.c_str());
    Snapshot ts = store::Read();
    Model tm;
    tm.Open(ts);
    tm.Click({Kind::Tab, kPageVideo, 0});
    tm.Click({Kind::Preset, 5, 0});
    Action ta = tm.Click({Kind::Apply, -1, 0});
    CHECK(store::Submit(ta.request), "the thread takes a Video request");
    Snapshot got;
    for (int i = 0; i < 80; ++i) {
        got = store::Read();
        if (got.sequence == ta.request.sequence && got.result != Result::Saving) break;
        Sleep(50);
    }
    CHECK(got.result == Result::Saved && got.values[kKeyPx] == 3072.0f && got.values[kKeyMode] == 0.0f, "and saves it");
    tm.Observe(got);
    CHECK(!tm.Dirty() && tm.FilePick() == video::Square(3072), "the panel took the answer through the thread");
    tm.Click({Kind::Tab, kPageBody, 0});
    Action tf = tm.Click({Kind::Forget, -1, 0});
    CHECK(tf.what == Do::Save && store::Submit(tf.request), "the thread takes a Forget request");
    for (int i = 0; i < 80; ++i) {
        got = store::Read();
        if (got.sequence == tf.request.sequence && got.result != Result::Saving) break;
        Sleep(50);
    }
    CHECK(got.result == Result::Saved && got.values[kKeyVersion] == 0.0f && got.values[kKeyEye] == 0.0f, "and forgets");
    tm.Observe(got);
    CHECK(!tm.Measured().any, "the panel says not measured");
    // an outside measurement shows up in the panel without any Apply
    std::string text = Slurp(tpath);
    text.replace(text.find("version=0"), 9, "version=1");
    text.replace(text.find("eye_height_m=0"), 14, "eye_height_m=1.80");
    text.replace(text.find("arm_span_m=0"), 12, "arm_span_m=1.85");
    Spit(tpath, text);
    bool seen = false;
    for (int i = 0; i < 60 && !seen; ++i) {
        got = store::Read();
        seen = std::fabs(got.values[kKeyEye] - 1.8f) < 1e-4f;
        if (!seen) Sleep(50);
    }
    CHECK(seen, "the thread picks up a measurement made elsewhere");
    tm.Observe(got);
    CHECK(tm.Measured().valid && std::fabs(tm.Measured().eye - 1.8f) < 1e-3f, "and the panel shows it");
    store::Stop();
    store::Join(3000);
}

// -- 14. the pictures of the new pages ------------------------------------------------------------------------
static void TestPaintPages() {
    Model m;
    m.Open(Snap());
    std::vector<uint32_t> p0, p2, p3, a, b, c, d;
    CHECK(Paint(m, {}, p0), "page 0");
    m.Click({Kind::Tab, kPageVideo, 0});
    CHECK(Paint(m, {}, p2) && p2.size() == (size_t)kW * kH, "the Video page paints");
    m.Click({Kind::Tab, kPageBody, 0});
    CHECK(Paint(m, {}, p3) && p3.size() == (size_t)kW * kH, "the Body page paints");
    CHECK(p0 != p2 && p2 != p3 && p0 != p3, "three different pictures");

    m.Click({Kind::Tab, kPageVideo, 0});
    Paint(m, {}, a);
    m.Click({Kind::Preset, 4, 0});
    Paint(m, {}, b);
    CHECK(a != b, "a chosen size is painted");
    video::Env e;
    e.now = {2048, 2048};
    e.recommended = {2496, 2688};
    e.maximum = {2400, 2400};
    m.SetEnv(e);
    Paint(m, {}, c);
    CHECK(b != c, "the sizes the plugin reports are painted");
    float u, v;
    Centre(kInc(0, kPageVideo), &u, &v);   // (the render type's > : a stepper since its five entries)
    Paint(m, HitTest(kPageVideo, u, v), d);
    CHECK(c != d, "a hovered row looks different");
    m.Click({Kind::Slider, 3008, 0});
    std::vector<uint32_t> f;
    Paint(m, {}, f);
    CHECK(f != c, "the thumb moves");
    m.Click({Kind::Preset, 7, 0});
    std::vector<uint32_t> g;
    Paint(m, {}, g);
    CHECK(g != f, "the headset's own size looks different (a hollow thumb)");
    CHECK(std::strlen(StatusText(m)) > 20 && std::string(StatusText(m)).find("Not applied") == 0, "the status line says it is not applied");
    m.Click({Kind::Tab, kPageBody, 0});

    Model s;
    s.Open(SnapWith({{kKeyUse, 1}, {kKeyVersion, 1}, {kKeyEye, 1.62f}, {kKeySpan, 1.71f}}));
    s.Click({Kind::Tab, kPageBody, 0});
    std::vector<uint32_t> measured, hot;
    Paint(s, {}, measured);
    CHECK(measured != p3, "a measured body looks different from an unmeasured one");
    Centre(kCalibrate, &u, &v);
    Paint(s, HitTest(kPageBody, u, v), hot);
    CHECK(hot != measured, "the hovered Calibrate body button looks different");
    Model nr;
    nr.Open(Snap(false));
    nr.Click({Kind::Tab, kPageBody, 0});
    CHECK(Paint(nr, {}, a) && Paint(nr, {}, b) && std::strlen(StatusText(nr)) > 10, "no ini: both new pages paint");
    nr.Click({Kind::Tab, kPageVideo, 0});
    CHECK(Paint(nr, {}, b), "the Video page without an ini paints");
}

// -- 15. the game view row (F1 - F4) ----------------------------------------------------------------------------
static void TestViewRow() {
    CHECK(kViewRow == kRowsPerPage - 1 && RowsOn(kPageView) <= kViewRow && kViews == 4, "the first page's last row is the view row; the table leaves it free");
    for (int i = 0; i < kViews; ++i) {
        CHECK(Inside(kViewBtn(i)) && !Overlap(kViewBtn(i), kStatus) && !Overlap(kViewBtn(i), kApply) && !Overlap(kViewBtn(i), kClose), "a view button inside the atlas, clear of the status line and the buttons");
        if (i + 1 < kViews) CHECK(!Overlap(kViewBtn(i), kViewBtn(i + 1)), "view buttons apart");
        for (int r = 0; r < RowsOn(kPageView); ++r)
            CHECK(!Overlap(kViewBtn(i), kDec(r)) && !Overlap(kViewBtn(i), kInc(r)) && !Overlap(kViewBtn(i), kVal(r)) && !Overlap(kViewBtn(i), kToggle(r)), "and clear of the table's rows");
        float u, v;
        Centre(kViewBtn(i), &u, &v);
        CHECK((HitTest(kPageView, u, v) == Hit{Kind::View, i + 1, 0}), "a view button's centre");
        CHECK(HitTest(kPageOptions, u, v).kind != Kind::View && HitTest(kPageVideo, u, v).kind != Kind::View && HitTest(kPageBody, u, v).kind != Kind::View, "the view row is the first page's only");
    }
    {
        const float gap = (kViewBtn(0).x + kViewBtn(0).w + 4.0f) / kW;
        CHECK(HitTest(kPageView, gap, (kViewBtn(0).y + 20.0f) / kH).kind == Kind::None, "between two buttons is nothing");
        CHECK(Repeats({Kind::View, 2, 0}) == false, "a view button is a press, not a repeat");
    }

    {   // the model: asks for a view, changes nothing of its own
        Model m;
        m.Open(Snap());
        CHECK(m.View() == 0, "no view known yet");
        const Action a = m.Click({Kind::View, 2, 0});
        CHECK(a.what == Do::View && a.view == 2 && !m.Dirty() && !m.Busy(), "F2 asks for view 2");
        m.SetView(4);
        CHECK(m.View() == 4 && m.Click({Kind::View, 4, 0}).what == Do::Nothing, "the view it is already is not asked for again");
        CHECK(m.Click({Kind::View, 1, 0}).view == 1 && m.Click({Kind::View, 3, 0}).view == 3, "F1 and F3");
        CHECK(m.Click({Kind::View, 0, 0}).what == Do::Nothing && m.Click({Kind::View, 5, 0}).what == Do::Nothing && m.Click({Kind::View, -1, 0}).what == Do::Nothing,
              "a view that is not there is nothing");
        const uint64_t rev = m.revision;
        m.SetView(4);
        CHECK(m.revision == rev, "the same view repaints nothing");
        m.SetView(2);
        CHECK(m.View() == 2 && m.revision != rev, "a new view repaints");
        m.SetView(9);
        CHECK(m.View() == 0, "an unknown view is none");
        Model nr;
        nr.Open(Snap(false));
        CHECK(nr.Click({Kind::View, 1, 0}).what == Do::View, "the view is the game's, not the ini's: no ini needed");
        Model busy = OnPage(Snap(), kPageVideo);
        busy.Click({Kind::Preset, 3, 0});
        busy.Click({Kind::Apply, -1, 0});
        CHECK(busy.Click({Kind::View, 1, 0}).what == Do::View, "and an Apply in flight does not stop it");
        Model closed;
        CHECK(closed.Click({Kind::View, 1, 0}).what == Do::Nothing, "a closed panel does nothing");
    }

    {   // the hands: a click on F2 closes the panel with the view, and is not the game's click
        Rig r;
        r.view = 4;
        r.Open();
        CHECK(r.c.model.View() == 4, "the model has the view from the frame");
        float u, v;
        Centre(kViewBtn(1), &u, &v);
        r.Point(1, u, v);
        r.Step();
        r.PullTrigger(1, true);
        const FrameOut o = r.Step();
        CHECK(o.action.what == Do::View && o.action.view == 2 && !o.open && o.justClosed, "F2: asked for, and the panel closes");
        CHECK(o.pad[1].trigger == 0.0f && !(o.pad[1].buttons & kTrigger), "the trigger that pressed it is not the game's");
        CHECK(!r.c.Open() && !r.c.Resuming(), "closed for good (the view is not F4 any more)");
        r.Step();
        CHECK(r.last.pad[1].trigger == 0.0f, "still held back while it is down");
        r.PullTrigger(1, false);
        r.Step();
        r.pad[1].trigger = 1.0f;
        CHECK(r.Step().pad[1].trigger == 1.0f, "let go once, the next press is the game's again");
        r.pad[1].trigger = 0.0f;
        r.Step();
    }
    {   // the view it is already: nothing, the panel stays
        Rig r;
        r.view = 4;
        r.Open();
        const FrameOut o = r.Click(1, kViewBtn(3));
        CHECK(o.action.what == Do::Nothing && r.c.Open(), "F4 in F4: nothing, the panel stays");
    }
    {   // each of the other three, with a draft that was not applied: the panel closes and that draft is dropped, as Close drops it
        for (int k = 1; k <= 3; ++k) {
            Rig r;
            r.view = 4;
            r.Open();
            r.Click(1, kInc(0));
            CHECK(r.c.model.Dirty(), "an edit");
            const FrameOut o = r.Click(1, kViewBtn(k - 1));
            CHECK(o.action.what == Do::View && o.action.view == k && !r.c.Open(), "F1 / F2 / F3 close the panel");
            r.Open();
            CHECK(r.c.Open() && !r.c.model.Dirty(), "and the next opening is a fresh one");
        }
    }
    {   // the view not known (0): every button asks
        Rig r;
        r.view = 0;
        r.Open();
        const FrameOut o = r.Click(1, kViewBtn(3));
        CHECK(o.action.what == Do::View && o.action.view == 4, "no lit button: F4 is asked for too");
    }
    {   // the pictures: the lit button differs, a hovered one too
        Model m;
        m.Open(Snap());
        std::vector<uint32_t> a, b, c;
        Paint(m, {}, a);
        m.SetView(4);
        Paint(m, {}, b);
        CHECK(a != b, "the current view's button is lit");
        m.SetView(2);
        Paint(m, {}, c);
        CHECK(b != c, "and moves with the view");
        float u, v;
        Centre(kViewBtn(0), &u, &v);
        std::vector<uint32_t> d;
        Paint(m, HitTest(kPageView, u, v), d);
        CHECK(c != d, "a hovered view button looks different");
        m.Click({Kind::Tab, kPageOptions, 0});
        Paint(m, {}, d);
        CHECK(d != c, "the other page has no view row");
    }
}

// hset_test.exe --dump <folder>: the painted pages as .bmp files, to look at (page0, page1 with a hover and an edit).
static void WriteBmp(const std::string& path, const std::vector<uint32_t>& px) {
    const uint32_t bytes = (uint32_t)(px.size() * 4);
    uint8_t h[54] = {'B', 'M'};
    const uint32_t size = 54 + bytes, off = 54, dib = 40, w = kW, hh = (uint32_t)(-kH), planes = 1, bpp = 32;
    memcpy(h + 2, &size, 4); memcpy(h + 10, &off, 4); memcpy(h + 14, &dib, 4); memcpy(h + 18, &w, 4); memcpy(h + 22, &hh, 4);
    memcpy(h + 26, &planes, 2); memcpy(h + 28, &bpp, 2); memcpy(h + 34, &bytes, 4);
    std::ofstream f(path, std::ios::binary);
    f.write((const char*)h, 54);
    for (uint32_t c : px) {   // our pixels are R in the low byte; a BMP wants B first
        const uint32_t b = (c >> 16) & 0xFF, g = (c >> 8) & 0xFF, r = c & 0xFF;
        const uint32_t out = b | g << 8 | r << 16 | 0xFF000000u;
        f.write((const char*)&out, 4);
    }
}
static void Dump(const std::string& dir) {
    Snapshot s = Snap();
    s.values[0] = s.file[0] = 2.5f;
    Model m;
    m.Open(s);
    m.SetView(4);
    std::vector<uint32_t> px;
    float u, v;
    Centre(kInc(1), &u, &v);
    Paint(m, HitTest(0, u, v), px);
    WriteBmp(dir + "/hset_page0_clean.bmp", px);
    m.Click({Kind::Change, 0, 1});
    m.Click({Kind::Change, 4, -1});
    Centre(kApply, &u, &v);
    Paint(m, HitTest(0, u, v), px);
    WriteBmp(dir + "/hset_page0_dirty.bmp", px);
    m.Click({Kind::Tab, 1, 0});
    Centre(kToggle(0), &u, &v);
    Paint(m, HitTest(1, u, v), px);
    WriteBmp(dir + "/hset_page1.bmp", px);
    Model nr;
    nr.Open(Snap(false));
    Paint(nr, {}, px);
    WriteBmp(dir + "/hset_noini.bmp", px);

    // the Video page: a size picked and not applied, with the headset's numbers; the Body page measured and not
    Snapshot vs = SnapWith({{kKeyPx, 2048}, {kKeyAfr, 1}, {kKeyPairPerTick, 1}, {kKeySkyOn, 1}, {kKeyGameSky, 1}, {kKeyFogOn, 1}, {kKeyGameFog, 0}});
    Model vm;
    vm.Open(vs);
    video::Env env;
    env.now = {2048, 2048};
    env.recommended = {2496, 2688};
    env.maximum = {4096, 4096};
    vm.SetEnv(env);
    vm.Click({Kind::Tab, kPageVideo, 0});
    Paint(vm, {}, px);
    WriteBmp(dir + "/hset_page2_video_clean.bmp", px);
    {   // [autotune] on: Auto at the slider's end; then a run measuring, then its result waiting for Keep / Undo
        Model am;
        am.Open(vs);
        am.SetEnv(env);
        am.Click({Kind::Tab, kPageVideo, 0});
        AutoTune at;
        at.on = true;
        at.revision = 1;
        am.SetAuto(at);
        Paint(am, {}, px);
        WriteBmp(dir + "/hset_page2_video_auto.bmp", px);
        at.state = 2;
        at.revision = 2;
        at.title = "Auto: 90 frames/s reached (headset 90 Hz)";
        at.status = "Keep writes this to d2r_vr.ini (the old one is copied first). Undo puts everything back.";
        at.lines = {"Changed: Sky our effect -> off", "Your settings: 71 frames/s", "Tried Sky on -> off: 71 -> 90 frames/s",
                    "Tried Fog full -> light: 71 -> 74 frames/s", "Turned down Sky on -> off: 71 -> 90 frames/s", "Checked again: 90 frames/s"};
        am.SetAuto(at);
        Paint(am, {}, px);
        WriteBmp(dir + "/hset_page2_video_auto_result.bmp", px);
    }
    vm.Click({Kind::Slider, 3008, 0});
    Paint(vm, {Kind::Slider, 3008, 0}, px);
    WriteBmp(dir + "/hset_page2_video_edited.bmp", px);
    vm.Click({Kind::Preset, 7, 0});
    Centre(kInc(1, kPageVideo), &u, &v);
    Paint(vm, HitTest(kPageVideo, u, v), px);
    WriteBmp(dir + "/hset_page2_video_headset.bmp", px);
    Model vw;
    vw.Open(SnapWith({{kKeyPx, 4096}}));
    env.maximum = {2400, 2688};
    vw.SetEnv(env);
    vw.Click({Kind::Tab, kPageVideo, 0});
    Paint(vw, {}, px);
    WriteBmp(dir + "/hset_page2_video_over.bmp", px);
    Model bm;
    bm.Open(SnapWith({{kKeyUse, 1}, {kKeyVersion, 1}, {kKeyEye, 1.62}, {kKeySpan, 1.71}}));
    bm.Click({Kind::Tab, kPageBody, 0});
    Centre(kCalibrate, &u, &v);
    Paint(bm, HitTest(kPageBody, u, v), px);
    WriteBmp(dir + "/hset_page3_body_measured.bmp", px);
    Model bn;
    bn.Open(Snap());
    bn.Click({Kind::Tab, kPageBody, 0});
    Paint(bn, {}, px);
    WriteBmp(dir + "/hset_page3_body_none.bmp", px);
    // the Belt page with a change waiting, under the beam
    Model bb;
    bb.Open(Snap());
    bb.Click({Kind::Tab, kPageBelt, 0});
    bb.Click({Kind::Change, KeyAt(kPageBelt, 2), 1});
    Centre(kInc(3), &u, &v);
    Paint(bb, HitTest(kPageBelt, u, v), px);
    WriteBmp(dir + "/hset_page4_belt.bmp", px);
    // the Guide page: the measurement's offer, and the densest page (the belt, weapons, bow)
    for (int sub : {0, 4}) {
        Model gm;
        gm.open = false;
        gm.Open(Snap());
        gm.OpenGuide(sub);
        Centre(kGuideNext, &u, &v);
        Paint(gm, HitTest(kPageGuide, u, v), px);
        WriteBmp(dir + "/hset_page11_guide_" + std::to_string(sub) + ".bmp", px);
    }
    // the Melee page: his numbers (6.0 m/s, 15 cm), the speed one step up and waiting to be written
    Model mm;
    mm.Open(SnapWith({{kKeyMeleeTouch, 1}, {KeyAt(kPageMelee, 1), 6.0}, {KeyAt(kPageMelee, 2), 15.0}}));
    mm.Click({Kind::Tab, kPageMelee, 0});
    mm.Click({Kind::Change, KeyAt(kPageMelee, 1), 1});
    Centre(kInc(1), &u, &v);
    Paint(mm, HitTest(kPageMelee, u, v), px);
    WriteBmp(dir + "/hset_page8_melee.bmp", px);
    // the Left / Right pages: a made-up set of picks, one change waiting on the Left page, one line left as the file has it (Custom) on the Right
    Snapshot ks = Snap();
    const int shipped[kBindCount] = {19, 2, 3, 6, 3, 7, 1, 2, 13, 10, 9, 3};
    for (int slot = 0; slot < kBindCount; ++slot) ks.values[kKeyBindFirst + slot] = ks.file[kKeyBindFirst + slot] = (float)shipped[slot];
    ks.values[kKeyBindFirst + 7] = ks.file[kKeyBindFirst + 7] = (float)keys::CustomPick();
    ks.bind[7] = "pad:LT, pad:X";
    ks.values[kKeyDirectOn] = ks.file[kKeyDirectOn] = 1.0f;
    Model kl;
    kl.Open(ks);
    kl.Click({Kind::Tab, kPageKeysL, 0});
    kl.Click({Kind::Change, kKeyBindFirst + 5, 1});
    Centre(kInc(5), &u, &v);
    Paint(kl, HitTest(kPageKeysL, u, v), px);
    WriteBmp(dir + "/hset_page5_left.bmp", px);
    Model kr;
    kr.Open(ks);
    kr.Click({Kind::Tab, kPageKeysR, 0});
    Paint(kr, {}, px);
    WriteBmp(dir + "/hset_page6_right.bmp", px);

    // the low-life vignette's pages: as shipped, and with a few rows changed and not applied yet
    Model lm;
    lm.Open(Snap());
    lm.Click({Kind::Tab, kPageLife, 0});
    Paint(lm, {}, px);
    WriteBmp(dir + "/hset_page4_life_clean.bmp", px);
    lm.Click({Kind::Change, IndexOf(L"hud", L"low_hp_vignette"), 1});
    lm.Click({Kind::Change, IndexOf(L"hud", L"low_hp_threshold"), 1});
    lm.Click({Kind::Change, IndexOf(L"hud", L"low_hp_radius"), 1});
    Centre(kInc(2), &u, &v);
    Paint(lm, HitTest(kPageLife, u, v), px);
    WriteBmp(dir + "/hset_page4_life_edited.bmp", px);
    lm.Click({Kind::Tab, kPageLook, 0});
    lm.Click({Kind::Change, IndexOf(L"hud", L"low_hp_haptics"), 1});
    Centre(kToggle(3), &u, &v);
    Paint(lm, HitTest(kPageLook, u, v), px);
    WriteBmp(dir + "/hset_page5_look.bmp", px);

    // the HUD page: the toolbar type, the monster's bar over its head and its gap, the plate's height, the ordinary plates
    Model hm;
    hm.Open(Snap());
    hm.Click({Kind::Tab, kPageHud, 0});
    Paint(hm, {}, px);
    WriteBmp(dir + "/hset_page6_hud.bmp", px);
    // ... and the medallions' look on the game's models with their files not made: the amber line under its name
    hm.Click({Kind::Change, kKeyWristLook, 1});
    video::Env he = hm.Env();
    he.wristModels = wristlook::kUnitsMissing;
    hm.SetEnv(he);
    Paint(hm, {}, px);
    WriteBmp(dir + "/hset_page6_hud_look_not_made.bmp", px);
}

// -- 11. [turn] smooth / snap / speed ---------------------------------------------------------------------------
// The rule is shared/turn_mode.h (the camera, the panel and D2R VR Settings use it); the cases are bearstonem/d2r-pcvr's
// (steamvr/vr_settings_test.cpp, vr_settings_store_test.cpp; MIT) with this mod's one difference: an ini that says nothing about
// turning is smooth turning (its snap default is 0), as it always was here.
static std::wstring TurnText(const std::wstring& path, const wchar_t* key) { return ini::Read(path.c_str(), L"turn", key).text; }

static void TestTurn() {
    using namespace turnmode;
    CHECK(EffectiveSnapAngle(30, -1) == 30 && EffectiveSnapAngle(0, -1) == 0, "an older ini keeps its mode: snap above 0 snaps, snap 0 is smooth");
    CHECK(EffectiveSnapAngle(45, 1) == 0 && EffectiveSnapAngle(45, 0) == 45, "an explicit smooth selects the mode without losing the angle");
    CHECK(EffectiveSnapAngle(0, 0) == 30 && EffectiveSnapAngle(0, 1) == 0, "smooth off over an older snap=0: the default angle; smooth on: smooth");
    CHECK(Smooth(0.0f, -1.0f) && !Smooth(30.0f, -1.0f) && Smooth(30.0f, 1.0f) && !Smooth(0.0f, 0.0f), "the mode");
    CHECK(Smooth(0.0f, NAN) && !Smooth(30.0f, NAN), "a smooth that is not a number is a missing one");
    CHECK(SnapDegrees(NAN) == 30 && SnapDegrees(0) == 30 && SnapDegrees(-20) == 15 && SnapDegrees(7) == 15 && SnapDegrees(999) == 180 && SnapDegrees(45) == 45,
          "the snap angle's bounds are one for the camera and the panel");
    CHECK(Speed(NAN) == 120 && Speed(5) == 10 && Speed(9999) == 720 && Speed(120) == 120 && Speed(450) == 450, "the speed's bounds");

    // the panel's rows
    const int sm = kKeySmooth, sn = kKeySnap, sp = KeyOf(L"speed");
    CHECK(sm >= 0 && sn >= 0 && sp >= 0, "the three keys are in the table");
    CHECK(kDefs[sm].page == kPageOptions && kDefs[sn].page == kPageOptions && kDefs[sp].page == kPageOptions, "on the Options page");
    CHECK(IsToggle(kDefs[sm]) && kDefs[sm].def == 1.0f, "smooth turning is a toggle, on as shipped");
    CHECK(kDefs[sn].min == kSnapMin && kDefs[sn].max == kSnapMax && kDefs[sn].step == 15.0f && kDefs[sn].def == kSnapDefault, "the angle: 15 - 180 by 15, default 30");
    CHECK(kDefs[sp].max == kSpeedMax && kDefs[sp].step == 30.0f && kDefs[sp].def == kSpeedDefault && Normalize(sp, kSpeedDefault) == kSpeedDefault, "the speed: up to 720 by 30, the default on the grid");
    CHECK(RowsOn(kPageOptions) == kRowsTight && KeyAt(kPageOptions, kRowsTight - 1) == kKeyPlayers && KeyAt(kPageOptions, kRowsTight - 2) == KeyOf(L"smooth_follow"),
          "the Options page is full: its eighth row is the game's Players, the smooth camera ([camera] smooth_follow) above it");

    const std::wstring path = g_dir + L"\\turn.ini";
    const std::wstring backup = path + L".before-headset-menu";
    static const char kLegacy[] = "; keep me\r\n[turn]\r\nright_stick=1\r\nspeed=120\r\nsnap=0\r\nsign=-1\r\n[other]\r\nx=1\r\n";
    auto apply = [&](Model& m, std::initializer_list<Hit> clicks, Result* got = nullptr) {
        for (const Hit& h : clicks) m.Click(h);
        const Action a = m.Click({Kind::Apply, -1, 0});
        std::string why;
        const Result r = a.what == Do::Save ? store::SaveRequest(path.c_str(), a.request, &why) : Result::None;
        if (got) *got = r;
        return a;
    };

    // 1. an older smooth profile (no smooth key, snap=0)
    DeleteFileW(backup.c_str());
    Spit(path, kLegacy);
    Snapshot s = store::LoadSnapshot(path.c_str());
    CHECK(s.values[sm] == 1.0f && s.values[sn] == 30.0f && s.values[sp] == 120.0f, "the older smooth profile shows smooth, an angle of 30 and the speed");
    CHECK(s.file[sn] == 0.0f && s.file[sm] == 1.0f, "the file's own snap is kept apart for the conflict check");
    // 1a. into snap turning: only `smooth` is written, the old snap=0 stays, and the plugin turns 30 degrees
    Model m;
    m.Open(s);
    Result r = Result::None;
    Action a = apply(m, {{Kind::Change, sm, 1}}, &r);
    CHECK(a.request.changed == Bit(sm) && r == Result::Saved, "only the mode changed");
    CHECK(TurnText(path, L"smooth") == L"0" && TurnText(path, L"snap") == L"0", "smooth=0 is written, snap=0 stays");
    Snapshot s1 = store::LoadSnapshot(path.c_str());
    CHECK(s1.values[sm] == 0.0f && s1.values[sn] == 30.0f, "reloaded: snap turning, 30 degrees");
    CHECK(EffectiveSnapAngle(0.0f, 0.0f) == 30.0f, "an explicit off overrides the older snap=0 in the camera too");
    CHECK(Slurp(path).find("; keep me") != std::string::npos && Slurp(path).find("x=1") != std::string::npos, "comments and other keys kept");
    CHECK(Exists(backup) && Slurp(backup) == std::string(kLegacy), "the original is kept, byte for byte");

    // 1b. a new angle in an older smooth profile: smooth is written with it, the mode does not flip
    Spit(path, kLegacy);
    Snapshot s2 = store::LoadSnapshot(path.c_str());
    Model m2;
    m2.Open(s2);
    a = apply(m2, {{Kind::Change, sn, 1}}, &r);
    CHECK(a.request.changed == Bit(sn) && r == Result::Saved, "only the angle changed (smooth is added by the store)");
    CHECK(TurnText(path, L"snap") == L"45" && TurnText(path, L"smooth") == L"1", "snap=45 and smooth=1: the older profile stays smooth, explicitly");
    Snapshot s3 = store::LoadSnapshot(path.c_str());
    CHECK(s3.values[sm] == 1.0f && s3.values[sn] == 45.0f && EffectiveSnapAngle(s3.file[sn], s3.file[sm]) == 0.0f, "reloaded: still smooth, 45 waiting");

    // 2. an older snap profile (snap=45, no smooth key): the toggle round trip keeps the angle
    Spit(path, "[turn]\r\nright_stick=1\r\nspeed=120\r\nsnap=45\r\n");
    Snapshot s4 = store::LoadSnapshot(path.c_str());
    CHECK(s4.values[sm] == 0.0f && s4.values[sn] == 45.0f, "an older snap profile shows snap turning at 45");
    for (int mode = 1; mode >= 0; --mode) {
        Snapshot cur = store::LoadSnapshot(path.c_str());
        Model t;
        t.Open(cur);
        apply(t, {{Kind::Change, sm, 1}}, &r);
        const Snapshot now = store::LoadSnapshot(path.c_str());
        CHECK(r == Result::Saved && now.values[sm] == (float)mode && now.values[sn] == 45.0f, "the toggle round trip keeps the custom angle");
        CHECK(TurnText(path, L"smooth") == (mode ? L"1" : L"0") && TurnText(path, L"snap") == L"45", "in the file too");
        CHECK(EffectiveSnapAngle(now.file[sn], now.file[sm]) == (mode ? 0.0f : 45.0f), "and the camera takes the mode");
    }

    // 3. the speed, and a value outside the panel's range
    Spit(path, "[turn]\r\nright_stick=1\r\nspeed=10\r\nsmooth=1\r\nsnap=30\r\n");
    Snapshot s5 = store::LoadSnapshot(path.c_str());
    CHECK(s5.values[sp] == kDefs[sp].min && s5.file[sp] == 10.0f, "speed 10 is shown as the panel's lowest, and not changed by showing it");
    Model t5;
    t5.Open(s5);
    a = apply(t5, {{Kind::Change, sp, 1}}, &r);
    CHECK(r == Result::Saved && TurnText(path, L"speed") == L"60", "a step of 30 from the panel's lowest");
    Spit(path, "[turn]\r\nright_stick=1\r\nspeed=120\r\nsmooth=1\r\nsnap=30\r\n");
    Snapshot s6 = store::LoadSnapshot(path.c_str());
    Model t6;
    t6.Open(s6);
    apply(t6, {{Kind::Change, sp, 1}, {Kind::Change, sp, 1}, {Kind::Change, sp, -1}}, &r);
    CHECK(r == Result::Saved && TurnText(path, L"speed") == L"150" && TurnText(path, L"snap") == L"30" && TurnText(path, L"smooth") == L"1", "speed 120 + 30: only that key");

    // 4. nothing about turning in the file: smooth turning, as it always was
    Spit(path, "[other]\r\nx=1\r\n");
    Snapshot s7 = store::LoadSnapshot(path.c_str());
    CHECK(s7.values[sm] == 1.0f && s7.values[sn] == 30.0f && s7.values[sp] == 120.0f, "no turn keys: smooth, 30, 120");
    Model t7;
    t7.Open(s7);
    apply(t7, {{Kind::Change, sm, 1}}, &r);
    CHECK(r == Result::Saved && TurnText(path, L"smooth") == L"0", "and the keys are added");
    CHECK(store::LoadSnapshot(path.c_str()).values[sm] == 0.0f, "snap turning from then on");

    // 5. conflicts: a key changed outside after the panel read it
    Spit(path, "[turn]\r\nright_stick=1\r\nspeed=120\r\nsnap=45\r\n");
    Snapshot s8 = store::LoadSnapshot(path.c_str());
    Model t8;
    t8.Open(s8);
    t8.Click({Kind::Change, sn, 1});
    const Action a8 = t8.Click({Kind::Apply, -1, 0});
    Spit(path, "[turn]\r\nright_stick=1\r\nspeed=120\r\nsnap=90\r\n");
    CHECK(store::SaveRequest(path.c_str(), a8.request) == Result::Conflict, "the angle was changed outside meanwhile: a conflict");
    CHECK(TurnText(path, L"snap") == L"90" && TurnText(path, L"smooth").empty(), "and nothing was written (no smooth key either)");
    Spit(path, "[turn]\r\nright_stick=1\r\nspeed=120\r\nsnap=45\r\nsmooth=1\r\n");
    CHECK(store::SaveRequest(path.c_str(), a8.request) == Result::Conflict, "the mode was added outside meanwhile: a conflict");
    // the key still missing is no conflict (it means what the panel saw)
    Spit(path, "[turn]\r\nright_stick=1\r\nspeed=120\r\nsnap=45\r\n");
    CHECK(store::SaveRequest(path.c_str(), a8.request) == Result::Saved && TurnText(path, L"snap") == L"60" && TurnText(path, L"smooth") == L"0", "unchanged since the read: saved, the mode written with the angle");

    // 6. the page: the three rows hit on the Options page
    int found = 0;
    for (int row = 0; row < kRowsPerPage; ++row) {
        const int key = KeyAt(kPageOptions, row);
        if (key == sm || key == sn || key == sp) ++found;
    }
    CHECK(found == 3, "the three rows are on the page");
}

// -- 12. The Belt page, the live keys ----------------------------------------------------------------------------------------------
// The belt's keys are D2R VR Settings' own ([hands] belt_models_*, belt_grab_cm): the panel writes the same keys, a moment after each change
// (Def::live), where the plugin follows the ini as it does for the sliders there.
static void TestBelt() {
    CHECK(StepDecimals(0.01f) == 2 && StepDecimals(0.05f) == 2 && StepDecimals(0.5f) == 1 && StepDecimals(0.02f) == 2 && StepDecimals(0.0001f) == 4 && StepDecimals(5.0f) == 0 && StepDecimals(15.0f) == 0 && StepDecimals(1.0f) == 0, "a step's decimals");
    {   // on a grid that starts below zero a step is no float noise: the written text is the clean number
        const int across = KeyOf(L"belt_models_across");
        CHECK(Normalize(across, 0.0f + 0.01f) == 0.01f && Normalize(across, -0.3f) == -0.3f && Normalize(across, 0.3f) == 0.3f && Normalize(across, 0.004f) == 0.0f, "-0.3 + 31 * 0.01 is 0.01");
    }

    // the table
    const char* const beltKeys[6] = {"belt_models_up", "belt_models_ahead", "belt_models_across", "belt_models_turn", "belt_grab_cm", "grab_trigger"};
    CHECK(RowsOn(kPageBelt) == 6, "six rows on the Belt page");
    for (int r = 0; r < 6; ++r) {
        const int bk = KeyAt(kPageBelt, r);
        CHECK(bk >= 0 && !wcscmp(kDefs[bk].section, r == 5 ? L"belt" : L"hands") && kDefs[bk].live, "a Belt row: [hands] (the last, the two-button take, [belt]), live");
        char name[48];
        snprintf(name, sizeof name, "%ls", kDefs[bk].key);
        CHECK(!strcmp(name, beltKeys[r]), "the Belt page's keys in their order");
    }
    CHECK(kDefs[kKeyBeltOn].page == kNoPage && !kDefs[kKeyBeltOn].live && IsToggle(kDefs[kKeyBeltOn]), "belt_models: the Belt page's note, not live");
    int live = 0;
    for (int i = 0; i < kCount; ++i) live += kDefs[i].live ? 1 : 0;
    CHECK(live == 89 && kLiveMask != 0 && (kLiveMask & Bit(KeyOf(L"brightness"))) == 0 && (kLiveMask & Bit(kKeySmooth)) == 0,
          "the live keys: the World pages' 22, the belt's, the Melee tab's (the skill arming's two, quick blow and the faster attack, Direct hit's three, the swing timer and its reasons), the Body page's standing / seated and its Arm span's three (use, version, arm_span_m) and the HUD page's three of our names and its medallions' look, the F1 page's five, the F2 page's three, the F3 page's two, the Left page's Left-handed, the Map page's keep and map turning and the map mode's seven keys and the Walk page's six (its source since 2026-11-22) and the F5 page's seven - not the others");
    CHECK(kCount <= 256 && kCount > 128, "the masks are 256 bits, and the table is past 128 keys (the Quality preset's)");
    {   // the 256-bit mask: a key past 64, 128 or 192 has its own bit, sets and tests as the first ones do
        const Mask a = Bit(3), b = Bit(70), c = Bit(140), d = Bit(200), ab = a | b, all4 = a | b | c | d;
        CHECK(a != b && (ab & b) == b && (ab & a) == a && !(a & b) && static_cast<bool>(ab) && !Mask(0) && ab.Count() == 2 && (~Mask(0)).Count() == 256 &&
                  all4.Count() == 4 && (all4 & c) == c && (all4 & d) == d && !(c & d) && !Bit(-1) && !Bit(256),
              "the mask's bits: |, &, ~, ==, Count");
        CHECK(kAllKeys.Count() == kCount && !(Bit(kCount) & kAllKeys) && (kAllKeys & Bit(kCount - 1)), "every key of the table in kAllKeys, none past it");
    }
    CHECK(kDefs[KeyAt(kPageBelt, 0)].min == 0.3f && kDefs[KeyAt(kPageBelt, 4)].min == 4.0f && kDefs[KeyAt(kPageBelt, 4)].max == 30.0f && kDefs[KeyAt(kPageBelt, 4)].def == 12.0f, "the belt's ranges are D2R VR Settings'");
    CHECK(IsToggle(kDefs[KeyAt(kPageBelt, 5)]) && kDefs[KeyAt(kPageBelt, 5)].def == 0.0f && kKeyDirectOn >= 0, "the two-button take is a tick, off as the plugin has it ([belt] grab_trigger)");
    for (int i = 0; i < kCount; ++i)   // a default is on its grid (what a missing key shows is what the file means)
        CHECK(std::fabs(Normalize(i, kDefs[i].def) - kDefs[i].def) < 1e-4f, "every default is on its grid");

    // the tabs: apart, inside the atlas, every one hit
    for (int i = 0; i < kTabCount; ++i) {
        if (!TabOpen(i)) continue;
        CHECK(Inside(kTab(i)), "a tab inside the atlas");
        if (NextOpenTab(i) < kTabCount) CHECK(!Overlap(kTab(i), kTab(NextOpenTab(i))), "tabs apart");
        float u, v;
        Centre(kTab(i), &u, &v);
        CHECK((HitTest(kPageView, u, v) == Hit{Kind::Tab, TabPage(i), 0}), "every tab is hit");
    }
    for (int r = 0; r < 6; ++r) {   // minus and plus of every row of the Belt page (the tick: the whole row is one button)
        const int key = KeyAt(kPageBelt, r);
        float u, v;
        if (IsToggle(kDefs[key])) {
            Centre(kToggle(r), &u, &v);
            CHECK((HitTest(kPageBelt, u, v) == Hit{Kind::Change, key, 1}), "the tick");
            continue;
        }
        Centre(kDec(r), &u, &v);
        CHECK((HitTest(kPageBelt, u, v) == Hit{Kind::Change, key, -1}), "minus");
        Centre(kInc(r), &u, &v);
        CHECK((HitTest(kPageBelt, u, v) == Hit{Kind::Change, key, 1}), "plus");
    }

    // live: written by themselves
    {
        Snapshot s = Snap();
        Model m = OnPage(s, kPageBelt);
        const int up = KeyAt(kPageBelt, 0);
        CHECK(m.Live(1000.0).what == Do::Nothing && !m.Dirty(), "nothing changed, nothing to write");
        m.Click({Kind::Change, up, 1});
        CHECK(m.Dirty() && m.LiveOnly(), "a live change is a live-only draft");
        CHECK(m.Live(1000.0).what == Do::Nothing && m.Live(1200.0).what == Do::Nothing, "not at once: it waits for the change to settle");
        const Action a = m.Live(1000.0 + Model::kLiveSettleMs + 1.0);
        CHECK(a.what == Do::Save && a.request.changed == Bit(up) && a.request.sequence != 0, "then only that key goes");
        CHECK(m.Busy() && m.Live(5000.0).what == Do::Nothing, "one at a time");
        Snapshot ans = s;
        ans.values[up] = ans.file[up] = s.values[up] + 0.01f;
        ans.sequence = a.request.sequence;
        ans.result = Result::Saved;
        m.Observe(ans);
        CHECK(!m.Busy() && !m.Dirty() && m.result == Result::Saved, "Saved: clean");
        CHECK(m.Live(9000.0).what == Do::Nothing, "and quiet");
    }
    {   // a held button keeps changing: written at the latest kLiveMaxMs after the first change
        Snapshot s = Snap();
        Model m = OnPage(s, kPageBelt);
        const int up = KeyAt(kPageBelt, 0);
        double t = 2000.0;
        bool saved = false;
        double savedAt = 0;
        m.Click({Kind::Change, up, 1});
        for (int i = 0; i < 20 && !saved; ++i) {
            t += 110.0;
            m.Click({Kind::Change, up, 1});
            const Action a = m.Live(t);
            if (a.what == Do::Save) { saved = true; savedAt = t; CHECK(a.request.values[up] > s.values[up] + 0.015f, "it carries what was changed so far"); }
        }
        CHECK(saved && savedAt - 2110.0 <= Model::kLiveMaxMs + 120.0, "a held button is written while it is held, not only after");
    }
    {   // a non-live change waits for Apply; the live one goes alone
        Model m = OnPage(Snap(), kPageBelt);
        const int up = KeyAt(kPageBelt, 0), br = KeyOf(L"brightness");
        m.Click({Kind::Tab, kPageView, 0});
        m.Click({Kind::Change, br, 1});
        m.Click({Kind::Tab, kPageBelt, 0});
        m.Click({Kind::Change, up, 1});
        CHECK(m.Dirty() && !m.LiveOnly(), "a brightness change too: not live-only");
        m.Live(100.0);
        const Action a = m.Live(100.0 + Model::kLiveSettleMs + 1.0);
        CHECK(a.what == Do::Save && a.request.changed == Bit(up), "the live key goes, brightness is not in it");
        Snapshot ans = Snap();
        ans.values[up] = ans.file[up] = Snap().values[up] + 0.01f;
        ans.sequence = a.request.sequence;
        ans.result = Result::Saved;
        m.Observe(ans);
        CHECK(m.Dirty() && m.Edited(br) && !m.Edited(up), "brightness stays in the draft, waiting for Apply");
        CHECK(m.Click({Kind::Apply, -1, 0}).request.changed == Bit(br), "and Apply writes only that");
    }
    {   // not ready (no ini): nothing is written
        Model m;
        m.Open(Snap(false));
        m.Click({Kind::Tab, kPageBelt, 0});
        m.Click({Kind::Change, KeyAt(kPageBelt, 0), 1});
        CHECK(!m.Dirty() && m.Live(1000.0).what == Do::Nothing && m.Live(5000.0).what == Do::Nothing, "no ini, no edits, no writes");
    }
    {   // the panel of its own: a change of a live key comes out of Step as a Save by itself
        Rig r;
        r.Open();
        r.Click(1, kTab(TabOf(kPageBelt)));
        const int up = KeyAt(kPageBelt, 0);
        r.Click(1, kInc(0));
        CHECK(r.c.model.Dirty() && r.c.model.LiveOnly() && r.c.model.page == kPageBelt, "a belt change waiting in the panel of its own");
        bool saved = false;
        for (int i = 0; i < 60 && !saved; ++i) {
            const FrameOut o = r.Step();
            if (o.action.what == Do::Save) {
                saved = true;
                CHECK(o.action.request.changed == Bit(up), "only that key");
            }
        }
        CHECK(saved, "the panel of its own writes a live key by itself");
    }

    // acceleration: a held stepper on a wide range goes faster after a while; a narrow one never does
    {
        Model m = OnPage(Snap(), kPageView);
        const int wide = KeyAt(kPageView, 0), br = KeyOf(L"brightness");   // the panel distance: 75 steps
        CHECK(Wide({Kind::Change, wide, 1}) && Wide({Kind::Change, KeyAt(kPageBelt, 2), 1}) && !Wide({Kind::Change, br, 1}) && !Wide({Kind::Change, kKeySmooth, 1}) && !Wide({Kind::Tab, 1, 0}),
              "wide ranges accelerate, narrow ones and toggles do not");
        Clicker c;
        const Hit hold{Kind::Change, wide, 1};
        double t = 100.0;
        const float v0 = m.Get()[wide];
        c.Step(m, hold, true, true, true, true, 500.0f, t);   // the press: one step
        CHECK(std::fabs(m.Get()[wide] - (v0 + kDefs[wide].step)) < 1e-4f, "one step at the press");
        float last = m.Get()[wide], biggest = 0.0f;
        for (int i = 0; i < 40; ++i) {
            t += kRepeatMs;
            if (i == 0) t = 100.0 + kRepeatFirstMs;
            c.Step(m, hold, true, false, true, true, 500.0f, t);
            biggest = std::max(biggest, m.Get()[wide] - last);
            last = m.Get()[wide];
        }
        CHECK(biggest >= 4.9f * kDefs[wide].step && last <= kDefs[wide].max, "after ten repeats it goes five steps at a time");
        Clicker n;
        Model b = OnPage(Snap(), kPageView);
        const Hit nb{Kind::Change, br, 1};
        const float b0 = b.Get()[br];
        double t2 = 100.0;
        n.Step(b, nb, true, true, true, true, 500.0f, t2);
        t2 = 100.0 + kRepeatFirstMs;
        float lastB = b.Get()[br], bigB = 0.0f;
        for (int i = 0; i < 20; ++i) {
            n.Step(b, nb, true, false, true, true, 500.0f, t2);
            bigB = std::max(bigB, b.Get()[br] - lastB);
            lastB = b.Get()[br];
            t2 += kRepeatMs;
        }
        CHECK(bigB <= kDefs[br].step + 1e-4f && lastB > b0, "a narrow range keeps its step");
    }

    // the store: the belt's keys in the file
    {
        const std::wstring path = g_dir + L"\\belt.ini";
        const std::wstring backup = path + L".before-headset-menu";
        DeleteFileW(backup.c_str());
        static const char kBelt[] =
            "; keep\r\n[hands]\r\nbelt_models=1\r\nbelt_models_up=0.63\r\nbelt_models_ahead=0.14\r\nbelt_models_arc=31\r\nbelt_models_scale=0.62\r\nbelt_grab_cm=20\r\n"
            "[other]\r\nx=1\r\n";
        Spit(path, kBelt);
        const Snapshot s0 = store::LoadSnapshot(path.c_str());
        CHECK(std::fabs(s0.values[KeyAt(kPageBelt, 0)] - 0.63f) < 1e-4f && std::fabs(s0.values[KeyAt(kPageBelt, 3)]) < 1e-4f && s0.values[kKeyBeltOn] == 1.0f &&
                  std::fabs(s0.values[KeyAt(kPageBelt, 4)] - 20.0f) < 1e-4f,
              "the belt's keys and belt_models are read (a missing belt_models_turn is 0)");
        Model bm;
        bm.Open(s0);
        bm.Click({Kind::Tab, kPageBelt, 0});
        const int across = KeyAt(kPageBelt, 2), turn = KeyAt(kPageBelt, 3), grab = KeyAt(kPageBelt, 4);
        bm.Click({Kind::Change, across, 1});
        bm.Click({Kind::Change, turn, -1});
        bm.Click({Kind::Change, grab, -1});
        bm.Click({Kind::Change, grab, -1});
        bm.Live(10.0);
        const Action ba = bm.Live(10.0 + Model::kLiveSettleMs + 1.0);
        CHECK(ba.what == Do::Save && ba.request.changed == (Bit(across) | Bit(turn) | Bit(grab)), "three live keys together");
        std::string why;
        CHECK(store::SaveRequest(path.c_str(), ba.request, &why) == Result::Saved, "saved");
        CHECK(ini::Read(path.c_str(), L"hands", L"belt_models_across").text == L"0.01" && ini::Read(path.c_str(), L"hands", L"belt_models_turn").text == L"-5" &&
                  ini::Read(path.c_str(), L"hands", L"belt_grab_cm").text == L"18", "belt_models_across 0.01, belt_models_turn -5, belt_grab_cm 18");
        CHECK(ini::Read(path.c_str(), L"hands", L"belt_models_up").text == L"0.63" && ini::Read(path.c_str(), L"other", L"x").text == L"1", "the keys not touched are as they were");
        CHECK(Slurp(path).find("; keep") != std::string::npos && Exists(backup) && Slurp(backup) == std::string(kBelt), "comments kept, the original backed up");
        // the file changed outside after the panel read it: a conflict for that key
        const Snapshot s1 = store::LoadSnapshot(path.c_str());
        Model c;
        c.Open(s1);
        c.Click({Kind::Tab, kPageBelt, 0});
        c.Click({Kind::Change, KeyAt(kPageBelt, 0), 1});
        c.Live(10.0);
        const Action ca = c.Live(10.0 + Model::kLiveSettleMs + 1.0);
        WritePrivateProfileStringW(L"hands", L"belt_models_up", L"0.7", path.c_str());
        WritePrivateProfileStringW(nullptr, nullptr, nullptr, path.c_str());
        CHECK(store::SaveRequest(path.c_str(), ca.request) == Result::Conflict, "the belt's height was changed outside: a conflict");
        CHECK(TmpFiles() == 0, "no temp file left");
    }
    // the two-button take: [belt] grab_trigger, a tick of its own section, written live like the sliders
    {
        const std::wstring path = g_dir + L"\\belt_trigger.ini";
        Spit(path, "[hands]\r\nbelt_models=1\r\n[belt]\r\ngrab_nearest=1\r\n");
        const Snapshot s0 = store::LoadSnapshot(path.c_str());
        CHECK(s0.values[kKeyGrabTrigger] == 0.0f, "missing: off, as the plugin has it");
        Model tm;
        tm.Open(s0);
        tm.Click({Kind::Tab, kPageBelt, 0});
        tm.Click({Kind::Change, kKeyGrabTrigger, 1});
        CHECK(tm.Get()[kKeyGrabTrigger] == 1.0f && tm.LiveOnly(), "one click switches it on, a live change");
        tm.Live(10.0);
        const Action ta = tm.Live(10.0 + Model::kLiveSettleMs + 1.0);
        CHECK(ta.what == Do::Save && ta.request.changed == Bit(kKeyGrabTrigger), "it is written by itself, alone");
        CHECK(store::SaveRequest(path.c_str(), ta.request) == Result::Saved && ini::Read(path.c_str(), L"belt", L"grab_trigger").text == L"1" &&
                  ini::Read(path.c_str(), L"belt", L"grab_nearest").text == L"1", "grab_trigger=1 in [belt], the neighbour untouched");
        // the line under the page: without the plugin's own controls the trigger is not read
        Snapshot on = Snap();
        on.values[kKeyGrabTrigger] = on.file[kKeyGrabTrigger] = 1.0f;
        on.values[kKeyDirectOn] = on.file[kKeyDirectOn] = 0.0f;
        CHECK(std::string(StatusText(OnPage(on, kPageBelt))).find("Controls without BodyWalk") != std::string::npos, "trigger + grip with the plugin's controls off: the page says it needs them");
        on.values[kKeyDirectOn] = on.file[kKeyDirectOn] = 1.0f;
        CHECK(std::string(StatusText(OnPage(on, kPageBelt))).find("Each change applies by itself") != std::string::npos, "and with them on, the usual line");
    }

    // the Melee page's line warns while Direct hit is on (Serg, 2026-11-02: it changes the game's own logic), not while it is off
    {
        Snapshot on = Snap();
        on.values[kKeyMeleeTouch] = on.file[kKeyMeleeTouch] = 1.0f;
        CHECK(!DirectHitWarns(OnPage(on, kPageMelee)) && std::string(StatusText(OnPage(on, kPageMelee))).find("game's own logic") == std::string::npos,
              "Direct hit off: no warning");
        on.values[kKeyMeleeDirect] = on.file[kKeyMeleeDirect] = 1.0f;
        on.values[kKeyMeleeDirectClient] = on.file[kKeyMeleeDirectClient] = 2.0f;   // By the rules (Two-handed extras: no warning - TestMelee)
        CHECK(DirectHitWarns(OnPage(on, kPageMelee)) && std::string(StatusText(OnPage(on, kPageMelee))).find("game's own logic") != std::string::npos,
              "Direct hit by the rules: the page warns");
        CHECK(DirectHitWarns(OnPage(on, kPageMeleeAttack)), "on the Melee tab's Attack page too");
        CHECK(!DirectHitWarns(OnPage(on, kPageBelt)), "only on the Melee page");
        on.values[kKeyMeleeTouch] = on.file[kKeyMeleeTouch] = 0.0f;
        CHECK(!DirectHitWarns(OnPage(on, kPageMelee)), "hit by touch off: Direct hit does nothing, no warning");
    }

    // the pictures: every page painted, all different; the Belt page's line says its changes apply by themselves
    {
        std::vector<std::vector<uint32_t>> pages(kPageCount);
        for (int p = 0; p < kPageCount; ++p) {
            Model m = OnPage(Snap(), p);
            CHECK(Paint(m, {}, pages[p]) && pages[p].size() == (size_t)kW * kH, "a page painted");
        }
        for (int a = 0; a < kPageCount; ++a)
            for (int b = a + 1; b < kPageCount; ++b) CHECK(!PageShown(a, 0) || !PageShown(b, 0) || pages[a] != pages[b], "every page looks different");
        CHECK(std::string(StatusText(OnPage(Snap(), kPageBelt))).find("Each change applies by itself") != std::string::npos, "the Belt page says its changes apply by themselves");
        Snapshot off = Snap();
        off.values[kKeyBeltOn] = off.file[kKeyBeltOn] = 0.0f;
        CHECK(std::string(StatusText(OnPage(off, kPageBelt))).find("off") != std::string::npos, "and when the belt's potions are off, that they are");
    }
}

// -- 13. The Left / Right pages: key bindings -------------------------------------------------------------------------------------
// A row is a line of [direct]; its value a pick of the list D2R VR Settings shows (vr/direct_remap.h), read and written by that list's own Current /
// Choose, so the two programs cannot disagree about a line. What is tested here is the panel around it.
static int PickOf(const char* ini) {
    const auto& picks = keys::rm::Picks();
    for (size_t i = 0; i < picks.size(); ++i)
        if (!strcmp(picks[i].ini, ini)) return (int)i;
    return -1;
}
static std::string DirectText(const std::wstring& path, const wchar_t* key, bool* present = nullptr) {
    const ini::Text t = ini::Read(path.c_str(), L"direct", key);
    if (present) *present = t.present;
    return std::string(t.text.begin(), t.text.end());
}
static int KeyRow(int slot) { return kKeyBindFirst + slot; }

static void TestKeys() {
    const int nPicks = keys::PickCount();
    // the table: twelve rows on two pages, the keys the slots name
    CHECK(kBindCount == keys::kSlotCount && IsBindKey(kKeyBindFirst) && IsBindKey(kKeyBindFirst + kBindCount - 1) && !IsBindKey(kKeyBindFirst + kBindCount), "twelve binding keys in a row");
    CHECK(RowsOn(kPageKeysL) == 7 && RowsOn(kPageKeysR) == 6 && !strcmp(kPageNames[kPageKeysL], "Left") && !strcmp(kPageNames[kPageKeysR], "Right"),
          "Left: six bindings and Left-handed, Right: six bindings");
    {   // [hands] left_handed: the Left page's seventh row, under the bindings - a live toggle, F4 only, and the page still fits (rows closer)
        const int lh = IndexOf(L"hands", L"left_handed");
        CHECK(lh >= 0 && KeyAt(kPageKeysL, 6) == lh && IsToggle(kDefs[lh]) && kDefs[lh].live && !IsBindKey(lh) && kDefs[lh].def == 0.0f, "Left-handed: a live toggle, off by default");
        CHECK(F4OnlyKey(lh) && RowsOn(kPageKeysL, 2) == 6 && KeyAt(kPageKeysL, 6, 2) < 0, "Left-handed: F4 only (F1 - F3 show the six bindings)");
        CHECK(RowY(6, kPageKeysL) + RowH(kPageKeysL) <= kStatus.y, "the seventh row stands above the status line");
    }
    for (int slot = 0; slot < kBindCount; ++slot) {
        const Def& d = kDefs[KeyRow(slot)];
        const std::string want = keys::KeyOf(slot);
        char have[48];
        snprintf(have, sizeof have, "%ls", d.key);
        CHECK(want == have && !wcscmp(d.section, L"direct"), "the row's key is the list's own key for the slot");
        CHECK(d.type == DefType::Choice && !d.live && d.page == (slot < 6 ? kPageKeysL : kPageKeysR), "a Choice row, not live, on its hand's page");
        CHECK(KeyAt(d.page, slot % 6) == KeyRow(slot), "in the slot's order on the page");
    }
    CHECK(keys::KeyOf(5) == "left_menu_hold" && keys::KeyOf(10) == "right_stick_hold", "the two long presses");
    // the names: every pick of the list has a short one that fits the box, no two alike
    CHECK(nPicks > 20 && nPicks == (int)(sizeof keys::kShort / sizeof keys::kShort[0]), "a short name for every pick, and none for a pick that is not in the list");
    std::set<std::string> names;
    for (int p = 0; p < nPicks; ++p) {
        const char* s = keys::ShortName(keys::rm::Picks()[p].ini);
        CHECK(s != nullptr && strlen(s) <= 14, "a short name, fitting the value box");
        CHECK(names.insert(keys::PickName(p)).second, "no two picks called alike");
    }
    CHECK(keys::PickName(keys::CustomPick()) == "Custom (ini)" && keys::PickName(-1) == "Custom (ini)", "past the list: Custom");
    CHECK(Normalize(KeyRow(0), 2.4f) == 2.0f && Normalize(KeyRow(0), -3.0f) == 0.0f && Normalize(KeyRow(0), 999.0f) == (float)keys::CustomPick() && Normalize(KeyRow(0), NAN) == kDefs[KeyRow(0)].def, "a pick is a whole number from 0 to Custom");

    const std::wstring path = g_dir + L"\\keys.ini";
    const std::wstring backup = path + L".before-headset-menu";
    auto apply = [&](Model& m, std::initializer_list<Hit> clicks, Result* got = nullptr) {
        for (const Hit& h : clicks) m.Click(h);
        const Action a = m.Click({Kind::Apply, -1, 0});
        std::string why;
        const Result r = a.what == Do::Save ? store::SaveRequest(path.c_str(), a.request, &why) : Result::None;
        if (got) *got = r;
        return a;
    };
    const int lt = KeyRow(0), lstick = KeyRow(3), lmenu = KeyRow(4), lhold = KeyRow(5), rt = KeyRow(6), ra = KeyRow(7), rhold = KeyRow(10);

    // 1. an ini with no [direct]: every row shows what the plugin does (the list's reading of the defaults)
    DeleteFileW(backup.c_str());
    Spit(path, "; mine\r\n[openxr]\r\nlaser=1\r\n");
    Snapshot s = store::LoadSnapshot(path.c_str());
    CHECK(s.values[lt] == (float)PickOf("pad:LT") && s.values[rt] == (float)PickOf("action:attack") && s.values[ra] == (float)PickOf("action:interact"), "the triggers and A as shipped");
    CHECK(s.values[lmenu] == (float)PickOf("action:inventory") && s.values[lhold] == (float)PickOf("action:pause") && s.values[rhold] == (float)PickOf("action:skillpanel"), "the menu button, its pause menu on a long press, the wheel on the right stick's");
    CHECK(s.values[lstick] == (float)PickOf("cmd:0x25, action:map"), "the left stick: Alt, and the map on a tap");
    CHECK(s.bind[0].empty() && s.bind[5].empty(), "no line in the file: no text");
    // ... and with the plugin's two toggles off, the standard follows them
    Spit(path, "[direct]\r\npause_button=0\r\nleft_stick_map=0\r\n");
    Snapshot t = store::LoadSnapshot(path.c_str());
    CHECK(t.values[lhold] == (float)PickOf("none") && t.values[lstick] == (float)PickOf("cmd:0x25"), "pause_button=0 and left_stick_map=0: the standard is without them");

    // 2. lines: a pick of the list, Nothing, a line the list has no name for (Custom), a line the plugin would not read
    Spit(path, "[direct]\r\nleft_trigger = action:swap\r\nright_trigger=none\r\nright_a = pad:LT, pad:X\r\nright_b=banana\r\nleft_x=cmd:Show items (Alt)\r\n");
    s = store::LoadSnapshot(path.c_str());
    CHECK(s.values[lt] == (float)PickOf("action:swap") && s.values[rt] == (float)PickOf("none"), "a pick, and Nothing");
    CHECK(s.values[ra] == (float)keys::CustomPick() && s.bind[7] == "pad:LT, pad:X", "two outputs: Custom, and its text kept as the file has it");
    CHECK(s.values[KeyRow(8)] == (float)PickOf("pad:B"), "a line the plugin cannot read is the standard (as the plugin does)");
    CHECK(s.values[KeyRow(1)] == (float)PickOf("cmd:0x25"), "the game's key by its name is the same pick as by its number");

    // 3. the pages and the stepping: a click on > / < goes round the list, Custom to either end
    Model m;
    m.Open(s);
    m.Click({Kind::Tab, kPageKeysR, 0});
    CHECK(m.page == kPageKeysR && !m.Dirty(), "the Right page opens");
    m.Click({Kind::Change, rt, 1});
    CHECK(m.Get()[rt] == (float)PickOf("none") + 1.0f && m.Edited(rt) && m.Dirty() && !m.LiveOnly(), "> goes to the next pick, and waits for Apply");
    m.Click({Kind::Change, rt, -1});
    CHECK(m.Get()[rt] == (float)PickOf("none") && !m.Edited(rt), "and back");
    for (int i = 0; i < nPicks; ++i) m.Click({Kind::Change, rt, 1});
    CHECK(m.Get()[rt] == (float)PickOf("none"), "all the way round");
    m.Click({Kind::Change, ra, 1});
    CHECK(m.Get()[ra] == 0.0f, "Custom + goes to the first pick");
    m.Click({Kind::Tab, kPageKeysR, 0});
    Model m3;
    m3.Open(s);
    m3.Click({Kind::Change, ra, -1});
    CHECK(m3.Get()[ra] == (float)(nPicks - 1), "Custom - goes to the last pick");
    Model m4;
    Snapshot first = s;
    first.values[rt] = first.file[rt] = 0.0f;
    m4.Open(first);
    m4.Click({Kind::Change, rt, -1});
    CHECK(m4.Get()[rt] == (float)(nPicks - 1), "the first pick - goes to the last");

    // 4. what the rows say
    {
        Snapshot on = s;
        on.values[kKeyDirectOn] = on.file[kKeyDirectOn] = 1.0f;   // the plugin's own controls are on
        Model v;
        v.Open(on);
        v.Click({Kind::Tab, kPageKeysL, 0});
        CHECK(ChoiceLabel((int)s.values[lt]) == "Swap weapons" && ChoiceDetail(v, lt) == "[direct] left_trigger = action:swap - the second row (LT) is off", "a row: the pick's name, and the ini line under the control's name");
        v.Click({Kind::Tab, kPageKeysR, 0});
        CHECK(ChoiceLabel((int)s.values[ra]) == "Custom (ini)" && ChoiceDetail(v, ra) == "[direct] right_a = pad:LT, pad:X", "Custom: the file's own text");
        CHECK(std::string(StatusText(v)).find("Chords") != std::string::npos, "the Keys pages say what stays in the ini");
        Snapshot off = s;
        off.values[kKeyDirectOn] = off.file[kKeyDirectOn] = 0.0f;
        Model w;
        w.Open(off);
        w.Click({Kind::Tab, kPageKeysL, 0});
        CHECK(std::string(StatusText(w)).find("do nothing") != std::string::npos, "and when the plugin's own controls are off, that the buttons do nothing");
    }

    // 5. Apply: the pick's text; the standard takes the key out; Nothing is written as none; comments and other keys stay; the original is kept
    static const char kFile[] = "; keep me\r\n[openxr]\r\nlaser=1\r\n[direct]\r\nleft_trigger = action:swap\r\nright_a = pad:LT, pad:X\r\nhold_ms=500\r\n[other]\r\nx=1\r\n";
    Spit(path, kFile);
    DeleteFileW(backup.c_str());
    s = store::LoadSnapshot(path.c_str());
    const int swapPick = PickOf("action:swap");
    Model a1;
    a1.Open(s);
    Result r = Result::None;
    Action act = apply(a1, {{Kind::Tab, kPageKeysL, 0}, {Kind::Change, lt, -1}}, &r);   // Swap weapons, one back in the list
    CHECK(act.what == Do::Save && act.request.changed == Bit(lt) && r == Result::Saved, "only the one row changed");
    bool present = false;
    CHECK(DirectText(path, L"left_trigger", &present) == keys::PickIni(swapPick - 1) && present, "its text is the pick's");
    CHECK(Slurp(path).find("; keep me") != std::string::npos && Slurp(path).find("x=1") != std::string::npos && Slurp(path).find("hold_ms=500") != std::string::npos && DirectText(path, L"right_a") == "pad:LT, pad:X", "comments, other keys and a Custom line stay");
    CHECK(Exists(backup) && Slurp(backup) == std::string(kFile), "the original is kept, byte for byte");
    s = store::LoadSnapshot(path.c_str());
    CHECK(s.values[lt] == (float)(swapPick - 1), "reloaded: the pick before Swap weapons");
    // back to the standard: the key goes
    Model a2;
    a2.Open(s);
    a2.Click({Kind::Tab, kPageKeysL, 0});
    for (int i = 0; i < 40 && a2.Get()[lt] != (float)PickOf("pad:LT"); ++i) a2.Click({Kind::Change, lt, 1});
    act = apply(a2, {}, &r);
    CHECK(r == Result::Saved && !ini::Read(path.c_str(), L"direct", L"left_trigger").present, "the pick the plugin does anyway: the key goes");
    s = store::LoadSnapshot(path.c_str());
    CHECK(s.values[lt] == (float)PickOf("pad:LT") && s.bind[0].empty(), "and it reads as the standard");
    // Nothing is written as none
    Model a3;
    a3.Open(s);
    a3.Click({Kind::Tab, kPageKeysL, 0});
    for (int i = 0; i < 40 && a3.Get()[lt] != (float)PickOf("none"); ++i) a3.Click({Kind::Change, lt, 1});
    act = apply(a3, {}, &r);
    CHECK(r == Result::Saved && DirectText(path, L"left_trigger") == "none", "Nothing is written as none");
    CHECK(store::LoadSnapshot(path.c_str()).values[lt] == (float)PickOf("none"), "and it reads as Nothing");

    // 6. the pause menu on a long press follows pause_button: with it off the standard is none, and Pause menu is a line
    Spit(path, "[direct]\r\npause_button=0\r\n");
    s = store::LoadSnapshot(path.c_str());
    Model a4;
    a4.Open(s);
    a4.Click({Kind::Tab, kPageKeysL, 0});
    for (int i = 0; i < 40 && a4.Get()[lhold] != (float)PickOf("action:pause"); ++i) a4.Click({Kind::Change, lhold, 1});
    act = apply(a4, {}, &r);
    CHECK(r == Result::Saved && DirectText(path, L"left_menu_hold") == "action:pause", "pause_button=0: the long press as the pause menu is written");

    // 7. a conflict: the line was changed outside after the panel read it
    Spit(path, "[direct]\r\nleft_trigger=action:swap\r\n");
    s = store::LoadSnapshot(path.c_str());
    Model a5;
    a5.Open(s);
    a5.Click({Kind::Tab, kPageKeysL, 0});
    a5.Click({Kind::Change, lt, 1});
    Spit(path, "[direct]\r\nleft_trigger=action:map\r\n");
    const Action c5 = a5.Click({Kind::Apply, -1, 0});
    CHECK(c5.what == Do::Save && store::SaveRequest(path.c_str(), c5.request) == Result::Conflict && DirectText(path, L"left_trigger") == "action:map", "changed outside meanwhile: refused, the outside edit stays");
    // a key that is still missing is no conflict
    Spit(path, "[direct]\r\nhold_ms=500\r\n");
    s = store::LoadSnapshot(path.c_str());
    Model a6;
    a6.Open(s);
    a6.Click({Kind::Tab, kPageKeysR, 0});
    a6.Click({Kind::Change, ra, 1});
    const Action c6 = a6.Click({Kind::Apply, -1, 0});
    CHECK(c6.what == Do::Save && store::SaveRequest(path.c_str(), c6.request) == Result::Saved && DirectText(path, L"right_a", &present).size() > 0 && present, "a missing line stays missing until written: no conflict");

    // 8. every pick on every row reads back as that pick - the panel and the list agree on all of them
    int roundTrips = 0, bad = 0;
    for (int slot = 0; slot < kBindCount; ++slot)
        for (int pick = 0; pick < nPicks; ++pick) {
            Spit(path, "[direct]\r\nhold_ms=500\r\n");
            Snapshot cur = store::LoadSnapshot(path.c_str());
            Request req;
            req.base = cur.values;
            req.values = cur.values;
            req.values[KeyRow(slot)] = (float)pick;
            req.changed = Differ(cur.values[KeyRow(slot)], (float)pick) ? Bit(KeyRow(slot)) : 0;
            req.sequence = 1;
            req.bind = cur.bind;
            if (!req.changed) { ++roundTrips; continue; }
            const Result sr = store::SaveRequest(path.c_str(), req);
            const Snapshot after = store::LoadSnapshot(path.c_str());
            ++roundTrips;
            if (sr != Result::Saved || after.values[KeyRow(slot)] != (float)pick) ++bad;
        }
    CHECK(roundTrips == kBindCount * nPicks && bad == 0, "every pick of the list on every row reads back as itself");

    // 9. the buttons of the pages are hit
    for (int slot = 0; slot < kBindCount; ++slot) {
        const int page = slot < 6 ? kPageKeysL : kPageKeysR;
        float u, v;
        Centre(kDec(slot % 6, page), &u, &v);
        CHECK((HitTest(page, u, v) == Hit{Kind::Change, KeyRow(slot), -1}), "< of a binding row");
        Centre(kInc(slot % 6, page), &u, &v);
        CHECK((HitTest(page, u, v) == Hit{Kind::Change, KeyRow(slot), 1}), "> of a binding row");
    }
}

// -- 17. the HUD page: the toolbar type (bar_place + hide), the monster plate's height, the ordinary plates ---------------------------
static std::wstring HudText(const std::wstring& path, const wchar_t* key) { return ini::Read(path.c_str(), L"hud", key).text; }
static void TestHud() {
    const int place = kKeyBarPlace, hide = kKeyHide;
    const int height = IndexOf(L"hud", L"monster_height"), plates = IndexOf(L"hud", L"ordinary_mob_bars");
    CHECK(place >= 0 && hide >= 0 && height >= 0 && plates >= 0, "the four keys are in the table");
    CHECK(kDefs[place].page == kPageHud && kDefs[height].page == kPageHud && kDefs[plates].page == kPageHud && kDefs[hide].page == kNoPage,
          "three rows on the HUD page, hide has none");
    CHECK(RowsOn(kPageHud) == 8 && !std::strcmp(kPageNames[kPageHud], "HUD"), "the page (the medallions' look, Allies shown and our names' three too)");
    // [hud] wrist_look (Serg, 2026-11-13: "the in-game overlay must have the selector too"): the medallions' look, a stepper with names round the
    // three in D2R VR Settings' order, live, F4 only; the eighth row - the page's rows closest, all above the status line
    {
        const int k = kKeyWristLook;
        CHECK(k >= 0 && kDefs[k].page == kPageHud && !IsToggle(kDefs[k]) && kDefs[k].min == 0.0f && kDefs[k].max == 2.0f && kDefs[k].step == 1.0f && kDefs[k].def == 0.0f &&
                  kDefs[k].live, "Medallions: look - a stepper 0 - 2 on the HUD page, the mod's glass balls by default, live");
        CHECK(KeyAt(kPageHud, 1) == k && KeyAt(kPageHud, 0) == kKeyBarPlace, "right under the toolbar type");
        CHECK(F4OnlyKey(k) && !KeyShown(k, 1) && !KeyShown(k, 3) && KeyShown(k, 4) && RowsOn(kPageHud, 1) == 1, "F4 only (F1 - F3 keep the toolbar type alone)");
        Values v{};
        v[k] = 0.0f;
        CHECK(ValueName(v, k) && !std::strcmp(ValueName(v, k), "Glass balls"), "its names: 0");
        v[k] = 1.0f;
        CHECK(ValueName(v, k) && !std::strcmp(ValueName(v, k), "Game's globes"), "1");
        v[k] = 2.0f;
        CHECK(ValueName(v, k) && !std::strcmp(ValueName(v, k), "Game's models"), "2");
        CHECK(TightRows(kPageHud) && CloseRows(kPageHud) && RowStep(kPageHud) == kTightRowStep && RowY(7, kPageHud) + kTightRowStep - 5 <= kStatus.y, "eight rows, the last above the status line");
        for (int r = 0; r < kRowsTight; ++r) {
            CHECK(Inside(kDec(r, kPageHud)) && Inside(kInc(r, kPageHud)) && Inside(kVal(r, kPageHud)) && Inside(kToggle(r, kPageHud)), "a tight row inside the atlas");
            if (r + 1 < kRowsTight) CHECK(!Overlap(kToggle(r, kPageHud), kToggle(r + 1, kPageHud)) && !Overlap(RowDetailRect(r, kPageHud), RowLabel(r + 1, kPageHud)),
                                          "tight rows apart, a name clear of the line above it");
        }
        CHECK(!TightRows(kPageMelee) && !TightRows(kPageVideo) && !TightRows(kPageWorld), "no other page is tight but Options (its eight rows, TestPlayers)");
        // a click steps round Settings' order (the mod's, the game's models, the game's globes) and is written by itself
        const std::wstring path = g_dir + L"\\wristlook.ini";
        Spit(path, "[hud]\r\nhide=1\r\nbar_place=5\r\n[other]\r\nx=1\r\n");
        Model m;
        m.Open(store::LoadSnapshot(path.c_str()));
        m.Click({Kind::Tab, kPageHud, 0});
        const auto at = [](const Rect& r) { return HitTest(kPageHud, ((float)r.x + 4.0f) / (float)kW, ((float)r.y + 4.0f) / (float)kH, 4); };
        CHECK(at(kInc(1, kPageHud)).kind == Kind::Change && at(kInc(1, kPageHud)).index == k,
              "its + is the second row's");
        CHECK(at(kInc(7, kPageHud)).index == IndexOf(L"hud", L"names_own_alpha"), "the eighth row is reached");
        m.Click({Kind::Change, k, 1});
        CHECK(m.Get()[k] == 2.0f, "one step on from the mod's: the game's models");
        m.Click({Kind::Change, k, 1});
        CHECK(m.Get()[k] == 1.0f, "then the game's globes");
        m.Click({Kind::Change, k, 1});
        CHECK(m.Get()[k] == 0.0f, "and round to the mod's");
        m.Click({Kind::Change, k, -1});
        CHECK(m.Get()[k] == 1.0f, "a step back from the mod's: the globes");
        m.Click({Kind::Change, k, -1});
        CHECK(m.Get()[k] == 2.0f, "then the game's models");
        // the line under its name: the game's models picked and not made says so, in amber; another toolbar type says the look is not seen
        const auto line = [&](const Model& mm, Role* role) {
            const Scene sc = Compose(mm, {});
            for (const Item& it : sc)
                if (it.type == Item::Type::Text && it.r.x == RowDetailRect(1, kPageHud).x && it.r.y == RowDetailRect(1, kPageHud).y) { *role = it.colour; return it.text; }
            return std::string("(none)");
        };
        Role role = Role::Back;
        CHECK(line(m, &role) == kDefs[k].detail && role == Role::Quiet, "the game's models, not asked yet: its own line");
        video::Env e = m.Env();
        e.wristModels = wristlook::kUnitsMissing;
        const uint64_t r0 = m.revision;
        m.SetEnv(e);
        CHECK(m.revision != r0 && line(m, &role).find("Not made yet") == 0 && role == Role::Warn, "not made: said, in amber, and the panel repaints");
        e.wristModels = wristlook::kUnitsLoaded;
        m.SetEnv(e);
        CHECK(line(m, &role) == kDefs[k].detail && role == Role::Quiet, "made: its own line");
        e.wristModels = wristlook::kUnitsMissing;
        m.SetEnv(e);
        m.Click({Kind::Change, k, 1});   // (the globes)
        CHECK(line(m, &role) == kDefs[k].detail && role == Role::Quiet, "another look: nothing to say");
        m.Click({Kind::Change, k, -1});
        m.Click({Kind::Change, kKeyBarPlace, 1});   // (the chest)
        CHECK(line(m, &role).find("toolbar type Wrists") != std::string::npos && role == Role::Quiet, "another toolbar type: the look is not seen");
    }
    // [hud] allies_place (Serg, test 0.205.6: "a selector, one of the 3"): one stepper row with names, F4 only; the three ticks are gone from the table
    {
        const int k = kKeyAlliesPlace;
        CHECK(k >= 0 && kDefs[k].page == kPageHud && !IsToggle(kDefs[k]) && kDefs[k].min == 0.0f && kDefs[k].max == 2.0f && kDefs[k].step == 1.0f && kDefs[k].def == 0.0f,
              "Allies shown: a stepper 0 - 2 on the HUD page, the game's row by default");
        CHECK(F4OnlyKey(k) && !KeyShown(k, 1) && KeyShown(k, 4), "Allies shown: F4 only");
        CHECK(IndexOf(L"hud", L"ally_portraits") < 0 && IndexOf(L"hud", L"allies_game_hide") < 0 && IndexOf(L"hud", L"wrist_status_companions") < 0, "the three old ticks: no row");
        Values v{};
        v[k] = 0.0f;
        CHECK(ValueName(v, k) && !std::strcmp(ValueName(v, k), "At the top"), "its names: 0");
        v[k] = 1.0f;
        CHECK(ValueName(v, k) && !std::strcmp(ValueName(v, k), "Under the map"), "1");
        v[k] = 2.0f;
        CHECK(ValueName(v, k) && !std::strcmp(ValueName(v, k), "On the wrist"), "2");
    }
    {
        const int ns = IndexOf(L"hud", L"names_own_size_pct"), nf = IndexOf(L"hud", L"names_own_far_pct"), na = IndexOf(L"hud", L"names_own_alpha");
        CHECK(ns >= 0 && nf >= 0 && na >= 0 && kDefs[ns].live && kDefs[nf].live && kDefs[na].live && kDefs[ns].def == 100.0f && kDefs[nf].def == 60.0f &&
                  kDefs[na].def == 0.0f && F4OnlyKey(ns) && F4OnlyKey(nf) && F4OnlyKey(na),
              "our names' three rows: live, D2R VR Settings' defaults (100 %, 60 %, no backdrop), F4 only");
    }
    // The bar hung in the room is for D2R VR Settings only (Serg, 2026-10-17: it is not wanted in the headset): no row, no key of the panel's at all
    CHECK(IndexOf(L"hud", L"monster_over_head") < 0 && IndexOf(L"hud", L"monster_bar_room") < 0 && IndexOf(L"hud", L"monster_bar_gap_cm") < 0, "the plate over the head's tick and gap (and the room bar's) are not in the headset's table");
    bool barKey = false;
    for (int k = 0; k < kCount; ++k) if (std::wstring(kDefs[k].key).find(L"monster_bar") != std::wstring::npos || std::wstring(kDefs[k].key).find(L"monster_over") != std::wstring::npos) barKey = true;
    CHECK(!barKey, "no key of the bar in the room anywhere in the table");
    CHECK(kDefs[place].min == 0.0f && kDefs[place].max == 5.0f && kDefs[hide].min == 0.0f && kDefs[hide].max == 2.0f, "the plugin's ranges for bar_place and hide");
    CHECK(kDefs[height].min == -60.0f && kDefs[height].max == 40.0f && IsToggle(kDefs[plates]), "the plate's height as the plugin clamps it; the plates are a tick");
    CHECK(Inside(kTab(TabOf(kPageHud))) && !Overlap(kTab(TabOf(kPageVideo)), kTab(TabOf(kPageHud))) && !Overlap(kTab(TabOf(kPageBody)), kTab(TabOf(kPageHud))), "its tab is inside the atlas, apart");

    const std::wstring path = g_dir + L"\\hud.ini";
    auto apply = [&](Model& m, std::initializer_list<Hit> clicks, Action* got = nullptr) {
        for (const Hit& h : clicks) m.Click(h);
        const Action a = m.Click({Kind::Apply, -1, 0});
        if (got) *got = a;
        return a.what == Do::Save ? store::SaveRequest(path.c_str(), a.request) : Result::None;
    };
    const Hit more{Kind::Change, place, 1}, less{Kind::Change, place, -1};

    // 1. the shipped values: wrists
    Spit(path, "[hud]\r\nhide=1\r\nbar_place=5\r\n[other]\r\nx=1\r\n");
    Snapshot s = store::LoadSnapshot(path.c_str());
    CHECK(s.values[hide] == 1.0f && s.values[place] == 5.0f && !std::strcmp(ValueName(s.values, place), "Wrists"), "hide 1, bar_place 5 reads as Wrists");
    CHECK(ValueName(s.values, height) == nullptr && ValueName(s.values, plates) == nullptr, "only the toolbar's row is a name");
    Model m;
    m.Open(s);
    m.Click({Kind::Tab, kPageHud, 0});
    // 1a. one step on: the chest; only bar_place is written (hide is 1 already)
    Action a;
    Result r = Result::None;
    m.Open(store::LoadSnapshot(path.c_str()));
    r = apply(m, {more}, &a);
    CHECK(a.request.changed == Bit(place) && r == Result::Saved, "Wrists to Chest, low writes bar_place alone");
    CHECK(HudText(path, L"bar_place") == L"4" && HudText(path, L"hide") == L"1", "bar_place=4, hide stays 1");
    CHECK(Slurp(path).find("x=1") != std::string::npos, "the other section is kept");
    CHECK(!std::strcmp(ValueName(store::LoadSnapshot(path.c_str()).values, place), "Chest, low"), "reloaded as Chest, low");

    // 2. an ini with hide 0 (the toolbar in the picture, whatever bar_place says): the row says so, and a place takes it out
    Spit(path, "[hud]\r\nhide=0\r\nbar_place=5\r\n");
    Snapshot s2 = store::LoadSnapshot(path.c_str());
    CHECK(!std::strcmp(ValueName(s2.values, place), "In the picture"), "hide 0 reads as In the picture, though bar_place is 5");
    Model m2;
    m2.Open(s2);
    m2.Click(more);
    CHECK(!m2.Dirty() && m2.Get()[hide] == 0.0f, "past the last type nothing moves");
    m2.Click(less);
    CHECK(m2.Dirty() && m2.Get()[hide] == 1.0f && m2.Get()[place] == 0.0f && m2.Edited(place), "one step back: Not shown, the toolbar cut out (hide 1)");
    r = apply(m2, {less, less, less, less, less, less}, &a);   // Right forearm, Left forearm, Low in front, Chest, Wrists, then the first
    CHECK(m2.Get()[hide] == 1.0f && m2.Get()[place] == 5.0f && r == Result::Saved, "back to the first type: Wrists");
    CHECK(HudText(path, L"hide") == L"1" && HudText(path, L"bar_place") == L"5", "hide=1 written with it: a place always works");
    CHECK(a.request.changed == Bit(hide), "(bar_place was 5 in the file already: only hide changed)");

    // 3. into the picture: hide goes to 0, bar_place stays as it was
    Spit(path, "[hud]\r\nhide=2\r\nbar_place=3\r\n");
    Snapshot s3 = store::LoadSnapshot(path.c_str());
    Model m3;
    m3.Open(s3);
    CHECK(!std::strcmp(ValueName(m3.Get(), place), "Low in front") && m3.Get()[hide] == 2.0f, "hide 2, bar_place 3: Low in front");
    r = apply(m3, {more, more, more, more}, &a);   // Left forearm, Right forearm, Not shown, In the picture
    CHECK(m3.Get()[hide] == 0.0f && !std::strcmp(ValueName(m3.Get(), place), "In the picture") && r == Result::Saved, "four steps on: In the picture");
    CHECK(HudText(path, L"hide") == L"0", "hide=0 written");

    // 4. a step past the end is no edit; a held trigger repeats the toolbar's stepper too
    Model m4;
    m4.Open(store::LoadSnapshot(path.c_str()));
    m4.Click(more);
    CHECK(!m4.Dirty(), "a step past the end is no edit");
    CHECK(Repeats(more), "the toolbar stepper repeats under a held trigger");

    // 5. the plate's height: steps of 5, written as a signed number; the ordinary plates: a tick
    Spit(path, "[hud]\r\nhide=1\r\nbar_place=5\r\n");
    Model m5;
    m5.Open(store::LoadSnapshot(path.c_str()));
    CHECK(m5.Get()[height] == 0.0f && m5.Get()[plates] == 0.0f, "no keys: height 0, plates shown");
    r = apply(m5, {{Kind::Change, height, -1}, {Kind::Change, height, -1}, {Kind::Change, plates, 1}}, &a);
    CHECK(r == Result::Saved && a.request.changed == (Bit(height) | Bit(plates)), "two keys changed");
    CHECK(HudText(path, L"monster_height") == L"-10" && HudText(path, L"ordinary_mob_bars") == L"1" && HudText(path, L"hide") == L"1", "monster_height=-10, ordinary_mob_bars=1, the rest as it was");
    Model m6;
    m6.Open(store::LoadSnapshot(path.c_str()));
    for (int i = 0; i < 40; ++i) m6.Click({Kind::Change, height, -1});
    CHECK(m6.Get()[height] == -60.0f, "the height stops at -60");
    for (int i = 0; i < 40; ++i) m6.Click({Kind::Change, height, 1});
    CHECK(m6.Get()[height] == 40.0f, "and at 40");

    // 5a. the bar in the room is D2R VR Settings' own: an Apply of the panel leaves its keys in the file as they are
    Spit(path, "[hud]\r\nhide=1\r\nbar_place=5\r\nmonster_over_head=1\r\nmonster_bar_gap_cm=60\r\n");
    Model m7;
    m7.Open(store::LoadSnapshot(path.c_str()));
    r = apply(m7, {{Kind::Change, plates, 1}}, &a);
    CHECK(r == Result::Saved && a.request.changed == Bit(plates), "only the ordinary-plates tick changed");
    CHECK(HudText(path, L"ordinary_mob_bars") == L"1" && HudText(path, L"monster_over_head") == L"1" && HudText(path, L"monster_bar_gap_cm") == L"60",
          "monster_over_head and its gap are as D2R VR Settings left them");

    // 6. the page paints, with the toolbar's name in the value box
    std::vector<uint32_t> hud, other;
    Model pm;
    pm.Open(store::LoadSnapshot(path.c_str()));
    pm.Click({Kind::Tab, kPageHud, 0});
    CHECK(Paint(pm, {}, hud), "the HUD page paints");
    pm.Click({Kind::Tab, kPageOptions, 0});
    Paint(pm, {}, other);
    CHECK(hud != other, "and differs from another page");
    pm.Click({Kind::Tab, kPageHud, 0});
    bool named = false;
    for (const Item& it : Compose(pm, {}, {})) if (it.type == Item::Type::Text && it.text == "Wrists") named = true;
    CHECK(named, "the scene has the type's name in the value box");
    pm.Click(more);
    bool moved = false;
    for (const Item& it : Compose(pm, {}, {})) if (it.type == Item::Type::Text && it.text == "Chest, low") moved = true;
    CHECK(moved, "and the next name after a step");
}

// -- 12. the low-life vignette's two pages ([hud] low_hp_*, vr/low_hp.h) ---------------------------------------------
// The rows are the plugin's keys in the ini's units; what a button can reach must be what the plugin takes as it is, and the writes must
// be the same keys D2R VR Settings edits.
struct LowKey {
    const wchar_t* key;
    float scale;                  // the ini's unit -> the plugin's (percent -> a fraction)
    float lowhp::Config::*field;
};
static bool NearF(float a, float b, float e = 1e-5f) { return std::fabs(a - b) <= e; }

static void TestLowLife() {
    using lowhp::Config;
    const Config d;
    const LowKey keys[] = {
        {L"low_hp_threshold", 0.01f, &Config::threshold},
        {L"low_hp_intensity_start", 1.0f, &Config::intensityStart},
        {L"low_hp_intensity_end", 1.0f, &Config::intensityEnd},
        {L"low_hp_saturation", 1.0f, &Config::saturation},
        {L"low_hp_radius", 0.01f, &Config::radius},
        {L"low_hp_softness", 1.0f, &Config::softness},
        {L"low_hp_roundness", 1.0f, &Config::roundness},
        {L"low_hp_haptics_strength", 1.0f, &Config::hapticsStrength},
    };
    for (const LowKey& k : keys) {
        const int i = IndexOf(L"hud", k.key);
        CHECK(i >= 0, "the key has a row");
        if (i < 0) continue;
        const Def& def = kDefs[i];
        CHECK(!IsToggle(def) && (kDefs[i].page == kPageLife || kDefs[i].page == kPageLook), "a stepper on one of the two pages");
        CHECK(NearF(def.def * k.scale, d.*(k.field)), "the row's default is the plugin's");
        // the ends of the row are the ends the plugin clamps to, and every place a button can reach is taken as it is
        Config lo, hi;
        lo.*(k.field) = (def.min - 0.5f * def.step) * k.scale;
        hi.*(k.field) = (def.max + 0.5f * def.step) * k.scale;
        CHECK(NearF(lowhp::Sanitized(lo).*(k.field), def.min * k.scale), "the row's lowest is the plugin's lowest");
        CHECK(NearF(lowhp::Sanitized(hi).*(k.field), def.max * k.scale), "the row's highest is the plugin's highest");
        bool taken = true, grid = true;
        const int n = (int)std::lround((def.max - def.min) / def.step);
        for (int s = 0; s <= n; ++s) {
            const float v = Normalize(i, def.min + (float)s * def.step);
            grid = grid && NearF(v, def.min + (float)s * def.step, 1e-4f);
            Config c;
            c.*(k.field) = v * k.scale;
            taken = taken && NearF(lowhp::Sanitized(c).*(k.field), v * k.scale);
        }
        CHECK(grid && taken, "every step is on the grid and is a value the plugin keeps as it is");
        CHECK(std::strlen(def.label) <= 30 && std::strlen(def.detail) <= 52, "the texts fit the row");
    }
    // the three ticks: off as shipped, like the plugin
    for (const wchar_t* key : {L"low_hp_vignette", L"low_hp_gentle", L"low_hp_haptics"}) {
        const int i = IndexOf(L"hud", key);
        CHECK(i >= 0 && IsToggle(kDefs[i]) && kDefs[i].def == 0.0f && !d.on && !d.gentle && !d.haptics, "a tick, off as the plugin has it");
        CHECK(i >= 0 && std::strlen(kDefs[i].label) <= 30 && std::strlen(kDefs[i].detail) <= 52, "the tick's texts fit the row");
    }
    CHECK(kDefs[KeyAt(kPageLife, 0)].key == std::wstring(L"low_hp_vignette"), "the first row of the Life page is the tick that switches it on");
    CHECK(RowsOn(kPageLife) == 6 && RowsOn(kPageLook) == 5, "six rows on Life, five on Look: all eleven keys");
    CHECK(!std::strcmp(kPageNames[kPageLife], "Life") && !std::strcmp(kPageNames[kPageLook], "Look") && !std::strcmp(kPageNames[kPageHud], "HUD") && PageCount() == 28, "the tabs");
    CHECK(IsLifePage(kPageLife) && IsLifePage(kPageLook) && !IsLifePage(kPageView) && !IsLifePage(kPageOptions) && !IsLifePage(kPageVideo) && !IsLifePage(kPageBody) &&
              !IsLifePage(-1) && !IsLifePage(99),
          "only those two pages ask for the preview");
    CHECK(kCount <= 64 * Mask::kWords, "all the keys have a bit in the change mask");

    // the tab strip: six tabs under the title, each a tab, none off the sheet
    for (int i = 0; i < kTabCount; ++i) {
        if (!TabOpen(i)) continue;
        float u, v;
        Centre(kTab(i), &u, &v);
        CHECK((HitTest(0, u, v) == Hit{Kind::Tab, TabPage(i), 0}) && Inside(kTab(i)), "a tab of the six");
    }

    // the pages' pictures say what the rows are
    {
        Model m;
        m.Open(Snap());
        m.Click({Kind::Tab, kPageLife, 0});
        const Scene sc = Compose(m, {});
        auto has = [&](const char* t) { for (const Item& it : sc) if (it.text == t) return true; return false; };
        CHECK(has("Low life: red vignette") && has("Off") && has("Comes on under") && has("30%") && has("0.25") && has("0.85") && has("0.80") && has("40%") && has("Life") && has("Look"),
              "the Life page shows its rows and the tabs");
        m.Click({Kind::Tab, kPageLook, 0});
        const Scene sl = Compose(m, {});
        auto hasL = [&](const char* t) { for (const Item& it : sl) if (it.text == t) return true; return false; };
        CHECK(hasL("Soft edge") && hasL("Shape") && hasL("Gentle") && hasL("Pulse strength") && hasL("0.80") && hasL("2.50") && hasL("1.0"), "the Look page shows its rows");
    }

    // the draft as the plugin's settings (the preview): the defaults are the plugin's, an edit shows before any Apply
    {
        const lowhp::Config dc = LifeConfig(Defaults());
        CHECK(!dc.on && NearF(dc.threshold, d.threshold) && NearF(dc.intensityStart, d.intensityStart) && NearF(dc.intensityEnd, d.intensityEnd) && NearF(dc.saturation, d.saturation) &&
                  NearF(dc.radius, d.radius) && NearF(dc.softness, d.softness) && NearF(dc.roundness, d.roundness) && !dc.gentle && !dc.haptics && NearF(dc.hapticsStrength, d.hapticsStrength),
              "the defaults of the rows are the plugin's settings, off");
        Model pm;
        pm.Open(Snap());
        pm.Click({Kind::Tab, kPageLife, 0});
        pm.Click({Kind::Change, IndexOf(L"hud", L"low_hp_vignette"), 1});
        pm.Click({Kind::Change, IndexOf(L"hud", L"low_hp_threshold"), 1});
        pm.Click({Kind::Change, IndexOf(L"hud", L"low_hp_radius"), -1});
        pm.Click({Kind::Tab, kPageLook, 0});
        pm.Click({Kind::Change, IndexOf(L"hud", L"low_hp_gentle"), 1});
        pm.Click({Kind::Change, IndexOf(L"hud", L"low_hp_haptics_strength"), 1});
        const lowhp::Config pc = LifeConfig(pm.Get());
        CHECK(pc.on && pc.gentle && NearF(pc.threshold, 0.35f) && NearF(pc.radius, 0.35f) && NearF(pc.hapticsStrength, 1.1f) && pm.Dirty(),
              "an edit is in the preview's settings at once, in the plugin's units, before it is applied");
        Snapshot odd = Snap();   // a hand-edited file out of range: the preview takes what the plugin would
        odd.values[IndexOf(L"hud", L"low_hp_radius")] = 500.0f;
        const lowhp::Config oc = LifeConfig(odd.values);
        CHECK(oc.radius <= lowhp::kRadiusMax + 1e-6f, "out of range is clamped like the plugin's");
    }

    // a change of a few rows, Apply, and the ini has the same keys D2R VR Settings edits, the rest untouched
    const std::wstring path = g_dir + L"\\lowlife.ini";
    const std::wstring backup = path + L".before-headset-menu";
    DeleteFileW(backup.c_str());
    static const char kHud[] = "; keep me\r\n[hud]\r\nmap=1\r\nlow_hp_threshold=30\r\nlow_hp_intensity_end=0.85\r\n[other]\r\nx=1\r\n";
    Spit(path, kHud);
    Snapshot s = store::LoadSnapshot(path.c_str());
    CHECK(s.ready && NearF(s.values[IndexOf(L"hud", L"low_hp_threshold")], 30.0f) && NearF(s.values[IndexOf(L"hud", L"low_hp_radius")], 40.0f), "the file's values are read, a missing key is the default");
    Model m;
    m.Open(s);
    m.Click({Kind::Tab, kPageLife, 0});
    const int kVig = IndexOf(L"hud", L"low_hp_vignette"), kThr = IndexOf(L"hud", L"low_hp_threshold"), kEnd = IndexOf(L"hud", L"low_hp_intensity_end"),
              kRad = IndexOf(L"hud", L"low_hp_radius"), kSat = IndexOf(L"hud", L"low_hp_saturation");
    m.Click({Kind::Change, kVig, 1});
    m.Click({Kind::Change, kThr, 1});
    m.Click({Kind::Change, kThr, 1});
    m.Click({Kind::Change, kEnd, -1});
    m.Click({Kind::Change, kRad, 1});
    CHECK(m.Dirty() && m.Get()[kVig] == 1.0f && NearF(m.Get()[kThr], 40.0f) && NearF(m.Get()[kEnd], 0.8f) && NearF(m.Get()[kRad], 45.0f) && m.Edited(kThr) && !m.Edited(kSat), "the draft");
    Action a = m.Click({Kind::Apply, -1, 0});
    CHECK(a.what == Do::Save && a.request.changed == (Bit(kVig) | Bit(kThr) | Bit(kEnd) | Bit(kRad)), "Apply writes the four keys that changed");
    std::string why;
    CHECK(store::SaveRequest(path.c_str(), a.request, &why) == Result::Saved, "saved");
    CHECK(HudText(path, L"low_hp_vignette") == L"1" && HudText(path, L"low_hp_threshold") == L"40" && HudText(path, L"low_hp_intensity_end") == L"0.8" && HudText(path, L"low_hp_radius") == L"45",
          "the keys of D2R VR Settings: [hud] low_hp_vignette, low_hp_threshold, low_hp_intensity_end, low_hp_radius");
    const std::string after = Slurp(path);
    CHECK(after.find("; keep me") != std::string::npos && after.find("map=1") != std::string::npos && after.find("x=1") != std::string::npos && after.find("low_hp_saturation") == std::string::npos,
          "the comment and the other keys stay; a key not changed is not written");
    // the Look page: the beat in the controllers and its strength, after the panel took the answer
    Snapshot ans = store::LoadSnapshot(path.c_str());
    ans.sequence = a.request.sequence;
    ans.result = Result::Saved;
    m.Observe(ans);
    CHECK(!m.Dirty(), "the panel took the answer");
    m.Click({Kind::Tab, kPageLook, 0});
    const int kHap = IndexOf(L"hud", L"low_hp_haptics"), kHs = IndexOf(L"hud", L"low_hp_haptics_strength"), kGen = IndexOf(L"hud", L"low_hp_gentle");
    m.Click({Kind::Change, kHap, 1});
    m.Click({Kind::Change, kHs, 1});
    m.Click({Kind::Change, kGen, 1});
    m.Click({Kind::Change, kGen, 1});   // (toggled twice: back as it was)
    Action b = m.Click({Kind::Apply, -1, 0});
    CHECK(b.what == Do::Save && b.request.changed == (Bit(kHap) | Bit(kHs)), "the Look page: two keys");
    CHECK(store::SaveRequest(path.c_str(), b.request, &why) == Result::Saved && HudText(path, L"low_hp_haptics") == L"1" && HudText(path, L"low_hp_haptics_strength") == L"1.1", "and they are in the file");
    // D2R VR Settings changed a key after the panel read it: a conflict, nothing written
    Snapshot s2 = store::LoadSnapshot(path.c_str());
    Model c;
    c.Open(s2);
    c.Click({Kind::Tab, kPageLife, 0});
    c.Click({Kind::Change, kThr, 1});
    Action ca = c.Click({Kind::Apply, -1, 0});
    std::string edited = Slurp(path);
    edited.replace(edited.find("low_hp_threshold=40"), 19, "low_hp_threshold=33");
    Spit(path, edited);
    CHECK(store::SaveRequest(path.c_str(), ca.request, &why) == Result::Conflict && Slurp(path) == edited, "the desktop slider moved the key meanwhile: a conflict, nothing written");
    // through the ini's thread
    const std::wstring tpath = g_dir + L"\\lowlife_thread.ini";
    Spit(tpath, kHud);
    store::Start(tpath.c_str());
    Snapshot ts = store::Read();
    Model tm;
    tm.Open(ts);
    tm.Click({Kind::Tab, kPageLook, 0});
    tm.Click({Kind::Change, IndexOf(L"hud", L"low_hp_roundness"), 1});
    Action ta = tm.Click({Kind::Apply, -1, 0});
    CHECK(ta.what == Do::Save && store::Submit(ta.request), "the thread takes the request (the values are on their grids)");
    Snapshot got;
    for (int i = 0; i < 80; ++i) {
        got = store::Read();
        if (got.sequence == ta.request.sequence && got.result != Result::Saving) break;
        Sleep(50);
    }
    CHECK(got.result == Result::Saved && NearF(got.values[IndexOf(L"hud", L"low_hp_roundness")], 2.75f) && HudText(tpath, L"low_hp_roundness") == L"2.75", "and saves it");
    store::Stop();
    store::Join(3000);
}

// -- 13. the low-life pages' "Preview 5 s" button -------------------------------------------------------------------------
static void TestPreviewButton() {
    CHECK(RowsOn(kPageLook) <= kRowsPerPage && RowsOn(kPageLife) <= kRowsPerPage, "the button is in the bottom bar: no table row is lost");
    CHECK(Inside(kPreviewBtn) && !Overlap(kPreviewBtn, kStatus) && !Overlap(kPreviewBtn, kApply) && !Overlap(kPreviewBtn, kClose) && !Overlap(kPreviewBtn, kRecentre) &&
              kPreviewBtn.y == kClose.y && kPreviewBtn.h == kClose.h && kPreviewBtn.x > kRecentre.x + kRecentre.w && kPreviewBtn.x + kPreviewBtn.w < kClose.x,
          "in the bottom bar between Recentre and Close, clear of the others");
    bool rowsClear = true;
    for (int r = 0; r < kRowsPerPage; ++r) rowsClear = rowsClear && !Overlap(kPreviewBtn, kToggle(r)) && !Overlap(kPreviewBtn, kInc(r)) && !Overlap(kPreviewBtn, kDec(r));
    CHECK(rowsClear, "and clear of every row");
    float u, v;
    Centre(kPreviewBtn, &u, &v);
    for (int p = 0; p < PageCount(); ++p) CHECK((HitTest(p, u, v) == Hit{Kind::Preview, -1, 0}) == IsLifePage(p), "the button is on the two low-life pages and nowhere else");
    // the model: an action for the plugin - nothing of the draft, the ini or the result changes, and no ini is needed
    Model o;
    o.Open(Snap());
    for (int page : {kPageLife, kPageLook}) {
        CHECK(o.Click({Kind::Tab, page, 0}).what == Do::Nothing && o.page == page && !o.Dirty(), "opening a page does nothing at all");
        const Action a = o.Click({Kind::Preview, -1, 0});
        CHECK(a.what == Do::Preview && a.request.changed == 0 && !o.Dirty() && o.result == Result::None, "the button is an action and touches nothing");
        CHECK(o.Click({Kind::Preview, -1, 0}).what == Do::Preview, "and again: a second press is a second action");
    }
    o.Click({Kind::Tab, kPageOptions, 0});
    CHECK(o.Click({Kind::Preview, -1, 0}).what == Do::Nothing, "on another page it is nothing");
    Model n;
    n.Open(Snap(false));
    n.Click({Kind::Tab, kPageLife, 0});
    CHECK(n.Click({Kind::Preview, -1, 0}).what == Do::Preview, "it needs no ini");
    Model closed;
    CHECK(closed.Click({Kind::Preview, -1, 0}).what == Do::Nothing, "a closed panel plays nothing");
    // a draft with changes keeps them: the press is not an Apply
    Model d;
    d.Open(Snap());
    d.Click({Kind::Tab, kPageLook, 0});
    d.Click({Kind::Change, IndexOf(L"hud", L"low_hp_haptics_strength"), 1});
    d.Click({Kind::Preview, -1, 0});
    CHECK(d.Dirty() && NearF(d.Get()[IndexOf(L"hud", L"low_hp_haptics_strength")], 1.1f), "the draft is as it was");
    // the picture
    {
        auto has = [&](int page, const char* label) {
            Model m;
            m.Open(Snap());
            m.Click({Kind::Tab, page, 0});
            bool button = false;
            for (const Item& it : Compose(m, {}))
                if (it.type == Item::Type::Button && it.text == label) button = it.r.x == kPreviewBtn.x && it.r.y == kPreviewBtn.y && it.r.w == kPreviewBtn.w && it.enabled;
            return button;
        };
        CHECK(has(kPageLife, "Preview 5 s") && has(kPageLook, "Preview 5 s"), "the Life and the Look page show the button, in the bottom bar");
        CHECK(!has(kPageView, "Preview 5 s") && !has(kPageHud, "Preview 5 s") && !has(kPageOptions, "Preview 5 s"), "no other page does");
        CHECK(!has(kPageLook, "Play 5 s"), "the old row's button is gone");
        CHECK(std::strlen("Preview 5 s") <= 12, "the label fits the button's width");
    }
    // the standalone panel's hands: a trigger on the button is the action; on another page the same place is not
    {
        Rig r;
        r.Open();
        r.c.model.Click({Kind::Tab, kPageLook, 0});
        const FrameOut f = r.Click(1, kPreviewBtn);
        CHECK(f.action.what == Do::Preview && r.c.Open(), "the panel hands the plugin the action and stays open");
        r.c.model.Click({Kind::Tab, kPageLife, 0});
        const FrameOut life = r.Click(1, kPreviewBtn);
        CHECK(life.action.what == Do::Preview, "the Life page has it too");
        r.c.model.Click({Kind::Tab, kPageHud, 0});
        const FrameOut g = r.Click(1, kPreviewBtn);
        CHECK(g.action.what != Do::Preview, "the same place on another page is not the button");
    }
}

static int GdiWidth(const std::string& text, int cell, int weight) {   // the panel's own painter's font (hset_paint.cpp), in pixels
    HDC dc = CreateCompatibleDC(nullptr);
    HFONT f = CreateFontW(cell, 0, 0, 0, weight, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY, DEFAULT_PITCH, L"Segoe UI");
    HGDIOBJ old = SelectObject(dc, f);
    wchar_t w[512]{};
    MultiByteToWideChar(CP_UTF8, 0, text.c_str(), -1, w, 512);
    SIZE sz{};
    GetTextExtentPoint32W(dc, w, (int)wcslen(w), &sz);
    SelectObject(dc, old);
    DeleteObject(f);
    DeleteDC(dc);
    return sz.cx;
}

// -- 14. The Melee page: the "Hit by touch" group of D2R VR Settings > Strikes -----------------------------------------------------------------
// The tick and its two numbers, the same [gameplay] keys, ranges and defaults as the desktop program (tools/settings/settings.cpp), written live.
static void TestMelee() {
    CHECK(RowsOn(kPageMelee) == 6 && HasSubRow(kPageMelee) && !strcmp(kPageNames[kPageMelee], "Touch") && !strcmp(kTabNames[TabOf(kPageMelee)], "Melee"),
          "the Melee tab's first page, Touch: six rows (the touch's four, the skill arming and its icon)");
    CHECK(RowsOn(kPageMeleeAttack) == 5 && HasSubRow(kPageMeleeAttack) && TabOf(kPageMeleeAttack) == TabOf(kPageMelee) && !strcmp(kPageNames[kPageMeleeAttack], "Attack"),
          "its second page, Attack: quick blow, the faster attack, Direct hit, the swing timer and its reasons (Serg 2026-11-06)");
    {
        const char* const attackKeys[5] = {"quick_blow", "quick_blow_faster", "melee_direct_client", "swing_timer", "swing_timer_reasons"};
        for (int r = 0; r < 5; ++r) {
            char name[48];
            snprintf(name, sizeof name, "%ls", kDefs[KeyAt(kPageMeleeAttack, r)].key);
            CHECK(!strcmp(name, attackKeys[r]) && kDefs[KeyAt(kPageMeleeAttack, r)].live, "the Attack page's rows in their order, live");
        }
        const int fast = KeyAt(kPageMeleeAttack, 1), timer = KeyAt(kPageMeleeAttack, 3);
        CHECK(IsToggle(kDefs[fast]) && kDefs[fast].def == 1.0f && IsToggle(kDefs[timer]) && kDefs[timer].def == 0.0f && !wcscmp(kDefs[timer].section, L"hud"),
              "the faster attack and the swing timer: ticks, the faster attack on, the swing timer off as shipped (0.216)");
        const int why = KeyAt(kPageMeleeAttack, 4);
        CHECK(IsToggle(kDefs[why]) && kDefs[why].def == 0.0f && !wcscmp(kDefs[why].section, L"hud"), "the swing timer's reasons: a tick, off as shipped since 0.231 (Serg 2026-12-10: in the way)");
        float u, v;
        Centre(kSubBtn(1, kMeleePages), &u, &v);
        CHECK((HitTest(kPageMelee, u, v) == Hit{Kind::Tab, kPageMeleeAttack, 0}) && (HitTest(kPageMeleeAttack, u, v) == Hit{Kind::Tab, kPageMeleeAttack, 0}),
              "the Attack button goes to the Attack page");
        Centre(kSubBtn(0, kMeleePages), &u, &v);
        CHECK((HitTest(kPageMeleeAttack, u, v) == Hit{Kind::Tab, kPageMelee, 0}), "the Touch button back to Touch");
    }
    const int on = KeyAt(kPageMelee, 0), speed = KeyAt(kPageMelee, 1), start = KeyAt(kPageMelee, 2), only = KeyAt(kPageMelee, 3);
    CHECK(!wcscmp(kDefs[only].section, L"gameplay") && !wcscmp(kDefs[only].key, L"melee_touch_only") && IsToggle(kDefs[only]) && kDefs[only].def == 1.0f && kDefs[only].live,
          "the trigger's tick: [gameplay] melee_touch_only, on as shipped, live");
    CHECK(on == kKeyMeleeTouch && !wcscmp(kDefs[on].section, L"gameplay") && !wcscmp(kDefs[on].key, L"melee_touch") && IsToggle(kDefs[on]) && kDefs[on].def == 0.0f && kDefs[on].live,
          "the tick: [gameplay] melee_touch, off as shipped, live");
    const int armed = KeyAt(kPageMelee, 4), icon = KeyAt(kPageMelee, 5);
    CHECK(armed == kKeyMeleeArmed && !wcscmp(kDefs[armed].key, L"melee_skill_armed") && IsToggle(kDefs[armed]) && kDefs[armed].def == 0.0f && kDefs[armed].live,
          "the skill arming: [gameplay] melee_skill_armed, off as shipped, live");
    CHECK(icon >= 0 && !wcscmp(kDefs[icon].key, L"melee_skill_armed_icon") && IsToggle(kDefs[icon]) && kDefs[icon].def == 1.0f && kDefs[icon].live,
          "its icon in the mana: [gameplay] melee_skill_armed_icon, on as shipped, live");
    CHECK(!wcscmp(kDefs[speed].section, L"gameplay") && !wcscmp(kDefs[speed].key, L"melee_min_speed") && kDefs[speed].min == 0.3f && kDefs[speed].max == 20.0f &&
              kDefs[speed].step == 0.1f && kDefs[speed].def == 0.8f && kDefs[speed].live,
          "the least blade speed: 0.3 - 20 m/s by 0.1, 0.8 as shipped, live");
    CHECK(!wcscmp(kDefs[start].section, L"gameplay") && !wcscmp(kDefs[start].key, L"melee_stroke_start_cm") && kDefs[start].min == 2.0f && kDefs[start].max == 30.0f &&
              kDefs[start].step == 1.0f && kDefs[start].def == 8.0f && kDefs[start].live,
          "how far the blade moves to start a stroke: 2 - 30 cm by 1, 8 as shipped, live");
    CHECK(Normalize(speed, 6.0f) == 6.0f && Normalize(start, 15.0f) == 15.0f && Normalize(speed, 0.8f) == 0.8f && Normalize(speed, 6.04f) == 6.0f &&
              Normalize(speed, 20.0f) == 20.0f && Normalize(speed, 25.0f) == 20.0f && Normalize(speed, 19.96f) == 20.0f && Normalize(speed, 12.3f) == 12.3f,
          "6.0 m/s and 15 cm are on the grid, the speed goes up to 20 and no further");
    CHECK(Wide({Kind::Change, speed, 1}) && !Wide({Kind::Change, start, 1}) && !Wide({Kind::Change, on, 1}), "the speed (77 steps) goes faster when held, the 28 steps of the stroke do not");

    // the tabs share the strip by the length of their names: all inside the atlas, apart, none too narrow for its name, the long names wider
    int narrowest = 1 << 20;
    for (int i = 0; i < kTabCount; ++i) {
        if (!TabOpen(i)) continue;
        CHECK(Inside(kTab(i)), "a tab inside the atlas");
        const int n = NextOpenTab(i);
        if (n < kTabCount) CHECK(!Overlap(kTab(i), kTab(n)) && kTab(i).x + kTab(i).w < kTab(n).x, "tabs apart, in order");
        narrowest = std::min(narrowest, kTab(i).w);
    }
    CHECK(kTab(kTabCount - 1).x + kTab(kTabCount - 1).w <= 32 + 960, "the strip ends where the rows do");
    for (int i = 0; i < kTabCount; ++i) CHECK(!TabOpen(i) || GdiWidth(kTabNames[i], kTabFontPx, FW_SEMIBOLD) <= kTab(i).w - 8, "a tab's name fits it in the panel's own painter");
    for (int i = 0; i < kTabCount; ++i) CHECK(GdiWidth(kTabNames[i], kTabFontPx, FW_SEMIBOLD) == kTabNameW[i], "kTabNameW is the names' width in that font (the strip is shared by it)");
    CHECK(kTab(TabOf(kPageOptions)).w > kTab(TabOf(kPageView)).w && kTab(TabOf(kPageView)).w + 1 >= kTab(TabOf(kPageHud)).w && kTab(TabOf(kPageMelee)).w > kTab(TabOf(kPageBody)).w, "a longer name has the wider tab (View and HUD: the same width at 19 px, a pixel of rounding between their tabs)");
    CHECK(kTab(TabOf(kPageHud)).w > kTab(TabOf(kPageLife)).w && kTab(TabOf(kPageHud)).w >= GdiWidth("HUD", kTabFontPx, FW_SEMIBOLD) + 8, "a three-letter name gets what its letters need (HUD's capitals are wide: wider than Life's tab)");
    for (int i = 0; i < kTabCount; ++i) {
        if (!TabOpen(i)) continue;
        float u, v;
        Centre(kTab(i), &u, &v);
        CHECK((HitTest(kPageView, u, v) == Hit{Kind::Tab, TabPage(i), 0}), "every tab is hit");
    }

    // his ini ([gameplay]: 6.0 m/s, 15 cm): shown as it is, a step is written alone and live, the neighbours stay
    const std::wstring path = g_dir + L"\\melee.ini";
    const std::wstring backup = path + L".before-headset-menu";
    DeleteFileW(backup.c_str());
    static const char kFile[] = "; keep\r\n[gameplay]\r\nmelee_touch=1\r\nmelee_min_speed=6.0\r\nmelee_stroke_start_cm=15\r\nmelee_touch_thrown=1\r\n";
    Spit(path, kFile);
    const Snapshot s0 = store::LoadSnapshot(path.c_str());
    CHECK(s0.values[on] == 1.0f && std::fabs(s0.values[speed] - 6.0f) < 1e-4f && std::fabs(s0.values[start] - 15.0f) < 1e-4f, "his values are shown");
    Model m = OnPage(s0, kPageMelee);
    m.Click({Kind::Change, speed, 1});
    CHECK(std::fabs(m.Get()[speed] - 6.1f) < 1e-4f && m.Dirty() && m.LiveOnly(), "+ is 6.1, a live change");
    m.Live(10.0);
    const Action a = m.Live(10.0 + Model::kLiveSettleMs + 1.0);
    CHECK(a.what == Do::Save && a.request.changed == Bit(speed), "written by itself, that key alone");
    CHECK(store::SaveRequest(path.c_str(), a.request) == Result::Saved, "saved");
    CHECK(ini::Read(path.c_str(), L"gameplay", L"melee_min_speed").text == L"6.1" && ini::Read(path.c_str(), L"gameplay", L"melee_stroke_start_cm").text == L"15" &&
              ini::Read(path.c_str(), L"gameplay", L"melee_touch").text == L"1" && ini::Read(path.c_str(), L"gameplay", L"melee_touch_thrown").text == L"1",
          "melee_min_speed=6.1, the other keys of the group as they were");
    CHECK(Slurp(path).find("; keep") != std::string::npos && Exists(backup) && Slurp(backup) == std::string(kFile), "the comment is kept, the original backed up once");
    // the tick and the stroke length through the desktop program's own numbers: 8 cm is the default and is not written when it is not changed
    Model t = OnPage(store::LoadSnapshot(path.c_str()), kPageMelee);
    t.Click({Kind::Change, on, 1});
    t.Click({Kind::Change, start, -1});
    t.Live(20.0);
    const Action b = t.Live(20.0 + Model::kLiveSettleMs + 1.0);
    CHECK(b.what == Do::Save && b.request.changed == (Bit(on) | Bit(start)), "the tick and the stroke length go together");
    CHECK(store::SaveRequest(path.c_str(), b.request) == Result::Saved && ini::Read(path.c_str(), L"gameplay", L"melee_touch").text == L"0" &&
              ini::Read(path.c_str(), L"gameplay", L"melee_stroke_start_cm").text == L"14", "melee_touch=0, the stroke 14 cm");
    // a file without the keys: the shipped values
    Spit(path, "[openxr]\r\nlaser=1\r\n");
    const Snapshot s1 = store::LoadSnapshot(path.c_str());
    CHECK(s1.values[on] == 0.0f && std::fabs(s1.values[speed] - 0.8f) < 1e-4f && std::fabs(s1.values[start] - 8.0f) < 1e-4f, "no keys: off, 0.8 m/s, 8 cm");
    // the line under the page
    CHECK(std::string(StatusText(OnPage(s1, kPageMelee))).find("off") != std::string::npos, "with the tick off the page says so");
    CHECK(std::string(StatusText(OnPage(s0, kPageMelee))).find("applies by itself") != std::string::npos, "with it on, that a change applies by itself");

    // Quick blow (Serg, 2026-11-05, 0.204: "хорошая замена директ хит давай поставим его галочкой во внутреннем оверлее по умолчанию"): the seventh row,
    // [gameplay] quick_blow as a tick, on as shipped, live; clicked, that key alone is written.
    const int qb = KeyAt(kPageMeleeAttack, 0);
    CHECK(qb >= 0 && !wcscmp(kDefs[qb].section, L"gameplay") && !wcscmp(kDefs[qb].key, L"quick_blow") && IsToggle(kDefs[qb]) && kDefs[qb].def == 1.0f &&
              kDefs[qb].live && !strcmp(kDefs[qb].label, "Quick blow"),
          "Attack's first row: [gameplay] quick_blow as a tick, on as shipped, live");
    auto tick = [&](const char* file, double at) {   // the file, the Attack page opened on it, quick blow's tick clicked, its live write
        Spit(path, file);
        Model dm = OnPage(store::LoadSnapshot(path.c_str()), kPageMeleeAttack);
        float u, v;
        Centre(kToggle(0, kPageMeleeAttack), &u, &v);
        CHECK((HitTest(kPageMeleeAttack, u, v) == Hit{Kind::Change, qb, 1}), "quick blow's tick is hit where it is drawn");
        dm.Click(HitTest(kPageMeleeAttack, u, v));
        dm.Live(at);
        return dm.Live(at + Model::kLiveSettleMs + 1.0);
    };
    auto text = [&](const wchar_t* key) { return ini::Read(path.c_str(), L"gameplay", key).text; };
    {   // no key (on as shipped) -> unticked: quick_blow=0, Direct hit's keys untouched
        const Action w = tick("[gameplay]\r\nmelee_touch=1\r\nmelee_direct=2\r\nmelee_direct_client=1\r\n", 30.0);
        CHECK(w.what == Do::Save && w.request.changed == Bit(qb), "the tick is written by itself");
        CHECK(store::SaveRequest(path.c_str(), w.request) == Result::Saved && text(L"quick_blow") == L"0" && text(L"melee_direct") == L"2" &&
                  text(L"melee_direct_client") == L"1", "unticked: quick_blow=0, melee_direct / melee_direct_client as they were");
    }
    {   // off -> ticked: quick_blow=1
        const Action w = tick("[gameplay]\r\nmelee_touch=1\r\nquick_blow=0\r\n", 40.0);
        CHECK(w.what == Do::Save && store::SaveRequest(path.c_str(), w.request) == Result::Saved && text(L"quick_blow") == L"1", "ticked: quick_blow=1");
    }

    // Direct hit (Serg, 2026-11-06): Attack's third row - the four choices of D2R VR Settings (shared/direct_hit_mode.h) on melee_direct_client's row,
    // named (vr/hset_names.h); read from the three keys, written to them by the store.
    const int dh = kKeyMeleeDirect, dc = kKeyMeleeDirectClient;
    CHECK(kDefs[dh].page == kNoPage && !wcscmp(kDefs[dh].key, L"melee_direct") && kDefs[dh].def == 0.0f, "melee_direct: no row of its own");
    CHECK(KeyAt(kPageMeleeAttack, 2) == dc && kDefs[dc].min == 0.0f && kDefs[dc].max == 3.0f && kDefs[dc].step == 1.0f && kDefs[dc].def == 1.0f && kDefs[dc].live &&
              kDefs[kKeyMeleeDirectScope].page == kNoPage, "Direct hit's row: 0 - 3, Two-handed extras as shipped, live; the scope has no row");
    {
        Values v{};
        v[dc] = 0.0f; CHECK(!strcmp(ValueName(v, dc), "Off"), "the row's names: Off");
        v[dc] = 1.0f; CHECK(!strcmp(ValueName(v, dc), "2H extras"), "... 2H extras");
        v[dc] = 2.0f; CHECK(!strcmp(ValueName(v, dc), "By the rules"), "... By the rules");
        v[dc] = 3.0f; CHECK(!strcmp(ValueName(v, dc), "Always"), "... Always");
    }
    {
        struct Case { const char* file; float tick, mode; };
        const Case cases[] = {
            {"[gameplay]\r\nmelee_touch=1\r\n", 0.0f, 0.0f},                                                                   // none: Off
            {"[gameplay]\r\nmelee_touch=1\r\nmelee_direct=2\r\nmelee_direct_client=1\r\n", 1.0f, 1.0f},                          // 0.204's, quick blow on: 2H extras
            {"[gameplay]\r\nmelee_touch=1\r\nmelee_direct=2\r\nmelee_direct_client=1\r\nquick_blow=0\r\n", 1.0f, 2.0f},          // quick blow off: By the rules
            {"[gameplay]\r\nmelee_touch=1\r\nmelee_direct=2\r\nmelee_direct_client=1\r\nmelee_direct_scope=1\r\n", 1.0f, 2.0f},  // the scope chosen
            {"[gameplay]\r\nmelee_touch=1\r\nmelee_direct=2\r\nmelee_direct_client=1\r\nmelee_direct_scope=0\r\nquick_blow=0\r\n", 1.0f, 1.0f},
            {"[gameplay]\r\nmelee_touch=1\r\nmelee_direct=1\r\nmelee_direct_client=2\r\n", 0.0f, 3.0f},                          // Always
            {"[gameplay]\r\nmelee_touch=1\r\nmelee_direct=1\r\n", 0.0f, 3.0f},                                                   // the old experimental box
        };
        for (const Case& c : cases) {
            Spit(path, c.file);
            const Snapshot s = store::LoadSnapshot(path.c_str());
            CHECK(s.values[dh] == c.tick && s.values[dc] == c.mode, "Direct hit read as D2R VR Settings reads it");
        }
    }
    {   // a step of the row writes the three keys (Off / Always keep the scope as it is)
        Spit(path, "[gameplay]\r\nmelee_touch=1\r\nmelee_direct=2\r\nmelee_direct_client=1\r\nmelee_direct_scope=0\r\n");
        Model dm = OnPage(store::LoadSnapshot(path.c_str()), kPageMeleeAttack);
        dm.Click({Kind::Change, dc, 1});   // 2H extras -> By the rules
        dm.Live(70.0);
        const Action w = dm.Live(70.0 + Model::kLiveSettleMs + 1.0);
        CHECK(w.what == Do::Save && store::SaveRequest(path.c_str(), w.request) == Result::Saved && text(L"melee_direct") == L"2" && text(L"melee_direct_client") == L"1" &&
                  text(L"melee_direct_scope") == L"1", "By the rules: 2 / 1, scope 1");
        Model dm2 = OnPage(store::LoadSnapshot(path.c_str()), kPageMeleeAttack);
        dm2.Click({Kind::Change, dc, 1});   // -> Always
        dm2.Live(80.0);
        const Action w2 = dm2.Live(80.0 + Model::kLiveSettleMs + 1.0);
        CHECK(w2.what == Do::Save && store::SaveRequest(path.c_str(), w2.request) == Result::Saved && text(L"melee_direct") == L"1" && text(L"melee_direct_client") == L"2" &&
                  text(L"melee_direct_scope") == L"1", "Always: 1 / 2, the scope kept");
    }
    Spit(path, "[gameplay]\r\nmelee_touch=1\r\nmelee_direct=1\r\nmelee_direct_client=2\r\n");
    CHECK(std::string(StatusText(OnPage(store::LoadSnapshot(path.c_str()), kPageMeleeAttack))).find("Always") != std::string::npos, "Always: the page's line says so");
    Spit(path, "[gameplay]\r\nmelee_touch=1\r\nmelee_direct=2\r\nmelee_direct_client=1\r\nmelee_direct_scope=1\r\n");
    CHECK(std::string(StatusText(OnPage(store::LoadSnapshot(path.c_str()), kPageMeleeAttack))).find("game's own logic") != std::string::npos, "By the rules: the page's line warns");
    Spit(path, "[gameplay]\r\nmelee_touch=1\r\nmelee_direct=2\r\nmelee_direct_client=1\r\nmelee_direct_scope=0\r\n");
    {
        const Model qm = OnPage(store::LoadSnapshot(path.c_str()), kPageMeleeAttack);
        CHECK(!DirectHitWarns(qm) && DirectHitCleaveOnly(qm) && std::string(StatusText(qm)).find("two-handed") != std::string::npos,
              "2H extras: no warning, the line says a two-handed swing's further monsters get Direct hit");
    }
    CHECK(TmpFiles() == 0, "no temp file left");
}

// -- 15. The Guide page: the first-start guide inside the settings (vr/first_start.h) -------------------------------------------------------------
// One page of the settings like the others: the same scene, both painters, the laser. Back / Next page it, the offer measures, Done ends it, and the window
// that holds it says so when it closes with the page having been on show.
static void TestGuide() {
    namespace fs = firststart;
    // the table: the last page, drawn by hand, with a name that fits
    CHECK(kPageGuide == kPageCount - 1 && !strcmp(kPageNames[kPageGuide], "Guide") && RowsOn(kPageGuide) == 0, "Guide: the last tab, no rows of the key table");
    CHECK(kMaxPages >= kPageCount, "the tabs have room");

    // the buttons: inside the atlas, apart from each other and from the rows' area, hit only on this page
    CHECK(Inside(kGuideBack) && Inside(kGuideNext) && Inside(kGuideTitle) && Inside(kGuideAt) && !Overlap(kGuideBack, kGuideNext) && !Overlap(kGuideTitle, kGuideAt), "the guide's places are on the sheet");
    CHECK(kGuideBack.y >= kGuideBottom && kGuideBack.y + kGuideBack.h <= kStatus.y && kGuideNext.y + kGuideNext.h <= kStatus.y, "Back and Next stand between the rows and the status line");
    CHECK(!Overlap(kGuideBack, kRecentre) && !Overlap(kGuideNext, kApply) && !Overlap(kGuideNext, kClose), "and apart from the panel's own buttons");
    {
        float u, v;
        Centre(kGuideBack, &u, &v);
        CHECK((HitTest(kPageGuide, u, v) == Hit{Kind::GuideBack, -1, -1}) && HitTest(kPageBody, u, v).kind == Kind::None, "Back, on the Guide page only");
        Centre(kGuideNext, &u, &v);
        CHECK((HitTest(kPageGuide, u, v) == Hit{Kind::GuideNext, -1, 1}) && HitTest(kPageBody, u, v).kind == Kind::None, "Next, on the Guide page only");
        Centre(kTab(kTabGuide), &u, &v);
        CHECK((HitTest(kPageView, u, v) == Hit{Kind::Tab, kPageGuide, 0}), "the Guide tab is hit");
    }

    // the model: paging, the offer, Done
    {
        Model m = OnPage(Snap(), kPageBody);
        CHECK(m.Click({Kind::Guide, -1, 0}).what == Do::Nothing && m.page == kPageGuide && m.guide == 1 && m.GuideShown() && !m.Dirty(), "the Body page's button: the guide's first page, in the same window, nothing of the ini");
        Model nr = OnPage(Snap(false), kPageBody);
        nr.Click({Kind::Guide, -1, 0});
        CHECK(nr.page == kPageGuide, "with no ini too (the guide needs none to show)");
        Model closed;
        CHECK(closed.Click({Kind::Guide, -1, 0}).what == Do::Nothing && closed.page == 0, "a closed panel does nothing");
        for (int p = 2; p <= fs::kGuidePages; ++p) {
            CHECK(m.Click({Kind::GuideNext, -1, 1}).what == Do::Nothing && m.guide == p, "Next: the next page");
        }
        const Action done = m.Click({Kind::GuideNext, -1, 1});
        CHECK(done.what == Do::GuideDone && m.GuideFinished(), "Next on the last page is Done: it ends the guide");
        m.Click({Kind::GuideBack, -1, -1});
        CHECK(m.guide == fs::kGuidePages - 1, "Back: one page back");
        for (int p = 0; p < fs::kGuidePages; ++p) m.Click({Kind::GuideBack, -1, -1});
        CHECK(m.guide == 1 && m.Click({Kind::GuideBack, -1, -1}).what == Do::Nothing && m.guide == 1, "the first page has nothing before it");
        Model t = OnPage(Snap(), kPageView);
        t.Click({Kind::Tab, kPageGuide, 0});
        CHECK(t.page == kPageGuide && t.GuideShown(), "the tab shows the page where it was left (the first)");
        Model other = OnPage(Snap(), kPageVideo);
        other.Click({Kind::GuideNext, -1, 1});
        CHECK(other.guide == 1 && !other.GuideShown(), "Next on another page is nothing");
        Model f = OnPage(Snap(), kPageBody);
        CHECK(!f.GuideShown(), "a panel opened fresh has not shown the guide");
    }
    {   // the offer: Not now goes on, Measure now hands the hands to the measurement and the panel comes back on the guide's first page
        Model m = OnPage(Snap(), kPageBody);
        m.OpenGuide(fs::kOfferPage);
        CHECK(m.guide == fs::kOfferPage, "opened on the offer");
        m.Click({Kind::GuideBack, -1, -1});
        CHECK(m.guide == 1, "Not now: the guide's first page");
        Model n = OnPage(Snap(), kPageBody);
        n.OpenGuide(fs::kOfferPage);
        const Action a = n.Click({Kind::GuideNext, -1, 1});
        CHECK(a.what == Do::Calibrate && !n.GuideFinished(), "Measure now asks for the measurement");
        n.Close();
        n.Resume(Snap());
        CHECK(n.open && n.page == kPageGuide && n.guide == 1 && n.GuideShown(), "back from it: on the guide's first page");
        Model body = OnPage(Snap(), kPageBody);
        body.Click({Kind::Calibrate, -1, 0});
        body.Close();
        body.Resume(Snap());
        CHECK(body.page == kPageBody, "the Body page's own Calibrate still comes back on the Body page");
        Model nr = OnPage(Snap(false), kPageBody);
        nr.OpenGuide(fs::kOfferPage);
        CHECK(nr.Click({Kind::GuideNext, -1, 1}).what == Do::Nothing && nr.guide == fs::kOfferPage, "no ini, nowhere to put the measurement: no");
    }

    // the scene: every page of the guide fits its places and its words are all there
    for (int sub = 0; sub < fs::kPageCount; ++sub) {
        Model m = OnPage(Snap(), kPageGuide);
        m.OpenGuide(sub);
        const Scene scene = Compose(m, {}, ComposeOptions{true, false, nullptr});
        const fs::PageText& page = fs::kPages[sub];
        CHECK(GuideEnd(sub) <= kGuideBottom, "the rows end above Back and Next");
        bool title = false, status = false;
        int texts = 0;
        for (const Item& it : scene) {
            CHECK(it.r.x >= 0 && it.r.y >= 0 && it.r.x + it.r.w <= kW && it.r.y + it.r.h <= kH, "everything is on the sheet");
            if (it.type == Item::Type::Text && it.text == page.title) title = true;
            if (it.type == Item::Type::Text && it.text == page.nav) status = true;
            if (it.type != Item::Type::Text) continue;
            ++texts;
            if (it.r.y >= kGuideTop && it.r.y < kGuideBottom) {   // a line of a row: one line, fits its box in the panel's own painter
                CHECK(it.face == Face::Small && GdiWidth(it.text, 22, FW_NORMAL) <= it.r.w - 4, "a row's line fits its place");
            }
        }
        CHECK(title && status, "the title and the foot are there");
        CHECK(GdiWidth(page.title, 30, FW_SEMIBOLD) <= kGuideTitle.w - 8, "the title fits");
        CHECK(GdiWidth(page.nav, 26, FW_NORMAL) <= kStatus.w - 8, "the foot fits the status line");
        CHECK(texts >= 6, "the page has its words");
        // every word of every row is on the page: the lines of a row, joined, are its text
        for (int r = 0; r < fs::kRowsMax && page.rows[r].does && *page.rows[r].does; ++r) {
            std::string joined;
            const std::vector<GuideRowLayout> rows = GuideRows(sub);
            for (const std::string& l : rows[r].text) joined += (joined.empty() ? "" : " ") + l;
            CHECK(joined == page.rows[r].does, "the lines of a row are its text, nothing lost");
        }
    }
    for (const char* label : {"Measure now", "Not now", "Done", "Next", "Back"}) CHECK(GdiWidth(label, 30, FW_SEMIBOLD) <= kGuideNext.w - 24, "a button's word fits it");
    {   // the buttons by the page: Back is off on the first page, Measure now needs the ini
        auto button = [](const Scene& s, const std::string& label) -> const Item* {
            for (const Item& it : s)
                if (it.type == Item::Type::Button && it.text == label) return &it;
            return nullptr;
        };
        Model m = OnPage(Snap(), kPageGuide);
        m.OpenGuide(1);
        Scene s = Compose(m, {}, {});
        CHECK(button(s, "Back") && !button(s, "Back")->enabled && button(s, "Next") && button(s, "Next")->enabled && !button(s, "Done"), "page 1: Back off, Next");
        m.OpenGuide(fs::kGuidePages);
        s = Compose(m, {}, {});
        CHECK(button(s, "Back")->enabled && button(s, "Done") && !button(s, "Next"), "the last page: Back, Done");
        m.OpenGuide(fs::kOfferPage);
        s = Compose(m, {}, {});
        CHECK(button(s, "Not now") && button(s, "Measure now") && button(s, "Measure now")->enabled && !button(s, "Back"), "the offer: Not now, Measure now");
        Model nr = OnPage(Snap(false), kPageGuide);
        nr.OpenGuide(fs::kOfferPage);
        s = Compose(nr, {}, {});
        CHECK(button(s, "Measure now") && !button(s, "Measure now")->enabled, "without the ini the measurement is off");
    }
    {   // the pictures: every page is its own, and the panel's painter draws them all
        std::vector<std::vector<uint32_t>> pics(fs::kPageCount);
        for (int sub = 0; sub < fs::kPageCount; ++sub) {
            Model m = OnPage(Snap(), kPageGuide);
            m.OpenGuide(sub);
            CHECK(Paint(m, {}, pics[sub]) && pics[sub].size() == (size_t)kW * kH, "a guide page painted");
        }
        for (int a = 0; a < fs::kPageCount; ++a)
            for (int b = a + 1; b < fs::kPageCount; ++b) CHECK(pics[a] != pics[b], "every guide page looks different");
    }

    // the panel of its own: the guide asks for it, and it says when the guide's page was on show as it closes
    {
        Rig r;
        r.openGuide = 1;
        r.snap = Snap(false);
        r.Run(200);
        CHECK(!r.c.Open(), "no ini read yet: it waits (the offer's measurement needs one)");
        r.snap = Snap();
        FrameOut o = r.Step();
        CHECK(r.c.Open() && o.justOpened && o.guideOpened && r.c.model.page == kPageGuide && r.c.model.guide == 1, "asked: it comes up on the guide's first page");
        r.openGuide = -1;
        r.Run(100);
        CHECK(r.c.Open(), "and stays up (the request is taken)");
        // Next to the end, Done: the panel closes, finished
        r.Click(1, kGuideNext);
        CHECK(r.c.model.guide == 2, "Next with the laser pages it");
        for (int p = 3; p <= fs::kGuidePages; ++p) r.Click(1, kGuideNext);
        o = r.Click(1, kGuideNext);
        CHECK(o.action.what == Do::GuideDone && !o.open && o.justClosed && o.guideEnd == 1, "Done: the panel closes, the guide is finished");
    }
    {   // closed another way with the guide's page on show: skipped; nothing of the guide shown: nothing said
        Rig r;
        r.openGuide = 1;
        r.Step();
        r.openGuide = -1;
        r.Run(100);
        FrameOut o = r.Click(1, kClose);
        CHECK(!r.c.Open() && o.guideEnd == 2, "Close with the guide on show: it was skipped");
        Rig q;
        q.Open();
        o = q.Click(1, kClose);
        CHECK(!q.c.Open() && o.guideEnd == 0, "an ordinary panel says nothing of the guide");
        Rig b;   // glanced at it by the Body page's button and closed
        b.Open();
        b.Click(1, kTab(TabOf(kPageBody)));
        b.Click(1, kGuideBtn);
        CHECK(b.c.Open() && b.c.model.page == kPageGuide, "the Body page's button stays in the panel");
        o = b.Click(1, kClose);
        CHECK(!b.c.Open() && o.guideEnd == 2, "closed from the guide: skipped (done)");
    }
    {   // the offer's measurement: the panel hides, comes back on the guide's page, and the hiding is no end
        Rig r;
        r.openGuide = fs::kOfferPage;
        r.Step();
        r.openGuide = -1;
        r.Run(100);
        CHECK(r.c.Open() && r.c.model.guide == fs::kOfferPage, "the offer first");
        FrameOut o = r.Click(1, kGuideNext);
        CHECK(o.action.what == Do::Calibrate && !o.open && o.guideEnd == 0 && r.c.Resuming(), "Measure now: the panel hides for the measurement, the guide is not over");
        r.Run(200);
        CHECK(!r.c.Open(), "it stays away while the measurement runs");
        r.calibrating = false;
        r.Run(200);
        CHECK(r.c.Open() && r.c.model.page == kPageGuide && r.c.model.guide == 1, "after it: back on the guide's first page");
    }
}

// -- 16. The Options page's Players row: the game's own players count (/players N, vr/players_cmd.h) ------------------------------------------------
// Not a key of the ini: the row shows what the game says, - / + ask the game ("/players N", Do::Players), one press one ask; the game's answer
// is read back. [openxr] headset_players switches it on (off as shipped: the row only shows the count).
static Snapshot PlayersOn(bool on) { return SnapWith({{kKeyPlayersOn, on ? 1.0 : 0.0}}); }
static bool SceneItem(const Scene& sc, const std::string& text, Item* got = nullptr) {
    for (const Item& it : sc)
        if (it.text == text) { if (got) *got = it; return true; }
    return false;
}
static void TestPlayers() {
    const Def& d = kDefs[kKeyPlayers];
    CHECK(d.type == DefType::Game && d.page == kPageOptions && d.min == 1.0f && d.max == 8.0f && d.step == 1.0f && !d.live && !IsToggle(d),
          "the row: the game's own count, 1 - 8 by 1, on the Options page, not a live ini key");
    CHECK(IsGame(kKeyPlayers) && !IsGame(kKeyPlayersOn) && !IsGame(kKeySnap), "only the Players row is the game's");
    const Def& on = kDefs[kKeyPlayersOn];
    CHECK(!wcscmp(on.section, L"openxr") && !wcscmp(on.key, L"headset_players") && IsToggle(on) && on.def == 0.0f && on.page == kNoPage && !on.live,
          "its switch: [openxr] headset_players, off as shipped, no row");
    CHECK(TightRows(kPageOptions) && RowStep(kPageOptions) == kTightRowStep && RowY(7, kPageOptions) + kTightRowStep - 5 <= kStatus.y,
          "eight rows: the Options page stands them closest, the last above the status line");
    for (int r = 0; r < kRowsTight; ++r) {
        CHECK(Inside(kDec(r, kPageOptions)) && Inside(kInc(r, kPageOptions)) && Inside(kVal(r, kPageOptions)) && Inside(kToggle(r, kPageOptions)), "an Options row inside the atlas");
        if (r + 1 < kRowsTight) CHECK(!Overlap(kToggle(r, kPageOptions), kToggle(r + 1, kPageOptions)) && !Overlap(RowDetailRect(r, kPageOptions), RowLabel(r + 1, kPageOptions)),
                                      "Options rows apart, a name clear of the line above it");
    }
    float u, v;
    Centre(kInc(7, kPageOptions), &u, &v);
    CHECK((HitTest(kPageOptions, u, v) == Hit{Kind::Change, kKeyPlayers, 1}), "+ is hit where it is drawn");
    Centre(kDec(7, kPageOptions), &u, &v);
    CHECK((HitTest(kPageOptions, u, v) == Hit{Kind::Change, kKeyPlayers, -1}), "- too");
    Centre(kToggle(6, kPageOptions), &u, &v);
    CHECK((HitTest(kPageOptions, u, v) == Hit{Kind::Change, KeyOf(L"smooth_follow"), 1}), "the row above is the smooth camera's switch, hit where it is drawn");
    Centre(kInc(5, kPageOptions), &u, &v);
    CHECK((HitTest(kPageOptions, u, v) == Hit{Kind::Change, KeyOf(L"speed"), 1}), "and above it the smooth turn speed");
    CHECK(!Repeats({Kind::Change, kKeyPlayers, 1}) && Repeats({Kind::Change, KeyOf(L"speed"), 1}), "a held trigger sends one command, not a stream");

    // the store neither reads nor writes it
    {
        const std::wstring path = g_dir + L"\\players.ini";
        static const char kFile[] = "; keep\r\n[game]\r\nplayers=5\r\n[openxr]\r\nheadset_players=1\r\n";
        Spit(path, kFile);
        const Snapshot s = store::LoadSnapshot(path.c_str());
        CHECK(s.values[kKeyPlayers] == 1.0f && s.file[kKeyPlayers] == 1.0f && s.values[kKeyPlayersOn] == 1.0f, "a [game] players line is not read; the switch is");
        Request r;
        r.base = r.values = s.file;
        r.values[kKeyPlayers] = 6.0f;
        r.changed = Bit(kKeyPlayers);
        r.sequence = 1;
        CHECK(store::SaveRequest(path.c_str(), r) == Result::Saved && Slurp(path) == kFile, "nor written");
        DeleteFileW((path + L".before-headset-menu").c_str());
    }

    // off: the count is shown, nothing is asked
    const double t0 = 1000.0;
    {
        Model m = OnPage(PlayersOn(false), kPageOptions);
        m.SetPlayers({3, true}, t0);
        CHECK(m.PlayersShown() == 3 && !m.PlayersUsable(), "off: the game's count shown, the row unusable");
        CHECK(m.Click({Kind::Change, kKeyPlayers, 1}).what == Do::Nothing && m.PlayersShown() == 3, "off: + asks nothing");
        const Scene sc = Compose(m, {});
        Item val, plus;
        CHECK(SceneItem(sc, "3", &val) && val.colour == Role::Dim, "off: the count is drawn dim");
        CHECK(SceneItem(sc, PlayersDetail(m)) && PlayersDetail(m).find("Off") == 0, "off: the line under it says where it is switched on");
        CHECK(SceneItem(sc, "+", &plus), "the + is drawn");
    }
    // on: the game's answer decides
    Model m = OnPage(PlayersOn(true), kPageOptions);
    CHECK(!m.PlayersUsable() && m.Click({Kind::Change, kKeyPlayers, 1}).what == Do::Nothing, "the count not known yet: nothing to step from");
    CHECK(SceneItem(Compose(m, {}), "-") && PlayersDetail(m).find("hero is in a game") != std::string::npos, "not known: \"-\" and why");
    m.SetPlayers({3, false}, t0);
    CHECK(!m.PlayersUsable() && m.Click({Kind::Change, kKeyPlayers, 1}).what == Do::Nothing, "a game the game does not take /players in: nothing sent");
    CHECK(PlayersDetail(m).find("TCP/IP host") != std::string::npos, "and the line says where it works");
    m.SetPlayers({3, true}, t0);
    const uint64_t rev = m.revision;
    Action a = m.Click({Kind::Change, kKeyPlayers, 1});
    CHECK(a.what == Do::Players && a.players == 4 && a.request.changed == 0, "+ from 3: the game is asked for 4");
    CHECK(!m.Dirty() && m.Get()[kKeyPlayers] == 1.0f && m.result == Result::None && m.revision > rev, "nothing of the draft: no Apply, no save");
    {
        Item val;
        CHECK(m.PlayersAsked() && m.PlayersShown() == 4 && SceneItem(Compose(m, {}), "4", &val) && val.colour == Role::Warn, "4 shown amber until the game shows it");
    }
    CHECK(m.Click({Kind::Change, kKeyPlayers, 1}).what == Do::Nothing, "one ask at a time");
    m.SetPlayers({3, true}, t0 + 100.0);
    CHECK(m.PlayersAsked(), "the game not there yet: still asked");
    m.SetPlayers({4, true}, t0 + 150.0);
    CHECK(!m.PlayersAsked() && m.PlayersShown() == 4 && m.PlayersAnswer() > 0, "the game shows 4: taken");
    CHECK(StatusLine(m).find("set players to 4") != std::string::npos && SceneItem(Compose(m, {}), StatusLine(m)), "the line under the rows says the game took it");
    a = m.Click({Kind::Change, kKeyPlayers, -1});
    CHECK(a.what == Do::Players && a.players == 3, "- from 4: 3");
    m.SetPlayers({4, true}, t0 + 200.0 + kPlayersWaitMs + 1.0);
    CHECK(!m.PlayersAsked() && m.PlayersShown() == 4 && m.PlayersAnswer() < 0 && StatusLine(m).find("did not take") != std::string::npos,
          "no answer in time: the game's count again, and the line says so");
    m.SetPlayers({8, true}, t0 + 3000.0);
    CHECK(m.Click({Kind::Change, kKeyPlayers, 1}).what == Do::Nothing && m.Click({Kind::Change, kKeyPlayers, -1}).players == 7, "8 is the most");
    m.SetPlayers({7, true}, t0 + 3100.0);
    m.SetPlayers({1, true}, t0 + 3200.0);
    CHECK(m.Click({Kind::Change, kKeyPlayers, -1}).what == Do::Nothing, "1 the least");
    {
        Item minus;
        bool found = false;
        for (const Item& it : Compose(m, {}))
            if (it.type == Item::Type::Button && it.text == "-" && it.r.y == kDec(7, kPageOptions).y) { minus = it; found = true; }
        CHECK(found && !minus.enabled, "at 1 the - is greyed");
    }
    // another edit keeps its own line; the panel opened again starts without an answer
    m.Click({Kind::Change, KeyOf(L"speed"), 1});
    CHECK(m.Dirty() && StatusLine(m).find("Unsaved") != std::string::npos, "an unsaved change: its line, not the game's answer");
    m.Open(PlayersOn(true));
    CHECK(m.PlayersAnswer() == 0 && !m.PlayersAsked(), "opened again: no answer, nothing asked");
    // the panel's own picture paints the page with its seven rows
    std::vector<uint32_t> px;
    m.Click({Kind::Tab, kPageOptions, 0});
    m.SetPlayers({5, true}, t0 + 5000.0);
    CHECK(Paint(m, {}, px) && px.size() == (size_t)kW * kH, "the Options page with seven rows paints");
    CHECK(GdiWidth(DefLabel(kKeyPlayers), 26, FW_SEMIBOLD) <= 520, "the row's name fits its place");
}

// -- the Co-op page: D2R Rooms' relay bridge (vr/hset_coop.h), its own d2r-rooms.ini ------------------------------------------------------
// A status file as the plugin writes it (board.cpp StatusJson): one relay checked, a room hosted, two in the list.
static const char kRoomsStatus[] =
    "{\"plugin\":\"0.9.7\",\"updated\":\"2026-10-30T15:06:48Z\",\"board\":\"https://d2r-rooms.d2r-rooms.workers.dev\","
    "\"bridge\":{\"enabled\":true,\"mode\":\"auto\",\"use\":\"\"},"
    "\"relays\":[{\"name\":\"D2R Rooms\",\"url\":\"wss://d2r-rooms-relay.d2r-rooms.workers.dev\",\"state\":\"active\",\"usage\":0.12,\"first\":true},"
    "{\"name\":\"Mine\",\"url\":\"wss://relay.example.org\",\"state\":\"no_answer\",\"usage\":-1,\"first\":false}],"
    "\"hosting\":{\"room\":\"K7QX\",\"relay\":\"D2R Rooms\"},"
    "\"rooms\":[{\"name\":\"Serg's game [K7QX]\",\"game\":\"Hell, Act 5\",\"players\":\"2/8\",\"version\":\"Authentic 0.192.0\",\"connection\":\"relay: active\",\"who\":\"Serg Paladin 88\"},"
    "{\"name\":\"Cows [AB12]\",\"game\":\"Normal\",\"players\":\"1/8\",\"version\":\"Unleashed 1.2\",\"connection\":\"direct\",\"who\":\"x\"}]}";
// The player's d2r-rooms.ini: his own comment, two relays, CRLF.
static const char kRoomsIni[] =
    "; my relays\r\n[relay]\r\nenabled = yes\r\n; keep this\r\nmode = auto\r\nuse =\r\n\r\n[relays]\r\nD2R Rooms = wss://d2r-rooms-relay.d2r-rooms.workers.dev\r\n"
    "Mine = wss://relay.example.org secret-key\r\n";
static int64_t Utc(const char* s) {
    int64_t t = 0;
    roomsbridge::ParseUtc(s, &t);
    return t;
}
static std::shared_ptr<const coop::State> CoopState(bool installed = true, bool status = true) {
    auto st = std::make_shared<coop::State>();
    st->installed = installed;
    st->iniThere = true;
    st->cfg = roomsbridge::ParseIni(kRoomsIni);
    if (status) {
        st->statusThere = true;
        st->status = *roomsbridge::ParseStatus(kRoomsStatus);
        st->ageMin = 2;
    }
    st->dir = "C:\\Games\\Diablo II Resurrected\\d2rloader\\plugins";
    return st;
}
static Snapshot SnapCoop(std::shared_ptr<const coop::State> st, bool ready = true) {
    Snapshot s = Snap(ready);
    s.coop = std::move(st);
    return s;
}
static bool SceneHas(const Scene& sc, const std::string& part) {
    for (const Item& i : sc)
        if (i.type != Item::Type::Fill && i.text.find(part) != std::string::npos) return true;
    return false;
}
static int CoopButtons(const Scene& sc) {   // the relay's own (not the map row's, [openxr] headset_map_party)
    int n = 0;
    for (const Item& i : sc) if (i.type == Item::Type::Button && i.r.y >= kRowY0 && i.r.y < kStatus.y && i.r.y != RowY(kMapRow, -1) && i.text != "") ++n;
    return n;
}
static int MapButtons(const Scene& sc) {
    int n = 0;
    for (const Item& i : sc) if (i.type == Item::Type::Button && i.r.y == RowY(kMapRow, -1)) ++n;
    return n;
}

static void TestCoopPure() {
    using namespace hset::coop;
    const roomsbridge::Config c = roomsbridge::ParseIni(kRoomsIni);
    CHECK(c.relays.size() == 2 && c.enabled && c.mode == "auto" && c.use.empty(), "the player's ini as the plugin reads it");
    // the bridge flips, the mode and the relay step round their lists both ways
    CHECK((Step(c, kEnabled, 1) == Edit{"enabled", "no"}), "on -> off");
    roomsbridge::Config off = c;
    off.enabled = false;
    CHECK((Step(off, kEnabled, 1) == Edit{"enabled", "yes"}), "off -> on");
    CHECK((Step(c, kMode, 1) == Edit{"mode", "always"}) && (Step(c, kMode, -1) == Edit{"mode", "never"}), "auto -> always, auto <- never");
    roomsbridge::Config nv = c;
    nv.mode = "never";
    CHECK((Step(nv, kMode, 1) == Edit{"mode", "auto"}), "never -> auto (round)");
    CHECK((UseChoices(c) == std::vector<std::string>{"", "D2R Rooms", "Mine"}), "use: the first that answers, then the relays");
    CHECK((Step(c, kUse, 1) == Edit{"use", "D2R Rooms"}) && (Step(c, kUse, -1) == Edit{"use", "Mine"}), "use steps from the first that answers");
    roomsbridge::Config mine = c;
    mine.use = "MINE";   // (the plugin compares the names without letter case)
    CHECK(UseIndex(mine) == 2 && (Step(mine, kUse, 1) == Edit{"use", ""}) && ValueText(mine, kUse) == "Mine", "a name in another letter case is that relay");
    roomsbridge::Config gone = c;
    gone.use = "Old relay";
    CHECK(UseChoices(gone).size() == 4 && UseIndex(gone) == 3 && (Step(gone, kUse, 1) == Edit{"use", ""}) && ValueText(gone, kUse) == "Old relay (not listed)",
          "a name the list lacks is kept as a choice, as Settings keeps it");
    CHECK(!Step(c, 7, 1), "nothing else");
    // what the store takes
    CHECK(Sane({"enabled", "no"}) && Sane({"mode", "never"}) && Sane({"use", ""}) && Sane({"use", "D2R Rooms"}), "the three keys' values");
    CHECK(!Sane({"enabled", "off"}) && !Sane({"mode", "sometimes"}) && !Sane({"use", "x\r\n[relay]"}) && !Sane({"use", "a = b"}) && !Sane({"use", " lead"}) &&
              !Sane({"relays", "x"}) && !Sane({"use", std::string(200, 'a')}),
          "nothing else: no other key, no line break, no '=' or section, no stray space");
    // an edit on its way is shown at once
    const Edit e{"mode", "always"};
    CHECK(Shown(c, &e).mode == "always" && Shown(c, nullptr).mode == "auto", "the shown choices carry the edit");
    // the page's words: the row values, a relay's line, the in-force line, the note
    CHECK(ValueText(c, kEnabled) == "On" && ValueText(off, kEnabled) == "Off" && ValueText(c, kMode) == "Auto" && ValueText(nv, kMode) == "Never" &&
              ValueText(c, kUse) == "First that answers",
          "the value boxes");
    const auto st = CoopState();
    const std::vector<Line> lines = Lines(st.get(), c);
    CHECK((int)lines.size() <= kLines && lines.front().tone == Tone::Head && lines.front().text == "D2R Rooms 0.9.7: its last word 2 min ago.", "the plugin's line first");
    CHECK(lines.back().text.find("every CREATE GAME") != std::string::npos && lines.back().text.find("no restart") != std::string::npos, "when a change counts: last, always");
    bool relay = false, quiet = false, hosting = false, rooms = false, room = false;
    for (const Line& l : lines) {
        relay = relay || (l.text == "D2R Rooms: takes rooms, 12% of its quota used  -  tried first" && l.tone == Tone::Good);
        quiet = quiet || (l.text == "Mine: not answering" && l.tone == Tone::Warn);
        hosting = hosting || l.text == "You host room K7QX through D2R Rooms.";
        rooms = rooms || l.text == "Open rooms: 2";
        room = room || l.text.find("Serg's game [K7QX]  -  Hell, Act 5  -  2/8") != std::string::npos;
        CHECK(l.text.find("In force") == std::string::npos, "the file and the plugin agree: no in-force line");
    }
    CHECK(relay && quiet && hosting && rooms && room, "which relay answers, the room hosted, the open rooms");
    // a choice the plugin does not have in force yet
    const Edit al{"mode", "always"};
    const std::vector<Line> pend = Lines(st.get(), Shown(c, &al));
    CHECK(pend.size() >= 2 && pend[1].tone == Tone::Warn && pend[1].text == "In force until your next CREATE GAME: bridge on, auto, the first that answers.",
          "the plugin's choices in force until the next CREATE GAME");
    CHECK(Lines(st.get(), Shown(c, &al)).size() <= (size_t)kLines, "still within the lines");
    // installed, no status yet: the file's relays, unchecked
    const auto ns = CoopState(true, false);
    const std::vector<Line> fresh = Lines(ns.get(), c);
    CHECK(fresh.front().text.find("nothing yet") != std::string::npos && fresh[1].text == "D2R Rooms: not checked yet" && fresh[2].text == "Mine: not checked yet",
          "no status file: the plugin's line says so, the relays unchecked");
    // not installed: says so, where it looked, how to get it
    const auto ni = CoopState(false);
    const std::vector<Line> missing = Lines(ni.get(), c);
    CHECK(missing.size() == 3 && missing[0].tone == Tone::Warn && missing[1].text == ni->dir && missing[2].text.find("Setup") != std::string::npos, "not installed: three lines");
    CHECK(Lines(nullptr, c).size() == 1, "not read yet: one line");
    // ages
    CHECK(AgeText(0) == "just now" && AgeText(5) == "5 min ago" && AgeText(125) == "2 h ago" && AgeText(-1) == "at a time not known", "ages");
    // every line of the page fits its place in the panel's own painter (the Small face, 18 px)
    for (const Line& l : lines) CHECK(l.text.size() < 120, "a line is short enough for the page");
}

static void TestCoopModel() {
    // the hit zones: the switch, < and > of the two choices; the value boxes and a fourth row are nothing; not on other pages
    float u, v;
    Centre(kToggle(coop::kEnabled), &u, &v);
    CHECK((HitTest(kPageCoop, u, v) == Hit{Kind::Coop, coop::kEnabled, 1}), "the bridge's switch");
    CHECK(HitTest(kPageVideo, u, v).kind != Kind::Coop && HitTest(kPageView, u, v).kind != Kind::Coop, "not on another page");
    for (int r = coop::kMode; r < kCoopRows; ++r) {
        Centre(kDec(r), &u, &v);
        CHECK((HitTest(kPageCoop, u, v) == Hit{Kind::Coop, r, -1}), "a choice's <");
        Centre(kInc(r), &u, &v);
        CHECK((HitTest(kPageCoop, u, v) == Hit{Kind::Coop, r, 1}), "a choice's >");
        Centre(kVal(r), &u, &v);
        CHECK(HitTest(kPageCoop, u, v).kind == Kind::None, "its value box is not a button");
    }
    Centre(kVal(kCoopRows), &u, &v);   // (the fourth row is the game's map row: its Party and Names, TestCoopMapRow)
    CHECK(HitTest(kPageCoop, u, v).kind != Kind::Coop, "past the three rows: no relay choice");
    Centre(kCoopLineUnderMap(0), &u, &v);
    CHECK(HitTest(kPageCoop, u, v).kind == Kind::None, "the lines are text");
    CHECK(!Repeats({Kind::Coop, coop::kMode, 1}), "a held trigger steps a choice once (each step is a write)");
    for (int i = 0; i < coop::kLines; ++i) CHECK(kCoopLine(i).y >= RowY(kCoopRows - 1, -1) + kRowStep - 5 && kCoopLine(i).y + kCoopLine(i).h <= kStatus.y, "the lines between the rows and the status line");

    // a click writes at once: one edit, shown amber at once, nothing more until the thread has done it
    const auto st = CoopState();
    Model m = OnPage(SnapCoop(st), kPageCoop);
    CHECK(m.CoopReady() && !m.CoopBusy() && m.CoopResult() == Result::None, "the page is ready");
    Action a = m.Click({Kind::Coop, coop::kMode, 1});
    CHECK(a.what == Do::Coop && (a.coop == coop::Edit{"mode", "always", 1}), "> on the mode: [relay] mode = always, the first edit");
    CHECK(m.CoopBusy() && m.CoopShown().mode == "always" && m.CoopResult() == Result::Saving && !m.Dirty(), "shown at once, on its way; d2r_vr.ini's draft untouched");
    CHECK(m.Click({Kind::Coop, coop::kUse, 1}).what == Do::Nothing && m.Click({Kind::Coop, coop::kEnabled, 1}).what == Do::Nothing, "one at a time");
    CHECK(m.Click({Kind::Apply, -1, 0}).what == Do::Nothing, "Apply has nothing to do with it");
    auto done = std::make_shared<coop::State>(*st);
    done->cfg.mode = "always";
    done->written = 1;
    m.Observe(SnapCoop(done));
    CHECK(!m.CoopBusy() && m.CoopResult() == Result::Saved && m.CoopShown().mode == "always", "the thread's answer: saved, the file's choice");
    CHECK(std::string(StatusText(m)).find("next CREATE GAME") != std::string::npos, "the status line: when it counts");
    a = m.Click({Kind::Coop, coop::kUse, 1});
    CHECK(a.what == Do::Coop && (a.coop == coop::Edit{"use", "D2R Rooms", 2}), "the next edit: the relay to host on, sequence 2");
    auto failed = std::make_shared<coop::State>(*done);
    failed->written = 2;
    failed->writeFailed = true;
    m.Observe(SnapCoop(failed));
    CHECK(!m.CoopBusy() && m.CoopResult() == Result::Failed && m.CoopShown().use.empty(), "a failed write: said, the file's choice shown again");
    CHECK(std::string(StatusText(m)).find("Could not write") != std::string::npos, "the status line says it failed");
    a = m.Click({Kind::Coop, coop::kEnabled, 1});
    CHECK(a.what == Do::Coop && a.coop.sequence == 3, "again");
    m.CoopSubmitFailed(3);
    CHECK(!m.CoopBusy() && m.CoopResult() == Result::Failed && m.CoopShown().enabled, "not handed to the thread: failed, nothing changed");

    // the bridge off: its two choices do nothing (as on Settings' tab); the switch still works
    auto off = std::make_shared<coop::State>(*st);
    off->cfg.enabled = false;
    Model o = OnPage(SnapCoop(off), kPageCoop);
    CHECK(o.Click({Kind::Coop, coop::kMode, 1}).what == Do::Nothing && o.Click({Kind::Coop, coop::kUse, -1}).what == Do::Nothing, "off: no mode, no relay");
    CHECK((o.Click({Kind::Coop, coop::kEnabled, 1}).coop == coop::Edit{"enabled", "yes", 1}), "off: the switch turns it on");
    // not installed, or not read yet: nothing to choose
    Model ni = OnPage(SnapCoop(CoopState(false)), kPageCoop);
    CHECK(!ni.CoopReady() && ni.Click({Kind::Coop, coop::kEnabled, 1}).what == Do::Nothing, "not installed: nothing");
    CHECK(std::string(StatusText(ni)).find("not installed") != std::string::npos, "and the status line says why");
    Model nr = OnPage(Snap(), kPageCoop);
    CHECK(!nr.Coop() && nr.Click({Kind::Coop, coop::kEnabled, 1}).what == Do::Nothing && std::string(StatusText(nr)).find("Reading") != std::string::npos, "not read yet");
    // d2r_vr.ini missing does not matter to D2R Rooms' file
    Model noIni = OnPage(SnapCoop(st, false), kPageCoop);
    CHECK(noIni.Click({Kind::Coop, coop::kEnabled, 1}).what == Do::Coop && std::string(StatusText(noIni)).find("d2r_vr.ini") == std::string::npos, "no d2r_vr.ini: the page still works");
    // a click on another page's place is not the page's
    Model other = OnPage(SnapCoop(st), kPageVideo);
    CHECK(other.Click({Kind::Coop, coop::kEnabled, 1}).what == Do::Nothing, "only on the Co-op page");
    // a new panel after an old one's edits: its first edit is past the thread's last
    auto later = std::make_shared<coop::State>(*st);
    later->written = 9;
    Model again = OnPage(SnapCoop(later), kPageCoop);
    CHECK(again.Click({Kind::Coop, coop::kEnabled, 1}).coop.sequence == 10, "the sequence goes on from the thread's last");
    // the revision moves with a new reading (the picture follows the plugin's status)
    Model r = OnPage(SnapCoop(st), kPageCoop);
    const uint64_t rev = r.revision;
    r.Observe(SnapCoop(st));
    CHECK(r.revision == rev, "the same reading: no repaint");
    r.Observe(SnapCoop(CoopState()));
    CHECK(r.revision != rev, "a new one: repainted");
}

// [openxr] headset_map_party: the Co-op page's row "The game's map shows" - the game's own Show Party / Show Party Names (hset_party.h MapShow)
// a map row's tick box: 1 ticked, 0 not, -1 not there (its word Party / Names, the Check part)
static int MapTick(const Scene& sc, int what) {
    for (const Item& i : sc)
        if (i.type == Item::Type::Button && i.r.y == RowY(kMapRow, -1) && i.r.x == kMapBtn(what).x && i.part == Part::Check) return i.selected ? 1 : 0;
    return -1;
}
static void TestCoopMapRow() {
    // the key: on as shipped, no row of the table
    const Def& key = kDefs[kKeyMapPartyOn];
    CHECK(!wcscmp(key.section, L"openxr") && !wcscmp(key.key, L"headset_map_party") && IsToggle(key) && key.def == 1.0f && key.page == kNoPage,
          "[openxr] headset_map_party: on as shipped, no row");
    CHECK(party::kMapCmd[party::kMapParty] == 10 && party::kMapCmd[party::kMapNames] == 11, "the game's key commands: 10 Show Party, 11 Show Party Names");
    // the place: under the three rows, the two switches apart and inside, the fewer lines under it above the status line
    CHECK(kMapRow == kCoopRows && RowY(kMapRow, -1) - 5 >= RowY(kCoopRows - 1, -1) + kRowStep - 5, "the fourth row");
    CHECK(Inside(kMapBtn(0)) && Inside(kMapBtn(1)) && !Overlap(kMapBtn(0), kMapBtn(1)) && kMapBtn(0).x >= 584, "the two switches inside, apart, right of the words");
    CHECK(kCoopLineUnderMap(0).y >= RowY(kMapRow, -1) + kRowStep - 5, "the lines under the map row");
    CHECK(kCoopLineUnderMap(kCoopLinesUnderMap - 1).y + kCoopLineUnderMap(kCoopLinesUnderMap - 1).h <= kStatus.y, "and above the status line");
    float u, v;
    for (int w = 0; w < party::kMapCount; ++w) {
        Centre(kMapBtn(w), &u, &v);
        CHECK((HitTest(kPageCoop, u, v) == Hit{Kind::MapShow, w, 1}), "Party / Names hit on the Co-op page");
        CHECK(HitTest(kPageParty, u, v).kind != Kind::MapShow && HitTest(kPageVideo, u, v).kind != Kind::MapShow, "not on another page");
    }
    CHECK(!Repeats({Kind::MapShow, 0, 1}), "a held trigger flips it once");
    // the model: a press is the game's command, nothing of the ini; shown flipped (amber) until the game shows it, or kWaitMs
    Model m = OnPage(SnapCoop(CoopState()), kPageCoop);
    CHECK(m.MapShowOn() && m.MapShown(0) == -1, "on; nothing read yet");
    Action a = m.Click({Kind::MapShow, party::kMapParty, 1});
    CHECK(a.what == Do::Nothing, "not known: a press does nothing");
    m.SetMapShow({0, 1}, 1000.0);
    CHECK(m.GameMap().party == 0 && m.MapShown(party::kMapParty) == 0 && m.MapShown(party::kMapNames) == 1, "the game's values shown");
    Scene sc = Compose(m, {});
    CHECK(SceneHas(sc, "The game's map shows") && MapTick(sc, 0) == 0 && MapTick(sc, 1) == 1 && MapButtons(sc) == 2, "the row: Party not ticked, Names ticked");
    CHECK(SceneHas(sc, "allies on no map"), "Show Party off: the row says what it costs");
    bool inside = true;
    for (const Item& i : sc) if (i.type == Item::Type::Text && i.r.y >= kRowY0 && i.r.y < kStatus.y && i.r.y + i.r.h > kStatus.y) inside = false;
    CHECK(inside, "every line above the status line, the map row there");
    a = m.Click({Kind::MapShow, party::kMapParty, 1});
    CHECK(a.what == Do::MapShow && a.mapShow == party::kMapParty && !m.Dirty(), "a press: the game's command for Show Party, the draft untouched");
    CHECK(m.MapBusy() && m.MapShown(party::kMapParty) == 1, "shown flipped at once");
    sc = Compose(m, {});
    bool amber = false, waiting = true;
    for (const Item& i : sc)
        if (i.type == Item::Type::Button && i.r.y == RowY(kMapRow, -1)) {
            if (i.text == "Show Party" && i.selected && i.colour == Role::Warn) amber = true;
            if (i.enabled) waiting = false;
        }
    CHECK(amber && waiting, "amber, both switches wait");
    CHECK(m.Click({Kind::MapShow, party::kMapNames, 1}).what == Do::Nothing, "no second press while one is on its way");
    m.SetMapShow({0, 1}, 1500.0);
    CHECK(m.MapBusy(), "the game not there yet: still waiting");
    m.SetMapShow({1, 1}, 1600.0);
    CHECK(!m.MapBusy() && m.MapShown(party::kMapParty) == 1, "the game flipped it: shown as it is");
    a = m.Click({Kind::MapShow, party::kMapNames, 1});
    CHECK(a.what == Do::MapShow && a.mapShow == party::kMapNames, "Names next");
    m.SetMapShow({1, 1}, 1600.0 + party::kWaitMs + 1.0);
    CHECK(!m.MapBusy() && m.MapShown(party::kMapNames) == 1, "the game did not take it in time: its value again");
    CHECK(m.Click({Kind::MapShow, 2, 1}).what == Do::Nothing && m.Click({Kind::MapShow, -1, 1}).what == Do::Nothing, "no third switch");
    // another page: nothing
    Model p = OnPage(SnapCoop(CoopState()), kPageParty);
    p.SetMapShow({1, 1}, 0.0);
    CHECK(p.Click({Kind::MapShow, 0, 1}).what == Do::Nothing, "not from the Party page");
    // the key off: no row, no press, the relay's lines where they were
    Snapshot off = SnapCoop(CoopState());
    off.values[kKeyMapPartyOn] = 0.0f;
    off.file[kKeyMapPartyOn] = 0.0f;
    Model o = OnPage(off, kPageCoop);
    o.SetMapShow({0, 0}, 0.0);
    CHECK(!o.MapShowOn() && o.Click({Kind::MapShow, 0, 1}).what == Do::Nothing, "off: a press does nothing");
    sc = Compose(o, {});
    bool lineAtOld = false;
    for (const Item& i : sc) lineAtOld = lineAtOld || (i.type == Item::Type::Text && i.r.y == kCoopLine(0).y);
    CHECK(MapButtons(sc) == 0 && !SceneHas(sc, "The game's map shows") && lineAtOld, "off: no row, the lines in their old place");
    // the plugin not there: the map row still is (the game's own settings, D2R Rooms or not)
    Model n = OnPage(SnapCoop(CoopState(false)), kPageCoop);
    n.SetMapShow({1, 0}, 0.0);
    sc = Compose(n, {});
    CHECK(MapButtons(sc) == 2 && MapTick(sc, 1) == 0 && MapTick(sc, 0) == 1 && CoopButtons(sc) == 0, "no D2R Rooms: the map row alone");
    bool clear = true;
    for (const Item& i : sc) if (i.type == Item::Type::Text && i.r.y < RowY(kMapRow, -1) - 5 && i.r.y + i.r.h > RowY(kMapRow, -1) - 5) clear = false;
    CHECK(clear, "the reason's lines above the map row");
    CHECK(std::string(party::MapDetail({1, 1})) != party::MapDetail({0, 1}) && std::string(party::MapDetail({-1, -1})) != party::MapDetail({1, 1}), "the detail follows the game");
}

static void TestCoopScene() {
    const auto st = CoopState();
    Model m = OnPage(SnapCoop(st), kPageCoop);
    Scene sc = Compose(m, {});
    CHECK(SceneHas(sc, "Co-op bridge") && SceneHas(sc, "Go through a relay") && SceneHas(sc, "Host my rooms on"), "the three rows");
    CHECK(SceneHas(sc, "First that answers") && SceneHas(sc, "Auto") && SceneHas(sc, "tried first") && SceneHas(sc, "You host room K7QX"), "their values and what the plugin knows");
    CHECK(SceneHas(sc, "Co-op") && CoopButtons(sc) == 5, "the switch and two < > pairs");
    bool sw = false, less = false, more = false, inside = true;
    for (const Item& i : sc) {
        if (i.type == Item::Type::Button && i.part == Part::Switch && i.r.y == RowY(0, -1) && i.selected && i.enabled) sw = true;
        if (i.type == Item::Type::Button && i.part == Part::Less && i.text == "<" && i.enabled) less = true;
        if (i.type == Item::Type::Button && i.part == Part::More && i.text == ">" && i.enabled) more = true;
        if (i.type == Item::Type::Text && i.r.y >= kRowY0 && i.r.y < kStatus.y && i.r.y + i.r.h > kStatus.y) inside = false;
    }
    CHECK(sw && less && more, "the parts the game look draws its own art for (Switch, Less, More)");
    CHECK(inside, "every line above the status line");
    // the hovered < is lit
    float u, v;
    Centre(kInc(coop::kMode), &u, &v);
    bool hot = false;
    for (const Item& i : Compose(m, HitTest(kPageCoop, u, v))) hot = hot || (i.type == Item::Type::Button && i.hot && i.text == ">");
    CHECK(hot, "the button under the beam is lit");
    // on its way: amber, the buttons wait
    m.Click({Kind::Coop, coop::kMode, 1});
    sc = Compose(m, {});
    bool amber = false, waiting = true;
    for (const Item& i : sc) {
        if (i.type == Item::Type::Text && i.text == "Always" && i.colour == Role::Warn) amber = true;
        if (i.type == Item::Type::Button && i.part == Part::Switch && i.enabled) waiting = false;
    }
    CHECK(amber && waiting && SceneHas(sc, "In force until your next CREATE GAME"), "amber, the switch waits, the plugin's choices in force shown");
    // the bridge off: its two choices are grey and not usable
    auto off = std::make_shared<coop::State>(*st);
    off->cfg.enabled = false;
    sc = Compose(OnPage(SnapCoop(off), kPageCoop), {});
    int usable = 0;
    for (const Item& i : sc) if (i.type == Item::Type::Button && (i.part == Part::Less || i.part == Part::More) && i.enabled) ++usable;
    CHECK(usable == 0 && SceneHas(sc, "Off"), "off: < and > greyed");
    // not installed: no buttons, the reason, a warning status line
    sc = Compose(OnPage(SnapCoop(CoopState(false)), kPageCoop), {});
    CHECK(CoopButtons(sc) == 0 && SceneHas(sc, "not installed") && SceneHas(sc, "Setup"), "not installed: the page offers nothing and says why");
    bool warnLine = false;
    for (const Item& i : sc) warnLine = warnLine || (i.type == Item::Type::Text && i.r.y == kStatus.y && i.colour == Role::Warn);
    CHECK(warnLine, "and the status line is amber");
    // the panel's own painter: every Co-op picture its own
    std::vector<uint32_t> a, b, c, d;
    Model pm = OnPage(SnapCoop(st), kPageCoop);
    CHECK(Paint(pm, {}, a), "painted");
    pm.Click({Kind::Coop, coop::kEnabled, 1});
    Paint(pm, {}, b);
    Paint(OnPage(SnapCoop(CoopState(false)), kPageCoop), {}, c);
    Paint(OnPage(Snap(), kPageCoop), {}, d);
    CHECK(a != b && a != c && c != d && a != d, "the page, a click on it, not installed, not read yet: four pictures");
}

static void TestCoopStore() {
    const std::wstring dir = g_dir + L"\\plugins";
    CreateDirectoryW(dir.c_str(), nullptr);
    const std::wstring ini = dir + L"\\d2r-rooms.ini", dll = dir + L"\\d2rl-d2r-rooms.dll", status = dir + L"\\d2r-rooms-status.json";
    DeleteFileW(ini.c_str());
    DeleteFileW(dll.c_str());
    DeleteFileW(status.c_str());
    // no plugin: not installed, nothing written
    auto st = store::LoadCoop(dir.c_str(), Utc("2026-10-30T15:10:00Z"));
    CHECK(st && !st->installed && !st->iniThere && !st->statusThere && st->cfg.relays.size() == 1, "an empty folder: not installed, the plugin's default list");
    std::string why;
    CHECK(!store::WriteCoop(dir.c_str(), {"enabled", "no"}, &why) && !Exists(ini) && why.find("not installed") != std::string::npos, "no plugin: nothing written, and why");
    // the plugin there, no ini yet: the plugin's own default text is written with the key in it
    Spit(dll, "MZ");
    CHECK(store::WriteCoop(dir.c_str(), {"mode", "never"}, &why), "written");
    std::string text = Slurp(ini);
    CHECK(text.find("; D2R Rooms relays.") == 0 && text.find("mode = never\n") != std::string::npos && text.find("mode = auto") == std::string::npos &&
              roomsbridge::ParseIni(text).mode == "never" && roomsbridge::ParseIni(text).relays.size() == 1,
          "no file: the plugin's default text, with mode = never");
    CHECK(!Exists(ini + L".tmp"), "no .tmp left");
    // the player's own file: only that key's line changes, CRLF and his comments kept
    Spit(ini, kRoomsIni);
    CHECK(store::WriteCoop(dir.c_str(), {"use", "Mine"}, &why), "use written");
    text = Slurp(ini);
    std::string want = kRoomsIni;
    want.replace(want.find("use =\r\n"), 7, "use = Mine\r\n");
    CHECK(text == want, "use = Mine: that line alone, his comments and CRLF kept");
    CHECK(store::WriteCoop(dir.c_str(), {"enabled", "no"}, &why) && store::WriteCoop(dir.c_str(), {"use", ""}, &why), "two more");
    const roomsbridge::Config back = roomsbridge::ParseIni(Slurp(ini));
    CHECK(!back.enabled && back.use.empty() && back.mode == "auto" && back.relays.size() == 2 && back.relays[1].key == "secret-key", "the plugin reads them back; the relays and the key untouched");
    CHECK(Slurp(ini).find("use =\r\n") != std::string::npos && Slurp(ini).find("enabled = no\r\n") != std::string::npos, "empty use is 'use =', as the plugin writes it");
    CHECK(!store::WriteCoop(dir.c_str(), {"use", "x\r\n[relay]\r\nenabled = yes"}, &why) && roomsbridge::ParseIni(Slurp(ini)).enabled == false, "a value that is not one is refused");
    // reading: the ini, the status and its age
    Spit(status, kRoomsStatus);
    st = store::LoadCoop(dir.c_str(), Utc("2026-10-30T15:10:00Z"), 4, true);
    CHECK(st->installed && st->iniThere && !st->cfg.enabled && st->statusThere && st->status.plugin == "0.9.7" && st->status.relays.size() == 2 && st->ageMin == 3 &&
              st->written == 4 && st->writeFailed,
          "the folder read: the file's choices, the plugin's status, 3 min old, the last write's fate");
    CHECK(st->dir.size() > 8 && st->dir.compare(st->dir.size() - 8, 8, "\\plugins") == 0, "the folder named for the page");
    Spit(status, "{\"plugin\":\"0.9.7\",\"rel");   // half a file
    CHECK(!store::LoadCoop(dir.c_str(), 0)->statusThere, "half a status file: not there yet");

    // the thread: the panel's first reading at once, an edit carried out and logged, a change of the folder picked up
    Spit(ini, kRoomsIni);
    std::string later = kRoomsStatus;   // (a time ahead: its age stays 0 while the thread runs, so a reading changes only with the files)
    later.replace(later.find("2026-10-30T15:06:48Z"), 20, "2099-01-01T00:00:00Z");
    Spit(status, later);
    const std::wstring path = g_dir + L"\\coop_thread.ini";
    Spit(path, "[openxr]\r\nlaser=1\r\n");
    static std::vector<std::string> said;
    said.clear();
    store::SetLogger([](const char* s) { said.push_back(s); });
    store::SetRoomsDir(dir.c_str());
    store::Start(path.c_str());
    Snapshot s = store::Read();
    CHECK(s.coop && s.coop->installed && s.coop->statusThere && s.coop->cfg.enabled, "the first reading is there at once");
    const uint64_t base = s.coop->written;
    CHECK(store::SubmitCoop({"mode", "always", base + 1}), "an edit is taken");
    for (int i = 0; i < 80 && store::Read().coop->written != base + 1; ++i) Sleep(50);
    s = store::Read();
    CHECK(s.coop->written == base + 1 && !s.coop->writeFailed && s.coop->cfg.mode == "always", "carried out, the file read again");
    CHECK(roomsbridge::ParseIni(Slurp(ini)).mode == "always" && Slurp(ini).find("; keep this\r\n") != std::string::npos, "the file has it, his lines kept");
    bool logged = false;
    for (const std::string& l : said) logged = logged || l.find("Co-op: [relay] mode = always written to d2r-rooms.ini") != std::string::npos;
    CHECK(logged, "one log line");
    CHECK(s.ready && std::fabs(s.values[KeyOf(L"laser")] - 1.0f) < 1e-4f, "d2r_vr.ini's side as before");
    CHECK(!store::SubmitCoop({"relays", "x", base + 2}) && !store::SubmitCoop({"mode", "always", 0}), "not a [relay] key, or no sequence: refused");
    // an edit in Notepad shows up; the plugin's status too
    std::string t = Slurp(ini);
    t.replace(t.find("enabled = yes"), 13, "enabled = no ");
    Spit(ini, t);
    bool seen = false;
    for (int i = 0; i < 60 && !seen; ++i) {
        seen = !store::Read().coop->cfg.enabled;
        if (!seen) Sleep(50);
    }
    CHECK(seen, "an outside edit of d2r-rooms.ini is picked up");
    const auto before = store::Read().coop;
    Sleep(1100);
    CHECK(store::Read().coop == before, "nothing changed: the same reading (no repaint)");
    DeleteFileW(dll.c_str());
    seen = false;
    for (int i = 0; i < 60 && !seen; ++i) {
        seen = !store::Read().coop->installed;
        if (!seen) Sleep(50);
    }
    CHECK(seen, "the plugin taken away: the page says so");
    store::Stop();
    store::Join(3000);
    store::SetLogger(nullptr);
    store::SetRoomsDir(nullptr);
    for (const std::wstring& f : {ini, dll, status, ini + L".tmp"}) DeleteFileW(f.c_str());
    RemoveDirectoryW(dir.c_str());
}

// -- the World tab: the world's touch on four pages (Contact, Monsters react, Grab, More) --------------------------------------------------
static void TestWorld() {
    // the rows, in the order asked, with D2R VR Settings' defaults; every one live
    struct Want { int page; const wchar_t* section; const wchar_t* key; float def; };
    const Want rows[] = {
        {kPageWorld, L"weight", L"wall_contact_mode", 0}, {kPageWorld, L"weight", L"world_contact_hands", 0}, {kPageWorld, L"weight", L"own_body", 0},
        {kPageWorld, L"weight", L"monster_bodies", 0},
        {kPageWorld, L"weight", L"monster_shields", 0},
        {kPageWorldReact, L"gameplay", L"melee_touch", 0}, {kPageWorldReact, L"weight", L"strike_by_force", 0}, {kPageWorldReact, L"weight", L"monster_ragdoll", 0},
        {kPageWorldReact, L"weight", L"monster_ragdoll_all", 0}, {kPageWorldReact, L"weight", L"knock_down", 0}, {kPageWorldReact, L"weight", L"stab_in", 0},
        {kPageWorldReact, L"weight", L"impale_drag", 0},
        {kPageWorldGrab, L"weight", L"grab_bodies", 0}, {kPageWorldGrab, L"weight", L"npc_bodies", 0}, {kPageWorldGrab, L"weight", L"grab_throw", 0},
        {kPageWorldGrab, L"weight", L"grab_balance", 1}, {kPageWorldGrab, L"weight", L"grab_items", 0}, {kPageWorldGrab, L"weight", L"grab_props", 0},
        {kPageWorldGrab, L"weight", L"knock_props", 0},
        {kPageWorldMore, L"weight", L"strength", 100}, {kPageWorldMore, L"weight", L"skeleton_bones_max", 256}, {kPageWorldMore, L"hands", L"throw_gesture", 0},
        {kPageWorldMore, L"gameplay", L"shield_smite", 0},
    };
    int at[kPageCount] = {};
    for (const Want& w : rows) {
        const int k = IndexOf(w.section, w.key);
        CHECK(k >= 0 && KeyAt(w.page, at[w.page]++) == k, "a World row in its place");
        if (k < 0) continue;
        CHECK(kDefs[k].live && kDefs[k].def == w.def && kDefs[k].type == DefType::Number, "live, the default D2R VR Settings has");
    }
    for (int p = kPageWorld; p < kPageWorld + kWorldPages; ++p) CHECK(RowsOn(p) == at[p] && KeyAt(p, at[p]) < 0, "no other row on a World page");
    CHECK(RowsOn(kPageWorld) == 5 && RowsOn(kPageWorldReact) == 7 && RowsOn(kPageWorldGrab) == 7 && RowsOn(kPageWorldMore) == 4, "5, 7, 7 and 4 rows");
    const int touch = IndexOf(L"gameplay", L"melee_touch");
    CHECK(KeyAt(kPageMelee, 0) == touch && KeyAt(kPageWorldReact, 0) == touch && kDefs[touch].page == kPageMelee && kDefs[touch].also == kPageWorldReact,
          "Hit by touch: one key, a row on Melee and on Monsters react");
    const int str = IndexOf(L"weight", L"strength"), bones = IndexOf(L"weight", L"skeleton_bones_max");
    CHECK(kDefs[str].min == 10 && kDefs[str].max == 500 && kDefs[str].step == 5 && Normalize(str, 123) == 125 && Normalize(str, 900) == 500, "strength: 10 - 500 % by 5");
    CHECK(kDefs[bones].min == 64 && kDefs[bones].max == 1024 && kDefs[bones].step == 16 && Normalize(bones, 256) == 256 && Normalize(bones, 260) == 256 &&
              Normalize(bones, 2000) == 1024,
          "skeleton bones: 64 - 1024 by 16, as the Settings slider");
    // names: the tab one, its pages theirs; a page's name fits its button, a row's two lines fit the row (the faces the panel paints them in)
    CHECK(!std::strcmp(kTabNames[kTabWorld], "World") && TabOf(kPageWorldGrab) == kTabWorld && TabPage(kTabWorld) == kPageWorld && TabOf(kPageGuide) == kTabGuide &&
              TabPage(kTabGuide) == kPageGuide && TabOf(kPageVibration) == kTabControls + 1,
          "the World tab holds the four pages; Guide the last tab");
    for (int i = 0; i < kWorldPages; ++i) CHECK(GdiWidth(kPageNames[kPageWorld + i], 30, FW_SEMIBOLD) <= kWorldSub(i).w - 16, "a World page's name fits its button");
    for (const Want& w : rows) {
        const int k = IndexOf(w.section, w.key);
        if (k < 0) continue;
        CHECK(GdiWidth(kDefs[k].label, 26, FW_NORMAL) <= 530, "a World row's name fits (the normal face)");
        CHECK(GdiWidth(kDefs[k].detail, 22, FW_NORMAL) <= 530, "and the line under it");
    }
    // places: the four buttons under the tabs, above the first row, apart; seven rows above the status line
    for (int i = 0; i < kWorldPages; ++i) {
        CHECK(Inside(kWorldSub(i)) && kWorldSub(i).y >= kTab(0).y + kTab(0).h && kWorldSub(i).y + kWorldSub(i).h <= RowY(0, kPageWorld) - 5, "a World button between the tabs and the rows");
        if (i + 1 < kWorldPages) CHECK(!Overlap(kWorldSub(i), kWorldSub(i + 1)), "apart");
        float u, v;
        Centre(kWorldSub(i), &u, &v);
        for (int p = kPageWorld; p < kPageWorld + kWorldPages; ++p) CHECK((HitTest(p, u, v) == Hit{Kind::Tab, kPageWorld + i, 0}), "a World button goes to its page, from any of them");
        CHECK(HitTest(kPageBelt, u, v).kind != Kind::Tab, "not on another page");
    }
    for (int r = 0; r < kRowsMax; ++r) {
        CHECK(Inside(kToggle(r, kPageWorldGrab)) && !Overlap(kToggle(r, kPageWorldGrab), kStatus), "a World row inside, above the status line");
        if (r + 1 < kRowsMax) CHECK(!Overlap(kToggle(r, kPageWorldGrab), kToggle(r + 1, kPageWorldGrab)), "World rows apart");
        const int key = KeyAt(kPageWorldGrab, r);
        float u, v;
        Centre(kToggle(r, kPageWorldGrab), &u, &v);
        CHECK((HitTest(kPageWorldGrab, u, v) == Hit{Kind::Change, key, 1}), "a World row's switch is hit");
    }
    {   // the sliders' steppers
        float u, v;
        Centre(kInc(0, kPageWorldMore), &u, &v);
        CHECK((HitTest(kPageWorldMore, u, v) == Hit{Kind::Change, str, 1}), "strength +");
        Centre(kDec(1, kPageWorldMore), &u, &v);
        CHECK((HitTest(kPageWorldMore, u, v) == Hit{Kind::Change, bones, -1}), "bones -");
    }
    // the model: the tab opens Contact, a button another page; a click is written by itself a moment later, alone
    Model m;
    m.Open(Snap());
    float u, v;
    Centre(kTab(kTabWorld), &u, &v);
    m.Click(HitTest(m.page, u, v));
    CHECK(m.page == kPageWorld, "the World tab opens Contact");
    Centre(kWorldSub(2), &u, &v);
    m.Click(HitTest(m.page, u, v));
    CHECK(m.page == kPageWorldGrab, "the Grab button");
    const int grab = IndexOf(L"weight", L"grab_bodies");
    m.Click({Kind::Change, grab, 1});
    CHECK(m.Get()[grab] == 1.0f && m.Dirty() && m.LiveOnly(), "ticked: a live change");
    CHECK(m.Live(1000.0).what == Do::Nothing, "not written at once");
    const Action a = m.Live(2000.0);
    CHECK(a.what == Do::Save && a.request.changed == Bit(grab) && a.request.values[grab] == 1.0f, "a moment later: that key alone");
    m.Click({Kind::Change, bones, 1});
    CHECK(m.Get()[bones] == 256.0f, "nothing while the save is on its way");
    // the scene: the four buttons, the page's lit, the rows' names in the normal face
    Model sm = OnPage(Snap(), kPageWorldReact);
    const Scene sc = Compose(sm, {});
    int buttons = 0, lit = 0, normalNames = 0, tabLit = 0;
    for (const Item& i : sc) {
        for (int k = 0; k < kWorldPages; ++k)
            if (i.type == Item::Type::Button && i.r.x == kWorldSub(k).x && i.r.y == kWorldSub(k).y) { ++buttons; if (i.selected) lit = k + 1; }
        if (i.type == Item::Type::Text && i.face == Face::Normal && i.text == DefLabel(touch)) ++normalNames;
        if (i.type == Item::Type::Button && i.part == Part::Tab && i.selected) tabLit = i.text == "World" ? 1 : 2;
    }
    CHECK(buttons == 4 && lit == 2 && normalNames == 1 && tabLit == 1, "four buttons, Monsters react lit, the World tab lit, the rows' names in the normal face");
    CHECK(std::string(StatusText(sm)).find("applies by itself") != std::string::npos, "the status line: each change by itself");
    // the store: a World key written alone, the rest of the file as it was, the first backup kept
    const std::wstring path = g_dir + L"\\world.ini";
    DeleteFileW((path + L".before-headset-menu").c_str());
    Spit(path, "[weight]\r\n; mine\r\ngrab_bodies=0\r\nstrength=150\r\n[gameplay]\r\nmelee_touch=1\r\n");
    Snapshot s = store::LoadSnapshot(path.c_str());
    CHECK(s.values[str] == 150.0f && s.values[touch] == 1.0f && s.values[IndexOf(L"weight", L"grab_balance")] == 1.0f, "read: the file's, a missing key its default");
    std::string why;
    CHECK(store::SaveRequest(path.c_str(), Req({{grab, 1.0f}}, s), &why) == Result::Saved, "saved");
    CHECK(Slurp(path) == "[weight]\r\n; mine\r\ngrab_bodies=1\r\nstrength=150\r\n[gameplay]\r\nmelee_touch=1\r\n", "only that line changed");
    CHECK(Slurp(path + L".before-headset-menu").find("grab_bodies=0") != std::string::npos, "the file before the panel's first write kept");
    s = store::LoadSnapshot(path.c_str());
    CHECK(store::SaveRequest(path.c_str(), Req({{bones, 512.0f}}, s), &why) == Result::Saved && Slurp(path).find("skeleton_bones_max=512") != std::string::npos,
          "a missing key is added to its section");
    CHECK(Slurp(path + L".before-headset-menu").find("grab_bodies=0") != std::string::npos, "the backup stays the first one");
    DeleteFileW(path.c_str());
    DeleteFileW((path + L".before-headset-menu").c_str());
}

// --dump: the Co-op page in the panel's own painter (as it stands, a mode on its way, the plugin not installed).
static void DumpCoop(const std::string& dir) {
    std::vector<uint32_t> px;
    Model m = OnPage(SnapCoop(CoopState()), kPageCoop);
    m.SetMapShow({0, 1}, 0.0);   // the game's map row: Show Party off, its names on
    float u, v;
    Centre(kInc(coop::kUse), &u, &v);
    Paint(m, HitTest(kPageCoop, u, v), px);
    WriteBmp(dir + "/hset_page_coop.bmp", px);
    m.Click({Kind::Coop, coop::kMode, 1});
    m.Click({Kind::MapShow, party::kMapParty, 1});
    Paint(m, {}, px);
    WriteBmp(dir + "/hset_page_coop_pending.bmp", px);
    Model miss = OnPage(SnapCoop(CoopState(false)), kPageCoop);
    miss.SetMapShow({1, 1}, 0.0);
    Paint(miss, {}, px);
    WriteBmp(dir + "/hset_page_coop_missing.bmp", px);
}

// -- 17. The Party page: the players in the game and the game's own Party panel buttons (vr/hset_party.h, vr/party_cmd.h) ---------------------
// No tab of its own: the Co-op page's Party button (the bottom bar) opens it, Relay goes back. A player's button is what the game's panel shows
// for the state the game keeps (0 Invite, 2 Accept, 4 Cancel invite; none in a party); a press is one Do::Party for the plugin, then the buttons
// wait for the game's answer. [openxr] headset_party (on as shipped) switches it.
static party::Member Mate(uint32_t id, const char* name, uint32_t state, bool same = false) {
    party::Member m;
    m.id = id;
    m.name = name;
    m.cls = 3;
    m.level = 24;
    m.state = state;
    m.sameParty = same;
    return m;
}
static party::View Roster(bool inParty, std::initializer_list<party::Member> others) {
    party::View v;
    v.known = true;
    v.inParty = inParty;
    v.others = others;
    return v;
}
static Model PartyPage(bool on = true) {
    Model m = OnPage(SnapWith({{kKeyPartyOn, on ? 1.0 : 0.0}}), kPageCoop);
    m.Click({Kind::Tab, kPageParty, 0});
    return m;
}
static bool HasLabel(const Scene& sc, const std::string& t, Item* got = nullptr) {
    for (const Item& it : sc)
        if (it.type != Item::Type::Fill && it.text == t) { if (got) *got = it; return true; }
    return false;
}
// The Video page's rows (Serg 2026-11-08): 3D in the headset writes what Settings' native list writes; Sky / Fog drawn by step none, our effect,
// the game's over two keys each (vr/draw_by.h), named as Settings names them.
// Serg's 0.207.7 report (2026-11-08): "глаза по очереди - ничего не поменялось". The render type row from his ini's keys, each step applied and
// written to a file as the plugin's store writes it, then read back: each of the five must land in the file as its own keys.
static void TestRenderTypeApply() {
    const std::wstring path = g_dir + L"\\render_type.ini";
    Spit(path, "[openxr]\r\non=1\r\n[stereo]\r\nafr=1\r\npair_per_tick=1\r\nnative_replay=1\r\nreplay_right=1\r\nreplay_ahead=2\r\nsource=2\r\nturn_warp=1\r\n");
    for (int want : {rendertype::kNativeTurns, rendertype::kNativeTwo, rendertype::kNativeOne, rendertype::kNativeTurns, rendertype::kFlatStereo,
                     rendertype::kFlatDepth, rendertype::kNativeOne}) {
        Snapshot s = store::LoadSnapshot(path.c_str());
        CHECK(s.ready, "the render type's ini read");
        Model m = OnPage(s, kPageVideo);
        int now = rendertype::FromKeys(RenderTypeKeys(m.Get()));
        for (int guard = 0; now != want && guard < 8; ++guard) {
            m.Click({Kind::Change, kKeyPairPerTick, want > now ? 1 : -1});
            now = rendertype::FromKeys(RenderTypeKeys(m.Get()));
        }
        CHECK(now == want && m.Dirty(), "the row stepped to the type");
        const Action a = m.Click({Kind::Apply, -1, 0});
        CHECK(a.what == Do::Save, "Apply asks to save");
        std::string why;
        CHECK(store::SaveRequest(path.c_str(), a.request, &why) == Result::Saved, "the type's keys saved");
        const Snapshot back = store::LoadSnapshot(path.c_str());
        CHECK(rendertype::FromKeys(RenderTypeKeys(back.values)) == want, "the file reads back as the type chosen");
        if (want == rendertype::kNativeTurns)
            CHECK(back.values[kKeyPairPerTick] == 0.0f && back.values[kKeyAfr] == 1.0f && back.values[kKeyOpenXrOn] == 1.0f,
                  "by turns: pair_per_tick=0, afr=1, native OpenXR on (what the plugin reads live: xr.cpp byTurns, frame_order NativeByTurns)");
    }
    // ... and in ONE open panel, Apply after Apply (as Serg flipped one pass / two passes, then by turns): the store's answer taken each time
    Spit(path, "[openxr]\r\non=1\r\n[stereo]\r\nafr=1\r\npair_per_tick=1\r\nnative_replay=1\r\nreplay_right=1\r\nreplay_ahead=2\r\nsource=2\r\nturn_warp=1\r\n");
    Model m = OnPage(store::LoadSnapshot(path.c_str()), kPageVideo);
    for (int want : {rendertype::kNativeTwo, rendertype::kNativeOne, rendertype::kNativeTwo, rendertype::kNativeTurns, rendertype::kNativeOne,
                     rendertype::kNativeTurns}) {
        int now = rendertype::FromKeys(RenderTypeKeys(m.Get()));
        for (int guard = 0; now != want && guard < 8; ++guard) {
            m.Click({Kind::Change, kKeyPairPerTick, want > now ? 1 : -1});
            now = rendertype::FromKeys(RenderTypeKeys(m.Get()));
        }
        const Action a = m.Click({Kind::Apply, -1, 0});
        CHECK(a.what == Do::Save, "Apply after Apply asks to save");
        const Result r = store::SaveRequest(path.c_str(), a.request);
        CHECK(r == Result::Saved, "Apply after Apply saved (no conflict with the panel's own last save)");
        Snapshot back = store::LoadSnapshot(path.c_str());
        back.sequence = a.request.sequence;
        back.result = r;
        m.Observe(back);
        CHECK(rendertype::FromKeys(RenderTypeKeys(back.values)) == want && !m.Dirty(), "the file is the type, the panel clean again");
    }
    DeleteFileW(path.c_str());
    {   // the line under the Video rows says when the type takes effect (the row's own grey line before, gone since the seventh row - Serg 2026-11-09
        // "удали эти линии"): one pass after a restart when its hooks were not in at the start, any type changed in the draft; else the cost
        Model w = OnPage(SnapWith({{kKeyOpenXrOn, 1}, {kKeyAfr, 1}, {kKeyPairPerTick, 1}, {kKeyNativeReplay, 1}}), kPageVideo);
        video::Env e;
        e.replayAtStart = true;
        w.SetEnv(e);
        CHECK(!HasLabel(Compose(w, {}), RenderTypeWhen(rendertype::kNativeOne, true)), "one pass, hooks in, unchanged: no line of its own (the cost there)");
        e.replayAtStart = false;
        w.SetEnv(e);
        CHECK(HasLabel(Compose(w, {}), RenderTypeWhen(rendertype::kNativeOne, false)) &&
                  std::string(RenderTypeWhen(rendertype::kNativeOne, false)).find("RESTART") != std::string::npos, "one pass, hooks not in: after a restart");
        w.Click({Kind::Change, kKeyPairPerTick, 1});
        CHECK(HasLabel(Compose(w, {}), RenderTypeWhen(rendertype::kNativeTurns, false)), "by turns: right away, whatever the hooks");
        w.Click({Kind::Change, kKeyPairPerTick, 1});
        CHECK(HasLabel(Compose(w, {}), RenderTypeWhen(rendertype::kFlatStereo, false)), "FlatVR: the game leaves the headset");
    }
}
static void TestVideoRows() {
    TestRenderTypeApply();
    CHECK(drawby::FromKeys(false, true) == drawby::kNone && drawby::FromKeys(true, false) == drawby::kOurs && drawby::FromKeys(true, true) == drawby::kGame,
          "drawn by: the two keys read");
    int on = -1, game = -1;
    // the fog (gameAlone): game_fog=1 is the game's whatever [fog] enabled says; none writes both off, the game's turns our effect's off
    CHECK(drawby::FromKeys(false, true, true) == drawby::kGame && drawby::FromKeys(true, true, true) == drawby::kGame &&
              drawby::FromKeys(true, false, true) == drawby::kOurs && drawby::FromKeys(false, false, true) == drawby::kNone,
          "fog drawn by: game_fog alone");
    {
        int fe = -1, fg = -1;
        drawby::ToKeys(drawby::kNone, 1, &fe, &fg, true);
        CHECK(fe == 0 && fg == 0, "fog none: both off");
        drawby::ToKeys(drawby::kGame, 0, &fe, &fg, true);
        CHECK(fe == 0 && fg == 1, "fog the game's: game_fog 1, ours off");
        drawby::ToKeys(drawby::kOurs, 1, &fe, &fg, true);
        CHECK(fe == 1 && fg == 0, "fog ours: enabled 1, game_fog 0");
    }
    drawby::ToKeys(drawby::kNone, 1, &on, &game);
    CHECK(on == 0 && game == 1, "none keeps the drawn-by key (the choice comes back)");
    drawby::ToKeys(drawby::kOurs, 1, &on, &game);
    CHECK(on == 1 && game == 0, "our effect");
    drawby::ToKeys(drawby::kGame, 0, &on, &game);
    CHECK(on == 1 && game == 1, "the game's");
    CHECK(drawby::Step(drawby::kNone, -1) == drawby::kNone && drawby::Step(drawby::kGame, 1) == drawby::kGame && drawby::Step(drawby::kOurs, 1) == drawby::kGame,
          "the steps stop at the ends");
    {   // the render type (shared/render_type.h, Serg 2026-11-08): the five, in order, read from old inis by their keys
        using namespace rendertype;
        Keys k;
        k.openxrOn = 1; k.afr = 1; k.pairPerTick = 1;
        CHECK(FromKeys(k) == kNativeTwo, "native, both eyes, no native_replay key (0): two passes - the default since 0.214");
        k.nativeReplay = 1;
        CHECK(FromKeys(k) == kNativeOne, "native_replay=1: one pass");
        k.nativeReplay = 0;
        CHECK(FromKeys(k) == kNativeTwo, "native_replay=0: two passes");
        k.pairPerTick = 0;
        CHECK(FromKeys(k) == kNativeTurns, "pair_per_tick 0: eyes by turns, whatever native_replay says");
        Keys f;
        f.afr = 1; f.source = 2;
        CHECK(FromKeys(f) == kFlatStereo, "FlatVR stereo as before (afr)");
        f.afr = 0; f.source = 1;
        CHECK(FromKeys(f) == kFlatDepth, "FlatVR depth as before (source 1)");
        f.source = 0;
        CHECK(FromKeys(f) == kFlatStereo, "mono shows as FlatVR stereo, as Settings always showed it");
        f.source = -1;
        CHECK(FromKeys(f) == kFlatDepth, "no source key, no afr: depth (Settings' default 1)");
        for (int t = 0; t < rendertype::kCount; ++t) {   // each type's keys read back as that type
            Keys w;
            w.openxrOn = 1; w.afr = 1; w.pairPerTick = 1; w.nativeReplay = 1; w.source = 2;
            ToKeys(t, &w);
            CHECK(FromKeys(w) == t, "a type's keys read back as it");
            CHECK(Native(t) == (w.openxrOn == 1), "native types turn [openxr] on, FlatVR's off");
        }
        CHECK(Step(kNativeTwo, -1) == kNativeTwo && Step(kFlatDepth, 1) == kFlatDepth && Step(kNativeOne, 1) == kNativeTurns, "the steps stop at the ends");
        CHECK(std::string(Name(kNativeTwo)) == "Native two passes" && std::string(Name(kFlatDepth)) == "FlatVR depth", "the names in Serg's order");
    }
    {   // the Render type row: by turns -> one pass -> two passes, and on to FlatVR stereo / depth, writing what Settings' list writes
        Model m = OnPage(SnapWith({{kKeyOpenXrOn, 1}, {kKeyAfr, 1}, {kKeyPairPerTick, 0}, {kKeyNativeReplay, 1}, {kKeyReplayRight, 0}, {kKeyReplayAhead, 1}}),
                         kPageVideo);
        CHECK(HasLabel(Compose(m, {}), "Native eyes by turns") && HasLabel(Compose(m, {}), "Render type"), "by turns shown, the row named");
        m.Click({Kind::Change, kKeyPairPerTick, -1});
        CHECK(m.Get()[kKeyPairPerTick] == 1.0f && m.Get()[kKeyAfr] == 1.0f && m.Get()[kKeyNativeReplay] == 1.0f && m.Get()[kKeyOpenXrOn] == 1.0f &&
              m.Get()[kKeyReplayAhead] == 2.0f && m.Dirty(), "one pass: pair_per_tick 1, native_replay 1, replay_ahead 2");
        CHECK(HasLabel(Compose(m, {}), "Native one pass"), "one pass shown");
        m.Click({Kind::Change, kKeyPairPerTick, -1});
        CHECK(m.Get()[kKeyPairPerTick] == 1.0f && m.Get()[kKeyNativeReplay] == 0.0f && HasLabel(Compose(m, {}), "Native two passes"), "two passes");
        m.Click({Kind::Change, kKeyPairPerTick, -1});
        CHECK(m.Get()[kKeyNativeReplay] == 0.0f && HasLabel(Compose(m, {}), "Native two passes"), "the first stays the first");
        m.Click({Kind::Change, kKeyPairPerTick, 1});
        m.Click({Kind::Change, kKeyPairPerTick, 1});
        m.Click({Kind::Change, kKeyPairPerTick, 1});
        CHECK(m.Get()[kKeyOpenXrOn] == 0.0f && m.Get()[kKeyAfr] == 1.0f && m.Get()[kKeySource] == 2.0f && HasLabel(Compose(m, {}), "FlatVR stereo"),
              "FlatVR stereo: [openxr] off, afr 1, source 2");
        m.Click({Kind::Change, kKeyPairPerTick, 1});
        CHECK(m.Get()[kKeyOpenXrOn] == 0.0f && m.Get()[kKeyAfr] == 0.0f && m.Get()[kKeySource] == 1.0f && HasLabel(Compose(m, {}), "FlatVR depth"),
              "FlatVR depth: afr 0, source 1");
    }
    {   // the Quality preset (shared/quality_presets.h): Custom from a file that matches none; > Potato writes every key of it, < Low, < stays...
        Model m = OnPage(Snap(), kPageVideo);
        CHECK(PresetOf(m.Get()) == qualitypreset::kCount && HasLabel(Compose(m, {}), "Custom") && HasLabel(Compose(m, {}), "Quality preset"),
              "a file of no preset: Custom, the row named");
        m.Click({Kind::Change, kKeyPreset, 1});
        CHECK(PresetOf(m.Get()) == 0 && HasLabel(Compose(m, {}), "Potato") && m.Dirty(), "> from Custom: Potato, the draft changed");
        bool all = true;
        for (const qualitypreset::Key& k : qualitypreset::kKeys) {
            if (qualitypreset::IsRenderType(k)) {
                all = all && rendertype::FromKeys(RenderTypeKeys(m.Get())) == (int)k.v[0];
                continue;
            }
            if (qualitypreset::IsAsIs(k.v[0])) continue;   // (a key Potato leaves as the player has it)
            const int i = IndexOf(k.section, k.key);
            all = all && i >= 0 && m.Get()[i] == k.v[0];
        }
        CHECK(all, "Potato: every key the table has, the render type one pass");
        CHECK(m.Get()[IndexOf(L"render", L"game_stages")] == 2.0f && m.Get()[IndexOf(L"render", L"potato_light")] == 1.0f &&
                  m.Get()[IndexOf(L"render", L"model_radius")] == 150.0f && m.Get()[IndexOf(L"render", L"big_radius")] == 200.0f &&
                  m.Get()[IndexOf(L"render", L"rings")] == 2.0f && m.Get()[kKeyGameFog] == 1.0f && m.Get()[kKeyFogOn] == 0.0f && m.Get()[kKeyGameSky] == 1.0f,
              "Potato: its stages and light, models 150, big 200, 2 rings, the game's fog and sky");
        CHECK(HasLabel(Compose(m, {}), "The game's fog") && HasLabel(Compose(m, {}), "The game's dome"), "the drawn-by rows agree: the game's fog and dome");
        m.Click({Kind::Change, kKeyPreset, -1});
        CHECK(PresetOf(m.Get()) == 0, "< at Potato: stays");
        m.Click({Kind::Change, kKeyPreset, 1});
        m.Click({Kind::Change, kKeyPreset, 1});
        CHECK(PresetOf(m.Get()) == 2 && m.Get()[IndexOf(L"render", L"game_stages")] == 0.0f && m.Get()[IndexOf(L"render", L"potato_light")] == 0.0f &&
                  m.Get()[IndexOf(L"render", L"model_radius")] == 200.0f && m.Get()[IndexOf(L"render", L"big_radius")] == 600.0f &&
                  HasLabel(Compose(m, {}), "Medium"),
              "Medium: the whole frame, models 200 (the Draw distance's default stop), big 600");
        m.Click({Kind::Change, kKeyPreset, 1});
        CHECK(PresetOf(m.Get()) == 2, "> at Medium: stays (the highest)");
        CHECK(m.Get()[IndexOf(L"render", L"lens_mask")] == 1.0f && m.Get()[IndexOf(L"render", L"shadows_once_a_pair")] == 1.0f,
              "Medium leaves the lens mask and the shadows once as they were (Potato set them on)");
        {   // a fresh ini at Medium's values with the lens mask off and the shadows once on (0.216's shipped): Medium, not Custom
            Model f = OnPage(Snap(), kPageVideo);
            f.Click({Kind::Change, kKeyPreset, -1});   // Custom -> Medium
            CHECK(PresetOf(f.Get()) == 2 && f.Get()[IndexOf(L"render", L"lens_mask")] == 0.0f && f.Get()[IndexOf(L"render", L"shadows_once_a_pair")] == 1.0f,
                  "Medium with the lens mask off and the shadows once on is still Medium");
        }
        m.Click({Kind::Change, IndexOf(L"render", L"potato_light_brightness"), 1});
        CHECK(PresetOf(m.Get()) == 2, "the brightness is no preset key: still Medium");
        CHECK(qualitypreset::Step(qualitypreset::kCount, -1) == 2 && qualitypreset::Step(qualitypreset::kCount, 1) == 0, "from Custom: < Medium, > Potato");
        // [render] preset_game_options: each game option one of vr/patch_hunt.h's (its accessor found there), in the game's range, never AA /
        // DLSS / the resolution scale, Potato <= Low <= Medium; put only for a preset that is not the one put last, never for Custom
        for (const qualitypreset::GameOption& o : qualitypreset::kGameOptions) {
            const int g = patchhunt::GfxByName(o.name);
            CHECK(g >= 0, "a preset's game option is one of patch_hunt's settings");
            if (g < 0) continue;
            CHECK(g != patchhunt::kAa && g != patchhunt::kDlss && g != patchhunt::kResScale, "the presets never touch AA, DLSS, resolution scale");
            for (int p = 0; p < qualitypreset::kCount; ++p)
                CHECK(o.v[p] >= patchhunt::kGfx[g].lo && o.v[p] <= patchhunt::kGfx[g].hi, "a preset's game value in the game's range");
            CHECK(o.v[0] <= o.v[1] && o.v[1] <= o.v[2], "the game's options rise Potato -> Low -> Medium");
            CHECK(o.v[0] < o.v[2], "Potato and Medium differ in each game option");
        }
        CHECK(qualitypreset::kGameOptionCount == 3 && patchhunt::GfxByName("Ambient Occlusion Quality") == patchhunt::kAo &&
              patchhunt::GfxByName("Nope") == -1, "AO, shadows, lights by the game's own names");
        CHECK(qualitypreset::GameOptionsDue(0, -1) && qualitypreset::GameOptionsDue(2, 1) && !qualitypreset::GameOptionsDue(1, 1) &&
              !qualitypreset::GameOptionsDue(qualitypreset::kCount, -1) && !qualitypreset::GameOptionsDue(qualitypreset::kCount, 2),
              "game options due: a changed preset or none put yet; never the same again, never Custom");
        CHECK(!IsDerived(kKeyPairPerTick) && IsDerived(kKeyPreset) && !IsGame(kKeyPreset), "the preset row: derived, not the game's");
        int changed = 0;   // only the preset's keys (and the render type's) move
        const Values base = OnPage(Snap(), kPageVideo).Get();
        Model p = OnPage(Snap(), kPageVideo);
        p.Click({Kind::Change, kKeyPreset, 1});
        for (int i = 0; i < kCount; ++i) {
            if (p.Get()[i] == base[i]) continue;
            bool own = i == kKeyOpenXrOn || i == kKeyAfr || i == kKeyPairPerTick || i == kKeyNativeReplay || i == kKeySource || i == kKeyReplayRight ||
                       i == kKeyReplayAhead;
            for (const qualitypreset::Key& k : qualitypreset::kKeys) own = own || IndexOf(k.section, k.key) == i;
            changed += own ? 0 : 1;
        }
        CHECK(changed == 0, "the preset writes nothing but its keys (never the medallions or the render size)");
        CHECK(IndexOf(L"hud", L"bar_place") < 0 || [] {
                  for (const qualitypreset::Key& k : qualitypreset::kKeys) if (qualitypreset::Same(k.section, L"hud")) return false;
                  return true;
              }(),
              "no [hud] key in any preset");
    }
    {   // the Draw distance (shared/draw_distance.h kReach; Serg 2026-11-09: the slider back, the default as today): the presets' distances are its
        // stops 1 and 2, < / > write its six keys and nothing else, a step off a preset's distance makes the preset Custom
        Model m = OnPage(Snap(), kPageVideo);
        CHECK(IsDerived(kKeyDistance) && !IsGame(kKeyDistance) && HasLabel(Compose(m, {}), "Draw distance"), "the Draw distance row: derived, named");
        m.Click({Kind::Change, kKeyPreset, -1});   // (Custom -> Medium)
        CHECK(PresetOf(m.Get()) == 2 && DistanceOf(m.Get()) == drawdistance::kReachDefault && HasLabel(Compose(m, {}), "2 (default)"),
              "Medium is the Draw distance's stop 2, the default");
        m.Click({Kind::Change, kKeyPreset, -1});
        CHECK(PresetOf(m.Get()) == 1 && DistanceOf(m.Get()) == 0, "Low is its stop 1");
        m.Click({Kind::Change, kKeyPreset, -1});
        CHECK(PresetOf(m.Get()) == 0 && DistanceOf(m.Get()) == 0, "Potato too");
        m.Click({Kind::Change, kKeyDistance, -1});
        CHECK(DistanceOf(m.Get()) == 0 && PresetOf(m.Get()) == 0, "< at stop 1: stays, the preset with it");
        m.Click({Kind::Change, kKeyPreset, 1});
        m.Click({Kind::Change, kKeyPreset, 1});   // (Medium again)
        const Values medium = m.Get();
        m.Click({Kind::Change, kKeyDistance, 1});
        const drawdistance::Reach& three = drawdistance::kReach[2];
        CHECK(DistanceOf(m.Get()) == 2 && m.Get()[kKeyRings] == (float)three.rings && m.Get()[kKeyModelRadius] == three.modelRadius &&
                  m.Get()[kKeyFogStart] == three.fogStart && m.Get()[kKeyFogEnd] == three.fogEnd && m.Get()[kKeyCavesStart] == three.cavesStart &&
                  m.Get()[kKeyCavesEnd] == three.cavesEnd && HasLabel(Compose(m, {}), "3") && m.Dirty(),
              "> from 2: stop 3's six keys in the draft");
        CHECK(PresetOf(m.Get()) == qualitypreset::kCount && HasLabel(Compose(m, {}), "Custom"), "... and the Quality preset reads Custom");
        int others = 0;
        for (int i = 0; i < kCount; ++i)
            if (m.Get()[i] != medium[i] && i != kKeyRings && i != kKeyModelRadius && i != kKeyFogStart && i != kKeyFogEnd && i != kKeyCavesStart &&
                i != kKeyCavesEnd)
                ++others;
        CHECK(others == 0, "the Draw distance writes nothing but its six keys (never the sky dome, big objects or the render)");
        for (int k = 0; k < 10; ++k) m.Click({Kind::Change, kKeyDistance, 1});
        CHECK(DistanceOf(m.Get()) == drawdistance::kReachCount - 1 && m.Get()[kKeyModelRadius] == 1000.0f && m.Get()[kKeyRings] == 7.0f,
              "> to the far end: stop 7 (7 rings, models 1000), and stays");
        m.Click({Kind::Change, kKeyPreset, 1});
        m.Click({Kind::Change, kKeyPreset, 1});
        m.Click({Kind::Change, kKeyPreset, 1});   // (Potato -> Medium from Custom)
        CHECK(PresetOf(m.Get()) == 2 && DistanceOf(m.Get()) == drawdistance::kReachDefault, "a preset picked again: the slider back on its stop");
        CHECK(drawdistance::StepReach(-1, 220.0f, 1) == 1 && drawdistance::StepReach(-1, 250.0f, -1) == 2 && drawdistance::StepReach(1, 200.0f, -1) == 0,
              "from Custom the first press lands on the nearest stop itself (220: 2, 250: 3), then a step");
    }
    {   // a card without variable rate shading (video::Env::vrs 0): the Render page's foveation rows greyed with the reason, their changes refused
        Model m = OnPage(Snap(), kPageRender);
        video::Env e;
        e.vrs = 0;
        m.SetEnv(e);
        const float was = m.Get()[kKeyFoveated];
        m.Click({Kind::Change, kKeyFoveated, 1});
        m.Click({Kind::Change, kKeyGrassRate, 1});
        CHECK(m.Get()[kKeyFoveated] == was && m.Get()[kKeyGrassRate] == 0.0f && !m.Dirty(), "no VRS: the foveation rows do not change");
        CHECK(HasLabel(Compose(m, {}), "This graphics card has no variable rate shading - off"), "no VRS: the reason on the rows");
        m.Click({Kind::Change, IndexOf(L"render", L"lens_mask"), 1});
        CHECK(m.Dirty(), "no VRS: the lens mask still changes (it needs none)");
        e.vrs = 1;
        Model n = OnPage(Snap(), kPageRender);
        n.SetEnv(e);
        n.Click({Kind::Change, kKeyFoveated, 1});
        CHECK(n.Dirty() && !HasLabel(Compose(n, {}), "This graphics card has no variable rate shading - off"), "VRS: foveated changes, no reason shown");
        CHECK(NeedsVrs(kKeyFoveated) && NeedsVrs(kKeyGrassRate) && !NeedsVrs(IndexOf(L"render", L"lens_mask")) &&
                  !NeedsVrs(IndexOf(L"render", L"shadows_once_a_pair")),
              "only the foveation rows and the grass rate need VRS");
    }
    {   // Sky drawn by: the game's -> ours -> none -> ours -> the game's
        Model m = OnPage(SnapWith({{kKeySkyOn, 1}, {kKeyGameSky, 1}, {kKeyFogOn, 0}, {kKeyGameFog, 1}}), kPageVideo);
        const Scene s = Compose(m, {});
        CHECK(HasLabel(s, "The game's dome") && HasLabel(s, "The game's fog") && HasLabel(s, "Sky drawn by") && HasLabel(s, "Fog drawn by"),
              "the two rows' names (the fog: game_fog alone is the game's, [fog] enabled 0 or not)");
        m.Click({Kind::Change, kKeyGameSky, -1});
        CHECK(m.Get()[kKeySkyOn] == 1.0f && m.Get()[kKeyGameSky] == 0.0f && HasLabel(Compose(m, {}), "Our effect"), "sky: our effect");
        m.Click({Kind::Change, kKeyGameSky, -1});
        CHECK(m.Get()[kKeySkyOn] == 0.0f, "sky: none");
        m.Click({Kind::Change, kKeyGameSky, -1});
        CHECK(m.Get()[kKeySkyOn] == 0.0f, "sky: none stays at the end");
        m.Click({Kind::Change, kKeyGameFog, -1});
        CHECK(m.Get()[kKeyFogOn] == 1.0f && m.Get()[kKeyGameFog] == 0.0f, "fog: the game's -> our effect");
        m.Click({Kind::Change, kKeyGameFog, -1});
        CHECK(m.Get()[kKeyFogOn] == 0.0f && m.Get()[kKeyGameFog] == 0.0f && HasLabel(Compose(m, {}), "None"), "fog: none - both off");
        m.Click({Kind::Change, kKeyGameFog, 1});
        CHECK(m.Get()[kKeyFogOn] == 1.0f && m.Get()[kKeyGameFog] == 0.0f, "fog: none -> our effect");
        m.Click({Kind::Change, kKeyGameFog, 1});
        CHECK(m.Get()[kKeyFogOn] == 0.0f && m.Get()[kKeyGameFog] == 1.0f && HasLabel(Compose(m, {}), "The game's fog"), "fog: the game's (our effect's off)");
        AutoTune at;
        at.on = true;
        at.state = 1;
        at.revision = 9;
        m.SetAuto(at);
        const Values before = m.Get();
        m.Click({Kind::Change, kKeyGameFog, -1});
        CHECK(!Changed(before, m.Get()) && !HasLabel(Compose(m, {}), "Fog drawn by"), "under an Auto run: the rows hidden and taking nothing");
    }
}

// [autotune] the Video page's Auto (vr/auto_tune_run.h): its button only with the feature on and nothing edited; while a run measures or its
// result waits, the run's lines instead of the render size, Stop / Keep / Undo, and the size controls take nothing.
static void TestAutoTune() {
    CHECK(Inside(kAutoBtn) && !Overlap(kAutoBtn, kSlTrack) && !Overlap(kAutoBtn, kSlInc) && !Overlap(kAutoBtn, kVidNow) && !Overlap(kAutoBtn, kVidTitle),
          "Auto inside, clear of the slider and the lines above");
    // Serg 2026-11-08: beside the size choice - the size buttons are gone, so at the slider's right end, as tall as it
    CHECK(kAutoBtn.y == kSlTrack.y && kAutoBtn.h == kSlTrack.h && kAutoBtn.x > kSlInc.x + kSlInc.w && kAutoBtn.w >= 150, "Auto at the slider's right end");
    for (int r = 0; r < 3; ++r) CHECK(!Overlap(kAutoBtn, kToggle(r, kPageVideo)) && !Overlap(kAutoBtn, kDec(r, kPageVideo)), "Auto clear of the rows");
    CHECK(Inside(kAutoKeep) && Inside(kAutoUndo) && !Overlap(kAutoKeep, kAutoUndo) && kAutoKeep.y + kAutoKeep.h <= kStatus.y, "Keep and Undo above the status line");
    CHECK(kAutoLine(kAutoLines - 1).y + kAutoLine(kAutoLines - 1).h <= kAutoKeep.y && kAutoLine(0).y >= kAutoTitle.y + kAutoTitle.h, "the lines between the title and Keep");
    CHECK(!Overlap(kSlTrack, kAutoKeep) && !Overlap(kSlTrack, kAutoUndo), "the slider clear of Keep / Undo");
    float u, v;
    Centre(kAutoBtn, &u, &v);
    CHECK((HitTest(kPageVideo, u, v) == Hit{Kind::Auto, 0, 0}) && HitTest(kPageLife, u, v).kind != Kind::Auto, "Auto is hit on the Video page only");
    Centre(kAutoKeep, &u, &v);
    CHECK((HitTest(kPageVideo, u, v) == Hit{Kind::Auto, 1, 0}), "Keep is hit");
    Centre(kAutoUndo, &u, &v);
    CHECK((HitTest(kPageVideo, u, v) == Hit{Kind::Auto, 2, 0}), "Undo is hit");

    {   // off: no button, nothing pressed
        Model m = OnPage(SnapWith({}), kPageVideo);
        CHECK(!HasLabel(Compose(m, {}), "Auto"), "off: no Auto button");
        CHECK(m.Click({Kind::Auto, 0, 0}).what == Do::Nothing, "off: Auto's place takes nothing");
    }
    Model m = OnPage(SnapWith({}), kPageVideo);
    AutoTune at;
    at.on = true;
    at.revision = 1;
    m.SetAuto(at);
    Item btn;
    CHECK(HasLabel(Compose(m, {}), "Auto", &btn) && btn.type == Item::Type::Button && btn.r.x == kAutoBtn.x && btn.enabled, "on: the Auto button");
    Action a = m.Click({Kind::Auto, 0, 0});
    CHECK(a.what == Do::AutoTune && a.autoTune == 0, "Auto starts a run");
    CHECK(m.Click({Kind::Auto, 1, 0}).what == Do::Nothing && m.Click({Kind::Auto, 2, 0}).what == Do::Nothing, "nothing runs: Keep / Undo take nothing");
    // running: its lines, Stop, the size controls hidden and taking nothing
    at.state = 1;
    at.revision = 2;
    at.title = "Auto: measuring";
    at.status = "Each setting is tried";
    at.lines = {"Your settings: 62 frames/s", "Tried Sky on -> off: 62 -> 71 frames/s"};
    m.SetAuto(at);
    const Scene run = Compose(m, {});
    CHECK(HasLabel(run, "Stop") && !HasLabel(run, "Keep") && HasLabel(run, "Tried Sky on -> off: 62 -> 71 frames/s"), "running: the lines and Stop");
    CHECK(std::string(StatusText(m)) == "Each setting is tried", "running: the run's status line");
    const video::Pick before = m.DraftPick();
    CHECK(m.Click({Kind::Preset, 1, 0}).what == Do::Nothing && m.DraftPick() == before, "running: a preset's place takes nothing");
    CHECK(m.Click({Kind::Auto, 0, 0}).what == Do::Nothing, "running: Auto again takes nothing");
    a = m.Click({Kind::Auto, 2, 0});
    CHECK(a.what == Do::AutoTune && a.autoTune == 2, "running: Stop");
    CHECK(m.Click({Kind::Auto, 1, 0}).what == Do::Nothing, "running: no Keep yet");
    // waiting: Keep and Undo
    at.state = 2;
    at.revision = 3;
    m.SetAuto(at);
    const Scene wait = Compose(m, {});
    CHECK(HasLabel(wait, "Keep") && HasLabel(wait, "Undo") && !HasLabel(wait, "Stop"), "a result: Keep and Undo");
    a = m.Click({Kind::Auto, 1, 0});
    CHECK(a.what == Do::AutoTune && a.autoTune == 1, "Keep");
    a = m.Click({Kind::Auto, 2, 0});
    CHECK(a.what == Do::AutoTune && a.autoTune == 2, "Undo");
    // the same revision: no repaint asked
    const uint64_t rev = m.revision;
    m.SetAuto(at);
    CHECK(m.revision == rev, "the same run: no repaint");
}

static void TestParty() {
    // the page and its place: under the Co-op tab, no tab of its own
    CHECK(!std::strcmp(kPageNames[kPageParty], "Party") && TabOf(kPageParty) == TabOf(kPageCoop) && TabPage(TabOf(kPageParty)) == kPageCoop && kPageGuide == kPageCount - 1,
          "the Party page is the Co-op tab's second page; the Guide stays the last");
    const Def& key = kDefs[kKeyPartyOn];
    CHECK(!wcscmp(key.section, L"openxr") && !wcscmp(key.key, L"headset_party") && IsToggle(key) && key.def == 1.0f && key.page == kNoPage,
          "[openxr] headset_party: on as shipped, no row");
    for (int i = 0; i < party::kMaxOthers; ++i) {
        CHECK(Inside(kPartyRow(i)) && kPartyRow(i).y >= kPartyTitle.y + kPartyTitle.h && kPartyRow(i).y + kPartyRow(i).h <= kPartyLeave.y, "a player's row under the title, above Leave");
        CHECK(!Overlap(kPartyBtn(i), kPartyName(i)) && !Overlap(kPartyBtn(i), kPartyInfo(i)) && !Overlap(kPartyBtn(i), kPartyState(i)), "its button clear of its words");
        if (i + 1 < party::kMaxOthers) CHECK(!Overlap(kPartyBtn(i), kPartyBtn(i + 1)), "the buttons apart");
        float u, v;
        Centre(kPartyBtn(i), &u, &v);
        CHECK((HitTest(kPageParty, u, v) == Hit{Kind::Party, i, 0}) && HitTest(kPageCoop, u, v).kind != Kind::Party, "a player's button is hit on the Party page only");
    }
    CHECK(kPartyLeave.y + kPartyLeave.h <= kStatus.y && !Overlap(kPartyLeave, kPartyOpen) && Inside(kPartyOpen), "Leave and Open above the status line, apart");
    float u, v;
    Centre(kPartyLeave, &u, &v);
    CHECK((HitTest(kPageParty, u, v) == Hit{Kind::PartyLeave, -1, 0}), "Leave party is hit");
    Centre(kPartyOpen, &u, &v);
    CHECK((HitTest(kPageParty, u, v) == Hit{Kind::PartyOpen, -1, 0}), "Open Party panel is hit");
    Centre(kPreviewBtn, &u, &v);
    CHECK((HitTest(kPageCoop, u, v) == Hit{Kind::Tab, kPageParty, 0}) && (HitTest(kPageParty, u, v) == Hit{Kind::Tab, kPageCoop, 0}), "Party on the Co-op page, Relay back");
    Centre(kTab(TabOf(kPageCoop)), &u, &v);
    CHECK((HitTest(kPageParty, u, v) == Hit{Kind::Tab, kPageCoop, 0}), "the Co-op tab from the Party page: the relay's page");

    // off: no Party button, the page cannot be opened by it, says so if a flick brings it
    {
        Model m = OnPage(SnapWith({{kKeyPartyOn, 0.0}}), kPageCoop);
        CHECK(!HasLabel(Compose(m, {}), "Party"), "off: the Co-op page has no Party button");
        m.Click({Kind::Tab, kPageParty, 0});
        CHECK(m.page == kPageCoop, "off: the button's place takes nothing");
        m.page = kPageParty;   // (a flick goes along every page)
        m.SetParty(Roster(false, {Mate(5, "Ann", party::kNone)}), 1000.0);
        CHECK(std::string(StatusText(m)).find("off") != std::string::npos && !HasLabel(Compose(m, {}), "Invite"), "off: the page says so and shows no button");
        CHECK(m.Click({Kind::Party, 0, 0}).what == Do::Nothing && m.Click({Kind::PartyOpen, -1, 0}).what == Do::Nothing, "off: nothing pressed");
    }
    // on, the Co-op page's button goes there
    {
        Model m = OnPage(SnapWith({{kKeyPartyOn, 1.0}}), kPageCoop);
        Item go;
        CHECK(HasLabel(Compose(m, {}), "Party", &go) && go.type == Item::Type::Button && go.r.x == kPreviewBtn.x, "on: the Co-op page's Party button");
        m.Click({Kind::Tab, kPageParty, 0});
        CHECK(m.page == kPageParty && HasLabel(Compose(m, {}), "Relay"), "it opens the Party page; Relay goes back");
    }
    // not in a multiplayer game: nothing known, nothing to press
    Model m = PartyPage();
    CHECK(std::string(StatusText(m)).find("multiplayer") != std::string::npos, "not known: parties are in a multiplayer game");
    CHECK(m.Click({Kind::Party, 0, 0}).what == Do::Nothing && m.Click({Kind::PartyOpen, -1, 0}).what == Do::Nothing && m.Click({Kind::PartyLeave, -1, 0}).what == Do::Nothing,
          "not known: nothing pressed");
    // a game of three others
    double t = 1000.0;
    m.SetParty(Roster(false, {Mate(11, "Serg", party::kNone), Mate(12, "Bear", party::kInvitedUs), Mate(13, "Pony", party::kWeInvited)}), t);
    const Scene sc = Compose(m, {});
    Item b0, b1, b2;
    CHECK(HasLabel(sc, "Serg") && HasLabel(sc, "Bear") && HasLabel(sc, "Pony") && HasLabel(sc, "Level 24 Paladin"), "the players with their level and class");
    CHECK(HasLabel(sc, "Invite", &b0) && b0.r.y == kPartyBtn(0).y && b0.enabled, "Serg: Invite");
    CHECK(HasLabel(sc, "Accept", &b1) && b1.r.y == kPartyBtn(1).y && HasLabel(sc, "Invites you"), "Bear invites us: Accept");
    CHECK(HasLabel(sc, "Cancel", &b2) && b2.r.y == kPartyBtn(2).y && HasLabel(sc, "Invited"), "Pony is invited: Cancel invite");
    Item leave;
    CHECK(HasLabel(sc, "Leave party", &leave) && !leave.enabled && HasLabel(sc, "You are in no party"), "in no party: Leave greyed");
    Action a = m.Click({Kind::Party, 1, 0});
    CHECK(a.what == Do::Party && a.party.what == party::Ask::Player && a.party.id == 12 && a.party.state == party::kInvitedUs && a.party.act == party::Act::Accept,
          "Accept: the game's button for Bear, in the state it was pressed in");
    CHECK(!m.Dirty() && m.result == Result::None, "nothing of the ini");
    CHECK(m.PartyBusy() && m.Click({Kind::Party, 0, 0}).what == Do::Nothing, "one press at a time");
    {
        Item w;
        CHECK(HasLabel(Compose(m, {}), "Accept", &w) && w.colour == Role::Warn && !w.enabled, "the pressed one amber while the game answers");
    }
    t += 300.0;
    m.SetParty(Roster(true, {Mate(11, "Serg", party::kNone), Mate(12, "Bear", party::kInParty, true), Mate(13, "Pony", party::kWeInvited)}), t);
    CHECK(!m.PartyBusy() && HasLabel(Compose(m, {}), "In your party") && HasLabel(Compose(m, {}), "You are in a party"), "the game answered: Bear in our party, no button for him");
    Centre(kPartyBtn(1), &u, &v);
    CHECK(m.Click({Kind::Party, 1, 0}).what == Do::Nothing, "a player in our party: no button, no press");
    a = m.Click({Kind::Party, 2, 0});
    CHECK(a.what == Do::Party && a.party.act == party::Act::Cancel && a.party.id == 13, "Cancel invite for Pony");
    m.SetParty(Roster(true, {Mate(11, "Serg", party::kNone), Mate(12, "Bear", party::kInParty, true), Mate(13, "Pony", party::kWeInvited)}), t + 100.0);
    CHECK(m.PartyBusy(), "the game not there yet");
    m.SetParty(Roster(true, {Mate(11, "Serg", party::kNone), Mate(12, "Bear", party::kInParty, true), Mate(13, "Pony", party::kWeInvited)}), t + 200.0 + party::kWaitMs);
    CHECK(!m.PartyBusy(), "no answer in time: the buttons take presses again");
    a = m.Click({Kind::PartyLeave, -1, 0});
    CHECK(a.what == Do::Party && a.party.what == party::Ask::Leave, "in a party: Leave party");
    m.SetParty(Roster(false, {Mate(11, "Serg", party::kNone), Mate(12, "Bear", party::kNone), Mate(13, "Pony", party::kWeInvited)}), t + 3000.0);
    CHECK(!m.PartyBusy() && m.Click({Kind::PartyLeave, -1, 0}).what == Do::Nothing, "out of it: Leave does nothing");
    a = m.Click({Kind::PartyOpen, -1, 0});
    CHECK(a.what == Do::Party && a.party.what == party::Ask::OpenPanel, "Open Party panel: the game's P");
    CHECK(m.Click({Kind::Party, 6, 0}).what == Do::Nothing, "a row with no player: nothing");
    m.SetParty(Roster(false, {}), t + 4000.0);
    CHECK(HasLabel(Compose(m, {}), "No one else is in this game yet."), "alone in the game: says so");
    m.Open(SnapWith({{kKeyPartyOn, 1.0}}));
    CHECK(!m.PartyBusy(), "opened again: nothing waits");

    // the panel: Open Party panel closes ours (the laser is the game's then); a player's press keeps it
    {
        Rig r;
        r.snap = SnapWith({{kKeyPartyOn, 1.0}});
        r.party = Roster(false, {Mate(21, "Ann", party::kNone)});
        r.Open();
        r.Click(1, kTab(TabOf(kPageCoop)));
        r.Click(1, kPreviewBtn);
        CHECK(r.c.model.page == kPageParty, "the panel: Co-op, then Party");
        FrameOut o = r.Click(1, kPartyBtn(0));
        CHECK(o.open && o.action.what == Do::Party && o.action.party.id == 21 && o.action.party.act == party::Act::Invite, "Invite from the panel; it stays open");
        r.party = Roster(false, {Mate(21, "Ann", party::kWeInvited)});
        r.Step();
        o = r.Click(1, kPartyOpen);
        CHECK(!o.open && o.action.what == Do::Party && o.action.party.what == party::Ask::OpenPanel, "Open Party panel: ours closes, the game's opens");
    }
    // both painters' page: the panel's own paints it
    std::vector<uint32_t> px;
    Model pm = PartyPage();
    pm.SetParty(Roster(true, {Mate(1, "Abcdefghijklmno", party::kNone), Mate(2, "B", party::kInParty, true), Mate(3, "C", party::kInvitedUs), Mate(4, "D", party::kWeInvited),
                              Mate(5, "E", party::kNone), Mate(6, "F", party::kNone), Mate(7, "G", party::kNone)}), 1000.0);
    CHECK(Paint(pm, {}, px) && px.size() == (size_t)kW * kH, "the Party page with seven players paints");
    CHECK(GdiWidth("Abcdefghijklmno", 30, FW_SEMIBOLD) <= kPartyName(0).w + 40 && GdiWidth(party::ActText(party::Act::Cancel), 30, FW_SEMIBOLD) <= kPartyBtn(0).w,
          "a long name and Cancel fit their places");
}

// --dump: the Party page in the panel's own painter (a game of four others, an invite on its way; not in a game).
static void DumpParty(const std::string& dir) {
    std::vector<uint32_t> px;
    Model m = PartyPage();
    m.SetParty(Roster(true, {Mate(11, "Bear", party::kInParty, true), Mate(12, "Pony", party::kInvitedUs), Mate(13, "Ann", party::kNone), Mate(14, "Rivas", party::kWeInvited)}), 1000.0);
    float u, v;
    Centre(kPartyBtn(2), &u, &v);
    Paint(m, HitTest(kPageParty, u, v), px);
    WriteBmp(dir + "/hset_page_party.bmp", px);
    m.Click({Kind::Party, 1, 0});
    Paint(m, {}, px);
    WriteBmp(dir + "/hset_page_party_pending.bmp", px);
    Paint(PartyPage(), {}, px);
    WriteBmp(dir + "/hset_page_party_nogame.bmp", px);
}

int main(int argc, char** argv) {
    if (argc == 3 && !strcmp(argv[1], "--dump")) { Dump(argv[2]); DumpCoop(argv[2]); DumpParty(argv[2]); return 0; }
    wchar_t tmp[MAX_PATH];
    GetTempPathW(MAX_PATH, tmp);
    g_dir = std::wstring(tmp) + L"hset_test_" + std::to_wstring(GetCurrentProcessId());
    CreateDirectoryW(g_dir.c_str(), nullptr);

    TestDefs();
    TestHitTest();
    TestModel();
    TestRay();
    TestChord();
    TestClicks();
    TestGate();
    TestIni();
    TestStore();
    TestPaint();
    TestVideoPure();
    TestVideoModel();
    TestPagesHit();
    TestBodyModel();
    TestBodyPlay();
    TestBodySpan();
    TestPagesHands();
    TestIniPages();
    TestPaintPages();
    TestViewRow();
    TestTurn();
    TestBelt();
    TestKeys();
    TestMelee();
    TestGuide();
    TestHud();
    TestLowLife();
    TestPreviewButton();
    TestPlayers();
    TestCoopPure();
    TestCoopModel();
    TestCoopScene();
    TestCoopMapRow();
    TestCoopStore();
    TestWorld();
    TestParty();
    TestAutoTune();
    TestVideoRows();

    // the temp folder's files go
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW((g_dir + L"\\*").c_str(), &fd);
    if (h != INVALID_HANDLE_VALUE) {
        do { if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) DeleteFileW((g_dir + L"\\" + fd.cFileName).c_str()); } while (FindNextFileW(h, &fd));
        FindClose(h);
    }
    RemoveDirectoryW(g_dir.c_str());

    std::printf("%d checks, %d failed\n", g_checks, g_fail);
    return g_fail ? 1 : 0;
}
