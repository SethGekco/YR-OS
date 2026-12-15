#include "buildingtype/buildingtypeclass.h"

#include "game/globals.h"
#include "library/delta4.h"
#include "library/gamma1.h"
#include "library/gamma9.h"
#include "library/library.h"
#include "platform/stricmp.h"
#include "runtime/fixes.h"
#include "saveload/classids.h"
#include "types/technotypeclass.h"  // ClassID

// gamemd 0x4E7360 BuildingTypeClass::Array initializer (?)
// gamemd 0x4E73A0 BuildingTypeClass::Array exit routine (?)
DynamicVectorClass<BuildingTypeClass *> BuildingTypeClass::Array;
BuildingTypeClass **& BuildingTypeClass::ArrayItems = BuildingTypeClass::Array.Items;
int & BuildingTypeClass::ArrayCount = BuildingTypeClass::Array.Count;

#include "game/initialvalues.h"

// gamemd 0x45DD90 BuildingTypeClass::BuildingTypeClass(char const *)
BuildingTypeClass::BuildingTypeClass(char const * id)
	: TechnoTypeClass(id, 0) // 0x710AF0, speed type 0
	// VectorClass<CoordStruct>'s constructor in line (vtable 0x7E4638): a
	// block of one coordinate, owned (operator new 0x7C8E17).
	, DockingOffsets(1, nullptr)
{
	// The zero coordinate the executable keeps at 0x89C8D0 and the zero
	// rectangle at 0x89C8A0.
	CoordStruct const zero{InitialValues::g_89c8d0, InitialValues::g_89c8d4, InitialValues::g_89c8d8};
	ArrayIndex = -1;                     // +0xDF8
	FoundationData = nullptr;            // +0xDFC
	Buildup = nullptr;                   // +0xE00
	BuildupLoaded = false;               // +0xE04
	BuildCat = 0;                        // +0xE08
	HalfDamageSmokeLocation1 = zero;     // +0xE0C
	HalfDamageSmokeLocation2 = zero;     // +0xE18
	GateCloseDelay = 0.0;                // +0xE28
	LightVisibility = 5000;              // +0xE30
	LightIntensity = 0;
	LightRedTint = 1000000;              // +0xE38
	LightGreenTint = 1000000;
	LightBlueTint = 1000000;
	PrimaryFirePixelOffset = Point2D{0xFFFF, 0xFFFF};   // +0xE44
	SecondaryFirePixelOffset = Point2D{0xFFFF, 0xFFFF}; // +0xE4C
	ToOverlay = nullptr;                 // +0xE54
	ToTile = nullptr;
	BuildupSound = -1;                   // +0xE6C
	PackupSound = -1;
	CreateUnitSound = -1;
	UnitEnterSound = -1;
	UnitExitSound = -1;
	WorkingSound = -1;
	NotWorkingSound = -1;                // +0xE84
	FreeUnit = nullptr;                  // +0xEA0
	SecretInfantry = nullptr;
	SecretUnit = nullptr;
	SecretBuilding = nullptr;
	field_EB0 = -1;                      // +0xEB0
	Adjacent = 3;                        // +0xEB4
	Factory = AbstractType::None;        // +0xEB8 (0)
	TargetCoordOffset = CoordStruct{0, 0, 0}; // +0xEBC
	ExitCoord = CoordStruct{0, 0, 0};    // +0xEC8
	FoundationOutside = nullptr;         // +0xED4
	field_ED8 = 0;
	DeployFacing = 0x80;                 // +0xEDC
	Power = 0;                           // +0xEE0
	Drain = 0;
	ExtraPowerBonus = 0;
	ExtraPowerDrain = 0;
	Shape = Foundation::_1x1;            // +0xEF0
	Height = 2;                          // +0xEF4
	OccupyHeight = 2;
	MidPoint = 0;
	DoorStages = 0;                      // +0xF00
	Upgrades = 0;                        // +0x14E0
	DeployingAnim = nullptr;
	UnderDoorAnim = nullptr;
	Rubble = nullptr;
	RoofDeployingAnim = nullptr;
	UnderRoofDoorAnim = nullptr;
	DoorAnim = nullptr;                  // +0x150C
	SpecialZOverlay = nullptr;
	SpecialZOverlayZAdjust = 0;
	BibShape = nullptr;                  // +0x1518
	BibShapeLoaded = false;
	NormalZAdjust = 0;                   // +0x1520
	AntiAirValue = 0;
	AntiArmorValue = 0;
	AntiInfantryValue = 0;
	ZShapePointMove = Point2D{0, 0};     // +0x1530
	ImageBounds = RectangleStruct{InitialValues::g_89c8a0, InitialValues::g_89c8a4,
		InitialValues::g_89c8a8, InitialValues::g_89c8ac}; // +0x1538
	HoverPad = false;                    // +0x154E
	ExtraLight = 0;                      // +0x1548
	TogglePower = true;
	HasSpotlight = false;
	IsTemple = false;
	QueueingCell.X = 0;                  // +0x1618
	IsPlug = false;
	BaseNormal = true;                   // +0x154F
	EligibileForAllyBuilding = false;
	EligibleForDelayKill = false;
	NeedsEngineer = false;
	CaptureEvaEvent = -1;                // +0x1554
	ProduceCashStartup = 0;
	ProduceCashAmount = 0;
	ProduceCashDelay = 0;
	InfantryGainSelfHeal = 0;
	UnitsGainSelfHeal = 0;
	RefinerySmokeFrames = 0x19;          // +0x156C
	Bib = false;                         // +0x1570
	Wall = false;
	Capturable = false;
	Powered = false;
	PoweredSpecial = false;
	Overpowerable = false;
	Spyable = false;
	CanC4 = true;                        // +0x1577
	WantsExtraSpace = false;
	Unsellable = false;
	ClickRepairable = true;              // +0x157A
	CanBeOccupied = false;
	CanOccupyFire = false;
	MaxNumberOccupants = 0;              // +0x1580
	ShowOccupantPips = true;             // +0x1584
	QueueingCell.Y = 0;                  // +0x161C
	NumberImpassableRows = -1;           // +0x1620
	Radar = false;                       // +0x16A4 .. +0x16CD, one byte each
	SpySat = false;
	ChargeAnim = false;
	IsAnimDelayedFire = false;
	SiloDamage = false;
	UnitRepair = false;
	UnitReload = false;
	Bunker = false;
	Cloning = false;
	Grinding = false;
	UnitAbsorb = false;
	InfantryAbsorb = false;
	SecretLab = false;
	DoubleThick = false;
	Flat = false;
	DockUnload = false;
	Recoilless = false;
	HasStupidGuardMode = true;           // +0x16B5
	BridgeRepairHut = false;
	Gate = false;
	SAM = false;
	ConstructionYard = false;
	NukeSilo = false;
	Refinery = false;
	Weeder = false;
	WeaponsFactory = false;
	LaserFencePost = false;
	LaserFence = false;
	FirestormWall = false;
	Hospital = false;
	Armory = false;
	EMPulseCannon = false;
	TickTank = false;
	TurretAnimIsVoxel = false;
	BarrelAnimIsVoxel = false;
	CloakGenerator = false;
	SensorArray = false;
	ICBMLauncher = false;
	Artillary = false;
	Helipad = false;
	OrePurifier = false;
	FactoryPlant = false;                // +0x16CD
	InfantryCostBonus = 1.0f;            // +0x16D0
	UnitsCostBonus = 1.0f;
	AircraftCostBonus = 1.0f;
	BuildingsCostBonus = 1.0f;
	DefensesCostBonus = 1.0f;
	GDIBarracks = false;                 // +0x16E4
	NODBarracks = false;
	YuriBarracks = false;
	ChargedAnimTime = 999.0f;            // +0x16E8 (0x4479C000)
	DelayedFireDelay = 0;
	SuperWeapon = -1;                    // +0x16F0
	SuperWeapon2 = -1;
	GateStages = 9;                      // +0x16F8
	PowersUpToLevel = -1;
	DamagedDoor = false;                 // +0x1700
	InvisibleInGame = false;
	TerrainPalette = false;
	PlaceAnywhere = false;
	ExtraDamageStage = true;             // +0x1704
	AIBuildThis = false;
	IsBaseDefense = false;
	CloakRadiusInCells = 0x14;           // +0x1707
	ConcentricRadialIndicator = false;
	PsychicDetectionRadius = 0;          // +0x170C
	BarrelStartPitch = 0x40;             // +0x1710
	DemandLoad = false;                  // +0x1760
	DemandLoadBuildup = false;
	FreeBuildup = false;
	IsThreatRatingNode = false;
	PrimaryFireDualOffset = false;
	ProtectWithWall = false;
	CanHideThings = true;                // +0x1766
	CrateBeneath = false;
	LeaveRubble = false;
	CrateBeneathIsMoney = false;         // +0x1769
	NumberOfDocks = 1;                   // +0x1780
	Create_ID(); // 0x410230
	Array.AddItem(this); // 0xA83C68, inline AddItem
	// The search is inlined: the first entry that is this type.
	ArrayIndex = -1;
	for (int i = 0; i < Array.Count; ++i) {
		if (Array.Items[i] == this) {
			ArrayIndex = i;
			break;
		}
	}
	// The state frames: the first frame 0, one frame, no delay. Quirk kept:
	// state 3 (+0xF28) is skipped; it keeps what the allocator gave it in
	// the original, 0 here (the member initializer).
	static int const states[5] = {0, 1, 2, 4, 5};
	for (int state : states) {
		BuildingAnimFrame[state].Start = 0;
		BuildingAnimFrame[state].Count = 1;
		BuildingAnimFrame[state].Duration = 0;
	}
	// The 21 animations (+0xF4C, 0x44 bytes each): every word cleared, then
	// Powered set and the other three flags cleared.
	for (BuildingAnimData & anim : BuildingAnim) {
		anim = BuildingAnimData{};
		anim.Powered = true;
	}
	BuildupFile[0] = '\0';               // +0xE5C
	PowersUpBuilding[0] = '\0';          // +0xE88
	TheaterSpecificID[0] = '\0';         // +0x176A
	VoxelBarrelFile[0] = '\0';           // +0x1714
	Trainable = false;                   // +0xC8E
	DeployingAnimLoaded = false;         // +0x14E8
	UnderDoorAnimLoaded = false;
	RubbleLoaded = false;
	RoofDeployingAnimLoaded = false;
	UnderRoofDoorAnimLoaded = false;     // +0x1508
	for (Point2D & flash : MuzzleFlash) { // +0x1588
		flash = Point2D{zero.X, zero.Y};
	}
	for (Point2D & offset : DamageFireOffset) { // +0x15D8
		offset = Point2D{zero.X, zero.Y};
	}
	for (int i = 0; i < 8; ++i) {
		RemoveOccupy[i] = Point2D{0xFFFF, 0xFFFF}; // +0x1624
		AddOccupy[i] = Point2D{0xFFFF, 0xFFFF};    // +0x1664
	}
	// The one dock offset is cleared through Items unchecked (through null
	// when its allocation failed).
	if constexpr (Fixes::Enabled) {
		// FIX BuildingTypeDockNoMemory: the executable clears the dock
		// offset through the null storage of a failed allocation (a
		// fault); this leaves nothing to clear.
		if (DockingOffsets.Items != nullptr) {
			DockingOffsets.Items[0] = CoordStruct{0, 0, 0};
		}
	} else {
		DockingOffsets.Items[0] = CoordStruct{0, 0, 0};
	}
	ImmuneToPsionics = true;             // +0xD35
	ImmuneToPsionicWeapons = true;       // +0xD36
	ImmuneToPoison = false;              // +0xD3B
	Parasiteable = false;                // +0xD38
	Organic = false;                     // +0xD97
	ConsideredAircraft = false;          // +0xD96
	Bunkerable = false;                  // +0xD2E
}

// gamemd 0x45E580 BuildingTypeClass::~BuildingTypeClass()
// gamemd 0x465DC0 BuildingTypeClass::~BuildingTypeClass() (deleting)
BuildingTypeClass::~BuildingTypeClass()
{
	// A shape the type loaded itself goes back to operator delete
	// (0x7C8B3D), in this order.
	auto const release = [](SHPStruct *& shape, bool & loaded) {
		if (loaded && shape != nullptr) {
			::operator delete(static_cast<void *>(shape));
			shape = nullptr;
			loaded = false;
		}
	};
	release(Buildup, BuildupLoaded);                     // +0xE00, +0xE04
	release(BibShape, BibShapeLoaded);                   // +0x1518, +0x151C
	release(DeployingAnim, DeployingAnimLoaded);         // +0x14E4
	release(UnderDoorAnim, UnderDoorAnimLoaded);         // +0x14EC
	release(Rubble, RubbleLoaded);                       // +0x14F4
	release(RoofDeployingAnim, RoofDeployingAnimLoaded); // +0x14FC
	release(UnderRoofDoorAnim, UnderRoofDoorAnimLoaded); // +0x1504
	AbstractClass::AnnounceExpiredPointer(this, true); // 0x7258D0
	// Array's search (its slot 4) and DynamicVectorClass::RemoveItem
	// inlined (0xA83C68).
	BuildingTypeClass * const self = this;
	int const index = Array.FindItemIndex(self);
	if (index != -1 && index < Array.Count) {
		Array.RemoveItem(index);
	}
	// DockingOffsets (+0x1784, its VectorClass destructor in line), then
	// TechnoTypeClass::~TechnoTypeClass (0x711AE0); the deleting variant
	// 0x465DC0 frees the block when bit 0 of its argument is set.
}

#include "runtime/gamenew.h"

// gamemd 0x4653C0 BuildingTypeClass::FindOrAllocate(char const *)
BuildingTypeClass * BuildingTypeClass::FindOrAllocate(char const * name)
{
	// The two names that mean no type: the strings at 0x817474 and
	// 0x817694.
	if (Platform_Stricmp("<none>", name) == 0 || Platform_Stricmp("none", name) == 0) {
		return nullptr;
	}
	for (int i = 0; i < Array.Count; ++i) { // 0xA83C78
		if (Platform_Stricmp(Array.Items[i]->ID, name) == 0) { // +0x24
			return Array.Items[i];
		}
	}
	return GameNew<BuildingTypeClass>(name); // 0x1798 bytes; 0x45DD90
}

// gamemd 0x466000 BuildingTypeClass::FindOrAllocateIn(char const *, DynamicVectorClass<BuildingTypeClass *> const &) (?)
BuildingTypeClass * BuildingTypeClass::FindOrAllocateIn(char const * name,
	DynamicVectorClass<BuildingTypeClass *> const & array)
{
	if (Platform_Stricmp("<none>", name) == 0 || Platform_Stricmp("none", name) == 0) { // 0x817474, 0x817694
		return nullptr;
	}
	for (int i = 0; i < array.Count; ++i) { // +0x10, +0x04
		if (Platform_Stricmp(array.Items[i]->ID, name) == 0) { // +0x24
			return array.Items[i];
		}
	}
	return GameNew<BuildingTypeClass>(name);
}

namespace {

// The executable's tables, one entry per Foundation value, read from
// re/gamemd-spawn.exe at the addresses given.
int const FoundationWidths[22] = { // 0x8192B8
	1, 2, 1, 2, 2, 3, 3, 3, 4, 3, 1, 3, 4, 1, 1, 2, 2, 5, 4, 3, 6, 0,
};
int const FoundationHeights[22] = { // 0x819310
	1, 1, 2, 2, 3, 2, 3, 5, 2, 3, 3, 1, 3, 4, 5, 6, 5, 3, 4, 4, 4, 0,
};

} // namespace

// gamemd 0x45EC90 BuildingTypeClass::GetFoundationWidth() const
int BuildingTypeClass::GetFoundationWidth() const
{
	if constexpr (Library::Points) {
		// LIBRARY Gamma1 Foundation=Custom (Ares 0.1).
		if (int const custom = Library::Gamma1::Custom_Width(this)) {
			return custom;
		}
	}
	// The index is not checked; the parser only ever stores a listed value.
	return FoundationWidths[static_cast<int>(Shape)];
}

// gamemd 0x45ECA0 BuildingTypeClass::GetFoundationHeight(bool) const
int BuildingTypeClass::GetFoundationHeight(bool includeBib) const
{
	if constexpr (Library::Points) {
		// LIBRARY Gamma1 Foundation=Custom (Ares 0.1).
		if (int const custom = Library::Gamma1::Custom_Height(this)) {
			return includeBib && Bib ? custom + 1 : custom;
		}
	}
	if (includeBib && Bib) {
		return FoundationHeights[static_cast<int>(Shape)] + 1;
	}
	return FoundationHeights[static_cast<int>(Shape)];
}

// gamemd 0x45E7B0 BuildingTypeClass::FindIndex(char const *)
int BuildingTypeClass::FindIndex(char const * id)
{
	if (id != nullptr) {
		for (int i = 0; i < ArrayCount; ++i) {
			if (Platform_Stricmp(ArrayItems[i]->ID, id) == 0) {
				return i;
			}
		}
	}
	return -1;
}

// gamemd 0x465AF0 BuildingTypeClass::ClearBuildUp()
void BuildingTypeClass::ClearBuildUp()
{
	// The shape block goes back to operator delete.
	if (FreeBuildup && Buildup != nullptr) {
		::operator delete(static_cast<void *>(Buildup));
		Buildup = nullptr;
		BuildupLoaded = false;
	}
}

// gamemd 0x465D40 BuildingTypeClass::IsVehicle()
bool BuildingTypeClass::IsVehicle() const
{
	if constexpr (Library::Points) {
		// LIBRARY Delta4 ConsideredVehicle= (Phobos 0.4).
		int const considered = Library::Delta4::Considered_Vehicle(this);
		if (considered >= 0) {
			return considered != 0;
		}
	}
	if constexpr (Library::Points) {
		// LIBRARY Gamma1 Foundation=Custom (Ares 0.1).
		if (Library::Gamma1::Custom_Width(this) != 0) {
			return UndeploysInto != nullptr && Library::Gamma1::Custom_Width(this) == 1
				&& Library::Gamma1::Custom_Height(this) == 1;
		}
	}
	// A building that unpacks into a vehicle and sits on one cell (both
	// foundation tables read 1 for its Foundation).
	if (UndeploysInto != nullptr && FoundationWidths[static_cast<int>(Shape)] == 1
		&& FoundationHeights[static_cast<int>(Shape)] == 1) {
		return true;
	}
	return false;
}

// gamemd 0x45EC20 BuildingTypeClass::GetFoundationData(bool) const
CellStruct * BuildingTypeClass::GetFoundationData(bool includeBib) const
{
	(void)includeBib; // the executable's body ignores it
	// The fallback is a function-local static of the executable at
	// 0x89C8E8, initialized on the first call to the terminator alone.
	// gamemd 0x45EC80 BuildingTypeClass::GetFoundationData terminator exit routine (?)
	// (the destructor the static registers with atexit is a lone `ret`)
	static CellStruct terminator[1] = {{0x7FFF, 0x7FFF}};
	if (FoundationData == nullptr) {
		return terminator;
	}
	return FoundationData;
}

// gamemd 0x464AF0 BuildingTypeClass::Dimension2(CoordStruct *) const
CoordStruct * BuildingTypeClass::Dimension2(CoordStruct * result) const
{
	// The foundation tables are read directly, without the bib (the
	// LevelHeight the executable multiplies with is its third copy, at
	// 0x89DDB8, set by 0x45B070 from the same cell geometry).
	result->X = FoundationWidths[static_cast<int>(Shape)] << 8;
	result->Y = FoundationHeights[static_cast<int>(Shape)] << 8;
	result->Z = Height * Unsorted::LevelHeight;
	if constexpr (Library::Points) {
		// LIBRARY Gamma1 Foundation=Custom (Ares 0.1).
		if (int const custom = Library::Gamma1::Custom_Width(this)) {
			result->X = custom << 8;
			result->Y = Library::Gamma1::Custom_Height(this) << 8;
		}
	}
	return result;
}

#include "aircrafttype/aircrafttypeclass.h"
#include "rules/rulesclass.h"
#include "unittype/unittypeclass.h"

// gamemd 0x45EDD0 BuildingTypeClass::GetActualCost(HouseClass *) const
int BuildingTypeClass::GetActualCost(HouseClass * house) const
{
	int cost = TechnoTypeClass::GetActualCost(house);
	RulesClass const & rules = *RulesClass::Instance;
	// PadAircraft.Items[0] and [1] and the first aircraft's Dock.Items[0],
	// read without a count check.
	if constexpr (Fixes::Enabled) {
		// FIX BuildingTypeCostPadAircraftBound: the executable reads the
		// first two [General] PadAircraft and the first one's first Dock
		// unchecked (a fault, or a stale word called, for shorter lists);
		// this skips the addition without the first aircraft or its dock
		// and counts a missing second aircraft as 0.
		AircraftTypeClass const * const first = rules.PadAircraft.Count > 0 ? rules.PadAircraft.Items[0] : nullptr;
		if (first != nullptr && first->Dock.Count > 0 && first->Dock.Items[0] == this && !rules.SeparateAircraft) {
			int const second = rules.PadAircraft.Count > 1 ? rules.PadAircraft.Items[1]->GetActualCost(house) : 0;
			int const firstCost = first->GetActualCost(house);
			cost += (second + firstCost) / 2; // cdq / sub / sar: toward zero
		}
	} else {
		AircraftTypeClass const * const first = rules.PadAircraft.Items[0]; // +0xB5C
		if (first->Dock.Items[0] == this && !rules.SeparateAircraft) {         // +0x3EC; +0x17E8
			int const second = rules.PadAircraft.Items[1]->GetActualCost(house); // slot 33
			int const firstCost = first->GetActualCost(house);
			cost += (second + firstCost) / 2; // cdq / sub / sar: toward zero
		}
	}
	if (FreeUnit != nullptr) {
		cost += FreeUnit->GetActualCost(house);
		if (cost <= 0) {
			cost = 0;
		}
	}
	return cost;
}

// gamemd 0x45ED50 BuildingTypeClass::GetCost() const
int BuildingTypeClass::GetCost() const
{
	int cost = TechnoTypeClass::GetCost();
	RulesClass const & rules = *RulesClass::Instance;
	// The same unchecked reads as GetActualCost; here the aircraft that
	// come with the pad are taken off the price, and so is the free unit.
	if constexpr (Fixes::Enabled) {
		// FIX BuildingTypeCostPadAircraftBound (as in GetActualCost).
		AircraftTypeClass const * const first = rules.PadAircraft.Count > 0 ? rules.PadAircraft.Items[0] : nullptr;
		if (first != nullptr && first->Dock.Count > 0 && first->Dock.Items[0] == this && !rules.SeparateAircraft) {
			int const second = rules.PadAircraft.Count > 1 ? rules.PadAircraft.Items[1]->GetCost() : 0;
			int const firstCost = first->GetCost();
			cost -= (firstCost + second) / 2; // cdq / sub / sar: toward zero
		}
	} else {
		AircraftTypeClass const * const first = rules.PadAircraft.Items[0]; // +0xB5C
		if (first->Dock.Items[0] == this && !rules.SeparateAircraft) {         // +0x3EC; +0x17E8
			int const second = rules.PadAircraft.Items[1]->GetCost(); // slot 43
			int const firstCost = first->GetCost();
			cost -= (firstCost + second) / 2; // cdq / sub / sar: toward zero
		}
	}
	if (FreeUnit != nullptr) {
		cost -= FreeUnit->GetCost();
		if (cost <= 0) {
			cost = 0;
		}
	}
	return cost;
}

// gamemd 0x465380 BuildingTypeClass::GetClassID(ClassID *) const
long OPENYR_SYSTEM_CALL BuildingTypeClass::GetClassID(ClassID * id) const
{
	if (id == nullptr) {
		return static_cast<long>(0x80004003u);  // E_POINTER
	}
	// The four dwords 0xAE8B33DB, 0x11D2061C, 0x6000A4AC, 0xB55B0508.
	*id = ClassIds::BuildingType;
	return 0;
}

#include "runtime/crc.h"

// gamemd 0x464B30 BuildingTypeClass::ComputeCRC(CRCEngine &) const
void BuildingTypeClass::ComputeCRC(CRCEngine & crc) const
{
	TechnoTypeClass::ComputeCRC(crc); // 0x7171A0
	crc(GateCloseDelay);                 // +0xE28  the double overload
	crc(LightVisibility);                // +0xE30
	crc(LightIntensity);                 // +0xE34
	crc(LightRedTint);                   // +0xE38
	crc(LightGreenTint);                 // +0xE3C
	crc(LightBlueTint);                  // +0xE40
	crc(static_cast<char const *>(BuildupFile));      // +0xE5C  the string overload (0x4A1DB0)
	crc(static_cast<char const *>(PowersUpBuilding)); // +0xE88
	crc(Adjacent);                       // +0xEB4
	crc(static_cast<int>(Factory));      // +0xEB8
	crc(Power);                          // +0xEE0
	crc(Drain);                          // +0xEE4
	crc(ExtraPowerBonus);                // +0xEE8
	crc(ExtraPowerDrain);                // +0xEEC
	crc(static_cast<int>(Shape));        // +0xEF0
	crc(Height);                         // +0xEF4
	crc(OccupyHeight);                   // +0xEF8
	crc(MidPoint);                       // +0xEFC
	crc(DoorStages);                     // +0xF00
	crc(BuildingAnimFrame, 0x48);        // +0xF04  the bytes (0x4A1DE0)
	crc(BuildingAnim, 0x594);            // +0xF4C  the bytes
	crc(Upgrades);                       // +0x14E0
	crc(SpecialZOverlayZAdjust);         // +0x1514
	crc(HoverPad);                       // +0x154E
	crc(IsPlug);                         // +0x154D
	crc(IsTemple);                       // +0x154C
	crc(HasSpotlight);                   // +0x154B
	crc(BaseNormal);                     // +0x154F
	crc(EligibileForAllyBuilding);       // +0x1550
	crc(NeedsEngineer);                  // +0x1552
	crc(Bib);                            // +0x1570
	crc(Wall);                           // +0x1571
	crc(Capturable);                     // +0x1572
	crc(Powered);                        // +0x1573
	crc(Unsellable);                     // +0x1579
	crc(Radar);                          // +0x16A4
	crc(SpySat);                         // +0x16A5
	crc(ChargeAnim);                     // +0x16A6
	crc(IsAnimDelayedFire);              // +0x16A7
	crc(DelayedFireDelay);               // +0x16EC
	crc(SiloDamage);                     // +0x16A8
	crc(UnitRepair);                     // +0x16A9
	crc(UnitReload);                     // +0x16AA
	crc(Cloning);                        // +0x16AC
	crc(Grinding);                       // +0x16AD
	crc(UnitAbsorb);                     // +0x16AE
	crc(InfantryAbsorb);                 // +0x16AF
	crc(SecretLab);                      // +0x16B0
	crc(Flat);                           // +0x16B2
	crc(DockUnload);                     // +0x16B3
	crc(Recoilless);                     // +0x16B4
	crc(BridgeRepairHut);                // +0x16B6
	crc(Gate);                           // +0x16B7
	crc(SAM);                            // +0x16B8
	crc(ConstructionYard);               // +0x16B9
	crc(NukeSilo);                       // +0x16BA
	crc(Refinery);                       // +0x16BB
	crc(WeaponsFactory);                 // +0x16BD
	crc(LaserFencePost);                 // +0x16BE
	crc(LaserFence);                     // +0x16BF
	crc(FirestormWall);                  // +0x16C0
	crc(Helipad);                        // +0x16CB
	crc(OrePurifier);                    // +0x16CC
	crc(ExtraDamageStage);               // +0x1704
	crc(Hospital);                       // +0x16C1
	crc(Armory);                         // +0x16C2
	crc(GateStages);                     // +0x16F8
	crc(PowersUpToLevel);                // +0x16FC
	crc(DamagedDoor);                    // +0x1700
	crc(InvisibleInGame);                // +0x1701
	crc(TerrainPalette);                 // +0x1702
	crc(TurretAnimIsVoxel);              // +0x16C5
	crc(BarrelAnimIsVoxel);              // +0x16C6
	crc(static_cast<char const *>(VoxelBarrelFile)); // +0x1714
	crc(VoxelBarrelScale);               // +0x1728  the double overload
	crc(&VoxelBarrelOffsetToPitchPivotPoint, 0xC);    // +0x1730  the bytes
	crc(&VoxelBarrelOffsetToRotatePivotPoint, 0xC);   // +0x173C
	crc(&VoxelBarrelOffsetToBuildingPivotPoint, 0xC); // +0x1748
	crc(&VoxelBarrelOffsetToBarrelEnd, 0xC);          // +0x1754
	crc(CrateBeneath);                   // +0x1767
	crc(LeaveRubble);                    // +0x1768
	crc(CrateBeneathIsMoney);            // +0x1769
	crc(NumberOfDocks);                  // +0x1780
	crc(BarrelStartPitch);               // +0x1710
	crc(ConcentricRadialIndicator);      // +0x1708
}

#include "file/ccfileclass.h"
#include "graphics/shpstruct.h"
#include "object/imagename.h"
#include "runtime/fpu.h"
#include "scenario/scenarioclass.h"

#include <cstring>

// gamemd 0x45F040 BuildingTypeClass::GetImage()
SHPStruct * BuildingTypeClass::GetImage() const
{
	// Loading on demand fills Image: the original is not const.
	BuildingTypeClass * const self = const_cast<BuildingTypeClass *>(this);
	if (self->Image == nullptr && self->DemandLoad) {
		// ("Demand loading image for %s" goes to the debug log, a no-op.)
		if (self->TheaterSpecificID[0] != '\0') {
			CCFileClass file(self->TheaterSpecificID);
			file.Exists(false); // the answer is not read
			self->Image = static_cast<SHPStruct *>(file.ReadWholeFile());
			if (self->Image == nullptr) {
				// strncpy of 0x13 characters into a 260-byte local the
				// original does not clear; a name that fills all 0x13
				// would run on into whatever the stack held. Cleared here.
				char name[260] = {};
				std::strncpy(name, self->TheaterSpecificID, 0x13);
				ImageName_SetGenericLetter(name);
				CCFileClass generic(name);
				self->Image = static_cast<SHPStruct *>(generic.ReadWholeFile());
				if (self->Image != nullptr) {
					self->ImageAllocated = true;
				}
			} else {
				self->ImageAllocated = true;
			}
		}
	}
	return self->Image;
}

// gamemd 0x45F160 BuildingTypeClass::GetRubbleImage(SHPStruct**, int*) (?)
bool BuildingTypeClass::GetRubbleImage(SHPStruct ** image, int * frame)
{
	if (!LeaveRubble || image == nullptr) {
		return false;
	}
	if (Rubble != nullptr) {
		*image = Rubble;
		*frame = 0;
		return true;
	}
	SHPStruct * const shape = GetImage(); // slot 39
	*image = shape;
	if (shape != nullptr && shape->Frames / 2 > 3) {
		*frame = 3;
		return true;
	}
	return false;
}

// gamemd 0x465960 BuildingTypeClass::LoadBuildup()
SHPStruct * BuildingTypeClass::LoadBuildup()
{
	if (Buildup == nullptr && DemandLoadBuildup) { // +0xE00, +0x1761
		if (BuildupFile[0] != '\0') { // +0xE5C; strlen inlined
			// _makepath(name, null, null, BuildupFile, ".SHP"): the name, a
			// dot and the extension.
			char name[260] = {};
			std::strcpy(name, BuildupFile);
			std::strcat(name, ".SHP");
			ImageName_SetTheaterLetter(name, ScenarioClass::Instance->Theater); // +0x1258
			// The first file object lives to the end of the block; the
			// second only for its read.
			CCFileClass file(name);
			SHPStruct * shape = static_cast<SHPStruct *>(file.ReadWholeFile());
			if (shape == nullptr) {
				ImageName_SetGenericLetter(name);
				CCFileClass generic(name);
				shape = static_cast<SHPStruct *>(generic.ReadWholeFile());
			}
			Buildup = shape;
			if (shape != nullptr) {
				BuildupLoaded = true; // +0xE04
				// Half the frames (the other half are the shadows),
				// toward zero; a gate has its own count.
				int count = shape->Frames / 2; // +0x06
				if (Gate) { // +0x16B7
					count = GateStages + 1; // +0x16F8
				}
				int duration = 1;
				if (count > 0) {
					// fld BuildupTime; fmul 900.0 (0x7E27F8); fidiv count.
					duration = FPU::Ftol(FPU::Chop_Divide(
						FPU::Chop_Multiply(Library::Points // LIBRARY Gamma9 BuildupTime= (Ares 0.D)
							? Library::Gamma9::Buildup_Time(this, RulesClass::Instance->BuildupTime)
							: RulesClass::Instance->BuildupTime, 900.0), // +0x1518
						static_cast<double>(count)));
				}
				if constexpr (Library::Points) {
					// LIBRARY Gamma9 (Ares 0.D): no frame skipped.
					duration = Library::Gamma9::Buildup_Duration(duration);
				}
				BuildingAnimFrame[0].Start = 0;           // +0xF04
				BuildingAnimFrame[0].Count = count;       // +0xF08
				BuildingAnimFrame[0].Duration = duration; // +0xF0C
			}
		}
	}
	return Buildup;
}

#include "runtime/vectorclass.h"

// The vector functions the executable holds for BuildingTypeClass *: each is a
// template body of runtime/vectorclass.h again (tools/vectors.py compared its
// normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x4F0750 VectorClass<BuildingTypeClass *>::~VectorClass() (deleting)
// gamemd 0x4F07A0 DynamicVectorClass<BuildingTypeClass *>::~DynamicVectorClass() (deleting)
template VectorClass<BuildingTypeClass *>::~VectorClass();
// gamemd 0x4ED860 VectorClass<BuildingTypeClass *>::operator==(VectorClass<BuildingTypeClass *> const &) const
template bool VectorClass<BuildingTypeClass *>::operator==(VectorClass<BuildingTypeClass *> const &) const;
// gamemd 0x4ED8A0 VectorClass<BuildingTypeClass *>::SetCapacity(int, BuildingTypeClass * *)
template bool VectorClass<BuildingTypeClass *>::SetCapacity(int, BuildingTypeClass * *);
// gamemd 0x4ED9E0 DynamicVectorClass<BuildingTypeClass *>::SetCapacity(int, BuildingTypeClass * *)
template bool DynamicVectorClass<BuildingTypeClass *>::SetCapacity(int, BuildingTypeClass * *);
// gamemd 0x4ED950 VectorClass<BuildingTypeClass *>::Clear()
template void VectorClass<BuildingTypeClass *>::Clear();
// gamemd 0x4E8D80 DynamicVectorClass<BuildingTypeClass *>::Clear()
template void DynamicVectorClass<BuildingTypeClass *>::Clear();
// gamemd 0x4ED980 VectorClass<BuildingTypeClass *>::FindItemIndex(BuildingTypeClass * const &) const
template int VectorClass<BuildingTypeClass *>::FindItemIndex(BuildingTypeClass * const &) const;
// gamemd 0x4EDA90 DynamicVectorClass<BuildingTypeClass *>::FindItemIndex(BuildingTypeClass * const &) const
template int DynamicVectorClass<BuildingTypeClass *>::FindItemIndex(BuildingTypeClass * const &) const;
// gamemd 0x4ED9C0 VectorClass<BuildingTypeClass *>::GetItemIndex(BuildingTypeClass * const *) const
// gamemd 0x4E8DB0 VectorClass<BuildingTypeClass *>::GetItemIndex(BuildingTypeClass * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<BuildingTypeClass *>::GetItemIndex(BuildingTypeClass * const *) const;
// gamemd 0x4E8DD0 VectorClass<BuildingTypeClass *>::GetItem(int) const
template BuildingTypeClass * VectorClass<BuildingTypeClass *>::GetItem(int) const;

// The vector functions the executable holds for BuildingTypeClass const *:
// each is a template body of runtime/vectorclass.h again (tools/vectors.py
// compared its normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x50FFF0 VectorClass<BuildingTypeClass const *>::~VectorClass() (deleting)
// gamemd 0x510040 DynamicVectorClass<BuildingTypeClass const *>::~DynamicVectorClass() (deleting)
// gamemd 0x5AC650 TypeList<BuildingTypeClass const *>::~TypeList() (deleting)
// gamemd 0x679FA0 VectorClass<BuildingTypeClass const *>::~VectorClass() (complete object)
template VectorClass<BuildingTypeClass const *>::~VectorClass();
// gamemd 0x50E910 VectorClass<BuildingTypeClass const *>::operator==(VectorClass<BuildingTypeClass const *> const &) const
template bool VectorClass<BuildingTypeClass const *>::operator==(VectorClass<BuildingTypeClass const *> const &) const;
// gamemd 0x50EA30 VectorClass<BuildingTypeClass const *>::FindItemIndex(BuildingTypeClass const * const &) const
template int VectorClass<BuildingTypeClass const *>::FindItemIndex(BuildingTypeClass const * const &) const;
// gamemd 0x50EA70 VectorClass<BuildingTypeClass const *>::GetItemIndex(BuildingTypeClass const * const *) const
// gamemd 0x50E4D0 VectorClass<BuildingTypeClass const *>::GetItemIndex(BuildingTypeClass const * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<BuildingTypeClass const *>::GetItemIndex(BuildingTypeClass const * const *) const;
// gamemd 0x50E4F0 VectorClass<BuildingTypeClass const *>::GetItem(int) const
template BuildingTypeClass const * VectorClass<BuildingTypeClass const *>::GetItem(int) const;

// The ones RulesClass::Read_AI builds its building lists with (wave 15a):
// each body equals the reference instantiation's named in its line
// (objdump compared by hand, only jump targets and vtables differ).
// gamemd 0x67B180 VectorClass<BuildingTypeClass const *>::operator=(VectorClass<BuildingTypeClass const *> const &) (as 0x478720)
template VectorClass<BuildingTypeClass const *> & VectorClass<BuildingTypeClass const *>::operator=(VectorClass<BuildingTypeClass const *> const &);
// DynamicVectorClass's own, instantiated with the class as a whole (a
// defaulted member cannot be instantiated alone). A TypeList is the
// DynamicVectorClass with one more word at +0x18, which is not modelled
// (as in every TypeList here): its default constructor is the class's
// member initializers (no storage, initialized, growth 10) under the
// TypeList's vtable 0x7ED90C, its copy (0x5AD660) leaves the word unset
// and its assignment (0x67A110) copies it.
// gamemd 0x5AC400 TypeList<BuildingTypeClass const *>::TypeList()
// gamemd 0x5AC900 DynamicVectorClass<BuildingTypeClass const *>::DynamicVectorClass(int, BuildingTypeClass const * *) (as 0x477DB0)
// gamemd 0x5AD660 TypeList<BuildingTypeClass const *>::TypeList(TypeList<BuildingTypeClass const *> const &) (as 0x4779E0)
// gamemd 0x5AD7D0 DynamicVectorClass<BuildingTypeClass const *>::AddItem(BuildingTypeClass const * const &) (as 0x477EC0)
// gamemd 0x5AC430 DynamicVectorClass<BuildingTypeClass const *>::operator=(DynamicVectorClass<BuildingTypeClass const *> const &) (as 0x524F20)
// gamemd 0x67A110 TypeList<BuildingTypeClass const *>::operator=(TypeList<BuildingTypeClass const *> const &)
template class DynamicVectorClass<BuildingTypeClass const *>;

#include "platform/com.h"

// gamemd 0x465300 BuildingTypeClass::Save(IStream *, BOOL)
long OPENYR_SYSTEM_CALL BuildingTypeClass::Save(IStream * stream, int clearDirty)
{
	long result = TechnoTypeClass::Save(stream, clearDirty); // 0x716DC0
	if (static_cast<int>(result) < 0) {
		return result;
	}
	// The capacity goes through the clearDirty argument's slot, and the
	// loop runs to what that slot holds.
	int const count = DockingOffsets.Capacity; // +0x178C
	result = stream->Write(&count, 4, nullptr); // slot +0x10
	if (static_cast<int>(result) < 0) {
		return result;
	}
	for (int i = 0; i < count; ++i) {
		result = stream->Write(&DockingOffsets.Items[i], 12, nullptr); // +0x1788
		if (static_cast<int>(result) < 0) {
			return result;
		}
	}
	return 0;
}
