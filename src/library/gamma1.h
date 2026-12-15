#pragma once

#include "runtime/structures.h"

#include <string>
#include <vector>

// Not game functions: library Gamma 1, Ares 0.1 to 0.1p1 (docs/LIBRARIES.md,
// "Gamma 1"), from the release's AresManual.html. Ares is a family of its
// own: it carries no RockPatch or NPatch change.

class AbstractClass;
class AnimClass;
class AnimTypeClass;
class AlphaShapeClass;
class AudioIDXData;
class AircraftClass;
class BombClass;
class BuildingClass;
class BuildingLightClass;
class BulletClass;
class BulletTypeClass;
class ObjectTypeClass;
class BuildingTypeClass;
class BSurface;
class FileClass;
class Surface;
class CaptureManagerClass;
class CCINIClass;
class CellClass;
class ColorScheme;
class ConvertClass;
class FootClass;
class HouseClass;
class Randomizer;
class INIClass;
class InfantryClass;
class InfantryTypeClass;
class IonBlastClass;
class LightConvertClass;
class ObjectClass;
class RadBeam;
class SuperClass;
class SuperWeaponTypeClass;
struct SHPStruct;
class TechnoClass;
class TechnoTypeClass;
class UnitClass;
class UnitTypeClass;
class WarheadTypeClass;
class WaveClass;
class WeaponTypeClass;
enum class Mission : int;
template<class T>
class DynamicVectorClass;

namespace Library {
namespace Gamma1 {

// Whether Gamma 1 is chosen (Library::Gamma_Series() >= 1).
bool In_Series();

// "Temporal Warheads Earn Experience By Killing Friendly Units" (Type 1):
// whether `owner` gains experience for erasing `target`; not for one of
// its own house or an ally's. True outside the series. Gamma 2 ("Temporal
// Warheads Gain Double Experience"): never (the erasure's own update is
// gone; RegisterDestruction, the kill's, still pays once).
bool Temporal_Gains(TechnoClass const * owner, ObjectClass const * target);

// "'Absolute-Damage' Prism Support Modifier" (Type 1): the executable reads
// [General] PrismSupportModifier= as a percentage times 100 with the field
// as its default, so a map's or game mode's [General] without the key
// multiplies the rules' value by 100. In the series the field read from
// such an INI is put back (divided by 100); `present` is whether the INI
// gave the key. The value as the game keeps it.
int Prism_Support_Modifier(int read, bool present);

// "Frozen Mutation (MakeInfantry) Animations" (Type 1): whether a
// MakeInfantry animation whose infantryman could not be placed is deleted
// (with the infantryman) instead of waiting on its last frame.
bool Delete_Stuck_Mutation();

// "Misleading Veteran Naval Cameos" (Type 1) and "Initial Veteran Cameos"
// (Type 2): the cameo the player's sidebar shows for `type`, the veteran
// one (AltCameo, when there is one) for what the player builds veteran:
// infantry after a barracks was spied (Trainable), vehicles and buildings
// that undeploy after a war factory was spied (Trainable, not Naval: a
// naval yard's make no veterans), and anything of the player's country's
// VeteranInfantry, VeteranUnits or VeteranAircraft. Null outside the
// series (gamemd's choice is made then).
SHPStruct * Cameo(TechnoTypeClass const * type);
// Whether the player builds `type` veteran, as above (false outside the
// series or without a player).
bool Veteran_Cameo(TechnoTypeClass const * type);

// "Secret Lab Boon Weighting" and "Too Many Secret Labs" (Type 1): every
// Secret Lab of BuildingClass::SecretLabs gets a boon drawn from the
// rules' SecretInfantry, SecretUnits and SecretBuildings together, each
// lab on its own (the same boon may come twice), however many labs there
// are, among those its owner cannot build (Draw_Boon). False outside the
// series (the executable's draw is made then).
bool Assign_Secret_Labs();

// "AI Targeting Cloaked Objects With Major Super Weapons" (Type 1): whether
// the AI's weather storm and nuke target pick passes over a cloaked object
// (and a fully translucent building) instead of giving it a random worth.
bool Skip_Cloaked_Targets();

// "Enemy Harvester Guard Mode Exploit" (Type 1): whether the guard order
// may go to `techno`, a harvester or slave miner gamemd lets through by its
// kind alone: in the series only to one of the player's own.
bool May_Guard(TechnoClass const * techno);

// "Parasites In Airborne Units" (Type 1): a parasite set down out of a
// victim in the air is raised to the victim's height and falls as a bomb
// (ObjectClass::DropAsBomb), dying on the ground. Nothing outside the
// series or for a victim on the ground.
void Drop_Parasite(FootClass * parasite, FootClass const * victim);

// "Additional ArmorTypes and Verses" and "Warhead Verses' Special Values"
// (gamma1armor.cpp). Read_Armor_Types (with the rules' and a map's
// [General]): [ArmorTypes] name=base declares armor `name` (11 and on,
// in the order first given; any number) whose verse on each warhead is
// that warhead's verse against `base` (one of the eleven or an armor
// declared before it), name=percentage (or a plain number) one whose
// verse is that on every warhead; a later read gives a declared name
// its new value, the eleven cannot be declared again, and a base that is
// no armor (or the armor itself) gives 100%. Read_Warhead_Versus (with
// the warhead, Read_Warhead_Type): Versus.<armor>= (a percentage or a
// number, as a Verses= piece) is the warhead's verse against that
// declared armor (not the eleven: Verses= gives those);
// Versus.<armor>.ForceFire=, .Retaliate=, .PassiveAcquire= (any armor,
// the eleven too) say whether the warhead may be force-fired at it, used
// to answer its fire and used to attack it unprompted. Armor_Index,
// Armor_Name, Armor_Count and Verse answer for library Alpha 8's
// functions of the same names in the series (every armor lookup goes
// through them): the declared armors' indices and names (null for the
// eleven), 11 plus their number, the verse (made once per read and
// warhead). Without a key: Force_Fire, the verse is not 0; Retaliates,
// above 0.01; Acquires, above 0.02 (as doubles: the executable compares
// the double value with the floats 0.01 and 0.02, which a value of
// exactly 1% or 2% passes, so "1% means no retaliation, 2% no passive
// acquisition" never worked). Modelled: Versus.<armor>= for an armor
// declared later (a map's) applies once it is declared.
void Read_Armor_Types(INIClass * ini);
void Read_Warhead_Versus(WarheadTypeClass const * warhead, INIClass * ini);
int Armor_Index(char const * name);
char const * Armor_Name(int armor);
int Armor_Count();
double Verse(WarheadTypeClass const * warhead, int armor);
bool Force_Fire(WarheadTypeClass const * warhead, int armor);
bool Retaliates(WarheadTypeClass const * warhead, int armor);
bool Acquires(WarheadTypeClass const * warhead, int armor);

// "Unit Sounds Played At Inappropriate Times" (Type 1): whether `foot`'s
// MoveSound is held back, as while a Magnetron moves it
// (TechnoClass::IsBeingManipulated).
bool Hush_Move_Sound(FootClass const * foot);

// "Buildable Secret Labs" (Type 2) and the Secret Labs section's
// eligibility: a lab's boon is drawn among the boons its owner cannot
// build at that moment (HouseClass::CanBuild not Buildable; any boon for
// a lab without an owner); none when none is left. New_Secret_Lab: a lab
// placed outside the map's loading (Unsorted::ScenarioInit 0) without a
// boon draws its own as it is placed (BuildingClass::Unlimbo, before its
// owner lists it); a pre-placed one draws with the others
// (Assign_Secret_Labs).
void New_Secret_Lab(BuildingClass * lab);

// "Unit Sounds Played At Inappropriate Times" (Type 2): whether `infantry`
// rides in an open-topped transport, where it plays no Enter/
// LeaveWaterSound (its land-or-water state is still kept).
bool Riding(InfantryClass const * infantry);

// "Animation Damage Warheads" (Type 2): the warhead an animation deals its
// Damage= with: its own Warhead= when it has one, else gamemd's choice
// (`fallback`: C4Warhead for INVISO, FlameDamage2 otherwise).
WarheadTypeClass * Anim_Warhead(AnimTypeClass const * type, WarheadTypeClass * fallback);

// "Only InfantryTypes Can Overpower Buildings" (Type 2): whether `firer`'s
// ElectricAssault shot lists it on the building it hits: infantry
// (gamemd), and vehicles in the series.
bool Overpowers(TechnoClass const * firer);

// "OpenTopped Transports Do Not Decloak To Fire" (Type 2): a passenger of
// an open-topped transport firing a DecloakToFire weapon uncloaks the
// transport (TechnoClass::Uncloak, not silent).
void Decloak_Transport(TechnoClass * passenger, WeaponTypeClass const * weapon);

// "RadBeams And Waves Using The Wrong FLH" and "Sonic Wave Ambient Damage"
// (Type 2): the weapon that fired a beam or a wave, whose FLH it is drawn
// from (gamemd: always weapon 0) and whose Warhead= and AmbientDamage= a
// wave hurts with (gamemd: weapon 0's). Note_Beam just before
// TechnoClass::FireRadBeam, Note_Wave as Fire makes the wave, Forget_Wave
// as it goes; Beam_Weapon and Wave_Weapon answer 0 outside the series or
// for one not noted.
void Note_Beam(TechnoClass const * firer, int weapon);
int Beam_Weapon(TechnoClass const * firer);
void Note_Wave(WaveClass const * wave, int weapon);
int Wave_Weapon(WaveClass const * wave);
void Forget_Wave(WaveClass const * wave);

// "Ivan Bombs Can Only Be Fired By InfantryTypes" (Type 2): whether
// `planter` may plant an Ivan bomb: infantry (gamemd), anything in the
// series.
bool Plants_Bombs(TechnoClass const * planter);

// "BuildingType Upgrades Are Not Viable Prerequisites" (Type 2): whether
// one of `house`'s buildings carries an upgrade of `type` (the building
// placed, powered and not being sold, as gamemd asks of the one building
// it looks at). False outside the series. Upgrade_Listed: whether one of
// a generic prerequisite list's types (BuildingTypeClass indices) is such
// an upgrade.
bool Has_Upgrade(HouseClass const * house, BuildingTypeClass const * type);
bool Upgrade_Listed(HouseClass const * house, DynamicVectorClass<int> const & list);

// "Custom Palettes" (Type 2): true in the series, where a second techno
// palette scheme (another art Palette= name) does not end the game as
// TechnoTypeClass::Load reads it.
bool Unlimited_Palettes();

// "Factory Load Sharing" (Type 2): whether `other` may let out what the
// busy war factory `self` made: the same type (gamemd), any building of
// the same Factory= and Naval= in the series.
bool Shares_Load(BuildingClass const * self, BuildingClass const * other);

// "New Construction Options" (Type 2): whether a cameo of `type` goes on
// the sidebar as a factory comes up (BuildingClass::
// UpdateConstructionOptions): always (gamemd), in the series only with a
// factory for it (TechnoTypeClass::FindFactory as StripClass::Recalc
// asks, which takes such a cameo off again).
bool Has_Factory(TechnoTypeClass const * type);

// '"Special" Weapons Only Functional In The Primary Slot' (Type 2): in the
// series TechnoClass::Init sets up the secondary weapon's mind control,
// parasite or temporal as it does the primary's, when the primary set
// none of that kind up.
void Special_Secondary(TechnoClass * techno);

// "DestroyAnims Don't Remap" (Type 2): a building's DestroyAnims with
// AltPalette= drawn in its owner's colour scheme (gamemd: the first
// scheme). Note_Destroy_Anim as the building makes one, Forget_Anim as an
// animation goes; Destroy_Anim_Convert answers the scheme's convert, null
// outside the series or for any other animation.
void Note_Destroy_Anim(AnimClass const * anim, HouseClass const * owner);
LightConvertClass * Destroy_Anim_Convert(AnimClass const * anim);
void Forget_Anim(AnimClass const * anim);

// "BuildingTypes and InfantryTypes Do Not Reload Ammo Properly" (Type 2):
// in the series infantry and buildings reload as vehicles do: a shot (or a
// Hospital's or Armory's use) starts the reload when the type's Ammo is
// not full and not ManualReload (Fired), and every frame TechnoClass::
// Reload adds one when the timer has run out (Reloads true: the building's
// instant refill when empty, never for a Hospital or an Armory, gives way
// to it). Aircraft still reload only when docked. Gamma 2: a Hospital's
// or an Armory's use starts none ("Hospital=yes and Armory=yes buildings
// still not reload ammo"); other buildings and infantry as here.
bool Reloads();
void Fired(TechnoClass * techno);

// "Unit Instances Not Counting Towards BuildLimit" (Type 2): what counts
// toward `type`'s BuildLimit besides its own: the house's buildings of its
// DeploysInto= or vehicles of its UndeploysInto= in the series, 0
// otherwise. (Hijackers inside vehicles: gamemd counts them already.)
int Deployed_Count(HouseClass * house, TechnoTypeClass const * type);

// "The 100-Unit Bug" (Type 2): the AI's production picks (0x4FEA60,
// 0x4FEEE0, 0x4FF210) keep three tables of 100 entries by type index; in
// the series a pick over more types keeps the entries from 100 on here.
// Begin_Pick at the start of a pick (the type count); Pick_Entry answers
// entry `index` of table `table` (0 the counts, 1 the earliest frames, 2
// the list) from 100 on, null past the types or outside a wide pick.
void Begin_Pick(int types);
bool Wide_Pick();
int * Pick_Entry(int table, long long index);

// "PKT Duplication" (Type 2): true in the series, where every loose PKT
// file is read into an emptied INI (SessionClass::
// ReadScenarioDescriptions; gamemd adds the files' sections up, so an
// earlier file's maps are read again with every later one).
bool Fresh_Pkt();

// "Overriding Missionsmd.pkt" (Type 2): in the series the EXPANDMD##.MIX
// archives open before LANGMD.MIX (Open_Expansions, from WinMain), so
// their files are found first; MixFileClass::Bootstrap skips the ones open
// already (Opened_Early). The names are kept for the game's run (not
// forgotten by Reset).
void Open_Expansions();
bool Opened_Early(char const * name);

// "BaseUnit" and "BuildConst" (Type 2): true in the series, where every
// entry of [General] BaseUnit= counts for a short game's defeat and every
// one of [AI] BuildConst= for the low-power announcement (gamemd: the
// first three). Low_Power_Past_Three speaks it (EVA_LowPower and
// TXT_LOW_POWER, as gamemd) when only an entry past the third is active
// and it was not spoken yet.
bool Whole_Base_Lists();
void Low_Power_Past_Three(HouseClass * house);

// "Multiple AI Factories Clone Units" (Type 2): [GlobalControls]
// AllowParallelAIQueues= (the rules INI only, default no, in Gamma 2
// yes; Read_General).
// Parallel_Blocked: in the series without it, whether the computer's
// factory `factory` waits (BuildingClass's factory update) because another
// building of its owner with the same Factory= and Naval= is producing.
void Read_General(CCINIClass * ini);
bool Parallel_Blocked(BuildingClass const * factory);

// "Mind-Controller Parasites" (Type 2): whether `manager`'s links go
// undrawn: in the series, while its owner is a parasite inside a victim.
bool Hide_Links(CaptureManagerClass const * manager);

// "Air-To-Air Combat" (Type 2): whether `aircraft` keeps a target in the
// air (AircraftClass::Update drops it otherwise): in the series with a
// weapon (primary or secondary) whose projectile is AA, no other key.
bool Air_To_Air(AircraftClass * aircraft);

// "Temporal Warheads Still Affect Objects That Are Not Warpable" (Type 2):
// true in the series for a target whose type has Warpable=no, which then
// keeps its spawned aircraft and its mind-controlled units
// (TemporalClass::Fire).
bool Spares_Unwarpable(TechnoClass * target);

// "Amphibious Objects Sink When Chronoshifted Onto Water" (Type 2): true in
// the series for a type whose SpeedType may enter water (the [Water]
// land's cost above 0) and is not Hover (3, which gamemd floats already):
// the teleport locomotor then does not sink it there.
bool Swims(TechnoTypeClass const * type);

// "Hardcoded Wall/Gate Interactions" (Type 2): true in the series for a
// Gate=yes building type and an overlay with Wall=yes: the gate may be
// placed on the house's own such wall (CellClass::CanThisExistHere) and
// sells it when placed (BuildingClass::Unlimbo). Walls still join gates
// only as gamemd joins them (the manual's NB).
bool Gate_On_Wall(BuildingTypeClass const * type, int overlay);

// "Hospital/Armory Infantry Limbo" (Type 2): in the series, the infantry
// inside a Hospital=yes or Armory=yes building come out when it is
// destroyed, sold or undeployed: put down where it stands (as gamemd puts
// out a bio reactor's) and scattered; with NoCrew set they are killed
// instead, so none is left uncounted in limbo.
void Eject_Trainees(BuildingClass * building);

// "Moving Alpha Lights" (Type 2): in the series, Move_Alpha_Lights (from
// the main loop, after the logic's update) puts each alpha light where its
// object now is, placed as ObjectClass::Unlimbo places it, and asks for
// the old and the new area to be redrawn when it moved or turned.
// Alpha_Frame is the SHP frame drawn for `shape`: with n the largest power
// of 2 not above the image's frame count, one of its last n frames by the
// object's body facing (as gamemd picks an SHP vehicle's 8 facings: frame
// 0 north); 0 for one frame, outside the series, or for an object that is
// no techno. Modelled: the manual's "largest n frames" read as the last n.
void Move_Alpha_Lights();
int Alpha_Frame(AlphaShapeClass const * shape);

// "Jumpjet Shadows" (Type 2): true in the series for a vehicle in the air
// whose type is JumpJet= or BalloonHover= (gamemd's own pair), not carried
// by a carryall and not a visceroid: its SHP shadow is drawn on the ground
// below it (TechnoClass::DrawObject, UnitClass::DrawAsSHP). Shadow_Drop is
// how many pixels lower that is.
bool Ground_Shadow(TechnoClass const * techno);
int Shadow_Drop(TechnoClass const * techno);

// "Vehicle Paradrop Offset" (Type 2): true in the series for a passenger
// that is no infantry: AircraftClass::Drop_Paratrooper drops it on its
// cell's centre, not on an infantry spot.
bool Centred_Drop(FootClass const * passenger);

// Restored Tiberian Sun logic, "EMP" (gamma1type3.cpp). Read_Warhead_Type
// takes [Warhead] EMP.Duration= (frames, default 0: no EMP), EMP.Cap=
// (default -1; modelled: the manual gives none) and AffectsEnemies=
// (default yes); Read_Techno_Type takes ImmuneToEMP= and the EMPIMMUNE
// entry of VeteranAbilities= and EliteAbilities=. EMP_Counter is the
// manual's rule for a lock of `counter` frames hit by `duration` and
// `cap`. Immune_To_EMP: the ability by veterancy (an elite one has its
// veteran abilities too), else the key, else the default by kind (a
// building unless powered with a drain, a radar, a superweapon, an
// undeployer, a unit powerer, a gap generator, a sensor or a laser fence
// post; infantry unless Cyborg=; a vehicle or an aircraft only when
// Organic=). Apply_EMP (BulletClass::Detonate) sets the lock
// (TechnoClass::EMPLockRemaining, which gamemd counts down and obeys) of
// every techno on a cell within the warhead's CellSpread (a building on
// any of its cells), not immune, not an ally's without AffectsAllies= or
// an enemy's without AffectsEnemies=, not of the firer's type when
// TypeImmune=. A lock that starts disables as gamemd's unused EMPulseClass
// does (a building's DisableStuff and radar; a foot's locomotor off and
// stopped, with [General] EMPulseSparkles after 0..25 frames), crashes an
// aircraft in the air and kills a spawner's aircraft; one that a negative
// duration ends wakes the techno as gamemd's countdown does. Modelled:
// voxels are not darkened, slave miners and unloading units are not
// treated apart. Gamma 2 (0.2) changes the pulse: see Gamma2::Read_Emp.
void Read_Warhead_Type(WarheadTypeClass const * warhead, INIClass * ini);
void Read_Techno_Type(TechnoTypeClass const * type, INIClass * ini);
int EMP_Counter(int counter, int duration, int cap);
bool Immune_To_EMP(TechnoClass const * techno);
void Apply_EMP(WarheadTypeClass const * warhead, CoordStruct const & coords, TechnoClass * firer);

// "SellUnit": a vehicle sold while in a Tank Bunker leaves it first
// (FootClass::Sell; BuildingClass::ClearBunker), true when it did.
// "PowerToggle": true in the series for no object under the click
// (DisplayClass::LeftMouseButtonUp then toggles nothing).
bool Leave_Bunker(FootClass * unit);
bool Toggles_Nothing(ObjectClass const * object);

// Restored Tiberian Sun logic, "Spotlights" (gamma1type3.cpp). The light
// of a HasSpotlight building is made as gamemd makes it (the typeless
// Unlimbo read is skipped, as Alpha 3 does); Read_Techno_Type also takes
// HasSpotlight= for vehicles, infantry and aircraft, Spotlight.StartHeight=
// (250), Spotlight.Distance= (1024), Spotlight.AttachedTo= (body, turret,
// barrel: a turret's facing only with Turret=) and Spotlight.DisableRed=,
// DisableGreen=, DisableBlue=, DisableColor= (SpotlightClass's flags 2, 4,
// 8 and 1, which gamemd's circle already obeys). Light_Up (FootClass::
// Unlimbo) gives such a unit a BuildingLightClass unless it has one;
// Light_Out (FootClass::Limbo) ends it as a building's goes (UnInit).
// Aim_Spotlight (BuildingLightClass::Update): true for a unit's light,
// put Spotlight.Distance ahead along its facing on the ground there.
// Draws_Spotlight (BuildingLightClass::DrawIt): a unit's light shows while
// the unit is alive and on the map (no stray widening); Spotlight_Height:
// its beam's top over the unit, else `height` (a building's 430);
// Spotlight_Flags: the colour flags of the owner's type, buildings' too.
// Modelled: a cloaked unit's light shows; a building's StartHeight= is
// not read. Gamma 8 (0.C) changes the default height, drops barrel and
// keeps and hides the light through a cloak (gamma8.h, "Lights").
unsigned Spotlight_Flags(ObjectClass const * owner);
bool Draws_Spotlight(ObjectClass const * owner);
int Spotlight_Height(ObjectClass const * owner, int height);
bool Aim_Spotlight(BuildingLightClass * light);
void Light_Up(FootClass * foot);
void Light_Out(FootClass * foot);

// Restored Tiberian Sun logic, "Laser Fences" (gamma1type3f.cpp). A post
// lights its fences (CreateEndPost) when its build-up ends, in
// BuildingClass's construction mission through Place; but its mission is
// still Construction then, for which IsPowerOnline and CreateEndPost's
// post test answer no, and nothing lights them again until the post's
// power changes: gamemd's fences stay dark. Finish_Post (after that Place
// and the Guard mission queued) lights them again with the queued mission
// standing for the current one.
void Finish_Post(BuildingClass * post);

// "Amphibious Voxel Changes" (gamma1type3f.cpp; Gamma 1 only, Gamma 2's
// WaterImage= in its place): [VehicleType]
// WaterVoxel= (any text; the rules file's) gives a voxel vehicle without
// Turret= its "%sWO" pair, as NoSpawnAlt= does (Water_Voxel, in
// ObjectTypeClass::LoadVoxel), drawn in place of the body while it is on
// a water cell, not on a bridge (Water_Body, in UnitClass's voxel
// drawing). Modelled: a map's WaterVoxel= is not read; the shadow keeps
// the body.
bool Water_Voxel(ObjectTypeClass const * type);
bool Water_Body(UnitClass const * unit, TechnoTypeClass const * art);
void Reset_Type3f();

// Restored Tiberian Sun logic, "Firestorm Wall" and the superweapon
// Type=Firestorm (gamma1type3f.cpp); gamemd keeps the house's switch
// (FirestormActive, which blocks movement through the sections and makes
// Inviso projectiles stop at them), the sections laid between posts, the
// old charge and drain and its TXT_FIRESTORM_ON, but nothing switches it
// on and the sections draw frame 0. Read_Super_Weapon_Type: Type=Firestorm
// (kind none for gamemd; UseChargeDrain= forced on and Action= off, one
// click). Read_Firestorm_Wall: [BuildingType] Firestorm.Wall= into
// gamemd's FirestormWall. Read_Bullet_Type: [Projectile]
// SubjectToFirestorm= (default yes; gamemd's IgnoresFirestorm= is kept).
// Launch_Firestorm (SuperClass::Launch): true for such a weapon, which
// the computer's launch switches to draining as ClickFire does for the
// player. Firestorm_Update (HouseClass::Update, after the weapons'
// charge): the house's FirestormActive while one of its present firestorm
// weapons drains; while on, each of its sections keeps an FSIDLE
// animation (FirestormAnim) and kills the vehicles, infantry and aircraft
// on its cell (FSGRND) and the aircraft flying over it (FSAIR), as a lit
// laser fence kills. Firestorm_Frame (BuildingClass::GetShapeNumber): a
// section's frame is its connections (GetFWFlags), plus half the frames
// while on. Firestorm_Stops (BulletClass::Update): a projectile of a
// house neither the section's nor allied, on a burning section's cell,
// goes without exploding (FSAIR over 104 leptons above the ground, else
// FSGRND); true then. Modelled: the computer does not switch its
// firestorm on by itself; the wall's own strength is gamemd's.
void Read_Super_Weapon_Type(SuperWeaponTypeClass * type, INIClass * ini);
void Read_Firestorm_Wall(TechnoTypeClass * type, INIClass * ini);
void Read_Bullet_Type(BulletTypeClass const * type, INIClass * ini);
bool Launch_Firestorm(SuperClass * super);
void Firestorm_Update(HouseClass * house);
int Firestorm_Frame(BuildingClass const * wall, int frame);
bool Firestorm_Stops(BulletClass * bullet);
// Whether the weapon type is Type=Firestorm (for Gamma 7).
bool Firestorm_Super(SuperWeaponTypeClass const * type);

// The side and country sections (gamma1side.cpp; the manual's "Sides &
// Countries"), read with the rules' [General] and a map's (a later read
// without a key keeps it), for any side in [Sides] and any country in
// [Countries]. Read_Sides: from Read_General.
//
// [Side] DefaultDisguise=, Crew=: the side's disguise for its spies and
// permanently disguised infantry, and its crew; null for no key or a name
// that makes no infantry type (gamemd's then: AlliedDisguise,
// SovietDisguise, ThirdDisguise past the second side; AlliedCrew,
// SovietCrew, ThirdCrew, the Technician past the third).
void Read_Sides(CCINIClass * ini);
InfantryTypeClass * Default_Disguise(int side);
InfantryTypeClass * Crew(int side);
// Gamma 5 (0.5): [Side] Engineer=, Technician=, read in series 5 (null
// for no key or no such infantry type; Gamma5::Side_Engineer and
// Side_Technician give gamemd's then).
InfantryTypeClass * Side_Engineer(int side);
InfantryTypeClass * Side_Technician(int side);

// [Side] SurvivorDivisor=: the survivors of `building` with its side's
// divisor, counted as gamemd counts with its own (none for 0 or less, the
// divisor doubled when captured, the refund over it, 1 to 5); -1 when the
// side's section gives none (gamemd's: Allied, Soviet and Third divisors,
// none past the third side).
int Survivors(BuildingClass const * building);

// Survivors (gamma1survivors.cpp), read with the techno type
// (Read_Techno_Type; a later read without a key keeps it). Passengers:
// Survivor.Rookie/Veteran/ElitePassengerChance= (percent by the vehicle's
// rank; -1, the default, leaves them to the game) - Passengers_Escape,
// from UnitClass::ReceiveDamage (not for ignored defences or a bomb) and
// AircraftClass's, before the game's own: each passenger lives by the
// chance and is placed on the first of the vehicle's cell and the eight
// around it Unlimbo takes (from the air by parachute, a Crashable type's
// and above 0xD0 leptons alike); otherwise, or when nowhere takes it, it
// is killed by the attacker (RegisterDestruction, UnInit). Its health and
// experience are its own; a computer's joins the vehicle's team or hunts.
// Pilots: Survivor.PilotCount= (1 for a Crewed= type, else 0), each living
// by Survivor.Rookie/Veteran/ElitePilotChance= (percent; -1: the game's
// draw against [General] CrewEscape), of Survivor.Side#= for the owner's
// side (its crew otherwise, Crewed= or not) - Pilots, in place of the
// game's crew (not with a hijacker inside or when escape is prevented):
// placed where the vehicle was (by parachute from the air) with half its
// type's Strength and the vehicle's experience, guarding (hunting for a
// computer), selected when the vehicle was, the first taking a tag that
// moves on; one that does not live, or is placed nowhere, is killed by the
// attacker unless the chance is 0.
void Read_Survivor_Keys(TechnoTypeClass const * type, INIClass * ini);
bool Passengers_Escape(TechnoClass * vehicle, ObjectClass * attacker, bool selected);
bool Pilots(TechnoClass * vehicle, ObjectClass * attacker, bool selected);
// Gamma 5 (0.5): the techno type's Survivor.Side#= for the owner's side
// (null: not given), a building's crew there.
InfantryTypeClass * Survivor_Side(TechnoClass const * techno);

// Operator= (gamma1operator.cpp): an InfantryType (an unknown name: none)
// or _ANY_ (any soldier) that must ride inside before the techno works.
// Operated: whether it does (yes without the key). Operate, each frame of
// UnitClass::Update: a unit without one is switched off (Deactivate, as a
// robot tank without its control centre) and on again when one is in
// (unless a robot tank's centre is down too). BuildingClass::GetFireError
// gives a building without one "cannot fire" (6, as without power).
// Gamma 12 (Ares 3.0): a list of InfantryTypes and VehicleTypes (unknown
// names left out; none known: no operator), any one of them inside will
// do, and _ANY_ takes any passenger (Gamma12::Unoperated: no cloaking of
// its own without one).
void Read_Operator(TechnoTypeClass const * type, INIClass * ini);
// Needs_Operator: the techno has the key; Is_Operator: `passenger` is
// one it asks for (Gamma 2's KillDriver=). Gamma 2: a neutralised vehicle
// is not switched on (Gamma2::Neutralised).
bool Operated(TechnoClass const * techno);
void Operate(UnitClass * unit);
bool Needs_Operator(TechnoClass const * techno);
bool Is_Operator(TechnoClass const * techno, ObjectClass const * passenger);

// Solid buildings (gamma1solid.cpp): [Projectile] SubjectToBuildings= (no;
// Read_Solid_Bullet, with Read_Bullet_Type) and [BuildingArt] SolidHeight=
// (cells, 0; negative: the art's whole Height; Read_Solid_Height, from the
// type's image section of the art, with Read_Techno_Type). Hits_Solid_
// Building, in BulletClass::ShouldExplode after the walls and cliffs: a
// projectile that is subject to buildings explodes in a cell holding a
// building (not the one that fired it) with a solid height while it flies
// lower than that many cells of 256 leptons above the ground.
void Read_Solid_Bullet(BulletTypeClass const * type, INIClass * ini);
void Read_Solid_Height(TechnoTypeClass const * type);
bool Hits_Solid_Building(BulletClass const * bullet, CellClass const * cell);
// For Gamma 7's rework: whether the projectile is subject to buildings;
// the art's SolidHeight (0 without); whether any art gives one.
bool Subject_To_Buildings(BulletTypeClass const * type);
int Art_Solid_Height(BuildingTypeClass const * type);
bool Any_Art_Solid();

// Urban combat pass-through (gamma1trench.cpp): [BuildingType]
// UC.PassThrough= (a chance, 0), UC.FatalRate= (0), UC.DamageMultiplier=
// (100%), read with Read_Techno_Type; [Projectile] SubjectToTrenches= (yes;
// no: the pass-through counts as 100% where it is above 0), read with
// Read_Bullet_Type. Note_Detonating: BulletClass::Detonate names its
// projectile around its damage. Pass_Through, at the top of
// BuildingClass::ReceiveDamage's own damage (not with the defences
// ignored, nor for healing): with occupants, a shot passes by the chance;
// one occupant drawn at random is then killed outright by UC.FatalRate
// (RegisterDestruction by the attacker) or takes the damage times
// UC.DamageMultiplier (ReceiveDamage; a dead one leaves the building at
// once), and the building takes nothing.
void Read_Pass_Through(TechnoTypeClass const * type, INIClass * ini);
void Read_Trench_Bullet(BulletTypeClass const * type, INIClass * ini);
void Note_Detonating(BulletClass const * bullet);
// The projectile noted (null outside its damage; Gamma 7's direct hits).
BulletClass const * Detonating_Bullet();
bool Pass_Through(BuildingClass * building, int const * damage, WarheadTypeClass * warhead, ObjectClass * attacker,
	bool ignoreDefenses, HouseClass * attackingHouse);

// Raids (gamma1trench.cpp): [BuildingType] Bunker.Raidable= (no; read with
// Read_Techno_Type). Raidable_By, in BuildingClass::CanBeOccupiedBy: an
// empty raidable building takes an occupier of any other house (room, health
// and mind control tested as before). Raid, at the end of
// InfantryClass::OccupyBuilding: the building goes to the occupier's house
// (not a neutral one's: gamemd's own garrison rule has those), its true
// owner kept. Return_Raided, in BuildingClass::Update after the garrison
// owner: empty again, it goes back. Raided, in BuildingClass::CanBeSold: a
// raided building cannot be sold.
void Read_Raidable(TechnoTypeClass const * type, INIClass * ini);
bool Raidable_By(BuildingClass const * building, InfantryClass const * infantry);
void Raid(BuildingClass * building, InfantryClass * infantry);
void Return_Raided(BuildingClass * building);
bool Raided(BuildingClass const * building);

// Rubble (gamma1trench.cpp): [BuildingType] Rubble.Destroyed= and
// Rubble.Intact= (building type names, read with Read_Techno_Type).
// Leave_Rubble, at the end of BuildingClass::AfterDestruction: the
// Rubble.Destroyed type stands where the building stood (its top left
// cell), for the same house, at once (no build-up), with 99% of its
// Strength; Capturable, TogglePower, ClickRepairable and CanBeOccupied are
// forced off on that type and Unsellable on; nothing when it does not fit.
// Rebuild_Rubble, where an engineer would repair an allied building in
// InfantryClass's update: the Rubble.Intact type takes the rubble's place
// (the rubble stands again when it does not fit) and the engineer walks
// away instead of going in.
// Gamma 2 (0.2): the rubble is made at its full Strength, ClickRepairable
// no more forced off; Rubble_Repairable is true for a building whose
// type has Rubble.Intact=, which an engineer always may repair (the
// repair cursor in InfantryClass's mouse, the full-health check before
// the repair); the Intact building comes with 1% of its Strength (at
// least 1). Destroyed and Intact types must have the original's
// foundation (the built-in shape, or a custom one of the same size and
// cells; a custom one never matches a built-in one): on a mismatch Fatal
// ends the game, where Gamma 1 put the replacement only when it fit.
// Modelled: the foundations are compared as the replacement is made.
// Gamma 6 (0.8): Rubble.Destroyed.Remove= (the building goes, no
// rubble), .Owner= (default, civilian, special, neutral: Delivery_Owner's
// houses, the owner when none is in the game), .Strength= (Rubble_Health:
// 1 to Strength as given, -1 to -99 that percentage, at least 1, anything
// else full; the rubble's default full), .Anim= (at the building's centre,
// as it goes or turns rubble); Rubble.Intact.Remove= (the rubble goes
// once the engineer is out: Rebuild_Rubble answers the rubble itself,
// Finish_Rubble after the engineer leaves takes it off; an engineer may
// repair such rubble at full health), .Owner=, .Strength= (default -1,
// 1%), .Anim= (the rebuilt building's centre, or the rubble's as it
// goes). Rubble_Owner_Kind: the .Owner= kind (destroyed or intact).
// Modelled: where the animations play.
// Gamma 12 (3.0): the rubble keeps its type's TogglePower= and
// Unsellable=; Capturable=no and CanBeOccupied=no are still forced (no
// occupants, no capture); an engineer that rebuilds rubble gets the
// RepairTrench cursor (Gamma 9's Action_Cursor).
void Read_Rubble(TechnoTypeClass const * type, INIClass * ini);
int Rubble_Health(int key, int strength);
int Rubble_Owner_Kind(BuildingTypeClass const * type, bool destroyed);
void Finish_Rubble(BuildingClass * building);
void Leave_Rubble(BuildingClass * building);
BuildingClass * Rebuild_Rubble(BuildingClass * building);
bool Rubble_Repairable(BuildingClass const * building);
bool Same_Foundation(BuildingTypeClass const * one, BuildingTypeClass const * other);

// Trench traversal (gamma1trench.cpp): [BuildingType] IsTrench= (a name,
// read with Read_Techno_Type). Trench_Neighbour: an occupied building and
// another of the same trench name whose foundations touch (the eight
// cells around), which may take the first occupant (CanBeOccupiedBy);
// BuildingClass::MouseOverObject answers the enter action there and
// ObjectClickedAction sends it as the Enter mega mission. Traverse_Trench,
// where EventClass::Execute carries that mission out: the occupants move
// over front to back while the other takes them (OccupyBuilding).
void Read_Trench(TechnoTypeClass const * type, INIClass * ini);
bool Trench_Neighbour(BuildingClass const * building, ObjectClass const * object);
bool Traverse_Trench(TechnoClass * techno, ObjectClass * object);

// Custom foundations (gamma1foundation.cpp): [Art] Foundation=Custom (in
// the image's section, or the type's own as the shape is read) with
// Foundation.X= and Foundation.Y= (the size in cells), Foundation.# (x,y
// from the top left cell; at most Max_Custom_Cells) and
// FoundationOutline.Length= with FoundationOutline.# (the cells around).
// Read_Custom_Foundation, at the end of the art part of
// BuildingTypeClass::LoadFromINI and after a save's types are loaded:
// FoundationData and FoundationOutside point at the type's lists (padded
// with end markers: the placement preview copies 120 cells, war factories
// read the outline's eleventh); the shape read as before stays.
// Custom_Width and Custom_Height (0: not custom) answer for
// GetFoundationWidth, GetFoundationHeight, IsVehicle and Dimension2;
// Custom_Radar_Pixels lays its size out for RadarClass::
// GetFoundationPixels; Foundation_Rest: the cells past the 31 that
// MapClass::AddContentAt and RemoveContentAt copy.
int const Max_Custom_Cells = 49;     // the placement preview's second copy holds 50 with the end
int const Map_Foundation_Cells = 31; // the map's content copy holds 32 with the end
void Read_Custom_Foundation(BuildingTypeClass * type);
int Custom_Width(BuildingTypeClass const * type);
int Custom_Height(BuildingTypeClass const * type);
DynamicVectorClass<Point2D> * Custom_Radar_Pixels(BuildingTypeClass const * type, float scale);
CellStruct const * Foundation_Rest(ObjectClass const * object);

// Prerequisites (gamma1prereq.cpp): [TechnoType] Prerequisite.
// RequiredTheaters= (theater names; all by default), Prerequisite.
// Negative= (any one owned bars it), Prerequisite.Lists= with Prerequisite.
// List#= (1 .. Lists; any one list met will do; List0 takes Prerequisite='s
// place) and Prerequisite.StolenTechs= (every index stolen); [General
// Prerequisites] NAME=buildings: new groups, and POWER, FACTORY, BARRACKS,
// RADAR, TECH and PROC named again (PROC keeps
// PrerequisiteProcAlternate). Lists are read up to 2,048 characters, names
// resolved at the first question. Read_Prerequisites with the type's keys
// (the rules read afresh, a map's on top); Read_Generic_Prerequisites from
// Read_General. HouseClass::CanBuild asks Theater_And_Negative before
// PrerequisiteOverride (which lifts neither), Stolen_Techs_Met with
// RequiresStolen*Tech, and Prerequisite_Lists before its own loop (-1:
// nothing of the library's in them, gamemd's loop answers; 0 not met; 1
// met). Steal_Tech_Index (SpyEffect.StolenTechIndex=), Tech_Stolen;
// Forget_House_Techs as a house goes (~HouseClass). Gamma 2 (0.2): the
// indices run from 0 to 31; another SpyEffect.StolenTechIndex= steals
// nothing and another Prerequisite.StolenTechs= entry asks for nothing.
void Read_Prerequisites(TechnoTypeClass const * type, INIClass * ini);
void Read_Generic_Prerequisites(CCINIClass * ini);
bool Theater_And_Negative(HouseClass const * house, TechnoTypeClass const * type);
bool Stolen_Techs_Met(HouseClass const * house, TechnoTypeClass const * type);
int Prerequisite_Lists(HouseClass const * house, TechnoTypeClass const * type);
void Steal_Tech_Index(HouseClass const * house, int index);
bool Tech_Stolen(HouseClass const * house, int index);
void Forget_House_Techs(HouseClass const * house);

// Spy effects and Secret Labs (gamma1spy.cpp). [BuildingType]
// SpyEffect.Custom=yes: BuildingClass::Infiltrate makes the type's effects
// in place of gamemd's one (Spy_Effects; false: gamemd's), each as set:
// .ResetRadar (the owner's map shrouded again), .RevealRadar (a Radar=yes
// building: what the owner's objects see now is revealed to the spy, and
// the engine's spied mask passes the owner's reveals on while it stands),
// .PowerOutageDuration= (frames), .StolenMoneyAmount= or else
// .StolenMoneyPercentage= (never more than the owner has; Gamma 12: the
// percentage first, the amount its cap),
// .ResetSuperweapons (SuperWeapon, SuperWeapon2 and its upgrades'),
// .StolenTechIndex= (-1 none), .UnitVeterancy (a vehicle or infantry
// factory: the spy's new ones of that kind start veteran) and
// .RevealProduction (the cameo of what it makes over it while selected).
// [BuildingType] SecretLab.PossibleBoons= (Lab_Boon_Count -1 without; any
// TechnoType, aircraft too) in place of the rules' three lists, and
// SecretLab.GenerateOnCapture= (Captured_Secret_Lab: drawn again as
// SetOwningHouse lists it with the new owner); [TechnoType]
// Secret.RequiredHouses= and Secret.ForbiddenHouses= (countries), asked
// as a boon is drawn (Boon_Allowed; any boon for a lab without an owner).
void Read_Spy_And_Lab(TechnoTypeClass const * type, INIClass * ini);
bool Spy_Effects(BuildingClass * building, HouseClass * spyHouse, bool evented);
int Lab_Boon_Count(BuildingClass const * lab);
TechnoTypeClass * Lab_Boon(BuildingClass const * lab, int index);
bool Boon_Allowed(TechnoTypeClass const * boon, HouseClass const * owner);
void Captured_Secret_Lab(BuildingClass * lab);

// Art keys (gamma1art.cpp). [InfantryType] IsCow= and IsDesolator=
// (Is_Cow, Is_Desolator: the key when given, else gamemd's name check
// `named`); a Gunner=yes vehicle reads the IFV's turret keys
// (Gunner_Reads_IFV, UnitTypeClass::LoadFromINI); [TechnoType]
// Insignia.Rookie=, .Veteran=, .Elite= (SHP names; Draw_Insignia from
// DrawVeterancyPips, frame 0 where gamemd draws its own, false: gamemd's,
// as for negative veterancy), Parachute.Anim= (Parachute_Anim as
// ObjectClass::SpawnParachuted makes the canopy; fallback the rules'),
// AlternateTheaterArt= (Gamma 2, 0.2: the 0.1 manual held it hidden for
// 0.2; Theater_Art at the top of LoadTheaterImage: the
// image becomes the image name plus the theater's letter when the art INI
// has that section, so the art keys read after it come from there, else
// the image's own name; the rules INI's key); [Art] CameoPalette= and
// [SuperWeapon] SidebarPalette= (palette files; Cameo_Palette for the
// sidebar's cameo, a super weapon's found by its SidebarImage; fallback
// cameo.pal). Read_Art_Keys with the type's keys, Read_Sidebar_Palette
// with a super weapon's.
void Read_Art_Keys(TechnoTypeClass const * type, INIClass * ini);
void Read_Sidebar_Palette(SuperWeaponTypeClass const * type, INIClass * ini);
bool Is_Cow(InfantryTypeClass const * type, bool named);
bool Is_Desolator(InfantryTypeClass const * type, bool named);
bool Gunner_Reads_IFV(UnitTypeClass const * type);
bool Draw_Insignia(TechnoClass const * techno, Point2D const * location, RectangleStruct const * bounds);
AnimTypeClass * Parachute_Anim(ObjectClass const * object, AnimTypeClass * fallback);
ConvertClass * Cameo_Palette(TechnoTypeClass const * type, SHPStruct const * cameo, ConvertClass * fallback);
void Theater_Art(ObjectTypeClass * type);
// The drawer of a palette file (six-bit colours; one per name, any case;
// null for a file not found), as the cameo palettes are made; Gamma 2's
// CustomPalette= too.
ConvertClass * File_Palette(char const * file);

// [Side] AI.BaseDefenseCounts= (one number a difficulty, 0 past the list)
// and AI.BaseDefenses= (-1 when the section gives none; a name that makes
// no building type null), in place of [AI]'s Allied, Soviet and Third
// lists (gamemd: the third side's defences and no defence gaps past it).
bool Counts_Answer(int side);
int Base_Defense_Count(int side, int difficulty);
int Base_Defenses(int side);
BuildingTypeClass * Base_Defense(int side, int index);

// [Side] ParaDrop.Types= (infantry and vehicle types) and ParaDrop.Num=:
// the side's paradrop (Type=ParaDrop; the American one stays the
// country's), a key not given being gamemd's list of the side (Ally for
// the first, Yuri for the third, Sov for any other). One PDPLANE for each
// type that is one, carrying its number; lists of unequal length drop
// none, as gamemd's Allied and Yuri lists. False when the side's section
// gives neither key (gamemd's paradrop). Board_Units (Create_Paradrop): a
// plane sent for vehicles boards them; false when none is being sent.
bool Para_Drop(HouseClass * house, int plane, CellClass * target);
bool Board_Units(TechnoClass * plane, HouseClass * house, int kind, int count);
// Gamma 2 (Ares 0.2) adds, read here in series 2: [Country]
// ParaDrop.Types= and ParaDrop.Num= (each over the side's key); [Country]
// and [Side] ParaDrop.Aircraft= (Drop_Plane: the paradrop's plane, the
// country's, else the side's, else `plane`, PDPLANE; Para_Drop takes it
// too); [Country] and [Side] Parachute.Anim= (House_Parachute, from
// Parachute_Anim after a type's own: the owner's country's, else its
// side's, else `fallback`, the rules' Parachute=). Names no type has are
// passed over. The American paradrop stays gamemd's.
int Drop_Plane(HouseClass const * house, int plane);
// Gamma 2 (Ares 0.2): a Type=ParaDrop or Type=AmerParaDrop weapon with
// [SuperWeapon] ParaDrop.* keys (Read_Super_Drop_Keys; Paradrop.* read
// alike) sends its own planes (Super_Para_Drop, false for a weapon without
// them): Drop_Planes of them (ParaDrop.Count=, 1; per country or side as
// below), plane X by Drop_Plan: its aircraft (Aircraft=) and its types
// with their numbers (Types= with the Num= beside it), each read first
// under Paradrop.<country>.PlaneX., Paradrop.<side>.PlaneX., Paradrop.PlaneX.
// (from the second plane), then Paradrop.<country>., Paradrop.<side>.,
// Paradrop.; then the house's (Drop_Plane; the American paradrop's
// AmerParaDropInf=/Num=, else the country's and side's ParaDrop.Types=/
// Num=, else gamemd's side lists). Each type that is one flies in its own
// plane, as gamemd's paradrop.
void Read_Super_Drop_Keys(SuperWeaponTypeClass const * type, INIClass * ini);
int Drop_Planes(SuperWeaponTypeClass const * type, HouseClass const * house);
void Drop_Plan(SuperWeaponTypeClass const * type, HouseClass const * house, int number, int plane, int & aircraft,
	std::vector<std::string> & types, std::vector<int> & numbers);
bool Super_Para_Drop(SuperWeaponTypeClass const * type, HouseClass * house, int plane, CellClass * target);
AnimTypeClass * House_Parachute(HouseClass const * house, AnimTypeClass * fallback);

// [Country] RandomSelectionWeight= (default 1): a random country
// (SessionClass::Random_Side) is any Multiplay=yes country, each as likely
// as its weight over the sum of theirs (none for 0); gamemd draws one of
// the first ten. -1 when no country weighs anything.
int Random_Country();

// [Country] AI.PowerPlants=: the computer short of power builds the last
// of the list it can build (CanBuild; as gamemd's Soviets take the
// advanced plant when they can), else the first; `plant`, gamemd's choice
// (GDIPowerPlant, ThirdPowerPlant, NodAdvancedPower or NodRegularPower),
// without the key.
BuildingTypeClass * Ai_Power_Plant(HouseClass * house, BuildingTypeClass * plant);

// The side and country sections' menu, loading screen, taunt and sidebar
// keys (gamma1ui.cpp), read as the keys above (Read_Side_Faces, from
// Read_General). Countries past the tenth up to the 32nd (MaxCountries,
// "The [Countries] list can contain up to 32 countries"), Multiplay=yes
// with a UIName, are offered and chosen as the ten are
// (Playable_Country); gamemd offers the first ten. A key not given is
// gamemd's file or text (none past the tenth country).
//
// [Country] File.Flag= (GDlgSupp::SideIcon): the country's flag PCX.
// File.LoadScreen= (LoadProgressManager): the loading screen, its one
// "%s" the screen's width (640 or 800). File.LoadScreenPAL= (OwnerDraw):
// its palette. File.Taunt= (VoxClass::PlayTaunt): the taunts, its one
// "%02i" the taunt's number (01 to 08); only for the first 16 countries,
// as the taunt's code holds four bits of country. The formats are never
// handed to the C library: a name with another conversion is none.
// LoadScreenText.Name=, .SpecialName=, .Brief= (LoadProgressManager; 0,
// 1 and 2 for Load_Screen_Label) and MenuText.Status= (GDlgSupp::
// SideName): CSF labels.
inline constexpr int MaxCountries = 32;
void Read_Side_Faces(CCINIClass * ini);
bool Playable_Country(int country);
BSurface * Country_Flag(int country);
bool Load_Screen(int country, char const * width, char * name, unsigned size);
char const * Load_Screen_Palette(int country);
bool Taunt_Name(unsigned country, int number, char * name, unsigned size);
char const * Load_Screen_Label(int country, int which);
char const * Status_Label(int country);

// [Side] LoadScreenText.Color= (R,G,B; ProgressScreenClass::
// GetSideScheme and GetLocalScheme): the loading screen's text colour for
// the side (gamemd: AlliedLoad for the first side, SovietLoad for the
// others), a scheme made of it. Sidebar.MixFileIndex= (Game::
// Prepare_Side_Mixfiles): the number n of the side's SIDECnnMD.MIX,
// SIDECnn.MIX and SIDENCnn.MIX (gamemd: the side's number plus one, Yuri's
// side the Soviet's), 0 for none. Sidebar.YuriFileNames= (OwnerDraw's side
// shapes and palettes): whether the side's sidebar takes the Yuri names
// (RADARY.SHP, UIBKGDY.PAL...); -1 for no key (gamemd: Yuri's side only).
// Gamma 2 (0.2): the side's key is gone; Load_Scheme answers for a
// multiplayer game with the local player's [Country] LoadScreenText.Color=
// (a [Colors] scheme name), else Purple for Yuri's side (the third), else
// gamemd's choice; for a campaign with Campaign_Load_Scheme (also asked
// where ProgressScreenClass::Draw colours the campaign player's name):
// missionmd.ini's [Mission] LoadScreenText.Color= for the mission being
// loaded (SessionClass::ScenarioFilename, read once a mission), else
// AlliedLoad for a mission named ALL..., SovietLoad for SOV..., else
// gamemd's (red). Modelled: the purple scheme's name and the prefixes
// (the documentation names neither).
ColorScheme * Load_Scheme(int side);
ColorScheme * Campaign_Load_Scheme();
int Sidebar_Mix(int side);
int Yuri_File_Names(int side);

// The weapons (gamma1weapons.cpp). Read_Weapon_List (Read_General, the
// rules' and a map's): each weapon named in [WeaponTypes] is made, as
// gamemd makes [Warheads]' (FindOrAllocate), and read with the other
// types; gamemd makes a weapon only when something names it.
// Read_Super_Weapon_Keys (Read_Super_Weapon_Type): SpyPlane.Count=
// (default 1) and Nuke.Sound= (default [AudioVisual] DigSound=).
// Spy_Plane_Count (SuperClass::Launch, the spy plane): the number of SPYP
// planes sent, whatever the Allied paradrop lists (gamemd: one for each
// entry of AllyParaDropInf, none when AllyParaDropNum's length differs);
// -1 out of the series. Nuke_Sound (the nuclear missile's launch): the
// weapon's siren, `sound` (DigSound) without the key; a name that is no
// sound plays none.
void Read_Weapon_List(CCINIClass * ini);
void Read_Super_Weapon_Keys(SuperWeaponTypeClass const * type, INIClass * ini);
int Spy_Plane_Count(SuperWeaponTypeClass const * type);
int Nuke_Sound(SuperWeaponTypeClass const * type, int sound);

// Superweapon keys (gamma1supers.cpp), read with the weapon
// (Read_Super_Weapon_Type; a later read without a key keeps it).
// Money_Amount: the weapon's Money.Amount= (0 outside the series).
int Money_Amount(SuperWeaponTypeClass const * type);
// Money.Amount= (credits, 0): End_Fire (SuperClass::ClickFire, after its
// launch, Begin_Fire before) gives them to the owner (GiveMoney) or takes
// them (TakeMoney) when the weapon was ready, money or not.
// SW.Animation= and SW.AnimationHeight= (leptons): End_Fire plays it at
// the cell's centre, that high over the ground. EVA.Activated=: said in
// place of the launch's own line (Announce, through Announce_Line) or,
// for a weapon whose launch says none, by End_Fire (unless launches are
// muted). EVA.Ready= and EVA.Detected=: Eva_Ready and Eva_Detected (the
// ready and detected lines, after Alpha 2's). SW.FireIntoShroud= (yes):
// no, and Super_Action (DisplayClass::DecideAction's aimed weapon) gives
// the weapon's "cannot" action under shroud. Action=Custom: the weapon's
// own action, First 0x200 + 2 x its index, its cursor the same number
// (Custom_Cursor, Cursor_Data in gamma1cursor.h: Cursor.Frame/Count/
// Interval/MiniFrame/MiniCount/HotSpot, the attack cursor's frames with an
// interval of 5 at the centre), and the "cannot" one above it (NoCursor.*,
// each as Cursor.* when not given) where the executable answers another
// action (the Force Shield off one's own building); no weapon has the
// "cannot" action, so a click fires nothing (OrderSelection fires
// FindFirstOfAction's). A weapon that is not custom has the game's cannot
// cursor (60) for it. Building animations: Super_Anim_Of (BuildingClass's
// grand opening and animation update) matches the building's SuperWeapon=
// with the weapon's index alone (the executable compares it with the
// weapon's kind; Alpha 4's clones otherwise).
void Read_Super_Weapon_General(SuperWeaponTypeClass * type, INIClass * ini);
int Custom_Cursor(int action);
int Super_Action(SuperWeaponTypeClass const * type, CellStruct const & cell, int aimed);

// Whether `type`'s Cursor.MiniFrame= was given as -1 (Gamma 3's radar
// refusal; false outside the series).
bool Cursor_Mini_Frame_Off(SuperWeaponTypeClass const * type);
bool Super_Anim_Of(SuperWeaponTypeClass const * type, int superWeapon);
char const * Eva_Detected(SuperWeaponTypeClass const * type, char const * line);
char const * Eva_Ready(SuperWeaponTypeClass const * type, char const * line);
void Begin_Fire(SuperClass const * super);
char const * Announce_Line(char const * line);
void End_Fire(SuperClass const * super, CellStruct const & cell);
// SW.Animation= or SW.AnimationHeight= given.
bool Anim_Keys_Given(SuperWeaponTypeClass const * type);

// Superweapon types (gamma1supertypes.cpp), read with the weapon
// (Read_Super_Weapon_Type; a later read without a key keeps it).
// Type=SpyPlane: SpyPlane.Type= (an AircraftType, SPYP) and
// SpyPlane.Mission= (SpyPlane_Approach: a mission's name, underscores for
// spaces; an unknown one keeps the approach) for SuperClass::Launch's
// planes (Spy_Plane_Type, an index of AircraftTypeClass::Array or -1, and
// Spy_Plane_Mission). New types, none of gamemd's kinds (-1, so the AI
// fires none of them), launched by Launch_New_Type at the top of
// SuperClass::Launch (Is_New_Type): Type=SonarPulse, fired into water
// cells only (Cannot_Aim gives the "cannot" action elsewhere), uncloaks
// the cloaked and cloaking technos on water within SonarPulse.Range=
// cells and keeps those that cloak by their type (not by a rank's
// ability) from cloaking again for SonarPulse.Delay= frames (Sonar_Holds,
// in TechnoClass::IsReadyToCloak). Type=GenericWarhead detonates
// GenericWarhead.Warhead= with GenericWarhead.Damage= at the cell's centre
// (MapClass::DamageArea from the first of the owner's buildings granting
// the weapon, so DamageSelf= decides whether it is hurt; the warhead's
// damage animation). Type=UnitDelivery places the technos of SW.Deliver=
// 20 frames later (Super_Types_Update, each house's update), each on the
// first of the 100 cells around the target (the spread table) it may
// stand on and Unlimbo takes (infantry share a cell), the house's; a
// building that may be placed there, built up only with
// SW.DeliverBuildups=yes (otherwise idle at once). Gamma 6 (0.8):
// Deliver.Owner= (Deliver_Owner_Kind: 0 invoker, 1 neutral, 2 special, 3
// civilian; Delivery_Owner: the Neutral country's house, else the first
// Civilian house; the Special country's; the first Civilian house; none
// of them in the game: the invoker); the cells tried ring by ring of the
// spread table, each ring in an order the scenario's generator draws
// (Delivery_Order: "placed more random", modelled); a unit placed hunts
// for a computer, guards for a human. Gamma 9 (0.D): buildups always, a
// human's units area-guard, units on ore (not before; gamma9.h).
void Read_Super_Weapon_Kinds(SuperWeaponTypeClass * type, INIClass * ini);
int Spy_Plane_Type(SuperWeaponTypeClass const * type);
Mission Spy_Plane_Mission(SuperWeaponTypeClass const * type);
bool Is_New_Type(SuperWeaponTypeClass const * type);
// Gamma 2 (0.2): a sonar whose SW.Range= is negative uncloaks the whole
// map; Sonar_Action (after Gamma 2's keys) makes it fire from the cameo
// (Action 0) and Cannot_Aim lets it be fired at any cell.
void Sonar_Action(SuperWeaponTypeClass * type);
// The new type: 0 none, 1 SonarPulse, 2 GenericWarhead, 3 UnitDelivery;
// Gamma 6 (0.7): 4 DropPod, 5 HunterSeeker; (0.8) 6 EMPulse.
int New_Kind(SuperWeaponTypeClass const * type);
bool Cannot_Aim(SuperWeaponTypeClass const * type, CellStruct const & cell);
void Launch_New_Type(SuperClass * super, CellStruct const & cell);
void Super_Types_Update(HouseClass * house);
int Deliver_Owner_Kind(SuperWeaponTypeClass const * type);
HouseClass * Delivery_Owner(int kind, HouseClass * invoker);
void Delivery_Order(int * order, int count, Randomizer & random);
bool Sonar_Holds(TechnoClass const * techno);

// The weapons' effects (gamma1waves.cpp), read with the weapon
// (Read_Weapon_Type; a later read without a key keeps it).
//
// Radiation beams: Beam.Color= (R,G,B), Beam.IsHouseColor= (the firer's
// house colour), Beam.Duration= (frames) and Beam.Amplitude=; without a
// key gamemd's (ChronoBeamColor for a temporal warhead's beam, RadColor
// else; 15 frames; 40.0). Style_Beam (TechnoClass::Fire, after
// FireRadBeam and FireRadEruption): the given keys on the beam, an
// eruption's beams too (in place of their random period and amplitude).
void Read_Weapon_Type(WeaponTypeClass const * weapon, INIClass * ini);
void Style_Beam(RadBeam * beam, WeaponTypeClass const * weapon, HouseClass const * house);

// Electric bolts: Bolt.Color1=, Bolt.Color2=, Bolt.Color3= (R,G,B), each
// on its own (gamemd's palette colour without it). Bolt_Keys (through
// Alpha5::Color_Bolt, which keeps a bolt's colours while it lasts): the
// colours by line, 0 the first side line (Color1), 1 the middle (Color3),
// 2 the second side line (Color2); false when the weapon gives none.
// Modelled: which key draws which line (the manual says only "the three
// colors used to draw this Electric Bolt").
bool Bolt_Keys(WeaponTypeClass const * weapon, bool given[3], ColorStruct color[3]);

// Waves. Wave.IsLaser=, Wave.IsBigLaser= (TechnoClass::Fire): the weapon
// makes gamemd's unused laser wave (WaveType Laser, 1; BigLaser, 2;
// gamemd draws and ages both but no weapon makes them) as Sonic= makes
// its wave, but not kept as the object's wave (which would hold back its
// sonic weapons) and not for a Sonic= weapon; 0 for none. Wave.ReverseAgainstVehicles=, ...Buildings=,
// ...Infantry=, ...Aircraft=, ...Others= (all no; Vehicles yes for an
// IsMagBeam= weapon): Wave_Reversed answers whether the wave is made with
// its ends swapped, gamemd's direction being the reversed one for a
// magnetic beam and the other for the rest, so the defaults keep
// gamemd's waves but a magnetic beam's against anything but a vehicle.
// Modelled: which way is "reversed" (the manual gives only the
// defaults). Wave.Color= (R,G,B) and Wave.IsHouseColor=: Drawing_Wave
// (WaveClass's drawers) sets the tint of the wave being drawn, none
// without the keys (gamemd's shading); Wave_Tint answers it, Tint_Ripple
// (sonic and magnetic waves: each channel raised by itself times the
// ripple's raise times the tint over 64, so (0,64,64) is gamemd's sonic
// shading) and Tint_Laser (lasers: each channel raised by the laser's
// strength times the tint over 256, so (64,0,96) is gamemd's) shade with
// it. Modelled: the shading formulas. Wave_Damages (WaveClass::Update):
// whether a magnetic or laser wave hurts the cells it crosses as a sonic
// wave does ("All waves can now deal disruptor-style damage"), its
// weapon's AmbientDamage= not 0.
int Laser_Wave(WeaponTypeClass const * weapon);
bool Wave_Reversed(WeaponTypeClass const * weapon, AbstractClass const * target);
bool Drawing_Wave(WaveClass const * wave);
ColorStruct const * Wave_Tint();
void Tint_Ripple(int raise, int & red, int & green, int & blue);
void Tint_Laser(int laser, int & red, int & green, int & blue);
bool Wave_Damages(WaveClass const * wave);

// Ivan bombs per weapon (gamma1bombs.cpp), for a weapon whose warhead
// has IvanBomb=yes: IvanBomb.Warhead=, IvanBomb.Damage= (the detonation;
// [CombatDamage] IvanWarhead and IvanDamage without them), .Detachable=
// (yes: an engineer can take the bomb off; no: no DisarmBomb cursor, a
// BombDisarm warhead's weapon cannot fire at it and does not remove it),
// .DestroysBridges= (yes: a bomb on a bridge repair hut brings the bridge
// down as gamemd's do; no: the hut is hurt, the bridge stands), .Delay=
// (frames to the detonation; IvanTimedDelay), .AttachSound= and
// .TickingSound= (sound names; BombAttachSound and BombTickingSound),
// .Image= (a shape file shown over the carrier, "name.shp"; bombcurs.shp
// when absent or not found) and .FlickerRate= (IvanIconFlickerRate).
// Read_Bomb_Keys reads them with the weapon (Read_Weapon_Type; a later
// read without a key keeps it). Modelled: Detachable= and
// DestroysBridges= default to yes (gamemd's bombs; the manual gives no
// default), a name that is no sound plays none.
//
// Note_Bomb_Weapon (BulletClass's detonation, around
// BombListClass::Plant; null after it): the weapon planting. Arm_Bomb
// (Plant, once the bomb's frames are set): the bomb takes the weapon's
// keys while it lasts, its Delay= and TickingSound= at once (kept in the
// bomb's own fields, so saved with it; the other keys are not saved: a
// loaded bomb is gamemd's but for those two). Bomb_Attach_Sound,
// Bomb_Warhead, Bomb_Damage, Bomb_Destroys_Bridges, Bomb_Detachable and
// Bomb_Image answer the bomb's keys, gamemd's value (the second argument)
// without them. Bomb_Frame (BombClass::GetCurrentFlickerFrame): the
// manual's fuse over the whole shape, the frame (now less the planting
// frame) over (the bomb's delay over the shape's frames less one), one
// more for the second half of each flicker (the frame modulo twice the
// rate at least the rate), at most the last frame (gamemd: pairs of
// frames over the first 12, the 13th kept for "death bombs"); false out
// of the series and for a death bomb (gamemd's frame 12). A delay shorter
// than the frames counts as one frame a step, a shape of one frame shows
// it, no flicker for a rate of 0 (gamemd: divisions by zero). In Gamma 12
// (Ares 3.0) gamemd's overlay again, for any shape: blocks of two frames
// over the delay, a death bomb the last frame, a rate of 0 every frame of
// every block in turn (Overlay_Frame, gamma1bombs.cpp). Forget_Bomb
// (BombListClass::Update, as a bomb is deleted) and Forget_Bombs
// (BombListClass::Clear) drop the bombs' keys.
void Read_Bomb_Keys(WeaponTypeClass const * weapon, INIClass * ini);
void Note_Bomb_Weapon(WeaponTypeClass const * weapon);
void Arm_Bomb(BombClass * bomb);
int Bomb_Attach_Sound(BombClass const * bomb, int sound);
// IvanBomb.CanDetonateTimeBomb= (Gamma 4, Ares 0.4): whether the planter's
// house may set off this timed bomb at will, `rule` ([CombatDamage]
// CanDetonateTimeBomb) when not given or before series 4 (the detonate
// cursor, TechnoClass::MouseOverObject).
bool Bomb_Can_Detonate(BombClass const * bomb, bool rule);
// Death bombs (Gamma 9, Ares 0.D): IvanBomb.DeathBomb= and
// IvanBomb.DeathBombOnAllies= (no) make Arm_Bomb plant a death bomb on an
// enemy's or an ally's object (DeathBomb 1: it waits for the carrier's
// death or a detonation at will); Bomb_Can_Detonate_Death (the detonate
// cursor) IvanBomb.CanDetonateDeathBomb= over `rule` ([CombatDamage]
// CanDetonateDeathBomb); Bomb_Detonates_On_Sell (Gamma 2's Sold_Bomb)
// IvanBomb.DetonateOnSell= (yes; no: the bomb disarmed).
bool Bomb_Can_Detonate_Death(BombClass const * bomb, bool rule);
bool Bomb_Detonates_On_Sell(BombClass const * bomb);
WarheadTypeClass * Bomb_Warhead(BombClass const * bomb, WarheadTypeClass * warhead);
int Bomb_Damage(BombClass const * bomb, int damage);
bool Bomb_Destroys_Bridges(BombClass const * bomb);
bool Bomb_Detachable(BombClass const * bomb);
SHPStruct * Bomb_Image(BombClass const * bomb, SHPStruct * image);
bool Bomb_Frame(BombClass const * bomb, int * frame);
void Forget_Bomb(BombClass const * bomb);
void Forget_Bombs();

// Warhead keys (gamma1warheads.cpp), read with the warhead
// (Read_Warhead_Type; a later read without a key keeps it):
// IronCurtain.Duration= (frames; 0 none): Apply_Iron_Curtain
// (BulletClass::Detonate, beside Apply_EMP) gives every techno within
// the warhead's CellSpread= (as EMP's) the Iron Curtain for that long, or
// makes one already under it (or a force shield) last that much longer,
// a negative duration shorter (at most to its end); no other warhead key
// counts. Temporal.WarpAway= (an animation): Warp_Away (TemporalClass's
// erasing) the one played as the temporal weapon's target goes,
// [General] WarpAway without it. Ripple.Radius= (0 none): Make_Ripple
// (Detonate) an ion cannon's ripple at the impact, drawn only (no strike,
// no shove, as the Psychic Dominator's), ending once its frame reaches
// the radius (IonBlastClass::Update asks Ripple_Done; the executable's
// own end at 79 frames stays). Deployed.Damage= (a multiplier, 100%):
// Deployed_Damage (InfantryClass::ReceiveDamage, after ProneDamage) a
// deployed soldier's share of a hit. AffectsEnemies= (yes): Spares_Enemy
// (TechnoClass::ReceiveDamage, beside AffectsAllies) whether the hit does
// nothing because the attacking house (the attacker's when none is
// given) is neither the victim's nor its ally. Modelled: the ripple's
// radius counts frames of gamemd's ripple ("scale unknown"); the deployed
// share has no minimum (ProneDamage's is 1).
void Read_Warhead_Keys(WarheadTypeClass const * warhead, INIClass * ini);
int Iron_Curtain_Duration(WarheadTypeClass const * warhead);
void Curtain(TechnoClass * techno, int duration, HouseClass * house);
void Apply_Iron_Curtain(WarheadTypeClass const * warhead, CoordStruct const & coords, TechnoClass * firer);
// Gamma 2 (0.2) changes the warhead's curtain: Apply_Iron_Curtain does
// nothing in series 2; Curtain_After_Damage (BulletClass::Detonate, after
// the damage: "conventional damage is dealt first") gives it to those
// within the CellSpread whom the warhead may touch: AffectsAllies= and
// AffectsEnemies= are asked against the firer's house, and a Verses of 0%
// against the armor gives none. A positive duration is first multiplied
// by the target's IronCurtain.Modifier= (0% immune; Gamma2::
// Curtain_Modifier). Curtain_Capped sets the frames left by the
// warhead's IronCurtain.Cap= (Gamma2::Curtain_Cap): -1 (the default) the
// duration itself, absolute; 0 added without limit (Gamma 1's); above 0
// added up to the cap, a longer curtain never shortened by a positive
// duration. A negative duration shortens (at most to its end) and, with a
// cap of 0 or more, leaves at most the cap. Soldiers and Organic= units
// die as the Iron Curtain kills them (TechnoClass::IronCurtain).
void Curtain_Capped(TechnoClass * techno, int duration, int cap, HouseClass * house);
void Curtain_After_Damage(WarheadTypeClass const * warhead, CoordStruct const & coords, TechnoClass * firer);
void Make_Ripple(WarheadTypeClass const * warhead, CoordStruct const & coords);
bool Ripple_Done(IonBlastClass const * blast);
void Forget_Ripple(IonBlastClass const * blast);
AnimTypeClass * Warp_Away(TechnoClass * owner, AnimTypeClass * type);
int Deployed_Damage(InfantryClass const * infantry, WarheadTypeClass const * warhead, int damage);
bool Spares_Enemy(WarheadTypeClass const * warhead, HouseClass const * attacker, HouseClass const * victim);

// Warhead and animation keys (gamma1control.cpp). MindControl.Permanent=
// (with MindControl=yes): Arm_Perma (BulletClass::Detonate, beside
// Alpha 6's) arms the capture after it, Perma_Capture (CaptureUnit) makes
// it the Psychic Dominator's kind: one controlled (permanently too) is
// let go by its controller and taken again, the controller's node limit
// does not count, and buildings are taken (CanCapture's other tests
// stay); the ring is PermaControlledAnimationType's, placed as Alpha 6
// places it (Alpha6::Perma_Take). InfDeathAnim=: Inf_Death_Anim (as
// Alpha 5's, ahead of it) the animation a soldier the warhead kills plays
// in place of what its InfDeath= would choose, a mutation when it makes
// infantry. [Animation] MakeInfantryOwner= (invoker, killer, victim,
// neutral or random; read from the art with the animation type): who
// owns the infantryman such an animation makes, through Infantry_Owner;
// the invoker is the killer for InfDeathAnim (InfantryClass's mutation,
// whose colours follow), the victim for the infantry type's DeathAnims
// and the trigger's house for a trigger's PlayAnimAtWP (Own_Mutation
// sets the house and its colours for those two; neutral the first
// Civilian house, random any house of the game by the scenario's
// random numbers). Modelled: the mutation's other checks (room, the
// cell) stay InfDeath=9's. Gamma 2 (0.2): MakeInfantryOwner= belongs on
// the first animation, MakeInfantry= on the last of its Next= chain:
// Own_Mutation owns an animation whose chain (at most 64 steps) makes an
// infantryman; the house stays with it down the chain. Gamma 6 (0.8):
// civilian (the first Civilian house, what neutral had been) and special
// (the house of the Special country); neutral the house of the Neutral
// country (else the first Civilian house). Delta 4 (Phobos 0.4): an
// animation with MakeInfantryOwner= whose chain has CreateUnit= (Delta 3's
// key) is owned too, so CreateUnit.Owner=Victim's vehicle is that house's.
enum class MakeOwner { Invoker, Killer, Victim, Neutral, Random, Civilian, Special };
void Read_Control_Keys(WarheadTypeClass const * warhead, INIClass * ini);
void Read_Anim_Type(AnimTypeClass const * type, INIClass * ini);
AnimTypeClass * Inf_Death_Anim(WarheadTypeClass const * warhead, int death);
bool Is_Death_Anim(WarheadTypeClass const * warhead, AnimTypeClass const * type);
MakeOwner Make_Infantry_Owner(AnimTypeClass const * type);
HouseClass * Infantry_Owner(AnimTypeClass const * type, HouseClass * invoker, HouseClass * killer, HouseClass * victim);
void Own_Mutation(AnimClass * anim, HouseClass * invoker, HouseClass * killer, HouseClass * victim);
void Arm_Perma(WarheadTypeClass const * warhead);
bool Perma_Armed();
bool Perma_Capture(CaptureManagerClass * manager, AbstractClass * target);

// Convenience features (gamma1files.cpp). [#include] in a rules file
// (Read_Includes after Read_Rules_INI's read: the files listed merged in
// after it, depth first, each file once; loose files, then the mixes, as
// CCFileClass finds them); "NOSTR:" labels (No_String from
// StringTable::LoadString: the text after the prefix, kept for the
// session); list lengths (Line_Size for INIClass::Load's lines, 4,095
// characters; List_Size for the list readers, 2,047; gamemd's sizes
// outside the series); the game directory's WAV files
// (Add_Loose_Samples when the sound index is made: the bag's samples of
// the same name play from their file, the others are added); a
// run-length mouse.sha (Unpack_Mouse_Shape where it loads: every frame
// stored plain, the old block freed when it was the loader's);
// [AudioVisual] InfantryElectrocuted= (Read_Electrocuted from
// Read_General; Infantry_Electrocuted for InfDeath=5: the named
// animation, else ELECTRO, else null for gamemd's second animation);
// snowmd.ini's Medians (Theater_Medians: 71 when the snow theater's
// control file does not give it).
void Read_Includes(CCINIClass * ini);
char16_t const * No_String(char const * label);
int Line_Size(int size);
int List_Size(int size);
void Add_Loose_Samples(AudioIDXData * index);
// Gamma 2 (0.2): "WAV files loose in the Red Alert 2 directory or in the
// MIX files can now be played". Add_Mix_Samples, as VocClass::
// ReadSoundList begins (every MIX file mounted): each sample a [SoundList]
// sound's Sounds= names ($ and # dropped) that the index lacks and the
// MIX files hold as <name>.wav is added as Add_Loose_Samples adds one;
// Mix_Sample tells AudioIDXData::StartSample to open such a sample
// through the MIX files (CCFileClass) instead of the game directory.
// Modelled: only names soundmd.ini lists are looked for (a MIX file's
// names cannot be listed, only asked for).
void Add_Mix_Samples(AudioIDXData * index, INIClass * sounds);
bool Mix_Sample(char const * name);
SHPStruct * Unpack_Mouse_Shape(SHPStruct * shape, bool & allocated);
// The cursor's shape where a new mouse is made after a mode change
// (MakeMouse, Game::ChangeVideoMode): `shape` itself unless it has a
// run-length frame, else one unpacked copy kept for the session.
SHPStruct * Cursor_Shape(SHPStruct * shape);
void Read_Electrocuted(CCINIClass * ini);
AnimTypeClass * Infantry_Electrocuted();
int Theater_Medians(int theater, INIClass & ini, int value);

// The user interface and tools (gamma1tools.cpp), the manual's "User
// Interface Features":
// - Start_Up (Library::Start_Up, in WinMain before the command line is
//   read): -NOLOGO and -DEBUG (any letter case); ares.ini's
//   [Graphics.Advanced] read: DirectX.Force=hardware or emulation into
//   Platform::DirectDrawDriver, Surface.$surface.Memory=System or VRAM
//   and Surface.$surface.Force3D for Composite, Alternate, Hidden,
//   Sidebar and Tile (Gamma 2, 0.2: "obsolete", not read).
// - Skip_Logo: -NOLOGO, the EA logo movie not played (Init_Game).
// - -CD (Start_Up): gamemd's no-disc state (Seam::Media_NoCD), no disc
//   asked for. Gamma 2 (0.2): -LOG opens the debug log at the start in
//   place of -DEBUG; -AI-CONTROL offers the AI Assume Control hotkey
//   (without it none); -STRICT (Strict_Switch) turns a value Gamma 2's
//   readers cannot parse into an internal error (Gamma2::Strict_Error);
//   DirectX.Force not given is the hardware driver ("hardware is the
//   default"). Modelled: which values count as not parsed.
// - Start_Notice: a line on the start-up screen (Game::Show_Legal_Screen)
//   that the library is active and a test version; null otherwise.
// - Open_Log, Close_Log, Logging, Log_Name: the debug log,
//   Debug/debug.<YYYYMMDD-HHMMSS>.log (the Debug folder made), taking the
//   game's debug prints (Debug::LogSink) while open; a log another tool
//   or library installed is left. Set_Stamp: a test's fixed stamp.
// - Except_Name: except.<stamp>.txt for gamemd's except.txt (static
//   storage: the exception handler asks with the game stopped).
// - Screenshot_Name, Write_Screenshot: SCRN<nnnn>.bmp, and the picture as
//   a BMP (16 bits with the surface's colour masks, lines top first and
//   padded to 4 bytes); false outside the series (PCX then).
// - Hi_Res_Modes: AllowHiResModes on (the modes up to 4096 x 4096).
// - Lone_Skirmish: a skirmish starts with no computer player.
// - Add_Commands (Game::Init_Commands, before the keys are read): the
//   four hotkeys, labels hard-coded as in 0.1 (the Interface category):
//   AresMapSnapshot (Take_Snapshot: snapshot.<stamp>.yrm by
//   ScenarioClass::Write_Scenario_INI as a multiplayer map;
//   Snapshot_Name), AresDebugLog (Toggle_Log), AresDumpTypes
//   (Dump_Types: the type counts and every AI trigger's weights into the
//   log, only while it is written) and AresAIControl (Assume_Control:
//   the player's house becomes a computer's, HouseClass::Become_Computer;
//   not in a network game).
// - Dump_Base_Plan: Gamma 2's AresDumpAIBasePlan (gamma2.h).
// - Advanced_Surfaces (the end of Game::Allocate_Surfaces): each surface
//   ares.ini names made again, its Memory= and Force3D= over gamemd's
//   choice (Force3D puts it in video memory); gamemd's rule for the
//   composite and tile surfaces kept.
// Modelled: the file and command names, the dump's lines, the notice's
// words (the manual gives none of them).
enum
{
	SurfaceCount = 5
};
void Start_Up(int argc, char const * const * argv);
bool Skip_Logo();
char16_t const * Start_Notice();
bool Open_Log();
void Close_Log();
bool Logging();
char const * Log_Name();
void Set_Stamp(char const * stamp);
char const * Except_Name(char const * name);
void Dump_Base_Plan();
bool Strict_Switch();
bool Screenshot_Name(char * name, unsigned size, int number);
bool Write_Screenshot(FileClass * file, Surface * surface);
bool Hi_Res_Modes();
bool Lone_Skirmish();
void Add_Commands();
void Snapshot_Name(char * name, unsigned size);
void Take_Snapshot();
void Toggle_Log();
void Dump_Types();
void Assume_Control();
void Advanced_Surfaces(RectangleStruct const * hidden, RectangleStruct const * composite, RectangleStruct const * tile,
	RectangleStruct const * sidebar);

// The random map changes (gamma1rmg.cpp), the manual's "Random Map
// Generator":
// - Archipelago_Offered: the dialog offers map type 0 (MapSeedClass::
//   Init_Dialog). Random_Map_Theaters and Theater_Withheld: temperate,
//   snow and desert offered (urban withheld; a kept urban choice shows as
//   temperate). "Surprise Me" (MapSeedClass::Randomize) is not changed
//   ("these options are not affected by the 'Surprise Me' function").
// - Dialog_Template (UI's dialog templates, the random map dialog 0x105):
//   the 'Place Urban Areas' box (id 0x6C6, a check box titled
//   GUI:UrbanAreas) under the players' slider. Prepare_Urban_Box (the end
//   of Init_Dialog) and Read_Urban_Box (MapSeedClass::Read_Dialog) keep
//   its state for the session; Set_Urban_Areas sets it.
// - Place_Urban_Areas: with the box checked, gamemd's town code
//   (MapSeedClass::CreateTowns, Tiberian Sun's, which nothing calls in
//   YR) at the generator's empty 85% step, on any map type; its objects
//   Ares' hard-coded lists (Town_Buildings: 13 structures; Town_People:
//   the six infantry, then the eight vehicles) in place of gamemd's.
// - Default_String: ares.mix's strings (GUI:UrbanAreas, Name:Desert,
//   STT:RMGUrbanAreas) when the tables lack them (StringTable::
//   LoadString's miss).
// Modelled: the box's place, the step the towns run at. Not built: the
// bridges over rivers (gamemd's generator already bridges water between
// dry land of one level on inland maps, MapRegionClass::Bridge; which
// maps 0.1 adds bridges to is for the black-box check).
bool Archipelago_Offered();
int Random_Map_Theaters(int theaters);
bool Theater_Withheld(int theater);
void const * Dialog_Template(int id, void const * source);
void Prepare_Urban_Box(void * dialog);
void Read_Urban_Box(void * dialog);
void Set_Urban_Areas(bool on);
bool Place_Urban_Areas();
char const * const * Town_Buildings(int & count);
char const * const * Town_People(int & count, int & infantry);
// Gamma 2 (0.2): [URBAN] Structures=, Vehicles=, Infantry= (lists; not
// given or empty, the hard-coded ones) from the generator's INI
// (MapSeedClass::ReadGeneratorRules: RMGMD.INI) and RGDMD.INI over it
// (the page's name) when there is one; Town_Buildings and Town_People
// answer them. Modelled: which file.
void Read_Urban(CCINIClass * ini);
char16_t const * Default_String(char const * label);

// Draws `lab`'s boon as above (gamma1type2.cpp); false when none is open.
bool Draw_Boon(BuildingClass * lab);

// Forgets what the library keeps (Library::Clear); Reset_Type2 the Type 2
// fixes' part.
void Reset();
void Reset_Type2();
void Reset_Type2c();
void Reset_Type2d();
void Reset_Type3();
void Reset_Type3f();
void Reset_Sides();
void Reset_Side_Faces();
void Reset_Weapons();
void Reset_Waves();
void Reset_Bombs();
void Reset_Armors();
void Reset_Warheads();
void Reset_Control();
void Reset_Supers();
void Reset_Super_Types();
void Reset_Survivors();
void Reset_Operators();
void Reset_Solid();
void Reset_Trenches();
void Reset_Custom_Foundations();
void Reset_Prerequisites();
void Reset_Spies();
void Reset_Art();
void Reset_Files();
void Reset_Tools();
void Reset_Rmg();

} // namespace Gamma1
} // namespace Library
