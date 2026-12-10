# D2R VR Authentic Settings - a tour of the tabs

`D2R_VR_Settings.exe` sits next to `D2R.exe` (Start menu: *D2R VR Authentic Settings*).
Every change applies at once while the game runs; nothing needs a restart unless
the label says so. D2R VR is a D2RLoader mod: everything of it, the settings too, is in `mods\D2R-VR` in the game's folder
(`mods\D2R-VR\d2rloader\plugins\d2r_vr.ini`; before 0.170 the file was in `d2rloader\plugins`, Setup moves it with your settings).

Keys in the game: **F1 - F4** pick the view (or **Shift + F1 - F4**, or none:
Home > *View keys*), **F12** goes to the next one,
**F11** makes "straight ahead" wherever you are looking. In this program
**Ctrl + wheel** zooms the window and **Ctrl + Tab** goes to the next tab.

**What is ticked.** From 0.166 the settings that come with the mod are the
author's own tuned configuration, so most of the options below that say "off"
or "off by default" - hit by touch, weapon weight, the bow drawn with both hands,
controls without BodyWalk, the wrist medallions, the belt potions and others -
are ticked on a fresh install (and when Setup is told to take the default
settings). The text says what an option does; the program shows what is ticked.

The pictures show the VR set of tabs. With *Flat* chosen on Home the program
shows the flat set instead: views F1 - F3 and a *UI: F3 eyes* tab in place of
the headset-only ones.

---

## Home

![Home](screenshots/settings_00_home.png)

- **START** - starts the game under D2RLoader, the way the mod runs (greyed
  while the game runs). With native OpenXR and *Controls without BodyWalk* it
  starts nothing else (and stops FlatVR, see *Native OpenXR: stop FlatVR by
  itself* below); with BodyWalk and FlatVR it starts BodyWalk too.
- **How you play** - *Flat* (the monitor, mouse and keyboard, no headset) or
  *VR* (the headset).
- **In the headset** - *3D in the headset*: **Native OpenXR** (the default: the
  game itself in the headset, no FlatVR needed), *FlatVR stereo*, *FlatVR 3D
  depth* or **Native OpenXR - eyes by turns**: the game draws one eye a frame,
  left and right in turn - about half the graphics card's work of the default
  - and the other eye is made on the graphics card for where the head is now:
  the eye drawn this frame moved across with its depth, that eye's own last
  picture moved with its depth under it, where the first cannot see (behind an
  edge). Each eye's own pixels are new at half the rate; monsters stand where
  they are now in both. Stereo tab: *Eyes by turns: make the other eye from the
  depth* (`[stereo] turn_warp`, on) and *... with the eye drawn this frame over
  it* (`turn_from_drawn`, on); unticked, the other eye goes as it was last
  drawn and the headset turns it. *... its overlays hidden by its moved depth*
  (`turn_overlay_hide`, on): the wrist medallions and the bow's orbs hidden in the
  eye made where its picture shows a hand or the bow nearer (unticked they show
  through the hands every second frame). *Eyes by turns: each frame's effects wait
  for the last frame's* (`turn_fx_fence`, on): the sky drawn with its own frame's
  head, not the next one's. *... the other eye's own picture kept*
  (`turns_keep_own`, *Where the game's effects are*): where that eye's own older picture shows the same surface as
  the eye drawn's, it stays - the game's glow round a blade, hair and its effects (spells, flames, Tyrael's wings)
  have no depth and, moved across, stood where the eye drawn saw them; also *Round near things*, *Near things and
  effects*, *Everywhere* (that eye a frame behind all over) and *Nowhere* (as before). First person (F4); the idea is
  bearstonem/d2r-pcvr's (MIT). Then the headset's refresh rate; *My height*; and **Resolution (VR render
  size)**, a slider from 1024 to 4096 pixels a side (its left end is the game
  window's own size) with a tick box for the headset's recommended size. On
  native OpenXR the game draws at that size whatever its window is.
- **Monitor (screen recording)** - *Monitor shows* (`[render] monitor_eye`, *The left
  eye*): the game's window on the monitor while the headset has the stereo pair,
  for OBS or any capture. *Both eyes in turn (as before)*: each picture as it
  is drawn, left, right, left (a recording flickers between the eyes); *The
  left eye* / *The right eye*: that eye only, steady, every frame - after the
  headset took the other eye's picture the window gets this eye's instead (one
  copy on the graphics card a frame). With the eyes by turns, the frames that
  draw the other eye show this eye as made for that frame, or with *Monitor:
  eyes by turns - only pictures the game drew* (`monitor_eye_drawn_only`, off)
  its last drawn picture. *Monitor: the eye at its own proportions*
  (`monitor_eye_fit`, on): with a VR render size apart from the window the
  middle of the eye in the window's shape, not the picture stretched. Menus
  stay the flat picture. Live; bearstonem/d2r-pcvr's idea.
- **View** - the view the game starts in; the same as pressing F1 - F4:
  - **F1 From above** - the classic camera, in real 3D.
  - **F2 Third person** - the camera behind your hero, you look around with your head.
  - **F3 On your floor** - the game as a living diorama on your floor or table.
  - **F4 First person** - your body is the hero's: arms on the controllers,
    the weapon in your hands.
- **View keys** - `[view] keys`: which keys pick the view. *F1 - F4* (the
  default, as before): the game does not get F1 - F4, put its skills on other
  keys. *Shift + F1 - F4*: hold Shift and press the view's F key; a plain
  F1 - F8 is the game's skill hotkey again (Shift held is the game's "stand
  still" - a short Shift + F1 does nothing to the hero). *No F keys*: F1 - F8
  are all the game's; the view changes with F12, here, or the controller's
  view buttons. F12 and the controller work with every choice. Live.
- **F9 - F12 only for the mod** - `[view] own_hotkeys`: F9 mouse look, F10 a
  skeleton dump, F11 recentre, F12 next view are the mod's keys. On: the game
  does not get them - with the game's default keys there each F11 / F12 also
  switched its map's *Show Party* / *Show Party Names* off and on, and with
  them off your allies vanish from every map (turn them on again in the game's
  Options > Automap). Off: the game gets them too, as before. Live.
- **Draw distance** - *Draw distance (near - far)*, stops 1 - 8, sets together
  what is set apart on Performance, World and Sky: the room rings and the model
  visibility radius (`[render] rings`, `model_radius`) - the edge of the drawn
  world -, the game's sky dome at that edge (`[sky] game_sky_radius_m` = the radius in metres,
  never farther), the fog outdoors full just before it (`[fog] end` = 0.9 of the
  radius, `start` 0.24) and in caves full at it (`caves_end` = the radius,
  `caves_start` half). 3: 2 rings, 200, fog 50 - 180, caves 100 - 200, dome 50 m
  (200 units; both domes count 4 of the game's units a metre);
  1 is 1 ring and 150, 8 is 7 rings and 1000. The line under it says what is set; a
  single value changed by hand shows Custom. All live. The cave dome
  (`[sky] game_dome_caves_radius_m`, metres) keeps its share of the model radius
  when the slider moves. The same slider with every
  value it sets: the Draw distance tab.
- **D2R VR** - the version, the update check (*Up to date* or a download
  button), the beta channel.
- **Headset screenshot** (`[headset_shot] on`, off by default, VR only) - for a
  headset picture that is doubled, in the wrong eye, black or flat. Ticked,
  *Screenshot of the headset picture* (`take`, a counter) asks the running game for one,
  and *Headset screenshot key in the game* (`key`: none, Scroll Lock, Pause, F8)
  takes one from the game. What is saved is what the headset was handed, not the
  window: native OpenXR - every layer of the frame (each eye's projection image,
  only the part submitted, and the panels); FlatVR - the pictures the mod passes
  on. Into `d2rloader\logs`: `headset_shot_<time>_left.png`, `_right.png`,
  `_sbs.png` (both side by side), `_flat.png` / `_layer<n>_<name>.png`, and
  `headset_shot_<time>.txt` - the layers, sizes and formats, each eye's angles and
  pose, the eye distance, stereo pair or flat picture, whether both eyes got the
  same picture, the version. The newest 10 shots are kept; *Collect logs* packs
  the newest. Any view (F1-F4). The press costs no stutter: the frame's pictures
  are copied on the GPU and read back on a thread of their own.
- **Headset video (10 s)** (`[headset_shot] video`, off by default, VR only) - a
  button and a key of its own: *Record 10 s video of the headset picture*
  (`video_take`, a counter) and *Headset video key in the game* (`video_key`).
  The same pictures as the screenshot (not the panels) for 10 seconds:
  `headset_clip_<time>.mp4` (H.264, both eyes side by side at half size, at most
  960 x 1080 an eye, about 30 frames a second) and `headset_clip_<time>.csv`
  (each frame: its time, stereo pair / eyes by turns / flat picture, which eyes
  came, its cost on the draw thread and on the GPU, or left out because the
  encoder was behind). Each eye is shrunk on the GPU; the encoding (the graphics card's own
  H.264 encoder where Windows has one) runs on a thread of its own. The log says
  what recording cost each frame (the draw thread and the GPU) and how the
  game's frames came meanwhile. On FlatVR (ReShade / BodyWalk) the pictures are
  the ones the mod passes on, after their effects; the grid is native OpenXR's
  only (FlatVR has its own). The newest 3 clips are kept; *Collect logs*
  packs the newest. Needs Media Foundation (missing on Windows "N" without the
  Media Feature Pack: then the log says so and nothing else changes).
- **Calibration grid in the headset** (`[headset_shot] grid`, off by default,
  live; native OpenXR, F2 / F4) - a grid drawn into each eye's picture as it goes
  to the headset (so the screenshot and the video have it; the monitor does
  not): a line every 10 degrees of that eye's own angles, numbered, a red cross
  on the eye's axis, a magenta ring at the picture's own middle, a big L or R.
  With the eyes right the two grids fuse into one and stay still on the world.
- **Start BodyWalk / Start FlatVR / Stop FlatVR** - start BodyWalk, then FlatVR,
  right from here. Each button shows only when it can do something.
- **FlatVR: start BodyWalk and FlatVR by themselves** (`[mode] flatvr_autostart`,
  on) - switching *3D in the headset* from Native OpenXR to a FlatVR choice
  starts BodyWalk (when none runs) and FlatVR once BodyWalk's Game Link is up.
  START and the launcher start them in FlatVR either way. Off: the switch starts
  nothing.
- **Native OpenXR: stop FlatVR by itself (BodyWalk stays)**
  (`[mode] native_close_flatvr`, on) - switching to Native OpenXR, and starting
  the game with it, stops FlatVR (it holds the headset) through BodyWalk's Game
  Link; a FlatVR running on its own (FlatVR.exe) is closed as its own close
  button does it, ended by force only when its window stops answering. BodyWalk
  keeps running. A BodyWalk without Game Link (Lite) cannot be told: stop its
  FlatVR yourself. Off: nothing stopped.
- **Status** - everything the VR chain needs, top to bottom: ReShade and the
  mod's effect, FlatVR's depth add-on, BodyWalk, the Xbox controller driver, the
  Game Link plugin, BodyWalk's settings for the mod, FlatVR running, head
  tracking reaching the game, the game running with the mod. Green is fine;
  red or orange says what to do. *Thumbsticks (native OpenXR)* says whether
  SteamVR bound the sticks (orange: read through a spare action; red: SteamVR's
  way out is named). *Arcane Sanctuary sky* says how making its pictures went.
  D2R VR's own ReShade is `mods\D2R-VR\reshade\ReShade64.dll` (*Install ReShade*). A `dxgi.dll` next to `D2R.exe` is **your own ReShade and is used as it is**:
  nothing of D2R VR renames, moves or deletes it. Its `ReShade.ini` gets two search paths for D2R VR's effect and pictures (Setup does it; *Add D2R VR's folders to my ReShade*
  does it later, game closed; the uninstaller takes them out again). *Put my dxgi.dll aside* (it asks first) renames it to `dxgi.dll.off`, so that D2R VR can have a
  ReShade of its own; *Bring my dxgi.dll back* undoes it.

## Performance

- **Processor** - *Game on the cores with the big cache (Ryzen X3D)* (off): on a
  Ryzen with 3D V-Cache on one core group the game's threads run on those cores
  and its drawing thread gets a higher priority. Other processors: nothing changes.
- **Quality** - *Quality preset* (Light: no ReShade, Potato, Low, Medium, High, Custom) sets the rest
  at once (its tooltip says what each one sets); a change by hand shows Custom.
  The rest: room rings round the hero, the model visibility radius, distance fog
  (start and full, outdoors and in caves), the sky outdoors, ReShade's depth map
  (restart), the cave ceiling with its relief steps, *Torches light the ceiling*
  (CPU heavy) and *Any fire lights the ceiling*; in VR the game's own frame cap.
  The render distance, the headset rate and the frame cap take effect when the
  game starts again.
  *No ReShade (Native OpenXR - eyes by turns only; restart the game)* (off, VR;
  `[render] no_reshade`): for a weak PC - D2R VR does not load ReShade64.dll and
  hooks the game's D3D12 itself; one eye drawn a frame, the other made with the
  game's depth. No fog, sky, ceiling, overlays, light bounds or menus as a panel.
  The *Light* preset ticks it and sets *3D in the headset* to *Native OpenXR -
  eyes by turns*. A dxgi.dll ReShade of your own beside the game is used anyway.

## Draw distance

Everything of the draw distance in one place: the **Draw distance** slider again
(the same as on Home, with its line), then each value it writes - *Room rings
around the hero*, *Model visibility radius*, *The game's sky: dome radius*,
*Distance fog* with *Fog start* / *Full fog* and the caves' pair, *A black dome
round you in caves* and *The cave dome: radius, m*. They
are the same controls as on Performance, World and Sky (the same keys, kept in
step); a change here shows Custom on the slider.

*Big objects: trees, houses, walls farther* (`[render] big_radius`, 0 = off, the
default; not part of the slider) - from D2R VR Unleashed (bearstonem, MPL 2.0):
trees, houses and walls stay drawn past the model visibility radius, the bigger
the farther (30 times their height or half their width), out to 300 - 1000
units; stones, grass and monsters keep the radius. Needs 3 room rings or more,
and the full fog and the sky dome past it to be seen; costs frames in forests
and towns. Visual only, live.

## Camera

![Camera](screenshots/settings_01_camera.png)

- **Every view** - the field of view (taken from the FlatVR screen by
  default), the horizon, and which head movements the camera follows: turn,
  look up and down, roll - each can be reversed.
- **F1 From above** - stereo from above and how deep the top-down 3D is.
- **F2 Third person** - how far behind and how high the camera is. *Right
  stick up / down tilts the view* (VR, off by default, `[camera]
  stick_pitch_f2`): with a gamepad or the VR controllers - on *Mono - a flat
  screen* too - the right stick's up / down looks higher / lower on top of the
  horizon, left / right still turns. A push more sideways than up / down only
  turns, inside the turn's dead zone nothing moves, and F11 puts the tilt back.
  Its speed (`stick_pitch_speed`, degrees per second at a full push), how high
  and how low it goes (`stick_pitch_min` / `stick_pitch_max`, in the horizon's
  degrees: lower looks higher, -60 is the horizon) and *Reverse stick tilt*
  (`stick_pitch_sign`). Needs *Turn with the right stick*. Not with native
  OpenXR's headset view, where the headset has the pitch.
- **First person** - the near clip that hides your hero's own head, the eye
  height (from the hero's class, or fixed), where the eyes sit, turning the
  head about the neck, the camera rising when the hero jumps.
- **F3 The game on your floor** - the size of the diorama, *Put the game in
  front of me*, its turn, height and distance, the background round it. On
  native OpenXR it lies on the headset's own floor, wherever you stand, and
  the headset's recentre puts it down again in front of you. *Full width*
  (`[table] full_width`) drops the board's edge and the keyed background:
  the world as far as it is drawn, with the game's own sky dome and fog
  round it, as in F4 (no passthrough then). *F3 draw distance*
  (`[table] draw_distance`, 1-8, 0 = as the other views) is F3's own stop of
  the Draw distance slider - rings, models, dome and fog, measured round the
  hero, with enough room rings that the tiles seen from above reach the fog
  all round (2, 2, 3, 3, 4, 5, 7, 8) - read only while F3 is the view; F4
  keeps its own distance. Both are in the headset too, in VR F3: the
  settings panel's View page > *F3* button.

## Body

![Body](screenshots/settings_02_body.png)

- **Arms** (F4) - hide the hero's head, arm length, shift the hands up, forward
  or sideways, how much the hands follow the camera.
- **Measured height and arm span (T-pose)** (native OpenXR) - *Measure my height
  and arm span...* puts a panel in front of you in the headset: stand upright,
  stretch both arms out sideways at shoulder height, let go of both triggers, then
  squeeze both and hold still for 1.2 seconds (right B cancels; it runs in first
  person, F4). It saves your eye
  height over the room's floor and the span between the controllers; the world's
  scale and the hero's arm bones then follow them (the hands stay 1:1 with the
  controllers), and in native OpenXR the camera's standing height is that eye
  height over the floor: standing upright you look from the hero's eyes whatever
  height the last recenter was taken at (seated, crouched, the headset still in
  your hands). *Use the measured height and arm span* switches it on and off (a
  good measurement switches it on) -
  off is the height from BodyWalk / *My height* and *Arm length (scale)*, as
  before; *Forget the measurement* clears it. Needs the headset's floor (a room
  set up), not a seated-only space - unless you play seated.
  *How you play* (`[calibration] seated`, *Standing* by default, live): *Standing*
  is the above. *Seated*: the hero's eyes are where your head is when you
  recenter (F11, the headset's own recenter, *Recentre view* in the headset
  settings) - sit as you play and recenter, and you look from his eyes, not
  from his middle; the crouch counts from there too, so leaning forward in the
  chair is no crouch unless it goes past *Crouch: head lower than this*. The
  measurement then reads only your arm span (sit upright, arms out; no floor
  needed) and keeps an eye height stored by a standing one for the world's
  scale (none stored: *My height* / BodyWalk's Body Height). With the settings panel in the headset
  (UI: F4 body > Menus) the same measurement starts from its *Body* page:
  *How you play* (its top row: Standing / Seated, the same key),
  *Calibrate body*, *Forget measurement*, *First-start guide* (the guide below,
  again), and the numbers stored. Its first
  page also switches the game view, F1 - F4, as the F keys do (the panel is
  F4's: F1 - F3 close it, and F4 is back with the F4 key or the Home page).
  With the skill panel in the tiles' look these pages are its *Settings* tab,
  beside *Skills*: the long press of the right stick click opens the window on
  the tab it was last on. The window flips like pages: flick a thumbstick left or
  right, tap a grip, or click the arrow at its edge (Skills | Settings: View,
  Options, Video, Body, Life, Look, HUD, Belt, Melee, Left, Right; dots show
  where you are).
- **First-start guide (in the headset)** (native OpenXR with *Controls without
  BodyWalk*, F4; `[onboarding]`, from 0.171) - *Show the first-start guide* (on): the first
  time you stand in the world in F4, the settings window in the headset (the one
  the long press of the right stick click opens) comes up on its last page, *Guide*,
  and offers the T-pose measurement (when none is stored: *Measure now* / *Not now*),
  then five short pages of what to press to open what - the inventory, the map, the
  skill panel, the belt, the settings in the headset, the pause menu, the F views.
  *Next* and *Back* with the laser, *Done* on the last page. It presses nothing and
  takes no button of its own, the game runs on behind it, and it waits while a menu or
  a panel of the mod is open. Finished or closed (closing the window closes the
  guide), it ticks *First-start guide seen* (`done`);
  untick that to see it again, or press *First-start guide* on the headset
  settings' Body page (or open its *Guide* tab). Unticked, *Show the first-start
  guide* keeps it from coming up by itself. An ini from before 0.171 (no `done`): seen if a measurement is
  stored. The idea of offering the measurement at the first start is bearstonem's
  d2r-pcvr (MIT).
- **Body** - no game animation above the pelvis in F4 (your body drives it),
  legs stay under the body, how the hero turns to where you look.
  *Hero crouches when you crouch (F4)* (`[body] crouch`, off): crouch in the
  room and the hero's drawn body goes down with your head, knees bent, feet on
  the ground - his place, hit box and walking stay the game's. It needs a camera
  that follows your head's height (native OpenXR, or FlatVR with the head's
  position). *Crouch: head lower than this, cm* (`crouch_cm`, 20): how far below
  your standing eye height the head must go; he stands again within half of it.
  The standing eye height is the measured one over the floor (native OpenXR with
  *Use the measured height and arm span*); without a measurement, or played
  seated (*How you play*), it is your head's height at the last recenter, so
  recenter as you play - standing upright, or sitting. The idea is
  bearstonem/d2r-pcvr's (MIT).
- **Hands** - the hands turn with the controllers; tilt, turn and roll offsets
  for your controllers' grip.
- **Effects around the hero** (F4) - *Draw the hero's own effects fainter* (`[render] dim_own_effects`;
  off in the settings that come with the mod): the overlays of his own states - Bone Armor (which
  wraps round the eyes), Frozen / Shiver / Chilling Armor, Energy Shield, Blade Shield, Fade, with
  their casting flash - are faded with the effect's own "Fade" parameter (the one the game fades an
  overlay with) to the percentage you set (*Own effects left*, `dim_own_effects_pct`, 30 % in the
  program, 50 % in the settings that come with the mod; 100 = as the game draws them, 0 = hidden),
  and the aura rings at his feet to *Aura rings at the feet left* (`dim_own_auras_pct`, 50 %; 60 %
  shipped). **Solid** effects - Bone Armor's bones, Blade Shield's blades, Energy Shield, the
  shrines' overlays - are an opaque mesh the "Fade" does not reach (the game's own HD files say
  which, docs/KNOWN_ISSUES.md issue 25): under 100 % they are not drawn at all. Visual only: the
  buff and its numbers are the game's; monsters', mercenaries' and other players' effects, every
  overlay that is not a state's, and everything in F1 - F3, are untouched.
  *Bone Armor turns slower* (`[render] slow_own_effects`, on in the settings that come with the mod):
  Bone Armor and the other solid effects turn at *Bone Armor's speed* (`own_effects_speed_pct`,
  1 - 100 % of the game's speed in steps of 1, 20 % shipped) - the effect's own playback speed.
  Visual only, F4 only. With *Own effects left* under 100 they are hidden instead.
  *Bone Armor's height* (`[render] lower_own_effects`, on in the settings that come with the mod):
  Bone Armor and the other solid effects are drawn *Bone Armor's height, cm* (`own_effects_height_cm`,
  -150 .. +50 in steps of 5, -60 shipped; 0 = the game's place) lower or higher, so they circle below
  the eyes. Where the renderer draws them only; visual only, F4 only.
  *Paladin's auras under the hero* (`[render] aura_centre`): the Paladin's aura rings (Thorns, Might,
  Holy Fire, Holy Freeze, Conviction, Fanaticism ...) lay a step off the feet in VR. The game's aura
  effects push each particle toward the camera when it appears - along the line of sight on the flat
  screen, sideways and up in VR. On: the push is taken away, so the ring lies at the hero's feet, where
  the flat game shows it; *Aura ring's lift, %* (`aura_lift_pct`, 0 - 100, 0 shipped) keeps that share
  of the game's upward push (100 = about 30 cm up). Every VR view (F1 - F4), monsters' and mercenaries'
  copies too; the flat game as ever. Visual only.
  *Paladin's aura place* (`[render] move_own_auras`): your own Paladin aura rings drawn moved by
  *Aura ring up / down*, *ahead / behind* and *right / left* (`own_auras_up_cm`, `own_auras_ahead_cm`,
  `own_auras_side_cm`, -100 .. +100 cm in steps of 5, 0 = the game's place; ahead = where the VR view
  looks). Every VR view; visual only.

## Controls

![Controls](screenshots/settings_03_controls.png)

- **Hands** (VR) - **Left-handed: swap the sticks** (off, `[hands] left_handed`; first
  person F4 only): the two sticks trade jobs - the left stick turns and its click and long
  press do the right stick's (the skill panel), the right stick walks. Triggers, grips,
  X / Y, A / B and the menu stay as they are, and each controller stays its own hand.
  Also in the headset: the overlay's Controls tab, Left page, last row (F4).
- **Walking (left stick)** - walk where you look, exact mode, reverse, turn
  strength, diagonal correction.
- **Turning (right stick)** - turning on the right stick; **smooth turning**
  on or off (off = one snap per flick), the **smooth turn speed** (10 - 720 °/s),
  the **snap turn angle** (15 - 180°), reverse. The mode is its own switch, so
  changing it keeps both the speed and the angle. The same three are in the
  headset (settings panel > Options). An older d2r_vr.ini that says snap = 0 for
  smooth turning keeps working as smooth turning.
- **Thumbsticks: dead zone (stick drift)** (VR) - for each VR controller's stick a
  **dead zone** (0 - 50 %, default 0) and where it counts as a **full push**
  (60 - 100 %, default 100). A stick that drifts - the hero walks, the view turns
  or a menu moves by itself, a flick does not re-arm - rests again once its dead
  zone covers the drift (5 - 15 % is usual). The zone is round (the stick's length
  decides, so diagonals are not cut sooner) and past it the push starts again from
  zero, so there is no jump. It applies to everything that reads the stick (walking,
  turning, the belt and skill panel flicks, BodyWalk through Game Link) - native
  OpenXR, and FlatVR with the plugin's own controls; not a gamepad. 0 and 100 change
  nothing. Live. In d2r_vr.ini: `[direct] stick_deadzone_left_pct`,
  `stick_deadzone_right_pct`, `stick_outer_left_pct`, `stick_outer_right_pct`.
- **Left stick: walk, run only when pushed far** (off by default) - VR first person
  (F4) with the plugin's own controllers: the hero walks while the left stick leans
  up to *... run from this much of a push* (80 %) and runs past it. Small steps get
  easy and walking spends no stamina. It is the game's own walk and run (its run
  threshold and its Run key), no speed of ours. The room walk and BodyWalk's walk are
  not touched. Live. In d2r_vr.ini: `[direct] walk_by_lean`, `walk_by_lean_pct`.
- **Mouse and keyboard** - mouse look in the VR views F2 and F4 as well.
- **Input** - the gamepad straight from BodyWalk, which button *D2R: Inventory*
  presses, the A button only attacks. *Pick up / interact: one thing per press*
  (VR first person): a press acts on what is under it then and nothing else - a
  chest opened by a press does not also give you its loot, a hold over a pile
  takes one item; let go and press again for the next.
- **Gestures (native OpenXR)** - *Swap weapon sets*: reach a hand behind either
  shoulder and press its grip once, and the game's own *Swap weapons* is pressed;
  which hand (right by default). Off by default.
  On *Weapon Weight*, *The shoulders hold your weapons* makes the same zones a holster instead: a weapon you let
  go lies where it fell in the world (it does not walk with you), the grip of either hand calls it back, after a
  second (a slider) it goes to your back, and a grip pressed behind a shoulder draws it into that hand. With a
  shield: *... and the shield follows the sword to the other arm* (on) and *... and the shield can be put away and
  drawn from behind the left shoulder* (off) are two ticks of their own. With a bow or crossbow: *A bow or
  crossbow can be put away and drawn from behind a shoulder* (off), and under it *... and a bow is drawn into the
  hand that reached* (off; the bow is then held, drawn on and aimed from that hand - the crossbow always comes
  back into its own). *Draw gesture runes and trails
  in the headset* (a prototype): the runes BodyWalk scores when you draw a shape
  in the air, shown like a spell rune with a glowing trail of your hand. It needs
  a BodyWalk that sends them (not out yet): nothing shows until then. The
  controls of the plugin's own (*Controls without BodyWalk*, below) are on the
  Stereo tab.

## Stereo

![Stereo](screenshots/settings_04_stereo.png)

- **Stereo 3D** - real stereo: the game draws the left and the right eye in
  turn (or both from one game frame), the right eye's timing, swap eyes.
- **Scale and depth** - a life-size world from your eye distance and your
  height (both from BodyWalk), or eye separation and depth by hand.
- **Timing** - pipeline depth: a smoother head turn for a little more delay.
- **FlatVR like native OpenXR** (FlatVR only; each off = as before,
  docs/flatvr_sync.md) - *Pictures on FlatVR's frames*: each picture starts on
  FlatVR's next frame with the head FlatVR hands out then, as native starts
  each pair on the headset's own wait (a pair too slow for a frame goes on
  every other one: an even half rate; or on every new head); the game's frame
  cap goes to twice the rate. *The horizon is the real horizon* (F4): the
  camera's pitch and roll are the headset's own. *The camera moves with your
  head* (F4): leaning and crouching move the camera, from where the head was
  at F11. *One centre with BodyWalk*: straight ahead from FlatVR's room at
  F11, and BodyWalk's own Reset Center recentres the game too. *Straight
  ahead when a game starts*: a recentre when the hero appears.
- **Native OpenXR** - the game itself in the headset: brightness, the flat
  picture's distance and width (*Menus placed only when the headset is
  tracked*, on: the picture and a menu's panel follow your gaze until the
  headset says it is tracked, and come up in front again when the headset's
  focus returns after a while), the square window (in VR only: flat mode keeps
  the window and resolution you set in the game). *F1 and F3 in real 3D*
  (on): the game on your floor is a diorama standing in your room that you walk
  round and lean over, and the view from above is a window onto the game that
  you look through and lean to see round things - with the headset's own eyes,
  like first and third person; off, they are the flat picture as before.
  Menus and loading stay the flat picture. *Show the game's mouse pointer in F1 and F3*: the cursor the game
  shows is hung on the ground where its mouse points, a picture only - the
  clicks and the mouse are untouched. (The *VR render size* - a
  slider from 1024 to 4096 pixels a side, or the headset's own recommendation by
  a tick box, while the game window keeps its size - is on Home, under "In the
  headset", with *Menus and the mouse follow the VR render size* (on): the
  game's interface is laid out over the whole picture and its mouse reaches
  all of it, so no menu edge is lost and the main menu's bottom
  row can be clicked when the window and the picture differ in size.) *Laser pointer on menus
  and panels* (a prototype): point a controller at the menus or a panel and its
  trigger clicks, with the grip held it right-clicks; the other hand's trigger
  and grip are Ctrl and Shift. *Item tooltips at once under the laser*: the
  game's own tooltip and its comparison with what you wear, with no wait and no
  Shift. (*Controller vibration* and its settings are on the Vibration tab.) *Steam Frame controllers:
  their own layout* (on): when the runtime offers the Frame's controllers as
  themselves, the left hand's D-pad down and up are its two face buttons (X and
  Y on a Quest controller) and the left View / right Menu buttons the menu;
  taken when the headset session starts. *Valve Index: the grip is how hard you
  squeeze* (off): an Index hand's grip is the handle's force sensor, so a
  relaxed hand round the handle no longer counts as a squeezed grip.
  - **Controls without BodyWalk** (a prototype, off, VR first person F4 only):
    the plugin reads both controllers itself and gives the game its gamepad, its
    actions and its key commands, so BodyWalk's buttons, gestures and tracking
    are not used meanwhile (FlatVR and BodyWalk can run on for the picture). The
    layout is a table in `[direct]` of d2r_vr.ini - one line per control, each
    can be rebound; in menus the controllers are the game's own gamepad layout.
    *Long presses* (half a second): the right stick click asks for the
    skill panel, the left one opens the inventory, **the left menu button is the
    pause menu** (the game gets Esc: its pause menu, or the open panels close; on
    PS VR2 the "left menu button" is the Options button of the right controller -
    SteamVR gives a game no Create button);
    a quick click is what it was (swap weapon sets, show items, the inventory
    when you let go of the menu button). *Quick click of the left stick: show / hide
    the map*. **Controls > Buttons of the controllers** is the same table as a
    list: one row a button (the right hand, the left hand, a long press, the grip
    held, and the *finger on a control* - a touch, not a press, where the
    controller reports it: Touch, PS VR2, Index), a drop-down of what it does - attack, pick up, inventory, map, *show
    items on the ground (Alt)*, *pause menu (Esc)*, the skill panel, swap weapons,
    the gamepad's buttons, the game's character screen, skill tree and more - so
    nothing has to be typed into the ini; the standard choice is not written to
    the file, and a line you wrote by hand that the list cannot name shows as
    *Custom* and is left alone. *Pause menu (Esc): long press of the left menu
    button* takes that default away (the menu button is then the inventory at once). The *Left trigger* row: its standard choice is the
    gamepad's LT, the second row of skill buttons; bound to its own action (or Nothing) it does that and the second row of buttons is
    off - no other button takes its place, and the skill panel shows those slots greyed. *BodyWalk's walking still walks the hero*: BodyWalk is given your
    head and hands (no buttons), and its left stick - nothing else - is mixed
    into the controller's own. *Play with the controllers in F1, F2, F3 without
    BodyWalk* (on, from 0.167): in those views the plugin's own controller is the
    game's gamepad too - the first person layout without its panels: triggers,
    buttons, both sticks, the game's actions and key commands. With BodyWalk
    running (its Game Link alive, or its gamepad moving) nothing changes there; a
    real pad that answers keeps its buttons, ours are added to it. The flat modes
    keep BodyWalk's controls, as before.
  - **Room-scale walking** (off, native OpenXR, VR first person F4 only): walk
    in your room and the hero walks the same way. Your steps become the game's own
    walking stick (the one the left stick uses), so the game's pathing, walls,
    walk / run and speed stay the game's; the view stays with your head and the
    hero catches up under it. Turning your head, nodding or a lean inside the
    *dead zone* (0.12 m) walks nothing. The stick asks for your own walking speed
    (the game's walk speed follows the tilt; the hero's full-stick speed is learned
    as you play), so a steady walk is one steady tilt - slow walks too with
    `[input] direct_walk=1` (the default); through the gamepad's dead zone the game's
    slowest walk is faster than a room step and the hero walks and waits. A brisk
    stride can reach a run (Run / Run Lock on); it never turns the hero. The
    controller's stick wins while pushed. Blocked (a wall, a monster) and walking
    on, the view leaves the hero by at most *the farthest the view leaves a
    blocked hero* (0.6 m), then the room slides with you. A panel or the chat
    open: no walk. F11 puts the hero under your head again. Debug: *Log the
    room-scale walk once a second* (`[debug] roomscale_log`).
  - **Skill wheel** (a prototype, off, needs Controls without BodyWalk for the
    long press): the controller's skill slots in front of you. *Skill panel
    style*: a **Wheel** of eight wedges, or **Tiles**, a window made like the
    game's own controller skill dialog - two rows of six plates (A X B Y RB RT, and
    the same with the left trigger held), red where a slot holds a skill. Point
    with the laser and pull the trigger: from then on that trigger casts the
    slot, the game's own pad button; the centre is the basic attack. EDIT SKILLS
    puts any skill you have into a slot through the game's own setter. *Skill
    panel opens by*: a long press of the right stick click, or the left grip
    held and a click of the pointing hand's stick. Distance and width are
    sliders. The icons come from a cache made out of your own installed game
    (`tools/skill_icons`, never shipped); without it the panel shows names.
    *Skill panel: the game's own frames, buttons and sliders* (off; Tiles only;
    `[openxr] skill_panel_game_look`): the tiles' window and its Settings tab drawn
    with the game's own interface art - the stone frame with gold corners, the
    Options tabs, the buttons with the blue gems, check boxes, the slider's track,
    knob and arrows, the game's fonts. This program copies the pieces out of your
    installed game into `d2r_vr_game_ui` beside the plugin (never shipped).
    *Skill editor: categories* (on): EDIT SKILLS -> a slot gets a strip of tabs
    over the list - All, your class's three skill trees, General / Items - from
    the running game's own tables (should they not read - another game
    version - there is only the one list). The skills' names and icons are the
    game's own too: names read from the running game, icons cut from the game's
    skill pictures, which this program copies out of your installed game into
    `d2r_vr_game_ui` beside the plugin while the panel is on (never shipped). *Skill panel
    opens ready to edit* (on; `[openxr] skill_panel_edit_first`): a tap on a slot
    brings up its list of skills - pick one and the game puts it there; the tap
    that made the trigger cast a slot is the trigger held half a second on it.
    Unticked: a tap picks the slot for the trigger, as before. *Skill panel:
    a RUN / WALK button* (off in the program; on in the settings that come with the mod since 0.171): a button on the panel's first page that presses
    the game's own run / walk command and shows which one it is on. The command
    itself is a pick of the button lists: *Run / walk switch* in Controls > Buttons
    of the controllers and the headset's Left / Right pages, *D2R key: Run / walk
    switch* in BodyWalk's bindings. Idea after bearstonem/d2r-pcvr (MIT).
    *Skill panel: skills on the right trigger and on A* (off in the program; on in the
    settings that come with the mod since 0.171): in first person with
    the mod's own controls, the right trigger casts the skill on the game's RT slot
    and the right A the one on its A slot - and with the left trigger held, LT + RT
    and LT + A - through the game's own buttons, so its mana, cooldown and animation.
    Put a skill on them in EDIT SKILLS (the Tiles look): point at the RT or A plate,
    pick a skill; *Attack* in the list puts the slot back. A slot with nothing, Attack
    or Interact on it leaves its control as it is (the trigger attacks, A interacts).
    With Hit by touch's "the trigger no longer attacks", only the plain attack on the
    trigger is withheld - a skill on RT casts.
  *Eye distance: from the headset* (on): the distance between the two eyes of the
  pair is what the headset's runtime reports; untick it to set your own (50 - 80 mm,
  live) for a headset whose IPD was not picked up or was picked up wrong - the line
  under it says what the headset reports and which is in use. *Canted displays: both
  eyes in the head's frame* (on): on a headset whose displays are canted (Pimax,
  Varjo, Index and others) both eyes are drawn and submitted in the head's frame,
  where the right eye used to come out crossed with the centre stretched; parallel
  headsets are unchanged. *Never hang on a busy headset* (on, restart): the
  runtime's frame wait and session start get a time limit, so the game goes on flat
  instead of hanging when another app holds the headset (FlatVR through BodyWalk
  Lite); Home > Status then says to close BodyWalk and restart SteamVR.

## UI: F1 above

![UI F1 above](screenshots/settings_05_ui_f1_above.png)

- **View from above** - *Real geometry*: the top view through our own camera in
  true perspective, its tilt, and its distance (`[top] distance`, % of the game's
  own: zoom out for more of the world round the hero), and the game's own sky
  and fog round it (`[top] sky`, `[top] fog`; greyed without Real geometry and
  without the game drawing that sky / fog).
- **Toolbar and map, from above** - where they go (in the picture or the
  game's own way), size, distance, position; the tilt of the item labels; the
  depth of the mouse pointer at the top, middle and bottom of the screen, and
  how small it gets at the top.
- **Every view** - the game's interface size (restart; VR starts it at 80 % where
  you have chosen none - at the game's default 100 % the edges are cut off in the
  headset - and the box "VR: start the interface at 80 %" turns that off; flat
  mode keeps your own size), how near it floats, its top edge.
- **Item labels on the ground** - their opacity and size.

## UI: F2 behind

![UI F2 behind](screenshots/settings_06_ui_f2_behind.png)

The toolbar and map in third person (where, size, distance, position) and the
item labels on the ground.

## UI: F3 floor

![UI F3 floor](screenshots/settings_07_ui_f3_floor.png)

The toolbar while the game lies on your floor, and the item labels.

## UI: F4 body

![UI F4 body](screenshots/settings_08_ui_f4_body.png)

- **Map in the headset** - which hand holds it, as a glowing magic orb or a
  flat map: size, zoom, glow, opacity, colour.
- **Toolbar in the headset** - on your forearm or chest: length, one strip or
  cut in two, and its offset and turn. A fifth place, **Wrists: life left, mana
  right**, shows only your life and mana, as two balls on the back of the wrists
  like medallions (first person; the rest of the toolbar is not shown in the
  headset then): either real 3D glass - by default a **medallion**, a glass dome on a
  round metal base (gold, bronze or silver, with a **patina** you set, 0 - 100 %),
  flat on the back of the wrist; or the full glass ball - with liquid that rises and
  falls with the numbers, riding the drawn wrist and turning with it, drawn into the
  picture with depth, so a hand, a sleeve or a monster in front hides them - or the
  game's own life and mana globes, cut out of its toolbar as it draws them (with the
  real level of liquid) and laid on the same base (or, as a ball, a disc that is
  fixed on the wrist or turns to your eyes). A **wrist status** (a tick of its own, off by
  default, after bearstonem/d2r-pcvr, MIT): hold the back of a wrist to your face and
  small icons and counters come up beside the medallions - by default the left wrist
  shows what is ON you (auras and buffs under green rims, curses and ailments first
  under red ones), the right what you COMMAND (the mercenary, a red 0 when it is dead,
  and how many skeletons, mages, golems, wolves, ravens, vines, sentries, hydras, demons
  you have); which wrist shows what, its size, height, place along the arm, the angle it
  needs and its opacity are settings (docs/wrist_status.md). **Fill direction** picks which way the
  liquid fills - along the arm either way, across the hand to either side, out of
  the hand (the default: from the skin up), or level in the world - each a fixed
  direction of the wrist's frame, never of your head. Next to the position, each wrist's medallion has a
  **rotation** about the wrist's three axes (X round the arm, Y across the hand, Z up
  off the hand, -180 to 180 degrees; the base, the dome and the fill direction turn
  together about its middle; the same numbers on the other wrist are the mirror
  image, and the mirror tick carries them over). **Under a shield** (VR F4; ticked
  by default): the wrist that wears the shield - the left arm, or the right one after
  *The shoulders hold your weapons* has swapped your hands - rolls its ball half a
  turn round the arm to the inner side of the wrist so the shield does not cover it,
  and rolls it back, in a third of a second, when the shield leaves that arm. Its
  own sliders (turn round the arm, 180 by default; X, Y, Z in cm; rotation X, Y, Z)
  are added to the wrist's numbers and are the same on either wrist; and under them each
  hero class (Amazon ... Warlock) has its own **depth (Z)** and **along the arm (X)** under a
  shield, -5 to 5 cm, and its own **rotation X, Y, Z** of the medallion there, -180 to 180
  degrees, added to those while that hero wears a shield (the forearm's model, and so how
  deep the inner side of the wrist lies and how the medallion sits on it, differs with the
  class; 0 = none of its own; they ease in and out with the roll).
  The wrist bone and the arm's model differ with
  the class, so under **Wrists: depth per hero** each class (Amazon ... Warlock) has a
  depth (Z) offset, -5 to 5 cm, added to both wrists' Z while that hero plays; the
  line above the rows says which hero the game has now. Which wrist (or both on one), the size, the opacity and a soft
  heartbeat of the life ball at low life are settings. Each wrist's ball has its
  own place in that wrist's frame, from the wrist joint, in cm (-10 to 10): **X**
  along the arm (+ toward the knuckles), **Y** across the hand (+ toward the
  thumb, the same way on both hands) and **Z** up out of the back of the hand - a
  left set and a right set, and a tick **Right wrist mirrors the left** (off by
  default) that gives the right ball the left's three numbers. The older single
  "height" and "along the arm" settings are where each wrist starts from. It only
  reads your life and mana. Needs the new D2R_DepthFog.fx in ReShade.
- **Menus** - the laser pointer on menus and panels (a prototype), which hand
  holds it, the item tooltips at once, *Menus as a panel, the world stays in 3D*
  (on), and the settings panel in the headset:
  - **Right grip + right stick: a panel nearer / farther** (on; under *Menus as a
    panel*): with the game's inventory, stash, a trader, the waypoints... hung in
    front (native OpenXR, F4), hold the right grip and push the right stick forward
    to bring the panel nearer, back to send it farther; let go and it stays there
    (written to the panels' distance, `[screen] menu_distance_m`). It stops where
    the panel stops being readable - nearer, part of it would be out of sight;
    farther, a headset pixel would cover more than two of the picture's pixels and
    the game's text breaks up. While the grip is held the stick's forward / back
    is not the game's; the grip's own press (the menu's right bumper, where the
    laser does not have it) comes when you let go without moving the panel. Its
    slider **speed, m/s** (1) is how fast the panel moves with the stick pushed
    all the way.
  - **Settings panel in the headset** (a prototype, off): a long press of the right
    stick click (two grips held mean nothing; the old both-grips + click way is
    `[debug] settings_two_grip_chord`, off). Pages: the game's view (F1 - F4),
    options (the picture's distance and width, brightness, your height, the
    laser, how the right stick turns), the VR render size, the body measurement,
    the low-life vignette (two pages, Life and Look), the HUD (the toolbar's type,
    the health bar over the monster's head and its gap, the plate's height on the
    screen, the ordinary plates' tick), a page that changes by itself, a moment
    after each press, the way the sliders here do: **Belt** (height, distance,
    right / left, turn, how near a hand must be to a potion to take it, and the
    tick *trigger + grip*), **Melee** (*Hit by touch*, the least blade speed that
    hits and how far the blade moves to start a stroke - the same three as in
    Strikes here, changing by themselves too), and two pages for what the buttons
    do, **Left** and **Right** (a list for each button, as in Controls > Buttons of
    the controllers here). The keys are the same ones this window writes, so both stay in step.
    With the skill panel in the Tiles look these pages are its second tab,
    *Settings*, beside *Skills*:
    flick a stick left or right, tap a grip, or click the arrow at the window's
    edge to flip. *Apply* writes only what you changed into d2r_vr.ini.
- **Belt potions** - the belt's bottom row on the hero's hips as the game's own
  models (off); *take them in the hand and drink*, and where each is held. Where the
  belt hangs: height, distance from the body, degrees between the potions, size, two
  sliders for *right (+) / left (-)* and *turn round him* (0 = as before), and *grab
  reach*, how near a hand must be to a potion to take it (a wide one steals the grip
  meant for the weapon). All but the degrees between the potions and the size are in
  the headset (settings panel > Belt), where the tick *Potion: trigger + grip* is too
  (a potion needs the trigger squeezed with the grip; the grip alone is the weapon's).
- **Panels** - how far the screen moves back while the inventory or a trade
  window is open, so the whole panel is in view.
- **In the game's picture** - the corner map and which parts of the game's
  interface are hidden from the picture. With "The toolbar" hidden, two sliders,
  **Toolbar cut: higher / lower** (percent of the picture's height, 0 = as it
  always was), make the emptied strip taller above and below it, for a picture
  where bits of the statues' horns, hands or the globes' tops stay over the cut
  (a square 2048 picture at Safe Screen Percent 80 wants about 3 - 4 higher); a
  tick **Show the cut strip** paints the strip a see-through magenta so its edges
  can be seen while tuning.
- **Monster plates** (once "Names over monsters") - the plate the game hangs over the monster you target. It stays the
  game's own: nothing is cut out of the picture or drawn again, only what the game is told about it changes. Its opacity
  and size; in first person a tick, *Plate over the monster's head*, that lifts it (or lowers it) in the game's own anchor
  call so that its lower edge hangs the *gap* (cm) over the monster's head whatever the distance - the game's own gap is
  the same few pixels at any distance, some 7 cm over a head 1.5 m away and 45 cm over one 10 m away - centred over the
  monster; without that tick a slider for its height on the screen; and a tick to take the plates of ordinary monsters off
  the screen (a champion's, a unique's, a boss's and the NPCs' stay). The plate has its own look, apart from the item
  labels on the ground: none of the Item labels sliders (opacity, size, size far away, at their items, stereo depth on
  top) moves, fades or sizes it, and its own sliders do nothing to the labels. It has the item labels' rules too:
  *size far away* (a monster 10 m off and farther gets that share of the size, 1.5 m and nearer all of it), *at its
  monster* (set at its monster's depth by the distance, as *at their items*) and a *stereo depth* of its own. The plate
  cut out and hung in the room as a layer of its own is still in the plugin, off: `[hud] monster_bar_room` in the ini.
- **Item condition figure** - the little knight at the top right whose sword, armour, bracers and boots go red as your
  items wear out (the game's own durability warning, shown from half worn; its widget is `DurabilityWarning` in the
  `HUDWarnings` panel). It hangs at the very corner of the interface, at the edge of the headset's view; in first person
  it can be moved (*left / right* and *up / down*, % of the picture), sized, or hidden. All at their defaults: where the
  game puts it. Needs the new D2R_DepthFog.fx in ReShade.
- **Toolbar (life, mana, belt) in first person** - one choice, *Toolbar type*: watches
  on the wrists (life and mana), the whole toolbar on the chest, low in front or on a
  forearm, not shown, or left in the picture in front of your eyes. It sets *Hide the
  game's interface* and *Where* together, so a place always works. F1 - F3 keep the
  toolbar in the picture where the game draws it; with a panel open (inventory, trade,
  menu) the game's whole interface is back in every view. The same choice, the plate's
  height and the ordinary plates' tick are on the *HUD* page of the settings panel in
  the headset.
- **Item labels on the ground** - opacity and size.
- **Low life: red heartbeat vignette** (native OpenXR, off) - while your life
  is under a threshold (30% to begin with) the edges of what you see tint deep red
  and beat like a heart, faster and redder the lower your life goes; it fades in
  and out, and is never there when you are dead, in a menu or in any other view.
  A colour over the picture's edges only: nothing is scaled, moved or shaken. All
  sliders: the threshold; the intensity just under it and at the lowest life (in
  between it follows your life); the red's saturation (grey to deep red); the
  vignette's size (how far in from the edge it reaches, as an angle of your
  headset's real field of view), its edge's softness and its shape (oval to
  rounded square). A *gentle* mode is slower and softer, and the beat can be felt
  in the controllers too (Controller vibration on), stronger the lower your life
  - with a strength slider of its own. The middle of your view stays clear.
  Needs the new D2R_DepthFog.fx in ReShade. The same keys are on the **Life** and
  **Look** pages of the settings panel in the headset (Settings tab of the skill
  window): switch it on and tune it with the headset on. Opening one of those pages
  changes nothing - no red, no buzz. The **Preview 5 s** button in the bottom bar
  (on both pages) shows the vignette as if your life were half way down and plays the
  beat in both controllers, with the rows as they stand, for five seconds; then it
  stops by itself. Pressing it again starts the five seconds again; leaving the page
  or closing the panel stops it. Apply saves, as on the other pages. On a PlayStation
  VR2 (SteamVR) the gentle beat is lifted to what its controllers show; `[openxr]
  haptics_motor` in d2r_vr.ini changes that (0 by the headset, 1 plain, 2 weak).

## World

![World](screenshots/settings_09_world.png)

- **Fog** - distance fog, where it starts and where it is full, falloff, a depth
  blur, the fog colour in caves, the game's own height fog. *Fog spares fire,
  spells and smoke* (test, off): a torch or a Fire Bolt in front of a far wall is
  no longer fogged like the wall (VR F4; read at the game's start). *Fog drawn inside
  the game's frame* (test, off; [render] fog_in_frame): the fog goes into the game's own
  picture before its fire, spells and smoke, which the game then lays over it - the
  sky and the void keep the fog as before (VR F4, an act's own fog colour; read at the
  game's start; over the spare when both are on). *Fog eased in, no hard ring*
  (off; `[fog] ease_in`, from D2R VR Unleashed): the fog fades in over its first
  40 units, no sharp edge round the clear ground at your feet - our effect's fog
  and the game's fog by our curve. *No fog in the River of Flame* (off;
  `[fog] no_fog_river`, from D2R VR Unleashed): its lava's own glow and haze stay
  the game's. *How that depth is
  set* (under *The game's effects measure depth from our camera*): in each pass
  as it is bound (as before), or once a frame where the game makes it (after
  bearstonem/d2r-pcvr: every pass - fog, ambient occlusion, particles, grass -
  reads the same depth); compare the two on the act 1 grass and the act 2 town. *Depth for the effects*:
**Our own, picked once** (the default) - the game's scene depth buffer is picked
once, kept until it goes away or the window or render size changes, copied for each eye before its
effects and bound once, so ReShade does not wait for the graphics card at every
effect pass - or **ReShade's own** (Generic Depth picks it; fine in a window that is
not square). A line under it says which buffer, how big and why it was last picked.
- **Distance blur** (off; `[render] distance_blur`) - the far picture blurred as
  through a pane of frosted glass (from Serg's fractal game): nothing nearer than
  *Blur starts at* (15 m) is touched, behind it the blur grows with the distance
  squared to its widest at *Full blur at* (50 m); *Blur strength* 1 = 2.5 % of the
  picture's height (0.4 by default). A tap nearer than the pixel is never taken in,
  so near edges stay sharp; the sky, the void and the interface are not blurred. It
  has no colour of its own: the fog keeps its look. Our effect's pass, with ReShade
  or without, whoever draws the fog; its cost is in the log's 10 s line without
  ReShade.
- **Render distance** - how many rings of rooms round the hero are drawn, and
  how far models stay visible.

The **Fog** group also has *Fix the game's lighting at a square or wide window*
(on): the game finds each light tile's depth range with a shader that is right at
a 16:10 window only, so at a square one lights vanished in hard rectangles; ours
does it right at any size (at 16:10 it gives the game's own numbers). Unticked it
works at once; ticked again it takes effect at the next start of the game. *... in
flat mode too* (on) gives the flat window the same fix (a little on a 16:9 monitor,
in full in a square window); the log tells the size the game draws at.
It works with and without ReShade (*No ReShade*); up to 0.189 it was bound only
through ReShade.

## Sky

![Sky](screenshots/settings_10_sky.png)

- **Sky** - a sky outdoors (drawn by our ReShade effect), clouds, slowly
  drifting clouds.
- **Arcane Sanctuary: its own stars all round** - in the Arcane Sanctuary the
  game's own star layers and clouds in every direction round the platforms
  (after bearstonem/d2r-pcvr; on). The pictures are made from your game's files
  when D2R VR Authentic Settings opens - *Arcane Sanctuary sky* on Home says how that went;
  *Make the Arcane Sanctuary sky now* there makes them again (after a game update).
  Under it *Arcane Sanctuary: fog fades into its sky* (on in the settings that come with the mod): the distance fog (World > Fog)
  in the Arcane Sanctuary too - the far platforms dissolve into the sky behind them (its
  dark and its nebula, not its stars). Off: no fog under that sky, the platforms sharp to
  the end, as before.
- **Day and night** - the sky follows the game's day and night, how dark the
  night sky gets, which game light counts as full day and full night.
- **Act 1 - Act 5** - per act (Act 5 twice: ruins and snow): brightness, the sky
  panorama and zenith pictures (your own work too: *...* picks one, *x* goes
  back to ours), the fog colour.

## Ceiling

- **Cave ceiling** - a stone vault over the black void in dungeons (first
  person), its relief, and what lights it: torches or any fire in the picture.
- **Light in caves** - the game's own light underground: how far the hero's
  circle of light reaches and how bright it is, and the light that fills the
  place (times the area's own, at least a set amount). For headsets that lose
  the darkest shades (an LCD such as Meta Quest).
- **Ceiling at least, metres over your eyes** (1, 0 = off) - whatever a room's
  height, the ceiling's lowest point stays that far over your eyes: where the
  floor rises, or your head is higher than your height set, it goes up with you.
- **Ceiling: <dungeon>** - each dungeon's own height, brightness, relief and
  stone picture.

## Weapon Adjust

![Weapon Adjust](screenshots/settings_11_weapon_adjust.png)

- **Shield (first person)** - *Shield strapped to the forearm* (on): the shield
  sits on the left forearm as the rig has it, not on the hand, and turns with the
  forearm; six sliders move it along and turn it about X, Y and Z. *Forearm turns
  with the wrist* (on): rolling a controller turns the forearm with it - a little at
  the elbow, all of it at the wrist - and *Forearm's share of the roll* sets how much
  the elbow end takes.
- **Weapon in hand** - follows the weapon your hero holds now; move and turn it
  in the hand, and where the left hand takes a two-handed weapon (one setting
  for all of them).
- **Staff** - right hand holds, left takes it with the grip and slides along
  the shaft.
- **Attack along the hand (A button)** - aiming along your hand; how far ahead
  bows, crossbows and staves aim; which hand holds bows and each weapon set.
  Five guards, F4 only, all on but the last: *Attacks never walk the hero* (every
  attack the plugin presses is pressed with the game's own Stand Still, and a
  click on bare ground gets it too, so with nothing under the point it is a swing
  or a shot in place; skills that move the hero and pick-ups are left alone),
  *No stray mouse clicks in the world* and *No stray walks* (a mouse button the
  plugin did not send, or a walk or run to a point out of a click on bare
  ground, does not reach the game - the hero no longer runs forward in the middle
  of a shot), *A shot along the hand never sends the hero after a monster*
  (before a pad cast the game looks for a target near the aim and takes Stand
  Still off the cast; that first look now finds none for a shot along the hand)
  and *An attack never runs the hero off* (off: a net for the run the game starts
  out of a pad cast).
  *Spear and bow: walk on as soon as the blow is out* (F4, off, EXPERIMENTAL -
  `[gameplay] move_while_attacking`): it changes the game. With a spear, polearm,
  javelin, bow or crossbow the left stick's walk goes on as soon as the blow lands
  or the arrow leaves, instead of the hero standing out the rest of the attack's
  animation (the game's own rule). The attack, its damage, mana, arrows and attack
  speed stay the game's - the next attack waits until the animation would have
  ended. In a network game the host's setting applies to everyone: hosting a
  TCP/IP game with it ticked, every hero in it (their next attack held by the
  host's server until the animation would have ended); joined to another's game,
  the tick does nothing.
  *Quick blow: the swing never stops the hero* (Mechanics tab, F4, off,
  EXPERIMENTAL - `[gameplay] quick_blow`): it changes the game. A plain attack's
  blow lands on the animation's first frame (about 40 ms after the press instead
  of a quarter to half a second), the hero walks or runs on through the whole
  swing, a touch is the game's own attack (only a two-handed cleave's further
  monsters keep the direct hit) and the monster touched counts as in reach (a wall
  still stops the blow). The animation's length and the attack speed stay the
  game's, unless *Quick blow: strike faster than the animation*
  (`quick_blow_faster`) is ticked too: then the next attack is let in as soon as
  the blow is out, no sooner than *the least wait between blows*
  (`quick_blow_min_ms`, 200 ms). Not for bows, crossbows, throws, Zeal or Fury.
  In a TCP/IP game the host's boxes hold for every hero in it.
  *Move during special moves* (Mechanics tab, F2 / F3 and F4, off, EXPERIMENTAL -
  `[gameplay] move_during_skills`): it changes the game. With W A S D (F2 / F3) or the
  stick (F4) the hero keeps moving during Zeal, Fury, Double Swing, Frenzy and the
  one-blow special moves (Bash, Stun, Berserk, Concentrate, Sacrifice, Vengeance,
  Power Strike ...). The skill keeps its number of blows, animation, attack speed,
  mana and damage; each blow goes to who is there when it lands - the monster before
  the camera in F2 / F3, the one your swing started on in F4 - or hits the air (Zeal
  and Fury: the game picks a monster in reach). Not for Charge, Leap Attack,
  Whirlwind, spells or kicks; Jab, Fend, Strafe and Smite not yet. Which box a swing
  goes by is decided by the skill: *The swing does not stop the hero* is the plain
  Attack and the Throw only. In a TCP/IP game the host's box holds for every hero in it.
- **Swing timer** (VR F4 and the monitor's F2 / F3, off - `[hud] swing_timer`): only shown, the game is
  untouched. Nothing is drawn until you attack - no ring means go. After an attack the game started, a
  ring in the middle of the view (`swing_timer_style` 0; 1 = a bar at the top) fills until the game lets
  the next attack in: red while its attack gate refuses one (a touch then says "too soon"), amber in its
  last five frames (an attack is kept for the animation's end), green in - then it melts away. Inside it
  (or rising over the bar) what the blow did: the life it took, a crit in gold, one swing's monsters
  summed, or miss / blocked / dodged / avoided (`swing_timer_numbers`). Single player or a game you host:
  exact; joined: the timer from your hero's animation, the numbers only when the host sends them (below).
  The monitor needs D2R_DepthFog.fx.
  A VR touch that did not become an attack says why in the same place (`swing_timer_reasons`, off since 0.231): shaft /
  handle / not the tip (where it met the body), slow / weak / short / push with your swing's number against
  the one it needs (3.1/5.0), wrong way, shield. Only told: what counts as a hit is the same.
- **Host: send the joined players what their blows did** (off - `[multiplayer] share_hit_outcomes`): you host
  a TCP/IP game - each joined player with this mod version gets his own blows' outcomes (hit, miss, blocked,
  dodged, avoided, the life taken, a crit) and his swing timer shows them as yours does. The roll and the
  damage happen on the host's machine only. Only the host's box counts (it is in the host's rules list).
  D2RLoader's plugin network, channel "HS"; a few bytes per blow; only shown.
- **Joined: send a touch when the host takes it** (VR F4, off - `[gameplay] swing_pace_joined`): joined to
  someone's TCP/IP game, your PC counts your hero's attack from his animation and sends a touch only when
  the host's game will take it: not while it would refuse one, held in the attack's last moments and sent
  as it ends. The attack stays the host's; single player and hosting are unchanged.
- **Melee: hit by touch, Direct hit, Quick strike, the shield bash** - moved to the Strikes tab (below), with the strike rules.
- **Bow** (F4, off) - *Draw the string with both hands*: the free hand's trigger
  (or its grip) at the bow's string, pull back along the line to the bow and let
  go; the game's own attack, or the pad button of a skill you pick (Magic, Fire,
  Cold, Ice, Exploding, Immolation, Freezing, Guided Arrow, Multiple Shot,
  Strafe), is pressed once and the arrow goes along your draw. The length of the
  pull adds nothing. *A press away from the string shoots nothing* (on). The grab
  zone's radius and shift and the least pull that shoots are sliders.
  *The bow's string and limbs follow the drawing hand*: the game's own bow, string
  and arrow follow the pull, for any of the 15 bow models; the arrow rest (a
  point in the bow hand's frame the arrow passes), keeping the arrow clear of the
  hand and forearm, *the bow lies along the line between the hands*, and *the hand
  that takes the string: fingers hooked on it* (the game's own draw pose, or a
  fist table; sliders for the curl and the thumb), and *the string is held at the
  fingers' first joints* (on): the nock, the arrow's line and the bow's turn along
  the hands start where the game's draw animation has the hooked fingers, not at
  the middle of the palm (the Amazon's right hand; sliders move that point).
  *Quiver: pick the arrow of the next shot* (`[bow] quiver`; on in the settings that
  come with the mod): the arrow skill is ARMED, as an armed melee skill is - the quiver's
  own choice, never written into the game's skill slots or onto the attack button A. Each
  release of the bow's string is then that skill (the game's own
  cast, mana and cooldown); with no bow or crossbow in hand it does nothing to any attack.
  With the string drawn, B arms the next arrow skill and A the previous (`[direct]
  quiver_next` / `quiver_prev`; past the last: the plain shot, disarmed) - only skills the
  hero has; *Quiver: energy orbs along the bow* (the same): an orb on the stave for the plain
  shot and one for each learned bow skill, the free hand's trigger at an orb arms it, the
  armed one's orb again (or the plain shot's) disarms. A bow skill the quiver of 0.174 and
  before left on the A slot is given back as the plain attack. *Arrow
  effects: fire, frost and arcane light on the arrow* (on), by the armed skill; *no mana for
  the armed arrow - shoot the plain arrow* (on), and the effect goes out while the mana
  is short; *Arrow effects: out at the release* (on, `[bow] arrow_fire_cut`) puts the effect out
  when the shot goes, not when the game hides the arrow in the hand, with *... after, ms*
  (`arrow_fire_cut_ms`, 0 = at the release, up to 2000) for a moment of it on the shot
  arrow - it lights again on the next arrow; *Quiver: show the chosen arrow skill in the mana medallion* (on, `[bow] quiver_icon`):
  the armed skill's icon lies in the mana medallion on the wrist like an armed melee skill's
  (full while the hero can pay the shot, faint when not; nothing armed: none), sized and placed
  by the *Skill icon in the mana* sliders on the Strikes tab. The crossbow has no quiver and no
  draw: its shots stay the game's plain attack.
  *Quick release* (experimental): moves the game's arrow-making
  frame of the hero's bow attack earlier (frame 2 by default) - the arrow, its
  damage and its mana come about 0.2 s sooner inside the same attack; the
  animation and the attack rate stay. Offline only; put back exactly when off.
- **Throws** (F4) - *Throw a javelin with a throwing motion* (off): hold the right
  trigger, swing, let go; with Controls without BodyWalk the right **grip** does
  the same (*throw by the grip*, on). The throw is the game's own attack, aimed
  along your hand's motion; *Throws use the Throw skill by themselves* (on);
  *Throw auto-aim* (15 degrees, 0 = off) snaps the aim to a hostile monster in a
  cone round the line of your hand; *Throwing potions: how far* (800 %) and when
  the game's own throw happens; *explode where and when the potion lands*
  (experimental, off); *Throwing potions: our potion flies, the game's throw is
  hidden, the explosion where it lands* (experimental, off): one tick for a
  potion that only yours is seen - your potion (the weight model's) flies the
  whole trajectory, the game's own flying potion is not drawn (*The game's own
  flying potion is not drawn*, experimental, off: only what is drawn, never the
  game's missile, damage, stack or explosion) and the game's explosion happens
  where yours lands; *Throws are pressed with the game's Stand Still* (on).
  With Weapon Weight on, how far a throw goes is worked out by the weight model.
  *Quick throw* (experimental, a change of the game's timing): the same for a
  throw - the missile of a javelin, knife or axe is made at the start of the
  throw animation (a slider) instead of about 0.36 s in; a throwing potion keeps
  the game's timing unless *Quick throw: throwing potions too* is ticked.
  *Javelin quiver* (on; native OpenXR with Controls without BodyWalk): with a
  javelin or throwing weapon and a skill it allows learned, reach a hand behind a
  shoulder and tap its trigger - the right hand steps to the next skill of the
  throw, the left to the previous one (two pulses: back at the plain Throw).
- **Crossbow** - the shot line and the left hand's place; in VR F4 four ticks for the
  left hand (from d2r-pcvr): *left grip lets go cleanly*, *left wrist follows the
  controller*, *take the grip right after a swap*, *left palm under the drawn barrel*
  (with *palm below the barrel, cm* and *palm behind the limbs, cm*). The shot is not
  changed by any of them. *Pass it from hand to hand*, *Its barrel along the controller*,
  *left hand on the game's own fore-grip* and *the left hand closes on the stock* are NOT
  FINISHED and off in the settings that come with the mod: in a test (2026-10-18) the
  crossbow's grip was still off and the hand-over did not work, to be fixed later
  (docs/KNOWN_ISSUES.md). What they are meant to do: pass the crossbow by taking it with the
  free hand at the fore-grip and letting go with the other (or a new squeeze of the free
  hand's grip near the holding hand's, within 25 cm); lay it by its own drawn barrel along
  the controller instead of a bone axis, which tilted it about 34 degrees up and a little
  aside; and put the hands on the game's own roles - the holding palm on the trigger grip
  at the back, the support hand on the fore-grip under the prod. The old crossbow settings
  ship.
  The shot line (*shot line, tilt* / *turn*) on the author's rig, 2026-10-16 (light
  crossbow, gun frame): bolts fly straight with tilt 0 / turn -46, and go left with
  turn 0. The drawn barrel itself lies about 34 degrees above the controller's forward
  and 4-10 degrees to the side - near the old 30-34 / 15. The -46 / 0 line points about
  60 degrees into the ground, but its heading on the ground (all the game's aim uses)
  matched the barrel's within a few degrees in the usual hold (median 1, 72 samples);
  raised or rolled, the two parted by 10-90 degrees.
- **Spears, polearms, two-handed axes, maces and swords** - the left hand takes
  them with the grip.
- **All 17 kinds** - green = adjusted; click one to edit it.

## Strikes

Everything that decides whether, and how, a touch of your blade becomes an attack, in one place (F4, hit by touch). The settings and their ini keys are the same as ever - this
tab holds what used to sit in Weapon Adjust's *Melee: hit by touch* group, and the touch's debug ticks are repeated at the bottom (the same keys as on the Debug tab; ticking one
ticks the other). The blade's geometry stays in Weapon Adjust and Debug.

- **Hit by touch** (F4, off) - the blade you swing through a monster's body picks the target and the moment of the game's own attack (the attack button is pressed on the
  contact, the monster you touched is its target). The game's animation, reach, hit rolls and attack speed stay the game's. *The least blade speed that hits* (0.8 m/s)
  and *how far the blade moves to start a stroke* (8 cm) are sliders - the tick and the two sliders are on the settings panel in the headset too (page Melee); a monster is hit once per stroke, allies and monsters behind a wall are left alone. *Thrown weapons
  hit by touch too* (on with it): a javelin, knife or axe swung through a monster is the game's Throw at it, point blank; potions never.
  *The trigger does not attack* (on with it; also on the headset panel's Melee page; the tick is the way back): a trigger that attacks lets you skip the swing and just pull it, which is a bug of hit by touch.
  With the plugin's own controls (Controls without BodyWalk) and hit by touch swinging a weapon, the trigger's attack is not passed to the game - only the blade's touch attacks. That is every weapon the touch
  swings: melee weapons, bare hands and throwing weapons (the touch or the throw gesture throws them); only a bow and a crossbow keep the trigger. Spells and skills on the other buttons are as they were.
  Only our own controller press is withheld, and every other output the trigger is bound to works. The trigger works as ever where hit by touch does not run (no tracking, a menu or panel up, another view,
  a throwing weapon with its touch off, a throwing potion). With BodyWalk's own input the trigger is BodyWalk's and this cannot reach it. The log says what it decided.
- **Which contact counts as a strike** - rules on top of the swing engine, for every kind of weapon (single kinds can be switched off in the table). They only decide whether
  a contact counts as an attack: the game's attack, damage and rolls are not touched, nothing is scaled; a refused contact does not use the monster up, so the next blow
  counts. *Toward the monster* (on): the point of the blade that touches must be moving toward the monster - the angle between its velocity and the line to the nearest point
  of the monster's body axis is under *how far off the line to it still counts* (60 degrees). An overhead blow down, an uppercut from below, a sideways sweep into the
  monster and a thrust count; the wind-up (the head going up and back, away from a monster in front of you), the pull-back after a blow and a graze along its side do not.
  *Only the head of the weapon strikes* (on, for maces and scepters): the contact must be on the outer part of the blade (*the head is the outer 40 %*), not the shaft or the
  handle. *A swing must be big enough* (on): the head must have travelled at least the kind's amplitude in the stroke before it touched - a real swing, not a flick or a tap.
  *Piercing weapons: least swing amplitude, cm* (8) is the base - a dagger's or a spear's short jab counts; *Edged weapons: x piercing* (1.4, 11.2 cm), *Blunt weapons: x piercing*
  (2, 16 cm - a hammer needs a real swing, a shove of the head into the monster over that distance counts too) and *Staffs: x piercing* (1.75, 14 cm) multiply it, and the
  cm they make is in each label. A stroke begins only after the blade has moved *how far the blade moves to start a stroke*, so an amplitude under that adds nothing.
- **Each kind of weapon** - a table, a row for each of the 15 kinds the touch swings (bows and crossbows are shot, not swung): *Swing x* (the kind's own amplitude factor, 0 =
  follow its family), *= cm* (what that comes to), *Speed* (its own least blade speed, m/s) and *Start cm* (its own start distance; 0 = the general one for both), and two
  ticks, *Toward* and *Head*. Click a number, type, press Enter.
- **Thrusts: a poke along the blade** (F4, on; `[gameplay] melee_thrust`) - *A thrust counts*: for the weapons that pierce, a stab - the blade moved along its own length,
  point first - is a hit of its own kind with its own two numbers, apart from a swing's: *Thrust: the least speed that hits* (0.8 m/s; a poke reads about 1 m/s, a swing's
  tip 2-6; `melee_thrust_min_speed`) and *Thrust: the least distance along the blade* (5 cm; `melee_thrust_cm`). So a short quick stab hits, while a swing still needs its
  usual speed, start distance and amplitude. *Thrust: how much of the movement is along the blade* (70 %; `melee_thrust_along_pct`): the part of the point's path that must go
  forward along the blade (and it must still go forward at the touch) - a swing, whose point goes across the blade, never reaches it. *Thrust: the least acceleration* (0 = not
  asked; `melee_thrust_min_accel`, m/s²): the PEAK acceleration of the point along the blade over the thrust - the burst that started it, not the value at the touch, where a jab
  already coasts - so a sharp jab (tens of m/s²) counts and a slow push (a few) does not; about 10 - 15 separates them. The log tells every thrust's speed, cm, part along the
  blade and peak acceleration (the first ones always, every one with *Draw the capsules of Hit by touch*) to tune the numbers from. Which weapons thrust: the game's own data,
  the weapon's attack class (the one the game animates it with) - 1ht (daggers, javelins, throwing knives) and 2ht (spears, tridents, pikes); where it cannot be read, spears,
  daggers and javelins. *Toward the monster* and *the head* judge a thrust as they judge a swing; a pull-back or a stab beside the monster does not count. A monster is hit
  once per thrust, and one movement that is both a swing and a thrust hits once. Only whether a contact counts - the game's own attack is pressed. Unticked: as before.
- *Thrust debug: the last thrust's numbers over the weapon hand* (off; `[debug] thrust_debug`) - to tune the thrust in the headset: a plate over the weapon hand shows the last
  TOUCH (a thrust's contact with a monster: COUNTED in blue, or REJECTED in orange naming the threshold that failed - not straight, too slow, too short, no accel, not toward the
  monster, not the head) and the last JAB, touching or not (its peak speed, cm along the blade, straightness and peak acceleration, each beside its threshold - green passes, red
  fails, "(own)" = the kind's own number - and whether it would count), so a real jab can be read before a monster is near. The blade is drawn (as with *Draw the capsules of Hit
  by touch*) and turns BLUE (counted) or ORANGE (refused) for a moment after each thrust - the thrust's own colours, apart from the swing's green / red; the log gets a
  "thrust debug:" line per thrust and per jab. A drawing and a log only. Live, F4. *Thrust debug: only the thrusts* (off; `[debug] thrust_debug_only`): only the forward thrusts
  are shown - the swing's colours, marks and log lines are left out, and a swing or an overhead blow is neither on the plate nor tinted nor logged.
- **Thrusts of each kind** - a table, a row per kind: *Thrust*, a tick (`melee_thrust_on_<kind>`): ticked, the kind thrusts. Spears, daggers, javelins and throwing weapons are
  ticked to begin with - the kinds the game's own data thrusts with (1ht / 2ht); tick a sword or a polearm for its tip. (An older `melee_thrust_<kind>` = -1 / 0 / 1 is still read while
  the tick is not written.)
  *Speed*, *Cm* and *Accel* (that kind's own thrust numbers, 0 = the general ones; `melee_thrust_min_speed_<kind>`, `melee_thrust_cm_<kind>`, `melee_thrust_min_accel_<kind>`).
- **Melee skills armed by their button** (F4, off; `[gameplay] melee_skill_armed`) - *A melee skill's button arms it: every hit is that skill*: a pad skill button (B, X, Y, RB, with or
  without LT) whose slot holds a melee attack skill no longer casts it - its press ARMS the skill, like the bow's chosen arrow skill (a short buzz in both hands). Every touch of your blade is
  then the game's attack with that skill - its mana, cooldown, weapon check and animation are the game's, the touched monster its target, one touch one cast; a touch the hero cannot pay is the
  plain attack and the skill stays armed. The same button again, or one with the plain attack on it, disarms. The tick, and the icon's tick below, are on the headset panel's Melee page too. The skills are the ones the game's Skills.txt gives melee range (h2h): the
  Barbarian's Bash, Stun, Concentrate, Berserk, Frenzy, Double Swing; the Paladin's Zeal, Smite, Sacrifice, Vengeance, Conversion; the Amazon's spear skills; the Druid's Maul, Fire Claws,
  Hunger, Rabies, Fury, Feral Rage; the Assassin's martial arts; Poison Dagger; Cleave - each with its own tick under *Armed by its button:* in the same group, a row of ticks per class (`[melee_armed] s<skill>`,
  ticked by default). There too, unticked by default, the four that move the hero: Whirlwind, Leap Attack, Charge, Dragon Flight - ticked, a hit by touch is the game's own cast of it at
  the touched monster (the hero whirls, leaps, charges or flies to it, and you with him; Stand Still is not held for it). An unticked skill, spells, buffs and warcries cast from their
  buttons as ever; a bow, a crossbow or a thrown weapon is not touched. Needs the plain attack on the attack button (A).
  - *Show the armed skill in the mana medallion* (on; `[gameplay] melee_skill_armed_icon`, under the tick above): the armed skill's icon - the game's own, as the skill panel shows it -
    lies on the bottom of the mana medallion on the wrist, under the liquid, cut to a circle inside the glass. Full while the hero can pay the next hit; half see-through when he cannot (the
    next hit is the plain attack), bright again when the mana is back. Nothing armed: no icon. Needs the hand vitals as the medallions (the glass orbs look, the medallion shape) and the skill
    icons made from your game. Unticked: the medallion as before.
  - *... for ONE blow: the next hit is the skill, then plain hits* (off; `[gameplay] melee_skill_arm_once`, under the tick above): the button arms
    its skill for the next blow only - the first touch the game casts as the skill spends it (the icon goes), the hits after it are the plain attack
    until the button is pressed again. Too little mana: that hit is the plain attack and the skill stays armed. Not used within *One blow: disarmed when
    not used within, s* (`melee_skill_arm_once_s`, 3; 0 = never) it disarms with a soft buzz. Nothing is cast without a swing. Unticked: every hit is
    the armed skill, as above.
  - *Skill icon in the mana: size, % of the inner circle* (87.5), *depth, % (100 = the bottom)* (100), *opacity, %* (100) and *opacity when the mana is short, %* (35)
    (`[gameplay] melee_skill_armed_icon_size_pct`, `_depth_pct`, `_opacity_pct`, `_faint_pct`; live): the icon's size against the glass dome's foot; how deep it lies - 100 on the floor
    under all the liquid, 0 as high as the dome lets a circle that wide lie, its rim just under the glass (the bigger the icon the less room over it; at 100 % size only the bottom);
    and how solid it is with the mana for the next hit and without (0 = it goes out until the mana is back). The bow's chosen skill's icon uses the same four. The defaults are the
    icon as it first was.
- **Two weapons: Double Swing by the hands** (F4, off; a Barbarian with a melee weapon in each hand) - *Double Swing by the two hands*: the first hand's touch on a monster is the game's normal attack;
  when the other hand then touches the same monster within *the other hand within, ms* (700) the second strike is the game's own Double Swing instead - its pad button is pressed once and the monster
  you touched is its target, the way the shield bash casts Smite. The skill has to sit on one of the pad's ten skill slots, the hero has to have a level in it and the mana for it (the game's own
  numbers); otherwise the second touch is a normal attack too. *The skill pressed first*: with Frenzy on a slot as well, which of the two. The swings, damage, animation and mana are the game's.
  The log says every decision once. *Double Swing as a combo: every blow after the first* (off, `[hands] double_swing_combo`): no pairs - the first touch on a monster is the normal
  attack and every following touch on it (either hand, within the window of the last one) is the dual skill: normal, double, double...; another monster or a longer pause starts again.
- **Direct hit** (experimental, off, offline only) - the touch calls the game's basic attack itself - no animation, no walk-up, no attack-rate wait.
- **Quick strike** (experimental, a change of the game's timing) - the game lands a melee blow at an action frame of the attack animation (a Paladin's sword: frame 7, 0.28 s
  in); this moves that frame to the start (a slider, 1 by default) so the blow lands about a quarter of a second sooner inside the same attack. The animation's length and the
  attack rate stay. The melee rows of the hero's class and the Paladin's Smite, never the bow, throws, spells or kicks; offline only; put back exactly when off.
- **Shield bash** (off) - *Shield bash casts Smite*: with Smite on a pad skill slot, a hard bash of the shield through a monster casts one Smite at it. *The least speed*
  (0.8 m/s) and *how far the shield moves to start a bash* (8 cm) are the bash's own numbers, apart from hit by touch's.
- **Strike statistics** (on, `[stats] strike_stats`, live) - *Count my strikes*: in F4 every blow hit by touch hands to the game is counted, this game and all time,
  per hero and per weapon (the base item): how many, the speed where the blade touched (average, best) and the strike's force in N s (average, best; when the weapon has
  weight), and the swings that touched a monster but landed nothing (too slow / the rules). Kept in *Saved Games > Diablo II Resurrected > D2R VR Stats > strike_stats.txt*
  (the heroes' names stay there, never in a log or a report); delete it to start over. Counting only.
- **Debug** - *Draw the capsules of Hit by touch* shows what is tested and why a contact did not count. The blade, the trail and the marks are green only while a contact would
  count; at a contact that was refused there is a ball on the touching point, an arrow along its way, a thin line to the nearest point of the monster's axis, and the monster's
  capsule tinted: **red** - not toward the monster (**blue** with *Not toward the monster in red* unticked), **amber** - the swing too small for the kind, too slow where it touched, or
  never a stroke, **grey** - not the head. A contact that counted leaves green marks and the monster's own red flash. The log says why, a line for each refused contact (the
  kind, the angle, the speed or the amplitude). Also: how long the marks stay, *Draw what casts skills* (the shield bash) and the blade's length, thickness and direction.

## Weapon Weight

F4 with the arms on the controllers, off by default (being tested).

- **Weapons have weight** - a melee weapon held alone is heavy: it lags behind
  a hard swing, a two-handed one wants both hands, a spear held by its end is
  slower than held where the game holds it. **Weight** (% of the real mass; 50 to
  begin with, 100 = the real mass) and **Hands' strength**.
- **A grip holding the weapon blocks no button** (off; `[weight] weapon_grip_no_chord`) - you hold the weapon by its
  grip, so it is down the whole fight. Ticked, such a grip (or one another gesture holds) is no one-grip modifier: the
  right grip on the weapon does not keep the right A / right trigger from their A / RT skill slots (a skill there casts
  with the weapon held), and the off hand's grip on the shaft does not make the skill wheel's grip + stick click chord.
  (Two grips held mean nothing anyway.) Unticked: as before.
- **Gravity feel** (ticked) - the weight is gravity, not a drag: the wrists are
  soft near the line of your controller, so a sword held out level sinks a few
  degrees, a polearm or a two-hander in one hand sinks a lot (two hands hold it
  much better), a swing down is helped by the weight and lifting up is slowed by
  it, a dagger hardly feels it - and a hard cut is still followed. **Gravity, %**
  (100 = the real 9.8 m/s2; 0 = no gravity, only inertia: the weapon lags the same
  way up and down) and **Damping, %** (100 = nearly critical; the damper follows
  your controller's speed, it is not a drag) are live. Unticked: the old stiff
  wrists, where the weight showed only as a lag (Gravity and Damping still work).
  A weapon you let go always falls at the real g.
- **Taking and passing** - a hand holds the weapon while its grip is
  squeezed, where it closed on the shaft; let a grip go and that hand lets go,
  the other keeps it. Let both go and the weapon falls to the floor: take it up
  there, or squeeze the grip of the hand the game holds it in, away from it, and
  it flies back into that fist. A new weapon sits in the game's hand until you
  first let that grip go. How near a grip takes it, and where the fist sits
  round the shaft. **The second hand slides along a long shaft** (ticked): with
  two hands on a staff, spear, polearm or two-handed sword, axe or mace the first
  hand holds where it took it and the second, while its grip stays squeezed,
  slides along the shaft with its controller (as the left hand did on a staff
  before); off the end of the shaft, or pulled away from it, it lets go.
- **Keep the weapon's two attach bones apart (the staff is not flat)** (ticked) - the
  game lays a two-handed weapon (a staff, a spear, a polearm, a two-handed sword, axe
  or mace) along the line between its two attach bones, one on each wrist. A weapon
  with weight is drawn where the model has it, and with both bones put in one point
  that line has no length: the weapon is drawn squashed flat along its length - the
  staff as a dark disc, with the grip and the red line right. Ticked, the second bone
  is kept 40 cm (`[hands] carry_cm`, in the ini) along the weapon's own axis from the
  first, as it always was for a weapon in hand; the weapon keeps its length and lies
  where the model has it. Unticked: both in one point. The log says once for each
  weapon what the game's own two bones look like.
- **Grip fit (the hand on the shaft)** (ticked) - a hand that *takes* the weapon
  (it closes its fist on the shaft: the second hand, a hand that takes it over from
  the other, the game's hand taking it up again) sits on the shaft like the base
  grip: the middle of its palm goes onto the shaft's axis - the red line - at the
  place it took it, the line through its knuckles is laid along the shaft (the roll
  about the shaft stays your controller's), and its fingers close round it as you
  squeeze the grip - also with "Free hands make a fist" off (unless the fingers tick
  below gives them the game's own grip pose instead). **The taking hand sits on
  the shaft like the game's own grip** (ticked): the game's own pose of the hand it
  holds the weapon in is the reference - how far its palm stands from the axis (across
  the hand and out of the palm) and how its knuckle line leans to the shaft is measured
  live, and the taking hand is given the same, so the two hands sit on the staff the
  same way (unticked: the palm exactly on the axis). **The taking hand's fingers take
  the game's weapon-grip pose** (ticked): the fingers and the thumb of the hand that
  takes the weapon get the pose of the hand the game holds it in - wrapped round the
  shaft, the thumb on it - read off the game's own animation and put on the taking hand
  mirrored as that hand needs (in the hand's own frame, whichever way the rig labels
  its bones). It is held as it is while the hand holds the weapon - your squeeze no
  longer closes the fingers - and they open as the hand lets go or hands the weapon
  over; "Free hands make a fist" has nothing to say about a hand that holds the weapon.
  The same for a staff, a spear or a sword in two hands (whatever the game's hand does
  on that weapon), either hand taking it, the left taking over from the right. During a
  swing the pose stays the one read while you were calm. Unticked: the fingers close
  with your squeeze as before. The fist sliders above
  decide *where along the shaft* a hand takes it. **Live correction sliders, one set
  for each HAND - Right hand and Left hand**, whatever state it is in (the game's hand
  as placed - its base grip is the game's own, these only move it from there; or a hand
  that took the weapon, on top of the fit; carrying it or not; one hand or two). X, Y, Z
  in cm and the rotations X, Y, Z in degrees are in the **shaft's own frame at the
  place the hand holds it, turned as the hand holds it** - so a fix found for one
  grip is right at any roll of the wrist: X along the shaft (+ toward the tip), Y
  across (+ toward the fingertips), Z up (+ out of the palm); rotation X is the roll
  about the shaft, Y the tilt about the across axis (the fingers up or down), Z the
  tilt about the up axis (the fingers sideways). The same numbers on the two hands make
  mirror images. The base hand's corrections are part of how it is drawn, so a hand that
  took the weapon copies them (while "like the game's own grip" is ticked). The weapon
  never moves with these sliders, only the hand (the arm reaches to it again, the
  fingers follow). All zero and the hand just sits on the shaft. With [debug]
  phantom_ray on (*See it*) each fitted hand shows a yellow dot where it takes the
  shaft, a green ring where its palm really is and a white line between them: they
  coincide when the arm reaches and the corrections are zero. The log says, once per
  take, how far off the shaft the palm was and how far off the shaft the knuckles
  lay, and what it was laid like. Unticked: the hands are drawn at the controllers
  as before (and "Free hands make a fist" alone decides whether they close).
- **A dropped weapon** - what becomes of a weapon you let go, once it has landed:
  *Lies on the floor* (as before), *Goes to the back* (the default) or *Vanishes*.
  After **Delay on the floor** (0.6 s) it disappears from the floor and, on the
  back, hangs there: a staff, spear, polearm, javelin or any two-handed weapon
  diagonally across it with the tip over the shoulder, a one-handed one low across
  the back; it follows his body and shakes not. Vanishing, it is not drawn at all.
  The game's weapon stays his equipped one either way. To take it back: reach a
  hand to where it hangs - **Take zone at the weapon on the back** (25 cm) from
  its wood, anywhere along it - or behind either shoulder, and squeeze the grip:
  the weapon flies into that hand, and the controller gives a short pulse as the
  hand enters that zone (a pulse strength slider; needs the haptics box); that
  grip is the weapon swap only while nothing is away. A squeeze that takes
  nothing is told in the log, with how far the hand was. **The grip of any free hand calls it back** too,
  squeezed anywhere (the game's hand always does; untick it and only the game's
  hand and the shoulder do). A weapon that is away strikes nothing. Live sliders
  (x, y, z in cm, pitch, yaw, roll in degrees) place it on the back, one set for
  long weapons and one for short ones.
- **See it** - the red line along the shaft, where a grip can take it. It is the
  weapon's own bone as drawn - the same line and the same ends as the cyan
  capsule of hit by touch (a short staff's wood is 1.3 m, 0.66 m each way of the
  bone) - so a grip takes the weapon where the staff is. It is measured against
  the drawn weapon on every pose, with one hand or two, walking or standing, to a
  fraction of a millimetre; the log says if it was ever more than 1.5 cm off, or
  could not be measured.

With it on, Weapon Adjust's staff and two-handed left-hand settings give way to
it (`[hands] staff_free_left` and the other two-handed settings stay as they
are for when this box is off).

The grips still do their other jobs: a grip next to the belt is a potion, not a
weapon (a hand with a bottle in it, or one lit to be taken, takes nothing), and
a grip behind a shoulder is the weapon swap (that hand takes no weapon; the
swapped-in weapon sits in the game's hand as a new one). Letting the weapon
hand's grip go to press it again behind the shoulder lets the old weapon fall
for that moment. With "Controls without BodyWalk" a grip that holds the weapon
is taken from the layout, so it does not turn the same hand's buttons into the
grip chords (B stays B). It works with BodyWalk's tracking and with native OpenXR,
with or without "Controls without BodyWalk" - and only in first person (F4):
in any other view, or with the box off, nothing here acts.

A javelin or a throwing weapon in the right hand follows the same rules (held
while the grip is squeezed, let go it falls and lies, the grip squeezed again
calls it back). The one exception: with the throw gesture's "throw by grip"
(Weapon Adjust > Throws), a grip let go as a throw lets the weapon's model leave the
hand and fall with the motion it had, like a drop - but it does not lie on the
floor or go to the back. The game throws a missile of its own, so a model
flying on beside it would be a second weapon: **A thrown weapon's model**
(*Vanishes when the game throws*, the default): the model is gone the moment the
game takes the throw, and the hand stays EMPTY - the weapon is not drawn - while
the game's own throw animation plays (**The hand stays empty while the game
throws**, at most 0.9 s: it never stays hidden if the animation signal is lost);
then the game's next one is in the hand. If it was the last one the game takes it
out of the hand anyway. **The model flies out of the hand this long** (0 by
default) lets the model first FLY OUT of your hand along the throw (with the
speed your hand gave it) and hand over to the game's missile when it is up, or
that many milliseconds after the release, whichever comes first.
*Flies on until it lands* keeps it falling until it lands, the game's throw
animation is over, or **A thrown weapon's model flies at most** (3 s) from the
release. If the game refuses the throw (no Throw skill on a pad slot, nothing to
aim at), the model's flight is all there is and it ends by landing or that time
either way. The game's own missile flies and hits as ever.

A throwing **potion** is the exception: **Your potion flies all the way to its
landing** (ticked): its model is not handed over to the game's missile when the
game takes the throw; it flies the whole thrown trajectory and breaks at its
landing (gone, the next potion in the hand), or after **A thrown weapon's model
flies at most**. The game's own flying potion is drawn too unless you tick *The
game's own flying potion is not drawn* (Weapon Adjust > Throws, experimental).

**How far a throw goes** is worked out by the weight model, not by the hand's
raw speed: the weapon's peak velocity in the last 0.15 s before the release,
as the hand really moved it, against the weapon's weight (a light knife or
javelin leaves fast, a heavy axe or polearm slower: the same swing goes far or
short), flown over the real ground. A real arm throws a few metres, so
**Throws: how far** (800 %) scales the horizontal part of that velocity (the fall
stays real), and **Throws: the farthest** (48 cells, the most the game's own aim
check allows; about 26 m at 0.55 m a cell) holds the landing. The throws of
weapons and potions (Weapon Adjust > Throws) land where this says while Weapon Weight is on.

**Hit by touch** follows the weapon as it is drawn: the hand that carries it
swings it (passed to the other hand, that hand does), and a weapon no hand holds
- falling, tipping over, lying on the floor, flying back - strikes nothing.

**Flail: the head on its chain (F4)** - its own tick, with or without the weight above. **A flail's
head swings free on its chain** (off): with a Flail, Knout, Scourge, Khalim's Flail or Khalim's Will in
hand the spiked head hangs on its chain, swings out and lags as you move the hand (and your body in the
room - not the hero walking by the stick or a snap turn), and settles when you stop; a hit by touch makes
it bounce back off the monster. It is the game's own model with its chain's bones moved, nothing drawn over
it. With hit by touch the BALL strikes, not the handle: a sphere the size of the model's head where the chain has it, judged
by the ball's own speed and way (a swung ball hits, a limp one does not); the attack it presses is the game's own. Live sliders: **Flail:
damping** (100 % = a free swing halves in about 2 s), **Flail: how much the hand swings it** (100 % = real,
0 = carried stiffly), **Flail: bounce off a hit** (100 % = back at about a third of its speed, 0 = none).
**Flail: the ball's weight** (100 % = the model's own): heavier, a swing carries on longer, a hit turns the ball back less (it pushes through), and
with *Weapons have weight* on the whole flail is heavier by the ball's part of it (about nine tenths), so it lags behind the hand and sags more.
Off: the chain keeps the game's animation, as before. `[flail] chain`, `damping_pct`, `swing_pct`, `hit_pct`, `ball_weight_pct`.

## Fists

![Fists](screenshots/settings_12_fists.png)

Per class: how far the hero's fingers close when you squeeze the controller's
grip, and when you let go.

## Auto-target

*Disable auto-target for spells* (on): in first person a spell that flies - Fire
Bolt, Charged Bolt, Bone Spear, Frozen Orb... - goes where your hand points, as
every attack does, and the game's auto-target and aim assist are off for that
cast. Spells placed on the ground, summons, curses and auras keep the game's
targeting. Below, a tick for each spell keeps the game's auto-target for that
one - for spells that seek their target themselves (Guided Arrow, Chain
Lightning and Bone Spirit are ticked).

*Aim spells by the drawn hand or staff* (on, VR first person F4): the line a
spell goes along comes from the hero as he is drawn, with no correction slider: a
staff, wand or orb in hand aims along itself, toward its head (with the weapon's
weight on: along the shaft as your grip holds it); with none, the hand's fingers
(wrist to middle knuckle) - or out of the palm when the fingers point up or down.
A staff held upright aims with its hand. A bow, crossbow, javelin or throwing
weapon keeps its own line. Off, or with no fresh pose: the controller's own line
and the *aim correction* sliders, as before. After d2r-pcvr (bearstonem, MIT).
With both hands on a staff (the weapon's weight on) the line runs along the staff
between them, from the rear hand to the front one. How far out the spell's point
goes (finer steps the farther): a staff its two *Staff aim point* sliders, a wand
or orb *Wand or orb aim point* (20 cells), bare hands *Bare hands aim point* (5)
(Weapon Adjust > Staff: aim point and correction; below 3 = the game's own point).
Debug > Aim rays > *Spell's ray* shows where it goes, live: green from the model,
orange the old line, to the floor (a full ball) or 8 m out (a ring).
*Aim spells along a melee weapon too* (Auto-target, under the tick above,
`[hands] spell_aim_weapons`; off; VR first person F4): a sword, axe, mace, club,
scepter, dagger or claw - and a two-handed sword, axe, maul, spear or pole-arm -
aims spells the way a wand does: from the grip along the drawn blade toward its
point (the line hit by touch's capsule lies on; a dagger's point is the model's
own side; with the weapon's weight on, as your grip holds it, and with both hands
on it, between them). Its spell's point goes as far out as a wand's (*Wand or orb
aim point*). A shield never aims; a bow, crossbow, javelin or throwing weapon keeps
its own line. Only where the game's own spell is aimed - the touch, Direct hit and
every blow are unchanged. Off: the weapon's hand aims by its fingers, as before.
*A staff held upright aims along the arm* (Auto-target, under the tick above,
`[hands] staff_upright_arm`; off; VR first person F4): a spell lands on a point on the
ground, so only the line's heading counts, and a staff held upright has almost none - a
few degrees of tilt and wobble. Ticked, near upright the arm aims, from the drawn
shoulder through the drawn hand; as the staff tilts away from upright its own axis
takes over, smoothly (*Arm aims alone within* 10 degrees off upright, *Staff aims
alone from* 30). A staff tipped toward a side sends the spell that way; an upright one
goes where the arm points. A wand or orb as before. *Spell's ray* draws the arm in
light blue, the ray green to blue by the arm's share. After d2r-pcvr 787f820
(bearstonem, MIT), whose switch is a hard one at 35 degrees from flat.
*A spell's aim distance follows how far the arm is stretched* (Weapon Adjust >
Aim distance by the arm, `[bow] aim_distance_by_arm`; off in the program, on in the
settings that come with the mod since 0.171; VR first person F4): as in flat Diablo, where a click near the hero spreads Teeth wide
and a far one keeps it in a tight cone - an arm held at the body aims the spell near
(*Aim point with the arm at the body*, 3 cells), an arm stretched out along the aim
aims it at the weapon's own distance. Spells only: a wand, an orb, bare hands, a staff
with one hand on it; a staff held in both hands always aims at its far distance, and a
bow, a crossbow and throws keep their fixed distance.

## Vibration

Pulses in the controllers (native OpenXR, VR first person F4). They only watch the game:
nothing of it changes. The headset's Settings tab has a Vibration page with the main ticks.

*Controller vibration*: a short pulse in the hand when a blow of yours lands, a belt
potion is taken or drunk, the laser clicks on a menu, or you pick something up or open
it; *Vibration: strength* scales every pulse. *A channel of its own for each hand* (on:
each controller's motor has its own vibration action, so a pulse cannot go to the other
hand), *stop each pulse on time* (on: a pulse is stopped by its own call when its time is
up, even while the game loads - some controllers buzzed on past a short pulse) and *the
controllers' motor* (by the headset's name; weak for a PlayStation VR2, whose Sense
controllers do not show gentle pulses: they are lifted). *Valve Index frequency (Hz)*
(170): Index controllers stayed silent because every pulse went out without a frequency,
which SteamVR plays there as 0 Hz; an Index hand's pulses are now sent at this frequency.
Every other controller is as before; 0 = no frequency for the Index too, as before.

New, each off by default (after bearstonem/d2r-pcvr, MIT):

- **Blows**: *a pulse on every counted touch, landed or not* - hit by touch buzzes the
  blade's hand the moment a contact is counted, whatever the game then rolls (the landed
  hit gives no second pulse); *a longer, stronger tap for a blow* - 95% for 90 ms
  instead of 72% for 45 ms.
- **Spells and mana**: *a pulse when a cast starts* (the aiming hand, when the hero's
  casting animation starts: a cast the game took); *low mana alert in the left hand*
  (under the share set, again every 10 seconds while it stays under).
- **The game's own rumble**: *feel the game's rumble in the controllers* - what the game
  sends a gamepad (a hit taken, a skill used; its own Controller Rumble option must be on)
  in both controllers, with its own strength; *keep the game's rumble from a plugged-in
  gamepad* while the controllers are the game's.

*Pulses set on other tabs*: the heartbeat (UI: F4 body > Low life), the knock pulse and
the take zone's pulse (Weapon Weight) - the same settings, shown here too.

## Debug

![Debug](screenshots/settings_13_debug.png)

For finding problems: draw the line the left hand takes, draw the weapon's
axes, log every frame, find who writes the hero matrix. Leave these off to play.
New, all off (the touch's and the skill triggers' ticks are repeated at the bottom of the Strikes tab): *Draw what casts skills* (the shield bash's capsule, speed marks and trail
in the headset, and a line in the log of why a bash did or did not count); *Draw the capsules of Hit by touch* and the blade's length,
thickness and direction (and the thrown kinds' own); *Log what the game does with
each attack of ours* (`shot_trace`); *Log the long frames and what the plugin
spent in them* (`frame_trace`) and *Write the plugin's log from a thread of its
own* (`log_async`) for a stutter, and *... where it is slow* (`log_async_auto`, on: where 8 of 16 lines take
5 ms or more to write, that thread takes the lines over by itself); *Log the room-scale walk once a second* (`roomscale_log`); *Log where the time goes between a bow's release
and its arrow*; the bow's draw vectors in the headset. After a throw the log tells
for five seconds what the game does with it (`[debug] throw_trace`, read only;
on when the key is missing, off in the settings that come with the mod).

## Stats

VR only. The strike statistics the game counts in F4 with Hit by touch (*Count my strikes*, the same tick as Strikes > Strike statistics), read from
*Saved Games > Diablo II Resurrected > D2R VR Stats > strike_stats.txt* (the game writes it every minute while it runs): **Your last game** - the blows by
weapon of every hero you played in it; **All time: each hero**; **All time: each weapon** (every hero together). A row: blows, the speed where the blade
touched (m/s, average and best), the strike's force (N s, average and best; a weapon with weight) and the swings that touched a monster but missed. The
headset's settings panel has the same numbers on its Stats tab, one hero at a time.
**Compare with other players (anonymous):** *Share anonymously...* first shows exactly what would be sent - per weapon class (every hero together) the blows,
missed swings, the speed and force sums and their distributions, the conditions (weight on, seated, height, the touch's least speed) and a random id made on the
PC; no hero names, no email - and sends it only on *Send*. Then the table shows per class how many players shared, your average speed against the median and
the 10-90 % range, your force against the median, and the share of players you are faster than (from 100 blows in a class). After that first *Send*,
*Share automatically when a game starts* is ticked (`[stats] share_anonymously`): the numbers go again by themselves when a game starts and while Settings is
open, whenever they changed (at most every 20 minutes), until you untick it. *Remove my shared numbers* stops it and deletes them from the server.

## Status

*The game's code*: whether the mod found each of its addresses in the game (by
signature, grouped by area). After a game or D2RLoader update, start the game
and press *Scan*: what is not found yet is looked for again.
