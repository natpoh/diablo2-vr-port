#pragma once
// Made by tools/make_sigs.py - do not edit by hand. The addresses are those of
// D2R 3.3.93787 under D2RLoader 1.3.1; the patterns find them again in another build
// (cleanroom/sigscan/sigscan.cpp). ?? = any byte (call targets, RIP-relative offsets).

#include <cstdint>

namespace d2rsig {

enum class Kind : uint8_t {
    Code,      // the address = where the pattern matched + offset
    Ref,       // the instruction at match + offset (or at entry `of`) reaches it: insn + insnLen + int32 at insn + dispAt, + addend
    FuncEnd,   // the end of the function found by entry `of`, from .pdata
};

struct Sig {
    const char* name;
    uint64_t    rva;       // in 3.3.93787 / D2RLoader 1.3.1
    Kind        kind;
    const char* pattern;
    uint64_t    site;      // where the pattern starts in 3.3.93787 (looked at first, before any search)
    uint16_t    offset;
    uint8_t     dispAt;
    uint8_t     insnLen;
    int32_t     addend;
    const char* body;      // code: what its first bytes must look like (the hook's expected bytes, moved)
    const char* of;
    const char* without;   // what goes off when it is not found
    const char* area;      // the group it is shown in (the settings program's Status tab)
};

inline constexpr Sig kSigs[] = {
    // CameraTranslation::RenderTick, hooked
    {"CamRenderTick", 0x7BD350, Kind::Code, "48 89 5C 24 20 F3 0F 11 4C 24 10 55 56 57 48 8D AC 24 30 FF FF FF 48 81 EC D0 01 00 00", 0x7BD350, 0, 0, 0, 0, "48 89 5C 24 20 F3 0F 11 4C 24 10 55 56 57", nullptr, "VR camera", "Camera"},
    // Camera::RebuildView, hooked
    {"RebuildView", 0xED70A0, Kind::Code, "48 89 5C 24 10 48 89 74 24 18 57 48 81 EC B0 00 00 00 48 8B 05 ?? ?? ?? ?? 48 33 C4 48 89 84 24 A0 00 00 00 48 8B F1 48 8D 91 2C 01 00 00", 0xED70A0, 0, 0, 0, 0, "48 89 5C 24 10 48 89 74 24 18 57 48 81 EC B0 00 00 00", nullptr, "VR camera", "Camera"},
    // Camera::GetProjection, hooked
    {"GetProjection", 0xED67A0, Kind::Code, "48 8B C4 53 48 81 EC 80 00 00 00 80 B9 70 01 00 00 00 48 8B D9", 0xED67A0, 0, 0, 0, 0, "48 8B C4 53 48 81 EC 80 00 00 00 80 B9 70 01 00 00 00", nullptr, "VR camera", "Camera"},
    // Camera::ScreenToRay, hooked
    {"ScreenToRay", 0xED62B0, Kind::Code, "48 8B C4 48 89 58 08 48 89 70 10 55 57 41 56 48 8D 68 A1 48 81 EC C0 00 00 00 0F 29 70 D8", 0xED62B0, 0, 0, 0, 0, "48 8B C4 48 89 58 08 48 89 70 10 55 57 41 56", nullptr, "VR camera", "Camera"},
    // ReleaseCamera(Camera*), hooked 5 bytes in
    {"ReleaseCamera", 0xED6265, Kind::Code, "53 48 83 EC 20 48 8B D9 C6 81 28 01 00 00 00 48 8D 0D ?? ?? ?? ?? E8 ?? ?? ?? ??", 0xED6265, 0, 0, 0, 0, "53 48 83 EC 20 48 8B D9 C6 81 28 01 00 00 00", nullptr, "VR camera", "Camera"},
    // DirectLightShadows::UpdateMatrices, start (return-address range)
    {"ShadowFitBegin", 0xF4E4F0, Kind::Code, "48 8B C4 48 89 58 10 55 56 57 41 54 41 55 41 56 41 57 48 8D A8 E8 F7 FF FF 48 81 EC E0 08 00 00", 0xF4E4F0, 0, 0, 0, 0, "48 8B C4 48 89 58 10 55", nullptr, "shadows follow the VR camera", "Camera"},
    // DirectLightShadows::UpdateMatrices, end
    {"ShadowFitEnd", 0xF4FC7C, Kind::FuncEnd, "", 0x0, 0, 0, 0, 0, nullptr, "ShadowFitBegin", "shadows follow the VR camera", "Camera"},
    // GetRenderer(), called
    {"GetRenderer", 0xE21140, Kind::Code, "48 83 EC 28 65 48 8B 04 25 58 00 00 00 8B 0D ?? ?? ?? ?? BA 6C 12 00 00 48 8B 0C C8 8B 04 0A 39 05 ?? ?? ?? ?? 7F 4C 48 8B 05 ?? ?? ?? ??", 0xE21140, 0, 0, 0, 0, "48 83 EC 28 65 48 8B 04 25 58 00 00 00", nullptr, "VR camera", "Camera"},
    // GetGameCamera(), called
    {"GetGameCamera", 0xE20F00, Kind::Ref, "E8 ?? ?? ?? ?? EB 1D 80 BB E3 85 13 00 00 74 17 48 8B CB", 0xE37E0C, 0, 1, 5, 0, "40 53 48 81 EC 00 01 00 00 E8 ?? ?? ?? ??", nullptr, "VR camera", "Camera"},
    // GetActiveCamera(), called
    {"GetActiveCamera", 0xE20BE0, Kind::Ref, "E8 ?? ?? ?? ?? 41 80 BF E2 85 13 00 00 4C 8B E8 74 16", 0xE396CD, 0, 1, 5, 0, "40 53 48 81 EC 00 01 00 00 E8 ?? ?? ?? ??", nullptr, "VR camera", "Camera"},
    // LevelTranslationLayer::SimulationTick, hooked
    {"LevelSimTick", 0x6B3E20, Kind::Code, "4C 8B DC 55 53 56 57 41 54 49 8D AB E8 F9 FF FF 48 81 EC F0 06 00 00", 0x6B3E20, 0, 0, 0, 0, "4C 8B DC 55 53 56 57 41 54 49 8D AB E8 F9 FF FF", nullptr, "render distance", "Rooms and models"},
    // LevelTranslationLayer::FindRoomsVisibleToRoomSet, hooked
    {"FindRooms", 0x6A8F60, Kind::Code, "40 53 56 57 41 54 48 83 EC 58 4C 89 B4 24 88 00 00 00 48 8B DA", 0x6A8F60, 0, 0, 0, 0, "40 53 56 57 41 54 48 83 EC 58 4C 89 B4 24 88 00 00 00", nullptr, "render distance", "Rooms and models"},
    // EnsureRoomTiled(u8, DRLG_ROOM*), called
    {"EnsureRoomTiled", 0x3289A0, Kind::Code, "48 89 5C 24 08 57 48 83 EC 20 8B 42 50 48 8B DA 0F B6 F9", 0x3289A0, 0, 0, 0, 0, "48 89 5C 24 08 57 48 83 EC 20 8B 42 50", nullptr, "render distance", "Rooms and models"},
    // blz::vector<ROOM*>::push_back, called
    {"RoomListPushBack", 0x1FB710, Kind::Ref, "E8 ?? ?? ?? ?? 48 8B 75 80 4C 8D 85 10 0F 00 00 48 8B D6", 0x6B11E5, 0, 1, 5, 0, "4C 8B DC 56 57 41 56 48 83 EC 30", nullptr, "render distance", "Rooms and models"},
    // lea rax, [game globals]; ret
    {"GameGlobals", 0x76010, Kind::Ref, "E8 ?? ?? ?? ?? 66 83 88 5C 06 00 00 08 48 83 C4 28 C3", 0x80B14, 0, 1, 5, 0, "48 8D 05 ?? ?? ?? ?? C3", nullptr, "render distance", "Rooms and models"},
    // u8 game version the room functions take (globals + 0x9CF)
    {"GameVersionByte", 0x2A21A6F, Kind::Ref, "", 0x0, 0, 3, 7, 2511, nullptr, "GameGlobals", "render distance", "Rooms and models"},
    // SetModelVisibilityRadius(float), called
    {"SetModelRadius", 0xD90150, Kind::Ref, "E8 ?? ?? ?? ?? F3 44 0F 11 4C 24 28 49 8D 96 40 1E 00 00 0F 28 DE", 0x6A7094, 0, 1, 5, 0, "F3 0F 5F 05 ?? ?? ?? ?? F3 0F 11 05 ?? ?? ?? ?? C3", nullptr, "model distance", "Rooms and models"},
    // GetModelVisibilityRadius(), called
    {"GetModelRadius", 0xD8FE60, Kind::Ref, "E8 ?? ?? ?? ?? 41 0F 10 95 50 1E 00 00 4C 8D 8D 10 03 00 00 0F 28 0D ?? ?? ?? ??", 0x6B0C97, 0, 1, 5, 0, "F3 0F 10 05 ?? ?? ?? ?? C3", nullptr, "model distance", "Rooms and models"},
    // cmp byte [RecalcEveryFrame], 0 in ProcessModelVisibility
    {"ModelRecalcCheck", 0x6AF5B1, Kind::Code, "80 3D ?? ?? ?? ?? 00 0F 29 B4 24 30 02 00 00 0F 29 BC 24 20 02 00 00 74 09", 0x6AF5B1, 0, 0, 0, 0, "80 3D ?? ?? ?? ?? 00 0F 29 B4 24 30 02 00 00", nullptr, "models re-sorted at once", "Rooms and models"},
    // u8 'Recalculate Every Frame'
    {"ModelRecalcEveryFrame", 0x34B6C74, Kind::Ref, "80 3D ?? ?? ?? ?? 00 0F 29 B4 24 30 02 00 00 0F 29 BC 24 20 02 00 00 74 09", 0x6AF5B1, 0, 2, 7, 0, nullptr, nullptr, "models re-sorted at once", "Rooms and models"},
    // AssetStandbySystem's model distance test, hooked
    {"ModelInRange", 0x15723B0, Kind::Code, "0F 10 49 10 0F 57 C0 0F 10 21 0F 28 EA 0F 10 12 0F C6 E4 E1 F3 0F 10 E0 0F C6 C9 E1 F3 0F 10 C8", 0x15723B0, 0, 0, 0, 0, "0F 10 49 10 0F 57 C0 0F 10 21 0F 28 EA 0F 10 12", nullptr, "big objects drawn farther", "Rooms and models"},
    // controller attack target search, hooked
    {"AttackTarget", 0x143960, Kind::Code, "48 8B C4 48 89 58 10 48 89 70 18 4C 89 70 20 41 57 48 81 EC B0 00 00 00", 0x143960, 0, 0, 0, 0, "48 8B C4 48 89 58 10 48 89 70 18 4C 89 70 20 41 57", nullptr, "aim at what the hand points at", "Aim and attack"},
    // UnitFacingVector(unit, float[2]), hooked
    {"UnitFacing", 0x349EF0, Kind::Code, "48 89 5C 24 10 57 48 83 EC 40 0F 29 74 24 30 48 8B FA 0F 29 7C 24 20", 0x349EF0, 0, 0, 0, 0, "48 89 5C 24 10 57 48 83 EC 40 0F 29 74 24 30 48 8B FA", nullptr, "attack along the hand", "Aim and attack"},
    // return address of the aim's UnitFacing call
    {"AimFacingRet", 0x144824, Kind::Code, "EB 79 48 8D 44 24 30 48 8B D3 4C 8D 85 5C 19 00 00 48 89 44 24 20", 0x144824, 0, 0, 0, 0, "EB 79 48 8D 44 24 30 48 8B D3", nullptr, "attack along the hand", "Aim and attack"},
    // AttackPoint(manager, float*...), hooked
    {"AttackPoint", 0x18BAD0, Kind::Code, "48 89 5C 24 08 48 89 6C 24 10 48 89 74 24 18 57 41 56 41 57 48 83 EC 40 33 C0 0F 29 74 24 30", 0x18BAD0, 0, 0, 0, 0, "48 89 5C 24 08 48 89 6C 24 10 48 89 74 24 18 57", nullptr, "attack along the hand", "Aim and attack"},
    // return address of the aim's AttackPoint call
    {"AttackPointRet", 0x14484A, Kind::Code, "0F 57 E4 0F 57 DB F3 0F 2A 64 24 78 F3 0F 2A 5C 24 30 F3 0F 5C 26", 0x14484A, 0, 0, 0, 0, "0F 57 E4 0F 57 DB F3 0F 2A 64 24 78", nullptr, "attack along the hand", "Aim and attack"},
    // u8 allowInteractOnDefaultAttack
    {"InteractOnAttack", 0x22BD840, Kind::Ref, "80 3D ?? ?? ?? ?? 00 74 24 85 DB 75 20 8B D7 48 8B CE E8 ?? ?? ?? ??", 0x145CD0, 0, 2, 7, 0, nullptr, nullptr, "pick-up apart from attack", "Aim and attack"},
    // InteractTarget(manager, player), hooked
    {"InteractTarget", 0x18D960, Kind::Code, "40 53 55 56 57 41 55 48 83 EC 20 4C 89 64 24 50 48 8B F1 4C 89 74 24 58", 0x18D960, 0, 0, 0, 0, "40 53 55 56 57 41 55 48 83 EC 20 4C 89 64 24 50", nullptr, "pick-up apart from attack", "Aim and attack"},
    // controller cast resolver (manager, unit, assist, float* x, float* y), hooked
    {"SpellResolve", 0x190440, Kind::Code, "48 8B C4 44 88 40 18 48 89 50 10 55 53 56 57 48 8D 68 A9 48 81 EC F8 00 00 00", 0x190440, 0, 0, 0, 0, "48 8B C4 44 88 40 18 48 89 50 10 55 53 56 57", nullptr, "spells fly along the hand", "Aim and attack"},
    // the controller's target unit for a skill (manager, skill), hooked
    {"SpellTarget", 0x18DDE0, Kind::Code, "48 8B C4 89 50 10 55 53 56 57 48 8D 68 B8 48 81 EC 28 01 00 00 4C 89 70 D0", 0x18DDE0, 0, 0, 0, 0, "48 8B C4 89 50 10 55 53 56 57 48 8D 68 B8", nullptr, "spells fly along the hand", "Aim and attack"},
    // return address of the resolver's SpellTarget call
    {"SpellTargetRet", 0x19057F, Kind::Code, "EB 07 8B CB E8 ?? ?? ?? ?? 8B 54 24 34 48 8B CF 48 8B D8", 0x19057F, 0, 0, 0, 0, "EB 07 8B CB E8 ?? ?? ?? ??", nullptr, "spells fly along the hand", "Aim and attack"},
    // return address of the resolver's HoverUnit call
    {"SpellHoverRet", 0x190588, Kind::Code, "8B 54 24 34 48 8B CF 48 8B D8 E8 ?? ?? ?? ?? 4C 8B 65 7F 48 8B F0", 0x190588, 0, 0, 0, 0, "8B 54 24 34 48 8B CF 48 8B D8", nullptr, "spells fly along the hand", "Aim and attack"},
    // return address of the resolver's AttackPoint call
    {"SpellPointRet", 0x1906E7, Kind::Code, "F3 0F 10 45 9F F3 0F 10 4D A3 F3 41 0F 11 07 F3 41 0F 11 0C 24 45 84 F6", 0x1906E7, 0, 0, 0, 0, "F3 0F 10 45 9F F3 0F 10 4D A3", nullptr, "spells fly along the hand", "Aim and attack"},
    // the ControllerInputHandler, called
    {"CtrlHandler", 0x144640, Kind::Ref, "E8 ?? ?? ?? ?? 41 8B D6 89 5D 88 4C 8B F8 83 EA 06 74 10", 0xFE452, 0, 1, 5, 0, "40 53 48 83 EC 20 65 48 8B 04 25 58 00 00 00", nullptr, "spells fly along the hand", "Aim and attack"},
    // the skill a player's controller casts (handler, client index), called
    {"CtrlSkill", 0x1440D0, Kind::Ref, "E8 ?? ?? ?? ?? 83 F8 FF 74 24 44 8B C8 4C 8B C3 48 8B D6", 0x19140F, 0, 1, 5, 0, "40 53 48 83 EC 20 8B C2 48 8B D9 48 89 44 24 30", nullptr, "spells fly along the hand", "Aim and attack"},
    // the controller's target for a click (handler, client index): tail jumps to SpellTarget / HoverUnit
    {"ClickTarget", 0x18DD60, Kind::Code, "48 89 5C 24 08 48 89 74 24 10 57 48 83 EC 20 8B DA 48 8B F1 E8 ?? ?? ?? ?? 84 C0 74 49", 0x18DD60, 0, 0, 0, 0, "48 89 5C 24 08 48 89 74 24 10 57 48 83 EC 20", nullptr, "spells fly along the hand", "Aim and attack"},
    // return address of MapClick's ClickTarget call
    {"ClickTargetRet", 0xFE4C9, Kind::Code, "48 89 44 24 68 EB 45 B9 FF FF FF FF E8 ?? ?? ?? ?? 48 89 44 24 68", 0xFE4C9, 0, 0, 0, 0, "48 89 44 24 68 EB 45 B9 FF FF FF FF", nullptr, "spells fly along the hand", "Aim and attack"},
    // return address of ClickTarget inside the controller's cast-flags function 0x1454A0 (it sets the cast's Stand Still byte and clears it when it finds a target)
    {"DispatchTargetRet", 0x145534, Kind::Code, "4C 8B E0 48 85 C0 74 79 49 63 8F 74 19 00 00 48 8D B3 E8 26 00 00 48 89 8C 24 88 00 00 00", 0x145534, 0, 0, 0, 0, "4C 8B E0 48 85 C0 74 79", nullptr, "an aimed shot never runs the hero off", "Aim and attack"},
    // the skill id bound to a controller slot (slot), hooked: answered at two call sites
    {"SlotSkill", 0x117D20, Kind::Ref, "E8 ?? ?? ?? ?? 3D 66 01 00 00 74 0D 3B C7 74 0E FF C3", 0x18DBF8, 0, 1, 5, 0, "40 53 48 83 EC 20 48 63 D9 83 FB 0F 76 14 48 8D 4C 24 30", nullptr, "throws use the Throw skill by themselves", "Aim and attack"},
    // return address of the pad slot selection's SlotSkill call (the cast's skill)
    {"SlotSkillSelectRet", 0x14A6A3, Kind::Code, "41 8B CF 8B F0 E8 ?? ?? ?? ?? 89 44 24 28 8B F8 83 FE FF", 0x14A6A3, 0, 0, 0, 0, "41 8B CF 8B F0 E8 ?? ?? ?? ??", nullptr, "throws use the Throw skill by themselves", "Aim and attack"},
    // return address of the hand-skill setter's SlotSkill call (the unit's left / right skill)
    {"SlotSkillSetRet", 0x118DE2, Kind::Code, "8B F0 83 FB 0F 76 14 48 8D 4C 24 50 C6 44 24 50 00 E8 ?? ?? ?? ??", 0x118DE2, 0, 0, 0, 0, "8B F0 83 FB 0F 76 14 48 8D 4C 24 50", nullptr, "throws use the Throw skill by themselves", "Aim and attack"},
    // the server's missile create (game, params*), hooked: a thrown potion is born where the model lands
    {"ServerCreate", 0x5371A0, Kind::Code, "40 55 57 41 56 48 8D 6C 24 C0 48 81 EC 40 01 00 00 48 8B 05 ?? ?? ?? ??", 0x5371A0, 0, 0, 0, 0, "40 55 57 41 56 48 8D 6C 24 C0 48 81 EC 40 01 00 00", nullptr, "the potion explodes where the model lands", "Aim and attack"},
    // the server's room of a unit (unit), called read-only
    {"ServerRoomOf", 0x34B440, Kind::Ref, "E8 ?? ?? ?? ?? 4C 8B E0 48 85 C0 74 0A 45 85 FF 74 05", 0x9BFFA, 0, 1, 5, 0, "40 53 48 83 EC 20 48 8B D9 48 85 C9", nullptr, "the potion explodes where the model lands", "Aim and attack"},
    // the room of a unit's level that holds a point (room, x, y) - 0: no room there, called read-only
    {"ServerRoomPoint", 0x38DFB0, Kind::Code, "48 89 5C 24 10 55 56 57 48 83 EC 20 41 8B F0 8B EA 48 8B F9", 0x38DFB0, 0, 0, 0, 0, "48 89 5C 24 10 55 56 57 48 83 EC 20 41 8B F0", nullptr, "the potion explodes where the model lands", "Aim and attack"},
    // the collision bits of a room's cell (room, x, y, size, mask), called read-only
    {"ServerCellMask", 0x364D50, Kind::Ref, "E8 ?? ?? ?? ?? 66 85 C0 75 A9 B8 01 00 00 00 EB A4", 0x5A7DED, 0, 1, 5, 0, "48 89 5C 24 08 48 89 6C 24 10 48 89 74 24 18 57", nullptr, "the weapon stops at walls", "Aim and attack"},
    // the renderer's visual-init callback (assets, definition, entity, unit), once per entity of a unit's visual, hooked to look
    {"ClientVisualInit", 0x771A10, Kind::Code, "40 55 53 56 57 41 55 41 56 41 57 48 8D AC 24 90 FD FF FF 48 81 EC 70 03 00 00 48 8B 05 ?? ?? ?? ?? 48 33 C4 48 89 85 10 02 00 00 49 8B F1", 0x771A10, 0, 0, 0, 0, "40 55 53 56 57 41 55 41 56 41 57 48 8D AC 24 90 FD FF FF", nullptr, "the game's own thrown potion is not hidden", "Aim and attack"},
    // the renderer's world-matrix function (out, entity, TransformComponent*): the world matrix at +0x40 is what is drawn, hooked
    {"WorldTransform", 0xE3A8C0, Kind::Code, "48 8B C4 48 89 58 08 55 56 57 41 54 41 55 41 56 41 57 48 8D A8 68 FE FF FF 48 81 EC 60 02 00 00", 0xE3A8C0, 0, 0, 0, 0, "48 8B C4 48 89 58 08 55 56 57 41 54 41 55 41 56", nullptr, "the game's own thrown potion is not hidden", "Aim and attack"},
    // the entt registry's storage of the effect (VFX) component (registry): made if there is none, called
    {"EcsVfxStorage", 0x66DBB0, Kind::Ref, "E8 ?? ?? ?? ?? 4C 8B F8 C7 44 24 58 FF FF FF FF 33 C0", 0x7C970F, 0, 1, 5, 0, "48 89 5C 24 20 56 57 41 56 48 83 EC 40 48 8B F9", nullptr, "the game's own thrown potion is not hidden", "Aim and attack"},
    // the effect component's visibility (component, bool): stored and applied to the effect, called
    {"VfxSetVisible", 0xF6A830, Kind::Code, "88 51 1C 48 8B 49 10 48 85 C9 0F 85 ?? ?? ?? ?? C3", 0xF6A830, 0, 0, 0, 0, "88 51 1C 48 8B 49 10 48 85 C9 0F 85 ?? ?? ?? ??", nullptr, "the game's own thrown potion is not hidden", "Aim and attack"},
    // UnitTranslationLayer::BeginCreateOverlayInstance(this, return slot, unit key, UNIT*, TOVERLAYNODE*), hooked to look
    {"OverlayBegin", 0x762900, Kind::Code, "4C 89 44 24 18 55 53 56 57 41 54 41 55 41 56 41 57 48 8D AC 24 28 FC FF FF 48 81 EC D8 04 00 00", 0x762900, 0, 0, 0, 0, "4C 89 44 24 18 55 53 56 57 41 54 41 55 41 56 41 57", nullptr, "the hero's own effects are not dimmed", "Aim and attack"},
    // UnitTranslationLayer::FinalizeCreateOverlayInstance(this, return slot, OverlayCreationState*), hooked to look
    {"OverlayFinalize", 0x768780, Kind::Code, "48 89 5C 24 20 55 56 57 41 54 41 55 41 56 41 57 48 8D AC 24 20 FF FF FF 48 81 EC E0 01 00 00", 0x768780, 0, 0, 0, 0, "48 89 5C 24 20 55 56 57 41 54 41 55 41 56 41 57", nullptr, "the hero's own effects are not dimmed", "Aim and attack"},
    // the effect component's named float parameter (component, the name's global, float): true when the effect took it - the game's own way to fade an overlay, called
    {"VfxSetFloat", 0xF6A380, Kind::Code, "40 53 56 48 81 EC 88 00 00 00 48 8B 05 ?? ?? ?? ?? 48 33 C4 48 89 44 24 78 48 8B D9 F3 0F 11 54 24 38", 0xF6A380, 0, 0, 0, 0, "40 53 56 48 81 EC 88 00 00 00 48 8B 05 ?? ?? ?? ??", nullptr, "the hero's own effects are not dimmed", "Aim and attack"},
    // the global holding the string object "Fade", the parameter name the game sets to the unit's alpha on the effects of its overlays (its address is what the setter takes)
    {"OverlayFadeName", 0x341D348, Kind::Ref, "48 8D 15 ?? ?? ?? ?? 4C 89 85 40 01 00 00 0F 28 D6 E8 ?? ?? ?? ??", 0x76D13F, 0, 3, 7, 0, nullptr, nullptr, "the hero's own effects are not dimmed", "Aim and attack"},
    // the effect's playback speed (effect, float), called
    {"EffectSetSpeed", 0xA4ABB0, Kind::Code, "40 57 48 83 EC 30 48 8B 41 40 48 8B F9 0F 29 74 24 20 0F 28 F1", 0xA4ABB0, 0, 0, 0, 0, "40 57 48 83 EC 30 48 8B 41 40 48 8B F9 0F 29 74 24 20", nullptr, "Bone Armor turns at the game's speed in F4", "Aim and attack"},
    // ModelInstance::SetVisibleLayers(instance, mask): bit 31 = the whole model hidden, called
    {"ModelSetLayers", 0xF3F840, Kind::Code, "4C 8B DC 56 48 83 EC 70 48 8B 05 ?? ?? ?? ?? 48 33 C4 48 89 44 24 58", 0xF3F840, 0, 0, 0, 0, "4C 8B DC 56 48 83 EC 70 48 8B 05 ?? ?? ?? ??", nullptr, "Bone Armor's bones are drawn in F4", "Aim and attack"},
    // the game's SRW lock (an import thunk), called on the renderer's model list lock
    {"ModelListLock", 0x122AD60, Kind::Ref, "E8 ?? ?? ?? ?? 48 81 C7 B8 EF 02 00 4C 8D 7D 6F 48 B8 FF FF FF FF FF FF FF 7F", 0xE1B3A4, 0, 1, 5, 0, "48 FF 25 ?? ?? ?? ?? CC", nullptr, "Bone Armor's bones are drawn in F4", "Aim and attack"},
    // the game's SRW unlock (an import thunk), called on the renderer's model list lock
    {"ModelListUnlock", 0x122AD90, Kind::Ref, "E8 ?? ?? ?? ?? 49 8B 04 24 8B 98 D0 00 00 00 E8 ?? ?? ?? ?? 48 8B C8", 0xE1B500, 0, 1, 5, 0, "48 FF 25 ?? ?? ?? ?? CC", nullptr, "Bone Armor's bones are drawn in F4", "Aim and attack"},
    // PopcornFX script view.direction (out stream, view-index stream, scene context), hooked
    {"AuraViewDir", 0xC04BB0, Kind::Code, "48 89 5C 24 08 48 89 6C 24 10 48 89 74 24 18 48 89 7C 24 20 41 54 41 56 41 57 48 83 EC 30 45 33 F6 4C 8B E2", 0xC04BB0, 0, 0, 0, 0, "48 89 5C 24 08 48 89 6C 24 10 48 89 74 24 18", nullptr, "the Paladin's aura rings sit off the feet in VR", "Aim and attack"},
    // inside view.direction: the views' list (+0x310, count +0x318), checked
    {"AuraViewDirViews", 0xC04BE5, Kind::Code, "49 8B 80 10 03 00 00 41 8B A8 18 03 00 00 48 89 44 24 20 89 6C 24 28", 0xC04BE5, 0, 0, 0, 0, "49 8B 80 10 03 00 00 41 8B A8 18 03 00 00", nullptr, "the Paladin's aura rings sit off the feet in VR", "Aim and attack"},
    // effect.position's instance lookup (the scene's pool at +0x230), checked
    {"FxInstanceLookup", 0xA91150, Kind::Code, "85 D2 78 26 48 8B 81 30 02 00 00 44 8B C2 41 81 E0 FF 01 00 00 8B D2", 0xA91150, 0, 0, 0, 0, "85 D2 78 26 48 8B 81 30 02 00 00 44 8B C2", nullptr, "the Paladin's aura rings sit off the feet in VR", "Aim and attack"},
    // the game's table sets (DataTables* x 4, 16-byte steps): +0x14D8 is the AnimData.D2 table
    {"AnimTables", 0x2A9A580, Kind::Ref, "48 8D 0D ?? ?? ?? ?? 48 03 C0 48 8B 04 C1 48 8B 80 D8 14 00 00 48 83 C4 28", 0x300760, 0, 3, 7, 0, nullptr, nullptr, "a quicker bow release", "Aim and attack"},
    // the controller skill bank in use (0 or 16), called
    {"ControllerBank", 0x1195C0, Kind::Code, "48 89 5C 24 10 57 48 83 EC 20 E8 ?? ?? ?? ?? 48 8B C8 E8 ?? ?? ?? ??", 0x1195C0, 0, 0, 0, 0, "48 89 5C 24 10 57 48 83 EC 20 E8 ?? ?? ?? ?? 48 8B C8", nullptr, "shield Smite, skill wheel", "Aim and attack"},
    // pad button bits + LT held -> controller skill slot (buttons, alternate), called
    {"ButtonSlot", 0x1448C0, Kind::Code, "48 89 5C 24 08 48 89 74 24 10 57 48 83 EC 20 0F B6 F2 8B F9 BB FF FF FF FF", 0x1448C0, 0, 0, 0, 0, "48 89 5C 24 08 48 89 74 24 10 57 48 83 EC 20 0F B6 F2", nullptr, "shield Smite, skill wheel", "Aim and attack"},
    // controller skill bindings: 2 banks x 16 records of 28 bytes (skill, owner, ...)
    {"ControllerTable", 0x2A48A90, Kind::Ref, "48 8D 05 ?? ?? ?? ?? EB 0B 48 6B CB 1C 48 8D 05 ?? ?? ?? ?? 48 03 C8 8B 19 E8 ?? ?? ?? ??", 0x117D58, 0, 3, 7, 0, nullptr, nullptr, "shield Smite, skill wheel", "Aim and attack"},
    // monster body row (bank, class id): footprint bytes 8 / 9, height byte 13, called
    {"MonStats", 0x975B0, Kind::Code, "48 89 5C 24 08 55 56 57 48 83 EC 30 48 63 F2 0F B6 E9 E8 ?? ?? ?? ?? 48 8B F8 48 8B DE 85 F6 78 09 48 3B 98 60 0F 00 00 72 1C", 0x975B0, 0, 0, 0, 0, "48 89 5C 24 08 55 56 57 48 83 EC 30 48 63 F2 0F B6 E9", nullptr, "shield Smite, hit by touch", "Aim and attack"},
    // GetUIState(i)
    {"GetUiState", 0xCE500, Kind::Ref, "E8 ?? ?? ?? ?? 84 C0 75 11 8B 03 8B D7 48 8B CB 89 43 04", 0x14BAB9, 0, 1, 5, 0, "48 63 C1 48 8D 0D ?? ?? ?? ?? 0F B6 04 08 C3", nullptr, "chat typing frees the keys", "Chat, walking, clicks"},
    // mov ecx, 5; call GetUIState in the HUD
    {"HudChatCheck", 0x2E4AA3, Kind::Code, "B9 05 00 00 00 E8 ?? ?? ?? ?? 84 C0 0F 85 ?? ?? ?? ?? E8 ?? ?? ?? ??", 0x2E4AA3, 0, 0, 0, 0, "B9 05 00 00 00 E8 ?? ?? ?? ??", nullptr, "chat typing frees the keys", "Chat, walking, clicks"},
    // u8[] UI state per panel
    {"UiStates", 0x2A2ADA0, Kind::Ref, "48 8D 0D ?? ?? ?? ?? 49 B8 FF FF FF FF FF FF FF 3F 48 83 C6 04", 0xC8478, 0, 3, 7, 0, nullptr, nullptr, "chat typing frees the keys", "Chat, walking, clicks"},
    // keyboard move vector, hooked
    {"KeyMove", 0x8A960, Kind::Code, "48 83 EC 48 0F 29 74 24 30 0F 57 F6 0F 29 7C 24 20 0F 57 FF", 0x8A960, 0, 0, 0, 0, "48 83 EC 48 0F 29 74 24 30 0F 57 F6 0F 29 7C 24 20", nullptr, "flat W A S D walk", "Chat, walking, clicks"},
    // u8[4] move keys held
    {"MoveKeys", 0x2A23754, Kind::Ref, "48 8D 0D ?? ?? ?? ?? 48 8B 5C 24 30 40 88 3C 08 48 83 C4 20", 0x8DADC, 0, 3, 7, 0, nullptr, nullptr, "flat W A S D walk", "Chat, walking, clicks"},
    // click on the map (unit, type, x, y, flags), hooked
    {"MapClick", 0xFE3B0, Kind::Code, "48 89 5C 24 10 55 56 57 41 54 41 55 41 56 41 57 48 8D AC 24 C0 FB FF FF 48 81 EC 40 05 00 00 48 8B 05 ?? ?? ?? ?? 48 33 C4 48 89 85 30 04 00 00 41 8B D9 4C 63 F2", 0xFE3B0, 0, 0, 0, 0, "48 89 5C 24 10 55 56 57 41 54 41 55 41 56 41 57", nullptr, "flat click goes where the pointer is", "Chat, walking, clicks"},
    // client index of a unit, called
    {"ClientIndex", 0x9A820, Kind::Code, "48 89 5C 24 08 48 89 74 24 20 57 48 83 EC 20 48 8B D9 E8 ?? ?? ?? ??", 0x9A820, 0, 0, 0, 0, "48 89 5C 24 08 48 89 74 24 20 57 48 83 EC 20", nullptr, "flat click goes where the pointer is", "Chat, walking, clicks"},
    // unit under the pointer, called (hooked for spell aim)
    {"HoverUnit", 0xF1900, Kind::Code, "40 53 55 56 48 83 EC 30 8B F1 8B D9 48 89 5C 24 58 48 83 FE 08", 0xF1900, 0, 0, 0, 0, "40 53 55 56 48 83 EC 30 8B F1 8B D9", nullptr, "flat click goes where the pointer is", "Chat, walking, clicks"},
    // the mouse pixel -> the ground's cell (physics manager, float* x, float* y, bcVec2 pixel), hooked
    {"MouseGround", 0x7E7CE0, Kind::Code, "40 53 57 48 81 EC 98 00 00 00 48 8B 05 ?? ?? ?? ?? 48 33 C4 48 89 84 24 80 00 00 00 48 8B 81 28 01 00 00 49 8B F8", 0x7E7CE0, 0, 0, 0, 0, "40 53 57 48 81 EC 98 00 00 00", nullptr, "flat aim on raised ground", "Chat, walking, clicks"},
    // D2PhysicsManager::RayCastMouseClosest (manager, out, filter, pixel, world), called
    {"RayCastMouse", 0x7E7E50, Kind::Code, "4C 8B DC 55 53 56 57 41 56 41 57 49 8D 6B C8 48 81 EC 08 01 00 00 48 8B 05 ?? ?? ?? ??", 0x7E7E50, 0, 0, 0, 0, "4C 8B DC 55 53 56 57 41 56 41 57 49 8D 6B C8 48 81 EC 08 01 00 00", nullptr, "flat aim on raised ground", "Chat, walking, clicks"},
    // the 3D scene's static (+0x18 the scene, +0x1E60 its floor query's filters), called
    {"SceneGet", 0x685750, Kind::Ref, "E8 ?? ?? ?? ?? 45 33 C9 48 8D 54 24 28 4D 8B C4 48 8B 48 18", 0x1055C3, 0, 1, 5, 0, "48 83 EC 28 65 48 8B 04 25 58 00 00 00", nullptr, "flat aim on raised ground", "Chat, walking, clicks"},
    // a render mesh's materials built (render mesh, model path, file, Granny mesh, pass), hooked
    {"MeshMaterials", 0xFA1700, Kind::Code, "48 8B C4 4C 89 40 18 48 89 50 10 55 41 54 41 56 48 83 EC 70 49 8B E9", 0xFA1700, 0, 0, 0, 0, "48 8B C4 4C 89 40 18 48 89 50 10 55 41 54 41 56 48 83 EC 70", nullptr, "flat: no town portal oval", "Chat, walking, clicks"},
    // LevelTranslationLayer::CalculateHeightOffset (layer, DRLG_ROOM*, const float edges[4]) -> float, hooked
    {"RoomHeight", 0x6A2A40, Kind::Code, "48 8B C4 53 56 57 41 55 48 83 EC 58 0F 29 78 B8 48 8B DA", 0x6A2A40, 0, 0, 0, 0, "48 8B C4 53 56 57 41 55 48 83 EC 58 0F 29 78 B8", nullptr, "rooms keep their first height", "Chat, walking, clicks"},
    // LevelTranslationLayer::UpdateTerrainTiles (layer, span<ROOM*>, bool), hooked (its layer for the floor query)
    {"TerrainTiles", 0x6B54C0, Kind::Code, "4C 8B DC 55 53 56 57 49 8D AB D8 FB FF FF 48 81 EC 08 05 00 00 48 8B 05 ?? ?? ?? ??", 0x6B54C0, 0, 0, 0, 0, "4C 8B DC 55 53 56 57 49 8D AB D8 FB FF FF 48 81 EC 08 05 00 00", nullptr, "ground tiles at their own floor's height", "Chat, walking, clicks"},
    // TerrainSystem's origin (const int2* corner tile, float height): one height into all 18 x 18 bins, hooked
    {"TerrainOrigin", 0xE79000, Kind::Code, "48 89 5C 24 18 55 56 57 48 83 EC 50 48 83 3D ?? ?? ?? ?? 00 48 8B F1", 0xE79000, 0, 0, 0, 0, "48 89 5C 24 18 55 56 57 48 83 EC 50", nullptr, "ground tiles at their own floor's height", "Chat, walking, clicks"},
    // the physics manager (its thread-safe static), called
    {"PhysicsMgr", 0x7E65A0, Kind::Ref, "E8 ?? ?? ?? ?? 45 33 C9 4C 8D 45 80 48 8D 55 00 48 8B C8", 0x6B0477, 0, 1, 5, 0, "40 53 48 83 EC 20 65 48 8B 04 25 58 00 00 00", nullptr, "ground tiles at their own floor's height", "Chat, walking, clicks"},
    // D2PhysicsManager closest ray (manager, out, input, world) -> hit, called (the floor ray of 0x6B0350)
    {"RayCastClosest", 0x7E7DD0, Kind::Code, "48 89 5C 24 08 48 89 6C 24 10 48 89 74 24 18 48 89 7C 24 20 41 56 48 83 EC 20 4C 8B F1 41 0F B6 F9 48 81 C1 38 01 00 00", 0x7E7DD0, 0, 0, 0, 0, "48 89 5C 24 08 48 89 6C 24 10 48 89 74 24 18 48 89 7C 24 20 41 56", nullptr, "ground tiles at their own floor's height", "Chat, walking, clicks"},
    // the terrain's 18 x 18 bins (0x20 bytes each), bin 0's height (+0x18; the tile's data at +0x10)
    {"TerrainBins", 0x34FCB28, Kind::Ref, "48 8D 0D ?? ?? ?? ?? 48 C1 E0 05 F3 0F 10 14 08 48 8D 4D B0", 0xE7762B, 0, 3, 7, 0, nullptr, nullptr, "ground tiles at their own floor's height", "Chat, walking, clicks"},
    // the terrain window's corner tile (int x, y)
    {"TerrainCorner", 0x34FF608, Kind::Ref, "2B 0D ?? ?? ?? ?? 2B 05 ?? ?? ?? ?? 83 F9 11 77 1D 83 F8 11 77 18 8D 04 C0 8D 04 41 48 98 48 8D 0D ?? ?? ?? ?? 48 C1 E0 05 F3 0F 10 14 08 48 8D 4D B0", 0xE7760D, 0, 2, 6, 0, nullptr, nullptr, "ground tiles at their own floor's height", "Chat, walking, clicks"},
    // ControllerInputHandler walking stick (handler, float2* out, player), hooked
    {"StickGet", 0x13CF10, Kind::Ref, "E8 ?? ?? ?? ?? F3 0F 10 58 04 F3 0F 10 38 0F 28 C3 0F 28 CF", 0x2AD6BD, 0, 1, 5, 0, "48 89 5C 24 08 48 89 74 24 18 57 48 83 EC 20", nullptr, "VR walk straight from BodyWalk", "Chat, walking, clicks"},
    // return address of the walk's StickGet call in the per-player update
    {"WalkStickRet", 0x14C647, Kind::Code, "F3 0F 10 00 F3 0F 10 48 04 EB 2B 48 8D 44 24 40 4C 89 64 24 40", 0x14C647, 0, 0, 0, 0, "F3 0F 10 00 F3 0F 10 48 04", nullptr, "VR walk straight from BodyWalk", "Chat, walking, clicks"},
    // the ControllerManager object (its getter returns it); its float at +0x1F94 is stickRunToggleThreshold (controllersettings.json), read-only
    {"ControllerMgr", 0x2A4EAB0, Kind::Ref, "75 EC 48 8D 0D ?? ?? ?? ?? E8 ?? ?? ?? ?? 48 8D 0D ?? ?? ?? ?? 48 83 C4 28 E9 ?? ?? ?? ??", 0x1C7E212, 14, 3, 7, 0, nullptr, nullptr, "walk / run by the stick's lean", "Chat, walking, clicks"},
    // the client's one funnel for a player's commands (cmd 1..0x42 = the D2 packets: 1 walk / 3 run to a point, 2 / 4 to a unit, 5.. skills, 0x42 the stick's direction; unit, a1, a2): client prediction, then the packet; hooked
    {"PlayerCommand", 0xFABE0, Kind::Code, "40 55 53 41 55 41 56 41 57 48 8D 6C 24 C9 48 81 EC A0 00 00 00 48 8B 05 ?? ?? ?? ??", 0xFABE0, 0, 0, 0, 0, "40 55 53 41 55 41 56 41 57 48 8D 6C 24 C9 48 81 EC A0 00 00 00", nullptr, "block stray walks", "Chat, walking, clicks"},
    // the client's sender of a map click's command (command* = flags, actor, target, x, y, walk / run id, skill): the pad's casts (click types 7, 9; 8 through 0x1013B0) come here and run or stand by it; hooked to be told, [debug] shot_trace
    {"ClickCommand", 0x102490, Kind::Code, "40 57 48 83 EC 50 48 8B F9 E8 ?? ?? ?? ?? 85 C0 0F 84 ?? ?? ?? ??", 0x102490, 0, 0, 0, 0, "40 57 48 83 EC 50 48 8B F9 E8 ?? ?? ?? ?? 85 C0", nullptr, "[debug] shot_trace", "Chat, walking, clicks"},
    // key command executor, press (binding*, table, bool), called
    {"CmdPress", 0x11FF30, Kind::Code, "40 55 56 41 56 41 57 48 8D AC 24 D8 FD FF FF 48 81 EC 28 03 00 00 48 8B 05 ?? ?? ?? ??", 0x11FF30, 0, 0, 0, 0, "40 55 56 41 56 41 57 48 8D AC 24 D8 FD FF FF", nullptr, "skills, potions, Alt... from BodyWalk", "Game commands"},
    // key command executor, release (binding*, table, bool), called
    {"CmdRelease", 0x1203A0, Kind::Code, "40 55 56 41 54 41 56 41 57 48 8D AC 24 E0 FD FF FF 48 81 EC 20 03 00 00 48 8B 05 ?? ?? ?? ?? 48 33 C4 48 89 85 10 02 00 00 83 3D ?? ?? ?? ?? 02", 0x1203A0, 0, 0, 0, 0, "40 55 56 41 54 41 56 41 57 48 8D AC 24 E0 FD FF FF", nullptr, "skills, potions, Alt... from BodyWalk", "Game commands"},
    // key command table {down, up, flags} x 0x45
    {"CmdTable", 0x22A7930, Kind::Ref, "48 8D 15 ?? ?? ?? ?? 41 B0 01 48 8B CD 45 84 F6 74 07", 0x11EB71, 0, 3, 7, 0, nullptr, nullptr, "skills, potions, Alt... from BodyWalk", "Game commands"},
    // SkeletonInstance::ComputeSelfWorldPose, hooked
    {"ComputeSelfWorldPose", 0xF78740, Kind::Code, "48 8B C4 53 56 57 48 81 EC A0 00 00 00 48 89 68 10 4C 89 60 E0", 0xF78740, 0, 0, 0, 0, "48 8B C4 53 56 57 48 81 EC A0 00 00 00 48 89 68 10", nullptr, "first-person body", "Body, sky, frame"},
    // biome change, hooked
    {"SetBiome", 0xE68C20, Kind::Code, "4C 8B DC 49 89 5B 20 56 57 41 57 48 81 EC C0 00 00 00 48 8B 05 ?? ?? ?? ??", 0xE68C20, 0, 0, 0, 0, "4C 8B DC 49 89 5B 20 56 57 41 57 48 81 EC C0 00 00 00", nullptr, "sky knows the area", "Body, sky, frame"},
    // The weather update as it stands in the image under D2RLoader (3.4.95041, 1.4.1; taken while it rained): the 0x5F2330 pattern was from a plain
    // D2R.exe image and never matched under the loader. Same body - the entity at this+0x64, the 0xD0 transform record - other registers.
    {"WeatherPlace", 0x7CC9D0, Kind::Code, "40 55 53 57 41 55 48 8D 6C 24 C1 48 81 EC F8 00 00 00 48 8B 05 ?? ?? ?? ?? 48 33 C4 48 89 45 27 48 8B D9 E8 ?? ?? ?? ?? 48 8B C8 E8 ?? ?? ?? ?? 4C 8B E8 E8 ?? ?? ?? ?? 48 8B C8 E8 ?? ?? ?? ?? 48 8B F8 4D 85 ED 0F 84 ?? ?? ?? ?? 48 8B 08 4C 89 BC 24 F0 00 00 00 44 8B 7B 64", 0x7CC9D0, 0, 0, 0, 0, "40 55 53 57 41 55 48 8D 6C 24 C1 48 81 EC F8 00 00 00", nullptr, "the game's rain and snow stay at its camera in first person", "Body, sky, frame"},
    // The background Sleep's first site as D2RLoader 1.4.0 / 1.4.1 leave it: its argument taken out with the profiler zones around it
    // (NOPs, the call, xor eax, eax, NOPs, cmp rax, r14 / jne). D2RLoader 1.4 drops the background wait itself (ApplyBackgroundSleep: left
    // to it); the entries only find the sites again. Pattern from bearstonem/d2r-pcvr (MIT, December 4), unique in 3.4.95041 under 1.4.1.
    {"BgSleep1", 0xB6C32, Kind::Code, "90 90 90 90 90 90 90 90 90 E8 ?? ?? ?? ?? 33 C0 90 90 90 90 90 90 90 90 90 90 49 3B C6 75 4B", 0xB6C32, 0, 0, 0, 0, "90 90 90 90 90", nullptr, "full speed behind other windows", "Body, sky, frame"},
    // mov ecx, 10 before the background Sleep, its second site (D2RLoader 1.4 jumps over it: EB 0A): the call, xor eax, eax, NOPs, test al, al
    {"BgSleep2", 0xB6C92, Kind::Code, "B9 ?? ?? ?? ?? E8 ?? ?? ?? ?? 33 C0 90 90 90 90 90 90 90 90 90 90 84 C0 E9", 0xB6C92, 0, 0, 0, 0, "B9 0A 00 00 00 E8 ?? ?? ?? ??", nullptr, "full speed behind other windows", "Body, sky, frame"},
    // sDrawGameScreen, hooked
    {"DrawGameScreen", 0x93B40, Kind::Code, "4C 8B DC 49 89 5B 18 56 57 41 56 48 83 EC 60 48 8B 05 ?? ?? ?? ?? 48 33 C4", 0x93B40, 0, 0, 0, 0, "4C 8B DC 49 89 5B 18 56 57 41 56 48 83 EC 60 48 8B 05 ?? ?? ?? ??", nullptr, "stereo pair per game frame", "Body, sky, frame"},
    // GetFrameTime()
    {"GetFrameTime", 0xA19200, Kind::Ref, "E8 ?? ?? ?? ?? F3 0F 10 96 D4 93 13 00 0F 57 C9 0F 2F D1", 0xE38E4B, 0, 1, 5, 0, "F3 0F 10 05 ?? ?? ?? ?? C3", nullptr, "stereo pair per game frame", "Body, sky, frame"},
    // GetRawFrameTime()
    {"GetRawFrameTime", 0xA19210, Kind::Ref, "E8 ?? ?? ?? ?? F3 0F 11 86 4C 2E 00 00 E8 ?? ?? ?? ?? F3 0F 11 86 48 2E 00 00", 0xE3786C, 0, 1, 5, 0, "F3 0F 10 05 ?? ?? ?? ?? C3", nullptr, "stereo pair per game frame", "Body, sky, frame"},
    // float frame time
    {"FrameTime", 0x27D31D0, Kind::Ref, "F3 0F 11 0D ?? ?? ?? ?? F3 0F 59 0D ?? ?? ?? ?? F3 48 0F 2C C1 48 01 05 ?? ?? ?? ??", 0xA19291, 0, 4, 8, 0, nullptr, nullptr, "stereo pair per game frame", "Body, sky, frame"},
    // float raw frame time
    {"RawFrameTime", 0x27D31D4, Kind::Ref, "F3 0F 11 0D ?? ?? ?? ?? F3 0F 59 CE 0F 28 74 24 20 F3 0F 11 0D ?? ?? ?? ??", 0xA19280, 0, 4, 8, 0, nullptr, nullptr, "stereo pair per game frame", "Body, sky, frame"},
    // u32 ++ after every PrismBlit
    {"DrawCounter", 0x33ED6D8, Kind::Ref, "FF 05 ?? ?? ?? ?? E8 ?? ?? ?? ?? E8 ?? ?? ?? ?? 48 8B C8 E8 ?? ?? ?? ?? 45 84 F6 4C 8B 74 24 50", 0x6580DF, 0, 2, 6, 0, nullptr, nullptr, "stereo pair per game frame", "Body, sky, frame"},
    // name label layout, hooked
    {"LabelLayout", 0x1FA9F0, Kind::Code, "40 55 53 56 41 54 41 57 48 8B EC 48 83 EC 50 45 8B E1 C6 02 00 49 8B F0 4C 8D 4D F0", 0x1FA9F0, 0, 0, 0, 0, "40 55 53 56 41 54 41 57 48 8B EC 48 83 EC 50 45 8B E1 C6 02 00 49 8B F0", nullptr, "labels at the right size", "Item labels"},
    // name label paint, hooked
    {"LabelPaint", 0x1FA8E0, Kind::Code, "48 89 5C 24 10 48 89 74 24 18 57 48 83 EC 40 49 8B D8 48 8B FA", 0x1FA8E0, 0, 0, 0, 0, "48 89 5C 24 10 48 89 74 24 18 57 48 83 EC 40 49 8B D8", nullptr, "labels at the right size", "Item labels"},
    // text draw, hooked
    {"TextDraw", 0x902E20, Kind::Code, "48 89 5C 24 08 48 89 74 24 10 57 48 83 EC 70 0F 29 74 24 60 49 8B F0", 0x902E20, 0, 0, 0, 0, "48 89 5C 24 08 48 89 74 24 10 57 48 83 EC 70 0F 29 74 24 60", nullptr, "labels at the right size", "Item labels"},
    // text measure, called
    {"TextMeasure", 0x909560, Kind::Code, "40 53 55 56 57 B8 A8 26 00 00 E8 ?? ?? ?? ?? 48 2B E0 0F 29 B4 24 90 26 00 00", 0x909560, 0, 0, 0, 0, "40 53 55 56 57 B8 A8 26 00 00", nullptr, "labels at the right size", "Item labels"},
    // interface scale, called
    {"UiScale", 0x8460F0, Kind::Code, "40 53 48 83 EC 20 48 8B 1D ?? ?? ?? ?? 48 85 DB 74 32 48 8B 4B 30", 0x8460F0, 0, 0, 0, 0, "40 53 48 83 EC 20 48 8B 1D ?? ?? ?? ??", nullptr, "labels at the right size", "Item labels"},
    // HD graphics on, called
    {"IsHd", 0x846210, Kind::Code, "48 8B 05 ?? ?? ?? ?? 48 85 C0 74 08 0F B6 80 B9 00 00 00 C3 E9 ?? ?? ?? ??", 0x846210, 0, 0, 0, 0, "48 8B 05 ?? ?? ?? ?? 48 85 C0 74 08 0F B6 80 B9 00 00 00 C3", nullptr, "labels at the right size", "Item labels"},
    // the renderer's entt registry
    {"EcsRegistry", 0x2677170, Kind::Ref, "48 8D 05 ?? ?? ?? ?? 48 83 C4 28 C3 48 8D 41 70 C3", 0x9125A4, 0, 3, 7, 0, nullptr, nullptr, "first-person body", "The body's skeleton"},
    // entt type_seq<TransformComponent>::value()
    {"TypeSeqTransform", 0x20B8F0, Kind::Ref, "E8 ?? ?? ?? ?? 0F 10 44 24 20 89 03 48 8B C3 C7 43 04 8B 52 7F 3C 0F 11 43 08", 0x2011FE, 0, 1, 5, 0, "48 83 EC 28 65 48 8B 04 25 58 00 00 00", nullptr, "first-person body", "The body's skeleton"},
    // entt type_seq<SkeletonComponent>::value()
    {"TypeSeqSkeleton", 0x67DE50, Kind::Ref, "E8 ?? ?? ?? ?? 0F 10 44 24 20 89 03 48 8B C3 C7 43 04 B2 89 98 67 0F 11 43 08", 0x6688AE, 0, 1, 5, 0, "48 83 EC 28 65 48 8B 04 25 58 00 00 00", nullptr, "first-person body", "The body's skeleton"},
    // entt type_seq<ModelComponent>::value() (a model's meshes: [weight] monster_bodies)
    {"TypeSeqModel", 0x1DBE40, Kind::Ref, "E8 ?? ?? ?? ?? 0F 10 44 24 20 89 03 48 8B C3 C7 43 04 68 22 59 18 0F 11 43 08", 0x1CCF6E, 0, 1, 5, 0, "48 83 EC 28 65 48 8B 04 25 58 00 00 00", nullptr, "monster bodies", "The body's skeleton"},
    // entt type_seq<AttachedChildrenComponent>::value() (a unit's parts: [weight] monster_bodies)
    {"TypeSeqChildren", 0x799040, Kind::Ref, "E8 ?? ?? ?? ?? 0F 10 44 24 20 89 03 48 8B C3 C7 43 04 16 40 77 F6 0F 11 43 08", 0x6BE01E, 0, 1, 5, 0, "48 83 EC 28 65 48 8B 04 25 58 00 00 00", nullptr, "monster bodies", "The body's skeleton"},
    // entt type_seq<UnitPartComponent>::value() (a part's slot: [weight] monster_bodies)
    {"TypeSeqUnitPart", 0x67E1D0, Kind::Ref, "E8 ?? ?? ?? ?? 0F 10 44 24 20 89 03 48 8B C3 C7 43 04 C1 D3 58 58 0F 11 43 08", 0x6687EE, 0, 1, 5, 0, "48 83 EC 28 65 48 8B 04 25 58 00 00 00", nullptr, "monster bodies", "The body's skeleton"},
    // input-event preflight (asks for KB/M, clears the pads), hooked
    {"InputActivity", 0x13B480, Kind::Code, "48 83 EC 48 E8 ?? ?? ?? ?? 84 C0 0F 85 ?? ?? ?? ?? E8 ?? ?? ?? ?? 84 C0", 0x13B480, 0, 0, 0, 0, "48 83 EC 48 E8 ?? ?? ?? ?? 84 C0 0F 85 ?? ?? ?? ??", nullptr, "laser pointer in menus", "Laser menus"},
    // xor ecx, ecx; call LayoutRequest in the preflight
    {"ActivityAsksKbm", 0x13B5EA, Kind::Code, "33 C9 E8 ?? ?? ?? ?? 48 8D BB 40 0E 00 00 0F B6 F0 48 3B DF", 0x13B5EA, 0, 0, 0, 0, "33 C9 E8 ?? ?? ?? ?? 48 8D BB 40 0E 00 00", nullptr, "laser pointer in menus", "Laser menus"},
    // input layout transition (0 KB/M, 1 controller), hooked
    {"LayoutRequest", 0x847630, Kind::Code, "8B D1 48 8B 0D ?? ?? ?? ?? 48 85 C9 0F 85 ?? ?? ?? ?? 32 C0 C3", 0x847630, 0, 0, 0, 0, "8B D1 48 8B 0D ?? ?? ?? ?? 48 85 C9 0F 85 ?? ?? ?? ?? 32 C0 C3", nullptr, "laser pointer in menus", "Laser menus"},
    // the controller layout is on, hooked
    {"IsControllerLayout", 0x77E10, Kind::Code, "48 83 EC 28 E8 ?? ?? ?? ?? 80 B8 C8 0D 00 00 00 75 10 80 3D ?? ?? ?? ?? 00 75 07", 0x77E10, 0, 0, 0, 0, "48 83 EC 28 E8 ?? ?? ?? ?? 80 B8 C8 0D 00 00 00 75 10 80 3D ?? ?? ?? ?? 00", nullptr, "laser pointer in menus", "Laser menus"},
    // UI message dispatch, hooked
    {"UiDispatch", 0x843D90, Kind::Ref, "E8 ?? ?? ?? ?? 48 8B 95 40 04 00 00 48 85 D2 74 0C 48 8D 8D 40 04 00 00", 0xC6E4B, 0, 1, 5, 0, "40 53 56 57 48 83 EC 20 4C 89 7C 24 58 4C 8B F9", nullptr, "laser pointer in menus", "Laser menus"},
    // mov rax, [message + 88h] (the command's hash); mov rcx, hash
    {"MessageCommand", 0x866FBD, Kind::Code, "48 8B 86 88 00 00 00 48 B9 8C 93 7C AC 2C 17 D5 02 48 3B C1 74 2D", 0x866FBD, 0, 0, 0, 0, "48 8B 86 88 00 00 00 48 B9 8C 93 7C AC 2C 17 D5 02", nullptr, "laser pointer in menus", "Laser menus"},
    // FocusManager's update, hooked
    {"FocusUpdate", 0x8676E0, Kind::Code, "40 55 41 57 48 8D AC 24 38 FD FF FF 48 81 EC C8 03 00 00 48 8B 05 ?? ?? ?? ??", 0x8676E0, 0, 0, 0, 0, "40 55 41 57 48 8D AC 24 38 FD FF FF 48 81 EC C8 03 00 00", nullptr, "laser pointer in menus", "Laser menus"},
    // focus snaps to the nearest control (a flag), hooked
    {"CursorSnap", 0x14F1D0, Kind::Ref, "E8 ?? ?? ?? ?? 84 C0 74 09 44 8B BF 44 05 00 00 EB 20", 0x226605, 0, 1, 5, 0, "0F B6 05 ?? ?? ?? ?? C3", nullptr, "laser pointer in menus", "Laser menus"},
    // call CursorSnap in the focus code
    {"FocusSnapCall", 0x867BD0, Kind::Code, "E8 ?? ?? ?? ?? 84 C0 0F 84 ?? ?? ?? ?? 48 8D 4C 24 30 E8 ?? ?? ?? ?? 48 8B 54 24 30 0F 57 C0", 0x867BD0, 0, 0, 0, 0, "E8 ?? ?? ?? ?? 84 C0 0F 84 ?? ?? ?? ??", nullptr, "laser pointer in menus", "Laser menus"},
    // the UI system's global: its root panel at +0xC8, the root's pad cursor at +0x178 (the focus code's snap reads it)
    {"UiSystem", 0x3440170, Kind::Ref, "48 8B 1D ?? ?? ?? ?? 48 83 BB C8 00 00 00 00 75 14 48 8D 4C 24 30", 0x846094, 0, 3, 7, 0, nullptr, nullptr, "the focus code's guard against a missing pad cursor", "Laser menus"},
    // UISystem mouse move, hooked
    {"UiPointerMove", 0x83F340, Kind::Code, "40 57 48 83 EC 20 48 8B F9 E8 ?? ?? ?? ?? 84 C0 74 08 B0 01", 0x83F340, 0, 0, 0, 0, "40 57 48 83 EC 20 48 8B F9 E8 ?? ?? ?? ??", nullptr, "laser pointer in menus", "Laser menus"},
    // UISystem left button down, hooked
    {"UiLeftDown", 0x83F400, Kind::Code, "48 89 74 24 20 55 48 8D AC 24 E0 FD FF FF 48 81 EC 20 03 00 00 48 8B 05 ?? ?? ?? ?? 48 33 C4 48 89 85 10 02 00 00 48 8B F1 E8 ?? ?? ?? ?? 84 C0 74 07 B0 01 E9 ?? ?? ?? ?? 48 89 9C 24 38 03 00 00 B1 01 48 89 BC 24 40 03 00 00 E8 ?? ?? ?? ?? 8B 56 08 8B 4E 04 E8 ?? ?? ?? ?? 0F 57 C0 48 8D 1D ?? ?? ?? ?? 33 C0 0F 29 45 D0 48 BA 6B 2B 02 86 4C 01 64 AF 0F 29 45 E0", 0x83F400, 0, 0, 0, 0, "48 89 74 24 20 55 48 8D AC 24 E0 FD FF FF 48 81 EC 20 03 00 00", nullptr, "laser pointer in menus", "Laser menus"},
    // UISystem left button up, hooked
    {"UiLeftUp", 0x83F870, Kind::Code, "48 89 74 24 20 55 48 8D AC 24 E0 FD FF FF 48 81 EC 20 03 00 00 48 8B 05 ?? ?? ?? ?? 48 33 C4 48 89 85 10 02 00 00 48 8B F1 E8 ?? ?? ?? ?? 84 C0 74 07 B0 01 E9 ?? ?? ?? ?? B1 01 E8 ?? ?? ?? ?? 8B 56 08 8B 4E 04 E8 ?? ?? ?? ?? E8 ?? ?? ?? ?? 83 F8 04", 0x83F870, 0, 0, 0, 0, "48 89 74 24 20 55 48 8D AC 24 E0 FD FF FF 48 81 EC 20 03 00 00", nullptr, "laser pointer in menus", "Laser menus"},
    // UISystem right button down, hooked
    {"UiRightDown", 0x83FCC0, Kind::Code, "48 89 74 24 20 55 48 8D AC 24 E0 FD FF FF 48 81 EC 20 03 00 00 48 8B 05 ?? ?? ?? ?? 48 33 C4 48 89 85 10 02 00 00 48 8B F1 E8 ?? ?? ?? ?? 84 C0 75 21 B1 01", 0x83FCC0, 0, 0, 0, 0, "48 89 74 24 20 55 48 8D AC 24 E0 FD FF FF 48 81 EC 20 03 00 00", nullptr, "laser pointer in menus", "Laser menus"},
    // UISystem right button up, hooked
    {"UiRightUp", 0x840120, Kind::Code, "48 89 74 24 20 55 48 8D AC 24 E0 FD FF FF 48 81 EC 20 03 00 00 48 8B 05 ?? ?? ?? ?? 48 33 C4 48 89 85 10 02 00 00 48 8B F1 E8 ?? ?? ?? ?? 84 C0 74 07 B0 01 E9 ?? ?? ?? ?? B1 01 E8 ?? ?? ?? ?? 8B 56 08 8B 4E 04 E8 ?? ?? ?? ?? 32 C0 38 05 ?? ?? ?? ??", 0x840120, 0, 0, 0, 0, "48 89 74 24 20 55 48 8D AC 24 E0 FD FF FF 48 81 EC 20 03 00 00", nullptr, "laser pointer in menus", "Laser menus"},
    // UISystem mouse wheel, hooked
    {"UiScroll", 0x840DC0, Kind::Code, "48 89 74 24 20 55 48 8D AC 24 E0 FD FF FF 48 81 EC 20 03 00 00 48 8B 05 ?? ?? ?? ?? 48 33 C4 48 89 85 10 02 00 00 48 8B F1 E8 ?? ?? ?? ?? 84 C0 0F 85 ?? ?? ?? ?? E8 ?? ?? ?? ?? 84 C0", 0x840DC0, 0, 0, 0, 0, "48 89 74 24 20 55 48 8D AC 24 E0 FD FF FF 48 81 EC 20 03 00 00", nullptr, "laser pointer in menus", "Laser menus"},
    // the game's client-size query (GetClientRect of its window), hooked
    {"ClientSize", 0x6545D0, Kind::Code, "48 83 EC 38 E8 ?? ?? ?? ?? 48 8D 54 24 20 48 8B C8 E8 ?? ?? ?? ?? 8B 44 24 28 89 44 24 40", 0x6545D0, 0, 0, 0, 0, "48 83 EC 38 E8 ?? ?? ?? ?? 48 8D 54 24 20 48 8B C8", nullptr, "menus and the mouse follow the VR render size", "Laser menus"},
    // return address of a UI root / layout ClientSize call
    {"ClientSizeUiRet1", 0x843ED5, Kind::Code, "48 89 44 24 40 8B F0 B8 00 05 00 00 B9 D0 02 00 00 3B F0", 0x843ED5, 0, 0, 0, 0, "48 89 44 24 40 8B F0 B8 00 05 00 00", nullptr, "menus and the mouse follow the VR render size", "Laser menus"},
    // return address of a UI root / layout ClientSize call
    {"ClientSizeUiRet2", 0x844195, Kind::Code, "4C 8B C0 48 89 44 24 60 48 8B D8 49 C1 E8 20 45 8B C8 C7 44 24 28 01 00 00 00", 0x844195, 0, 0, 0, 0, "4C 8B C0 48 89 44 24 60", nullptr, "menus and the mouse follow the VR render size", "Laser menus"},
    // return address of a UI root / layout ClientSize call
    {"ClientSizeUiRet3", 0x8453A9, Kind::Code, "4C 8D 44 24 40 48 89 44 24 60 41 8B D7 48 C7 44 24 40 00 00 00 00 48 8D 4C 24 50", 0x8453A9, 0, 0, 0, 0, "4C 8D 44 24 40 48 89 44 24 60", nullptr, "menus and the mouse follow the VR render size", "Laser menus"},
    // return address of a UI root / layout ClientSize call
    {"ClientSizeUiRet4", 0x846239, Kind::Code, "48 89 44 24 30 B9 00 05 00 00 3B C1 0F 4C C1 B9 D0 02 00 00 89 44 24 30", 0x846239, 0, 0, 0, 0, "48 89 44 24 30 B9 00 05 00 00", nullptr, "menus and the mouse follow the VR render size", "Laser menus"},
    // return address of a UI layout-global ClientSize call
    {"ClientSizeUiRet5", 0x14D7E4, Kind::Code, "48 89 84 24 B0 01 00 00 66 44 0F 6E 94 24 B4 01 00 00 45 0F 5B D2", 0x14D7E4, 0, 0, 0, 0, "48 89 84 24 B0 01 00 00", nullptr, "menus and the mouse follow the VR render size", "Laser menus"},
    // return address of a UI cursor-scale ClientSize call
    {"ClientSizeUiRet6", 0x14F31D, Kind::Code, "48 89 44 24 40 66 0F 6E 74 24 44 0F 5B F6 E8 ?? ?? ?? ?? 48 C1 E8 20", 0x14F31D, 0, 0, 0, 0, "48 89 44 24 40 66 0F 6E 74 24 44", nullptr, "menus and the mouse follow the VR render size", "Laser menus"},
    // return address of a UI cursor-scale ClientSize call
    {"ClientSizeUiRet7", 0x14F943, Kind::Code, "48 89 44 24 20 66 0F 6E 74 24 24 0F 5B F6 E8 ?? ?? ?? ?? 48 C1 E8 20", 0x14F943, 0, 0, 0, 0, "48 89 44 24 20 66 0F 6E 74 24 24", nullptr, "menus and the mouse follow the VR render size", "Laser menus"},
    // return address of the cursor clamp's height ClientSize call (GetHeight)
    {"CursorHeightRet", 0x7F4B2, Kind::Code, "48 C1 E8 20 48 83 C4 28 C3 8B 05 ?? ?? ?? ?? 48 83 C4 28 C3", 0x7F4B2, 0, 0, 0, 0, "48 C1 E8 20 48 83 C4 28", nullptr, "menus and the mouse follow the VR render size", "Laser menus"},
    // return address in SetCursorPosition of GetWidth, which tail-jumps to ClientSize
    {"CursorWidthRet", 0x14FB2A, Kind::Code, "8B 1D ?? ?? ?? ?? FF C8 33 FF 85 DB 79 04 8B DF EB 05", 0x14FB2A, 0, 0, 0, 0, "8B 1D ?? ?? ?? ?? FF C8", nullptr, "menus and the mouse follow the VR render size", "Laser menus"},
    // return address of a hover label GetWidth call (position)
    {"LabelWidthRet1", 0x88008F, Kind::Code, "8B F8 E8 ?? ?? ?? ?? 44 8B F0 8D 0C 1B 44 2B F1 48 8D 54 24 38", 0x88008F, 0, 0, 0, 0, "8B F8 E8 ?? ?? ?? ?? 44 8B F0", nullptr, "hover labels laid out in the VR picture (no hang)", "Laser menus"},
    // return address of a hover label GetWidth call (position)
    {"LabelWidthRet2", 0x88020E, Kind::Code, "E8 ?? ?? ?? ?? 8B F8 8D 14 1B 2B FA 48 8D 8E 18 FD FF FF 48 8D 54 24 30", 0x88020E, 0, 0, 0, 0, "E8 ?? ?? ?? ?? 8B F8 8D 14 1B", nullptr, "hover labels laid out in the VR picture (no hang)", "Laser menus"},
    // return address of a hover label GetWidth call (position)
    {"LabelWidthRet3", 0x880275, Kind::Code, "8B D8 E8 ?? ?? ?? ?? 8D 14 3F 89 7C 24 30 2B DA 89 7C 24 34", 0x880275, 0, 0, 0, 0, "8B D8 E8 ?? ?? ?? ?? 8D 14 3F", nullptr, "hover labels laid out in the VR picture (no hang)", "Laser menus"},
    // return address of a hover label GetWidth call (position)
    {"LabelWidthRet4", 0x880372, Kind::Code, "8B D8 E8 ?? ?? ?? ?? 8D 14 3F 89 7C 24 20 2B DA 89 7C 24 24", 0x880372, 0, 0, 0, 0, "8B D8 E8 ?? ?? ?? ?? 8D 14 3F", nullptr, "hover labels laid out in the VR picture (no hang)", "Laser menus"},
    // return address of a hover label GetWidth call (position)
    {"LabelWidthRet5", 0x8803F2, Kind::Code, "8B F0 E8 ?? ?? ?? ?? 8D 0C 1B 2B F1 48 8D 54 24 20 48 8B CF", 0x8803F2, 0, 0, 0, 0, "8B F0 E8 ?? ?? ?? ?? 8D 0C 1B", nullptr, "hover labels laid out in the VR picture (no hang)", "Laser menus"},
    // return address of a hover label GetWidth call (layout)
    {"LabelWidthRet6", 0x880DD8, Kind::Code, "8B F8 E8 ?? ?? ?? ?? 8D 0C 1B 2B F9 3B F7 7F 31 44 38 25 ?? ?? ?? ??", 0x880DD8, 0, 0, 0, 0, "8B F8 E8 ?? ?? ?? ?? 8D 0C 1B", nullptr, "hover labels laid out in the VR picture (no hang)", "Laser menus"},
    // return address of a hover label GetWidth call (layout)
    {"LabelWidthRet7", 0x880EE9, Kind::Code, "8B F8 E8 ?? ?? ?? ?? 8D 0C 1B 2B F9 3B F7 7F 7B 41 0F B6 86 38 0A 00 00", 0x880EE9, 0, 0, 0, 0, "8B F8 E8 ?? ?? ?? ?? 8D 0C 1B", nullptr, "hover labels laid out in the VR picture (no hang)", "Laser menus"},
    // return address of a hover label GetWidth call (layout: the stacked parts' max width)
    {"LabelWidthRet8", 0x880F9C, Kind::Code, "8B D8 E8 ?? ?? ?? ?? E8 ?? ?? ?? ?? 49 8B 37 F7 DF 4D 69 6F 08 E8 02 00 00 66 41 0F 6E 8E 3C 0A 00 00", 0x880F9C, 0, 0, 0, 0, "8B D8 E8 ?? ?? ?? ?? E8 ?? ?? ?? ??", nullptr, "hover labels laid out in the VR picture (no hang)", "Laser menus"},
    // return address of a hover label GetWidth call (layout)
    {"LabelWidthRet9", 0x881033, Kind::Code, "8B D8 E8 ?? ?? ?? ?? 8D 0C 3F 89 7D C8 2B D9 89 7D CC 8D 0C 3F", 0x881033, 0, 0, 0, 0, "8B D8 E8 ?? ?? ?? ?? 8D 0C 3F", nullptr, "hover labels laid out in the VR picture (no hang)", "Laser menus"},
    // return address of a hover label GetWidth call (layout)
    {"LabelWidthRet10", 0x8810DD, Kind::Code, "8B D8 E8 ?? ?? ?? ?? 8D 14 3F 89 7D C8 2B DA 89 7D CC 8D 14 3F", 0x8810DD, 0, 0, 0, 0, "8B D8 E8 ?? ?? ?? ?? 8D 14 3F", nullptr, "hover labels laid out in the VR picture (no hang)", "Laser menus"},
    // return address of a hover label GetWidth call (position)
    {"LabelWidthRet11", 0x881792, Kind::Code, "E8 ?? ?? ?? ?? 8B F8 44 8D 14 1B 48 8D 54 24 20 48 8B CE", 0x881792, 0, 0, 0, 0, "E8 ?? ?? ?? ?? 8B F8 44 8D 14 1B", nullptr, "hover labels laid out in the VR picture (no hang)", "Laser menus"},
    // return address of a hover label GetWidth call (position)
    {"LabelWidthRet12", 0x88188A, Kind::Code, "99 2B C2 D1 F8 3B D8 7E 3F E8 ?? ?? ?? ?? 66 41 0F 6E 8F 3C 0A 00 00 48 8D 54 24 40", 0x88188A, 0, 0, 0, 0, "99 2B C2 D1 F8 3B D8 7E 3F", nullptr, "hover labels laid out in the VR picture (no hang)", "Laser menus"},
    // return address of a hover label GetWidth call (position)
    {"LabelWidthRet13", 0x881F2B, Kind::Code, "E8 ?? ?? ?? ?? 8B F8 8D 0C 1B 2B F9 48 8D 54 24 20 48 8B CD", 0x881F2B, 0, 0, 0, 0, "E8 ?? ?? ?? ?? 8B F8 8D 0C 1B", nullptr, "hover labels laid out in the VR picture (no hang)", "Laser menus"},
    // a hover label part's SetMaxSize({w, h}), hooked: a width <= 0 becomes none (0x7FFFFFFF)
    {"LabelSetMaxSize", 0x8DACE0, Kind::Code, "48 8B 02 48 89 81 DC 02 00 00 C6 81 C4 00 00 00 01 E9 ?? ?? ?? ??", 0x8DACE0, 0, 0, 0, 0, "48 8B 02 48 89 81 DC 02 00 00", nullptr, "hover labels never hang on a negative width", "Laser menus"},
    // call IsControllerLayout in the item tooltip's producer: the result is the queued tooltip's delay flag (return address checked)
    {"TooltipDelay", 0x2C3DCA, Kind::Code, "E8 ?? ?? ?? ?? 4C 8D 44 24 20 88 85 14 01 00 00 48 8D 54 24 21", 0x2C3DCA, 0, 0, 0, 0, "E8 ?? ?? ?? ?? 4C 8D 44 24 20 88 85 14 01 00 00", nullptr, "item tooltips at once under the laser", "Laser menus"},
    // mov ecx, 10h; call KeyState in the tooltip's equipped-item comparison: Shift shows it (return address checked)
    {"TooltipCompare", 0x2C3F07, Kind::Code, "B9 10 00 00 00 E8 ?? ?? ?? ?? 85 C0 75 08 38 87 32 06 00 00 74 72 48 83 7D 80 00", 0x2C3F07, 0, 0, 0, 0, "B9 10 00 00 00 E8 ?? ?? ?? ?? 85 C0 75 08 38 87 32 06 00 00 74 72", nullptr, "item tooltips at once under the laser", "Laser menus"},
    // key-state query (virtual key): GetAsyncKeyState's top bit, hooked
    {"KeyState", 0x120A100, Kind::Code, "48 83 EC 28 FF 15 ?? ?? ?? ?? C1 E8 0F 83 E0 01 48 83 C4 28 C3", 0x120A100, 0, 0, 0, 0, "48 83 EC 28 FF 15 ?? ?? ?? ?? C1 E8 0F 83 E0 01 48 83 C4 28 C3", nullptr, "item tooltips at once under the laser", "Laser menus"},
    // call IsControllerLayout in InventoryItemManager::Update: in the pad layout a cursor item is dropped (return address checked)
    {"MercCursorDrop", 0x161946, Kind::Code, "E8 ?? ?? ?? ?? 84 C0 0F 84 ?? ?? ?? ?? E8 ?? ?? ?? ?? 8B C8 E8 ?? ?? ?? ?? 48 85 C0 0F 84 ?? ?? ?? ?? 41 B8 BA 00 00 00 48 8D 15 ?? ?? ?? ??", 0x161946, 0, 0, 0, 0, "E8 ?? ?? ?? ?? 84 C0 0F 84 ?? ?? ?? ??", nullptr, "an item clicked in the merc's panel stays on the cursor", "Laser menus"},
    // the frame-constant builder (renderer, frame, camera, time), hooked
    {"BuildFrame", 0xE3B590, Kind::Code, "4C 8B DC 53 48 81 EC 00 02 00 00 48 8B 05 ?? ?? ?? ?? 48 33 C4", 0xE3B590, 0, 0, 0, 0, "4C 8B DC 53 48 81 EC 00 02 00 00", nullptr, "depth range at the source (depth_fix_mode 2)", "Laser menus"},
    // lea rcx, [rbx+11A00h]: the renderer's camera constants (checked)
    {"FrameCamera", 0xE34FF3, Kind::Code, "48 8D 8B 00 1A 01 00 41 0F 45 E8 48 8D 83 C0 1A 01 00 48 89 4C 24 40", 0xE34FF3, 0, 0, 0, 0, "48 8D 8B 00 1A 01 00 41 0F 45 E8", nullptr, "depth range at the source (depth_fix_mode 2)", "Laser menus"},
    // mov rdi, [rsi+11BB8h]: the frame constants' upload (checked)
    {"FrameMap", 0xE3B63D, Kind::Code, "48 8B BE B8 1B 01 00 0F 28 0D ?? ?? ?? ?? F3 0F 10 C8 0F 11 0F", 0xE3B63D, 0, 0, 0, 0, "48 8B BE B8 1B 01 00 0F 28 0D ?? ?? ?? ??", nullptr, "depth range at the source (depth_fix_mode 2)", "Laser menus"},
    // the depth range's two floats loaded in the builder (checked)
    {"FrameRange", 0xE3BE07, Kind::Code, "F3 41 0F 10 94 24 60 01 00 00 F3 41 0F 10 8C 24 64 01 00 00 0F 28 84 24 10 01 00 00", 0xE3BE07, 0, 0, 0, 0, "F3 41 0F 10 94 24 60 01 00 00 F3 41 0F 10 8C 24 64 01 00 00", nullptr, "depth range at the source (depth_fix_mode 2)", "Laser menus"},
    // movups [rdi+350h]: word 53 stored (checked)
    {"FrameStore", 0xE3BE56, Kind::Code, "0F 11 87 50 03 00 00 8B 86 F4 93 00 00 48 69 C8 A0 01 00 00 0F 29 84 24 10 01 00 00", 0xE3BE56, 0, 0, 0, 0, "0F 11 87 50 03 00 00 8B 86 F4 93 00 00", nullptr, "depth range at the source (depth_fix_mode 2)", "Laser menus"},
    // TlsfAllocator 'Renderer Pool' (12 MB), read by its alloc
    {"RendererPool", 0x2810FF0, Kind::Ref, "48 8D 0D ?? ?? ?? ?? FF 50 08 48 8B D8 48 85 C0 75 13", 0xF6F082, 0, 3, 7, 0, nullptr, nullptr, "bigger renderer pool", "Memory pools"},
    // TlsfAllocator 'Entity System Pool' (70 MB), its getter's static
    {"EntityPool", 0x2677438, Kind::Ref, "48 8D 05 ?? ?? ?? ?? 48 83 C4 28 C3 48 8D 0D ?? ?? ?? ?? E8 ?? ?? ?? ?? 83 3D ?? ?? ?? ?? FF 75 DF 48 8D 0D ?? ?? ?? ?? E8 ?? ?? ?? ?? 48 8D 05 ?? ?? ?? ?? 48 8D 0D ?? ?? ?? ??", 0x913F87, 0, 3, 7, 0, nullptr, nullptr, "bigger entity pool", "Memory pools"},
    // TlsfAllocator's vtable
    {"TlsfVtable", 0x1D6D770, Kind::Ref, "48 8D 05 ?? ?? ?? ?? 48 8D 0D ?? ?? ?? ?? 48 89 05 ?? ?? ?? ?? E8 ?? ?? ?? ?? 48 8D 0D ?? ?? ?? ?? E8 ?? ?? ?? ?? 48 8D 05 ?? ?? ?? ?? 48 83 C4 28", 0x913FB4, 0, 3, 7, 0, nullptr, nullptr, "bigger memory pools", "Memory pools"},
    // TlsfAllocator::Free (vtable slot 4): lock +0x28, tlsf_free(+0x20, p)
    {"TlsfAllocFree", 0x82DC60, Kind::Code, "48 89 5C 24 08 48 89 74 24 10 57 48 83 EC 20 48 8B F9 48 8B DA 48 83 C1 28 E8 ?? ?? ?? ?? 48 8B CB E8 ?? ?? ?? ?? 48 8B 4F 20 48 8B D3 E8 ?? ?? ?? ?? 48 8D 4F 28", 0x82DC60, 0, 0, 0, 0, "48 89 5C 24 08 48 89 74 24 10 57 48 83 EC 20 48 8B F9 48 8B DA 48 83 C1 28 E8 ?? ?? ?? ?? 48 8B CB E8 ?? ?? ?? ?? 48 8B 4F 20 48 8B D3 E8 ?? ?? ?? ??", nullptr, "bigger memory pools", "Memory pools"},
    // tlsf_free(tlsf, p), called
    {"TlsfFree", 0x1215C30, Kind::Code, "48 85 D2 0F 84 ?? ?? ?? ?? 56 48 83 EC 20 48 89 5C 24 30 48 8B F1 48 8D 5A F0 48 89 7C 24 38 48 8B 43 08 48 8D 7B 08 48 83 E0 FC 48 83 4C 18 10 02 48 89 5C 18 08 48 83 0F 01 F6 07 02 74 27 48 8B 1B", 0x1215C30, 0, 0, 0, 0, "48 85 D2 0F 84 ?? ?? ?? ?? 56 48 83 EC 20 48 89 5C 24 30 48 8B F1 48 8D 5A F0 48 89 7C 24 38 48 8B 43 08 48 8D 7B 08 48 83 E0 FC 48 83 4C 18 10 02 48 89 5C 18 08 48 83 0F 01 F6 07 02 74 27", nullptr, "bigger memory pools", "Memory pools"},
    // VisualDataSystem: the areas' blended vis data into the frame (system, ?, component, FrameSettings), hooked
    {"VisApply", 0xF5DAD0, Kind::Code, "4C 8B DC 55 41 56 41 57 49 8D 6B A1 48 81 EC 00 01 00 00 48 8B 05 ?? ?? ?? ??", 0xF5DAD0, 0, 0, 0, 0, "4C 8B DC 55 41 56 41 57 49 8D 6B A1 48 81 EC 00 01 00 00", nullptr, "brighter caves", "Light in caves"},
    // u8 the ambient (IBL) intensity set by hand: the vis data leaves it
    {"IblByHand", 0x3543AD0, Kind::Ref, "80 3D ?? ?? ?? ?? 00 75 08 F3 0F 11 05 ?? ?? ?? ?? C3", 0xF690F0, 0, 2, 7, 0, nullptr, nullptr, "brighter caves", "Light in caves"},
    // float the frame's ambient (IBL) intensity, from the vis data
    {"IblIntensity", 0x3543AD4, Kind::Ref, "F3 0F 10 05 ?? ?? ?? ?? 48 8B 93 D0 1B 01 00 F3 0F 11 02 0F B6 83 60 8E 00 00", 0xE12749, 0, 4, 8, 0, nullptr, nullptr, "brighter caves", "Light in caves"},
    // u8 the hero's light set by hand: the vis data leaves it
    {"HeroLightByHand", 0x34B6DC4, Kind::Ref, "80 3D ?? ?? ?? ?? 00 75 46 F3 41 0F 10 46 40 F3 0F 11 05 ?? ?? ?? ?? F3 41 0F 10 4E 44", 0xF5DCA6, 0, 2, 7, 0, nullptr, nullptr, "wider hero's light in caves", "Light in caves"},
    // float[5] the hero's light: power, attenuation, distance scaler, contributions
    {"HeroLight", 0x267C724, Kind::Ref, "F3 0F 11 05 ?? ?? ?? ?? F3 41 0F 10 4E 44 F3 0F 11 0D ?? ?? ?? ?? F3 41 0F 10 46 48", 0xF5DCB5, 0, 4, 8, 0, nullptr, nullptr, "wider hero's light in caves", "Light in caves"},
    // the server's hit flags for one attack roll (game, attacker, defender, accuracy, force, offset), observed read-only: bit 0 = the blow landed
    {"HitFlags", 0x44B720, Kind::Code, "48 89 5C 24 10 48 89 6C 24 18 56 57 41 55 41 56 41 57 48 83 EC 30 33 ED 45 8B F9", 0x44B720, 0, 0, 0, 0, "48 89 5C 24 10 48 89 6C 24 18 56 57 41 55 41 56", nullptr, "no pulse when the hero's blow lands", "Haptics"},
    // UnitToScreen(context, unit, float[2], above): a unit's anchor on the screen, hooked
    {"UnitToScreen", 0x76A7D0, Kind::Code, "4C 8B DC 55 56 57 41 57 49 8D 6B A8 48 81 EC 38 01 00 00 48 8B 05 ?? ?? ?? ?? 48 33 C4 48 89 45 A0 40 32 FF", 0x76A7D0, 0, 0, 0, 0, "4C 8B DC 55 56 57 41 57 49 8D 6B A8 48 81 EC 38 01 00 00", nullptr, "ordinary monsters' plates out", "Monster plates"},
    // return address of the monster plate's anchor helper (0xCE850) calling UnitToScreen
    {"UnitToScreenPlateRet", 0xCE87C, Kind::Code, "84 C0 74 55 0F 29 74 24 30 E8 ?? ?? ?? ?? 0F 28 F0 F3 0F 10 44 24 24", 0xCE87C, 0, 0, 0, 0, "84 C0 74 55 0F 29 74 24 30", nullptr, "ordinary monsters' plates out", "Monster plates"},
    // NpcDialogPanel's placement of its box (panel): over the NPC, verticalOffset, the screen clamp - hooked
    {"NpcBoxPlace", 0x2BC740, Kind::Code, "48 89 5C 24 08 48 89 74 24 10 48 89 7C 24 18 55 48 8B EC 48 83 EC 50 48 8D 55 D0 0F 29 74 24 40 48 8B D9 E8 ?? ?? ?? ??", 0x2BC740, 0, 0, 0, 0, "48 89 5C 24 08 48 89 74 24 10 48 89 7C 24 18 55 48 8B EC 48 83 EC 50 48 8D 55 D0 0F 29 74 24 40 48 8B D9", nullptr, "the NPC's talk box in the view's middle", "NPC talk box"},
    // client unit by (id, type): the hash row of the type, the bucket id & 0x7F, the chain at +0x158, called
    {"FindClientUnit", 0x9A5D0, Kind::Ref, "E8 ?? ?? ?? ?? 48 3B D8 75 04 B3 01 EB 02 32 DB 45 84 F6", 0x101A61, 0, 1, 5, 0, "4C 63 CA 48 8D 05 ?? ?? ?? ?? 8B D1 44 8B C1 49 8B C9", nullptr, "hit by touch", "Hit by touch"},
    // client unit hash: 6 rows of 128 unit pointers, row = type * 0x400
    {"ClientUnits", 0x2A23910, Kind::Ref, "48 8D 2D ?? ?? ?? ?? 45 33 C9 45 33 C0 49 8B D6 48 8B CE", 0x99D8D, 0, 3, 7, 0, nullptr, nullptr, "hit by touch", "Hit by touch"},
    // the server's unit by (game, type, id), observed by a hook (to learn the game) and called
    {"ServerLookup", 0x48FE80, Kind::Ref, "E8 ?? ?? ?? ?? 48 8B E8 48 85 C0 74 6F 48 85 F6 74 0C", 0x41380C, 0, 1, 5, 0, "48 89 5C 24 08 48 89 74 24 18 57 48 83 EC 20", nullptr, "hit by touch", "Hit by touch"},
    // the server's relation of two units (game, player, unit) - hostile?, called read-only
    {"ServerRelation", 0x48E460, Kind::Ref, "E8 ?? ?? ?? ?? 85 C0 75 09 41 38 85 AF 01 00 00 74 A9", 0x463B2B, 0, 1, 5, 0, "41 B1 01 E9 ?? ?? ?? ??", nullptr, "hit by touch", "Hit by touch"},
    // the server's line between two units (a, b, 0x804) - 0: no wall, called read-only
    {"ServerLine", 0x3502A0, Kind::Code, "40 53 57 41 55 48 83 EC 50 45 8B E8 48 8B FA 48 8B D9 48 85 C9", 0x3502A0, 0, 0, 0, 0, "40 53 57 41 55 48 83 EC 50 45 8B E8", nullptr, "hit by touch", "Hit by touch"},
    // the server's basic attack (game, player, 0, 1): hit roll, damage, durability - called on the game's thread by the direct hit
    {"ServerAttack", 0x42FEB0, Kind::Code, "40 55 56 41 54 41 56 48 8D AC 24 E8 FE FF FF 48 81 EC 18 02 00 00 48 8B 05 ?? ?? ?? ??", 0x42FEB0, 0, 0, 0, 0, "40 55 56 41 54 41 56 48 8D AC 24 E8 FE FF FF 48 81 EC 18 02 00 00", nullptr, "direct hit", "Direct hit"},
    // the server's target of a unit (game, unit), hooked: answers the touched monster inside one direct hit (return address checked)
    {"ServerTarget", 0x48FE20, Kind::Code, "40 53 48 83 EC 20 48 8B DA E8 ?? ?? ?? ?? 48 8B CB E8 ?? ?? ?? ?? 48 8B C8 E8 ?? ?? ?? ??", 0x48FE20, 0, 0, 0, 0, "40 53 48 83 EC 20 48 8B DA E8 ?? ?? ?? ??", nullptr, "direct hit", "Direct hit"},
    // the server's reach test (attacker, defender, range, out), hooked: the blade's contact is the reach inside one direct hit
    {"ServerRange", 0x348650, Kind::Code, "48 89 5C 24 08 48 89 6C 24 18 48 89 74 24 20 57 41 56 41 57 48 83 EC 20 4D 8B F1 45 8B F8", 0x348650, 0, 0, 0, 0, "48 89 5C 24 08 48 89 6C 24 18 48 89 74 24 20 57", nullptr, "direct hit", "Direct hit"},
    // call ServerTarget inside the server's basic attack (return 0x42FFAA)
    {"AttackTargetCall1", 0x42FFA5, Kind::Code, "E8 ?? ?? ?? ?? 48 8B D8 48 85 C0 75 12 48 8B D6 49 8B CE", 0x42FFA5, 0, 0, 0, 0, "E8 ?? ?? ?? ?? 48 8B D8 48 85 C0", nullptr, "direct hit", "Direct hit"},
    // call ServerTarget inside the server's basic attack (return 0x43010A)
    {"AttackTargetCall2", 0x430105, Kind::Code, "E8 ?? ?? ?? ?? 48 85 C0 74 69 45 33 C9 C6 44 24 20 01 4C 8B C0", 0x430105, 0, 0, 0, 0, "E8 ?? ?? ?? ?? 48 85 C0 74 69", nullptr, "direct hit", "Direct hit"},
    // the server's gate for a new mode out of an attack (game, unit, mode, target, flag), hooked: lets the stick's walk in after the blow
    {"PlrModeGate", 0x42D840, Kind::Code, "48 89 5C 24 08 48 89 6C 24 10 48 89 74 24 18 57 41 54 41 55 41 56 41 57 48 83 EC 30 48 8B F2 48 8B F9", 0x42D840, 0, 0, 0, 0, "48 89 5C 24 08 48 89 6C 24 10 48 89 74 24 18", nullptr, "move while attacking", "Direct hit"},
    // the server's frame trigger of a player's mode (game, unit, code, arg), hooked: notes the attack's action frame
    {"PlrFrameTrigger", 0x42A940, Kind::Code, "48 89 5C 24 08 48 89 6C 24 10 48 89 74 24 18 48 89 7C 24 20 41 56 48 83 EC 20 48 8B F9 41 8B F1 48 8B CA", 0x42A940, 0, 0, 0, 0, "48 89 5C 24 08 48 89 6C 24 10 48 89 74 24 18", nullptr, "move while attacking", "Direct hit"},
    // the frame of a unit's next event of a type (game, unit, type, 0), called: the attack's end (event 1)
    {"UnitEventFrame", 0x48B230, Kind::Code, "48 89 5C 24 10 48 89 6C 24 18 57 41 56 41 57 48 83 EC 30 48 8B CA 41 8B E9", 0x48B230, 0, 0, 0, 0, "48 89 5C 24 10 48 89 6C 24 18 57 41 56 41 57", nullptr, "move while attacking", "Direct hit"},
    // the controller's per-player update (manager, player, dt), hooked: sends the walk while the attack's rest plays
    {"CtrlPlayerUpdate", 0x14C540, Kind::Code, "48 8B C4 55 53 56 41 54 48 8D 68 A8 48 81 EC 38 01 00 00 48 89 78 20", 0x14C540, 0, 0, 0, 0, "48 8B C4 55 53 56 41 54 48 8D 68 A8 48 81 EC 38 01 00 00", nullptr, "move while attacking", "Direct hit"},
    // the stick's walk command (unit, dir, mag, run): command 0x42, called
    {"WalkDirection", 0xFEFE0, Kind::Code, "40 53 48 83 EC 20 48 8B D9 45 0F B6 C1 48 8B CA 0F 28 CA", 0xFEFE0, 0, 0, 0, 0, "40 53 48 83 EC 20 48 8B D9 45 0F B6 C1", nullptr, "move while attacking", "Direct hit"},
    // the command flags word (low byte Stand Still, high byte Run), called
    {"CmdFlags", 0x8AFD0, Kind::Code, "40 53 48 83 EC 20 33 C0 BB 01 00 00 00 83 3D ?? ?? ?? ?? 00 66 89 44 24 30", 0x8AFD0, 0, 0, 0, 0, "40 53 48 83 EC 20 33 C0 BB 01 00 00 00", nullptr, "move while attacking", "Direct hit"},
    // the server's gate for any new player mode (game, unit, mode, target, flag), hooked: a joined hero's next attack waits out its cut animation
    {"PlrModeAllowed", 0x42BFB0, Kind::Code, "48 89 5C 24 08 48 89 6C 24 10 48 89 74 24 18 48 89 7C 24 20 41 56 48 83 EC 30 8B 74 24 60 49 8B F9 41 8B D8", 0x42BFB0, 0, 0, 0, 0, "48 89 5C 24 08 48 89 6C 24 10 48 89 74 24 18", nullptr, "move while attacking", "Direct hit"},
    // a unit's weapon item (unit), the one the server's Attack takes - called: a hero's weapon kind on our server
    {"ServerUnitWeapon", 0x34B000, Kind::Code, "40 53 55 56 57 41 56 41 57 48 83 EC 38 48 8B F9 48 85 C9", 0x34B000, 0, 0, 0, 0, "40 53 55 56 57 41 56 41 57 48 83 EC 38", nullptr, "move while attacking", "Direct hit"},
    // u32 gnGameType: 0 = single player (the game's own IsSinglePlayer 0x8D4B0), 2 = GT_JOIN_MULTIPLAYER, ...
    {"ClientGameType", 0x2A233F4, Kind::Ref, "8B 05 ?? ?? ?? ?? 85 C0 74 08 83 C0 FB 83 F8 03 77 0A", 0x8CF2D, 0, 2, 6, 0, nullptr, nullptr, "move while attacking", "Direct hit"},
    // u32 geGameType: LAUNCH_SINGLE_PLAYER 0, LAUNCH_BNET_PLAYER 1, LAUNCH_TCPIP_PLAYER 2
    {"LaunchGameType", 0x32EF888, Kind::Ref, "F7 05 ?? ?? ?? ?? FD FF FF FF 74 14 48 8D 4C 24 48 C6 44 24 48 00", 0x5FF99C, 0, 2, 10, 0, nullptr, nullptr, "move while attacking", "Direct hit"},
    // the server's scheduler of a unit's frame events at a mode's start (game, unit): reads the AnimData record [unit+0x70], queues each event - hooked: an attack's blow on the first frame
    {"PlrFrameEvents", 0x491240, Kind::Code, "40 53 56 41 55 41 56 48 83 EC 78 44 8B B1 70 01 00 00 4C 8B E9", 0x491240, 0, 0, 0, 0, "40 53 56 41 55 41 56 48 83 EC 78 44 8B B1 70 01 00 00", nullptr, "quick blow", "Direct hit"},
    // index of the local player (a getter), called
    {"LocalIndex", 0x8B2D0, Kind::Ref, "E8 ?? ?? ?? ?? 3B F8 75 13 8B CF E8 ?? ?? ?? ?? 84 C0 74 08", 0x7B3A1, 0, 1, 5, 0, "8B 05 ?? ?? ?? ?? C3 CC", nullptr, "skill wheel", "Skill wheel"},
    // the client's player unit by index, called
    {"ClientPlayer", 0x9A480, Kind::Code, "48 89 5C 24 08 57 48 83 EC 20 83 F9 08 0F 83 ?? ?? ?? ?? 8B D9", 0x9A480, 0, 0, 0, 0, "48 89 5C 24 08 57 48 83 EC 20", nullptr, "skill wheel", "Skill wheel"},
    // the player's skill node by (id, owner), called
    {"SkillLookup", 0x33DCD0, Kind::Code, "48 89 5C 24 08 57 48 83 EC 20 41 8B D8 8B FA E8 ?? ?? ?? ?? 48 85 C0 75 20 48 8D 4C 24 48", 0x33DCD0, 0, 0, 0, 0, "48 89 5C 24 08 57 48 83 EC 20", nullptr, "skill wheel", "Skill wheel"},
    // the player has the skill node at a level above 0, called
    {"SkillPositive", 0x33A660, Kind::Code, "40 53 48 83 EC 20 48 8B D9 48 85 D2 74 18 48 85 C9 75 1B", 0x33A660, 0, 0, 0, 0, "40 53 48 83 EC 20 48 8B D9", nullptr, "skill wheel", "Skill wheel"},
    // skill node: row at +0 (id at row + 0), owner at +0x4C, next at +8
    {"SkillNodeLayout", 0x33DD09, Kind::Code, "48 8B 00 48 85 C0 74 18 48 8B 08 0F BF 11 3B D7 75 05", 0x33DD09, 0, 0, 0, 0, "48 8B 00 48 85 C0 74 18", nullptr, "skill wheel", "Skill wheel"},
    // mov rax, [player + 0x100]: the head of the player's skill list
    {"SkillListHead", 0x34B70E, Kind::Code, "48 83 C4 20 5B C3 48 8B 81 00 01 00 00 48 83 C4 20 5B", 0x34B708, 6, 0, 0, 0, "48 8B 81 00 01 00 00 48 83 C4 20", nullptr, "skill wheel", "Skill wheel"},
    // a unit's left skill node (unit): [unit + 0x100] then the skill list's left one, called read-only
    {"UnitLeftSkill", 0x34A540, Kind::Ref, "E8 ?? ?? ?? ?? 41 B8 CE 08 00 00 EB 18 45 33 ED EB AE", 0x149708, 0, 1, 5, 0, "40 53 48 83 EC 20 48 8B D9", nullptr, "Direct hit as a joined player", "Skill wheel"},
    // a unit's right skill node (unit): as UnitLeftSkill, the skill list's right one, called read-only
    {"UnitRightSkill", 0x34B400, Kind::Ref, "E8 ?? ?? ?? ?? 48 3B C6 75 13 41 B9 FF FF FF FF 45 33 C0", 0x475F7C, 0, 1, 5, 0, "40 53 48 83 EC 20 48 8B D9", nullptr, "flat spells into the crosshair", "Skill wheel"},
    // cmp dword [node + 0x4C], -1 ... mov esi, [node + 0x40]: a skill node's owner and level
    {"SkillPositiveLevel", 0x33A68E, Kind::Code, "83 7A 4C FF 48 89 74 24 30 8B 72 40 48 89 7C 24 40 75 0A", 0x33A68E, 0, 0, 0, 0, "83 7A 4C FF 48 89 74 24 30", nullptr, "skill wheel", "Skill wheel"},
    // movzx eax, byte [row + 0x27]: the Skills row's left-hand flag byte
    {"SkillLeftFlag", 0x2389C0, Kind::Code, "0F B6 40 27 84 05 ?? ?? ?? ?? 40 0F 95 C6 48 8B 5C 24 38 40 0F B6 C6", 0x2389C0, 0, 0, 0, 0, "0F B6 40 27 84 05 ?? ?? ?? ??", nullptr, "assign skills from the wheel", "Skill wheel"},
    // the skill-select button's setter (slot, left, skill, owner), called
    {"AssignSkill", 0x1185C0, Kind::Code, "40 53 55 56 57 41 56 41 57 48 83 EC 78 48 8B 05 ?? ?? ?? ?? 48 33 C4 48 89 44 24 68 48 63 F1 41 8B D9", 0x1185C0, 0, 0, 0, 0, "40 53 55 56 57 41 56 41 57", nullptr, "assign skills from the wheel", "Skill wheel"},
    // clears a controller slot's skill, called
    {"ClearSkill", 0x118B40, Kind::Code, "40 57 48 83 EC 30 48 63 F9 83 FF 0F 76 14 48 8D 4C 24 40 C6 44 24 40 00", 0x118B40, 0, 0, 0, 0, "40 57 48 83 EC 30 48 63 F9", nullptr, "assign skills from the wheel", "Skill wheel"},
    // u32 the game's run / walk switch (Always run): its key command 0x23 flips it, read-only here
    {"RunLock", 0x2A2375C, Kind::Ref, "83 3D ?? ?? ?? ?? 00 88 44 24 31 74 15 E8 ?? ?? ?? ?? 84 C0", 0x8AFF1, 0, 2, 7, 0, nullptr, nullptr, "RUN / WALK shows its state", "Skill wheel"},
    // the unit's stat (unit, stat id, layer) - a jump thunk: life is 6, its maximum 7, mana 8, its maximum 9, in 1/256, called read-only
    {"Stat", 0x2F5020, Kind::Code, "FF 25 ?? ?? ?? ?? 90 90 90 90 48 89 74 24 20 57 48 83 EC 20 41 0F B7 E8 8B FA 48 8B D9", 0x2F5020, 0, 0, 0, 0, "FF 25 ?? ?? ?? ?? 90 90 90 90", nullptr, "low life vignette, life and mana on the hand", "Low life, hand vitals"},
    // the opacity animator's target setter (component, alpha, seconds), hooked
    {"FadeTarget", 0xEEA920, Kind::Code, "F3 0F 10 19 0F 2E CB 7A 02 74 2E F3 0F 10 41 10 0F 2E C1", 0xEEA920, 0, 0, 0, 0, "F3 0F 10 19 0F 2E CB 7A 02 74 2E F3 0F 10 41 10", nullptr, "roofs kept in first person", "Roofs, hanging props"},
    // FadeTargetComponent's hide branch: alpha 0, then call FadeTarget (returns at +14)
    {"RoofHideCall", 0xF5220D, Kind::Code, "0F 28 D6 0F 57 C9 48 8B CD E8 ?? ?? ?? ?? 45 32 FF 48 83 C3 78", 0xF5220D, 0, 0, 0, 0, "0F 28 D6 0F 57 C9 48 8B CD E8 ?? ?? ?? ?? 45 32 FF", nullptr, "roofs kept in first person", "Roofs, hanging props"},
    // the partial ragdoll's motion preparation (self, transform, settings, dt), hooked
    {"PropPrepare", 0x994C00, Kind::Code, "48 8B C4 55 56 41 55 48 8D A8 E8 FC FF FF 48 81 EC 00 04 00 00 0F 29 78 98", 0x994C00, 0, 0, 0, 0, "48 8B C4 55 56 41 55 48 8D A8 E8 FC FF FF", nullptr, "hanging props once a pair", "Roofs, hanging props"},
    // the partial ragdoll's simulation (self, dt), hooked
    {"PropSimulate", 0x998B60, Kind::Code, "40 53 48 83 EC 40 0F 29 74 24 30 0F 57 C0 0F 28 F1 48 8B D9", 0x998B60, 0, 0, 0, 0, "40 53 48 83 EC 40 0F 29 74 24 30 0F 57 C0 0F 28 F1", nullptr, "hanging props once a pair", "Roofs, hanging props"},
    // the partial ragdoll Step's calls of Prepare (returns at +5) and Simulate (returns at +17)
    {"PropStepCalls", 0x8290A9, Kind::Code, "E8 ?? ?? ?? ?? 48 8B 4E 48 0F 28 CE E8 ?? ?? ?? ?? 48 8B 4E 48 4C 8D 86 80 00 00 00", 0x8290A9, 0, 0, 0, 0, "E8 ?? ?? ?? ?? 48 8B 4E 48 0F 28 CE E8 ?? ?? ?? ?? 48 8B 4E 48", nullptr, "hanging props once a pair", "Roofs, hanging props"},
    // a model material's builder (model, file, mesh, Granny material, flags, pass), hooked
    {"RoofMaterialBuild", 0xF99C40, Kind::Code, "48 89 5C 24 08 48 89 6C 24 10 48 89 74 24 18 57 41 56 41 57 48 83 EC 40 49 8B F9 49 8B F0", 0xF99C40, 0, 0, 0, 0, "48 89 5C 24 08 48 89 6C 24 10 48 89 74 24 18 57 41 56 41 57 48 83 EC 40", nullptr, "roof undersides", "Roofs, hanging props"},
    // Granny's member lookup by name (type, object, name, out: definition, value), hooked
    {"GrannyFindMember", 0x16153A0, Kind::Code, "48 89 5C 24 08 48 89 6C 24 10 48 89 74 24 18 57 48 83 EC 40 49 8B D9 49 8B F8 48 8B F2 48 8B E9 E8 ?? ?? ?? ?? 84 C0 75 42 48 8D 4C 24 30 E8 ?? ?? ?? ?? 4C 8B 54 24 30 4D 85 D2 74 2E 48 8B 44 24 38 4C 8D 05 ?? ?? ?? ?? 48 89 44 24 28 BA 43 00 00 00 48 8D 05 ?? ?? ?? ?? 41 B9 66 18 00 00", 0x16153A0, 0, 0, 0, 0, "48 89 5C 24 08 48 89 6C 24 10 48 89 74 24 18 57 48 83 EC 40", nullptr, "roof undersides", "Roofs, hanging props"},
    // a model's materials built: the six arguments, then the call of RoofMaterialBuild
    {"RoofMatBuildCall", 0xFA17A8, Kind::Code, "4C 8B CF 89 44 24 28 41 8B 04 24 89 44 24 20 E8 ?? ?? ?? ?? 48 89 44 24 30", 0xFA17A8, 0, 0, 0, 0, "4C 8B CF 89 44 24 28 41 8B 04 24 89 44 24 20 E8 ?? ?? ?? ??", nullptr, "roof undersides", "Roofs, hanging props"},
    // the builder asks the material for a member (IsDoubleSided) and reads its byte
    {"RoofMatFlagCall", 0xF9AEDA, Kind::Code, "49 8B 56 24 4C 8D 8D F0 03 00 00 49 8B 4E 1C 4C 8D 05 ?? ?? ?? ?? 40 88 74 24 45 E8 ?? ?? ?? ?? 84 C0 74 10 48 8B 85 F8 03 00 00 0F B6 00 88 44 24 42", 0xF9AEDA, 0, 0, 0, 0, "49 8B 56 24 4C 8D 8D F0 03 00 00 49 8B 4E 1C 4C 8D 05 ?? ?? ?? ?? 40 88 74 24 45 E8 ?? ?? ?? ?? 84 C0 74 10 48 8B 85 F8 03 00 00 0F B6 00", nullptr, "roof undersides", "Roofs, hanging props"},
    // the lookup hands back (definition, value) as pointers
    {"GrannyFindResult", 0x16317C3, Kind::Code, "48 85 FF 74 07 48 89 1F 48 89 77 08 B0 01 EB DB", 0x16317C3, 0, 0, 0, 0, "48 85 FF 74 07 48 89 1F 48 89 77 08 B0 01", nullptr, "roof undersides", "Roofs, hanging props"},
    // a model's draw calls for one pass (.., entity, transform, model, .., pass: 1 the shadow passes, 0 the others), hooked
    {"ModelDrawCollect", 0xEDB450, Kind::Code, "44 89 4C 24 20 48 89 54 24 10 55 53 56 41 54 41 56 48 8D AC 24 40 FE FF FF", 0xEDB450, 0, 0, 0, 0, "44 89 4C 24 20 48 89 54 24 10 55 53 56 41 54", nullptr, "the head's shadow in first person", "The head's shadow"},
    // Granny's BuildIndexedCompositeBufferTransposed thunk (skeleton, world pose, indices, count, out): a mesh's skinning matrices, hooked
    {"GrannyCompositeT", 0x1614DA0, Kind::Code, "48 89 5C 24 08 48 89 6C 24 10 48 89 74 24 18 57 48 83 EC 40 41 8B D9 49 8B F8 48 8B F2 48 8B E9 E8 ?? ?? ?? ?? 84 C0 75 42 48 8D 4C 24 30 E8 ?? ?? ?? ?? 4C 8B 54 24 30 4D 85 D2 74 2E 48 8B 44 24 38 4C 8D 05 ?? ?? ?? ?? 48 89 44 24 28 BA 43 00 00 00 48 8D 05 ?? ?? ?? ?? 41 B9 95 4A 00 00", 0x1614DA0, 0, 0, 0, 0, "48 89 5C 24 08 48 89 6C 24 10 48 89 74 24 18 57", nullptr, "the head's shadow in first person", "The head's shadow"},
    // an entity's bone attachment (registry, entity): +0 the bone, +0xC8 the SkeletonInstance it hangs on, called
    {"AttachmentOf", 0xDF5A80, Kind::Ref, "E8 ?? ?? ?? ?? 4C 8B F0 48 85 C0 0F 84 ?? ?? ?? ?? 48 8B 98 D0 00 00 00 33 F6", 0xE3B406, 0, 1, 5, 0, "48 89 5C 24 08 48 89 74 24 18", nullptr, "the head's shadow in first person", "The head's shadow"},
    // the chat line's command parser (text, text, 0, 0): /fps ... /players N ... /nopickup, called with "/players N"
    {"ChatCommands", 0x188700, Kind::Code, "40 55 53 56 57 48 8D AC 24 D8 F8 FF FF 48 81 EC 28 08 00 00 48 8B 05 ?? ?? ?? ??", 0x188700, 0, 0, 0, 0, "40 55 53 56 57 48 8D AC 24 D8 F8 FF FF 48 81 EC 28 08 00 00", nullptr, "Players in the headset", "Players in the headset"},
    // the game's Offline Difficulty Scaling setting (1 - 8, Settings.json; /players N writes it): the object, its value at +0xC, called read-only
    {"PlayersSetting", 0xE19E0, Kind::Code, "48 83 EC 58 65 48 8B 04 25 58 00 00 00 8B 0D ?? ?? ?? ?? 41 B8 6C 12 00 00 48 8B 14 C8 41 8B 04 10 39 05 ?? ?? ?? ?? 7F 39 BA 01 00 00 00", 0xE19E0, 0, 0, 0, 0, "48 83 EC 58 65 48 8B 04 25 58 00 00 00 8B 0D ?? ?? ?? ??", nullptr, "Players in the headset", "Players in the headset"},
    // the game's mode (0 offline; /players is taken in 0, 5 and 7 only), called read-only
    {"GameMode", 0x8AF90, Kind::Ref, "E8 ?? ?? ?? ?? 85 C0 8B DD 0F 95 C3 66 81 C3 91 0E EB 2A", 0x16B92E, 0, 1, 5, 0, "8B 05 ?? ?? ?? ?? C3 CC", nullptr, "Players in the headset", "Players in the headset"},
    // the server's monster mode event (unit, mode, event 0x30): mode, unit, the rest cleared, called
    {"MonModeEvent", 0x4471E0, Kind::Code, "48 89 5C 24 20 55 56 57 48 83 EC 20 49 8B F8 8B EA 48 8B F1", 0x4471E0, 0, 0, 0, 0, "48 89 5C 24 20 55 56 57 48 83 EC 20 49 8B F8 8B EA", nullptr, "grab moves the unit", "Grab moves the unit"},
    // the server's monster mode change (game, event, 1): the target point into the path, the mode's own start (13: the knockback), called
    {"MonModeSet", 0x4475C0, Kind::Code, "40 53 55 56 41 55 48 83 EC 38 48 8B 5A 08 48 8B E9 48 8B CB", 0x4475C0, 0, 0, 0, 0, "40 53 55 56 41 55 48 83 EC 38 48 8B 5A 08 48 8B E9", nullptr, "grab moves the unit", "Grab moves the unit"},
    // the party roster's entry of a unit id (id) - its first instruction names the roster, called (the panel's handler does)
    {"PartyEntry", 0x136200, Kind::Code, "48 8B 15 ?? ?? ?? ?? 83 F9 FF 74 2E 48 85 D2 74 29 39 4A 48 74 20 48 8B 42 78 48 85 C0 74 0E 90 39 08 74 12 48 8B 40 08 48 85 C0 75 F3 48 8B 92 48 01 00 00 EB D6 48 8B C2 C3", 0x136200, 0, 0, 0, 0, "48 8B 15 ?? ?? ?? ?? 83 F9 FF 74 2E 48 85 D2", nullptr, "Party in the headset", "Party in the headset"},
    // the Party panel's ProcessInviteButton (entry): invite / accept / cancel by the entry's state, called
    {"PartyInvite", 0x136CB0, Kind::Code, "48 85 C9 0F 84 ?? ?? ?? ?? 48 89 5C 24 10 48 89 7C 24 18 55", 0x136CB0, 0, 0, 0, 0, "48 85 C9 0F 84 ?? ?? ?? ?? 48 89 5C 24 10", nullptr, "Party in the headset", "Party in the headset"},
    // the Party panel's LeaveParty (), called
    {"PartyLeave", 0x1367E0, Kind::Code, "48 83 EC 28 E8 ?? ?? ?? ?? B9 07 00 00 00 8B 50 48 48 83 C4 28", 0x1367E0, 0, 0, 0, 0, "48 83 EC 28 E8 ?? ?? ?? ?? B9 07 00 00 00", nullptr, "Party in the headset", "Party in the headset"},
    // the RepairAllConfirmation window's Yes (how), hooked
    {"RepairAllYes", 0x111070, Kind::Code, "40 53 48 83 EC 20 0F B6 D9 48 8B 0D ?? ?? ?? ?? E8 ?? ?? ?? ??", 0x111070, 0, 0, 0, 0, "40 53 48 83 EC 20 0F B6 D9", nullptr, "no crash at the vendor's repair all", "Vendor's windows"},
    // the RepairAllConfirmation window's No (how), called
    {"RepairAllNo", 0x110740, Kind::Code, "48 89 5C 24 18 55 48 8D AC 24 E0 FD FF FF 48 81 EC 20 03 00 00 48 8B 05 ?? ?? ?? ?? 48 33 C4 48 89 85 10 02 00 00 0F B6 D9 48 8B 0D ?? ?? ?? ??", 0x110740, 0, 0, 0, 0, "48 89 5C 24 18 55 48 8D AC 24 E0 FD FF FF 48 81 EC 20 03 00 00", nullptr, "no crash at the vendor's repair all", "Vendor's windows"},
    // int32: the vendor panel's pending deal (1 buy, 2 sell, 3 repair), read only
    {"PendingDealKind", 0x2A48768, Kind::Ref, "83 3D ?? ?? ?? ?? 05 48 C7 05 ?? ?? ?? ?? 00 00 00 00 75 0D", 0x110775, 0, 2, 7, 0, nullptr, nullptr, "no crash at the vendor's repair all", "Vendor's windows"},
    // the server's start of a mode by direction (game, unit, mode, dir, mag, x, y): command 0x42, hooked - a walk in an attack sets the path, the mode kept
    {"ModeByDir", 0x42CED0, Kind::Code, "48 89 5C 24 08 48 89 6C 24 10 48 89 74 24 18 48 89 7C 24 20 41 56 48 83 EC 40 48 63 42 0C 49 8B E9", 0x42CED0, 0, 0, 0, 0, "48 89 5C 24 08 48 89 6C 24 10 48 89 74 24 18", nullptr, "the swing does not stop the hero", "The swing does not stop the hero"},
    // the server's point of a direction (unit, packed x y, dir, out vector, out point): true = a straight path, called
    {"PointOfDir", 0x3ACC60, Kind::Code, "48 89 5C 24 18 48 89 6C 24 20 89 54 24 10 56 57 41 54 41 56", 0x3ACC60, 0, 0, 0, 0, "48 89 5C 24 18 48 89 6C 24 20", nullptr, "the swing does not stop the hero", "The swing does not stop the hero"},
    // the server's step of a unit's path (game, unit), called
    {"ServerPathStep", 0x491AC0, Kind::Ref, "48 8B CF E8 ?? ?? ?? ?? 83 F8 02 75 1B 48 8B D3 48 8B CF", 0x445D6B, 3, 1, 5, 0, "48 89 5C 24 10 48 89 74 24 18", nullptr, "the swing does not stop the hero", "The swing does not stop the hero"},
    // a unit's timed event (game, unit, 0, frame, code, 0, 0), called: our own code a frame steps the path
    {"UnitSetEvent", 0x48B720, Kind::Code, "48 83 EC 48 8B 84 24 80 00 00 00 89 44 24 38 8B 44 24 78 89 44 24 30", 0x48B720, 0, 0, 0, 0, "48 83 EC 48 8B 84 24 80 00 00 00", nullptr, "the swing does not stop the hero", "The swing does not stop the hero"},
    // a unit's target unit (unit, target) on its path, called
    {"UnitSetTarget", 0x34E0C0, Kind::Ref, "48 8B D3 48 8B CF E8 ?? ?? ?? ?? 48 8B C3 EB D0", 0xF320A, 6, 1, 5, 0, "48 89 5C 24 10 57 48 83 EC 20", nullptr, "the swing does not stop the hero", "The swing does not stop the hero"},
    // the server's client of a player unit (unit), called
    {"ClientOfUnit", 0x48FDE0, Kind::Code, "40 53 48 83 EC 20 48 8B D9 48 85 C9 74 1E E8 ?? ?? ?? ?? 85 C0 75 15", 0x48FDE0, 0, 0, 0, 0, "40 53 48 83 EC 20 48 8B D9", nullptr, "the swing does not stop the hero", "The swing does not stop the hero"},
    // the server's reassign of a unit to a client (client, unit, x, y, 0, 0), called: the others see a hero walking in his attack
    {"Reassign", 0x486B20, Kind::Code, "48 85 C9 0F 84 ?? ?? ?? ?? 48 89 6C 24 10 48 89 74 24 18 48 89 7C 24 20 41 56 48 83 EC 40 41 0F B7 E9", 0x486B20, 0, 0, 0, 0, "48 85 C9 0F 84 ?? ?? ?? ??", nullptr, "the swing does not stop the hero", "The swing does not stop the hero"},
    // the client's prediction of a command (type, unit, data, flag), hooked: a walk (0x1E) in an attack sets the path alone
    {"PredictCmd", 0xFF010, Kind::Code, "44 89 4C 24 20 89 4C 24 08 53 55 56 57 41 54 41 56 41 57", 0xFF010, 0, 0, 0, 0, "44 89 4C 24 20 89 4C 24 08 53 55 56 57 41 54", nullptr, "the swing does not stop the hero", "The swing does not stop the hero"},
    // the client's busy test before any command (unit), hooked: our walk passes a skill that cannot be interrupted (Zeal, Fury)
    {"CmdBusy", 0xFFAC0, Kind::Code, "40 57 48 83 EC 20 48 8B F9 48 85 C9 74 09 E8 ?? ?? ?? ?? 85 C0", 0xFFAC0, 0, 0, 0, 0, "40 57 48 83 EC 20 48 8B F9 48 85 C9", nullptr, "moving during Zeal and Fury", "The swing does not stop the hero"},
    // a packed walk direction decoded (packed, out vector, out mag, out run), called
    {"DecodeDir", 0x3B2F20, Kind::Code, "48 8B C4 48 89 58 10 48 89 68 18 66 89 48 08 56 57", 0x3B2F20, 0, 0, 0, 0, "48 8B C4 48 89 58 10 48 89 68 18", nullptr, "the swing does not stop the hero", "The swing does not stop the hero"},
    // the client's step of a unit's path (unit, 1), called
    {"ClientPathStep", 0xF9A00, Kind::Code, "40 55 57 48 83 EC 28 48 89 74 24 20 0F B6 EA 48 8B F9 48 85 C9", 0xF9A00, 0, 0, 0, 0, "40 55 57 48 83 EC 28 48 89 74 24 20", nullptr, "the swing does not stop the hero", "The swing does not stop the hero"},
    // the client's unit after its path stepped (unit), called
    {"ClientAfterStep", 0x100AE0, Kind::Ref, "E8 ?? ?? ?? ?? 48 8B CE E8 ?? ?? ?? ?? 8B 56 0C 8B C2 41 BE 01 00 00 00", 0xFFCAD, 0, 1, 5, 0, "48 89 5C 24 10 48 89 6C 24 18", nullptr, "the swing does not stop the hero", "The swing does not stop the hero"},
    // a unit's path flag (unit), the path's make argument, called
    {"UnitPathFlag", 0x34F8D0, Kind::Ref, "E8 ?? ?? ?? ?? 85 C0 75 12 0F B6 85 87 00 00 00 FE C8", 0x1A402C, 0, 1, 5, 0, "48 83 EC 28 48 85 C9 75 1A", nullptr, "the swing does not stop the hero", "The swing does not stop the hero"},
    // a path's x in 16.16 (path), called
    {"PathX", 0x2EF880, Kind::Ref, "E9 ?? ?? ?? ?? 48 8B 43 38 8B 40 10 C1 E0 10 48 83 C4 20 5B", 0x349DCB, 0, 1, 5, 0, "8B 01 C3 CC CC CC CC CC", nullptr, "the swing does not stop the hero", "The swing does not stop the hero"},
    // a path's y in 16.16 (path), called
    {"PathY", 0x3419F0, Kind::Ref, "E8 ?? ?? ?? ?? 66 0F 6E D0 0F 5B D2 F3 41 0F 59 D0 EB 6F", 0x92725, 0, 1, 5, 0, "8B 41 04 C3 CC CC CC CC", nullptr, "the swing does not stop the hero", "The swing does not stop the hero"},
    // a unit's path (unit), called
    {"UnitPath", 0x34AE80, Kind::Ref, "E8 ?? ?? ?? ?? 4C 8B C8 40 88 6C 24 20 44 8B C6 41 8B D6", 0xFC0F0, 0, 1, 5, 0, "40 53 48 83 EC 20 48 8B D9", nullptr, "the swing does not stop the hero", "The swing does not stop the hero"},
    // a path's target point (path, x, y) - clears its target unit, called
    {"PathSetTarget", 0x342A50, Kind::Code, "48 85 C9 74 11 66 89 51 10 66 44 89 41 12 48 C7 41 70 00 00 00 00 C3", 0x342A50, 0, 0, 0, 0, "48 85 C9 74 11 66 89 51 10", nullptr, "the swing does not stop the hero", "The swing does not stop the hero"},
    // a path's type (path, type): 0x11 by vector, 7 by search, called
    {"PathSetType", 0x342A70, Kind::Code, "48 63 C2 4C 8D 15 ?? ?? ?? ?? 4C 8D 0C 85 00 00 00 00 47 8B 84 11 C0 02 D0 01", 0x342A70, 0, 0, 0, 0, "48 63 C2 4C 8D 15 ?? ?? ?? ??", nullptr, "the swing does not stop the hero", "The swing does not stop the hero"},
    // a path's direction vector (path, vector, mag), called
    {"PathSetVector", 0x342750, Kind::Code, "48 89 5C 24 10 57 48 83 EC 30 0F 29 74 24 20 0F 28 F2 48 8B FA 48 8B D9", 0x342750, 0, 0, 0, 0, "48 89 5C 24 10 57 48 83 EC 30", nullptr, "the swing does not stop the hero", "The swing does not stop the hero"},
    // a path's velocity (path, velocity, name, 0), called
    {"PathSetVelocity", 0x342AE0, Kind::Code, "48 85 C9 74 55 48 89 5C 24 08 57 48 83 EC 20 48 8B D9 8B FA", 0x342AE0, 0, 0, 0, 0, "48 85 C9 74 55 48 89 5C 24 08", nullptr, "the swing does not stop the hero", "The swing does not stop the hero"},
    // a path's points made (path, unit, arg, 1), called
    {"PathMake", 0x340E70, Kind::Code, "48 89 5C 24 08 48 89 74 24 10 48 89 7C 24 18 55 41 54 41 55 41 56 41 57 48 8B EC 48 83 EC 70 45 8B E1 45 8B F8", 0x340E70, 0, 0, 0, 0, "48 89 5C 24 08 48 89 74 24 10", nullptr, "the swing does not stop the hero", "The swing does not stop the hero"},
    // a unit's used skill (unit), called read-only
    {"UsedSkill", 0x34BA40, Kind::Ref, "E8 ?? ?? ?? ?? 48 8B D8 48 85 F6 74 4A 48 85 C0 74 18", 0x98CBB, 0, 1, 5, 0, "40 53 48 83 EC 20 48 8B D9", nullptr, "the swing does not stop the hero", "The swing does not stop the hero"},
    // a skill's flags (skill): 1 its own path, 0x1000 Charge, called read-only
    {"SkillFlags", 0x33CC00, Kind::Ref, "E8 ?? ?? ?? ?? 41 BE 01 00 00 00 8B F0 41 84 C6 74 2F", 0x1A7B79, 0, 1, 5, 0, "48 85 C9 74 04 8B 41 14", nullptr, "the swing does not stop the hero", "The swing does not stop the hero"},
};

}   // namespace d2rsig
