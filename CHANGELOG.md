# What's new in D2R VR

## 0.233.7

No crash at the vendor's "repair all", and a mod with broken data no longer stops the game at every start.

- **Fixed: the game crashed on "Yes" in the vendor's "repair all?" window** (crash reports). With that window open, a buy asked behind
  it (the A button on an item of the vendor's grid) took the place of the waiting repair, and "Yes" then ran it with no item:
  the game's own crash. Now "Yes" does the repair only when the repair is still what waits; otherwise it closes the window as "No" does.
  Nothing is bought, and the repair can be asked again. Thanks to the players who sent the reports.
- **Another mod whose data stopped the game is left out at the next START** (`[mods] merge_guard`, on; UI: Home, Other mods, "Leave out
  other mods whose data stopped the game"). With "Load my other mods with D2R VR (D2RMM)" ticked, a table that D2RMM built with a row
  twice closed the game a few seconds after every start (crash reports), and installing D2R VR or D2RLoader again did not help: the
  same files were merged in again. Settings now reads the reason in D2RLoader's log, leaves that mod out and says which one and why on
  the Other mods row. Build the mod again in D2RMM and it is tried again by itself. The first start with a broken mod still ends: the
  tables are not checked beforehand. A start that ended for another reason blames no mod.
- **Data of mods you removed does not stop the game any more**: when a start ended on broken data, data tables and text files in D2R VR's
  mod that belong to no mod any more are moved out to `mods\D2R-VR\data_mods_left`. Nothing is deleted.

## 0.233.6

The mouse and the keys back with other plugins, spells into the crosshair, and a lighter sky for small graphics cards.

- **Fixed: no mouse and no keys in the game when another D2RLoader plugin puts its own handler on the game's window** (crash reports,
  0.233.0 / 0.233.1; `[input] wndproc_on_top`). Such a plugin hands each window message back to D2R VR, and D2R VR passed it on to the
  procedure that was under its own first, past the one that calls the game: 0.233.0 crashed on it, with 0.233.1 the game got no input at
  all. Now a message handed back goes one step down, so the game gets every message exactly once. Also right now: a message Windows
  sends a second time while the game handles the first one, and the mouse position with such a plugin (it was changed twice). Thanks to
  the player who sent the reports.
- **In the flat game a spell that flies goes exactly into the crosshair** (`[input] flat_spell_at_crosshair`, on; UI: Controls, "Flat: a
  flying spell goes exactly into the crosshair"): in first and third person (F3, F2) Bone Spear, Fire Ball, Teeth, Lightning and the like
  went to the cell of whatever the game found near the crosshair - a monster, the foot of a chest or a portal - and to the side of where
  you looked; at the sky they were not cast at all. Now they go where the crosshair is, with the mouse buttons and with the skill keys
  (Quick Cast). Spells that seek their target (Chain Lightning, Bone Spirit: the Auto-target list) keep the monster under the pointer;
  curses, summons, Teleport and spells cast onto the ground are as they were. Untick it for the game's own aim. Thanks to the player who
  reported it.
- **Graphics cards with 8 GB of video memory or less draw D2R VR's own sky instead of the game's sky dome** (`[sky] old_sky_small_cards`,
  on; UI: Sky, "Cards with 8 GB or less: our own sky, not the dome"): the dome needs about 170 MB of pictures, our own sky
  about 14 MB (28 with the night's). On cards with 6 - 8 GB the game could hang and close while the dome's picture was made with the video
  memory nearly full (crash reports). Cards with more memory keep the dome. Untick it for the dome on every card.

## 0.233.1

- **Fixed: a crash with D2RLoader 1.4 when the game was left** (crash report, 0.233.0, with the Steam overlay on). D2R VR handed a
  window message on to the window procedure that was under its own when the game's window opened; with D2RLoader 1.4 that
  procedure's code can be gone later, and the call crashed the game. D2R VR now checks that the code is still there before each
  call and otherwise hands the message to the game window's own procedure. Thanks to the player who sent the report.
- **Fixed: the game stopped on a harmless check of its own shadows** (crash reports, 0.233.0, D2RLoader 1.4.1). With D2RLoader's
  assert dialogs on (`assert_dialog_mode = true` in `d2rloader\config\d2rloader.toml`, meant for mod makers), D2RLoader held the game
  on the game's warning that a place has more spot light shadows than it draws (5 of 4) - the picture stopped and the game closed,
  over and over. D2R VR Setup now turns D2RLoader's assert dialogs off when they are on; nothing else in the file changes. Thanks
  to the player who sent the reports.
- **D2RLoader 1.4.0 is updated to 1.4.1** - D2R VR is made and tested on D2RLoader 1.4.1 only now. Setup offers the update over 1.4.0
  as it did over 1.3.1 (your settings and characters stay; you can keep 1.4.0), and the D2R VR Launcher no longer takes 1.4.0 as
  fitting: it puts 1.4.1 in its place.

## 0.233.0

W A S D walk again in the flat game under D2RLoader 1.4, the sky over the 3D main menu, and one weapon a hand.

- **Fixed: under D2RLoader 1.4, W A S D fired the game's own key binds in the flat game** instead of walking (first and third
  person; `[input] wndproc_on_top`, on; UI: Controls, "Keys the mod keeps stay the mod's with D2RLoader 1.4"). D2RLoader 1.4 puts its own window procedure
  in front of D2R VR's a few seconds after the game's window opens, and the keys D2R VR keeps from the game went past it. Now D2R VR goes
  in front again whenever it is no longer first. Thanks to the player who reported it.
- **The sky over the 3D main menu** (`[frontend] scene_3d_sky`, on; UI: VR, under "Main menu in 3D"): the 3D main menu was made without
  the acts' skies, so above the land it was black. D2R VR Settings now keeps each act's sky, its clouds and the haze on the horizon when
  it makes the scene from your game. Untick it for the black sky as before.
- **Fixed: two weapons in one hand**: with one weapon on your back and the other lying where it fell, one grip behind the shoulder
  called the fallen weapon back and drew the other into the same hand. The hand the first weapon flies into is now kept for it.
- **The game's interface layer is left in the state the game expects** (`[hud] layer_state_kept`, on; UI: VR, "The game's interface
  layer: our copies keep its state"): D2R VR's copies of the game's interface each frame left the layer marked as a drawing target
  after the game had already marked it for reading. Graphics drivers mostly forgive this, but it is a mistake the graphics card's
  debug checks reported every frame; now D2R VR puts the layer back as the game left it.

## 0.232.0

D2RLoader 1.4.1 and a launcher that can install D2RLoader again.

- **D2RLoader 1.4.1-beta is the one Setup and the launcher install**: a new install, or the update offered over a 1.3.1, gets 1.4.1-beta
  from D2RLoader's GitHub release, checked against the SHA-256 GitHub publishes. A game folder with 1.4.0-beta is left as it is - D2R VR
  runs under 1.4.1, 1.4.0 and 1.3.1. D2RLoader 1.4.1 fixes the black world with DLSS on RTX 50 cards and guests refused in TCP/IP games;
  D2R VR Unleashed 0.4.1 needs it.
- **Fixed: under D2RLoader 1.4.1 a laser click in a menu switched the game to the mouse layout** and the tabbed menus closed: 1.4.1
  replaces the game's layout request with its own code, so D2R VR now keeps the controller layout one step behind it, where the game makes
  the switch. The fix is bearstonem's, from D2R VR Unleashed (d2r-pcvr #689, MIT) - thank you.
- **D2R VR Launcher 0.3.8** (carried by Setup): it installs D2RLoader 1.4.1-beta, and counts 1.4.1, 1.4.0 and 1.3.1 as reviewed. Launcher
  0.3.7 could not install D2RLoader at all any more: upstream took 1.3.1 down. bearstonem's pull request moved it to D2RLoader's GitHub
  releases - thank you.
- The log no longer says "BgSleep1 / BgSleep2 NOT found" under D2RLoader 1.4: D2RLoader 1.4 drops the game's background wait itself; the
  two addresses are found again (bearstonem's patterns).
- **Fixed: with a crossbow in the right hand, the free left hand could not grab NPCs, bodies or items** (`[weight]` grab): the crossbow
  is held like a staff (`[weight] xbow_two_hands`, left hand free with `staff_free_left`), but the grab took the left hand for the bow
  hand (the aim hand) and called it busy. Now the left hand is busy only while it really holds the crossbow.
- New option, off by default: **one pass stays on when a game menu opens slowly** (`[stereo] replay_menu_hitch`; UI: VR, under "...
  two passes the next start after a hang"). The first inventory of a session can stall the game for about 0.2 s; one pass took that
  for an area loading and drew two passes for about 4 s (half the frames). Ticked: a stall with a game menu open is no load. A new
  area, a loading screen or a resize still switch one pass off.
- The game's rain and snow update is found again under D2RLoader (`[sky] weather_first_person`, still 0: the rain is not yet laid
  round the hero).

## 0.231.1

- **Fixed: the game's empty menu frame stayed in front of your eyes after a waypoint** (`[hud] close_stray_overlay`, on; UI: F4 body,
  "Close the game's empty menu frame left after a waypoint (F4)"): after a waypoint was taken with the laser in VR F4, the game closed
  the waypoint list but left the frame its controller menus sit in (the stone background, the lattice sides, the dark veil) open, so it
  hung over the view in the new town until the inventory was opened and closed. When that frame stays open half a second with none of its
  menus, D2R VR now sends the game the same close message the game sends itself. Thanks to the player who showed it in a video.

## 0.231.0

Fewer crashes on graphics cards with 6 GB or less, and a much lighter D2R VR Settings.

- **The video memory guard on 6 GB cards and smaller** (Home > In the headset; all three on): the game could run out of video memory and
  close ("device removed") on a 6 GB card, even below the budget Windows gives it. On a card with under 7 GB of its own memory the guard now
  steps in at 90 % of the budget (`[render] vram_guard_early`), a bigger render size is judged before the game gets it - from the memory in
  use and what a pixel costs on your card, learnt from your own resizes - so it only grows as far as it fits (`vram_guard_precheck`), and
  the render size may go down to 1280 and 1024 a side when 1536 is still too much (`vram_guard_small_floor`; a 4 GB card under Virtual
  Desktop gets less than 3 GB). Tested on a GTX 1050 Ti 4 GB with a Quest 3: 2560 asked, 2304 given at once, then down to 1280 at a steady
  60 frames. From your crash reports - thank you.
- **The game's own Resolution Scale as the last step** (`[render] vram_guard_game_scale`, off for now; Home, "Without a render size, lower
  the game's Resolution Scale when video memory runs out"): with no render size of ours (the flat game) or the render size already at its
  least, the guard can lower the game's Resolution Scale a step. Not seen in the game yet - tick it to try.
- **D2R VR Settings is much lighter on Windows**: it made every control of all 30 tabs at its start - about 5900 of the desktop's window
  objects. Now only the tab you look at has its controls (about 290 at the start, under 900 on the biggest tab), and the program opens
  faster. A second start brings the open window to the front instead of opening another copy: five copies opened by impatient clicks on a
  slow PC used up the desktop's window memory, and Virtual Desktop turned the headset black.
- **The swing timer no longer says why a touch was no attack** (`[hud] swing_timer_reasons`, now off; it was in the way). Setup turns it off
  once in a kept d2r_vr.ini; tick it again in Settings and it stays.
- **A Necromancer's head on the right arm hangs from the right hand** (`[shield] heads_hang_other_hand`, now on): it goes with the wrist's
  bend instead of being strapped to the forearm. Setup turns it on once in a kept d2r_vr.ini; untick it in Settings and it stays off.
- **Setup's silent install never waits on a box** (the launcher's updates): with D2RLoader 1.3.1 it keeps 1.3.1 and downloads nothing,
  the runtime and BodyWalk questions are skipped.

## 0.230.1

- **Fixed: the game stopped at its start after using other mods** (`[mods] merge_left_tables`, on; Mods, "Move out other mods' data
  tables an earlier merge left behind"): another mod's data tables could stay inside D2R VR's mod after "Load my other mods with D2R
  VR" was unticked - a player's Reimagined misc.txt beside the game's own tables stopped the game at table 78 of 108. D2R VR ships no
  data tables, so an exact copy of another mod's table that no record of ours names is now moved to mods\D2R-VR\data_mods_left at
  START (never deleted; placed again if that mod's tables are wanted). Tables D2RMM builds straight into D2R-VR stay. From your crash
  report and logs - thank you.
- **Fixed: a crash when quitting after hosting a co-op room through the relay** (D2R Rooms plugin 0.9.17): the relay's connection is
  now closed before the game quits. From your crash reports - thank you.

## 0.230.0

Red portals and Duriel's passage work in the third- and first-person views, walking into a portal no longer takes it, W A S D no longer
press the game's own keys, other mods no longer crash the game at its start, and the grass behind the hero is no longer black.

- **Portals in F2 / F3** (`[input] portal_aim_box`, on; Controls, "F2 and F3: red portals and Duriel's passage clicked where the game sees
  them"): in the monitor's F2 / F3 (and VR F2 with W A S D) the Arcane Sanctuary's red portal, the Hellgate, the Arcane teleport pads and the
  passage into Duriel's room could not be clicked, and walking into them did nothing - only the isometric view took them. The game finds what
  is under its pointer by a point checked against each object's selection box from its old view above, and we handed it the object's feet:
  a town portal's box reaches below its feet, these boxes do not. Now the middle of the game's own box (from its objects table) is handed
  over - for a click, for pointing by body and for walking in. From your reports (rivas_10) - thank you.
- **W A S D stay ours while they walk** (`[input] wasd_guard`, on; Controls, "W A S D: the game never gets them while they walk"): first
  person sometimes swapped weapons or opened the character screen with a step - W and A are the game's own Swap Weapons and Character Screen.
  Two ways through are closed: with Alt held (item names) the keys came as system keys, and a held key's repeat after a short pause in the
  walk (a panel, an area load, F9) reached the game as a new press. A key's release still always goes through. From your reports (rivas_10,
  jbarker138) - thank you.
- **Other mods: the data tables from one mod only** ("Load my other mods with D2R VR"): two merged mods that each change the game's tables
  were mixed file by file, and the game stopped at its start (one mod's items naming a stat the other mod's table did not have). The game's
  data tables (data\global\excel) now come whole from the first mod that has any (D2RMM first, then by name); a later mod's tables are left
  out and the Status row says so. `[mods] merge_skip` picks another. From your crash reports - thank you.
- **Portals, stairs and caves are entered by a click again, not by walking in** (`[input] walk_enter`, `flat_walk_enter`, `portal_auto`,
  now off; Controls): a step too close took you through by accident. Point at it and click, or press the interact button. Setup turns
  the three off once in a kept d2r_vr.ini; tick them again in Settings and they stay.
- **Flat: throwing potions aimed with an arc, now on** (`[input] flat_potion_arc`, on; Mechanics, "Flat: aim throwing potions with an arc
  and a circle"): new in 0.227 and off until tested - a gas or oil potion in F2 / F3 shows its arc and where it lands, and flies there.
  Tested in the game (thanks Pavel); Setup turns it on once in a kept d2r_vr.ini, untick it in Settings and it stays off.
- **No black grass behind the hero (F2)** (`[render] ao_vr_behind`, on; Render, "... also behind the hero (F2)"): the game's ambient
  occlusion with the radius for near eyes (as in first person since 0.216) now also behind the hero, on the monitor and in VR - with the
  game's numbers the tall grass there went black.

## 0.229.1

- **Fixed: the game froze soon after entering a game in 0.229.0** (often right at "loading" or a minute in, under D2RLoader 1.4): when the
  game did not answer the render size within a second, 0.229.0 asked again in a way Windows hands to the game in the middle of whatever it
  is doing, and the game then waited for itself. The request is now asked again the way it always was, taken by the game in its own time.
  From your crash reports and urzhya's report - thank you.

## 0.229.0

Loot beams on with a filter per item type, the NPC's talk box in front of you, and a smooth camera that no longer rolls back.

- **Loot beams on, with a tick box per item type** (`[hud] loot_beams`, on; `loot_beams_by_type`, on; Mechanics, "Loot beams"): a pillar of
  light over the items on the floor near you, in the colour of the item's name. Each group can be ticked on its own: uniques, sets, rares,
  crafted, magic, runes, gems, charms, jewels, quest items, gold, potions, scrolls, socketed, ethereal, elite and normal bases, low quality,
  the rest. The groups come from the game's own item types. An update over 0.228 turns the beams on once; switched off after that, they
  stay off. From your ideas (urzhya) - thank you.
- **An NPC's talk box in the middle of the view, VR F1-F3** (`[hud] npc_dialog_box_middle`, on; F2 / F3 tabs): with "Talking to an NPC keeps
  the view" the game hung the Talk / Trade / Cancel box where the NPC would stand in the flat game - high up, over the sky in F3. It is now
  placed by the game's own call in the middle of the view, so the mouse, the laser and the controller all work on it. Three live sliders:
  left / right and up / down (`npc_dialog_box_x` / `_y`, percent of the view) and nearer / farther (`npc_dialog_box_depth`, only the box
  moves in depth). From your reports (martin039383) - thank you.
- **Smooth camera: forward and back exact** (`[camera] smooth_follow`): stopping no longer rolls the camera back past the hero. While he
  walks or runs, his own move is followed exactly; only the game's jerks aside and up / down (bumps, stairs, a shove, a knockback) glide.
- **Big map (VR F4): the Rotate button is a small icon**: a see-through square with a turning arrow in the map's top left corner, gold when the
  map turns. The in-game panel's Map page has "Map turns with you" (`[hud] map_rotate`) too. With turning off, the map from above now keeps
  the game's own up (it was 45 degrees off).
- **Fixed under D2RLoader 1.4**: a render size request that never reached the game is sent again, so the render size takes effect (the game
  could stay at the window's 1920 x 1080 for the whole game, and the corner map was not found); our monster plate's bar is sized from the bar
  itself, not from the loader's whole plate. From your reports (urzhya) - thank you.
- **Fixed: a crash in the game's menu focus** when the game had no pad cursor (an access violation in its focus update, D2RLoader 1.4, VR F3).
- **F3 fog**: the fog sliders' tips say that in VR F3 a non-zero "F3 draw distance" sets the fog instead (martin039383).

## 0.228.0

D2R VR moves to D2RLoader 1.4.0-beta: the laser works in the menus under it again.

- **D2RLoader 1.4.0-beta**: the new D2RLoader puts its own hook on the game's menu function the laser hands its clicks to, and refused
  ours on top of it, so under 1.4 a laser click made the game switch to its mouse layout - the menu fell apart with the toolbar in the
  middle, in VR and in flat alike - and the log filled with the loader's refused patches. D2R VR now sees a function the loader hooked first,
  asks for it once and works without that one hook: the menus stay as they are under the laser. Background speed (BgSleep) and the see-through
  walls are found under 1.4 too. Still runs under 1.3.1 as before. From your reports (urzhya) - thank you.
- **Setup installs D2RLoader 1.4.0-beta**: in a game folder with no D2RLoader, Setup (and D2R VR Settings, Run, "Download and install
  D2RLoader 1.4.0-beta") downloads D2RLoader's own 1.4.0-beta ZIP from its GitHub releases, checks its SHA-256 and unpacks it beside D2R.exe;
  your D2RLoader settings stay. Over 1.3.1 both offer the update and never force it - D2R VR runs under 1.3.1 too. Before you update: once
  you play under 1.4, it saves your characters in its own format, which 1.3.1 cannot read. When 1.4 asks whether to load D2R VR's plugins,
  click "Always allow this mod".
- **To try: a pillar of light over the loot** (`[hud] loot_beams`, off; Mechanics, "Loot beams: a pillar of light over the loot"): items on the floor near you get a
  beam in the colour of their name - unique gold, set green, rare yellow, magic blue. Not yet tried in the game by us.

## 0.227.0

The Paladin's Charge goes where you look, spells aimed along a sword like a wand, and fixes for crashes from your reports.

- **Paladin: Charge goes where you look, in VR first person** (`[gameplay] charge_by_gaze`, on; D2R VR Settings, Skills, "Paladin: Charge
  goes where you look"): cast Charge with its own key or slot as ever, and the hero charges the monster your headset looks at, or toward the
  spot on the ground you look at, up to the skill's range - not where the hero happens to face. It is still the game's own Charge; only its
  direction is ours. From your ideas (rivas_10) - thank you.
- **Spells aimed along a melee weapon, in VR first person** (`[hands] spell_aim_weapons`, on; Auto-target, "Aim spells along a melee weapon
  too", with "Aim spells by the drawn hand or staff"): a sword, axe, mace, scepter, dagger or claw - and the two-handed swords, axes, mauls,
  spears and pole-arms - aims spells the way a wand does, from the grip along the blade toward its point. A shield never aims; bows,
  crossbows and throwing weapons keep their own line. Only the game's own cast's aim point changes. From your reports (urzhya) - thank you.
- **Flat F2 / F3: throwing potions along an arc** (`[input] flat_potion_arc`, off for now; Mechanics, "Flat: aim throwing potions with an
  arc and a circle"): gas and oil potions show VR's arc and landing circle on the monitor, stop at a monster, wall or object on the way, and a
  bottle flies the arc. Not yet tried in the game by us - tick it if you want to try it.
- **Fewer crashes after a portal with weapons and body parts lying around**: the pieces of fallen monsters (their weapons, cut-off parts)
  were moved by writing to the game's memory where they used to be; after a portal or an area change that place could already hold
  something else. They are now written only where the game holds them right now, and forgotten when you change area.
- **Better crash reports** (nothing changes in the game): `[debug] first_exceptions` (on) writes each thread's first exceptions to
  `d2rloader\logs\d2r_vr_first_exceptions.txt`, sent with a crash report, for the games that end after the Act 5 end screen or a death with no
  report anyone could write; D2R VR's own drawing passes are named for the GPU's crash report (DRED); and the safe fog scan
  (`[render] game_fog_scan_safe`) is on again - with it off, its caught reads filled D2RLoader's crash slots. Setup turns it on once in kept
  settings too.

## 0.226.0

Walk into a portal, stairs or a cave to enter it, the town portal's black oval back in its ring, and the Sorceress's Energy Shield no longer covering your eyes.

- **Walk in to enter, in VR first person** (`[input] walk_enter`, on; D2R VR Settings, "VR F4: walk into a portal or stairs to enter it"):
  walk the hero into a portal - a town portal or the red ones, such as the Arcane Sanctuary's in the Palace or the Cow Level's - onto stairs,
  into a cave mouth or a dungeon door, and it takes you, without finding it with A. The game's own interact is pressed on it for you, once the
  game's own reach test says it can be reached; walking past one does not count, and you are not sent straight back through what you came out
  of. Waypoints only with their own switch ("Walk in: waypoints too"). From your reports - thank you.
- **Walk in to enter, on the monitor** (`[input] flat_walk_enter`, on; "Walk into any portal, stairs or cave mouth to enter it"): the same in
  flat F2 and F3 with W A S D, by the game's own click.
- **The town portal's black oval is back, inside its ring** (`[render] portal_ring_on_oval` and `[input] flat_portal_ring_on_oval`, on;
  `portal_no_oval` / `flat_portal_no_oval` now 0): the ring's pieces were placed toward where the game's camera was, so in VR they stood beside
  the oval and we hid it. Now the ring is drawn round the oval in F2 and F3 too, as it already was in F4. Ported from bearstonem/d2r-pcvr's
  portal correction - thank you: <https://github.com/bearstonem/d2r-pcvr>. Setup shows the oval once in kept settings too.
- **The Sorceress's Energy Shield no longer covers your eyes in first person**: its sphere was meant to be hidden in F4 ("Draw the hero's own
  effects fainter"), but its model was missing from the table, and the game switched the effect back on between our frames - one eye, or both
  with one pass two pictures, looked from inside the sphere. Both fixed.
- **Necromancer heads** (two new switches, off; Weapon Adjust tab): a head in the right hand slot - or one that jumps to the right arm - can
  hang from the right hand (`[shield] heads_hang_other_hand`), and a head can be kept out of your hand when the wrist bends while it still
  turns freely on its cord (`heads_hang_cone`, `heads_hang_cone_angle`).

## 0.225.1

Three fixes from your reports: no freeze on Exit while SteamVR is still starting, walking straight with the camera turned round, and the flat F2 toolbar back at the bottom.

- **No freeze when you quit while SteamVR is still starting the headset**: if SteamVR took long to start the session (one report: over
  40 s) and you pressed Exit meanwhile, the game froze and Windows closed it. The quit no longer waits for that start.
- **Walking straight with the camera turned round** (VR and flat, the stick and W A S D): with "Turn strength" under Controls set to
  anything but 1, the hero jumped left and right when you walked with the camera facing back. That slider is gone: the stick always turns
  with the whole camera, and an old value in your settings is no longer read.
- **Flat F2: the toolbar back at the bottom of the screen** (`[hud_third] bar_y_flat`, 0): since 0.224 flat F2 used VR F2's raised
  toolbar and hung it over your hero, with no slider to move it. Flat F2 now has its own, "F2: toolbar up / down, %", at the bottom by
  default, on a new flat tab of D2R VR Settings, "UI: F1 above, F2 behind", with the F1 / F2 toolbar size and the F2 map sliders (they sat
  on the F3 tab, off the window's edge). VR F2 keeps its own.

## 0.225.0

The main menu and character creation in 3D, voice gestures, Direct hit for joined co-op players, allies who see what you hold, a weapon that never goes through your shield, and last release's ports switched on.

- **The main menu in 3D** (`[frontend] scene_3d`, on; D2R VR Settings, "Main menu in 3D"; native OpenXR): the title screen and the
  character list stand round you as a scene from the act of the hero picked - Act 1's forest, Act 2's road out of the city, Act 3's docks,
  Act 4's River of Flame, Act 5's highlands - and the menu itself is a board in front of you: point with the laser and pull the trigger.
  D2R VR Settings builds the scenes from your own game (Setup does it too). If a scene cannot be shown, the flat menu comes back by itself.
  Ported from Kudlatytrue's 3D main menu in D2R VR Unleashed (MPL 2.0; PR #583, merged by Berk/bearstonem) - thank you:
  <https://github.com/bearstonem/d2r-pcvr/pull/583>.
- **Voice gestures** (`[gestures] voice`, on; the headset's Gestures tab, a new kind: Voice): say a word three times to record it, bind it
  to a skill or a game action, and from then on saying it in play casts it the game's own way, as a glyph does (VR F4, never in a menu or
  with the skill panel open). Every word is checked twice - a speech model for your language (English and Russian come with Setup) must read
  it and your recordings must sound like it - so other words, the game's voices and noise rarely cast. A new trigger role, Talk, and
  `voice_hold` let a word cast only while that trigger is held. Nothing you say leaves your PC; the listener (`d2r_vr_libs\voice`) runs
  beside the game, not in it. The idea is Piotr Kożuch's (ptkk73) and Berk's voice casting in D2R VR Unleashed - thank you:
  <https://github.com/bearstonem/d2r-pcvr/pull/624> (our own code).
- **Direct hit for joined co-op players** (`[gameplay] melee_direct_client_host`, on; Strikes; who hosts decides): a joined VR player's
  direct hit is sent to the host as the touch itself and the host strikes it with the game's server attack - no walking up to a far monster.
  The ping is put back: the host checks the touch where the monster and the hero were when the player saw it (the monster alive and
  hostile, no wall between, within the weapon's reach, never faster than the hero's attack). A touch that fails a check is the normal attack.
  Works with the host in any view, flat too. A new box for a host that does not strike them: `melee_direct_client_stand_still` (off) sends a
  far blow in place, as the game's Stand Still does.
- **Allies see what you hold in every view** (`[multiplayer] pose_share_grab_any_view`, on, with `pose_share_grab`): a monster or a town
  NPC you hold, knock down or throw is drawn on the other players' screens in VR F1-F3, F5 and the flat game, not only in VR F4. Only the
  picture: nothing changes on the server.
- **Last release's ports, now on**: the view faces into the area when you arrive (`[camera] entry_facing`, Piotr Kożuch), the walk stick
  steers each Whirlwind (`[gameplay] whirlwind_stick_steer`, Berk), the palm laid from the knuckles on the grip (`[hands] palm_from_knuckle`,
  Berk), the weapon clash sound only on hard knocks and at most every 0.5 s (`[weight] clash_sound_min_mps` 3, `clash_sound_gap_s` 0.5,
  Berk), and props that become physics bodies only when something touches them (`[weight] props_on_contact`, Berk's idea, our own library
  code - entering a room with many props costs far less).
- **Character creation in 3D** (`[campfire] enabled`, on; "Character creation in 3D"): Create New opens the camp round a fire with the
  heroes standing in it - point the beam at a hero to light him up, pull the trigger to pick him. The creation screen hangs in front of you
  like our in-game menus, whole (the game type at the top, the name, Create and Back), under our day sky. The VR keyboard for the name
  (`[openxr] name_keyboard`, on) types into the game whatever your Windows keyboard layout is. Ported from Kudlatytrue's and Berk's (bearstonem) 3D
  character creation and Kudlatytrue's name keyboard in D2R VR Unleashed (MPL 2.0; PR #518) - thank you:
  <https://github.com/bearstonem/d2r-pcvr/pull/518>.
- **The VR keyboard in the game's look** (`[openxr] keyboard_game_look`, on): the keys drawn as the game's own buttons, with a row of
  digits, a dot, a colon and Space; it also hangs under D2RLoader's Multiplayer window (`[openxr] multiplayer_keyboard`, on) for the game's
  name, password and address. It shows only there and in character creation - never in a cinematic or in a game.
- **The 3D menu runs smoother**: the headset gets a picture at every game frame in the menu scenes (`[campfire] frame_per_eye`), and a
  headset lying asleep on the desk no longer slows the whole game to 10 frames a second, music included (`[openxr] asleep_free`). The menu
  board is 16:9 by default (`[frontend] menu_16x9`; the square / 16:9 icons over it switch it), the character list and D2RLoader's windows
  sit in it, the PC monitor shows it, and a cinematic plays on the cinema screen instead of over the frozen scene.
- **Your weapon never goes through your own shield** (`[weight] shield_never_through`, on), and an orb or a claw strikes it too
  (`[weight] shield_collide_unheld`, on): the hand gives way, the weapon stays on the shield's face.
- **Voice gestures in every VR view** (`[gestures] voice_all_views`, on: F1, F2, F3, F5 too), and a gesture or a word bound to a skill on
  the second row (LT + a button) casts that skill, no longer the first row's.
- **D2R Rooms 0.9.16**: recognises D2R VR Unleashed players and their version, opens and takes clicks in the VR main menu, a wide window
  with the rooms in a table, and a guide to run your own room server (the board page's "Run your own server").
- **The 3D videos' code is open**: the act videos in 3D now run from the plugin's own code (`vr/video3d`); ONNX Runtime, DirectML and the
  ZipDepth network stay separate files with their licences in `d2r_vr_libs`. Nothing changes for you.

Co-op: everyone in the game needs the same version - please all update to 0.225.0.

## 0.224.1

The act videos in 3D, now on for everyone.

- **The act videos on the big screen in 3D** (`[cinema] video_3d`, now on; D2R VR Settings, "Videos in 3D"): in every VR view a small
  depth network (ZipDepth, MIT) guesses each frame's depth while the video plays and each eye gets its own picture - near things stand out
  of the screen. Nothing is prepared at install; the first moment of a video is flat until its depth is ready. The depth is a little
  gentler than in the first try (`video_3d_strength_pct` 1.6). Untick the box for the flat screen.

## 0.224.0

Fewer freezes, backups of the build and your settings, caves whose ceiling steps up with the floor, the F2 corner map where you want it, and ports from other authors.

- **Fewer freezes** (native OpenXR): a render size change freezes once instead of twice (`[openxr] square_window_one_step`); the
  interface's shader and the first-use swapchains are made ahead, not on the first frame that needs them (`[openxr] prewarm`); retired
  swapchains are freed again (a wait could end on an older wake and keep them); Auto graphics tuning measures without the runtime's holds
  and refuses noisy windows (`[autotune] clean_measure`); no more false "frame hitch" lines of hundreds of seconds after a mode switch or
  a video.
- **Backups of the build and of your settings** (D2R VR Settings > Home > Backups): keep the D2R VR build you are happy with and go back
  to it after an update. "Back up the build" copies the mod, D2R VR Settings, the language files, the game data the mod made, BodyWalk Game
  Link and all your settings (about 250 MB, not your characters) into `mods\D2R-VR\build_backups\<version>_<date>`; "Save settings" copies
  only your settings. A Windows list under Restore... / Delete... shows every backup (Build, Settings, Auto; version, date to the second, size): the row under the mouse lights up, pick one, then Restore puts it back (a double click too; with the game closed; what
  is there now is backed up first; D2R VR Settings opens again as the restored version). D2R VR Setup backs up the installed build before
  an update (a ticked box; `[support] build_backup_before_update`, the last `build_backup_keep` = 3 Auto backups kept), so the old build can
  come back even if you forgot.
- **The F2 corner map where you want it** (`[hud_third] map_x` / `map_y` / `map_size`; D2R VR Settings, VR "F2 behind" and the
  flat game's F2): move the corner map toward the middle and down, and size it. A player asked for it. New installs start with the
  author's F2 layout: the map 21% in, 34% down, 44% of its size, and a smaller toolbar (`bar_size` 39, `bar_near` 2.4, `bar_y` 17).
- **VR F2: the toolbar low under the camera, as in F5** (`[hud_third] bar_low`, a choice on UI: F2 behind; in front as before by default),
  and **the allies' portraits moved** in from the corner (`[hud_third] allies_x` / `allies_y`, 0 / 0 = as before).
- **Cave ceilings step up with the floor** (`[ceiling] follow_floor`, on): the game's cave ceiling no longer floats at one height over
  the hero - where the floor under it rises, the ceiling rises with it in a step, fixed in the world. VR F4. 0 = as before.
- **Kurast Bazaar: no grey plane under the ground** (`[holes] bazaar_mask_hidden`, on): a stray terrain plane deep under the Bazaar,
  which first person saw through the grass, is taken out of the scenery (D2R VR Settings makes the file inside the mod).
- **Kurast sewer stairs closed at their far end** (`[holes] sewer_backdrop`, on): the game's black panel stands at the open end, so
  first person no longer sees the sky through the bottom of the stairwell.
- **Two weapons, or a weapon and a shield, in either hand**: with a weapon in the left hand the left controller's grip chords take the
  free right grip; a shield in the RIGHT slot beside a left-slot weapon clenches its fist with your grip. Thanks to nikswat for the report.
- **New, off by default** (each with its own switch in D2R VR Settings):
  - Barbarian: the walk stick steers Whirlwind (`[gameplay] whirlwind_stick_steer`);
  - the view faces into the area when you arrive - a town toward its act's people, another area away from its entrance
    (`[camera] entry_facing`, VR F4);
  - the palm placed on the grip measured to the knuckles (`[hands] palm_from_knuckle`);
  - the clash of your weapon on your own shield, or of your two weapons, heard only this hard and this far apart
    (`[weight] clash_sound_min_mps`, `clash_sound_gap_s`);
  - props become physics bodies only when touched (`[weight] props_on_contact`, a test);
  - the act videos on the big screen in 3D, every VR view (`[cinema] video_3d`): a small depth network (ZipDepth, MIT) guesses each
    frame's depth while the video plays and each eye gets its own picture; nothing is prepared at install.
- **The VR controllers always play VR F1 - F3 without BodyWalk**, and a real Xbox gamepad works together with them as a second layer: the
  Home box "Use an Xbox controller (gamepad) in VR" and the Stereo box "Play with the controllers in F1, F2, F3 without BodyWalk" are gone -
  the Home box turned the controllers' buttons off unnoticed (`[direct] flat_controller` is no longer read).
- **Fix: a flail's chain** moves one step a game frame, so both eyes of a two-pass stereo pair see the same chain.
- Thanks to Berk (bearstonem) for the Whirlwind stick (https://github.com/bearstonem/d2r-pcvr/commit/09c3093ae312eeb6549a2302f76fa461e3dff35e),
  the palm on the grip (https://github.com/bearstonem/d2r-pcvr/commit/12bd172), the clash sound limits
  (https://github.com/bearstonem/d2r-pcvr/commit/1a11dd7), the flail chain fix (https://github.com/bearstonem/d2r-pcvr/commit/81f753f),
  props on contact (https://github.com/bearstonem/d2r-pcvr/commit/632ddf0) and the Kurast sewer backdrop
  (https://github.com/bearstonem/d2r-pcvr/commit/4f3a6a3).
- Thanks to Piotr Kożuch (ptkk73) for facing into the area on arrival (bearstonem/d2r-pcvr PR #602,
  https://github.com/bearstonem/d2r-pcvr/commit/f5ecd55098f05c8c498a36efba8465fb67ee07af).

## 0.223.0

A smooth camera over bumps and steps, belt potions that drink again with the trigger, a fix for graphics card hangs on 6 - 8 GB cards, and Report a problem.

- **Smooth camera** (`[camera] smooth_follow`, on; D2R VR Settings > Camera, "Smooth camera over bumps and steps", and the headset's
  Options page): when the hero jerks over a bump, a step or a bridge, or the game shoves him aside, the camera glides after him instead of
  jumping - up, down and sideways - and an uneven run is evened out. In VR first person (F4, F5) the body you see glides with the view.
  Works in VR F2, F4, F5 and the flat game's first person (F3) and view from behind (F2). Teleports, waypoints and portals still jump at
  once. The glide time is a slider (`smooth_follow_ms`, 0.5 s by default).
- **Fix: belt potions drink again with the left trigger in VR F1 - F3 and F5** (`[direct] belt_flick_shift_free`, on): holding the
  trigger for the flick also held the game's Shift, and Shift + a belt key gives the potion to the mercenary - you heard the drink but
  nothing was drunk.
- **Fix: graphics card hangs on 6 - 8 GB cards** (`[sky] dome_atlas_tiled`, off): our picture of the game's sky is now held whole in
  video memory (about 134 MB) instead of only its shown part - the partial way stood in four players' graphics card hangs. Tick it to go
  back.
- **Report a problem** (D2R VR Settings > Home): for something wrong that is not a crash - describe it, pick the view and headset, and
  the logs go to us; a GitHub issue link comes back so you can follow it.
- **Fix: a weapon in the left slot beside a shield in the right** is held by the weight model and hits by touch (it never struck before).
- **FlatVR's headset bridge** (Meta Quest): an idle FlatVR.exe is no longer closed at the switch to native OpenXR while the bridge runs.
- Also in it, from the 0.222.2 hotfix: D2R VR Settings opens without slowing the PC; the FlatVR camera stands still when the headset
  sends no pose.

## 0.222.2

A hotfix: D2R VR Settings opens without slowing the PC, and the FlatVR camera no longer spins when the headset sends no pose.

- **Fix: an open D2R VR Settings no longer slows the PC**: every time it opened, it made the patches over the world's holes (the
  Rogue Encampment's and Tristram's bridges) again from the game's archives - 10 - 20 seconds of heavy work, more on a mid-range PC and
  beside a running game. They are now made once per game build and only checked afterwards.
- **Fix: the FlatVR camera stands still when the headset sends no pose**: an empty, missing or broken head pose (a headset that does
  not see itself yet or has gone to sleep) spun the camera round; the last good head is held now, for every source of the head.

## 0.222.0

Your mercenary by hand, the town portal and the act videos right in VR, the Arcane Sanctuary's stars, and fixes.

- **Give your mercenary a weapon by hand** (`[hands] merc_give_weapon`, on): let a held weapon go against your mercenary and the game's
  own moves hand it to him.
- **The mercenary's inventory from the hand map** (`[hud] allies_merc_click`, on): the mercenary's tile under the hand map opens his
  inventory; the trigger picks an item up and puts it into his slot, B closes the panel.
- **The town portal once for both eyes** (`[stereo] portal_once`, on): the portal no longer shows as two portals between the eyes;
  smoke, sparks and other camera-facing effects face the middle of your head (`[stereo] particles_head_centre`). A Paladin's aura rings
  stay under the hero.
- **Act videos play in a game** (`[cinema] world_screen`): the video between acts now plays on the big screen, not a still frame.
- **The Arcane Sanctuary shows its stars** (`[sky] arcane_no_cave_dome`, on): the black cave dome no longer stands round you there.
- **The render size steps down when video memory runs out** (`[render] vram_guard`, on): on 6 - 8 GB cards a big render size could
  run past the game's video memory budget, crawl at a few frames a second and hang the card. The size you picked stays in the ini.
- **A javelin, throwing knife or axe touch is a melee strike** (`[gameplay] melee_touch_thrown_melee`, on): a touch with a thrown
  weapon is the game's own one-handed blow, not a throw; the throw by gesture throws as before.
- **Co-op, joined: a touch is sent when the host takes it** (`[gameplay] swing_pace_joined`, on): fewer touches lost in someone else's
  game.
- **Fix: a crash at the game's start with some overlays** (crash 396): only the game's own swap chain is taken.
- **Fix: the wrist orb under a shield in the right slot** (`[hud] hand_vitals_orb_shield_any_slot`, on).
- Not in this version: walk in place by the headset (its tab is hidden until it is tried).

## 0.221.0

A map mode selector, your strike statistics against everyone's, D2R VR's files made again after D2RMM wipes them, and fixes.

- **Map mode selector** (the headset's settings panel, HUD > Map, and Settings, "Map mode"): one choice switches the map between its
  modes - the orb in the hand, the flat map in the hand, the big map on the left hand, the whole map on the left hand, or the map in
  the game's picture - so you no longer look for the separate keys. Two new choices behind it, both off by default: the big map stays
  up while you attack (`[hud] map_big_keep`), and the game's whole map held on the left hand all the time (`[hud] map_hand_full`).
- **Your strike statistics against everyone's** (D2R VR Settings > Stats): per hero and weapon - how fast your blows land, the speeds
  of the swings that missed, how hard you hit and how it changes over a session. "Share anonymously" first shows you exactly what is
  sent (no names, no items, a random install number), and only after you agree does it send the numbers and compare them with other
  players' (the median, the 10 - 90 % range, "faster than N %"). Off until you agree; Remove deletes them from the server.
- **Fix: D2R VR's game files made again when D2RMM deletes them** (Settings, "Make D2R VR's game files again when they are gone", on -
  `[mods] restore_mod_data`): D2RMM with its output mod named D2R-VR deletes D2R VR's mod data at every build - the game-drawn sky's
  domes, the cave ceilings, the canoe, the world's patches - so the sky was a void until Settings ran again. At the game's start the
  mod now notices what is gone and makes it again in the background.
- **Fix: a skill cast by a gesture or BodyWalk is no longer swallowed by the point-skill circle**: the circle took the skill link's
  own press for your hold and pressed it again later with the slot's old skill.
- **Fix: FlatVR's 3D from the depth gets the depth again** ("FlatVR depth"): the mod's shared depth picture was never made since 0.203,
  so FlatVR said "no depth buffer".
- **New, off by default: the fifth view, F5 - first person without hands** (D2R VR Settings > F5 tab, "F5: first person with the
  mouse, no hands" - `[mode] f5_ar_view`): first person as in the flat game's F3, played with the mouse and keyboard or a pad - no VR
  arms or held weapon, the interface in the picture, the camera on your head as in F4. In the headset through Native OpenXR, or through
  FlatVR to a headset or AR glasses (XREAL and others, side by side). Shift + F5 (or F12) switches to it; the F5 tab also puts its
  toolbar low in front under the body, moves its corner map and the allies. Not tried widely yet - tell us how it plays.
- The view keys are **Shift + F1 ... F5** (Settings > Home > View keys), so a plain F1 - F8 stays the game's skill keys;
  F12 goes round all the views.
- Not in this version: walk in place by the headset (`[walk_in_place] on`; its library is not in this installer).

## 0.219.2

A hotfix: hit by touch strikes again when the game put a command on your attack button, and the crossbow's bolt leaves from the crossbow.

- **Fix: hit by touch strikes when the attack slot (A) holds a command** (Settings > Strikes > Hit by touch: "Interact on the touch slot:
  strike with the normal Attack" - `[gameplay] melee_touch_interact_attack`, on): when the game had put Interact (or Loot and the like)
  on A - a Warlock player had it there - every touch ran that command on the monster and not one blow landed. A touch now strikes with
  the game's own plain Attack, through the game's own attack (checks, animation, reach, rolls). Your own press of A is still the
  command, so picking things up works as before.
- **Fix: the crossbow's bolt leaves from the crossbow, not your hand** (Settings, Bow: "Crossbow: the bolt leaves from the crossbow,
  not the hand" - `[bow] xbow_bolt_origin`, on; F4): the shot's line and the drawn bolt started at the controller - the hand on the grip
  under the stock - so the bolts flew out lower than the crossbow. They start now at the crossbow's own release point, where the
  game's model lets its bolt go. Three sliders shift that point forward, up or sideways if you want (0 by default). The game's own
  missile and hit are unchanged.

## 0.219.0

A hotfix: no more hangs on integrated graphics after the Quality preset, and no shoulder pads in your face in the flat first person.

- **Fix: integrated graphics no longer hang after the Quality preset** (Settings, under "... the preset also sets the game's own graphics options":
  "... never raise the game's options on integrated graphics" - `[render] preset_game_options_weak_gpu`, on): on integrated graphics
  (Intel UHD / Iris, AMD's processor graphics), a card with under 1 GB of its own memory or no graphics card at all, the preset put
  Medium's heavier Ambient Occlusion and Shadow Quality into the game's own options, and such graphics hung in the flat game
  (several crash reports). There the preset now puts at most Low's values and never raises what the game has - it may only lower
  them. A graphics card of its own gets the preset's values as before. The log names the card it found.
- **No shoulder pads in your face in the flat first person (F3)** (Settings, "Hide the right shoulder pad" / "Hide the left shoulder
  pad" - `[body] flat_hide_shoulder_right`, `flat_hide_shoulder_left`, on): a swing lifts the hero's collarbones and his armour's
  shoulder pads came up in front of the camera. The pads are not drawn now (their shadow goes too); a few light pads that the game
  skins to the arm or the chest stay. Only the drawing changes.

## 0.218.3

The mouse and the laser reach the whole menu on a small window, sharp item labels in the flat game, the game's fog in VR third person,
left-handed sticks, the skill panel with every class's names and icons, a farther sky dome.

- **Fix: the mouse and the laser reach the menus' right edge with a small game window** (Settings, "The mouse reaches the picture's
  right edge" under "Menus and the mouse follow the VR render size" - `[render] vr_resolution_ui_pointer`, on): with a game window
  much smaller than the VR picture (a 1380 square under 3072, a TV's 1020 square) the game kept its pointer within a band sized by
  the window, and the right part of the picture took no click - the inventory's right columns beside the mercenary or a trader.
  The game's own pointer helpers are told the picture now; nothing else moves.
- **Fix: item labels the right size** (the flat game, and VR's pointed item): with many names on the ground (Alt), a name could be drawn three times too
  big in a normal box, or a normal name in a huge box - the game sorts its labels after laying them out, and the mod kept each label's
  size by where it lay before the sort. Labels are told by their name and box now. The item under the crosshair keeps the game's
  size in the flat game; its rim stays.
- **Fix: no jagged fog edge down the sky in the flat game** (Settings > Fog, "Fog before smoke and fire: the sky by the picture's
  real centre" - `[fog] game_fog_sky_off_axis`, on): with the picture moved sideways (`[camera] flat_shift_x` / `_y`) one side of
  the sky was fogged as far ground, with a jagged line between.
- **The game's fog in VR third person (F2)** (Settings > Fog, "The game's fog in VR third person (F2) too" -
  `[fog] game_fog_vr_third_person`, on): F2 had no fog at all; now it has the game's fog as F4 does.
- **Left-handed swaps the sticks, nothing else** (Settings, Controls > Hands, "Left-handed: swap the sticks" and the headset's Controls
  tab - `[hands] left_handed`, off): the LEFT stick turns, and its click and long press do the right stick's (the long press opens the
  skill panel); the RIGHT stick walks. The triggers, grips, X / Y, A / B and the menu stay where they are, and each controller stays
  its own hand - before, the whole controllers swapped and the hero's arms crossed the body.
- **The skill panel with every class's names, trees and icons, from your game:** the panel's names came from a list that ended
  before the Warlock's skills ("skill 373"), and its icons and skill trees needed an extra only the developers had. Names and
  trees are read from the running game now, in your language, and D2R VR Settings copies the game's own skill pictures out of your
  installed game (read only, never shipped) while the skill panel is on - the icons are cut from them.
- **A grabbed NPC no longer vanishes** in your hand or as it walks back: the game decided what to draw by its unit's own place, so a
  body held away from its unit was left out of most frames. Its bounds are grown right before the game's own check now.
- **Ryzen X3D option fixed, still off** (Settings, "Game on the cores with the big cache (Ryzen X3D)" - `[render] vcache`): it moved
  all of the game's threads to half the cores, and on a 7950X3D the game stood still for 2 - 9 s again and again. Now only the game's
  draw thread is asked to run on the big-cache cores; the rest keep every core, and no priority changes. Not tried in a game yet, so
  it stays off.
- **The game's sky dome farther: 1500 m** (`[sky] game_sky_radius_m`, 1000 m before): this update moves a kept 1000 to 1500 once
  (`[support] sky_dome_1500_0218`); a radius of your own stays, and so does 1000 set again after it.

## 0.217.1

A hotfix: long games no longer flood the log with knock-down lines - less stutter late in a game.

- **Less stutter late in a long game:** the knock-down's line about each monster model (can it be knocked down, and why) was meant
  to be written once, but its list held 64 models; deep into a long game (Act 5) it filled up and every new model was written to the
  log every frame - a player's log had 13331 such lines in a few minutes, about 1 ms each. Each model is written once again now,
  without that limit.

## 0.217.0

A crash fix, the view from above (F1) in the headset with the game's own sky and fog, and the armed skill under the map in the hand.

- **Crash fix: fog before the effects no longer reads a freed picture** (a player's crash on 0.216.0, right after the square window
  was made again at a new size): when it looked for the scene by the game's own name, it opened every picture the game had named,
  some already let go. Now it opens only the pictures it holds itself.
- **Fix: the map comes into the hand with a small game window** (a TV as Windows' main display, under Virtual Desktop): the game
  sizes its corner map by its window - a third of the window's width - not by the picture, so a small window under a big render
  size gave a box the mod refused, and the map never came into the left hand. The window's own width counts now.
- **Fix: the laser points at the map in the hand again** - a click makes it big, the stick zooms it (`[hud] map_click_big`,
  `map_stick_zoom`, on by default again): 0.216 shipped both off with the settings we play with, and its update moved every kept
  setting to off. This update turns both on once (`[support] map_laser_0217`); turned off again after that, they stay off.
- **View from above (F1) in the headset:** the headset's settings panel has an F1 page - Real geometry, Camera tilt and Camera
  distance - opened from the View page; live. The camera distance is new: 50 - 300 % of the game's own height (Settings, UI: F1
  above, "Real geometry: camera distance, %" - `[top] distance`), and clicks still land under the pointer.
- **The game's own sky and fog in F1 with Real geometry** (Settings and the headset's F1 page, a tick each - `[top] sky`, `[top] fog`):
  the game's sky dome and its fog pass, as F3 at full width has them. Off: no sky and no fog from above, as before.
- **The armed skill under the map in the hand** (Settings, "Skill under the map" - `[hud] skill_under_map`): a row under the map
  shows the skill each hand has armed - the game's own icon, faint while you cannot pay for it, and its name. By default it shows
  with the game-drawn medallions, which cannot show the icon themselves; the mod's glass balls show it as before. The allies move
  down a row.
- **The game-drawn medallions' liquid is always solid** (the test Look): a see-through liquid under the glass dome cannot be had by
  the game's own means, so the test switches for it are gone (a line left in your settings is not read).
- **New defaults from the settings we play with:** Skills to BodyWalk on (`[gestures] skill_link=1`: your skills go to BodyWalk's
  Mapping > Game skills for a gesture or a button each; without BodyWalk nothing changes), and the sky at night a little brighter
  (`[sky] night_brightness` 0.25 -> 0.3). A value you set yourself is kept.

## 0.216.0

Your touch always strikes, the fog no longer flickers or lags, no black grass or pale bushes, Valve Index controllers vibrate, the game's
videos on a big screen, props with weight, your weapon meets your own shield, and the head's shadow in the flat first person too.

- **Hit by touch always strikes** (`[gameplay] melee_touch_empty_attack`, on): when the game left the attack slot (A) empty, after a
  skill point for example, a touch pressed A and nothing happened - monsters were knocked about but took no damage. A touch with nothing
  on A now strikes with the game's normal Attack, through the game's own attack (checks, animation, reach, rolls).
- **Fog before the effects: no flicker and no lag** (`[fog] game_fog_scene_one_size`, `game_fog_miss_keeps_fog`, on): every other frame
  could come out without fog when the game drew its half-size layer, and the log filled with ~6 lines a frame, which lagged the game.
  Now only the scene at the depth's size is fogged, a frame the step misses keeps the game's own fog, and those log lines are limited.
  The scene is found by the game's own name for it (`game_fog_scene_by_name`, on; the search stays as the fallback).
- **No pale bushes behind rain and haze** (`[fog] game_fog_layers_in_order`, on): smoke and haze near you outweighed a bush far behind
  in the game's blend, so far bushes showed as pale silhouettes. Haze and leaves are now laid near over far. Hair and leaves are fogged
  only from the game's see-through draws and never past the ground behind them (`game_fog_hair_strict`, `game_fog_own_distance_behind`, on).
- **No black grass without DLSS** (Settings, "Ambient occlusion sized for your eyes", on, radius 0.3 m - `[render] ao_vr`,
  `ao_vr_radius_m`): the game's ambient occlusion is sized for its camera high above, so from eye level dense grass a metre away went
  fully dark and the see-through grass cards turned black. Its radius now fits our eyes - in VR first person and in the flat game's
  first person too; the game's strength, blur and the rest stay its own.
- **Valve Index controllers vibrate** (Settings > Vibration, "Valve Index frequency", 170 Hz - `[openxr] haptics_index_frequency_hz`):
  every pulse went out without a frequency, which the Index driver plays as nothing. Other controllers are unchanged.
- **Crash fix in the Frozen Tundra** (`[game_patches] effect_listener_guard`, on): the game called its effect-ended listener for an
  effect that was already gone and crashed; that one call is skipped now.
- **The game's videos on a big screen** (Settings, "Videos on a big screen", on - `[cinema] world_screen`): the intro, the act videos and
  the ending play on a 6 m screen standing 5 m in front of you instead of the flat picture; F11 places it again, the laser works on it.
- **Props have weight** (Settings, Weapon Weight, "Props have weight: a tick for a cup, a thud for a barrel", on - `[weight] prop_heft`):
  each knockable prop weighs what its kind and size say - a cup 0.18 kg, a chair 9.8, a barrel 48 - so a light poke sends a cup
  flying and a sword barely shifts a barrel, and the hand feels a tick or a thud (it needs the new weight library, which
  this installer brings).
- **Your weapon meets your own shield** (Settings, Weapon Weight, "The weapon strikes your own shield", on - `[weight] shield_collide`):
  the weapon in one hand stops on the shield on your other arm and slides along it, shaped by the game's own shield model, with a knock
  in both hands and the game's block sound on a hard blow. Only drawn, felt and heard - never an attack or a block. F4 only.
- **The Amazon's, Paladin's and Druid's fingers bend at the knuckles** (Settings > Fists, "Fingers bend at the knuckles, not in the palm",
  on - `[fist] from_knuckle`): their hands have a bone inside the palm, and bending it folded the palm in half - twisted knuckles, the
  thumb across the index. The other heroes' hands are the same as before.
- **The head's shadow in the flat first person too** (Settings > Body, "... and in the flat first-person views", on - `[arms]
  head_shadow_flat`): flat F3 and VR F1 drawn as a flat window kept the head out of the shadow; now it casts its shadow there as in F4.
- **Bow: a fire arrow flies with one flame** (`[bow] arrow_flight`): an elemental arrow (Fire, Ice, Magic...) is left to the game whole,
  so its flame no longer flies on a second path; plain arrows, bolts, Multiple Shot and Strafe are drawn on the shot's line as before.
  Drawing the elemental ones too has its own switch, off (`arrow_flight_elemental`).
- **New option (a test): wrist medallions drawn by the game's own models** (Settings, the medallions' Look, "Drawn by the game's own
  models" - `[hud] wrist_look=2`): the medallions drawn by the game from its own potion models, a glass dome on a metal base; D2R VR
  Settings makes the models from your game when you pick it. The Look is on the headset's settings panel too (HUD page, live). The
  mod's 3D glass balls stay the default.
- **New defaults - the settings we play with** (each still has its own control in Settings). The update gives a settings file you
  changed these values too, once (`[support] serg_settings_0216`); your own places, sizes, calibration and the rest stay yours, and
  what you change back afterwards stays:
  - Item labels and the names over NPCs drawn by the mod, sharp, and the game's own copy not drawn under them (`[hud] labels_own`,
    `npc_names_own`, `own_labels_drop_game`).
  - Moving during special moves (Zeal, Double Swing...), the quick blow striking faster than the animation, and in the 2D views the
    swing not stopping the hero, with strafing after each blow for every weapon (`[gameplay] move_during_skills`, `quick_blow_faster`,
    `flat_attack_path`, `flat_move_while_attacking`). In co-op the host's values decide these, as before.
  - Barbarian: the next leap aimed in the air, the camera rising 30 % of the leap's arc, monsters thrown apart where you land
    (`[gameplay] leap_air_aim`, `[body] leap_camera_up_pct`, `[weight] leap_landing_scatter`).
  - The shield put away and drawn from behind the left shoulder (`[hands] shoulder_draw_shield_stow`); thrown weapons no longer hit by
    touch (`[gameplay] melee_touch_thrown` off).
  - The swing timer off, the map no longer made big by a laser click or zoomed by the stick (`[hud] swing_timer`, `map_click_big`,
    `map_stick_zoom`); the layout icons over the menus on (`[render] ui_band_corner_icons`).
  - Auto graphics tuning on, foveated rendering at its strongest, the shadows drawn once a pair, the Quality preset also setting the
    game's own graphics options (`[autotune] enabled`, `[render] foveated_strength`, `shadows_once_a_pair`, `preset_game_options`).
  - F3 at full width with the game's own sky and fog round it (`[table] full_width`); the game's own depth fog, the fog eased in, no
    fog in caves (`[render] game_depth_fog`, `[fog] ease_in`, `caves`).
  - **Your other D2RMM mods are no longer loaded with D2R VR by default** (`[mods] merge_data_mods` off): tick "Load my other mods with
    D2R VR (D2RMM)" in Settings to have them back.
- **Bow: pass it to the other hand by grabbing it, on for everyone** (Settings, "Bow: pass it to the other hand by grabbing it" -
  `[bow] swap_by_grab`): squeeze the free hand's grip at the bow's grip and the bow is in that hand - the string, the draw, the aim and
  the quiver go with it; the hand is remembered for next time. Every bow and crossbow feature is on in this version - please tell us
  how it shoots.

## 0.215.0

Fixes: big lags on weaker PCs, no more hang when you apply the video options in VR, the sky no longer cut to a circle with DLSS, and the
menus without the game's dark backing.

- **Big lags on weaker PCs: D2R VR no longer builds its effect shaders in the background when its own effects are off, and never uses
  all CPU cores for it** (Settings, "Build the effects' shaders only when needed", on - `[render] fx_lean_build`): every new picture size
  started about 50 shader builds on all processors but one, and the sizes built before were warmed again, even with our sky, fog and
  ceiling off - a 6-core PC with a GTX 1650 fell to 1-4 frames a second. Now our effect is built only while something of it is on,
  never for other sizes in advance, on one or two threads at the lowest priority. Also: two log lines repeated every frame with
  `[weight]` off now come once.

- **Fix: the game no longer hangs a few seconds after Apply in its video options in VR** (crash reports of the last days, two passes,
  `DEVICE_HUNG`): with a render size in force the game resized its picture to its window in the middle of a frame, and a part of that
  frame was then drawn into the freed picture. That one resize is left out while the picture already has the render size, and the
  render size is asked for again half a second later, between frames (Settings, "... and the game's Apply keeps the picture's size",
  on - `[render] apply_keep_size`). The graphics card also finishes its queue first at every Apply, resize or DLSS release now, in every
  render type (`[render] resize_drain`, on; before only with one pass).
- **Fix: with DLSS on, the game's sky no longer shows only inside a circle** (fog before the effects): DLSS draws the scene into a part of
  its pictures, and the fog's distances were worked out over the whole picture, so off the middle the sky counted as far ground and got
  the fog's colour.
- **Fix: the menus without the dark backing** (Settings, "Menus without the dark backing", on - `[render] menu_unveil`): while a menu
  or a panel (the inventory, the stash, a trader...) hangs in front of you, the see-through dark layer the game lays under it is taken
  out - no dark frame round the panels, no strip above the tabs, nothing below the toolbar; the world shows round them. Tooltips keep
  their own background. Untick it to have the menus as the game draws them.
- **Menus laid out 16:9 without the dark frame** (the 0.214 option, off by default - `[render] ui_band_16x9`): only the 16:9 band is
  shown in front of you and the game's dark layer is taken out; the laser, the layout icons and the mouse pointer follow the band.

## 0.214.0

Two passes by default, so the graphics card no longer hangs in one pass, and the game's own render code runs faster.

- **Native two passes is the default** (Settings, "3D in the headset"; `[stereo] native_replay=0`): last week's top crash was the
  graphics card hanging (DEVICE_HUNG) while it drew Native one pass's second eye. Every quality preset (Potato, Low, Medium) now picks two
  passes. An update moves a kept settings file from one pass to two once (`[support] two_passes_0214`). **Native one pass is still in
  the list**: try it if your processor is too slow for two passes. If the game hangs with it, the next start draws two passes by itself
  and the log says why (`[stereo] replay_hang_fallback`, now on).
- **The game's own render code runs faster** (Settings > Performance > "The game's own render code", six ticks, all on - `[game_patches]`;
  ported from D2R VR Unleashed, bearstonem/d2r-pcvr, MPL 2.0): the transparent pass checks its flags first, no profiler lock and no debug
  name on every draw, no debug selection walk, and with two passes the sun's shadows and the visibility test are done once for both eyes.
  On our test PC, "No debug name for every draw" alone went from 90 to 115 fps, and with all six, two passes are nearly as fast as one
  pass was.
- **Crash fix: hosting a co-op game no longer closes your game when your friend hits a monster** (either side hosting, the joined
  player's first blow): the host's hit outcomes (the swing timer, `[multiplayer] share_hit_outcomes`) were sent from the mod's own timer
  thread; they go from the game's own thread now, as 0.212.3 did for the joined side.
- **Spells go along the hand while you walk** (`[hands] spell_aim_walking`, on): a Bone Spear or any other flying spell cast while
  walking went into the nearest monster instead of where your hand pointed.
- **Belt refill (Y) works only with the inventory open on its own** (`[belt] refill_inventory_alone`, on): next to the stash, the cube or
  a trader, Y does what the game does again.
- **Fog before the effects in full-width F3 too**: fire stays bright, and far trees, grass and hair get fogged, as in F4.
- **Fix: less grass in one eye at a 2048 x 2048 render size** with the lens mask on (Potato turns it on): the mask was laid on the game's
  2048 shadow maps too, so each eye's shadows, and the grass lit by them, differed. Only the scene's depth (the one with stencil) gets
  the mask now. The lens mask's margin and the nose strip have their own keys (`[render] lens_mask_margin_px`, `lens_mask_strip`; as before).
- **New option: Menus laid out 16:9** (Settings, off by default - `[render] ui_band_16x9`): the game lays out its interface in a 16:9
  band while the inventory is open, so on a headset's tall picture the stash or a trader and the inventory fit side by side, as on a
  wide monitor; in the world the interface stays as before. The log says when it is on, and once a minute how far the laser reached
  over the 16:9 menu. *Layout icons over the menus (F4)* (`[render] ui_band_corner_icons`, off) put a square and a 16:9 icon over the
  menu's top right corner to switch it right in the game.
- **Experimental (off): move during special moves** now walks through Zeal and Fury in the flat game too (the game had dropped our
  walk command on the client).
- New switches that ship off (as before): spells aimed where you look instead of along the hand (`[hands] spell_aim_by`), townspeople
  turning their heads to you (`[world] town_heads_look`), and a one-pass fence gate for
  the hang hunt (`[stereo] replay_fence_gate`). The 3D character creation and its name keyboard aren't finished: off, and hidden in Settings.

## 0.212.3

A co-op hotfix: joining a friend's game no longer closes your game.

- **Crash fix: the game closed 2-15 s after joining someone's TCP/IP game** (since 0.210, with the swing timer on - the default): the mod
  asked the game's network from its own timer thread and the game stopped itself (`ASSERT(Thread::IsAppThread())`, exit code
  0xE0000001). The host rules, the swing timer's hit outcomes and the attack path now talk to the network from the game's own thread.
- **A debug step no longer hides the sky**: `[debug] patch_hunt` (Ctrl+F8, a hunt for floor patches) is put back to 0 when the game starts -
  left in the ini it kept the sky, fog, ceilings and distance blur off from one game to the next, with nothing saying why.
- One pass (Native one pass): new switches for a picture squashed into stripes on some PCs (Settings > Stereo, both under the one-pass
  tick; the camera read again when the graphics card needs it - off for now, and the position buffers - as before). The log says every
  10 s how many camera values the game wrote after we copied them.

## 0.212.0

More frames: the game window no longer stays bigger than the VR picture.

- **The square game window follows the VR render size** (Settings, "Square game window", `[openxr] square_window_follow`, on): the
  window is made as big as the picture the headset gets - smaller if your monitor can't hold it, never bigger. Until now it stayed
  1920 x 1920 while the picture was 1536 (or whatever Auto chose), and part of the game's frame followed the big window: on our test
  PC, Medium at 1024 went from 79 to 108 frames a second.
- **Our own measuring costs less**: the render bench's bookkeeping on every draw is cut (about 0.8 ms of the processor a pass).
- **Auto tunes for the headset's real rate**: it aimed at the slowed-down rate SteamVR reports while the game can't keep up (it said
  "22 Hz" and changed nothing); now it aims at 90 / 120 Hz. Its order: the render size down to 1600, then eyes by turns, then the
  preset (Low, Potato); and when a step reaches the target with room to spare, the size climbs back up (eyes by turns often holds
  the rate at a much bigger size).
- **PS VR2 eye tracking for foveated rendering** works: the gaze is asked of SteamVR when the session starts (it never was), so the
  sharp centre follows your eyes. Needs PSVR2 Toolkit's eye tracking and SteamVR's "Share eye tracking data".
- **Foveated rendering: blur the coarse pixels** (new, off): the blocky periphery is smoothed by an effect of its own.
- **The hand map on PS VR2** (and at small render sizes): the game's map is found and stays in your hand, not in the sky.
- **The flat game's map**: its own keys to turn it, centre it and zoom in and out; a thin or ring compass.
- **Experimental: move during special moves** (Settings > Mechanics, *Move during special moves*, off - `[gameplay] move_during_skills`):
  with W A S D in the monitor's F2 / F3, or the stick in VR F4, the hero keeps moving during Zeal, Fury, Double Swing, Frenzy and the
  one-blow special moves (Bash, Stun, Berserk, Concentrate, Sacrifice, Vengeance, Power Strike ...). The skill keeps its number of
  blows, animation, attack speed, mana and damage; each blow goes to the monster before the camera when it lands (F4: the one your
  swing started on), else into the air. It changes the game's rules; in a TCP/IP game the host's box decides.
- **The swing does not stop the hero** (`[gameplay] flat_attack_path`) is now the plain Attack and the Throw only: until now it also
  took every skill that plays the attack animation (Bash, Zeal, Berserk ...) - those are on the new box. In VR F4, Quick blow still
  lets you move through the one-blow skills as before.

## 0.211.0

The fog fixed, and a crash fix for Native one pass.

- **Fog before the effects is on again** (Settings > Fog > "The fog before smoke and fire"): far trees, bushes, grass and hair are now
  fogged with the rest - no more dark speckles through the fog - while torches in front of you stay bright. A slider sets the distance
  from which the fog covers everything whole (`[fog] game_fog_cover`, 200), and another the height of the sky's fog band.
- **Quality presets no longer switch the fog option**: picking Potato, Low or Medium leaves "The fog before smoke and fire" as you have it
  (0.210.1 turned it back on and showed "Custom").
- **Crash fix: a graphics-card hang with Native one pass**, most often right on an area change (`[stereo] replay_alloc_guard`): the game no
  longer reuses the memory of its work while the second eye still draws from it.
- **Crash fix**: the game no longer closes when the settings are reloaded or the 2D view is switched with the skill wheel set up.
- **Belt refill key** (Controls > Belt refill, on; Y on the left controller and on the keyboard): with the inventory open, point at a
  potion and tap Y - it goes into the belt; hold Y - the whole belt is filled. B still closes the inventory.
- **The flat game: a pick-up key** (E) and Alt shows the items' hitboxes (`[input] flat_pickup_key_on`, `flat_item_hitbox`); the key can
  be changed with "press a key" in the in-game panel, and a gesture can press a keyboard key.
- **Cave ceilings back at their own height**: D2R VR Unleashed's ceiling top over the level's highest floor is removed (it put ceilings
  in the wrong place), and a ceiling never comes lower than 1 m over your eyes (`[ceiling] min_headroom_m`).
- **Monster plates**: the plate's box follows its plate and goes with it.
- **Potato**: the Potato light in the game's own colours is on.
- **The hand map at small render sizes** (1024 and under): the game's map is found and stays in your hand, not in the sky.
- **The monitor**: D2R Loader's console fits the window again; the lens crop has its own switch (off).
- Known: D2R 3.4 came out on 2026-11-09; D2RLoader says it is not fully tested with it yet - press OK and play.

## 0.210.1

- **Fog before the effects ships off** (Settings > Fog > "The fog before smoke and fire"): the game's own fog as in 0.209, which
  hides far trees cleanly. The new fog is still there to tick.
- **Known issue**: with the fog before the effects on, far trees can show speckled through it against the sky (mostly VR F4); to be
  fixed in the next versions.
- **Draw distance by hand again** (Settings > Performance): room rings, the models' radius and the big objects' radius,
  each its own slider, beside the one Draw distance slider on Home.

## 0.210.0

Fire stays bright in the fog, the game's own day and night, and many fixes from today's tests.

- **Fog before the effects** (Settings > Fog, `[fog] game_fog_before_fx`, on): the fog is laid on the lit world before the game adds
  its fire and effects, so a torch in front of you stays bright. Branches, bushes, hair and far fires are fogged by their own
  distance, so far trees no longer show through. The fog's step costs about 0.1 ms on the graphics card.
- **The game's own day and night again**: the lighting follows the game's clock (in Act 1 and Act 2 it stayed day or night).
- **The fog's colour by the game's time**, per act, for day, dawn, dusk and night; a new **Fog** tab holds every fog setting, the
  game's fog and our old fog each in its own block, picked by one selector.
- **Draw distance slider** is back (1 near - 7 far, default 2 = Medium).
- **Holes in the world patched** (`[holes] patch_world`): the camp bridge's ramps and their sides in Act 1, in every view.
- **Dungeon floors join up** along the way you come (`[render] room_stitch`, from D2R VR Unleashed) in every view, and the game's cave
  ceiling stands over the level's highest floor (`[ceiling] top_from_level`).
- **Monster plates in every view**, with depth sliders for the HP bar in F2 and F3; talking to an NPC no longer pulls the view back.
- **The flat game: a bow or a throw goes exactly into the crosshair** (`[input] flat_shot_at_crosshair`), and an arrow goes where you
  aim as it leaves the bow (`[gameplay] shot_at_release`; in co-op the host decides).
- **Co-op: a body in your hand is seen by everyone**, and blows that knock down or shove (`[multiplayer] pose_share_grab`).
- **Left-handed mode** (Controls > Hands and the headset's Controls tab, `[hands] left_handed`, off): the two controllers swap, VR F4.
- **The monitor shows one clean eye**: only what the lens shows, fitted to the window.
- **Potato**: transparent leaves and ground decals drawn right; the lens mask is on in Potato (2-4 frames more on PS VR2). The Potato
  light in the game's own colours is there (Performance > Render cost), off for now.
- **The headset's Video page**: the rows no longer overlap.
- **Crash fix candidate**: a frame is not replayed when the game reset its command lists first (`[stereo] replay_reset_guard`).
- Removed: "near misses still hit" and "the left stick walks where the left controller points" (not wanted).
- **Known issue**: with the new fog before the effects, far trees can show through the fog as dark speckled shapes
  against the sky (most seen in VR F4). It will be fixed in the next version; until then, untick Settings > Fog > "The fog before smoke and fire"
  for the game's own fog as before, or pick the old fog (Fog drawn by: our effect).

## 0.209.0

Gestures: draw a shape in the air and its skill is cast.

- **Gestures in the game** (VR first person, F4; `[gestures] engine_in_game`, on). They are recorded and recognised inside the game,
  so no BodyWalk window is needed. The engine is `d2r_vr_gestures.dll`, which Setup puts in the mod's `d2r_vr_libs` folder.
  - **The skill panel's Gestures tab** (right stick, `[openxr] gesture_overlay`): record a gesture, record it again, clear it, and
    bind it to a skill or a game action (town portal, potions, panels). Gestures are kept per class.
  - **In play**, a stroke drawn with a trigger held (both triggers by default, `[gestures] engine_pen`) that matches a gesture
    casts its skill the game's own way: its skill button is pressed, or the skill is put on the spare slot first. The trigger
    still does what it does in the game.
  - **The rune and the trail** (`[openxr] runes_draw`, on): the gesture's picture hangs in front of you and lights up as your
    hand draws it, and your hand leaves a glowing trail.
- **VR F3, full width** (Settings > Camera > F3 The game on your floor, `[table] full_width`, off as it comes): F3 is not cut at the
  board's edge. The game's own sky dome and fog go all round, as in F4.
  - **F3 draw distance** (`[table] draw_distance`, 0 = as the other views): F3's own distance, with more room rings because you
    look down at the tiles.
  - Both are also on the headset panel's new F3 page (from the View page).
- **Item descriptions with our own hover names**: with `[hud] npc_names_own` and `own_labels_drop_game` on (both off as they come),
  the inventory, stash, vendor and cube showed no item description. Now we draw only a one-line name in the world. The game draws
  every tooltip with a menu open, and every tooltip of more than one line.
- BodyWalk Portable is still 1.83, as in 0.208.

## 0.208.0

A performance release: more frames per second on every graphics card, and new quality presets for weak ones.

- **Both eyes from one game frame again** (`[stereo] native_replay`, on): the game draws its scene once, and the right eye is that
  same pass replayed with the right eye's camera on the graphics card. Since 0.203 the game drew its whole frame twice. On a
  test PC: 61-65 -> 75-85 frames a second.
- **Render type, five choices** (Settings > Stereo 3D and the headset's Video page): native one pass (the default), native two
  passes, native eyes by turns (the other eye made from depth), FlatVR stereo, FlatVR depth.
- **Quality presets: Potato / Low / Medium** (Medium for new players). They are on Settings' Home tab, the Performance tab and the
  headset's Video page (long press on the right stick click):
  - **Medium**: the game's full frame;
  - **Low**: only the game's lighting, sun shadows and tone map (no grass lighting, water / glass / hair, ambient occlusion, bloom
    or reflections), and the lens mask and shadows once a pair below;
  - **Potato**: the world lit evenly, with no sun shadows or torches, and a brightness slider (another one for caves and
    dungeons). On a weak test card (100 W limit, 2880 px, 120 Hz) it ran at about 90-95 frames a second.
  - All three keep the game's own fog and sky, 2 room rings and the wrist medallions. Models are drawn to 150 on Potato and Low,
    210 on Medium; big objects to 200 on Potato and Low, 600 on Medium.
- **The game draws the fog and the sky in every preset** (`[fog] game_fog`, `[sky] game_sky`), as it draws them on the monitor.
  The fog matching is removed (`[fog] game_fog_match`): it broke the game's fog.
- **No Draw distance slider any more**: seeing farther than a player on the monitor is an advantage the game doesn't give. The
  presets set the distances.
- **The game's hover outline is left out** (`[render] game_outline`): it only cost frames.
- **Less CPU in our graphics hooks**: each feature hooks the game only while it is on. The cost was 0.08-0.5 ms a pass, now
  0.08-0.28 ms.
- **Flat F2 / F3:**
  - the hit lands up close (`[input] flat_body_target`): the click goes to the monster, NPC or object the crosshair's ray meets
    first, so no more swings at the floor behind a monster;
  - in F3 the arms tilt with the crosshair (`flat_aim_tilt`).
- **Left-hand grips fixed:**
  - a weapon in the left hand no longer sits turned by about 30 degrees, and it passes between the hands again;
  - the right hand takes the hilt above the left one;
  - taking the sword from the left hand no longer twists the right arm.
- **Fixes:**
  - a crash from an editor's dot-files in data mods (they are no longer merged);
  - the headset brightness tip no longer names SteamVR.
- **For trying, off as it comes:**
  - Auto (`[autotune] enabled`: a button that measures the frames and lowers the render size, then the preset, then the size again);
  - foveated rendering (`[render] foveated`; greyed out on graphics cards without variable rate shading, where it can't work);
  - the lens mask (`[render] lens_mask`: what the lenses never show is skipped) and shadows once a pair
    (`[render] shadows_once_a_pair`: the right eye uses the left pass's shadow maps), both on with Low and Potato;
  - wrist medallions drawn only where they are (`[render] phantom_rects`).
  - The in-game gestures stay out of this release.

## 0.207.0

- **Hits land again on every class** (`[gameplay] quick_blow`): quick blow moved the blow to a frame the game never checks, so
  one-blow attacks - the Amazon's sword, most single weapons - dealt no damage. Now the blow is on the attack's own start frame, read
  from the game's animation data, for every class and every attack; dual wield keeps its second blow.
- **Our own monster plate, on** (`[hud] monster_names_own`): over the monster's head, laid out like the game's - the name on the red
  life bar in the game's Exocet small caps, the type and rank under it, the immunities in their colours, elite and unique colours and
  frame; the game's plate hidden. With `[hud] ordinary_mob_bars` on, ordinary monsters get no plate. Item labels and NPC names of our
  own stay off.
- **Crash fixes:**
  - no GPU hang after applying video options in VR (`[render] resize_drain`, crash reports 229, 267, 273);
  - OpenXR layers that crash the game are switched off for the game only (`[openxr] block_crash_layers`, ReShade's layer - report 278);
  - quitting with Virtual Desktop no longer crashes for updated installs either (an update that kept `end_session_on_exit=0` turns it
    on once - reports 280-284).
- **Settings helps when the game freezes:** it warns about troublesome OpenXR layers (ReShade, neurorunner, Quad-Views-Foveated, OpenXR
  Toolkit) and MSI Afterburner's on-screen display (`[support] layer_warning`); after the graphics card stopped it offers DLSS off,
  frame generation off, a lower render size and a driver update, each a click (`[support] hang_advice`).
- **The second hand slides again on a staff, spear or polearm**, held in either hand (broken since 0.170), and a sword, axe or mace is
  taken by the second hand on its hilt (`[weight] grip_hilt_only`).
- **A weapon alone in the left slot is drawn in the left hand** that holds and swings it (`[hands] left_slot_drawn_left`).
- **Floor pick-up:** an empty hand picks up with the grip alone, a hand holding a weapon with grip + trigger
  (`[weight] grab_items_empty_grip`).
- **Swing timer says why a touch was no attack** (`[hud] swing_timer_reasons`): too slow, the shaft, the wrong way.
- **A skill put on the spare slot is pressed once the game shows it there** (`[gestures] skill_link_settle`): body-action skills from
  BodyWalk (jump -> Leap ...) no longer lose their first cast.
- **Tried in test builds, off as it comes:** gestures recorded and cast inside the game (the GESTURES tab, `[openxr] gesture_overlay`,
  `[gestures] engine_in_game` - next build), the air-aimed leap (`[gameplay] leap_air_aim`), the game's old labels layer removed
  (`[hud] own_labels_drop_game`).

## 0.206.0

- **Freeze at an item or NPC label fixed** (crash reports 230, 247, 259, 260, 269): with a large VR picture (`vr_resolution_px` 2880 and
  more) the game's hover label got a negative width and its text wrap never ended. The label now gets the picture's width.
- **Night crashes fixed** (crash reports 261, 270, 271): the video memory check no longer keeps an adapter another module may have
  released; the laser no longer moves the game window or sends it mouse input before the game's menus are up.
- **A GPU device-lost fixed in the effect runtime without ReShade** (crash report 276): an effect texture uploaded again freed its old
  upload buffer while a queued copy still read it; it now waits a few frames like the runtime's other buffers.
- **Old game data said loudly** (crash reports 272, 275): when D2RLoader finds game data older than 3.x, the log and the Settings Home tab
  say to run Scan and Repair (Battle.net) or Verify (Steam).
- **Headset Melee tab in two pages, Touch and Attack.** Attack holds quick blow, the faster attack, Direct hit and the swing timer.
- **Direct hit with four choices** (headset Melee > Attack and Settings > Strikes): Off / Two-handed extras (only a two-handed swing's
  further monsters - as 0.204 shipped it) / By the rules (the first touch too) / Always (not recommended). New key
  `[gameplay] melee_direct_scope`.
- **Strike statistics** (`[stats] strike_stats`): blows this session and all time, per weapon with their speed and force - a Stats page in
  the headset and a Stats tab in D2R VR Settings.
- **Allies' portraits under the map in your hand** (`[hud] allies_place`, on): choose one place for the mercenary, the summons and the party
  - the game's row at the top, a grid under the map in your hand, or tiles on the right wrist (portrait, name, life). The game's portrait
  row is no longer cut off when moved into view; the mercenary's real name.
- **Swing timer with the damage** (`[hud] swing_timer`, on): after each attack a ring in the middle of the view fills until the game lets
  the next attack in (red: too soon, amber: last frames, green: go), with the blow's outcome inside - the damage, a crit, miss or block.
- **Flat game: the map left, centre or right** (`[hud] flat_map_place`), and no map over menus.
- **No crash on quit with Virtual Desktop** (`[openxr] end_session_on_exit`, now on): the headset session ends at quit and the runtime's
  handles go at the process's exit.
- **Playing without controllers** (on, for testing): when Quest switches to hand tracking or the controllers drop out, the wrist medallions,
  the hand map and the laser stay where the hand was (`[openxr] hands_kept`); a tracked bare hand places the arm (`bare_hand_poses`); Insert on
  the keyboard opens the skill panel / headset settings (`panels_key`); Esc reaches the game so you can quit (`game_front`).
- **FlatVR never gets a NaN** from D2R VR: when the game camera is missing, the last good head and pose are held.
- **Tried in test builds, off as it comes:** our own sharp item labels and names over monsters and NPCs (`[hud] labels_own`,
  `monster_names_own`, `npc_names_own` - still in work), touches paced to the host (`[gameplay]
  swing_pace_joined`).

## 0.205.0

- **Crash reports carry the small dump**: D2R VR Crash Reporter ticks "Also send the small crash dump" as it comes. The dump holds the
  threads' call stacks and the loaded modules (the small kind FlatVR and BodyWalk send), not the game's memory; you can still untick it.
  Three freeze reports in a row came without it, and the freeze could not be found from the logs alone.

## 0.204.0

- **Quick blow is the default**: VR F4 plain attacks land on the animation's first frame, the swing never stops the hero, the touched
  monster counts as in reach - through the game's own attack (skills, mana, the roll, damage stay the game's). Direct hit stays By the
  rules, now only for a two-handed weapon held in both hands: the further monsters of one swing get the direct hit (the cleave), the first
  is the game's quick attack. The headset's Melee page has a "Quick blow" tick (on) in place of "Direct hit by the rules" (Direct hit:
  Settings > Strikes). Setup turns quick_blow=0 into 1 once in a kept d2r_vr.ini ([support] quick_blow_0204). In co-op the host's tick
  holds for everyone.
- **The log counts every blow**: once a minute "melee touch: this session so far - N touches handed to the game ...; quick blow: N blows
  moved to the first frame ..." (the per-blow lines stop after a few).
- **Direct hit keeps your skill**: a touch whose press is a skill - a melee skill armed with its button (`[gameplay] melee_skill_armed`), or
  a skill on the attack slot (Zeal, Bash, a spell on A) - is the game's own attack, so the game casts that skill (its mana, damage and
  effects). Before, in "Fully on" an armed skill was skipped (the wrist icon stayed, no mana spent), and in both modes a skill on A became the
  plain attack. Single player and the host; a joined player already worked this way.

## 0.203.0

- **Off as it comes (tried only in test builds)**: the 2D settings panel ([hud] game_menu_settings; F10 opens it, [hud] game_menu_key), Auto
  graphics tuning ([autotune] enabled), the headset session ended at quit ([openxr] end_session_on_exit). The sky and fog as before: our
  own (Settings, Sky: "Sky drawn by" / "Fog drawn by").
- **Flat map**: zoomed out with -, it stays zoomed out (it snapped back a few frames later); the compass strip (N / E / S / W) over the turned
  map, as in VR.
- **The game-drawn dome**: no circle where its zenith cap meets the band (the cap fades into the band the way our old sky lays them).
- **Sky and fog chosen apart** (Settings: "Sky drawn by" and "Fog drawn by" instead of one selector): the game's dome with our fog, or our
  sky with the game's fog ([sky] game_sky and [fog] game_fog, as the plugin always read them).
- **The game-drawn dome's zenith without the fan of triangles**: the top is a cap laid like our old sky's zenith (one atlas, shared/sky_atlas.h);
  the domes of all five acts made again.
- **No ReShade at all**: D2R VR draws its sky, fog and cave ceiling itself (its own D3D12 runtime) and never loads or joins a
  ReShade - not ours, not a player's own dxgi.dll ReShade, which is left as it is (our folders are taken out of its ReShade.ini).
  Setup moves a kept d2r_vr.ini off ReShade once (no_reshade=0 / native_effects=0 become 1). Fixes the hang at the title screen
  when a player's own ReShade rebuilt our effect in its present (crash reports 231, 232, 251).
- **Sky without ReShade at a new picture size**: a size taken while the effects were still being built is built at once (the sky
  stayed at the old size on a GTX 1650).
- **Crash fixes**: the weight library's world made and dropped by two threads at once (row 248); the arms no longer read the ini
  file every tick; GPU fault files hold only this run (the reporter quoted an old crash); the replay's fence waits no longer end on a
  stale wake; `[openxr] end_session_on_exit` (off): quitting to Windows ends the headset session first (the exit crashes, group A).
- **Who hosts decides the cleave** (`[gameplay] melee_direct_client_cleave`, now on the Mechanics tab): in TCP/IP the host's box holds
  for every joined player; no more refused asks filling the host's log (manager PC team).
- **2D in-game settings** (`[hud] game_menu_settings`, off): a "D2R VR settings" button in the flat pause menu with the 2D keys and the
  host's rules; the host's rules list on Home and with the console command `vrrules`.
- **Map**: two sizes in the hand (orb and the big map, `[hud] map_two_sizes`); in the flat game - and + zoom the map out of its circle
  and back (`[hud] flat_map_zoom`).
- **Allies back on the map** (`[view] own_hotkeys`, Home > View keys): F9 - F12 are the mod's keys only - the game no longer gets them.
  With the game's default keys each F11 (recentre) / F12 (next view) also switched its map's "Show Party" / "Show Party Names" off and on,
  and with them off the party members vanish from every map, VR and flat. If an ally is still missing: the game's Options > Automap >
  Show Party on (the log says at the start when it is off).
- **Show Party / Show Party Names from the headset** (`[openxr] headset_map_party`, on): the headset settings' Co-op page has a row "The
  game's map shows" with two switches, Party and Names - the game's own Options > Automap settings as the game has them now; a press is
  the game's own key command for it, so the game flips it and keeps it, as from its menu. No keyboard and no game menu needed in VR.
- **Paladin aura rings** at the feet by default (`[render] aura_lift_pct`).
- **Direct hit: each hand strikes with its own weapon (two weapons)** (`[gameplay] melee_direct_by_hand`, on): in single player and as the
  host, with a weapon in each hand, a direct blow of the left-hand weapon is the game's own "Left Hand Swing" (the left weapon's damage
  and properties); before, every direct blow was the right weapon's, because the game alternates the two on its server and the direct
  call skipped that. So you pick the weapon for the monster: one freezes, the other burns or poisons - strike with the hand whose
  weapon suits it.
- **Auto graphics tuning** (a new box, off as it comes, `[autotune] enabled`, Settings > Performance): an Auto button on the headset
  panel's Video page (and "Auto-tune now" in Settings). Standing still in the game, it measures the frames a second at the headset's rate,
  tries each of our effects (fog before effects, sky, fog full / light / off, cave ceiling, distance blur, the fog's height), the 3D mode
  (full stereo -> eyes by turns) and the render size one at a time, turns down the dearest per picture lost until the headset's rate holds
  (or half of it), then brings back what still fits. Nothing is written while it measures; Keep writes the result to d2r_vr.ini (the old
  one copied to d2r_vr.ini.before_autotune, the steps in d2r_vr_autotune.txt), Undo / Stop / closing the game puts everything back.
  Frame generation and the game's own graphics options are never changed.

## 0.202.0

- **Crash fixes** found through the first crash reports of 0.201.0:
  - changing a setting while the game ran could end it ("Fatal error - D2RLoader": two threads stopping the skill icons' loader at once);
  - walking backwards could corrupt memory when the game posed two bodies at once (0xC0000374 heap corruption) - each body now keeps its own;
  - leaving a game, the sky dome, the ceilings and the belt potions we place through the game are let go before the game cleans up, so it
    no longer finds leaked assets on its way out.
- **RivaTuner warning**: RivaTuner Statistics Server / MSI Afterburner's overlay can hang the game at its first picture in VR. Settings > Home
  warns while it runs, and the log says so (`[support] rtss_warning`).
- **Monsters scatter when you land a Leap** (a new box, off as it comes, `[weight] leap_landing_scatter`): the monsters round the spot are
  thrown one cell outward by the game's own knockback, and one you land on is pushed aside, so you never stand inside a monster.
- **2D strafe after each blow is off as the mod comes** (it changes the game's rules; your own setting stays if you kept your settings).
- A stall the game recovers from is written to d2r_vr_stall.txt, not reported as a hang.
- **A crash in the mod's own update thread is written down** (d2r_vr_crash.txt and a minidump) even when another crash handler -
  D2RLoader's "Fatal error" box - holds the top place, and the crash reporter now offers a report for it (0.201.0 said "no report").
- **Our answer to your crash report reaches you** in D2R VR Settings: after you sent a report (or your logs), Settings asks the BodyWalk
  server about it at most once an hour - when it opens and when it starts the game - and shows our reply on the Home tab in red until you
  have seen it: what we found, or "fixed in 0.202.0 - please update" with an Update button. The D2R VR Launcher's Settings button blinks
  while a reply is unread. Only the report's number and a token the server gave for it are sent; nothing when both crash report ticks
  are off.
- **The camera can rise with part of a leap** (a player on 0.201: "raising the perspective just a tiny bit would be great for capturing
  that wild, high-flying sensation in VR"). "Camera rises with the leap's arc, %" (`[body] leap_camera_up_pct`, Settings > Body, 0 - 100,
  0 in the settings that come with the mod) replaces the on/off box: the camera follows that share of the leap's own arc (about 3.5 m at
  its top), eased like the arc, the body always under it and the arms on the controllers. Under a cave's or a room's ceiling (the Ceiling
  settings) the eyes never come closer than about 30 cm to it - the rise bends smoothly onto that. An old `leap_camera_up=1` reads as 100.
  F4 only. Test: under_camera_test.

## 0.201.0

- **Crash reports, if you want them**: after a crash, a freeze or a lost graphics card, D2R VR Crash Reporter offers to send that
  game's logs to us - it shows what goes, takes out your PC and Windows names, character names, IP addresses and e-mails, and sends
  nothing until you press Send (Settings > Home > D2R VR, *Offer to send a report when the game closes badly*; off until you tick it;
  *Send logs to the BodyWalk server* sends the Collect logs zip the same way).
- **Your skills on F1 - F8 again**: the views now switch with **Shift + F1 - F4**, so a plain F1 - F8 reaches the game's skill hotkeys
  (Settings > Home > *View keys*, `[view] keys`; *F1 - F4* the old way, *No F keys* leaves them all to the game - F12, Settings and the
  controller still switch the view).
- **Record what you see**: the panels you see in the headset - inventory, trader, stash, map - are drawn on the monitor's picture too, so
  a screen recording shows them (Settings > Home > Monitor (screen recording), `[render] monitor_panels`).
- **Reflections in the right place**: puddle and blood reflections are worked out for each eye, so they lie in the puddle instead of
  floating above it (`[render] reflections_per_eye`).
- **2D views**: the swing leans toward where the camera looks - look down at a small monster and the blade comes down onto it
  (`[body] attack_lean`, drawing only); in flat first person (F3) each weapon kind can be moved in three axes so a big axe no longer covers
  the middle of the screen (Settings > UI: F3 eyes > *Weapon in hand (F3)*, its own `[flat_weapon_<kind>]` keys, all 0 until you move
  them); a two-handed weapon keeps both hands on its grip.
- **2D views, experimental: the swing does not stop the hero** - on a new Settings tab, Mechanics (off by default): with W A S D held
  the hero keeps walking through his attack's full animation; a blow then goes to the monster you attacked while it stays before
  the camera, else to whoever stands there, or into the air (`[gameplay] flat_attack_path`). It changes the game's rules; in a
  TCP/IP game the host's box decides. From the manager's team.
- **Werewolf and werebear paws** have their own least swing speed, 4 m/s - lighter than a weapon's - so a bare-paw swing counts
  (Settings > Strikes > Hit by touch, `[shapeshift] wolf_min_speed` / `bear_min_speed`).
- **A monster you knock down gets up where it fell**: the game's own knockback moves it to the cell where it lies, so it no longer
  jumps back to fight from where it stood (Settings > Strikes > Attention, `[weight] knock_down_moves_unit`; single player or the
  host; it changes the game's logic, on as shipped).
- **Werebear's wrist medallion** no longer sinks into the fur: it is lifted by how much thicker the bear's forearm is, measured on the
  model (Settings > UI: F4 body > Toolbar in the headset, `[hud] hand_vitals_orb_form_auto`, plus its own Z offset).
- **Act 1 buildings** (barracks, jail, catacombs, cathedral) get a smooth stone ceiling at their walls' top instead of cave rock.
- **Death as a ragdoll comes on for players who kept their settings** when their `[weight] death_ragdoll` is still the 0 it shipped
  as in 0.196 / 0.197 (one you switched off yourself stays off).
- A data mod's extra rows in the game's tables (Reimagined and others) can no longer be read past the end of one of ours.
- **Collect logs packs the last games too**: the logs of the newest three games (their folders under sessions) go into the zip, so the
  game that crashed is there even after you started again (Settings > Home, *Collect logs: the last games packed too*,
  `[support] collect_sessions`; 0 = only the logs folder).
- **Unfinished tests left on by an old install are switched off once**: Setup turns off *Walls stop your weapon / your bare hands* and
  *The weapon does not pass through your own body* when an older version left them on in kept settings; ticked again later, they stay on.
- **Fewer fake crash reports**: the search for the game's height and depth fog reads copies of the game's memory, so a block freed
  meanwhile no longer shows up as a crash in D2RLoader's crash reports, and it changes only definitions where the game's areas have them
  (`[render] game_fog_scan_safe`, Settings > World > *Find the game's fog safely*); the hero check reads a new path safely too.
- Each release keeps the plugin's symbols (`releases\pdb\<version>`), so a crash's place in the plugin can be named.
- The map's orb and the other headset panels no longer show high in the sky in the monitor's picture (only the recording had it).


## 0.200.0

- **Corpses lie still**: a killed monster's ragdoll no longer jumps back to the game's corpse when a menu opens (inventory, map, Esc), no
  longer flickers when several monsters of one kind lie dead (each corpse is found by an anchor - the root of what the game draws - not
  searched for every frame), and no longer twitches while a weapon is held (a kept corpse has one source for its pose).
- **Low life and low mana by how far the vignette closes in** (Settings > UI: F4 body): the red vignette's equalizer - 12 sliders, 60 %
  down to 5 % of your life - sets how much of the view it covers at each step (`[hud] low_hp_cover_eq`). New: a **blue vignette at the
  bottom at low mana** (`[hud] low_mp_vignette`) with its own equalizer (`low_mp_cover_eq`); the red one stays readable over it. The life
  and mana balls on the wrists beat with them (`[hud] hand_vitals_pulse_eq`).
- **Keep moving after each blow in the 2D views** (`[gameplay] flat_move_while_attacking`, any weapon; it changes the game's rule that
  an attack plays to its end): in the monitor's F2 / F3 and the headset's F1 / F2 / F3, W A S D or the left stick walk on the moment the
  blow is out - the swing still lands first, the next attack waits for the game's attack rate. When you host, your setting counts for the
  players who joined you.
- **The corner map turns in more views**: in the headset's F3 (the game on the floor) it turns with your head; in the flat game the
  whole-screen map (Tab) is put in the corner while it turns.
- Flat play: "A killed humanoid falls as a ragdoll" is on the World tab of Settings in flat mode too (it was on a VR-only tab).
- The game's sky dome ships at 1000 m.

- **Barrels and pots break by a hit again with "strike by force" on** (it judged monsters only, so no pot ever broke), and from an easy swing:
  their own least speed, `[gameplay] melee_touch_barrels_min_speed` = 2 m/s (Settings > Strikes, under "Break barrels and pots by hitting
  them"), not the monsters' speed. The hero still breaks them his own way, as with A.

- **Each game's logs are kept for 30 days** (`[support] session_logs`, on; Settings > Home > D2R VR): every game gets a folder of its
  own, *d2rloader\logs\sessions\<date_time>*, with the mod's and D2RLoader's logs and crash reports - the next start no longer writes over
  them, so a problem from a long game can still be looked at later. Folders older than the days (30) go, and the oldest while all of
  them are over the size (2000 MB).

- **The mod backs up your saves** (`[support] save_backups`, on; Settings > Home > D2R VR "Back up my saves"): a power cut while the game
  saves can leave a character or the shared stash as a file of zeros the game cannot load, and D2RLoader's own save backups skip this mod.
  Now your characters, shared stashes and their key and map files are copied into *Saved Games\Diablo II Resurrected\D2R VR Backups\<date_time>*
  when the game starts and whenever one is saved (each copy written through to the disk first), only good files - a zeroed one is never
  copied, and the log names it with the folder of its last good copy. Folders older than the days (30) go, and the oldest while all are
  over the size (500 MB); the newest copy of each file always stays. The game's own save files are only read.

## 0.199.0

- **Direct hit "By the rules" is on as the mod comes** (with the two-handed swing through a group): the first touch of your weapon on a
  monster is a hit at once, no waiting for the game's attack animation or walking up. Then the hero's attack speed counts: a touch on the
  same monster sooner is the game's normal attack; after that only a real swing (speed, force, swing length) is a direct hit again.
  "Fully on" (every touch a direct hit) stays off, not recommended. It and "the game moves what you carry and throw" are now in one block,
  *Strikes > Attention: these change the game's own logic*, with a warning: they make the game's server do what its own rules would not.
  Untick them to play by the game's own rules. Everything else in the mod (hit by touch, weapon weight, ragdolls) is only another way of
  input - the game decides.
- **Pick up by pointing** (`[input] point_pickup`, on; after D2R VR Unleashed v0.3.31): stretch either arm toward an item on the floor -
  the line runs out of your hand along the forearm, up to 2 - 3 m - and its name lights up with a rim (bigger, *UI: F4 body > Item labels on
  the ground > the pointed item's size*) and the hand gives a soft pulse. Then grip held + trigger of that hand, or A, picks up exactly
  that item. With a bow the hand at the string still draws; the hand holding a crossbow picks up by A.
- Settings: checkboxes and buttons far down the list (the end of the Debug tab, the Status tab) did nothing when clicked - fixed.
- **Skills to BodyWalk** (`[gestures] skill_link`, off): your character's skills go to BodyWalk, which can cast one from a body action -
  a jump casts the Barbarian's Leap, for example - or from a gesture. The game casts it its own way. Needs a BodyWalk with Game skills
  (coming).
- The shield put away behind the shoulder is off and out of Settings.
- The old cave light from torches is gone: the cave ceiling is drawn and lit by the game itself.
- Settings: the new texts in all 7 languages.

## 0.198.0

From the test builds 0.197.1 - 0.197.6.

- **Freeze fix**: the laser's instant item tooltips are off for now (`[openxr] laser_tooltips` is ignored): forcing the game's tooltip and
  its comparison could hang the game in its text layout. The tooltip shows after the game's own delay; the comparison with Shift or the
  other hand's trigger.
- **Hang watchdog in every mode**: if the game's main thread stops for 5 s, every thread's stack is written next to the logs
  (d2r_vr_hang.txt) - send it with your logs.
- **Click monsters by the body in VR** (`[input] vr_body_pick`, `vr_body_pick_hand`): the pointer, the crosshair and in F4 the hand pick a
  monster, an NPC, a chest or a portal by its body, not only its feet (as flat F2 / F3 already did).
- **The right-stick overlay in F1, F2 and F3 too** (hold the right stick); F4-only rows are hidden there. Left and Right are one
  **Controls** page now.
- **Settings, Home tab**: "Stereo looks wrong?" - the per-eye angle box and its sliders right on Home, and **"Use an Xbox
  controller (gamepad) in VR"** (the pad drives F1-F3).
- **Per-eye angles by hand no longer double the labels and the interface**: both eyes are drawn as one centred picture and each eye
  gets its own cut. The "Centred" eye cut (`runtime_fov=1`) took each eye from the wrong side - likely the swapped eyes some Quest /
  ALVR players saw.
- **Weapons no longer stop on the belt potions** (with world contact on they were read as walls).
- **A killed humanoid falls as a ragdoll** (`[weight] death_ragdoll`, now on), **also in 2D** along the blow's arc (`death_ragdoll_flat`):
  the corpse stays where it fell. Known issue: corpses can flicker - untick the box if it bothers you (KNOWN_ISSUES #28).
- The log says why held W A S D don't walk in flat F2 / F3 (for the 'WASD stops after a menu' reports).

## 0.197.0

From the test builds 0.196.1 - 0.196.2: monsters you grab, throw and kill behave better (still being worked on).

- **Lifted monsters no longer vanish**: a body you hold or knock away keeps its game unit within the scans around the hero (it dropped out
  of them and the drawn body went with it).
- **A thrown monster lets go once the game has it where it lies**: after it gets up it is handed back to the game's own animation and AI
  only when the game's unit stands under the drawn body (the knockback is asked again until it does) - it no longer walks back from there.
- **The hand never reaches for a swinging body past a hand's length**, and a body back on its spot goes back to the game's animation at
  once (flicker in the grab).
- A test, off: **a killed humanoid falls as a ragdoll** (`[weight] death_ragdoll`): a corpse at rest now lies frozen where it fell (no twitch,
  no pull back), and a zombie's pieces stay with its body instead of hanging in the air.

## 0.196.0

From the develop build 0.195.0 and the test builds 0.195.1 - 0.195.3.

- **Repair all at a vendor works again**: hold the left stick click in a vendor's window - the game's own repair all, nothing else (it
  closed part of the smith's window).
- **Item comparison under the laser only while the other hand's trigger is held** (`[openxr] laser_compare_hold=1`): the tooltip still
  shows at once; the comparison forced on every hover could hang the game on some setups (the inventory freeze).
- **Monsters fall only from a strong and fast blow** (`[weight] knock_down`): a lighter blow or a shove makes them step back; the hero's
  run no longer counts twice and co-op network jumps never count. New sliders: least swing speed (5 m/s) and how hard (80).
- **Druid werewolf / werebear as your body in F4** (`[shapeshift] forms_first_person=1`): the beast's body under you, its eyes at the form's
  height, no view from inside it (after D2R VR Unleashed). Its paws are free hands: the claws close with the grips, and with Grab bodies
  they take, carry and throw - the werewolf 3x and the werebear 5x as strong as the hero (`wolf_strength_pct` / `bear_strength_pct`).
- **Claw hits** (`[shapeshift] claw_hits=1`): in a form each paw strikes by touch as a weapon does - the game's own attack (or the armed
  skill), one recovery for both paws. Needs Hit by touch.
- **The game moves what you carry and throw** (`[weight] grab_moves_unit=1`, with `grab_throw`): a humanoid you carry or throw is put by
  the game's own knockback where you set it down, so it fights from there instead of walking back; everyone sees it. Bosses and big
  monsters stay where they are. Single player or the host only. The spot asked is kept clear of the hero (the knockback stopped at his
  body).
- **The corner map turns with the camera on the flat screen** (`[hud] map_rotate_flat=1`): F2 / F3 flat and VR F2.
- **Party page in the headset** (`[openxr] headset_party`): the players in the game, invite / accept / leave by the game's own buttons.
- **Co-op moves smoother on slow links**: the host learns what the link holds; the receiver plays each player as far behind as needed.
- A test, off: **a killed humanoid falls as a ragdoll** (`[weight] death_ragdoll`; the boss check now reads the monster's own row - in
  0.195.1 every kill was refused as a boss). Its limb pieces still float in the air on some monsters; it stays off until that is fixed.
- Settings: the new texts in all 7 languages.

## 0.194.0

The co-op fix release, from the test builds 0.193.1 - 0.193.3.

- **Fixed: in co-op the other players' heroes moved with the game's animation, not as their players move** (0.193.0 regression;
  Serg: on 0.185 the same two PCs saw each other's hands). Their poses arrived but the skinning was handed a copy of the game's own pose
  for them since 0.192.8 - their heads, arms on their controllers and weapons are drawn again. Tests: head_shadow_test, remote_pose_test.
- **Fixed: the host's poses to a player stopped after the first second** (a slow link, ~630 ms: 52 of 4235 arrived). Every ping now
  carries what the player has had; the host starts each player's relays slowly, speeds up as they arrive, pauses on a stall and
  starts again, sends its pongs outside D2RLoader's callback, and logs per player what went and what came ("to peer N: ... it had ...").
  On a very slow link the moves still arrive at a few a second. Test: pose_share_test.
- **Fixed: eyes by turns drew our labels and overlays twice in one eye** when an eye's view was missing a moment: that eye's overlay
  camera is now built from the other eye moved across the gap (it took the left eye's as it was, 6.3 cm off), and the log says what was
  missing.

## 0.193.0

The release after 0.192.0, from the test builds 0.192.1 - 0.192.43. It ships our old sky and our old fog (`[sky] game_sky=0`, `[fog]
game_fog=0`); the game's own sky and fog and their fixes below stay in Settings for whoever wants to try them, off.

- **The hero's legs in F4 walk where you go**: up to 90 degrees off your facing (ahead, diagonally, straight sideways) the game's own walk
  and run, past it the same cycle played backwards; the hips and legs turn toward the travel, the trunk and head stay on your look
  (`[body] legs_side_game`, `legs_turn`, on). Serg: "the best we have had".
- **VR F1 and F3 are the plain game in 3D**: nothing of ours on the hero, his gear or anyone there - no body, arms, legs, ragdoll or stale
  pose; F2 and F4 as before (`vr/body/pose_views.h`). Test: pose_views_test.
- **Monsters react to your body, on for everyone**: knocked down by a hard hit, a sweep or a push and getting up with the game's own clips
  (`[weight] knock_down`), lifted and thrown (`grab_throw`), keeping their balance when pulled by the hand (`grab_balance`), dragged on an
  impaling weapon (`impale_drag`); heavier bodies by their size; lifted and knocked-down NPCs no longer flicker or vanish.
- **Vibration on for everyone**: hits, spells, touch, low mana, the game's own rumble (`[openxr] haptics_*`).
- **The headset settings' World tab**: contact, monsters react, grab and more on four pages, each live.
- **World contact (experimental, off)**: the weapon and hands stop at walls and props, your own body stops the weapon (`[weight]
  world_contact`, `world_contact_hands`, `own_body`) - labelled "(experimental)" in Settings and the headset; NPCs and your own gear are
  never walls.
- **Settings**: Start BodyWalk / Start FlatVR / Stop FlatVR on Home under the headset's 3D choice; "How many bones a ragdoll counts"
  (`skeleton_bones_max`); a live switch with everything of ours off to compare the frame rate (`[render] bench_bare`, Performance).
- **D2R VR Headset Report** in the game folder (and from Settings' Home): a player whose headset picture is wrong runs it, it collects the
  headset's numbers and D2R VR's files for support.
- **FlatVR without ReShade** gets its picture and depth from the plugin.
- **Co-op: D2R Rooms 0.9.10** - its window's buttons click by the VR ray again (the click map scaled per axis).
- **The wrist medallion** sits on the forearm bone again.

- **Fixed: a monster's plate cut in the middle, half small and half big** (Serg on the small PC: native OpenXR, no ReShade, render 1152 then
  1216). A plate made smaller or set at its own depth is drawn again from a box round it; the box was placed by the plate's rect made pixels with the
  interface scale, and the plate hangs far from the screen's middle, so a scale a few percent off moved the box by more than the plate's width errs:
  the half inside it was drawn smaller, the other half at the game's own size. Now the box is set where the game hung the plate (the anchor call's
  answer), only the plate's offset from it and its size use the scale, and the scale is measured there when the plate hangs off the middle. The
  log says when the game's scale and the measured one differ. Not yet seen in the headset. Test: plate_world_test.
- **The game's sky: the act's own pictures, baked, nothing recoloured** (the default now; Settings > Sky > "The sky's pictures"). Serg: "the
  sky's colouring off completely, only three skies - day, night, and morning / evening - with three brightnesses", "baked". The game's dome is
  the act's day picture, its night picture, and one for dawn and dusk (no act has one yet: the day's stands in at the dawn / dusk brightness),
  each at its own slider (`[sky] three_bright_day`, `_night`, `_dawn_dusk`); act 4 has no night - one sky at `three_bright_act4`. The game's
  time of day picks the picture: as a period turns, the next one's whole, baked once (`[sky] sky_crossfade`, off: ticked, each fades into the
  next by the game's light, baked again at each step of the light through the dawns and dusks). Nothing is measured while you play.
- **The fog's colour is the sky's** (`[fog] fog_colour_measured`, off by default; Settings > World > Fog). Serg: the fog's colour need not be
  measured, it "equals the sky's colour". Unticked, the fog is the baked sky's own colour at the horizon at its brightness - read once from the
  pictures, set when the time of day or a slider changes - so the far land melts into the sky with no seam. Ticked: measured from the game as
  before (with "The game's fog as thick and as coloured as ours"). Live, to compare on one spot.
- **Fixed: the sky-colour fog gone at night, and white outlines with the measured fog** (Serg on 0.192.34, Rogue camp at night). The night
  picture's horizon is all but black (act 1: 0.004 0.005 0.007), so the far land went into it and no fog showed. Now "The game's fog keeps the
  act's colour at night" means the day sky's horizon at every hour with the sky's colour too (off: the night sky's, near black). "The game's fog
  as thick and as coloured as ours" no longer needs the measured colour: it makes up the share the game left out in the sky's colour, with no
  measure. Measured, it moves each fogged pixel toward the act's colour but never past it: a fence's or tree's edge against the sky, its depth
  the fence's and its colour already lighter, was lifted into a white outline round every silhouette. Not yet seen in the game. Test:
  fx_native_test.
- **Fixed: a flat grey wall of fog with a hard edge** (Serg on 0.192.34, 121.webp: Full fog 10 below Fog start 40). A full fog nearer than its
  start was held to the start + 1, so the whole fog came in over one unit at 41 - one flat grey past it, a hard line where it met the sky.
  With the game's fog the two are now taken the other way round (open air, caves, Arcane alike) and the log says so; our
  effect's fog is left as it was (Serg: the old fog not touched).
- **Fixed: a ten-sided disc in the sky, the sky round it fogged, light rims round the trees** (Serg on 0.192.39, 126.webp, `[fog]
  game_fog_before_fx` with the game's dome). The fog step before the effects told the dome by its depth alone, and the depth is the view's:
  only the dome within 11.5 degrees of the view's middle passed as the sky, the rest of it was fogged as ground - a disc straight ahead in
  the dome's own colours, the sky round it greyed, the one-pixel rims against it fogged by the dome's distance (light outlines, a light line
  where the land meets the sky). It now takes each pixel's view ray as the post pass does (D2R_DepthFog.fx DomeAt). Test:
  fog_before_fx_test. Not yet seen in the game.
- **The game's sky: its low part in the fog's colour** (`[sky] dome_fog_baked`, on, and `dome_fog_baked_strength`, 1; Settings > Sky;
  Serg on 0.192.40, 127 / 128.webp: the old fog "прекрасно ложится поверх жёлтого фона", the game's fog left the dome's light yellow horizon
  bare and it showed through every tree's and bush's soft edge as a light rim). With the game's fog under an act's sky the dome's
  picture is baked with its low part laid into the fog's own colour by our old sky's falloff (full under the horizon, the picture by 11
  degrees up), so the game blends the trees' edges over the fog's colour itself. dome_fog_horizon stands aside meanwhile. Nothing a frame
  (in the bake); our effect's fog untouched. Test: dome_atlas_test. Not yet seen in the game.
- **Fixed: dark and light lines round fences and trees in the game's fog** (Serg on 0.192.34 - 0.192.40: "чтобы туман игры был без полос
  вокруг объектов"; `[fog] game_fog_before_fx`). A silhouette's edge pixels hold the object and the sky (or the far ground) behind it
  blended but one depth, so the step fogged them whole as one or left them whole as the other: the object's unfogged half a dark line,
  the sky's fogged half a light one. Where two fogs meet in a pixel's 3 x 3 the step now takes the pixel apart by its colour between its
  two sides and fogs each share by its own side - the pixel always between its neighbours. The farthest-neighbour fill stays for holes
  with no sky beside them. The game's fog only: our effect's fog (`game_fog=0`) is untouched, and so are the earlier fixes here
  (the Full fog swap, the dome test, game_fog_match without the measure, the measured move's clamp) - all for the game's fog alone.
  Tests: fog_before_fx_test (a silhouette, its edge with the sky's depth, the fence's, none; our fog as it was), fx_native_test. Not yet
  seen in the game.
- **The sky's tinting parked** (`[sky] dome_tint`, off; Settings > Sky > "Sky tinting (parked)"): the old recolouring of the game's dome - its
  colours measured against ours, `dome_gain_once` and its file, the period sliders - left a light outline round every tree. Serg: "we will come
  back to the colouring later, when we learn to colour without outlines round the trees" - open until the dome can be tinted with no outline.
  Its measures (and game_fog_match's, with the fog's measure off) are no longer even compiled into the effect while off: no textures, passes,
  readbacks or schedule. Tests: dome_atlas_test, fx_native_test.

- **Fixed: the game froze when native OpenXR was switched off while playing** (switching to FlatVR in the game, Quest on Virtual Desktop:
  the game stopped at once). The session was ended and torn down inside the game's frame, and Virtual Desktop's swapchain destroy waits for
  the game's own GPU queue with no limit - which waited on that frame. Now a session ended while the game goes on asks the headset for the
  exit, waits for it, and is ended and destroyed on a thread of its own; the game goes on at once, and a new session waits for it to finish.
  Test: session_end_test.
- **The monster plate held steady** (`[hud] monster_plate_smooth`, off by default; Settings > Monster plates: "Name over a monster: steady").
  Serg: "the plates keep shaking and jittering". The plate hung, every frame, on the game's own head point - which goes with the model's animation
  (the bob of a walk, the shake of a blow) - on an axis through the monster's place on the grid, which moves in the game's own steps; its distance
  (size far away, stereo depth, the eyes by turns) came from that place too. Ticked, the head is held in the world by a critically damped spring
  (no overshoot, so still at rest; stiffer as it moves, so close behind a monster that runs - some 17 cm at 5 m/s) and the plate hangs where the
  game's camera sees that head this frame, so a turn of your head moves it with the world, not after it; the distance is held by the same spring.
  The lift over the head and the height work from the steady head. Not yet seen in the headset. Test: plate_world_test.
- **The monster plate's stereo depth by distance** (`[hud] monster_stereo_by_distance`, off by default; Settings > Monster plates: "Name over a
  monster: stereo depth by distance"). Serg: the depth slider at 2 suits a monster close by, at 1 one far off. Ticked, the plate's depth follows its
  monster's distance from the eyes: `monster_stereo_near` (2) up to `monster_stereo_near_m` (1.5 m), `monster_stereo_far` (1) from
  `monster_stereo_far_m` (10 m), a smoothstep between - the plate's own near and far, the ones its "size far away" has (the game has no targeting
  range to take them from), and never past the drawn world's edge (`[render] model_radius`). The depth eases (half the way in 0.12 s), so a new target
  glides to its depth. Unticked: `monster_near_body`, one depth for every monster, as before. Not yet seen in the headset. Test: plate_look_test.
- **Our own fog before smoke and fire** (`[fog] game_fog_before_fx`, off by default; Settings > World > Fog: "The fog before smoke and
  fire"): with our effect's fog (`[fog] game_fog=0`, "Sky and fog drawn by: Our effect") the same key now lays our fog on the scene
  before the game adds its smoke, haze, fire and spells - a compute pass of ours just before the game's transparent resolve, with our
  curve by the view's depth and our colour, as the post pass has them. The game's effects are then laid over the fogged world as the game
  draws them: haze in front of a far wall no longer turns into the wall's fog, a fire spell no longer fades as it flies past a far wall.
  The post pass leaves every drawn pixel's fog to the step (the sky, the void, the cave ceiling and the light over the void stay its own);
  "The game's fog as thick and as coloured as ours" (`[fog] game_fog_match`) puts the colour the area's grading changed back to the act's,
  by our curve. Not with a fog coloured by the sky (no act colour) or in the Arcane Sanctuary. The game's fog with the key on: as before.
  Without ReShade (as shipped); with ReShade it switches on `[render] fog_in_frame`'s step (VR F4). The fire some torches draw straight
  into the scene is still fogged with it. Its cost on the graphics card is in the log's 10 s line ("fog before the effects, 10 s ...
  (our effect's fog)"). Tests: fog_before_fx_test (our curve by the view's depth on WARP), fx_native_test (a drawn pixel left to the step;
  the grading moved back by our curve).
- **Far smoke and fire fade into the fog** (`[fog] game_fog_fx_depth`, off by default; Settings > World > Fog: "Far smoke and fire fade
  into the fog", under "The fog before smoke and fire"): Serg on 0.192.1, a Rogue camp torch at night - with the fog laid before the
  effects, the far palisade's fires stood at full light in full fog and the far fences' see-through edges made a band of specks along the
  horizon, since nothing fogged the effects at all. With this key each of the game's effect draws (its weighted-blended smoke and haze,
  its additive light) is drawn once more for its depth alone, into a depth of ours, and the step fogs the effects by it: near ones as
  they are, far ones fading into the fog with the world behind them; with the game's fog the holes the far trees' dithered edges leave
  in drawn ground (Serg's second pair: a band of dark specks along the horizon) and the one-pixel rim round anything against the sky
  (his 85.png: every far plank traced in a dark line) are fogged as the ground they border. Either fog; without
  ReShade only; live. Its cost is in the step's
  10 s line, with a second line counting the draws drawn again. Test: fog_before_fx_test 5 (WARP, the debug layer).

- **Flat without ReShade: the game's fog matched by this frame's depth** (fix): in 2D (`[mode] platform=0`, `no_reshade=1`) with the
  game's fog and dome, "The game's fog as thick and as coloured as ours" (`[fog] game_fog_match`) and the dome's low part in the fog
  colour read the scene's depth, but nothing asked for its copy there - they used the copy last made while our own sky was on, a mask
  from another moment (Serg: "в режиме 2д маска нового тумана не обновляется каждый кадр"). The copy is now made whenever they draw,
  and on a stale one they are not drawn.

- **The Arcane Sanctuary's fog set apart from the caves'** (`[fog] arcane_own`, off by default; Settings > World, group "Arcane
  Sanctuary"): Serg - "отделить вид тумана в пещерах от тумана в Аркан Сити". The Sanctuary is not outdoors, so its fog took the caves'
  start, end, strength and colour (and with the game's fog, `game_fog_caves_black`'s black). Ticked, it has its own start, full fog,
  strength, curve (`arcane_start`, `arcane_end`, `arcane_strength`, `arcane_curve`), colour (`arcane_color`; empty = the caves', never
  black) and whether it fades into its sky behind (`arcane_into_sky`) - for our effect's fog, the game's fog and the step before the
  effects alike. Unticked: as before. Live.
- **"Fog in caves and dungeons" off means no fog underground with the game's fog too** (`[fog] caves=0`; Serg: "туман в пещерах я бы
  пока отключил полностью"): it switched off only our effect's fog - with the game's fog chosen its pass went on drawing the area's own
  fog underground. Now the game's distance fog is written to nothing there as well (and the step before the effects has nothing to
  lay). The Arcane Sanctuary keeps its fog with `[sky] arcane_fog=1` ("а в аркан включил"), its own sky shown or not, in either fog.

## 0.192.0

- **Co-op without router setup, in Setup** - a ticked task, "Install the co-op relay plugin D2R Rooms", puts the D2RLoader plugin
  `d2rl-d2r-rooms.dll` (github.com/clauscodes/d2r_mp, carried unmodified) in `<game>\d2rloader\plugins\`, with its `d2r-rooms.ini` where
  there is none. Host with D2RLoader's Multiplayer > CREATE GAME; friends join from its D2R Rooms button, through the relay when your port
  is closed. It is D2RLoader's own plugin for every mod and stays when D2R VR is removed; Settings > Multiplayer shows and switches it.
- **The D2R VR Launcher 0.3.7 inside** (was 0.3.6): it finds D2R VR Authentic's updates on GitHub releases too.

## 0.191.0

The release after 0.189.0, from the test builds 0.190.1 - 0.190.4 (0.190.0 itself was built but not published; its changes are below).

- **The weapon in the left hand is the mirror of the right**: Settings > Weapon Adjust > Weapon in hand's moves and turns, set for the right hand, are
  mirrored for the left (a turn about Y of 14 on the right is -14 on the left) - the mirror read from the rig's own weapon bones, not a
  per-hand slider. A weapon in the left hand takes its own kind's numbers (a sword beside an axe: the sword's); an empty left hand, a
  shield or a quiver keeps the main weapon's. Test: weapon_mirror_test.
- **The right stick turns again in VR F1 - F3 with a real pad**: a second pad's empty report no longer zeroes it.
- **Headset settings, Melee tab: "Direct hit by the rules"** - the same `[gameplay] melee_direct` as Settings > Strikes, ticked = by the
  rules, live.
- **New, off: `[body] doll_feet`** (Settings > Body: "The feet are the doll's, not the game's (test)") - the hero's feet planted on the
  ground and stepping after the body. Unfinished: off, and "Walking backwards, the legs step backwards" (`[body] walk_back`) ships off too.

## 0.190.0

Built, not published - the release after 0.189.0, from the test build 0.189.1 and the flat fog fix; it went out as part of 0.191.0.

- **The skill panel in the game's own look** (`[openxr] skill_panel_game_look`, on as shipped; Settings > Stereo, with the Tiles style: "Skill panel: the game's own
  frames, buttons and sliders"): the right stick's panel and its Settings tab drawn with the art D2RLoader's Multiplayer window and the
  game's Options menu are made of - the stone frame with the gold corners, the Options tabs, the buttons with the blue gems, the check
  boxes, the sliders, the inset fields and the game's fonts. Settings copies them out of your installed game (read only) into
  `d2r_vr_game_ui` beside the plugin; nothing of the game ships. The same places and clicks; the flip arrows of the Settings tab sit at
  the tab row. Off: the panel's own look, as before. Tests: headset_tabs_test, skill_tiles_test, skill_wheel_test, menu_assets_test.
- **Settings > Multiplayer: the D2R Rooms bridge** (the D2RLoader plugin `d2rl-d2r-rooms.dll`): switch it on or off (off: D2RLoader's
  CREATE GAME is its own again, with its own error when your port is closed), pick the relay your rooms are hosted on and when a relay
  is used, and see each relay's state and quota and the open rooms - from the plugin's `d2r-rooms-status.json` while the game runs, asked
  from the settings program while it is closed. It writes only `[relay]` of `<game>\d2rloader\plugins\d2r-rooms.ini`, keeping the rest of
  the file; `d2r_vr.ini` is not touched. Translated into all seven languages. Test: rooms_bridge_test.
- **Flat mode: the fog and our sky no longer cover the inventory** (and any other panel). Since 0.186 they stay on behind a panel and
  keep off the game's interface by its layer, copied as a mask. With "Name over a monster: opacity" below 1 (`[hud] monster_alpha`, 0.5 as
  shipped) the labels were "wanted" all the time in flat, which switched that mask off; inside a menu the labels are not taken out
  either, so nothing kept the fog and the far trees off the panel. In a menu the mask is now copied whatever the labels want. With or
  without ReShade. Tests: hud_native_test (a menu with the labels wanted), fx_native_test (the mask kept by the plugin's own runtime).
- **New: D2R VR Headset Report** (`D2R_VR_Headset_Report.exe`, beside `D2R_VR_Settings.exe`): for a headset picture that is doubled,
  cross-eyed or stretched, or hands at the waist. Run with the game closed and the headset on, it writes one text report of what the
  OpenXR runtime gives - the runtime and its version, the API layers (implicit ones, the registry's too), the extensions, the view
  configurations and picture sizes, the GPU it wants, then 10 s of each eye's fov and the eyes' distance in VIEW, LOCAL and STAGE (in the
  plugin's own log line), whether the pair is a mirror image, where the head and each controller's grip and aim are located in each space,
  the stage bounds and the refresh rate - with a short "what stands out" at the end. First it looks at D2R VR's own files: the plugin's and
  the programs' versions (and the plugin's sha256), the key ini values of the path in use (and the shipped defaults beside them, the toolbar
  type), every ReShade setup beside the game and in each mod - its DLL, `ReShade.ini`'s search paths, preset and effect cache - with every
  `D2R_DepthFog.fx` / `.fxh` the search paths reach and whether the effect holds `GameBarOn`, `GameMapOn` and `QvN` (what vrcam asks ReShade
  for: without them the toolbar stays in the picture), and another VR mod's files (d2r-pcvr / Unleashed) in the same folders. It reads the mod's `[openxr]` settings and changes
  nothing; while the game runs it asks the runtime nothing. Settings > Home: **"Headset report with the logs"** (`[support]
  headset_report`, off) shows "Make a headset report" and makes Collect logs put a fresh report into its zip. English only for now.
  Test: headset_report_test.

## 0.189.0

The release after 0.188.11, from the test build 0.188.12. Nothing in play is meant to change: the same ini keys, the same log lines.

- **The plugin's code in modules**: `vr/vrcam.cpp` (24 000 lines in one namespace) cut into one module a feature - the settings, the
  sky and fog, the ceiling, the views, the stereo, the depth, the input, the attacks, the interface, pose share and more under `vr/` -
  each with its own state, so a change to one feature no longer silently breaks another (the sky and fog paths broke each other three
  times on 0.188.3 - 0.188.6, the NPC pushes stopped being drawn after 0.188.6). The plan and each step's checks: `docs/plan_modules.md`.
- **New, off: `[debug] health`** (Settings > Debug: "Log each feature's health every 10 s"): one line a feature in the log every 10 s -
  the weapon's pushes into bodies and the turned poses drawn, who drew the sky, the fog and the ceiling in each picture - marked `(!)`
  where a chain is broken. It only counts and writes. Translated into all seven languages.

## 0.188.11


- **Town NPCs and monsters give way again** to the weapon and the hands: the turned pose reaches the drawn body (it did not in 0.188.6),
  and a townsperson standing at rest is no corpse. New, off: `[weight] own_body` - the held weapon stops on your own trunk and legs.
- **The dome only over the Worldstone** (level 132, `[ceiling] game_ceiling_worldstone_dome`); no other tall piece gets one.
- **A rogue's bow** is one capsule along the bow, not a blob at her hip.
- **Settings > Strikes: Direct hit first** on the tab.
- **The game-drawn sky shows again** with `[sky] game_sky=1` (0.188.6 painted it the fog's colour).
- **Zoom the map with the right stick (test, off)**: `[hud] map_stick_zoom`, Settings > UI: F4 body. VR F4: with the right laser on the map
  - the map in the hand or the big map - the right stick up zooms in, down out; while it zooms the stick does nothing else until it is back in
  the middle (a push begun elsewhere stays the game's). The map in the hand is the game's corner map magnified 1 - 4x about the hero (the
  game draws nothing past its box); the big map is drawn by the game itself at another zoom (its map's scale call, the AutoMap panel's own,
  given the stick's zoom while our big map is up; its 1/8 steps smoothed by magnifying the rest). The idea and the two game places are
  Bear's (D2R VR Unleashed, MIT, before 2026-10-29); written afresh. Test: map_zoom_test.
- **The Worldstone's dome 10 m wider** than measured (`[ceiling] game_ceiling_worldstone_dome_size`, Ceiling tab), still clearing the crystal; its
  model at a path of its own (0.188.7 drew a stranger's flat rock instead).
- **Struck NPCs and monsters keep giving way** every time you push them (0.188.10's hotfix, below), and a struck NPC is found from a copy of
  its pose too.

## 0.188.10 (hotfix)

- **Fixed: town NPCs and monsters no longer gave way** to the weapon and the hands in 0.188.6: the turned pose reaches the drawn body again,
  and a monster pushed again is drawn turned again.

## 0.188.6

The release after 0.187 (develop). It gathers the test builds 0.188.1 - 0.188.5 (0.189, 0.190 in between), below.

- **"Floors stay where they were" is off by default** (`[render] floors_stay`, was `keep_room_heights=1`). The step by the Pandemonium
  Fortress's gate is the game's own: rooms of the Outer Steppes drawn at the town's height before their neighbours, a step seen from
  afar that the game mends as you walk up, when it draws them again with their neighbours in - as in Unleashed. With the option on,
  that mend never came and the step stayed next to you (the author: "да, эту галочку лучше снять"). It stays as an option: on, the
  floors do not slide on a way back, but the game's mends as you come near do not come either. The key is new so an upgrade's ini
  gets it off too (the installer keeps old values); Settings drops the old line.
- **The Arreat Summit's snow hanging in the air in first person** (Serg on 0.188.4, level 120: "квадрат со снежинками ... висит где-то в
  воздухе"). The game lays its rain and snow in a box round its own camera - high above and behind the hero for its view from above -
  every update. New `[sky] weather_first_person` (Settings > Sky: "Rain and snow in first person", 0 by default = as before): 1 hidden,
  2 laid at your head so it falls round you, in VR F4 and flat F3; the other views keep the game's. Visual only. The log says where the
  game laid the box and where it went (`weather, 10 s: ...`). Test: weather_place_test.

### 0.188.5 (test)

- **The Arreat Summit's sky again**: our sky behind the game's sea of clouds is drawn whatever the sky choice (it was black in 0.188.4);
  and wherever the game's sky or fog is chosen but cannot be shown for good, ours instead - no black sky on a fresh install.
- **Setup makes the sky domes and the game's ceilings** from your game (`--prepare-assets`), so Play from the launcher works without
  opening Settings first.
- **The fog**: `[fog] fog_into_sky` ships off (the far no longer see-through); the act's fog colour at every hour, never darkened to
  black (`[fog] fog_keeps_colour`).
- **Fixed again: the terrace by the Pandemonium Fortress**: `[render] keep_room_heights` keeps only ground from real ground.

### 0.188.4 (test)

- **One path draws the sky and the fog**: "Sky and fog drawn by" is a real either-or - with the game's chosen, our old sky and fog draw
  nothing (the speckled rectangles over the Summit's mist were our sky over the game's). The old way in flat covers the whole frame, and
  after VR -> flat its fog follows the flat picture's depth (no black screen).
- **The game-drawn sky**: sharper (4096 x 1024 a sky), its horizon sinking into the fog's colour, a whole sphere with a one-colour lower
  half (`[sky] game_sky_closed`); the fog fades the far into the sky behind it, as the Arcane Sanctuary's (`[fog] fog_into_sky`), and the
  game's fog as thick as ours in the act's colour (`[fog] game_fog_match`).
- **The Arreat Summit (120, 137)**: the game's sea of clouds with our sky behind it; its ground picture hidden in first person.
- **Fixed: a terrace by the Pandemonium Fortress (103)**: `[render] keep_room_heights` kept two rooms 9 units too high.

### 0.188.3 (test)

- **Smooth stone over the palace cellar and the tombs**: levels 52 - 54 and every act 2 tomb (55 - 61, 66 - 73) get the catacombs' smooth
  dark stone instead of their floor's tiles or the cave rock.
- **New dungeons for upgrading players too**: an ini from before keeps its old `[ceiling] biomes` / `game_ceiling_biomes`; they are now
  brought up to date where they are read, keeping anything the player took out.
- Test builds are numbered 0.188.x until a release: 0.189 and 0.190 were 0.188.1 and 0.188.2.

### 0.190

- **Fixed: black rectangles on the tops of walls without ReShade** (Serg, 0.189: act 2 palace cellar, act 1 monastery - "black
  squares on the ceiling" that moved with the head, at the edge of the hero's light circle; not in D2R VR Unleashed). The game cuts
  the picture into 32 x 20 light tiles with a shader that is right only at 16:10; our fix for it (`[render] light_bounds_fix`, on)
  was bound only through ReShade, so with "No ReShade" the lights vanished in hard rectangles at the eyes' size (2496 x 2688:
  tiles 78 x 134 px). Now the same key works without ReShade too: our own D3D12 hooks find the game's shader as it is made and
  bind ours in its place; the log says "found without ReShade" and "bound ... without ReShade". Takes effect at the next start of
  the game. Test: light_bounds_native_test.
- **A ceiling in every dungeon, drawn by the game**: every indoor area of all five acts the game lists gets the game's flat ceiling - its own
  floor's stone, or the act 1 caves' rock where none fits (the act 2 sewers, the harem and the palace cellar among them); none keeps our
  old vault in VR F4. Each its own group on the Ceiling tab, in act order, with its level numbers.
- **A room's own height wins**: `[ceiling] height_from_walls` now sets the height only where the room has none of its own (0 = from the
  walls); the heights you set stay.
- **The cathedral's dome, sized**: `[ceiling] game_ceiling_dome_size` and `_rise` over the measured dome, live, still over the canopy.
- **The sky of every act, second try**: the first act loaded still showed its sky in every act; each live dome now names one picture, its
  own band of it. Make the sky dome again in Settings once after installing.

### 0.189

- **The cathedral's dome over the chapel, drawn by the game** (`[ceiling] game_ceiling_dome`, Settings > Ceiling, off by default): the convex
  dome our ReShade vault had over the chapel (level 33), now in the game's own ceiling - measured from the cathedral's own pieces (the altar's
  canopy and the four pillars round it), lit and fogged by the game. VR F4.
- **Each room's own ceiling height only**: the common "The game's ceiling: height" (`[ceiling] game_ceiling_height`) and the common
  `[ceiling] height` are gone - they overrode every room's own. The maggot lair, the spider caves, the jungle dungeons and the ice caves get
  their own height (18, as before).
- **The sky of every act again its own**: loaded in act 2, every act showed act 2's sky. Each act's dome now has its own mesh, and the jungle's
  and ice caves' ceilings no longer take the act 2 - 4 domes' files. Make the sky dome again in Settings once after installing.

### 0.188 (test)

- **From D2R VR Unleashed, by bearstonem - the first parts taken under its Mozilla Public License 2.0.** They live in files of their own,
  each with the MPL notice and the commits it comes from (`shared/unleashed_far_objects.h`, `cleanroom/drawdist/unleashed_big_objects.cpp`,
  `shared/unleashed_fog.h`, `reshade/D2R_FogEase_Unleashed.fxh`; `LICENSE` lists them); the rest of the mod stays MIT. All three are off by
  default - off is the game exactly as before:
  - **Big objects** (`[render] big_radius`, Settings > Draw distance; Unleashed 9e9c241): trees, houses and walls stay drawn past the model
    visibility radius - the bigger, the farther (30 times their height or half their width), out to 300 - 1000 units - while stones, grass
    and monsters keep the radius. The game's own models, on the game's own test of which models to draw (bearstonem found it). Needs room
    rings 3 or more, and the fog's end and the sky dome past it to be seen; costs frames in forests and towns (the log says every 10 s how
    many models it kept). Unleashed ships it at 600 with rings 6.
  - **Fog eased in, no hard ring** (`[fog] ease_in`, Settings > fog; Unleashed 843b3a4): the fog fades in over its first 40 units past its
    start, so the clear ground round you has no sharp edge. Our effect's fog (with ReShade or without) and the game's fog drawn by our curve
    (`game_fog_our_curve`, also in "fog before the effects"); the game's own exponential curve is left as it is.
  - **No fog in the River of Flame** (`[fog] no_fog_river`, Settings > fog; Unleashed d799f93): open air, but its lava's own glow and haze
    stay the game's - our effect's fog and the game's fog alike.

  Unleashed's Fog distance (4aa3175) is our Full fog slider, already there (Draw distance tab, up to 2000); its release default is 600 with
  curve 0.4.
- **Settings in Ukrainian** (`lang\uk.txt`): picked on the Home tab, or by itself on a Ukrainian Windows. A machine translation like
  the others - corrections welcome in Discord. The game's own names (skills, areas, items) stay English: Diablo II: Resurrected
  has no Ukrainian version.

- **The barracks' own ceiling beams** (`[ceiling] game_ceiling_beams`, off, the Ceiling tab, VR F4): the game ships a wooden ceiling frame
  for the barracks (`wood_ceiling_frame01/02`) and never places it; it is laid in a grid of whole frames on the barracks walls' top, the
  slab closing the gaps over it. Made from your game's files by D2R VR Settings. Test: game_ceiling_test.
- **Each room's ceiling on its own walls' top** (`[ceiling] height_from_walls`, off, the Ceiling tab, VR F4): the ceiling's height is the
  middle of the tops of the wall, pillar and cliff pieces the game builds the room with, measured from the game's models, instead of the
  height set per biome. A survey of all 17 indoor areas found no ceiling the game places anywhere (docs in the ceiling notes).
- **The headset's texts in your language** (`[hud] headset_language`, off = English as before; Home > Language: "In the headset too"):
  the skill panel, the settings in the headset, the first-start guide, the calibration prompt, the map's Rotate button and compass take
  the language D2R VR Settings is in. Their 407 texts are in English only for now - the other languages come in the batch before a
  release, until then they show in English. Chinese uses Microsoft YaHei. Test: ui_text_test.

- **Quest over Link: the hands from LOCAL when the room gives nothing** (`[openxr] room_by_head`, 2 = Meta's runtime, the default; 1 = any
  runtime; 0 = as 0.187): playful_pony's 0.186 log had every locate against STAGE empty for the whole run while LOCAL had the head and the
  aim, so the hands stayed at the belt. Now LOCAL is found in the room by the head, or taken as the room when STAGE has given the head
  nothing for a second; with hands that work nothing changes. It does not cover a run where LOCAL is empty too (his 0.187 log) - that one
  is still being narrowed down. Test: hand_space_test.
- **Break barrels and pots by hitting them** (`[gameplay] melee_touch_barrels`, off, VR F4): a counting swing or thrust through a barrel,
  pot, urn or basket presses the game's own interact on it, as A does, so the hero kicks or breaks it with his own animation - loot, traps
  and explosions are the game's. The object rows and the size estimate are bearstonem/d2r-pcvr's (9b75aa2, MIT); unlike there, the server
  is never called directly. Test: barrel_touch_test.

## 0.187

- **Fixed: the game froze on the character screen with ReShade** (0.186, a player: hovering Play). The 16:9 main menu's resize
  never came back under ReShade; `[render] menu_wide` now works without ReShade ("No ReShade") only and does nothing with it.
  On 0.186 untick "Main menu at 16:9" on the Home tab.
- **Walking backwards: the legs no longer cross** (`[body] walk_back`). At every change of way the game turns the hero half a turn
  on the skeleton itself for a moment; that turn is now taken out, so the legs step back under the body. Standing still the walk
  back no longer comes on by itself, and a waypoint or area change no longer "walks" the standing hero for a second.
- **Fog before the effects** (`[fog] game_fog_before_fx`, off by default): act 1 had no fog with it on; it now finds the scene the
  game's own resolve reads.
- **Collect logs takes the crash dumps too**: the plugin's own minidump (in the mod's logs folder - it was never picked up) and
  Windows' dump of D2RLoader when Windows keeps one.

## 0.186

- **Shipped defaults: the native render, no ReShade.** A fresh install now draws the sky, fog and ceilings itself (`[render] no_reshade=1`,
  the game's own fog with our numbers, the game's sky dome per act, the game's ceilings in caves, flat mode drawn by the game too).
  The ReShade path is still there: untick no_reshade. Hand inventory, walking by leaning and the portal helpers are on as well.
  Still off for players until they are tried more: direct hit (and the co-op crowd swing), fog before the effects, all monsters reacting
  to hits. Your own d2r_vr.ini is kept as it is.

- **Flat mode: two more from sajmonsoft's flat fork** (github.com/sotodeshi/d2r3dflat), both off by default (Settings > UI: F3 eyes):
  - **Look at the horizon after a portal or waypoint** (`[input] portal_look_horizon`, F3): you look down at a portal to walk into it and
    came out still looking down; now the look goes back to the horizon (up and down only). An arrival is the hero carried over 30 units
    within 20 s of a new area - not a walk across a border, not the Sorceress's Teleport.
  - **Walk into a portal to enter it** (`[input] portal_auto`, F2 / F3 with W A S D): near a town portal with a move key held, the game's
    mouse point goes onto the portal and, once the game itself shows the portal under the pointer, the left button is clicked - the game's
    own click on the portal, never a level change of ours. Not back through the portal you came out of until you walk away from it
    (`portal_auto_radius`, `portal_auto_delay_ms`). Test: portal_auto_test.
- **VR: the town portal's black oval can go too** (the author's cave, 2026-10-28: in VR it stood beside the turning blue ring as in flat).
  `[render] portal_no_oval` (Settings > World, off = as before): the oval is not drawn in F2, F3 and F4, the ring is; F1, the game's own
  view from above, keeps it. Portals seen from then on. The same render-mesh hold as flat's `[input] flat_portal_no_oval` (from
  sajmonsoft's flat fork), with its checks before every write. Test: portal_oval_test.
- **Flat first person: the body stays under the camera when attacking** (the author: in F3 a swing took the torso out from under the
  head). As VR first person holds the body under the head: the spine up to the head is held upright and the hips under it, while the
  arms and the weapon still swing as the game animates them. The drawn body only; the attack is the game's. Settings > UI: F3 eyes,
  "Keep the body under the camera when attacking" (`[body] flat_hold_trunk`, off = as before).
- **Flat mode: four fixes from sajmonsoft's flat fork** (github.com/sotodeshi/d2r3dflat, made on our 0.171 by a player on Discord), written
  again on this version. Flat only (monitor, F2 / F3); VR as before.
  - **Click a body, not only its feet.** Monsters, NPCs, doors, shrines, chests, waypoints and portals near the hero have short invisible
    capsules; when the crosshair's ray meets one before the ground, the game's mouse point becomes the place that body stands for, and the
    game's own hover, click and skills do the rest. A floating one (Tyrael) by its body too (`[input] flat_body_pick`, on; Settings >
    Controls). Test: flat_body_test.
  - **The town portal's black oval is not drawn.** It stood still while the blue ring turned to the camera; the ring stays
    (`[input] flat_portal_no_oval`, on; Settings > Controls; for portals seen from then on). Test: portal_oval_test.
  - **The sky, the fog and the cave ceiling stay on with a panel open** (a chest, a dialogue, the inventory, Esc): on a monitor the world
    stays behind the panel. The panel keeps the game's colour - needs this version's `D2R_DepthFog.fx` with the plugin.
  - **No jump of the view after a menu.** The first mouse sample after a panel closes (or the window comes back to the front) only puts
    the pointer back in the middle; it was taken as one big turn and could leave the hero looking at the sky.
- **Flat mode: move the picture on the screen** (a player: "would be amazing if the centering would be fixed in the Flat version"). In third
  and first person (F2, F3) the whole picture can be moved sideways and up or down: Settings > Camera > Every view, "Move the picture right" /
  "Move the picture down", % of the picture (`[camera] flat_shift_x`, `flat_shift_y`, live; 0 = as before). The crosshair and the mouse still
  aim at what is drawn under them. The log says where the hero stands on the picture ("flat picture") and the values that would put his
  feet in the middle, for a default later. Test: flat_shift_test.
- **The map in the hand from above, turning with you, and a compass over it (tests, off)** - after Bear's wrist map in D2R VR Unleashed
  (bearstonem/d2r-pcvr: its VIEW Top-down, ROTATE MAP and wrist compass). VR F4, native OpenXR, with the corner map out of the picture
  (`[hud] map=1`), flat and orb alike. `[hud] map_top_down`: the game's slanted map turned back and its height doubled, so rooms are
  square and upright, round your hero. `[hud] map_rotate`: turned so the way you look is up (from above too); while you look down at the
  hand the last way is kept, the stick's turns still count. `[hud] map_compass`: a compass strip over the map, N the game map's up.
  Settings: UI: F4 body > In the game's picture. Visual only - the map is the game's; our arrow (map_direction) turns with it. Ours,
  not Bear's: the hero's marker where map_direction measured it (not searched for by colour), F4's wider map narrowed back first, the
  map's names not left out. FlatVR, the picture and F1 - F3 as before. Test: map_turn_test.
- **One "Direct hit" selector on the Strikes tab**: Off / By the rules / Fully on (not recommended). It writes `melee_direct` and
  `melee_direct_client` together, so one place decides it for single player, the host and a joined player. By the rules: the first
  touch on a monster is a direct hit, then the hero's attack time per monster, then speed + force + swing length; a touch that fails a
  rule is the game's own attack. In single player and as the host a direct hit is the server's attack, now by the same rules
  (`melee_direct=2`); as a joined player it is the game's own command. The two-handed cleave only with its own box. Default Off.
- **Direct hit when you joined someone's game (test, off)**: `[gameplay] melee_direct_client`, Settings > Direct hit. As a player who
  joined a TCP/IP game, an accepted touch sends the game's own "attack this monster" command (the one a click on the monster sends,
  through the same path as the hero's walking) instead of pressing the attack button: a touch a little beyond the game's reach no longer
  goes out as a blow at the empty point. The host's server does the whole attack (a step up if needed, the attack rate, the animation,
  the roll, the damage); the host needs no setting. With rules: the first touch on a monster is direct; on the same monster not sooner
  than the hero's own attack takes (measured from his attack animation) - poking fast wins nothing; after that, direct again only for a
  real swing: least speed (2.5 m/s), force (1.5 N s, the weight model's strike score) and swing length (0.2 m of the controller's own
  path - a wrist flick does not pass it). A two-handed weapon needs both hands on it (either hand's path counts). Another monster is never
  too soon. Only while the attack slot's skill is the hero's left skill and no melee skill is armed. A touch that fails a rule is the
  normal attack (the button), as before. Single player and the host: unchanged.
- **Joined: a two-handed swing through a group hits each monster (test, off; past the game's rules)**: `[gameplay] melee_direct_client_cleave`.
  The game runs one attack at a time; with this box and a two-handed weapon the first monster gets the game's command, and every other
  monster the same swing touches with the least speed and force is asked of the host, whose plugin calls the server's attack for your
  hero on it once (D2RLoader's plugin network). The host must tick the same boxes; takes effect at the game's next start.
- **Fixed: the map never came into the hand with "Corner map is: Top left"** - the mod put the game's mini map on the right at every
  start, while that choice looks for it on the left only, so it stayed in the picture top right. The start now puts the game's map in
  the corner you chose (Found by itself and Top right: the right, as before).
- **Fixed: the inventory opening with no panel, the pointer gone or a black picture after a while (SteamVR, a large render size)** -
  the old swapchains of the pointer and the menu panels were freed only when the graphics card was done within 20 ms, which never
  happened at the headset's recommended size, so they piled up until SteamVR refused new ones (XR_ERROR_LIMIT_REACHED). The wait now
  grows up to 200 ms when it is not enough (`[openxr] reap_drain_max_ms`, Settings Stereo tab; 20 = as before).
- The log says why each box in the picture was not taken as the corner map, and says it again once the map is open.
- **Flat mode: the toolbar size for F1 and F2 is on the flat tab** (UI: F3 eyes > Toolbar size). Flat F1 / F2 drew it at the VR views'
  74 % / 71 % with no slider to change it; 100 = the game's own size.
- **Every monster gives way to your weapon, not only the humanoids (a probe, off)** (`[weight] monster_ragdoll_all`, Weapon Weight, with
  "Monsters' bodies give way by their weight"; F4): animals, insects, demons and flyers lean and their struck limbs swing by their weight, and come
  back to their own animation. A monster whose model has no body parts to read gets its limbs from its bones. Two fixes for every doll, on or off:
  a corpse (a pose the game holds still for a second) is never a doll and never lends its limbs to a living monster standing over it, and a monster
  let go of (it died, went out of reach, came to rest) eases back to its animation over 0.3 s instead of snapping. The bones from segments, the
  "anim" floor bone and the helper bones that are no limbs, the corpse rule and the ease back are bearstonem/d2r-pcvr's (feat/monster-limb-push,
  a5f2284 - e935df9, MIT): thanks, Bear. Only the drawing - every monster stands, walks and fights as the game has it.
- **Point the laser at the map in the hand, click: the game's big map in front (test, off)**: `[hud] map_click_big`. VR F4, native
  OpenXR, the corner map in the hand. The right controller pointing at the map (flat or orb) shows the laser's beam and dot on it; the
  trigger there shows the game's own whole-screen automap (its map mode by its own setter) big in front, 1.3 m out, a **Rotate map** button
  under it (flips `[hud] map_rotate`, saved). Another click - on the big map or away from it - puts the map back in the hand. While the laser
  points at the map the trigger is the laser's, not an attack (a press that began elsewhere stays the game's). Visual only. Test: map_laser_test.
- **The turned map in the hand keeps all of the map round the hero**: with `map_top_down` / `map_rotate` the circle reached only as far as
  the map box's narrow way allowed - on a square corner map a quarter of its height above and below the hero, so an ally up or down the
  map was cut (the author's co-op run). Now everything in the box's ellipse about the hero is in the circle.
- **Walk, run only when the stick is pushed far** (the author: "up to 80 % a walk, past it a run - it saves stamina, small steps get easier"):
  `[direct] walk_by_lean` (Settings > Controls, next to the thumbstick sliders; off by default) with *... run from this much of a push, %*
  (`walk_by_lean_pct`, 20 - 95, 80). VR first person (F4), the plugin's own controllers: up to the limit the hero walks, past it he runs. It is the
  game's own walk and run: the stick's length is handed to the game measured against the game's own run threshold (`stickRunToggleThreshold`
  from its controllersettings, read live), and past the limit the game's Run key (command 0x22) is held while its Run / walk switch is on walk.
  No speed of ours; walking spends no stamina, out of stamina the game walks as ever. The room walk and BodyWalk's walk are left alone. Live.
  Test: lean_gait_test.
- **The main menu at 16:9 in the headset** (`[render] menu_wide`, on): a square picture squeezed D2R's main menu - its side panels
  over the hero, the bottom buttons cut off. While the game shows its own menus (main menu, character list, Create New) its picture
  is now 16:9, as wide as the render size, on a 16:9 panel; in a game the size you picked, as before (switched once the hero has
  stood in the world 3 s). The monitor shows the menu stretched to the window. Native OpenXR. The 16:9 menus are
  bearstonem/d2r-pcvr's idea.
- **Fixed: talking to any NPC hung the whole toolbar in front of you at waist height** (`[hud] npc_dialog_no_bar`, on; off = as
  before). With "Menus as a panel" (`[openxr] menu_3d`, on by default) the NPC's small Talk / Trade / Cancel box counts as a menu,
  and the whole interface went to the panel in front - the toolbar with it, whatever "Hide the game's interface" says. Now the
  toolbar stays out of that panel; the trader's screen after Trade keeps it. On 0.185 the only way round it is to untick "Menus as
  a panel" (`[openxr] menu_3d=0`): menus then come up on the flat picture, as before that option.

## 0.185

- **The game draws the sky and the fog itself (test, off)**: one choice in Settings, Sky tab and Performance > Quality, "Sky and fog
  drawn by": the game (new) or our effect (old, as before). New way: a sky dome of ours that the game draws as one of its own models
  (made by D2R VR Settings from your game's own Arreat Summit sky card, our act 1 picture on it; a near horizon at radius 200, the puddles
  reflect it), and the game's own distance fog with our numbers - no frame time of ours. The fog can thin with height so the sky stays
  clear above (Fog: top and softness sliders, outdoors). Without ReShade. Still being tuned: the game's fog shows fewer gradients than ours.
- **Cave ceiling drawn by the game (on)**: Ceiling > "Who draws the ceiling: the game (lit rock)" - a slab of the game's own act 1
  cave rock, lit by its torches and your light, with a height slider and an optional rock wall at its rim. Made by Settings from your
  game's files.
- **Caves with the game's fog**: the fog fades to black underground and leaves the void alone, the game's mist fades with distance too,
  an optional black dome round you in caves, and the fog laid before smoke and fire (test, off) - no light band behind the fires.
- **Walking backwards your hero steps back** instead of walking forward facing away (`[body] walk_back`, on).
- **Fixed: jars, books and cups only nudged when gripped** - the new arm-reach rule let go of every take at once. They are held now.
- **The laser logs each trigger press** (left click, right click, or why none) - for menus a laser does not open.
- Fixed: a crash at an area change without ReShade (the mouse pointer's images were freed while the headset still showed them).
- The shipped settings take the author's: the cave ceiling drawn by the game (with its rock wall), fog in caves, the sky and the fog by
  our effect (old way) - the game's way is one choice away in Settings.
- **Fixed: holding an NPC, the wrist medallions stayed with the controller** instead of the hero's drawn hand on the NPC. The
  medallions ride the drawn arm, but it was read in the middle of the pose - before the hand is laid on what it holds (grab_wrap)
  and fitted onto the weapon - so they kept the hand as the controller first put it, turned as the controller. Now the arm is read
  again at the very end of the pose: the medallions sit on the hand exactly as drawn, always (holding, the weapon fit). The bottle
  held in the palm rides it the same way. `[hud] hand_vitals_orb_drawn_hand` (on; off = as before).
- **The wrist medallions sit on the forearm bone itself**, with no numbers: on the surface of the forearm's own mesh (the box of the
  vertices the game binds to that bone, read off the hero's model, read again when the armour changes), out of the back of the wrist
  next to the hand, turned with the bone - wherever the arm is drawn: by the controllers, held on a body, by the game's animation.
  The place / turn sliders and the class depths are not used (a shield still rolls it to the inner side); a forearm whose mesh gives
  no size keeps them, and the log says so. `[hud] hand_vitals_orb_on_bone` (on; off = the sliders). Test: hand_orbs_test.

- **Fixed: the sky and the fog without ReShade cost about 10 fps on a weak card**: the full-screen copy every effect pass reads was made
  again at every present while the sky or the fog was on (a format compared wrongly), a new texture each frame. Made once per size now.
- **The game can draw our fog itself** (`[fog] game_fog`, off; Settings > Fog "The game draws the fog (no cost)", VR F4): the game's own
  distance-fog pass gets our start, end and colour per act (caves their own), so the fog costs no pass of ours, with or without ReShade.
  It thickens a little differently (from the start on). Test: game_fog_vr_test.
- **Co-op: the other player's hands, elbows and weapon as he draws them** (the two-PC test: his wrists, arms and the weapon in his hand
  were wrong), and **what he holds** - a potion, an item or a jar - in his hand, in flight and where it lands (`[multiplayer]
  pose_share_held`, on). The pose format is new: both players need this build. Tests: pose_share_test, remote_pose_test.
- **Typing on the keyboard works under the laser** (`[openxr] laser_typing`, beside "Item tooltips at once under the laser", on,
  live; bearstonem/d2r-pcvr 34f20a8, MIT). While the laser points at a menu the game is kept in its controller layout, and there
  its text boxes take no letters. Nothing could be typed into D2RLoader's Host Game and Browse Games, a name or a password, even
  on a real keyboard. A real key now lets the game take its keyboard layout for a moment; the plugin's own Ctrl, Shift and Esc
  never count. Test: typed_keys_test.
- **Fixed: holding the other player (or an NPC) stretched your arms** (the two-PC co-op test of 0.183: grabbing the other player,
  your arms grew longer to keep holding as he moved). A held hand is drawn on what it holds, and the arm was lengthened to it - up to
  35 %. An arm never changes its length now: when what you hold is farther from your shoulder than your arm reaches (the hero's arm
  fitted to your span), the hand lets go, and takes nothing new until you open the grip. Not while your real hand is out of reach
  itself (it is drawn there as without a grab). Props held with grab_props too. `[weight] grab_arm_reach` (on; off = only the break
  distance lets go, as before). The log names the other player's body as such, not "NPC". Test: grab_bodies_test.
- **Many more props can be knocked about and taken** (`[weight] knock_props`, `grab_props`): 197 kinds of the game's props instead of
  101. New are barrel variants, broken chairs, stools and benches, boards and logs, bows, quivers and arrows, swords, axes, daggers,
  spears, maces, shields, helms, tongs, rakes and other tools, broken pottery, skull and bone pieces, onions, meat and fish, bags, open
  baskets and a figurine. Anything over 1.2 m stays put as before. The kinds are bearstonem/d2r-pcvr's catalogue version 4 (508c5d0,
  MIT). Together with our prefabs (the Rogue Encampment's camps), the catalogue now holds 36,350 props, up from 30,929. D2R VR
  Settings makes it again by itself on the first start after the update. Tests: props_scene_test, props_assets_test.

## 0.184.1 (develop build)

- **Fixed: weak graphics cards ran at 1-10 fps for the first minute in town** (a GTX 1650 SUPER, 4 GB, Quest over Link): the native
  path kept all 34 of the effect's pictures on the card, and two builds' copies at the size switch. Now only the current act's sky (and
  the ceiling's stone) is there, read in the background and dropped when no longer needed. The log's 10 s line also says how often the
  game window was in front and how the game's video-memory budget went (with the game in front Windows lets it keep more, which on a
  4 GB card can squeeze Link; another window in front is a workaround).
- **Fixed: without ReShade the item labels on the ground blinked between the eyes**: the per-eye correction ran only under ReShade.
- **Fixed: with ReShade the right eye's labels were shifted twice** while the right eye was not a replay of the left (the first minute
  in an area, after a hitch).
- **Fixed: the two eyes showing different moments in heavy fights** (ReShade mode): re-setting the same area paused the right eye's
  replay for about 10 s each time - 60% of a player's session. Now only a new area pauses it.
- **Fixed: with "Floors stay where they were" on, floor jumped up and down next to the hero** (the player of 0.183's floor fix: "Floors
  stay didn't help, even worse ... it jumps to the right height right in front of me"). Some of a level - Act 4's mesas among them - is
  made of presets, one piece of map over several rooms, and the game gives all rooms of a preset one height: the first one drawn is
  worked out, the others copy it. 0.183 kept the heights room by room, and the copied rooms were never kept, so a preset came back at
  the height of whichever of its rooms came first that time, and the ground next to it went with it. Now a preset keeps one height for
  the game, whichever of its rooms is drawn first (`[render] keep_room_heights`, as before). Only the picture. Test: room_heights_test.

## 0.184 (develop build)

- **Fixed: Quest over Link - the hands stuck at the waist** (a Quest 2 player on Meta's runtime, "my hands were bound to my waist again",
  the wrist orbs gone): the runtime gave each controller's grip a place but no valid turn for the whole run, so the hands never got a
  pose. Now, on Meta's runtime only, such a hand is taken from the grip in the headset's own space or from the laser's aim pose
  (`[openxr] hand_space`, 2; 0 = as before). SteamVR, PS VR2 and Virtual Desktop are unchanged. Live.

## 0.183

- **Settings in seven languages**: English, Russian, German, French, Spanish, Portuguese (Brazil) and Chinese (Simplified), picked on the
  Home tab. The texts live in `mods\D2R-VR\lang\<code>.txt`: copy `en.txt`, translate it (by hand or with an AI) and your language shows
  in the list. Every block of settings has a **?** that says what it is for.
- **Multiplayer: see the other VR players move** (a new **Multiplayer** tab, on): in a TCP/IP game your head, hands and weapon go to the
  others and theirs come to you - their hero's head, arms and weapon follow their headset and controllers, their legs step the way they
  walk (back and sideways too), and they are solid for your weapon. Through D2RLoader's own plugin network, visual only. Everyone needs
  this version. The host now relays to every player, including a flat one.
- **Grab with your hand** (Weapon Weight): NPCs and monsters (the hand lands on the limb and the fingers close round it; a held arm bends
  at its joints against its muscles), the level's small props (jars, books, cups - carried and thrown with their weight), and items on
  the ground (picked up through the game's own pickup).
- **A light path for weak PCs, without ReShade** (Performance > Quality "Light: no ReShade", off by default): the mod draws the headset's
  picture itself - the second eye from the game's depth, the sky, a light fog (`[fog] light`), the HUD cut and the wrist globes - with no
  ReShade loaded. On a GTX 1050 Ti with a Quest 3: 44 fps with ReShade, 60-72 without. Work in progress: menus as a panel and the cave
  ceilings are not there yet in this mode.
- **Fixed: the hero's head shadow went missing** when the VR session started late.

- **Town NPCs' bodies are a setting of their own now** (`[weight] npc_bodies`, Settings > Weapon Weight > Monsters' bodies "Town NPCs and
  allies have bodies too"; live). It was `[debug] npc_bodies` - but a debug tick only draws or writes the log, and this one changes what the
  weapon meets. Your old value comes with it (Settings moves it the first time it opens; the game reads the old place while the new key is
  not there). Nothing else changes: the weapon stops on them and sticks into them, hit by touch never attacks them.
- **The monitor shows one eye, steady - to record the screen while playing in VR** (`[render] monitor_eye`, *The left eye*; Settings >
  Home > Monitor (screen recording); live). In stereo the game's window showed each eye's picture as it was drawn - left, right, left with
  the eyes by turns - so a screen capture (OBS) flickered between the eyes and looked doubled. Now, after the headset has taken the other
  eye's picture, the window gets the chosen eye's instead: its own last picture, or with "Native OpenXR - eyes by turns" the picture made
  for it that frame (every frame new, as the headset shows it; *Monitor: eyes by turns - only pictures the game drew* keeps to drawn ones).
  With a VR render size apart from the window (a square picture in a wide window, which Windows stretches) the eye's middle is drawn in
  the window's shape, so the monitor shows it at its own proportions (`monitor_eye_fit`, on). The headset gets exactly what it got before;
  one copy on the graphics card a frame. With and without ReShade. Menus and loading: the flat picture as before. *Both eyes in turn* is
  the old window. The idea is bearstonem/d2r-pcvr's (desktop_one_eye, MIT). Test: monitor_eye_test.
- **Fixed: the floor that slid after a way back** (a player on flat, Act 4: "It was still flat in front of me! I went up to another area
  and when I came back, I was sliding. In the other acts too"). The game gives each room of a level a height when it starts drawing it,
  matched to the rooms drawn round it at that moment (the hero's own first), and forgets it when the room is out of sight. The edges of a
  level's tiles do not agree all the way round, so the same room came back a step higher or lower depending on the way in - after another
  area, a town trip, or walking round a block. From the game's camera above a height is invisible (it is drawn along that view); from ours
  the blocks of floor stood up, sank and slid aside with the void between them, and in VR first person the eyes went up and down with them.
  Now every room keeps the height it was first drawn at until you leave the game (`[render] keep_room_heights`, on; Settings > World >
  Scenery "Floors stay where they were"; live). Only the picture: the game's world is flat, nothing of the fight or the paths changes. The
  log says `room heights: hook in` and, the first few times a room would have moved, by how much. Test: room_heights_test.
- **Fixed: a spell on the right trigger flew where the last spell along the hand had gone** (a player's report on 0.182: Fire Bolt to
  the right, then Ice Bolt to the left - the Ice Bolt followed the old Fire Bolt's line, a reinstall changed nothing). With "Skill panel:
  skills on the right trigger and on A" (`[openxr] skill_rt_a`, on in the shipped ini) the trigger casts the game's RT slot, but the plugin counted only A, B, X, Y and RB as
  "a skill button held" - the one thing that lets the hand aim a cast in mode 4. A skill on RT (or LT + RT) went with the game's own aim:
  the hero's facing, which the last hand-aimed cast had left. The right trigger now counts too, so every slot's spell goes along the hand
  and off the auto-target alike. Only the aim of the game's own cast. F4. Test: pad_skill_test.
- **The laser over a menu: a grip tap turns the page** (`[openxr] laser_grip_tap`, on; Settings > the laser's boxes; the same player: "the
  laser cannot reach the Options tab"). In a menu the grips are the game's bumpers - the pages of the tabbed menu (inventory, character,
  skills ... options), the stash and a trader. While the laser pointed at the menu it kept both grips (the right click, Shift), so a page
  turned only after a stick had parked the laser. Now a quick grip tap with no trigger pressed is the bumper: left back, right on. Held
  longer or with a click, the grip stays the laser's. F4 only. The log says `laser: the left grip tapped over the menu - its press given
  to the game`. Test: laser_grip_tap_test.
- **Fixed: the laser could not reach parts of the screen** (two players: the inventory's Options tab, "other parts of the screen";
  `[openxr] laser_fit_window`, on). The laser moves the real mouse cursor, and Windows never puts it off the desktop - and a click goes to
  the window on top there. The shipped 1920 square game window does not fit a 1080p or 1440p monitor, and with a render size of its own
  (`[render] vr_resolution_px`, the default) nothing ever fitted it: the picture's rows past the monitor's edge (the bottom, or, with the
  window placed higher, the top with the tabs) were out of reach, and those under the taskbar clicked the taskbar. Now the window is kept
  inside its monitor above the taskbar - with a render size made smaller to fit, its shape kept (the picture in the headset keeps its
  size); without one only moved. The log says `laser - the game's window ... moved onto its monitor's work area`, and the laser says where
  it still cannot put the cursor (`out of the laser's reach there`). Test: laser_reach_test (the laser's whole way swept over the picture on
  a 4K, 1440p and 1080p monitor, under the taskbar and on a monitor left of the main one: 2934 of 8065 points out of reach before on 1080p,
  none after).

- **Eyes by turns: the name plate over a target (and the item labels) no longer doubles** (the author: "in eyes by turns this label also
  doubles", the plate over Warriv). The game lays its interface out for the eye drawn each frame - the left, then the right - so a plate
  jumped by its whole disparity between the frames each eye was drawn and made. Now that eye's layout is taken off first, at the target's
  (or item's) own depth: each eye shows it in the same place every frame. Where it stands in depth is still "Monster plates" and "Item
  labels" on UI: F4 body ("at its monster" = 1 puts the plate at the NPC's depth). Tests: plate_look_test.
- **Native OpenXR, the Apple Vision Pro on ALVR: "Each eye exactly as the headset gives it" is now a choice** (`[openxr] runtime_fov`).
  The player found the picture right with "Set each eye's angles by hand" set to the headset's own angles. That is now a choice of its
  own, "The headset's own angles, drawn off-centre" (2): no hand-setting. Centred (1, the default) stays the recommended one. It now hands
  each eye in as an image of its own with eyes by turns too. In 0.182 it was only with both eyes from one game frame, the other way
  being the part named inside the whole picture, which ALVR does not read.
- **Off-centre eyes: the names over monsters and items meet again in both eyes.** The right eye's picture is the left one's replayed, so
  the game's interface is laid out for the left eye; with off-centre eyes it now moves to where the right eye sees it.
  Effects at the right eye's outer edge can still be missing in it: the game draws only what the left eye's view holds.
- **The angle sliders step by 0.01 degree**, two decimals in the box, the ini and the log, and the headset's own angles are kept and copied
  with two decimals too (the player's 60.2 / 45.2 / 50.2 / 45.2 and finer). Test: eye_fov_test.
- **Fixed: the Barbarian's body leapt up out from under the camera** (Leap, Leap Attack; the author's headset test of 0.182: "everything
  works except the barbarian's leap"). The game lifts the hero's model itself on a leap's arc - 12 to 13.7 units, about 3.5 m, at the top
  (his log: `model matrix 12.55 above the look-at`) - while F4's camera stood on the game camera's point on the ground and rose only with
  the hips. 0.182's `[body] under_camera` fixed only the camera trailing him across the floor, which on his path never happened. Now, with
  `[body] under_camera` (on), the camera stays at your height over the ground and the drawn body is kept down with it through the arc;
  "Camera rises with the leap's arc" (`[body] leap_camera_up`, off; Settings > Body) flies the camera up with it instead, the body under
  it. The arms stay on the controllers all through the leap (the author's next test: "it takes the arms with its animation" - the hands
  were placed against the game's lifted model, metres over the body, and stretched up to it). Only the drawn body and the camera: his
  place, hit box, path and the leap are the game's. F4 only. The log says once per leap: `under camera: a leap or a trail of N ms - the
  hero's model up to X units over the camera's ground, Y across the floor; ...` with what was done or why not. Test: under_camera_test
  (his leap as logged with the hands on the controllers, and a pad's camera spring).
- **Eyes by turns: less doubling in the eye made on the graphics card** (native OpenXR, first person). Four fixes from
  bearstonem/d2r-pcvr (MIT, v0.3.25 - v0.3.28), each with its own switch on the Stereo tab, on by default, live:
  - **The dark rims round roofs and trees go with them** (`[stereo] turns_rims`; his 2de7cbd). The game draws anything against the
    sky a pixel larger than its depth. That rim stayed with the sky and stood as a ragged dark outline beside every roof and treetop,
    in every other frame of each eye.
  - **No holes along a roof's ridge**: each pixel of a cell across an edge is sorted by its own texel (his 5fa6874). No switch: it is a
    plain fix.
  - **No frame-old ghosts beside near things** (`[stereo] turns_fill`; his 8ae54f2). A monster that had moved stayed in the strip
    the other eye could not see. That strip is now filled from what is behind it, and the medallions are hidden by that depth too.
    Stricter than his after the author's headset test (ticked, it added ghosting). It fills only a strip with the near thing on one
    side and what is behind on the other, and only over a frame-old copy of the near thing. What only that eye rightly sees stays:
    the eye's outer edge, a barrel behind a monster. The strip takes what is behind mirrored, not one column drawn out.
  - **The eye made is read sharper** (`[stereo] turns_sharp`, Catmull-Rom; his bd88507). Fine detail and text are no longer softer
    every other frame. The change is small in the headset: about a third more contrast in one-pixel detail, in the eye made only.
  - The 10 s eyes-by-turns log line now counts the made eyes read sharper, with their strips filled and with their rims moved.
- **The sky goes over the dark rim round things against it** (`[sky] cover_rims`, the Sky tab, on, live, first person; bearstonem/d2r-pcvr
  4071a4a, MIT). Silhouettes against the sky come out a pixel thinner, and a glow's light edge stays. **Install this version's DLL and
  D2R_DepthFog.fx together.** An older .fx ignores the switch; an older DLL leaves the new .fx as before. Test: turn_warp_gpu_test
  (fill, rims, sharp).

## 0.182

- **Native OpenXR: each eye's angles by hand** (`[openxr] fov_override`, off; Settings > Stereo > Native OpenXR, "Set each eye's angles
  by hand"). A stopgap for a headset or streamer whose picture stays distorted (the Apple Vision Pro on ALVR): four sliders - outer,
  inner, up, down, the left eye's, mirrored for the right - and each eye is drawn with exactly them and handed in whole with exactly them,
  live. A button copies the headset's own angles in to start from; the line under it shows them. Turn until the world looks right and
  send us the numbers.
- **Native OpenXR: "Each eye exactly as the headset gives it" now hands each eye in as an image of its own** (the Apple Vision Pro player
  on ALVR, 0.181: "no improvement"). ALVR's driver lays each eye's whole image over the headset's own view: it reads neither the view
  the game hands in nor the part of the picture it names. Each eye's swapchain now holds only its own view's part of the picture (the copy
  each eye always had, of fewer pixels) and is handed in whole, with exactly the headset's view. Both eyes from one game frame only; eyes by
  turns and F1's window are as before. Test: eye_fov_test.
- **Fixed: a lag spike at every cast, and the game's hitches on a PC whose log is slow** (a Quest 2 player on 0.181, GTX 1650 SUPER: "lag
  spikes when i cast orb now ... every cast is a lag spike"). On his PC a log line takes 29 ms to write (the lines of one block are that far
  apart; the plugin's start took 1.2 s for 30 lines, the watchdog's dump 26 s), against about 1 ms on the author's, and the thread that writes
  it waits: a Frozen Orb cast writes about eleven lines on the game's thread (the pad, the spell aim, the attack target's callers, the arm), and
  the pair after it took "game 334.8" ms. Now each line a thread writes itself is timed, and where 8 of the last 16 took 5 ms or more the
  lines go to the writer thread of `[debug] log_async` for the rest of the run - the game's thread copies the line and goes on; the log says
  so once (`vrcam: log_async on by itself`). At 1 ms a line nothing changes. `[debug] log_async_auto`, on (Settings > Debug; off = as
  before). Test: log_slow_test.
- **Only blades cleave, and only fast** (the author: "why does the staff go through the monster - only sharp swords should", "a blunt weapon must not go through -
  staves, mauls", "and swords only at a high speed"): a staff, a maul, a mace or a club now always stops on the body, however heavy or two-handed; a
  dagger, a sword, an axe or a polearm cuts through only coming in at `[weight] cleave_min_speed` m/s or faster (4; real swings are 2 - 6). The old
  `cleave_heavy_kg` (heavy blunt weapons cleaving) is gone. Settings > Strikes. Test: cleave_test.
- **The body under the camera while the game's camera trails** (a player: "the Barbarian's character model moving in front of the camera when
  using Leap or Knockback" - NOT fixed yet: in the author's headset the leap still lifts the body above the camera, with this on or off; next
  version). Played with a pad, the game's camera follows the hero on a spring (its own controller settings:
  `cameraSmoothingEnabled`, `cameraSpring*`) and trails him when he moves fast; F4's camera sits on that trailing point while the body was drawn
  where he really is. Now the drawn body is moved back under the camera for as long as it trails (`[body] under_camera`, on; Settings > Body,
  "Body stays under the camera in a leap"). Only the drawn body: his place, hit box, path and the leap are the game's. F4 only. The log says
  `under camera: the game's camera trailed the hero by up to N units ...` once per leap. Test: under_camera_test.

- **Spear and bow: walk on as soon as the blow is out** (`[gameplay] move_while_attacking`, ON by default; a player who does historical reenactment:
  "after I landed a thrust ... I was just left standing there"). With a spear, a polearm, a javelin, a bow or a crossbow, the hero no longer stands through the
  rest of the attack animation once the blow or the arrow is out: the left stick walks on. The attack itself, the stance before the blow, the hit, damage and
  mana stay the game's, and the next attack still waits for the whole animation's time (no faster attacks). It changes how Diablo II plays - untick it for the game's stop;
  in a network game the host's setting applies to every hero in its game, a joined player sends nothing extra. F4. Test: move_attack_test.
- **No debug switch ships turned on**: 0.181 went out with some test switches on (a log after every throw, the compute-shader log, bodies on town NPCs);
  they are back at their defaults, and a release build now stops if any debug switch is on.

## 0.181

- **Fixed: no Install ReShade in flat mode** (a player on 0.180: "Do not have a 'install reshade' option that I can see on the home tab"). In Flat,
  Settings left its status pass before D2RLoader and ReShade, so their rows stayed empty and the button never came. Flat now shows both and offers
  *Install ReShade* the same way VR does; a `dxgi.dll` renamed to `dxgi.dll.bak` can be brought back like `.off`; Settings writes its own log,
  `d2r_vr_settings.log` (the ReShade install's steps and the status decisions), and *Collect logs for support* packs it. Tests: reshade_as_test, mod_layout_test.
- **The hero's head casts its shadow** (`[arms] head_shadow`, on; Settings > Body; the author: "we remove the head and the shadow has no head"): in F4 the
  head is still not drawn into the eyes, but the hero's shadow on the ground keeps it. Test: head_shadow_test.
- **Settings: "Melee skills armed by their button" is on the Skills tab**, and the classes of its grid have a line between them.
- **The launcher shows updates on its main window** (D2R VR Launcher 0.3.6): each mod's card says "Update available: X -> Y" by itself, as the
  install view did - for D2R VR Authentic and for D2R VR Unleashed.

## 0.180

- **New defaults** (the author, 2026-10-25): "Each eye exactly as the headset gives it" (`[openxr] runtime_fov`) is on - the shadows and reflections
  are right with it and a streamer such as ALVR shows the picture undistorted; a stick's long press works while the stick leans up to 70 %
  (`[direct] hold_stick_max_pct`, was 20); the model visibility radius is 210 (`[render] model_radius`, was 200 - after Bear: the objects draw
  better), its slider in steps of 10; Leap and Leap Attack are aimed by the arc as well (`[gameplay] leap_arc`, on in this version's settings).

- **The skill panel opens ready to edit** (`[openxr] skill_panel_edit_first`, on; the author: "without pressing Edit skill - pick the skill for the
  button"): point at a button's tile and pull the trigger, the list of your skills comes up, and the one picked goes on that button through the game's
  own slot binding. Holding the trigger half a second on a tile picks it for the trigger, as a tap did before. Test: skill_wheel_test.
- **A strong strike cleaves** (`[weight] cleave`): it goes on through the body into the next one, slowed, each body passed spending the stroke's force
  (three Fallen, not ten). Every hit is the game's own attack.
- **Two weapons strike each other** (`[weight] dual_collide`): a weapon in each hand meets the other, steel on steel, and the knock plays the game's own
  block sound, louder for a harder knock (`clash_sound`).
- **Frame generation** (`[openxr] frame_generation`, experimental, off; Settings > Stereo): OFXR Bridge 0.2.1 by tig3rmast3r (LGPL-3.0-or-later) for
  this game's process only - FidelityFX (1) or NVIDIA (2); the author measured 50-60 -> 80-90 fps. Needs a game restart: switching it on while playing
  (a new VR session) left the headset black, so in this version it starts with the game. While it runs, `runtime_fov` is set aside (the two together
  went black). Virtual Desktop's SSW halving is warned about.
- **Fixed: a black sky from a stray ReShade** (a player's logs: "ReShade64.dll did not load (error 1114)"): with no ReShade in the mod's own
  `reshade` folder, the plugin and Settings took a `ReShade64.dll` beside D2R.exe - another mod's or an old one - which refused to start, and
  Settings said ReShade was installed and hid *Install ReShade*. D2R VR's ReShade is now only ever `mods\D2R-VR\reshade` (or the player's own
  dxgi.dll); Settings shows *Install ReShade* again, the install script no longer swaps in the stray file, and the log collector packs the game
  folder's ReShade.log and ReShade.ini. Tests: mod_layout_test, reshade_as_test.
- **Fixed: a crash on switching characters without restarting the game.** The touch melee, the wrist status and the other features that ask the
  game's server kept the pointer to the server's game after that game ended; the next game's first ask used the freed old one and the game died in
  its own unit lookup (D2R.exe+0x48FECF). The game is now forgotten when the world camera goes (the title, the character screen, a load) and when
  the client has no hero, and is not learned again until the world camera is back.

- **Point skills: hold for an arc and a circle** (the author: "a ray from the left controller, as in VR games' teleport ... no farther than 50 cells",
  "Fire Wall and Meteor - the same logic", "the other skills cast at a distance - the same"). VR first person (F4), the skill on one of the pad's skill
  buttons (every slot of the skill panel's table: B, X, Y, RB, A and RT, with or without the left trigger): a tap casts where the headset looks; held, nothing is cast yet - a red arc leaves the tip of
  the staff as the game drew it (else the hand) and a circle sits where it lands: raise the hand to throw it farther, lower it to bring it nearer, never
  past 50 cells (`[gameplay] point_max_cells`; 48 is used at most - the game refuses a point 50 cells off). Let go and the slot's own button is pressed
  once with the circle as the cast's point; the left stick still walks; a menu opened while it is held casts nothing. The skills, read from the game's
  own Skills.txt for the ones cast onto a ground location: Teleport, Fire Wall, Meteor, Blizzard, Hydra; the Necromancer's area curses, Bone Wall and
  the golems; Fissure and Volcano; Fire Blast, Shock Web, Blade Sentinel, the sentries and Mind Blast; the Warlock's Blade Warp, sigils, Apocalypse,
  Abyss and demons (`[gameplay] point_skills`, ids, editable). Mana, cooldown and every check stay the game's; the ground under the circle is not
  checked for walkability. Leap and Leap Attack join only with `[gameplay] leap_arc` (off: they stay where you look). `[gameplay] teleport_circle`,
  on (Settings: Skills, with the distance, height, colour - each skill its own, by its element by default - and opacity sliders and the leap box). Off: as before. Test: point_cast_test.
- **No inventory in a fight by accident** (the author: "the inventory opens all the time in a fight"): a stick's click is a long press (the inventory, the
  skill panel) only while that stick leans no more than 70 % (`[direct] hold_stick_max_pct`; Settings > Controls, next to "Long presses"; 70 % opens,
  71 % does not); held with the stick pushed further it opens nothing. A quick click is still the map at any lean (the author: "if I run and need to
  look at the map, I must not stop"). The lean is the stick as the hand holds it, also where the layout sees it centred (just after a game panel
  closes with the stick pushed, or while a gesture takes it). 0 = no limit, as before. Test: direct_input_test.
- **Bone Armor lower, below the eyes** (the author: "a slider for its height from the ground - lower, it may not be in the way so much in VR"):
  `[render] lower_own_effects` (on in the shipped settings) with *Bone Armor's height, cm* (`own_effects_height_cm`, -150 .. +50, -60 shipped) -
  in F4 Bone Armor and the other solid effects (Blade Shield, Energy Shield, the shrines' overlays) are drawn that much lower or higher than the
  game puts them: the overlay's world matrix, moved after the game computed it. Visual only; the log says per effect whether it was moved.
  Settings > Body > Effects around the hero. Test: own_effects_test.
- **Barbarian: Leap and Leap Attack go where you look** (the author: "the Barbarian's leap should go where the headset looks"). In VR first person
  (F4) a Leap or Leap Attack, cast with its own key or slot as ever, now lands where the head's gaze meets the ground - not where the hand or the
  game's cursor points; Leap Attack goes at the monster the gaze is on, when there is one. A gaze that meets no ground within the skill's range
  (looking ahead or up) leaps the full range that way. Only the cast's point (or monster) is the gaze's, given to the game's own target lookups and
  aim point: range, cooldown, mana and the leap itself stay the game's. `[gameplay] leap_by_gaze`, on (Settings: Skills). Off: as before.
  Test: leap_gaze_test.
- **An arrow on the map shows where you look** (a player in flat third / first person with a DualSense: "Is there a way to add directional marker
  to mini map character marker?"). The game's map is drawn for its own camera from above, so in our views it never turns: a small gold arrow beside the
  hero's marker in the middle of the mini map (and of the whole-screen map) now points where the camera looks, on the map's own isometric lines - flat
  F2 / F3, VR F2 / F4, in the picture and on the map in the hand. Painted over the game's map only; F1 and the floor (VR F3) as before. `[hud]
  map_direction`, on (Settings: UI: F3 eyes, UI: F2 behind, UI: F4 body). Test: map_direction_test.
- **Your D2RMM mods load with D2R VR again** (a player, 0.179: "I had D2RMM working with this previously. But now it doesn't seem to work"). The game
  loads one mod, and since 0.170 D2R VR is that mod (`-mod D2R-VR`), so the mod D2RMM builds (`mods\D2RMM`) was left out; D2RLoader 1.3.1 cannot layer
  mods. Now START and the launcher's Play copy the data files of your other folder mods into D2R VR's mod (`mods\D2R-VR\D2R-VR.mpq`) before the game
  starts, and take them again when you build your mods again in D2RMM (`[mods] merge_data_mods`, on; Home > Other mods, which also says what was found).
  Not merged: another VR mod (D2R-PCVR), a mod with D2RLoader plugins of its own, a packed .mpq, the names in `[mods] merge_skip`. Two mods with the same
  file: D2RMM's is taken; a file D2R VR has too gets D2R VR's one change on top of yours (the canoe, the Arcane Sanctuary's stars), else D2R VR's stays.
  Only what was copied is ever taken out (a record, `mods\D2R-VR\data_mods.txt`); D2R VR's own files are never lost. Your characters stay in D2R VR's
  save folder (not D2RMM's `mods\D2RMM`). Each choice is in `d2rloader\logs\d2r_vr_data_mods.txt`. Unticked: their files go out at the next START.
  Tests: data_mods_test, start_helper_test.
- **Native OpenXR: "Each eye exactly as the headset gives it"** (`[openxr] runtime_fov`, on; Settings > Stereo). A player's report from
  0.179, with an Apple Vision Pro on ALVR into SteamVR: "with the Steam menu open, the D2 world renders perfectly ... When I close the Steam menu,
  everything looks cross eyed and heavily distorted". Each eye is handed back as exactly the headset's own view, as other games do and as FlatVR
  does; our own view, symmetric and cropped to the window, is shown wrong by a streamer that takes only the headset's own view right. Both eyes are
  drawn with one centred view, as wide and as tall each way as the headset's widest and tallest side (bearstonem/d2r-pcvr's
  `symmetric_projection`: the game's light binning takes the view as centred), and only each eye's own part of the picture is handed in - so
  the lighting and the names over monsters stay right in both eyes (drawn off-centre, the lighting had a seam down the picture). The two choices it replaces are hidden while it is on.
- **Native OpenXR: OpenXR layers known to break the picture are turned off** (`[openxr] block_listed_layers`, on; the list is
  `[openxr] blocked_layers`, Quad-Views-Foveated for now). Only while the eyes are drawn our own way (runtime_fov off), for the game only, through
  the switch the layer names for it; the registry and other games are untouched. Overlays (XSOverlay, fpsVR, OpenKneeboard), OpenXR Toolkit and
  every other layer are never touched. The log names every implicit layer found, and Settings > Home names a listed one as a warning.
  Tests: api_layers_test, eye_fov_test.

- **The bow's aiming line is off again** (a player: "the crosshair/aiming aid for the bow breaks the immersion"): `[debug] bow_aim_ray` went out on in
  0.179 with the author's own settings; it is a debug drawing, off in the shipped settings again (Settings > Debug).
- **Bow: the arrow goes where the bow points, in one line** (a player, 0.179: "my arrows often fly off to the side, then seem to straighten out mid-flight,
  almost like they're rocket-propelled ... as though the arrows are taking their directional cue from the other hand"). Two causes, both fixed:
  - the game reads a shot's aim when it takes the press - late while the hero is still in his last attack - and the drawn line was the aim only for 0.4 s
    after the release and never while a new draw was held: a later read took the bow hand's own pointing. Now the released shot keeps its line until the
    game takes it (`[bow] shot_line_hold`, on; 1.5 s, a new draw or not);
  - our drawn arrow (`arrow_flight`) left the bow and swung onto the game's path, which starts at the hero's body beside the line. Now the shot's own arrow
    flies straight along its line from the bow when the line met nothing (`[bow] arrow_flight_straight`, on); aimed at what the line met, as before.
  Tests: bow_draw_test, arrow_flight_test.
- **Bow: the nocked arrow rests on the bow, not through it** (the same player: "the arrow doesn't actually rest against the bow - it just passes right
  through it"). The rest point was the bow hand's controller point plus 2.5 cm up (`arrow_rest_*_cm`, a set offset); now it is where the bow model itself
  lays its arrow - the nock's line at rest crossing the riser, read off the bow's own skeleton (`[bow] arrow_rest_model`, on). The bow is turned along the
  line from the string hand through it, the arrow lies on it and the shot goes along it; the offsets are only the fallback while the bow's bones are not
  read. Test: bow_rig_test.

- **Strike by force is on the Strikes tab now** (the author: "move it to the Strikes tab"): *Hit by the strike's force* and its sliders sit in their own
  group, "Strike by force", above "Which contact counts as a strike" - they decide which strike is a hit, as the groups there do. The keys are the same.
- **The hands always reach the controllers** (`[arms] full_reach`, on; a player: "my character's arms seem too short ... they shrink even further as
  they pass across the torso ... the other hand lets go of the weapon"): an arm stopped at its own length, so a hand farther from the hero's shoulder
  than that - a slash across the body (the hero's shoulders are his, a barbarian's wider than yours), a two-handed hilt at the far hip - was drawn
  short of the controller, the weapon with it, and the second hand came off the shaft. Now the shoulder comes along first (the hero's own collarbone
  turned toward the hand, at most 20 degrees) and the arm lengthens for the rest (at most 35 %). Drawn bones only. The log tells the arms as drawn.
- **The T-pose is taken only with the arms straight out to the sides** (`[calibration] strict_tpose`, on): the hands may no longer be 22 cm ahead of
  the eyes, and a span under 0.88 of the eye height is refused as arms not stretched. The author's standing measurements had been 1.63 m one day and
  1.50 m another (seated 1.68 m); the 1.50 left the arms short. Measure again if yours was taken with the arms forward.
- **The arm span by hand** (the author: "a slider right under the calibration button that can be moved by hand"): the headset settings' Body
  page has **Arm span - / +** under *Calibrate body*, D2R VR Settings > Body has *Arm span by hand*: the hero's arms grow or shrink as you watch,
  a centimetre a press. It is the measured span itself (`[calibration] arm_span_m`): a new measurement sets it again and the slider moves to it.
  With nothing stored it shows the span in use ("auto") and starts from it. A span with no eye height now counts standing too (the arms only).
- **Not measured: arms of a person's length** (`[calibration] default_span`, on): with no measurement in use the hero's arms are fitted to the span
  a person of your eye height has (0.95 of it), the hands 1:1; before, the hero's own arm length times `[arms] scale`.

## 0.179

- **Monsters' shields and weapons stop your weapon** (`[weight] monster_shields`, on): what a monster holds - its shield, its weapons - is a body of
  its own, found where the game hangs the item on it; a blow they stop is no hit (a thrust into a shield neither), only a real blow (as fast as one that
  would have hit) counts as blocked. The melee boxes debug draws them violet and orange.
- **Parrying** (`[weight] parry_feel`, `parry_block_show`, `parry_claw_block`, `parry_shield_smite`, on; `parry_counts_hit`, off): a monster's weapon
  meeting yours during its swing stops it with a strong pulse; the game's own block (a shield, the Assassin's Weapon Block) is shown as a parry; a
  Paladin's shield put into a monster's swing presses Smite through the game's own key. Whether the monster hits is always the game's roll.
- **Hits judged by the strike's force** (`[weight] strike_by_force`, on in this version's settings): what a strike puts into the body - its impulse,
  and for an edge its cut - against a threshold from the weapon's own mass and kind (blunt, edged, piercing: Settings > Weapon Weight), set from the
  author's 225 recorded blows; a light touch, a falling weapon or one with no hand on it is no hit. Unticked: the blade's speed as before.
- **Only the metal hits** (`[gameplay] melee_metal_head`, on): a polearm's, spear's, axe's or mace's head and a sword's blade strike; the shaft or the
  hilt only pushes (a player: "the poleaxe kills monsters with the back end of the shaft"). Where the head starts is read off each weapon's own
  model. An axe's, hammer's or polearm's head has a volume of its own beside the shaft (`melee_head_volume`, on), and the shaft is as thin as the model's.
- **Two weapons, each a weapon of its own**: drop one with its grip and the other stays a full weapon; the second drops, goes to the back and is
  drawn from behind its own shoulder (the left one's from the left); a hand that holds a weapon takes no other; any empty hand draws from either
  shoulder; a weapon handed to the other hand lies in that hand's palm; the second weapon sticks into a body as the first does.
- **A javelin or a throwing weapon is the weapon in the hand from the equip** (`[gameplay] melee_touch_thrown_held`): it hits by touch without
  squeezing the grip first. **Swords thrust** (a poke with the point, or a run in with it held forward).
- **The three-headed flail** swings its three balls apart, each with its own hit sphere. **The Necromancer's heads** hang from their cord and swing
  (`[shield] heads_hang`). **The zombie's head** and the **quill rat's tail** have their capsules back; the extra ones are gone.
- **The left trigger can be bound** to an action of its own; the second row of skill buttons then turns off (greyed in the skill panel).
- **The hero's strength** counts as it is (`[weight] strength_honest`) and **two hands hold twice as hard** (`[weight] two_hands_double`), both on in
  this version's settings.
- **Bone Armor turns slowly** (the author: "let it turn slowly", "bring back the slow-down slider and make its lowest even lower"):
  `[render] slow_own_effects` (on in the shipped settings) with *Bone Armor's speed* (`own_effects_speed_pct`, 1 - 100 % in steps of 1,
  20 % shipped; the first version's lowest was 5 %) - Bone Armor and the other solid effects turn at that share of the game's speed in F4,
  with the effect's own playback speed (now found by signature in every build). Visual only. Settings > Body > Effects around the hero.
  Test: own_effects_test.
- **Flat mode with a gamepad: the right stick looks up and down** (a player with an Xbox pad: "the right stick pitch doesn't change the camera
  angle up and down"). `[camera] stick_pitch_flat`, on (Settings > Controls, flat only): in first and third person the right stick's up / down is
  the mouse's look up / down; left / right turns as before. The log now says, every 2 s while a real pad's left stick is pushed in flat mode, what
  the stick was and what the game got ("flat pad: the left stick ... -> the game ...") - the same player finds the left stick walks the screen's way,
  not his camera's.
- **Fixed: a canoe hanging in the sky over the Kurast Docks** (the author: "the flying boat - put it on the water"). The town's HD scenery
  places one canoe 50 units up, where the view from above never looks; in first person it rocked over the huts. Found by
  bearstonem/d2r-pcvr (bed674b), whose mod takes it out; ours keeps it and lays it on the water by the western docks, where its
  prefab was built (its keel on the town's water plane). D2R VR Settings makes the town's scenery file from your own game with
  that one number changed, inside the mod (mods\D2R-VR\D2R-VR.mpq), when it opens and at the end of Setup; nothing you play
  with changes. `[world] kurast_boat`, on (Settings > World > Scenery; unticked = the file taken out again). Test: kurast_boat_test.
- **Bone Armor no longer covers the eyes in first person** (the author: "this bone armour round the Necromancer - we wanted to make it
  see-through"). The option was set the effect's "Fade" and nothing changed: Bone Armor's bones are an opaque lit mesh, and in the game's own
  files only its faint trail takes the Fade. Now the game's HD files mark the effects with such a solid part (Bone Armor, Blade Shield, Energy
  Shield, the shrines' overlays) and in F4 these are not drawn at all whenever *Own effects left* is under 100 % (the game's own switch, the one
  it uses for a unit at alpha 0; switched off again if the game turns it back on). The other effects (Frozen / Shiver / Chilling Armor, the aura
  rings) are faded with "Fade" as before. The bones themselves turned out to be the game's own models made by the effect's script, which
  the effect's switch does not reach (the author's test: still there): these are hidden too, as the game hides an overlay's model at alpha 0
  (`SetVisibleLayers`), only those at the hero's place. Visual only, F4 only; other players and F1 - F3 see it as the game draws it. Still `[render]
  dim_own_effects`, off in the shipped settings (Settings > Body > *Draw the hero's own effects fainter*); the log says per effect what was done.
  Test: own_effects_test.
- **A sword thrusts** (the author: "it is a sword - it must thrust"): `[gameplay] melee_thrust_on_sword` is ticked to begin with, one- and two-handed alike
  - a poke with the point counts as a thrust, and with `melee_thrust_with_run` a run in with the sword held point first does too (and sticks it in with
  `[weight] stab_in`). Swings are as before. Test: thrust_stroke_test.
- **The hero's strength, as it is, and two hands twice as strong** (the author: "a Barbarian at 300 % still finds a Two-Handed Sword heavy, even in two
  hands"). `[weight] strength_honest`: the margin over a weapon's Strength requirement is Strength x the class' multiplier / the requirement, as it is - the
  old +50 on each side made 105 against 35 a margin of 1.82 instead of 3; a weapon that asks none counts as 10 and the steel keeps its floor, so a light
  weapon still weighs something. `[weight] two_hands_double`: with both hands on a weapon each holds it twice as hard (the mod's physics and the
  weight-physics library alike) - in a test a polearm held out in both hands sinks 2.3 degrees instead of 4.7. Both off by default (Settings > Weapon
  Weight); the log's strength line says which is on. Tests: hero_strength_test, weight_strength_test.
- **Fixed: the gamepad did nothing in flat (2D) mode** (a player, 2026-10-24). Flat mode hides the pads from the game (`[input] flat_no_pad`, on)
  so its menus stay in mouse and keyboard mode - and so a real gamepad never reached it. Now the pads are hidden only until a real pad is used (a
  button, a trigger, or a stick pushed well past drift): from then on the game sees it (`[input] flat_pad_on_touch`, on; unticked = hidden for
  good). Both are now in Settings > Controls > Mouse and keyboard (flat only). The log says "the real pad was touched". Test: pad_presence_test.
- **Fixed: in flat mode the aim went off on stairs, ledges and raised floors** (players: "if there is a height difference in the game, the aiming
  goes away"; also "monsters cannot be targeted after a while"). The game draws raised ground pushed along its own view from above and finds the
  mouse's point by a ray that is right only along that view: from first or third person, on a floor 1 m up, it landed 2 to 14 cells off (the further,
  the worse) - fine again back on base ground. Now the same ray goes into the game's own floors and the cell under the ground drawn at the
  crosshair is the mouse's point: the hover, a click and a skill's point. Only the point; the game's own targeting does the rest
  (`[input] flat_aim_ground`, on; Settings > Controls, flat only; unticked = as before). `[debug] flat_pick` says per click how far the game's own
  point was. Test: flat_ground_test.
- **Fixed: the bow drew but no arrow flew when the pad's A slot held a skill** (most likely a player's report on 0.178 - the same on 0.175 and with a
  reset ini: Quest 3, direct input; his log shows a spell on A). The bow draw's release presses the game's attack, the pad's A - and the game casts
  whatever skill its A slot holds: a spell there is cast and no arrow comes. Now the release is the bow's own arrow (`[bow] draw_shoots_arrow`, on in this version's settings): a skill on A that is not a bow skill is
  read as the plain Attack for the release's own press; a bow skill on A stays, and a skill armed from the quiver comes first (with a skill on A it
  never did before). The A button itself and every other slot are the game's as ever. Tests: bow_quiver_test; weight_drive_test checks that a bow
  with its quiver is no weapon of the weight model's.
- **The shot arrow drawn by us** (`[bow] arrow_flight`, off; Settings > Bow, "draw the shot arrow ourselves", F4): the arrow or bolt leaves the bow -
  not the hero's chest - and flies along the shot's line; with `[bow] pitch_aim`, up or down the stairs to the monster or the ground the line met
  (stuck in the ground where something stands near), arriving when the game's own arrow does. It is the game's own arrow model put where we draw it
  (the renderer's world matrix of the hero's arrow missile, the potion hide's hooks); the game's missile, its hit and its damage are untouched.
  `[debug] arrow_flight_trace` logs each arrow; `[debug] arrow_flight_fx_off` switches the arrows' own effects off for a test. Not yet tried in the
  headset. Test: arrow_flight_test.
- **Fixed: old frame lines left round the monster's name plate in F4** (Serg, 2026-10-24: "they are cropped badly, old frames stay above and
  sometimes at the side"). A plate made smaller, fainter or set at its own depth (`[hud] monster_size`, `monster_far`, `monster_alpha`,
  `monster_near_body`) is cut out of the interface by a box; the box came from the plate's widgets read every 10 ms, while in a headset the plate
  moves with every turn of the head, and its margin above and below was too thin for the frame's light top line. What the box missed stayed where
  the game drew it. Now the box moves with the plate in each frame (the plate's anchor call, `vr/mob_bars.cpp`, says where the game hangs it; the
  box covers its last three places), a new target's box is as wide as the widest name read until its own is read, and the margin is half the plate's
  height all round (the bar in the room, `monster_bar_room`, is cut with the same box). Not yet seen in the headset. Test: plate_world_test.

## 0.178

- **Fixed: the game died on leaving the Arcane Sanctuary** (the author's crash, 2026-10-23, d2rl-vrcam.dll+0x1310E3). The humanoid check of the monsters'
  weight let a skeleton have up to 256 bones but kept their names in arrays of 160: a 161 - 256 bone model overran them. Now the arrays hold 256 and a
  longer skeleton is not judged. Test: monster_humanoid_test (with the old arrays it dies of the same overrun).
- **A weapon in each hand, or in the left hand alone, is a body of its own** (a Barbarian player and the author: "two weapons pass through the doll",
  "a dagger in the left hand is not seen at all"). Each held weapon has its own mass and hand, stops on the monsters' limbs and pushes the doll; it
  was the right-hand weapon alone before. Tests: weight_dual_test (through the real libraries too), blade_push_test.
- **Fixed: a fast blade passed through a thin limb** (the author: "one-handed weapons pass straight through without slowing"), and a swing carried
  on is no longer snapped back through the body.
- **How hard a weapon sticks goes by the class** (`[weight] stick_by_strength`, `stick_pct`; the author: "a Barbarian's sword should practically
  never get stuck"). The class strength multipliers of Weapon Weight > The hero's strength decide how easily a weapon wedged between monsters or
  stuck in a body comes free (a Barbarian at 200 % almost never sticks, a Sorceress at 80 % does); the body's surface stops the weapon the same for
  every class.
- **Belt potions** (Settings > UI: F4 body > Belt potions; on in this version's settings):
  - a bottle in reach glows from inside (the game's own highlight) instead of the ball (`[hands] belt_inner_glow`);
  - a drunk potion leaves the bottle in the hand: the cork gone, the bottle see-through and darker (`belt_empty_bottle`) - throw or drop it, it falls
    with its weight. (Most potions paint their liquid into the glass, so the glass cannot turn truly empty with the game's models);
  - a full potion dropped on the ground falls with its weight and the game drops the item there (`belt_drop_ground`);
  - a healing / rejuvenation / antidote / thawing potion thrown to your mercenary is his, the game's own way (`belt_throw_merc`).
- **Controls:** two grips held mean nothing any more (the headset settings open with a long press of the right stick); a grip that holds the
  weapon blocks no button (`[weight] weapon_grip_no_chord`, on in this version's settings); a melee skill can be armed for one blow
  (`[gameplay] melee_skill_arm_once`, off).
- **The bow's quiver orbs** show only when there is a choice (the plain shot and at least one bow skill).
- **For the next versions, off:** `[debug] strike_measure` (each strike's force into the log - the first step of judging hits by force),
  `[bow] pitch_aim` (shooting up and down stairs - bows and crossbows are not ready, so their new features stay off).
- **The level's props are knocked about by your weapon** (`[weight] knock_props`, on in this version's settings; Settings > Weapon Weight > "Knock the level's props
- **Frame generation (experimental)** (`[openxr] frame_generation`, off; D2R VR Settings > Home > In the headset). OFXR Bridge 0.2.1 by
  tig3rmast3r (an OpenXR API layer, LGPL-3.0-or-later, github.com/tig3rmast3r/OFXR-Bridge) makes every other headset frame from the two the
  game drew, by optical flow - the game draws half the frames. FidelityFX (any graphics card) or NVIDIA's optical flow (RTX, GTX 1660 family)
  with its quality and resolution. Native OpenXR with both eyes from one game frame only: with the eyes by turns it is asked to stand aside
  (each eye would get a quarter of its frames real - bearstonem's measure). Loaded for this game's own process only: the plugin names
  `d2rloader\d2r_vr_libs\ofxr` to the OpenXR loader (`XR_API_LAYER_PATH`) and asks for the layer in xrCreateInstance - no registry entry,
  no tray program, nothing for other games; if the instance fails with it, it is made without it. Switched on while playing, the VR session is
  made again so the new instance loads it (a moment of black); a request the running bridge fails makes the session again once (Virtual
  Desktop after by turns: 0x80070057); under Virtual Desktop a rate halved again is its SSW - the log says to set SSW to Disabled (after
  bearstonem v0.3.27). Switched off it stands aside until the next start; the backend and NVIDIA's options reach the running bridge live
  through its control API (provider_api V1). The panels' swapchains are listed by the
  runtime itself, below the bridge, so it takes over the eyes only (through it SteamVR ran out of swapchains in bearstonem's test). D2R VR
  Settings downloads and installs the bridge on a click (its pinned release, SHA-256 checked, about 0.6 MB; needs the Microsoft Visual C++
  runtime x64). The idea and the way of loading it are bearstonem/d2r-pcvr's (v0.3.25, MIT). Not tried in the headset yet: the log says
  `frame generation: ...` at the start and on every change. shared/frame_gen.h, vr/frame_gen_lib.cpp; test frame_gen_test.

- **The level's props are knocked about by your weapon** (`[weight] knock_props`, off; Settings > Weapon Weight > "Knock the level's props
  about", F4). Cups, plates, bowls, jugs, vases, bottles, books, skulls, baskets, pails, stools, chairs, barrels and sacks near you stand where
  the game placed them until your weapon or your fist reaches them; then they fall off the table, bounce, roll and rest where they land, and the
  game draws its own model there (its world matrix, its last frame's for the motion vectors, its bounds). The weapon has its weight in it: in the
  weight library's new props world (d2r_vr_weight.dll 1.3, Box3D 0.1.0 by Erin Catto, MIT) the weapon is a body of its own mass pulled to the
  weapon as drawn by the hands' drive with the weight library's ceilings (300 N, 75 N m a hand), so a cup flies about the same off a dagger or a
  maul, but a barrel holds a light sword back and is shoved by a two-handed one. Only the drawing: no item, collision, sound or state of the
  game's changes; everything is back when the area loads again. The physics runs on a thread of its own at a fixed 120 Hz (its ideal processor
  the machine's last), never on the game's; the write into the game's matrices is once a frame and only while a prop moves. The idea, the
  catalogue of preset props (27,971 of 101 kinds from 2,100 presets on Steam 3.3.93787, made by D2R VR Settings from your game in about 6 s),
  waking, freezing, supports and the materials are bearstonem/d2r-pcvr's knockable props (MIT, 2026-10-22). Needs hit by touch (its blades
  strike) and the weight library 1.3; without it the tick is greyed out. `knock_strength_pct` (100), `knock_haptic_pct` (35). The held
  weapon's own step (vr/weight.cpp) is unchanged: it still runs in the skeleton hook once per head sample with the time since the last one
  (up to 50 ms, cut into 1/360 s pieces) - not a fixed step; moving it onto this thread is the next step. vr/knock_props.cpp, vr/props_lib.cpp,
  shared/props_scene.h, shared/props_presets.h, tools/settings/props_assets.cpp; tests props_scene_test, props_lib_test, props_assets_test;
  docs/notes/knock_props.md.

## 0.177

A test version (the author: "let people test"): the weapon sticking into monsters and the monsters' weight are ON in this version's
settings. Untick them in Settings > Weapon Weight to get 0.176's behaviour.

- **A pointed weapon sticks into monsters** (`[weight] stab_in`, on). A spear, dagger, javelin, throwing weapon - or any sword - driven point
  first into a monster's body goes in along its blade, meets the body's resistance, holds when you stop, and comes out when you pull it
  back along the blade (or tear it aside with a lever). Running in with the weapon held forward sticks it in too, without a push of the arms
  (with `[gameplay] melee_thrust_with_run`, on). After the HurricaneVR toolkit's stabbing rules, in the private weight library
  (d2r_vr_weight.dll 1.2). Settings > Weapon Weight: the least speed, the widest angle, the resistance, the depth, the tear, the unlock pull.
  Only the weapon's physics: whether a touch is a hit is unchanged. Tests: stab_test.
- **Humanoid monsters give way under the weapon's weight** (`[weight] monster_ragdoll` and `monster_ragdoll_pose`, on). A blow pushes the
  struck limb and, less, the whole monster by its mass (a fallen about 30 kg, a zombie about 50: one rule from the monster's size), muscles
  bring it back; the monster the game draws bends with it - the limb turns about its joint, the body leans - and the game's animation takes
  over again. Humanoids only, told by their own skeleton (a zombie is, a quill rat is not). The drawing only: where the monster stands and
  what it does stay the game's. Tests: doll_lib_test, doll_view_test, doll_pose_test, monster_humanoid_test.
- **Town NPCs have bodies too** (`[debug] npc_bodies`, on in this test version): try the stab and the push on them in town. They are
  never attacked - Hit by touch presses only on a monster the game calls hostile.
- **Every debug switch is on the Settings' Debug tab** (the author: "all the debugs must switch on and off on the Debug tab"): the thrust,
  stab, NPC-bodies, shield and toolbar-strip checks are copied there from their own tabs, and 26 debug keys that had no control at all got
  one. New debug tick: *Hit by touch: no attack (try the stab and the push)* (`[debug] melee_touch_no_attack`, off).

## 0.176

- **Fixed: hit by touch did nothing for a player who JOINED a TCP/IP game** (found in the multiplayer audit, 2026-10-22). Before a
  touch presses the attack it asks the game's server whether the monster is hostile and whether a wall is between; a TCP/IP client's
  server runs on the host's PC, so no answer ever came and nothing was pressed (the host and offline play were fine). Now, where the
  server is not in this process, the client's own units answer (vr/client_verdict.h, melee_touch.cpp `ClientProbe`): a monster with an
  owner - a hireling, a summon, anyone's - is not hostile (its owner's id, read in a game with tools/pet_recon.py), nobody in a town is,
  and the game's own line test on the client's units stops a touch through a wall. The press is still the game's own attack: the host's
  server decides what comes of it. Offline and as the host nothing changes. The log says once a second what the client's units answered
  ("melee touch: no server here - ..."). Test: client_verdict_test (mutation-checked). Not yet tried in a real two-PC game.
- **Fixed: "Thrust debug: only the thrusts" hid every poke once the straightness was set high** (the author, 2026-10-22: "I move the
  sliders but on the spear I never see a highlight"; his straightness 94 %). The tick shows only thrust attempts, and an attempt was
  "straight enough by the player's own threshold" - so at 94 % every real poke failed it and was hidden: no tint, no log line, just when
  the readout was needed. Now an attempt is a path at least half along the blade (the slider's floor): a poke at 80 % shows orange with
  "not straight 80 / 94", a swing (across the blade) stays hidden. Test: thrust_stroke_test (mutation-checked).
- **Thrusts: the whole weapon is measured, not its tip** (the author, 2026-10-22, with a spear: "it should not work like this";
  "measure not the tip but the angle of the whole weapon and its deviation"). The tip of his spear sits 2 m ahead of the hand: the
  small turn every real poke has swung it sideways more than forward - his eleven pokes read 51 - 76 % "straight" (so none counted at
  70 %) - and kept its speed over the rest threshold, so a poke hardly ever ended as one. Now the thrust follows the GRIP (the hand's
  place on the weapon's axis, vr/thrust_stroke.h GripBlade: the thrust engine steps on it and a point 0.5 m ahead), its straightness is
  the grip's movement against the weapon's axis, and a new check says how far that axis TURNED during the stroke: up to 35 degrees is a
  thrust, more is a swing (Why::Turned, "the weapon turned"). The thrust debug readout and its log lines show "turn 10 / 35 deg". Test:
  thrust_stroke_test (his poke: 57 % by the tip, over 95 % by the grip, counts at the shipped 70 %; a 70-degree swing and a push that
  turns 40 degrees do not - mutation-checked). The thrust debug's blue now comes the moment a poke has met every threshold (it waited
  for the poke's end, the pull-back: "it tints half a second after the poke"); a refusal (orange) still waits for the end.
- **Thrust weapons never hit moving from the point toward the handle** (the author: "a movement from the point toward the handle must
  not count"). Settings > Strikes > Thrusts: *Thrust weapons: never hit moving point-to-handle* (`[gameplay] melee_not_backward`, off).
  Ticked, a weapon that thrusts refuses a contact whose touching point moves within 60 deg of the handle's direction along the weapon -
  its thrust and its swing: a jerk back whose butt met a monster behind used to count as a swing (the toward rule saw the butt going at
  it, and spears are not head-only). Backing away with the weapon pointed at a monster was never a thrust (the thrust adds only forward
  movement along the weapon). Tests: strike_direction_test (butt-first refused, thrust and sideways sweep count), thrust_stroke_test
  (backing away 3 m/s: not a thrust).
- **Thrusts: running with the weapon counts - a charge** (the author: "if I run with the spear that must count as acceleration and
  movement", "not only the spear, every thrusting weapon"). Settings > Strikes > Thrusts: *Thrust: running with the weapon counts (a
  charge)* (`[gameplay] melee_thrust_with_run`, off). Ticked, every weapon that thrusts is measured in the world: the hero running or
  walking with it held point first is the thrust's movement, speed and acceleration too - run into a monster with the spear forward
  and it is a thrust (still only along the weapon, and not with a big turn). Unticked: the arms' alone, measured in the room, as
  before; swings are always the arms' alone. Test: thrust_stroke_test (a 3 m/s run with still hands: no thrust in the room, a 60 cm
  thrust in the world).
- **The weapon meets the monsters' limbs, not one capsule** (`[weight] monster_bodies`, on in this version's settings). The weapon in your
  hands stops on a monster's own body: a capsule for each limb, made from the game's own model of that monster (its part entities' meshes
  and their bone boxes, vr/monster_rig.h), not one round capsule for the whole monster. A model whose skeleton does not read keeps the game's
  capsule. Physics of the weapon only - whether a touch is a hit stays as it was. `[debug] melee_boxes` draws the limbs (pink), a monster that
  kept the capsule (blue) and the one the weapon rests on (white). Tests: monster_rig_test, monster_bodies_test.
- **Fixed: on a Quest 2 over Link (Meta's runtime) the hands stayed at the belt while the sticks worked** (a player, 0.165 - 0.175). Meta's
  runtime tracks bare hands OR controllers, and our hand trackers asked for bare hands; now there are none on Meta's runtime (`[openxr]
  hand_trackers` 2, the default; 1 = as 0.175, 0 = never). Test: hand_trackers_test.
- **Javelins and throwing weapons thrown from the left hand** (the author: "if I move the javelin to my left hand I must be able to throw
  it"). Settings > Weapon Adjust: *Throw from the left hand when the weapon is in the left hand* (`[hands] throw_left_hand`, on in this
  version's settings). Take the weapon with the left hand (the weight model's hand-over) or put it in the game's left slot: the left grip and
  swing throw it, and hit by touch strikes with it. The throw is the game's own. F4 only. Tests: throw_hand_test, throw_gesture_wire_test.
- **Room-scale walking: smoother, a dead zone of 0, on by default** (the author: "it moves in jerks", "the dead zone to 0"). The game never
  walks the hero slower than a quarter of his walk, whatever the stick says, so a small step is now walked as short pulses at that least speed
  (no more run past the head, stop and wait), and the view always follows your head smoothly. The dead zone may be 0 (this version's
  default), and a thumb resting on the stick no longer takes the walk over. New: *Room-scale walking: your body stays under you (smooth)*
  (`[openxr] roomscale_body`, off) draws the body under your neck while the hero catches up - the drawing only. Test: room_walk_test.
- **Quest and level-up notices on a card in the room** (they were never seen in the headset: the interface's toolbar cut hid them). UI: F4
  body: *Quest and level-up notices on a card in the room (F4)* (`[hud] notice_card`, off) and *Notice card: seconds shown*. The game's own
  picture of the notice, 1 m ahead of where you looked, then a fade; the game's panel stays the game's. Idea: bearstonem/d2r-pcvr (MIT).
  Test: notice_card_test.
- **A staff held upright aims along the arm** (the author: "if the staff is tilted that way, the attack goes there"). Settings >
  Auto-target: *A staff held upright aims along the arm* (`[hands] staff_upright_arm`, off). Near vertical the drawn arm aims (shoulder through
  the palm), blending into the staff's own axis as it tilts. Aim only. After bearstonem/d2r-pcvr (MIT). Test: staff_upright_test.
- **Fixed: the game died with a GPU hang under Virtual Desktop** (DXGI_ERROR_DEVICE_HUNG, 9 times since 0.172). A headset picture remade
  mid-session was destroyed inside the game's present, and Virtual Desktop's runtime waits there for the game's queue to drain - which it
  never does from inside the present. Now such a picture is destroyed only once the queue has drained.
- **Tests for the next versions, all off:** `[weight] stab_in` (a thrusting weapon sticks into a monster's body - still being tuned,
  with its sliders and `[debug] stab_debug`), `[weight] monster_ragdoll` (humanoid monsters give way by their weight - only the capsules move
  yet, `[debug] monster_ragdoll_view`), `[debug] melee_touch_no_attack` (a touch presses no attack - to try the two above), `[debug]
  pose_share` (other VR players' heads and controllers as markers in TCP/IP games, through D2RLoader's own plugin network).
- **This version's settings** (the author's, as every release): thrusts may come from running with the weapon (`melee_thrust_with_run`)
  and never from a movement point-to-handle (`melee_not_backward`); a thrust counts from 0.7 m/s and 60 % along the blade; the throw by
  gesture is on; the game's sounds turn with your head (`[audio] listener_turn`).

## 0.175

- **Thrust debug: the thrust's numbers in the headset** (the author: "the forward strikes need a debug of their own so I can tune them"). Settings > Strikes > Thrusts: *Thrust debug: the
  last thrust's numbers over the weapon hand* (`[debug] thrust_debug`, off). A small plate over the weapon hand (F4) shows the LAST TOUCH - a thrust's contact with a monster, COUNTED
  in blue or REJECTED in orange with the threshold that failed (not straight, too slow, too short, no accel, not toward the monster, not the head) - and the LAST JAB, touching or not:
  its peak speed, the cm along the blade, how straight, its peak acceleration, each beside its threshold (blue passes, orange fails; "(own)" = the kind's own number) and whether it
  would count, so a real jab can be read before a monster is near. The blade (drawn as with *Draw the capsules of Hit by touch*) turns BLUE (counted) / ORANGE (refused) for a moment
  after each thrust - the thrust's own colours, so a thrust is told from a swing (green / red) at a glance - and the log has a "thrust debug:" line per thrust and per jab. *Thrust
  debug: only the thrusts* (`[debug] thrust_debug_only`, off): the swing's colours, marks and log lines are left out, and a swing or an overhead blow is not shown at all. Only a drawing and a log; live (vr/thrust_debug.h, vr/thrust_debug_wire.cpp, its layer vr/xr_thrust_debug.h).
- **Fixed, native OpenXR on a slow graphics card: "a weird double vision thing, kinda looks like im drunk"** (a Quest 2 player over Link,
  GTX 1650 SUPER 4 GB, 0.174, 2026-10-21). A pair is drawn in stereo only while the game's world camera is there, and that was "its follow
  ran within the last second" (d2rcam::InWorld). The follow runs once in each pass, so on a card that takes over a second for a pair
  (his log: pairs of 1.2 - 1.8 s, a pass up to 6 s, video memory at its budget) every pair after a right pass of a second or more was
  taken for no world: drawn without its XR frame, its right eye went to the headset as the flat picture 1.1 m ahead, and the next pair
  was stereo again - the world jumped between its depth and a flat screen, one pair each (his log: 72 pairs and 64 flat in 10 s in
  the Rogue Encampment, F4; the author's own at 70 - 120 pairs a second: 0 flat). Now a pair is the world's too when the follow ran
  since the last pair began (vr/pair_world.h, `[stereo] slow_pair_world`, on; 0 = as before). At the game's own speed nothing changes
  (the follow is always within the second); a game left on a slow card is seen one pair later. The log says every 10 s how many pairs it
  kept so. Test: pair_world_test (his pairs' timings: 5 flat before, none now; mutation-checked). It does not make the card faster: at
  1 - 7 pairs a second the headset still holds each picture long - lower the render size or use the FlatVR 3D depth mode there.

- **Fixed: the sky still shook now and then** (the author on 0.176, after the right-eye fix below: "the sky still shakes now and
  then"; "one pass, two pictures"). That fix holds while the graphics card is at most one picture behind. In the pairs drawn in
  two passes - long stretches while walking, the replay settling after each biome set (19 s in his log) - nothing kept it so: two
  pictures behind, the next pair's values were in ReShade's one constant buffer before this pair's effects were drawn, in either
  eye. Now, in a pair, each eye's effects put their values in only once the graphics card has drawn that eye's last effects (a
  fence on ReShade's queue after each pair's effects; vr/sky_view_eyes.h FxRing, cleanroom/tests/sky_view_eyes_test.cpp at 2 and 3
  pictures behind). The CPU still runs a picture ahead; with the replay running its own waits are stronger, so nothing changes
  there. `[stereo] pair_fx_sync` (on; 0 = as before). The log tells every 10 s how many effects waited and how long.
  D2R_DepthFog.fx unchanged.
- **Fixed, eyes by turns: "the sky shakes in both eyes when I turn my head" and "the medallions show through the hands, flickering"**
  (the author, test-0176). (1) ReShade keeps one buffer of the effect's values (the cameras the sky, the fog and the overlays are drawn
  from) and writes it in place at every technique it renders. By turns the graphics card runs a frame behind (one eye a frame is half
  its work), so the next frame's effects overwrote both eyes' cameras before the card drew this frame's sky: the eye drawn got the next
  frame's head turn, a frame off its world, as often as the card was behind, and the eye made, warped from that picture, the same - the
  sky shook in both eyes in head turns; the eye made's overlays read the next frame's cameras too. Now each frame's effects wait until
  the card is past the last frame's effects AND the eye made's overlays before their values go in (`[stereo] turn_fx_fence`, on; Stereo
  tab *Eyes by turns: each frame's effects wait for the last frame's*; the fence of `[render] fx_fence`, marked after the overlays
  instead of after the effects alone). The wait costs little: the next frame's scene is already on the queue behind the mark, the card
  stays busy. (2) In the eye made nothing of the scene hid the overlays (0.175's `turn_overlay_depth=0`): each eye's medallions and the
  bow's orbs showed through its hands on every frame it was the one made - every second frame. The made eye's own depth, moved with its
  picture, hides them again (`[stereo] turn_overlay_hide`, on; replaces `turn_overlay_depth`, no longer read; Stereo tab *... its
  overlays hidden by its moved depth*). It doubled the medallions when tried on 2026-10-20 by two causes since gone: the depth was the
  drawn eye's at 4-pixel cells cut whole at the hand's edges with the older picture under the cuts (now to the pixel, d2r-pcvr v0.3.24's
  layers), and the eye made's flag was a uniform the next frame overwrote (now its own technique, D2R_OverlayMade). The made depth is
  written by the same pixel as the made picture's colour, so a medallion is hidden exactly where that picture shows the hand. D2R_DepthFog.fx
  unchanged. Tests: sky_view_eyes_test models the by-turns frames against the one buffer (0.175: both eyes' skies wrong; fenced after
  the effects alone: the eye made's overlays still wrong; now right at any lag); turn_warp_gpu_test reads the made depth back - the post's
  to both its edges, the wall's in the gap it uncovered (fails on the 4-pixel cut). Not yet seen in the headset.

- **Hit by touch: a thrust can ask for acceleration - a jab, not a slow push** (the author: a poke of its own with acceleration and distance, chosen per weapon). Settings > Strikes
  > Thrusts: *Thrust: the least acceleration (a jab, not a push), m/s²* (`[gameplay] melee_thrust_min_accel`, 0 - 300, default 0 = not asked, as before) and an *Accel* column in
  *Thrusts of each kind* (`melee_thrust_min_accel_<kind>`, 0 = the general one). It is the PEAK acceleration of the point along the blade over the thrust (its speed along the blade
  over 25 ms, from 0.25 s before the thrust began) - the burst that drove it - not the value at the touch: a jab meets the monster at its top speed, coasting, where a jab and a
  push both read about nothing. A sharp jab reads tens of m/s², a slow push a few; about 10 - 15 keeps the jabs. The log now tells one line per thrust, counted or refused, with its
  speed where it touched, the cm along the blade, the part of its path along it and its peak acceleration (the first ones always, every one with [debug] melee_boxes), and the
  10 s line counts "a push not a jab". Live. F4 only.
  - **Thrusts of each kind: a tick per kind** (the author: "where is the tick, use it or not") instead of the -1 / 0 / 1 number: *Thrust* ticked = the kind thrusts
    (`melee_thrust_on_<kind>`). Ticked to begin with: spears, daggers, javelins, throwing weapons - the game's own 1ht / 2ht kinds. An older settings file's `melee_thrust_<kind>`
    is still read (and shown as the tick) until the tick is written: -1 unticked, 1 ticked, 0 the kind's default.
- **Fixed: the doll let go on a weapon swap - "about half a second, sometimes more"** (the author, 2026-10-21: people report the doll letting go,
  "especially on a weapon swap"). A swap - the W set, a weapon taken from or put behind a shoulder, another shield or bow - rebuilds the hero's
  model: a new skeleton of the same entity, and for a moment the game poses the old one and the new one both, either of them the one drawn. The
  hook had one rig for the doll: (1) the new one was taken at its first pose and the old one, maybe still the one drawn, got the game's own pose
  (head shown, arms off the controllers); (2) a new one posed before the hero's SkeletonComponent held it was looked for again only after
  500 ms, and by then, the hero having moved more than a unit (a swap while running), it was "not a rebuild of ours" and waited out the old
  one's 3 s (cleanroom test: let go 515 ms after the swap); (3) a rig whose bones did not read at its first pose was "not a hero" for good;
  (4) the facing's rig went back and forth between the two (its chain failing for the one not in the component). New `[hands] doll_rebuild=1`
  (0 = as before): both rigs get the arms while the game poses both (the one taken keeps the facing; nothing is learned from the other's pose -
  not the weapon's grip); the new one is taken as far from the old as the hero ran meanwhile (20 units a second, 4 at most); an instance not
  in a SkeletonComponent yet is looked for again after 50 ms; a player's rig that did not read is learned again every 100 ms for 5 s; and the
  last facing is held, past `[hands] facing_hold_ms`, for as long as the hero is posed - until a facing reads, not for a fixed time. Also a menu's
  model (no entity of the game's world: seen at a game's exit, "facing bound ... (moved, no event)" then "the hero's SkeletonInstance is in no
  SkeletonComponent") no longer takes the hero over. New `[debug] doll_trace=1` (default 0): one line each time the doll lets go and is taken
  again, with why and how long - `vrcam: doll: facing let go - <which read failed: not posed for 2 s, no SkeletonComponent, the matrix N / M
  units off the look-at>; instead: <the last facing held / the search / nothing>`, `doll: facing bound again after N ms`, `doll: the hero's
  model rebuilt - rig B taken from A, N units apart, M ms after A was posed last`, `doll: rig A posed along with the hero's`, `doll: the rig
  ours was rebuilt from is not posed any more - the two were posed together for N ms`, `doll: let go - the hero's rig ... is not taken as
  ours: <its head down / N units from the look-at / another rig taken ... / none taken yet>`, `doll: taken again after N ms`, `doll: a player
  model whose rig is not learned (<model>)` / `learned on its try N`. The pose hook only notes; vrcam's 10 ms tick writes the lines. The logs
  at hand (2026-10-10 .. 10-21) hold no swap in play, so the cause is from the code and the test, not seen in the headset. bearstonem/d2r-pcvr:
  his facing binding is the same code as ours; his hero rig is the one within 3 units of the look-at (ours 12) - nothing there holds the doll
  better. Tests: skeleton_discovery_test (a fake renderer ECS of one entity: the swap with the new rig in the component at once - the old one
  posed along, the facing's rig not going back; the new one not in it yet and the hero running - taken 63 ms later; with the key off, let go
  515 ms later as before; a rig learned on its second try; the notes; the menu's model posed along, not taken).
- **The skeleton hook does less on every pose, after d2r-pcvr** (bearstonem/d2r-pcvr v0.3.24, MIT: his "crossbow and shield discovery without a call
  per letter", commits bd99126 / be02ea3). Nothing found or drawn changes; the same bones, the same rigs. Measured on this PC (2026-10-21):
  (1) each pose of the hero copied the whole learned rig - every bone name, the bind pose, the finger chains - out of the cache: 3-6 us a pose for
  60-160 bones (a 110-bone rig 4.3 us); the cache now holds it by pointer (8 ns). (2) A model's path and a rig's bone names are read a page at a time
  (vr/guarded_text.h, his), not one guarded copy per letter: a 62-letter path 346 -> 86 ns, a bone name 150 -> 57 ns - only when a rig is first met.
  (3) The bow's, the flail's and the crossbow's caches tell the skeletons that are none of theirs (most of what the game poses, while one of them is
  on) under a shared lock, so the render threads no longer queue for the exclusive one; a full cache drops those, not the hero's bow / flail /
  crossbow (the hero's cache likewise keeps him). His other two ideas were already so here: the crossbow's rig is looked for only while a crossbow
  is held (`gunStock`), the bow's only with a bow, and we have no per-skeleton shield scan. Test: cleanroom/tests/skeleton_discovery_test.cpp
  (Str against the letter-at-a-time loop at 85 000 places next to a page that does not read; Learn on a toy hero rig whose names cross pages; the
  caches).
- **New: a game panel nearer / farther with the right grip and the right stick** (the author: "меню можно сделать приближение отдаление
  оверлея при зажатом грипе правой руки и джойстиком в меню торговца"). Native OpenXR, F4, with the game's inventory, stash, a trader,
  the waypoints... hung in front as a panel (*Menus as a panel*): hold the right grip and push the right stick forward - the panel comes
  nearer; back - it goes farther, live; let go and it stays, written to the panels' distance (`[screen] menu_distance_m`). It stops where
  the panel stops being readable, worked out from the headset and the panel, not set by hand: nearer, part of it would be out of the eyes'
  field; farther, one headset pixel would cover more than two of the panel picture's pixels (it has no smaller copies, so the game's text
  breaks up) - and a distance already set past one of those is never moved by itself. While the grip is held the stick's forward / back
  is not the game's; the grip's own press in a menu (the right bumper, where the laser does not have the grip) comes as a tap when it is
  let go without moving the panel, so taking the panel never turns the trader's page; a trigger squeezed while the panel moves clicks
  nothing until let go. D2R VR Authentic Settings > UI: F4 body > Menus > *Right grip + right stick: a panel nearer / farther* (on,
  `[openxr] menu_zoom`) and its speed (`menu_zoom_speed_mps`, 1 m/s). The idea of taking a game menu by the right grip to push or pull
  it is bearstonem/d2r-pcvr's (v0.3.24, MIT; there the hand's own travel moves it). vr/menu_zoom.h, cleanroom/tests/menu_zoom_test.cpp.
- **Hit by touch: a thrust (a poke) is a hit of its own kind, with its own speed and distance** (the players, through the author: "for piercing weapons add a thrust /
  poke type with its own coefficients for speed and distance"). A stab - the blade moved along its own length, point first - of a weapon that pierces now counts by
  two numbers of its own, apart from a swing's: Settings > Strikes > *Thrusts: a poke along the blade*: *Thrust: the least speed that hits* (0.8 m/s - a poke reads about
  1 m/s, a swing's tip 2-6) and *Thrust: the least distance along the blade* (5 cm), with *how much of the movement is along the blade* (70 %). A short quick stab of a
  spear or a dagger hits while a swing keeps its own least speed, start distance and amplitude - with a high swing speed (only real swings) the pokes no longer go
  unanswered. Which weapons thrust is the game's own data: the weapon's attack class, the one the game animates it with - 1ht (daggers, javelins, throwing knives) and 2ht
  (spears, tridents, pikes), read from the item's row (the log says where it was found; if it is not, spears, daggers and javelins). A table *Thrusts of each kind* sets a kind
  to thrust always (a sword's tip, a polearm) or never, and gives it its own speed and distance. *Toward the monster* and *the head* judge a thrust as a swing; a pull-back or
  a stab beside the monster does not count; a monster is hit once per thrust, and a movement that is both a swing and a thrust hits once. The game's own attack is pressed
  as for a swing - its animation, reach, rolls and damage are the game's. A second swing engine runs on the same hand samples with the thrust's numbers (vr/thrust_stroke.h,
  cleanroom/tests/thrust_stroke_test.cpp). `[gameplay] melee_thrust` (on), `melee_thrust_min_speed`, `melee_thrust_cm`, `melee_thrust_along_pct`, per kind
  `melee_thrust_<kind>`, `melee_thrust_min_speed_<kind>`, `melee_thrust_cm_<kind>`. Unticked: a poke counts only as a swing, as before. Live. F4 only.
- **Battle.net copy: START no longer passes Steam's ids to the game** (a player: "You have not been online in the last 30 days" when started from D2R VR
  Settings). D2R VR Authentic Settings' Launch / START now gives the Battle.net game no SteamAppId / SteamGameId (with them it checks its license
  through Steam), and the Steam copy its own app id 2536520 - as bearstonem/d2r-pcvr's launcher and the D2R VR Launcher already do.
- **The fog drawn inside the game's frame** (test, off: [render] fog_in_frame, World > Fog). The fog is drawn into the
  game's own picture where the game composes it - after the scene is lit, before its fire, spells and smoke - and the
  game then lays them over the fogged scene: a torch, a Fire Bolt or an Inferno in front of a far wall keeps its light.
  The sky, the cave ceiling and the black beyond the world keep our fog as before. With an act's own fog colour (all
  acts have one in the shipped d2r_vr.ini), not in the Arcane Sanctuary (its fog takes the sky's colour); VR F4, both
  stereo modes (one pass two pictures, and eyes by turns - the eye made carries the fog of the picture it is made
  from); read at the game's start; over "Fog spares fire" when both are on. Step 1 of docs/game_render_sky_fog.md.
  Fixed after the author's test on 0.176: every object behind a fire had a thick grey rim - the fence's planks behind a
  torch, the flame's glow cut along their edges. The fog in the frame took each pixel's fog from the farthest of it and
  its neighbours (the post pass's rule for the finished picture), so an object's edge against the far ground or the void
  got the full fog - the flame with it, since it is drawn into those very pixels; the game's anti-aliasing and upscaling
  widened the rims. Each pixel is now fogged by its own depth, and the post pass leaves exactly those pixels to it.
  And then: the flame pale over the fence, its warm halo gone, bright streaks in the gaps between the planks. Part of the
  game's fire (the torch's flame among it) is drawn blended straight into the lit scene, and was fogged with it by the
  depth behind it. Such draws are now drawn twice with the game's own state - into a texture of ours on black, and their
  coverage into another on white - and the scene's fog leaves them out exactly (S0 K + E): the flame at its own light,
  the game's bloom halo back. What blends in a way that can not be taken apart stays fogged with the scene; the log
  names it.
  And the thin lines along the planks' edges: where the frame leaves a pixel to our post pass (no depth of its own - the
  void between two planks and its rim) there is only the fire's light over the black void, and the post pass fogged it
  away (the rim) or faded it (over the sky). The fog of the far now goes under that light, at full over the sky.
  And the main thing found in the author's log: in his game the fog in the frame had never run - it refused the frame
  because the game's light culling (compute) runs in the same command list, and our compute step would have left the
  game's compute bindings changed; every picture until then (the grey rims, the striped halo, the lines) was our old
  fog. The game's compute bindings are now given back after ours, and the fog in the frame runs there.
- **Fixed: the sky juddered in the right eye while walking and turning the head** (the author on 0.175, "one pass, two pictures";
  not in d2r-pcvr). While walking the game sets its biome at every line of its 80-unit map grid, the replay settles again each
  time and every pair goes in two passes (as bearstonem/d2r-pcvr measured). The left eye's camera build wrote the right eye's
  sky camera (the left one moved across) whenever the replay was merely on, not only when it drew the pair; ReShade keeps one
  constant buffer per effect and the graphics card drew the right eye's sky after the next pair's left present had written its
  values - the right eye's sky came out one pair ahead of its world and shook as the head turned. Now each pass writes only its
  own eye's sky camera (and FlatVR stamp); a replayed right eye's is kept aside by the left pass and put in by the replay just
  before it draws that eye (vr/sky_view_eyes.h, cleanroom/tests/sky_view_eyes_test.cpp). No wait, nothing to switch;
  D2R_DepthFog.fx unchanged.
- **Fixed: the Amazon's sword blow never landed with Quick strike at frame 1** (the author: every touch pressed the attack, the hero swung, no hit; the
  [debug] melee_press_trace line showed the one-hand swing AMA11HS acting at frame 1). Frame 1 is not read for her; at 2 the blow lands. Quick strike's frame
  is now 2 at the earliest (Settings > Strikes, `[hands] quick_strike_frame`, 2 - 12, default 2; a 1 in a settings file is read as 2).
- **Native OpenXR - eyes by turns, the other eye made from the depth, after d2r-pcvr** (the author: "his GPU takes only 10 ms at
  4096 x 4096" - bearstonem/d2r-pcvr's default stereo draws one eye a frame and rebuilds the other on the GPU, where ours draws the
  whole frame twice). D2R VR Authentic Settings > Home > *3D in the headset* has *Native OpenXR - eyes by turns* again (the ini's
  `[stereo] afr=1`, `pair_per_tick=0` as before): one eye drawn a game frame, left and right in turn - about half the graphics
  card's work of the default "one pass, two pictures", which draws everything twice (shadows, lighting, effects). New: the eye
  not drawn this frame no longer goes to the headset as it was last drawn, at its older pose (the headset turned it - rotation
  only, so a step or a moving monster showed a frame behind in that eye). It is made on the graphics card for this frame's
  head (vr/turn_warp.cpp, vr/turn_math.h; vr/xr.cpp keeps each eye's picture, the depth our effects copy and its camera): (1) its
  own last picture turned to the head; (2) moved with the depth it was drawn with - a grid of 4 pixels, each point put back at
  its distance and seen from where the eye is now, what the hero holds within 1 - 1.6 m going with his step and his body's turn;
  (3) the eye drawn this frame moved across with its own depth over it, so monsters and missiles stand where they are now in
  both eyes; a cell across an edge of its depth is cut, and the older picture shows there (what that eye cannot see behind an
  edge). Both eyes go at this frame's pose. Stereo tab: *Eyes by turns: make the other eye from the depth* (`[stereo]
  turn_warp`, on) and *... with the eye drawn this frame over it* (`turn_from_drawn`, on), live; unticked, as before. First person
  (F4); F2, the menus and the other views as before. A frame whose depth or camera is missing, or a picture older than 0.1 s,
  goes as before. The log says, every 10 s, how the other eye was made. Not yet: a snap turn is made from the turned picture, not
  drawn as a pair.
  - **Fixed after the author's first try: "everything we draw is doubled - the bow's energy orbs, the medallions on the hands, the
    labels over monsters".** They have no depth of the scene: moved with the depth behind them, the eye made showed them twice.
    Now they are left out of the picture the warp moves and drawn after it, for each eye on its own picture, from its own camera:
    D2R_DepthFog.fx has `OverlaysApart` and two techniques of its own, `D2R_Overlay` / `D2R_Overlay_R` (the HUD shift, the game's
    labels laid back, the hitboxes, the wrist orbs and medallions, the bow's orbs and the arrow's glow, the low-life vignette),
    which vrcam renders on the back buffer and on the eye made (`replay::DrawOverlays`, xr.h TurnKeep / TurnMake / TurnFinish).
    The game's labels are taken out of its picture for it (as with the labels' own settings) and laid back per eye. In the eye made
    nothing of the scene hides them (the depth bound there is the other eye's). Needs the new D2R_DepthFog.fx with the DLL; an older
    effect: as before.
  - **Fixed after the author's third try: "the depth broke in the by-turns mode, the medallions double again".** The try before
    (the overlays apart, nothing hiding them in the eye made) had no doubling - "it just worked"; the next one hid the orbs in the
    eye made by its own depth, moved with its picture (the author's idea: the warp moves the last frame's depth with the same grid
    and vectors into a depth picture of its own, D2RVR_DEPTH_MADE), and the wrist medallions doubled again. That depth is the grid's:
    the eye drawn's depth at 4-pixel cells, the nearest of each cell's texels, cut at every edge of the hand, with the eye's own
    older picture - the hand where it was a frame ago - under the cuts. A medallion lies on the wrist, right at the hand's edge, so
    there the depth it is set against is not the hand the picture shows, and it was cut otherwise in the eye made than in the eye
    drawn; and in any present the made depth was not bound for (the first, an effects reload, a new size) the eye made took the
    eye drawn's depth instead - the other eye's hand. Now, by default, as in the try that worked: in the eye made nothing hides the
    overlays, and the warp draws the picture alone again (one target, as before). The made depth is behind its own key,
    `[stereo] turn_overlay_depth` (Stereo tab: *... its overlays hidden by its moved depth (test)*), **off**; on, it is as the third
    try with two fixes - never the other eye's depth (nothing hides instead while it is not bound, and a new texture at the old
    one's address is bound again), and a frame whose eye was not made (its last picture as it was) clears it (nothing hides) rather
    than leave an older frame's. Copy the DLL and D2R_DepthFog.fx together. Unit test: turn_math_test *overlay* (which depth hides
    which eye's overlays); the effect compiles with ReShade's FX compiler (6.3.3).
  - **Fixed after the author's fourth try: "still doubled - always, standing still too; only the wrist medallions and the bow's
    orbs, the labels, the HUD and the doll not; they simply go into both frames".** The picture the warp moves had none of them
    (each eye's kept before they are drawn) and each eye's were drawn from its own camera - but which depth hides them was told
    to the effect by a flag per eye (`OverlayNoHide0/1`), and which eye is the made one flips every frame. On D3D12 ReShade keeps
    one constant buffer per effect, in memory the CPU writes, and copies the uniforms into it at every technique it renders -
    the next frame's effects overwrite it while the graphics card, running a frame behind, has this frame's overlays still to
    draw (ReShade 6.3.3 runtime.cpp `render_technique`: `map_buffer_region(write_discard)`, no second copy). So the eye made's
    overlays read the next frame's flags - "this eye is drawn, the game's depth hides" - and were cut by the game's depth, which
    is the other eye's: a medallion with the other eye's hand cut out of it, every frame, the second "copy" the author saw. Only
    what reads the depth (the medallions, the bow's orbs, the merc tint, the arrow's glow) was hit; the labels and the HUD read no
    flags that flip. Now the eye made has techniques of its own, `D2R_OverlayMade` / `D2R_OverlayMade_R` (the same passes,
    `made` in the effect's `Phantom`: nothing of the scene hides them there, or with `turn_overlay_depth` its moved depth) -
    which eye is which is the technique vrcam renders, never a uniform; the one flag left, `OverlayMadeOn`, changes only with
    that setting. **The DLL and D2R_DepthFog.fx go together** (an older effect has no `D2R_OverlayMade`: the overlays are then
    drawn into the picture as before eyes by turns, and the log says so). The log, every 10 s while the eyes go by turns
    (`vrcam: eyes by turns - overlays, 10 s`): how many presents left the overlays out of the picture the warp moves (else why
    not), how many drew them on the eye drawn and on the eye made, whether the eye the effects took as drawn was the present's,
    and how far each eye's overlay camera is from the camera its picture shows (0 cm; the eyes' gap would mean the other eye's
    place - shown twice). New test key `[stereo] turn_overlays_made` (1; 0 = the author's idea, "draw them only on their native
    frames": none on the eye made, each eye shows them every other frame). Also: `turn_warp.cpp` built with MSVC again (`far`
    is a Windows macro; the local is `farZ`). Unit test: turn_math_test *overlay camera* (the eye drawn's camera moved across
    the gap is the eye made's, and the wrist orb from it lands on the made picture's wrist; unmoved, a tenth of the picture
    away); the effect compiles with ReShade's FX compiler (6.3.3). Not seen in the headset.
  - **Fixed: "the doll keeps coming off and goes twice as big".** Three checks meant for the two passes of one game frame took the
    eyes by turns' two frames for one: the hero's facing given up for the memory search (`StructFreshness`, the facing candidates'
    late / bad counts - a wrong copy of his matrix, of another scale, could be picked: the camera height, the world's scale and the
    arms with it) and the hanging props stepped only every second frame (`props_once_a_pair`). Now only a pair of one game frame
    counts (`PairOfOneFrame`). And in the eye made what is near (the doll, the hands, the weapon) stays where it was in the picture -
    the doll is posed from the head - instead of being moved with the hero's step (`turnwarp::Held`). The default stereo stays "one pass, two pictures". The technique and the shaders'
  shape are bearstonem/d2r-pcvr's (MIT, steamvr/turn_warp.cpp, transport.cpp TurnEye). Unit test: cleanroom/tests/turn_math_test.cpp
  (a point moved with its depth lands where the other eye sees it, the turn, what the hero carries, the edge cut); not yet seen
  in the headset.
  - **Improved after bearstonem/d2r-pcvr v0.3.24 (MIT; his commits 84f560d, 4e2cc65, c72b90d, f4c181f, 6726947, 931d820, 9302744,
    0db1e3a): no hitch when the mode starts, the eye drawn's picture to the pixel along edges, the eye made's own picture where it
    shows the same surface.** (1) The eye made's passes were compiled and built on the draw thread at the first eye made of every
    session - about 0.1 - 0.2 s held (pcvr's measure: 112 ms, 106 of them the compiles). Now the shaders compile once a process
    and a worker builds the passes first (`turnwarp::Warm`); till it is done (a few frames) the other eye goes as it was last drawn,
    and then the draw thread's own build takes a few milliseconds. A shader that fails to compile (or an exception in the
    compiler) leaves its pass unavailable, as before, and never escapes. (2) The eye drawn this frame was moved across in 4-pixel
    cells and a cell across a depth edge was cut whole: the eye's older picture showed through in 4-pixel steps along every edge -
    stale where a head, a hand or a sword had moved since - and a blade thinner than a cell went as the ground behind it (pcvr's
    owner: "ghosting on monsters' heads and on swords"). Now such a cell goes as two flat layers, at its nearest depth and its
    farthest, and each pixel keeps to the layer its own depth is nearer; the edge test reads the cell's corners and its middle, so
    a thin blade is caught. Only what the eye drawn could not see keeps the older picture. (3) The game's glow round a bright
    blade, a monster's hair and its effects layer (spells, flames, Tyrael's wings) have no depth: moved across from the eye drawn
    with the depth behind them they stood where that eye saw them - a ghost blade, a second outline of hair, the scene through the
    wings. Now the eye made keeps its own older picture, moved with its own depth, wherever it shows the same surface as the eye
    drawn's (within 2 pixels of parallax), by `[stereo] turns_keep_own` (Stereo tab: *... the other eye's own picture kept*, live):
    **3 where the game's effects are (the default** - pcvr's owner compared them at Tyrael: the wings right everywhere, no ghost
    blade); 1 round near things (the hands, the weapon, a monster close by: within `turns_keep_reach` 96 px of something nearer by
    `turns_keep_gap` 48 px of parallax, a 4096-wide eye's pixels); 4 both; 2 everywhere (that eye then a frame behind the other all
    over - grass, flames, monsters' motion - which pcvr's owner liked less); 0 nowhere, as before. The effects layer is found by its
    binding (two half-float targets with a depth target, the scene's size; vr/effects_layer.cpp, looked at only while this mode is
    on) and read into 16-pixel blocks at each eye drawn's present (`turns_effects_level` 0.02, `turns_effects_reach` 32 px). The
    log's 10 s line says how often the own picture was kept and the effects read, and how many frames waited for the passes. pcvr's
    DEV menu switch for the own picture is this key (live). The overlays apart (D2R_OverlayMade) are unchanged - the medallions and
    the bow's orbs are drawn after the warp, from each eye's camera; D2R_DepthFog.fx unchanged. Not taken: pcvr's removal of Replay
    from its stereo choices (d973882 - its Replay halved the CPU but not the frame time on his owner's PC): our menu's choices stay.
    Unit tests: turn_math_test *split*, *keep*; new cleanroom/tests/turn_warp_gpu_test.cpp runs the passes on D3D12's software
    device (WARP) - the warm-up, a wall / the sky / a post moved with the depth, what the hero carries, the post and a two-texel
    blade to the pixel, the own picture kept where the same, near things, the effects (none below the level or unread), the made
    depth beside; after pcvr's turn_warp_test (both its edge cases fail on the old shader). Not yet seen in the headset.
- **New: `[debug] melee_press_trace` - one log line per attack press of hit by touch, for "the Amazon's touches press the attack but she never strikes"** (the author,
  2026-10-20, test build 0.175: a short sword, every touch detected and the attack pressed with Stand Still held, "presses=15 hits=0 lost=13"; "Direct hit" lands; a
  Barbarian or a Paladin on the same path hits; the A slot was already shown to hold the plain Attack with the bow - the sword set's own A, a slot of its own in the
  game's controller table, was never told). The line ("melee press N: monster M, R hand - <verdict> | ...") follows ONE press to what the game did with it and starts
  with the first step that did not happen: A never reached the game's pad poll / the A slot's skill was read as a skill, not the plain attack / the game never read the
  slot / the cast went along the hand / the game asked for its target but was not given the touched monster / the hero never went into an attack mode / no hit came.
  Then each step: the game's pad polls while the press was live (how many had A, when A went down and up, every button seen, the game's Stand Still at the first A);
  the game's two reads of the pressed slot (the cast's slot selection and the unit's hand-skill setter: the slot index, what it holds, what it was answered as); the
  controller's target lookups (the cast flags' own look that clears Stand Still, the resolver's, its hover's, the map click's: how often, what unit each was given and
  whether it was the touched monster); the resolver's verdict (directed along the hand or the game's own target); the hero's mode at the press and the first attack
  mode after it, with the animation row and its action frame (`[hands] quick_strike`'s cut shows there); the hit counter's verdict; and what the plugin held at the
  press - the weapon set, each hand's item code, the A slot and the weapon set's bank as the skill panel reads them, the armed melee skill, the bow quiver's armed
  shot, the javelin quiver's choice, the bow draw (owns the trigger, aim live), the aim mode, quick_strike's cut. The first 12 presses of a run are told whatever the
  key says; `melee_press_trace=1` tells every one. Read only: nothing a press does changes. Unit test: cleanroom/tests/press_trace_test.cpp (vr/press_trace.h).
- **Fixed: Stand Still never knew a press was hit by touch's** (found tracing the press above). With the plugin's own input the touch's attack goes out through
  direct_input, and the pad hook's "is this the touch's press" was always no: the line said "stand still - press (attack)" for a touch, and an armed melee skill that
  must move the hero (Whirlwind, Leap Attack, Charge) was still pressed with Stand Still held. Now the touch's press is known whichever way it goes: the line says
  "press (hit by touch)", and an armed skill that moves is pressed without Stand Still, as `[gameplay] melee_skill_armed` meant. The plain attack is as it was.

- **Changed: the bow's quiver ARMS its arrow skill instead of putting it on the attack button** (the author, 2026-10-20: "the quiver logic
  works wrong: it puts some skill on the attack button A. It must work the same way as our logic for the armed skills"). The quiver
  (`[bow] quiver` - the orbs, `quiver_next` / `quiver_prev`) set the chosen arrow skill on the A slot through the game's setter; the game
  kept it there after the bow left the hand, the touches press A, and with a sword in hand the game read every one as Multiple Shot or
  the like and did nothing ("presses=9 hits=0"; "Direct hit" bypasses A and did hit). Now, as `[gameplay] melee_skill_armed`: choosing
  only arms the skill - our own state, shown in the mana medallion (`quiver_icon`); nothing is written into the game's skill slots, the
  pad's slots or A. Each release of the bow's string (the draw; a crossbow has none) is read by the game as the armed skill through the
  slot-skill hook the armed melee skill uses (one release, one cast; the game's own mana, cooldown, missile) - the plain arrow when the
  hero cannot pay it (`quiver_plain_no_mana`), the icon faint then. With no bow or crossbow in hand the armed arrow skill does nothing:
  the touches, the trigger and A are the plain attack or the armed melee skill. The same orb again (or the plain shot's, or a button
  cycling onto it) disarms. Cleanup: with the quiver on, a bow skill on the A slot (the old quiver's, kept in the save) is given back as
  the plain attack at the hero's load and whenever no bow or crossbow is in hand - the log says "bow quiver - the A slot holds the plain
  attack again". The log: "bow quiver - Multiple Shot armed ...", "a release: the armed skill / the plain arrow - too little mana",
  "bow quiver: the slot's skill (Attack, 0) was read as the armed Multiple Shot". No key removed (all still read). Unit test:
  cleanroom/tests/bow_quiver_armed_test.cpp. Not yet tried in the game.
- **Fixed: hit by touch on the Amazon - "the monster's capsule turns red but the strike is not pressed"** (the author, with a spear and
  with a sword). The touch did press the attack; the game read it as a skill it would not cast with that weapon. Two ways it came there:
  (1) the bow's quiver loads its arrow skills onto the attack's slot (A) and nothing took them off when the hero took a spear or a sword:
  every attack went to the game as Multiple Shot or the like - refused for a melee weapon. A bow skill on that slot with no bow or
  crossbow in hand is now read as the plain attack (or the armed melee skill); the log says "bow quiver: the slot's bow skill (N) was
  read as ... - no bow in hand". (2) `[gameplay] melee_skill_armed`: a spear skill armed by its button (Jab, Power Strike, Impale,
  Charged Strike, Fend, Lightning Strike - a spear or a javelin; Poison Dagger - a dagger) stayed armed when the weapon changed, and
  every touch was that skill. A skill the weapon in hand cannot use is now the plain attack ("melee armed: ... needs a spear or javelin
  - the weapon in hand cannot: the plain attack"). Unit test: cleanroom/tests/melee_arm_fit_test.cpp (vr/melee_arm.h NeedOf / Fits).
  Not yet tried in the game.
- **Fixed: the hit-by-touch capsule of spears, katars and claws did not lie on the weapon as drawn** (the players: "the spear / the Assassin's
  katar does not hit"; the author's screenshots: the spear's capsule shifted back along the shaft, past the hand, the head bare; the katar's at
  right angles to the blade, over the fist, in both hands). The capsule is now the weapon's own model: its tip and butt from the game's mesh
  bounds (the spear's head on +Y); the Assassin's katars and claws lie along the bone's Z, from the knuckles to the point, the sign of that axis
  read from the game's own pose for each hand.

## 0.174

- **New, off by default: `[debug] flat_pick` - a log for "monsters cannot be targeted after a while" in flat first / third person** (a player: "aiming at
  their feet is fine, but randomly monsters become impossible to target, sometimes in 3rd person too, fine in the normal camera"). With the mouse look on,
  each mouse press logs what the game has under the crosshair (its own hover: a monster, an item, none), the pixel its mouse code last asked a ray for
  against the middle of its picture, where that ray meets the hero's ground and how steeply, and the cursor, focus, Alt / Shift and menu state; once a
  second it says when the game's pixel leaves the middle, it stops asking for a ray, or its window loses the keyboard. Read only, live; nothing the game
  does changes. The diagnosis and the fixes it would decide between: docs/notes/flat_targeting.md. Unit test: cleanroom/tests/flat_pick_test.cpp
  (vr/flat_pick.h).
- **New: how you play, standing or seated** (the author, after the fix below: "if I play seated, the recenter button must set
  the hero's height. Say I calibrated the body standing, then sat down: now I look from the middle of the hero, not from his
  head, and recenter does not lift the view either - it stays crouched"; native OpenXR, VR first person F4). D2R VR Authentic
  Settings > Body > *How you play* (next to the measurement) and the headset settings' Body page (its new top row,
  *Standing* / *Seated*), `[calibration] seated`, *Standing* by default, live. *Standing*: exactly as below - the hero's eyes
  at the floor plus your measured eye height; a recenter sets straight ahead and where you stand, not the height (a recenter
  taken crouched leaves the standing height where it is). *Seated*: the hero's eyes are where your head is when you recenter
  (F11, the headset's own recenter, the panel's *Recentre view*) - sit, recenter, and you look from his eyes again; the crouch
  ([body] crouch) counts its drop from there, so leaning forward in the chair is no crouch until it passes *Crouch: head lower
  than this* (20 cm). *Calibrate body* / *Measure...* seated reads only the span between your hands: no floor needed, the
  head's height not read (sit upright, arms out, the same triggers); it writes `arm_span_m` alone and keeps the `eye_height_m`
  a standing measurement stored, which stays the world's scale (none stored: *My height* / BodyWalk's Body Height, as
  unmeasured); the arms are fitted to the new span as before. The prompt in the headset says so ("Seated: measure my arm
  span"). Played standing again with only a span stored: nothing measured in use until you measure standing. The log says
  which ("calibration - played seated", "standing height: played seated"). Unit tests: cleanroom/tests/body_calibration_test.cpp
  (*seated*), crouch_test.cpp (*play seated*, *recentre crouched*), calibration_test.cpp (Windows), tools/hset_test.cpp (the
  Body page's row). Not yet seen in the headset.
- **Fixed: after measuring your height standing, the hero was small, under you** (the author: "when I stand up and press
  calibrate, the character ends up small under me"; native OpenXR, VR first person F4). The camera puts the hero's bind-pose
  eyes at the height your eyes have standing, and moves from there with your head. That standing height was always your
  head's height at the last recenter - and a recenter is taken wherever the head is at that moment: the session's first frame,
  F11, the runtime's own. Recentred seated (1.18 m) and measured standing (1.69 m), the camera stood 51 cm over the hero's
  eyes at his scale: the hero looked about three quarters of your size, under you. The measurement itself was right (the eye
  height over the STAGE floor, the world's scale from it); only the camera's zero did not use it. Now, with *Use the measured
  height and arm span* (`[calibration] use=1`) and the headset's floor, the standing height is the floor plus your measured
  eye height - the same floor and the same head the T-pose read - so standing upright you look from the hero's eyes whatever
  height a recenter was taken at, and a recenter only sets straight ahead and where you stand. Without a measurement, or with
  no STAGE floor, or for a frame with no place for the head: the recenter's height, as before. The log says which
  ("openxr - standing height: ..."). bearstonem/d2r-pcvr re-zeroes its camera at the head where the T-pose was taken (and has
  a "reset eye height" action); here it is the measured height over the floor, which a later recenter does not undo. Nothing
  tuned by hand: the hero's eyes, your measured eyes and the floor. Unit tests: cleanroom/tests/body_calibration_test.cpp
  (*stand*, with the author's numbers), calibration_test.cpp. To play seated: *How you play: Seated*, below.
- **The hero crouches when you crouch, back, from d2r-pcvr** (bearstonem, MIT; VR first person F4 only; its own tick -
  Settings > Body > "Hero crouches when you crouch (F4)", `[body] crouch`, off by default). Taken out of the release after
  the author's test, where crouching did nothing: the crouch was counted from the head's height at the last recenter, the
  same zero as above - recentred seated or at the session's start, a crouch from standing hardly got under it. It now counts
  from the standing height above: your measured eye height over the floor (else the recenter's, so recenter standing).
  Crouch in your room and the camera already went down with your head; now the hero's body goes down as far, his knees bent
  again - thigh and shin at their own lengths - and his feet kept where the game's animation puts them, so looking down you
  see your crouched legs, not your chest in your face. How deep is the camera's own drop at the camera's own scale (the
  hero's bind-pose eyes over your measured or set eye height), no deeper than his legs fold: nothing tuned by hand. A dip
  of less than *Crouch: head lower than this, cm* (`crouch_cm`, 20) below your standing height leaves him standing; he
  stands up again once the head is back within half of it, eased in and out, and stands if the head's height is lost for a
  quarter second. Only the drawn bones: where he stands, his hit box, his walking and every game state stay the game's. The
  legs are found in each rig by its own bones (a foot or ankle under a knee and a hip), d2r-pcvr's way. Unticked, and in
  F1, F2, F3 and the flat views: exactly as before. Unit test: cleanroom/tests/crouch_test.cpp (*standing*: the headset's
  case); not yet seen in the headset again.
- **Fixed: the bow's energy orbs shone through what is in front of them** (the author, in the headset: the quiver orbs, VR first person F4, were drawn over things nearer
  than them). They now take the game's depth the way the wrist medallions do: through the ball, the ray's own way into it is set against where the game's picture has its
  surface - nothing of the ball where the scene is nearer than its front, and a surface sunk into it hides the part behind it - and the halo beside it by the ball's middle,
  with the medallions' soft edge. The orb the free hand is at is no longer drawn over the hand (it was, at three quarters, and the orbs the hand neared at a part of that):
  fingers in front of it hide it, the ball round them shows. The effect only (reshade/D2R_DepthFog.fx, the QUIVER-ORBS block); no new key. Copy the new effect in.
- **New, on by default: the arrow's fire goes out at the release** (the author: "the flame on the nocked arrow does not disappear at once when the arrow is released"). With an
  elemental arrow skill the fire, the frost or the arcane light that the effect draws on the bow's own arrow ([bow] arrow_fx) stayed on the arrow in the hand until the game hid
  that arrow, a moment after the shot. It now goes out at the release that shoots, or a delay after it the player sets, and lights again on the next arrow: a new draw, the game
  showing an arrow again after the shot, another skill chosen. D2R VR Authentic Settings > Bow > *Arrow effects: out at the release* (`[bow] arrow_fire_cut=1`) and *... after, ms*
  (`[bow] arrow_fire_cut_ms`, 0 = at the release, up to 2000; a new draw or the next arrow before then drops it). Only our own light on the arrow: the game's missile, its
  effects and its damage are the game's, untouched. Off: as before. F4 only, live. Unit test: cleanroom/tests/arrow_fire_cut_test.cpp (vr/arrow_fire_cut.h).
- **Fixed: the map no longer came into the hand after a change of the window or render size** (a player, native OpenXR, `[hud] map=1`: "once I
  change Stereo > Square window size, px, the map stops working", with Home > Resolution (VR render size) on the window's size, "until you
  reinstall the mod using default settings"). The map is taken out of the picture by the game's scissor box for it, looked for in a top corner of
  the interface area. That area was worked out from the Safe Screen Percent in Settings.json, read once when the plugin starts, against the size of
  the interface's texture. The box had to be within 7 % of the picture's height of that corner, with its side the safe margin in from the
  picture's edge. With the picture the window's size, at any size other than the shipped 1536 square, the area could be somewhere else: a file
  number that is not the game's (no key or none yet read as the whole picture, a size changed while the game runs), a texture bigger than the
  viewport the game draws through, or a box at the picture's very edge (a wide window). Then nothing was cut and the orb stayed empty. A reinstall
  brought it back only because the default ini has the render size at a 1536 square again. Now the area comes from the game's OWN interface
  scale (asked every quarter second; the area is 2160 of its units tall), in the viewport the interface is drawn through. The file's number is
  only a second guess, and the box's side may be anywhere from the picture's edge to the area's side. Nothing in the test is measured in pixels,
  so a window, render size or interface size of any kind works, and a size put back works at once. The box's size and top are tested as before
  (fractions of the picture). No new key. The log says where the box was found ("hud: the map's box ... canvas ...; interface area ... by the
  game's scale, ... by Settings.json"). After ten seconds with no box, it says which boxes the game drew instead ("hud: no map box ...": the map
  off in the game with Tab, or not where it is looked for). Not tried in the game yet. Unit test: cleanroom/tests/minimap_box_test.cpp
  (vr/minimap_box.h; 1920x1920, 2400x2400, 1353x831 and 2560x1440 at interface sizes 80 and 100, both corners).
- **New, on by default: the game's sounds turn with your view** ([audio] head_follow, listener_turn; D2R VR Authentic Settings > Camera > Sound). Monsters, NPCs
  and streams are heard from where they are around you as you turn the head, the stick or the mouse - stock D2R pans by the flat camera's screen only, so in VR
  a monster you turned away from still sounded where the flat camera had it. Music, ambience, the interface and the hero's own sounds stay in the middle. Two
  FMOD hooks from bearstonem/d2r-pcvr v0.3.21 (MIT, contributed there by ChuckRibbits): a voice's screen offset becomes a direction on the ground at its own
  distance (the game's loudness and falloff), and the listener is turned along the view every 10 ms. Stereo only; with Windows' Mono audio on the log says so.
  The listener hook has to be in when the game sets its sound up, at the start: ticked while the game runs, the turn needs the game started again. On another
  game build nothing is hooked and the log says so. Not tried in the game yet. Unit test: cleanroom/tests/spatial_audio_test.cpp (vr/spatial_audio.h).
- **New, off by default, a test: item labels down to the bottom of the picture** ([hud] labels_whole_eye; Settings > UI: F4 body > Item labels on the ground; every
  view). The game drops a label whose bottom passes its interface's height; bearstonem/d2r-pcvr v0.3.23 found that where the interface is smaller than the
  picture (his native VR's widescreen band of a square eye) items low in the view - the one you look down at - had no name, with Show Items held too, and gives
  that one check the whole picture's height. Ours lays the interface over the whole picture ([render] vr_resolution_ui), so we may not have the problem: to be
  tried with and without the tick (Safe Screen, a square render size). The log says "item labels kept down to the picture's bottom" the first time it changes
  anything. Unit test: cleanroom/tests/label_area_test.cpp (vr/label_area.h).
- **On in the settings that come with the mod** (the author's own, as he plays): the hero crouches when you crouch (from 5 cm down),
  Whirlwind armed by its button, the javelin's hit-by-touch tuning, and the sound turned with your view without the listener's own turn
  ([audio] listener_turn 0). Each is still its own tick in D2R VR Authentic Settings; an update that keeps your settings file changes none of them.
- **D2R VR Launcher 0.3.5** comes with this Setup (bearstonem's review): "System default" really is the system's OpenXR runtime (an inherited
  XR_RUNTIME_JSON is cleared), Unleashed's own install text, and a Discord link on each mod's card.

## 0.173

- **The map in the hand with the game's map in the middle** (a player: native OpenXR drew the map across the view, no map in the hand). The map comes into the
  hand only from a top corner; the plugin put the game's map on the right in Settings.json at its start, which holds only when it runs before the game reads the
  file, and the game's options could put it back in the middle for the session. Now, in VR with `[hud] map=1`, the game's live map mode is read and a map in the
  middle (the whole-screen map) is put in its corner by the game's own setter - the right one, or the left with `[hud] map_corner=1` - in native OpenXR and FlatVR
  alike, for the running game only. A map already on the right or the left is never touched: nothing changes for those players; no new key. On another game build
  (the setter's bytes not as 3.3.93787 has them) nothing is done and the log says so. The setter and its globals are bearstonem/d2r-pcvr's finding (MIT).

- **New, off by default: the right stick's up / down tilts the view in VR F2** (GitHub issue 11, a player's wish: "there is no up/down camera with a
  controller in VRmode" - with an Xbox pad on "Mono - a flat screen" only the mouse and the headset tilted it). D2R VR Authentic Settings > Camera > F2 Third
  person > *Right stick up / down tilts the view*, `[camera] stick_pitch_f2=1`: pushing the right stick up looks higher, down looks lower, on top of the horizon
  (`[camera] pitch`); left / right still turns. The turn's dead zone (a quarter of a push) applies and a push more sideways than up / down only turns, so a turn
  does not tilt by accident. `stick_pitch_speed` (degrees per second at a full push, 60), `stick_pitch_min` / `stick_pitch_max` (the highest and lowest look, in
  `[camera] pitch`'s degrees: -90 and 0; the camera is clamped there, a `[camera] pitch` already outside is left where it is) and `stick_pitch_sign` (-1 = up
  looks down). F11 puts the tilt back. Needs `[turn] right_stick` (the right stick is the plugin's, the game never sees it). F2 only: F1, F3, F4 and flat mode
  as before; not with native OpenXR's headset view, where the headset has the pitch. Off, nothing changes, bit for bit. Unit test:
  cleanroom/tests/stick_pitch_test.cpp (vr/stick_pitch.h).
- **Fixed: "Show items on the ground (Alt)" on a long press or a touch only flashed** (a player: "it only shows them for a split second then goes away, even
  if you hold the button down"). A game key bound to a button's long-press line (D2R VR Settings > Controls > "a long press") or to a touch line was sent as a
  0.1 s pulse; it is now held from the long press (or the finger's touch) until the button is let go (or the finger lifted), as on a button's plain line -
  so the game's "Show items: hold" keeps the labels up, and "toggle" still toggles once per press. A menu, the focus going or a view change lets it go.
  Actions and the rest on those lines stay one pulse. Unit test: cleanroom/tests/hold_line_test.cpp.
- **New, off by default: melee skills armed by their button** ([gameplay] melee_skill_armed; D2R VR Authentic Settings > Strikes > "A melee skill's button arms it: every hit is that skill";
  VR first person F4, with hit by touch). The author's wish: "for the Barbarian's and the Paladin's attack skills (and whoever else has them), when we bind a skill to a button, pressing it does
  not activate it but remembers it as the chosen one, like the Amazon's, and on every blow it fires and spends mana; if there is not enough mana, a normal blow." With a melee weapon (or fists)
  swung by touch, a press of a pad skill button (B, X, Y, RB, with or without LT) whose slot holds a melee attack skill is not passed to the game: it arms that skill (a short buzz in both
  hands). Every touch the game's attack is pressed for is then read by the game as the armed skill - through the same slot-skill hook the bow's "no mana: the plain arrow" uses - so the cast is
  the game's own: its mana, cooldown, weapon check, animation, and the touched monster as its target; one touch, one cast. A touch the hero cannot pay (the skill's cost in the game's Skills.txt
  at his level, against his mana) is the plain attack, and the skill stays armed. The same button again, or a button with the plain attack on it, disarms; another melee skill's button arms
  that one. The skills are derived from the game's Skills.txt (a class skill for the attack button whose range is melee, h2h): Jab, Power Strike, Impale, Charged Strike, Fend, Lightning
  Strike, Poison Dagger, Sacrifice, Smite, Zeal, Vengeance, Conversion, Bash, Double Swing, Stun, Concentrate, Frenzy, Berserk, Feral Rage, Maul, Rabies, Fire Claws, Hunger, Fury, Tiger
  Strike, Dragon Talon, Fists of Fire, Dragon Claw, Cobra Strike, Claws of Thunder, Dragon Tail, Blades of Ice, Royal Strike and Cleave. Whirlwind, Charge, Leap Attack and Dragon Flight (they
  move the hero), spells, buffs and warcries cast from their buttons as ever; a bow, a crossbow and a thrown weapon are not touched, nor F1 - F3 and the flat modes. It needs the plain attack on
  the attack button (A); a skill bound as a key command (cmd:) is not taken. The log says what was armed and what each touch was ("melee armed: ..."). Unticked: the skill buttons cast as
  before. Not tried in the game yet. Unit test: cleanroom/tests/melee_arm_test.cpp (vr/melee_arm.h).
- **New: the armed melee skill in the mana medallion** ([gameplay] melee_skill_armed_icon, on by default but drawn only while melee_skill_armed is on; Settings > Strikes, under the
  melee_skill_armed tick: "Show the armed skill in the mana medallion"; VR first person F4). The author's design: the armed skill's icon - the game's own, the one the skill panel's tiles and
  the skill wheel draw (the player's own icon cache) - lies on the bottom of the MANA medallion on the wrist, under the blue liquid and the glass (the skill spends mana, so it belongs there),
  cut to a circle with a soft edge inside the dome, never out of it. Full strength while the hero can pay the next hit (the very check the hit makes: the skill's Skills.txt cost at his level
  against his mana); half see-through when he cannot - the next hit will be the plain attack - and bright again, eased, when the mana is back. Nothing armed: no icon. The medallion shape of
  the glass orbs only (the full ball, the game's own globes and the palm panel have no bottom to lie on). Unticked: the medallion exactly as before. Needs the new D2R_DepthFog.fx with the
  DLL (OrbIcon, OrbIconTex; an older effect: no icon, and the log says so). Not tried in the game yet. Unit test: cleanroom/tests/armed_icon_test.cpp (vr/armed_icon.h).
- **The skill arming on the headset panel** (the author: "put its toggle into the overlay's options"): the in-headset settings panel's Melee page has two more rows, "Skill button arms the
  skill" ([gameplay] melee_skill_armed) and "Armed skill in the mana" ([gameplay] melee_skill_armed_icon) - the same keys and defaults as D2R VR Authentic Settings, applied by themselves. The
  list of skills, the icon's sliders and the bow's icon stay in D2R VR Authentic Settings (the page is full: six rows). vr/hset_defs.h.
- **Double Swing as a combo** ([hands] double_swing_combo, off; Settings > Strikes, under "Double Swing by the two hands"; live). The author: "it fires on the next blow at the target, but it
  must be every next blow, like a combo - I strike, first it is an ordinary blow, and every next one must be like a double swing". Ticked: the first touch on a monster is the normal attack
  and every following touch on the same monster - either hand - within the window of the last one is the game's Double Swing (or Frenzy): normal, double, double, double...; another monster
  or a longer pause starts a new combo; a touch the hero cannot pay is a normal attack and the combo goes on. Unticked: the pairs, as before. Not tried in the game yet. vr/double_swing.h.
- **The skill icon in the mana medallion: size, depth and two opacities** ([gameplay] melee_skill_armed_icon_size_pct / _depth_pct / _opacity_pct / _faint_pct; Settings > Strikes, under
  "Show the armed skill in the mana medallion"; live). The author's wish after trying it: its size (30 - 100 % of the medallion's inner circle, 87.5 as it was) and how deep it lies (100 = on
  the bottom, as it was; 0 = as high as the dome lets it - its rim just under the glass, over a low mana's liquid). The height is the dome's own shape, and the effect finds the icon by the
  same ray step it finds the floor with, so it keeps the medallion's parallax; the liquid under a lifted icon is hidden by it. Two opacities: with the mana for the next hit (100) and
  without (35, the old "half see-through"; 0 = out until the mana is back). Needs the new D2R_DepthFog.fx (OrbIconLift; an older one: the icon stays on the bottom).
- **The Amazon's chosen bow skill in the mana medallion** ([bow] quiver_icon, on; Settings > Bow, under the quiver's ticks). The author: "the same for the Amazon - when I choose a skill the
  icon must show inside the mana". The bow skill chosen from the quiver (an orb, a quiver button, the skill panel) shows its icon there while a bow is in hand: full while the hero can pay a
  shot with it (the release's own check), faint when not; the plain arrow: none. The same sliders as the melee icon. Needs [bow] quiver on. Not tried in the game yet.
- **Which melee skills are armed: a tick each** ([melee_armed] s<skill>; Settings > Strikes, "Armed by its button:" in the group "Melee skills armed by their button", a row per class; live). The 34 melee attacks, ticked by default, and the four
  attacks that move the hero - Whirlwind, Leap Attack, Charge, Dragon Flight - unticked by default. An unticked skill's button casts it as before; unticking the armed skill disarms it.
- **Whirlwind armed** (the author ticked it and it "did not work"): it was not in the list at all - Whirlwind, Charge, Leap Attack and Dragon Flight were left out as movement skills, so
  their button passed to the game and cast them as ever, and a hit by touch stayed the plain attack. Ticked now, Whirlwind's button arms it and a hit by touch is the game's own cast of it
  through the same path as the others (the attack button read as Whirlwind, the touched monster its target; its mana by the game's numbers, 12.5 at level 1, else the plain attack): the
  game whirls the hero to the monster's place. One more fix it needed: hit by touch's attack is held with the game's Stand Still ([gameplay] attack_in_place), which would pin a mover in
  place - a touch the game reads as Whirlwind, Leap Attack, Charge or Dragon Flight is no longer held (vr/stand_still_wire.cpp). Not tried in the game yet: whether the game's Whirlwind from
  a short press on a monster whirls far enough to feel right is for the headset to say. Unit tests: cleanroom/tests/melee_arm_test.cpp, armed_icon_test.cpp.
- **On in the settings that come with the mod** (the author's own, as he plays): melee skills armed by their button with the icon in the mana
  medallion (100 % of the inner circle, 10 mm over its floor, 91 % opacity), Double Swing by the two hands as a combo, and the toolbar cut at 0 %.
  Each is still its own tick in D2R VR Authentic Settings; an update that keeps your own settings file changes none of your values.
- **The skill icon over the medallion's floor, mm** ([gameplay] melee_skill_armed_icon_lift_mm, 0 - 10; Settings > Strikes): the icon lies this
  far over where its depth puts it, so the medallion's floor texture does not show through it (the author: they overlapped).
- **Fixed: "Collect logs for support" and antivirus software** (a player: his game's programs were gone after pressing it). The packing
  script now runs from a file in TEMP (no hidden PowerShell with an encoded command, which antivirus programs take for malware), and it
  removes nothing but its own folder there (TEMP\D2R_VR_logs_*).
- **Setup always asks for the game's folder**, an update too (GitHub issue 10): a game moved to another drive, or several copies of it (online and
  offline), and Setup puts the mod where you choose. A last folder without the game in it is replaced by the one Steam or Battle.net names now.
- **D2R VR Launcher 0.3.4** comes with this Setup: before Play it checks that the game was started once without mods (its own settings file in
  Saved Games) - a brand-new install of the game crashed at the logo with any mod until it had been started plainly once. And the launcher's
  publisher, like the mod's author, is natpoh now (the plugin's "by" in D2RLoader's log, the programs' copyright, Setup).

## 0.172

- **New: a first-start guide in the headset**, on by default for a new player. The first time you stand in the world in VR first person (F4) with the
  plugin's own controls, the skill panel's Settings window comes up on its new Guide page: the T-pose measurement offered first (when none is stored), then
  five short pages of what to press for the inventory, the map, the skill panel, the belt, the settings in the headset, the pause menu and the F views. It is
  drawn and paged like the other pages of that window (the laser: Back, Next, Done) and hangs where the window hangs, not before the face. Done or closed, it
  does not come up by itself again ([onboarding] done=1); the Guide page, or Settings > Body > "Show the first-start guide", shows it any time. The idea of
  offering the measurement at the first start is bearstonem/d2r-pcvr's (MIT).
- **D2R VR Launcher 0.3.2** comes with this Setup: each mod's card has its own icon - D2R VR Unleashed's own (bearstonem's) and Authentic's crystal mask.
  A launcher 0.3.1 is updated by this Setup; nothing else in it changed.
- **Thumbstick dead zones against stick drift** (a player's wish: "are you able to add stick dead zone %'s like to counter stick drifts people might have on their
  controllers"). Each VR controller's thumbstick has a dead zone and an outer edge of its own, in % of a full push: D2R VR Settings > Controls > *Thumbsticks: dead
  zone (stick drift)*, `[direct] stick_deadzone_left_pct`, `stick_deadzone_right_pct` (0 - 50) and `stick_outer_left_pct`, `stick_outer_right_pct` (60 - 100). The dead
  zone is radial (the stick's length decides, so a diagonal is not cut sooner than a straight push, and the direction is kept) and rescaled: past it the push starts
  again from zero - no jump - and it reaches a full push at the outer edge, which saturates. It is applied once, where the stick comes in (native OpenXR, and
  FlatVR's raw controllers through Game Link), so everything that reads the stick agrees: the walk in every view, the right stick's turn and snap, the belt flick and
  the skill panel's flick, the room walk's "the stick wins", the plugin's own gamepad and BodyWalk through Game Link. A real gamepad and BodyWalk's own pad are left as they
  are. The defaults (0 and 100) change nothing, bit for bit. Only the controllers' values are shaped - nothing of the game. Live; the log says "the left thumbstick: ..."
  when a value changes. Unit test: cleanroom/tests/stick_shape_test.cpp (vr/stick_shape.h).
- **Fixed: the Kurast sewer stairs** (Act 3: Kurast Bazaar and Upper Kurast, down to the Sewers; VR F4). A takes the stairs standing:
  when the game finds nothing to interact with there, the sewer stairs the head faces nearby are offered to A - only if the game's own
  reach and line-of-sight test accepts them, so never through a wall or farther than the game reaches; travel and quests are the game's.
  Before, the player had to crouch and look at the stairs. And with "Roofs: their underside, not the sky" on, the entrance's walls and
  stairs are drawn from behind too, instead of the sky through them. From bearstonem/d2r-pcvr (MIT). The black end of the stairwell
  (the model has no wall there) is not in this version.
- **New, off by default: a shield put away does not block** ([hands] shield_stow_no_block; D2R VR Authentic Settings, under "... and the shield can be put away and
  drawn from behind the left shoulder"). With the shield away behind the left shoulder the game rolls no block for the hero - as for a hero with no shield - and goes
  on to its own dodge check. Drawn, the shield blocks by the game's own chance and roll as ever; its Defense stays. The game's block check is the one bearstonem's
  d2r-pcvr found (MIT); a build where it is not found leaves blocking as it is and says so in the log.

## 0.171

- **Fixed: a staff held in both hands aimed off to the side** (spell aim by the drawn hand or staff, the weapon's weight on, VR F4). The spell and the spell's ray now go along the staff as it
  is drawn between the two grips, butt to tip, from its tip. In 0.170 they went along the line between the two controllers, and each grip sits a fist's width from its controller - with the
  hands near each other that line ran far off the staff. (Known issue 26 of 0.170, docs/KNOWN_ISSUES.md.)
- **On in the settings that come with the mod** (the author's own settings, as he has them): skills on the right trigger and on A ([openxr] skill_rt_a), the RUN / WALK button on the skill
  panel ([openxr] skill_run_walk) and a spell's aim distance that follows how far the arm is stretched ([bow] aim_distance_by_arm). Each is still its own tick in D2R VR Authentic Settings
  (the two skill panel ticks: Stereo > Native OpenXR, in the skill panel rows under "Skill panel style"; the aim distance: Weapon Adjust > Aim distance by the arm), and an update that keeps your own settings file changes none
  of your values.
- **A first-start guide in the headset** ([onboarding], D2R VR Authentic Settings > Body > First-start guide). The first time you stand in the world
  in first person (F4) on native OpenXR with Controls without BodyWalk, a panel in front of you offers the T-pose measurement (when none is stored:
  the right stick up measures, down goes on), then five short pages of what to press to open what: walking and fighting, the inventory, the map,
  the pause menu, the skill panel, the settings in the headset, the belt, weapons, the bow and the F views. The right stick up turns the page,
  down goes back, held up a second closes it. It presses nothing and takes no button (the game never gets the right stick, and the turn is its
  left / right only), the game runs on behind it, and it hides while a menu, the skill panel, the settings panel or the measurement is up.
  Finished or closed it is done ([onboarding] done=1); the headset settings' Body page has a *First-start guide* button to see it again, and
  *Show the first-start guide* unticked keeps it away. An ini from before 0.171 counts as done when a measurement is stored. The idea of
  offering the measurement at the first start is bearstonem/d2r-pcvr's (MIT); the flow is vr/first_start.h (first_start_test).
- **The texts checked against the code** (docs/text_audit_0.171.md): the tooltips of D2R VR Authentic Settings, the comments of d2r_vr.ini,
  README, SETTINGS.md and docs/. Among them: the hero's own effects (Bone Armor) say they do not work yet; the game's Ambient Occlusion can
  be Max (since 0.164 it reads its depth from our camera, and nothing depends on Medium); the controls in README are the plugin's own layout
  as it is now; a Quality preset says that it switches Native OpenXR off; tabs that no longer exist (Bow, Javelin, Hands) are named as they
  are now. Corrections to the notes below: in 0.170 "Bow tab > A spell's aim distance" is Weapon Adjust > Aim distance by the arm, and the
  hero's own effects are off in the settings that come with the mod; in 0.166 Quick strike is on the Strikes tab.

## 0.170

The main points (details below and in docs/d2rloader_mod.md):

- **D2R VR is a D2RLoader mod now.** Everything of it lives in one folder, `mods\D2R-VR` in the game's folder: the plugin, `d2r_vr.ini`, its logs, ReShade with its
  ini and presets, the effect, FlatVR's add-on, the weight and grip libraries, BodyWalk Portable, the licence. Nothing of it is in `d2rloader\plugins` or beside
  `D2R.exe` any more (but `D2R_VR_Settings.exe`, which stays where you look for it), so it no longer shares file names with bearstonem's d2r-pcvr
  (the mod `D2R-PCVR`) and the two cannot replace each other - D2RLoader's `-mod` picks which one runs. Setup writes the mod's `modinfo.json` and sets
  `default_mod = "D2R-VR"` when no mod was the default, so a plain start of D2RLoader still runs D2R VR; the shortcut "D2R VR Authentic" and START run
  `D2RLoader.exe -mod D2R-VR`. An update from 0.169 and older moves what was yours once - your `d2r_vr.ini` byte for byte, its backups, your ReShade if D2R VR
  installed it, the sky and ceiling pictures, the libraries, BodyWalk Portable - and removes the old global plugin (D2RLoader would load it under every mod);
  a ReShade of your own beside the game stays. The uninstaller removes `mods\D2R-VR` and the `default_mod` it set, nothing else. docs/d2rloader_mod.md has the table
  of where every file is and who reads it.
- **The shared D2R VR Launcher.** Setup carries the D2R VR Launcher (the VR mods of a game folder in one window, with their updates) and installs it quietly, for
  you only, when it is missing or older; it never blocks Setup. The mod answers it with `vrmod-manifest.json` and an icon in its folder, and Play runs
  `D2R_VR_Settings.exe --start` (the START button without the window; exit code and a log line say what happened). The uninstaller leaves the launcher installed.
- **Another mod's ReShade settings no longer break ours.** d2r-pcvr keeps its ReShade in its own folder and points ReShade there with the
  `RESHADE_BASE_PATH_OVERRIDE` environment variable; left set, our ReShade looked there too, found no ReShade.ini and refused to start (error 1114), so no headset
  session came up. Every `RESHADE_*` variable the game inherited is now cleared in the game's process before ReShade loads (only there), then D2R VR's own
  is set to its folder.
- **A ReShade you already have is used as it is.** A `dxgi.dll` next to `D2R.exe` is your own ReShade: Setup, the uninstaller and the Home buttons no longer rename, move or
  delete it (the old Setup turned it into ReShade64.dll or removed it). D2R VR's effect and pictures are in the mod's folder (`mods\D2R-VR\reshade`) and your ReShade looks in the
  game's, so Setup adds two items to the end of `EffectSearchPaths` and `TextureSearchPaths` in your `ReShade.ini` (a copy is kept as `ReShade.ini.before_d2rvr`; the uninstaller
  takes them out again, your file comes back byte for byte), and the plugin loads FlatVR's add-on from the mod's folder. Tested with a real ReShade 6.8.0 (a small D3D11 probe
  program lets it initialise and reads its log). Without a dxgi.dll D2R VR has a ReShade of its own in the mod, as before. The two old Home buttons are replaced by *Add D2R VR's
  folders to my ReShade* and, as the one explicit choice, *Put my dxgi.dll aside* (`dxgi.dll.off`, asks first, deletes nothing).
- **Thumbsticks: tell when SteamVR bound nothing to them** (native OpenXR, our own controls). A binding saved by SteamVR for another mod, or an older version, can leave
  the thumbstick action without a source while the buttons work: no walking, no turning, and nothing said why. D2R VR now counts the bound sources, reads a spare
  stick action when the first has none, and Home > Status > *Thumbsticks* says green, orange or red - with SteamVR's way out (Settings > Controllers > Manage Controller
  Bindings > D2RLoader > default). And a real gamepad next to the plugin's own pad is no longer overwritten in direct mode: buttons are ORed, the larger trigger and the
  pushed sticks win, and it walks. docs/direct_input.md.
- **Native OpenXR never hangs the game on a busy headset.** A player went from FlatVR's 3D depth through BodyWalk Lite back to Native OpenXR: the headset stayed empty and the game
  stood until Task Manager - the runtime's frame wait never returned while FlatVR held the headset. The two blocking runtime calls, the frame wait and the session's start, now run on
  a thread of their own and the game waits for them a fraction of a second ([openxr] wait_frame_ms, 150); if they have not come, that frame gets no picture in the headset and the
  game goes on flat (the log says so, and when the headset answers). And no headset session is started over a FlatVR that holds the headset and cannot be stopped (BodyWalk Lite has
  no Game Link): Home > Status says "close BodyWalk and restart SteamVR", and it is tried again every 10 s while FlatVR runs. On by default ("Never hang on a busy headset",
  [openxr] busy_guard); needs a game restart.
- **Native OpenXR: the eye distance as a setting, and canted displays.** The distance between the two eyes of the stereo pair is the headset's own, as the runtime reports it
  (default: Stereo > Native OpenXR > "Eye distance: from the headset", [openxr] ipd_auto 1). Untick it to set your own (50 - 80 mm, [openxr] ipd_mm, live) for a headset whose IPD
  was not picked up or was picked up wrong: the two cameras keep their middle and their turns and stand that far apart. The settings show what the headset reports. And on headsets
  whose displays are canted (Pimax, Varjo, Index and others) both eyes are now drawn and submitted in the head's frame ([openxr] canted_eyes, on): the right eye used to be drawn with
  one turn and submitted with another, and the eyes came out crossed with the centre stretched (a SteamVR player's report). Parallel headsets are unchanged, bit for bit. The log says
  once which eye distance is used and how the eyes are turned.
- **A spell's aim distance can follow how far your arm is stretched** (own tick, off: Bow tab > "A spell's aim distance follows how far the arm is stretched", [bow]
  aim_distance_by_arm; VR first person). As in flat Diablo, where a click near the hero spreads Teeth wide and a far one keeps it in a tight cone: an arm held at the body aims
  the spell near ([bow] aim_near_cells, 3), an arm stretched out along the aim aims it at the weapon's own distance. Spells only - a wand, an orb, bare hands, a staff with one
  hand on it; a staff held in both hands always aims at its far distance (the tightest cone), and a bow, a crossbow and throws keep their fixed distance. The stretch is measured
  on your own arm (the drawn shoulder and the length to the grip, fitted to your T-pose span or your height) and smoothed a little. It only chooses where the game's own spell is
  aimed, as a click would. Live.
- **Hit by touch in the headset's panel, and the least blade speed up to 20 m/s.** The headset settings have a Melee page (after Belt): the Hit by touch tick, the least blade
  speed that hits and how far the blade moves to start a stroke - the same keys, ranges and defaults as D2R VR Authentic Settings > Strikes, written live. The least blade speed (the general
  slider and each weapon kind's own) goes up to 20 m/s (it stopped at 8); the step (0.1) and the shipped value stay. The shield bash keeps its own 0.3 - 8 m/s.
- **The crossbow: a new hold and a hand-over are in the build, but OFF, and not working yet** ([hands] xbow_barrel_forward, xbow_handover, xbow_support_game, xbow_support_close - all 0 in the settings that
  come with the mod; VR first person F4). The crossbow can be laid by its own drawn barrel along the controller, its hands can be on the game's own roles (the holding palm on the trigger grip at the back, the
  support hand on the fore-grip under the prod), and it can be passed from hand to hand - take it with the free hand at the fore-grip and let go with the other, or squeeze the free hand's grip near the
  holding hand's - with every try logged ("crossbow hand-over: ...", "ranged holster - the right hand's grip at ..."). In the author's test of 2026-10-18 the crossbow's grip was still off and the hand-over did
  not work: it is to be fixed later, and 0.170 ships the old crossbow settings (docs/KNOWN_ISSUES.md). The ticks stay in D2R VR Authentic Settings (Weapon Adjust > Crossbow), marked as not finished.
- **The hero's own effects, faded: in the build, but OFF and not working yet** ([render] dim_own_effects, dim_own_effects_pct, dim_own_auras_pct; off in the settings that come with the mod;
  Body tab > "Draw the hero's own effects fainter"; VR first person F4). A player's request: Bone Armor wraps round the eyes of the first-person view and blinds. The overlays of the hero's
  own states - Bone Armor (and its casting flash), Frozen / Shiver / Chilling Armor, Energy Shield, Cyclone Armor, Blade Shield, Fade - and the aura rings at his feet are to be faded with the
  effect's own "Fade" parameter, the one the game fades an overlay with, to a percentage you set (100 = as the game draws them, 0 = hidden). Two tests in the game: the first did nothing (the
  hooks that watch the creation of overlays went in after the buffs of the session were cast; they now go in at the start, ticked or not, and the log says what they see); the second proved the
  whole chain - the hero's key, the overlay names, the entities, the effect lookup - but the lever was the effect's playback speed, not its fade. Now the log shows the "Fade" parameter being
  set on the effect (the game's name object reads "Fade"; "bonearmorfront ... \"Fade\" set to 30 % on effect ..."), and still nothing changes on screen. So it works up to setting Fade, and no
  further: to be looked into later (docs/KNOWN_ISSUES.md, docs/own_effects_recon.md). Visual only: the buff and its numbers are the game's.
- **Known issue: a staff in both hands - the spell's ray starts at the wrist and goes to the side.** A regression from the 0.170 grip changes. To be fixed in 0.171 (docs/KNOWN_ISSUES.md, entry 26). The other known issues of this build are the crossbow's new hold and hand-over (entry 24) and the hero's own
  effects (entry 25), both in the build but off.
- **Double Swing by the two hands** ([hands] double_swing_by_hands, off; Strikes tab > "Two weapons: Double Swing by the hands"; VR first person F4, hit by touch on, a melee weapon in
  each hand - a Barbarian). The first hand's touch on a monster is the game's normal attack, as ever; when the OTHER hand then touches the SAME monster within 700 ms
  ([hands] double_swing_window_ms) the second strike is the game's own Double Swing instead (or Frenzy; [hands] double_swing_skill says which first when both are on a slot): its pad
  button is pressed once and the monster is handed to the cast as its target, the way the shield bash casts Smite. Only when the hero has a level in the skill, it sits on one of
  the pad's ten skill slots and the mana is there; otherwise the second touch is a normal attack too. The swings, the damage, the animation and the mana are the game's. The log says
  every decision once ("double swing: ..."). Not yet tried in the game (docs/double_swing.md).
- **For developers: how the game draws its sky and fog** (docs/game_render_sky_fog.md, no code): what bearstonem's Arcane sky is (a data change plus ReShade, not drawn in the
  scene), the game's own fog fields and fog pass, its pass order (the fog comes after the transparent resolve, so the game has the same fire problem ours had), its skyboxes, and a
  staged plan to draw the fog and sky before the transparent resolve.
- **The settings program is called "D2R VR Authentic Settings".** It is the mod's own settings (the shared D2R VR Launcher and Setup's last page have other things with "D2R VR" in
  the name, and the page offered "Open D2R VR Settings" next to "Open D2R VR Launcher"). The Start menu entry, the desktop shortcut, the last Setup page's "Open ...", the
  window's title and its message boxes carry the new name; the shortcuts of the old names ("D2R VR Settings" in the Start menu; "D2R VR", "D2R VR Authentic" and "D2R VR Settings" on
  the desktop - for all users and for you) are removed when you update, and the uninstaller takes whatever is left. A display name only: the file is still D2R_VR_Settings.exe, and the
  ini, the ids and the launcher's entry are as they were. (The desktop no longer has a "D2R VR Authentic" shortcut: that name opened the settings program; the Start menu's
  "D2R VR Authentic" starts the game with the mod.)
- **The fog spares fire, spells and smoke** (test, off: [fog] spare_effects, World > Fog). Our fog is laid over the
  finished picture by the scene's depth, and the game's flames, spells and smoke have no depth of their own: a torch
  or a Fire Bolt in front of a far wall was fogged like the wall. With it on, the game's own transparent layers of
  each frame are copied at its transparent resolve, and the fog covers only the share of each pixel that is the
  scene behind them. VR F4; read at the game's start. See docs/game_render_sky_fog.md.

- **The Arcane Sanctuary's own sky all round.** In the Arcane Sanctuary the void round the floating platforms shows
  the game's own star layers and cloud noise in every direction, below the platforms too, through our ReShade effect
  ([sky] arcane_sky, on; the Sky tab). The pictures are made on your machine from your own game's files - D2R VR
  Settings reads them (read only) when it opens, after it installs ReShade and with "Make the Arcane Sanctuary sky
  now" on Home, and Setup runs it once; nothing of Blizzard's is shipped. Not in the
  views from above; works with the outdoor sky off too. No fog there while it shows, unless you tick "Arcane Sanctuary: fog
  fades into its sky" ([sky] arcane_fog, on in the settings that come with the mod): then the far platforms dissolve into the sky behind them - its dark and its
  nebula, not its stars. The pictures go into the mod's
  own ReShade folder (mods\D2R-VR\reshade), and the level's flat star cards are taken out in the mod's own data folder
  (mods\D2R-VR\D2R-VR.mpq\data; the game's files are not touched, and a file you changed stays). The idea, the
  effect and the way the pictures are made are taken from bearstonem/d2r-pcvr (MIT), v0.3.18 - thanks.
- **No more hang at a portal into a new area** (native OpenXR; nothing to set). A player's 0.170 test hung twice going through a portal in an act (Arcane Sanctuary into the Palace
  Cells): the new area loaded inside one 421 ms frame of the game without the menu or loading-screen flags ever showing, so the right eye's replay - which waits 240 pairs
  after every area change, because the game frees and makes pictures while one loads - did not wait, ran on through the first frames of the new area and the GPU stopped. The
  replay now also stops when the game sets the area (the last replay is first let finish on the GPU, 200 ms at most) and after any game frame of over 150 ms, whatever the world
  flags say, and starts again after 240 settled pairs. The log says why: "replay - paused (the game set a biome: an area loads)" or "(a game frame of over 150 ms: a load)",
  and "replay - on (the area settled)".
- **The wrist medallions' depth and turn for each hero under a shield** (VR first person F4 only; live; 0 = as before). With a shield on the forearm the ball
  rolls to the inner side of the wrist, and how deep that side lies differs with the hero's model - so for each class (Amazon ... Warlock) there are now two
  sliders under *Under a shield*: **depth (Z)** and **along the arm (X)**, -5 to 5 cm, added to the shield's own Z and X and to the wrist's, in the rolled frame
  and with the roll (`hand_vitals_orb_shield_up_cm_<class>`, `hand_vitals_orb_shield_along_cm_<class>`; the line above the rows says which hero the game has
  now). They act on the wrist that wears the shield only, and only while it does. The place itself still comes from the drawn arm (the hand's frame as the
  skeleton poses it, rolled half a turn about the arm); the model gives no thickness of the forearm, so the depth per hero is what you set.
  - *The medallion's turn per hero under a shield*: three more sliders for each class, **rotation X, Y, Z**, -180 to 180 degrees
    (`hand_vitals_orb_shield_rot_x_deg_<class>`, `_rot_y_deg_<class>`, `_rot_z_deg_<class>`), added to the shield's own rotation sliders and to the wrist's own
    turn - anatomical like them (the same numbers on either wrist are the mirror image), easing in and out with the roll, for the wrist that wears the shield
    only. 0 = as before.

- **With Hit by touch the trigger no longer attacks** ([gameplay] melee_touch_only, on; Strikes > Hit by touch > "The trigger does not attack", and the headset panel's Melee page; VR first
  person F4 with Controls without BodyWalk). A player's report: with Hit by touch on and a melee weapon in hand the right trigger still attacked, so the swing could be skipped - a
  bug of Hit by touch, not a choice. While the blade's touch is live the trigger's attack is not passed to the game for any weapon the touch swings - melee weapons, bare hands and
  throwing weapons (the touch or the throw gesture throws those) - and only a bow and a crossbow keep the trigger, because they are shot and not swung. Spells and skills on the other
  buttons are as they were, and the trigger works as ever where Hit by touch does not run (no tracking, a menu or panel up, another view). Only the plugin's own controller press is
  withheld; nothing of the game is blocked or hooked. Untick it for the old behaviour. The log says what it decided ("melee touch only: ..."). docs/melee_touch_only.md.

- **The skill panel's category strip: shown as soon as the categories are known, a dim note when it cannot be shown, and a log line that says why** (Stereo > Native OpenXR, the skill
  editor's categories tick, on). A player has never seen the strip of the three trees over the skill grid in the editor, and nothing in the code explains it - so this is not a fix, it is
  a way to see the cause. If the editor opens before the game side knows the class's trees, the strip now comes up as soon as they are known, on the page that is showing, not at the
  next editor; if it cannot be shown at all, a dim line where it would be says that the skill categories need the icon cache's skill trees (run prepare_skill_icons.py again); and each
  time the grid comes up one log line says whether the strip is shown and, if not, which of its conditions failed ("skill panel - the editor on slot N: category strip NOT shown (...)").
  docs/skill_wheel.md.

- **Skills on the right trigger and on A** ([openxr] skill_rt_a, off; Stereo > Native OpenXR > "Skill panel: skills on the right trigger and on A"; VR first person F4 with the mod's own controls).
  The right trigger casts the skill on the game's own RT slot and the right A the one on its A slot - and with the left trigger held, LT + RT and LT + A - through the game's own
  buttons, so its mana, cooldown and animation. Put a skill on them in the skill panel's EDIT SKILLS (the Tiles look; the plates are named "Right A" and "R trigger"): point at the RT or
  A plate and pick a skill; "Attack" in the list puts the slot back. A slot with nothing, Attack or Interact on it leaves its control as it is, so the trigger attacks and A interacts as
  ever; a slot picked on the panel's first page, a bottle in the hand, a javelin, the bow's string and a held grip keep the control for themselves. With Hit by touch's "the trigger no
  longer attacks" only the plain attack on the trigger is withheld - a skill on RT casts. docs/skill_wheel.md.
- **The settings that come with the mod are the author's again** (d2r_vr.ini as tuned on the author's rig: for example the VR render size 1536, the monster's plate nearer and smaller far away, the
  Arcane Sanctuary's fog and the hero's own effects dimmed switched on). His calibration, platform, debug switches and update channel are not part of it, and the crossbow ships with its old settings
  (see above).

## 0.169

- **The weight and grip libraries out of the plugins folder.** 0.168.0 put d2r_vr_weight.dll and d2r_vr_grip.dll
  in d2rloader\plugins, where D2RLoader took them for plugins and logged "2 plugins rejected" on every start
  (harmless, but it looked like an error). They are in d2rloader\d2r_vr_libs now; Setup removes the old copies,
  and the plugin looks there first (beside the plugin still works).

## 0.168

The main points (details below and in SETTINGS.md):

- **No more frozen game in native OpenXR.** test builds after 0.167 could freeze for good a
  minute into play: the right eye's replayed lists went to the GPU in one batch. They go
  in the game's own calls now ([debug] replay_marks 3; 1 = each list with a mark, the safe
  fallback), about 1 ms less of the game's thread a stereo pair than one by one. A stall
  guard ([debug] stall_guard) keeps our work from waiting on a GPU queue that stands still,
  and a lost device writes its report before the game ends.
- **Weapons with weight and a real grip.** The hero's Strength against the weapon's
  requirement decides how heavy it feels; an optional weight-physics library and an
  optional grip library ([weight] hands_model, grip_model) move the held weapon and close
  the hand on its shaft; the second hand takes a sword only on its hilt.
- **A flail's ball on its chain** swings free, is what strikes with hit by touch, with
  its own weight ([flail] chain, ball_weight_pct).
- **Behind the shoulders**: weapons, the bow and the crossbow are put away and drawn back
  there; a dropped weapon lies in the world and comes back to a grip. The shield is always
  on the arm opposite the weapon and is put away behind the left shoulder - carry it there
  with the grip held and let go.
- **Bow**: energy orbs along the stave pick the arrow skill (always shown, the white one is
  the plain shot); the arrow burns, freezes or crackles by the chosen skill (a slider moves
  the effect along the arrow); with too little mana the release is the plain shot and the
  arrow's effect goes out; the string sits in the crook of the fingers.
- **Crossbow**: held by its own grip in the right palm, the left hand closes on the stock's
  fore-grip, the shot follows the drawn barrel.
- **Spells** aimed by the drawn hand or staff; both hands on a staff aim along it.
- **Wrists**: summons, mercenary, buffs, auras and curses beside the medallions; life and
  mana on the palm.
- **Skill panel**: the skills by the class's three trees; Run / Walk is a command you bind to
  any button, and a button can act on a touch.
- **The monster's own plate over its head**, the item condition figure movable, roofs kept
  with their underside, a wounded mercenary tinted red, room-scale walking.
- **PS VR2**: the pause on the right Options button; vibration in the hand that hits.
- **FlatVR**: BodyWalk through Game Link drives the plugin's own controller layout.
- The settings that come with the mod are the author's again.


- **Wrist status: summons, mercenary, buffs, auras, curses, from d2r-pcvr** (bearstonem,
  MIT; VR first person F4 only, native OpenXR; its own tick - Settings > UI: F4 body >
  Toolbar in the headset > Where = Wrists > "Wrist status", off by default; the game is
  only read, nothing is changed). Small icons and counters come up beside the medallions
  when the back of a wrist is turned to your eyes: the left wrist shows what is ON you -
  the auras and buffs you have (a chip each under a green rim: Might, Holy Shield, Frozen
  Armor, Battle Orders, a potion, a shrine ...), the curses and ailments that hurt you
  first under a red one (Amplify Damage, Decrepify, Chilled, Poisoned ...) - and the right
  wrist what you COMMAND: your mercenary (a red 0 while it is dead) and how many skeletons,
  mages, golems, revived monsters, valkyrie, decoy, ravens, wolves, grizzly, oak sage,
  vines, shadows, sentries, traps, hydras and demons you have. Which wrist shows what, the
  panel's size, height over the wrist, place along the arm, how squarely the wrist must face
  you and its opacity are settings, live; the skill icons are the skill wheel's local icon
  cache (without it, initials). Read from the game's own pet lists and its own state check on
  the local server's hero, each layout behind its byte guard (another build: nothing shown).
  The idea, the pet lists' layout, the state check and the table of states are
  bearstonem/d2r-pcvr's (MIT, v0.3.18), audited again against this build (docs/wrist_status.md).
- **Buttons on a touch** (Controls > Buttons of the controllers > *the finger on a
  control*, VR first person F4 only; nothing bound by default): the two triggers, X
  Y A B and the two thumbsticks can do something when your finger ARRIVES on them
  (the capacitive touch a Touch controller, PS VR2 on SteamVR and an Index
  controller report), instead of or besides their press - once per touch, nothing
  repeated while the finger stays; not in a menu or with a panel of the mod's own
  up. Made for the game's run / walk switch (*Run / walk switch* in the list:
  a press or a touch of the button you like). `[direct] <control>_touch`.
- **Skill panel: the skills by the class's trees, and a RUN / WALK button** (Stereo >
  Native OpenXR, under the skill wheel; each its own tick, the categories on, the
  button off; VR first person F4 only; unticked = the panel as it was; idea after
  bearstonem/d2r-pcvr (MIT)):
  - *Skill editor: categories* - EDIT SKILLS -> a slot shows a strip over the
    skills: All, your class's three skill trees (named as the game names them, in
    your language) and General / Items, each with its count. Which skill is on
    which tree comes from the game's own tables, read once into the icon cache by
    `tools/skill_icons/prepare_skill_icons.py` - run it again after this update,
    an older cache has no trees and the editor keeps its one list.
  - *Skill panel: a RUN / WALK button* (off: put the command on a button of your
    own instead - *Run / walk switch* in Controls > Buttons of the controllers and
    in the headset's Left / Right pages, *D2R key: Run / walk switch* in BodyWalk's
    bindings) - a tile beside the first row of the tiles,
    a button in the footer of the wheel; the trigger on it presses the game's own
    run / walk command and the panel stays open; it shows which one the game is
    on. Nothing of the game's moving or casting is done by the plugin.
- **The crossbow's left hand, from d2r-pcvr** (bearstonem, MIT; VR first person
  F4 only, each its own tick under Weapon Adjust > Crossbow, unticked = as before;
  the shot and the bolt are not changed):
  - *Left grip lets go cleanly*: held while the left grip is (squeeze first and
    bring the hand, or the other way round); let go at once on a weapon swap, a
    model change or lost tracking - no jump of the hand onto the stock; a squeeze
    still held from the shoulder swap takes nothing; and the crossbow is never put
    into both hands while it waits for its grip.
  - *Left wrist follows the controller*: the hand keeps your controller's turn on
    the stock (from below, palm up, or from above), its palm's middle on the place.
  - *Take the grip right after a swap*: no shot needed after a swap from a shield set.
  - *Left palm under the drawn barrel*: under each crossbow's own barrel as the
    model has it (its bolt helper bone), at the front of the stock - 6 cm behind
    where the limbs meet it, 7 cm below the barrel (two fine adjustments around 0)
    - not on the shot line set by eye.
  - *The right hand holds it by its grip*: the crossbow sits in the right palm by
    its own grip (where the game's own hand holds it), not by the bone it hangs
    on - it looked held by the wrist.
  - *Left hand on the game's own fore-grip*: where the game's other hand holds the
    crossbow in its own two-handed hold, learned from the game's pose.
  - *The left hand closes on the stock*: there it takes the game's own support
    hand's turn and fingers (mirrored), the palm toward the stock.
  - *Shoot along the drawn barrel* (from bearstonem/d2r-pcvr): the bolt goes where
    the crossbow you see points, raised or rolled - no hand correction. Only the
    direction of the game's own attack is steered; its bolt, damage, ammunition and
    rate of fire are the game's. While the barrel is not read, the shot line sliders.
  - Debug: *Crossbow: draw the barrel as modelled* (a cyan line and a magenta ball).
- **Spells aimed by the drawn hand or staff** (Auto-target > "Aim spells by the
  drawn hand or staff", on; VR first person F4 only; unticked = as before). The
  line a spell goes along now comes from the hero as he is drawn, not from the
  controller turned by hand-set corrections: a staff, wand or orb aims along its
  own axis toward its head (with the weapon's weight on, along the shaft as the
  grip holds it); an empty hand along its fingers, or out of the palm when the
  fingers point up or down. A staff held upright aims with its hand. The game's
  own cast - the skill, mana, the missile - is unchanged; only its target point
  is steered, as before. With no fresh pose the old aim and its *aim correction*
  sliders stay. Debug > Aim rays > "Spell's ray" (`[debug] spell_aim_ray`):
  where the spell goes, live - green from the model, orange the old line - to
  the floor (a full ball) or 8 m out (a ring), as the crossbow's ray. The idea of aiming along the
  posed weapon's shaft is from d2r-pcvr (bearstonem, MIT).
  - *Both hands on a staff* (weight on): the spell goes along the staff between
    the hands, from the rear hand to the front one - no longer along the hand
    that took it first.
  - *How far out the spell's point goes* by what is held (Bow tab): a wand or
    orb 20 cells (`[bow] caster_range`), bare hands 5 (`[bow] hand_range`), a
    staff its own *Staff aim point* sliders, one hand / two. The game's own point
    was about 3 cells - steps of 20 degrees.


- **From d2r-pcvr 0.3.17** (bearstonem, MIT), written again here on our signatures,
  each with its own tick and in VR F4 only:
  - **The roof stays when you walk into a building** (World > "Keep the roof when you
    walk into a building", on). For its camera high above, the game fades out the roof
    of a building the hero walks into (Kurast Docks, the huts in town): from the eyes
    that showed the sky through the ceiling. Now its request to fade the roof out is
    answered with the roof kept. F1, F2 and F3 keep the game's cut-aways; nothing else
    that fades is touched.
  - **The underside of a kept roof, not the sky** (World > "Roofs: their underside, not the
    sky", on; from d2r-pcvr 0.3.18). The game draws a roof only from above. Now the
    materials of the roofs - a roof model's materials named "roof", no list by hand -
    are built double-sided when an area loads, so from under the roof its underside
    is drawn. It shows from the next area you go to.
  - **Hanging lanterns move once a stereo pair** (Stereo > "Hanging lanterns move once a
    pair", on). Where the right eye is drawn by a second pass of the game's draw (no
    replay, or the first seconds in a new area before the replay starts) the props the
    game swings - lanterns, chains, signs - were stepped again with the right eye's tiny
    time and twitched. They are stepped in the left eye's pass only now, and both eyes
    get that pose. With the replay drawing the right eye (the default) the game's draw
    runs once and nothing changes.
  - **A wounded mercenary is tinted red** (UI: F4 body > "Wounded mercenary tinted red", off
    until you tick it; under 50 % of its life, both adjustable). Drawn by our effect
    over the finished picture: what the game drew inside the merc's body takes the
    red, the ground and what stands in front of it do not. The merc and its life are
    only read; unlike d2r-pcvr's version nothing is set on the merc in the game. Needs
    the new D2R_DepthFog.fx.

## 0.167

- **A faster picture in the headset.** In native OpenXR the fog, the sky and the
  cave ceilings need the scene's depth. 0.166 bound it at every effect pass, and
  each binding made ReShade wait for the graphics card, twice a frame. Now the
  game's depth buffer is picked once (and again only when it goes away or the
  window or render size changes), copied for each eye and bound once. In the author's headset
  (native OpenXR, a 1920 window) the rate went from about 62 pairs a second to
  about 106. World > Fog > "Depth for the effects" (our own, picked once - the
  default; ReShade's own to compare). The `[render] own_depth=0` workaround that
  one player with an RTX 5090 used is no longer needed.
- **The full controller in VR F1, F2 and F3 without BodyWalk** (Stereo > Native
  OpenXR > "Play with the controllers in F1, F2, F3 without BodyWalk", on). In
  0.166 only the left stick's walk and the belt potions worked there. Now the
  plugin's own controller is the game's gamepad in those views too - the layout
  of first person without its panels (the skill panel, the settings panel): the
  triggers, the buttons, both sticks, the game's actions and key commands, through
  the game's own gamepad code, no driver. With BodyWalk running nothing changes:
  its gamepad is the gamepad whole. A real pad that answers keeps its buttons; the
  controllers are only added to it.
- **Settings from the fork d2r-pcvr** (bearstonem, MIT):
  - **Turning** (Controls, and the headset panel's Options page): smooth turning
    on or off, its speed (10 - 720 degrees a second) and the snap angle (15 - 180).
    The mode is a switch of its own, so changing it keeps both numbers.
  - **Depth for the effects, how it is set** (World > Fog): "in each pass as it is
    bound" (as before) or "once a frame where the game makes it", which every
    pass - fog, ambient occlusion, particles, grass - reads alike; or off. The
    default is as before.
  - **Controllers:** the Steam Frame's own layout (on) and, for the Valve Index,
    the grip as how hard you squeeze (off).
  - **Shield Smite** is pressed 180 ms on a slot of the left trigger's row (65
    before): the game's pad code needs about 50 ms to prepare that row, and a short
    press could end between two of its polls and the bash cast nothing.
  - **Pick up / interact: one thing per press** (Input, first person, on): a press
    acts on what is under it then and nothing else, so a chest opened by a press
    does not also give you its loot.
  - **Vibration:** a channel of its own for each hand and each pulse stopped on time
    (both on, under "Controller vibration").
  - **Menus placed only when the headset is tracked** (on): until it says so they
    follow your gaze; and **menus and the mouse follow the VR render size** (on):
    the game's interface is laid out over the whole picture and its mouse reaches
    all of it - no menu edge lost, the main menu's bottom row can be clicked when
    the window and the picture differ in size.
- **The shield on the forearm** (Weapon Adjust > Shield (first person), on). The
  shield no longer hangs on the hand; it is strapped to the left forearm as the
  rig has it, with six sliders (move along X, Y, Z; turn about X, Y, Z). And **the
  forearm turns with the wrist** (Weapon Adjust, on): when you roll a controller the
  forearm turns with it - a little at the elbow, all of it at the wrist - instead
  of the hand screwing round on a still arm; a slider sets the forearm's share.
- **Shield bash: its own speed and start distance** (Weapon Adjust > Shield bash
  casts Smite): the least speed (0.8 m/s) and how far the shield moves to start a
  bash are numbers of the bash's own, apart from hit by touch's. And
  **Draw what casts skills** (Debug, off) draws the shield's capsule, the speed
  marks and the trail in the headset and logs why a bash did or did not count.
- **The frame cap belongs to VR.** Flat mode keeps your own "Framerate Cap" of the
  game; the headset's rate no longer locks it. VR's cap is worked out from the 3D
  choice (native OpenXR 0 - the headset paces the game; eyes by turns twice the
  headset's rate; the other choices the rate itself), and Home shows what is
  written and why. Your own cap is kept before VR writes its own and put back when
  you switch to Flat.
- **The settings that come with the mod are the author's again**: turning is smooth
  at 180 degrees a second, the fog starts nearer (at 30, full at 200), the VR render
  size is 1920, and the bow's release-to-arrow log is off.
  - **Updating:** a player who has not changed d2r_vr.ini gets all of this at once.
    If you have, Setup asks whether to keep your settings: "Yes" keeps your file and
    adds only the settings that are new in this version; "No - take this version's
    default settings" replaces your changes and keeps the old file as
    d2r_vr.ini.before-0.167.0.
- **The string at the fingers with the relaxed hand off, too.** With "The hand that takes the string: relaxed" unticked, the string ran to the controller's grip point, the middle
  of the palm, so it met the base of the hand. Now it runs to the fingers' first joints there as well - those of the fingers as the game animates them; with the tick on nothing
  changes. The log says which bones it is made of.
- **The quiver: pick the arrow of the next shot** (Weapon Adjust > Bow, "Quiver", on; a bow). With the string drawn a button of the string hand picks it (B and A;
  `quiver_next` and `quiver_prev` in `[direct]` change them), or an energy orb along the bow (below): Magic, Fire, Cold, Exploding, Ice, Guided, Freezing or Immolation
  Arrow, Multiple Shot, Strafe - **only the ones the hero has learned** (points or items) - and, first, what the slot held before (the plain attack). None learned: a short
  buzz and nothing else. It is the game's own skill setter on the slot the shot presses, the same as picking the skill in the panel; the shot is the game's own, as ever. The
  arrow glows in the skill's colour and the controller ticks at each change. **The quiver behind the shoulder is gone** (a free hand reached behind a shoulder, trigger for the
  next, A / X for the previous; the "Quiver: reach behind the shoulder" box and `quiver_reach`): not wanted, and the shoulders are the weapon swap's. The crossbow has no quiver now. The idea is the fork d2r-pcvr's quiver button (bearstonem, MIT, from aSuperGod);
  there the shot calls the skill directly, here the game's own attack does.
- **Fire, frost and arcane light on the arrow** (Weapon Adjust > Bow, "Arrow effects", on; a bow with the quiver). From the moment an arrow skill is chosen - by an orb, a button or the
  game's own slot - the arrow in the bow, nocked at rest and through the draw, burns, freezes or crackles by it (the plain shot has none): flames and rising embers for Fire, Exploding and Immolation Arrow; frost, ice crystals, glints and a falling mist for Cold, Ice and Freezing Arrow; a
  violet glow with sparks circling the shaft for Magic Arrow. Light the effect draws in the picture (real 3D with parallax, hidden by a hand or a sleeve in front of it; nothing of the
  game's is created), a few hundredths of a millisecond per eye on a fast card (measured). Guided Arrow, Multiple Shot and Strafe keep the small coloured glow;
  "Arrow effects" unticked, every skill does. Size and brightness sliders. Needs the new D2R_DepthFog.fx. The idea is the fork d2r-pcvr's quiver preview (bearstonem, MIT, v0.3.17),
  which makes the game's own missile on the string; this draws our own light instead.
- **No mana for the chosen arrow: the plain arrow** (Weapon Adjust > Bow, "Quiver: no mana for the chosen arrow - shoot the plain arrow", on). With an arrow skill chosen and too little mana
  to pay it the game refuses the release ("not enough mana", nothing shot); now the release is the game's plain attack, and the skill stays chosen, so with the mana back the next release is
  the skill again. Whether the hero can pay is the game's own arithmetic on the game's own numbers (the skill's row in Skills.txt and its level against the hero's mana), not a guess. Unticked:
  the game's refusal, as it was.
- **The arrow's effect goes out when the mana is short** (Weapon Adjust > Bow, "Arrow effects: out while the mana is short for the chosen arrow", on). With an arrow skill chosen that the hero
  cannot pay - by the game's own numbers, the same as the plain-arrow release's - the arrow looks plain (the fire, frost or arcane light and the small glow go out, eased) and lights again when
  the mana is back; at rest as well as while you pull. Unticked: the effect stays whatever the mana.
- **The white orb is always there.** The orb of the plain attack was missing when the game came up with an arrow already chosen on the attack button (the quiver had never seen the plain
  attack there); it is the first orb whenever the game offers the plain attack to bind. And the log now says, at every release with an arrow skill chosen, which skill is on the A slot
  and how much mana the hero has, and when the A slot's skill changes without the quiver asking - so a plain shot where a skill was chosen can be told from the plugin's doing: the plugin
  only presses the game's own attack and never picks the plain attack by itself.
- **Energy orbs along the bow** (Weapon Adjust > Bow, "Quiver: energy orbs", on). A row of glowing orbs hangs along the bow's stave - one for the plain shot, one for every bow
  skill you have learned, each in its skill's colour; the skill of the next shot is the bigger, brighter one. Pull the trigger of your free hand at an orb and that skill is the next
  shot's - the game's own skill setter, the same as picking it in the skill panel. At an orb the trigger is the orb's (no shot, no draw; the grip does nothing there) and the string
  is not taken there; anywhere else the trigger and the draw are as ever. A trigger that took an orb stays the orb's until you let go. "Orbs: pick with the trigger" unticked: the
  grip picks, as the orbs first did.
  The orbs sit on the bow's own bones (along the limb that points up) and follow it; they never go: at rest, while the string is drawn, at the release, in a menu (the skill that is loaded marked; no orb is taken then, only with the string at rest). The orb your hand is at grows, brightens and is not
  hidden by the hand; the grab radius is bigger than the orb. Ten sliders under "Quiver: energy orbs" set the size, the grab radius, the start on the stave, the spacing, the
  shift of the row and its turn about three axes (degrees, pivoting on its first orb, so the row can be tilted off the stave; 0 = along the stave). Needs the new D2R_DepthFog.fx.
- **Thanks to bearstonem** again: the turn settings, the depth at its source, the
  Steam Frame's layout and the Index grip, the Smite press, the one-press interact,
  the vibration channels, the menus waiting for the headset, the menus and the mouse
  on the VR render size, the shield on the forearm, our own depth bound once and the
  quiver follow what the fork [d2r-pcvr](https://github.com/bearstonem/d2r-pcvr) (MIT)
  found in the game.

## 0.166

- **The new features are on by default.** 0.165 shipped with the old default
  settings, so everything it brought - weapon weight, hit by touch, the bow
  drawn with both hands, the life and mana on your wrists, the belt potions,
  native OpenXR, controls without BodyWalk - stayed off until you ticked it in
  D2R VR Settings. The d2r_vr.ini that 0.166 comes with is the author's own
  tuned configuration, and these are on in it:
  - **In the headset:** native OpenXR (F1 and F3 in real 3D), controls without
    BodyWalk, the laser on menus with the item tooltips at once, the skill panel
    in the tiles' look and the settings panel in the headset, controller
    vibration, the VR render size 2048, brighter caves ("Light in caves") and
    "Any fire lights the ceiling"; the lighting fix, now in flat mode too.
  - **Weapons:** weapon weight; hit by touch (the blade must move at least 6 m/s
    and 15 cm to start a stroke), the shield bash that casts Smite; the bow drawn
    with both hands (the string is taken with the trigger or the grip), arrows
    along the hand, the game's own bow following your hand and lying along your
    hands, the hand on the string; the weapon swap over the shoulder.
  - **Life and mana, potions:** the wrist medallions, the red heartbeat at low
    life (with vibration), the plates of ordinary monsters hidden, the belt
    potions as the game's own models that you take in the hand and drink.
  - **Experimental, and on as well:** Quick strike, Quick release (the bow's
    arrow made earlier in the attack), Quick throw (all three below) and hiding
    the game's own flying potion. Untick them in D2R VR Settings (Weapon Adjust >
    Melee / Bow / Throws) if you want the game's own timing back. Direct hit
    stays off.
  - Some logging for support is on too (the bow's release-to-arrow times, the
    list of the game's compute shaders).
  - **Updating from 0.165:** a player who has not changed d2r_vr.ini gets all of
    this at once. If you have changed it, Setup asks whether to keep your
    settings: "No - take this version's default settings" gives you the above and
    replaces your changes; "Yes" keeps your file and adds only the settings that
    are new in this version.
- **Quick strike** (Weapon Adjust > Melee: hit by touch, experimental, on). The
  game lands a melee blow part-way through the attack animation (a Paladin's
  sword: frame 7, 0.28 s in; the author measured 0.32 - 0.34 s from the touch to
  the hit). This moves that moment to the start (frame 1, a slider) inside the
  same attack: the blow lands about a quarter of a second sooner. The animation's length and the attack rate stay,
  so the next attack cannot start earlier. The melee rows of the hero's class
  (and the Paladin's Smite); never the bow, throws, spells or kicks. Offline
  only, first person only; put back exactly when switched off.
- **Quick throw** (Weapon Adjust > Throws, experimental, on). The game makes the
  missile of a throw part-way through the throw animation (an Amazon's: frame 9
  of 16, about 0.36 s in). This moves that moment to the start (frame 1, a
  slider) inside the same throw: the missile is made about 0.3 s sooner; the
  animation and the attack rate stay. Javelins, throwing knives and axes;
  throwing potions keep the game's timing ("Quick throw: throwing potions too",
  off), because a potion's explosion has to come about when your potion lands.
  Offline only; put back exactly when switched off.
- **Auto-target is turned off in first person (F4) only.** The options that
  take the game's auto-target away from spells, arrows and throws (Auto-target
  tab, Weapon Adjust > Attack along the hand) act in F4; in F1, F2, F3 and flat
  mode the game's own auto-target works as usual.
- **Attack direction in the views from above and on the floor.** In VR F1 and F3
  the hero hits and casts where he faces: your hand no longer turns an attack
  there. In F2 and F4 it goes where you look, as before; flat play is as it was.
- **F1, F2 and F3 without BodyWalk: walk and drink belt potions** (Stereo >
  Native OpenXR, with Controls without BodyWalk, on). In the headset's views from
  above, from behind and on your floor, the controller's left stick walks the hero
  ("Walk with the left stick in F1, F2, F3 too"), and with the left trigger held a
  flick of a thumbstick drinks a belt potion - left = 1, up = 2, right = 3, down =
  4 ("Belt potions in F1, F2, F3"). One flick, one potion; the stick must come back
  to the middle first. Nothing else of the new controls works there (attacks,
  buttons, gestures and panels are first person only). With BodyWalk running
  nothing changes.
- **Flat mode keeps your own window.** The settings that come with the mod are
  made for the headset (native OpenXR, a square window, the render size 2048); a
  player on the monitor ("How you play": Flat) no longer gets them. Flat mode
  starts no headset session, makes no square window and sizes nothing: the game
  uses the window and resolution you set in its own Options. Your own window (size
  and window mode) is remembered before a square one is first made, and put back
  when you switch to Flat, at START and at the game's start. In VR, native OpenXR
  and FlatVR alike, the square window stays as it was.
- **The game's lighting fix works in flat mode too** (Render > "... in flat mode
  too", on). The game finds each light tile's depth range with a shader that is
  right at 16:10 only: in the headset 0.165 already replaced it, now the flat
  window gets the same - on a 16:9 monitor a little, in a square window in full.
  The log tells the size the game draws at and whether ours is bound.
- **The game's own flying potion** (hidden while yours flies, experimental, on)
  is now taken out with the game's own switch for its effect, not only moved
  under the ground. Only what is drawn changes: the missile, its damage, its
  stack and its explosion are the game's.
- **The shipped BodyWalk profile carries no tracker serial.** In 0.165.0 the
  profile's presets held the author's tracker serial number; it is blanked, and
  the release scripts now check the profile for serial numbers, MAC addresses and
  user folders at any depth.
- **Known:** without BodyWalk, VR F1, F2 and F3 get only the left stick's walk and
  the belt potions from the controllers; for the full controller there BodyWalk
  has to be running. A fix is in progress for the next update.

## 0.165

The big step of this version is first person (F4) on **native OpenXR**: the
plugin can read your controllers itself, your blade can pick the target,
weapons have weight, you throw with your hand and draw a bow with both. Every
new option for your hands and for the game's rules works **in VR first person
(F4) only** - F1, F2, F3 and the flat modes play as before - and is **off until
you tick it** in D2R VR Settings, unless it says "on". Options marked
*prototype* are early; *experimental* ones change how the game works inside.

- **Controls without BodyWalk** (Stereo > Native OpenXR, off, prototype). The
  plugin reads both controllers itself and gives the game its gamepad, its
  actions and its key commands, so native OpenXR needs no BodyWalk for the
  controls. BodyWalk can run on for FlatVR, and its walking by the body (steps
  in place, an arm swing, a lean) still walks the hero, mixed into the
  controller's left stick ("BodyWalk's walking still walks the hero", on). The
  layout - the right trigger attacks, the right A picks up and opens, the face
  buttons and the left trigger are the game's skill buttons, the grips belong
  to the belt and the weapon - is a table in `[direct]` of d2r_vr.ini, and every
  control can be rebound. In menus the controllers are the game's own gamepad
  layout. A long press of a stick click (half a second): the right one asks for
  the skill panel, the left one opens the inventory; a quick click of the left
  stick shows and hides the map. The game no longer shows "PLEASE RECONNECT
  CONTROLLER" after a long frame, and a trigger or button still held when the
  headset's focus returns is not a press. In this mode START on Home launches
  the game without starting BodyWalk. F4 only: in F1 - F3 BodyWalk's controls
  are the controls.
- **Hit by touch** (Weapon Adjust > Melee: hit by touch, off). In first person
  the blade you swing through a monster's body picks the target and the moment
  of the game's own attack: the attack button is pressed on the contact and the
  monster you touched is its target. The game's animation, reach, hit rolls and
  attack speed stay the game's. A blade held still or waved slowly does
  nothing (it must move at least 0.8 m/s - a slider), a monster is hit once per
  swing, allies and monsters behind a wall are left alone. The blade is built
  from the weapon as it is drawn - a staff's from butt to head, a dagger's the
  right way, a blade in each hand for two weapons - and its length, thickness
  and direction can be tuned live (Debug tab); "Draw the capsules of Hit by
  touch" shows what is tested, and the blade turns green while a contact would
  count.
  - **Thrown weapons too** (on with it): a javelin, a throwing knife or a
    throwing axe swung through a monster at point blank is the game's own Throw
    at it. The throw by gesture keeps working and never fires together with the
    touch; potions are never swung. A javelin's blade runs from the hand to the
    spearhead (measured on screenshots); the knife's, the axe's and the spear's
    blades are estimates - tune them on the Debug tab.
  - **Shield bash casts Smite** (off): with Smite on one of the pad's skill
    slots and a shield on your left arm, a hard bash through a monster casts one
    Smite at it - the game's own cast.
  - **Direct hit** (experimental, off, offline only): the touch calls the game's
    basic attack itself instead of pressing its button - no animation, no
    walk-up, no attack-rate wait. For comparing with the normal way.
- **Weapons have weight** (Weapon Weight tab, off). A weapon you hold alone is
  heavy - half its real mass to begin with, a slider from none to three times
  that: it lags behind a hard swing and, with "Gravity feel" (on), sags a few
  degrees when held out - a two-hander in one hand sinks a lot, two hands hold
  it much better. A hand holds the weapon while its grip is squeezed, where the
  grip closed on the shaft; let one grip go and the other keeps it; pass the
  weapon from hand to hand; on a long shaft the second hand slides along it.
  Let go of both and the weapon falls to the ground and tips over - and, by
  default, goes to your back after 0.6 s, where you take it again with a hand
  behind either shoulder (with Controller vibration on, a pulse tells you are
  on it) or call it back with a grip. A hand that takes a weapon sits on the
  shaft like the game's own grip, with live correction sliders for each hand,
  and its fingers and thumb take the game's own pose for a hand holding that
  weapon (on). Hit by touch follows the weapon: a weapon no hand holds strikes
  nothing.
- **Throwing** (Weapon Adjust > Throws). A javelin or a throwing weapon in your
  right hand is thrown by a throwing motion: **by the right grip** - with
  Controls without BodyWalk, on: the grip is the weapon in your hand, swing and
  let go at the end of the swing - or **by the right trigger** (off). The throw
  is the game's own attack, aimed along the way your hand was going, and the hero
  throws with the game's Throw skill by himself, no skill slot needed. A gentle
  auto-aim (a cone of 15 degrees round the line of your hand, a slider) takes a
  hostile monster in it; nothing in it, and the throw goes exactly where you
  threw. Throwing potions use the same gestures and land where a real throw of
  your hand's speed would, over the real ground ("how far", 800 % of a real
  throw, never farther than the 48 cells the game accepts). With Weapon Weight on,
  the model of a javelin or a knife you threw is gone the moment the game takes
  the throw and the hand stays empty while the game's throw plays; a thrown
  potion's model flies all the way to where it lands and breaks there (on).
  - **Throwing potions: our potion only** (experimental, off): one tick makes
    the potion of the weight model the only one you see. The game's own flying
    potion is not drawn (only what is drawn: its missile, damage, stack and
    explosion are the game's), and the game's explosion happens where and when
    your potion lands. The hide of the game's potion is not proven in the game
    yet; each of the three things also has a tick of its own.
- **The bow** (Weapon Adjust > Attack along the hand > Bow, off). Draw the
  string with both hands: the free hand's trigger (or its grip - a setting) at
  the bow's string, pull back along the line to the bow and let go. The game's
  own attack - or the pad button of a skill you pick (Magic, Fire, Cold, Ice,
  Exploding, Immolation, Freezing, Guided Arrow, Multiple Shot, Strafe) - is
  pressed once and the arrow goes along your draw. The game's animation, attack
  rate, mana and arrows are unchanged; the length of the pull adds nothing. A
  trigger pressed away from the string shoots nothing ("a press away from the
  string shoots nothing", on). The grab zone round the string and the least pull
  that shoots are sliders.
  - **The game's own bow follows your hand** (off): the bow's string, limbs and
    arrow - of any of the 15 bow models - follow the drawing hand and snap back
    at the release; a pull too short to shoot lets the string go back softly.
    The arrow passes the bow hand at a point you set and is kept clear of the
    hand and the forearm; the bow can lie along the line between your hands, as
    a real bow does. Another option makes the hand on the string hook its
    fingers on it, in the game's own draw pose (the Amazon's right hand), with
    the string - and the arrow's line - held at the first joints of the hooked
    fingers where the game's draw animation has them; sliders set the curl, the
    thumb and the string's place.
  - **Quick release** (experimental, off): the game makes a bow's arrow part-way
    through its attack animation, about 0.3 s after the release. This option
    moves that moment earlier (to frame 2) inside the same attack: the animation
    and the attack rate stay, the arrow, its damage and its mana come about 0.2 s
    sooner, and a hit on you in those first 0.2 s no longer cancels the shot.
    Offline only, with a bow in hand; put back exactly when switched off.
- **A skill panel in the headset** (Stereo > Native OpenXR, off, prototype). The
  controller's skill slots in front of you, as a wheel or as tiles made like the
  game's own controller skill dialog (two rows of six plates). Point with the
  laser and pull the trigger, and from then on that trigger casts the slot - the
  game's own pad button. "EDIT SKILLS" puts any skill you have into a slot
  through the game's own setter. **Hold the right stick click for half a second**
  to open it (a short click is still the weapon swap), hold it again to close it;
  without Controls without BodyWalk, hold the left grip and click the right
  stick. The icons come from a cache made out of your own installed game;
  without it you see names.
- **Settings in the headset** (UI: F4 body > Menus, off, prototype): both
  grips squeezed for a moment and a stick click open a panel with the picture's
  distance and width, brightness, your height, the laser, the game's view F1 -
  F4, the VR render size and the body measurement. With the skill panel's tiles
  these pages are the window's second tab, **Settings**, beside **Skills**: the
  same hold of the right stick click opens it on the tab you used last, and the
  window flips along Skills, then the Settings pages View, Options, Video and
  Body by a flick of a thumbstick, a tap of a grip (left back, right on) or the
  arrow at its edge. Apply writes only what you changed into d2r_vr.ini; nothing
  in the panel sends a click to the game.
- **Life and mana on your wrists** (UI: F4 body > Toolbar in the headset > Where
  > Wrists, off). Two balls like medallions on the back of the wrists - a glass
  dome on a metal base (gold, bronze or silver, with a patina you set), with
  liquid that rises and falls with your numbers, drawn with the game's depth so
  that a hand or a monster in front hides them - or the game's own life and mana
  globes cut out of its toolbar. Position, rotation and size per wrist, a depth
  offset for each hero class, which way the liquid fills, a soft heartbeat at low
  life. It only reads your life and mana. Needs the D2R_DepthFog.fx that comes
  with this version (Setup puts it in).
- **Low life: a red heartbeat vignette** (UI: F4 body, off). While your life is
  under a threshold (30 %) the edges of the view tint red and beat like a heart,
  faster and redder as your life falls; a gentle mode; the beat can be felt in
  the controllers too. A colour over the edges only: nothing is scaled, moved or
  shaken. In the headset's settings panel (Life and Look pages) nothing shows or
  buzzes until you press **Preview 5 s**, which plays the vignette and the beat
  for five seconds with the rows as they stand. On a PlayStation VR2 (SteamVR) the
  gentle beat is lifted to what its controllers show (`[openxr] haptics_motor`).
- **Hide the plates of ordinary monsters** (UI: F4 body, off, prototype):
  champions, uniques, bosses, their minions and NPCs keep theirs. Presentation
  only. And **Toolbar cut** sliders (UI: F4 body > In the game's picture) make
  the emptied strip taller, for bits of the toolbar's statues that stay in the
  picture.
- **F1 and F3 in real 3D on native OpenXR** (Stereo > Native OpenXR, on). The
  game on your floor is a diorama in your room that you walk round and lean over,
  on the headset's own floor; the view from above is a window onto the game that
  you lean to see round things. The game's own mouse pointer is hung on the
  ground where its mouse points (on). Menus and loading stay the flat picture.
  Untick it for the flat picture as before.
- **VR render size is a slider** (Home > In the headset): any size from 1024 to
  4096 pixels a side while the game's window keeps its own size - no more dragging
  the window square. Its left end is the window's size; a tick box takes your
  headset's recommended size instead. The game is asked once, after you stop
  dragging. Older settings keep working.
- **Eyes in one place get a gap** (`[openxr] ipd_fallback_mm`, 64). A runtime that
  reports both eyes at the same point (no stereo, a double image) now gets a 64 mm
  gap between them. 0 = off.
- **Lights no longer vanish in rectangles at a square or wide window** (Render
  > "Fix the game's lighting at a square or wide window", on). The game finds each
  light tile's depth range with a shader that is right at 16:10 only; ours does
  it right at any size (at 16:10 it gives the game's own numbers).
- **Attacks never walk the hero in F4** (Weapon Adjust, on). Every attack the
  plugin presses - the trigger, a swing by touch, a throw, a bow's shot - is
  pressed with the game's own Stand Still, so with nothing under the point it is
  a swing or a shot in place; a click on bare ground gets it too. Skills that
  move the hero (Teleport, Charge, Leap, Whirlwind...) and pick-ups are left
  alone.
  - **No stray mouse clicks, no stray walks** (on): in the world, with no panel
    open, the game gets no mouse button the plugin did not send, and a walk or
    run to a point out of a click on bare ground is dropped - the hero no longer
    runs forward in the middle of a bow shot. The log names the origin of each.
  - **A shot along the hand never sends the hero after a monster** (on). Before
    every pad cast the game looks for a target near the aim and, finding one,
    takes Stand Still off the cast - so the hero ran up to the monster instead of
    shooting. That first look now finds no target for a shot along the hand.
  - "An attack never runs the hero off" (off) is a safety net for the rest.
- **Smaller things for your hands** (all off, F4):
  - **Weapon sets over the shoulder**: reach a hand behind either shoulder and
    press its grip, and the game's own "Swap weapons" is pressed.
  - **Height calibration: Measure my height and arm span** (Body, or
    "Calibrate body" on the headset panel's Body page; prototype): stand upright
    with your arms out level at shoulder height (a T-pose), let go of both
    triggers, then squeeze both and hold still for 1.2 seconds - a panel in the
    headset leads you, and the right B cancels. It saves your eye height and
    your arm span: the eye height sets the world's scale, the span fits the
    hero's arms (the hands stay 1:1 with the controllers). "Use the measured
    height and arm span" switches it on and off, "Forget the measurement" clears
    it. Needs the headset's floor (a room set up) and first person (F4).
  - **Controller vibration**: a pulse when a blow of yours lands, a belt potion
    is taken, the laser clicks on a menu or you pick something up.
  - **Item tooltips at once under the laser**: the game's own tooltip and its
    comparison with what you wear, with no wait and no Shift.
  - **Gesture runes in the headset** (prototype): draws the runes BodyWalk scores
    when you draw a shape in the air, with your hand's trail. It needs a BodyWalk
    that sends them - not out yet - so for now nothing shows.
  - The hand with a shield on it closes with the grip (on).
- **Fixes.** With a bow or a javelin the aim along the hand put the point 60
  cells out, farther than the game accepts: a shot along north, south, east or
  west - and anywhere within 34 degrees of them - was thrown away. It is 40
  cells now. A hand with a belt potion in it no longer takes the staff, spear or
  two-handed sword. A native OpenXR start that found no headset is tried again
  every 10 seconds. Settings always opens on Home, which has a large START
  button now. A bad overlay can no longer black out a frame: it is left out and
  the log names it. Setup accepts both ZIPs d2rloader.net lists for D2RLoader
  1.3.1.
- **Thanks to bearstonem** again: reading the controllers directly, the skill
  wheel, the weapon swap over the shoulder, the shield's Smite, the item tooltips
  at once, the controller vibration, hiding the plates of ordinary monsters, the
  T-pose measurement, the bow's arrow skills and its bones follow what the fork
  [d2r-pcvr](https://github.com/bearstonem/d2r-pcvr) (MIT) found in the game.
- **For support** (Debug tab, all off): logs of what the game does with each
  attack of ours (`shot_trace`), of the long frames and what the plugin spent in
  them (`frame_trace`), and of where the time goes between a bow's release and
  its arrow; and the plugin's log written from a thread of its own (`log_async`).
  Send them in with a stutter or a shot that ran the hero off.
- **For developers: the source does not build as it is yet.** The rune drawing
  uses the VrRunes section of BodyWalk's Game Link header, which is not in the
  released BodyWalk SDK yet. Until it is, build against a header that has it
  (`-DBODYWALK_SDK_INCLUDE=<folder with bodywalk/game_link.h>`); the README and
  docs/KNOWN_ISSUES.md (issue 23) say how. It will be fixed in a following
  release.

## 0.164

- **Spells fly along your hand, no auto-target.** In first person a spell
  that flies - Fire Bolt, Charged Bolt, Bone Spear, Frozen Orb... - goes
  where your hand points, as every attack does; the game's auto-target and
  aim assist are off for that cast, so it no longer turns to a monster.
  Spells placed on the ground (Blizzard, Fissure, Meteor), summons, curses
  and auras keep the game's targeting. A new tab, **Auto-target**: "Disable
  auto-target for spells" (on), and a tick per spell that keeps the game's
  auto-target for that one - for those that seek their target themselves
  (Guided Arrow is ticked).
- **Arrows and throws along the hand** (Weapon Adjust > Attack along the
  hand, both off): "Arrows along the hand, no auto-target" for bows and
  crossbows, "Throws along the hand, no auto-target" for javelins and
  throwing weapons.
- **Menus as a panel, the world stays in 3D** (UI: F4 body > Menus, on). In
  first person with native OpenXR, the inventory, the stash, a trader, the
  skills or the game menu hang in front of you as a panel of their own, and
  the world stays in stereo around you. On FlatVR it needs BodyWalk 1.80
  (Setup brings it; with an older one the menus stay flat, as before).
- **Laser pointer on menus and panels** (native OpenXR, prototype, off):
  point a controller at the menu panel and it is the mouse.
- **Belt potions as the game's own models** (UI: F4 body > Belt potions,
  off): the belt's bottom row hangs on the hero's hips, lit and shaded by the
  game; "take them in the hand and drink" brings one to your mouth to drink it.
- **Allies' portraits** can be moved (UI: F4 body > Allies' portraits), and a
  monster's name plate is read over the monster itself.
- **No more grey haze in the picture's corners** outdoors: the game's own
  depth fog, made for its camera from above, is set to 0
  (World > "The game's own depth fog" brings it back).
- Fixes: the weapon set (I / II) is told right after a swap to an empty set;
  our arms and hidden head only on our own standing body, never on other
  players or our corpse; DLSS gets the stereo-fixed motion vectors at 4K's
  DLSS Balanced and up as well.
- **Thanks to bearstonem**: the spells along the hand, the menus as a panel and
  the laser pointer on menus follow what the fork
  [d2r-pcvr](https://github.com/bearstonem/d2r-pcvr) (MIT) found in the game.
- **No more crash in the Act 3 jungle with a far render distance.** With
  many room rings and models drawn far out, the game's renderer ran out of
  its 12 MB of memory in Spider Forest and the jungle round it, and the game
  closed. D2R VR now gives the game's renderer and entity memory the room
  that `[render] render_pool_mb` (64) and `entity_pool_mb` (280) in
  d2r_vr.ini ask for - those two settings did nothing before. It is done
  once at start, through the game's own allocator; the log says how big the
  pools are ("memory pools: renderer 12 -> 64 MB, entity 70 -> 280 MB").
- **No more pale veil with a straight edge in Lut Gholein.** The game keeps a
  copy of its depth for its fog, height fog, ambient occlusion, reflections and
  water, measured for its camera from above: 550 to 1060 units away. From our
  camera everything is nearer, so all of it read as one flat wall 550 units
  off, and the game's height fog drew a veil over the town that ended in a
  straight line across the picture. D2R VR now gives those effects the depth
  from our camera (D2R VR Settings > World > Fog: "The game's effects measure depth
  from our camera", on; `[render] depth_fix`, `depth_range`). Untick it for
  the old picture.
- **Brighter caves and dungeons** - D2R VR Settings > Ceiling > Light in
  caves (`[cave_light]`, off by default). Underground the game has no sun:
  only the hero's circle of light, the torches, and a light that fills the
  place inside that circle. On a headset whose screen loses the darkest
  shades (an LCD, such as Meta Quest) caves were black where an OLED (PS VR2)
  showed them. The game's own light is turned up, before it makes its colours,
  so they keep their strength - not a lifted black level:
  - "Hero's light circle": how far his light reaches, up to 10 times the game's;
  - "Hero's light strength": how bright it is;
  - "Fill light": the light inside the circle, times the dungeon's own, and
    "at least" for the darkest ones (the Act 2 tombs).
  Drawing only: the light radius and everything the game plays by stay.
- **"Any fire lights the ceiling": the light over the fire, not behind it.**
  A flame has no depth, so its light was put on the wall behind it. The new
  slider "Fire light nearer to you" (Ceiling > Cave ceiling,
  `[ceiling] fire_nearer`) brings it nearer, along your line of sight.

## 0.163

- **No more attacks on head turns and while walking.** BodyWalk's strike
  gestures measured the hand's speed against the head, so a quick head turn
  or a step swung still hands. BodyWalk 1.79 measures the hands themselves.
  D2R VR now needs BodyWalk 1.79: Setup puts BodyWalk Portable 1.79 beside an
  older one.
- **Item labels on their items** in first person (F4, native too) - D2R VR
  Settings > UI: F4 body > Item labels on the ground:
  - "at their items, %": each label at its own item's depth in stereo
    (100 = exactly; the game draws them on the same spot in both eyes, far off);
  - "size far away": nearer labels larger, farther ones smaller;
  - "stereo depth on top": all of them nearer or farther.
- **Names over monsters**: their opacity works now, and they have a size
  (UI: F4 body > Names over monsters).
- **The game interface size** slider is on UI: F4 body now: with the square
  game window, lower it until the inventory and the stash fit.
- **Native OpenXR**: an open panel (inventory, trade, stash) moves the flat
  picture out to the panel distance, and back when it closes.
- **The map in your hand**: with the game's map in the middle (full screen)
  the orb stayed empty - D2R VR now puts it on the right at start.
- **Sky and fog in flat mode** are back with the game's Resolution Scale above
  100.
- **The square game window** no longer unticks itself when the game's
  Settings.json has no window size in it, and the log says why a window is not
  made square.
- For support: the log names every press that makes the hero act and where it
  came from ([debug] input_log).

## 0.162

- **A square window bigger than your monitor, up to 4000x4000** (D2R VR
  Settings > Stereo > Native OpenXR > Square window). Make a virtual monitor
  that big in BodyWalk (Virtual Monitor) - no need to make it your main
  monitor, so your desktop icons stay put. When you enter a game, D2R VR
  moves the game's window onto the biggest monitor and grows it to your size
  a few seconds after the hero appears. The menus stay at your monitor's size:
  D2R itself closes when its window is very tall while it builds a screen
  (its title screen, the character screen).
- **The game always starts at a size it can take**: as tall as your main
  monitor holds, 2400 at most.
- **The Low preset has cave ceilings too** - players on Low had none.
- When ReShade64.dll does not load (Windows error 1114, a broken or second
  copy of ReShade), the mod's log names every ReShade copy it finds in the
  game - for the logs you send us.

## 0.161

- **No more fog flicker in the left eye.** With ReShade's Generic Depth on
  and a big square window, ReShade sometimes swapped the scene's depth for
  the game's shadow map when you turned your head, and the fog and the sky in
  the left eye flashed as if seen from above. D2R VR's fog, sky and ceiling
  now read the scene's depth through a channel of their own, which nothing
  else can take over. ReShade's own depth stays for FlatVR's "3D from the
  depth". Update the mod and its shader together - the installer does.
- **The game's window no longer goes past your monitor.** A window taller
  than about 2400 makes D2R itself close at the title screen, so the square
  window (Stereo > Native OpenXR) is now fitted to your monitor: on a 4K
  screen about 2069x2069. For a bigger square, use a bigger or a virtual
  monitor (for example BodyWalk's Virtual Monitor).
- **No more crash at the title screen from a too tall window.** A windowed
  size taller than 2400 in the game's Settings.json (say 3000x3000, even
  set read-only) is cut to 2400 when the game starts, and the read-only flag
  is taken off - D2R itself closes at its title screen above about 2400.
  After such crashes native OpenXR may have been switched off by the start
  guard: switch it on again in D2R VR Settings (3D in the headset).

## 0.160

- **The fog, the sky and the ceiling always get the scene's own depth.**
  D2R VR now hands ReShade the game's depth itself, so ReShade's guess no
  longer matters. With a square window ReShade had taken the game's shadow
  map instead: the fog and the sky were laid as if seen from above.
- **Square game window up to 2400x2400** (D2R VR Settings > Stereo > Native
  OpenXR > Square window: size). The 2047 limit of 0.159 is gone. Taller
  windows are not possible: D2R itself closes at the title screen with a
  window taller than about 2400 - so for "3000x3000" take 2400x2400.
- **The square window stays square from the second start on.** The game
  wrote the size Windows had cut its window to back into its own settings
  (2400x2137 for 2400x2400), and the next start had black bars again. D2R VR
  now keeps the window at the size you set while native OpenXR runs.

## 0.159

- **Native OpenXR: the game's window can be bigger than your monitor.**
  Windows cut a window to the screen's height - a 2200x2200 window came out
  2200x2136, and the picture in the headset got black bars. The window now
  takes the size the game's Settings.json asks for.
- **Native OpenXR without black bars**, two ways:
  - Tick **"Square game window (no black bars)"** in D2R VR Settings >
    Stereo > Native OpenXR and set its size (2000 by default, up to 2040).
    Settings makes the game's window square for you and puts ReShade's depth
    setting back to the one that works. Close the game first: it writes its
    own window size back when it exits. A square window must stay under
    2048: from 2048 on, ReShade takes the game's 4096x4096 shadow map for the
    scene's depth, and the sky and the fog come out wrong.
  - Or untick Stereo > **"Sharper: the picture keeps the window's shape"**:
    no bars with any window, a little softer up and down.

## 0.158

- **FlatVR: the horizon no longer leans** after switching from native OpenXR
  (or after a recentre): the camera took the head's sideways tilt at that
  moment as "upright", and the picture stood a degree or three askew - seen
  most when turning the head right. In the headset the camera's roll is now
  always the head's own.
- **Caves: any fire can light the ceiling** - a new box "Any fire lights the
  ceiling (ReShade, from the picture)" (Ceiling): torches, braziers, fire
  spells and burning monsters light the vault over them, found in the picture
  itself. No reading of the game's memory, so it is light on the CPU (unlike
  "Torches light the ceiling"). A spell's light goes out with the spell; a
  fire out of sight keeps lighting for a few seconds.
- **D2R VR talks to BodyWalk through Game Link**, BodyWalk's open link for
  game mods, instead of a plugin of its own (the D2R Bridge). Setup puts the
  Game Link plugin in and takes the old bridge out; the mod's actions are in
  BodyWalk's Mapping as before.
- **Native OpenXR**:
  - "Eyes by turns" as an option (Performance > 3D in the headset): one eye a
    game frame, half the work; the other eye shown as it was last drawn,
    turned to the head by the headset. The sky in the headset was missing
    there and is back.
  - A brightness slider (Stereo > Native OpenXR), on headsets whose runtime
    supports it - SteamVR does not yet.
  - PS VR2 on SteamVR: the camera no longer falls to the ground when SteamVR
    moves its "straight ahead" without saying so; a controller that loses its
    place for a moment is held by the head instead of the arms jumping and
    resetting; when SteamVR takes the input away (its dashboard) the hands
    stay put and the buttons let go.
  - The game no longer dies at every native start on some PCs (ReShade's DXGI
    wrapper on the headset runtime's adapter lookup).
- **Stereo "one pass, two pictures"**: the right eye's fog, sky and ceiling
  use the right eye's own depth - they came out doubled.
- **Your own ReShade setup**: "Keep ReShade as dxgi.dll" (Home) keeps a
  ReShade of your own (2D presets, another mod that wants dxgi.dll) working -
  with it on, Setup leaves your dxgi.dll alone; a dxgi.dll beside ours is put
  aside, never deleted. ReShade's rows show in flat too.
- In a shop the left stick click is the pad's own again: "hold the left
  stick to repair all" at a vendor works.

## 0.157

- **The camera no longer spins without controllers.** With the controllers
  put down (not seen by the headset) the view could swing between the ground
  and the sky every frame: BodyWalk was handing the game the head from two
  places at once, each with its own idea of straight ahead. The game now
  takes the head from one place only - FlatVR's when it runs - drops a head
  that jumps farther than a head can turn, and holds the last good one
  through a moment without tracking. A recentre still comes through (after
  0.3 s). Without hands the camera just stays put.
- **Native OpenXR**: a frame the headset gives no eyes for keeps the last good
  ones (up to 2 s) instead of turning the camera to BodyWalk's head and back;
  a hand counts only when the headset knows where it is, not just how it is
  turned.
- **Native OpenXR no longer kills the game when the headset sleeps**: the
  game waited without end for pictures SteamVR does not hand out while the
  headset is asleep, the graphics card gave up and the game died. A picture
  that does not come is now left out of that frame.
- **Native OpenXR start guard**: on some PCs the game died at every start in
  native mode (the headset's runtime and ReShade do not get along there).
  If the game dies while native OpenXR is starting, the next start switches
  native off ([openxr] on=0) and runs on FlatVR - the log says so; switch it
  on again in D2R VR Settings > Performance.
- **Native OpenXR: the head turns about the neck** ("Head turns about the
  neck", Camera tab) - looking down the eyes go forward over the chest, as on
  FlatVR. It did nothing in native before.
- D2R VR Settings: the Camera tab's first-person group is F4.
- **If the game crashes, we can now see where**: D2R VR writes each step of
  its start as it goes (d2rloader\logs\d2r_vr_start.txt), and a crash's
  module, code and stack to d2r_vr_crash.txt with a minidump beside it.
  Collect logs (D2R VR Settings > Home) takes them, D2RLoader's own crash
  reports and Windows' record of the crash - post the zip in our Discord.

## 0.156

- **Native OpenXR (prototype)**: the game shows itself in the headset - no
  FlatVR screen in between (D2R VR Settings > Performance > 3D in the headset
  > Native OpenXR; needs BodyWalk 1.78). Stereo from the very first moment in
  first person, the hero's body facing where you look from the start, your
  controllers through BodyWalk even when BodyWalk was started after the game,
  and BodyWalk's belt zones (gesture zones ticked "VR") as see-through balls
  in the headset. Bare hands (no controller) press nothing. A sharper picture
  by default: each eye keeps the game window's shape, black above and below
  (Stereo > Native OpenXR, "Sharper: the picture keeps the window's shape").
  Tip: switch Virtual Desktop's Synchronous Spacewarp off, or it may hold the
  game at 45 fps.
- **Launch Diablo II starts BodyWalk too**, and FlatVR once BodyWalk is up -
  no need to know to start them first.
- **BodyWalk 1.78 required**: FlatVR can leave out a late picture instead of
  flashing an old frame on head turns ("Leave out late pictures"), and
  BodyWalk follows the game's wishes while minimised. Setup puts BodyWalk
  Portable 1.78 beside the game when yours is older.
- **Medium** quality now draws models out to 200 (was 300): about 2 ms less
  CPU a frame for little that you would miss.

## 0.155

- **Collect logs for support** (D2R VR Settings > Home): one zip on your
  desktop with the logs, the settings, the versions and your graphics card -
  while the game runs it first records 10 seconds of how the frames are
  drawn. Post the zip in our Discord (#diablo-2-vr) when something is wrong.
- **D2R VR needs BodyWalk 1.77** (FlatVR's frame conveyor). Setup checks the
  BodyWalk you have: if it is older - Steam's is 1.74 for now - it stays as
  it is and Setup puts BodyWalk Portable 1.77 in the game's folder.
- **Start BodyWalk starts the newest BodyWalk** it finds, never one older than
  D2R VR needs; Home > Status says when the running BodyWalk is too old.
- FlatVR's add-on 2.19 with the picture's present moment is back (it goes
  with BodyWalk 1.77).
- **Cave ceilings for everyone**: their stone pictures now come with the
  installer - without them ReShade said "There were errors loading some
  effects" and the caves had no ceiling.
- Setup switches FlatVR's background and glow round the screen off (BodyWalk
  > FlatVR > Background & Glow).

## 0.154

- **The eyes stay in line in Stereo - one pass, two pictures** with the
  BodyWalk that comes with the installer (1.76): 0.153 brought a newer FlatVR
  add-on, and with BodyWalk 1.76 the eyes went out of line after about 10
  seconds. The add-on is the one from 0.152 again; the newer one comes back
  with BodyWalk 1.77.
- **Pipeline depth is 0 by default again** (D2R VR Settings > Stereo >
  Timing): with 1 (0.153) head turns lagged and the sky floated in mono and
  in eyes by turns.

## 0.153

- **A new 3D mode: Stereo - one pass, two pictures** (the default). The game
  draws each frame once and the right eye is drawn again on the graphics card
  from the same work, with its own camera: true 3D with the sky and the
  shadows right in both eyes, at nearly the mono frame rate (on the author's
  PC 127-159 stereo pairs a second, against 108 with two passes). D2R VR
  Settings > Performance > **3D in the headset** has four modes now:
  Stereo - one pass, two pictures; Stereo - eyes by turns; 3D from the depth
  (ReShade); Mono. If the new one is unstable on your PC, take Eyes by turns.
- **Frames paced to the headset**: the game's frames are held to the
  headset's refresh rate - a game faster or slower than the headset juddered
  in head turns. D2R VR Settings sets the game's frame cap to the headset
  rate (twice it for Eyes by turns).
- **Smoother head turns** in mono, 3D from the depth and Eyes by turns when
  the game and the headset run at different rates: Pipeline depth is 1 by
  default, and the sky follows the frame that is shown.
- The game's temporal anti-aliasing is set to FXAA when the game starts in
  real stereo - it mixed the two eyes into a ghost behind everything that
  moves ([stereo] keep_taa=1 keeps it).
- **No hitch every 10 seconds**: the log's thread count (0.152) stopped the
  game for 30-50 ms every 10 s; it no longer runs on the game's thread.
- Known limits: with DLSS, Stereo - one pass shares one DLSS between the two
  eyes (a DLSS for each eye still hangs the graphics card there - off). When
  the graphics card cannot keep the headset's rate, the picture judders -
  lower the headset rate or the resolution.
- **For developers - help is welcome**: the roadmap, the known problems (what
  we know about each one and where in the code to start) and notes for
  developers are in [docs/](docs/README.md) - fork the project, fix one and
  send a pull request. The weapon weight work for first person is published
  too: a model with tests and a Unity bench, not in the game yet
  ([docs/WEAPON_WEIGHT.md](docs/WEAPON_WEIGHT.md)).
- **Next version**: D2R VR moves to BodyWalk's Game Link standard (the open
  BodyWalk plugin SDK) instead of its own bridge to BodyWalk.

## 0.152

- **Smooth head turns again in tabletop and first person**: FlatVR's frame
  ring (new in 0.150) is now off by default - with it the picture juddered
  and doubled when you turned your head. Players who tried it: "a night and
  day difference". The switch stays in D2R VR Settings > Stereo > Timing
  (Newest finished picture); keep **Frame stamps** on - without them it is
  as bad as before.
- The log tells where a frame's time goes (presents a second, the game's
  busiest threads, and in real stereo each eye's pass).

## 0.151

- **Creating a character works in first person (F4)**: the Create New screen
  was taken for a game area - the heroes stood there without heads and the
  name field and buttons slid off. It is a menu again, with the game's own
  camera.
- **Two switches for judder in head turns** (tabletop and first person),
  D2R VR Settings > Stereo > Timing, both on by default and live:
  **Frame stamps** - FlatVR places each frame at the head pose it was drawn
  for; untick and the screen stays at the head as it is, like in the other
  views. **Newest finished picture (FlatVR frame ring)** - untick and the
  picture goes over to FlatVR the old way. If tabletop or
  first person doubles or judders when you turn your head, untick them one
  at a time and tell us which one helped.
- FlatVR's ReShade add-on 2.19 (the frame ring can be switched off from the
  game).

## 0.150

- **Much faster with DLSS in real stereo**: the motion fix for DLSS (0.145)
  also ran a heavy self-check every frame. It no longer does - 50 stereo
  pairs a second became 79 on the author's PC (100 -> 158 fps).

## 0.149

- **A desktop shortcut**: Setup can put "D2R VR" on the desktop (ticked by
  default) - D2R VR Settings starts BodyWalk, installs ReShade and D2RLoader
  and launches the game, so there is no need to open the game's folder.

## 0.148

- **Setup's "Open D2R VR Settings" works**: on the finish screen it failed with
  "CreateProcess failed; code 740 - the requested operation requires
  elevation" when Setup ran as administrator.

## 0.147

- **Launch the game from D2R VR Settings**: Home > **Launch Diablo II
  (D2RLoader)**, under Start BodyWalk - shown while D2RLoader is installed and
  the game is not running.

## 0.146

- **ReShade installs from D2R VR Settings now**: Home > Status > **Install
  ReShade** downloads it from reshade.me and sets it up for the game by
  itself - no renaming files. Setup no longer installs it: its ReShade step
  failed ("did not finish, code 1") when D2RLoader was not in the game's
  folder yet.

## 0.145

- **DLSS works with real stereo**: each eye gets a DLSS of its own, fed the
  motion against that same eye's last picture - no shaking standing still, no
  smear in head turns. The Status tab no longer asks to switch DLSS off.
- **Character screen**: the heroes keep their heads (the mod's VR camera stays
  out of the menus).
- **Performance tab**: Potato is Low with the 3D made from ReShade's depth
  (one picture a frame) instead of real stereo. New "Headset refresh rate"
  (72-120 Hz) sets the game's frame cap - the rate for one picture a frame,
  twice it for real stereo. Render distance, rate and cap need the game
  restarted (said under the 3D choice).
- **3D in the headset follows the mod**: FlatVR's 3D source (depth, stereo
  pair or none) is set by the mod whenever BodyWalk starts and whenever it
  changes; FlatVR's Head Lock comes back after such a switch. The mod's
  BodyWalk profile no longer forces the stereo pair on, and keeps the depth
  unflipped.
- **The toolbar is on your left forearm now** (first person, F4): orbs,
  belt and skills lie along the inside of the arm, cut in two - turn the palm
  up to read it. To have it on the body again: D2R VR Settings > **UI: F4
  body** > Toolbar in the headset > **Where: Low in front** (or Chest, low).
  The forearm and the body each keep sliders of their own.
- **New defaults from the author's own play**: cave ceilings on with the tuned cathedral and sewer
  vaults, near fog (30-200), the crosshair and the left hand's hold retuned,
  the inventory screen nearer (2.5 m).
- **The staff in the right hand works again**: the left hand takes it with
  the grip and slides along it, closes and opens with the grip while it is off
  it, and spells go along the staff - all of it had been off whenever "aim
  from the left hand to the right" was off (the default since 0.140).

## 0.144

- **The belt works again**: the potion zones at your waist (first person, F4)
  show in the headset and fire, and so do the sword, axe and throwing swings.
  The mod's BodyWalk profile had shipped without their recorded positions.
- **Every game control from BodyWalk**: 68 new actions "D2R key: ..." in
  BodyWalk's Mapping tab - skills F1-F16, potions 1-4, Alt, Run, Shift,
  character, inventory, map, mercenary, cube and the rest - pressed straight
  in the game, no gamepad and no key needed.
- **Third person (F2) like flat mode**: the mouse turns the camera, the pointer
  is a crosshair in the middle (on/off, size, and its depth looking ahead and
  looking down on the UI: F2 tab), a click goes
  there, W A S D walk where the camera looks; F9 frees the pointer for menus.
- **The game on the floor (F3)**: the corner map gets size, depth and place
  like the toolbar (UI: F3 tab), and the mouse pointer lies on the game's
  ground by itself.
- **Turning with the right stick in first person (F4) fixed**: the body
  turned not at all when some of the game's controller polls came without
  BodyWalk's pad and reset the stick to the middle.

## 0.143

- **Smoother in dungeons on weaker PCs.** The torch light on the ceiling is off
  for now: finding the torches read all of the game's memory every 1.5 seconds
  and cost about a third of a CPU core while a ceiling was drawn.
- **Ceilings in act 2**: the Lut Gholein sewers (grey-beige brick) and the
  palace harem (Moorish coffers). Backgrounds done: 25 - sky over 18 open-air
  area types, a ceiling in 7 dungeon types.
- **The cathedral** keeps its flat ceiling with one dome over the altar.
- **Third person in VR**: W A S D move the hero relative to the camera.

## 0.142

- **Ceilings in the cathedral and the catacombs**, anything the game draws above
  the ceiling cut cleanly, ceiling heights from the area's floor. Settings >
  Ceiling.

## 0.141

- **Sky fixed in several areas.** Tristram, Kurast (Lower Kurast, the Bazaar,
  Upper Kurast, the Causeway), Travincal, the River of Flame, the Chaos
  Sanctuary and Nihlathak's Temple now have their sky, like the other
  open-air areas.
- **The barbarian's left hand fixed.** In first person his second weapon sits
  properly in the left hand, and he can strike with it.
- **Daggers can be thrown** - a Throw action in the mod's BodyWalk profile, plus the left-hand attack and D-pad actions.
- **"D2R Left Hand" tab** in BodyWalk's Mapping (D2R Bridge 0.23): actions for
  the left hand while it holds a weapon.
- **Ready for game updates.** Every time the game starts the mod looks for the
  game code it needs (54 places) by signature, so a game or D2RLoader update
  that moves the code does not switch the mod off. A new **Status** tab in
  D2R VR Settings shows each one - found, not found and what goes off without
  it - and a **Scan** button looks again for whatever is missing.

## 0.140

- **The author's tuned settings are the defaults**: depth from above, the body
  in F4, fog, sky, the toolbar and map in the headset, the weapons.
- **ReShade works right after installing.** The installer fixes ReShade's
  effect search path, which ReShade's own setup writes in a form it cannot read
  (no fog and no sky before).

## 0.139

- **D2R VR Settings checks the game's video settings** in its Status column:
  DLSS, Vertical Sync and TAA anti-aliasing must be off (they mix or halve the
  two eyes' frames), and a frame cap under 180 is flagged.

## 0.138 - first public release

- Four views, F1 - F4: from above in real 3D, third person, the game on your
  floor, and first person (preview - the weapons are not calibrated yet).
- Flat mode: a monitor, mouse and W A S D, no headset and no BodyWalk.
- The installer sets up ReShade, the mod, FlatVR's add-on and, if needed, a
  free BodyWalk Lite inside the game folder; an update keeps your tuned
  settings, and uninstalling removes everything the mod put in.
- D2R VR Settings: Start BodyWalk / Start FlatVR buttons, a status of the whole
  VR chain, an update check.
