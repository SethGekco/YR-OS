# What needs a person to test

This is the list of what the automatic checks cannot prove, for YR OS
itself and for its community libraries (the built-in replacements for
RockPatch, NPatch, Ares and Phobos). It is written for whoever plays the
game to check it. The row-by-row list of library features is generated
into `docs/HUMAN_CHECKS_ROWS.md` (`python3 tools/human_checks.py`).

## What the automatic checks do and do not cover

- **Unit tests.** About 2,160 test programs build a small stand-in world
  (fake houses, units and cells) and call the real functions. They run
  as Linux programs and as Windows programs under Wine. They prove what
  the code decides: a value read from an INI, a mission chosen, a path
  cost, a cursor answer. They do not prove what the game looks like,
  sounds like or feels like.
- **Hook sites.** A library change is often a few lines inside a large
  engine function. In 152 test files the comment says that call "is
  checked by the code review": it was read, not run.
- **Stand-in worlds miss game state.** One change ([Input] keys) passed
  all its tests and still crashed in a real game. A passing test is not
  proof that a feature works in a game.
- **Whole-game runs.** `tools/launch.sh` starts the real game under Wine
  in a nested X display. `tools/lockstep.sh` plays one skirmish with no
  input in the original gamemd and in YR OS and reports the first frame
  where they differ. Neither loads a mod's extension DLL. **No library
  has been compared side by side with the real Ares or Phobos yet.**
- **Platform.** Every run so far was under Wine on one Linux machine.

## 1. Changes not yet played (start here)

YR OS itself (every mod):

- **Waypoint mode** (5a949425). Hold Z: waypoint mode stays on and goes
  off once when you let go. Set waypoints while holding Z: units follow
  them. Also check that held keys still repeat where they should (a
  held letter in the chat box, held scroll keys). This was checked only
  in a nested X display, by script.
- **Defenses in the sidebar** (e7b67ab8). Defenses build on their own
  line, as in the original. While a building is in production you can
  still start a defense. While a defense is in production, the other
  defense cameos grey out and clicking one does nothing.
- **Combo box lists** (the commit after the Delta 4 rows). The skirmish
  screen's AI difficulty list shows all four choices with no scroll
  bar, and the side, color, start and team lists are as tall as on
  Windows. Under Wine they were a box's height short (the original
  game too). Checked by a test under Wine, not yet in the game.
- **The public downloads** (tools/release.sh, from 2026-12-19). The
  Windows one has never run on Windows itself (nor has its stand-in
  disc image been mounted there); the Linux one's
  `play-yros.sh` has run only on this machine. A first run on a clean
  Windows and on another Linux, from unpacking to a skirmish, needs a
  person.
- **The optimized build** (the commit "Speed up large games", 12-20).
  The downloads and the play icon now run YR OS built optimized, two
  to three times as fast in a large game. The game state was checked
  tick for tick against the original under Wine, but a compiler
  optimization can still break something no check reached. Play a
  skirmish and a campaign mission, load a saved game, and watch for
  anything that the 2026.12.20 download did not do.
- **Picture effects** (the commit "Add Performance picture effects",
  12-20). With `Renderer=OpenGL` and, for example,
  `Effects=Vibrance:40, Sharpen:30, Bloom:25, FXAA:50` in RA2MD.INI's
  `[Performance]`, on Windows with a real graphics card: the picture
  should change as the docs say, the game should run as fast as without
  them, and `openyr-effects.log` should name the card. Try the example
  `docs/shaders/Sepia.glsl` in a `Shaders` folder. Seen so far only
  under Wine with software OpenGL.
- **Freeze recorder** (2af8ac89). It proves itself only on a real
  freeze: the next time the picture freezes, the `Records` folder of
  the run should hold a dump. Ctrl+Shift+F12 makes one by hand; check
  that doing so does not stutter the game. Since 12-20 a crash leaves a
  `crash` dump there too.
- **Tonight's byte-match batch** (the commit after 5a949425, once the
  night tests pass). No behavior change is intended. Virtual functions
  were put in the original's slot order and transports' passenger
  code was renamed. A slot in the wrong order calls the wrong
  function. Play one skirmish with transports, garrisons and
  aircraft, and load a saved game. If anything breaks after this
  update, this batch is the first suspect.

Libraries, only for a mod whose launch settings pick Phobos 0.4 (the
Delta 4 series):

- **`IsDestroyableObstacle=yes` buildings.** Normal tanks path around
  one. Units whose movement zone crosses walls (Destroyer, Infantry
  Destroyer, CrusherAll) go up to an enemy one and shoot it. Build or
  sell one in the middle of a game: paths should update.
- **Kill credit after cloaking or boarding.** A unit fires missiles,
  launches spawns or plants C4, then cloaks or enters a transport. The
  kills still give it experience.
- **FeedbackWeapon conversion.** An aircraft that its own
  FeedbackWeapon= turns into a type with fewer weapons no longer
  crashes the game.
- **Burrowed units deploying.** A subterranean DeployFire or
  IsSimpleDeployer vehicle told to deploy while it is underground comes
  up first, then deploys.
- **Fly harvesters.** Clicking a MovementZone=Fly harvester onto your
  refinery shows the Enter cursor. Check that it then really docks and
  unloads: only the cursor is tested.
- **Splash damage across bridge levels.** A big blast (a V3 or an
  artillery shell) on a bridge now hurts units on the ground under and
  beside it, and one on the ground hurts units on a bridge over it, if
  the warhead's spread reaches them. The original spared the other
  level entirely.
- **Amphibious harvesters and sea refineries.** An amphibious
  harvester (MovementZone=Amphibious) mining for a WaterBound refinery
  that is busy or far away waits on the water near it, then unloads.
  The original sent it to wait on land, sometimes too far to ever come
  back.
- **Jumpjet harvesters from the war factory.** A harvester with
  Locomotor=Jumpjet built at your war factory goes mining as soon as it
  is out, as a wheeled one does. In the original it flew off (to the
  rally point, or a step aside) and then waited on guard. Check it with
  and without BalloonHover=yes, and that it then really harvests and
  docks: only its orders out of the factory are tested.
- **Fast soldiers and mechs.** A Walk or Mech unit with a high Speed=
  (14 or more, or a veteran with a speed bonus) walks onto each cell and
  stops where it is told. In the original it could swing back and forth
  around a cell's centre and never get there. Check a few speeds, uphill
  and diagonally: only straight steps on flat ground are tested.
- **Hover units and the magnetron.** Lift a hover vehicle with a
  magnetron, from open ground and from an elevated bridge, and let it go
  off the bridge. Its shadow should look right all the way up and down
  (in the original it could show the ground's shadow, with a hole, in
  the air), and once set down it can be clicked and hit (in the original
  one lifted off a bridge could not be until it moved). Only the rules
  are tested, not the drawing or a real lift.
- **Aircraft over water and carriers on bridges.** Order a helicopter
  or plane onto open water: it should go there, not to the nearest
  shore, and it may land on the water where it is told to. Park an
  aircraft carrier (or a vehicle with Spawns=) on an elevated bridge and
  let it attack: its aircraft should come back and dock. Only the
  landing checks and the flight level are tested, not a flight.
- **Carriers near bridges.** Put a carrier (a vehicle or ship with a
  Spawner= weapon) under or right beside an elevated bridge with an
  enemy in range: it should move out from the bridge and launch. A
  flying carrier (a jumpjet with Spawner=) over a bridge should launch
  where it is. The fire check and the spot search are tested, not a
  real attack.
- **Aircraft placed off the visible map.** In the map editor, place an
  AirportBound aircraft (in the stock rules [ORCA] or [BEAG]) outside
  the visible area, with an airfield of its owner on the map. Start the
  map: the aircraft should fly to the airfield and land, not fall out
  of the sky. Only the idle-mode answer is tested, not a map load.
- **Vehicles calling a transport ship.** With a transport ship on the
  water away from the shore, select a few tanks and order them into it:
  the first one should board too, not stop on the shore. Only Mission
  Enter's answer is tested, not a boarding.
- **Chrono Legionnaires boarding on a bridge.** Park an IFV or another
  transport on an elevated bridge and order Chrono Legionnaires into it.
  Afterwards drive units across that bridge cell: nothing should block
  them, and the game should not freeze or crash when the transport is
  destroyed later. Only the cell list is tested, not a teleport.
- **A teleporting MCV in a network game.** Needs two computers (or two
  game copies) and a mod whose MCV has Locomotor= Teleport. Order the
  MCV to move and keep the mouse over it while it is under way, several
  times: the game should not stop with a reconnection error. Only the
  occupation bits around the cursor's lift are tested.
- **Jumpjet harvesters at a busy refinery.** In a mod with a jumpjet
  harvester (Locomotor= Jumpjet), let one harvester unload and order a
  second one into the same refinery by hand: it should not land on the
  first one; it should go back to its harvesting and dock when the
  refinery is free. Only the refinery's answer is tested, not a docking.
- **Elite units under air attack or beside crushers.** Make a tank
  elite, leave it idle and let enemy aircraft attack it, or drive a
  crusher at soldiers standing next to it: the elite tank (and the
  soldiers sharing its cell) should not be moved off unless
  PlayerScatter=yes or they have the Scatter ability. Only the cell's
  scatter question is tested.
- **The power tip and a spied factory's cameo.** Select a power plant
  (its power tip) and an enemy factory you have spied on (the cameo of
  what it builds): both should sit over the building's middle and stay
  on top when aircraft fly over or units stand next to it. Only the
  draw order and the point are tested, not the picture.
- **Delta 5 (Phobos 0.4.0.2).** With `-LIBRARY=Delta5`:
  - an elite tank next to soldiers firing a slow weapon (a bazooka at
    something on its cell) should not move off unless PlayerScatter=yes
    or it has `EliteAbilities=SCATTER`;
  - a map that redefines an airfield's section should keep the docks'
    `AircraftDockingDir` landing directions of the rules;
  - an AA-only interceptor (`AG=no`) should shoot down projectiles
    flying low as well as high ones;
  - a tank in a tank bunker with `AutoDeath.Behavior=vanish` should
    vanish and leave the bunker open and usable (this also holds in
    Delta 3 and 4);
  - weapons without `ROF.RandomDelay` should fire with a slight random
    gap (0 to 2 frames; Delta 4 now none);
  - an animation with `Weapon=` attached to a unit should hit that unit;
  - an owner-less AltPalette animation with `[AudioVisual]
    AnimRemapDefaultColorScheme=` should take that colour.
  Only the single functions are tested, not a game.
- **Delta 6 (Phobos 0.5), as far as built.** With `-LIBRARY=Delta6`:
  - a mod's renamed keys (`AutoTargetOwnPosition`, `Crit.AffectsTarget`,
    `LimboKill.AffectsHouse` and the rest) should work, and a mod with the
    old names should too, with a line about each in debug.log;
  - a unit chronoshifted by the Chronosphere should show its
    `Chronoshift.WarpOut` and `.WarpIn` (else its `WarpOut` and `WarpIn`),
    and a unit erased by a chrono weapon its `WarpAway`;
  - with Delta 2 to 5, a unit's `WarpAway` should now show at the
    Chronosphere warp's start only, and not when it is erased;
  - an animation with `AttachedAnimPosition=ground` on an aircraft should
    stay on the ground under it;
  - an aircraft without `LandingDir` landing in the field should face as
    in the original game (Delta 4 and 5: nearly north, 0.4's bug), and
    one on an airfield with `AircraftDockingDir.DefaultToPoseDir=no`
    should face as the airfield does;
  - with a low detail level, coloured combat lights (a `CLDisable` key
    set) should still show, unless `CombatLightDetailLevel.CheckColored=yes`
    (Delta 4 and 5: hidden, 0.4's bug);
  - a moving unit's laser trail should start at its `LaserTrailN.FLH`
    with no gap (Delta 3 to 5: a frame behind, as Phobos up to 0.4.0.2);
  - a `Vertical=yes` projectile with an SHP image should start straight
    down at a target below (Delta 3 to 5: aimed at it, as the original
    game), unless `VerticalInitialFacing=no`;
  - a `Vertical=yes` projectile dropped by an aircraft should fall
    straight down (Delta 3 to 5: it flies on level, the original game's
    bug), unless `Vertical.AircraftFix=no`;
  - a designator whose airstrike warhead has `AirstrikeTargets=units`
    should call strikes on vehicles, the planes attacking the vehicle
    itself; one whose airstrike weapon is its primary should no longer
    fire at a vehicle by default (Delta 3 to 5: it does, as the original
    game); `AllowAirstrike=no` on a type should stop every strike on it;
  - vehicles an AI paradrops should hunt once landed (Delta 3 to 5: they
    guard), and `ParadropMission=` / `AIParadropMission=` should set the
    mission of a player's and an AI's dropped units;
  - a simple deployer with a `DeployingAnim=` should turn to `[AudioVisual]
    DeployDir` before deploying (Delta 3 to 5 alone: no turn), one with
    `DeployDir=-1` should deploy facing any way, and one without a
    `DeployingAnim=` but with `DeployDir=` should turn first too.
  Only the single functions are tested, not a game.

## 2. What only a person can judge (all of YR OS)

- **The look.** Palettes and house colors, tints, shadows (voxel and
  SHP), translucency, voxel lighting on slopes, health bars, pips and
  digits, lasers, rail guns and particles, the sidebar, cameos,
  tooltips, cursors, text, the radar, load screens, briefings and
  movies. Compare with the original (the YR Original icon) where
  something looks off.
- **The sound.** EVA lines, unit voices, weapon and building sounds,
  music, taunts: right sound, right time, right volume.
- **The feel.** Scrolling speed, mouse clicks and drags, double clicks,
  hotkeys, the game speed setting, smooth frames.
- **Real Windows and other hardware.** Real Windows 10 and 11, other
  graphics cards, other resolutions, windowed and full screen, Alt+Tab.
- **Two or more players.** LAN or CnCNet between two machines: start a
  game, play 20 minutes or more, no desync or reconnection error. Save
  and load a network game.
- **Whole matches.** The AI over a full skirmish on several maps
  (building, attacking, teams). Campaign missions from start to finish
  (triggers, briefings, movies, the next mission). Games of an hour or
  more, watching for slowdown.
- **Saved games.** Save and load in a skirmish and in a campaign.
  Known gap: the libraries' own state is not saved yet. A game saved
  with library features in use (shields, attached effects and the
  like) loses that state on loading. Several Phobos rows wait for this
  (see section 3); it is not a new bug when it happens.
- **Other mods.** Only the owner's own mod has been played on YR OS. A
  mod built for each extension version is the real test of its
  library.

## 3. Library rows, one by one

`docs/HUMAN_CHECKS_ROWS.md` lists them, with their line in
`docs/LIBRARIES.md`:

- **Rows waiting on a failing case** (43). The extension's notes name a
  bug but not how to make it happen, so nothing was built. If you can
  make one happen in a game, the steps are what is missing.
- **Built rows only a person can judge** (383, picked by keywords):
  their effect is on the screen, in the speakers, over a whole match,
  between machines or across a saved game. Start with the rows of the
  tags your mod uses.

Not on that list: the Delta 6 rows not built yet (397 of 513), and Delta 7
and Epsilon, which are not started.

## 4. Reporting a problem

What helps most:

- the steps, the mod, the map, the side, and whether the original game
  (the YR Original icon) does the same;
- for a freeze, the run's `Records/<session>` folder;
- the saved game, if there is one, and `dist/yros/VERSION`, which
  names the build the YR OS icon ran.
