// SPDX-License-Identifier: MIT
// Copyright (c) 2026 BodyWalkVR
//
// bodywalk/game_link.h - BodyWalk Game Link: how a game mod and BodyWalk talk.
//
// One header for game mods, one plugin in BodyWalk (game_link.dll) that knows
// nothing about any game. The mod says what it offers (Manifest) and what it is
// doing (GameState); BodyWalk hands it the player's head and hands (Tracking)
// and the actions the player's gestures and buttons fire (Actions). A game that
// shows itself in the headset through OpenXR of its own (no FlatVR) hands its
// headset and controllers to BodyWalk (XrInput) and gets BodyWalk's gesture
// zones to draw (VrZones) and the runes the player draws in the air (VrRunes:
// BodyWalk scores them, the game draws them). With BodyWalk's Output set to
// Game Link the walk itself comes this way too, as the stick it would have
// pushed (Walk). A game with skills of its own lists them (Skills); the player
// gives each a button or a gesture he records, and BodyWalk says which skill to
// cast when (Casts) - the game casts it its own way. Any process - the game, its settings program - may ask
// BodyWalk for FlatVR things (Requests); BodyWalk says what it can do (Host).
//
// Every block is named shared memory, Local\BodyWalk.Link.<Block>, always
// BW_LINK_BLOCK_BYTES long, made by whichever side comes first (BW_LINK_SDDL:
// a process of low integrity may write too) and starting with BW_LinkHeader.
//
//  - Structs only grow at the end; a reader takes min(header.size, its own
//    sizeof) and finds zeros past what an older writer filled. No magic per
//    field.
//  - A block with one writer is a seqlock: the writer makes header.sequence
//    odd, writes, makes it even again; a reader copies the block and copies
//    again if the sequence was odd or moved meanwhile (bw::link::Read). The
//    sequence moving is also the writer's pulse.
//  - Alive: the writer's process (header.writerPid) runs and its sequence
//    moves. The game writes GameState at least every 500 ms; BodyWalk takes a
//    game whose GameState stood still for 3 s for gone.
//  - One game at a time.
//
// Requests is the one block with many writers: each request is a
// {sequence, value} pair - put the value, then InterlockedIncrement the
// sequence (bw::link::Request); the last one wins. BodyWalk acts on requests
// made while it runs (it takes the sequences it finds at its start as done).
//
// Times are BW_LinkStampNow(): QueryPerformanceCounter in 0.1 ms, low 32 bits
// - FlatVR's clock, so a stamp means the same in every process.
//
// Spaces: metres; x right, y up, z back (OpenXR's axes); rotations x y z w.
// Yaw is positive to the left (about +y).
#ifndef BODYWALK_GAME_LINK_H
#define BODYWALK_GAME_LINK_H

#include <stdint.h>

#define BW_LINK_MAGIC 0x4B4E4C42u          // "BLNK"
#define BW_LINK_BLOCK_BYTES 65536u          // every block, whatever its struct
// Everyone may use it; a process of low integrity may write too.
#define BW_LINK_SDDL L"D:(A;;GA;;;WD)S:(ML;;NW;;;LW)"

#define BW_LINK_MANIFEST_NAME  L"Local\\BodyWalk.Link.Manifest"   // game -> BodyWalk
#define BW_LINK_GAMESTATE_NAME L"Local\\BodyWalk.Link.GameState"  // game -> BodyWalk
#define BW_LINK_TRACKING_NAME  L"Local\\BodyWalk.Link.Tracking"   // BodyWalk -> game
#define BW_LINK_ACTIONS_NAME   L"Local\\BodyWalk.Link.Actions"    // BodyWalk -> game
#define BW_LINK_REQUESTS_NAME  L"Local\\BodyWalk.Link.Requests"   // anyone -> BodyWalk
#define BW_LINK_HOST_NAME      L"Local\\BodyWalk.Link.Host"       // BodyWalk -> anyone
#define BW_LINK_XRINPUT_NAME   L"Local\\BodyWalk.Link.XrInput"    // game (its own OpenXR) -> BodyWalk
#define BW_LINK_WALK_NAME      L"Local\\BodyWalk.Link.Walk"       // BodyWalk -> game
#define BW_LINK_VRZONES_NAME   L"Local\\BodyWalk.Link.VrZones"    // BodyWalk -> game (its own OpenXR)
#define BW_LINK_VRRUNES_NAME   L"Local\\BodyWalk.Link.VrRunes"    // BodyWalk -> game (its own OpenXR)
#define BW_LINK_SKILLS_NAME    L"Local\\BodyWalk.Link.Skills"     // game -> BodyWalk
#define BW_LINK_CASTS_NAME     L"Local\\BodyWalk.Link.Casts"      // BodyWalk -> game
#define BW_LINK_GESTURES_NAME  L"Local\\BodyWalk.Link.Gestures"   // BodyWalk -> game
#define BW_LINK_GESTURECMDS_NAME L"Local\\BodyWalk.Link.GestureCmds"   // game -> BodyWalk

#if defined(__cplusplus)
#define BW_LINK_STATIC_ASSERT(c, m) static_assert(c, m)
#else
#define BW_LINK_STATIC_ASSERT(c, m) _Static_assert(c, m)
#endif

#pragma pack(push, 8)

typedef struct BW_LinkHeader {
    uint32_t magic;      // BW_LINK_MAGIC once written
    uint32_t version;    // the block's version (BW_LINK_*_VERSION)
    uint32_t size;       // bytes the writer filled: sizeof its struct
    uint32_t sequence;   // seqlock: odd while being written; moves = the writer is alive
    uint32_t writerPid;  // the writer's process
    uint32_t reserved;
} BW_LinkHeader;
BW_LINK_STATIC_ASSERT(sizeof(BW_LinkHeader) == 24, "BW_LinkHeader is a wire format");

// ---------------------------------------------------------------------------
// Manifest (game -> BodyWalk): who the game is and what it offers, written
// when the game starts. BodyWalk registers its actions and gesture tabs and
// keeps a copy (BW_LINK_CACHE_DIR below), so they can be mapped before the
// game runs.
//
// Actions are named with the game's prefix ("D2R: Attack") and must be unique.
// BodyWalk's Mapping refers to an action by its place in BodyWalk's list: add
// new actions at the end, never in between, or the player's mappings move.
#define BW_LINK_MANIFEST_VERSION 1u
#define BW_LINK_MAX_ACTIONS 256u
#define BW_LINK_MAX_TABS 64u
#define BW_LINK_ACTION_CHARS 64u

typedef struct BW_LinkTab {
    char name[64];           // the Mapping tab, e.g. "D2R Bow"; "main" is BodyWalk's own
    char description[128];
} BW_LinkTab;

typedef struct BW_LinkManifest {
    BW_LinkHeader header;
    char gameId[32];         // stable, lower case: "d2r", "cp2077"
    char displayName[64];    // "Diablo II: Resurrected"
    char modName[64];        // "D2R VR"
    char modVersion[32];     // "0.157"
    uint32_t actionCount;
    uint32_t tabCount;
    char actions[BW_LINK_MAX_ACTIONS][BW_LINK_ACTION_CHARS];
    BW_LinkTab tabs[BW_LINK_MAX_TABS];
} BW_LinkManifest;
BW_LINK_STATIC_ASSERT(sizeof(BW_LinkManifest) == 24 + 192 + 8 + 256 * 64 + 64 * 192, "BW_LinkManifest is a wire format");

// ---------------------------------------------------------------------------
// GameState (game -> BodyWalk): what the game wants now. Written whenever it
// changes and at least every 500 ms.
#define BW_LINK_GAMESTATE_VERSION 1u

typedef struct BW_LinkGameState {
    BW_LinkHeader header;
    char gameId[32];          // the Manifest's
    char categories[256];     // the Mapping tabs in force, "main, D2R Bow"; "" = "main"
    int32_t headLock;         // FlatVR's Head Lock: -1 no wish, 0 free in the room, 1 on the head
    float screenDistanceM;    // FlatVR's screen this far for now; 0 = the player's own distance
} BW_LinkGameState;
BW_LINK_STATIC_ASSERT(sizeof(BW_LinkGameState) == 24 + 32 + 256 + 8, "BW_LinkGameState is a wire format");

// ---------------------------------------------------------------------------
// Tracking (BodyWalk -> game): the head and hands, each time BodyWalk has
// them (Universal tracking output on).
// Version 2: BW_LINK_TRACK_CONTROLS - the hands' trigger, grip, sticks and
// buttons are the controllers as the player holds them (FlatVR's or SteamVR's
// frame), never BodyWalk's Mapping, its Output or its demo state: a game with
// a controller layout of its own may take them as its controllers.
#define BW_LINK_TRACKING_VERSION 2u

enum {
    BW_LINK_TRACK_HEAD = 1u << 0,          // head.valid: the headset tracks
    BW_LINK_TRACK_PITCH = 1u << 1,         // head.pitchDeg is there
    BW_LINK_TRACK_ROLL = 1u << 2,          // head.rollDeg is there
    BW_LINK_TRACK_ROOM = 1u << 3,          // head.yawRoomDeg and the hands' *Ahead are there
    BW_LINK_TRACK_FLATVR_STAMP = 1u << 4,  // stamp is FlatVR's own moment for this head, else when it came
    BW_LINK_TRACK_CONTROLS = 1u << 5,      // the hands' controls are the raw controllers (version 2); not set for a game's own frames (XrInput)
};

typedef struct BW_LinkHead {
    uint32_t valid;          // 1 while the headset tracks
    float yawDeg;            // the turn since BodyWalk's recenter, + left
    float pitchDeg;          // up (+) / down (-) from the horizon
    float rollDeg;           // tilted toward the right shoulder (+) / left (-)
    float yawRoomDeg;        // the turn in BodyWalk's room, not recentered, + left
    float pos[3];            // where it is in BodyWalk's room (y: its height above the floor)
} BW_LinkHead;
BW_LINK_STATIC_ASSERT(sizeof(BW_LinkHead) == 32, "BW_LinkHead is a wire format");

typedef struct BW_LinkHand {
    uint32_t valid;          // 1 while the controller tracks
    float trigger;           // 0..1
    float grip;              // 0..1
    float stickX, stickY;    // -1..1, + right, + up
    uint32_t reserved;
    uint64_t buttons;        // BodyWalk's bits (OpenVR's numbers): 0 menu, 1 B / Y, 2 grip, 7 A / X, 32 stick click, 33 trigger click, 34 stick touch
    float pos[3];            // from the head, in the room's axes, as BodyWalk sends it
    float rot[4];            // as BodyWalk sends it
    float posAhead[3];       // the same turned by the head's room yaw: x to my right, z behind me (BW_LINK_TRACK_ROOM)
    float rotAhead[4];       // the rotation in that frame
} BW_LinkHand;
BW_LINK_STATIC_ASSERT(sizeof(BW_LinkHand) == 88, "BW_LinkHand is a wire format");

typedef struct BW_LinkTracking {
    BW_LinkHeader header;
    uint32_t flags;          // BW_LINK_TRACK_*
    uint32_t stamp;          // when this head was sampled (BW_LinkStampNow's clock)
    uint32_t userHeightMm;   // the player's height as set in BodyWalk, 0 not known
    uint32_t hostVersion;    // the BW_TrackingData version BodyWalk sent
    BW_LinkHead head;
    BW_LinkHand left;
    BW_LinkHand right;
} BW_LinkTracking;
BW_LINK_STATIC_ASSERT(sizeof(BW_LinkTracking) == 24 + 16 + 32 + 2 * 88, "BW_LinkTracking is a wire format");

// ---------------------------------------------------------------------------
// Actions (BodyWalk -> game): the Manifest's actions, held or not. Bit n of
// held = action n of the manifest whose sequence is manifestSequence;
// presses[n] counts its presses, so a press shorter than the game's polling
// still counts.
#define BW_LINK_ACTIONS_VERSION 1u

typedef struct BW_LinkActions {
    BW_LinkHeader header;
    uint32_t manifestSequence;   // the Manifest's header.sequence these indices are of; 0 none yet
    uint32_t count;              // actions in that manifest
    uint64_t held[4];            // bit n % 64 of held[n / 64]: action n held now
    uint32_t presses[BW_LINK_MAX_ACTIONS];
} BW_LinkActions;
BW_LINK_STATIC_ASSERT(sizeof(BW_LinkActions) == 24 + 8 + 32 + 256 * 4, "BW_LinkActions is a wire format");

// ---------------------------------------------------------------------------
// Requests (anyone -> BodyWalk): one-shot wishes. BodyWalk does each on its
// next frame, only what it can (BW_LinkHost::caps).
#define BW_LINK_REQUESTS_VERSION 1u

typedef struct BW_LinkRequest {
    uint32_t sequence;       // moved = a new wish; the value is put first
    int32_t value;
} BW_LinkRequest;

enum {
    BW_LINK_STEREO_NONE = 0,     // FlatVR shows a flat screen
    BW_LINK_STEREO_DEPTH = 1,    // 3D from the game's depth (ReShade)
    BW_LINK_STEREO_PAIR = 2,     // the stereo pair the game draws
};
enum {
    BW_LINK_PRESENTER_FLATVR = 0,   // FlatVR shows the game: its headset drives BodyWalk's Mapping
    BW_LINK_PRESENTER_GAME = 1,     // the game holds the headset (OpenXR of its own): its XrInput drives the Mapping
};

typedef struct BW_LinkRequests {
    BW_LinkHeader header;          // made by whoever came first; its sequence is not used
    BW_LinkRequest flatvrRunning;  // 1 start FlatVR, 0 stop it
    BW_LinkRequest stereoSource;   // BW_LINK_STEREO_*
    BW_LinkRequest presenter;      // BW_LINK_PRESENTER_*: the Mapping's Input Source follows
} BW_LinkRequests;
BW_LINK_STATIC_ASSERT(sizeof(BW_LinkRequests) == 24 + 3 * 8, "BW_LinkRequests is a wire format");

// ---------------------------------------------------------------------------
// Host (BodyWalk -> anyone): game_link is there, and what this BodyWalk can
// do. The sequence moves a few times a second while BodyWalk runs.
#define BW_LINK_HOST_VERSION 1u

enum {
    BW_LINK_CAP_HEAD_LOCK = 1u << 0,        // GameState.headLock is followed
    BW_LINK_CAP_SCREEN_DISTANCE = 1u << 1,  // GameState.screenDistanceM is followed
    BW_LINK_CAP_FLATVR_RUNNING = 1u << 2,   // Requests.flatvrRunning
    BW_LINK_CAP_STEREO_SOURCE = 1u << 3,    // Requests.stereoSource
    BW_LINK_CAP_XR_INPUT = 1u << 4,         // XrInput is taken, Requests.presenter followed
    BW_LINK_CAP_VR_ZONES = 1u << 5,         // VrZones is written
    BW_LINK_CAP_VR_RUNES = 1u << 6,         // VrRunes is written
    BW_LINK_CAP_WALK = 1u << 7,             // Walk is written (this BodyWalk can send the walk through Game Link)
};

typedef struct BW_LinkHost {
    BW_LinkHeader header;
    uint32_t hostApiVersion;   // BodyWalk's plugin host API
    uint32_t caps;             // BW_LINK_CAP_*
    char linkVersion[16];      // game_link's own version
    char gameId[32];           // the game connected now, "" none
    uint32_t trackingLive;     // 1 while Tracking is being written (head tracking reaches game_link)
    uint32_t reserved;
} BW_LinkHost;
BW_LINK_STATIC_ASSERT(sizeof(BW_LinkHost) == 24 + 8 + 16 + 32 + 8, "BW_LinkHost is a wire format");

// ---------------------------------------------------------------------------
// Walk (BodyWalk -> game): the player walking by the body, while BodyWalk's
// Output is "Game Link" - nothing then goes to a pad, keys or a runtime, and
// this is the walk. The stick is the very one BodyWalk would have put on its
// virtual Xbox pad's left stick (Output: Xbox Controller), divided by 32767:
// the same dead zone, curve and speed, so the game gives it what it gives a
// thumbstick pushed that far (walk, run). Written every BodyWalk frame while
// that Output is chosen; flags 0 (and the stick at rest) when it is not.
// Stand the stick at rest when the sequence stands still for half a second.
#define BW_LINK_WALK_VERSION 1u

enum {
    BW_LINK_WALK_ACTIVE = 1u << 0,   // the Output is Game Link: this stick is the walk
};

typedef struct BW_LinkWalk {
    BW_LinkHeader header;
    uint32_t stamp;          // BW_LinkStampNow() when written
    uint32_t flags;          // BW_LINK_WALK_*
    float stickX, stickY;    // -1..1, + right, + forward (up on the stick)
    uint32_t reserved[2];
} BW_LinkWalk;
BW_LINK_STATIC_ASSERT(sizeof(BW_LinkWalk) == 24 + 24, "BW_LinkWalk is a wire format");

// ---------------------------------------------------------------------------
// XrInput (game -> BodyWalk): a game that holds the headset itself (an OpenXR
// app of its own) hands BodyWalk its headset and controllers, once a headset
// frame, for the moment that frame will be shown. BodyWalk runs its gestures,
// Mapping and virtual pad on them as on FlatVR's ("Game Link" in the Mapping's
// Input Source). Poses as the runtime locates them: the STAGE space (the floor
// at y = 0; LOCAL without one), not recentered.
#define BW_LINK_XRINPUT_VERSION 1u

enum {
    BW_LINK_XRB_PRIMARY = 1u << 0,     // A on the right controller, X on the left
    BW_LINK_XRB_SECONDARY = 1u << 1,   // B / Y
    BW_LINK_XRB_STICK = 1u << 2,       // the thumbstick pressed in
    BW_LINK_XRB_MENU = 1u << 3,        // the menu button
    BW_LINK_XRB_TRIGGER = 1u << 4,     // the trigger past its click
    BW_LINK_XRB_SQUEEZE = 1u << 5,     // the grip past its click
};
enum {
    BW_LINK_XR_FOCUSED = 1u << 0,      // the session has the input focus
    BW_LINK_XR_ENDED = 1u << 1,        // the session is over: the game's last word, the Mapping goes back to FlatVR
};

typedef struct BW_LinkXrPose {
    float pos[3];
    float rot[4];
    uint32_t valid;          // 1 position and orientation, 2 orientation only, 0 none
} BW_LinkXrPose;
BW_LINK_STATIC_ASSERT(sizeof(BW_LinkXrPose) == 32, "BW_LinkXrPose is a wire format");

typedef struct BW_LinkXrHand {
    BW_LinkXrPose grip;      // the controller as held
    BW_LinkXrPose aim;       // where it points
    float trigger, squeeze;  // 0..1
    float stickX, stickY;    // -1..1, + right, + up
    uint32_t buttons;        // BW_LINK_XRB_*
    uint32_t active;         // 1 while a controller is there
} BW_LinkXrHand;
BW_LINK_STATIC_ASSERT(sizeof(BW_LinkXrHand) == 88, "BW_LinkXrHand is a wire format");

typedef struct BW_LinkXrInput {
    BW_LinkHeader header;
    uint32_t stamp;          // BW_LinkStampNow() when written
    uint32_t state;          // BW_LINK_XR_*
    int64_t displayTime;     // the XrTime the poses are for
    BW_LinkXrPose head;      // between the eyes
    BW_LinkXrHand hand[2];   // 0 left, 1 right
    char profile[2][64];     // each hand's interaction profile, "/interaction_profiles/oculus/touch_controller"
} BW_LinkXrInput;
BW_LINK_STATIC_ASSERT(sizeof(BW_LinkXrInput) == 24 + 16 + 32 + 2 * 88 + 128, "BW_LinkXrInput is a wire format");

// ---------------------------------------------------------------------------
// VrZones (BodyWalk -> game): the Mapping's gesture zones ticked "VR" (a potion
// on the belt, a holster), for a game holding the headset to draw as FlatVR
// does: see-through balls. Placed from the head in XrInput, so in the same
// space. Written every BodyWalk frame while there are zones to show; let them
// go when the stamp is older than half a second.
#define BW_LINK_VRZONES_VERSION 1u
#define BW_LINK_VRZONES_MAX 32u

typedef struct BW_LinkVrZone {
    float centre[3];
    float radius;            // metres
    uint32_t rgba;           // its colour now (at rest, a hand inside, firing), R in the low byte, alpha = opacity
    float glow;              // halo and rim, 0..1
} BW_LinkVrZone;
BW_LINK_STATIC_ASSERT(sizeof(BW_LinkVrZone) == 24, "BW_LinkVrZone is a wire format");

typedef struct BW_LinkVrZones {
    BW_LinkHeader header;
    uint32_t stamp;          // BW_LinkStampNow() when written
    uint32_t count;          // used entries in zone[]
    BW_LinkVrZone zone[BW_LINK_VRZONES_MAX];
} BW_LinkVrZones;
BW_LINK_STATIC_ASSERT(sizeof(BW_LinkVrZones) == 24 + 8 + 32 * 24, "BW_LinkVrZones is a wire format");

// ---------------------------------------------------------------------------
// VrRunes (BodyWalk -> game): the Mapping's gesture RUNES ticked "VR": a shape
// the player draws in the air with a hand, scored while he draws it. BodyWalk
// does all of it (matching, the fades, the colours) and sends what to draw:
// for each rune being drawn its picture on a panel, how much of it the hand has
// matched, the hand's own trail, colours. Same space as VrZones and XrInput (the
// head's own STAGE space), written every BodyWalk frame while a rune is on show
// and once more with count 0; let everything go when the stamp is older than
// half a second.
//
// Drawing, as the player sees it (a rune = one BW_LinkVrRune):
//  - the PICTURE: a polyline through pts[0..pointCount) on a panel at `centre`,
//    pts in metres along `right` and `up` (unit vectors in the room; the panel
//    faces the player). Segment i (pts[i] -> pts[i+1]) is LIT when
//    i < progress * (pointCount - 1), lit in litRgba, the rest in runeRgba.
//  - the TRAIL: the polyline through trail[0..trailCount) in the room, in
//    trailRgba, ending in a bright blob at the last point (the hand).
//  - every alpha times `fade`; the colours mixed toward white by `flash`; glow
//    scales the halo of both. state: DRAWING; FIRED (the shape was completed and
//    the spell went off: flash then fade, about 0.7 s); FAILED (the attempt
//    strayed, stalled or timed out: fade out, nothing fired).
#define BW_LINK_VRRUNES_VERSION 1u
#define BW_LINK_VRRUNES_MAX 4u
#define BW_LINK_RUNE_POINTS 48u
#define BW_LINK_RUNE_TRAIL 96u

enum {
    BW_LINK_RUNE_DRAWING = 1,
    BW_LINK_RUNE_FIRED = 2,
    BW_LINK_RUNE_FAILED = 3,
};

typedef struct BW_LinkVrRune {
    uint32_t id;               // stable for one gesture
    uint32_t state;            // BW_LINK_RUNE_*
    float progress;            // 0..1 how much of the picture is matched
    float score;               // 0..1 how well
    float fade;                // 0..1, multiply every alpha
    float flash;               // 0..1 FIRED: 1 falling to 0 in 0.4 s
    uint32_t runeRgba;         // the picture at rest; R in the low byte, alpha = opacity
    uint32_t litRgba;          // the matched part
    uint32_t trailRgba;        // the hand's trail
    float lineWidth;           // metres
    float trailWidth;          // metres
    float glow;                // 0..1
    float centre[3];           // the panel, in the room
    float right[3];            // unit
    float up[3];               // unit
    float halfW, halfH;        // metres: the points lie within
    uint32_t pointCount;
    float pts[BW_LINK_RUNE_POINTS][2];   // metres along right, up, from centre
    uint32_t trailCount;
    float trail[BW_LINK_RUNE_TRAIL][3];  // the room, oldest first
} BW_LinkVrRune;
BW_LINK_STATIC_ASSERT(sizeof(BW_LinkVrRune) == 1636, "BW_LinkVrRune is a wire format");

typedef struct BW_LinkVrRunes {
    BW_LinkHeader header;
    uint32_t stamp;          // BW_LinkStampNow() when written
    uint32_t count;          // used entries in rune[]
    BW_LinkVrRune rune[BW_LINK_VRRUNES_MAX];
} BW_LinkVrRunes;
BW_LINK_STATIC_ASSERT(sizeof(BW_LinkVrRunes) == 24 + 8 + 4 * 1636, "BW_LinkVrRunes is a wire format");

// ---------------------------------------------------------------------------
// Skills (game -> BodyWalk): the skills the player's character can cast now,
// for the player to give each a button or a gesture of his own (BodyWalk keeps
// those per game and per `setKey`: D2R's character class - a Sorceress's
// gestures are not a Paladin's). Written when the list changes and at least
// every 2 s while a character is in the game; count 0 and setKey "" with no
// character. A skill is known by its `id`, the game's own number - never by its
// place in the list or its name, which is in the game's language.
//
// Recording: the player may start a gesture's recording from inside the game
// (its own menu in the headset). recordSequence / recordSkill is a wish as in
// Requests: the skill put first, then the sequence moved; recordSkill -1 stops
// a recording under way. BodyWalk answers in Casts (record*).
#define BW_LINK_SKILLS_VERSION 1u
#define BW_LINK_SKILLS_MAX 192u
#define BW_LINK_SKILL_CHARS 48u
#define BW_LINK_SKILL_GROUPS 4u
#define BW_LINK_SKILL_SLOTS 16u

enum {
    BW_LINK_SKILL_LEARNED = 1u << 0,   // the character has it now (points put in it, or an item grants it)
    BW_LINK_SKILL_ITEM = 1u << 1,      // an item grants it, not the character's own points
    BW_LINK_SKILL_ON_SLOT = 1u << 2,   // it sits on one of the game's own skill buttons now (slot says which)
};

typedef struct BW_LinkSkill {
    int32_t id;                        // the game's own skill number: what a binding is kept by
    uint32_t flags;                    // BW_LINK_SKILL_*
    int16_t level;                     // 0 not known
    int8_t group;                      // groupName[group]: D2R 1..3 the class's skill trees, 0 general / items; -1 not known
    int8_t slot;                       // slotName[slot]: the game's skill button it sits on; -1 none
    char name[BW_LINK_SKILL_CHARS];    // UTF-8, in the game's language
} BW_LinkSkill;
BW_LINK_STATIC_ASSERT(sizeof(BW_LinkSkill) == 60, "BW_LinkSkill is a wire format");

typedef struct BW_LinkSkills {
    BW_LinkHeader header;
    char gameId[32];                   // the Manifest's
    uint32_t revision;                 // + 1 whenever the list, the set or a name changed (not for a record wish)
    uint32_t count;                    // used entries in skill[]
    char setKey[32];                   // the bindings' set: lower case, stable ("sorceress"); "" no character in the game
    char setName[64];                  // the set as the game names it, to show ("Sorceress")
    char heroName[32];                 // the character's name, UTF-8; "" not known
    char groupName[BW_LINK_SKILL_GROUPS][BW_LINK_SKILL_CHARS];   // the groups' names to show, "" none
    char slotName[BW_LINK_SKILL_SLOTS][16];                       // the game's skill buttons, "B", "LT + B"; "" none
    uint32_t recordSequence;           // moved = a new record wish
    int32_t recordSkill;               // the skill to record a gesture for; -1 stop recording
    BW_LinkSkill skill[BW_LINK_SKILLS_MAX];
} BW_LinkSkills;
BW_LINK_STATIC_ASSERT(sizeof(BW_LinkSkills) == 24 + 32 + 8 + 32 + 64 + 32 + 4 * 48 + 16 * 16 + 8 + 192 * 60, "BW_LinkSkills is a wire format");

// ---------------------------------------------------------------------------
// Casts (BodyWalk -> game): which skill to cast, when. The game casts it the
// way its own controls would (D2R: the skill put on a skill button, then that
// button pressed) - BodyWalk only says which. Written every BodyWalk frame
// while the game's Skills block is alive (by BodyWalk itself, which keeps the
// bindings, not by game_link.dll): its pulse is how the game knows a BodyWalk
// that takes skills is there.
//
//  - A cast fired (a gesture recognised, a button pressed): lastSequence moves
//    by one and ring[lastSequence % BW_LINK_CASTS_RING] is it. A reader keeps
//    the last sequence it acted on and acts on each newer one still in the
//    ring; it skips casts older than half a second (it was not reading).
//  - held[]: the skills whose button is held down now, for a skill the game
//    repeats while its button is held. A button-bound skill is in both: one cast
//    at the press, held while held.
//  - bound[]: every skill of the set that has a button or a gesture (for the
//    game's own menu to show).
//  - record*: how the recording the game (or BodyWalk's window) asked for
//    stands: recordSequence the Skills wish answered (0 one BodyWalk's window
//    started), recordSkill the skill, recordState BW_LINK_REC_*.
#define BW_LINK_CASTS_VERSION 1u
#define BW_LINK_CASTS_RING 16u
#define BW_LINK_CASTS_HELD 8u

enum {
    BW_LINK_CAST_GESTURE = 1,          // a recorded gesture was recognised
    BW_LINK_CAST_BUTTON = 2,           // a button bound to the skill was pressed
};
enum {
    BW_LINK_BOUND_BUTTON = 1u << 0,    // a button casts it
    BW_LINK_BOUND_GESTURE = 1u << 1,   // a recorded gesture casts it
};
enum {
    BW_LINK_REC_NONE = 0,              // no recording
    BW_LINK_REC_READY = 1,             // waiting for the player to draw (hold the grip, draw, let go)
    BW_LINK_REC_DRAWING = 2,           // the hand is drawing it now
    BW_LINK_REC_SAVED = 3,             // recorded and bound to recordSkill
    BW_LINK_REC_FAILED = 4,            // too short or too small: nothing kept
    BW_LINK_REC_CANCELLED = 5,         // stopped before the end
};

typedef struct BW_LinkCast {
    uint32_t sequence;                 // 1, 2, ...; 0 empty
    int32_t skill;                     // the Skills id
    uint32_t source;                   // BW_LINK_CAST_*
    uint32_t stamp;                    // BW_LinkStampNow() when it fired
} BW_LinkCast;
BW_LINK_STATIC_ASSERT(sizeof(BW_LinkCast) == 16, "BW_LinkCast is a wire format");

typedef struct BW_LinkBound {
    int32_t skill;                     // the Skills id
    uint32_t kinds;                    // BW_LINK_BOUND_*
} BW_LinkBound;
BW_LINK_STATIC_ASSERT(sizeof(BW_LinkBound) == 8, "BW_LinkBound is a wire format");

typedef struct BW_LinkCasts {
    BW_LinkHeader header;
    uint32_t stamp;                    // BW_LinkStampNow() when written
    uint32_t skillsRevision;           // the Skills revision BodyWalk read last
    char setKey[32];                   // the set the bindings are of (the Skills setKey BodyWalk read)
    uint32_t lastSequence;             // the newest cast; 0 none yet
    uint32_t heldCount;
    int32_t held[BW_LINK_CASTS_HELD];
    BW_LinkCast ring[BW_LINK_CASTS_RING];
    uint32_t recordSequence;
    int32_t recordSkill;
    uint32_t recordState;              // BW_LINK_REC_*
    uint32_t boundCount;
    BW_LinkBound bound[BW_LINK_SKILLS_MAX];
} BW_LinkCasts;
BW_LINK_STATIC_ASSERT(sizeof(BW_LinkCasts) == 24 + 8 + 32 + 8 + 8 * 4 + 16 * 16 + 16 + 192 * 8, "BW_LinkCasts is a wire format");

// ---------------------------------------------------------------------------
// Gestures (BodyWalk -> game) and GestureCmds (game -> BodyWalk): the player's
// gestures, managed from inside the game. The game draws the screens (a list,
// recording, a review) and sends what the player chose; BodyWalk records,
// recognises and keeps the gestures - none of that is in the game - and sends
// back the list with a picture of each, how a recording stands, and how the
// last stroke matched.
//
// Gestures: written every BodyWalk frame while a game's Skills block is
// alive (same pulse as Casts), of the set the game lists (setKey). A gesture
// is known by `id` (stable while it lives). Its picture depends on its type:
//  - GLYPH: pts[] = the glyph's icon (the shape as BodyWalk reads it);
//  - MOTION: pts[] = the hand's path on the plane it moved in most, start
//    first (draw a dot at pts[0], an arrow at the end);
//  - POSE: joints[] = the body as it was held (a stick figure), grip[] how
//    closed each hand was;
//  - BUTTON: button[] = the button's name.
// pts[] are fitted to [-0.5, 0.5] x [-0.5, 0.5] keeping proportions, y up.
// joints[] are metres from the pelvis in the body's own frame: x to the
// body's right, y up, z behind the body.
//
// GestureCmds: one writer (the game), a ring as Casts: a command is put at
// ring[sequence % BW_LINK_GESTURECMDS_RING], then lastSequence moved to it.
// BodyWalk acts on each newer one in order and answers in Gestures (cmdDone,
// cmdResult). Commands made before this BodyWalk ran are not acted on.
#define BW_LINK_GESTURES_VERSION 1u
#define BW_LINK_GESTURES_MAX 64u
#define BW_LINK_GESTURE_POINTS 48u
#define BW_LINK_GESTURE_JOINTS 5u
#define BW_LINK_GESTURECMDS_VERSION 1u
#define BW_LINK_GESTURECMDS_RING 8u

enum {
    BW_LINK_GT_NONE = 0,
    BW_LINK_GT_GLYPH = 1,     // a shape drawn in the air, the trigger held as the pen
    BW_LINK_GT_POSE = 2,      // a pose held (hands where they are, a grab): taken at the trigger's press
    BW_LINK_GT_MOTION = 3,    // a movement of the hand / body: the trigger starts it, the trigger again ends it
    BW_LINK_GT_BUTTON = 4,    // a controller button (chosen in BodyWalk; not recorded)
    BW_LINK_GT_VOICE = 5,     // a word said (the gesture engine's voice gestures: its word in the list's `button`)
};
enum { BW_LINK_GH_LEFT = 0, BW_LINK_GH_RIGHT = 1, BW_LINK_GH_BOTH = 2 };
enum {
    BW_LINK_GF_RECORDED = 1u << 0,    // it has a take
    BW_LINK_GF_LIVE = 1u << 1,        // it fires now (enabled, of the game's set)
    BW_LINK_GF_REVIEW = 1u << 2,      // its new take waits for KEEP / DISCARD
    BW_LINK_GF_RECORDING = 1u << 3,   // being recorded now
};
enum { BW_LINK_J_HEAD = 0, BW_LINK_J_CHEST = 1, BW_LINK_J_PELVIS = 2, BW_LINK_J_LHAND = 3, BW_LINK_J_RHAND = 4 };

typedef struct BW_LinkGesture {
    uint32_t id;                       // stable while it lives; never 0
    uint8_t type;                      // BW_LINK_GT_*
    uint8_t hand;                      // BW_LINK_GH_*
    uint8_t flags;                     // BW_LINK_GF_*
    uint8_t pointCount;                // used entries in pts[]
    int32_t skill;                     // the Skills id it casts; -1 none (it does something else, or nothing)
    uint32_t rgba;                     // its colour, R in the low byte
    float lastPercent;                 // how far the last stroke matched it; -1 none yet
    float threshold;                   // percent it must match to fire
    char name[48];                     // UTF-8
    float pts[BW_LINK_GESTURE_POINTS][2];
    float joints[BW_LINK_GESTURE_JOINTS][3];
    float grip[2];                     // left, right: 0 open .. 1 closed
    uint32_t jointValid;               // bit per BW_LINK_J_*
    char button[32];                   // BUTTON: its name, UTF-8
} BW_LinkGesture;
BW_LINK_STATIC_ASSERT(sizeof(BW_LinkGesture) == 24 + 48 + 48 * 8 + 5 * 12 + 8 + 4 + 32, "BW_LinkGesture is a wire format");

typedef struct BW_LinkGestures {
    BW_LinkHeader header;
    uint32_t stamp;                    // BW_LinkStampNow() when written
    uint32_t revision;                 // + 1 whenever the list or a picture changed
    char setKey[32];                   // the set the list is of (the Skills setKey)
    uint32_t count;                    // used entries in g[]
    uint32_t cmdDone;                  // the last GestureCmds sequence acted on
    uint32_t cmdResult;                // its result: 0 done, else BW_LINK_GR_*
    uint32_t recordState;              // BW_LINK_REC_*: the recording under way, or how the last one ended
    uint32_t recordGesture;            // its gesture's id (0: none yet - a new one before its first take)
    uint8_t recordType, recordHand, reserved8[2];
    int32_t recordSkill;               // the skill it is for; -1 none
    uint32_t lastStamp;                // the last stroke read (a glyph pen let go): when; 0 none
    uint32_t lastGesture;              // the gesture it matched best (0: none over its threshold)
    float lastPercent;
    uint32_t lastRuns;                 // its runs: how many (up to 32) ...
    uint32_t lastMatched;              // ... and bit n set = run n matched (unset = missing)
    BW_LinkGesture g[BW_LINK_GESTURES_MAX];
} BW_LinkGestures;
BW_LINK_STATIC_ASSERT(sizeof(BW_LinkGestures) == 24 + 8 + 32 + 8 + 8 + 4 + 4 + 4 + 20 + 64 * 560, "BW_LinkGestures is a wire format");

enum {
    BW_LINK_GC_RECORD = 1,       // record: gesture != 0 its new take; gesture 0 a new gesture of `type` and `hand` for `skill`
    BW_LINK_GC_STOP = 2,         // stop the recording under way
    BW_LINK_GC_KEEP = 3,         // keep the new take waiting for review
    BW_LINK_GC_DISCARD = 4,      // discard it: the previous take comes back (or the new gesture goes)
    BW_LINK_GC_CLEAR = 5,        // remove `gesture`
    BW_LINK_GC_BIND = 6,         // `gesture` casts `skill` (-1: casts nothing)
    BW_LINK_GC_COLOR = 7,        // `gesture`'s colour = rgba
    BW_LINK_GC_THRESHOLD = 8,    // `gesture` must match `value` percent
};
enum { BW_LINK_GR_OK = 0, BW_LINK_GR_NO_GESTURE = 1, BW_LINK_GR_BAD = 2, BW_LINK_GR_BUSY = 3, BW_LINK_GR_NO_SET = 4 };

typedef struct BW_LinkGestureCmd {
    uint32_t sequence;           // 1, 2, ...; 0 empty
    uint32_t op;                 // BW_LINK_GC_*
    uint32_t gesture;            // a gesture's id; 0 none
    int32_t skill;               // a Skills id; -1 none
    uint8_t type, hand, reserved8[2];
    uint32_t rgba;
    float value;
} BW_LinkGestureCmd;
BW_LINK_STATIC_ASSERT(sizeof(BW_LinkGestureCmd) == 28, "BW_LinkGestureCmd is a wire format");

typedef struct BW_LinkGestureCmds {
    BW_LinkHeader header;
    uint32_t lastSequence;       // the newest command; 0 none
    uint32_t reserved;
    BW_LinkGestureCmd ring[BW_LINK_GESTURECMDS_RING];
} BW_LinkGestureCmds;
BW_LINK_STATIC_ASSERT(sizeof(BW_LinkGestureCmds) == 24 + 8 + 8 * 28, "BW_LinkGestureCmds is a wire format");

#pragma pack(pop)

// ---------------------------------------------------------------------------
// The manifest copy BodyWalk keeps, one file per game, so the actions and tabs
// are there before the game runs: %LOCALAPPDATA%\BodyWalkVR\game_link\<gameId>.txt.
// A mod's installer may put its own there (BodyWalk not running), so they are
// there from BodyWalk's first start. UTF-8 text, a line each:
//
//   game d2r
//   name Diablo II: Resurrected
//   mod D2R VR 0.157
//   action D2R: Attack (never picks up)
//   tab D2R Bow|D2R: Bow in the hands (F4)
//
// Actions in the manifest's order. BodyWalk registers actions only when it
// starts: a game with actions its copy did not have gets them mapped after a
// BodyWalk restart.
#define BW_LINK_CACHE_DIR L"BodyWalkVR\\game_link"   // under %LOCALAPPDATA%

// ---------------------------------------------------------------------------
// C++ helpers (Windows).
#if defined(__cplusplus) && defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <sddl.h>
#include <string.h>
#ifdef _MSC_VER
#pragma comment(lib, "advapi32.lib")
#endif

inline uint32_t BW_LinkStampNow() {
    LARGE_INTEGER f, c;
    QueryPerformanceFrequency(&f);
    QueryPerformanceCounter(&c);
    return (uint32_t)((unsigned long long)c.QuadPart / ((unsigned long long)f.QuadPart / 10000ull));
}

namespace bw {
namespace link {

// A block, made if no one has yet: the whole BW_LINK_BLOCK_BYTES mapped, read
// and write. Null when it cannot be had. Keep `map` open while you use it.
inline void* Open(const wchar_t* name, HANDLE* map) {
    *map = nullptr;
    SECURITY_ATTRIBUTES sa{sizeof sa, nullptr, FALSE};
    PSECURITY_DESCRIPTOR sd = nullptr;
    if (ConvertStringSecurityDescriptorToSecurityDescriptorW(BW_LINK_SDDL, SDDL_REVISION_1, &sd, nullptr)) sa.lpSecurityDescriptor = sd;
    HANDLE m = CreateFileMappingW(INVALID_HANDLE_VALUE, &sa, PAGE_READWRITE, 0, BW_LINK_BLOCK_BYTES, name);
    if (sd) LocalFree(sd);
    if (!m) return nullptr;
    void* v = MapViewOfFile(m, FILE_MAP_ALL_ACCESS, 0, 0, BW_LINK_BLOCK_BYTES);
    if (!v) { CloseHandle(m); return nullptr; }
    *map = m;
    return v;
}

inline void Close(void* view, HANDLE map) {
    if (view) UnmapViewOfFile(view);
    if (map) CloseHandle(map);
}

// A block with one writer: WriteBegin, change it in place, WriteEnd.
inline void WriteBegin(BW_LinkHeader* h) {
    volatile uint32_t* s = &h->sequence;
    *s = *s | 1u;   // odd (a writer that died mid-write left it odd already)
    MemoryBarrier();
}
inline void WriteEnd(BW_LinkHeader* h, uint32_t version, uint32_t size) {
    h->version = version;
    h->size = size;
    h->writerPid = GetCurrentProcessId();
    h->magic = BW_LINK_MAGIC;
    MemoryBarrier();
    volatile uint32_t* s = &h->sequence;
    *s = *s + 1u;   // even again
}
// The whole struct at once: everything after the header taken from `v`.
template <class T> void Write(T* block, const T& v, uint32_t version) {
    WriteBegin(&block->header);
    memcpy((char*)block + sizeof(BW_LinkHeader), (const char*)&v + sizeof(BW_LinkHeader), sizeof(T) - sizeof(BW_LinkHeader));
    WriteEnd(&block->header, version, (uint32_t)sizeof(T));
}

// A consistent copy of a block. False: never written, or written all through
// the tries. What an older writer did not fill reads as zeros.
template <class T> bool Read(const T* block, T* out) {
    const volatile uint32_t* s = &block->header.sequence;
    for (int i = 0; i < 64; ++i) {
        const uint32_t before = *s;
        if (before & 1u) { YieldProcessor(); continue; }
        MemoryBarrier();
        memcpy(out, (const void*)block, sizeof(T));
        MemoryBarrier();
        if (*s != before) continue;
        if (out->header.magic != BW_LINK_MAGIC) return false;
        if (out->header.size < sizeof(T)) {
            const uint32_t have = out->header.size < sizeof(BW_LinkHeader) ? (uint32_t)sizeof(BW_LinkHeader) : out->header.size;
            memset((char*)out + have, 0, sizeof(T) - have);
        }
        return true;
    }
    return false;
}

// A wish into Requests: the value first, then the sequence moved.
inline void Request(BW_LinkRequests* block, BW_LinkRequest* r, int32_t value) {
    if (block->header.magic != BW_LINK_MAGIC) {   // the first one here says what the block is
        block->header.version = BW_LINK_REQUESTS_VERSION;
        block->header.size = (uint32_t)sizeof(BW_LinkRequests);
        block->header.magic = BW_LINK_MAGIC;
    }
    ((volatile BW_LinkRequest*)r)->value = value;
    MemoryBarrier();
    InterlockedIncrement((volatile LONG*)&r->sequence);
}

// The writer's process still there (0: none yet).
inline bool WriterAlive(uint32_t pid) {
    if (!pid) return false;
    if (pid == GetCurrentProcessId()) return true;
    HANDLE p = OpenProcess(SYNCHRONIZE, FALSE, pid);
    if (!p) return false;
    const bool alive = WaitForSingleObject(p, 0) == WAIT_TIMEOUT;
    CloseHandle(p);
    return alive;
}

// The writer is alive: its process runs and its sequence moved within maxStillMs.
// Keep one Pulse per block you watch.
struct Pulse {
    uint32_t sequence = 0;
    ULONGLONG movedAt = 0;
    uint32_t pid = 0;          // the writer last asked about, and the answer (asked again every 500 ms)
    bool pidAlive = false;
    ULONGLONG pidAt = 0;
    bool Alive(const BW_LinkHeader* h, ULONGLONG maxStillMs) {
        const ULONGLONG now = GetTickCount64();
        const uint32_t s = ((const volatile BW_LinkHeader*)h)->sequence;
        if (s != sequence || !movedAt) { sequence = s; movedAt = now; }
        if (h->magic != BW_LINK_MAGIC || now - movedAt > maxStillMs) return false;
        if (h->writerPid != pid || now - pidAt > 500) { pid = h->writerPid; pidAlive = WriterAlive(pid); pidAt = now; }
        return pidAlive;
    }
};

// bit n of a 256-bit mask
inline bool Bit(const uint64_t* m, uint32_t n) { return n < 256 && ((m[n / 64] >> (n % 64)) & 1u) != 0; }

}  // namespace link
}  // namespace bw
#endif  // C++ and Windows

#endif  // BODYWALK_GAME_LINK_H
