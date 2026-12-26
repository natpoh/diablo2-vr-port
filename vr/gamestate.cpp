// gamestate.cpp - what the hero holds and whether a menu is open, read through
// D2RLoader's services and published: for BodyWalk as Game Link's GameState
// (vr/link.cpp: the Mapping tabs, FlatVR's Head Lock and screen distance), and
// for D2R VR Settings (shared/d2r_vr_state.h).
//
// Items: the local player and his equipped items may only be read on the UI
// thread, so Tick() (vrcam's timer, 5 times a second) queues a read there.
// Body locations 4 and 5 are the right and left hand of the active set.
//
// Menus: D2R's UI sends messages ("target", "command", "text"). PanelManager's
// OpenPanel / OpenExclusivePanel / ClosePanel / UnloadPanel carry the panel's
// name in the text and UnloadAll clears them; the set of open panels is kept,
// and a menu is open while one of them is a menu (inventory, trade, stash,
// dialogue...) - not the HUD, the automap or the chat, which are open all game.
// The first guess (any "open" in a command) stuck at "menu" for the whole game:
// the HUD's own panels open that way and never close.

#define WIN32_LEAN_AND_MEAN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <sddl.h>

#include <atomic>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <set>
#include <string>
#include <utility>
#include <vector>
#include <algorithm>

#include <D2RLPlugin/api.h>

#include "exit_end.h"   // [openxr] end_session_on_exit: which UI message is the game's quit
#include "log_async.h"   // [debug] log_async: the plugin's log lines through a ring and a writer thread (vr/log_queue.h); off = ctx->LogInfo as ever
#include "d2r_vr_state.h"
#include "table_rows.h"   // an item class read from the game checked against the Items table it indexes
#include "loot_beams.h"   // [hud] loot_beams_by_type: the item types' groups and the tables' fields found (BuildLootKinds)
#include "thrust_stroke.h"   // hit by touch's thrust: the weapon's class (1ht, 2ht) found in the item rows
#include "link.h"
#include "ui_ticket.h"
#include "panel_input.h"
#include "shield_smite_game.h"
#include "double_swing_game.h"
#include "melee_arm_game.h"
#include "point_cast_wire.h"
#include "render_resolution.h"
#include "resize_drain.h"   // [render] resize_drain: the game's video options applied - the replay drained and paused first
#include "apply_keep_size.h"   // [render] apply_keep_size: the Apply's own resize in the middle of the game's frame left out
#include "sigscan.h"
#include "minimap_side.h"
namespace vrc { void LootBeamsUiRead(); }   // [hud] loot_beams: the floor's items, read here on the UI thread (vr/input/flat_click.cpp)
#include "map_zoom.h"   // [hud] map_stick_zoom: the big map's zoom, the game's own (bigzoom, below)
#include "flat_map_zoom.h"   // [hud] flat_map_zoom: the flat game's map, the same call, + / - in eighths
#include "plate_world.h"   // the hook's latest anchor for the plate, taken with each read (FollowBox)
#include "hand_inventory.h"   // [openxr] hand_inventory: which panels are the inventory
#include "npc_dialog_view.h"   // [hud] npc_dialog_keep_view: which menus are an NPC's talk
#include "vr_keyboard_unleashed.h"   // [openxr] name_keyboard: the name box (NameBox; MPL 2.0, from D2R VR Unleashed)
#include "notice_card.h"   // [hud] notice_card: the game's quest / level-up notice, counted and its panel's rect read here
#include "unleashed_cinema_screen.h"   // [cinema] world_screen: whether one of the game's cinematics plays (MPL 2.0, from D2R VR Unleashed)
#include "stray_overlay.h"   // [hud] close_stray_overlay: the controller frame left open with none of its panels

namespace skel { int HeroClass(); }   // the hero's class from the posed model's folder (vr/skeletons.cpp): -1 not known
namespace xr { void EndOnExit(int trigger); }   // [openxr] end_session_on_exit: the title screen's Exit ends the headset session first (vr/xr.cpp)
namespace directinput { void SetVendorOpen(bool open); }   // a vendor's panel: the left stick's hold is the vendor's repair all (direct_input.h)

using namespace D2RL;

namespace gamestate {
namespace {

const PluginContext* g_ctx = nullptr;
const ThreadService* g_threads = nullptr;
// The map: the game's "AutoMap" panel, open or closed as PanelManager says
// (OpenPanel / ClosePanel 'AutoMap', the same messages its own key sends), and
// set by sending those messages ourselves (SetAutoMap) - no key, no button.
const WidgetService* g_widgets = nullptr;
std::atomic<int> g_autoMap{0};
const InventoryService* g_inventory = nullptr;
const ItemService* g_items = nullptr;
const SharedEventService* g_events = nullptr;
SharedEvents::ListenerHandle g_uiListener = 0;

HANDLE g_map = nullptr;
D2RVR_State* g_state = nullptr;
uiticket::Ticket g_readQueued;   // ReadItems() queued (ui_ticket.h: a run that never comes is queued again)
std::atomic<uint32_t> g_weapon{D2RVR_WEAPON_UNKNOWN};
std::atomic<uint32_t> g_menu{0};
std::atomic<bool> g_pause{false};   // the game's pause menu (Esc: PauseLayout, PauseLayoutGarden) is open - [hud] game_menu_settings' button (vr/flat_menu.h)
std::atomic<bool> g_npcTalkOnly{false};     // the menus open are only an NPC's talk (its box, its speech scroll): [hud] npc_dialog_keep_view (vr/npc_dialog_view.h)
std::atomic<bool> g_npcDialogOnly{false};   // the only menu open is an NPC's small dialogue box (Talk / Trade / Cancel), [hud] npc_dialog_no_bar
std::atomic<bool> g_overlayOrphan{false};   // [hud] close_stray_overlay: ControllerOverlay open with none of its panels (vr/stray_overlay.h), as the last panel message left it
std::atomic<bool> g_laserPanels{false};   // [openxr] laser on: d2r-pcvr's extra modal panels are menus too (IsMenuPanel)
std::atomic<uint32_t> g_set{0};      // 1 / 2: the active weapon set
std::atomic<uint32_t> g_view{0};     // vrcam's view: 0 off, 1 first person, 2 third person, 3 F1 in perspective, 4 the game on the floor

void Log(const char* msg) { if (g_ctx) logasync::Info(g_ctx, msg); }

std::string CodeText(uint32_t code) {
    char c[5] = {(char)(code & 0xFF), (char)((code >> 8) & 0xFF), (char)((code >> 16) & 0xFF), (char)((code >> 24) & 0xFF), 0};
    for (char& ch : c) if (ch && (ch < 32 || ch > 126)) ch = '?';
    return c;
}

// Weapons.txt codes: bows (normal, exceptional, elite, Amazon) and crossbows.
bool IsBow(const std::string& c) {
    static const std::set<std::string> k = {"sbw ", "hbw ", "lbw ", "cbw ", "sbb ", "lbb ", "swb ", "lwb ",
                                            "8sb ", "8hb ", "8lb ", "8cb ", "8s8 ", "8l8 ", "8sw ", "8lw ",
                                            "6sb ", "6hb ", "6lb ", "6cb ", "6s7 ", "6l7 ", "6sw ", "6lw ",
                                            "am1 ", "am2 ", "am6 ", "am7 ", "amb ", "amc "};
    return k.count(c) != 0;
}
bool IsCrossbow(const std::string& c) {
    static const std::set<std::string> k = {"lxb ", "mxb ", "hxb ", "rxb ", "8lx ", "8mx ", "8hx ", "8rx ", "6lx ", "6mx ", "6hx ", "6rx "};
    return k.count(c) != 0;
}

// The weapon's kind, from the game's tables: an Items row holds the index of
// its ItemTypes row, at an offset the SDK does not name. It is found once, on
// the UI thread (the tables answer only there): the u16 that holds the right
// type index for a short bow, a light crossbow, a short sword and a hand axe
// at once. Each kind's ItemTypes index then maps to a BodyWalk tab.
const DataTableService* g_tables = nullptr;
std::atomic<uint32_t> g_type{D2RVR_TYPE_UNKNOWN};
std::atomic<uint32_t> g_held{0};   // bit 0: something in the right hand's slot (body location 4), bit 1: the left's (5)
int g_typeOffset = -2;                       // -2 not tried yet, -1 failed
DataTables::Bank g_bank = DataTables::Bank::Lod;
std::vector<std::pair<uint32_t, uint32_t>> g_typeIndex;   // ItemTypes row index -> D2RVR_WeaponType
std::atomic<bool> g_leftShield{false};   // [gameplay] shield_smite: a shield in the left hand of the active set
std::atomic<bool> g_rightShield{false};  // [hands] left_slot_drawn_left: a shield in the RIGHT hand's slot (a weapon alone in the left one: the shield goes to the right forearm)
std::vector<uint32_t> g_shieldTypes;     // ItemTypes row indexes of the shields: shie, ashd (paladin), head (necromancer)
std::atomic<int> g_headSide{-1};         // [shield] heads_hang: the hand slot of the active set a Necromancer's head (ItemTypes head) is in - 1 left,
                                         // 0 right (the game takes a shield in either slot: one in the weapon's box is body location 4), -1 none
int g_headType = -1;                     // ItemTypes row index of head; -1 not found
// Weapons.txt "2handed" in an Items row: a byte at an offset the SDK does not
// name either, found the same way - the one byte that reads 1 for a set of
// two-handed weapons and 0 for a set of one-handed ones (CalibrateTwoHanded).
int g_twoOffset = -2;                        // -2 not tried yet, -1 failed
std::atomic<uint32_t> g_two{0};
std::atomic<uint32_t> g_stickBits{0};   // bits 13 - 15 of the state block's twoHanded: did the runtime bind the thumbsticks (vr/xr_stick_check.h; xr.cpp sets it)
std::atomic<uint32_t> g_from{0};
std::atomic<uint32_t> g_kindSide[2] = {};      // D2RVR_TYPE_* of each hand's slot alone (0: empty, a shield or a quiver) - for two blades (HandKind)
std::atomic<uint32_t> g_codeSide[2] = {};      // each hand's item code, four characters (space padded) as one number, a | b << 8 | c << 16 | d << 24 (HandCode)
std::atomic<uint32_t> g_handsKey{0};          // what is in the two hands, as one number (HandsKey)             // the hand slot the weapon kind came from: 0 right, 1 left              // D2RVR_TWO_HANDED* bits of what is held

constexpr uint32_t Four(const char* s) { return DataTables::MakeFourCC(s[0], s[1], s[2], s[3]); }

bool TypeRow(uint32_t code, uint32_t* index) {
    DataTables::RowView v{};
    v.structSize = DataTables::RowViewSize;
    if (g_tables->findRowByCode(g_ctx, g_bank, DataTables::TableId::ItemTypes, code, &v) != DataTables::Result::Success) return false;
    *index = v.rowIndex;
    return true;
}

const uint8_t* ItemRow(uint32_t code, uint32_t* size) {
    DataTables::RowView v{};
    v.structSize = DataTables::RowViewSize;
    if (g_tables->findRowByCode(g_ctx, g_bank, DataTables::TableId::Items, code, &v) != DataTables::Result::Success || !v.row) return nullptr;
    *size = v.rowSize;
    return (const uint8_t*)v.row;
}

void CalibrateTypes() {
    g_typeOffset = -1;
    if (!g_tables) { Log("gamestate: no data table service - weapon kinds unknown, tabs by bow/crossbow only"); return; }
    for (DataTables::Bank bank : {DataTables::Bank::Lod, DataTables::Bank::Rotw, DataTables::Bank::Classic}) {
        g_bank = bank;
        const char* probe[4][2] = {{"sbw ", "bow "}, {"lxb ", "xbow"}, {"ssd ", "swor"}, {"hax ", "axe "}};
        const uint8_t* rows[4]; uint32_t sizes[4], want[4];
        bool ok = true;
        for (int i = 0; i < 4 && ok; ++i) ok = (rows[i] = ItemRow(Four(probe[i][0]), &sizes[i])) && TypeRow(Four(probe[i][1]), &want[i]);
        if (!ok) continue;
        const uint32_t size = std::min({sizes[0], sizes[1], sizes[2], sizes[3]});
        for (uint32_t o = 0; o + 2 <= size; o += 2) {
            bool all = true;
            for (int i = 0; i < 4 && all; ++i) { uint16_t t; memcpy(&t, rows[i] + o, 2); all = t == want[i]; }
            if (all) { g_typeOffset = (int)o; break; }
        }
        if (g_typeOffset >= 0) break;
    }
    if (g_typeOffset < 0) { Log("gamestate: the item type field was not found - weapon kinds unknown, tabs by bow/crossbow only"); return; }
    static const struct { const char* code; uint32_t type; } kKinds[] = {
        {"bow ", D2RVR_TYPE_BOW}, {"abow", D2RVR_TYPE_BOW}, {"xbow", D2RVR_TYPE_CROSSBOW},
        {"swor", D2RVR_TYPE_SWORD}, {"axe ", D2RVR_TYPE_AXE},
        {"club", D2RVR_TYPE_MACE}, {"mace", D2RVR_TYPE_MACE}, {"hamm", D2RVR_TYPE_MACE},
        {"scep", D2RVR_TYPE_SCEPTER}, {"wand", D2RVR_TYPE_WAND}, {"staf", D2RVR_TYPE_STAFF},
        {"pole", D2RVR_TYPE_POLEARM}, {"spea", D2RVR_TYPE_SPEAR}, {"aspe", D2RVR_TYPE_SPEAR},
        {"knif", D2RVR_TYPE_DAGGER}, {"tkni", D2RVR_TYPE_THROWING}, {"taxe", D2RVR_TYPE_THROWING},
        {"jave", D2RVR_TYPE_JAVELIN}, {"ajav", D2RVR_TYPE_JAVELIN},
        {"h2h ", D2RVR_TYPE_CLAW}, {"h2h2", D2RVR_TYPE_CLAW}, {"orb ", D2RVR_TYPE_ORB}};
    std::string found;
    for (const char* code : {"shie", "ashd", "head"}) {
        uint32_t index = 0;
        if (TypeRow(Four(code), &index)) g_shieldTypes.push_back(index);
    }
    {
        uint32_t index = 0;
        if (TypeRow(Four("head"), &index)) g_headType = (int)index;
    }
    for (const auto& k : kKinds) {
        uint32_t idx;
        if (TypeRow(Four(k.code), &idx)) g_typeIndex.push_back({idx, k.type});
        else found += std::string(" -") + k.code;
    }
    char b[200];
    snprintf(b, sizeof b, "gamestate: item type at row offset 0x%X (bank %u), %d weapon kinds%s", g_typeOffset, (unsigned)g_bank,
             (int)g_typeIndex.size(), found.empty() ? "" : (", not in ItemTypes:" + found).c_str());
    Log(b);
}

// Weapons.txt "2handed" in the Items row (bank as CalibrateTypes found it): the
// byte - or failing that, the bit - that is 1 for every weapon of the first
// list and 0 for every one of the second. Swords stay out of the first try (a
// barbarian's sword is "1or2handed" as well, should a build keep that apart);
// they only narrow it down when more than one place fits.
void CalibrateTwoHanded() {
    g_twoOffset = -1;
    if (!g_tables || g_typeOffset < 0) return;
    // spear, bardiche, short staff, short bow, light crossbow, large axe, great axe, maul
    static const char* const kTwo[] = {"spr ", "bar ", "sst ", "sbw ", "lxb ", "lax ", "gax ", "mau "};
    // short sword, long sword, broad sword, scimitar, hand axe, axe, wand, club, dagger
    static const char* const kOne[] = {"ssd ", "lsd ", "bsd ", "scm ", "hax ", "axe ", "wnd ", "clb ", "dgr "};
    // two-handed sword, claymore, great sword
    static const char* const kSwords[] = {"2hs ", "clm ", "gsd "};
    struct Probe { const uint8_t* row; uint32_t size; uint8_t want; };
    std::vector<Probe> probes;
    auto add = [&](const char* const* codes, size_t count, uint8_t want) {
        for (size_t i = 0; i < count; ++i) {
            uint32_t size = 0;
            if (const uint8_t* r = ItemRow(Four(codes[i]), &size)) probes.push_back({r, size, want});
        }
    };
    add(kTwo, std::size(kTwo), 1);
    add(kOne, std::size(kOne), 0);
    if (probes.size() < 10) {
        char b[120]; snprintf(b, sizeof b, "gamestate: two-handed field not looked for - only %d probe weapons in the tables", (int)probes.size()); Log(b);
        return;
    }
    // candidates: (offset << 4) | bit, bit 8 = the whole byte
    auto find = [&](std::vector<uint32_t>& out) {
        out.clear();
        uint32_t size = UINT32_MAX;
        for (const Probe& p : probes) size = std::min(size, p.size);
        for (int bit = 8; bit >= 0 && out.empty(); --bit)   // whole bytes first
            for (uint32_t o = 0; o < size; ++o) {
                bool all = true;
                for (const Probe& p : probes) {
                    const uint8_t v = bit == 8 ? p.row[o] : (uint8_t)((p.row[o] >> bit) & 1u);
                    if (v != p.want) { all = false; break; }
                }
                if (all) out.push_back((o << 4) | (uint32_t)bit);
            }
    };
    std::vector<uint32_t> found;
    find(found);
    if (found.size() > 1) { add(kSwords, std::size(kSwords), 1); find(found); }
    std::string list;
    for (size_t i = 0; i < found.size() && i < 8; ++i) {
        char c[24]; snprintf(c, sizeof c, " 0x%X%s", found[i] >> 4, (found[i] & 15u) == 8 ? "" : (":" + std::to_string(found[i] & 15u)).c_str());
        list += c;
    }
    if (found.size() == 1) g_twoOffset = (int)found[0];
    char b[300];
    snprintf(b, sizeof b, "gamestate: two-handed field %s (%d place(s) fit:%s)", g_twoOffset >= 0 ? "found" : "NOT found - by kind only (spear, polearm, staff)",
             (int)found.size(), list.empty() ? " none" : list.c_str());
    Log(b);
    if (g_twoOffset >= 0) {   // what the swords read there: a barbarian's two-handed sword must be 1
        std::string swords;
        for (const char* s : kSwords) {
            uint32_t size = 0;
            const uint8_t* r = ItemRow(Four(s), &size);
            const uint32_t o = (uint32_t)g_twoOffset >> 4, bit = (uint32_t)g_twoOffset & 15u;
            swords += std::string(" ") + std::string(s, 3) + "=" + (r && o < size ? std::to_string(bit == 8 ? r[o] : (r[o] >> bit) & 1u) : "?");
        }
        snprintf(b, sizeof b, "gamestate: two-handed swords read:%s", swords.c_str());
        Log(b);
    }
}

// The item's "2handed"; -1 not known (no field found, or no such row).
int TwoHandedOf(const std::string& code) {
    if (code.size() != 4 || g_twoOffset < 0) return -1;
    uint32_t size = 0;
    const uint8_t* row = ItemRow(Four(code.c_str()), &size);
    const uint32_t o = (uint32_t)g_twoOffset >> 4, bit = (uint32_t)g_twoOffset & 15u;
    if (!row || o >= size) return -1;
    return bit == 8 ? row[o] != 0 : (int)((row[o] >> bit) & 1u);
}

// [weight] hero_strength (vr/hero_strength.h): the weapon's Strength requirement - Weapons.txt "reqstr" - in its Items row, a field the SDK does not name either; found the way the
// two above are: the offset and width at which a set of weapons whose requirements the game's own tables fix (a few of each tier) all read exactly those numbers. A build or a
// mod that changes them finds no field: the requirement is then a typical one for the weapon's kind (vr/hero_strength.h NominalReq).
int g_reqOffset = -2;                        // -2 not tried yet, -1 failed
int g_reqWidth = 0;                          // bytes: 1, 2 or 4
std::atomic<int> g_reqSide[2] = {{-1}, {-1}};   // each hand's weapon: its requirement, -1 not known
std::atomic<int> g_heroStrength{-1};         // the hero's Strength stat, -1 not read
std::atomic<bool> g_statFaulted{false};      // the stat getter faulted: not called again until the game restarts
std::atomic<bool> g_wantStrength{false};     // [weight] hero_strength is ticked: only then is the stat read at all (SetWantHeroStrength)

void CalibrateReqStr() {
    g_reqOffset = -1;
    if (!g_tables || g_typeOffset < 0) return;
    static const struct { const char* code; uint32_t req; } kAnchors[] = {
        {"axe ", 32}, {"lax ", 35}, {"2hs ", 35}, {"clm ", 47}, {"mpi ", 49}, {"lsd ", 55}, {"pik ", 60}, {"wax ", 67}, {"mau ", 69}, {"hal ", 75}, {"gma ", 99}, {"gsd ", 100}};
    struct Probe { const uint8_t* row; uint32_t size; uint32_t want; };
    std::vector<Probe> probes;
    for (const auto& a : kAnchors) {
        uint32_t size = 0;
        if (const uint8_t* r = ItemRow(Four(a.code), &size)) probes.push_back({r, size, a.req});
    }
    if (probes.size() < 8) {
        char b[160]; snprintf(b, sizeof b, "gamestate: strength requirement not looked for - only %d of %d probe weapons in the tables", (int)probes.size(), (int)std::size(kAnchors)); Log(b);
        return;
    }
    uint32_t size = UINT32_MAX;
    for (const Probe& p : probes) size = std::min(size, p.size);
    for (const int width : {2, 4, 1}) {
        std::vector<uint32_t> found;
        for (uint32_t o = 0; o + (uint32_t)width <= size; o += (uint32_t)width) {
            bool all = true;
            for (const Probe& p : probes) {
                uint32_t v = 0;
                memcpy(&v, p.row + o, (size_t)width);
                if (v != p.want) { all = false; break; }
            }
            if (all) found.push_back(o);
        }
        if (found.size() == 1) { g_reqOffset = (int)found[0]; g_reqWidth = width; break; }
        if (found.size() > 1) {   // more than one place says the same: not a field to trust
            char b[160]; snprintf(b, sizeof b, "gamestate: strength requirement: %d places fit at width %d - not used", (int)found.size(), width); Log(b);
            return;
        }
    }
    char b[220];
    if (g_reqOffset >= 0) snprintf(b, sizeof b, "gamestate: strength requirement at row offset 0x%X (%d bytes, bank %u, %d probe weapons)", g_reqOffset, g_reqWidth, (unsigned)g_bank, (int)probes.size());
    else snprintf(b, sizeof b, "gamestate: the strength requirement field was not found (%d probe weapons) - a typical one for the weapon's kind is used", (int)probes.size());
    Log(b);
}

// The item's Strength requirement; -1 not known (no field found, or no such row).
int ReqStrOf(const std::string& code) {
    if (code.size() != 4 || g_reqOffset < 0) return -1;
    uint32_t size = 0;
    const uint8_t* row = ItemRow(Four(code.c_str()), &size);
    if (!row || (uint32_t)(g_reqOffset + g_reqWidth) > size) return -1;
    uint32_t v = 0;
    memcpy(&v, row + g_reqOffset, (size_t)g_reqWidth);
    return v <= 1000 ? (int)v : -1;
}

// Hit by touch's thrust (vr/thrust_stroke.h): the weapon's animation class - Weapons.txt "wclass", the three letters the game swings it with (1ht one-hand thrust, 2ht
// two-hand thrust, 1hs, stf, bow...) - in its Items row, a field the SDK does not name either; found the way the ones above are: the place where a few base items whose
// class the game's own tables fix all spell it. A build that keeps it otherwise finds none: the weapon's kind decides then (spears, daggers, javelins thrust).
int g_classOffset = -2;                       // -2 not tried yet, -1 failed
std::atomic<int> g_thrustSide[2] = {{-1}, {-1}};   // each hand's weapon: 1 a thrust class, 0 another, -1 not known

void CalibrateWeaponClass() {
    g_classOffset = -1;
    if (!g_tables || g_typeOffset < 0) return;
    // dagger, javelin, spear, trident, short sword, hand axe, short staff, short bow, light crossbow
    static const struct { const char* code; const char* cls; } kAnchors[] = {
        {"dgr ", "1ht"}, {"jav ", "1ht"}, {"spr ", "2ht"}, {"tri ", "2ht"}, {"ssd ", "1hs"}, {"hax ", "1hs"}, {"sst ", "stf"}, {"sbw ", "bow"}, {"lxb ", "xbw"}};
    std::vector<thrust::ClassProbe> probes;
    for (const auto& a : kAnchors) {
        uint32_t size = 0;
        if (const uint8_t* r = ItemRow(Four(a.code), &size)) probes.push_back({r, size, a.cls});
    }
    char b[220];
    if (probes.size() < 6) {
        snprintf(b, sizeof b, "gamestate: weapon class not looked for - only %d of %d probe weapons in the tables (a thrust is by kind: spear, dagger, javelin)", (int)probes.size(), (int)std::size(kAnchors));
        Log(b);
        return;
    }
    uint32_t at[4] = {};
    const size_t found = thrust::FindClassField(probes.data(), probes.size(), at, 4);
    if (found >= 1) g_classOffset = (int)at[0];
    if (g_classOffset >= 0)
        snprintf(b, sizeof b, "gamestate: weapon class at row offset 0x%X (%d place(s) fit, %d probe weapons) - a thrust is by the weapon's own class (1ht, 2ht)", g_classOffset, (int)found, (int)probes.size());
    else snprintf(b, sizeof b, "gamestate: the weapon class field was not found (%d probe weapons) - a thrust is by kind: spear, dagger, javelin", (int)probes.size());
    Log(b);
}

// 1: the item's class is a thrust class (1ht, 2ht); 0: another; -1 not known (no field found, or no such row).
int ThrustOf(const std::string& code) {
    if (code.size() != 4 || g_classOffset < 0) return -1;
    uint32_t size = 0;
    const uint8_t* row = ItemRow(Four(code.c_str()), &size);
    if (!row || (uint32_t)g_classOffset + 4 > size) return -1;
    return thrust::ThrustClass(row + g_classOffset) ? 1 : 0;
}

// The corner map for the hand kept in a corner (vr/minimap_side.h; the setter is bearstonem/d2r-pcvr's finding, MIT):
// -1 off, else [hud] map_corner - set by vrcam in VR with [hud] map=1. Plain data only here (__try).
std::atomic<int> g_mapSideCorner{-1};
// [hud] map_rotate_flat (minimapside::FlatLease): -1 not wanted, else [hud] map_corner - the flat game's whole-screen map put in a corner while
// it is to turn, put back after. Set by vrcam's MapRotateFlatTick.
std::atomic<int> g_mapSideFlat{-1};
// [hud] flat_map_place (minimapside::PlaceKeeper): -1 the game's own, else the game's mode the flat game's map is kept in (1 left, 0 the
// whole screen, 2 right) - left, middle or right whether it turns or not. Set by vrcam's MapRotateFlatTick; FlatLease steps aside meanwhile.
std::atomic<int> g_mapPlaceFlat{-1};
// [hud] map_click_big (vr/map_laser.h): the map made big by the laser - the game's whole-screen map (mode 0) by the same setter, put back in its
// corner by the Keeper once it is let go. Set by xr.cpp.
std::atomic<bool> g_mapBig{false};
int ReadMapMode(uint64_t miniRva, uint64_t leftRva) noexcept {
    const uintptr_t mini = d2rsig::Addr(miniRva), left = d2rsig::Addr(leftRva);
    if (!mini || !left) return -1;
    __try {
        return minimapside::Mode(*reinterpret_cast<const volatile int32_t*>(mini), *reinterpret_cast<const volatile uint8_t*>(left));
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return -1;
    }
}
// [hud] map_stick_zoom (vr/map_zoom.h): the big map's zoom, the game's own. The idea and the two places are bearstonem/d2r-pcvr's (MIT: its
// wrist full map, vr/gamestate.cpp fullmapzoom, 966dbf8 / 3bb57af); written here afresh. Two hooks, put in once, the first time the stick asks
// for a zoom (xr.cpp SetBigMapZoom), each only where its entry bytes are 3.3.93787's (or found again by pattern, game_sigs.h): the AutoMap
// panel's draw method notes the panel this thread draws for as long as it runs, and the map's scale call inside it is given the stick's zoom
// in place of its own - only while our big map is up, the game's map in its whole-screen mode and the panel the AutoMap's (its vtable). Every
// other call goes through as it came; nothing of the game's memory is written.
namespace bigzoom {
constexpr uint64_t kPanelDrawRva = 0x14E3480, kScaleRva = 0xD1940, kPanelVtableRva = 0x1FDC8A8;
constexpr uint8_t kPanelEntry[] = {0x4c, 0x8b, 0xdc, 0x55, 0x53, 0x56, 0x57, 0x41, 0x54, 0x49, 0x8d, 0x6b, 0xa1};
constexpr uint8_t kScaleEntry[] = {0x4c, 0x89, 0x44, 0x24, 0x18, 0x53, 0x55, 0x56, 0x57, 0x41, 0x54, 0x41, 0x56, 0x41, 0x57};
using PanelDraw = uint64_t (*)(void*);
using Scale = void* (*)(void*, void*, void*, float);
PanelDraw g_origPanel = nullptr;
Scale g_origScale = nullptr;
std::atomic<bool> g_ready{false};
std::atomic<int> g_tried{0};                 // 0 not yet, 1 tried (in or not)
std::atomic<bool> g_installed{false};        // Install has finished (g_ready is the answer from then on)
std::atomic<float> g_wanted{0.0f};           // the stick's zoom (the game's units), 0 = the game's own
std::atomic<float> g_drawn{0.0f};            // what the big map's last scale call really drew at (0: none seen)
std::atomic<uint64_t> g_miniRva{0}, g_leftRva{0};   // the map mode's globals (MaintainMapSide's, once checked)
// [hud] flat_map_zoom (vr/flat_map_zoom.h): the flat game's level (past -1: an eighth of zoom less a step than its own) - any map mode, the
// AutoMap panel's call only; and what the last such call came with and was given (the log: FlatMapZoomSeen)
std::atomic<int> g_flatSteps{0};
std::atomic<float> g_flatGame{0.0f}, g_flatDrawn{0.0f};
std::atomic<int> g_flatMode{-1};
thread_local void* t_panel = nullptr;        // the panel this thread is drawing (OnPanelDraw's span)
bool IsMapPanel(void* self) noexcept {
    const uintptr_t vt = d2rsig::Addr(kPanelVtableRva);
    if (!vt || !self) return false;
    __try {
        return *reinterpret_cast<const volatile uint64_t*>(self) == vt;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
uint64_t OnPanelDraw(void* self) {
    void* const was = t_panel;
    t_panel = self;
    const uint64_t r = g_origPanel(self);
    t_panel = was;
    return r;
}
void* OnScale(void* out, void* rect, void* extra, float zoom) {
    const bool big = g_mapBig.load(std::memory_order_relaxed);
    const int flat = big ? 0 : g_flatSteps.load(std::memory_order_relaxed);
    if (t_panel && (big || flatzoom::Steers(flat)) && g_ready.load(std::memory_order_relaxed)) {
        const uint64_t mini = g_miniRva.load(std::memory_order_relaxed), left = g_leftRva.load(std::memory_order_relaxed);
        const int mode = mini ? ReadMapMode(mini, left) : -1;
        if (big && mode == 0 && IsMapPanel(t_panel)) {   // the whole-screen map, drawn by the AutoMap panel
            const float use = mapzoom::GameArg(zoom, g_wanted.load(std::memory_order_relaxed));
            g_drawn.store(mapzoom::GameRounded(use), std::memory_order_relaxed);
            return g_origScale(out, rect, extra, use);
        }
        if (flatzoom::Steers(flat) && IsMapPanel(t_panel)) {   // [hud] flat_map_zoom: the flat game's map, in whatever mode it is drawn
            const float use = flatzoom::Arg(zoom, flat);
            g_flatGame.store(zoom, std::memory_order_relaxed);
            g_flatDrawn.store(mapzoom::GameRounded(use), std::memory_order_relaxed);
            g_flatMode.store(mode, std::memory_order_relaxed);
            return g_origScale(out, rect, extra, use);
        }
    }
    return g_origScale(out, rect, extra, zoom);
}
// On the UI thread (MaintainMapSide), once a zoom has been asked for: the two hooks, or neither.
void Install() {
    if (g_tried.exchange(1)) return;
    const bool a = d2rsig::Hook(kPanelDrawRva, kPanelEntry, sizeof kPanelEntry, reinterpret_cast<void*>(&OnPanelDraw), reinterpret_cast<void**>(&g_origPanel));
    const bool b = a && d2rsig::Hook(kScaleRva, kScaleEntry, sizeof kScaleEntry, reinterpret_cast<void*>(&OnScale), reinterpret_cast<void**>(&g_origScale));
    g_ready.store(a && b && d2rsig::Addr(kPanelVtableRva) != 0);
    g_installed.store(true);
    char line[300];
    snprintf(line, sizeof line, "gamestate: the big map's zoom - %s (the map panel's draw %s, the map's scale %s, the panel's vtable %s)%s",
             g_ready.load() ? "the game's own zoom, steered (the stick on the big map, + / - on the flat game's)" : "NOT steered: the big map is magnified as a picture instead, the flat game's not zoomed",
             a ? "hooked" : d2rsig::Addr(kPanelDrawRva) ? "bytes differ" : "not found", b ? "hooked" : !a ? "not tried" : d2rsig::Addr(kScaleRva) ? "bytes differ" : "not found",
             d2rsig::Addr(kPanelVtableRva) ? "found" : "not found", " ([hud] map_stick_zoom, flat_map_zoom)");
    Log(line);
}
}   // namespace bigzoom
bool CallMapSetter(uintptr_t fn, int mode) noexcept {
    __try {
        reinterpret_cast<void (*)(int)>(fn)(mode);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
// On the UI thread (ReadItems): the game's map in the middle while it is to come into the hand - put in its corner.
void MaintainMapSide(bool havePlayer) {
    static int checked = 0;   // 0 not yet, 1 the setter's bytes as 3.3.93787 has them, -1 not (this build: nothing done)
    static uint64_t triedAt = 0;
    static minimapside::Globals globals;
    static minimapside::Keeper keeper;
    static int told = 0;
    static minimapside::FlatLease flatLease;
    static minimapside::PlaceKeeper placeKeeper;
    const int corner = g_mapSideCorner.load(), flatCorner = g_mapSideFlat.load(), place = g_mapPlaceFlat.load();
    const bool want = corner >= 0 && havePlayer && g_menu.load() == 0;
    // [hud] map_rotate_flat: wanted, or a map this lease moved to give back; [hud] flat_map_place: the player's place (no menu up either way;
    // the hand's own keeping goes first)
    const bool flat = !want && corner < 0 && havePlayer && g_menu.load() == 0 && (place >= 0 || flatCorner >= 0 || flatLease.Moved());
    // [hud] flat_map_zoom: the setter's globals and the zoom's hooks wanted, the map's side left alone (no want, no flat: returns below)
    const bool zoom = havePlayer && flatzoom::Steers(bigzoom::g_flatSteps.load());
    if ((!want && !flat && !zoom) || checked < 0) return;
    const uint64_t now = GetTickCount64();
    if (checked == 0) {
        if (triedAt && now - triedAt < 5000) return;
        triedAt = now;
        if (!d2rsig::Check(minimapside::kSetterRva, minimapside::kSetterSig, sizeof minimapside::kSetterSig)) {
            if (d2rsig::Addr(minimapside::kSetterRva)) {   // read, and other bytes: another build - the start's Settings.json rewrite only
                checked = -1;
                Log("gamestate: the game's map-mode setter is not where D2R 3.3.93787 has it - the map in the middle is not put in a corner while the game runs "
                    "(only at the start, Settings.json); put the mini map on the right in the game's options");
            }
            return;
        }
        globals = minimapside::MapGlobals(minimapside::kSetterRva, minimapside::kSetterSig);
        checked = 1;
    }
    const int mode = ReadMapMode(globals.mini, globals.left);
    bigzoom::g_miniRva.store(globals.mini);   // ([hud] map_stick_zoom: its scale call reads the mode too)
    bigzoom::g_leftRva.store(globals.left);
    if (bigzoom::g_wanted.load() > 0.0f || zoom) bigzoom::Install();   // (once: the first zoom asked for)
    if (!want && !flat) return;   // (the flat zoom alone: nothing more to do here)
    {   // [hud] map_click_big: the whole screen while big (asked again a second later if the game put it back), the Keeper's corner after
        static uint64_t bigAt = 0;
        static int bigTold = 0;
        if (g_mapBig.load()) {
            if (mode != 0 && (!bigAt || now - bigAt > 1000)) {
                bigAt = now ? now : 1;
                if (!CallMapSetter(d2rsig::Addr(minimapside::kSetterRva), 0)) {
                    checked = -1;
                    Log("gamestate: the game's map-mode setter faulted - not called again");
                    return;
                }
                if (bigTold < 5) { ++bigTold; Log("gamestate: the map made big by the laser - the game's whole-screen map (its own setter, this session only)"); }
            }
            return;
        }
        bigAt = 0;
    }
    if (flat) {
        const int set = place >= 0 ? placeKeeper.Step(place, mode, now) : flatLease.Step(flatCorner >= 0, mode, flatCorner, now);
        if (set < 0) return;
        if (!CallMapSetter(d2rsig::Addr(minimapside::kSetterRva), set)) {
            checked = -1;
            Log("gamestate: the game's map-mode setter faulted - not called again");
            return;
        }
        static int flatTold = 0;
        if (place >= 0) {
            static int placeTold = 0;
            if (placeTold < 10) {
                ++placeTold;
                Log(set == 1 ? "gamestate: [hud] flat_map_place - the game's map put in the left corner (the game's own setter, this session only)"
                    : set == 2 ? "gamestate: [hud] flat_map_place - the game's map put in the right corner (the game's own setter, this session only)"
                               : "gamestate: [hud] flat_map_place - the game's map put in the middle, its whole-screen map (the game's own setter, this session only)");
            }
        } else if (flatTold < 10) {
            ++flatTold;
            Log(set ? (set == 1 ? "gamestate: [hud] map_rotate_flat - the game's whole-screen map put in the left corner to be turned (the game's own setter, this "
                                  "session only; its options keep the player's choice)"
                                : "gamestate: [hud] map_rotate_flat - the game's whole-screen map put in the right corner to be turned (the game's own setter, this "
                                  "session only; its options keep the player's choice)")
                    : "gamestate: [hud] map_rotate_flat - the map put back to the whole screen, as the player had it (the turn is not wanted now)");
        }
        return;
    }
    const int set = keeper.Step(true, mode, corner, now);
    if (set < 0) return;
    if (!CallMapSetter(d2rsig::Addr(minimapside::kSetterRva), set)) {
        checked = -1;
        Log("gamestate: the game's map-mode setter faulted - not called again");
        return;
    }
    if (told < 5) {
        ++told;
        char b[260];
        snprintf(b, sizeof b, "gamestate: the game's map was in the middle (the whole screen: nothing for the hand) - put in the %s corner "
                 "(the game's own setter, this session only; its options keep the player's choice)", set == 1 ? "left" : "right");
        Log(b);
    }
}
// The game's map mode now (minimapside::Mode: 0 the whole screen, 1 the left corner, 2 the right), -1 not known (another build of the
// game, or not read yet): where [hud] map_direction's arrow goes. Read on the UI thread (ReadItems, as MaintainMapSide) only while
// vrcam asked for it within the last second (MapMode); vrcam gets the last value read.
std::atomic<int> g_mapModeLast{-1};
std::atomic<uint64_t> g_mapModeAskedAt{0};
std::atomic<int> g_mapModeChecked{0};   // 0 not yet, 1 the setter's bytes as 3.3.93787 has them, -1 not
minimapside::Globals g_mapModeGlobals;
int MapModeNow() {
    int checked = g_mapModeChecked.load();
    if (checked == 0) {
        if (!d2rsig::Addr(minimapside::kSetterRva)) return -1;   // (not yet: asked again)
        if (d2rsig::Check(minimapside::kSetterRva, minimapside::kSetterSig, sizeof minimapside::kSetterSig)) {
            g_mapModeGlobals = minimapside::MapGlobals(minimapside::kSetterRva, minimapside::kSetterSig);
            checked = 1;
        } else {
            checked = -1;
        }
        g_mapModeChecked.store(checked);
    }
    return checked > 0 ? ReadMapMode(g_mapModeGlobals.mini, g_mapModeGlobals.left) : -1;
}

// The hero's Strength: the game's unit stat getter (stat 0), found through the same three signatures as the life and mana read (vr/hand_vitals_game.cpp, vr/low_hp.cpp). Plain data
// only: __try cannot sit in a function that unwinds C++ objects. -1 when it cannot be read.
int ReadHeroStrength() noexcept {
    constexpr uint64_t kLocalIndex = 0x8B2D0, kClientPlayer = 0x9A480, kStat = 0x2F5020;
    const uintptr_t indexFn = d2rsig::Addr(kLocalIndex), playerFn = d2rsig::Addr(kClientPlayer), statFn = d2rsig::Addr(kStat);
    if (!indexFn || !playerFn || !statFn) return -1;
    __try {
        const int index = reinterpret_cast<int (*)()>(indexFn)();
        if (index < 0 || index >= 8) return -1;
        const uintptr_t player = reinterpret_cast<uintptr_t (*)(int)>(playerFn)(index);
        if (player < 0x10000) return -1;
        if (*reinterpret_cast<const volatile uint32_t*>(player) != 0) return -1;   // a player unit: its type is 0
        const uint8_t* thunk = reinterpret_cast<const uint8_t*>(statFn);
        if (thunk[0] == 0xFF && thunk[1] == 0x25) {   // a jump thunk through a slot the loader fills in: a slot still empty is not a getter
            int32_t disp;
            memcpy(&disp, thunk + 2, sizeof disp);
            if (*reinterpret_cast<const volatile uintptr_t*>(statFn + 6 + (intptr_t)disp) < 0x10000) return -1;
        }
        const int v = reinterpret_cast<int (*)(uintptr_t, int, int)>(statFn)(player, 0, 0);
        return v >= 0 && v <= 2000 ? v : -1;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        g_statFaulted.store(true);
        return -1;
    }
}

// The six throwing potions (Rancid Gas, Oil, Choking Gas, Exploding, Strangling Gas, Fulminating): item codes. They sit in a weapon slot
// like a javelin and are thrown by the weapon's attack, so they are a thrown weapon here whatever their ItemTypes row says.
constexpr uint32_t kThrowPotions[6] = {Four("gps "), Four("ops "), Four("gpm "), Four("opm "), Four("gpl "), Four("opl ")};
bool IsThrowPotionCode(const std::string& code) {
    if (code.size() != 4) return false;
    const uint32_t c = Four(code.c_str());
    for (const uint32_t p : kThrowPotions) if (c == p) return true;
    return false;
}

// Every Items row's weapon kind by its row index (an item unit's class id, unit +4), built once on the UI thread (the tables answer only
// there) for the readers on other threads: [gameplay] move_while_attacking reads a hero's weapon on the game's server (KindOfItemClass).
constexpr uint32_t kClassKinds = 4096;
std::atomic<uint8_t> g_classKind[kClassKinds] = {};
std::atomic<uint32_t> g_classKindCount{0};
bool g_classKindsBuilt = false;   // the UI thread only
void BuildClassKinds() {
    g_classKindsBuilt = true;
    if (!g_tables || !g_tables->getTable || g_typeOffset < 0) return;
    DataTables::TableView v{};
    v.structSize = DataTables::TableViewSize;
    if (g_tables->getTable(g_ctx, g_bank, DataTables::TableId::Items, &v) != DataTables::Result::Success || !v.rows || !v.rowSize ||
        (uint32_t)g_typeOffset + 2 > v.rowSize)
        return;
    const uint32_t n = tablerows::Usable(v.rowCount, kClassKinds);
    if (v.rowCount > kClassKinds) { char c[220]; tablerows::CapLine(c, sizeof c, "Items (weapon kinds by class)", v.rowCount, kClassKinds); Log(c); }
    uint32_t weapons = 0;
    for (uint32_t i = 0; i < n; ++i) {
        uint16_t t;
        memcpy(&t, (const uint8_t*)v.rows + (size_t)i * v.rowSize + g_typeOffset, 2);
        uint8_t kind = 0;
        for (const auto& [idx, type] : g_typeIndex) if (idx == t) { kind = (uint8_t)type; break; }
        g_classKind[i].store(kind, std::memory_order_relaxed);
        weapons += kind != 0;
    }
    g_classKindCount.store(n, std::memory_order_release);
    char b[160];
    snprintf(b, sizeof b, "gamestate: weapon kinds by item class ready (%u rows, %u weapons) - for a hero's weapon read on the game's server", n, weapons);
    Log(b);
}

// [weight] grab_items: each item class's code (the Items table's row index -> its four letters), built once on the UI thread for readers on other threads - the hand that
// took an item off the ground shows our copy of it by its code. The code's place in a row is found from three rows the code finds (findRowByCode).
std::atomic<uint32_t> g_classCode[kClassKinds] = {};
std::atomic<uint32_t> g_classCodeCount{0};
bool g_classCodesBuilt = false;   // the UI thread only
// [hud] loot_beams (vr/loot_beams.h): each item class's base tier - 1 normal, 2 exceptional, 3 elite, 0 not a weapon or armour - from its row's
// ubercode and ultracode (the same base's exceptional and elite codes): the class's own code equal to its ultracode is elite, to its ubercode
// exceptional, any other with them set normal. Their places in a row are found from two rows whose codes are known: a cap (xap, uap) and a hand
// axe (9ha, 7ha). A white elite armour gets a beam (Larzuk's sockets, a runeword's base), a white cap does not.
std::atomic<uint8_t> g_classTier[kClassKinds] = {};
std::atomic<uint32_t> g_classTierCount{0};
void BuildClassTiers(const DataTables::TableView& v, const uint8_t* hax, uint32_t haxSize, const uint8_t* cap, uint32_t capSize, int codeAt, uint32_t n) {
    auto find = [&](const char* forCap, const char* forHax) {
        for (uint32_t o = 0; o + 4 <= std::min({capSize, haxSize, v.rowSize}); o += 4) {
            uint32_t a, b;
            memcpy(&a, cap + o, 4);
            memcpy(&b, hax + o, 4);
            if (a == Four(forCap) && b == Four(forHax) && (int)o != codeAt) return (int)o;
        }
        return -1;
    };
    const int uber = find("xap ", "9ha "), ultra = find("uap ", "7ha ");
    if (uber < 0 || ultra < 0) {
        Log("gamestate: item tiers by class - the ubercode / ultracode places in the Items table not found: loot beams judge white items by their sockets only");
        return;
    }
    auto set = [](uint32_t c) { return c != 0 && c != 0x20202020u; };
    uint32_t elite = 0, exceptional = 0;
    for (uint32_t i = 0; i < n; ++i) {
        const uint8_t* row = (const uint8_t*)v.rows + (size_t)i * v.rowSize;
        uint32_t c, u, x;
        memcpy(&c, row + codeAt, 4);
        memcpy(&u, row + uber, 4);
        memcpy(&x, row + ultra, 4);
        const uint8_t tier = !set(u) && !set(x) ? 0 : c == x ? 3 : c == u ? 2 : 1;
        elite += tier == 3;
        exceptional += tier == 2;
        g_classTier[i].store(tier, std::memory_order_relaxed);
    }
    g_classTierCount.store(n, std::memory_order_release);
    char b[200];
    snprintf(b, sizeof b, "gamestate: item tiers by class ready (ubercode at +0x%X, ultracode at +0x%X; %u exceptional, %u elite bases) - for loot beams",
             (unsigned)uber, (unsigned)ultra, exceptional, elite);
    Log(b);
}
// [hud] loot_beams_by_type (vr/loot_beams.h): each item class's kinds for the tick boxes - rune, gem, charm, jewel, quest, gold, potion,
// scroll (scrolls, tomes, keys, arrows), weapon, armour - from the game's own tables: the class's ItemTypes row (the Items row's type field,
// CalibrateTypes) and its parents (ItemTypes Equiv1 / Equiv2, up to the top), and the Items row's quest field. The fields' places are found from
// rows whose values are known: Equiv1 from the charms (scha, mcha, lcha under char) and the potions (hpot, mpot under poti), Equiv2 from the
// Amazon's own weapons (abow, aspe, ajav under amaz); the quest byte from quest items against others. Equiv1 not found: no kinds read, the
// boxes go by the item's code (lootbeams::KindsFromCode). The quest byte not found: the quest items by their codes.
std::atomic<uint16_t> g_classLoot[kClassKinds] = {};
std::atomic<uint32_t> g_classLootCount{0};
void BuildLootKinds(const DataTables::TableView& items, int codeAt, uint32_t n) {
    namespace lb = lootbeams;
    DataTables::TableView t{};
    t.structSize = DataTables::TableViewSize;
    if (g_tables->getTable(g_ctx, g_bank, DataTables::TableId::ItemTypes, &t) != DataTables::Result::Success || !t.rows || !t.rowSize || !t.rowCount) {
        Log("gamestate: loot beams by type - no ItemTypes table: the tick boxes go by the items' codes");
        return;
    }
    auto typeRow = [&](const char* code, uint32_t* index) -> const uint8_t* {
        DataTables::RowView v{};
        v.structSize = DataTables::RowViewSize;
        if (g_tables->findRowByCode(g_ctx, g_bank, DataTables::TableId::ItemTypes, lb::Four(code), &v) != DataTables::Result::Success || !v.row) return nullptr;
        if (index) *index = v.rowIndex;
        return (const uint8_t*)v.row;
    };
    // the type's own code in its row
    int typeCodeAt = -1;
    {
        const char* probe[3] = {"rune", "char", "gold"};
        const uint8_t* rows[3];
        for (int i = 0; i < 3; ++i) if (!(rows[i] = typeRow(probe[i], nullptr))) { Log("gamestate: loot beams by type - rune / char / gold not in ItemTypes: by the items' codes"); return; }
        for (uint32_t o = 0; o + 4 <= t.rowSize && typeCodeAt < 0; o += 4) {
            bool all = true;
            for (int i = 0; i < 3 && all; ++i) { uint32_t c; memcpy(&c, rows[i] + o, 4); all = c == lb::Four(probe[i]); }
            if (all) typeCodeAt = (int)o;
        }
        if (typeCodeAt < 0) { Log("gamestate: loot beams by type - the code's place in an ItemTypes row not found: by the items' codes"); return; }
    }
    // Equiv1, Equiv2: child -> parent pairs
    auto findParent = [&](const char* const (*pairs)[2], int count, int skip) {
        const uint8_t* rows[8]; uint32_t sizes[8]; uint16_t want[8];
        int k = 0;
        for (int i = 0; i < count && k < 8; ++i) {
            uint32_t parent = 0;
            const uint8_t* child = typeRow(pairs[i][0], nullptr);
            if (!child || !typeRow(pairs[i][1], &parent)) continue;
            rows[k] = child; sizes[k] = t.rowSize; want[k] = (uint16_t)parent; ++k;
        }
        return k >= 3 ? lb::FindU16(rows, sizes, want, k, skip) : -1;
    };
    static const char* const kEquiv1[][2] = {{"scha", "char"}, {"mcha", "char"}, {"lcha", "char"}, {"hpot", "poti"}, {"mpot", "poti"}};
    static const char* const kEquiv2[][2] = {{"abow", "amaz"}, {"aspe", "amaz"}, {"ajav", "amaz"}};
    const int equiv1 = findParent(kEquiv1, (int)std::size(kEquiv1), typeCodeAt);
    if (equiv1 < 0) { Log("gamestate: loot beams by type - ItemTypes Equiv1's place not found: by the items' codes"); return; }
    int equiv2 = findParent(kEquiv2, (int)std::size(kEquiv2), equiv1);
    if (equiv2 == typeCodeAt || equiv2 == typeCodeAt + 2) equiv2 = -1;
    // the quest byte in an Items row
    int questAt = -1;
    {
        static const char* const kQuest[] = {"leg ", "hst ", "bks ", "box ", "tr1 ", "qf1 ", "hfh ", "vip "};
        static const char* const kOther[] = {"hax ", "cap ", "hp1 ", "sbw ", "r01 ", "jew ", "cm1 ", "gld ", "amu ", "rin ", "isc ", "key ", "uap ", "gpr "};
        const uint8_t* q[std::size(kQuest)]; uint32_t qs[std::size(kQuest)];
        const uint8_t* o[std::size(kOther)]; uint32_t os[std::size(kOther)];
        int nq = 0, no = 0;
        for (const char* c : kQuest) if ((q[nq] = ItemRow(Four(c), &qs[nq]))) ++nq;
        for (const char* c : kOther) if ((o[no] = ItemRow(Four(c), &os[no]))) ++no;
        questAt = lb::FindQuestByte(q, qs, nq, o, os, no);
    }
    const uint32_t types = t.rowCount;
    auto codeOf = [&](uint32_t i) { uint32_t c; memcpy(&c, (const uint8_t*)t.rows + (size_t)i * t.rowSize + typeCodeAt, 4); return c; };
    auto parentsOf = [&](uint32_t i, uint32_t* out) {
        const uint8_t* row = (const uint8_t*)t.rows + (size_t)i * t.rowSize;
        int k = 0;
        for (int at : {equiv1, equiv2}) {
            if (at < 0 || (uint32_t)at + 2 > t.rowSize) continue;
            uint16_t p; memcpy(&p, row + at, 2);
            out[k++] = p;
        }
        return k;
    };
    std::vector<uint32_t> typeKinds(types);
    for (uint32_t i = 0; i < types; ++i) typeKinds[i] = lb::KindsOfType(i, types, codeOf, parentsOf);
    uint32_t counts[10] = {};
    for (uint32_t i = 0; i < n; ++i) {
        const uint8_t* row = (const uint8_t*)items.rows + (size_t)i * items.rowSize;
        uint16_t type; memcpy(&type, row + g_typeOffset, 2);
        uint32_t code; memcpy(&code, row + codeAt, 4);
        const uint8_t quest = questAt >= 0 && (uint32_t)questAt < items.rowSize ? row[questAt] : 0;
        const uint32_t k = lb::ClassKinds(type < types ? typeKinds[type] : 0, questAt >= 0, quest, code);
        for (int b = 0; b < 10; ++b) counts[b] += (k >> b) & 1u;
        g_classLoot[i].store((uint16_t)k, std::memory_order_relaxed);
    }
    g_classLootCount.store(n, std::memory_order_release);
    char b[400];
    snprintf(b, sizeof b, "gamestate: loot beams by type ready (ItemTypes Equiv1 +0x%X, Equiv2 %s%X, quest byte %s%X) - %u runes, %u gems, %u charms, "
             "%u jewels, %u quest, %u gold, %u potions, %u scrolls/keys/arrows, %u weapons, %u armours", (unsigned)equiv1, equiv2 < 0 ? "none " : "+0x",
             (unsigned)(equiv2 < 0 ? 0 : equiv2), questAt < 0 ? "none (by codes) " : "+0x", (unsigned)(questAt < 0 ? 0 : questAt), counts[0], counts[1],
             counts[2], counts[3], counts[4], counts[5], counts[6], counts[7], counts[8], counts[9]);
    Log(b);
}
void BuildClassCodes() {
    g_classCodesBuilt = true;
    if (!g_tables || !g_tables->getTable || !g_tables->findRowByCode) return;
    DataTables::TableView v{};
    v.structSize = DataTables::TableViewSize;
    if (g_tables->getTable(g_ctx, g_bank, DataTables::TableId::Items, &v) != DataTables::Result::Success || !v.rows || !v.rowSize) return;
    const char* probe[3] = {"hp1 ", "hax ", "cap "};
    const uint8_t* rows[3];
    uint32_t sizes[3];
    for (int i = 0; i < 3; ++i) if (!(rows[i] = ItemRow(Four(probe[i]), &sizes[i]))) return;
    int offset = -1;
    for (uint32_t o = 0; o + 4 <= std::min({sizes[0], sizes[1], sizes[2], v.rowSize}) && offset < 0; o += 4) {
        bool all = true;
        for (int i = 0; i < 3 && all; ++i) { uint32_t c; memcpy(&c, rows[i] + o, 4); all = c == Four(probe[i]); }
        if (all) offset = (int)o;
    }
    if (offset < 0) { Log("gamestate: item codes by class - the code's place in the Items table not found: no copies of items taken off the ground"); return; }
    const uint32_t n = tablerows::Usable(v.rowCount, kClassKinds);
    if (v.rowCount > kClassKinds) { char c[220]; tablerows::CapLine(c, sizeof c, "Items (item codes by class)", v.rowCount, kClassKinds); Log(c); }
    for (uint32_t i = 0; i < n; ++i) {
        uint32_t c;
        memcpy(&c, (const uint8_t*)v.rows + (size_t)i * v.rowSize + offset, 4);
        g_classCode[i].store(c, std::memory_order_relaxed);
    }
    g_classCodeCount.store(n, std::memory_order_release);
    BuildClassTiers(v, rows[1], sizes[1], rows[2], sizes[2], offset, n);
    BuildLootKinds(v, offset, n);
    char b[160];
    snprintf(b, sizeof b, "gamestate: item codes by class ready (%u rows, the code at +0x%X of a row) - for the copy of an item taken off the ground", n, (unsigned)offset);
    Log(b);
}

// D2RVR_TYPE_* of one hand's item; 0 for nothing, or a quiver/shield (not a weapon).
uint32_t KindOf(const std::string& code) {
    if (IsThrowPotionCode(code)) return D2RVR_TYPE_THROWING;
    if (code.size() != 4 || g_typeOffset < 0) return 0;
    uint32_t size = 0;
    const uint8_t* row = ItemRow(Four(code.c_str()), &size);
    if (!row || (uint32_t)g_typeOffset + 2 > size) return 0;
    uint16_t t; memcpy(&t, row + g_typeOffset, 2);
    for (const auto& [idx, type] : g_typeIndex) if (idx == t) return type;
    return 0;
}

// A shield: its Items row's type is one of the shield types (not a weapon, so KindOf reads 0 for it).
bool IsShield(const std::string& code) {
    if (code.size() != 4 || g_typeOffset < 0) return false;
    uint32_t size = 0;
    const uint8_t* row = ItemRow(Four(code.c_str()), &size);
    uint16_t type = 0;
    if (!row || (uint32_t)g_typeOffset + sizeof type > size) return false;
    memcpy(&type, row + g_typeOffset, sizeof type);
    return std::find(g_shieldTypes.begin(), g_shieldTypes.end(), (uint32_t)type) != g_shieldTypes.end();
}
// A Necromancer's head: its Items row's type is head.
bool IsHead(const std::string& code) {
    if (code.size() != 4 || g_typeOffset < 0 || g_headType < 0) return false;
    uint32_t size = 0;
    const uint8_t* row = ItemRow(Four(code.c_str()), &size);
    uint16_t type = 0;
    if (!row || (uint32_t)g_typeOffset + sizeof type > size) return false;
    memcpy(&type, row + g_typeOffset, sizeof type);
    return type == (uint32_t)g_headType;
}

void Publish() {
    D2RVR_State s{};
    s.version = D2RVR_STATE_VERSION;
    s.weaponClass = g_weapon.load();
    s.menuOpen = g_menu.load();
    s.weaponSet = g_set.load();
    s.weaponType = g_type.load();
    s.viewMode = g_view.load();
    s.twoHanded = g_two.load();
    link::PublishState(s);
    if (!g_state) return;
    g_state->weaponClass = g_weapon.load();
    g_state->menuOpen = g_menu.load();
    g_state->weaponSet = g_set.load();
    g_state->weaponType = g_type.load();
    g_state->viewMode = g_view.load();
    const int hero = skel::HeroClass();
    g_state->twoHanded = g_two.load() | D2RVRHeroBits(hero) | g_stickBits.load();   // (and the hero's class, for D2R VR Settings: bits 8 - 12; the thumbstick check: 13 - 15)
    {   // once per game start / change of hero
        static int told = -2;
        static const char* const kNames[8] = {"Amazon", "Sorceress", "Necromancer", "Paladin", "Barbarian", "Druid", "Assassin", "Warlock"};
        if (hero != told && hero >= 0 && hero < 8) {
            told = hero;
            char b[120];
            snprintf(b, sizeof b, "gamestate: hero class: %s", kNames[hero]);
            Log(b);
        }
    }
    g_state->version = D2RVR_STATE_VERSION;
    g_state->counter++;
}

std::atomic<uint64_t> g_player{0};   // the local player's handle, as the SDK gives it (vrcam tries it as the hero unit)
void ReadSkills();              // which skills fly along the hand, below

// The belt's bottom row: the item code in each of its four columns (0 = empty), what the potion
// keys 1-4 drink. Each belt item comes as x 0..15 (column x % 4, row x / 4) with y 0, or as
// column x and row y - both read (the d2r-pcvr fork found the same, 2026-10-13).
std::atomic<uint32_t> g_belt[4] = {};
std::atomic<uint32_t> g_beltId[4] = {};   // ... and that item's own id (the game's unit id): a bottle drunk or dropped is told from the next of its kind falling into its place
struct BeltRow { uint32_t code[4] = {}, id[4] = {}; };
Inventory::IterationAction __cdecl BeltItem(const PluginContext*, const Items::ItemInfo* i, void* user) noexcept {
    auto* bottom = static_cast<BeltRow*>(user);
    if (!i || i->container != Items::ItemContainer::Belt) return Inventory::IterationAction::Continue;
    int column = -1, row = -1;
    if (i->x >= 0 && i->x < 16 && i->y == 0) { column = i->x % 4; row = i->x / 4; }
    else if (i->x >= 0 && i->x < 4 && i->y >= 0 && i->y < 4) { column = i->x; row = i->y; }
    if (column >= 0 && row == 0) { bottom->code[column] = i->code; bottom->id[column] = i->runtimeId; }
    return Inventory::IterationAction::Continue;
}
void ReadBelt(const PluginContext* ctx, PlayerHandle player, bool havePlayer) {
    BeltRow bottom;
    if (havePlayer && g_inventory->forEachInventoryItem) {
        const Inventory::ItemFilter filter{sizeof filter, 0, Items::ContainerBit(Items::ItemContainer::Belt), 0};
        if (g_inventory->forEachInventoryItem(ctx, player, &filter, &BeltItem, &bottom) != Inventory::Result::Success)
            return;   // kept as it was
    }
    for (int c = 0; c < 4; ++c) { g_belt[c].store(bottom.code[c]); g_beltId[c].store(bottom.id[c]); }
}

// On the UI thread: the two hands of the active set.
void __cdecl ReadItems(const PluginContext* ctx, void* user) noexcept {
    if (!g_readQueued.Claim(uiticket::FromUser(user))) return;   // come after its lease, replaced
    PlayerHandle player = InvalidPlayerHandle;
    const bool havePlayer = g_inventory && g_inventory->getLocalPlayer(ctx, &player) == Inventory::Result::Success && player != InvalidPlayerHandle;
    g_player.store(havePlayer ? player : 0);
    // The swap count below is one player's (2026-10-13: it went on from the last game's into the
    // next, another hero's): another player starts it again. With no player (the menus, perhaps
    // a load) the set is not known - kept for the same player coming back.
    static PlayerHandle lastPlayer = InvalidPlayerHandle;
    static uint32_t lastHands[2] = {}, lastOther[2] = {}, keptSet = 0;
    static bool seen = false;
    if (havePlayer && player != lastPlayer) {
        lastPlayer = player;
        seen = false;
        lastHands[0] = lastHands[1] = lastOther[0] = lastOther[1] = 0;
        keptSet = 0;
        g_set.store(0);
    }
    panelinput::UiTick(havePlayer, g_menu.load() != 0);   // the laser's mouse done: the pad's layout back in a game
    MaintainMapSide(havePlayer);   // the corner map for the hand: the game's map out of the middle (vr/minimap_side.h)
    if (const uint64_t asked = g_mapModeAskedAt.load(); asked && GetTickCount64() - asked < 1000)   // [hud] map_direction: the map's mode for vrcam
        g_mapModeLast.store(havePlayer ? MapModeNow() : -1);
    if (g_inventory) ReadBelt(ctx, player, havePlayer);
    if (!g_inventory || !g_items || !havePlayer) {
        g_weapon.store(D2RVR_WEAPON_UNKNOWN);
        g_type.store(D2RVR_TYPE_UNKNOWN);
        g_leftShield.store(false);
        g_rightShield.store(false);
        g_headSide.store(-1);
        g_held.store(0);
        g_two.store(0);
        g_heroStrength.store(-1);
        g_reqSide[0].store(-1);
        g_reqSide[1].store(-1);
        g_thrustSide[0].store(-1);
        g_thrustSide[1].store(-1);
        if (const uint32_t s = g_set.exchange(0)) keptSet = s;
        Publish();
        return;
    }
    if (keptSet) { g_set.store(keptSet); keptSet = 0; }
    // Body locations 4/5 are the hands as the game asks for them; 11/12 the
    // other set's. Which set is active - I or II - the SDK does not say, so:
    // the item's own body location, if it reads 11/12 while it sits in the
    // hands, says set II; failing that, every swap (the two pairs trading
    // places) flips the count, starting from set I.
    std::string code[2];          // [0] right (body location 4), [1] left (5)
    int32_t ownLoc[2] = {-1, -1}; // the items' own body location
    uint32_t id[4] = {};          // runtime ids at 4, 5, 11, 12
    std::string other[2];
    for (int i = 0; i < 4; ++i) {
        const int loc = i < 2 ? 4 + i : 9 + i;
        ItemHandle item = InvalidItemHandle;
        if (g_inventory->getEquippedItem(ctx, player, loc, &item) != Inventory::Result::Success || item == InvalidItemHandle) continue;
        Items::ItemInfo info{};
        info.structSize = sizeof info;
        if (g_items->getItemInfo(ctx, item, &info) != Items::Result::Success) continue;
        id[i] = info.runtimeId ? info.runtimeId : info.code;
        if (i < 2) { code[i] = CodeText(info.code); ownLoc[i] = info.bodyLocation; }
        else other[i - 2] = CodeText(info.code);
    }
    uint32_t set = g_set.load();
    if (ownLoc[0] == 11 || ownLoc[1] == 12) set = 2;                    // the game's own word for it
    else if (ownLoc[0] == 4 || ownLoc[1] == 5 || (!id[0] && !id[1])) {
        // no word: a swap shows as the two pairs trading places - the hands holding what the
        // other set held, the other set what the hands held. Empty hands count (2026-10-13: a
        // swap to an empty set was never seen, so the swap back flipped the count the wrong way
        // round for good); a weapon taken off is no swap - the other set did not take it.
        const bool swapped = seen && (id[0] != lastHands[0] || id[1] != lastHands[1]) &&
                             id[0] == lastOther[0] && id[1] == lastOther[1] &&
                             id[2] == lastHands[0] && id[3] == lastHands[1];
        if (set == 0) set = 1;
        else if (swapped) set = set == 1 ? 2 : 1;
    }
    if (id[0] || id[1] || id[2] || id[3]) {
        seen = true;
        lastHands[0] = id[0]; lastHands[1] = id[1]; lastOther[0] = id[2]; lastOther[1] = id[3];
    }
    if (set != g_set.load()) {
        g_set.store(set);
        char b[200];
        snprintf(b, sizeof b, "gamestate: weapon set %u (hands '%s' '%s' own locations %d %d, other set '%s' '%s')", set,
                 code[0].c_str(), code[1].c_str(), ownLoc[0], ownLoc[1], other[0].c_str(), other[1].c_str());
        Log(b);
    }
    uint32_t cls = D2RVR_WEAPON_NONE;
    for (const std::string& c : code) {
        if (IsBow(c)) cls = D2RVR_WEAPON_BOW;
        else if (IsCrossbow(c) && cls != D2RVR_WEAPON_BOW) cls = D2RVR_WEAPON_CROSSBOW;
    }
    if (cls == D2RVR_WEAPON_NONE && (!code[0].empty() || !code[1].empty())) cls = D2RVR_WEAPON_MELEE;
    // The kind, whichever set: the right hand's weapon, else the left's (a bow
    // sits in the left with the quiver in the right); a hand holding no weapon
    // kind we know (a shield) is skipped. Unknown kinds fall back to the class.
    if (g_typeOffset == -2) CalibrateTypes();
    if (!g_classKindsBuilt && g_typeOffset >= 0) BuildClassKinds();
    if (!g_classCodesBuilt && g_typeOffset >= 0) BuildClassCodes();   // (g_bank is the one the types were found in)
    if (g_twoOffset == -2 && g_typeOffset >= 0) CalibrateTwoHanded();
    if (g_classOffset == -2 && g_typeOffset >= 0) CalibrateWeaponClass();
    for (int side = 0; side < 2; ++side) g_thrustSide[side].store(ThrustOf(code[side]));   // hit by touch's thrust: each hand's weapon's class (vr/thrust_stroke.h)
    ReadSkills();
    if (!g_wantStrength.load()) {                                                      // [weight] hero_strength unticked: nothing of the game is asked
        g_heroStrength.store(-1);
        g_reqSide[0].store(-1);
        g_reqSide[1].store(-1);
    } else {
        if (g_reqOffset == -2 && g_typeOffset >= 0) CalibrateReqStr();
        for (int side = 0; side < 2; ++side) g_reqSide[side].store(ReqStrOf(code[side]));   // [weight] hero_strength: each hand's weapon's Strength requirement ...
        if (!g_statFaulted.load()) {                                                       // ... and the hero's Strength
            const int str = ReadHeroStrength();
            const int was = g_heroStrength.exchange(str);
            if ((was < 0) != (str < 0)) {
                char b[160];
                if (str >= 0) snprintf(b, sizeof b, "gamestate: the hero's Strength is read: %d", str);
                else snprintf(b, sizeof b, "gamestate: the hero's Strength cannot be read now");
                Log(b);
            }
        }
    }
    uint32_t kind = KindOf(code[0]);
    int from = 0;   // the hand the kind came from
    if (!kind && (kind = KindOf(code[1])) != 0) from = 1;
    if (!kind) kind = cls == D2RVR_WEAPON_BOW ? D2RVR_TYPE_BOW : cls == D2RVR_WEAPON_CROSSBOW ? D2RVR_TYPE_CROSSBOW
                    : cls == D2RVR_WEAPON_MELEE ? D2RVR_TYPE_OTHER : D2RVR_TYPE_UNARMED;
    g_type.store(kind);
    g_kindSide[0].store(KindOf(code[0]));
    g_kindSide[1].store(KindOf(code[1]));
    for (int side = 0; side < 2; ++side) {   // the item code as one number (vr/blade_shape.h Code): its blade is per base item
        uint32_t packed = 0;
        for (int i = 0; i < 4; ++i) packed |= static_cast<uint32_t>(static_cast<uint8_t>(i < static_cast<int>(code[side].size()) ? code[side][i] : ' ')) << (8 * i);
        g_codeSide[side].store(code[side].empty() ? 0u : packed);
    }
    g_leftShield.store(IsShield(code[1]));
    g_rightShield.store(IsShield(code[0]));
    g_headSide.store(IsHead(code[1]) ? 1 : IsHead(code[0]) ? 0 : -1);
    g_held.store((code[0].empty() ? 0u : 1u) | (code[1].empty() ? 0u : 2u));
    // Two-handed: the weapon's own "2handed"; without the field, a spear, a polearm
    // or a staff (all two-handed in D2) and nothing else. In both hands: the other
    // hand's slot is empty too - a barbarian's two-handed sword beside another weapon
    // is held in one (a bow's quiver sits in the other slot, but a bow is never held so).
    uint32_t two = 0;
    if (const int t = TwoHandedOf(code[from]); t >= 0) two = (t ? D2RVR_TWO_HANDED : 0u) | D2RVR_TWO_HANDED_KNOWN;
    else if (kind == D2RVR_TYPE_SPEAR || kind == D2RVR_TYPE_POLEARM || kind == D2RVR_TYPE_STAFF) two = D2RVR_TWO_HANDED;
    if ((two & D2RVR_TWO_HANDED) && code[from ^ 1].empty()) two |= D2RVR_TWO_HANDS_ON;
    if (KindOf(code[1]) != 0) two |= D2RVR_LEFT_WEAPON;   // a weapon in the left hand (KindOf: no shield, no quiver)
    g_two.store(two);
    g_from.store((uint32_t)from);
    {   // FNV-1a over both codes: a new grip for any change of what the hands hold
        uint32_t h = 2166136261u;
        for (const std::string* c : {&code[0], &code[1]}) {
            for (const char ch : *c) { h ^= (uint8_t)ch; h *= 16777619u; }
            h ^= 0xFFu; h *= 16777619u;
        }
        g_handsKey.store(h);
    }
    static std::string told[2];
    if (code[0] != told[0] || code[1] != told[1]) {
        told[0] = code[0]; told[1] = code[1];
        char b[200];
        snprintf(b, sizeof b, "gamestate: hands right '%s' left '%s' -> %s, tab D2R %s%s%s", code[0].c_str(), code[1].c_str(),
                 cls == D2RVR_WEAPON_BOW ? "bow" : cls == D2RVR_WEAPON_CROSSBOW ? "crossbow" : cls == D2RVR_WEAPON_MELEE ? "melee" : "empty",
                 kD2RVRWeaponTypeNames[kind], !(two & D2RVR_TWO_HANDED) || cls != D2RVR_WEAPON_MELEE ? "" : (two & D2RVR_TWO_HANDS_ON) ? ", two-handed, in both hands" : ", two-handed, in one hand (the other holds something)",
                 (two & D2RVR_TWO_HANDED) && cls == D2RVR_WEAPON_MELEE && !(two & D2RVR_TWO_HANDED_KNOWN) ? " (by kind)" : "");
        Log(b);
    }
    g_weapon.store(cls);
    if (g_state) {
        memset(g_state->rightCode, ' ', 4); memset(g_state->leftCode, ' ', 4);
        memcpy(g_state->rightCode, code[0].data(), std::min<size_t>(4, code[0].size()));
        memcpy(g_state->leftCode, code[1].data(), std::min<size_t>(4, code[1].size()));
    }
    shieldsmite::UiRead();   // [gameplay] shield_smite: which pad slot holds Smite (the game's own tables, UI thread)
    doubleswing::UiRead();   // [hands] double_swing_by_hands: which pad slots hold Double Swing and Frenzy, the hero's level in them (UI thread; nothing when off)
    meleearm::UiRead();      // [gameplay] melee_skill_armed: the skills on the pad's face-button slots, the hero's level in the armed one (UI thread; nothing when off)
    pointwire::UiRead();     // [gameplay] teleport_circle: which pad slots hold a point skill (UI thread; nothing when off)
    vrc::LootBeamsUiRead();  // [hud] loot_beams: the items on the floor worth a pillar of light (UI thread; nothing when off)
    Publish();
}

std::set<std::string> g_panels;   // open panels, UI thread only
std::atomic<bool> g_invOnly{false};   // a menu is open and every menu open is the inventory (handinv::IsInventoryPanel; InventoryOnly)
std::atomic<bool> g_invOpen{false};   // [belt] refill_key: the player's inventory is among the open panels (alone, or beside the stash, a trader, the cube)
std::atomic<bool> g_mercPanel{false};   // [hud] allies_merc_click: the merc's inventory panel (the keyboard's, O) open and no pad's tabbed menu (UISwitcher)

// A panel that takes the controller away from the game. Names as D2R 3.3
// loads them (2026-10-02 log): VendorPanelLayout, PlayerInventoryExpansionLayout,
// BankExpansionLayout, HoradricCubeLayout, CharacterStatsPanel, SkillsTreePanel,
// SkillSelect, QuestLogPanelExpansion, PauseLayoutGarden. The HUD's own panels
// (HUDPanel, MiniMenuPanel, HireablesPanel, TooltipsPanel, ShowItemsPanel...)
// stay open all game and are not menus - "Menu" alone matched MiniMenuPanel.
// With the laser on the menus ([openxr] laser, native OpenXR; SetLaserPanels) the modal ones
// bearstonem/d2r-pcvr found besides (MIT, its steamvr/native_panels.h) too - the laser has them on
// the flat picture: an NPC's speech scroll (it may outlive NpcDialogPanel), Inifuss' scroll, the
// gold and quantity boxes, a confirmation, and the pad layout's tabbed menu (UISwitcher: its page
// changes closed the menu for a frame, 2026-10-12). Not its ControllerOverlay, which d2r-pcvr counts
// too: it stayed open after the menu closed (the log, 2026-10-12) - first person would stay flat.
bool IsMenuPanel(const std::string& n) {
    const bool laser = g_laserPanels.load();
    if (laser && n == "UISwitcher") return true;
    if (n.rfind("HUD", 0) == 0 || n.rfind("MiniMenu", 0) == 0) return false;
    static const char* const kMenu[] = {"Vendor", "PlayerInventory", "Bank", "Stash", "HoradricCube", "CharacterStats",
                                        "SkillsTree", "SkillSelect", "QuestLog", "Pause", "Waypoint", "Npc", "NPC",
                                        "Trade", "Gamble", "HirelingInventory", "MercenaryInventory", "Options"};
    static const char* const kLaserMenu[] = {"ScrollSpeech", "ScrollOfInifuss", "GoldTransfer", "Quantity", "Confirmation"};
    for (const char* k : kMenu) if (n.find(k) != std::string::npos) return true;
    if (laser) for (const char* k : kLaserMenu) if (n.find(k) != std::string::npos) return true;
    return false;
}

bool Has(const char* s, const char* part) {
    if (!s) return false;
    for (; *s; ++s) if (_strnicmp(s, part, strlen(part)) == 0) return true;
    return false;
}

// When the game's title screen first came up (GetTickCount64, 0 = not yet): D2R builds it at its window's
// size and dies when that is very tall (3000 on a 4000x4000 monitor, 2026-10-11) - vrcam's square window
// grows the window only after it.
std::atomic<uint64_t> g_titleAt{0};
std::atomic<bool> g_panelManagerSpoke{false};   // the game's UI system is up: its panel manager sent a message (vr/menu_ready.h)
// [openxr] name_keyboard (vr/vr_keyboard_unleashed.h, Unleashed 29d29b0): character creation with a hero picked - the name box is up, so the VR
// keyboard shows; the epoch changes each time it comes up anew. Fed every UI message (the UI message thread).
framevr::keyboard::NameBox g_nameBox;
std::atomic<bool> g_keyboard{false};
std::atomic<uint32_t> g_keyboardEpoch{0};
std::atomic<bool> g_createPanel{false};   // CharacterCreatePanel open (NameBox::PanelOpen)
// [frontend] a panel of D2RLoader's own open (D2RLoaderMultiplayerPanel - the D2R Rooms window -, D2RLoaderSettingsPanel - the cog -, ...): laid out
// on the whole picture, not the 16:9 band the main menu's own panels take (the rooms window ran far below the band; Serg 2026-11-26)
std::atomic<bool> g_loaderPanel{false};
// [openxr] multiplayer_keyboard: D2RLoader's Multiplayer window (D2RLoaderMultiplayerPanel: Direct Join's address and password, a hosted game's
// name and password, D2R Rooms' room name) is open - its text boxes take the VR keyboard; each opening counts into the keyboard's epoch
std::atomic<bool> g_multiPanel{false};
std::atomic<uint32_t> g_multiEpoch{0};
// [campfire] 3D character creation: the hero the game itself says is under its pointer ('CharacterCreate' 'Hover' / 'Unhover') and the one picked
// ('Select' / 'Unselect'), as their place in the row left to right (kCreateHeroes), -1 none - the hand's pick checks itself against them
constexpr const char* kCreateHeroes[8] = {"Amazon", "Assassin", "Necromancer", "Barbarian", "Paladin", "Sorceress", "Warlock", "Druid"};
std::atomic<int> g_createHover{-1}, g_createSelect{-1};
int CreateHeroIndex(const char* text) { for (int i = 0; i < 8; ++i) if (!strcmp(text, kCreateHeroes[i])) return i; return -1; }
// [cinema] world_screen (vr/unleashed_cinema_screen.h): the tracker under its lock - messages on the UI thread, world draws on the draw
// thread, the cap on the update timer; g_cinema the answer for all. It runs whatever the key; CinemaPlaying() answers only with it on.
std::mutex g_cinemaLock;
cinema::Tracker g_cinemaTracker;
std::atomic<bool> g_cinema{false}, g_cinemaOn{false};
std::atomic<uint64_t> g_cinemaCount{0};   // cinematics begun (CinemaCount: the frame clocks start again after one - vr/frame/pace_clock.h)
void TellCinema(const cinema::Change& c, const char* target, const char* command) {
    if (!c.changed) return;
    if (c.playing) ++g_cinemaCount;
    char b[300];
    if (c.playing) snprintf(b, sizeof b, "gamestate: a cinematic plays ('%s' '%s') - %s", target, command,
                            g_cinemaOn.load() ? "on the big screen in the world ([cinema] world_screen=1)" : "left as it was ([cinema] world_screen=0)");
    else if (c.why == cinema::Why::Message) snprintf(b, sizeof b, "gamestate: the cinematic is over ('%s' '%s')", target, command);
    else snprintf(b, sizeof b, "gamestate: the cinematic is over - %s", cinema::Reason(c.why));
    Log(b);
}
// Where the game lays its movie panels out (the interface's own units), once a cinematic starts with the screen on: the screen
// shows the film's 16:9 in the middle of the window-sized top left of the frame (FilmIn), and this line says where the movie really is.
void TellMoviePanels(const PluginContext* ctx) {
    if (!g_widgets || !g_widgets->findPanel || !g_widgets->getWidgetRect || !ctx) return;
    for (const char* name : {"InGameMoviePlayerPanel", "MoviePlayerPanel", "LogoMenuPanel"}) {
        Widgets::WidgetHandle panel = Widgets::InvalidHandle, movie = Widgets::InvalidHandle;
        Widgets::Rect root{}, child{};
        if (g_widgets->findPanel(ctx, name, &panel) != Widgets::Result::Success || g_widgets->getWidgetRect(ctx, panel, &root) != Widgets::Result::Success) continue;
        const bool found = g_widgets->findWidget && g_widgets->findWidget(ctx, panel, "MoviePlayer", &movie) == Widgets::Result::Success &&
                           g_widgets->getWidgetRect(ctx, movie, &child) == Widgets::Result::Success;
        char b[240];
        if (found) snprintf(b, sizeof b, "gamestate: cinema - %s at %d,%d %dx%d, its MoviePlayer at %d,%d %dx%d", name, root.x, root.y, root.width, root.height,
                            child.x, child.y, child.width, child.height);
        else snprintf(b, sizeof b, "gamestate: cinema - %s at %d,%d %dx%d (no MoviePlayer widget by that name)", name, root.x, root.y, root.width, root.height);
        Log(b);
    }
}
void CinemaMessage(const PluginContext* ctx, const char* target, const char* command, const char* text) {
    const cinema::Signal signal = cinema::Classify(target, command, text);
    if (signal == cinema::Signal::None) return;
    cinema::Change c;
    {
        std::lock_guard<std::mutex> lock(g_cinemaLock);
        c = g_cinemaTracker.Message(signal, GetTickCount64());
        g_cinema.store(g_cinemaTracker.Playing());
    }
    TellCinema(c, target, command);
    if (c.changed && c.playing && g_cinemaOn.load()) TellMoviePanels(ctx);
}
SharedEvents::UiMessageAction __cdecl OnUiMessage(const PluginContext* ctx, const SharedEvents::UiMessageEvent* e, void*) noexcept {
    if (!e) return SharedEvents::UiMessageAction::Continue;
    const char* target = e->target ? e->target : "";
    const char* command = e->command ? e->command : "";
    const char* text = e->text ? e->text : "";
    static std::set<std::string> seen;
    std::string key = std::string(target) + ":" + command;
    const std::string keyText = key + ":" + text;   // the panel's name is in the text
    if (seen.size() < 4000 && seen.insert(keyText).second && strcmp(target, "InputMessage") != 0) {
        char b[300];
        snprintf(b, sizeof b, "gamestate: ui message '%s' '%s' text '%.80s'", target, command, text);
        Log(b);
    }
    if (const exitend::Trigger quit = exitend::FromUi(target, command); quit != exitend::Trigger::None) xr::EndOnExit((int)quit);
    g_nameBox.Message(target, command, text);
    CinemaMessage(ctx, target, command, text);   // [cinema] world_screen
    if (g_keyboard.exchange(g_nameBox.Shown()) != g_nameBox.Shown())
        Log(g_nameBox.Shown() ? "gamestate: the name box up (a hero picked) - the VR keyboard may show ([openxr] name_keyboard)" : "gamestate: the name box gone");
    g_keyboardEpoch.store(g_nameBox.Epoch() + g_multiEpoch.load());
    g_createPanel.store(g_nameBox.PanelOpen());
    if (strcmp(target, "CharacterCreate") == 0) {
        const int who = CreateHeroIndex(text);
        if (!strcmp(command, "Hover")) g_createHover.store(who);
        else if (!strcmp(command, "Unhover")) { int was = who; g_createHover.compare_exchange_strong(was, -1); }
        else if (!strcmp(command, "Select")) g_createSelect.store(who);
        else if (!strcmp(command, "Unselect")) { int was = who; g_createSelect.compare_exchange_strong(was, -1); }
    }
    if (!g_nameBox.PanelOpen()) { g_createHover.store(-1); g_createSelect.store(-1); }
    if (strcmp(target, "PanelManager") == 0) {
        if (!g_panelManagerSpoke.exchange(true)) Log("gamestate: the game's UI system is up (its panel manager's first message): its menus may take the mouse");
        const bool before = g_menu.load() != 0;
        if (!strcmp(command, "OpenPanel") || !strcmp(command, "OpenExclusivePanel")) {
            if (*text) g_panels.insert(text);
            if (!strcmp(text, "TitleScreenPanel") && !g_titleAt.load()) g_titleAt.store(GetTickCount64());
        }
        else if (!strcmp(command, "ClosePanel") || !strcmp(command, "UnloadPanel")) g_panels.erase(text);
        else if (!strcmp(command, "UnloadAll") || !strcmp(command, "CloseAll")) g_panels.clear();
        g_autoMap.store(g_panels.count("AutoMap") ? 1 : 0);
        g_overlayOrphan.store(strayoverlay::Orphan(g_panels));   // [hud] close_stray_overlay
        {
            bool pause = false;
            for (const std::string& n : g_panels) if (n.rfind("PauseLayout", 0) == 0) pause = true;
            g_pause.store(pause);
        }
        noticecard::SetOpen(g_panels.count("NotificationPanel") != 0);
        {
            bool loader = false;
            for (const std::string& n : g_panels) if (n.rfind("D2RLoader", 0) == 0) loader = true;
            g_loaderPanel.store(loader);
            const bool multi = g_panels.count("D2RLoaderMultiplayerPanel") != 0;
            if (multi != g_multiPanel.exchange(multi)) {
                if (multi) g_multiEpoch.fetch_add(1);
                g_keyboardEpoch.store(g_nameBox.Epoch() + g_multiEpoch.load());
                Log(multi ? "gamestate: the Multiplayer window up - the VR keyboard may show ([openxr] multiplayer_keyboard)" : "gamestate: the Multiplayer window gone");
            }
        }
        bool menu = false, invOnly = true, invOpen = false;
        for (const std::string& n : g_panels)
            if (IsMenuPanel(n)) { menu = true; if (!handinv::IsInventoryPanel(n.c_str())) invOnly = false; else invOpen = true; }
        g_menu.store(menu ? 1 : 0);
        g_invOpen.store(invOpen);
        g_invOnly.store(menu && invOnly);   // [openxr] hand_inventory: every menu open is the inventory
        {   // [hud] allies_merc_click: the game's own B closes the merc's panel only as a page of the tabbed menu (MercPanelAlone)
            bool merc = false, tabs = false;
            for (const std::string& n : g_panels) {
                if (n.find("HirelingInventory") != std::string::npos || n.find("MercenaryInventory") != std::string::npos) merc = true;
                if (n == "UISwitcher") tabs = true;
            }
            g_mercPanel.store(merc && !tabs);
        }
        {   // a vendor's panel (VendorPanelLayout, the smith's and every trader's): the left stick's hold is the game's own there (repair all)
            bool vendor = false;
            for (const std::string& n : g_panels) if (n.find("Vendor") != std::string::npos) vendor = true;
            directinput::SetVendorOpen(vendor);
        }
        {   // an NPC's small box (NpcDialogPanel: Talk / Trade / Cancel) and no other menu: the toolbar need not go with it (hud.cpp)
            bool npc = false, other = false;
            for (const std::string& n : g_panels) {
                if (!IsMenuPanel(n)) continue;
                (n == "NpcDialogPanel" ? npc : other) = true;
            }
            g_npcDialogOnly.store(npc && !other);
            g_npcTalkOnly.store(npcview::TalkOnly(g_panels, [](const std::string& n) { return IsMenuPanel(n); }));
        }
        if (menu != before) {
            // the menu's own panels first: the whole list is cut at 200 characters, and alphabetically the one that made it a menu
            // (UISwitcher, the controller layout's inventory screen that Esc opens) fell off the end (Serg's log 2026-10-28 15:46:59)
            std::string by, list;
            for (const std::string& n : g_panels) {
                if (IsMenuPanel(n)) by += n + " ";
                list += n + " ";
            }
            char b[420];
            snprintf(b, sizeof b, "gamestate: menu %s%s%.100s(open: %.200s)", menu ? "OPEN" : "closed", by.empty() ? " " : " by ", by.c_str(), list.c_str());
            Log(b);
        }
    }
    // [render] vr_resolution: the game's own graphics Apply can reset its render state without a WM_SIZE - the size is asked for
    // again once it has settled (render_resolution.h). Not on "ResolutionChanged": our own WM_SIZE sends that, and we would ask for ever.
    if (!strcmp(target, "OptionsPanelMessage") && !strcmp(command, "AcceptChanges")) {
        // [render] resize_drain (vr/resize_drain.h): before the game applies them - it frees its targets, swap chain buffers and DLSS features
        // after waiting for its own frame only, not for our replay of it (crash group E). Nothing with the tick or the replay off.
        resizedrain::Event(resizedrain::Why::kApply);
        // [render] apply_keep_size (vr/apply_keep_size.h): the resize the game makes next, from inside this frame, judged against the Apply's time
        // (taken after the drain above: its wait is not the game's)
        applykeep::g_gate.Applied(GetTickCount64());
        vrres::OptionsApplied();
    }
    // [hud] notice_card (vr/notice_card.h): a quest update or a level-up - the notice's panel opening, a message sent to it ('NotificationMessage'
    // 'QuestUpdate', 2026-10-14) - is counted; the card in the room comes from the count. Only read: the panel is the game's.
    if (noticecard::IsPoke(target, command, text)) noticecard::Poke();
    if (g_state) {
        strncpy_s(g_state->lastUi, key.c_str(), _TRUNCATE);
        Publish();
    }
    return SharedEvents::UiMessageAction::Continue;
}

// Which skills fly along the hand (vrcam, [hands] spell_aim), from the game's own Skills table:
// a missile that leaves the hero - Skills.txt srvmissile, or one of the server functions that
// send their own (Charged Bolt, Teeth, Chain Lightning, the streams, Guided Arrow and Bone
// Spirit, Blade Fury, Twister) - for a skill that needs no unit or corpse to aim at, is not
// passive and not lobbed (a lobbed bomb lands where it is aimed, at the game's distance).
// Ground placements, summons, curses and buffs keep the game's targeting. The list and the
// compiled row's offsets are bearstonem/d2r-pcvr's (MIT, audited against all 429 rows of
// skills.bin): +0x00 the id (u16), +0x24 the flags (bit 1 lob, 4 passive, 20 TargetableOnly,
// 24 TargetCorpse), +0x4E srvdofunc (s16), +0x66 srvmissile's row (s16, -1 none) - used only
// once eight skills read back what skills.txt of 3.3.93787 says of them (SkillsCheckOut).
constexpr uint32_t kSkillMax = 1024;
std::atomic<uint64_t> g_skillAimed[kSkillMax / 64] = {};
std::atomic<uint64_t> g_skillKeepsCells[kSkillMax / 64] = {};   // ... of them, those whose point's distance matters (SkillKeepsCells)
std::atomic<uint32_t> g_skillCount{0};   // rows classified; 0 = not (yet)
constexpr uint32_t kLob = 1u << 1, kPassive = 1u << 4, kTargetableOnly = 1u << 20, kTargetCorpse = 1u << 24;

struct SkillRow { uint16_t id; uint32_t flags; int16_t fn, missile; };
bool ReadSkillRow(const uint8_t* rows, uint32_t rowSize, uint32_t i, SkillRow* r) {
    const uint8_t* p = rows + (size_t)i * rowSize;
    memcpy(&r->id, p, 2); memcpy(&r->flags, p + 0x24, 4); memcpy(&r->fn, p + 0x4E, 2); memcpy(&r->missile, p + 0x66, 2);
    return r->id == i;
}

bool Aimed(const SkillRow& r) {
    if (r.flags & (kLob | kPassive | kTargetableOnly | kTargetCorpse)) return false;
    if (r.missile >= 0) return true;
    switch (r.fn) {
        case 8:     // Teeth, Multiple Shot, Shock Wave: the game's own fan, turned
        case 10:    // Guided Arrow, Bone Spirit: aimed first, then seeking
        case 17:    // Charged Bolt
        case 19:    // Inferno, Arctic Blast
        case 26:    // Chain Lightning
        case 48:    // Blade Fury
        case 118:   // Twister, Tornado
            return true;
        default: return false;
    }
}

// ... and those whose cast depends on how far its point is ([input] flat_spell_at_crosshair, vr/flat_shot.h SpellCells): server function 8 (0x557840) sets
// its missiles side by side at the point, 118 (Twister, Tornado) - Tornado's row asks a free line to it (lineofsight 4).
bool KeepsCells(const SkillRow& r) { return r.fn == 8 || r.fn == 118; }

// The offsets above read back what skills.txt (3.3.93787, 2026-10-13) says of eight skills.
bool SkillsCheckOut(const uint8_t* rows, uint32_t count, uint32_t rowSize) {
    if (count <= 251 || rowSize < 0x68) return false;
    SkillRow r{};
    auto row = [&](uint32_t i) { return ReadSkillRow(rows, rowSize, i, &r); };
    return row(0) && (r.flags & kTargetableOnly) &&                                   // Attack
           row(9) && (r.flags & kPassive) &&                                          // Critical Strike
           row(36) && r.missile >= 0 && !(r.flags & (kLob | kPassive | kTargetableOnly | kTargetCorpse)) &&   // Fire Bolt
           row(38) && r.missile < 0 && r.fn == 17 &&                                  // Charged Bolt
           row(53) && r.missile < 0 && r.fn == 26 &&                                  // Chain Lightning
           row(67) && r.missile < 0 && r.fn == 8 &&                                   // Teeth
           row(70) && (r.flags & kTargetCorpse) &&                                    // Raise Skeleton
           row(251) && (r.flags & kLob) && r.missile >= 0;                            // Fire Trauma
}

// On the UI thread, with the hands; again whenever the table in use is loaded anew. The
// newest bank that checks out: RotW holds every class, the others the same seven.
void ReadSkills() {
    static DataTables::Bank used{};
    static uint64_t usedRev = 0, refusedRev[4] = {};
    static bool refused[4] = {};
    if (!g_tables || !g_tables->getTable) return;
    for (DataTables::Bank bank : {DataTables::Bank::Rotw, DataTables::Bank::Lod, DataTables::Bank::Classic}) {
        DataTables::TableView v{};
        v.structSize = DataTables::TableViewSize;
        if (g_tables->getTable(g_ctx, bank, DataTables::TableId::Skills, &v) != DataTables::Result::Success || !v.rows || !v.rowSize) continue;
        if (g_skillCount.load() && bank == used && v.revision == usedRev) return;   // in use, as it was
        const unsigned b = (unsigned)bank & 3;
        if (refused[b] && refusedRev[b] == v.revision) continue;
        const uint8_t* rows = (const uint8_t*)v.rows;
        char line[640];
        if (!SkillsCheckOut(rows, v.rowCount, v.rowSize)) {
            refused[b] = true; refusedRev[b] = v.revision;
            snprintf(line, sizeof line, "gamestate: skills - bank %u, %u rows of %u bytes, do NOT read as skills.txt - spells keep the game's targeting",
                     (unsigned)bank, v.rowCount, v.rowSize);
            Log(line);
            continue;
        }
        uint64_t bits[kSkillMax / 64] = {}, keeps[kSkillMax / 64] = {};
        const uint32_t n = std::min(v.rowCount, kSkillMax);
        uint32_t aimed = 0;
        int at = snprintf(line, sizeof line, "gamestate: skills - bank %u, %u rows of %u bytes; fly along the hand:", (unsigned)bank, v.rowCount, v.rowSize);
        for (uint32_t i = 0; i < n; ++i) {
            SkillRow r{};
            if (!ReadSkillRow(rows, v.rowSize, i, &r) || !Aimed(r)) continue;
            bits[i >> 6] |= 1ull << (i & 63);
            if (KeepsCells(r)) keeps[i >> 6] |= 1ull << (i & 63);
            ++aimed;
            if (at > 0 && at < (int)sizeof line - 8) at += snprintf(line + at, sizeof line - at, " %u", i);
        }
        for (uint32_t w = 0; w < kSkillMax / 64; ++w) { g_skillAimed[w].store(bits[w]); g_skillKeepsCells[w].store(keeps[w]); }
        g_skillCount.store(n);
        used = bank; usedRev = v.revision; refused[b] = false;
        Log(line);
        snprintf(line, sizeof line, "gamestate: skills - %u of %u fly along the hand ([hands] spell_aim)", aimed, n);
        Log(line);
        return;
    }
}

template <class S> const S* Query(const PluginContext* ctx) {
    const S* s = nullptr;
    return ctx->QueryService(&s) == ServiceQueryResult::Success ? s : nullptr;
}

}  // namespace

// From D2RLoaderLoadPlugin.
void Init(const PluginContext* ctx) {
    g_ctx = ctx;
    g_threads = Query<ThreadService>(ctx);
    g_widgets = Query<WidgetService>(ctx);
    Log(g_widgets ? "gamestate: widgets ok - the map can be opened and closed directly" : "gamestate: widgets MISSING - the map cannot be set");
    g_inventory = Query<InventoryService>(ctx);
    g_items = Query<ItemService>(ctx);
    g_events = Query<SharedEventService>(ctx);
    g_tables = Query<DataTableService>(ctx);
    char b[160];
    snprintf(b, sizeof b, "gamestate: threads %s, inventory %s, items %s, events %s", g_threads ? "ok" : "MISSING",
             g_inventory ? "ok" : "MISSING", g_items ? "ok" : "MISSING", g_events ? "ok" : "MISSING");
    Log(b);
    if (g_events) {
        SharedEvents::UiMessageListener l{};
        l.structSize = sizeof l;
        l.priority = -1000;   // after everyone: only listens
        l.callback = &OnUiMessage;
        if (g_events->registerUiMessageListener(ctx, &l, &g_uiListener) != SharedEvents::Result::Success) Log("gamestate: could not listen to UI messages");
    }
    // Low integrity may read it too (D2R VR Settings and the game can run at different levels).
    SECURITY_ATTRIBUTES sa{sizeof sa, nullptr, FALSE};
    PSECURITY_DESCRIPTOR sd = nullptr;
    if (ConvertStringSecurityDescriptorToSecurityDescriptorW(L"D:(A;;GA;;;WD)S:(ML;;NW;;;LW)", SDDL_REVISION_1, &sd, nullptr))
        sa.lpSecurityDescriptor = sd;
    g_map = CreateFileMappingW(INVALID_HANDLE_VALUE, &sa, PAGE_READWRITE, 0, sizeof(D2RVR_State), D2RVR_STATE_NAME);
    if (sd) LocalFree(sd);
    if (g_map) g_state = (D2RVR_State*)MapViewOfFile(g_map, FILE_MAP_ALL_ACCESS, 0, 0, sizeof(D2RVR_State));
    if (g_state) { memset(g_state, 0, sizeof *g_state); g_state->version = D2RVR_STATE_VERSION; }
}

// vrcam's timer, every 200 ms: queue a read of the hands on the UI thread.
void Tick() {
    if (!g_threads || !g_ctx) return;
    bool lost = false;
    const uint32_t token = g_readQueued.Start(GetTickCount64(), &lost);
    if (!token) return;
    static int toldLost = 0;
    if (lost && toldLost < 10) { ++toldLost; Log("gamestate: the UI thread's read of the hands did not come in a second, queued again"); }
    if (g_threads->runOnUiThread(g_ctx, &ReadItems, uiticket::ToUser(token)) != Threads::Result::Success) g_readQueued.Claim(token);
}

uint32_t WeaponClass() { return g_weapon.load(); }
uint32_t WeaponSet() { return g_set.load(); }
uint32_t WeaponType() { return g_type.load(); }
// An item class past the table built (a data mod's row past what we hold, or a class the game's table does not have): 0, not known - the
// game's own behaviour for that item (no copy in the hand, the weapon's kind from its code as before); told once per table (vr/table_rows.h).
namespace { tablerows::Once g_codePastTold, g_kindPastTold; }
uint32_t CodeOfItemClass(uint32_t classId) {
    const uint32_t n = g_classCodeCount.load(std::memory_order_acquire);
    if (tablerows::In(classId, n)) return g_classCode[classId].load(std::memory_order_relaxed);
    if (n && g_codePastTold.First()) { char b[220]; tablerows::Line(b, sizeof b, "Items (item codes by class)", classId, n); Log(b); }
    return 0;
}
// [hud] loot_beams: an item class's base tier (1 normal, 2 exceptional, 3 elite), 0 not a weapon or armour or not known.
int TierOfItemClass(uint32_t classId) {
    const uint32_t n = g_classTierCount.load(std::memory_order_acquire);
    return tablerows::In(classId, n) ? (int)g_classTier[classId].load(std::memory_order_relaxed) : 0;
}
// [hud] loot_beams_by_type: an item class's kinds (lootbeams::Kind bits, kKindRead set), 0 not read - the boxes then go by the item's code.
uint32_t LootKindsOfItemClass(uint32_t classId) {
    const uint32_t n = g_classLootCount.load(std::memory_order_acquire);
    return tablerows::In(classId, n) ? (uint32_t)g_classLoot[classId].load(std::memory_order_relaxed) : 0;
}
uint32_t KindOfItemClass(uint32_t classId) {
    const uint32_t n = g_classKindCount.load(std::memory_order_acquire);
    if (tablerows::In(classId, n)) return g_classKind[classId].load(std::memory_order_relaxed);
    if (n && g_kindPastTold.First()) { char b[220]; tablerows::Line(b, sizeof b, "Items (weapon kinds by class)", classId, n); Log(b); }
    return 0;
}
void BeltCodes(uint32_t out[4]) { for (int c = 0; c < 4; ++c) out[c] = g_belt[c].load(); }
void BeltIds(uint32_t out[4]) { for (int c = 0; c < 4; ++c) out[c] = g_beltId[c].load(); }   // the same items' unit ids (0 = none)
uint32_t HandsHeld() { return g_held.load(); }
uint32_t TwoHanded() { return g_two.load(); }
uint32_t WeaponHand() { return g_from.load(); }
uint32_t HandKind(int side) { return g_kindSide[side & 1].load(); }
uint32_t HandCode(int side) { return g_codeSide[side & 1].load(); }
int HandThrust(int side) { return g_thrustSide[side & 1].load(); }            // hit by touch's thrust: 1 the weapon in a hand is of a thrust class (1ht, 2ht), 0 not, -1 not known
void SetWantHeroStrength(bool on) { g_wantStrength.store(on); }              // [weight] hero_strength: ticked or not - only then is the stat (and the weapon's requirement) read
int HeroStrength() { return g_heroStrength.load(); }                          // ... the hero's Strength stat, -1 not read
int HandRequiredStrength(int side) { return g_reqSide[side & 1].load(); }    // ... the Strength requirement of the weapon in a hand (0 right, 1 left), -1 not known
bool HandIsThrowPotion(int side) {
    const uint32_t c = g_codeSide[side & 1].load();
    for (const uint32_t p : kThrowPotions) if (c == p) return true;
    return false;
}
uint32_t HandsKey() { return g_handsKey.load(); }
bool LeftShield() { return g_leftShield.load(); }
bool RightShield() { return g_rightShield.load(); }
int HeadSide() { return g_headSide.load(); }
bool MenuOpen() { return g_menu.load() != 0; }
// [cinema] world_screen (vr/unleashed_cinema_screen.h): one of the game's cinematics plays and goes on the big screen in the world.
bool CinemaPlaying() { return g_cinemaOn.load() && g_cinema.load(); }
// ... a cinematic plays, whatever [cinema] world_screen says (the VR keyboard never hangs under a film: vr/xr.cpp KeyboardWanted)
bool CinemaFilmNow() { return g_cinema.load(); }
// Cinematics begun so far, whatever the key (vr/frame/pace_clock.h: no DrawGameScreen while one plays - the pass after it is not a freeze).
uint64_t CinemaCount() { return g_cinemaCount.load(); }
void SetCinemaEnabled(bool on) {
    static int said = -1;   // (the start's value said once, then each change)
    g_cinemaOn.store(on);
    if (said == (int)on) return;
    said = on;
    Log(on ? "gamestate: the game's cinematics on a big screen standing in the world ([cinema] world_screen=1)"
           : "gamestate: the game's cinematics as before, on the flat picture ([cinema] world_screen=0)");
}
// DrawGameScreen ran (the draw thread): a cinematic whose end was missed ends - none draws the world.
void CinemaWorldDrawn(uint64_t now) {
    if (!g_cinema.load()) return;
    cinema::Change c;
    {
        std::lock_guard<std::mutex> lock(g_cinemaLock);
        c = g_cinemaTracker.WorldDrawn(now);
        g_cinema.store(g_cinemaTracker.Playing());
    }
    TellCinema(c, "", "");
}
// The update timer: the cap.
void CinemaTick(uint64_t now) {
    if (!g_cinema.load()) return;
    cinema::Change c;
    {
        std::lock_guard<std::mutex> lock(g_cinemaLock);
        c = g_cinemaTracker.Tick(now);
        g_cinema.store(g_cinemaTracker.Playing());
    }
    TellCinema(c, "", "");
}
bool PauseMenuOpen() { return g_pause.load(); }   // [hud] game_menu_settings: the game's pause menu (Esc) is open
bool InventoryOpen() { return g_invOpen.load(); }   // [belt] refill_key (vr/belt_refill.h): the inventory is open, with other panels or alone
bool InventoryOnly() { return g_invOnly.load(); }   // [openxr] hand_inventory: the menu open is the inventory alone (the tabbed menu or the inventory panel)
bool MercPanelAlone() { return g_mercPanel.load(); }   // [hud] allies_merc_click (vr/xr.cpp MercCloseStep): the merc's panel open outside the tabbed menu
bool NpcDialogOnly() { return g_npcDialogOnly.load(); }
bool NpcTalkOnly() { return g_npcTalkOnly.load(); }   // the menus open are only an NPC's talk (vr/npc_dialog_view.h)   // an NPC's dialogue box is the only menu open
void SetStickBits(uint32_t bits) { g_stickBits.store(bits & (7u << 13)); }
void SetLaserPanels(bool on) { g_laserPanels.store(on); }   // from the next panel message on
uint64_t TitleScreenAt() { return g_titleAt.load(); }
bool PanelManagerSpoke() { return g_panelManagerSpoke.load(); }   // vr/menu_ready.h: the game's menus exist
uint64_t LocalPlayer() { return g_player.load(); }

bool AutoMapOpen() { return g_autoMap.load() != 0; }
int MapMode() { g_mapModeAskedAt.store(GetTickCount64()); return g_mapModeLast.load(); }   // [hud] map_direction: the whole-screen map (0) or a corner (1, 2); -1 not known
// A skill whose missile flies along the hand (ReadSkills); false while the table is not read.
bool SkillAimed(int skill) {
    return skill >= 0 && (uint32_t)skill < g_skillCount.load() && ((g_skillAimed[skill >> 6].load() >> (skill & 63)) & 1) != 0;
}
// ... one whose cast depends on its point's distance (Teeth's and Shock Wave's fan, Tornado's free line).
bool SkillKeepsCells(int skill) {
    return skill >= 0 && (uint32_t)skill < g_skillCount.load() && ((g_skillKeepsCells[skill >> 6].load() >> (skill & 63)) & 1) != 0;
}

// On the UI thread, as widget calls must be: the same message the game's own
// map key sends, so the game opens or closes its map itself.
void __cdecl DispatchAutoMap(const PluginContext* ctx, void* user) noexcept {
    if (!g_widgets || !g_widgets->dispatchUiAction) return;
    const bool open = user != nullptr;
    Widgets::UiAction a{};
    a.structSize = sizeof a;
    a.target = "PanelManager";
    a.command = open ? "OpenPanel" : "ClosePanel";
    a.text = "AutoMap";
    const Widgets::Result r = g_widgets->dispatchUiAction(ctx, &a);
    char b[120];
    snprintf(b, sizeof b, "gamestate: map %s sent to the game (result %u)", open ? "OPEN" : "CLOSE", (unsigned)r);
    Log(b);
}

// The name plate over the target monster: the game's HUDMonsterHealth panel (its layouts, 2026-10-12:
// data\global\ui\Layouts\HUDMonsterHealthHD.json and Controller\HUDMonsterHealthHD.json). The panel is 0 x 0,
// anchored at the top middle. With the mouse its child Health is the plate there; with a pad - D2R VR plays
// with one - the plate hangs over the monster: the child TargetAttached stands where the monster is (its
// rectangle follows it), and below it Health (the bar with the name, as wide as the name) between its
// backgrounds NormalMonsterBackground or UniqueMonsterBackground. Every rectangle is local to its parent, in
// the layout's units. Read on the UI thread (widget calls must be), one read at a time, each frame wanted.
std::atomic<int32_t> g_plate[4] = {};
std::atomic<int32_t> g_plateAnchor[2] = {};   // where the plate hangs from: the panel's place plus TargetAttached's (the pad's layout), off the same top middle
std::atomic<bool> g_plateAttached{false};     // ... and TargetAttached was there to read (else the anchor is the panel's own place)
std::atomic<ULONGLONG> g_plateAt{0};
std::atomic<uintptr_t> g_plateUnit{0};       // the unit and the anchor (px) the hook had last given when the plate was read: the box moves from there
std::atomic<float> g_plateAtPx[2] = {};
std::atomic<bool> g_plateAtOk{false};
uiticket::Ticket g_plateReading;   // ReadPlate() queued (ui_ticket.h)
Widgets::WidgetHandle g_platePanel = Widgets::InvalidHandle;
// a child's rectangle (found once, the handle kept: a path, it outlives the panel's closing)
Widgets::Result ChildRect(const PluginContext* ctx, Widgets::WidgetHandle parent, const char* name, Widgets::WidgetHandle* h, Widgets::Rect* out) {
    *out = Widgets::Rect{};
    if (parent == Widgets::InvalidHandle) { *h = Widgets::InvalidHandle; return Widgets::Result::NotFound; }
    Widgets::Result r = Widgets::Result::Success;
    if (*h == Widgets::InvalidHandle) r = g_widgets->findWidget(ctx, parent, name, h);
    if (r == Widgets::Result::Success && *h != Widgets::InvalidHandle) r = g_widgets->getWidgetRect(ctx, *h, out);
    else if (r == Widgets::Result::Success) r = Widgets::Result::NotFound;
    if (r == Widgets::Result::StaleHandle || r == Widgets::Result::NotFound) *h = Widgets::InvalidHandle;
    return r;
}
// a background's own size is the game's to set; only a sane one goes into the plate
bool SaneBack(const Widgets::Rect& r) { return r.width > 0 && r.height > 0 && r.width < 4000 && r.height < 600; }
void __cdecl ReadPlate(const PluginContext* ctx, void* user) noexcept {
    if (!g_plateReading.Claim(uiticket::FromUser(user))) return;   // come after its lease, replaced
    if (!g_widgets || !g_widgets->findPanel || !g_widgets->getWidgetRect || !g_widgets->findWidget) return;
    static int told = 0, toldNot = 0;   // (apart: the panel's first frames, its widgets not up yet, used the reads' lines - D2RLoader 1.4's plate never told)
    static int32_t last[4] = {};
    static Widgets::WidgetHandle target = Widgets::InvalidHandle, health = Widgets::InvalidHandle,
                                 normal = Widgets::InvalidHandle, unique = Widgets::InvalidHandle;
    Widgets::Result r = Widgets::Result::Success;
    if (g_platePanel == Widgets::InvalidHandle) r = g_widgets->findPanel(ctx, "HUDMonsterHealth", &g_platePanel);
    Widgets::Rect rc{};
    if (r == Widgets::Result::Success && g_platePanel != Widgets::InvalidHandle) r = g_widgets->getWidgetRect(ctx, g_platePanel, &rc);
    if (r != Widgets::Result::Success) {
        if (r == Widgets::Result::StaleHandle || r == Widgets::Result::NotFound) g_platePanel = Widgets::InvalidHandle;
        target = health = normal = unique = Widgets::InvalidHandle;
        return;
    }
    Widgets::Rect tc{}, hc{}, nc{}, uc{};
    const Widgets::Result tr = ChildRect(ctx, g_platePanel, "TargetAttached", &target, &tc);
    const bool attached = tr == Widgets::Result::Success;   // the pad's layout: the plate over the monster
    const Widgets::Result hr = ChildRect(ctx, attached ? target : g_platePanel, "Health", &health, &hc);
    if (attached) {
        ChildRect(ctx, target, "NormalMonsterBackground", &normal, &nc);
        ChildRect(ctx, target, "UniqueMonsterBackground", &unique, &uc);
    }
    if (hr != Widgets::Result::Success || hc.width <= 0 || hc.height <= 0) {
        if (toldNot < 12) {
            ++toldNot;
            char b[200];
            snprintf(b, sizeof b, "gamestate: the monster's name plate - HUDMonsterHealth at %d,%d, TargetAttached (result %u) at %d,%d, "
                     "its Health not read (result %u, %dx%d)", rc.x, rc.y, (unsigned)tr, tc.x, tc.y, (unsigned)hr, hc.width, hc.height);
            Log(b);
        }
        return;
    }
    // the bar, and the background round it, in the panel's anchor's units (the top middle)
    const int32_t ox = rc.x + (attached ? tc.x : 0), oy = rc.y + (attached ? tc.y : 0);
    int32_t x0 = hc.x, y0 = hc.y, x1 = hc.x + hc.width, y1 = hc.y + hc.height;
    for (const Widgets::Rect* bk : {&nc, &uc}) {
        if (!SaneBack(*bk)) continue;
        x0 = (std::min)(x0, bk->x); y0 = (std::min)(y0, bk->y);
        x1 = (std::max)(x1, bk->x + bk->width); y1 = (std::max)(y1, bk->y + bk->height);
    }
    const int32_t plate[4] = {ox + x0, oy + y0, x1 - x0, y1 - y0};
    for (int i = 0; i < 4; ++i) g_plate[i].store(plate[i]);
    g_plateAnchor[0].store(ox);
    g_plateAnchor[1].store(oy);
    g_plateAttached.store(attached);
    plateworld::Follow f;   // (the same thread as the hook: the layout read is the one its latest answer made)
    const bool followed = plateworld::GetFollow(&f, GetTickCount64());
    g_plateUnit.store(followed ? f.unit : 0);
    g_plateAtPx[0].store(followed ? f.px[0][0] : 0.0f);
    g_plateAtPx[1].store(followed ? f.px[0][1] : 0.0f);
    g_plateAtOk.store(followed);
    g_plateAt.store(GetTickCount64());
    if (told < 12 && memcmp(last, plate, sizeof last) != 0) {
        ++told;
        memcpy(last, plate, sizeof last);
        char b[400];
        snprintf(b, sizeof b, "gamestate: the monster's name plate %d,%d %dx%d - HUDMonsterHealth at %d,%d, TargetAttached (result %u) "
                 "at %d,%d %dx%d, Health at %d,%d %dx%d, NormalMonsterBackground at %d,%d %dx%d, UniqueMonsterBackground at %d,%d %dx%d",
                 plate[0], plate[1], plate[2], plate[3], rc.x, rc.y, (unsigned)tr, tc.x, tc.y, tc.width, tc.height,
                 hc.x, hc.y, hc.width, hc.height, nc.x, nc.y, nc.width, nc.height, uc.x, uc.y, uc.width, uc.height);
        Log(b);
    }
}
void PollPlate() {
    if (!g_ctx || !g_threads || !g_threads->runOnUiThread || !g_widgets) return;
    const uint32_t token = g_plateReading.Start(GetTickCount64());   // 0: the last read not come yet
    if (!token) return;
    if (g_threads->runOnUiThread(g_ctx, &ReadPlate, uiticket::ToUser(token)) != Threads::Result::Success) g_plateReading.Claim(token);
}
// The plate's rectangle (x, y, w, h, the panel's own units), if read lately.
bool PlateRect(int32_t out[4]) {
    if (GetTickCount64() - g_plateAt.load() > 250) return false;   // no target, no plate
    for (int i = 0; i < 4; ++i) out[i] = g_plate[i].load();
    return true;
}

// The unit and the place (px of the viewport) the hook had hung the plate at when PlateRect's rect was read; false: the hook had not (plateworld::FollowBox).
bool PlateReadAt(uintptr_t* unit, float px[2]) {
    if (GetTickCount64() - g_plateAt.load() > 250 || !g_plateAtOk.load()) return false;
    *unit = g_plateUnit.load();
    px[0] = g_plateAtPx[0].load();
    px[1] = g_plateAtPx[1].load();
    return true;
}

// Where the plate hangs from (x, y, the panel's own units off the top middle: the panel's place plus TargetAttached's), if read lately. [hud]
// monster_bar_room checks it against the point it gave the game (plateworld::AnchorAtFixed): the game's default before a target and its mouse
// layout both leave it at the panel's own place, and the plate there is not one to cut out.
bool PlateAnchor(int32_t out[2]) {
    if (GetTickCount64() - g_plateAt.load() > 250 || !g_plateAttached.load()) return false;
    out[0] = g_plateAnchor[0].load();
    out[1] = g_plateAnchor[1].load();
    return true;
}

// The item-condition figure (vr/durability_figure.h): the game's HUDWarnings panel - top right of the interface area, rect -40, 12 in its layout - and its child
// DurabilityWarning, a DurabilityWidget (data\global\ui\Layouts\HUDWarningsHD.json). Their rects as the widget service gives them (layout units, local to the
// parent), read on the UI thread a few times a second while the figure is moved or hidden ([hud] durability_*); the first few changes go into the log, to check
// against where the figure shows.
std::atomic<int32_t> g_durPanel[4] = {}, g_durWidget[4] = {};
std::atomic<bool> g_durWidgetRead{false};
std::atomic<ULONGLONG> g_durAt{0};
uiticket::Ticket g_durReading;   // ReadDurability() queued (ui_ticket.h)
Widgets::WidgetHandle g_durPanelH = Widgets::InvalidHandle, g_durWidgetH = Widgets::InvalidHandle;
void __cdecl ReadDurability(const PluginContext* ctx, void* user) noexcept {
    if (!g_durReading.Claim(uiticket::FromUser(user))) return;   // come after its lease, replaced
    if (!g_widgets || !g_widgets->findPanel || !g_widgets->getWidgetRect || !g_widgets->findWidget) return;
    static int told = 0;
    static int32_t last[9] = {};
    Widgets::Result r = Widgets::Result::Success;
    if (g_durPanelH == Widgets::InvalidHandle) r = g_widgets->findPanel(ctx, "HUDWarnings", &g_durPanelH);
    Widgets::Rect rc{};
    if (r == Widgets::Result::Success && g_durPanelH != Widgets::InvalidHandle) r = g_widgets->getWidgetRect(ctx, g_durPanelH, &rc);
    if (r != Widgets::Result::Success) {   // no such panel now (a menu, the title): nothing read
        if (r == Widgets::Result::StaleHandle || r == Widgets::Result::NotFound) g_durPanelH = Widgets::InvalidHandle;
        g_durWidgetH = Widgets::InvalidHandle;
        g_durAt.store(0);
        return;
    }
    Widgets::Rect dc{};
    const Widgets::Result dr = ChildRect(ctx, g_durPanelH, "DurabilityWarning", &g_durWidgetH, &dc);
    const bool read = dr == Widgets::Result::Success;
    g_durPanel[0].store(rc.x); g_durPanel[1].store(rc.y); g_durPanel[2].store(rc.width); g_durPanel[3].store(rc.height);
    g_durWidget[0].store(read ? dc.x : 0); g_durWidget[1].store(read ? dc.y : 0); g_durWidget[2].store(read ? dc.width : 0); g_durWidget[3].store(read ? dc.height : 0);
    g_durWidgetRead.store(read);
    g_durAt.store(GetTickCount64());
    const int32_t now[9] = {rc.x, rc.y, rc.width, rc.height, read ? dc.x : 0, read ? dc.y : 0, read ? dc.width : 0, read ? dc.height : 0, read ? 1 : 0};
    if (told < 12 && memcmp(last, now, sizeof last) != 0) {
        ++told;
        memcpy(last, now, sizeof last);
        char b[300];
        snprintf(b, sizeof b, "gamestate: the item-condition figure - HUDWarnings at %d,%d %dx%d, DurabilityWarning (result %u) at %d,%d %dx%d",
                 rc.x, rc.y, rc.width, rc.height, (unsigned)dr, dc.x, dc.y, dc.width, dc.height);
        Log(b);
    }
}
void PollDurability() {
    if (!g_ctx || !g_threads || !g_threads->runOnUiThread || !g_widgets) return;
    const uint32_t token = g_durReading.Start(GetTickCount64());   // 0: the last read not come yet
    if (!token) return;
    if (g_threads->runOnUiThread(g_ctx, &ReadDurability, uiticket::ToUser(token)) != Threads::Result::Success) g_durReading.Claim(token);
}
// The panel's rect and the figure widget's (x, y, width, height), if read lately; widgetRead false = the panel is there and the widget could not be found.
bool DurabilityRect(int32_t panel[4], int32_t widget[4], bool* widgetRead) {
    if (GetTickCount64() - g_durAt.load() > 1500) return false;
    for (int i = 0; i < 4; ++i) { panel[i] = g_durPanel[i].load(); widget[i] = g_durWidget[i].load(); }
    *widgetRead = g_durWidgetRead.load();
    return true;
}

// [hud] notice_card (vr/notice_card.h): the game's NotificationPanel's border (NotificationPanelHD.json: the panel 0, -500 off the interface area's
// bottom middle, its child NotificationBorder 1200 x 244) as the widget service gives it - the panel's place, the border's size - read on the UI
// thread a few times a second while the panel is open and the card is in force. The first few changes go into the log.
std::atomic<int32_t> g_noticeRect[4] = {};
std::atomic<ULONGLONG> g_noticeAt{0};
uiticket::Ticket g_noticeReading;   // ReadNotice() queued (ui_ticket.h)
Widgets::WidgetHandle g_noticePanelH = Widgets::InvalidHandle, g_noticeBorderH = Widgets::InvalidHandle;
void __cdecl ReadNotice(const PluginContext* ctx, void* user) noexcept {
    if (!g_noticeReading.Claim(uiticket::FromUser(user))) return;   // come after its lease, replaced
    if (!g_widgets || !g_widgets->findPanel || !g_widgets->getWidgetRect || !g_widgets->findWidget) return;
    static int told = 0;
    static int32_t last[8] = {};
    Widgets::Result r = Widgets::Result::Success;
    if (g_noticePanelH == Widgets::InvalidHandle) r = g_widgets->findPanel(ctx, "NotificationPanel", &g_noticePanelH);
    Widgets::Rect rc{};
    if (r == Widgets::Result::Success && g_noticePanelH != Widgets::InvalidHandle) r = g_widgets->getWidgetRect(ctx, g_noticePanelH, &rc);
    if (r != Widgets::Result::Success) {   // not loaded now: nothing read (the layout's rect is used)
        if (r == Widgets::Result::StaleHandle || r == Widgets::Result::NotFound) g_noticePanelH = Widgets::InvalidHandle;
        g_noticeBorderH = Widgets::InvalidHandle;
        g_noticeAt.store(0);
        return;
    }
    Widgets::Rect bc{};
    const Widgets::Result br = ChildRect(ctx, g_noticePanelH, "NotificationBorder", &g_noticeBorderH, &bc);
    const bool border = br == Widgets::Result::Success && bc.width > 0 && bc.height > 0;
    g_noticeRect[0].store(rc.x); g_noticeRect[1].store(rc.y);
    g_noticeRect[2].store(border ? bc.width : rc.width); g_noticeRect[3].store(border ? bc.height : rc.height);
    g_noticeAt.store(GetTickCount64());
    const int32_t now[8] = {rc.x, rc.y, rc.width, rc.height, border ? bc.x : 0, border ? bc.y : 0, border ? bc.width : 0, border ? bc.height : 0};
    if (told < 8 && memcmp(last, now, sizeof last) != 0) {
        ++told;
        memcpy(last, now, sizeof last);
        char b[300];
        snprintf(b, sizeof b, "gamestate: the quest / level-up notice - NotificationPanel at %d,%d %dx%d, NotificationBorder (result %u) at %d,%d %dx%d",
                 rc.x, rc.y, rc.width, rc.height, (unsigned)br, bc.x, bc.y, bc.width, bc.height);
        Log(b);
    }
}
void PollNotice() {
    if (!g_ctx || !g_threads || !g_threads->runOnUiThread || !g_widgets) return;
    const uint32_t token = g_noticeReading.Start(GetTickCount64());   // 0: the last read not come yet
    if (!token) return;
    if (g_threads->runOnUiThread(g_ctx, &ReadNotice, uiticket::ToUser(token)) != Threads::Result::Success) g_noticeReading.Claim(token);
}
// The panel's place and the border's size (x, y, width, height; layout units), if read lately.
bool NoticeRect(int32_t out[4]) {
    if (GetTickCount64() - g_noticeAt.load() > 1500) return false;
    for (int i = 0; i < 4; ++i) out[i] = g_noticeRect[i].load();
    return true;
}

// [openxr] hand_inventory (vr/hand_inventory.h): is an item on the game's cursor (the inventory's held item)? Read on the UI thread with the SDK's
// own query, a few times a second while the inventory is on the hand: an item dragged off the panel with the laser and let go there gets the
// click outside the panel that drops it, only while the game holds one.
std::atomic<int> g_cursorHeld{-1};   // 1 an item on the cursor, 0 none, -1 not known
std::atomic<ULONGLONG> g_cursorAt{0};
uiticket::Ticket g_cursorReading;
void __cdecl ReadCursor(const PluginContext* ctx, void* user) noexcept {
    if (!g_cursorReading.Claim(uiticket::FromUser(user))) return;
    if (!g_inventory || !g_inventory->getLocalPlayer || !g_inventory->getCursorItem) return;
    PlayerHandle player = InvalidPlayerHandle;
    ItemHandle item = InvalidItemHandle;
    if (g_inventory->getLocalPlayer(ctx, &player) != Inventory::Result::Success || player == InvalidPlayerHandle) { g_cursorHeld.store(-1); return; }
    const Inventory::Result r = g_inventory->getCursorItem(ctx, player, &item);
    g_cursorHeld.store(r == Inventory::Result::Success ? (item != InvalidItemHandle ? 1 : 0) : -1);
    g_cursorAt.store(GetTickCount64());
}
void PollCursor() {
    if (!g_ctx || !g_threads || !g_threads->runOnUiThread || !g_inventory) return;
    const uint32_t token = g_cursorReading.Start(GetTickCount64());
    if (!token) return;
    if (g_threads->runOnUiThread(g_ctx, &ReadCursor, uiticket::ToUser(token)) != Threads::Result::Success) g_cursorReading.Claim(token);
}
// 1 an item on the cursor, 0 none, -1 not known (not read in the last 400 ms).
int CursorHeld() { return GetTickCount64() - g_cursorAt.load() <= 400 ? g_cursorHeld.load() : -1; }
bool KeyboardShown() { return g_keyboard.load(); }          // [openxr] name_keyboard: a new character's name box is up
bool CreatePanelOpen() { return g_createPanel.load(); }     // ... the creation screen is up (a hero picked or not)
int CreateHover() { return g_createHover.load(); }           // [campfire] the hero under the game's pointer in creation (0..7 left to right; -1 none)
int CreateSelected() { return g_createSelect.load(); }       // ... and the one picked
const char* CreateHeroName(int i) { return i >= 0 && i < 8 ? kCreateHeroes[i] : "none"; }
bool LoaderPanelOpen() { return g_loaderPanel.load(); }     // [frontend] a panel of D2RLoader's own is open (the rooms window, the cog's)
bool MultiplayerPanelOpen() { return g_multiPanel.load(); } // [openxr] multiplayer_keyboard: D2RLoader's Multiplayer window is open
uint32_t KeyboardEpoch() { return g_keyboardEpoch.load(); }  // ... and each time it comes up anew

// [openxr] hand_inventory: vrcam's walk with the inventory up (the stick's own walk command) on the game's UI thread - where the game's
// controller update, its clicks and its commands run. One queued at a time (a run that never comes is queued again after the ticket's lease).
uiticket::Ticket g_handWalkQueued;
void (*g_handWalkFn)() = nullptr;
void __cdecl RunHandWalk(const PluginContext*, void* user) noexcept {
    if (!g_handWalkQueued.Claim(uiticket::FromUser(user))) return;
    if (void (*fn)() = g_handWalkFn) fn();
}
bool QueueHandWalk(void (*fn)()) {
    if (!g_ctx || !g_threads || !g_threads->runOnUiThread || !fn) return false;
    g_handWalkFn = fn;
    const uint32_t token = g_handWalkQueued.Start(GetTickCount64());
    if (!token) return false;   // the last one has not run yet
    if (g_threads->runOnUiThread(g_ctx, &RunHandWalk, uiticket::ToUser(token)) == Threads::Result::Success) return true;
    g_handWalkQueued.Claim(token);
    return false;
}

// [hud] close_stray_overlay (vr/stray_overlay.h): on the UI thread, the message the game itself sends to close its controller frame.
void __cdecl DispatchCloseOverlay(const PluginContext* ctx, void*) noexcept {
    if (!g_widgets || !g_widgets->dispatchUiAction) return;
    Widgets::UiAction a{};
    a.structSize = sizeof a;
    a.target = "PanelManager";
    a.command = "ClosePanel";
    a.text = strayoverlay::kOverlay;
    const Widgets::Result r = g_widgets->dispatchUiAction(ctx, &a);
    char b[200];
    snprintf(b, sizeof b, "gamestate: the controller frame left open with none of its panels - ClosePanel 'ControllerOverlay' sent to the game (result %u; [hud] close_stray_overlay)", (unsigned)r);
    Log(b);
}
// Each tick: the frame orphaned for the grace (once an episode, a retry or two) - `on` is the key and VR F4.
void StrayOverlayTick(uint64_t now, bool on) {
    static strayoverlay::Watch watch;
    if (!watch.Step(g_overlayOrphan.load(), on, now)) return;
    if (!g_ctx || !g_threads || !g_threads->runOnUiThread || !g_widgets) return;
    if (g_threads->runOnUiThread(g_ctx, &DispatchCloseOverlay, nullptr) != Threads::Result::Success)
        Log("gamestate: the controller frame left open - its close could not be queued on the UI thread ([hud] close_stray_overlay)");
}

bool SetAutoMap(bool open) {
    if (!g_ctx || !g_threads || !g_threads->runOnUiThread || !g_widgets) return false;
    return g_threads->runOnUiThread(g_ctx, &DispatchAutoMap, open ? (void*)1 : nullptr) == Threads::Result::Success;
}
void SetMapSide(int corner) { g_mapSideCorner.store(std::clamp(corner, -1, 2)); }
void SetMapSideFlat(int corner) { g_mapSideFlat.store(std::clamp(corner, -1, 2)); }
void SetMapPlaceFlat(int mode) { g_mapPlaceFlat.store(std::clamp(mode, -1, 2)); }   // [hud] flat_map_place: minimapside::PlaceMode, -1 the game's own
void SetMapBig(bool big) { g_mapBig.store(big); }
// [hud] map_stick_zoom: the big map's zoom wanted (the game's units; 0 = the game's own), and what its last draw was really given (0: none)
// [hud] flat_map_zoom: the flat game's level (flatzoom: 0 and -1 the game's own zoom - the hook is not asked for -, -2.. smaller); what the AutoMap panel's last
// call came with (game) and drew at (drawn), in which map mode (0 the whole screen, 1 / 2 a corner, -1 not known). False: the hooks not in.
void SetFlatMapZoom(int steps) { bigzoom::g_flatSteps.store(flatzoom::Clamped(steps)); }
bool FlatMapZoomSeen(float* game, float* drawn, int* mode) {
    *game = bigzoom::g_flatGame.load(); *drawn = bigzoom::g_flatDrawn.load(); *mode = bigzoom::g_flatMode.load();
    return bigzoom::g_ready.load();
}
// 0 not tried yet (or the install under way: read mid-install it once said "not reachable" a moment before the hooks were in, 0.202.2), 1 in, -1 not
int FlatMapZoomHooks() { return !bigzoom::g_installed.load() ? 0 : bigzoom::g_ready.load() ? 1 : -1; }
void SetBigMapZoom(float wanted) { bigzoom::g_wanted.store(std::isfinite(wanted) && wanted > 0.0f ? wanted : 0.0f); if (!(wanted > 0.0f)) bigzoom::g_drawn.store(0.0f); }
float BigMapZoomDrawn() { return bigzoom::g_ready.load() ? bigzoom::g_drawn.load() : 0.0f; }   // [hud] map_click_big: the game's whole-screen map while true (MaintainMapSide)   // -1 off, else [hud] map_corner
void SetViewMode(uint32_t mode) { if (g_view.exchange(mode) != mode) Publish(); }

}  // namespace gamestate
