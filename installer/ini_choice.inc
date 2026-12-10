// D2R VR's d2r_vr.ini through an install, an update and a switch of the way to play. Included in [Code] by D2R_VR_Setup.iss and by
// installer\tests\mod_layout_test.iss. Needs mod_layout.inc (ModPlugins: the ini is the mod's), the host's PlatformValue(Param) and
// the ModVersion define; DecideIni runs on the Ready page, ApplyIni after the files are in.

// ---------------------------------------------------------------- d2r_vr.ini
//
// An update never wipes a tuned d2r_vr.ini. The defaults the last Setup put in
// (d2r_vr.default.ini) say whether the player changed anything: unchanged -> the
// new defaults go in silently; changed, or no defaults to compare with (before
// 0.138) -> asked: keep (the keys this version added go in with their defaults;
// vrcam reads a missing key as its default anyway) or take the new defaults.
// [mode] platform is the wizard's own choice and never counts as a change.

var
  IniTakeNew: Boolean;   // decided on the Ready page, done after the files are in
  IniChanged: Boolean;   // the player's file differs from the defaults the last Setup put in (or they cannot be compared)
  IniOldDeathRagdoll: String;   // [weight] death_ragdoll in the defaults the last Setup put in ('<none>': not there / no defaults)
  IniWasThere: Boolean;  // a d2r_vr.ini was there before this Setup (an update): the one-time moves of the author's settings only then

// A value as vrcam reads it: up to an inline ';' comment, trimmed.
function IniValue(S: String): String;
var
  P: Integer;
begin
  P := Pos(';', S);
  if P > 0 then S := Copy(S, 1, P - 1);
  Result := Trim(S);
end;

// The keys of an ini file in three parallel lists: section, key, value.
function ReadIniKeys(FileName: String; Secs, Keys, Vals: TStringList): Boolean;
var
  Lines: TArrayOfString;
  I, P: Integer;
  S, Sec: String;
begin
  Result := LoadStringsFromFile(FileName, Lines);
  if not Result then Exit;
  Sec := '';
  for I := 0 to GetArrayLength(Lines) - 1 do
  begin
    S := Trim(Lines[I]);
    if (S = '') or (S[1] = ';') or (S[1] = '#') then Continue;
    if (S[1] = '[') and (Pos(']', S) > 0) then
    begin
      Sec := Trim(Copy(S, 2, Pos(']', S) - 2));
      Continue;
    end;
    P := Pos('=', S);
    if P < 2 then Continue;
    Secs.Add(Sec);
    Keys.Add(Trim(Copy(S, 1, P - 1)));
    Vals.Add(IniValue(Copy(S, P + 1, Length(S))));
  end;
end;

// Kept settings still at a default that has changed since: a feature that came off in an earlier version and is on now goes on when the
// player's value is that old default (he never chose it). Serg 2026-11-03: death_ragdoll shipped 0 in 0.196 / 0.197, 1 since 0.198.
procedure TurnOnOldDefaults(Ini: String);
begin
  if (IniOldDeathRagdoll = '0') and (IniValue(GetIniString('weight', 'death_ragdoll', '<none>', Ini)) = '0') then
    SetIniString('weight', 'death_ragdoll', '1', Ini);
end;

// Kept settings with an unfinished test still on from an older version: the raw tests that ship off are turned off once, at the first
// update that has this. Its mark, [support] raw_tests_off_0201, is one of the shipped defaults: a first install has it from the start, an
// update adds it with the other new keys right after this (missing = not done yet). A test the player ticks again after that stays on.
// Serg 2026-11-04: denails75r's crashes came with world_contact, world_contact_hands and own_body on from an old install.
procedure TurnOffRawTest(Ini, Sec, Key: String);
begin
  if IniValue(GetIniString(Sec, Key, '<none>', Ini)) = '1' then
  begin
    SetIniString(Sec, Key, '0', Ini);
    Log('d2r_vr.ini: [' + Sec + '] ' + Key + ' was on from an older version - a test that ships off: off now');
  end;
end;

procedure TurnOffRawTests(Ini: String);
begin
  if GetIniString('support', 'raw_tests_off_0201', '<none>', Ini) <> '<none>' then Exit;
  TurnOffRawTest(Ini, 'weight', 'world_contact');
  TurnOffRawTest(Ini, 'weight', 'world_contact_hands');
  TurnOffRawTest(Ini, 'weight', 'own_body');
end;

// Kept settings from the ReShade days: since 0.203 D2R VR uses no ReShade (the plugin's own hooks and effect runtime only). Serg 2026-11-05: "those
// who had ReShade switch to the new way by themselves". Once, at the first update that has this (its mark [support] no_reshade_0203, one of the
// shipped defaults, comes in with the other new keys right after this - missing = not done yet): [render] no_reshade=0 becomes 1 (the plugin
// ignores it now; an older plugin put back for co-op goes the native way too), and [render] native_effects=0 becomes 1 - with ReShade gone, 0
// would leave no sky, fog or ceiling at all. The player's own dxgi.dll ReShade is not touched. A native_effects=0 chosen after that stays.
procedure MoveOffReShadeKey(Ini, Sec, Key, Why: String);
begin
  if IniValue(GetIniString(Sec, Key, '<none>', Ini)) = '0' then
  begin
    SetIniString(Sec, Key, '1', Ini);
    Log('d2r_vr.ini: [' + Sec + '] ' + Key + '=0 from an older version - ' + Why + ': 1 now');
  end;
end;

procedure MoveOffReShade(Ini: String);
begin
  if GetIniString('support', 'no_reshade_0203', '<none>', Ini) <> '<none>' then Exit;
  MoveOffReShadeKey(Ini, 'render', 'no_reshade', 'D2R VR uses no ReShade since 0.203');
  MoveOffReShadeKey(Ini, 'render', 'native_effects', 'without ReShade the sky, the fog and the ceiling are D2R VR''s own effect');
end;

// Kept settings from 0.203.2: quick blow is the default in 0.204. Serg 2026-11-05: "в принципе играется нормально с таким ударом, это хорошая
// замена директ хит давай поставим его галочкой ... по умолчанию"; Direct hit stays as the player has it ("директ хит должен по прежнему быть
// включен для двуручного меча и топоров": with quick blow on, By the rules is only a two-handed swing's further monsters). Once, at the first
// update that has this (its mark [support] quick_blow_0204, one of the shipped defaults, comes in with the other new keys right after this -
// missing = not done yet): [gameplay] quick_blow=0 (0.203.2's test default) becomes 1 (a missing key comes in as 1 anyway). A choice made after that stays.
procedure MoveToQuickBlow(Ini: String);
begin
  if GetIniString('support', 'quick_blow_0204', '<none>', Ini) <> '<none>' then Exit;
  if IniValue(GetIniString('gameplay', 'quick_blow', '<none>', Ini)) = '0' then
  begin
    SetIniString('gameplay', 'quick_blow', '1', Ini);
    Log('d2r_vr.ini: [gameplay] quick_blow=0 from an older version - on by default since 0.204: 1 now');
  end;
end;

// Kept settings from 0.203 - 0.205: the headset session ended at quit ([openxr] end_session_on_exit) shipped 0 there and 1 since 0.206 - the
// Virtual Desktop exit-crash fix acts only with it (Serg 2026-11-06: "вылет на вд тоже включи пусть люди тестят"). A kept ini keeps its 0, so
// 0.206 never reached the players who had it: crash batch 2026-11-07, rows 280 / 281 on 0.206.0 (and 282 / 284 on 0.205), one VD player, the
// same exit crash each time after Exit, end_session_on_exit=0 in all four. Once, at the first update that has this (its mark [support]
// exit_end_0206, one of the shipped defaults, comes in with the other new keys right after this - missing = not done yet): 0 becomes 1. A 0
// chosen after that stays.
procedure MoveToExitEnd(Ini: String);
begin
  if GetIniString('support', 'exit_end_0206', '<none>', Ini) <> '<none>' then Exit;
  if IniValue(GetIniString('openxr', 'end_session_on_exit', '<none>', Ini)) = '0' then
  begin
    SetIniString('openxr', 'end_session_on_exit', '1', Ini);
    Log('d2r_vr.ini: [openxr] end_session_on_exit=0 from an older version - on by default since 0.206 (the Virtual Desktop exit crash): 1 now');
  end;
end;

// Kept settings from 0.208 / 0.209.0: the monitor's one eye ([render] monitor_eye) and the hands over the Gestures tab ([openxr]
// hands_over_panels) are in every quality preset since 0.209.1 (Serg 2026-11-09: "на графике нормал по умолчанию должно быть включено
// monitor_eye=1 а так же при записи движений чтобы слой рук был поверх меню на всех режимах"); 0.208 / 0.209.0 shipped hands_over_panels=0. Once,
// at the first update that has this (its mark [support] monitor_hands_0209, one of the shipped defaults, comes in with the other new keys right
// after this - missing = not done yet): either at 0 becomes 1. A 0 chosen after that stays.
procedure MoveToMonitorEyeHands(Ini: String);
begin
  if GetIniString('support', 'monitor_hands_0209', '<none>', Ini) <> '<none>' then Exit;
  if IniValue(GetIniString('render', 'monitor_eye', '<none>', Ini)) = '0' then
  begin
    SetIniString('render', 'monitor_eye', '1', Ini);
    Log('d2r_vr.ini: [render] monitor_eye=0 from an older version - in every preset since 0.209.1: 1 now');
  end;
  if IniValue(GetIniString('openxr', 'hands_over_panels', '<none>', Ini)) = '0' then
  begin
    SetIniString('openxr', 'hands_over_panels', '1', Ini);
    Log('d2r_vr.ini: [openxr] hands_over_panels=0 from an older version - in every preset since 0.209.1: 1 now');
  end;
end;

// Kept settings at 0.208 - 0.209's Medium distance: the Medium preset's models' radius was 210, since the Draw distance slider came back it is
// 200 - the slider's stop 2, its default (Serg 2026-11-09: "по умолчанию поставим как сейчас 2", "комнаты 200 дистанция"). A kept ini at 210
// would read Custom in both the Quality preset and the slider though nothing was changed. Once, at the first update that has this (its mark
// [support] model_radius_200, one of the shipped defaults, comes in with the other new keys right after this - missing = not done yet):
// [render] model_radius=210 with rings=2 becomes 200 (the fog is full at 140 either way: nothing seen changes). Any other radius stays.
procedure MoveToRadius200(Ini: String);
begin
  if GetIniString('support', 'model_radius_200', '<none>', Ini) <> '<none>' then Exit;
  if (IniValue(GetIniString('render', 'model_radius', '<none>', Ini)) = '210') and (IniValue(GetIniString('render', 'rings', '<none>', Ini)) = '2') then
  begin
    SetIniString('render', 'model_radius', '200', Ini);
    Log('d2r_vr.ini: [render] model_radius=210 from an older version - the Medium preset''s distance is 200 since the Draw distance slider: 200 now');
  end;
end;

// Kept settings from before 0.209.10: [fog] game_fog_before_fx was 0 (shipped off, and with it "Native one pass" was skipped). Since then
// it ships on (Serg 2026-11-09, "С‚СѓРјР°РЅ РґРѕ СЌС„С„РµРєС‚РѕРІ": a torch's flame and smoke were wiped by the fog behind them). Once, at the first update
// that has this (its mark [support] fog_before_fx_0209, one of the shipped defaults, comes in with the other new keys right after this -
// missing = not done yet), a kept 0 becomes 1; a 0 set after that update stays.
procedure MoveToFogBeforeFx(Ini: String);
begin
  if GetIniString('support', 'fog_before_fx_0209', '<none>', Ini) <> '<none>' then Exit;
  if IniValue(GetIniString('fog', 'game_fog_before_fx', '<none>', Ini)) = '0' then
  begin
    SetIniString('fog', 'game_fog_before_fx', '1', Ini);
    Log('d2r_vr.ini: [fog] game_fog_before_fx=0 from an older version - the fog goes before smoke and fire since 0.209.10: 1 now');
  end;
end;

// Kept settings from before 0.209.8: the game's fog read the old fog's distances ([fog] start / end / caves / caves_start / caves_end /
// caves_strength, and [render] game_drawn_flat for the flat game); since then it has keys of its own (Serg 2026-11-09: "у каждого свои
// ползунки и свой блок"). Once, at the first update that has this (its mark [support] game_fog_keys_0209, one of the shipped defaults, comes in
// with the other new keys right after this - missing = not done yet), each game-fog key the ini does not have yet takes the shared one's
// value, so the fog stays as the player had it; the new keys of the shipped defaults (the Medium preset's) fill only what is still missing.
procedure MoveToGameFogKey(Ini, Sec, Key, FromSec, From: String);
var
  V: String;
begin
  if GetIniString(Sec, Key, '<none>', Ini) <> '<none>' then Exit;
  V := GetIniString(FromSec, From, '<none>', Ini);
  if V = '<none>' then Exit;
  SetIniString(Sec, Key, IniValue(V), Ini);
  Log('d2r_vr.ini: [' + Sec + '] ' + Key + '=' + IniValue(V) + ' from [' + FromSec + '] ' + From + ' - the game''s fog has its own keys since 0.209.8');
end;

procedure MoveToGameFogKeys(Ini: String);
begin
  if GetIniString('support', 'game_fog_keys_0209', '<none>', Ini) <> '<none>' then Exit;
  MoveToGameFogKey(Ini, 'fog', 'game_fog_start', 'fog', 'start');
  MoveToGameFogKey(Ini, 'fog', 'game_fog_end', 'fog', 'end');
  MoveToGameFogKey(Ini, 'fog', 'game_fog_caves', 'fog', 'caves');
  MoveToGameFogKey(Ini, 'fog', 'game_fog_caves_start', 'fog', 'caves_start');
  MoveToGameFogKey(Ini, 'fog', 'game_fog_caves_end', 'fog', 'caves_end');
  MoveToGameFogKey(Ini, 'fog', 'game_fog_caves_strength', 'fog', 'caves_strength');
  MoveToGameFogKey(Ini, 'fog', 'game_fog_flat', 'render', 'game_drawn_flat');
end;

// Kept settings from 0.209.7 / 0.209.8: [render] room_stitch (D2R VR Unleashed's room stitch, by Cal) came in at 0; since 0.209.9 it is on by
// default and floors_stay is gone (Serg 2026-11-09: "floors_stay отключи и удали", "оставляем код медведя включенным по умолчанию"). Once, at
// the first update that has this (its mark [support] room_stitch_on_0209, one of the shipped defaults, comes in with the other new keys right
// after this - missing = not done yet): room_stitch=0 becomes 1. A 0 chosen after that stays.
procedure MoveToRoomStitch(Ini: String);
begin
  if GetIniString('support', 'room_stitch_on_0209', '<none>', Ini) <> '<none>' then Exit;
  if IniValue(GetIniString('render', 'room_stitch', '<none>', Ini)) = '0' then
  begin
    SetIniString('render', 'room_stitch', '1', Ini);
    Log('d2r_vr.ini: [render] room_stitch=0 from an older version - on by default since 0.209.9: 1 now');
  end;
end;

// Kept settings from 0.208 - 0.213: Native one pass ([stereo] native_replay=1) was the default there; since 0.214 two passes are (Serg
// 2026-11-12: two passes by default, so that the game does not hang for people - one pass hung graphics cards inside the replayed right eye, the
// top crash of the week). A kept ini still at 1 would keep hanging. Once, at the first update that has this (its mark [support]
// two_passes_0214, one of the shipped defaults, comes in with the other new keys right after this - missing = not done yet): 1 becomes 0.
// One pass chosen again after that stays (for a processor too slow for two passes).
procedure MoveToTwoPasses(Ini: String);
begin
  if GetIniString('support', 'two_passes_0214', '<none>', Ini) <> '<none>' then Exit;
  if IniValue(GetIniString('stereo', 'native_replay', '<none>', Ini)) = '1' then
  begin
    SetIniString('stereo', 'native_replay', '0', Ini);
    Log('d2r_vr.ini: [stereo] native_replay=1 from an older version - Native two passes is the default since 0.214 (one pass hung graphics cards): 0 now');
  end;
end;

procedure DecideIni(Dir: String);
var
  Ini, Def, V: String;
  Secs, Keys, Vals: TStringList;
  I: Integer;
  Changed: Boolean;
begin
  IniTakeNew := False;
  IniChanged := False;
  IniOldDeathRagdoll := '<none>';
  Ini := ModPlugins(Dir) + 'd2r_vr.ini';
  Def := ModPlugins(Dir) + 'd2r_vr.default.ini';
  IniWasThere := FileExists(Ini);
  if not FileExists(Ini) then Exit;   // first install: the defaults go in as they are
  if FileExists(Def) then IniOldDeathRagdoll := IniValue(GetIniString('weight', 'death_ragdoll', '<none>', Def));   // (before the new defaults overwrite it)
  Changed := True;                     // no defaults from an earlier Setup: cannot tell
  if FileExists(Def) then
  begin
    Secs := TStringList.Create;
    Keys := TStringList.Create;
    Vals := TStringList.Create;
    try
      if ReadIniKeys(Def, Secs, Keys, Vals) then
      begin
        Changed := False;
        for I := 0 to Secs.Count - 1 do
        begin
          if (CompareText(Secs[I], 'mode') = 0) and (CompareText(Keys[I], 'platform') = 0) then Continue;
          V := GetIniString(Secs[I], Keys[I], '<none>', Ini);
          if (V <> '<none>') and (IniValue(V) <> Vals[I]) then
          begin
            Changed := True;
            Break;
          end;
        end;
      end;
    finally
      Secs.Free;
      Keys.Free;
      Vals.Free;
    end;
  end;
  IniChanged := Changed;
  if not Changed then
    IniTakeNew := True
  else
    IniTakeNew := SuppressibleMsgBox('You have changed D2R VR''s settings (d2r_vr.ini).' + #13#10#13#10 +
      'D2R VR {#ModVersion} comes with new default settings that turn its features on (weapon weight, hit by touch, the bow drawn with both hands, ' +
      'the life and mana on your wrists, the belt potions, native OpenXR...).' + #13#10#13#10 +
      'Yes - keep your settings. Only the settings that are new in this version are added; the features stay as your file has them (off, if it came from an older version).' + #13#10 +
      'No - take this version''s default settings: the features come on, and your changes are replaced (your old file is kept as d2r_vr.ini.before-{#ModVersion}).',
      mbConfirmation, MB_YESNO, IDYES) = IDNO;
end;

// Kept settings from before Weapon against the walls (Serg 2026-11-13: one choice Off / Ours / Bear's, [weight] wall_contact_mode, instead of the
// world_contact tick): an ini without wall_contact_mode that has world_contact=1 gets wall_contact_mode=1 (Ours) - before the new keys go in, which
// would add it as 0 and leave the tick unread. No mark: once the key is there this does nothing.
procedure MoveToWallContactMode(Ini: String);
begin
  if GetIniString('weight', 'wall_contact_mode', '<none>', Ini) <> '<none>' then Exit;
  if IniValue(GetIniString('weight', 'world_contact', '<none>', Ini)) = '1' then
  begin
    SetIniString('weight', 'wall_contact_mode', '1', Ini);
    Log('d2r_vr.ini: [weight] world_contact=1 from an older version - Weapon against the walls: Ours (wall_contact_mode=1)');
  end;
end;

// Kept settings from before 0.216 (Serg 2026-11-13, after the ini review releases/analysis/ini_diff_0216.md: "players get his settings"): the 40
// values he plays with become every player's once - a kept (tuned) d2r_vr.ini gets each of them at the first update that has this (its mark
// [support] serg_settings_0216, one of the shipped defaults, comes in with the other new keys right after this - missing = not done yet). Only
// these keys: the personal sections, the places (map_big_*, panel_grab_*), the sky radius, the window and render sizes, sun_shadows and
// hand_inventory_front are never touched. A value changed again after that stays.
procedure MoveKey0216(Sec, Key, Val, Ini: String);
var
  Was: String;
begin
  Was := GetIniString(Sec, Key, '<none>', Ini);
  if IniValue(Was) = Val then Exit;
  SetIniString(Sec, Key, Val, Ini);
  Log('d2r_vr.ini: [' + Sec + '] ' + Key + '=' + Was + ' -> ' + Val + ' (0.216: the settings the author plays with, once)');
end;

procedure MoveToSergSettings0216(Ini: String);
begin
  if not IniWasThere then Exit;   // a first install: the shipped defaults are these already
  if GetIniString('support', 'serg_settings_0216', '<none>', Ini) <> '<none>' then Exit;
  MoveKey0216('hud', 'swing_timer', '0', Ini);
  MoveKey0216('hud', 'map_click_big', '1', Ini);    // (0.217: on again - MoveToMapLaser0217)
  MoveKey0216('hud', 'map_stick_zoom', '1', Ini);
  MoveKey0216('hud', 'labels_own', '1', Ini);
  MoveKey0216('hud', 'npc_names_own', '1', Ini);
  MoveKey0216('hud', 'own_labels_drop_game', '1', Ini);
  MoveKey0216('hud', 'wrist_game_glow', '25', Ini);
  MoveKey0216('hud', 'wrist_game_glass', '0.1', Ini);
  MoveKey0216('hud', 'wrist_globe_in', '-0.06', Ini);
  MoveKey0216('hud', 'wrist_globe_scale', '1.46', Ini);
  MoveKey0216('render', 'ui_band_corner_icons', '1', Ini);
  MoveKey0216('render', 'shadows_once_a_pair', '1', Ini);
  MoveKey0216('render', 'foveated_strength', '3', Ini);
  MoveKey0216('render', 'monitor_eye_fit', '0', Ini);
  MoveKey0216('render', 'phantom_rects', '1', Ini);
  MoveKey0216('render', 'preset_game_options', '1', Ini);
  MoveKey0216('render', 'game_depth_fog', '1', Ini);
  MoveKey0216('render', 'game_fog_scan_safe', '0', Ini);
  MoveKey0216('table', 'full_width', '1', Ini);
  MoveKey0216('body', 'leap_camera_up_pct', '30', Ini);
  MoveKey0216('weight', 'leap_landing_scatter', '1', Ini);
  MoveKey0216('gameplay', 'leap_air_aim', '1', Ini);
  MoveKey0216('gameplay', 'move_during_skills', '1', Ini);
  MoveKey0216('gameplay', 'quick_blow_faster', '1', Ini);
  MoveKey0216('gameplay', 'flat_move_while_attacking', '2', Ini);
  MoveKey0216('gameplay', 'flat_attack_path', '1', Ini);
  MoveKey0216('gameplay', 'melee_touch_thrown', '0', Ini);
  MoveKey0216('hands', 'shoulder_draw_shield_stow', '1', Ini);
  MoveKey0216('ceiling', 'height_act1_barracks', '14.3', Ini);
  MoveKey0216('ceiling', 'relief_act1_barracks', '1', Ini);
  MoveKey0216('ceiling', 'height_act1_catacombs', '14.8', Ini);
  MoveKey0216('ceiling', 'relief_act1_catacombs', '1', Ini);
  MoveKey0216('autotune', 'enabled', '1', Ini);
  MoveKey0216('fog', 'game_fog_top_from_floor', '1', Ini);
  MoveKey0216('fog', 'caves', '0', Ini);
  MoveKey0216('fog', 'ease_in', '1', Ini);
  MoveKey0216('fog', 'game_fog_act1_dusk', '#050505', Ini);
  MoveKey0216('stereo', 'replay_fresh_slots', '1', Ini);
  MoveKey0216('mods', 'merge_data_mods', '0', Ini);
  MoveKey0216('fist', 'from_knuckle', '1', Ini);   // (new in 0.216: only a test build's 0 moves)
end;

// The map's laser back on (Serg 2026-11-14: "эти две должны быть включены"): 0.216 gave every kept ini map_click_big=0 and map_stick_zoom=0
// with the 40 settings above - the laser no longer pointed at the map in the hand, no click made it big, no stick zoom. Once, at the first
// update that has the mark [support] map_laser_0217 (one of the shipped defaults, in with the new keys right after this): both 1. Turned
// off again after that, they stay off.
procedure MoveToMapLaser0217(Ini: String);
var
  Was: String;
begin
  if not IniWasThere then Exit;   // a first install: the shipped defaults are 1 already
  if GetIniString('support', 'map_laser_0217', '<none>', Ini) <> '<none>' then Exit;
  Was := GetIniString('hud', 'map_click_big', '<none>', Ini);
  if IniValue(Was) <> '1' then
  begin
    SetIniString('hud', 'map_click_big', '1', Ini);
    Log('d2r_vr.ini: [hud] map_click_big=' + Was + ' -> 1 (0.217: the laser on the map in the hand, once)');
  end;
  Was := GetIniString('hud', 'map_stick_zoom', '<none>', Ini);
  if IniValue(Was) <> '1' then
  begin
    SetIniString('hud', 'map_stick_zoom', '1', Ini);
    Log('d2r_vr.ini: [hud] map_stick_zoom=' + Was + ' -> 1 (0.217: the laser on the map in the hand, once)');
  end;
end;

// The game's sky dome farther (Serg 2026-11-15: "1500"): it shipped at 1000 m from 0.200 to 0.217, 1500 m since 0.218. Once, at the first update
// that has the mark [support] sky_dome_1500_0218 (one of the shipped defaults, in with the new keys right after this): a kept 1000 becomes 1500.
// Any other radius is the player's own choice and stays; set back to 1000 after that, it stays.
procedure MoveToSkyDome1500(Ini: String);
var
  Was: String;
begin
  if not IniWasThere then Exit;   // a first install: the shipped default is 1500 already
  if GetIniString('support', 'sky_dome_1500_0218', '<none>', Ini) <> '<none>' then Exit;
  Was := IniValue(GetIniString('sky', 'game_sky_radius_m', '<none>', Ini));
  if (Was = '1000') or (Was = '1000.0') or (Was = '1000.00') then
  begin
    SetIniString('sky', 'game_sky_radius_m', '1500', Ini);
    Log('d2r_vr.ini: [sky] game_sky_radius_m=' + Was + ' -> 1500 (0.218: the game''s sky dome farther, once)');
  end;
end;

// The town portal's black oval back (Serg 2026-11-29: "верни черный круг посреди портала"): [render] portal_no_oval and [input] flat_portal_no_oval
// shipped 1 (the oval hidden) from 0.186 to 0.225, 0 since 0.226, with the ring put on the oval ([render] portal_ring_on_oval, [input]
// flat_portal_ring_on_oval - new keys, they come in on their own). Once, at the first update that has the mark [support] portal_oval_0226 (one of
// the shipped defaults, in with the new keys right after this): a kept 1 becomes 0. Set back to 1 after that, it stays.
procedure MoveToPortalOval0226(Ini: String);
begin
  if not IniWasThere then Exit;   // a first install: the shipped defaults are 0 already
  if GetIniString('support', 'portal_oval_0226', '<none>', Ini) <> '<none>' then Exit;
  if IniValue(GetIniString('render', 'portal_no_oval', '<none>', Ini)) = '1' then
  begin
    SetIniString('render', 'portal_no_oval', '0', Ini);
    Log('d2r_vr.ini: [render] portal_no_oval=1 -> 0 (0.226: the town portal''s black oval back, in its ring; once)');
  end;
  if IniValue(GetIniString('input', 'flat_portal_no_oval', '<none>', Ini)) = '1' then
  begin
    SetIniString('input', 'flat_portal_no_oval', '0', Ini);
    Log('d2r_vr.ini: [input] flat_portal_no_oval=1 -> 0 (0.226: the town portal''s black oval back, in its ring; once)');
  end;
end;

// The safe fog scan back on (crash batches 2026-11-29 / 12-01): [render] game_fog_scan_safe shipped 1 in 0.201 - 0.215 and 0 in 0.216 - 0.226
// (the author's own 0 went to every kept ini with MoveToSergSettings0216); with 0 the scan's caught reads of the game's memory took D2RLoader's two
// last-resort crash report slots in nearly every report. Once, at the first update that has the mark [support] fog_scan_safe_0227 (one of the
// shipped defaults, in with the new keys right after this): a kept 0 becomes 1. Set back to 0 after that, it stays.
procedure MoveToFogScanSafe0227(Ini: String);
begin
  if not IniWasThere then Exit;   // a first install: the shipped default is 1 already
  if GetIniString('support', 'fog_scan_safe_0227', '<none>', Ini) <> '<none>' then Exit;
  if IniValue(GetIniString('render', 'game_fog_scan_safe', '<none>', Ini)) = '0' then
  begin
    SetIniString('render', 'game_fog_scan_safe', '1', Ini);
    Log('d2r_vr.ini: [render] game_fog_scan_safe=0 -> 1 (0.227: the game''s fog found through copies of its memory - no caught reads in crash reports; once)');
  end;
end;

// Loot beams on for everyone (Serg 2026-12-04, 0.229: "Включить всем"): [hud] loot_beams shipped 0 in 0.228 (merged untested), 1 since 0.229 with
// the per-type tick boxes (loot_beams_by_type and its groups are new keys, they come in on their own). Once, at the first update that has the mark
// [support] loot_beams_0229 (one of the shipped defaults, in with the new keys right after this): a kept 0 becomes 1. Set back to 0 after that, it stays.
procedure MoveToLootBeams0229(Ini: String);
begin
  if not IniWasThere then Exit;   // a first install: the shipped default is 1 already
  if GetIniString('support', 'loot_beams_0229', '<none>', Ini) <> '<none>' then Exit;
  if IniValue(GetIniString('hud', 'loot_beams', '<none>', Ini)) = '0' then
  begin
    SetIniString('hud', 'loot_beams', '1', Ini);
    Log('d2r_vr.ini: [hud] loot_beams=0 -> 1 (0.229: a pillar of light over the loot, on for everyone; once)');
  end;
end;

// Walking into a portal, stairs or a cave no longer enters it by default (Serg 2026-12-07, 0.230: "отключить по умолчанию вход в телепорт
// автоматически, оставить по нажатию на портал" - all of it, portals and stairs): [input] walk_enter (VR F4), flat_walk_enter and portal_auto
// (flat F2 / F3) shipped 1 in 0.226 - 0.229, 0 since 0.230. Once, at the first update that has the mark [support] walk_click_0230: a kept 1
// becomes 0. Ticked again after that, it stays.
procedure MoveToWalkClick0230(Ini: String);
var
  K: TArrayOfString;
  I: Integer;
begin
  if not IniWasThere then Exit;   // a first install: the shipped default is 0 already
  if GetIniString('support', 'walk_click_0230', '<none>', Ini) <> '<none>' then Exit;
  SetArrayLength(K, 3);
  K[0] := 'walk_enter';
  K[1] := 'flat_walk_enter';
  K[2] := 'portal_auto';
  for I := 0 to 2 do
    if IniValue(GetIniString('input', K[I], '<none>', Ini)) = '1' then
    begin
      SetIniString('input', K[I], '0', Ini);
      Log('d2r_vr.ini: [input] ' + K[I] + '=1 -> 0 (0.230: a portal or stairs entered by a click or the interact button, not by walking in; once)');
    end;
end;

// Flat F2 / F3: a throwing potion aimed with an arc and a circle ([input] flat_potion_arc) shipped 0 in 0.227 - 0.229 (new, untested), on since
// 0.230 (Pavel tested it 2026-12-07). Once, at the first update that has the mark [support] flat_potion_arc_0230: a kept 0 becomes 1. Unticked
// again after that, it stays.
procedure MoveToPotionArc0230(Ini: String);
begin
  if not IniWasThere then Exit;   // a first install: the shipped default is 1 already
  if GetIniString('support', 'flat_potion_arc_0230', '<none>', Ini) <> '<none>' then Exit;
  if IniValue(GetIniString('input', 'flat_potion_arc', '<none>', Ini)) = '0' then
  begin
    SetIniString('input', 'flat_potion_arc', '1', Ini);
    Log('d2r_vr.ini: [input] flat_potion_arc=0 -> 1 (0.230: flat throwing potions aimed with an arc, on for everyone; once)');
  end;
end;

// VR F4: the swing timer's words for a touch that was no attack ([hud] swing_timer_reasons) shipped 1 in 0.207 - 0.230, off since 0.231 (Serg
// 2026-12-10: "кружок с хитами ... надо отключить у всех", "он мешается"). Once, at the first update that has the mark [support]
// swing_reasons_0231: a kept 1 becomes 0. Ticked again after that, it stays.
procedure MoveToSwingReasons0231(Ini: String);
begin
  if not IniWasThere then Exit;   // a first install: the shipped default is 0 already
  if GetIniString('support', 'swing_reasons_0231', '<none>', Ini) <> '<none>' then Exit;
  if IniValue(GetIniString('hud', 'swing_timer_reasons', '<none>', Ini)) = '1' then
  begin
    SetIniString('hud', 'swing_timer_reasons', '0', Ini);
    Log('d2r_vr.ini: [hud] swing_timer_reasons=1 -> 0 (0.231: the swing timer''s ring no longer says why a touch was no attack, off for everyone; once)');
  end;
end;

// A Necromancer's head in the right hand slot (or one that followed the wand to the right arm) hangs from the right hand ([shield]
// heads_hang_other_hand) shipped 0 in 0.225 - 0.230, on since 0.231 (Serg 2026-12-10: "голову некроманта включи"). Once, at the first update
// that has the mark [support] heads_other_hand_0231: a kept 0 becomes 1. Unticked again after that, it stays.
procedure MoveToHeadsOtherHand0231(Ini: String);
begin
  if not IniWasThere then Exit;   // a first install: the shipped default is 1 already
  if GetIniString('support', 'heads_other_hand_0231', '<none>', Ini) <> '<none>' then Exit;
  if IniValue(GetIniString('shield', 'heads_hang_other_hand', '<none>', Ini)) = '0' then
  begin
    SetIniString('shield', 'heads_hang_other_hand', '1', Ini);
    Log('d2r_vr.ini: [shield] heads_hang_other_hand=0 -> 1 (0.231: a Necromancer''s head on the right arm hangs from the right hand, on for everyone; once)');
  end;
end;

procedure ApplyIni(Dir: String);
var
  Ini, Def: String;
  Secs, Keys, Vals: TStringList;
  I: Integer;
begin
  Ini := ModPlugins(Dir) + 'd2r_vr.ini';
  Def := ModPlugins(Dir) + 'd2r_vr.default.ini';
  if IniTakeNew then
  begin
    // taking the defaults replaces the player's changes: the file they chose to replace is kept beside it
    if IniChanged and FileExists(Ini) then FileCopy(Ini, Ini + '.before-{#ModVersion}', False);
    FileCopy(Def, Ini, False);
  end
  else
  begin
    TurnOffRawTests(Ini);   // (before the new keys go in: its own mark is one of them)
    MoveOffReShade(Ini);    // (the same: its mark [support] no_reshade_0203 is one of them)
    MoveToQuickBlow(Ini);   // (the same: its mark [support] quick_blow_0204 is one of them)
    MoveToExitEnd(Ini);     // (the same: its mark [support] exit_end_0206 is one of them)
    MoveToMonitorEyeHands(Ini);   // (the same: its mark [support] monitor_hands_0209 is one of them)
    MoveToRadius200(Ini);   // (the same: its mark [support] model_radius_200 is one of them)
    MoveToGameFogKeys(Ini); // (the same: its mark [support] game_fog_keys_0209 is one of them)
    MoveToRoomStitch(Ini);  // (the same: its mark [support] room_stitch_on_0209 is one of them)
    MoveToFogBeforeFx(Ini); // (the same: its mark [support] fog_before_fx_0209 is one of them)
    MoveToTwoPasses(Ini);   // (the same: its mark [support] two_passes_0214 is one of them)
    MoveToWallContactMode(Ini);   // (the same: wall_contact_mode itself is one of them)
    MoveToSergSettings0216(Ini);  // (the same: its mark [support] serg_settings_0216 is one of them)
    MoveToMapLaser0217(Ini);      // (the same: its mark [support] map_laser_0217 is one of them)
    MoveToSkyDome1500(Ini);       // (the same: its mark [support] sky_dome_1500_0218 is one of them)
    MoveToPortalOval0226(Ini);    // (the same: its mark [support] portal_oval_0226 is one of them)
    MoveToFogScanSafe0227(Ini);   // (the same: its mark [support] fog_scan_safe_0227 is one of them)
    MoveToLootBeams0229(Ini);     // (the same: its mark [support] loot_beams_0229 is one of them)
    MoveToWalkClick0230(Ini);     // (the same: its mark [support] walk_click_0230 is one of them)
    MoveToPotionArc0230(Ini);     // (the same: its mark [support] flat_potion_arc_0230 is one of them)
    MoveToSwingReasons0231(Ini);  // (the same: its mark [support] swing_reasons_0231 is one of them)
    MoveToHeadsOtherHand0231(Ini);   // (the same: its mark [support] heads_other_hand_0231 is one of them)
    Secs := TStringList.Create;
    Keys := TStringList.Create;
    Vals := TStringList.Create;
    try
      if ReadIniKeys(Def, Secs, Keys, Vals) then
        for I := 0 to Secs.Count - 1 do
          if GetIniString(Secs[I], Keys[I], '<none>', Ini) = '<none>' then
            SetIniString(Secs[I], Keys[I], Vals[I], Ini);
    finally
      Secs.Free;
      Keys.Free;
      Vals.Free;
    end;
    TurnOnOldDefaults(Ini);
  end;
  SetIniString('mode', 'platform', PlatformValue(''), Ini);
end;
