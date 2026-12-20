#include "library/beta4.h"
#include "library/delta2.h"
#include "library/delta4.h"
#include "library/delta6.h"
#include "library/gamma11.h"
#include "types/technotypeclass.h"
#include "saveload/classids.h"

#include "game/initialvalues.h"
#include "library/gamma10.h"
#include "library/library.h"
#include "object/pointerexpirednotification.h"

#include <cstring>

// 0xA8EB00: the generated global is the object.
DynamicVectorClass<TechnoTypeClass *> & TechnoTypeClass::Array = InitialValues::TechnoTypeClass_Array;

// gamemd 0x710AF0 TechnoTypeClass::TechnoTypeClass(const char*, SpeedType)
TechnoTypeClass::TechnoTypeClass(char const * id, int speedType)
	: ObjectTypeClass(id)
{
	// Every store of the original, in its order. Each TypeList member is
	// built by the VectorClass constructor (no storage), then its Count is
	// zeroed and its CapacityIncrement set to 10; the 0x18 bytes copied
	// into each cameo name come from the empty string at 0x889F64 (the
	// pseudocode's "unreachable blocks" are the null-source branch of that
	// inlined copy).
	WalkRate = 1;
	IdleRate = 0;
	VeteranAbilities = AbilitiesStruct{};
	EliteAbilities = AbilitiesStruct{};
	SpecialThreatValue = 0.0;
	MyEffectivenessCoefficient = 0.0;
	TargetEffectivenessCoefficient = 0.0;
	TargetSpecialThreatCoefficient = 0.0;
	TargetStrengthCoefficient = 0.0;
	TargetDistanceCoefficient = 0.0;
	ThreatAvoidanceCoefficient = 0.0;
	SlowdownDistance = 500;
	DecelerationFactor = 0.002; // 0x3F60624DD2F1A9FC
	AccelerationFactor = 0.03; // 0x3F9EB851EB851EB8
	CloakingSpeed = 7;
	DebrisTypes.Count = 0;
	DebrisTypes.CapacityIncrement = 10;
	DebrisMaximums.Count = 0;
	DebrisMaximums.CapacityIncrement = 10;
	// {4A582747-9839-11D1-B709-00A024DDAFD1}, stored as the four dwords
	// 0x4A582747, 0x11D19839, 0xA00009B7, 0xD1AFDD24: the class id YRpp's
	// TeleportLocomotionClass.h gives for the Teleport locomotor.
	Locomotor = ClassIds::TeleportLocomotion;
	VoxelScaleX = 0.0;
	VoxelScaleY = 0.0;
	Weight = 1.0;
	PhysicalSize = 2.0;
	Size = 1.0;
	SizeLimit = 0.0;
	HoverAttack = false;
	VHPScan = 0;
	unknown_int_398 = 15;
	RollAngle = 0.5235987755982988; // 0x3FE0C152382D7365, pi / 6
	PitchSpeed = 0.25;
	PitchAngle = 0.3490658503988659; // 0x3FD657184AE74487, pi / 9
	BuildLimit = 0x7FFFFFFF;
	Category = -1;
	unknown_3C0 = 0;
	DeployTime = 0.0;
	FireAngle = 8;
	PipScale = 0;
	PipsDrawForAll = false;
	LeptonMindControlOffset = 0x46;
	PixelSelectionBracketDelta = 0;
	PipWrap = 0;
	Dock.Count = 0;
	Dock.CapacityIncrement = 10;
	DeploysInto = nullptr;
	UndeploysInto = nullptr;
	PowersUnit = nullptr;
	PoweredUnit = false;
	VoiceSelect.Count = 0;
	VoiceSelect.CapacityIncrement = 10;
	VoiceSelectEnslaved.Count = 0;
	VoiceSelectEnslaved.CapacityIncrement = 10;
	VoiceSelectDeactivated.Count = 0;
	VoiceSelectDeactivated.CapacityIncrement = 10;
	VoiceMove.Count = 0;
	VoiceMove.CapacityIncrement = 10;
	VoiceAttack.Count = 0;
	VoiceAttack.CapacityIncrement = 10;
	VoiceSpecialAttack.Count = 0;
	VoiceSpecialAttack.CapacityIncrement = 10;
	VoiceDie.Count = 0;
	VoiceDie.CapacityIncrement = 10;
	VoiceFeedback.Count = 0;
	VoiceFeedback.CapacityIncrement = 10;
	MoveSound.Count = 0;
	MoveSound.CapacityIncrement = 10;
	DieSound.Count = 0;
	DieSound.CapacityIncrement = 10;
	AuxSound1 = -1;
	AuxSound2 = -1;
	CreateSound = -1;
	DamageSound = -1;
	ImpactWaterSound = -1;
	ImpactLandSound = -1;
	CrashingSound = -1;
	SinkingSound = -1;
	VoiceFalling = -1;
	VoiceCrashing = -1;
	VoiceSinking = -1;
	VoiceEnter = -1;
	VoiceCapture = -1;
	TurretRotateSound = -1;
	EnterTransportSound = -1;
	LeaveTransportSound = -1;
	DeploySound = -1;
	UndeploySound = -1;
	ChronoInSound = -1;
	ChronoOutSound = -1;
	VoiceHarvest = -1;
	VoicePrimaryWeaponAttack = -1;
	VoicePrimaryEliteWeaponAttack = -1;
	VoiceSecondaryWeaponAttack = -1;
	VoiceSecondaryEliteWeaponAttack = -1;
	VoiceDeploy = -1;
	VoiceUndeploy = -1;
	EnterGrinderSound = -1;
	LeaveGrinderSound = -1;
	EnterBioReactorSound = -1;
	LeaveBioReactorSound = -1;
	ActivateSound = -1;
	DeactivateSound = -1;
	MindClearedSound = -1;
	MovementZone = 0;
	GuardRange = 0;
	MaxDebris = 0;
	MinDebris = 0;
	DebrisAnims.Count = 0;
	DebrisAnims.CapacityIncrement = 10;
	Passengers = 0;
	OpenTopped = false;
	Sight = 0;
	ResourceGatherer = false;
	ResourceDestination = false;
	RevealToAll = false;
	Drainable = false;
	SensorsSight = 0;
	DetectDisguiseRange = 0;
	BombSight = 0;
	LeadershipRating = 5;
	NavalTargeting = 0;
	LandTargeting = 0;
	BuildTimeMultiplier = 1.0f;
	MindControlRingOffset = 0x8C;
	Cost = 0;
	Soylent = 0;
	FlightLevel = -1;
	AirstrikeTeam = 0;
	EliteAirstrikeTeam = 0;
	AirstrikeTeamType = nullptr;
	EliteAirstrikeTeamType = nullptr;
	AirstrikeRechargeTime = 0;
	EliteAirstrikeRechargeTime = 0;
	TechLevel = 0xFF;
	Prerequisite.Count = 0;
	Prerequisite.CapacityIncrement = 10;
	PrerequisiteOverride.Count = 0;
	PrerequisiteOverride.CapacityIncrement = 10;
	ThreatPosed = 0;
	Points = 0;
	Speed = 0;
	SpeedType = speedType;
	InitialAmmo = -1;
	Ammo = -1;
	IFVMode = 0;
	AirRangeBonus = 0;
	BerserkFriendly = false;
	SprayAttack = false;
	Pushy = false;
	Natural = false;
	Unnatural = false;
	CloseRange = false;
	Reload = 0;
	EmptyReload = -1;
	ReloadIncrement = 0;
	RadialFireSegments = 0;
	DeployFireWeapon = 1;
	DeployFire = false;
	DeployToLand = false;
	MobileFire = true;
	OpportunityFire = false;
	DistributedFire = false;
	DamageReducesReadiness = false;
	ReadinessReductionMultiplier = 0;
	UnloadingClass = nullptr;
	DeployingAnim = nullptr;
	AttackFriendlies = false;
	AttackCursorOnFriendlies = false;
	UndeployDelay = -1;
	PreventAttackMove = false;
	OwnerFlags = 0;
	AIBasePlanningSide = -1;
	StupidHunt = false;
	AllowedToStartInMultiplayer = true;
	std::strncpy(CameoFile, "", 0x18);
	CameoFile[0x18] = '\0';
	Cameo = nullptr;
	CameoAllocated = false;
	std::strncpy(AltCameoFile, "", 0x18);
	AltCameoFile[0x18] = '\0';
	AltCameo = nullptr;
	AltCameoAllocated = false;
	RotCount = 0;
	ROT = 0;
	TurretOffset = 0;
	CanBeHidden = true;
	Points2 = 0;
	Explosion.Count = 0;
	Explosion.CapacityIncrement = 10;
	DestroyAnim.Count = 0;
	DestroyAnim.CapacityIncrement = 10;
	NaturalParticleSystem = nullptr;
	NaturalParticleSystemLocation = CoordStruct{0, 0, 0};
	RefinerySmokeParticleSystem = nullptr;
	DamageParticleSystems.Count = 0;
	DamageParticleSystems.CapacityIncrement = 10;
	DestroyParticleSystems.Count = 0;
	DestroyParticleSystems.CapacityIncrement = 10;
	DamageSmokeOffset = CoordStruct{0, 0, 0};
	DamSmkOffScrnRel = false;
	DestroySmokeOffset = CoordStruct{0, 0, 0};
	RefinerySmokeOffsetOne = CoordStruct{0, 0, 0};
	RefinerySmokeOffsetTwo = CoordStruct{0, 0, 0};
	RefinerySmokeOffsetThree = CoordStruct{0, 0, 0};
	RefinerySmokeOffsetFour = CoordStruct{0, 0, 0};
	ShadowIndex = 0;
	Storage = 0;
	TurretNotExportedOnGround = false;
	Gunner = false;
	HasTurretTooltips = false;
	TurretCount = 0;
	IsChargeTurret = false;
	ClearAllWeapons = false;
	TypeImmune = false;
	MoveToShroud = true;
	Trainable = true;
	DamageSparks = false;
	TargetLaser = false;
	ImmuneToVeins = false;
	TiberiumHeal = false;
	CloakStop = false;
	IsTrain = false;
	IsDropship = false;
	ToProtect = false;
	Disableable = true;
	Unbuildable = false;
	DoubleOwned = false;
	Invisible = false;
	RadarVisible = false;
	HasPrimary = false;
	Sensors = false;
	Nominal = false;
	DontScore = false;
	DamageSelf = false;
	Turret = false;
	TurretRecoil = false;
	TurretAnimData = TurretControl{2, 1, 1, 1, false};
	BarrelAnimData = TurretControl{2, 1, 1, 1, false};
	Repairable = true;
	Crewed = false;
	Naval = false;
	Remapable = false;
	Cloakable = false;
	GapGenerator = false;
	GapRadiusInCells = 0;
	SuperGapRadiusInCells = 0;
	Teleporter = false;
	IsGattling = false;
	WeaponStages = 0;
	RateUp = 0;
	RateDown = 0;
	SelfHealing = false;
	Explodes = false;
	DeathWeapon = nullptr;
	DeathWeaponDamageModifier = 1.0f;
	NoAutoFire = false;
	TurretSpins = false;
	TiltCrashJumpjet = false;
	Normalized = false;
	ManualReload = false;
	VisibleLoad = false;
	LightningRod = false;
	HunterSeeker = false;
	Crusher = false;
	OmniCrusher = false;
	OmniCrushResistant = false;
	TiltsWhenCrushes = true;
	IsSubterranean = false;
	AutoCrush = false;
	CanDisguise = false;
	PermaDisguise = false;
	DetectDisguise = false;
	DisguiseWhenStill = false;
	CanApproachTarget = true;
	CanRecalcApproachTarget = true;
	ImmuneToRadiation = false;
	DefaultToGuardArea = false;
	Warpable = true;
	ReselectIfLimboed = false;
	RejoinTeamIfLimboed = false;
	Slaved = false;
	Enslaves = nullptr;
	SlavesNumber = 0;
	SlaveRegenRate = 0;
	SlaveReloadRate = 0;
	OpenTransportWeapon = -1;
	Spawned = false;
	Spawns = nullptr;
	SpawnsNumber = 0;
	SpawnRegenRate = 0;
	SpawnReloadRate = 0;
	MissileSpawn = false;
	Underwater = false;
	BalloonHover = false;
	SuppressionThreshold = 0;
	JumpjetTurnRate = 4;
	JumpjetSpeed = 14;
	JumpjetClimb = 5.0f;
	JumpjetCrash = 5.0f;
	JumpjetHeight = 500;
	JumpjetAccel = 2.0f;
	JumpjetWobbles = 0.15f; // 0x3E19999A
	JumpjetNoWobbles = false;
	JumpjetDeviation = 40;
	JumpJet = false;
	Crashable = false;
	NoShadow = false;
	CanPassiveAquire = true;
	CanRetaliate = true;
	RequiresStolenThirdTech = false;
	RequiresStolenSovietTech = false;
	RequiresStolenAlliedTech = false;
	RequiredHouses = 0xFFFFFFFF;
	ForbiddenHouses = 0xFFFFFFFF;
	SecretHouses = 0xFFFFFFFF;
	UseBuffer = false;
	IsSelectableCombatant = false;
	Accelerates = true;
	DisableVoxelCache = false;
	DisableShadowCache = false;
	ZFudgeCliff = 10;
	ZFudgeColumn = 5;
	ZFudgeTunnel = 10;
	ZFudgeBridge = 0;
	Palette = nullptr;
	PaletteFile[0] = '\0';
	SecondSpawnOffset = CoordStruct{0, 0, 0};

	// The four vtable pointers are stored here in the original.
	IsLogic = true;
	// Through the vtable (slot 3, +0x0C) in the original.
	DebrisTypes.Clear();
	DebrisAnims.Clear();
	DebrisMaximums.Clear();
	Dock.Clear();
	for (WeaponStruct & weapon : Weapon) {
		weapon = WeaponStruct{};
	}
	for (WeaponStruct & weapon : EliteWeapon) {
		weapon = WeaponStruct{};
	}
	for (CoordStruct & flh : AlternativeFLH) {
		flh = CoordStruct{0, 0, 0};
	}
	for (int i = 0; i < 6; ++i) {
		WeaponStage[i] = 0;
		EliteStage[i] = 0;
	}
	for (int & turretWeapon : TurretWeapon) {
		turretWeapon = -1;
	}

	// DynamicVectorClass::AddItem, inlined twice in the original: the type
	// joins the invalid-type notification list (0xB0F670), then the array
	// of all techno types (0xA8EB00).
	PointerExpiredNotification::NotifyInvalidType.Array.AddItem(this);
	Array.AddItem(this);
}

// The removal the destructor uses on Array: the instantiation the
// executable holds for the techno types.
// gamemd 0x717DB0 DynamicVectorClass<TechnoTypeClass *>::RemoveItem(int)
template bool DynamicVectorClass<TechnoTypeClass *>::RemoveItem(int);

// The destructor and, in the vtable (slot 8), its deleting variant
// (destructor, then the block when bit 0 of the argument is set).
// gamemd 0x711AE0 TechnoTypeClass::~TechnoTypeClass()
// gamemd 0x7179A0 TechnoTypeClass::~TechnoTypeClass() (deleting)
TechnoTypeClass::~TechnoTypeClass()
{
	if (CameoAllocated && Cameo != nullptr) {
		::operator delete(Cameo);
		Cameo = nullptr;
		CameoAllocated = false;
	}
	if (AltCameoAllocated && AltCameo != nullptr) {
		::operator delete(AltCameo);
		AltCameo = nullptr;
		AltCameoAllocated = false;
	}
	// Both removals search first (slot 4) and remove what was found.
	DynamicVectorClass<AbstractClass *> & listeners = PointerExpiredNotification::NotifyInvalidType.Array;
	AbstractClass * const asAbstract = this;
	int index = listeners.FindItemIndex(asAbstract);
	if (index != -1) {
		listeners.RemoveItem(index); // 0x45ADD0
	}
	TechnoTypeClass * const self = this;
	index = Array.FindItemIndex(self);
	if (index != -1) {
		Array.RemoveItem(index); // 0x717DB0
	}
	// The member vectors' destructors follow (inlined in the original),
	// then ObjectTypeClass::~ObjectTypeClass (0x5F7400).
}

// gamemd 0x717880 TechnoTypeClass::HasMultipleTurrets() const
bool TechnoTypeClass::HasMultipleTurrets() const
{
	return TurretCount > 0;
}

// gamemd 0x7177C0 TechnoTypeClass::GetWeapon(int index)
WeaponStruct * TechnoTypeClass::GetWeapon(int index)
{
	if constexpr (Library::Points) {
		// LIBRARY Gamma10 (Ares 0.E): a weapon past the 18 from the
		// library's table.
		if (index >= MaxWeapons && Library::Gamma10::In_Series()) {
			return Library::Gamma10::Extra_Weapon(this, index, false);
		}
	}
	// Unchecked index, as in the original.
	return &Weapon[index];
}

// gamemd 0x7177E0 TechnoTypeClass::GetEliteWeapon(int index)
WeaponStruct * TechnoTypeClass::GetEliteWeapon(int index)
{
	if constexpr (Library::Points) {
		if (index >= MaxWeapons && Library::Gamma10::In_Series()) {
			return Library::Gamma10::Extra_Weapon(this, index, true); // LIBRARY Gamma10, as above
		}
	}
	// Unchecked index, as in the original.
	return &EliteWeapon[index];
}

#include "aircrafttype/aircrafttypeclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "unittype/unittypeclass.h"

// gamemd 0x48DCD0 TechnoTypeClass::GetByTypeAndIndex(AbstractType, int)
TechnoTypeClass * TechnoTypeClass::GetByTypeAndIndex(AbstractType type, int index)
{
	// The arrays' Items are indexed without a bounds check, as in the
	// original (the four DynamicVectorClass globals at 0xA83CE0, 0xA8B218,
	// 0xA83C68 and 0xA8E348).
	switch (type) {
	case AbstractType::Unit:
	case AbstractType::UnitType:
		return UnitTypeClass::Array.Items[index];
	case AbstractType::Aircraft:
	case AbstractType::AircraftType:
		return AircraftTypeClass::Array.Items[index];
	case AbstractType::Building:
	case AbstractType::BuildingType:
		return BuildingTypeClass::Array.Items[index];
	case AbstractType::Infantry:
	case AbstractType::InfantryType:
		return InfantryTypeClass::Array.Items[index];
	default:
		return nullptr;
	}
}

#include "library/gamma1.h"
#include "library/gamma8.h"
#include "library/library.h"
#include "runtime/fixes.h"
#include "runtime/fpu.h"
#include "runtime/math.h"
#include "tactical/tacticalclass.h"

// gamemd 0x7178C0 TechnoTypeClass::GetParticleSysOffset(CoordStruct*)
void TechnoTypeClass::GetParticleSysOffset(CoordStruct * result) const
{
	if (!DamSmkOffScrnRel) {
		*result = DamageSmokeOffset;
		return;
	}
	Point2D const offset{DamageSmokeOffset.X, DamageSmokeOffset.Y};
	Point2D turned;
	TacticalClass::Instance->ApplyMatrix_Pixel(&turned, &offset);
	int const z = DamageSmokeOffset.Z;
	// The diagonal of a square with side 10 Z, truncated (_ftol); the x87
	// squares the int as a double.
	double const side = static_cast<double>(z * 10);
	double const square = side * side;
	int height = FPU::Ftol(Math::sqrt(square + square));
	if (z >= 0) {
		height = -height;
	}
	result->X = turned.X + z * -10;
	result->Y = turned.Y + z * -10;
	result->Z = height;
}

#include "house/houseclass.h"
#include "runtime/fpu.h"

// gamemd 0x711F00 TechnoTypeClass::GetActualCost(HouseClass *) const
// (from the disassembly; the pseudocode drops the x87 arithmetic)
int TechnoTypeClass::GetActualCost(HouseClass * house) const
{
	if (house == nullptr) {
		return GetCost(); // slot 43
	}
	// Both multipliers are stored to a float (fstp DWORD) before the
	// products, which run in the x87's chop mode.
	float const country = FPU::Chop_To_Float(house->GetCountryCostMultiplier(this));
	// LIBRARY Gamma8 FactoryPlant.Multiplier= (Ares 0.C); Delta4
	// FactoryPlant.AllowTypes=, .DisallowTypes= (Phobos 0.4).
	float const plant = FPU::Chop_To_Float(Library::Points
		? Library::Gamma8::Plant_Bonus(this, Library::Delta4::Plant_Cost(house, this))
		: house->GetFactoryPlantCostMultiplier(this));
	int const cost = GetCost(); // slot 43
	return FPU::Ftol(FPU::Chop_Multiply(FPU::Chop_Multiply(static_cast<double>(cost), plant), country));
}

#include "session/sessionclass.h"

// gamemd 0x711EC0 TechnoTypeClass::GetOwners() const
unsigned int TechnoTypeClass::GetOwners() const
{
	if (DoubleOwned && SessionClass::Instance.GameMode != 0) {
		return 0x7FFFFFFFu;
	}
	return OwnerFlags;
}

// gamemd 0x711E90 TechnoTypeClass::CanAttackMove() const
bool TechnoTypeClass::CanAttackMove() const
{
	if (Weapon[0].WeaponType != nullptr) {
		return !PreventAttackMove;
	}
	return false;
}

#include "rules/rulesclass.h"
#include "types/weapontypeclass.h"

// gamemd 0x716290 TechnoTypeClass::GetPipMax() const
int TechnoTypeClass::GetPipMax() const
{
	switch (PipScale) {
	case 1: // Ammo
		return Ammo;
	case 2: // Tiberium
		return WhatAmI() != AbstractType::InfantryType ? 5 : 3;
	case 3: // Passengers
		return Passengers;
	case 4: // Power
		return 10;
	case 5: // MindControl
		// FIX PipMaxNoPrimary: the executable reads the primary weapon's
		// Damage without a null check, so a type with
		// PipScale=MindControl and no Primary faults; this shows no pips.
		if constexpr (Fixes::Enabled) {
			if (Weapon[0].WeaponType == nullptr) {
				return 0;
			}
		}
		return Weapon[0].WeaponType->Damage; // +0x898; +0xA4
	default:
		return 0;
	}
}

// gamemd 0x711EE0 TechnoTypeClass::GetBuildSpeed() const
int TechnoTypeClass::GetBuildSpeed() const
{
	if constexpr (Library::Points) {
		// LIBRARY Gamma11 BuildTime.Speed=, BuildTime.Cost= (Ares 2.0).
		int speed = 0;
		if (Library::Gamma11::Build_Speed(this, &speed)) {
			return speed;
		}
	}
	// fild Cost; fmul BuildSpeed; fmul 0.9 (the double at 0x7F4E80); _ftol.
	return FPU::Ftol(FPU::Chop_Multiply(
		FPU::Chop_Multiply(static_cast<double>(Cost), RulesClass::Instance->BuildSpeed), 0.9));
}

// gamemd 0x712040 TechnoTypeClass::GetCameo() const
SHPStruct * TechnoTypeClass::GetCameo() const
{
	if constexpr (Library::Points) {
		// LIBRARY Gamma1 (Ares 0.1): the veteran cameo for what the player
		// builds veteran. LIBRARY Beta4 (NPatch Extended's fixes 82, 83).
		if (Library::Gamma1::In_Series() || Library::Beta4::Fix(82)) {
			return Library::Gamma1::Cameo(this);
		}
	}
	// The player is tested for null before each of the two flags.
	HouseClass const * const player = HouseClass::CurrentPlayer;
	if (player != nullptr && player->BarracksInfiltrated
		&& WhatAmI() == AbstractType::InfantryType && AltCameo != nullptr && Trainable) {
		return AltCameo;
	}
	if (player != nullptr && player->WarFactoryInfiltrated
		&& (WhatAmI() == AbstractType::UnitType
			|| (WhatAmI() == AbstractType::BuildingType && UndeploysInto != nullptr))
		&& AltCameo != nullptr && Trainable) {
		return AltCameo;
	}
	return Cameo;
}

// gamemd 0x7120D0 TechnoTypeClass::GetRepairStepCost() const
int TechnoTypeClass::GetRepairStepCost() const
{
	// Two integer divisions, then the percentage through the x87:
	// cost / (Strength / RepairStep).
	RulesClass const & rules = *RulesClass::Instance;
	int const cost = GetCost(); // slot 43
	if constexpr (Fixes::Enabled) {
		// FIX RepairStepCostZero: the executable divides by zero for a
		// type weaker than one repair step (Strength < RepairStep, or
		// RepairStep 0); this pays the minimum, 1.
		if (rules.RepairStep == 0 || Strength / rules.RepairStep == 0) {
			return 1;
		}
	}
	if constexpr (Library::Points) {
		// LIBRARY Delta6 [General] FixRepairStepCost= (Phobos 0.5): the
		// quotient not cut.
		int const precise = Library::Delta6::Precise_Step_Cost(cost, Strength, rules.RepairStep, rules.RepairPercent);
		if (precise >= 0) {
			return precise;
		}
	}
	int const steps = Strength / rules.RepairStep; // +0xA0; rules +0x16CC
	int const perStep = cost / steps;
	int const result = FPU::Ftol(FPU::Chop_Multiply(static_cast<double>(perStep), rules.RepairPercent));
	return result > 1 ? result : 1;
}

// gamemd 0x712120 TechnoTypeClass::GetRepairStep() const
int TechnoTypeClass::GetRepairStep() const
{
	return RulesClass::Instance->RepairStep;
}

// gamemd 0x712130 TechnoTypeClass::FiresRepeatedly() const (?)
bool TechnoTypeClass::FiresRepeatedly() const
{
	WeaponTypeClass const * const primary = Weapon[0].WeaponType;   // +0x898
	if (primary == nullptr) {
		return false;
	}
	WeaponTypeClass const * const secondary = Weapon[1].WeaponType; // +0x8B4
	if (primary == secondary) {
		return true;
	}
	if (primary->Burst > 1) { // +0x9C
		return true;
	}
	return secondary != nullptr && secondary->Burst > 1;
}

// gamemd 0x711F60 TechnoTypeClass::GetRefund(HouseClass *, bool) const
int TechnoTypeClass::GetRefund(HouseClass * house, bool fullPrice) const
{
	// RefundPercent is a double narrowed to a float local (fstp dword).
	float rate = FPU::Chop_To_Float(RulesClass::Instance->RefundPercent);
	if (fullPrice) {
		rate = 1.0f;
	}
	if (house == nullptr) {
		return FPU::Ftol(FPU::Chop_Multiply(static_cast<double>(GetCost()), rate));
	}
	// Both multipliers are fetched (country first) before Soylent is
	// looked at, each narrowed to a float local.
	float const country = FPU::Chop_To_Float(house->GetCountryCostMultiplier(this));
	// LIBRARY Gamma8 FactoryPlant.Multiplier= (Ares 0.C); Delta4
	// FactoryPlant.AllowTypes=, .DisallowTypes= (Phobos 0.4).
	float const plant = FPU::Chop_To_Float(Library::Points
		? Library::Gamma8::Plant_Bonus(this, Library::Delta4::Plant_Cost(house, this))
		: house->GetFactoryPlantCostMultiplier(this));
	if (Soylent != 0) {
		// A type with a Soylent value refunds that, scaled by the country
		// only: neither the factory plants nor RefundPercent apply.
		return FPU::Ftol(FPU::Chop_Multiply(static_cast<double>(Soylent), country));
	}
	int result = FPU::Ftol(FPU::Chop_Multiply(
		FPU::Chop_Multiply(static_cast<double>(GetCost()), plant), country));
	// Only a human-controlled house loses the percentage; a computer house
	// gets its whole cost back.
	if (house->IsControlledByHuman()) {
		result = FPU::Ftol(FPU::Chop_Multiply(static_cast<double>(result), rate));
	}
	return result;
}

// gamemd 0x717800 TechnoTypeClass::GetFlightLevel() const
int TechnoTypeClass::GetFlightLevel() const
{
	return FlightLevel == -1 ? RulesClass::Instance->FlightLevel : FlightLevel;
}

#include "runtime/vectorclass.h"

// The vector functions the executable holds for TechnoTypeClass *: each is a
// template body of runtime/vectorclass.h again (tools/vectors.py compared its
// normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x478680 VectorClass<TechnoTypeClass *>::~VectorClass() (deleting)
// gamemd 0x4BA160 DynamicVectorClass<TechnoTypeClass *>::~DynamicVectorClass() (deleting)
// gamemd 0x477A70 TypeList<TechnoTypeClass *>::~TypeList() (deleting)
template VectorClass<TechnoTypeClass *>::~VectorClass();
// gamemd 0x477FC0 VectorClass<TechnoTypeClass *>::operator==(VectorClass<TechnoTypeClass *> const &) const
template bool VectorClass<TechnoTypeClass *>::operator==(VectorClass<TechnoTypeClass *> const &) const;
// gamemd 0x478000 VectorClass<TechnoTypeClass *>::SetCapacity(int, TechnoTypeClass * *)
template bool VectorClass<TechnoTypeClass *>::SetCapacity(int, TechnoTypeClass * *);
// gamemd 0x478140 DynamicVectorClass<TechnoTypeClass *>::SetCapacity(int, TechnoTypeClass * *)
template bool DynamicVectorClass<TechnoTypeClass *>::SetCapacity(int, TechnoTypeClass * *);
// gamemd 0x4780B0 VectorClass<TechnoTypeClass *>::Clear()
template void VectorClass<TechnoTypeClass *>::Clear();
// gamemd 0x4778A0 DynamicVectorClass<TechnoTypeClass *>::Clear()
template void DynamicVectorClass<TechnoTypeClass *>::Clear();
// gamemd 0x4780E0 VectorClass<TechnoTypeClass *>::FindItemIndex(TechnoTypeClass * const &) const
template int VectorClass<TechnoTypeClass *>::FindItemIndex(TechnoTypeClass * const &) const;
// gamemd 0x4781F0 DynamicVectorClass<TechnoTypeClass *>::FindItemIndex(TechnoTypeClass * const &) const
template int DynamicVectorClass<TechnoTypeClass *>::FindItemIndex(TechnoTypeClass * const &) const;
// gamemd 0x478120 VectorClass<TechnoTypeClass *>::GetItemIndex(TechnoTypeClass * const *) const
// gamemd 0x4778D0 VectorClass<TechnoTypeClass *>::GetItemIndex(TechnoTypeClass * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<TechnoTypeClass *>::GetItemIndex(TechnoTypeClass * const *) const;
// gamemd 0x4778F0 VectorClass<TechnoTypeClass *>::GetItem(int) const
template TechnoTypeClass * VectorClass<TechnoTypeClass *>::GetItem(int) const;
// The constructors and the assignment INIClass::ReadTechnoTypeList
// (0x4764F0) calls, each the template body again (compared by hand with
// the pseudocode: the given storage or a new block recorded as owned; the
// copy's Clear through the vtable in the assignment and as a direct call
// of 0x4780B0 in the copy constructor, where it finds nothing to free).
// gamemd 0x478790 VectorClass<TechnoTypeClass *>::VectorClass(int, TechnoTypeClass * *)
template VectorClass<TechnoTypeClass *>::VectorClass(int, TechnoTypeClass * *);
// gamemd 0x477F40 VectorClass<TechnoTypeClass *>::VectorClass(VectorClass<TechnoTypeClass *> const &)
template VectorClass<TechnoTypeClass *>::VectorClass(VectorClass<TechnoTypeClass *> const &);
// gamemd 0x4787E0 VectorClass<TechnoTypeClass *>::operator=(VectorClass<TechnoTypeClass *> const &)
template VectorClass<TechnoTypeClass *> & VectorClass<TechnoTypeClass *>::operator=(VectorClass<TechnoTypeClass *> const &);
// The constructor and AddItem ScenarioClass's loader and loading
// constructor (0x689470, 0x683560) call for AllowableUnits, the template
// bodies again (compared by hand with the disassembly).
// gamemd 0x68C200 DynamicVectorClass<TechnoTypeClass *>::DynamicVectorClass(int, TechnoTypeClass * *) (as 0x477DB0)
template DynamicVectorClass<TechnoTypeClass *>::DynamicVectorClass(int, TechnoTypeClass * *);
// gamemd 0x68C260 DynamicVectorClass<TechnoTypeClass *>::AddItem(TechnoTypeClass * const &) (as 0x477EC0)
template bool DynamicVectorClass<TechnoTypeClass *>::AddItem(TechnoTypeClass * const &);

// The vector functions the executable holds for TechnoTypeClass const *: each
// is a template body of runtime/vectorclass.h again (tools/vectors.py compared
// its normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x4CAB50 VectorClass<TechnoTypeClass const *>::~VectorClass() (deleting)
// gamemd 0x4CABA0 DynamicVectorClass<TechnoTypeClass const *>::~DynamicVectorClass() (deleting)
template VectorClass<TechnoTypeClass const *>::~VectorClass();
// gamemd 0x4CA8F0 VectorClass<TechnoTypeClass const *>::operator==(VectorClass<TechnoTypeClass const *> const &) const
template bool VectorClass<TechnoTypeClass const *>::operator==(VectorClass<TechnoTypeClass const *> const &) const;
// gamemd 0x4CA930 VectorClass<TechnoTypeClass const *>::SetCapacity(int, TechnoTypeClass const * *)
template bool VectorClass<TechnoTypeClass const *>::SetCapacity(int, TechnoTypeClass const * *);
// gamemd 0x4CAA70 DynamicVectorClass<TechnoTypeClass const *>::SetCapacity(int, TechnoTypeClass const * *)
template bool DynamicVectorClass<TechnoTypeClass const *>::SetCapacity(int, TechnoTypeClass const * *);
// gamemd 0x4CA9E0 VectorClass<TechnoTypeClass const *>::Clear()
template void VectorClass<TechnoTypeClass const *>::Clear();
// gamemd 0x4CA890 DynamicVectorClass<TechnoTypeClass const *>::Clear()
template void DynamicVectorClass<TechnoTypeClass const *>::Clear();
// gamemd 0x4CAA10 VectorClass<TechnoTypeClass const *>::FindItemIndex(TechnoTypeClass const * const &) const
template int VectorClass<TechnoTypeClass const *>::FindItemIndex(TechnoTypeClass const * const &) const;
// gamemd 0x4CAB20 DynamicVectorClass<TechnoTypeClass const *>::FindItemIndex(TechnoTypeClass const * const &) const
template int DynamicVectorClass<TechnoTypeClass const *>::FindItemIndex(TechnoTypeClass const * const &) const;
// gamemd 0x4CAA50 VectorClass<TechnoTypeClass const *>::GetItemIndex(TechnoTypeClass const * const *) const
// gamemd 0x4CA8C0 VectorClass<TechnoTypeClass const *>::GetItemIndex(TechnoTypeClass const * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<TechnoTypeClass const *>::GetItemIndex(TechnoTypeClass const * const *) const;
// gamemd 0x4CA8E0 VectorClass<TechnoTypeClass const *>::GetItem(int) const
template TechnoTypeClass const * VectorClass<TechnoTypeClass const *>::GetItem(int) const;

// gamemd 0x717890 TechnoTypeClass::SetTurretWeapon(int, int) (?)
void TechnoTypeClass::SetTurretWeapon(int turret, int weapon)
{
	if (weapon == -1) {
		// TurretWeapon[-1] is the dword at +0x810: IsChargeTurret is its
		// low byte, the other three bytes padding. The executable's store
		// as its observable result: IsChargeTurret takes the turret's low
		// byte (any non-zero byte reads as true).
		IsChargeTurret = (turret & 0xFF) != 0; // +0x810
		return;
	}
	if constexpr (Fixes::Enabled) {
		// FIX TurretWeaponBound: the executable writes the turret at any
		// weapon index (past the array into the fields behind it); this
		// writes only inside it.
		if (weapon < 0 || weapon >= MaxWeapons) {
			return;
		}
	}
	(&TurretWeapon[0])[weapon] = turret; // +0x814, unchecked
}

// gamemd 0x7178B0 TechnoTypeClass::GetTurretWeapon(int) const (?)
int TechnoTypeClass::GetTurretWeapon(int index) const
{
	if constexpr (Library::Points) {
		// LIBRARY Gamma10 (Ares 0.E): WeaponTurretIndexX first, a weapon
		// past the 18 from the library's table.
		if (Library::Gamma10::In_Series()) {
			return Library::Gamma10::Turret_Of(this, index);
		}
	}
	return TurretWeapon[index]; // +0x814
}

#include "runtime/crc.h"

// gamemd 0x7171A0 TechnoTypeClass::ComputeCRC(CRCEngine &) const
void TechnoTypeClass::ComputeCRC(CRCEngine & crc) const
{
	AbstractTypeClass::ComputeCRC(crc); // 0x410BE0 (ObjectTypeClass has no override)
	crc(ThreatAvoidanceCoefficient);         // +0x2F0  the double overload
	crc(SlowdownDistance);                   // +0x2F8
	crc(DecelerationFactor);                 // +0x300  the double overload
	crc(AccelerationFactor);                 // +0x308  the double overload
	crc(CloakingSpeed);                      // +0x310
	crc(DebrisTypes.Count);                  // +0x324  the list's count
	crc(DebrisAnims.Count);                  // +0x5D4  the list's count
	crc(Dock.Count);                         // +0x3F8  the list's count
	crc(DebrisMaximums.Count);               // +0x340  the list's count
	crc(&Locomotor, 0x10);                   // +0x34C  the bytes (0x4A1DE0)
	crc(VoxelScaleX);                        // +0x360  the double overload
	crc(VoxelScaleY);                        // +0x368  the double overload
	crc(Weight);                             // +0x370  the double overload
	crc(PhysicalSize);                       // +0x378  the double overload
	crc(Size);                               // +0x380  the double overload
	crc(SizeLimit);                          // +0x388  the double overload
	crc(HoverAttack);                        // +0x390
	crc(unknown_int_398);                    // +0x398
	crc(ImmuneToVeins);                      // +0xC91
	crc(TiberiumHeal);                       // +0xC92
	crc(TargetLaser);                        // +0xC90
	crc(RollAngle);                          // +0x3A0  the double overload
	crc(PitchAngle);                         // +0x3B0  the double overload
	crc(PitchSpeed);                         // +0x3A8  the double overload
	crc(FlightLevel);                        // +0x618
	crc(BuildLimit);                         // +0x3B8
	crc(Category);                           // +0x3BC
	crc(DeployTime);                         // +0x3C8  the double overload
	crc(FireAngle);                          // +0x3D0
	crc(PipScale);                           // +0x3D4
	crc(VoiceSelect.Count);                  // +0x424  the list's count
	crc(VoiceSelectEnslaved.Count);          // +0x440  the list's count
	crc(VoiceMove.Count);                    // +0x478  the list's count
	crc(VoiceAttack.Count);                  // +0x494  the list's count
	crc(VoiceSpecialAttack.Count);           // +0x4B0  the list's count
	crc(VoiceDie.Count);                     // +0x4CC  the list's count
	crc(VoiceFeedback.Count);                // +0x4E8  the list's count
	crc(MoveSound.Count);                    // +0x504  the list's count
	crc(DieSound.Count);                     // +0x520  the list's count
	crc(DamageParticleSystems.Count);        // +0x788  the list's count
	crc(DestroyParticleSystems.Count);       // +0x7A4  the list's count
	crc(MovementZone);                       // +0x5B4
	crc(GuardRange);                         // +0x5B8
	crc(MaxDebris);                          // +0x5BC
	crc(MinDebris);                          // +0x5C0
	crc(Passengers);                         // +0x5E0
	crc(Sight);                              // +0x5E8
	crc(Cost);                               // +0x610
	crc(Soylent);                            // +0x614
	crc(TechLevel);                          // +0x634
	crc(Prerequisite.Count);                 // +0x648  the list's count
	crc(PrerequisiteOverride.Count);         // +0x664  the list's count
	crc(ThreatPosed);                        // +0x670
	crc(Points);                             // +0x674
	crc(Speed);                              // +0x678
	crc(SpeedType);                          // +0x67C
	crc(Ammo);                               // +0x684
	crc(AirRangeBonus);                      // +0x68C
	crc(static_cast<int>(OwnerFlags));       // +0x6CC
	crc(AIBasePlanningSide);                 // +0x6D0
	crc(RotCount);                           // +0x718
	crc(ROT);                                // +0x71C
	crc(TurretOffset);                       // +0x720
	crc(Points2);                            // +0x728
	crc(Explosion.Count);                    // +0x73C  the list's count
	crc(DestroyAnim.Count);                  // +0x758  the list's count
	crc(ShadowIndex);                        // +0x7FC
	crc(Storage);                            // +0x800
	crc(IsTrain);                            // +0xC94
	crc(IsDropship);                         // +0xC95
	crc(ToProtect);                          // +0xC96
	crc(Disableable);                        // +0xC97
	crc(Unbuildable);                        // +0xC98
	crc(DoubleOwned);                        // +0xC99
	crc(Invisible);                          // +0xC9A
	crc(RadarVisible);                       // +0xC9B
	crc(HasPrimary);                         // +0xC9C
	crc(Sensors);                            // +0xC9D
	crc(Nominal);                            // +0xC9E
	crc(DontScore);                          // +0xC9F
	crc(DamageSelf);                         // +0xCA0
	crc(Turret);                             // +0xCA1
	crc(Repairable);                         // +0xCCC
	crc(Crewed);                             // +0xCCD
	crc(Remapable);                          // +0xCCF
	crc(Cloakable);                          // +0xCD0
	crc(GapGenerator);                       // +0xCD1
	crc(GapRadiusInCells);                   // +0xCD2  the char overload (0x4A1C10)
	crc(SuperGapRadiusInCells);              // +0xCD3  the char overload (0x4A1C10)
	crc(Teleporter);                         // +0xCD4
	crc(SelfHealing);                        // +0xD14
	crc(Explodes);                           // +0xD15
	crc(NoAutoFire);                         // +0xD20
	crc(TurretSpins);                        // +0xD21
	crc(Normalized);                         // +0xD23
	crc(ManualReload);                       // +0xD24
	crc(VisibleLoad);                        // +0xD25
	crc(LightningRod);                       // +0xD26
	crc(DisableVoxelCache);                  // +0xDBE
	crc(DisableShadowCache);                 // +0xDBF
	crc(MobileFire);                         // +0x6AE
	crc(OpportunityFire);                    // +0x6AF
	crc(DistributedFire);                    // +0x6B0
}

#include "types/savedlists.h"

// The three out-of-line list savers TechnoTypeClass::Save calls (thiscall,
// the stream the one argument, ret 4): one body each, the same as the
// inline loops.
// gamemd 0x67A520 TypeList<int>::Save(IStream *) (?)
void TechnoTypeClass::SaveIntList(IStream * stream, DynamicVectorClass<int> const & list)
{
	SavedLists::Write(stream, list);
}

// gamemd 0x67A4A0 TypeList<AnimTypeClass *>::Save(IStream *) (?)
void TechnoTypeClass::SaveAnimList(IStream * stream, DynamicVectorClass<AnimTypeClass *> const & list)
{
	SavedLists::Write(stream, list);
}

// gamemd 0x717B20 TypeList<ParticleSystemTypeClass *>::Save(IStream *) (?)
void TechnoTypeClass::SaveParticleSystemList(IStream * stream, DynamicVectorClass<ParticleSystemTypeClass *> const & list)
{
	SavedLists::Write(stream, list);
}

// gamemd 0x716DC0 TechnoTypeClass::Save(IStream *, BOOL)
long OPENYR_SYSTEM_CALL TechnoTypeClass::Save(IStream * stream, int clearDirty)
{
	long const result = ObjectTypeClass::Save(stream, clearDirty); // 0x5F9950
	if (static_cast<int>(result) < 0) {
		return result;
	}
	SavedLists::Write(stream, Dock);                   // +0x3E8  inline
	SavedLists::Write(stream, DebrisTypes);            // +0x314  inline
	SavedLists::Write(stream, DebrisAnims);            // +0x5C4  inline
	SavedLists::Write(stream, VoiceSelect);            // +0x414  inline
	SavedLists::Write(stream, VoiceSelectEnslaved);    // +0x430  inline
	SavedLists::Write(stream, VoiceSelectDeactivated); // +0x44C  inline
	SavedLists::Write(stream, VoiceMove);              // +0x468  inline
	SavedLists::Write(stream, VoiceAttack);            // +0x484  inline
	SavedLists::Write(stream, VoiceSpecialAttack);     // +0x4A0  inline
	SaveIntList(stream, VoiceDie);             // +0x4BC
	SaveIntList(stream, VoiceFeedback);        // +0x4D8
	SaveIntList(stream, MoveSound);            // +0x4F4
	SaveIntList(stream, DieSound);             // +0x510
	SaveAnimList(stream, Explosion);           // +0x72C
	SaveAnimList(stream, DestroyAnim);         // +0x748
	SaveIntList(stream, DebrisMaximums);       // +0x330
	SaveIntList(stream, Prerequisite);         // +0x638
	SaveIntList(stream, PrerequisiteOverride); // +0x654
	SaveParticleSystemList(stream, DamageParticleSystems);  // +0x778
	SaveParticleSystemList(stream, DestroyParticleSystems); // +0x794
	return 0;
}

// gamemd 0x7170A0 TechnoTypeClass::GetSizeMax(ULARGE_INTEGER *) const
long OPENYR_SYSTEM_CALL TechnoTypeClass::GetSizeMax(unsigned long long * size) const
{
	long const result = ObjectTypeClass::GetSizeMax(size); // 0x5F9970
	if (static_cast<int>(result) < 0) {
		return result;
	}
	// Only the low dword is read and written, in this order. Quirk kept:
	// Prerequisite and PrerequisiteOverride, which Save writes too, are not
	// counted.
	int const counts[] = {
		VoiceSelect.Count,            // +0x424
		VoiceSelectEnslaved.Count,    // +0x440
		VoiceSelectDeactivated.Count, // +0x45C
		VoiceMove.Count,              // +0x478
		VoiceAttack.Count,            // +0x494
		VoiceSpecialAttack.Count,     // +0x4B0
		VoiceDie.Count,               // +0x4CC
		VoiceFeedback.Count,          // +0x4E8
		MoveSound.Count,              // +0x504
		DieSound.Count,               // +0x520
		Explosion.Count,              // +0x73C
		DestroyAnim.Count,            // +0x758
		DebrisTypes.Count,            // +0x324
		DebrisAnims.Count,            // +0x5D4
		Dock.Count,                   // +0x3F8
		DebrisMaximums.Count,         // +0x340
		DamageParticleSystems.Count,  // +0x788
		DestroyParticleSystems.Count, // +0x7A4
	};
	unsigned low = static_cast<unsigned>(*size);
	for (int const count : counts) {
		low += static_cast<unsigned>(count) * 4u + 4u;
	}
	*size = (*size & 0xFFFFFFFF00000000ull) | low;
	return 0;
}

#include "convert/colorscheme.h"
#include "ini/cciniclass.h"
#include "mix/mixfileclass.h"
#include "platform/stricmp.h"
#include "swizzle/swizzlemanagerclass.h"

namespace {

// _makepath(result, null, null, name, ".SHP") (0x7C9FF0, 0x81834C): the
// name and the extension, in a buffer of _MAX_PATH bytes, unchecked (the
// CRT copies on past the buffer). No name here is longer than 0xFF bytes
// (the 0x100-byte value buffer, or ImageFile's 0x19), so it always fits.
void ShapeFileName(char (&result)[0x104], char const * name)
{
	std::size_t const length = std::strlen(name);
	std::memcpy(result, name, length);
	std::strcpy(result + length, ".SHP");
}

} // namespace

// gamemd 0x7162F0 TechnoTypeClass::Load(IStream *)
long OPENYR_SYSTEM_CALL TechnoTypeClass::Load(IStream * stream)
{
	// Through each list's vtable (+0x0C); the particle system lists are not
	// emptied here.
	Dock.Clear();                   // +0x3E8
	DebrisTypes.Clear();            // +0x314
	DebrisAnims.Clear();            // +0x5C4
	VoiceSelect.Clear();            // +0x414
	VoiceSelectEnslaved.Clear();    // +0x430
	VoiceSelectDeactivated.Clear(); // +0x44C
	VoiceMove.Clear();              // +0x468
	VoiceAttack.Clear();            // +0x484
	VoiceSpecialAttack.Clear();     // +0x4A0
	VoiceDie.Clear();               // +0x4BC
	VoiceFeedback.Clear();          // +0x4D8
	MoveSound.Clear();              // +0x4F4
	DieSound.Clear();               // +0x510
	Explosion.Clear();              // +0x72C
	DestroyAnim.Clear();            // +0x748
	Prerequisite.Clear();           // +0x638
	PrerequisiteOverride.Clear();   // +0x654
	DebrisMaximums.Clear();         // +0x330
	long const result = ObjectTypeClass::Load(stream); // 0x5F9720
	if (static_cast<int>(result) < 0) {
		return result;
	}
	SwizzleManagerClass & swizzle = SwizzleManagerClass::Instance; // 0xB0C110; 0x6CF240
	swizzle.Swizzle(reinterpret_cast<void **>(&DeploysInto));                 // +0x404
	swizzle.Swizzle(reinterpret_cast<void **>(&UndeploysInto));               // +0x408
	swizzle.Swizzle(reinterpret_cast<void **>(&PowersUnit));                  // +0x40C
	swizzle.Swizzle(reinterpret_cast<void **>(&NaturalParticleSystem));       // +0x764
	swizzle.Swizzle(reinterpret_cast<void **>(&RefinerySmokeParticleSystem)); // +0x774
	swizzle.Swizzle(reinterpret_cast<void **>(&Spawns));                      // +0xD58
	swizzle.Swizzle(reinterpret_cast<void **>(&Enslaves));                    // +0xD40
	swizzle.Swizzle(reinterpret_cast<void **>(&DeathWeapon));                 // +0xD18
	swizzle.Swizzle(reinterpret_cast<void **>(&AirstrikeTeamType));           // +0x624
	swizzle.Swizzle(reinterpret_cast<void **>(&EliteAirstrikeTeamType));      // +0x628
	swizzle.Swizzle(reinterpret_cast<void **>(&UnloadingClass));              // +0x6B8
	swizzle.Swizzle(reinterpret_cast<void **>(&DeployingAnim));               // +0x6BC

	// Each list made again over the image (its TypeList's default
	// constructor), then read back with its AddItem.
	// FIX SavedListReadZeroed: the executable reads each saved list's
	// count and entries through stack words it never sets first (what the
	// stack held, or the object's and the stream's addresses), so a failed
	// first read runs on garbage C++ cannot reproduce (the default leaves
	// the words uninitialized; every Load through SavedLists::Reader); this
	// starts them at 0.
	SavedLists::Reader reader(stream);
	SavedLists::Reset(Dock);                   // 0x5AC400
	reader.Read(Dock);                         // 0x5AD7D0
	SavedLists::Reset(DebrisTypes);            // 0x67A390
	reader.Read(DebrisTypes);                  // 0x67AD80
	SavedLists::Reset(DebrisAnims);            // 0x67A470
	reader.Read(DebrisAnims);                  // 0x5253B0
	SavedLists::Reset(VoiceSelect);            // 0x67A4F0, and for the int lists below
	reader.Read(VoiceSelect);                  // 0x477EC0, and for the int lists below
	SavedLists::Reset(VoiceSelectEnslaved);
	reader.Read(VoiceSelectEnslaved);
	SavedLists::Reset(VoiceSelectDeactivated);
	reader.Read(VoiceSelectDeactivated);
	SavedLists::Reset(VoiceMove);
	reader.Read(VoiceMove);
	SavedLists::Reset(VoiceAttack);
	reader.Read(VoiceAttack);
	SavedLists::Reset(VoiceSpecialAttack);
	reader.Read(VoiceSpecialAttack);
	SavedLists::Reset(VoiceDie);
	reader.Read(VoiceDie);
	SavedLists::Reset(VoiceFeedback);
	reader.Read(VoiceFeedback);
	SavedLists::Reset(MoveSound);
	reader.Read(MoveSound);
	SavedLists::Reset(DieSound);
	reader.Read(DieSound);
	SavedLists::Reset(Explosion);              // 0x67A470
	reader.Read(Explosion);                    // 0x5253B0
	SavedLists::Reset(DestroyAnim);
	reader.Read(DestroyAnim);
	SavedLists::Reset(DebrisMaximums);         // 0x67A4F0
	reader.Read(DebrisMaximums);               // 0x477EC0
	SavedLists::Reset(Prerequisite);
	reader.Read(Prerequisite);
	SavedLists::Reset(PrerequisiteOverride);
	reader.Read(PrerequisiteOverride);
	SavedLists::Reset(DamageParticleSystems);  // 0x717AF0
	reader.Read(DamageParticleSystems);        // 0x717CD0
	SavedLists::Reset(DestroyParticleSystems);
	reader.Read(DestroyParticleSystems);

	auto swizzleAll = [&swizzle](auto & list) {
		for (int i = 0; i < list.Count; ++i) { // the count read anew each step
			swizzle.Swizzle(reinterpret_cast<void **>(&list.Items[i]));
		}
	};
	swizzleAll(Dock);        // +0x3F8, +0x3EC
	swizzleAll(Explosion);   // +0x73C, +0x730
	swizzleAll(DestroyAnim); // +0x758, +0x74C
	swizzleAll(DebrisTypes); // +0x324, +0x318
	swizzleAll(DebrisAnims); // +0x5D4, +0x5C8
	for (WeaponStruct & weapon : Weapon) { // +0x898, 0x1C apart
		swizzle.Swizzle(reinterpret_cast<void **>(&weapon.WeaponType));
	}
	for (WeaponStruct & weapon : EliteWeapon) { // +0xA94
		swizzle.Swizzle(reinterpret_cast<void **>(&weapon.WeaponType));
	}
	swizzleAll(DamageParticleSystems);  // +0x788, +0x77C
	swizzleAll(DestroyParticleSystems); // +0x7A4, +0x798

	// The shapes, through MixFileClass::Retrieve (0x5B40B0, not as a
	// shape) and the art INI (0x887180, INIClass::ReadString 0x528A10).
	char name[0x104];
	ShapeFileName(name, ImageFile); // +0x1F8
	Image = static_cast<SHPStruct *>(MixFileClass::Retrieve(name, false)); // +0xA4
	CCINIClass & art = CCINIClass::INI_Art;
	char value[0x100];
	art.ReadString(ImageFile, "Cameo", "XXICON", value, sizeof value);
	if (Platform_Stricmp(value, "XXICON") == 0) { // 0x7C8D20
		art.ReadString(ID, "Cameo", "XXICON", value, sizeof value); // +0x24
	}
	ShapeFileName(name, value);
	Cameo = nullptr; // +0x6F0
	Cameo = static_cast<SHPStruct *>(MixFileClass::Retrieve(name, false));
	if (Cameo == nullptr) {
		// LIBRARY Delta2 [AudioVisual] MissingCameo= (Phobos 0.2).
		Cameo = static_cast<SHPStruct *>(MixFileClass::Retrieve(
			Library::Points ? Library::Delta2::Missing_Cameo("XXICON.SHP") : "XXICON.SHP", false)); // 0x8204FC
	}
	art.ReadString(ImageFile, "AltCameo", "", value, sizeof value); // the empty string at 0x889F64
	ShapeFileName(name, value);
	AltCameo = nullptr; // +0x710
	AltCameo = static_cast<SHPStruct *>(MixFileClass::Retrieve(name, false));
	art.ReadString(ImageFile, "Palette", "", PaletteFile, sizeof PaletteFile); // +0xDD0
	if (PaletteFile[0] != '\0') {
		Palette = ColorScheme::GeneratePalette(PaletteFile); // 0x6263D0; +0xDF0
	}
	return 0;
}

// gamemd 0x711840 TechnoTypeClass::TechnoTypeClass(noinit_t)
void TechnoTypeClass::ConstructNoInit()
{
	ObjectTypeClass::ConstructNoInit(); // 0x5F7320
	// The lists' no-init constructors store their vtables (then TypeList's)
	// and keep what the lists hold.
	DebrisTypes.ConstructNoInit();    // +0x314; 0x717BC0
	DebrisMaximums.ConstructNoInit(); // +0x330; 0x717BD0
	unknown_3C0 = 0;                  // +0x3C0
	Dock.ConstructNoInit();           // +0x3E8; 0x717BE0
	for (DynamicVectorClass<int> * const voices : {&VoiceSelect, &VoiceSelectEnslaved, &VoiceSelectDeactivated,
		     &VoiceMove, &VoiceAttack, &VoiceSpecialAttack, &VoiceDie, &VoiceFeedback, &MoveSound, &DieSound}) {
		voices->ConstructNoInit(); // +0x414 to +0x510; 0x717BD0
	}
	DebrisAnims.ConstructNoInit();          // +0x5C4; 0x717BF0
	Prerequisite.ConstructNoInit();         // +0x638; 0x717BD0
	PrerequisiteOverride.ConstructNoInit(); // +0x654; 0x717BD0
	CameoFile[0] = '\0';    // +0x6D6
	AltCameoFile[0] = '\0'; // +0x6F5
	Explosion.ConstructNoInit();   // +0x72C; 0x717BF0
	DestroyAnim.ConstructNoInit(); // +0x748; 0x717BF0
	// 0x717C70 with 0 and null, then TypeList's vtable, over the two lists
	// Load has just read: a loaded type has neither (kept quirk).
	SavedLists::Drop(DamageParticleSystems); // +0x778
	SavedLists::Drop(DestroyParticleSystems); // +0x794
	TurretAnimData = TurretControl{2, 1, 1, 1, false}; // +0xCA4
	BarrelAnimData = TurretControl{2, 1, 1, 1, false}; // +0xCB8
	// (Then the four vtable words.) Into Array (0xA8EB00) unless it is
	// there: the search and DynamicVectorClass::AddItem inlined.
	if (Array.FindItemIndex(this) < 0) {
		Array.AddItem(this);
	}
}

#include "convert/colorscheme.h"

// gamemd 0x717840 TechnoTypeClass::GeneratePalettes() (?)
void TechnoTypeClass::GeneratePalettes()
{
	for (int i = 0; i < Array.Count; ++i) { // 0xA8EB10, re-read each time
		TechnoTypeClass * const type = Array.Items[i]; // 0xA8EB04
		if (type->PaletteFile[0] != '\0') { // +0xDD0
			type->Palette = ColorScheme::GeneratePalette(type->PaletteFile); // 0x6263D0; +0xDF0
		}
	}
}
