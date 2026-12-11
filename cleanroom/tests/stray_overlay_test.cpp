// vr/stray_overlay.h: [hud] close_stray_overlay - the controller frame left open with none of its panels, closed after the grace, once an episode.
#include "../../vr/stray_overlay.h"
#include <cstdio>
#include <set>
#include <string>
#include <vector>

static int g_fail = 0, g_n = 0;
#define CHECK(c, what) do { ++g_n; if (!(c)) { ++g_fail; std::printf("FAIL line %d: %s\n", __LINE__, what); } } while (0)

int main() {
    using namespace strayoverlay;
    // Serg's log 2026-12-11 13:08:46: after SelectWaypoint
    const std::set<std::string> afterWaypoint = {"ControllerOverlay", "EmoteWheelPanel", "HUDLevelNames", "HUDMessagePanel", "HUDMonsterHealth",
                                                 "HUDPanel", "HUDWarnings", "HireablesPanel", "InGameMoviePlayerPanel", "MiniMenuPanel",
                                                 "PaladinAuraPanel", "PanelBordersPanel", "ShowItemsPanel"};
    CHECK(Orphan(afterWaypoint), "the frame with only the HUD's panels (the waypoint taken): orphaned");
    std::set<std::string> s = afterWaypoint;
    s.insert("UISwitcher");
    CHECK(!Orphan(s), "the controller's inventory screen open: not orphaned");
    for (const char* p : {"WaypointsPanelExpansion", "VendorPanelLayout", "PlayerInventoryExpansionLayout", "BankExpansionLayout", "HoradricCubeLayout",
                          "PauseLayoutGarden", "SkillsTreePanel", "QuestLogPanelExpansion", "CharacterStatsPanel", "NpcDialogPanel"}) {
        std::set<std::string> t = afterWaypoint;
        t.insert(p);
        CHECK(!Orphan(t), "one of the frame's panels open: not orphaned");
    }
    std::set<std::string> noFrame = afterWaypoint;
    noFrame.erase("ControllerOverlay");
    CHECK(!Orphan(noFrame), "no frame: nothing to close");
    CHECK(!Framed("HireablesPanel") && !Framed("HUDPanel") && !Framed("MiniMenuPanel") && !Framed("InGameMoviePlayerPanel") && !Framed("ShowItemsPanel"),
          "the panels always open in the game are not the frame's");
    CHECK(Orphan(std::vector<std::string>{"ControllerOverlay"}), "any container");

    // the watch: a grace, then once; again after the retry, at most three; a new episode after it clears
    Watch w;
    CHECK(!w.Step(true, true, 1000), "first seen: wait");
    CHECK(!w.Step(true, true, 1499), "inside the grace: wait");
    CHECK(w.Step(true, true, 1500), "the grace over: send");
    CHECK(!w.Step(true, true, 1600), "just sent: wait");
    CHECK(!w.Step(true, true, 3499), "before the retry: wait");
    CHECK(w.Step(true, true, 3500), "still open after the retry: send again");
    CHECK(w.Step(true, true, 5500), "a third time");
    CHECK(!w.Step(true, true, 9000) && !w.Step(true, true, 20000), "never more than three");
    CHECK(!w.Step(false, true, 20001), "closed: the episode over");
    CHECK(!w.Step(true, true, 30000) && w.Step(true, true, 30500), "a new episode: the grace again, then send");
    Watch off;
    CHECK(!off.Step(true, false, 1000) && !off.Step(true, false, 5000), "the key off (or not F4): never");
    Watch brief;
    CHECK(!brief.Step(true, true, 1000) && !brief.Step(false, true, 1300) && !brief.Step(true, true, 1400) && !brief.Step(true, true, 1800),
          "an ordinary close (the frame gone a moment after its panel): the grace starts again, nothing sent");
    Watch zero;
    CHECK(!zero.Step(true, true, 0) && zero.Step(true, true, 501), "a clock at 0 still counts (as 1)");

    std::printf("stray_overlay_test: %d checks, %d failed\n", g_n, g_fail);
    return g_fail ? 1 : 0;
}
