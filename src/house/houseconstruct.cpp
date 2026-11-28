// The house's constructor (wave 19a, foundation pass).

#include "house/houseclass.h"

#include "aircrafttype/aircrafttypeclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "game/globals.h"
#include "house/connectionpointclass.h"
#include "housetype/housetypeclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "object/pointerexpirednotification.h"
#include "platform/storage.h"
#include "rules/rulesclass.h"
#include "runtime/fixes.h"
#include "runtime/fpu.h"
#include "runtime/gamenew.h"
#include "scenario/scenarioclass.h"
#include "super/superclass.h"
#include "super/superweapontypeclass.h"
#include "unittype/unittypeclass.h"

#include <cstring>
#include <new>

int HouseClass::ArrayCapacity = 0;      // 0xA80230
bool HouseClass::ArrayAllocated = false; // 0xA80235

namespace {

// The interface of the house's connection point,
// {56272740-89BB-11D1-B707-00A024DDAFD1} (0x7E9550).
ClassID const HousePointId{0x56272740u, 0x89BB, 0x11D1, {0xB7, 0x07, 0x00, 0xA0, 0x24, 0xDD, 0xAF, 0xD1}};
// IID_IConnectionPoint, {B196B286-BAB4-101A-B69C-00AA00341D07} (0x7F7CC0).
ClassID const ConnectionPointId{0xB196B286u, 0xBAB4, 0x101A, {0xB6, 0x9C, 0x00, 0xAA, 0x00, 0x34, 0x1D, 0x07}};

// DynamicVectorClass<HouseClass *>::AddItem in line on HouseClass::Array
// (0xA80228), over the words the model keeps of it: appended while there
// is room; a full array grows by its step (10, 0xA8023C) through
// SetCapacity (slot 2) only when its block is its own or it has none (a
// lent block that is full leaves the house out); false then. The model's
// SetCapacity: a new zeroed block of the new capacity, the counted houses
// moved in, an own old block freed. (An array lent without a capacity is
// taken as none: its counted houses are moved into a block of its own.)
bool Append_To_Array(HouseClass * house)
{
	if (HouseClass::ArrayCapacity <= HouseClass::ArrayCount) {
		if (!HouseClass::ArrayAllocated && HouseClass::ArrayCapacity != 0) {
			return false;
		}
		int const capacity = HouseClass::ArrayCapacity + 10;
		HouseClass ** const items = new (std::nothrow) HouseClass *[capacity]();
		if (items == nullptr) {
			return false;
		}
		for (int i = 0; i < HouseClass::ArrayCount && HouseClass::ArrayItems != nullptr; ++i) {
			items[i] = HouseClass::ArrayItems[i];
		}
		if (HouseClass::ArrayAllocated) {
			delete[] HouseClass::ArrayItems;
		}
		HouseClass::ArrayItems = items;
		HouseClass::ArrayCapacity = capacity;
		HouseClass::ArrayAllocated = true;
	}
	HouseClass::ArrayItems[HouseClass::ArrayCount++] = house;
	return true;
}

} // namespace

// gamemd 0x4F54A0 HouseClass::HouseClass(HouseTypeClass *)
// The words the model does not declare are zeroed there too: the byte
// +0x243 (HasBeenSpied), +0x2E4 (StolenBuildingsCredits), the bytes
// +0x53D5..+0x53D7, +0x56F4
// (CurrentDropshipIndex) and +0x16080; the timers' clock words but
// AttackTimer's, ZoneInfos (+0x549C), StartPoint and Team are not written.
HouseClass::HouseClass(HouseTypeClass * type)
	: AbstractClass() // 0x410170
{
	int const now = Unsorted::CurrentFrame; // 0xA8ED84, read anew for each timer
	ArrayIndex = -1; // +0x30
	Type = type;     // +0x34
	// RelatedTags (+0x38), the eleven building lists (+0x50 .. +0x140),
	// StartingUnits (+0x16C), Supers (+0x254), AngerNodes (+0x5604),
	// ScoutNodes (+0x561C) and WaypointPath (+0x16064): VectorClass's
	// (0, null) constructor (0x510640, 0x510550, 0x510690, 0x510500,
	// 0x5106E0, 0x510780, 0x5105F0), then a growth of 10 and none
	// counted: the members' own construction.
	CountResourceGatherers = 0;    // +0x158
	CountResourceDestinations = 0; // +0x15C
	CountWarfactories = 0;         // +0x160
	InfantrySelfHeal = 0;          // +0x164
	UnitsSelfHeal = 0;             // +0x168
	AIDifficulty = ScenarioClass::Instance->Difficulty2; // Scenario (0xA8B230) +0x610
	FirepowerMultiplier = 1.0;     // +0x188
	GroundspeedMultiplier = 1.0;   // +0x190
	AirspeedMultiplier = 1.0;      // +0x198
	ArmorMultiplier = 1.0;         // +0x1A0
	ROFMultiplier = 1.0;           // +0x1A8
	CostMultiplier = 1.0;          // +0x1B0
	BuildTimeMultiplier = 1.0;     // +0x1B8
	RepairDelay = 0.0;             // +0x1C0
	BuildDelay = 0.0;              // +0x1C8
	IQLevel = 0;                   // +0x1D0
	TechLevel = 1;                 // +0x1D4
	AltAllies = 0;                 // +0x1D8
	StartingCredits = 0;           // +0x1DC
	StartingEdge = -1;             // +0x1E0
	AIState_1E4 = 0;               // +0x1E4
	IsHumanPlayer = false;         // +0x1EC
	IsInPlayerControl = false;     // +0x1ED
	Production = false;            // +0x1EE
	AutocreateAllowed = false;     // +0x1EF
	NodeLogic_1F0 = true;          // +0x1F0
	ShipYardConst_1F1 = false;     // +0x1F1
	AITriggersActive = false;      // +0x1F2
	AutoBaseBuilding = false;      // +0x1F3
	DiscoveredByPlayer = false;    // +0x1F4
	Defeated = false;              // +0x1F5
	IsGameOver = false;            // +0x1F6
	IsWinner = false;              // +0x1F7
	IsLoser = false;               // +0x1F8
	CiviliansEvacuated = false;    // +0x1F9
	FirestormActive = false;       // +0x1FA
	HasThreatNode = false;         // +0x1FB
	RecheckTechTree = true;        // +0x1FC
	IPAddress = 0;                 // +0x200
	TournamentTeamID = 0;          // +0x204
	LostConnection = false;        // +0x208
	SelectedPathIndex = -1;        // +0x20C
	Visionary = 0;                 // +0x240
	MapIsClear = false;            // +0x241
	IsTiberiumShort = false;       // +0x242
	HasBeenThieved = false;        // +0x244
	Repairing = false;             // +0x245
	IsBuiltSomething = false;      // +0x246
	IsResigner = false;            // +0x247
	IsGiverUpper = false;          // +0x248
	AllToHunt = false;             // +0x249
	IsParanoid = false;            // +0x24A
	IsToLook = true;               // +0x24B
	IQLevel2 = IQLevel;            // +0x24C, read back from +0x1D0
	AIMode = 0;                    // +0x250
	LastBuiltBuildingType = -1;    // +0x26C
	LastBuiltInfantryType = -1;    // +0x270
	LastBuiltAircraftType = -1;    // +0x274
	LastBuiltVehicleType = -1;     // +0x278
	AllowWinBlocks = 0;            // +0x27C
	// Five timers started now with nothing left.
	RepairTimer.StartTime = now;        // +0x280
	RepairTimer.TimeLeft = 0;
	AlertTimer.StartTime = now;         // +0x28C
	AlertTimer.TimeLeft = 0;
	BorrowedTime.StartTime = now;       // +0x298
	BorrowedTime.TimeLeft = 0;
	PowerBlackoutTimer.StartTime = now; // +0x2A4
	PowerBlackoutTimer.TimeLeft = 0;
	RadarBlackoutTimer.StartTime = now; // +0x2B0
	RadarBlackoutTimer.TimeLeft = 0;
	Side2TechInfiltrated = false;  // +0x2BC
	Side1TechInfiltrated = false;  // +0x2BD
	Side0TechInfiltrated = false;  // +0x2BE
	BarracksInfiltrated = false;   // +0x2BF
	WarFactoryInfiltrated = false; // +0x2C0
	InfantryAltOwner = 0;          // +0x2C4
	UnitAltOwner = 0;              // +0x2C8
	AircraftAltOwner = 0;          // +0x2CC
	BuildingAltOwner = 0;          // +0x2D0
	AirportDocks = 0;              // +0x2D4
	PoweredUnitCenters = 0;        // +0x2D8
	CreditsSpent = 0;              // +0x2DC
	HarvestedCredits = 0;          // +0x2E0
	OwnedUnits = 0;                // +0x2E8
	OwnedNavy = 0;                 // +0x2EC
	OwnedBuildings = 0;            // +0x2F0
	OwnedInfantry = 0;             // +0x2F4
	OwnedAircraft = 0;             // +0x2F8
	// OwnedTiberium and OwnedWeed (+0x2FC, +0x314): StorageClass's
	// constructor (0x6C95E0); the ten trackers (+0x328 .. +0x4B70):
	// UnitTrackerClass's (0x748FD0): the members' own.
	Balance = 0;                   // +0x30C
	TotalStorage = 0;              // +0x310
	NumAirpads = 0;                // +0x5378
	NumBarracks = 0;               // +0x537C
	NumWarFactories = 0;           // +0x5380
	NumConYards = 0;               // +0x5384
	NumShipyards = 0;              // +0x5388
	NumOrePurifiers = 0;           // +0x538C
	CostInfantryMult = 1.0f;       // +0x5390
	CostUnitsMult = 1.0f;          // +0x5394
	CostAircraftMult = 1.0f;       // +0x5398
	CostBuildingsMult = 1.0f;      // +0x539C
	CostDefensesMult = 1.0f;       // +0x53A0
	PowerOutput = 0;               // +0x53A4
	PowerDrain = 0;                // +0x53A8
	Primary_ForAircraft = nullptr;  // +0x53AC
	Primary_ForInfantry = nullptr;  // +0x53B0
	Primary_ForVehicles = nullptr;  // +0x53B4
	Primary_ForShips = nullptr;     // +0x53B8
	Primary_ForBuildings = nullptr; // +0x53BC
	Primary_Unused1 = nullptr;      // +0x53C0
	Primary_Unused2 = nullptr;      // +0x53C4
	Primary_Unused3 = nullptr;      // +0x53C8
	Primary_ForDefenses = nullptr;  // +0x53CC
	AircraftType_53D0 = 0;         // +0x53D0
	InfantryType_53D1 = 0;         // +0x53D1
	VehicleType_53D2 = 0;          // +0x53D2
	ShipType_53D3 = 0;             // +0x53D3
	BuildingType_53D4 = 0;         // +0x53D4
	DefenseType_53D8 = 0;          // +0x53D8
	OurFlagCarrier = nullptr;      // +0x53DC
	OurFlagCoords = CellStruct{0, 0}; // +0x53E0, two halves
	TotalKilledUnits = 0;          // +0x5434
	TotalKilledBuildings = 0;      // +0x5488
	WhoLastHurtMe = -1;            // +0x548C
	BaseSpawnCell = CellStruct{0, 0}; // +0x5490: the zero cell 0xA8EF98
	BaseCenter = CellStruct{0, 0};    // +0x5494: the same
	Radius = 0;                    // +0x5498
	LATime = 0;                    // +0x54D8
	LAEnemy = -1;                  // +0x54DC
	ToCapture = nullptr;           // +0x54E0
	RadarVisibleTo = 0;            // +0x54E4
	PointTotal = 0;                // +0x54E8
	PreferredTargetType = 1;       // +0x54EC
	PreferredTargetCell = CellStruct{0, 0};     // +0x54F0
	PreferredDefensiveCell = CellStruct{0, 0};  // +0x54F4
	PreferredDefensiveCell2 = CellStruct{0, 0}; // +0x54F8
	PreferredDefensiveCellStartTime = -100;     // +0x54FC
	// The twelve counters (+0x5500 .. +0x55DC): CounterClass's constructor
	// (0x49F9B0), the members' own.
	AttackTimer.StartTime = now;   // +0x55F0 (started again below)
	AttackTimer.TimeLeft = 0;      // +0x55F8
	InitialAttackDelay = 0;        // +0x55FC
	EnemyHouseIndex = -1;          // +0x5600
	AITimer.StartTime = now;       // +0x5634
	AITimer.TimeLeft = 0;
	Unknown_Timer_5640.StartTime = now; // +0x5640
	Unknown_Timer_5640.TimeLeft = 0;
	ProducingBuildingTypeIndex = -1;  // +0x564C
	ProducingUnitTypeIndex = -1;      // +0x5650
	ProducingInfantryTypeIndex = -1;  // +0x5654
	ProducingAircraftTypeIndex = -1;  // +0x5658
	RatioAITriggerTeam = 100;      // +0x565C
	RatioTeamAircraft = 75;        // +0x5660
	RatioTeamInfantry = 75;        // +0x5664
	RatioTeamBuildings = 75;       // +0x5668
	BaseDefenseTeamCount = 0;      // +0x566C
	// The three drop ships (+0x5670): DropshipStruct's constructor
	// (0x4B69B0), the members' own.
	CurrentDropshipIndex = 0;               // +0x56F4
	HasCloakingRanges = 0;                  // +0x56F8
	Color = ColorStruct{0, 0, 0};           // +0x56F9
	LaserColor = ColorStruct{255, 255, 255}; // +0x56FC
	// Base (+0x5700): BaseClass's constructor (0x42E6F0), the member's own.
	RecheckPower = true;           // +0x5778
	RecheckRadar = true;           // +0x5779
	SpySatActive = false;          // +0x577A
	IsBeingDrained = false;        // +0x577B
	Edge = 0;                      // +0x577C
	EMPTarget = CellStruct{0, 0};  // +0x5780
	NukeTarget = CellStruct{0, 0}; // +0x5784
	Allies = 0;                    // +0x5788
	// Rules' DamageDelay (+0x16B0) times 900.0 (0x7E27F8), to an int
	// (0x7C5F00).
	DamageDelayTimer.TimeLeft = FPU::Ftol(FPU::Chop_Multiply(RulesClass::Instance->DamageDelay, 900.0)); // +0x5794
	DamageDelayTimer.StartTime = now; // +0x578C
	TeamDelayTimer.StartTime = now;   // +0x5798
	TeamDelayTimer.TimeLeft = 1;
	TriggerDelayTimer.StartTime = now; // +0x57A4
	TriggerDelayTimer.TimeLeft = 0;
	SpeakAttackDelayTimer.StartTime = now; // +0x57B0
	SpeakAttackDelayTimer.TimeLeft = 1;
	SpeakPowerDelayTimer.StartTime = now;  // +0x57BC
	SpeakPowerDelayTimer.TimeLeft = 1;
	SpeakMoneyDelayTimer.StartTime = now;  // +0x57C8
	SpeakMoneyDelayTimer.TimeLeft = 1;
	SpeakMaxedDelayTimer.StartTime = now;  // +0x57D4
	SpeakMaxedDelayTimer.TimeLeft = 1;
	AIGeneral = nullptr;           // +0x57E0
	PlainName[0] = 0;              // +0x15FF4
	UINameString[0] = 0;           // +0x16009
	ColorSchemeIndex = 0;          // +0x16054
	PlanningGrid = nullptr;        // +0x16060
	unknown_1607C = nullptr;       // +0x1607C
	unused_16088 = 1.0;            // +0x16088
	unused_16090 = 1.0;            // +0x16090
	PredictionEnemyArmor = 0.33f;     // +0x1609C (0x3EA8F5C3)
	PredictionEnemyAir = 0.33f;       // +0x160A0
	PredictionEnemyInfantry = 0.33f;  // +0x160A4
	TotalOwnedInfantryCost = 0;    // +0x160A8
	TotalOwnedVehicleCost = 0;     // +0x160AC
	TotalOwnedAircraftCost = 0;    // +0x160B0
	PowerSurplus = 0;              // +0x160B4

	// The empty string (0x889F64) through a 32-byte stack buffer
	// (strncpy of 0x1F, the last byte cleared) into UINameString: its
	// first 32 bytes zero. The buffer is used again for PlainName below.
	char name[32];
	std::strncpy(name, "", 0x1F); // 0x7C91D0
	name[0x1F] = 0;
	std::memcpy(UINameString, name, 32);
	UIName[0] = 0;                 // +0x1602A
	Create_ID();                   // 0x410230, through the interface at +0x04
	if (Type != nullptr) {
		ColorSchemeIndex = Type->ColorSchemeIndex; // type +0xC0
	}

	// The five notification lists (each DynamicVectorClass::AddItem in
	// line): invalid types, factories, waypoints, tags and objects.
	PointerExpiredNotification::NotifyInvalidType.Array.AddItem(this);     // 0xB0F670
	PointerExpiredNotification::NotifyInvalidFactory.Array.AddItem(this);  // 0xB0F640
	PointerExpiredNotification::NotifyInvalidWaypoint.Array.AddItem(this); // 0xB0F5F0
	PointerExpiredNotification::NotifyInvalidTag.Array.AddItem(this);      // 0xB0F618
	PointerExpiredNotification::NotifyInvalidObject.Array.AddItem(this);   // 0xB0F720

	ArrayIndex = ArrayCount; // 0xA80238
	// With a type, every house there is and this one get an anger node of
	// 0 and a scout node (not preferred) for each other, in this order;
	// the count is read anew each step (the house is not listed yet). The
	// scout records' padding bytes are stale stack words there.
	if (type != nullptr) {
		for (int i = 0; i < ArrayCount; ++i) {
			ArrayItems[i]->AngerNodes.AddItem(AngerStruct{this, 0}); // +0x5604
			AngerNodes.AddItem(AngerStruct{ArrayItems[i], 0});
			ArrayItems[i]->ScoutNodes.AddItem(ScoutStruct{this, false}); // +0x561C
			ScoutNodes.AddItem(ScoutStruct{ArrayItems[i], false});
		}
	}
	Append_To_Array(this);

	std::memset(ThreatPosedEstimates, 0, sizeof ThreatPosedEstimates); // +0x57E4, 0x4204 words
	// One superweapon per superweapon type (operator new(0x80) and
	// 0x6CAF90); a failed allocation is listed as null.
	for (int i = 0; i < SuperWeaponTypeClass::ArrayCount; ++i) { // 0xA8E340, read anew each step
		Supers.AddItem(GameNew<SuperClass>(SuperWeaponTypeClass::ArrayItems[i], this)); // 0xA8E334
	}
	std::memset(KilledUnitsOfHouses, 0, sizeof KilledUnitsOfHouses);         // +0x53E4, 20 words
	std::memset(KilledBuildingsOfHouses, 0, sizeof KilledBuildingsOfHouses); // +0x5438, 20 words
	if (type != nullptr) {
		// The type's ID (+0x24) through the buffer (strncpy of 20, the
		// 21st byte cleared) into PlainName's 21 bytes.
		std::strncpy(name, type->ID, 0x14);
		name[0x14] = 0;
		std::memcpy(PlainName, name, 21);
		// wcscpy (0x7CA489) of the type's UIName (+0x60): a name over 20
		// characters copies on into ColorSchemeIndex and what follows.
		WideChar const * const source = type->UIName;
		if constexpr (Fixes::Enabled) {
			// FIX HouseUINameUnbounded: the executable copies the type's
			// UIName unbounded (past the 21 units into ColorSchemeIndex and
			// what follows) and through a null one (a fault); this copies at
			// most 20 characters and the terminator, a null UIName as the
			// empty string.
			int length = 0;
			if (source != nullptr) {
				while (length < 20 && source[length] != 0) {
					UIName[length] = source[length];
					++length;
				}
			}
			UIName[length] = 0;
		} else {
			WideChar * const target = UIName; // +0x1602A
			int i = 0;
			while ((target[i] = source[i]) != 0) {
				++i;
			}
		}
	}
	std::memset(ThreatPosedEstimates, 0, sizeof ThreatPosedEstimates); // again
	AltAllies |= 1u << (ArrayIndex & 31); // +0x1D8; the shift count is taken mod 32 (shl)

	// AttackTimer started again: a random 450..1800 (the scenario's
	// generator, Scenario +0x218, 0x65C7E0) times Rules' AttackDelay
	// (+0x10A8), to an int (0x7C5F00), as the time left and as
	// InitialAttackDelay. Its clock word gets the stack word after the
	// name buffer's first: bytes 4..7 of the buffer (the type ID's bytes 4
	// to 7, zero past its end; zero without a type).
	int const draw = ScenarioClass::Instance->Random.RandomRanged(450, 1800);
	int const delay = FPU::Ftol(FPU::Chop_Multiply(static_cast<double>(draw), RulesClass::Instance->AttackDelay));
	AttackTimer.StartTime = Unsorted::CurrentFrame; // +0x55F0
	int clock = 0;
	std::memcpy(&clock, name + 4, 4);
	AttackTimer.Clock = clock;     // +0x55F4
	AttackTimer.TimeLeft = delay;  // +0x55F8
	InitialAttackDelay = delay;    // +0x55FC

	// The trackers sized to the type counts (UnitTrackerClass::
	// PopulateUnitCount, 0x749060); the crates' to 19.
	BuiltAircraftTypes.PopulateUnitCount(AircraftTypeClass::Array.Count);   // 0xA8B228
	BuiltInfantryTypes.PopulateUnitCount(InfantryTypeClass::Array.Count);   // 0xA8E358
	BuiltUnitTypes.PopulateUnitCount(UnitTypeClass::Array.Count);           // 0xA83CF0
	BuiltBuildingTypes.PopulateUnitCount(BuildingTypeClass::Array.Count);   // 0xA83C78
	KilledAircraftTypes.PopulateUnitCount(AircraftTypeClass::Array.Count);
	KilledInfantryTypes.PopulateUnitCount(InfantryTypeClass::Array.Count);
	KilledUnitTypes.PopulateUnitCount(UnitTypeClass::Array.Count);
	KilledBuildingTypes.PopulateUnitCount(BuildingTypeClass::Array.Count);
	CapturedBuildings.PopulateUnitCount(BuildingTypeClass::Array.Count);
	CollectedCrates.PopulateUnitCount(19);

	for (WaypointPathClass *& path : PlanningPaths) { // +0x210, 12 words
		path = nullptr;
	}
	if (type != nullptr) {
		HasThreatNode = true; // +0x1FB
	}
	SideIndex = -1; // +0x1E8
	if (Type != nullptr) {
		int const side = Type->SideIndex; // type +0xBC
		if (side == 0 || side == 1 || side == 2) {
			SideIndex = side;
		}
	}

	// The connection point: the house asks itself for IUnknown (0x4F6830,
	// called directly; a reference), makes the point for 0x7E9550 on it
	// (operator new(0x34), 0x4A0870; the point takes a reference of its
	// own), keeps it in unknown_1607C, asks it for IConnectionPoint (its
	// first reference) and lists that in WaypointPath (AddItem in line);
	// then lets go of its IUnknown (slot 2). A point that could not be
	// made (operator new answering null; the construction tests it) is
	// called through.
	void * unknown = nullptr;
	HouseClass::QueryInterface(Platform::UnknownId, &unknown);
	auto * const container = static_cast<AbstractClass *>(unknown);
	ConnectionPointClass * const point = new (std::nothrow) ConnectionPointClass(HousePointId, container);
	unknown_1607C = point;
	bool made = true;
	if constexpr (Fixes::Enabled) {
		// FIX HouseConnectionPointNotMade: the executable calls
		// QueryInterface (slot 0) through a point that could not be made
		// (a fault); this lists none then.
		made = point != nullptr;
	}
	if (made) {
		void * connected = nullptr;
		point->QueryInterface(ConnectionPointId, &connected); // slot 0
		WaypointPath.AddItem(static_cast<IConnectionPoint *>(connected));
	}
	container->Release();
}
