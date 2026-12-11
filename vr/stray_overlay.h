#pragma once
// stray_overlay.h - [hud] close_stray_overlay: the game's controller frame left open with nothing in it, closed by the game's own message.
//
// D2R's controller layout draws one shared frame under every panel it has (data\global\ui\Layouts\Controller\ControllerOverlayHD.json,
// "ControllerOverlay": Controller/Panel/MainPanelBG with the lattice sides, the tab bar, a black veil at 0.7 over the whole screen; its panels
// pause, character, inventory, skills tree, quest log, party, hireling, stash, cube, vendor, imbue, trade, waypoints, Inifuss). The game closes
// it with its last panel - but not after a waypoint is taken by the laser (a mouse click while the game stays in its controller layout): Serg's
// log 2026-12-11 13:08:46 - 'Waypoints' 'SelectWaypoint', WaypointsPanelExpansion closed, ControllerOverlay still open in the new town; the
// empty frame stays over the view until the inventory is opened and closed (rivas_10's report and video, 2026-12-11).
//
// The rule: ControllerOverlay open and none of its panels for kGraceMs (on an ordinary close the game shuts the frame a moment after the panel:
// 13:08:54.881 menu closed with it still listed, gone by 13:08:56) - then the plugin sends PanelManager 'ClosePanel' 'ControllerOverlay', the
// message the game itself sends. Once an episode, again after kRetryMs if it did not take, kMaxSends at most.
//
// Pure (no game, no Windows): tools/stray_overlay_test.cpp.
#include <cstdint>
#include <cstring>
#include <string>

namespace strayoverlay {

constexpr const char* kOverlay = "ControllerOverlay";
constexpr uint64_t kGraceMs = 500;
constexpr uint64_t kRetryMs = 2000;
constexpr int kMaxSends = 3;

// A panel the controller frame stands under (its "panels" list as the game names their layouts, and the controller's inventory screen).
inline bool Framed(const std::string& n) {
    if (n.rfind("HUD", 0) == 0 || n.rfind("MiniMenu", 0) == 0 || n == kOverlay) return false;
    static const char* const kParts[] = {"UISwitcher", "Pause", "CharacterStats", "Inventory", "SkillsTree", "SkillSelect", "QuestLog", "Party",
                                         "Hireling", "Mercenary", "Stash", "Bank", "HoradricCube", "Vendor", "Imbue", "Trade", "Gamble",
                                         "Waypoint", "Inifuss", "Npc", "NPC", "Options"};
    for (const char* p : kParts) if (n.find(p) != std::string::npos) return true;
    return false;
}

// The frame open with nothing under it (any container of std::string: the game's open panels).
template <class Panels>
bool Orphan(const Panels& open) {
    bool overlay = false;
    for (const std::string& n : open) {
        if (n == kOverlay) overlay = true;
        else if (Framed(n)) return false;
    }
    return overlay;
}

// One episode at a time: Step each tick with whether the frame is orphaned now; true = send the close now.
struct Watch {
    uint64_t since = 0;    // when it was first seen orphaned (0: not now)
    uint64_t sentAt = 0;   // the last close sent in this episode
    int sent = 0;
    bool Step(bool orphan, bool on, uint64_t now) {
        if (!orphan || !on) { since = 0; sentAt = 0; sent = 0; return false; }
        if (!since) { since = now ? now : 1; return false; }
        if (now - since < kGraceMs || sent >= kMaxSends) return false;
        if (sent && now - sentAt < kRetryMs) return false;
        sentAt = now;
        ++sent;
        return true;
    }
};

}  // namespace strayoverlay
