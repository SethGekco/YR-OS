// HouseClass's saved game: the object image, Save (slot 6), Load (slot 5)
// and the loading constructor.

#include "house/houseclass.h"

#include "game/globals.h"
#include "platform/com.h"
#include "runtime/fixes.h"
#include "super/superclass.h"
#include "swizzle/swizzlemanagerclass.h"
#include "trigger/triggerimage.h"

#include <cstring>
#include <new>

using namespace TriggerImage;

namespace {

void PutCell(unsigned char * image, int offset, CellStruct cell)
{
	Put16(image, offset, static_cast<unsigned>(static_cast<unsigned short>(cell.X)));
	Put16(image, offset + 2, static_cast<unsigned>(static_cast<unsigned short>(cell.Y)));
}

CellStruct GetCell(unsigned char const * image, int offset)
{
	return CellStruct{static_cast<short>(Get16(image, offset)), static_cast<short>(Get16(image, offset + 2))};
}

void PutColor(unsigned char * image, int offset, ColorStruct color)
{
	image[offset] = color.R;
	image[offset + 1] = color.G;
	image[offset + 2] = color.B;
}

ColorStruct GetColor(unsigned char const * image, int offset)
{
	return ColorStruct{image[offset], image[offset + 1], image[offset + 2]};
}

void PutTimer(unsigned char * image, int offset, CDTimerClass const & timer)
{
	Put32(image, offset, static_cast<unsigned>(timer.StartTime));
	Put32(image, offset + 4, static_cast<unsigned>(timer.Clock));
	Put32(image, offset + 8, static_cast<unsigned>(timer.TimeLeft));
}

CDTimerClass GetTimer(unsigned char const * image, int offset)
{
	CDTimerClass timer;
	timer.StartTime = static_cast<int>(Get32(image, offset));
	timer.Clock = static_cast<int>(Get32(image, offset + 4));
	timer.TimeLeft = static_cast<int>(Get32(image, offset + 8));
	return timer;
}

// A vector's header: the vtable word (zero), Items as an id, Capacity, the
// two flags.
template<class T>
void PutVectorHeader(unsigned char * image, int offset, VectorClass<T> const & vector)
{
	Put32(image, offset + 4, IdOf(vector.Items));
	Put32(image, offset + 8, static_cast<unsigned>(vector.Capacity));
	image[offset + 0xC] = vector.IsInitialized ? 1 : 0;
	image[offset + 0xD] = vector.IsAllocated ? 1 : 0;
}

// A DynamicVectorClass: the header, Count and CapacityIncrement.
template<class T>
void PutVector(unsigned char * image, int offset, DynamicVectorClass<T> const & vector)
{
	PutVectorHeader(image, offset, vector);
	Put32(image, offset + 0x10, static_cast<unsigned>(vector.Count));
	Put32(image, offset + 0x14, static_cast<unsigned>(vector.CapacityIncrement));
}

// A CounterClass: the header and Total.
void PutCounter(unsigned char * image, int offset, CounterClass const & counter)
{
	PutVectorHeader(image, offset, counter);
	Put32(image, offset + 0x10, static_cast<unsigned>(counter.Total));
}

void PutTracker(unsigned char * image, int offset, UnitTrackerClass const & tracker)
{
	for (int i = 0; i < UnitTrackerClass::Capacity; ++i) {
		Put32(image, offset + 4 * i, static_cast<unsigned>(tracker.UnitTotals[i]));
	}
	Put32(image, offset + 0x800, static_cast<unsigned>(tracker.UnitCount));
	Put32(image, offset + 0x804, static_cast<unsigned>(tracker.InNetworkFormat));
}

void GetTracker(unsigned char const * image, int offset, UnitTrackerClass & tracker)
{
	for (int i = 0; i < UnitTrackerClass::Capacity; ++i) {
		tracker.UnitTotals[i] = static_cast<int>(Get32(image, offset + 4 * i));
	}
	tracker.UnitCount = static_cast<int>(Get32(image, offset + 0x800));
	tracker.InNetworkFormat = static_cast<int>(Get32(image, offset + 0x804));
}

// A drop ship (0x2C bytes): the timer, the byte, the count, the five types
// as ids, the cost; the three bytes after the byte zero.
void PutShip(unsigned char * image, int offset, DropshipStruct const & ship)
{
	PutTimer(image, offset, ship.Timer);
	image[offset + 0xC] = ship.unknown_C;
	Put32(image, offset + 0x10, static_cast<unsigned>(ship.Count));
	for (int i = 0; i < 5; ++i) {
		Put32(image, offset + 0x14 + 4 * i, IdOf(ship.Types[i]));
	}
	Put32(image, offset + 0x28, static_cast<unsigned>(ship.TotalCost));
}

void GetShip(unsigned char const * image, int offset, DropshipStruct & ship)
{
	ship.Timer = GetTimer(image, offset);
	ship.unknown_C = image[offset + 0xC];
	ship.Count = static_cast<int>(Get32(image, offset + 0x10));
	for (int i = 0; i < 5; ++i) {
		ship.Types[i] = FromId<TechnoTypeClass>(Get32(image, offset + 0x14 + 4 * i));
	}
	ship.TotalCost = static_cast<int>(Get32(image, offset + 0x28));
}

// A count, then each entry as `bytes` bytes `put` fills; the first failed
// write's answer, else 0.
template<class T, class Put>
long Write_List(IStream * stream, DynamicVectorClass<T> const & list, int bytes, Put put)
{
	unsigned char word[8] = {};
	int const count = list.Count;
	Put32(word, 0, static_cast<unsigned>(count));
	long result = stream->Write(word, 4, nullptr);
	if (static_cast<int>(result) < 0) {
		return result;
	}
	for (int i = 0; i < count; ++i) {
		unsigned char entry[8] = {};
		put(entry, list.Items[i]);
		result = stream->Write(entry, static_cast<unsigned long>(bytes), nullptr);
		if (static_cast<int>(result) < 0) {
			return result;
		}
	}
	return 0;
}

// A list of pointers: each entry's id.
template<class T>
long Write_Pointers(IStream * stream, DynamicVectorClass<T *> const & list)
{
	return Write_List(stream, list, 4, [](unsigned char * entry, T * item) { Put32(entry, 0, IdOf(item)); });
}

// A list as the loading constructor builds it (VectorClass's constructor
// with no storage, then DynamicVectorClass's part): no items, no
// capacity, initialized, not allocated, a growth of 10, empty. What the
// list held is forgotten, nothing freed.
template<class T>
void Construct_Empty(DynamicVectorClass<T> & list)
{
	list.Items = nullptr;
	list.Capacity = 0;
	list.IsInitialized = true;
	list.IsAllocated = false;
	list.CapacityIncrement = 10;
	list.Count = 0;
}

// A count as Load reads one: its word cleared, then 4 bytes (slot 3,
// +0x0C).
long Read_Count(IStream * stream, unsigned & count)
{
	unsigned char word[4] = {};
	long const result = stream->Read(word, 4, nullptr);
	count = Get32(word, 0);
	return result;
}

// A pointer list as Load reads it back into the list the loading
// constructor left empty: the count, then each entry's 4 bytes into
// `item` (cleared before each read), appended (DynamicVectorClass::AddItem
// inlined; an entry that does not fit is dropped). The count runs down as
// an unsigned number. The swizzle manager gets the entries later.
template<class T>
long Read_Pointers(IStream * stream, DynamicVectorClass<T *> & list, unsigned char (&item)[4])
{
	unsigned count = 0;
	long result = Read_Count(stream, count);
	if (static_cast<int>(result) < 0) {
		return result;
	}
	for (; count != 0; --count) {
		std::memset(item, 0, sizeof item);
		result = stream->Read(item, 4, nullptr);
		if (static_cast<int>(result) < 0) {
			return result;
		}
		list.AddItem(FromId<T>(Get32(item, 0)));
	}
	return result;
}

// Each entry of a pointer list handed to the swizzle manager (0xB0C110,
// 0x6CF240).
template<class T>
void Swizzle_All(DynamicVectorClass<T *> & list)
{
	for (int i = 0; i < list.Count; ++i) {
		SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&list.Items[i]));
	}
}

template<class T>
void Swizzle_One(T *& pointer)
{
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&pointer));
}


} // namespace

void HouseClass::Pack_Image(unsigned char * image) const
{
	AbstractClass::Pack_Image(image);
	Put32(image, 0x30, static_cast<unsigned>(ArrayIndex));
	Put32(image, 0x34, IdOf(Type));
	PutVector(image, 0x38, RelatedTags);
	PutVector(image, 0x50, ConYards);
	PutVector(image, 0x68, Buildings);
	PutVector(image, 0x80, UnitRepairStations);
	PutVector(image, 0x98, Grinders);
	PutVector(image, 0xB0, Absorbers);
	PutVector(image, 0xC8, Bunkers);
	PutVector(image, 0xE0, Occupiables);
	PutVector(image, 0xF8, CloningVats);
	PutVector(image, 0x110, SecretLabs);
	PutVector(image, 0x128, PsychicDetectionBuildings);
	PutVector(image, 0x140, FactoryPlants);
	Put32(image, 0x158, static_cast<unsigned>(CountResourceGatherers));
	Put32(image, 0x15C, static_cast<unsigned>(CountResourceDestinations));
	Put32(image, 0x160, static_cast<unsigned>(CountWarfactories));
	Put32(image, 0x164, static_cast<unsigned>(InfantrySelfHeal));
	Put32(image, 0x168, static_cast<unsigned>(UnitsSelfHeal));
	PutVector(image, 0x16C, StartingUnits);
	Put32(image, 0x184, static_cast<unsigned>(AIDifficulty));
	std::memcpy(image + 0x188, &FirepowerMultiplier, 8);
	std::memcpy(image + 0x190, &GroundspeedMultiplier, 8);
	std::memcpy(image + 0x198, &AirspeedMultiplier, 8);
	std::memcpy(image + 0x1A0, &ArmorMultiplier, 8);
	std::memcpy(image + 0x1A8, &ROFMultiplier, 8);
	std::memcpy(image + 0x1B0, &CostMultiplier, 8);
	std::memcpy(image + 0x1B8, &BuildTimeMultiplier, 8);
	std::memcpy(image + 0x1C0, &RepairDelay, 8);
	std::memcpy(image + 0x1C8, &BuildDelay, 8);
	Put32(image, 0x1D0, static_cast<unsigned>(IQLevel));
	Put32(image, 0x1D4, static_cast<unsigned>(TechLevel));
	Put32(image, 0x1D8, AltAllies);
	Put32(image, 0x1DC, static_cast<unsigned>(StartingCredits));
	Put32(image, 0x1E0, static_cast<unsigned>(StartingEdge));
	Put32(image, 0x1E4, static_cast<unsigned>(AIState_1E4));
	Put32(image, 0x1E8, static_cast<unsigned>(SideIndex));
	image[0x1EC] = IsHumanPlayer ? 1 : 0;
	image[0x1ED] = IsInPlayerControl ? 1 : 0;
	image[0x1EE] = Production ? 1 : 0;
	image[0x1EF] = AutocreateAllowed ? 1 : 0;
	image[0x1F0] = NodeLogic_1F0 ? 1 : 0;
	image[0x1F1] = ShipYardConst_1F1 ? 1 : 0;
	image[0x1F2] = AITriggersActive ? 1 : 0;
	image[0x1F3] = AutoBaseBuilding ? 1 : 0;
	image[0x1F4] = DiscoveredByPlayer ? 1 : 0;
	image[0x1F5] = Defeated ? 1 : 0;
	image[0x1F6] = IsGameOver ? 1 : 0;
	image[0x1F7] = IsWinner ? 1 : 0;
	image[0x1F8] = IsLoser ? 1 : 0;
	image[0x1F9] = CiviliansEvacuated ? 1 : 0;
	image[0x1FA] = FirestormActive ? 1 : 0;
	image[0x1FB] = HasThreatNode ? 1 : 0;
	image[0x1FC] = RecheckTechTree ? 1 : 0;
	Put32(image, 0x200, static_cast<unsigned>(IPAddress));
	Put32(image, 0x204, static_cast<unsigned>(TournamentTeamID));
	image[0x208] = LostConnection ? 1 : 0;
	Put32(image, 0x20C, static_cast<unsigned>(SelectedPathIndex));
	for (int i = 0; i < 12; ++i) {
		Put32(image, 0x210 + 4 * i, IdOf(PlanningPaths[i]));
	}
	image[0x240] = static_cast<unsigned char>(Visionary);
	image[0x241] = MapIsClear ? 1 : 0;
	image[0x242] = IsTiberiumShort ? 1 : 0;
	image[0x243] = HasBeenSpied ? 1 : 0;
	image[0x244] = HasBeenThieved ? 1 : 0;
	image[0x245] = Repairing ? 1 : 0;
	image[0x246] = IsBuiltSomething ? 1 : 0;
	image[0x247] = IsResigner ? 1 : 0;
	image[0x248] = IsGiverUpper ? 1 : 0;
	image[0x249] = AllToHunt ? 1 : 0;
	image[0x24A] = IsParanoid ? 1 : 0;
	image[0x24B] = IsToLook ? 1 : 0;
	Put32(image, 0x24C, static_cast<unsigned>(IQLevel2));
	Put32(image, 0x250, static_cast<unsigned>(AIMode));
	PutVector(image, 0x254, Supers);
	Put32(image, 0x26C, static_cast<unsigned>(LastBuiltBuildingType));
	Put32(image, 0x270, static_cast<unsigned>(LastBuiltInfantryType));
	Put32(image, 0x274, static_cast<unsigned>(LastBuiltAircraftType));
	Put32(image, 0x278, static_cast<unsigned>(LastBuiltVehicleType));
	Put32(image, 0x27C, static_cast<unsigned>(AllowWinBlocks));
	PutTimer(image, 0x280, RepairTimer);
	PutTimer(image, 0x28C, AlertTimer);
	PutTimer(image, 0x298, BorrowedTime);
	PutTimer(image, 0x2A4, PowerBlackoutTimer);
	PutTimer(image, 0x2B0, RadarBlackoutTimer);
	image[0x2BC] = Side2TechInfiltrated ? 1 : 0;
	image[0x2BD] = Side1TechInfiltrated ? 1 : 0;
	image[0x2BE] = Side0TechInfiltrated ? 1 : 0;
	image[0x2BF] = BarracksInfiltrated ? 1 : 0;
	image[0x2C0] = WarFactoryInfiltrated ? 1 : 0;
	Put32(image, 0x2C4, InfantryAltOwner);
	Put32(image, 0x2C8, UnitAltOwner);
	Put32(image, 0x2CC, AircraftAltOwner);
	Put32(image, 0x2D0, BuildingAltOwner);
	Put32(image, 0x2D4, static_cast<unsigned>(AirportDocks));
	Put32(image, 0x2D8, static_cast<unsigned>(PoweredUnitCenters));
	Put32(image, 0x2DC, static_cast<unsigned>(CreditsSpent));
	Put32(image, 0x2E0, static_cast<unsigned>(HarvestedCredits));
	Put32(image, 0x2E4, static_cast<unsigned>(StolenBuildingsCredits));
	Put32(image, 0x2E8, static_cast<unsigned>(OwnedUnits));
	Put32(image, 0x2EC, static_cast<unsigned>(OwnedNavy));
	Put32(image, 0x2F0, static_cast<unsigned>(OwnedBuildings));
	Put32(image, 0x2F4, static_cast<unsigned>(OwnedInfantry));
	Put32(image, 0x2F8, static_cast<unsigned>(OwnedAircraft));
	std::memcpy(image + 0x2FC, OwnedTiberium.Tiberiums, sizeof OwnedTiberium.Tiberiums);
	Put32(image, 0x30C, static_cast<unsigned>(Balance));
	Put32(image, 0x310, static_cast<unsigned>(TotalStorage));
	std::memcpy(image + 0x314, OwnedWeed.Tiberiums, sizeof OwnedWeed.Tiberiums);
	Put32(image, 0x324, static_cast<unsigned>(unknown_324));
	PutTracker(image, 0x328, BuiltAircraftTypes);
	PutTracker(image, 0xB30, BuiltInfantryTypes);
	PutTracker(image, 0x1338, BuiltUnitTypes);
	PutTracker(image, 0x1B40, BuiltBuildingTypes);
	PutTracker(image, 0x2348, KilledAircraftTypes);
	PutTracker(image, 0x2B50, KilledInfantryTypes);
	PutTracker(image, 0x3358, KilledUnitTypes);
	PutTracker(image, 0x3B60, KilledBuildingTypes);
	PutTracker(image, 0x4368, CapturedBuildings);
	PutTracker(image, 0x4B70, CollectedCrates);
	Put32(image, 0x5378, static_cast<unsigned>(NumAirpads));
	Put32(image, 0x537C, static_cast<unsigned>(NumBarracks));
	Put32(image, 0x5380, static_cast<unsigned>(NumWarFactories));
	Put32(image, 0x5384, static_cast<unsigned>(NumConYards));
	Put32(image, 0x5388, static_cast<unsigned>(NumShipyards));
	Put32(image, 0x538C, static_cast<unsigned>(NumOrePurifiers));
	std::memcpy(image + 0x5390, &CostInfantryMult, 4);
	std::memcpy(image + 0x5394, &CostUnitsMult, 4);
	std::memcpy(image + 0x5398, &CostAircraftMult, 4);
	std::memcpy(image + 0x539C, &CostBuildingsMult, 4);
	std::memcpy(image + 0x53A0, &CostDefensesMult, 4);
	Put32(image, 0x53A4, static_cast<unsigned>(PowerOutput));
	Put32(image, 0x53A8, static_cast<unsigned>(PowerDrain));
	Put32(image, 0x53AC, IdOf(Primary_ForAircraft));
	Put32(image, 0x53B0, IdOf(Primary_ForInfantry));
	Put32(image, 0x53B4, IdOf(Primary_ForVehicles));
	Put32(image, 0x53B8, IdOf(Primary_ForShips));
	Put32(image, 0x53BC, IdOf(Primary_ForBuildings));
	Put32(image, 0x53C0, IdOf(Primary_Unused1));
	Put32(image, 0x53C4, IdOf(Primary_Unused2));
	Put32(image, 0x53C8, IdOf(Primary_Unused3));
	Put32(image, 0x53CC, IdOf(Primary_ForDefenses));
	image[0x53D0] = static_cast<unsigned char>(AircraftType_53D0);
	image[0x53D1] = static_cast<unsigned char>(InfantryType_53D1);
	image[0x53D2] = static_cast<unsigned char>(VehicleType_53D2);
	image[0x53D3] = static_cast<unsigned char>(ShipType_53D3);
	image[0x53D4] = static_cast<unsigned char>(BuildingType_53D4);
	image[0x53D5] = unknown_53D5;
	image[0x53D6] = unknown_53D6;
	image[0x53D7] = unknown_53D7;
	image[0x53D8] = static_cast<unsigned char>(DefenseType_53D8);
	Put32(image, 0x53DC, IdOf(OurFlagCarrier));
	PutCell(image, 0x53E0, OurFlagCoords);
	for (int i = 0; i < 20; ++i) {
		Put32(image, 0x53E4 + 4 * i, static_cast<unsigned>(KilledUnitsOfHouses[i]));
	}
	Put32(image, 0x5434, static_cast<unsigned>(TotalKilledUnits));
	for (int i = 0; i < 20; ++i) {
		Put32(image, 0x5438 + 4 * i, static_cast<unsigned>(KilledBuildingsOfHouses[i]));
	}
	Put32(image, 0x5488, static_cast<unsigned>(TotalKilledBuildings));
	Put32(image, 0x548C, static_cast<unsigned>(WhoLastHurtMe));
	PutCell(image, 0x5490, BaseSpawnCell);
	PutCell(image, 0x5494, BaseCenter);
	Put32(image, 0x5498, static_cast<unsigned>(Radius));
	for (int i = 0; i < 5; ++i) {
		Put32(image, 0x549C + 0xC * i, static_cast<unsigned>(ZoneInfos[i].Aircraft));
		Put32(image, 0x549C + 0xC * i + 4, static_cast<unsigned>(ZoneInfos[i].Armor));
		Put32(image, 0x549C + 0xC * i + 8, static_cast<unsigned>(ZoneInfos[i].Infantry));
	}
	Put32(image, 0x54D8, static_cast<unsigned>(LATime));
	Put32(image, 0x54DC, static_cast<unsigned>(LAEnemy));
	Put32(image, 0x54E0, IdOf(ToCapture));
	Put32(image, 0x54E4, RadarVisibleTo);
	Put32(image, 0x54E8, static_cast<unsigned>(PointTotal));
	Put32(image, 0x54EC, static_cast<unsigned>(PreferredTargetType));
	PutCell(image, 0x54F0, PreferredTargetCell);
	PutCell(image, 0x54F4, PreferredDefensiveCell);
	PutCell(image, 0x54F8, PreferredDefensiveCell2);
	Put32(image, 0x54FC, static_cast<unsigned>(PreferredDefensiveCellStartTime));
	PutCounter(image, 0x5500, OwnedBuildingTypes);
	PutCounter(image, 0x5514, OwnedUnitTypes);
	PutCounter(image, 0x5528, OwnedInfantryTypes);
	PutCounter(image, 0x553C, OwnedAircraftTypes);
	PutCounter(image, 0x5550, ActiveBuildingTypes);
	PutCounter(image, 0x5564, ActiveUnitTypes);
	PutCounter(image, 0x5578, ActiveInfantryTypes);
	PutCounter(image, 0x558C, ActiveAircraftTypes);
	PutCounter(image, 0x55A0, FactoryProducedBuildingTypes);
	PutCounter(image, 0x55B4, FactoryProducedUnitTypes);
	PutCounter(image, 0x55C8, FactoryProducedInfantryTypes);
	PutCounter(image, 0x55DC, FactoryProducedAircraftTypes);
	PutTimer(image, 0x55F0, AttackTimer);
	Put32(image, 0x55FC, static_cast<unsigned>(InitialAttackDelay));
	Put32(image, 0x5600, static_cast<unsigned>(EnemyHouseIndex));
	PutVector(image, 0x5604, AngerNodes);
	PutVector(image, 0x561C, ScoutNodes);
	PutTimer(image, 0x5634, AITimer);
	PutTimer(image, 0x5640, Unknown_Timer_5640);
	Put32(image, 0x564C, static_cast<unsigned>(ProducingBuildingTypeIndex));
	Put32(image, 0x5650, static_cast<unsigned>(ProducingUnitTypeIndex));
	Put32(image, 0x5654, static_cast<unsigned>(ProducingInfantryTypeIndex));
	Put32(image, 0x5658, static_cast<unsigned>(ProducingAircraftTypeIndex));
	Put32(image, 0x565C, static_cast<unsigned>(RatioAITriggerTeam));
	Put32(image, 0x5660, static_cast<unsigned>(RatioTeamAircraft));
	Put32(image, 0x5664, static_cast<unsigned>(RatioTeamInfantry));
	Put32(image, 0x5668, static_cast<unsigned>(RatioTeamBuildings));
	Put32(image, 0x566C, static_cast<unsigned>(BaseDefenseTeamCount));
	for (int i = 0; i < 3; ++i) {
		PutShip(image, 0x5670 + 0x2C * i, DropshipData[i]);
	}
	Put32(image, 0x56F4, static_cast<unsigned>(CurrentDropshipIndex));
	image[0x56F8] = static_cast<unsigned char>(HasCloakingRanges);
	PutColor(image, 0x56F9, Color);
	PutColor(image, 0x56FC, LaserColor);
	Base.Pack_Image(image + 0x5700); // the base plan (0x78 bytes)
	image[0x5778] = RecheckPower ? 1 : 0;
	image[0x5779] = RecheckRadar ? 1 : 0;
	image[0x577A] = SpySatActive ? 1 : 0;
	image[0x577B] = IsBeingDrained ? 1 : 0;
	Put32(image, 0x577C, static_cast<unsigned>(Edge));
	PutCell(image, 0x5780, EMPTarget);
	PutCell(image, 0x5784, NukeTarget);
	Put32(image, 0x5788, Allies);
	PutTimer(image, 0x578C, DamageDelayTimer);
	PutTimer(image, 0x5798, TeamDelayTimer);
	PutTimer(image, 0x57A4, TriggerDelayTimer);
	PutTimer(image, 0x57B0, SpeakAttackDelayTimer);
	PutTimer(image, 0x57BC, SpeakPowerDelayTimer);
	PutTimer(image, 0x57C8, SpeakMoneyDelayTimer);
	PutTimer(image, 0x57D4, SpeakMaxedDelayTimer);
	for (int y = 0; y < 130; ++y) {
		for (int x = 0; x < 130; ++x) {
			Put32(image, 0x57E4 + 4 * (y * 130 + x), ThreatPosedEstimates[y][x]);
		}
	}
	std::memcpy(image + 0x15FF4, PlainName, sizeof PlainName);
	std::memcpy(image + 0x16009, UINameString, sizeof UINameString);
	for (int i = 0; i < 21; ++i) {
		Put16(image, 0x1602A + 2 * i, static_cast<unsigned>(UIName[i]));
	}
	Put32(image, 0x16054, static_cast<unsigned>(ColorSchemeIndex));
	Put32(image, 0x16058, static_cast<unsigned>(StartPoint));
	Put32(image, 0x1605C, static_cast<unsigned>(Team));
	PutVector(image, 0x16064, WaypointPath);
	Put32(image, 0x1607C, IdOf(unknown_1607C));
	Put32(image, 0x16080, static_cast<unsigned>(unknown_16080));
	std::memcpy(image + 0x16088, &unused_16088, 8);
	std::memcpy(image + 0x16090, &unused_16090, 8);
	Put32(image, 0x16098, static_cast<unsigned>(unknown_16098));
	std::memcpy(image + 0x1609C, &PredictionEnemyArmor, 4);
	std::memcpy(image + 0x160A0, &PredictionEnemyAir, 4);
	std::memcpy(image + 0x160A4, &PredictionEnemyInfantry, 4);
	Put32(image, 0x160A8, static_cast<unsigned>(TotalOwnedInfantryCost));
	Put32(image, 0x160AC, static_cast<unsigned>(TotalOwnedVehicleCost));
	Put32(image, 0x160B0, static_cast<unsigned>(TotalOwnedAircraftCost));
	Put32(image, 0x160B4, static_cast<unsigned>(PowerSurplus));
	Put32(image, 0x57E0, IdOf(AIGeneral));
}

void HouseClass::Unpack_Image(unsigned char const * image)
{
	AbstractClass::Unpack_Image(image);
	ArrayIndex = static_cast<int>(Get32(image, 0x30));
	Type = FromId<HouseTypeClass>(Get32(image, 0x34));
	CountResourceGatherers = static_cast<int>(Get32(image, 0x158));
	CountResourceDestinations = static_cast<int>(Get32(image, 0x15C));
	CountWarfactories = static_cast<int>(Get32(image, 0x160));
	InfantrySelfHeal = static_cast<int>(Get32(image, 0x164));
	UnitsSelfHeal = static_cast<int>(Get32(image, 0x168));
	AIDifficulty = static_cast<int>(Get32(image, 0x184));
	std::memcpy(&FirepowerMultiplier, image + 0x188, 8);
	std::memcpy(&GroundspeedMultiplier, image + 0x190, 8);
	std::memcpy(&AirspeedMultiplier, image + 0x198, 8);
	std::memcpy(&ArmorMultiplier, image + 0x1A0, 8);
	std::memcpy(&ROFMultiplier, image + 0x1A8, 8);
	std::memcpy(&CostMultiplier, image + 0x1B0, 8);
	std::memcpy(&BuildTimeMultiplier, image + 0x1B8, 8);
	std::memcpy(&RepairDelay, image + 0x1C0, 8);
	std::memcpy(&BuildDelay, image + 0x1C8, 8);
	IQLevel = static_cast<int>(Get32(image, 0x1D0));
	TechLevel = static_cast<int>(Get32(image, 0x1D4));
	AltAllies = Get32(image, 0x1D8);
	StartingCredits = static_cast<int>(Get32(image, 0x1DC));
	StartingEdge = static_cast<int>(Get32(image, 0x1E0));
	AIState_1E4 = static_cast<int>(Get32(image, 0x1E4));
	SideIndex = static_cast<int>(Get32(image, 0x1E8));
	IsHumanPlayer = image[0x1EC] != 0;
	IsInPlayerControl = image[0x1ED] != 0;
	Production = image[0x1EE] != 0;
	AutocreateAllowed = image[0x1EF] != 0;
	NodeLogic_1F0 = image[0x1F0] != 0;
	ShipYardConst_1F1 = image[0x1F1] != 0;
	AITriggersActive = image[0x1F2] != 0;
	AutoBaseBuilding = image[0x1F3] != 0;
	DiscoveredByPlayer = image[0x1F4] != 0;
	Defeated = image[0x1F5] != 0;
	IsGameOver = image[0x1F6] != 0;
	IsWinner = image[0x1F7] != 0;
	IsLoser = image[0x1F8] != 0;
	CiviliansEvacuated = image[0x1F9] != 0;
	FirestormActive = image[0x1FA] != 0;
	HasThreatNode = image[0x1FB] != 0;
	RecheckTechTree = image[0x1FC] != 0;
	IPAddress = static_cast<int>(Get32(image, 0x200));
	TournamentTeamID = static_cast<int>(Get32(image, 0x204));
	LostConnection = image[0x208] != 0;
	SelectedPathIndex = static_cast<int>(Get32(image, 0x20C));
	for (int i = 0; i < 12; ++i) {
		PlanningPaths[i] = FromId<WaypointPathClass>(Get32(image, 0x210 + 4 * i));
	}
	Visionary = static_cast<char>(image[0x240]);
	MapIsClear = image[0x241] != 0;
	IsTiberiumShort = image[0x242] != 0;
	HasBeenSpied = image[0x243] != 0;
	HasBeenThieved = image[0x244] != 0;
	Repairing = image[0x245] != 0;
	IsBuiltSomething = image[0x246] != 0;
	IsResigner = image[0x247] != 0;
	IsGiverUpper = image[0x248] != 0;
	AllToHunt = image[0x249] != 0;
	IsParanoid = image[0x24A] != 0;
	IsToLook = image[0x24B] != 0;
	IQLevel2 = static_cast<int>(Get32(image, 0x24C));
	AIMode = static_cast<int>(Get32(image, 0x250));
	LastBuiltBuildingType = static_cast<int>(Get32(image, 0x26C));
	LastBuiltInfantryType = static_cast<int>(Get32(image, 0x270));
	LastBuiltAircraftType = static_cast<int>(Get32(image, 0x274));
	LastBuiltVehicleType = static_cast<int>(Get32(image, 0x278));
	AllowWinBlocks = static_cast<int>(Get32(image, 0x27C));
	RepairTimer = GetTimer(image, 0x280);
	AlertTimer = GetTimer(image, 0x28C);
	BorrowedTime = GetTimer(image, 0x298);
	PowerBlackoutTimer = GetTimer(image, 0x2A4);
	RadarBlackoutTimer = GetTimer(image, 0x2B0);
	Side2TechInfiltrated = image[0x2BC] != 0;
	Side1TechInfiltrated = image[0x2BD] != 0;
	Side0TechInfiltrated = image[0x2BE] != 0;
	BarracksInfiltrated = image[0x2BF] != 0;
	WarFactoryInfiltrated = image[0x2C0] != 0;
	InfantryAltOwner = Get32(image, 0x2C4);
	UnitAltOwner = Get32(image, 0x2C8);
	AircraftAltOwner = Get32(image, 0x2CC);
	BuildingAltOwner = Get32(image, 0x2D0);
	AirportDocks = static_cast<int>(Get32(image, 0x2D4));
	PoweredUnitCenters = static_cast<int>(Get32(image, 0x2D8));
	CreditsSpent = static_cast<int>(Get32(image, 0x2DC));
	HarvestedCredits = static_cast<int>(Get32(image, 0x2E0));
	StolenBuildingsCredits = static_cast<int>(Get32(image, 0x2E4));
	OwnedUnits = static_cast<int>(Get32(image, 0x2E8));
	OwnedNavy = static_cast<int>(Get32(image, 0x2EC));
	OwnedBuildings = static_cast<int>(Get32(image, 0x2F0));
	OwnedInfantry = static_cast<int>(Get32(image, 0x2F4));
	OwnedAircraft = static_cast<int>(Get32(image, 0x2F8));
	std::memcpy(OwnedTiberium.Tiberiums, image + 0x2FC, sizeof OwnedTiberium.Tiberiums);
	Balance = static_cast<int>(Get32(image, 0x30C));
	TotalStorage = static_cast<int>(Get32(image, 0x310));
	std::memcpy(OwnedWeed.Tiberiums, image + 0x314, sizeof OwnedWeed.Tiberiums);
	unknown_324 = static_cast<int>(Get32(image, 0x324));
	GetTracker(image, 0x328, BuiltAircraftTypes);
	GetTracker(image, 0xB30, BuiltInfantryTypes);
	GetTracker(image, 0x1338, BuiltUnitTypes);
	GetTracker(image, 0x1B40, BuiltBuildingTypes);
	GetTracker(image, 0x2348, KilledAircraftTypes);
	GetTracker(image, 0x2B50, KilledInfantryTypes);
	GetTracker(image, 0x3358, KilledUnitTypes);
	GetTracker(image, 0x3B60, KilledBuildingTypes);
	GetTracker(image, 0x4368, CapturedBuildings);
	GetTracker(image, 0x4B70, CollectedCrates);
	NumAirpads = static_cast<int>(Get32(image, 0x5378));
	NumBarracks = static_cast<int>(Get32(image, 0x537C));
	NumWarFactories = static_cast<int>(Get32(image, 0x5380));
	NumConYards = static_cast<int>(Get32(image, 0x5384));
	NumShipyards = static_cast<int>(Get32(image, 0x5388));
	NumOrePurifiers = static_cast<int>(Get32(image, 0x538C));
	std::memcpy(&CostInfantryMult, image + 0x5390, 4);
	std::memcpy(&CostUnitsMult, image + 0x5394, 4);
	std::memcpy(&CostAircraftMult, image + 0x5398, 4);
	std::memcpy(&CostBuildingsMult, image + 0x539C, 4);
	std::memcpy(&CostDefensesMult, image + 0x53A0, 4);
	PowerOutput = static_cast<int>(Get32(image, 0x53A4));
	PowerDrain = static_cast<int>(Get32(image, 0x53A8));
	Primary_ForAircraft = FromId<FactoryClass>(Get32(image, 0x53AC));
	Primary_ForInfantry = FromId<FactoryClass>(Get32(image, 0x53B0));
	Primary_ForVehicles = FromId<FactoryClass>(Get32(image, 0x53B4));
	Primary_ForShips = FromId<FactoryClass>(Get32(image, 0x53B8));
	Primary_ForBuildings = FromId<FactoryClass>(Get32(image, 0x53BC));
	Primary_Unused1 = FromId<FactoryClass>(Get32(image, 0x53C0));
	Primary_Unused2 = FromId<FactoryClass>(Get32(image, 0x53C4));
	Primary_Unused3 = FromId<FactoryClass>(Get32(image, 0x53C8));
	Primary_ForDefenses = FromId<FactoryClass>(Get32(image, 0x53CC));
	AircraftType_53D0 = static_cast<unsigned char>(image[0x53D0]);
	InfantryType_53D1 = static_cast<unsigned char>(image[0x53D1]);
	VehicleType_53D2 = static_cast<unsigned char>(image[0x53D2]);
	ShipType_53D3 = static_cast<unsigned char>(image[0x53D3]);
	BuildingType_53D4 = static_cast<unsigned char>(image[0x53D4]);
	unknown_53D5 = image[0x53D5];
	unknown_53D6 = image[0x53D6];
	unknown_53D7 = image[0x53D7];
	DefenseType_53D8 = static_cast<unsigned char>(image[0x53D8]);
	OurFlagCarrier = FromId<AbstractClass>(Get32(image, 0x53DC));
	OurFlagCoords = GetCell(image, 0x53E0);
	for (int i = 0; i < 20; ++i) {
		KilledUnitsOfHouses[i] = static_cast<int>(Get32(image, 0x53E4 + 4 * i));
	}
	TotalKilledUnits = static_cast<int>(Get32(image, 0x5434));
	for (int i = 0; i < 20; ++i) {
		KilledBuildingsOfHouses[i] = static_cast<int>(Get32(image, 0x5438 + 4 * i));
	}
	TotalKilledBuildings = static_cast<int>(Get32(image, 0x5488));
	WhoLastHurtMe = static_cast<int>(Get32(image, 0x548C));
	BaseSpawnCell = GetCell(image, 0x5490);
	BaseCenter = GetCell(image, 0x5494);
	Radius = static_cast<int>(Get32(image, 0x5498));
	for (int i = 0; i < 5; ++i) {
		ZoneInfos[i].Aircraft = static_cast<int>(Get32(image, 0x549C + 0xC * i));
		ZoneInfos[i].Armor = static_cast<int>(Get32(image, 0x549C + 0xC * i + 4));
		ZoneInfos[i].Infantry = static_cast<int>(Get32(image, 0x549C + 0xC * i + 8));
	}
	LATime = static_cast<int>(Get32(image, 0x54D8));
	LAEnemy = static_cast<int>(Get32(image, 0x54DC));
	ToCapture = FromId<AbstractClass>(Get32(image, 0x54E0));
	RadarVisibleTo = Get32(image, 0x54E4);
	PointTotal = static_cast<int>(Get32(image, 0x54E8));
	PreferredTargetType = static_cast<int>(Get32(image, 0x54EC));
	PreferredTargetCell = GetCell(image, 0x54F0);
	PreferredDefensiveCell = GetCell(image, 0x54F4);
	PreferredDefensiveCell2 = GetCell(image, 0x54F8);
	PreferredDefensiveCellStartTime = static_cast<int>(Get32(image, 0x54FC));
	OwnedBuildingTypes.Total = static_cast<int>(Get32(image, 0x5500 + 0x10));
	OwnedUnitTypes.Total = static_cast<int>(Get32(image, 0x5514 + 0x10));
	OwnedInfantryTypes.Total = static_cast<int>(Get32(image, 0x5528 + 0x10));
	OwnedAircraftTypes.Total = static_cast<int>(Get32(image, 0x553C + 0x10));
	ActiveBuildingTypes.Total = static_cast<int>(Get32(image, 0x5550 + 0x10));
	ActiveUnitTypes.Total = static_cast<int>(Get32(image, 0x5564 + 0x10));
	ActiveInfantryTypes.Total = static_cast<int>(Get32(image, 0x5578 + 0x10));
	ActiveAircraftTypes.Total = static_cast<int>(Get32(image, 0x558C + 0x10));
	FactoryProducedBuildingTypes.Total = static_cast<int>(Get32(image, 0x55A0 + 0x10));
	FactoryProducedUnitTypes.Total = static_cast<int>(Get32(image, 0x55B4 + 0x10));
	FactoryProducedInfantryTypes.Total = static_cast<int>(Get32(image, 0x55C8 + 0x10));
	FactoryProducedAircraftTypes.Total = static_cast<int>(Get32(image, 0x55DC + 0x10));
	AttackTimer = GetTimer(image, 0x55F0);
	InitialAttackDelay = static_cast<int>(Get32(image, 0x55FC));
	EnemyHouseIndex = static_cast<int>(Get32(image, 0x5600));
	AITimer = GetTimer(image, 0x5634);
	Unknown_Timer_5640 = GetTimer(image, 0x5640);
	ProducingBuildingTypeIndex = static_cast<int>(Get32(image, 0x564C));
	ProducingUnitTypeIndex = static_cast<int>(Get32(image, 0x5650));
	ProducingInfantryTypeIndex = static_cast<int>(Get32(image, 0x5654));
	ProducingAircraftTypeIndex = static_cast<int>(Get32(image, 0x5658));
	RatioAITriggerTeam = static_cast<int>(Get32(image, 0x565C));
	RatioTeamAircraft = static_cast<int>(Get32(image, 0x5660));
	RatioTeamInfantry = static_cast<int>(Get32(image, 0x5664));
	RatioTeamBuildings = static_cast<int>(Get32(image, 0x5668));
	BaseDefenseTeamCount = static_cast<int>(Get32(image, 0x566C));
	for (int i = 0; i < 3; ++i) {
		GetShip(image, 0x5670 + 0x2C * i, DropshipData[i]);
	}
	CurrentDropshipIndex = static_cast<int>(Get32(image, 0x56F4));
	HasCloakingRanges = static_cast<unsigned char>(image[0x56F8]);
	Color = GetColor(image, 0x56F9);
	LaserColor = GetColor(image, 0x56FC);
	Base.Unpack_Image(image + 0x5700);
	RecheckPower = image[0x5778] != 0;
	RecheckRadar = image[0x5779] != 0;
	SpySatActive = image[0x577A] != 0;
	IsBeingDrained = image[0x577B] != 0;
	Edge = static_cast<int>(Get32(image, 0x577C));
	EMPTarget = GetCell(image, 0x5780);
	NukeTarget = GetCell(image, 0x5784);
	Allies = Get32(image, 0x5788);
	DamageDelayTimer = GetTimer(image, 0x578C);
	TeamDelayTimer = GetTimer(image, 0x5798);
	TriggerDelayTimer = GetTimer(image, 0x57A4);
	SpeakAttackDelayTimer = GetTimer(image, 0x57B0);
	SpeakPowerDelayTimer = GetTimer(image, 0x57BC);
	SpeakMoneyDelayTimer = GetTimer(image, 0x57C8);
	SpeakMaxedDelayTimer = GetTimer(image, 0x57D4);
	for (int y = 0; y < 130; ++y) {
		for (int x = 0; x < 130; ++x) {
			ThreatPosedEstimates[y][x] = Get32(image, 0x57E4 + 4 * (y * 130 + x));
		}
	}
	std::memcpy(PlainName, image + 0x15FF4, sizeof PlainName);
	std::memcpy(UINameString, image + 0x16009, sizeof UINameString);
	for (int i = 0; i < 21; ++i) {
		UIName[i] = static_cast<WideChar>(Get16(image, 0x1602A + 2 * i));
	}
	ColorSchemeIndex = static_cast<int>(Get32(image, 0x16054));
	StartPoint = static_cast<int>(Get32(image, 0x16058));
	Team = static_cast<int>(Get32(image, 0x1605C));
	unknown_1607C = FromId<IConnectionPoint>(Get32(image, 0x1607C)); // the saved word, never swizzled
	unknown_16080 = static_cast<int>(Get32(image, 0x16080));
	std::memcpy(&unused_16088, image + 0x16088, 8);
	std::memcpy(&unused_16090, image + 0x16090, 8);
	unknown_16098 = static_cast<int>(Get32(image, 0x16098));
	std::memcpy(&PredictionEnemyArmor, image + 0x1609C, 4);
	std::memcpy(&PredictionEnemyAir, image + 0x160A0, 4);
	std::memcpy(&PredictionEnemyInfantry, image + 0x160A4, 4);
	TotalOwnedInfantryCost = static_cast<int>(Get32(image, 0x160A8));
	TotalOwnedVehicleCost = static_cast<int>(Get32(image, 0x160AC));
	TotalOwnedAircraftCost = static_cast<int>(Get32(image, 0x160B0));
	PowerSurplus = static_cast<int>(Get32(image, 0x160B4));
	// PlanningGrid (+0x16060) is not read back: it is null whenever the
	// game saves (only the base planning sets it, and clears it again).
	AIGeneral = FromId<IAIHouse>(Get32(image, 0x57E0));
}

// gamemd 0x504080 HouseClass::Save(IStream *, BOOL)
long OPENYR_SYSTEM_CALL HouseClass::Save(IStream * stream, int clearDirty)
{
	long result = Internal_Save(stream, clearDirty); // 0x410320
	if (static_cast<int>(result) < 0) {
		return result;
	}
	Base.Save(stream); // +0x5700, slot 1 (0x42F070)
	CounterClass const * const counters[12] = {&OwnedBuildingTypes, &OwnedUnitTypes, &OwnedInfantryTypes,
		&OwnedAircraftTypes, &ActiveBuildingTypes, &ActiveUnitTypes, &ActiveInfantryTypes, &ActiveAircraftTypes,
		&FactoryProducedBuildingTypes, &FactoryProducedUnitTypes, &FactoryProducedInfantryTypes,
		&FactoryProducedAircraftTypes}; // +0x5500 .. +0x55DC
	for (CounterClass const * counter : counters) {
		counter->Save(stream); // 0x49FB70
	}

	result = Write_Pointers(stream, Supers); // +0x254
	if (static_cast<int>(result) < 0) {
		return result;
	}
	result = Write_Pointers(stream, RelatedTags); // +0x38
	if (static_cast<int>(result) < 0) {
		return result;
	}
	// The anger and scout entries as they lie in memory, 8 bytes each.
	// The three bytes after a scout's flag are padding: whatever the
	// memory held in the original, zero here.
	result = Write_List(stream, AngerNodes, 8, [](unsigned char * entry, AngerStruct const & anger) { // +0x5604
		Put32(entry, 0, IdOf(anger.House));
		Put32(entry, 4, static_cast<unsigned>(anger.AngerLevel));
	});
	if (static_cast<int>(result) < 0) {
		return result;
	}
	result = Write_List(stream, ScoutNodes, 8, [](unsigned char * entry, ScoutStruct const & scout) { // +0x561C
		Put32(entry, 0, IdOf(scout.House));
		entry[4] = scout.IsPreferred ? 1 : 0;
	});
	if (static_cast<int>(result) < 0) {
		return result;
	}
	DynamicVectorClass<BuildingClass *> const * const buildings[11] = {&ConYards, &Buildings, &UnitRepairStations,
		&Grinders, &Absorbers, &Bunkers, &Occupiables, &CloningVats, &SecretLabs, &PsychicDetectionBuildings,
		&FactoryPlants}; // +0x50 .. +0x140
	for (DynamicVectorClass<BuildingClass *> const * list : buildings) {
		result = Write_Pointers(stream, *list);
		if (static_cast<int>(result) < 0) {
			return result;
		}
	}

	// Each starting unit as three writes: the type's id, then the cell's X
	// and Y.
	unsigned char word[4] = {};
	int const count = StartingUnits.Count; // +0x17C
	Put32(word, 0, static_cast<unsigned>(count));
	result = stream->Write(word, 4, nullptr);
	if (static_cast<int>(result) < 0) {
		return result;
	}
	for (int i = 0; i < count; ++i) {
		StartingTechnoStruct const * const start = StartingUnits.Items[i];
		Put32(word, 0, IdOf(start->Unit));
		result = stream->Write(word, 4, nullptr);
		if (static_cast<int>(result) < 0) {
			return result;
		}
		Put16(word, 0, static_cast<unsigned>(static_cast<unsigned short>(start->Cell.X)));
		result = stream->Write(word, 2, nullptr);
		if (static_cast<int>(result) < 0) {
			return result;
		}
		Put16(word, 0, static_cast<unsigned>(static_cast<unsigned short>(start->Cell.Y)));
		result = stream->Write(word, 2, nullptr);
		if (static_cast<int>(result) < 0) {
			return result;
		}
	}

	// Whether there is an outside AI (+0x57E0). The original then asks it
	// for IPersistStream (0x820270) and saves it through OleSaveToStream
	// (0x7E15F4), answering that. Modelling: the model has no such
	// objects and nothing in the game makes one; a set pointer writes the
	// word alone.
	Put32(word, 0, AIGeneral != nullptr ? 1u : 0u);
	result = stream->Write(word, 4, nullptr);
	return result;
}

// gamemd 0x503040 HouseClass::Load(IStream *)
long OPENYR_SYSTEM_CALL HouseClass::Load(IStream * stream)
{
	DynamicVectorClass<BuildingClass *> * const buildings[11] = {&ConYards, &Buildings, &UnitRepairStations,
		&Grinders, &Absorbers, &Bunkers, &Occupiables, &CloningVats, &SecretLabs, &PsychicDetectionBuildings,
		&FactoryPlants}; // +0x50 .. +0x140

	// What the house holds goes first: each building list cleared (slot
	// 3); the starting units freed from the last (operator delete
	// 0x7C8B3D), then their list cleared.
	for (DynamicVectorClass<BuildingClass *> * list : buildings) {
		list->Clear();
	}
	for (int i = StartingUnits.Count - 1; i >= 0; --i) { // +0x17C
		delete StartingUnits.Items[i]; // +0x170
	}
	StartingUnits.Clear();
	// Each connection point released until it lets go (Release, slot 2,
	// until it answers 0), its entry then null; the list cleared.
	for (int i = 0; i < WaypointPath.Count; ++i) { // +0x16074
		// FIX HouseLoadNullConnection: the executable calls Release through
		// a null entry; this passes it over.
		if (!Fixes::Enabled || WaypointPath.Items[i] != nullptr) {
			while (WaypointPath.Items[i]->Release() != 0) {
			}
		}
		WaypointPath.Items[i] = nullptr; // +0x16068
	}
	WaypointPath.Clear();
	// Each superweapon deleted (slot 8 with the flag; a null entry is not)
	// and taken off the front of the list (RemoveItem inlined).
	while (Supers.Count != 0) { // +0x264
		if (Supers.Items[0] != nullptr) { // +0x258
			delete Supers.Items[0];
		}
		if (Supers.Count > 0) {
			--Supers.Count;
			for (int i = 0; i < Supers.Count; ++i) {
				Supers.Items[i] = Supers.Items[i + 1];
			}
		}
	}

	// The entries are read into the stack word of the `this` argument
	// (cleared before each read); the starting units' X is read into it
	// as well (2 bytes, not cleared) and their Y into the stream
	// argument's word.
	unsigned char item[4];
	Put32(item, 0, IdOf(this));
	unsigned char streamWord[4];
	Put32(streamWord, 0, IdOf(stream));

	long result = Internal_Load(stream); // 0x410380
	if (static_cast<int>(result) < 0) {
		return result;
	}
	ConstructNoInit(); // 0x4F5190
	Base.Load(stream); // +0x5700, slot 0 (0x42EE30)
	CounterClass * const counters[12] = {&OwnedBuildingTypes, &OwnedUnitTypes, &OwnedInfantryTypes,
		&OwnedAircraftTypes, &ActiveBuildingTypes, &ActiveUnitTypes, &ActiveInfantryTypes, &ActiveAircraftTypes,
		&FactoryProducedBuildingTypes, &FactoryProducedUnitTypes, &FactoryProducedInfantryTypes,
		&FactoryProducedAircraftTypes}; // +0x5500 .. +0x55DC
	for (CounterClass * counter : counters) {
		counter->Load(stream); // 0x49FBE0
	}

	Swizzle_One(Type);                // +0x34
	Swizzle_One(Primary_ForInfantry); // +0x53B0
	Swizzle_One(Primary_ForVehicles); // +0x53B4
	Swizzle_One(Primary_ForAircraft); // +0x53AC
	Swizzle_One(Primary_ForShips);    // +0x53B8
	Swizzle_One(Primary_ForBuildings); // +0x53BC
	Swizzle_One(Primary_Unused1);     // +0x53C0
	Swizzle_One(Primary_Unused2);     // +0x53C4
	Swizzle_One(Primary_Unused3);     // +0x53C8
	Swizzle_One(Primary_ForDefenses); // +0x53CC
	Swizzle_One(ToCapture);           // +0x54E0
	for (WaypointPathClass *& path : PlanningPaths) { // +0x210, 12
		Swizzle_One(path);
	}
	// Quirk kept: the loading constructor has just set each ship's Count
	// to 0, so no type is handed over.
	for (DropshipStruct & ship : DropshipData) { // +0x5670, 3
		ship.Swizzle_Types(); // 0x4B6BB0
	}

	result = Read_Pointers(stream, Supers, item); // +0x254
	if (static_cast<int>(result) < 0) {
		return result;
	}
	result = Read_Pointers(stream, RelatedTags, item); // +0x38
	if (static_cast<int>(result) < 0) {
		return result;
	}

	// The anger entries, 8 bytes each into a cleared block; each one's
	// house to the swizzle manager.
	unsigned count = 0;
	result = Read_Count(stream, count);
	if (static_cast<int>(result) < 0) {
		return result;
	}
	unsigned char entry[8] = {};
	for (; count != 0; --count) {
		std::memset(entry, 0, sizeof entry);
		result = stream->Read(entry, 8, nullptr);
		if (static_cast<int>(result) < 0) {
			return result;
		}
		AngerNodes.AddItem(AngerStruct{FromId<HouseClass>(Get32(entry, 0)), static_cast<int>(Get32(entry, 4))}); // +0x5604
	}
	for (int i = 0; i < AngerNodes.Count; ++i) {
		Swizzle_One(AngerNodes.Items[i].House);
	}

	// The scout entries: the house word and the flag byte cleared before
	// each read (the three bytes after the flag keep the last entry's).
	result = Read_Count(stream, count);
	if (static_cast<int>(result) < 0) {
		return result;
	}
	for (; count != 0; --count) {
		Put32(entry, 0, 0);
		entry[4] = 0;
		result = stream->Read(entry, 8, nullptr);
		if (static_cast<int>(result) < 0) {
			return result;
		}
		ScoutNodes.AddItem(ScoutStruct{FromId<HouseClass>(Get32(entry, 0)), entry[4] != 0}); // +0x561C
	}
	// Quirk kept: the loop hands the last entry's house over Count times
	// (it indexes with Count, not with its counter); the manager takes the
	// first request (it clears the pointer) and passes over the others.
	// The entries before the last keep the saving process's addresses
	// (pointing at nothing of this process).
	for (int i = 0; i < ScoutNodes.Count; ++i) {
		Swizzle_One(ScoutNodes.Items[ScoutNodes.Count - 1].House);
	}
	if constexpr (Fixes::Enabled) {
		// FIX ScoutNodesStaleHouses: the executable leaves the entries
		// before the last with the saving process's addresses; this clears
		// them.
		for (int i = 0; i + 1 < ScoutNodes.Count; ++i) {
			ScoutNodes.Items[i].House = nullptr;
		}
	}

	for (DynamicVectorClass<BuildingClass *> * list : buildings) {
		result = Read_Pointers(stream, *list, item);
		if (static_cast<int>(result) < 0) {
			return result;
		}
	}

	// The starting units: each made (operator new 0x7C8E17, 8 bytes)
	// before its type's id (a cleared word), its X and its Y are read.
	result = Read_Count(stream, count);
	if (static_cast<int>(result) < 0) {
		return result;
	}
	for (; count != 0; --count) {
		auto * const start = new StartingTechnoStruct;
		unsigned char id[4] = {};
		result = stream->Read(id, 4, nullptr);
		if (static_cast<int>(result) >= 0) {
			result = stream->Read(item, 2, nullptr);
		}
		if (static_cast<int>(result) >= 0) {
			result = stream->Read(streamWord, 2, nullptr);
		}
		if (static_cast<int>(result) < 0) {
			if constexpr (Fixes::Enabled) {
				// FIX StartingUnitReadLeak: the executable leaks the entry;
				// this frees it.
				delete start;
			}
			return result;
		}
		start->Unit = FromId<TechnoTypeClass>(Get32(id, 0));
		start->Cell = CellStruct{static_cast<short>(Get16(item, 0)), static_cast<short>(Get16(streamWord, 0))};
		if (!StartingUnits.AddItem(start)) { // +0x16C
			if constexpr (Fixes::Enabled) {
				// FIX StartingUnitAddLeak: the executable leaks an entry the
				// list cannot take; this frees it.
				delete start;
			}
		}
	}

	Swizzle_All(Supers);
	Swizzle_All(RelatedTags);
	for (DynamicVectorClass<BuildingClass *> * list : buildings) {
		Swizzle_All(*list);
	}
	for (int i = 0; i < StartingUnits.Count; ++i) {
		// The entry's address is handed over as the pointer's: the type at
		// its start.
		Swizzle_One(StartingUnits.Items[i]->Unit);
	}

	// Whether an outside AI was saved; when so it is made from the stream
	// as an IAIHouse ({96F02EC4-6FE8-11D1-B6FD-00A024DDAFD1}, 0x7E9AF0)
	// through OleLoadFromStream (0x7E15F8), whose answer is the result.
	unsigned char flag[4] = {};
	result = stream->Read(flag, 4, nullptr);
	if (static_cast<int>(result) < 0 || Get32(flag, 0) == 0) {
		return result;
	}
	static ClassID const IAIHouseId{0x96F02EC4u, 0x6FE8, 0x11D1, {0xB6, 0xFD, 0x00, 0xA0, 0x24, 0xDD, 0xAF, 0xD1}};
	return Platform_OleLoadFromStream(stream, IAIHouseId, reinterpret_cast<void **>(&AIGeneral));
}

// gamemd 0x4F5190 HouseClass::HouseClass(NoInit)
void HouseClass::ConstructNoInit()
{
	// AbstractClass's loading constructor (0x4101C0) sets the vtables only.
	Construct_Empty(RelatedTags); // +0x38 (0x510640)
	DynamicVectorClass<BuildingClass *> * const buildings[11] = {&ConYards, &Buildings, &UnitRepairStations,
		&Grinders, &Absorbers, &Bunkers, &Occupiables, &CloningVats, &SecretLabs, &PsychicDetectionBuildings,
		&FactoryPlants}; // +0x50 .. +0x140 (0x510550)
	for (DynamicVectorClass<BuildingClass *> * list : buildings) {
		Construct_Empty(*list);
	}
	Construct_Empty(StartingUnits); // +0x16C (0x510690)
	Construct_Empty(Supers);        // +0x254 (0x510500)
	RepairTimer.StartTime = Unsorted::CurrentFrame; // +0x280; 0xA8ED84
	RepairTimer.TimeLeft = 0;                       // +0x288 (the clock word kept)
	CounterClass * const counters[12] = {&OwnedBuildingTypes, &OwnedUnitTypes, &OwnedInfantryTypes,
		&OwnedAircraftTypes, &ActiveBuildingTypes, &ActiveUnitTypes, &ActiveInfantryTypes, &ActiveAircraftTypes,
		&FactoryProducedBuildingTypes, &FactoryProducedUnitTypes, &FactoryProducedInfantryTypes,
		&FactoryProducedAircraftTypes}; // +0x5500 .. +0x55DC
	for (CounterClass * counter : counters) {
		counter->ConstructNoInit(); // 0x49F9B0
	}
	Construct_Empty(AngerNodes); // +0x5604 (0x5106E0)
	Construct_Empty(ScoutNodes); // +0x561C (0x510780)
	for (DropshipStruct & ship : DropshipData) { // +0x5670, 3
		int const clock = ship.Timer.Clock; // the clock word is not written
		new (&ship) DropshipStruct(); // 0x4B69B0
		ship.Timer.Clock = clock;
	}
	Base.ConstructNoInit(); // +0x5700 (0x42F1E0)
	Construct_Empty(WaypointPath); // +0x16064 (inlined)
	// The object's four vtables and the three of the interfaces at +0x24,
	// +0x28 and +0x2C are the language's part.
}
