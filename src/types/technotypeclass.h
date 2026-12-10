#pragma once

#include "runtime/structures.h"
#include "runtime/vectorclass.h"
#include "types/objecttypeclass.h"

class AircraftTypeClass;
class AnimTypeClass;
class BuildingTypeClass;
class ColorScheme;
class HouseClass;
class InfantryTypeClass;
class ParticleSystemTypeClass;
class UnitTypeClass;
class VoxelAnimTypeClass;
class WeaponTypeClass;
struct SHPStruct;

// The 18 veteran/elite abilities ([VeteranAbilities]/[EliteAbilities] in
// rulesmd.ini), one flag each in YRpp's Ability order: FASTER, STRONGER,
// FIREPOWER, SCATTER, ROF, SIGHT, CLOAK, TIBERIUM_PROOF, VEIN_PROOF,
// SELF_HEAL, EXPLODES, RADAR_INVISIBLE, SENSORS, FEARLESS, C4,
// TIBERIUM_HEAL, GUARD_AREA, CRUSHER.
struct AbilitiesStruct
{
	bool Flags[18];
};
static_assert(sizeof(AbilitiesStruct) == 0x12);

// One weapon slot of a type: the weapon and where it fires from, 0x1C bytes
// in the executable (32-bit pointers). Names from YRpp's TechnoTypeClass.h.
struct WeaponStruct
{
	WeaponTypeClass * WeaponType;  // +0x00
	CoordStruct FLH;               // +0x04
	int BarrelLength;              // +0x10
	int BarrelThickness;           // +0x14
	bool TurretLocked;             // +0x18
};

// The recoil timing of a turret or barrel (TurretAnimData/BarrelAnimData):
// YRpp's TurretControl.
struct TurretControl
{
	// (?) The accessors LoadFromINI reads the recoil through (named by
	// behavior): the setters of the three frame counts store at least 1.
	void SetTravel(int value);
	int GetTravel() const;
	void SetCompressFrames(int value);
	int GetCompressFrames() const;
	void SetRecoverFrames(int value);
	int GetRecoverFrames() const;
	void SetHoldFrames(int value);
	int GetHoldFrames() const;

	int Travel;          // +0x00
	int CompressFrames;  // +0x04
	int RecoverFrames;   // +0x08
	int HoldFrames;      // +0x0C
};
static_assert(sizeof(TurretControl) == 0x10);

// The rules of a unit, building, aircraft or infantry type: an
// ObjectTypeClass (0x294 bytes) followed by the weapons, abilities and the
// hundreds of other keys, 0xDF8 bytes in all. Every field is declared, with
// the offsets of YRpp's TechnoTypeClass.h (computed from its member list;
// the constructor's stores agree with every one of them). `Prerequisite`
// is at +0x638 (corrected from an earlier guess). Abstract,
// like the executable's: its WhatAmI slot is pure, the four concrete kinds
// override it. The default constructor is the loading path (see
// AbstractTypeClass()); the INI constructor is 0x710AF0.
class TechnoTypeClass : public ObjectTypeClass
{
public:
	static int const MaxWeapons = 18;

	TechnoTypeClass() = default;

	// The defaults of every key before the INI is read, then the type joins
	// PointerExpiredNotification::NotifyInvalidType and TechnoTypeClass::Array
	// (0xA8EB00). Fields the executable's constructor never writes (they
	// keep whatever the allocation held): WeaponCount, Bunkerable,
	// ImmuneToPsionics, ImmuneToPsionicWeapons, Parasiteable, ImmuneToPoison,
	// ConsideredAircraft, Organic, PaletteFile past its first byte and the
	// word after each TypeList; they are zero here.
	TechnoTypeClass(char const * id, int speedType);

	// A cameo and an alternate cameo of the type's own (CameoAllocated,
	// AltCameoAllocated) are freed; the type leaves
	// PointerExpiredNotification::NotifyInvalidType and Array; the vectors
	// release their storage. The vtable's slot 8 (0x7179A0) is the deleting
	// variant.
	~TechnoTypeClass() override;

	// Every type built by the INI constructor, in creation order: the
	// executable's TechnoTypeClass::Array at 0xA8EB00 (the object is the
	// generated TechnoTypeClass_Array of game/initialvalues).
	static DynamicVectorClass<TechnoTypeClass *> & Array; // 0xA8EB00

	// (?) Every type with a PaletteFile gets its Palette made from it
	// (ColorScheme::GeneratePalette, null when it cannot be had); the
	// others keep theirs. Theater::Init calls it after the theater's
	// palettes. Named by behavior.
	// gamemd 0x717840 TechnoTypeClass::GeneratePalettes() (?)
	static void GeneratePalettes();

	// The vtable at 0x7F4ED8 has 48 slots, 8 after ObjectTypeClass's 40.
	//
	// Slot 33 (+0x84): with a house, Cost times the house's FactoryPlant
	// cost multiplier times its country's cost multiplier for the type
	// (each stored as a float first), truncated; without one, Cost.
	int GetActualCost(HouseClass * house) const override;

	// Slot 28 (+0x70): OwnerFlags; a DoubleOwned type belongs to every
	// house (0x7FFFFFFF) outside the campaign.
	unsigned int GetOwners() const override;

	// Slot 13 (+0x34): AbstractTypeClass's part (ObjectTypeClass adds
	// none), then 103 entries that decide the game in the executable's
	// order: the movement and voxel numbers, the counts of the sound,
	// debris, explosion and prerequisite lists (not the lists), the
	// locomotor's 16 bytes, costs, speeds and the flag bytes. The gap
	// radii go in as chars.
	void ComputeCRC(CRCEngine & crc) const override;

	// Slot 6 (+0x18): ObjectTypeClass's part (whose failure is the
	// answer), then twenty lists, each as its count and 4 bytes per entry
	// (a pointer as its 32-bit id), the write answers not looked at: Dock,
	// DebrisTypes, DebrisAnims, the six voice lists up to VoiceSpecialAttack
	// (written inline), then VoiceDie, VoiceFeedback, MoveSound, DieSound,
	// Explosion, DestroyAnim, DebrisMaximums, Prerequisite,
	// PrerequisiteOverride, DamageParticleSystems and DestroyParticleSystems
	// (through 0x67A520, 0x67A4A0 and 0x717B20). 0.
	long OPENYR_SYSTEM_CALL Save(IStream * stream, int clearDirty) override;

	// Slot 5 (+0x14): eighteen lists emptied (all but the two particle
	// system lists), ObjectTypeClass's part (whose failure is the
	// answer), twelve pointers handed to the swizzle manager; the twenty
	// lists made again and read back in the order Save wrote them (see
	// SavedLists::Reader: no read's answer is looked at); the entries of
	// the pointer lists and the 36 weapons' types to the swizzle manager;
	// Image the shape ImageFile names with ".SHP"; Cameo the one the art
	// INI's Cameo= names in the image's section (in the type's own when
	// that answers XXICON), else XXICON.SHP; AltCameo the one AltCameo=
	// names; PaletteFile from Palette=, and Palette made from it when it
	// is not empty. 0. Not a complete load: the derived types' Load slots
	// run the no-init constructor (ConstructNoInit) after it.
	long OPENYR_SYSTEM_CALL Load(IStream * stream) override;

	// Not game functions: the type's fields at their offsets in the saved
	// image (see AbstractClass::Pack_Image). Unpack_Image takes the values
	// back and the pointers Load swizzles as ids (DeploysInto, the weapons,
	// DeathWeapon ...); the shapes and the palette Load fetches again are
	// left as they are; the lists stay zero in the image.
	void Pack_Image(unsigned char * image) const override;
	void Unpack_Image(unsigned char const * image) override;

	// Slot 7 (+0x1C), IPersistStream: ObjectTypeClass's answer (its
	// failure answered as it is), then for each of the 18 lists Save
	// writes after the image four bytes of count and four per entry (the
	// voice and sound lists, Explosion, DestroyAnim, DebrisTypes,
	// DebrisAnims, Dock, DebrisMaximums and the two particle system
	// lists), added to the low 32 bits only (they wrap; the high half is
	// left as it is). 0.
	long OPENYR_SYSTEM_CALL GetSizeMax(unsigned long long * size) const override;

	// Slot 25 (+0x64): ObjectTypeClass's part first (its failure is the
	// answer), then some 250 keys of the type's section in the rules INI,
	// each with the field as its default: sounds and types by name (an
	// empty value keeps the field), lists of sounds, types and
	// prerequisites, the weapons (Weapon1.. up to WeaponCount for a type
	// with turrets, else Primary, Secondary and their elite twins, unless
	// ClearAllWeapons, which also clears the first two of each), the
	// gattling stages, Speed as a percentage of 256 (at most 255), the
	// recoil data, the abilities and the AI coefficients (a zero field
	// takes [General]'s default). Then HasPrimary, the shape (not for a
	// building type), and the art INI in the section ImageFile names:
	// Palette (a second palette scheme ends the game), the cameos, the
	// fire FLHs and barrels, AlternateFLH0..4 (defaulting to the primary
	// FLH), SecondSpawnOffset; MovementZone (6 makes it subterranean);
	// the voxels (LoadVoxel, or LoadTurretVoxels for a shape type with
	// Turret) and the voxel scales from the main body's first section.
	// True. The argument is a CCINIClass in the executable.
	bool LoadFromINI(INIClass * ini) override;

	// (?) Palette made from PaletteFile when it is not empty (Load does
	// the same in line). Named by behavior.
	void LoadPalette();

	// The no-init constructor's body (YRpp's noinit_t), run in place by
	// the derived types' Load slots after Load: ObjectTypeClass's, then
	// unknown_3C0 and the first bytes of CameoFile and AltCameoFile
	// cleared, the two particle system lists made again (so a loaded type
	// has none: kept quirk), the turret and barrel recoil data 2, 1, 1, 1,
	// and the type put into Array when it is not there.
	void ConstructNoInit();

	// The out-of-line list savers (one TypeList save each in the
	// executable): the count, then 4 bytes per entry.
	static void SaveIntList(IStream * stream, DynamicVectorClass<int> const & list);
	static void SaveAnimList(IStream * stream, DynamicVectorClass<AnimTypeClass *> const & list);
	static void SaveParticleSystemList(IStream * stream, DynamicVectorClass<ParticleSystemTypeClass *> const & list);

	// Slot 40 (+0xA0): every techno type may be sent along waypoints.
	// AircraftTypeClass and BuildingTypeClass override it.
	// gamemd 0x711E80 TechnoTypeClass::CanUseWaypoint() const
	virtual bool CanUseWaypoint() const { return true; }

	// Slot 41 (+0xA4): has a primary weapon and no PreventAttackMove.
	virtual bool CanAttackMove() const;

	// Slot 42 (+0xA8), YRpp's name: whether an object of the type may be
	// put at `cell` for `owner`: never at the zero cell; otherwise each
	// cell of the foundation (slot 36, with the bib) moved to `cell` is
	// asked: a building type's through CellClass::CanThisExistHere, any
	// other's through CellClass::IsClearToMove (SpeedType, nothing
	// ignored, any zone, any level, bridges allowed). Yes when no cell
	// refused; a building type that turns into a tile (ToTile) only needs
	// one cell that agreed. BuildingTypeClass overrides it (0x464AC0) and
	// calls this body for most types.
	virtual bool CanPlaceHere(CellStruct * cell, HouseClass * owner) const;

	// Slot 43 (+0xAC): the Cost key. BuildingTypeClass overrides it
	// (0x45ED50).
	// gamemd 0x711EB0 TechnoTypeClass::GetCost() const
	virtual int GetCost() const { return Cost; }

	// Slot 29 (+0x74): how many pips the type's PipScale shows: Ammo for
	// ammo, 5 for tiberium (3 for an infantry type), Passengers for
	// passengers, 10 for power, the primary weapon's Damage for mind
	// control (the weapon is not checked for null), else 0.
	// BuildingTypeClass overrides it (0x45ECE0).
	int GetPipMax() const override;

	// Slot 34 (+0x88): the frames the type takes to build before the
	// house's modifiers: Cost times [General] BuildSpeed times 0.9,
	// truncated.
	int GetBuildSpeed() const override;

	// Slot 38 (+0x98): the sidebar picture: AltCameo for a Trainable type
	// that has one when the player infiltrated a barracks (infantry types)
	// or a war factory (vehicle types, and building types that undeploy
	// into a vehicle), else Cameo.
	SHPStruct * GetCameo() const override;

	// Slots 44 and 45 (+0xB0, +0xB4): what one repair step costs (the cost
	// spread over Strength / RepairStep steps, times RepairPercent, at
	// least 1) and how much health it gives ([General] RepairStep).
	// InfantryTypeClass overrides both (0x5247A0, 0x524790), UnitTypeClass
	// slot 45 with the same body.
	virtual int GetRepairStepCost() const;
	virtual int GetRepairStep() const;

	// Slot 46 (+0xB8): what selling an object of the type pays `house`:
	// the house's cost (see GetActualCost; Soylent times the country
	// multiplier for a type that has one) times [General] RefundPercent
	// for a human-controlled house. Without a house, the Cost times
	// RefundPercent. `fullPrice` makes the percentage 1.
	virtual int GetRefund(HouseClass * house, bool fullPrice) const;

	// (?) The turret that carries weapon `index`: TurretWeapon[index], not
	// range-checked. Named by behavior.
	int GetTurretWeapon(int index) const;

	// (?) Weapon `weapon` given turret `turret` (a thiscall, `ret 8`):
	// TurretWeapon[weapon] = turret. UnitTypeClass's reader (0x747620)
	// calls it with each [<type>] NormalTurret, RepairTurret and
	// MachineGunTurret pair, whose weapon is -1 by default. Named by
	// behavior.
	void SetTurretWeapon(int turret, int weapon);

	// Slot 47 (+0xBC): FlightLevel, or [General] FlightLevel for a type
	// without one (-1).
	virtual int GetFlightLevel() const;

	// TurretCount > 0: the type's art has per-turret voxels (%sTUR, %sBARL).
	bool HasMultipleTurrets() const;

	// (?) Whether the type's guns fire more than once a turn: a primary
	// weapon that is also the secondary, or a primary or secondary with a
	// Burst above 1; false without a primary. Named by behavior
	// (BuildingClass::Mission_Attack asks a building's first upgrade before
	// firing both of the building's weapons).
	bool FiresRepeatedly() const;

	// &Weapon[index] / &EliteWeapon[index]; the index is not checked.
	WeaponStruct * GetWeapon(int index);
	WeaponStruct * GetEliteWeapon(int index);

	// Entry `index` of the type array of a kind (the object or the type
	// kind: Unit/UnitType, Aircraft/AircraftType, Building/BuildingType,
	// Infantry/InfantryType); null for any other kind. The index is not
	// checked.
	static TechnoTypeClass * GetByTypeAndIndex(AbstractType type, int index);

	// Where the damage smoke particle system sits: DamageSmokeOffset as it
	// is, or, when DamSmkOffScrnRel, its X and Y turned through the
	// tactical view's matrix and the Z recovered as the diagonal of a
	// square with side 10 Z (negated for a non-negative Z), with both
	// horizontal components shifted by -10 Z.
	void GetParticleSysOffset(CoordStruct * result) const;

	// The fields start zeroed, as the loading path and the tests expect.
	// TypeList<T> is declared as its DynamicVectorClass<T> base (0x18 bytes
	// plus one more word, 0x1C in all).
	int WalkRate = 0;                            // +0x294
	int IdleRate = 0;                            // +0x298
	AbilitiesStruct VeteranAbilities{};          // +0x29C
	AbilitiesStruct EliteAbilities{};            // +0x2AE
	double SpecialThreatValue = 0.0;             // +0x2C0
	double MyEffectivenessCoefficient = 0.0;     // +0x2C8
	double TargetEffectivenessCoefficient = 0.0; // +0x2D0
	double TargetSpecialThreatCoefficient = 0.0; // +0x2D8
	double TargetStrengthCoefficient = 0.0;      // +0x2E0
	double TargetDistanceCoefficient = 0.0;      // +0x2E8
	double ThreatAvoidanceCoefficient = 0.0;     // +0x2F0
	int SlowdownDistance = 0;                    // +0x2F8
	double DecelerationFactor = 0.0;             // +0x300
	double AccelerationFactor = 0.0;             // +0x308
	int CloakingSpeed = 0;                       // +0x310  frames per cloak stage
	DynamicVectorClass<VoxelAnimTypeClass *> DebrisTypes; // +0x314  YRpp TypeList
	DynamicVectorClass<int> DebrisMaximums;      // +0x330  YRpp TypeList
	ClassID Locomotor{};                         // +0x34C  the locomotor class id; the constructor stores the Drive locomotor's (?)
	double VoxelScaleX = 0.0;                    // +0x360
	double VoxelScaleY = 0.0;                    // +0x368
	double Weight = 0.0;                         // +0x370
	double PhysicalSize = 0.0;                   // +0x378
	double Size = 0.0;                           // +0x380
	double SizeLimit = 0.0;                      // +0x388
	bool HoverAttack = false;                    // +0x390
	int VHPScan = 0;                             // +0x394
	int unknown_int_398 = 0;                     // +0x398
	double RollAngle = 0.0;                      // +0x3A0
	double PitchSpeed = 0.0;                     // +0x3A8
	double PitchAngle = 0.0;                     // +0x3B0
	int BuildLimit = 0;                          // +0x3B8  0x7FFFFFFF for none
	int Category = 0;                            // +0x3BC  YRpp Category
	unsigned int unknown_3C0 = 0;                // +0x3C0
	double DeployTime = 0.0;                     // +0x3C8
	int FireAngle = 0;                           // +0x3D0
	int PipScale = 0;                            // +0x3D4  YRpp PipScale
	bool PipsDrawForAll = false;                 // +0x3D8
	int LeptonMindControlOffset = 0;             // +0x3DC
	int PixelSelectionBracketDelta = 0;          // +0x3E0
	int PipWrap = 0;                             // +0x3E4  ammo pips per row; StartReloading counts reload units in it
	DynamicVectorClass<BuildingTypeClass *> Dock; // +0x3E8  YRpp TypeList; the buildings the type docks at
	BuildingTypeClass * DeploysInto = nullptr;   // +0x404
	UnitTypeClass * UndeploysInto = nullptr;     // +0x408  the vehicle a building unpacks into
	UnitTypeClass * PowersUnit = nullptr;        // +0x40C
	bool PoweredUnit = false;                    // +0x410
	DynamicVectorClass<int> VoiceSelect;         // +0x414  YRpp TypeList
	DynamicVectorClass<int> VoiceSelectEnslaved; // +0x430  YRpp TypeList
	DynamicVectorClass<int> VoiceSelectDeactivated; // +0x44C  YRpp TypeList
	DynamicVectorClass<int> VoiceMove;           // +0x468  YRpp TypeList
	DynamicVectorClass<int> VoiceAttack;         // +0x484  YRpp TypeList
	DynamicVectorClass<int> VoiceSpecialAttack;  // +0x4A0  YRpp TypeList
	DynamicVectorClass<int> VoiceDie;            // +0x4BC  YRpp TypeList
	DynamicVectorClass<int> VoiceFeedback;       // +0x4D8  YRpp TypeList
	DynamicVectorClass<int> MoveSound;           // +0x4F4  YRpp TypeList
	DynamicVectorClass<int> DieSound;            // +0x510  YRpp TypeList
	int AuxSound1 = 0;                           // +0x52C
	int AuxSound2 = 0;                           // +0x530
	int CreateSound = 0;                         // +0x534
	int DamageSound = 0;                         // +0x538
	int ImpactWaterSound = 0;                    // +0x53C
	int ImpactLandSound = 0;                     // +0x540
	int CrashingSound = 0;                       // +0x544
	int SinkingSound = 0;                        // +0x548
	int VoiceFalling = 0;                        // +0x54C
	int VoiceCrashing = 0;                       // +0x550
	int VoiceSinking = 0;                        // +0x554
	int VoiceEnter = 0;                          // +0x558
	int VoiceCapture = 0;                        // +0x55C
	int TurretRotateSound = 0;                   // +0x560
	int EnterTransportSound = 0;                 // +0x564
	int LeaveTransportSound = 0;                 // +0x568
	int DeploySound = 0;                         // +0x56C
	int UndeploySound = 0;                       // +0x570
	int ChronoInSound = 0;                       // +0x574
	int ChronoOutSound = 0;                      // +0x578
	int VoiceHarvest = 0;                        // +0x57C
	int VoicePrimaryWeaponAttack = 0;            // +0x580
	int VoicePrimaryEliteWeaponAttack = 0;       // +0x584
	int VoiceSecondaryWeaponAttack = 0;          // +0x588
	int VoiceSecondaryEliteWeaponAttack = 0;     // +0x58C
	int VoiceDeploy = 0;                         // +0x590
	int VoiceUndeploy = 0;                       // +0x594
	int EnterGrinderSound = 0;                   // +0x598
	int LeaveGrinderSound = 0;                   // +0x59C
	int EnterBioReactorSound = 0;                // +0x5A0
	int LeaveBioReactorSound = 0;                // +0x5A4
	int ActivateSound = 0;                       // +0x5A8
	int DeactivateSound = 0;                     // +0x5AC
	int MindClearedSound = 0;                    // +0x5B0
	int MovementZone = 0;                        // +0x5B4  YRpp MovementZone
	int GuardRange = 0;                          // +0x5B8
	int MaxDebris = 0;                           // +0x5BC
	int MinDebris = 0;                           // +0x5C0
	DynamicVectorClass<AnimTypeClass *> DebrisAnims; // +0x5C4  YRpp TypeList
	int Passengers = 0;                          // +0x5E0
	bool OpenTopped = false;                     // +0x5E4
	int Sight = 0;                               // +0x5E8
	bool ResourceGatherer = false;               // +0x5EC
	bool ResourceDestination = false;            // +0x5ED
	bool RevealToAll = false;                    // +0x5EE
	bool Drainable = false;                      // +0x5EF
	int SensorsSight = 0;                        // +0x5F0
	int DetectDisguiseRange = 0;                 // +0x5F4
	int BombSight = 0;                           // +0x5F8
	int LeadershipRating = 0;                    // +0x5FC
	int NavalTargeting = 0;                      // +0x600  YRpp NavalTargetingType
	int LandTargeting = 0;                       // +0x604  YRpp LandTargetingType
	float BuildTimeMultiplier = 0.0f;            // +0x608
	int MindControlRingOffset = 0;               // +0x60C
	int Cost = 0;                                // +0x610
	int Soylent = 0;                             // +0x614
	int FlightLevel = 0;                         // +0x618
	int AirstrikeTeam = 0;                       // +0x61C
	int EliteAirstrikeTeam = 0;                  // +0x620
	AircraftTypeClass * AirstrikeTeamType = nullptr; // +0x624
	AircraftTypeClass * EliteAirstrikeTeamType = nullptr; // +0x628
	int AirstrikeRechargeTime = 0;               // +0x62C
	int EliteAirstrikeRechargeTime = 0;          // +0x630
	int TechLevel = 0;                           // +0x634  0xFF from the constructor
	DynamicVectorClass<int> Prerequisite;        // +0x638  YRpp TypeList; building type indices; HouseClass::AllPrerequisitesAvailable reads Items at +0x63C; the offset was corrected to +0x638
	DynamicVectorClass<int> PrerequisiteOverride; // +0x654  YRpp TypeList
	int ThreatPosed = 0;                         // +0x670
	int Points = 0;                              // +0x674
	int Speed = 0;                               // +0x678
	int SpeedType = 0;                           // +0x67C  YRpp SpeedType; 3 is Amphibious; the constructor's second parameter
	int InitialAmmo = 0;                         // +0x680
	int Ammo = 0;                                // +0x684
	int IFVMode = 0;                             // +0x688
	int AirRangeBonus = 0;                       // +0x68C
	bool BerserkFriendly = false;                // +0x690
	bool SprayAttack = false;                    // +0x691
	bool Pushy = false;                          // +0x692
	bool Natural = false;                        // +0x693
	bool Unnatural = false;                      // +0x694
	bool CloseRange = false;                     // +0x695
	int Reload = 0;                              // +0x698  frames
	int EmptyReload = 0;                         // +0x69C  frames; -1 for none
	int ReloadIncrement = 0;                     // +0x6A0
	int RadialFireSegments = 0;                  // +0x6A4
	int DeployFireWeapon = 0;                    // +0x6A8
	bool DeployFire = false;                     // +0x6AC
	bool DeployToLand = false;                   // +0x6AD
	bool MobileFire = false;                     // +0x6AE
	bool OpportunityFire = false;                // +0x6AF
	bool DistributedFire = false;                // +0x6B0
	bool DamageReducesReadiness = false;         // +0x6B1
	// YRpp declares an int; the executable reads it as a float
	// (TechnoClass::ReceiveDamage, flds).
	float ReadinessReductionMultiplier = 0.0f;   // +0x6B4
	UnitTypeClass * UnloadingClass = nullptr;    // +0x6B8
	AnimTypeClass * DeployingAnim = nullptr;     // +0x6BC
	bool AttackFriendlies = false;               // +0x6C0
	bool AttackCursorOnFriendlies = false;       // +0x6C1
	int UndeployDelay = 0;                       // +0x6C4
	bool PreventAttackMove = false;              // +0x6C8
	unsigned int OwnerFlags = 0;                 // +0x6CC
	int AIBasePlanningSide = 0;                  // +0x6D0
	bool StupidHunt = false;                     // +0x6D4
	bool AllowedToStartInMultiplayer = false;    // +0x6D5
	char CameoFile[0x19] = {};                   // +0x6D6
	SHPStruct * Cameo = nullptr;                 // +0x6F0
	bool CameoAllocated = false;                 // +0x6F4
	char AltCameoFile[0x19] = {};                // +0x6F5
	SHPStruct * AltCameo = nullptr;              // +0x710
	bool AltCameoAllocated = false;              // +0x714
	int RotCount = 0;                            // +0x718
	int ROT = 0;                                 // +0x71C
	int TurretOffset = 0;                        // +0x720
	bool CanBeHidden = false;                    // +0x724
	int Points2 = 0;                             // +0x728
	DynamicVectorClass<AnimTypeClass *> Explosion; // +0x72C  YRpp TypeList
	DynamicVectorClass<AnimTypeClass *> DestroyAnim; // +0x748  YRpp TypeList
	ParticleSystemTypeClass * NaturalParticleSystem = nullptr; // +0x764
	CoordStruct NaturalParticleSystemLocation{}; // +0x768
	ParticleSystemTypeClass * RefinerySmokeParticleSystem = nullptr; // +0x774
	DynamicVectorClass<ParticleSystemTypeClass *> DamageParticleSystems; // +0x778  YRpp TypeList
	DynamicVectorClass<ParticleSystemTypeClass *> DestroyParticleSystems; // +0x794  YRpp TypeList
	CoordStruct DamageSmokeOffset{};             // +0x7B0
	bool DamSmkOffScrnRel = false;               // +0x7BC  the offset is screen-relative (rotated with the view)
	CoordStruct DestroySmokeOffset{};            // +0x7C0
	CoordStruct RefinerySmokeOffsetOne{};        // +0x7CC
	CoordStruct RefinerySmokeOffsetTwo{};        // +0x7D8
	CoordStruct RefinerySmokeOffsetThree{};      // +0x7E4
	CoordStruct RefinerySmokeOffsetFour{};       // +0x7F0
	int ShadowIndex = 0;                         // +0x7FC
	int Storage = 0;                             // +0x800
	bool TurretNotExportedOnGround = false;      // +0x804
	bool Gunner = false;                         // +0x805  the first passenger mans the weapon
	bool HasTurretTooltips = false;              // +0x806
	int TurretCount = 0;                         // +0x808
	int WeaponCount = 0;                         // +0x80C  not set by the constructor
	bool IsChargeTurret = false;                 // +0x810
	int TurretWeapon[MaxWeapons] = {};           // +0x814
	CoordStruct AlternativeFLH[5] = {};          // +0x85C
	WeaponStruct Weapon[MaxWeapons] = {};        // +0x898
	bool ClearAllWeapons = false;                // +0xA90
	WeaponStruct EliteWeapon[MaxWeapons] = {};   // +0xA94
	bool TypeImmune = false;                     // +0xC8C
	bool MoveToShroud = false;                   // +0xC8D
	bool Trainable = false;                      // +0xC8E
	bool DamageSparks = false;                   // +0xC8F
	bool TargetLaser = false;                    // +0xC90
	bool ImmuneToVeins = false;                  // +0xC91
	bool TiberiumHeal = false;                   // +0xC92
	bool CloakStop = false;                      // +0xC93
	bool IsTrain = false;                        // +0xC94
	bool IsDropship = false;                     // +0xC95
	bool ToProtect = false;                      // +0xC96
	bool Disableable = false;                    // +0xC97
	bool Unbuildable = false;                    // +0xC98
	bool DoubleOwned = false;                    // +0xC99
	bool Invisible = false;                      // +0xC9A
	bool RadarVisible = false;                   // +0xC9B
	bool HasPrimary = false;                     // +0xC9C
	bool Sensors = false;                        // +0xC9D
	bool Nominal = false;                        // +0xC9E
	bool DontScore = false;                      // +0xC9F
	bool DamageSelf = false;                     // +0xCA0
	bool Turret = false;                         // +0xCA1
	bool TurretRecoil = false;                   // +0xCA2
	TurretControl TurretAnimData{};              // +0xCA4
	bool unknown_bool_CB4 = false;               // +0xCB4
	TurretControl BarrelAnimData{};              // +0xCB8
	bool unknown_bool_CC8 = false;               // +0xCC8
	bool Repairable = false;                     // +0xCCC
	bool Crewed = false;                         // +0xCCD
	bool Naval = false;                          // +0xCCE
	bool Remapable = false;                      // +0xCCF
	bool Cloakable = false;                      // +0xCD0
	bool GapGenerator = false;                   // +0xCD1
	char GapRadiusInCells = 0;                   // +0xCD2
	char SuperGapRadiusInCells = 0;              // +0xCD3
	bool Teleporter = false;                     // +0xCD4
	bool IsGattling = false;                     // +0xCD5
	int WeaponStages = 0;                        // +0xCD8
	int WeaponStage[6] = {};                     // +0xCDC
	int EliteStage[6] = {};                      // +0xCF4
	int RateUp = 0;                              // +0xD0C
	int RateDown = 0;                            // +0xD10
	bool SelfHealing = false;                    // +0xD14
	bool Explodes = false;                       // +0xD15
	WeaponTypeClass * DeathWeapon = nullptr;     // +0xD18
	float DeathWeaponDamageModifier = 0.0f;      // +0xD1C
	bool NoAutoFire = false;                     // +0xD20
	bool TurretSpins = false;                    // +0xD21
	bool TiltCrashJumpjet = false;               // +0xD22
	bool Normalized = false;                     // +0xD23
	bool ManualReload = false;                   // +0xD24
	bool VisibleLoad = false;                    // +0xD25
	bool LightningRod = false;                   // +0xD26
	bool HunterSeeker = false;                   // +0xD27
	bool Crusher = false;                        // +0xD28
	bool OmniCrusher = false;                    // +0xD29  crushes anything that is not OmniCrushResistant
	bool OmniCrushResistant = false;             // +0xD2A
	bool TiltsWhenCrushes = false;               // +0xD2B
	bool IsSubterranean = false;                 // +0xD2C
	bool AutoCrush = false;                      // +0xD2D
	bool Bunkerable = false;                     // +0xD2E  not set by the constructor
	bool CanDisguise = false;                    // +0xD2F
	bool PermaDisguise = false;                  // +0xD30
	bool DetectDisguise = false;                 // +0xD31
	bool DisguiseWhenStill = false;              // +0xD32
	bool CanApproachTarget = false;              // +0xD33
	bool CanRecalcApproachTarget = false;        // +0xD34
	bool ImmuneToPsionics = false;               // +0xD35  not set by the constructor
	bool ImmuneToPsionicWeapons = false;         // +0xD36  not set by the constructor
	bool ImmuneToRadiation = false;              // +0xD37
	bool Parasiteable = false;                   // +0xD38  not set by the constructor
	bool DefaultToGuardArea = false;             // +0xD39
	bool Warpable = false;                       // +0xD3A  a temporal weapon may erase it
	bool ImmuneToPoison = false;                 // +0xD3B  not set by the constructor
	bool ReselectIfLimboed = false;              // +0xD3C
	bool RejoinTeamIfLimboed = false;            // +0xD3D
	bool Slaved = false;                         // +0xD3E
	InfantryTypeClass * Enslaves = nullptr;      // +0xD40
	int SlavesNumber = 0;                        // +0xD44
	int SlaveRegenRate = 0;                      // +0xD48
	int SlaveReloadRate = 0;                     // +0xD4C
	int OpenTransportWeapon = 0;                 // +0xD50
	bool Spawned = false;                        // +0xD54
	AircraftTypeClass * Spawns = nullptr;        // +0xD58
	int SpawnsNumber = 0;                        // +0xD5C
	int SpawnRegenRate = 0;                      // +0xD60
	int SpawnReloadRate = 0;                     // +0xD64
	bool MissileSpawn = false;                   // +0xD68  the spawned aircraft are missiles
	bool Underwater = false;                     // +0xD69
	bool BalloonHover = false;                   // +0xD6A
	int SuppressionThreshold = 0;                // +0xD6C
	int JumpjetTurnRate = 0;                     // +0xD70
	int JumpjetSpeed = 0;                        // +0xD74
	float JumpjetClimb = 0.0f;                   // +0xD78
	float JumpjetCrash = 0.0f;                   // +0xD7C
	int JumpjetHeight = 0;                       // +0xD80
	float JumpjetAccel = 0.0f;                   // +0xD84
	float JumpjetWobbles = 0.0f;                 // +0xD88
	bool JumpjetNoWobbles = false;               // +0xD8C
	int JumpjetDeviation = 0;                    // +0xD90
	bool JumpJet = false;                        // +0xD94
	bool Crashable = false;                      // +0xD95
	bool ConsideredAircraft = false;             // +0xD96  not set by the constructor
	bool Organic = false;                        // +0xD97  not set by the constructor
	bool NoShadow = false;                       // +0xD98
	bool CanPassiveAquire = false;               // +0xD99
	bool CanRetaliate = false;                   // +0xD9A
	bool RequiresStolenThirdTech = false;        // +0xD9B
	bool RequiresStolenSovietTech = false;       // +0xD9C
	bool RequiresStolenAlliedTech = false;       // +0xD9D
	unsigned int RequiredHouses = 0;             // +0xDA0
	unsigned int ForbiddenHouses = 0;            // +0xDA4
	unsigned int SecretHouses = 0;               // +0xDA8
	bool UseBuffer = false;                      // +0xDAC
	CoordStruct SecondSpawnOffset{};             // +0xDB0
	bool IsSelectableCombatant = false;          // +0xDBC
	bool Accelerates = false;                    // +0xDBD
	bool DisableVoxelCache = false;              // +0xDBE
	bool DisableShadowCache = false;             // +0xDBF
	int ZFudgeCliff = 0;                         // +0xDC0
	int ZFudgeColumn = 0;                        // +0xDC4
	int ZFudgeTunnel = 0;                        // +0xDC8
	int ZFudgeBridge = 0;                        // +0xDCC
	char PaletteFile[0x20] = {};                 // +0xDD0  the constructor clears the first byte only
	DynamicVectorClass<ColorScheme *> * Palette = nullptr; // +0xDF0
};
