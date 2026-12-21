# YR OS release notes

One section per release, newest first. `tools/release.sh <version>` puts
the section of that version into the release's text on GitHub.

## 2026.12.21

- Phobos's newer development fixes (0.6) in `Delta6`, each a change only
  with `Delta6` chosen: sonic waves (`IsSonic=yes`) no longer crash near
  the top edge of the screen or when the firer stands over its target;
  a vehicle leaving a Tank Bunker no longer runs its deploy function;
  crashing or sinking units are no longer recruited into AI teams; units
  stop firing at the ground where a wall was destroyed; Deploy lets the
  passengers out of absorbing buildings and tunnels; observers see every
  Ivan bomb; a turret turning back to the front turns to a new target at
  once; maps and game modes can override Tiberium types without listing
  them again; the sell and repair modes always turn on, whatever
  buildings the player has; a heal crate no longer scatters objects at
  full health (`[CrateRules] HealBaseNoScatter=`); `[AI]
  AI.BasePlan.Rebuild=` controls whether the AI rebuilds its base plan's
  buildings; and the planning mode and 128-unit order limits are
  raised.
- A plugin guide for players and testers: `PLUGINS.txt` in each download
  (`docs/USING_PLUGINS.md` in the source) explains what plugins are,
  that they are all inside `openyr.exe` already, how to turn them on
  with `openyr-libraries.ini` or the command line, which ones a mod
  needs, and what to report.
- Large games run about three times as fast. The downloads are now
  built optimized (until now they were built unoptimized), and the
  original's exact arithmetic and the plugin checks cost a fraction of
  what they did. In an 8-player skirmish with 3,600 extra units hunting
  each other, under Wine, the first 400 ticks took 30 seconds against 87
  with 2026.12.20. The game plays out the same: an 8-player skirmish
  keeps the original's game state in every tick (`tools/lockstep.sh`).
  To build it yourself, see "Building" in the README.
- `Performance` adds picture effects with the OpenGL renderer:
  `Effects=` in `[Performance]` runs up to eight effects on the graphics
  card each time the picture is shown. Seven are built in: `Sharpen`,
  `Vibrance`, `Contrast`, `Bloom`, `FXAA`, `Scanlines`, `Vignette`. Any
  other name is a shader of your own in `Shaders\<name>.glsl`.
  `openyr-effects.log` says what ran and, for a shader that does not
  compile, the compiler's message with your file's line numbers. See
  "Effects" in `docs/PLUGINS.md`; `docs/shaders/Sepia.glsl` is an
  example. Run under Wine with software OpenGL only, not yet on Windows
  or a graphics card.
- `Performance` adds world effects with the OpenGL renderer:
  `WorldEffects=` (0 to 100) in `[Performance]` has the graphics card
  draw engine smoke, rocket and jet flames and trails, steam, heat haze,
  smoke from damaged units and burning wrecks, dust, explosion flashes,
  sparks and pieces, glowing game particles, leaves blowing off trees,
  cloud shadows and sun rays, with rain, snow, hail or a storm
  (`Weather=`) and wind (`Wind=`, `WindDirection=`). Each has its own
  key. Only the picture changes: online games stay in step whatever each
  player sets. See "World effects" in `docs/PLUGINS.md`. Run under Wine
  with software OpenGL only.
- `Performance` lifts the original's limits on large armies in skirmish
  and campaign games: `UnitLimit=` (4,096 by default, up to 8,192; 0
  keeps the original's) in `[Performance]` is how many objects on
  screen can be selected (the original's 500, so the lower part of a
  crowded screen could not be picked), and how many units an order
  reaches (with more than 128 selected the original dropped the rest
  without a word, and only the units highest on screen moved) and is
  carried out for in one frame (the original's 256). Online games keep
  the original's limits. See "More units at once" in
  `docs/PLUGINS.md`. Tested by the unit tests, not yet in a game.
- The freeze recorder (`OPENYR_RECORD=`, which the Linux launcher sets)
  also writes a dump when the game crashes: the exception, where it
  happened and every thread's stack. `OPENYR_RECORD_RATE=` (up to 1,000
  a second) samples the game's thread faster, for a profile of where a
  slow game spends its time. A dump no longer stalls when the game's
  window does not answer.
- Numbers in rules files are read as the original reads them: YR OS's
  text-to-float reader (`atof`, and `sscanf`'s `%f` behind every float
  key, `Verses=` and the three-number keys) is now the original's own
  algorithm instead of the host library's. Checked against the original
  program's answers for 2,055 texts (all equal); the host library had
  differed on 24 of them, mostly in the last bit, and on texts such as
  `1D5`, `1.5e`, `0x10` and `inf`.
- `LiveRules` grows: a live file, `openyr-live.ini`, for the values you
  are trying out (read last, over the mod and the map, and at the start
  of every game); units keep their share of health when `Strength=`
  changes; the message names each value that changed.
- `Performance` is connected: 21 game speeds (up to 600 ticks a second,
  and a 21st with no wait) in skirmish and campaign games, the map drawn
  at most 120 times a second while the game runs faster, and faster
  screen fills. In a no-input AI skirmish under Wine it ran over 1,300
  ticks a second at speed 21, against roughly 240 to 370 without it at
  the original's fastest speed. See "Performance" in `docs/PLUGINS.md`.
- A network test that read the real clock and failed now and then on a
  busy machine (`w23u_exitwait_test`) now holds its clock still.
- Phobos 0.5 (`Delta6`): `Adjacent.Disallowed.Prohibit=` and
  `.ProhibitDistance=` (a building of a disallowed type nearby refuses
  the place, even beside one that gives the area), and superweapon
  timers in percent (`[AudioVisual] SuperWeaponTimer.Percentage=`, a
  superweapon's own `ShowTimer.Percentage=`). Tested by unit tests only,
  not in a game.
- Phobos 0.5 (`Delta6`): the disk drain per type (`DrainMoneyFrameDelay=`,
  `DrainMoneyAmount=`, `DrainAnimationType=` on the drainer) and the
  drained credits shown over the drainer and the building
  (`DrainMoneyDisplay=` and its keys), and two keyboard commands, Deselect
  Object and Deselect 5 Objects (no key bound). Tested by unit tests only,
  not in a game.
- Phobos 0.5 (`Delta6`): damage multipliers by who fires at whom
  (`DamageOwnerMultiplier=`, `DamageAlliesMultiplier=`,
  `DamageEnemiesMultiplier=`, with `.NotAffectsEnemies=` and `.Berzerk=`)
  and by health (`DamageSourceHealthMultiplier=`,
  `DamageTargetHealthMultiplier=`), in `[CombatDamage]` and per warhead.
  Tested by unit tests only, not in a game.
- Phobos 0.5 (`Delta6`): `[AudioVisual] CombatAlert=`: your units under
  fire show on the radar and can say so (their feedback or attack voice,
  or an EVA line), with keys to leave out buildings, units on screen,
  damage from allies and quiet warheads. Tested by unit tests only, not in
  a game; no sound was heard.
- Phobos 0.5 (`Delta6`): `ReturnWarhead=`: each unit a warhead hits can
  send a warhead of its own back at the shooter (`.Damage=`, `.Chance=`,
  `.ApplyChancePerTarget=`, `.FullDetonation=`, `.AffectsTarget=`,
  `.AffectsHouse=`). Tested by unit tests only, not in a game.
- Phobos 0.5 (`Delta6`): `[General] BuildingTypeSelectable=` (with an
  Ares series chosen too) lets select-by-type take any building, and
  `[General] BuildingWaypoints=` lets buildings be given waypoints. Tested
  by unit tests only, not in a game.
- Phobos 0.4 and later (`Delta4` to `Delta6`): a projectile with
  `Trajectory=` now flies its trajectory even when it also has `ROT=`
  (a guided missile), `Arcing=`, `Vertical=` or `Inviso=`. As the Phobos
  0.4 page says, those are switched off for that projectile, with a
  warning in the log. Until now a homing or `Inviso=` one ignored its
  `Trajectory=`. `Trajectory.Straight.DetonationDistance=` and
  `.TargetSnapDistance=` are measured to the target's centre, as the
  game measures its own arrival (a different point only for a cell on a
  bridge). The distances were already in cells (256 leptons each).
  Guided missiles without a `Trajectory=` fly as in the original: the
  homing step gave the original's answers in 20,000 random cases. Tested
  by unit tests only, not in a game.
- Phobos 0.5 (`Delta6`): `SpawnsTiberium.Particle=` on an ore-spawning
  terrain type puts that particle on each cell it gives ore. Tested by
  unit tests only, not in a game.
- Phobos 0.5 (`Delta6`): jumpjet climbing. `[General]
  JumpjetClimbPredictHeight=` makes jumpjets climb for cliffs and
  buildings up to 5 cells ahead, `JumpjetClimbWithoutCutOut=` keeps them
  moving while they climb, and `JumpjetClimbIgnoreBuilding=` (also per
  unit type) lets them treat buildings as flat. Tested by unit tests only,
  not in a game.
- Phobos 0.5 (`Delta6`): six more keys on earlier features:
  `PowerPlantEnhancer.MaxCount=`, `FactoryPlant.MaxCount=`,
  `[CombatDamage] AllowBerzerkOnAllies=`, `ParadropDelay=` and
  `ParadropEndDelay=` (a negative end delay's straight flight off the map
  is not built), `[General] DefaultToGuardArea=` and `LimboKill.Counts=`.
  Tested by unit tests only, not in a game.
- Phobos 0.5 (`Delta6`): iron-curtained targets
  (`CanTarget.IronCurtained=`, `CanTargetAI.IronCurtained=`,
  `AutoTarget.IronCurtained=`), `DisableOveroptimizationInTargeting=`,
  `FixRepairStepCost=`, a vehicle's own `DefaultMirageDisguises=`, and
  `RemoveParasite.Allow=` / `.Disallow=`. Tested by unit tests only, not
  in a game.
- Phobos 0.5 (`Delta6`): `MaxGuardRange=`, `AreaGuardRange=` and
  `IgnoreForBaseCenter=` (buildings only; the first base centre from
  starting units is not built). Tested by unit tests only, not in a game.
- Phobos 0.5 (`Delta6`): `AircraftFiringForceScatter=` and
  `FiringForceScatter=`, `BerzerkTargeting=`, `Bolt.Duration=`,
  `EngineerRepairAmount=` and a building's `BuildingRepairedSound=`.
  Tested by unit tests only, not in a game.
- Phobos 0.5 (`Delta6`): `NoRearm.UnderEMP=`, `NoRearm.Temporal=`,
  `NoReload.UnderEMP=` and `NoReload.Temporal=`. Tested by unit tests
  only, not in a game.
- Phobos 0.5 (`Delta6`): `Promote.VeteranAnimation=` and
  `Promote.EliteAnimation=` as lists and per type, and
  `Spawner.UseTurretFacing=`. Tested by unit tests only, not in a game.
- Phobos 0.5 (`Delta6`): the Mastermind's `Overload.*` per type,
  `RadarInvisibleToHouse=`, and a designator's `LaserTargetColor=` and
  `AirstrikeLineColor=`. Tested by unit tests only, not in a game.
- Phobos 0.5 (`Delta6`): `HarvesterScanAfterUnload=`. Tested by unit
  tests only, not in a game.
- Phobos 0.5 (`Delta6`): `ForceWeapon.UnderEMP=`, `ForceWeapon.InRange=`
  and `ForceAAWeapon.InRange=` with their keys, and the weapons forced by
  the target's kind (`ForceWeapon.Buildings=` to `ForceAAWeapon.Aircraft=`).
  Tested by unit tests only, not in a game.
- Phobos 0.5 (`Delta6`): `MindControl.ThreatDelay=`. Tested by unit
  tests only, not in a game.
- Phobos 0.5 (`Delta6`): `RecountBurst=`. Tested by unit tests only,
  not in a game.
- Phobos 0.5 (`Delta6`): `BunkerableAnyway=`, and a shield type's
  `InheritArmor.Allowed=` and `InheritArmor.Disallowed=`. Tested by unit
  tests only, not in a game.
- Phobos 0.5 (`Delta6`): `RateDown.Delay=`, `RateDown.Reset=`,
  `RateDown.Cover.Value=` and `RateDown.Cover.AmmoBelow=`. Tested by unit
  tests only, not in a game.
- Phobos 0.5 (`Delta6`): `NoTurret.TrackTarget=` (not for a jumpjet's
  OmniFire weapon). Tested by unit tests only, not in a game.
- Phobos 0.5 (`Delta6`): a weapon's `Bolt.FollowFLH=`. Tested by unit
  tests only, not in a game.
- Phobos 0.5 (`Delta6`): a building's art `IsAnimDelayedBurst=`. Tested
  by unit tests only, not in a game.
- Phobos 0.5 (`Delta6`): a weapon's `CanTarget.MaxHealth=` and
  `CanTarget.MinHealth=`. Tested by unit tests only, not in a game.
- Phobos 0.5 (`Delta6`): `Sinkable=`, `SinkSpeed=`,
  `Sinkable.SquidGrab=` and `HoverDrownable=`. Tested by unit tests only,
  not in a game.
- Phobos 0.5 (`Delta6`): `MindControlSize=` and
  `MindControl.IgnoreSize=`. Tested by unit tests only, not in a game.
- Phobos 0.5 (`Delta6`): `PowerPlantEnhancer.Range=` (not its range
  display). Tested by unit tests only, not in a game.
- Phobos 0.5 (`Delta6`): a weapon's `CanTargetVeterancy=` and a
  warhead's `AffectsBelowPercent=`, `AffectsAbovePercent=` and
  `AffectsVeterancy=`. Tested by unit tests only, not in a game.
- Phobos 0.5 (`Delta6`): `BuildingRadioLink.SyncOwner=`. Tested by unit
  tests only, not in a game.
- Phobos 0.5 (`Delta6`): `GainSelfHealFromAllies=` and
  `GainSelfHealFromPlayerControl=`. Tested by unit tests only, not in a
  game.
- Phobos 0.5 (`Delta6`): `Parasite.ParticleSystem=`,
  `Parasite.DisableParticleSystem=`, `Parasite.CullingTarget=` and
  `Parasite.GrappleAnim=`. Tested by unit tests only, not in a game.
- Phobos 0.5 (`Delta6`): `BarracksExitCell=`. Tested by unit tests only,
  not in a game.
- Phobos 0.5 (`Delta6`): `KillWeapon=`, `KillWeapon.OnFirer=` and their
  lists, `SuppressKillWeapons=`. Tested by unit tests only, not in a game.
- Phobos 0.5 (`Delta6`): `BuildingSell=`, `BuildingSell.IgnoreUnsellable=`
  and `BuildingUndeploy=` (not `.Leave=`). Tested by unit tests only, not
  in a game.
- `Performance` grows an OpenGL renderer (`Renderer=OpenGL`, full screen
  only): the screen's picture is shown through the graphics card instead
  of DirectDraw, which Windows 8 and later emulate in software; and
  helper threads (`Threads=`) that share its large copies and fills.
  Run under Wine with software OpenGL (the movies, the menus, a skirmish
  started with the mouse); not on Windows or a graphics card. The game's
  own drawing and logic still use one core. See "Performance" in
  `docs/PLUGINS.md`.
- Phobos 0.5 (`Delta6`): a vehicle's own `HarvesterLoadRate=` and
  `HarvesterDumpRate=`, and `HarvesterDumpAmount=` ([General] and a
  vehicle's own): the most ore one dump hands the refinery, as in Tiberian
  Sun. Tested by unit tests only, not in a game.
- `Performance` keeps the game's archives in memory
  (`PreloadArchives=`, 1,024 MB by default; movie archives stay on disk):
  a stock install reads about 690 MB of them at start. Run under Wine (the
  menus and a skirmish); load times not measured, not on Windows.
- `Performance`, with the OpenGL renderer, can add a glow to laser beams
  (`LaserGlow=`, 1 to 100, off by default), drawn by the graphics card in
  each beam's colour over the battlefield. The game's own beams are drawn
  exactly as before. Unit-tested and seen drawn under Wine with test lines;
  no real beam has been seen glowing in a game yet.
- The `Performance` helper threads no longer run a finished copy again
  when they are stopped and started (only the tests did that).
- Phobos 0.5 (`Delta6`): `FallingDownDamage=`, `FallingDownDamage.Water=`
  and `FallingDownDamage.AllowEMP=` ([CombatDamage] and a TechnoType's
  own): the damage a unit takes when it lands after falling from a
  bridge. `1.0` (the default) or `100%` is its whole Strength, as before;
  `-50%` is half of the health it has left; `30` is 30 points. Tested by
  unit tests only, not in a game.
- Phobos 0.5 (`Delta6`): `CylinderRangefinding=` ([General] and a
  weapon's own): yes, a unit on the ground measures that weapon's range
  without the height difference, as aircraft in the air already do.
  Tested by unit tests only, not in a game.
- Phobos 0.5 (`Delta6`): `ShieldApplyArmorMult=` ([CombatDamage]) and a
  shield type's `ApplyArmorMult=`: yes, a shield's damage is divided by
  its unit's armor multipliers (the country's, the unit's own, attached
  effects). Tested by unit tests only, not in a game.
- Phobos 0.5 (`Delta6`): extra threat: `ExtraThreat.IsThreat=`,
  `ExtraThreat.InRange=`, `ExtraThreatCoefficient.InRangeDistance=`,
  `.Facing=` and `.DistanceToLastTarget=` ([General] and a unit's own),
  and `AlwaysConsideredThreat=`: more weights when a unit picks its own
  target. Tested by unit tests only, not in a game.
- Phobos 0.5 (`Delta6`): `Taunt=` warheads: a unit they damage drops
  what it is doing and attacks the unit that fired. Tested by unit tests
  only, not in a game.
- Phobos 0.5 (`Delta6`): an aircraft's own `CurleyShuffle=`, and
  `[AI] PowerSurplus.ScaleToDrainAmount=` (the computer's spare power
  grows with its power use). Tested by unit tests only, not in a game.
- Phobos 0.5 (`Delta6`): `blowfish.dll` is no longer needed. When the
  game cannot make the DLL's cipher, YR OS uses its own copy of it, which
  gave the DLL's own answers for 142 keys and data. Run under Wine: a
  skirmish started with no `blowfish.dll` in the game folder. Not on
  Windows.

## 2026.12.20

Every change since 2026.12.19 is in a plugin, behind a check that the
plugin is chosen: with no plugin chosen the game is meant to play as
before, a carbon copy of `gamemd.exe` 1.001, bugs included. The plugins
are off until a game folder turns them on.

**New plugins**

- `Beta4` and `Beta5`: **NPatch Extended** (NPExt), on NPatch SE and on
  NPatch AE. 104 of its 124 documented changes are built (5 of them in
  part): its new keys (vehicle-to-vehicle deploy, cyclic Gattlings, the
  EMP rewrite, screen shakes, Cluster= airbursts, AI build limits and
  more) and 78 of its 99 numbered bug fixes (some in part). The other 21
  fixes are not built: for most the manual names the bug but not how to
  make it happen, and each row of `docs/LIBRARIES.md` says why. Under
  these two series the 18 keys NPatch Extended no longer reads keep their
  defaults.
- `Beta6`: **NPSE 2.0**, from the three parts of its manual that could be
  found. 28 of its 31 documented changes are built (7 in part): the
  cloning facility, CloakStop=, FireWhileMoving=, TreeTargeting=,
  per-building PrismType= keys, shrapnel and EMP changes and others.
- `LiveRules`: YR OS's own plugin for **modding while playing**. Save
  `rulesmd.ini` or `artmd.ini` during a skirmish or campaign game, or
  press the Reload rules key, and units, weapons and warheads take the new
  values at once. It plays the part YR Dynamic Patcher played for the
  original game (changing stats during a game), without patching any
  program code. Network games never reload. See "LiveRules" in
  `docs/PLUGINS.md`.
- `Performance`: YR OS's own, from Udo's Revenge (21 game speeds, the
  map drawn at its own pace). Only its settings and clock are in this
  release; it is not connected to the game yet, so choosing it changes
  nothing.

**Grown plugins**

- `Delta4` (Phobos 0.4): 17 more fixes (fast walkers, magnetron-lifted
  hovers, aircraft over water, carriers near bridges, teleporting units,
  jumpjet harvesters and others).
- `Delta5` (Phobos 0.4.0.2): new, with its fixes.
- `Delta6` (Phobos 0.5, unfinished): new. 115 of its about 510 changes
  are built; the rest are listed as planned.

**Documentation**

- `README.md` lists every file YR OS reads from your game folder, which
  are required, which are only for setup and which are optional.
- `docs/STATUS.md` says what works, what has been tested and how, and
  what has not.
- `docs/PLUGINS.md` explains how plugins work, how to turn them on and
  how to write your own, with a worked example.

**Not checked in a game:** none of the new plugin changes has been seen in
a game yet. Each has a test of the decision it makes; how it looks, sounds
and plays is for players to check (`docs/HUMAN_CHECKS_ROWS.md`). Reports
are very welcome.

## 2026.12.19

The first release.
