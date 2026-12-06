#pragma once

#include "runtime/structures.h"
#include "runtime/vectorclass.h"

class AbstractClass;
class AircraftTypeClass;
class CCINIClass;
class AnimTypeClass;
class BuildingTypeClass;
class BulletTypeClass;
class InfantryTypeClass;
class OverlayTypeClass;
class ParticleSystemTypeClass;
class SmudgeTypeClass;
class TerrainTypeClass;
class UnitTypeClass;
class VoxelAnimTypeClass;
class WarheadTypeClass;
class WeaponTypeClass;
struct SHPStruct;
struct IStream;

// One of the [Easy]/[Normal]/[Difficult] sections (YRpp DifficultyStruct),
// 0x50 bytes; read at 0x66D270 in this order.
struct DifficultyStruct
{
	double FirepowerBias;    // +0x00
	double GroundspeedBias;  // +0x08
	double AirspeedBias;     // +0x10
	double ArmorBias;        // +0x18
	double ROFBias;          // +0x20
	double CostBias;         // +0x28
	double BuildTimeBias;    // +0x30
	double RepairDelay;      // +0x38
	double BuildDelay;       // +0x40
	bool BuildSlowdown;      // +0x48
	bool DestroyWalls;       // +0x49
	bool ContentScan;        // +0x4A
};
static_assert(sizeof(DifficultyStruct) == 0x50);

// The flight of one of the three missile aircraft ([General] V3Rocket...,
// DMisl..., CMisl... keys; YRpp RocketStruct), 0x34 bytes.
struct RocketStruct
{
	int PauseFrames = 0;                 // +0x00
	int TiltFrames = 0;                  // +0x04
	float PitchInitial = 0.0f;           // +0x08
	float PitchFinal = 0.0f;             // +0x0C
	float TurnRate = 0.0f;               // +0x10
	int RaiseRate = 0;                   // +0x14
	float Acceleration = 0.0f;           // +0x18
	int Altitude = 0;                    // +0x1C
	int Damage = 0;                      // +0x20
	int EliteDamage = 0;                 // +0x24
	int BodyLength = 0;                  // +0x28
	bool LazyCurve = false;              // +0x2C
	AircraftTypeClass * Type = nullptr;  // +0x30
};

// The game rules read from rulesmd.ini, 0x18C0 bytes in the executable
// (no vtable, no base). Every field of YRpp's RulesClass.h is declared
// (wave 14a), named from it unless a reader's key says otherwise, each
// checked against the offset the INI reader or the constructor stores it
// at; the members are grouped by the converted code that reads them, so
// they are not in offset order (only the names count). Each default is the
// constructor's store (0x665650); the global instance pointer is YRpp's
// RulesClass::Instance.
class RulesClass
{
public:
	static RulesClass * Instance;  // 0x8871E0

	// The constructor's values: every field gets its member initializer
	// (the stores of 0x665650; the fields it does not store, GuardModeStray,
	// YuriMindControlSound, TiberiumTransmogrify and the three difficulty
	// sections, are 0 here); the 106 type lists start empty with a
	// capacity increment of 10.
	RulesClass();
	// The 106 type lists are destroyed (each frees storage of its own); no
	// other field holds anything.
	~RulesClass();

	// Forgets a type object that is being deleted: every pointer field that
	// holds it is cleared and it is taken out of every type list (0x678850;
	// AbstractClass::AnnounceExpiredPointer calls it for type classes).
	void PointerGotInvalid(AbstractClass * ptr, bool removed);

	// [General] self-healing, read at 0x66D530.
	int SelfHealInfantryAmount = 1;  // +0x34
	int SelfHealUnitAmount = 1;      // +0x3C

	// [General] the building type indices that satisfy a generic
	// prerequisite (POWER, FACTORY, BARRACKS, RADAR, TECH, PROC: the codes
	// -1 to -6 in a type's Prerequisite list), each a TypeList<int> of 0x1C
	// bytes, and the vehicle that also counts as a refinery; read at
	// 0x66D530.
	DynamicVectorClass<int> PrerequisitePower;     // +0x358
	DynamicVectorClass<int> PrerequisiteFactory;   // +0x374
	DynamicVectorClass<int> PrerequisiteBarracks;  // +0x390
	DynamicVectorClass<int> PrerequisiteRadar;     // +0x3AC
	DynamicVectorClass<int> PrerequisiteTech;      // +0x3C8
	DynamicVectorClass<int> PrerequisiteProc;      // +0x3E4
	UnitTypeClass * PrerequisiteProcAlternate = nullptr;  // +0x400

	// [General] MaxWaypointPathLength, read at 0x66D530.
	int MaxWaypointPathLength = 15;  // +0x90

	// [JumpjetControls] CruiseHeight, read at 0x6743D0; YRpp's name. The
	// height from which an airborne object is drawn in the Top layer.
	int JumpjetCruiseHeight = 400;   // +0x420

	// [AI] building lists the base-building AI picks from, in the order the
	// executable keeps them (each a TypeList<BuildingTypeClass*>: a
	// DynamicVectorClass followed by one more word, 0x1C bytes). The
	// offsets are those HouseClass::AllPrerequisitesAvailable (0x505360)
	// reads the generic prerequisites from.
	DynamicVectorClass<BuildingTypeClass *> BuildConst;     // +0x8AC
	DynamicVectorClass<BuildingTypeClass *> BuildPower;     // +0x8C8
	DynamicVectorClass<BuildingTypeClass *> BuildRefinery;  // +0x8E4
	DynamicVectorClass<BuildingTypeClass *> BuildBarracks;  // +0x900
	DynamicVectorClass<BuildingTypeClass *> BuildTech;      // +0x91C
	DynamicVectorClass<BuildingTypeClass *> BuildWeapons;   // +0x938
	DynamicVectorClass<BuildingTypeClass *> BuildRadar;     // +0xA34

	// [General], read at 0x66D530.
	double AITriggerSuccessWeightDelta = 1.0;      // +0xC0
	double AITriggerFailureWeightDelta = -1.0;     // +0xC8
	double AITriggerTrackRecordCoefficient = 1.0;  // +0xD0
	bool AttackCursorOnDisguise = false;           // +0xD6C  read at 0x66FC43: the attack cursor shows over a disguised enemy
	float AIMinorSuperReadyPercent = 0.8f;         // +0xD70
	int AISafeDistance = 8;                        // +0xD74  cells between a base centre and a team's gather point
	// The threat coefficients of a house without a threat node (Dumb*), and
	// the bonus for the owner's chosen enemy (TechnoClass::ThreatCoeffients).
	double DumbMyEffectivenessCoefficient = 0.0;       // +0x1068
	double DumbTargetEffectivenessCoefficient = 0.0;   // +0x1070
	double DumbTargetSpecialThreatCoefficient = 0.0;   // +0x1078
	double DumbTargetStrengthCoefficient = 0.0;        // +0x1080
	double DumbTargetDistanceCoefficient = 0.0;        // +0x1088
	double EnemyHouseThreatBonus = 0.0;                // +0x1090
	BuildingTypeClass * GDIGateOne = nullptr;      // +0x86C
	BuildingTypeClass * GDIGateTwo = nullptr;      // +0x870
	BuildingTypeClass * NodGateOne = nullptr;      // +0x874
	BuildingTypeClass * NodGateTwo = nullptr;      // +0x878
	BuildingTypeClass * WallTower = nullptr;       // +0x87C

	// [CombatDamage], read at 0x66BBB0.
	int IvanTimedDelay = 450;      // +0xFD0  frames an Ivan bomb ticks
	bool CanDetonateTimeBomb = false;  // +0xFD4  its planter's house may set off a timed bomb at will
	bool CanDetonateDeathBomb = false; // +0xFD5  the same for a death bomb
	int IvanIconFlickerRate = 8;   // +0xFD8  frames per half flicker of its icon

	// [AudioVisual], read at 0x6691E0.
	int Gravity = 3;               // +0x16B8
	double ConditionYellow = 0.5;  // +0x1700  health fraction at or below which an object shows yellow
	double ConditionRed = 0.5;     // +0x1708  the same for red

	// [General] TeamDelays and AIHateDelays, one entry per difficulty
	// (TypeList<int>), stored by Read_General at 0x66FD71 and 0x66FDB1.
	// HouseClass::AssignHandicap (0x4F6EC0) indexes TeamDelays.
	DynamicVectorClass<int> TeamDelays;    // +0x1158
	DynamicVectorClass<int> AIHateDelays;  // +0x1174
	// [General] DissolveUnfilledTeamDelay (YRpp's name): frames after
	// which a multiplayer team that never got a member dissolves
	// (TeamClass::Update, 0x6E9140), read in [General].
	int DissolveUnfilledTeamDelay = 5000;  // +0x1190

	// [General] MaxVeinholeGrowth, read at 0x66D530.
	int MaxVeinholeGrowth = 1000; // +0xDC
	// [General] VeinholeGrowthRate: frames between two growth steps of a
	// veinhole monster (its VeinTimer).
	int VeinholeGrowthRate = 100; // +0xE0
	// [General] VeinholeShrinkRate: frames between two shrink steps of a
	// dead veinhole monster (its VeinTimer).
	int VeinholeShrinkRate = 100; // +0xE4

	// The section readers. Each takes the rules file and reads the keys
	// of its section into the fields named after them, every key's
	// default being the value the field has; all but Read_Maximums,
	// Read_SmudgeTypes and Read_TerrainTypes answer whether the section
	// exists and read nothing when it does not.
	//
	// [ElevationModel]: ElevationIncrement, ElevationIncrementBonus,
	// ElevationBonusCap.
	bool Read_ElevationModel(CCINIClass * ini);
	// [WallModel]: AlliedWallTransparency, WallPenetratorThreshold.
	bool Read_WallModel(CCINIClass * ini);
	// [Maximums]: Players. Always true.
	bool Read_Maximums(CCINIClass * ini);
	// [ColorAdd]: every key of the section, in file order, is three bytes
	// (CCINIClass::Read3Bytes, default 0,0,0) for the next ColorAdd entry.
	// The original stores as many entries as the section has keys, those
	// past the sixteen over LaserTargetColor and the fields after it (FIX
	// ColorAddPastTable keeps only the sixteen).
	bool Read_ColorAdd(CCINIClass * ini);
	// [SmudgeTypes]: every value of the list (at most 31 characters) that
	// is not empty names a smudge type, which is found or made
	// (SmudgeTypeClass::FindOrAllocate). True when the list has entries.
	bool Read_SmudgeTypes(CCINIClass * ini);
	// [TerrainTypes]: the same for terrain types
	// (TerrainTypeClass::FindOrAllocate). True when the list has entries.
	bool Read_TerrainTypes(CCINIClass * ini);
	// [IQ]: MaxIQLevels, SuperWeapons, Production, GuardArea, RepairSell,
	// AutoCrush, Scatter, ContentScan, Aircraft, Harvester, SellBack.
	bool Read_IQ(CCINIClass * ini);
	// [JumpjetControls]: TurnRate, Speed, Climb, CruiseHeight,
	// Acceleration, WobblesPerSecond, WobbleDeviation.
	bool Read_JumpjetControls(CCINIClass * ini);
	// One difficulty section (`section`: Easy, Normal or Difficult) into
	// `difficulty`; nothing when the section is missing. The defaults are
	// fixed: 1.0 for FirePower, Groundspeed, Airspeed, Armor, ROF, Cost
	// and BuildTime, 0.02 for RepairDelay, 0.03 for BuildDelay, no
	// BuildSlowdown, DestroyWalls, no ContentScan. A __fastcall in the
	// executable (the file in ECX, the struct in EDX).
	static void Read_Difficulty(CCINIClass * ini, DifficultyStruct * difficulty, char const * section);

	// The whole rules file (rules/rulesreadfile.cpp): colours and
	// [ColorAdd], the countries, the sides, the overlay, super weapon,
	// warhead, smudge and terrain type lists, the building, vehicle,
	// aircraft and infantry types, animations, voxel animations, particles
	// and particle systems, [JumpjetControls],
	// [MultiplayerDialogSettings], [AI], [Powerups],
	// [LandCharacteristics], [IQ], [General], every type's own section
	// (LoadTypesFromINI), the three difficulties, the crate rules,
	// [CombatDamage], [Radiation], [ElevationModel], [WallModel],
	// [AudioVisual], [SpecialWeapons], the tiberiums, then the advanced
	// command bar (the multiplayer one in a LAN or Internet game, not in a
	// campaign or a skirmish), whose answer is the answer.
	bool Read_File(CCINIClass * ini);

	// (?) The rules made afresh from `ini` (YRpp RulesClass::Init; a
	// thiscall on the rules): every colour scheme deleted (and the
	// schemes' vector and palette colours cleared), then every team type,
	// task force, script, overlay, smudge, terrain, infantry, vehicle,
	// aircraft, bullet, building, superweapon, animation, weapon, warhead,
	// voxel animation, particle, particle system type, house and country
	// deleted, each list's count set to 0 after it (not the countries');
	// [Maximums] Players; Read_File; the ColorAdd table zeroed; LANGRULE.INI
	// read over the rules when it exists (a load answering more than 1
	// ends the work there: quirk kept); [ColorAdd] again; in a network
	// game with a game mode its own INI read over the rules.
	void Init(CCINIClass * ini);

	// (?) The rules into a saved game (thiscall, the stream the one
	// argument): the object's image (ImageSize bytes, Pack_Image), the 106
	// type lists (each its count and 4 bytes per entry, a type as its id;
	// 28 written inline, the others through the TypeList savers of their
	// entry types), then the 16 ColorAdd colours (3 bytes each,
	// Save_Color). No write's answer is looked at. Named by behavior; the
	// saved game's object writer (Game::Save_All) calls it on Instance.
	void Save(IStream * stream) const;

	// Not a game function: the image Save writes. The executable writes the
	// object's memory (0x18C0 bytes); here the zeroed block gets each
	// declared field at its offset (a pointer as its low 32 bits; the
	// lists travel after the image and stay zero in it). Bytes no field is
	// declared at stay zero.
	static int const ImageSize = 0x18C0;
	void Pack_Image(unsigned char * image) const;

	// (?) The rules read back from a saved game (thiscall, the stream the
	// one argument), Save's partner: 98 of the 106 lists emptied (their
	// slot 3; BarrelDebris and the seven animation lists are not), the
	// image read over the object (its answer not looked at; Unpack_Image),
	// the loading constructor run in place (ConstructNoInit), then each
	// list made again (its TypeList constructor) and read in Save's order
	// (each count and its entries through the reuse of two stack words,
	// SavedLists::Reader), the 16 ColorAdd colours read (Load_Color), the
	// 109 pointer fields and the entries of the 51 type lists handed to the
	// swizzle manager, and the two cursor shapes looked up again
	// (MixFileClass::Retrieve: BOMBCURS.SHP and CHRONOSK.SHP). No read's
	// answer is looked at. Named by behavior; the saved game's object
	// reader (Game::Load_All) calls it on Instance.
	void Load(IStream * stream);

	// Not a game function: the image Load reads, Pack_Image's inverse:
	// each declared field from its offset (a pointer from its 32-bit id,
	// stale until the swizzle manager fixes it; the list bytes are not
	// read). Generated from Pack_Image.
	void Unpack_Image(unsigned char const * image);

	// (?) The loading constructor (thiscall with a noinit_t argument), run
	// in place on loaded rules: each of the 106 lists made empty over the
	// image's stale words (DynamicVectorClass's constructor with 0 and null
	// and the list's TypeList vtable, or TypeList's own constructor), and
	// the ColorStruct constructor, which zeroes, on LocalRadarColor and the
	// 16 ColorAdd colours: LocalRadarColor is not read again, so a loaded
	// game has it black (quirk kept). Named by behavior.
	void ConstructNoInit();
	// [Easy], [Normal] and [Difficult] into Difficulties[0..2]
	// (Read_Difficulty). Always true.
	bool Read_Difficulties(CCINIClass * ini);
	// [Colors]: each key is a colour name and its value hue, saturation
	// and value (CCINIClass::ReadColor, default black). Each is appended
	// to the palette table's colour list (ColorScheme::AddPaletteColor)
	// and a scheme of it made over FileSystem::UnitPalette and
	// TEMPERAT_PAL with 1 and with 53 shades (ColorScheme::FindByName,
	// which makes only a missing one). False without the section.
	bool Read_Colors(CCINIClass * ini);
	// [Powerups]: each powerup's key (Powerups::Effects) is a list
	// "weight,animation,naval,argument" (default "0,NONE"): the weight
	// (atoi), the animation (AnimTypeClass::FindIndexUnlessNone), naval
	// "yes" or "no" (other words leave it) and the argument (atof; with a
	// '%' anywhere in it, a hundredth of the number), each item trimmed
	// and each stored only when present. Missing keys leave their
	// entries. False without the section.
	bool Read_Powerups(CCINIClass * ini);
	// [VehicleTypes]: every value of the list (at most 31 characters) that
	// is not empty names a vehicle type, which is found or made
	// (UnitTypeClass::FindOrAllocate). True when the list has entries.
	bool Read_VehicleTypes(CCINIClass * ini);
	// [AircraftTypes]: the same for the aircraft types
	// (AircraftTypeClass::FindOrAllocate). True when the list has entries.
	bool Read_AircraftTypes(CCINIClass * ini);
	// [Teams] (the old team list): every value (at most 127 characters)
	// names a team type, found or made, which then reads its own section
	// (slot 25). True when the list has entries.
	bool Read_Teams_Obsolete(CCINIClass * ini);
	// The other type lists, each the same: every value of the section
	// (at most 31 characters) that is not empty names a type, which is
	// found or made by its class's look-up; true when the list has
	// entries. [InfantryTypes], [Countries], [SuperWeaponTypes],
	// [BuildingTypes], [OverlayTypes] (the section names through the
	// pointers at 0x7F0CA8 .. 0x7F0CD0), [Animations], [VoxelAnims],
	// [Warheads], [Particles] and [ParticleSystems].
	bool Read_InfantryTypes(CCINIClass * ini);
	bool Read_Countries(CCINIClass * ini);
	bool Read_SuperWeaponTypes(CCINIClass * ini);
	bool Read_BuildingTypes(CCINIClass * ini);
	bool Read_OverlayTypes(CCINIClass * ini);
	bool Read_Animations(CCINIClass * ini);
	bool Read_VoxelAnims(CCINIClass * ini);
	bool Read_Warheads(CCINIClass * ini);
	bool Read_Particles(CCINIClass * ini);
	bool Read_ParticleSystems(CCINIClass * ini);
	// [SpecialWeapons]: NukeWarhead, NukeProjectile, NukeDown,
	// MutateWarhead, MutateExplosionWarhead, EMPulseWarhead and
	// EMPulseProjectile (each value at most 127 characters; an empty one
	// leaves the field), then every warhead reads its own section (slot
	// 25). False without the section.
	bool Read_SpecialWeapons(CCINIClass * ini);
	// [Radiation]: RadDurationMultiple, RadApplicationDelay, RadLevelMax,
	// RadLevelDelay, RadLightDelay, RadLevelFactor, RadLightFactor,
	// RadTintFactor, RadColor and RadSiteWarhead (an empty name leaves
	// it). False without the section.
	bool Read_Radiation(CCINIClass * ini);
	// The twelve ground sections ([Clear] .. [Weeds], LandType order):
	// for each one present, the speed multipliers Foot, Track, Wheel,
	// Hover, Float, Amphibious and FloatBeach (default 1.0, at most 1.0,
	// stored as floats), Winged always 1.0, and Buildable (default no),
	// into GroundType::Array. A missing section leaves its entry alone.
	// Always true.
	bool Read_LandCharacteristics(CCINIClass * ini);
	// [MultiplayerDialogSettings]: MinMoney, Money, MaxMoney,
	// MoneyIncrement, MinUnitCount, UnitCount, MaxUnitCount, TechLevel,
	// GameSpeed, AIDifficulty, AIPlayers and the sixteen game options
	// BridgeDestruction .. MCVRedeploys.
	bool Read_MultiplayerDialogSettings(CCINIClass * ini);
	// Every type reads its own section (slot 25), list by list: the
	// countries, superweapons, animations (from the art INI), buildings,
	// aircraft, vehicles, infantry, weapons, projectiles and warheads;
	// then every weapon works out its speed and every building type is
	// passed to an empty function; then the terrain, smudge, overlay,
	// particle, particle system and voxel animation types. Last the 32
	// mission controls take their index and read their sections. A list
	// that grows while it is read is read to its new end. Always true.
	bool LoadTypesFromINI(CCINIClass * ini);
	// [AudioVisual]: 161 keys in the executable's order (the detail
	// settings, the facings, animations and sounds, the sound and
	// animation lists, the conditions, rates and delays, the extra
	// lights, the colours and the rocking coefficients). A sound is
	// looked up by name (an empty value or an unknown sound leaves the
	// field); an animation is the type named so (made when there is none;
	// an empty value leaves it); DeployDir is read as one of 8 facings
	// and kept as one of 256; the extra lights are read as fractions and
	// kept in thousandths; IceCrackSounds is emptied first, so a missing
	// key leaves it empty; Smoke is read twice (into Smoke and Smoke_);
	// the field at +0x16F8 becomes 1.0. False without the section.
	bool Read_AudioVisual(CCINIClass * ini);
	// [CrateRules]: FreeMCV, the three crate overlays (an empty value
	// leaves one), HealCrateSound (an empty value or an unknown sound
	// leaves it), CrateMinimum, CrateMaximum, CrateRadius (leptons),
	// CrateRegen, UnitCrateType (an empty value leaves it), SoloCrateMoney
	// and the three crates' powerups. False without the section.
	bool Read_CrateRules(CCINIClass * ini);
	// [Sides]: every key a side (made when there is none), its value the
	// side's house types (INIClass::ReadHouseTypeList, the side's own list
	// the default); each of those house types gets the side's index.
	// Whether the section has keys.
	bool Read_Sides(CCINIClass * ini);
	// [Movies]: every value (31 characters at most, "<none>" by default)
	// not yet in MovieInfo::Array is appended as a copy of its own; true,
	// or false without the section.
	bool Read_Movies(CCINIClass * ini);
	// The command bar's buttons (YRpp's name; reads nothing of the rules):
	// from [MultiplayerAdvancedCommandBar] when `multiplayer`, else
	// [AdvancedCommandBar]; false without that section. Every one of the
	// 25 command button indices loses its slot (ShapeButtonClass::SetSlot
	// with -1, the word before FindIndex's names); then each name of
	// ButtonList (comma-separated, 511 characters at most, strtok) in turn
	// takes the next slot, counted from 0, when it is a command button
	// (FindIndex); a name that is not one leaves its slot empty. When the
	// list was read the bar gets that many slots
	// (TabClass::SetCommandBarSlotCount). True.
	bool Read_AdvancedCommandBar(CCINIClass * ini, bool multiplayer);
	// [CombatDamage]: 79 keys in the executable's order. The five Scorches
	// lists (smudge types) and SplashList (animations) are rebuilt from a
	// value (unknown names passed over, an empty piece ends a list) and
	// kept without one; a warhead, weapon, animation or particle system is
	// the type named so (made when there is none; an empty value leaves
	// it); the three Overload lists are integer lists; floats are read as
	// doubles and chopped; Incoming is a percentage kept in 256ths (at most
	// 255). BOMBCURS.SHP and CHRONOSK.SHP are loaded on the way. False
	// without the section.
	bool Read_CombatDamage(CCINIClass * ini);
	// [AI]: the 20 building lists (rebuilt from a value, unknown names
	// passed over and an empty piece ending a list, kept without one),
	// AIForcePredictionFudge (an integer list), then the ratios, limits,
	// delays and base-defence values in the executable's order (doubles
	// kept as doubles). False without the section.
	bool Read_AI(CCINIClass * ini);
	// [General]: the 365 keys in the executable's order. Type lists
	// (animations, voxel animations, units, buildings) are rebuilt from a
	// value and kept without one; PadAircraft, the Secret, ParaDropInf and
	// AnimToInfantry lists and DefaultMirageDisguises go through the list
	// readers; a single type is the one named (made when there is none; an
	// empty value leaves it); the six Prerequisite lists take POWER,
	// FACTORY, BARRACKS, RADAR, TECH and PROC as -1 .. -6
	// (INIClass::GetPrerequisites); floats are read as doubles and chopped.
	// Kept quirks: DropPodAngle is clamped to pi/8 .. 3 pi/8;
	// PrismSupportModifier is kept times 100 with the field as its default;
	// the rocket RaiseRates are truncated doubles; CMislAcceleration
	// defaults to DMislAcceleration; EngineerCaptureLevel is read into
	// EngineerCaptureLevel and EngineerCaptureLevel_; TalkBubbleTime is kept
	// times 60. SecretSum is the three Secret lists' counts. False without
	// the section.
	bool Read_General(CCINIClass * ini);

	// [CombatDamage] FireSupress (YRpp's spelling), leptons: how far
	// around a target a suppressing weapon looks for allied buildings.
	int FireSupress = 256;       // +0x1430

	// [IQ]: the IQ level a computer house needs for each behaviour
	// (AutoCrush is declared further down).
	int MaxIQLevels = 5;         // +0x1434
	int IQSuperWeapons = 4;      // +0x1438  YRpp: SuperWeapons
	int IQProduction = 5;        // +0x143C  YRpp: Production
	int IQGuardArea = 4;         // +0x1440  YRpp: GuardArea
	int IQRepairSell = 3;        // +0x1444  YRpp: RepairSell
	int IQScatter = 3;           // +0x144C  YRpp: Scatter
	int IQContentScan = 4;       // +0x1450  YRpp: ContentScan
	int IQAircraft = 4;          // +0x1454  YRpp: Aircraft
	int IQHarvester = 3;         // +0x1458  YRpp: Harvester
	int IQSellBack = 2;          // +0x145C  YRpp: SellBack

	// [JumpjetControls] (TurnRate and JumpjetCruiseHeight are declared
	// further down); YRpp's names without the prefix.
	int JumpjetSpeed = 30;               // +0x410
	double JumpjetClimb = 5.0;           // +0x418
	double JumpjetAcceleration = 0.25;   // +0x428
	double JumpjetWobblesPerSecond = 0.25; // +0x430
	int JumpjetWobbleDeviation = 40;     // +0x438

	// [General] SavourDelay (minutes): how long the game runs on after a
	// house has won or lost (HouseClass::Win / Lose).
	double SavourDelay = 0.03;           // +0x14C8
	// [Maximums] Players.
	int Players = 8;                     // +0x14D0
	// [WallModel] WallPenetratorThreshold.
	double WallPenetratorThreshold = 0.5; // +0x1858
	// [ColorAdd]: sixteen colours, three bytes each.
	ColorStruct ColorAdd[16] = {};       // +0x1874

	// [General] IronCurtainDuration: frames an iron curtain lasts.
	int IronCurtainDuration = 0; // +0xFE8

	// [General] Stray and RelaxedStray: how far (leptons) a team member
	// may be from its team before it counts as straying; the relaxed one
	// while the team's script gathers (TeamClass::GetStrayDistance).
	int Stray = 512;             // +0x171C
	int RelaxedStray = 512;      // +0x1720

	// [General] GameSpeedBias, read at 0x66D530.
	double GameSpeedBias = 1.0;  // +0x1418

	// [General] VeteranSpeed, read at 0x66D530: the speed multiplier of a
	// veteran with the FASTER ability.
	double VeteranSpeed = 1.0;   // +0x678
	double ChargeToDrainRatio = 3.0;  // +0x760  [General] ChargeToDrainRatio

	// [General] ThreatPerOccupant, read at 0x66D530: a garrisoned
	// building's threat per occupant.
	int ThreatPerOccupant = 5;   // +0xDF4

	// [General] BaseUnit (the construction vehicles), HarvesterUnit and
	// PadAircraft, stored by Read_General at 0x66F870, 0x66F973 and
	// 0x66F9D1; TypeLists in the executable. BuildingTypeClass's
	// GetActualCost (0x45EDD0) and GetCost (0x45ED50) read PadAircraft.
	DynamicVectorClass<UnitTypeClass *> BaseUnit;         // +0xB20
	DynamicVectorClass<UnitTypeClass *> HarvesterUnit;    // +0xB3C
	DynamicVectorClass<AircraftTypeClass *> PadAircraft;  // +0xB58

	// [General] SeparateAircraft, read at 0x66D530.
	bool SeparateAircraft = false;  // +0x17E8
	// [General] TreeTargeting (read at 0x66BBB0; the constructor clears
	// it): any disguising weapon may take a tree's look.
	bool TreeTargeting = false;     // +0x17E9

	// YRpp's names. AllyReveal: what an ally uncovers is uncovered for the
	// player too. RevealByHeight: an area reveal stops at ground more than
	// three levels above the revealer (MapClass::RevealArea2 reads both).
	bool AllyReveal = true;       // +0x17E7
	bool RevealByHeight = true;   // +0x17EE

	// YRpp's name: a double no INI reader stores (YRpp notes 1.875);
	// ObjectClass::ReceiveCommand compares the health fraction with it.
	double unknown_double_16F8 = 1.0;  // +0x16F8

	// [General] AmbientChangeRate and AmbientChangeStep (YRpp's names;
	// the INI reader is not converted). Map actions 71 and 72 overwrite
	// them.
	double AmbientChangeRate = 0.2;  // +0x1668
	double AmbientChangeStep = 0.1;  // +0x1670

	// [WallModel] AlliedWallTransparency, read at 0x66D1F0: allies' walls
	// do not stop shots.
	bool AlliedWallTransparency = false;  // +0x1850

	// [General] BuildupTime (YRpp's name; the INI reader is not
	// converted): the minutes a building's build-up animation takes;
	// BuildingTypeClass::LoadBuildup turns it into a frame rate.
	double BuildupTime = 0.05; // +0x1518

	// [AudioVisual] LineTrailColorOverride (YRpp's name; the INI reader is
	// not converted): when not black, every line trail gets this color
	// instead of its type's (ObjectClass::Unlimbo).
	ColorStruct LineTrailColorOverride{};  // +0x1863

	// [AudioVisual] ChronoBeamColor and MagnaBeamColor (YRpp's names; the
	// INI reader is not converted): the colours of a Chrono Legionnaire's
	// beam and of a magnetron's beam (TechnoClass::FireRadBeam).
	ColorStruct ChronoBeamColor{};         // +0x1866
	ColorStruct MagnaBeamColor{};          // +0x1869

	// [Easy], [Normal], [Difficult] in that order (Read_Difficulties,
	// 0x674500); HouseClass::AssignHandicap indexes them by AIDifficulty.
	DifficultyStruct Difficulties[3] = {};  // +0x1538

	// [General] CollapseChance (YRpp's name): the chance in 100 that a
	// railgun shot ending at a destroyable cliff brings it down
	// (TechnoClass::FireRailgun).
	int CollapseChance = 100;                    // +0x17CC
	// [General] WeedCapacity, read at 0x66D530.
	int WeedCapacity = 0;  // +0x17D0

	// [Radiation], read at 0x66CF70.
	int RadDurationMultiple = 0;   // +0x1804  frames a radiation site lasts per level
	int RadLevelMax = 0;           // +0x180C  the level a cell reports at most
	int RadLevelDelay = 0;         // +0x1810  frames between two steps down of a site's level
	// The light a radiation site gives (RadSiteClass::Activate, 0x65B580):
	// frames between two steps down of its light, the factors on its level
	// and on its colour (scaled to 0..1000), and the colour; read with
	// the other radiation keys (rules/rulesreaders.cpp).
	int RadLightDelay = 0;         // +0x1814
	double RadLightFactor = 0.0;   // +0x1820
	double RadTintFactor = 0.0;    // +0x1828
	ColorStruct RadColor{};        // +0x1830

	// [General] VeteranRatio (the share of its own cost in kills that
	// makes an object a veteran) and VeteranCap (the most experience an
	// object holds), read at 0x66D530.
	double VeteranRatio = 10.0; // +0x668
	double VeteranCap = 1.0;    // +0x698

	// [General] VeteranSight (the factor on the sight of a veteran with the
	// SIGHT ability; 0 for none) and LeptonsPerSightIncrease (the height
	// that adds a tenth to an object's sight), read at 0x66D530.
	double VeteranSight = 1.0;        // +0x680
	int LeptonsPerSightIncrease = 50; // +0x16BC

	// [AudioVisual] SlavesFreeSound (a sound index, -1 none), read at
	// 0x6691E0.
	int SlavesFreeSound = -1;  // +0x234

	// [CombatDamage] C4Warhead, read at 0x66BBB0.
	WarheadTypeClass * C4Warhead = nullptr;  // +0xFA8

	// [General] VeinholeTypeClass (a terrain type), read at 0x66D530.
	TerrainTypeClass * VeinholeTypeClass = nullptr;  // +0xFF4

	// [General], read at 0x66D530: the repair of a building (health per
	// step, and the fraction of the cost a full repair takes), what a
	// sale refunds, and the minutes a 1000-credit item takes to build.
	int MaxDamage = 1000;        // +0x16C8  [CombatDamage] MaxDamage, read at 0x66BBB0: the most one hit does
	                             //          (the unconverted constructor 0x665650 stores 1000; zero here, so a test sets it)
	int RepairStep = 5;          // +0x16CC
	double RepairPercent = 0.25; // +0x16D0
	double RepairRate = 0.016;   // +0x16E0  minutes between two self-heal steps
	int FlightLevel = 500;       // +0x7B4   the height aircraft fly at when their type gives none
	int WindDirection = -1;      // +0x7AC   [AudioVisual] WindDirection (YRpp): 0..7, the direction gas and smoke drift in
	double RefundPercent = 0.5;  // +0x1738
	double BuildSpeed = 1.0;     // +0x1748

	// Crushing: [IQ] AutoCrush is the level a computer house needs to run
	// things over on its own, [General] Crush the reach in leptons, and
	// PlayerAutoCrush whether a human's vehicles do it unasked.
	int AutoCrush = 2;             // +0x1448
	int Crush = 384;               // +0x1728
	bool PlayerAutoCrush = false;  // +0x17EB

	// The slave miner: the cell radius (in leptons) it looks for ore in
	// before waking, and the frames between two such looks.
	int SlaveMinerShortScan = 1280;    // +0x1780
	int SlaveMinerKickFrameDelay = 0x7FFFFFFF; // +0x1790

	// [CombatDamage] the prism towers' support (YRpp's names): the frames a
	// supporting tower waits after its beam, and the frames the beam lasts.
	int PrismSupportDelay = 100;   // +0x4A4
	int PrismSupportDuration = 15; // +0x4A8

	// The remaining type pointers and type lists PointerGotInvalid
	// (0x678850) forgets, by offset; names and element types are YRpp's
	// (offsets from its declaration order, checked against the readers'
	// offsets of the fields declared above). The lists are TypeLists of
	// 0x1C bytes like the ones above. Smoke_ is YRpp's name for the second
	// copy of Smoke.
	RocketStruct V3Rocket{0, 60, 0.0f, 1.0f, 0.05f, 1, 0.4f, 768, 1000, 1000, 256, true, nullptr};  // +0x4B0  (Type at +0x4E0)
	RocketStruct DMisl{10, 60, 0.0f, 1.0f, 0.05f, 1, 0.4f, 768, 1000, 1000, 128, false, nullptr};     // +0x4E4  (Type at +0x514)
	RocketStruct CMisl{10, 30, 1.0f, 1.0f, 1.0f, 1, 0.6f, 768, 500, 500, 128, false, nullptr};     // +0x518  (Type at +0x548)

	UnitTypeClass * LargeVisceroid = nullptr;                         // +0x10
	UnitTypeClass * SmallVisceroid = nullptr;                         // +0x14
	AnimTypeClass * DropPodPuff = nullptr;                            // +0x4C
	AnimTypeClass * BarrelExplode = nullptr;                          // +0x54
	ParticleSystemTypeClass * BarrelParticle = nullptr;               // +0x74
	float RadarEventColorSpeed = 0.05f;                               // +0x78
	int RadarEventMinRadius = 5;                                      // +0x7C
	float RadarEventSpeed = 1.0f;                                     // +0x80
	float RadarEventRotationSpeed = 0.1f;                             // +0x84
	AnimTypeClass * Wake = nullptr;                                   // +0x94
	AnimTypeClass * NukeTakeOff = nullptr;                            // +0x98
	AnimTypeClass * InfantryExplode = nullptr;                        // +0x9C
	AnimTypeClass * FlamingInfantry = nullptr;                        // +0xA0
	AnimTypeClass * InfantryHeadPop = nullptr;                        // +0xA4
	AnimTypeClass * InfantryNuked = nullptr;                          // +0xA8
	AnimTypeClass * InfantryVirus = nullptr;                          // +0xAC
	AnimTypeClass * InfantryBrute = nullptr;                          // +0xB0
	AnimTypeClass * InfantryMutate = nullptr;                         // +0xB4
	AnimTypeClass * Behind = nullptr;                                 // +0xB8
	AnimTypeClass * VeinAttack = nullptr;                             // +0xE8
	AnimTypeClass * Dig = nullptr;                                    // +0x294
	AnimTypeClass * IonBlast = nullptr;                               // +0x298
	AnimTypeClass * IonBeam = nullptr;                                // +0x29C
	AnimTypeClass * WeatherConBoltExplosion = nullptr;                // +0x2F4
	WarheadTypeClass * DominatorWarhead = nullptr;                    // +0x2F8
	AnimTypeClass * DominatorFirstAnim = nullptr;                     // +0x2FC
	AnimTypeClass * DominatorSecondAnim = nullptr;                    // +0x300
	AnimTypeClass * DrainAnimationType = nullptr;                     // +0x31C
	AnimTypeClass * ControlledAnimationType = nullptr;                // +0x320
	AnimTypeClass * PermaControlledAnimationType = nullptr;           // +0x324
	AnimTypeClass * ChronoBlast = nullptr;                            // +0x328
	AnimTypeClass * ChronoBlastDest = nullptr;                        // +0x32C
	AnimTypeClass * ChronoPlacement = nullptr;                        // +0x330
	AnimTypeClass * ChronoBeam = nullptr;                             // +0x334
	AnimTypeClass * WarpIn = nullptr;                                 // +0x338
	AnimTypeClass * WarpOut = nullptr;                                // +0x33C
	AnimTypeClass * WarpAway = nullptr;                               // +0x340
	AnimTypeClass * ChronoSparkle1 = nullptr;                         // +0x344
	AnimTypeClass * IronCurtainInvokeAnim = nullptr;                  // +0x348
	AnimTypeClass * ForceShieldInvokeAnim = nullptr;                  // +0x34C
	AnimTypeClass * WeaponNullifyAnim = nullptr;                      // +0x350
	AnimTypeClass * AtmosphereEntry = nullptr;                        // +0x354
	WeaponTypeClass * DropPodWeapon = nullptr;                        // +0x5A4
	VoxelAnimTypeClass * TireVoxelDebris = nullptr;                   // +0x61C
	VoxelAnimTypeClass * ScrapVoxelDebris = nullptr;                  // +0x620
	BuildingTypeClass * GDIPowerPlant = nullptr;                      // +0x89C
	BuildingTypeClass * NodRegularPower = nullptr;                    // +0x8A0
	BuildingTypeClass * NodAdvancedPower = nullptr;                   // +0x8A4
	BuildingTypeClass * ThirdPowerPlant = nullptr;                    // +0x8A8
	AnimTypeClass * Smoke = nullptr;                                  // +0xBAC
	AnimTypeClass * Smoke_ = nullptr;                                 // +0xBB0
	AnimTypeClass * MoveFlash = nullptr;                              // +0xBB4
	AnimTypeClass * BombParachute = nullptr;                          // +0xBB8
	AnimTypeClass * Parachute = nullptr;                              // +0xBBC
	AnimTypeClass * SmallFire = nullptr;                              // +0xBDC
	AnimTypeClass * LargeFire = nullptr;                              // +0xBE0
	InfantryTypeClass * Paratrooper = nullptr;                        // +0xBE4
	InfantryTypeClass * AlliedDisguise = nullptr;                     // +0xD58
	InfantryTypeClass * SovietDisguise = nullptr;                     // +0xD5C
	InfantryTypeClass * ThirdDisguise = nullptr;                      // +0xD60
	InfantryTypeClass * Technician = nullptr;                         // +0xF6C
	InfantryTypeClass * Engineer = nullptr;                           // +0xF70
	InfantryTypeClass * Pilot = nullptr;                              // +0xF74
	InfantryTypeClass * AlliedCrew = nullptr;                         // +0xF78
	InfantryTypeClass * SovietCrew = nullptr;                         // +0xF7C
	InfantryTypeClass * ThirdCrew = nullptr;                          // +0xF80
	WarheadTypeClass * FlameDamage = nullptr;                         // +0xF84
	WarheadTypeClass * FlameDamage2 = nullptr;                        // +0xF88
	WarheadTypeClass * NukeWarhead = nullptr;                         // +0xF8C
	BulletTypeClass * NukeProjectile = nullptr;                       // +0xF90
	BulletTypeClass * NukeDown = nullptr;                             // +0xF94
	WarheadTypeClass * MutateWarhead = nullptr;                       // +0xF98
	WarheadTypeClass * MutateExplosionWarhead = nullptr;              // +0xF9C
	WarheadTypeClass * EMPulseWarhead = nullptr;                      // +0xFA0
	BulletTypeClass * EMPulseProjectile = nullptr;                    // +0xFA4  a projectile (Read_SpecialWeapons)
	WarheadTypeClass * CrushWarhead = nullptr;                        // +0xFAC
	WarheadTypeClass * V3Warhead = nullptr;                           // +0xFB0
	WarheadTypeClass * DMislWarhead = nullptr;                        // +0xFB4
	WarheadTypeClass * V3EliteWarhead = nullptr;                      // +0xFB8
	WarheadTypeClass * DMislEliteWarhead = nullptr;                   // +0xFBC
	WarheadTypeClass * CMislWarhead = nullptr;                        // +0xFC0
	WarheadTypeClass * CMislEliteWarhead = nullptr;                   // +0xFC4
	WarheadTypeClass * IvanWarhead = nullptr;                         // +0xFC8
	WeaponTypeClass * DeathWeapon = nullptr;                          // +0xFDC
	WarheadTypeClass * IonCannonWarhead = nullptr;                    // +0xFF0
	ParticleSystemTypeClass * DefaultLargeGreySmokeSystem = nullptr;  // +0x1018
	ParticleSystemTypeClass * DefaultSmallGreySmokeSystem = nullptr;  // +0x101C
	ParticleSystemTypeClass * DefaultSparkSystem = nullptr;           // +0x1020
	ParticleSystemTypeClass * DefaultLargeRedSmokeSystem = nullptr;   // +0x1024
	ParticleSystemTypeClass * DefaultSmallRedSmokeSystem = nullptr;   // +0x1028
	ParticleSystemTypeClass * DefaultDebrisSmokeSystem = nullptr;     // +0x102C
	ParticleSystemTypeClass * DefaultFireStreamSystem = nullptr;      // +0x1030
	ParticleSystemTypeClass * DefaultTestParticleSystem = nullptr;    // +0x1034
	ParticleSystemTypeClass * DefaultRepairParticleSystem = nullptr;  // +0x1038
	UnitTypeClass * UnitCrateType = nullptr;                          // +0x1148
	AnimTypeClass * DropZoneAnim = nullptr;                           // +0x147C
	WarheadTypeClass * LightningWarhead = nullptr;                    // +0x17B4
	AnimTypeClass * EMPulseSparkles = nullptr;                        // +0x17F4
	WarheadTypeClass * RadSiteWarhead = nullptr;                      // +0x1834

	// Range rules the reach test of a weapon reads (TechnoClass 0x6F7220
	// and its two elevation helpers); YRpp's names. The three bonuses are
	// in cells. Firing from higher ground adds ElevationIncrementBonus
	// cells for every ElevationIncrement levels, ElevationBonusCap at most.
	int OccupyWeaponRange = 5;             // +0xF48
	int BunkerWeaponRangeBonus = 2;        // +0xF54
	int OpenToppedRangeBonus = 2;          // +0xF5C
	// [CombatDamage] OpenToppedWarpDistance (YRpp's name): the cells (of
	// 256 leptons) a temporal weapon fired from an open-topped transport
	// reaches before it lets go (TemporalClass::Update).
	int OpenToppedWarpDistance = 5;        // +0xF60
	int ElevationIncrement = 0;            // +0x1838
	double ElevationIncrementBonus = 1.0;  // +0x1840
	double ElevationBonusCap = 0.0;        // +0x1848
	AnimTypeClass * OreTwinkle = nullptr;                             // +0x1870

	DynamicVectorClass<VoxelAnimTypeClass *> BarrelDebris;          // +0x58
	DynamicVectorClass<AnimTypeClass *> DropPod;                    // +0x104
	DynamicVectorClass<AnimTypeClass *> DeadBodies;                 // +0x120
	DynamicVectorClass<AnimTypeClass *> MetallicDebris;             // +0x13C
	DynamicVectorClass<AnimTypeClass *> BridgeExplosions;           // +0x158
	DynamicVectorClass<AnimTypeClass *> DamageFireTypes;            // +0x2A0
	DynamicVectorClass<AnimTypeClass *> WeatherConClouds;           // +0x2BC
	DynamicVectorClass<AnimTypeClass *> WeatherConBolts;            // +0x2D8
	DynamicVectorClass<SmudgeTypeClass *> Scorches;                 // +0x7C4
	DynamicVectorClass<SmudgeTypeClass *> Scorches1;                // +0x7E0
	DynamicVectorClass<SmudgeTypeClass *> Scorches2;                // +0x7FC
	DynamicVectorClass<SmudgeTypeClass *> Scorches3;                // +0x818
	DynamicVectorClass<SmudgeTypeClass *> Scorches4;                // +0x834
	DynamicVectorClass<BuildingTypeClass *> RepairBay;              // +0x850
	DynamicVectorClass<BuildingTypeClass *> Shipyard;               // +0x880
	DynamicVectorClass<BuildingTypeClass *> AlliedBaseDefenses;     // +0x954
	DynamicVectorClass<BuildingTypeClass *> SovietBaseDefenses;     // +0x970
	DynamicVectorClass<BuildingTypeClass *> ThirdBaseDefenses;      // +0x98C
	DynamicVectorClass<BuildingTypeClass *> BuildDefense;           // +0x9C4
	DynamicVectorClass<BuildingTypeClass *> BuildPDefense;          // +0x9E0
	DynamicVectorClass<BuildingTypeClass *> BuildAA;                // +0x9FC
	DynamicVectorClass<BuildingTypeClass *> BuildHelipad;           // +0xA18
	DynamicVectorClass<BuildingTypeClass *> ConcreteWalls;          // +0xA50
	DynamicVectorClass<BuildingTypeClass *> NSGates;                // +0xA6C
	DynamicVectorClass<BuildingTypeClass *> EWGates;                // +0xA88
	DynamicVectorClass<BuildingTypeClass *> BuildNavalYard;         // +0xAA4
	DynamicVectorClass<BuildingTypeClass *> BuildDummy;             // +0xAC0
	DynamicVectorClass<BuildingTypeClass *> NeutralTechBuildings;   // +0xADC
	DynamicVectorClass<AnimTypeClass *> OnFire;                     // +0xB74
	DynamicVectorClass<AnimTypeClass *> TreeFire;                   // +0xB90
	DynamicVectorClass<AnimTypeClass *> SplashList;                 // +0xBC0
	DynamicVectorClass<InfantryTypeClass *> AmerParaDropInf;        // +0xC04
	DynamicVectorClass<InfantryTypeClass *> AllyParaDropInf;        // +0xC3C
	DynamicVectorClass<InfantryTypeClass *> SovParaDropInf;         // +0xC74
	DynamicVectorClass<InfantryTypeClass *> YuriParaDropInf;        // +0xCAC
	DynamicVectorClass<InfantryTypeClass *> AnimToInfantry;         // +0xCE4
	DynamicVectorClass<InfantryTypeClass *> SecretInfantry;         // +0xD00
	DynamicVectorClass<UnitTypeClass *> SecretUnits;                // +0xD1C
	DynamicVectorClass<BuildingTypeClass *> SecretBuildings;        // +0xD38
	DynamicVectorClass<TerrainTypeClass *> DefaultMirageDisguises;  // +0xFF8

	// The other lists the destructor (0x667A30) frees, YRpp's names and
	// element types (TypeList<int> but for ExplosiveVoxelDebris, whose
	// vtable is BarrelDebris's). No converted function reads them yet; the
	// offsets follow from YRpp's order counted from the declared neighbours.
	// Five more lists the destructor frees (AlliedBaseDefenseCounts,
	// SovietBaseDefenseCounts, ThirdBaseDefenseCounts, AISlaveMinerNumber,
	// AIExtraRefineries) are declared with the fields of wave 12b below.
	DynamicVectorClass<int> RadarEventSuppressionDistances;         // +0x43C
	DynamicVectorClass<int> RadarEventVisibilityDurations;          // +0x458
	DynamicVectorClass<int> RadarEventDurations;                    // +0x474
	DynamicVectorClass<VoxelAnimTypeClass *> ExplosiveVoxelDebris;  // +0x600
	DynamicVectorClass<int> IceCrackSounds;                         // +0x648
	DynamicVectorClass<int> CreditTicks;                            // +0x6CC
	DynamicVectorClass<int> AIForcePredictionFudge;                 // +0x9A8
	DynamicVectorClass<int> AmerParaDropNum;                        // +0xC20
	DynamicVectorClass<int> AllyParaDropNum;                        // +0xC58
	DynamicVectorClass<int> SovParaDropNum;                         // +0xC90
	DynamicVectorClass<int> YuriParaDropNum;                        // +0xCC8
	DynamicVectorClass<int> AIPickWallDefensePercent;               // +0xDD4
	DynamicVectorClass<int> DisabledDisguiseDetectionPercent;       // +0xE10
	DynamicVectorClass<int> AIAutoDeployFrameDelay;                 // +0xE2C
	DynamicVectorClass<int> AISuperDefenseProbability;              // +0xEC4
	DynamicVectorClass<int> AIIonCannonConYardValue;                // +0x1194
	DynamicVectorClass<int> AIIonCannonWarFactoryValue;             // +0x11B0
	DynamicVectorClass<int> AIIonCannonPowerValue;                  // +0x11CC
	DynamicVectorClass<int> AIIonCannonTechCenterValue;             // +0x11E8
	DynamicVectorClass<int> AIIonCannonEngineerValue;               // +0x1204
	DynamicVectorClass<int> AIIonCannonThiefValue;                  // +0x1220
	DynamicVectorClass<int> AIIonCannonHarvesterValue;              // +0x123C
	DynamicVectorClass<int> AIIonCannonMCVValue;                    // +0x1258
	DynamicVectorClass<int> AIIonCannonAPCValue;                    // +0x1274
	DynamicVectorClass<int> AIIonCannonBaseDefenseValue;            // +0x1290
	DynamicVectorClass<int> AIIonCannonPlugValue;                   // +0x12AC
	DynamicVectorClass<int> AIIonCannonHelipadValue;                // +0x12C8
	DynamicVectorClass<int> AIIonCannonTempleValue;                 // +0x12E4
	DynamicVectorClass<int> MultiplayerAICM;                        // +0x1304
	DynamicVectorClass<int> AIVirtualPurifiers;                     // +0x1320
	DynamicVectorClass<int> HarvestersPerRefinery;                  // +0x1358
	DynamicVectorClass<int> MaximumAIDefensiveTeams;                // +0x13AC
	DynamicVectorClass<int> TotalAITeamCap;                         // +0x13C8
	DynamicVectorClass<int> FillEarliestTeamProbability;            // +0x13F0

	// [AudioVisual], read at 0x6691E0: the facing a unit takes when it
	// stands idle (0x417FD0 answers it) and the sound of a cheering house
	// (HouseClass::Cheer).
	int PoseDir = 0;                 // +0x44
	int CheerSound = -1;             // +0x1C8  an index into VocClass::Array

	// [General], read at 0x66D530: the turn rate of the facings the
	// locomotors make (the Jumpjet constructor), and the hover locomotor's
	// height over the ground and the share of its vertical speed that
	// survives a frame (HoverLocomotionClass 0x513D20).
	int TurnRate = 3;                // +0x40C
	int HoverHeight = 120;           // +0x5CC
	double HoverBob = 30.0;          // +0x5D0  [General], 0x66D530: the bobbing's period, in units of 900 frames
	double HoverDampen = 0.8;        // +0x5F0

	// [General] CloakingStages (0x66D530) and [AudioVisual] CloakSound
	// (0x6691E0): the stage an uncloaking object starts from is one below
	// the count; the sound both TechnoClass::Cloak and Uncloak play.
	int CloakingStages = 9;          // +0x628
	int RevealTriggerRadius = 5;     // +0x62C  [General], 0x66D530: the radius the reveal-around-waypoint action uncovers
	int CloakSound = -1;             // +0x6A0  an index into VocClass::Array
	// [AudioVisual] SellSound and IncomingMessage (YRpp's names, indices
	// into VocClass::Array): HouseClass::SellWall plays the first, a new
	// line of MessageListClass::AddMessage the second.
	int SellSound = -1;              // +0x6A4
	int IncomingMessage = -1;        // +0x6AC

	// [CrateRules] WoodCrateImg, CrateImg, WaterCrateImg (overlay types)
	// and [MultiplayerDefaults] CrateRegen (minutes): the crate code
	// (src/crate) reads them.
	OverlayTypeClass * WoodCrateImg = nullptr;   // +0xF8
	OverlayTypeClass * CrateImg = nullptr;       // +0xFC
	OverlayTypeClass * WaterCrateImg = nullptr;  // +0x100
	double CrateRegen = 10.0;                    // +0x1678

	// [General] CliffBackImpassability, read at 0x66D530 as an integer and
	// kept as a byte: 0 off; otherwise a cell with a cell four or more
	// levels higher behind it is looked at, and with 2 its open ground
	// becomes rock (CellClass::RecalcAttributes).
	signed char CliffBackImpassability = 0;      // +0x664

	// [CombatDamage] TiberiumExplosionDamage, read at 0x66BBB0: what ore
	// set off by a TiberiumChainReaction animation does around it
	// (AnimClass::Start).
	int TiberiumExplosionDamage = 100;           // +0x568

	// [General] MinLowPowerProductionSpeed, MaxLowPowerProductionSpeed,
	// LowPowerPenaltyModifier and MultipleFactory (YRpp's names, floats):
	// how fast a house short of power builds, and what each factory after
	// the first does to the build time (TechnoClass::TimeToBuild).
	float MinLowPowerProductionSpeed = 0.5f;     // +0x570
	float MaxLowPowerProductionSpeed = 0.9f;     // +0x574
	float LowPowerPenaltyModifier = 1.0f;        // +0x578
	float MultipleFactory = 1.0f;                // +0x57C
	// [General] WallBuildSpeedCoefficient: a wall's build time is
	// multiplied by it.
	double WallBuildSpeedCoefficient = 0.5;      // +0x758
	// [General] MaximumQueuedObjects: the orders a production line holds
	// behind the one in production (FactoryClass::DemandProduction).
	int MaximumQueuedObjects = 5;                // +0xF0
	// [AudioVisual] ScoldSound (an index into VocClass::Array): an order
	// the line refuses.
	int ScoldSound = -1;                         // +0x700
	// [CrateRules] / [General] AmmoCrateDamage: the blast of an exploding
	// barrel overlay (MapClass::DamageArea). [CombatDamage] BridgeStrength:
	// a hit on a bridge counts when a number drawn from 1 to this is
	// below the damage.
	int AmmoCrateDamage = 100;                   // +0xC
	int BridgeStrength = 1000;                   // +0x1740
	// [AudioVisual] FlashFrameTime: the frames one step of a radar flash
	// lasts (RadarClass::RedrawPixel).
	int FlashFrameTime = 7;                      // +0x88

	// [AudioVisual] DropZoneRadius, read at 0x6691E0 (leptons): the area
	// the drop zone animation uncovers (the AnimClass constructor).
	int DropZoneRadius = 1024;                   // +0x14BC

	// Fields other ranges read (wave 11b), YRpp's names at the offsets the
	// reading code uses. [General] MessageDelay (minutes a screen message
	// stays; TActionClass's text handlers) and ZoomInFactor (the ZoomIn
	// action); [CombatDamage] / [General] LightningDeferment and
	// LightningStormDuration (frames; the lightning storm actions);
	// [AudioVisual] LaserTargetColor and ForceShieldColor (indices into
	// ColorAdd; BuildingClass::DrawIt), SpotlightMovementRadius and
	// SpotlightLocationRadius (leptons; BuildingLightClass); [IQ] / [AI]
	// AIBaseSpacing (cells; the base-spacing marks of BuildingClass).
	double ZoomInFactor = 2.0;                   // +0x550
	int SpotlightMovementRadius = 2000;          // +0x788
	int SpotlightLocationRadius = 1000;          // +0x78C
	int AIBaseSpacing = 1;                       // +0x1460
	double MessageDelay = 0.6;                   // +0x14C0
	int LightningDeferment = 250;                // +0x1794
	int LightningStormDuration = 900;            // +0x179C
	int LaserTargetColor = 0;                    // +0x18A4
	int ForceShieldColor = 0;                    // +0x18B0
	int TalkBubbleTime = 300;                    // +0x1800  frames a talk bubble shows (minutes in the INI); YRpp declares a float, the constructor stores the int 300

	// Fields owed by wave 11b, YRpp's names at the offsets the readers
	// store them at. Each default is what the code read before the field
	// existed (the value an unread key leaves, or the constructor
	// 0x665650's where a reader used that); where the constructor stores
	// something else it is noted.
	//
	// [AudioVisual] (0x6691E0): sound indices into VocClass::Array, -1
	// none. CreateUnitSound / CreateInfantrySound / CreateAircraftSound
	// (HouseClass::RegisterJustBuilt), BaseUnderAttackSound
	// (HouseClass::BuildingUnderAttack), MindClearedSound (a freed
	// mind-controlled unit whose type has none), BuildingDamageSound (a
	// building's health falling to yellow or red), StormSound (the
	// lightning storm's start) and LightningSounds (one is drawn for each
	// bolt).
	int CreateUnitSound = -1;                    // +0x178
	int CreateInfantrySound = -1;                // +0x17C
	int CreateAircraftSound = -1;                // +0x180
	int BaseUnderAttackSound = -1;               // +0x184
	// YRpp's name: the sound a master mind makes when its overload first
	// hurts it (CaptureManagerClass::HandleOverload).
	// YRpp's names: the sounds of a tank bunker taking a vehicle in and
	// letting it go (BuildingClass::UpdateBunker, ClearBunker,
	// EmptyBunker).
	int BunkerWallsUpSound = -1;                 // +0x240
	int BunkerWallsDownSound = -1;               // +0x244
	int MasterMindOverloadDeathSound = -1;       // +0x258
	int MindClearedSound = -1;                   // +0x264
	// YRpp's name: the sound ChronoScreenEffect::Start plays.
	int LetsDoTheTimeWarpOutAgain = -1;          // +0x284
	// YRpp's name: the sound ChronoScreenEffect::Update plays when the
	// twist turns back.
	int LetsDoTheTimeWarpInAgain = -1;           // +0x288
	int BuildingDamageSound = -1;                // +0x714
	int StormSound = -1;                         // +0x730
	DynamicVectorClass<int> LightningSounds;     // +0x734  (TypeList<int>, 0x1C bytes; Items +0x738, Count +0x744)

	// [General] (0x66D530), the psychic dominator: the share (percent) of
	// its first animation's frames after which it strikes, how far
	// (cells) it takes units over, and the damage it does.
	int DominatorFireAtPercentage = 50;          // +0x304
	int DominatorCaptureRange = 2;               // +0x308  (the constructor stores 2)
	int DominatorDamage = 50;                    // +0x30C  (the constructor stores 50)

	// [CombatDamage] (0x66BBB0) MindControlAttackLineFrames: the frames a
	// new mind-control link is drawn. (The constructor stores 15.)
	int MindControlAttackLineFrames = 15;        // +0x310

	// [General] (0x66D530): what a computer house does with a unit it took
	// over, rolled from 1 to 100 against one table of chances (team,
	// grinder, bio reactor, hunt, nothing): AICaptureLowMoney below
	// AICaptureLowMoneyMark credits, else AICaptureLowPower short of power,
	// else AICaptureNormal for a unit at AICaptureWoundedMark of its
	// strength or more and AICaptureWounded below that.
	// AICaptureWoundedMark is a float in the executable (the reader stores
	// a float, CaptureManagerClass::DecideUnitFate compares one); YRpp
	// declares an int.
	DynamicVectorClass<int> AICaptureNormal;     // +0xE4C
	DynamicVectorClass<int> AICaptureWounded;    // +0xE68
	DynamicVectorClass<int> AICaptureLowPower;   // +0xE84
	DynamicVectorClass<int> AICaptureLowMoney;   // +0xEA0
	int AICaptureLowMoneyMark = 0;               // +0xEBC
	float AICaptureWoundedMark = 0.0f;           // +0xEC0

	// [CombatDamage] (0x66BBB0): a Yuri master mind holding more units than
	// it may: OverloadCount (the excess counts at which each step starts),
	// and per step the damage it takes (OverloadDamage) every
	// OverloadFrames frames (CaptureManagerClass::HandleOverload).
	DynamicVectorClass<int> OverloadCount;       // +0xEE8  (Items +0xEEC, Count +0xEF8)
	DynamicVectorClass<int> OverloadDamage;      // +0xF04  (Items +0xF08)
	DynamicVectorClass<int> OverloadFrames;      // +0xF20  (Items +0xF24)

	// [General] (0x66D530) AIAlternateProductionCreditCutoff: below these
	// credits a computer house builds its alternate production.
	int AIAlternateProductionCreditCutoff = 1000; // +0x1300  (the constructor stores 1000)

	// [MultiplayerDialogSettings] (Read_MultiplayerDialogSettings,
	// 0x671EA0): the limits and defaults of the multiplayer game dialog.
	// YRpp's names (AIDifficulty is YRpp's AIDifficultyStruct, an int).
	int MinMoney = 2500;                         // +0x1480
	int Money = 10000;                           // +0x1484
	int MaxMoney = 10000;                        // +0x1488
	int MoneyIncrement = 100;                    // +0x148C
	int MinUnitCount = 1;                        // +0x1490
	int UnitCount = 10;                          // +0x1494
	int MaxUnitCount = 20;                       // +0x1498
	int TechLevel = 10;                          // +0x149C
	int GameSpeed = 6;                           // +0x14A0
	int AIDifficulty = 1;                        // +0x14A4
	int AIPlayers = 1;                           // +0x14A8
	bool BridgeDestruction = true;               // +0x14AC
	bool ShadowGrow = false;                     // +0x14AD
	bool Shroud = true;                          // +0x14AE
	bool Bases = true;                           // +0x14AF
	bool TiberiumGrows = true;                   // +0x14B0
	bool Crates = true;                          // +0x14B1
	bool CaptureTheFlag = false;                 // +0x14B2
	bool HarvesterTruce = false;                 // +0x14B3
	bool MultiEngineer = false;                  // +0x14B4
	// AlliesAllowed: houses may ally in a multiplayer game
	// (HouseClass::AllyAIHouses).
	bool AlliesAllowed = false;                  // +0x14B5
	bool ShortGame = false;                      // +0x14B6
	bool FogOfWar = false;                       // +0x14B7
	bool MCVRedeploys = true;                    // +0x14B8
	bool SuperWeaponsAllowed = true;             // +0x14B9
	bool BuildOffAlly = true;                    // +0x14BA
	bool AllyChangeAllowed = true;               // +0x14BB

	// [General] (0x66D530) CloseEnough: how near (leptons) a foot must be
	// to its destination for its path to count as done. (The
	// constructor stores 0x280.)
	int CloseEnough = 640;                       // +0x1718

	// [CombatDamage] (0x66BBB0) BallisticScatter: the most leptons an
	// inaccurate ballistic shot lands off its target. (The constructor
	// stores 0x100.)
	int BallisticScatter = 256;                  // +0x1734

	// [General] (0x672AE0) PathDelay (minutes): how long a foot waits before
	// it looks for a path again.
	double PathDelay = 0.016;                    // +0x1760

	// [General] (0x66D530): the lightning storm's bolts. LightningDamage
	// per bolt; one bolt every LightningHitDelay frames at the centre and
	// a scattered one every LightningScatterDelay frames within
	// LightningCellSpread cells, no two closer than LightningSeparation
	// cells; LightningPrintText prints the storm's messages.
	int LightningDamage = 200;                   // +0x1798
	int LightningHitDelay = 90;                  // +0x17A0
	int LightningScatterDelay = 10;              // +0x17A4
	int LightningCellSpread = 10;                // +0x17A8
	int LightningSeparation = 3;                 // +0x17AC
	bool LightningPrintText = true;              // +0x17B0

	// [General] (0x672AE0) Paranoid: computer houses ally against the
	// human players (HouseClass::AllyAIHouses).
	bool Paranoid = true;                        // +0x17E0

	// [CombatDamage] (0x66BBB0): a human player's units fire back when hit
	// (PlayerReturnFire) and step aside from danger (PlayerScatter).
	bool PlayerReturnFire = false;               // +0x17EC
	bool PlayerScatter = false;                  // +0x17ED

	// Fields owed by wave 12a, YRpp's names at the offsets the readers store
	// them at. As above, each default is the value the code read before the
	// field existed; the constructor 0x665650's value is noted where it
	// differs.
	//
	// [General] (0x66D530) TunnelSpeed: the factor on a tunneling unit's
	// speed underground (TunnelLocomotionClass); a double.
	double TunnelSpeed = 1.0;                    // +0x20
	// [AudioVisual] (0x6691E0) DigSound: the sound of a unit digging in or
	// out (an index into VocClass::Array, -1 none).
	int DigSound = -1;                           // +0x174
	// [General] (0x66D530) GuardAreaTargetingDelay: the frames a unit
	// guarding an area waits after its last shot before it looks for a
	// target again. (The constructor stores 36.)
	int GuardAreaTargetingDelay = 36;            // +0xE04
	// [General] (0x66D530) NormalTargetingDelay: the frames any other
	// object waits between looks for a target (TechnoClass's slot 231).
	// (The constructor stores 27.)
	int NormalTargetingDelay = 27;               // +0xE08
	// [General] (0x66D530) InfantryBlinkDisguiseTime: the frames a disguised
	// infantry shows through after giving itself away.
	int InfantryBlinkDisguiseTime = 0;           // +0x1014
	// [AI] (0x672AE0) PatrolScan: the share of the patrol's range a team
	// scans for threats (TeamClass's GreatestThreat). (The constructor
	// stores 0.016.)
	double PatrolScan = 0.016;                   // +0x1150
	// [General] (0x66D530) MinimumAIDefensiveTeams: one entry per difficulty
	// (TypeList<int>, 0x1C bytes; Items +0x1394); fewer base-defense teams
	// than this make the AI trigger code favour defense when
	// UseMinDefenseRule is set.
	DynamicVectorClass<int> MinimumAIDefensiveTeams; // +0x1390
	// [General] (0x66D530) SuspendDelay (minutes): how long a team that let
	// its members go stays suspended. (The constructor stores 2.0.)
	double SuspendDelay = 2.0;                   // +0x14E8
	// [AI] ComputerBaseDefenseResponse (YRpp's name): how many times an
	// attacker's threat an AI base under attack sends against it
	// (TechnoClass::BaseIsAttacked, 0x708080).
	int ComputerBaseDefenseResponse = 3;         // +0xB18
	// [Radar] RadarCombatFlashTime (YRpp's name): the frames a damaged
	// object flashes on the radar (TechnoClass::ReceiveDamage).
	int RadarCombatFlashTime = 21;               // +0x8C
	// [General] VeteranArmor (YRpp's name): what the damage to a veteran
	// or elite with the STRONGER ability is divided by.
	double VeteranArmor = 1.0;                   // +0x688
	// [General] VeteranCombat (YRpp's name): what the damage of a veteran
	// or elite with the FIREPOWER ability is multiplied by
	// (TechnoClass::EstimateDamage).
	double VeteranCombat = 1.0;                  // +0x670
	// [General] VeteranROF (YRpp's name): what the frames between salvos
	// of a veteran or elite with the ROF ability are multiplied by
	// (TechnoClass::GetROF).
	double VeteranROF = 1.0;                     // +0x690
	// [CombatDamage] the occupied-building, bunker and open-topped
	// multipliers (YRpp's names; floats): TechnoClass::Fire multiplies a
	// shot's damage by the Damage ones, TechnoClass::GetROF divides the
	// frames between salvos by the ROF ones.
	float OccupyDamageMultiplier = 1.0f;         // +0xF40
	float OccupyROFMultiplier = 1.0f;            // +0xF44
	float BunkerDamageMultiplier = 1.0f;         // +0xF4C
	float BunkerROFMultiplier = 1.0f;            // +0xF50
	float OpenToppedDamageMultiplier = 1.0f;     // +0xF58
	// [CombatDamage] RailgunDamageRadius (YRpp's name): how far from the
	// line of a railgun shot objects are hit (TechnoClass::FireRailgun).
	int RailgunDamageRadius = 128;               // +0x494
	// [General] PrismType (YRpp's name): the prism tower; TechnoClass::Fire
	// lets a prism tower start a prism salvo.
	BuildingTypeClass * PrismType = nullptr;     // +0x498
	// [AI] BaseDefenseDelay (minutes, YRpp's name): how long an attacker
	// that drew an AI base's defenders is left alone afterwards
	// (BaseIsAttacked).
	double BaseDefenseDelay = 0.25;              // +0x14D8
	// [AI] SuspendPriority (YRpp's name): teams of a lower priority let
	// their members go when the base is attacked (BaseIsAttacked, through
	// TeamClass::SuspendTeams).
	int SuspendPriority = 20;                    // +0x14E0
	// [General] (0x66D530) HarvesterLoadRate: the frames a harvester takes
	// for one load step (the constructor's value).
	int HarvesterLoadRate = 2;                   // +0x1520
	// [General] (0x66D530) UseMinDefenseRule. (The constructor stores 1.)
	bool UseMinDefenseRule = true;               // +0x17F3

	// Fields owed by wave 12b, YRpp's names at the offsets the readers store
	// them at. Where a `requires` guard read the field before, the default
	// is that guard's fallback (the constructor 0x665650's value, or as
	// noted); a field no guard read starts at the constructor's value.
	//
	// [AudioVisual] (0x6691E0) DeployDir: the facing a deploying unit turns
	// to; the reader stores the INI's 0..7 shifted left by five (256 a
	// turn) and reads the default back shifted right.
	int DeployDir = 0;                           // +0x48
	// [General] (0x66D530) DropPodHeight, DropPodSpeed (leptons) and
	// DropPodAngle (radians, clamped to pi/8 .. 3 pi/8 by the reader): the
	// drop pod's fall.
	int DropPodHeight = 1500;                    // +0x5A8
	int DropPodSpeed = 40;                       // +0x5AC
	double DropPodAngle = 1.5707963267948966;    // +0x5B0  (the double 0x3FF921FB54442D18)
	// [AudioVisual] (0x6691E0) sound indices into VocClass::Array, -1 none:
	// GateUp / GateDown (a gate opening and closing), Construction (a
	// building placed) and GenericClick (a click the sidebar takes).
	int GateUp = -1;                             // +0x404
	int GateDown = -1;                           // +0x408
	int Construction = -1;                       // +0x6C8
	int GenericClick = -1;                       // +0x70C
	// [AudioVisual] (0x6691E0) BuildingDieSound: the sound of a destroyed
	// building whose type has no DieSound (BuildingClass::Destory), -1
	// none. ShakeScreen: the cost a destroyed building's screen shake is
	// counted in (BuildingClass::Destory divides the cost by it; the shake
	// itself is an empty function in this build).
	int BuildingDieSound = -1;                   // +0x6E8
	int ShakeScreen = 400;                       // +0x5C8
	// [General] (0x66D530) AlliedBaseDefenseCounts, SovietBaseDefenseCounts,
	// ThirdBaseDefenseCounts: per difficulty, the defence gaps a computer
	// house of that side leaves in its base plan (TypeList<int>, 0x1C
	// bytes; Items at +0xD84, +0xDA0, +0xDBC).
	DynamicVectorClass<int> AlliedBaseDefenseCounts; // +0xD80
	DynamicVectorClass<int> SovietBaseDefenseCounts; // +0xD9C
	DynamicVectorClass<int> ThirdBaseDefenseCounts;  // +0xDB8
	// [General] (0x66D530) AISuperDefenseDistance, read by
	// INIClass::ReadLeptons (0x474620): an int of leptons in the executable
	// (YRpp declares a float). The constructor stores 10.
	int AISuperDefenseDistance = 10;             // +0xEE4
	// [General] (0x66D530) AISlaveMinerNumber and AIExtraRefineries: per
	// difficulty, the refineries a computer house adds to its plan, one less
	// than the first for a country without harvesters (TypeList<int>; Items
	// at +0x1340 and +0x1378).
	DynamicVectorClass<int> AISlaveMinerNumber;  // +0x133C
	DynamicVectorClass<int> AIExtraRefineries;   // +0x1374
	// [General] (0x66D530) AlliedSurvivorDivisor, SovietSurvivorDivisor,
	// ThirdSurvivorDivisor: a destroyed building's cost is divided by its
	// side's divisor for the survivors it lets out.
	int AlliedSurvivorDivisor = 200;             // +0x14F8
	int SovietSurvivorDivisor = 100;             // +0x14FC
	int ThirdSurvivorDivisor = 300;              // +0x1500
	// [General] (0x66D530) IRepairStep: the health an infantry heals per
	// repair step.
	int IRepairStep = 1;                         // +0x16D8

	// Fields owed by wave 13a (the aircraft code reads them), YRpp's names
	// at the offsets the readers store them at; each default is the
	// constructor 0x665650's value, which the `requires` guards used.
	//
	// [General] (0x66D530) AttackingAircraftSightRange (cells): what an
	// attacking aircraft sees around it.
	int AttackingAircraftSightRange = 5;         // +0x18
	// [General] (0x66D530) AircraftFogReveal (cells): what an aircraft
	// uncovers as it flies.
	int AircraftFogReveal = 6;                   // +0xF4
	// [AudioVisual] (0x6691E0) SpyPlaneCamera (a sound, an index into
	// VocClass::Array, -1 none) and SpyPlaneCameraFrames: the spy plane's
	// picture and the frames between two pictures.
	int SpyPlaneCamera = -1;                     // +0x280
	int SpyPlaneCameraFrames = 16;               // +0x290
	// [General] (0x66D530) ParadropRadius (leptons): how near its target a
	// paradrop plane starts to drop.
	int ParadropRadius = 0x400;                  // +0x54C
	// [AudioVisual] (0x6691E0) ChuteSound: the sound of a paratrooper's
	// chute opening (an index into VocClass::Array, -1 none).
	int ChuteSound = -1;                         // +0x71C
	// YRpp's unknown_int_1478, named by behavior (?): how far (leptons) an
	// aircraft looks for a place to land (Good_Landing_Spot). No INI reader
	// stores it; the constructor stores 0x2000.
	int LandingSearchRange = 0x2000;             // +0x1478

	// Owed by wave 13b (the TechnoClass slots read them), YRpp's names;
	// the defaults are the constructor 0x665650's.
	//
	// [AudioVisual] (0x6691E0) FallBackCoefficient: how fast a tilted body
	// linked to a direct rocker falls back level (x 0.002 a frame).
	float FallBackCoefficient = 1.0f;            // +0x18B8
	// [AudioVisual] (0x6691E0) BuildingRepairedSound: a building back at
	// full health (TechnoClass::OnFinishRepair); an index into
	// VocClass::Array, -1 none.
	int BuildingRepairedSound = -1;              // +0x1C4
	// [General] (0x66D530) CloakDelay (minutes): how long an object that
	// uncloaked waits before it may cloak again.
	double CloakDelay = 0.0;                     // +0x1410

	// Owed by wave 13b to the lower and middle ranges, whose `requires`
	// guards read them (the bomb, foot guard and blockage code, the
	// hover, fly and teleport locomotors). YRpp's names and types; the
	// defaults are the constructor 0x665650's stores.
	//
	// [AudioVisual] ImpactWaterSound / ImpactLandSound: a crashing
	// aircraft's splash and thud (indexes into VocClass::Array, -1 none).
	int ImpactWaterSound = -1;                   // +0x200
	int ImpactLandSound = -1;                    // +0x204
	// [AudioVisual] ChronoInSound / ChronoOutSound: a chrono jump's
	// arrival and departure (-1 none).
	int ChronoInSound = -1;                      // +0x218
	int ChronoOutSound = -1;                     // +0x21C
	// [General] HoverBoost, HoverAcceleration, HoverBrake: the hover
	// locomotor's speed factors.
	double HoverBoost = 1.3;                     // +0x5D8
	double HoverAcceleration = 0.03;             // +0x5E0
	double HoverBrake = 0.03;                    // +0x5E8
	// [General] the chrono jump: the delay (frames), the distance factor,
	// whether it waits for its trigger, the least delay and the range
	// below which no delay is added.
	int ChronoDelay = 60;                        // +0xBEC
	int ChronoDistanceFactor = 32;               // +0xBF4
	bool ChronoTrigger = true;                   // +0xBF8
	int ChronoMinimumDelay = 0;                  // +0xBFC
	int ChronoRangeMinimum = 0;                  // +0xC00
	// [CombatDamage] IvanDamage: the damage of an Ivan bomb.
	int IvanDamage = 100;                        // +0xFCC
	// [General] GuardModeStray (leptons): how far a guarding foot strays.
	// The constructor does not store it.
	int GuardModeStray = 0;                      // +0x1724
	// [General] BlockagePathDelay (frames, the int after PathDelay): how
	// long a foot whose path is blocked waits before it looks again
	// (FootClass::SetDestination, the walk, mech and hover locomotors).
	int BlockagePathDelay = 60;                  // +0x1768
	// [AudioVisual] BombTickingSound / BombAttachSound: an Ivan bomb's
	// ticking and the sound of its planting (indexes into VocClass::Array,
	// -1 none; the bomb code reads them).
	int BombTickingSound = -1;                   // +0x20C
	int BombAttachSound = -1;                    // +0x210

	// The rest of the layout (wave 14a): every field of YRpp's RulesClass.h
	// no converted code names yet, in offset order, with YRpp's names and
	// the constructor 0x665650's stores as defaults (0 where it stores
	// nothing). The crate powerups are YRpp's Powerup values (powerups.h
	// order).
	int DetailMinFrameRateNormal = 15;                  // +0x0
	int DetailMinFrameRateMovie = 20;                   // +0x4
	int DetailBufferZoneWidth = 5;                      // +0x8
	double TiberiumHeal = 0.016666666666666666;         // +0x28
	int SelfHealInfantryFrames = 1000;                  // +0x30
	int SelfHealUnitFrames = 1000;                      // +0x38
	bool FreeMCV = false;                               // +0x40
	bool BerzerkAllowed = false;                        // +0x41
	int WaypointAnimationSpeed = 12;                    // +0x50
	int VeinholeMonsterStrength = 10000;                // +0xD8
	int VeinDamage = 2;                                 // +0xEC
	int GUIMainButtonSound = -1;                        // +0x188
	int GUIBuildSound = -1;                             // +0x18C
	int GUITabSound = -1;                               // +0x190
	int GUIOpenSound = -1;                              // +0x194
	int GUICloseSound = -1;                             // +0x198
	int GUIMoveOutSound = -1;                           // +0x19C
	int GUIMoveInSound = -1;                            // +0x1A0
	int GUIComboOpenSound = -1;                         // +0x1A4
	int GUIComboCloseSound = -1;                        // +0x1A8
	int GUICheckboxSound = -1;                          // +0x1AC
	int ScoreAnimSound = -1;                            // +0x1B0
	int IFVTransformSound = -1;                         // +0x1B4
	int PsychicSensorDetectSound = -1;                  // +0x1B8
	int BuildingGarrisonedSound = -1;                   // +0x1BC
	int BuildingAbandonedSound = -1;                    // +0x1C0
	int PlaceBeaconSound = -1;                          // +0x1CC
	int DefaultChronoSound = -1;                        // +0x1D0
	int StartPlanningModeSound = -1;                    // +0x1D4
	int AddPlanningModeCommandSound = -1;               // +0x1D8
	int ExecutePlanSound = -1;                          // +0x1DC
	int EndPlanningModeSound = -1;                      // +0x1E0
	int CrateMoneySound = -1;                           // +0x1E4
	int CrateRevealSound = -1;                          // +0x1E8
	int CrateFireSound = -1;                            // +0x1EC
	int CrateArmourSound = -1;                          // +0x1F0
	int CrateSpeedSound = -1;                           // +0x1F4
	int CrateUnitSound = -1;                            // +0x1F8
	int CratePromoteSound = -1;                         // +0x1FC
	int SinkingSound = -1;                              // +0x208
	int YuriMindControlSound = 0;                       // +0x214  not stored by the constructor
	int SpySatActivationSound = -1;                     // +0x220
	int SpySatDeactivationSound = -1;                   // +0x224
	int UpgradeVeteranSound = -1;                       // +0x228
	int UpgradeEliteSound = -1;                         // +0x22C
	int VoiceIFVRepair = -1;                            // +0x230
	int SlaveMinerDeploySound = -1;                     // +0x238
	int SlaveMinerUndeploySound = -1;                   // +0x23C
	int RepairBridgeSound = -1;                         // +0x248
	int PsychicDominatorActivateSound = -1;             // +0x24C
	int GeneticMutatorActivateSound = -1;               // +0x250
	int PsychicRevealActivateSound = -1;                // +0x254
	int AirstrikeAbortSound = -1;                       // +0x25C
	int AirstrikeAttackVoice = -1;                      // +0x260
	int EnterGrinderSound = -1;                         // +0x268
	int LeaveGrinderSound = -1;                         // +0x26C
	int EnterBioReactorSound = -1;                      // +0x270
	int LeaveBioReactorSound = -1;                      // +0x274
	int ActivateSound = -1;                             // +0x278
	int DeactivateSound = -1;                           // +0x27C
	int DiskLaserChargeUp = -1;                         // +0x28C
	int DrainMoneyFrameDelay = 100;                     // +0x314
	int DrainMoneyAmount = 0;                           // +0x318
	int IonCannonDamage = 700;                          // +0x490
	int PrismSupportModifier = 100;                     // +0x49C
	int PrismSupportMax = 8;                            // +0x4A0
	int PrismSupportHeight = 300;                       // +0x4AC
	double ConditionRedSparkingProbability = 0.02;      // +0x558
	double ConditionYellowSparkingProbability = 0.01;   // +0x560
	int TiberiumStrength = 10;                          // +0x56C
	int MaximumCheerRate = 1;                           // +0x580
	double TreeFlammability = 0.1;                      // +0x588
	double MissileSpeedVar = 0.25;                      // +0x590
	double MissileROTVar = 0.25;                        // +0x598
	int MissileSafetyAltitude = 500;                    // +0x5A0
	double ScrollMultiplier = 1.0;                      // +0x5B8
	double CrewEscape = 0.5;                            // +0x5C0
	double PlacementDelay = 0.05;                       // +0x5F8
	int BridgeVoxelMax = 3;                             // +0x624
	double ShipSinkingWeight = 3.0;                     // +0x630
	double IceCrackingWeight = 2.0;                     // +0x638
	double IceBreakingWeight = 4.0;                     // +0x640
	int GameClosed = -1;                                // +0x6A8
	int SystemError = -1;                               // +0x6B0
	int OptionsChanged = -1;                            // +0x6B4
	int GameForming = -1;                               // +0x6B8
	int PlayerLeft = -1;                                // +0x6BC
	int PlayerJoined = -1;                              // +0x6C0
	int MessageCharTyped = -1;                          // +0x6C4
	int BuildingSlam = -1;                              // +0x6EC
	int RadarOn = -1;                                   // +0x6F0
	int RadarOff = -1;                                  // +0x6F4
	int MovieOn = -1;                                   // +0x6F8
	int MovieOff = -1;                                  // +0x6FC
	int TeslaCharge = -1;                               // +0x704
	int TeslaZap = -1;                                  // +0x708
	int GenericBeep = -1;                               // +0x710
	int HealCrateSound = -1;                            // +0x718
	int StopSound = -1;                                 // +0x720
	int GuardSound = -1;                                // +0x724
	int ScatterSound = -1;                              // +0x728
	int DeploySound = -1;                               // +0x72C
	int ShellButtonSlideSound = -1;                     // +0x750
	double TrackedUphill = 1.0;                         // +0x768
	double TrackedDownhill = 1.0;                       // +0x770
	double WheeledUphill = 1.0;                         // +0x778
	double WheeledDownhill = 1.0;                       // +0x780
	double SpotlightSpeed = 0.05;                       // +0x790
	double SpotlightAcceleration = 0.005;               // +0x798
	double SpotlightAngle = 20.0;                       // +0x7A0
	int SpotlightRadius = 175;                          // +0x7A8
	int CameraRange = 2304;                             // +0x7B0
	int ParachuteMaxFallRate = -3;                      // +0x7B8
	int NoParachuteMaxFallRate = -100;                  // +0x7BC
	int BuildingDrop = -1;                              // +0x7C0
	double GDIWallDefense = 6.0;                        // +0xAF8
	double GDIWallDefenseCoefficient = 3.0;             // +0xB00
	double NodBaseDefenseCoefficient = 1.0;             // +0xB08
	double GDIBaseDefenseCoefficient = 1.0;             // +0xB10
	int MaximumBaseDefenseValue = 60;                   // +0xB1C
	int EliteFlashTimer = 100;                          // +0xBE8
	int ChronoReinfDelay = 60;                          // +0xBF0
	int SecretSum = 0;                                  // +0xD54
	int SpyPowerBlackout = 0;                           // +0xD64
	float SpyMoneyStealPercent = 0.5f;                  // +0xD68
	int HarvesterTooFarDistance = 5;                    // +0xD78
	int ChronoHarvTooFarDistance = 50;                  // +0xD7C
	int AIRestrictReplaceTime = 500;                    // +0xDF0
	int ApproachTargetResetMultiplier = 1;              // +0xDF8
	int CampaignMoneyDeltaEasy = 5000;                  // +0xDFC
	int CampaignMoneyDeltaHard = -5000;                 // +0xE00
	int AINavalYardAdjacency = 20;                      // +0xE0C
	int MaximumBuildingPlacementFailures = 5;           // +0xE48
	int AISuperDefenseFrames = 25;                      // +0xEE0
	float PurifierBonus = 0.25f;                        // +0xF3C
	float FallingDamageMultiplier = 1.0f;               // +0xF64
	bool CurrentStrengthDamage = true;                  // +0xF68
	SHPStruct * BOMBCURS_SHP = nullptr;                 // +0xFE0
	SHPStruct * CHRONOSK_SHP = nullptr;                 // +0xFE4
	int PsychicRevealRadius = 3;                        // +0xFEC
	double MyEffectivenessCoefficientDefault = 0.0;     // +0x1040
	double TargetEffectivenessCoefficientDefault = 0.0; // +0x1048
	double TargetSpecialThreatCoefficientDefault = 0.0; // +0x1050
	double TargetStrengthCoefficientDefault = 0.0;      // +0x1058
	double TargetDistanceCoefficientDefault = 0.0;      // +0x1060
	double TurboBoost = 1.5;                            // +0x1098
	double AttackInterval = 3.0;                        // +0x10A0
	double AttackDelay = 5.0;                           // +0x10A8
	double PowerEmergency = 0.75;                       // +0x10B0
	double AirstripRatio = 0.12;                        // +0x10B8
	int AirstripLimit = 5;                              // +0x10C0
	double HelipadRatio = 0.12;                         // +0x10C8
	int HelipadLimit = 5;                               // +0x10D0
	double TeslaRatio = 0.16;                           // +0x10D8
	int TeslaLimit = 10;                                // +0x10E0
	double AARatio = 0.14;                              // +0x10E8
	int AALimit = 10;                                   // +0x10F0
	double DefenseRatio = 0.5;                          // +0x10F8
	int DefenseLimit = 40;                              // +0x1100
	double WarRatio = 0.1;                              // +0x1108
	int WarLimit = 2;                                   // +0x1110
	double BarracksRatio = 0.16;                        // +0x1118
	int BarracksLimit = 2;                              // +0x1120
	int RefineryLimit = 4;                              // +0x1124
	double RefineryRatio = 0.16;                        // +0x1128
	int BaseSizeAdd = 3;                                // +0x1130
	int PowerSurplus = 50;                              // +0x1134
	int InfantryReserve = 2000;                         // +0x1138
	int InfantryBaseMult = 2;                           // +0x113C
	int SoloCrateMoney = 2000;                          // +0x1140
	int TreeStrength = 25;                              // +0x1144
	double AIUseTurbineUpgradeProbability = 1.0;        // +0x13E8
	double BaseBias = 1.0;                              // +0x1420
	double ExpSpread = 0.5;                             // +0x1428
	int SilverCrate = 2;                                // +0x1464  (a Powerup)
	int WoodCrate = 0;                                  // +0x1468  (a Powerup)
	int WaterCrate = 0;                                 // +0x146C  (a Powerup)
	int CrateMinimum = 1;                               // +0x1470
	int CrateMaximum = 255;                             // +0x1474
	double SurvivorRate = 0.5;                          // +0x14F0
	double ReloadRate = 0.05;                           // +0x1508
	double AutocreateTime = 5.0;                        // +0x1510
	double HarvesterDumpRate = 0.016;                   // +0x1528
	int AtomDamage = 1000;                              // +0x1530
	double GrowthRate = 2.0;                            // +0x1638
	double ShroudRate = 4.0;                            // +0x1640
	double FogRate = 0.05;                              // +0x1648
	double IceGrowthRate = 1.0;                         // +0x1650
	double VeinGrowthRate = 1.0;                        // +0x1658
	int IceSolidifyFrameTime = 500;                     // +0x1660
	double TimerWarning = 2.0;                          // +0x1680
	int TiberiumTransmogrify = 0;                       // +0x1688  not stored by the constructor
	double unknown_double_1690 = 14.0;                  // +0x1690
	double unknown_double_1698 = 5.0;                   // +0x1698
	double unknown_double_16A0 = 10.0;                  // +0x16A0
	double SpeakDelay = 2.0;                            // +0x16A8
	double DamageDelay = 1.0;                           // +0x16B0
	int Incoming = 0;                                   // +0x16C0
	int MinDamage = 1;                                  // +0x16C4
	double URepairRate = 0.016;                         // +0x16E8
	double IRepairRate = 0.016;                         // +0x16F0
	double IdleActionFrequency = 0.083;                 // +0x1710
	int CrateRadius = 640;                              // +0x172C
	int HomingScatter = 512;                            // +0x1730
	double C4Delay = 0.03;                              // +0x1750
	int CreditReserve = 1000;                           // +0x1758
	double MovieTime = 0.25;                            // +0x1770
	int TiberiumShortScan = 1536;                       // +0x1778
	int TiberiumLongScan = 8192;                        // +0x177C
	int SlaveMinerSlaveScan = 4096;                     // +0x1784
	int SlaveMinerLongScan = 20480;                     // +0x1788
	int SlaveMinerScanCorrection = 768;                 // +0x178C
	int ForceShieldRadius = 10;                         // +0x17B8
	int ForceShieldDuration = 400;                      // +0x17BC
	int ForceShieldBlackoutDuration = 800;              // +0x17C0
	int ForceShieldPlayFadeSoundTime = 50;              // +0x17C4
	bool MutateExplosion = false;                       // +0x17C8
	// YRpp declares the three extra lights as floats; Read_AudioVisual
	// (0x6691E0) reads and writes them as ints, in thousandths (imul by
	// 1/1000 for the default, _ftol of the value times 1000).
	int ExtraUnitLight = 0;                             // +0x17D4
	int ExtraInfantryLight = 0;                         // +0x17D8
	int ExtraAircraftLight = 0;                         // +0x17DC
	bool CurleyShuffle = false;                         // +0x17E1
	bool BlendedFog = true;                             // +0x17E2
	bool CompEasyBonus = true;                          // +0x17E3
	bool FineDiffControl = false;                       // +0x17E4
	bool TiberiumExplosive = false;                     // +0x17E5
	bool EnemyHealth = true;                            // +0x17E6
	bool NamedCivilians = false;                        // +0x17EA
	bool AllowShroudedSubteranneanMoves = false;        // +0x17EF
	bool ShroudGrow = false;                            // +0x17F0
	bool NodAIBuildsWalls = true;                       // +0x17F1
	bool AIBuildsWalls = true;                          // +0x17F2
	float EngineerCaptureLevel = 1.0f;                  // +0x17F8
	float EngineerCaptureLevel_ = 0.0f;                 // +0x17FC
	int RadApplicationDelay = 0;                        // +0x1808
	double RadLevelFactor = 0.0;                        // +0x1818
	ColorStruct LocalRadarColor{255, 255, 255};         // +0x1860
	int OreTwinkleChance = 50;                          // +0x186C
	int IronCurtainColor = 0;                           // +0x18A8
	int BerserkColor = 0;                               // +0x18AC
	float DirectRockingCoefficient = 1.0f;              // +0x18B4
};
