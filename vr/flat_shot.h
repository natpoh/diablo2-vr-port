// flat_shot.h - flat 3D views (our camera, mouse look): a bow's, a crossbow's or a throwing weapon's shot goes where the crosshair is (docs/notes/shot_at_release.md,
// item 6). Pure: no game, no Windows; the game's side is vr/input/flat_click.cpp, the test cleanroom/tests/flat_shot_test.cpp.
//
// [input] flat_shot_at_crosshair - no auto-aim. A click on a monster the game hovers is the game's attack AT that unit: the server aims the missile at the
// unit, the hero walks to it when it is out of reach, and a held button keeps shooting it wherever the crosshair has gone. The game hovers by its old
// isometric box round the mouse's point, so a monster near the crosshair is "under" it - that is the auto-aim. With a ranged weapon in hand and a HOSTILE
// monster hovered (a wild one: no owner, not dying or dead, not in a town), the click goes as on bare ground with Stand Still: the game's own lookup of the
// unit under the pointer answers nothing for that one call, and the shot goes to the mouse's point - the cell the crosshair's ray met ([input]
// flat_aim_ground, flat_body_pick). An item, an NPC, a hireling or summon, an object, a portal, a door: the game's own click, as ever.
// The arrow drawn into the crosshair is vr/flat_arrow.h.
//
// [input] flat_spell_at_crosshair - the same for a spell whose missile flies (a player, 2026-12-23: "when casting a spell it doesn't fly straight" - a
// necromancer in F3, 63 degrees off the crosshair). The game gives a spell its mouse point: the middle of a cell of whatever it found there - the feet of a
// monster it hovers near the crosshair, of a waypoint, a portal or a chest - and with the crosshair in the sky or over a void it makes no click at all (0x8F3D0
// answers false: 0x83BD4 skips the right button's, 0x84093 the left's). So the spell's click goes along the crosshair as a shot does. Which spells: the game's own
// Skills table (gamestate::SkillAimed: a missile that leaves the hero); a curse, a summon, Teleport, Blizzard and every other keep the game's click.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace flatshot {

// -- which skill a click casts ------------------------------------------------------------------------------------------------------------------------------

// The map click's types (0xFE3B0's jump table 0xFEB78): 0 / 1 the left button pressed / held and 2 let go, 3 / 4 / 5 the right's, 14 / 15 a skill key of the
// keyboard with the game's Quick Cast on the left hand's skill (0x405, 0x409), 16 / 17 on the right's; 7 - 10 are the pad's, 6 and 11 - 13 walks. Each asks the
// unit's left (0x34A540) or right (0x34B400) skill - a skill key has put its own there first (0x149550).
enum class Hand : uint8_t { None, Left, Right };
inline Hand ClickHand(int type) {
    switch (type) {
        case 0: case 1: case 2: case 14: case 15: return Hand::Left;
        case 3: case 4: case 5: case 16: case 17: return Hand::Right;
        default: return Hand::None;
    }
}
inline bool QuickKey(int type) { return type >= 14 && type <= 17; }
inline bool Release(int type) { return type == 2 || type == 5; }

// Is this click a flying spell's, for the crosshair? With a bow, a crossbow or a thrown weapon in hand every click is that weapon's own box's
// ([input] flat_shot_at_crosshair: its shot at release and drawn arrow hang on that path).
inline bool SpellClick(bool spellOn, bool ranged, bool flies) { return spellOn && flies && !ranged; }

// A click made only because the crosshair's sky point was answered for a flying spell of the OTHER hand: without that answer the game made none with a mouse
// button (0x83AB3, 0x83BD4, 0x84093, 0x94273) and gave the point 0, 0 to a skill key's (0x19087B, its release 0x145426) and to Force Move's (11 - 13: 0x8AC7D,
// 0x8AD79). `keyHeld`: that hand's last press was a skill key's (a release has one type for both).
enum class SkyClick : uint8_t { Go, Drop, NoPoint };   // go on, no click, the point 0, 0
inline SkyClick DecideSky(bool skyPoint, bool spell, int type, bool keyHeld) {
    if (!skyPoint || spell) return SkyClick::Go;
    if (type >= 11 && type <= 13) return SkyClick::NoPoint;
    if (ClickHand(type) == Hand::None) return SkyClick::Go;
    return QuickKey(type) || (Release(type) && keyHeld) ? SkyClick::NoPoint : SkyClick::Drop;
}

// How far out a spell's point goes along the crosshair (cells). A single missile flies its own range whatever its point (Missiles.txt): farCells, where whole cells
// are no staircase of headings. Teeth and Shock Wave (server function 8) set their missiles side by side AT the point, a cell or two apart - far out the fan
// would close to a beam - and Tornado (118) asks a free line to its point: those keep the distance the crosshair met, kKeepSkyCells with nothing met.
constexpr float kKeepSkyCells = 12.0f, kMinCells = 3.0f;
inline float SpellCells(bool keepsDistance, bool met, float metCells, float farCells) {
    if (!keepsDistance) return farCells;
    if (!met || !std::isfinite(metCells)) return kKeepSkyCells;
    return std::clamp(metCells, kMinCells, farCells);
}

// -- the click ---------------------------------------------------------------------------------------------------------------------------------------------

constexpr uint32_t kTypeMonster = 1, kTypeObject = 2, kTypeItem = 4;
constexpr uint32_t kModeDying = 0, kModeDead = 12;
constexpr uint32_t kNoOwner = 0xFFFFFFFFu;   // a monster's owner id (clientverdict::kNoOwner): a wild monster's; a hireling's or a summon's is its player's

// Rogue Encampment, Lut Gholein, Kurast Docks, Pandemonium Fortress, Harrogath (Levels.txt ids; as clientverdict::IsTown).
inline bool IsTown(int levelId) { return levelId == 1 || levelId == 40 || levelId == 75 || levelId == 103 || levelId == 109; }

struct ClickIn {
    bool on = true;          // [input] flat_shot_at_crosshair (a spell's: flat_spell_at_crosshair)
    bool flat = false;       // [mode] platform 0
    bool shooter = false;    // mouse look and W A S D (KeyMoveMode && ShooterActive)
    bool portal = false;     // [input] portal_auto is taking this click to a portal
    bool menu = false;       // a panel of the game's is open
    bool mouseType = false;  // a mouse button's click (types 0 / 1 pressed / held left, 3 / 4 right); a spell's: a skill key's too (14 - 17)
    bool ranged = false;     // a bow, a crossbow, a javelin or a throwing weapon in hand
    bool spell = false;      // SpellClick: the click casts a spell that flies
    bool onlyPoint = false;  // ... the right hand's or a skill key's: it opens and picks up nothing (0x1025E7: only Telekinesis' row takes an object or an
                             // item there) - one under the pointer is only the place it is cast at (0xFE534: that unit's own cell)
    bool seeks = false;      // ... one that seeks its target itself ([autotarget]: Guided Arrow, Chain Lightning, Bone Spirit): the monster stays its target
    bool hover = false;      // the game hovers a unit
    bool hoverRead = false;  // ... and its type, mode and owner were read
    uint32_t type = 0, mode = 0, owner = kNoOwner;
    int heroLevel = 0;       // the hero's area (0: not known)
};

enum class Click : uint8_t { Game, Bare };
struct ClickOut {
    Click click = Click::Game;
    const char* why = "";
};

inline ClickOut DecideClick(const ClickIn& in) {
    ClickOut o;
    if (!in.on) { o.why = "[input] flat_shot_at_crosshair is off"; return o; }
    if (!in.flat || !in.shooter || in.menu) { o.why = "not flat mouse look"; return o; }
    if (in.portal) { o.why = "the click goes to a portal"; return o; }
    if (!in.mouseType) { o.why = "not a mouse button's click"; return o; }
    if (!in.ranged && !in.spell) { o.why = "no bow, crossbow or throwing weapon in hand, no spell that flies"; return o; }
    if (!in.hover) { o.why = "nothing hovered: already a shot at the crosshair"; return o; }
    if (!in.hoverRead) { o.why = "the hovered unit could not be read"; return o; }
    if (in.spell && in.onlyPoint && (in.type == kTypeObject || in.type == kTypeItem)) {
        o.click = Click::Bare;
        o.why = "an object or an item hovered: the spell goes to the crosshair, not to its feet";
        return o;
    }
    if (in.type != kTypeMonster) { o.why = "the hovered unit is no monster (an item, an object, a player)"; return o; }
    if (in.mode == kModeDying || in.mode == kModeDead) { o.why = "the hovered monster is dying or dead"; return o; }
    if (in.owner != kNoOwner) { o.why = "the hovered monster has an owner (a hireling, a summon)"; return o; }
    if (in.heroLevel <= 0) { o.why = "the hero's area is not known"; return o; }
    if (IsTown(in.heroLevel)) { o.why = "in a town (an NPC)"; return o; }
    if (in.spell && in.seeks) { o.why = "a spell that seeks its target keeps the monster"; return o; }
    o.click = Click::Bare;
    o.why = "a hostile monster hovered: the shot goes to the crosshair, not to the unit";
    return o;
}

}  // namespace flatshot
