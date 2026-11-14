// HouseClass's saved game, wave 16b (middle range): the object image
// (Pack_Image / Unpack_Image, not game functions), Save (0x504080), Load
// (0x503040) with the loading constructor (0x4F5190), the drop ships'
// swizzle step, and the connection point lookup of the house's
// IConnectionPointContainer. The stream bytes are checked against the
// disassembly's write order, the loaded house against the saved one and
// the swizzle manager's requests in the order of the disassembly. The
// base plan's and the counters' savers, loaders and loading constructors
// are the lower range's (seams 0x42F070, 0x49FB70, 0x42EE30, 0x49FBE0,
// 0x42F1E0, 0x49F9B0); the handlers here write and read a marker each.
// The stream is tests/w15u_memstorage.h's; failing ones are the test's
// own. Expected values by hand.
#include "game/globals.h"
#include "house/houseclass.h"
#include "platform/com.h"
#include "runtime/pending.h"
#include "super/superclass.h"
#include "swizzle/swizzlemanagerclass.h"
#include "w15u_memstorage.h"

#include <string>

#include <cstdio>
#include <cstring>
#include <vector>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

unsigned Word(std::vector<unsigned char> const & bytes, std::size_t offset)
{
	return static_cast<unsigned>(bytes[offset]) | static_cast<unsigned>(bytes[offset + 1]) << 8
		| static_cast<unsigned>(bytes[offset + 2]) << 16 | static_cast<unsigned>(bytes[offset + 3]) << 24;
}

unsigned Half(std::vector<unsigned char> const & bytes, std::size_t offset)
{
	return static_cast<unsigned>(bytes[offset]) | static_cast<unsigned>(bytes[offset + 1]) << 8;
}

unsigned IdOf(void const * pointer)
{
	return static_cast<unsigned>(reinterpret_cast<std::uintptr_t>(pointer));
}

template<class T>
T * Fake(std::uintptr_t id)
{
	return reinterpret_cast<T *>(id);
}

// A stream that takes everything but fails write number `FailAt` (from 1)
// and every one after it with 0x80030070 (STG_E_MEDIUMFULL).
struct FailingStream : IStream
{
	long Read(void *, unsigned long, unsigned long *) override { return 0; }
	long Write(void const * buffer, unsigned long count, unsigned long *) override
	{
		++Writes;
		if (Writes >= FailAt) {
			return static_cast<long>(0x80030070u);
		}
		auto const * const bytes = static_cast<unsigned char const *>(buffer);
		Bytes.insert(Bytes.end(), bytes, bytes + count);
		return 0;
	}
	int FailAt = 1 << 30;
	int Writes = 0;
	std::vector<unsigned char> Bytes;
};

HouseClass & Filled()
{
	static HouseClass house;
	static StartingTechnoStruct first{Fake<TechnoTypeClass>(0x5150), CellStruct{12, -3}};
	static StartingTechnoStruct second{Fake<TechnoTypeClass>(0x5160), CellStruct{40, 41}};
	static bool made = false;
	if (made) {
		return house;
	}
	made = true;
	house.ArrayIndex = 3;
	house.Type = Fake<HouseTypeClass>(0x1234);
	house.FirepowerMultiplier = 1.25;
	house.IsHumanPlayer = true;
	house.Defeated = true;
	house.TechLevel = 7;
	house.Balance = 5000;
	house.PlanningPaths[2] = Fake<WaypointPathClass>(0x2220);
	house.Visionary = 1;
	house.RepairTimer.StartTime = 40;
	house.RepairTimer.TimeLeft = 90;
	house.OwnedTiberium.Tiberiums[1] = 2.5f;
	house.BuiltUnitTypes.UnitTotals[5] = 11;
	house.BuiltUnitTypes.UnitCount = 6;
	house.KilledBuildingTypes.InNetworkFormat = 1;
	house.CostUnitsMult = 0.75f;
	house.Primary_ForShips = Fake<FactoryClass>(0x3330);
	house.DefenseType_53D8 = 9;
	house.OurFlagCoords = CellStruct{-2, 300};
	house.KilledUnitsOfHouses[19] = 77;
	house.ZoneInfos[4].Infantry = 12;
	house.OwnedUnitTypes.Total = 21;
	house.AttackTimer.Clock = 1;
	house.Color = ColorStruct{10, 20, 30};
	house.Base.PercentBuilt = 64;
	house.Base.Center = CellStruct{50, 60};
	house.Base.BaseAreaHeight = 9;
	house.Base.Owner = &house;
	house.Allies = 0x8001u;
	house.ThreatPosedEstimates[2][3] = 0xABCDEF01u;
	std::strcpy(house.PlainName, "Americans");
	house.UIName[0] = 0x0041;
	house.UIName[1] = 0x00E9;
	house.PredictionEnemyAir = 0.5f;
	house.TotalOwnedAircraftCost = 1200;

	house.Supers.AddItem(Fake<SuperClass>(0x4440));
	house.Supers.AddItem(Fake<SuperClass>(0x4450));
	house.RelatedTags.AddItem(Fake<TagClass>(0x6660));
	house.AngerNodes.AddItem(AngerStruct{Fake<HouseClass>(0x7770), 250});
	house.ScoutNodes.AddItem(ScoutStruct{Fake<HouseClass>(0x7780), true});
	house.ScoutNodes.AddItem(ScoutStruct{Fake<HouseClass>(0x7790), false});
	house.Buildings.AddItem(Fake<BuildingClass>(0x8880));
	house.Buildings.AddItem(Fake<BuildingClass>(0x8890));
	house.Buildings.AddItem(Fake<BuildingClass>(0x88A0));
	house.FactoryPlants.AddItem(Fake<BuildingClass>(0x9990));
	house.StartingUnits.AddItem(&first);
	house.StartingUnits.AddItem(&second);
	return house;
}

void TestImage()
{
	HouseClass & house = Filled();
	Check("image: the size", house.Size() == 0x160B8);
	std::vector<unsigned char> image(0x160B8, 0);
	house.Pack_Image(image.data());
	Check("image: vtable words zero", Word(image, 0) == 0 && Word(image, 0x24) == 0 && Word(image, 0x2C) == 0);
	Check("image: index and type", Word(image, 0x30) == 3 && Word(image, 0x34) == 0x1234);
	double firepower = 0.0;
	std::memcpy(&firepower, image.data() + 0x188, 8);
	Check("image: a double", firepower == 1.25);
	Check("image: bools", image[0x1EC] == 1 && image[0x1ED] == 0 && image[0x1F5] == 1);
	Check("image: tech level, balance", Word(image, 0x1D4) == 7 && Word(image, 0x30C) == 5000);
	Check("image: a planning path", Word(image, 0x210 + 8) == 0x2220 && image[0x240] == 1);
	Check("image: a timer", Word(image, 0x280) == 40 && Word(image, 0x284) == 0 && Word(image, 0x288) == 90);
	float ore = 0.0f;
	std::memcpy(&ore, image.data() + 0x2FC + 4, 4);
	Check("image: storage", ore == 2.5f);
	Check("image: trackers", Word(image, 0x1338 + 5 * 4) == 11 && Word(image, 0x1338 + 0x800) == 6
		&& Word(image, 0x3B60 + 0x804) == 1);
	Check("image: factory, byte, cell", Word(image, 0x53B8) == 0x3330 && image[0x53D8] == 9
		&& Half(image, 0x53E0) == 0xFFFE && Half(image, 0x53E2) == 300);
	Check("image: arrays", Word(image, 0x53E4 + 19 * 4) == 77 && Word(image, 0x549C + 4 * 0xC + 8) == 12);
	Check("image: a counter's header and total", Word(image, 0x5514) == 0 && Word(image, 0x5514 + 0x10) == 21
		&& image[0x5514 + 0xC] == 1);
	Check("image: colour", image[0x56F9] == 10 && image[0x56FA] == 20 && image[0x56FB] == 30);
	Check("image: the base plan", Word(image, 0x5700) == 0 && Word(image, 0x5700 + 0x1C) == 64
		&& Half(image, 0x5750) == 50 && Half(image, 0x5752) == 60 && Word(image, 0x5760) == 9
		&& Word(image, 0x5774) == IdOf(&house) && Word(image, 0x5764) == 0);
	Check("image: allies, threat", Word(image, 0x5788) == 0x8001u && Word(image, 0x57E4 + 4 * (2 * 130 + 3)) == 0xABCDEF01u);
	Check("image: the names", std::memcmp(image.data() + 0x15FF4, "Americans", 10) == 0
		&& Half(image, 0x1602A) == 0x41 && Half(image, 0x1602C) == 0xE9);
	Check("image: the vectors' headers", Word(image, 0x254) == 0 && Word(image, 0x258) == IdOf(house.Supers.Items)
		&& Word(image, 0x264) == 2 && Word(image, 0x268) == 10 && Word(image, 0x78) == 3);
	Check("image: the end", Word(image, 0x160B0) == 1200 && Word(image, 0x57E0) == 0);

	static HouseClass copy;
	copy.Unpack_Image(image.data());
	Check("unpack: fields back", copy.ArrayIndex == 3 && copy.Type == house.Type && copy.FirepowerMultiplier == 1.25
		&& copy.IsHumanPlayer && copy.Defeated && copy.TechLevel == 7 && copy.Balance == 5000
		&& copy.PlanningPaths[2] == house.PlanningPaths[2] && copy.RepairTimer.TimeLeft == 90
		&& copy.OwnedTiberium.Tiberiums[1] == 2.5f && copy.BuiltUnitTypes.UnitTotals[5] == 11
		&& copy.KilledBuildingTypes.InNetworkFormat == 1 && copy.CostUnitsMult == 0.75f
		&& copy.OurFlagCoords.X == -2 && copy.OurFlagCoords.Y == 300 && copy.KilledUnitsOfHouses[19] == 77
		&& copy.ZoneInfos[4].Infantry == 12 && copy.OwnedUnitTypes.Total == 21 && copy.Color.B == 30
		&& copy.Base.PercentBuilt == 64 && copy.Base.Center.Y == 60 && IdOf(copy.Base.Owner) == IdOf(&house)
		&& copy.ThreatPosedEstimates[2][3] == 0xABCDEF01u && std::strcmp(copy.PlainName, "Americans") == 0
		&& copy.UIName[1] == 0xE9 && copy.PredictionEnemyAir == 0.5f && copy.TotalOwnedAircraftCost == 1200);
	Check("unpack: the vectors keep their own", copy.Supers.Count == 0 && copy.Buildings.Count == 0);
	std::vector<unsigned char> again(0x160B8, 0);
	copy.Pack_Image(again.data());
	// The vectors' headers are the copy's own (RelatedTags to
	// StartingUnits, Supers, AngerNodes and ScoutNodes).
	std::memcpy(again.data() + 0x38, image.data() + 0x38, 0x180 - 0x38);
	std::memcpy(again.data() + 0x254, image.data() + 0x254, 0x18);
	std::memcpy(again.data() + 0x5604, image.data() + 0x5604, 0x30);
	Check("unpack: packed again, the same but for the vector headers", again == image);
}

struct Savers
{
	Savers()
		: Base(0x42F070,
			  [this](BaseClass * base, IStream * stream) -> long {
				  ++BaseCalls;
				  unsigned char const marker[4] = {0xBA, 0x5E, 0, static_cast<unsigned char>(base->PercentBuilt)};
				  stream->Write(marker, 4, nullptr);
				  return static_cast<long>(0x80004005u); // not looked at
			  })
		, Counter(0x49FB70, [this](CounterClass const * counter, IStream * stream) -> long {
			++CounterCalls;
			unsigned char const marker[2] = {0xC0, static_cast<unsigned char>(counter->Total)};
			stream->Write(marker, 2, nullptr);
			return static_cast<long>(0x80004005u);
		})
	{
	}
	int BaseCalls = 0;
	int CounterCalls = 0;
	Pending::Handler Base;
	Pending::Handler Counter;
};

void TestSave()
{
	HouseClass & house = Filled();
	for (int i = 0; i < 12; ++i) {
		CounterClass * const counters[12] = {&house.OwnedBuildingTypes, &house.OwnedUnitTypes, &house.OwnedInfantryTypes,
			&house.OwnedAircraftTypes, &house.ActiveBuildingTypes, &house.ActiveUnitTypes, &house.ActiveInfantryTypes,
			&house.ActiveAircraftTypes, &house.FactoryProducedBuildingTypes, &house.FactoryProducedUnitTypes,
			&house.FactoryProducedInfantryTypes, &house.FactoryProducedAircraftTypes};
		counters[i]->Total = 100 + i;
	}
	std::vector<unsigned char> bytes;
	{
		Savers savers;
		int live = 0;
		int commits = 0;
		auto * const stream = new W15uStorage::MemoryStream(bytes, live, commits); // one reference
		house.Dirty = true;
		long const result = house.Save(stream, 1);
		stream->Release();
		Check("save: the stream let go", live == 0);
		Check("save: 0", result == 0);
		Check("save: not dirty", !house.Dirty);
		Check("save: the savers once each, their answers not read", savers.BaseCalls == 1 && savers.CounterCalls == 12);
	}

	// The address, the image, the base's marker, the twelve counters'.
	std::size_t at = 0;
	Check("save: the address", Word(bytes, 0) == IdOf(&house));
	at = 4;
	Check("save: the image", bytes.size() > at + 0x160B8 && Word(bytes, at + 0x30) == 3 && Word(bytes, at + 0x30C) == 5000);
	at += 0x160B8;
	Check("save: the base plan", bytes[at] == 0xBA && bytes[at + 1] == 0x5E && bytes[at + 3] == 64);
	at += 4;
	bool counted = true;
	for (int i = 0; i < 12; ++i) {
		counted = counted && bytes[at + 2 * i] == 0xC0 && bytes[at + 2 * i + 1] == 100 + i;
	}
	Check("save: the counters in order", counted);
	at += 24;
	Check("save: Supers", Word(bytes, at) == 2 && Word(bytes, at + 4) == 0x4440 && Word(bytes, at + 8) == 0x4450);
	at += 12;
	Check("save: RelatedTags", Word(bytes, at) == 1 && Word(bytes, at + 4) == 0x6660);
	at += 8;
	Check("save: AngerNodes", Word(bytes, at) == 1 && Word(bytes, at + 4) == 0x7770 && Word(bytes, at + 8) == 250);
	at += 12;
	Check("save: ScoutNodes", Word(bytes, at) == 2 && Word(bytes, at + 4) == 0x7780 && Word(bytes, at + 8) == 1
		&& Word(bytes, at + 12) == 0x7790 && Word(bytes, at + 16) == 0);
	at += 20;
	Check("save: ConYards empty", Word(bytes, at) == 0);
	at += 4;
	Check("save: Buildings", Word(bytes, at) == 3 && Word(bytes, at + 4) == 0x8880 && Word(bytes, at + 12) == 0x88A0);
	at += 16;
	bool empty = true;
	for (int i = 0; i < 8; ++i) { // UnitRepairStations .. PsychicDetectionBuildings
		empty = empty && Word(bytes, at + 4 * i) == 0;
	}
	Check("save: eight empty lists", empty);
	at += 32;
	Check("save: FactoryPlants", Word(bytes, at) == 1 && Word(bytes, at + 4) == 0x9990);
	at += 8;
	Check("save: StartingUnits", Word(bytes, at) == 2 && Word(bytes, at + 4) == 0x5150 && Half(bytes, at + 8) == 12
		&& Half(bytes, at + 10) == 0xFFFD && Word(bytes, at + 12) == 0x5160 && Half(bytes, at + 16) == 40
		&& Half(bytes, at + 18) == 41);
	at += 20;
	Check("save: no outside AI, the end", Word(bytes, at) == 0 && bytes.size() == at + 4);

	// A failed write ends the save with its answer: the image (writes 1
	// and 2) fails before the savers; after it come the 13 markers the
	// handlers write, then Supers' count; the last word is the last
	// write.
	{
		Savers counting;
		FailingStream failing;
		failing.FailAt = 2;
		Check("save: a failed image", house.Save(&failing, 0) == static_cast<long>(0x80030070u)
			&& counting.BaseCalls == 0 && failing.Writes == 2);
	}
	{
		Savers counting;
		FailingStream failing;
		failing.FailAt = 2 + 13 + 1;
		Check("save: a failed count", house.Save(&failing, 0) == static_cast<long>(0x80030070u)
			&& counting.CounterCalls == 12 && failing.Writes == 2 + 13 + 1);
	}
	{
		// Writes after the markers: Supers 3, RelatedTags 2, Anger 2,
		// Scout 3, the eleven lists 1 + 4 + 8 + 2 = 15, starting units
		// 1 + 3 * 2 = 7: 32; the 33rd is the AI word.
		Savers counting;
		FailingStream failing;
		failing.FailAt = 2 + 13 + 33;
		Check("save: the last word's answer", house.Save(&failing, 0) == static_cast<long>(0x80030070u)
			&& failing.Writes == 2 + 13 + 33);
		failing.FailAt = 2 + 13 + 32;
		failing.Writes = 0;
		failing.Bytes.clear();
		Check("save: a failed cell write", house.Save(&failing, 0) == static_cast<long>(0x80030070u)
			&& failing.Writes == 2 + 13 + 32);
	}
}

// A stream over `Bytes` whose read number `FailAt` (from 1) and every one
// after it fail with 0x8003001E (STG_E_READFAULT).
struct ReadFailing : IStream
{
	long Read(void * buffer, unsigned long count, unsigned long * read) override
	{
		++Reads;
		if (Reads >= FailAt) {
			return static_cast<long>(0x8003001Eu);
		}
		unsigned long const left = static_cast<unsigned long>(Bytes.size()) - Position;
		unsigned long const moved = count < left ? count : left;
		std::memcpy(buffer, Bytes.data() + Position, moved);
		Position += moved;
		if (read != nullptr) {
			*read = moved;
		}
		return 0;
	}
	long Write(void const *, unsigned long, unsigned long *) override { return 0; }
	std::vector<unsigned char> Bytes;
	unsigned long Position = 0;
	int FailAt = 1 << 30;
	int Reads = 0;
};

// The lower range's loaders and loading constructors: each notes itself in
// Events (C a counter's constructor, B the base plan's, L the base plan's
// load, c a counter's load). The loads read the savers' markers back and
// answer a failure, which the house does not look at.
struct Loaders
{
	Loaders()
		: BaseNoInit(0x42F1E0, [this](BaseClass * base) {
			Events += 'B';
			BaseSeen = base;
		})
		, CounterNoInit(0x49F9B0, [this](CounterClass * counter) {
			Events += 'C';
			counter->Total = 0;
		})
		, BaseLoad(0x42EE30,
			  [this](BaseClass * base, IStream * stream) -> long {
				  Events += 'L';
				  unsigned char marker[4] = {};
				  stream->Read(marker, 4, nullptr);
				  base->PercentBuilt = marker[0] == 0xBA && marker[1] == 0x5E ? marker[3] + 1 : -1;
				  return static_cast<long>(0x80004005u);
			  })
		, CounterLoad(0x49FBE0, [this](CounterClass * counter, IStream * stream) -> long {
			Events += 'c';
			unsigned char marker[2] = {};
			stream->Read(marker, 2, nullptr);
			counter->Total = marker[0] == 0xC0 ? 1000 + marker[1] : -1;
			return static_cast<long>(0x80004005u);
		})
	{
	}
	std::string Events;
	BaseClass * BaseSeen = nullptr;
	Pending::Handler BaseNoInit;
	Pending::Handler CounterNoInit;
	Pending::Handler BaseLoad;
	Pending::Handler CounterLoad;
};

// A superweapon that counts its deletions.
struct CountedSuper : SuperClass
{
	static int Deleted;
	~CountedSuper() override
	{
		++Deleted;
	}
};

int CountedSuper::Deleted = 0;

// A connection point: references counted, the interface it names.
struct Point : IConnectionPoint
{
	long QueryInterface(ClassID const &, void ** out) override
	{
		*out = nullptr;
		return static_cast<long>(0x80004002u);
	}
	unsigned long AddRef() override
	{
		++AddRefs;
		return ++References;
	}
	unsigned long Release() override
	{
		++Releases;
		return References > 0 ? --References : 0;
	}
	long GetConnectionInterface(ClassID * id) override
	{
		++Asked;
		if (Writes) {
			*id = Names;
		}
		return 0;
	}
	unsigned long References = 1;
	int AddRefs = 0;
	int Releases = 0;
	int Asked = 0;
	bool Writes = true;
	ClassID Names{};
};

template<class T>
bool Fresh(DynamicVectorClass<T> const & list)
{
	return list.Items == nullptr && list.Capacity == 0 && list.IsInitialized && !list.IsAllocated
		&& list.CapacityIncrement == 10 && list.Count == 0;
}

void Clear_Swizzles()
{
	SwizzleManagerClass::Instance.Swizzles_Old.Clear();
	SwizzleManagerClass::Instance.Swizzles_New.Clear();
}

bool Request(int index, unsigned id, void const * where)
{
	DynamicVectorClass<SwizzlePointerClass> const & old = SwizzleManagerClass::Instance.Swizzles_Old;
	return index < old.Count && old.Items[index].ID == id && old.Items[index].Pointer == where;
}

void TestNoInit()
{
	static HouseClass house;
	house.RelatedTags.AddItem(Fake<TagClass>(0x10));
	house.Grinders.AddItem(Fake<BuildingClass>(0x20));
	house.Supers.AddItem(Fake<SuperClass>(0x30));
	house.AngerNodes.AddItem(AngerStruct{Fake<HouseClass>(0x40), 3});
	house.ScoutNodes.AddItem(ScoutStruct{Fake<HouseClass>(0x50), true});
	house.RepairTimer.StartTime = 5;
	house.RepairTimer.Clock = 6;
	house.RepairTimer.TimeLeft = 7;
	house.OwnedAircraftTypes.Total = 9;
	house.DropshipData[2].Count = 4;
	house.DropshipData[2].TotalCost = 900;
	house.DropshipData[2].Timer.Clock = 8;
	house.DropshipData[2].Types[1] = Fake<TechnoTypeClass>(0x60);
	house.Balance = 77;
	Unsorted::CurrentFrame = 345;
	Loaders loaders;
	house.ConstructNoInit();
	Check("noinit: every list anew", Fresh(house.RelatedTags) && Fresh(house.ConYards) && Fresh(house.Grinders)
		&& Fresh(house.FactoryPlants) && Fresh(house.StartingUnits) && Fresh(house.Supers) && Fresh(house.AngerNodes)
		&& Fresh(house.ScoutNodes) && Fresh(house.WaypointPath));
	Check("noinit: the repair timer started now, empty, its clock kept", house.RepairTimer.StartTime == 345
		&& house.RepairTimer.Clock == 6 && house.RepairTimer.TimeLeft == 0);
	Check("noinit: the counters' and the base plan's constructors", loaders.Events == "CCCCCCCCCCCCB"
		&& loaders.BaseSeen == &house.Base && house.OwnedAircraftTypes.Total == 0);
	DropshipStruct const & ship = house.DropshipData[2];
	Check("noinit: the drop ships again, clock and types kept", ship.Count == 0 && ship.TotalCost == 0
		&& ship.Timer.StartTime == 345 && ship.Timer.TimeLeft == 0x7FFFFFFF && ship.Timer.Clock == 8
		&& ship.Types[1] == Fake<TechnoTypeClass>(0x60));
	Check("noinit: the rest kept", house.Balance == 77);
	Unsorted::CurrentFrame = 0;
}

void TestShips()
{
	Clear_Swizzles();
	DropshipStruct ship;
	ship.Count = 2;
	ship.Types[0] = Fake<TechnoTypeClass>(0x70);
	ship.Types[1] = nullptr;
	ship.Types[2] = Fake<TechnoTypeClass>(0x71);
	ship.Swizzle_Types();
	Check("ship: the first Count types handed over (a null one is not recorded)",
		SwizzleManagerClass::Instance.Swizzles_Old.Count == 1 && Request(0, 0x70, &ship.Types[0])
		&& ship.Types[0] == nullptr && ship.Types[2] == Fake<TechnoTypeClass>(0x71));
	Clear_Swizzles();
	for (TechnoTypeClass *& type : ship.Types) {
		type = Fake<TechnoTypeClass>(0x80);
	}
	ship.TotalCost = 0x81;
	ship.Count = 7;
	ship.Swizzle_Types();
	Check("ship: at most five (guard)", SwizzleManagerClass::Instance.Swizzles_Old.Count == 5 && ship.TotalCost == 0x81);
	Clear_Swizzles();

	alignas(DropshipStruct) unsigned char raw[sizeof(DropshipStruct)];
	std::memset(raw, 0x5A, sizeof raw);
	auto * const made = new (raw) DropshipStruct();
	made->Count = 3;
	made->~DropshipStruct();
	Check("ship: the destructor writes nothing", made->Count == 3 && raw[sizeof raw - 1] == 0x5A);
}

void TestLoad()
{
	HouseClass & house = Filled();
	for (int i = 0; i < 12; ++i) {
		CounterClass * const counters[12] = {&house.OwnedBuildingTypes, &house.OwnedUnitTypes,
			&house.OwnedInfantryTypes, &house.OwnedAircraftTypes, &house.ActiveBuildingTypes, &house.ActiveUnitTypes,
			&house.ActiveInfantryTypes, &house.ActiveAircraftTypes, &house.FactoryProducedBuildingTypes,
			&house.FactoryProducedUnitTypes, &house.FactoryProducedInfantryTypes, &house.FactoryProducedAircraftTypes};
		counters[i]->Total = 100 + i;
	}
	house.DropshipData[1].Count = 2;
	house.DropshipData[1].Types[0] = Fake<TechnoTypeClass>(0xD0D0);
	house.DropshipData[1].Timer.Clock = 5;
	house.DropshipData[1].Timer.TimeLeft = 3;
	house.RepairTimer.Clock = 4;
	std::vector<unsigned char> bytes;
	{
		Savers savers;
		int live = 0;
		int commits = 0;
		auto * const stream = new W15uStorage::MemoryStream(bytes, live, commits);
		Check("load: saved", house.Save(stream, 0) == 0);
		stream->Release();
	}

	// The house loaded over holds lists of its own.
	static HouseClass loaded;
	loaded.Buildings.AddItem(Fake<BuildingClass>(0xB1));
	loaded.SecretLabs.AddItem(Fake<BuildingClass>(0xB2));
	loaded.StartingUnits.AddItem(new StartingTechnoStruct{Fake<TechnoTypeClass>(0xB3), CellStruct{1, 2}});
	loaded.StartingUnits.AddItem(new StartingTechnoStruct{Fake<TechnoTypeClass>(0xB4), CellStruct{3, 4}});
	Point point;
	point.References = 3;
	loaded.WaypointPath.AddItem(&point);
	CountedSuper::Deleted = 0;
	loaded.Supers.AddItem(new CountedSuper);
	loaded.Supers.AddItem(nullptr);
	loaded.Supers.AddItem(new CountedSuper);
	Unsorted::CurrentFrame = 600;
	Clear_Swizzles();
	long result = 0;
	std::string events;
	{
		Loaders loaders;
		int live = 0;
		int commits = 0;
		std::vector<unsigned char> copy = bytes;
		auto * const stream = new W15uStorage::MemoryStream(copy, live, commits);
		result = loaded.Load(stream);
		stream->Release();
		events = loaders.Events;
	}
	Check("load: 0 (the AI word's read)", result == 0);
	Check("load: the old superweapons deleted, the connection point let go", CountedSuper::Deleted == 2
		&& point.Releases == 3 && point.References == 0);
	Check("load: the loading constructors, then the base plan's and the counters' loads", events
		== "CCCCCCCCCCCCBLcccccccccccc");
	Check("load: the image", loaded.ArrayIndex == 3 && loaded.Balance == 5000 && loaded.TechLevel == 7
		&& loaded.FirepowerMultiplier == 1.25 && std::strcmp(loaded.PlainName, "Americans") == 0
		&& loaded.Color.B == 30 && loaded.Base.Center.Y == 60);
	Check("load: the base plan's and the counters' loads ran after the image", loaded.Base.PercentBuilt == 65
		&& loaded.OwnedBuildingTypes.Total == 1100 && loaded.FactoryProducedAircraftTypes.Total == 1111);
	Check("load: the repair timer started now (clock from the image)", loaded.RepairTimer.StartTime == 600
		&& loaded.RepairTimer.TimeLeft == 0 && loaded.RepairTimer.Clock == 4);
	DropshipStruct const & ship = loaded.DropshipData[1];
	Check("load: the drop ships constructed again, their types not handed over", ship.Count == 0
		&& ship.Timer.StartTime == 600 && ship.Timer.TimeLeft == 0x7FFFFFFF && ship.Timer.Clock == 5
		&& ship.Types[0] == Fake<TechnoTypeClass>(0xD0D0));
	Check("load: the lists", loaded.Supers.Count == 2 && loaded.RelatedTags.Count == 1 && loaded.Buildings.Count == 3
		&& loaded.SecretLabs.Count == 0 && loaded.FactoryPlants.Count == 1 && loaded.WaypointPath.Count == 0
		&& loaded.StartingUnits.Count == 2 && loaded.AngerNodes.Count == 1 && loaded.ScoutNodes.Count == 2);
	Check("load: anger and scout entries", loaded.AngerNodes.Items[0].AngerLevel == 250
		&& loaded.ScoutNodes.Items[0].IsPreferred && !loaded.ScoutNodes.Items[1].IsPreferred);
	Check("load: the starting units", loaded.StartingUnits.Items[0]->Cell.X == 12
		&& loaded.StartingUnits.Items[0]->Cell.Y == -3 && loaded.StartingUnits.Items[1]->Cell.X == 40
		&& loaded.StartingUnits.Items[1]->Cell.Y == 41);
	// The requests in the order of the disassembly; the null pointers of
	// the image are not recorded. The first scout entry is null (Changed),
	// the second handed over once.
	SwizzleManagerClass const & swizzle = SwizzleManagerClass::Instance;
	bool const order = Request(0, 0x1234, &loaded.Type) && Request(1, 0x3330, &loaded.Primary_ForShips)
		&& Request(2, 0x2220, &loaded.PlanningPaths[2]) && Request(3, 0x7770, &loaded.AngerNodes.Items[0].House)
		&& Request(4, 0x7790, &loaded.ScoutNodes.Items[1].House) && Request(5, 0x4440, &loaded.Supers.Items[0])
		&& Request(6, 0x4450, &loaded.Supers.Items[1]) && Request(7, 0x6660, &loaded.RelatedTags.Items[0])
		&& Request(8, 0x8880, &loaded.Buildings.Items[0]) && Request(9, 0x8890, &loaded.Buildings.Items[1])
		&& Request(10, 0x88A0, &loaded.Buildings.Items[2]) && Request(11, 0x9990, &loaded.FactoryPlants.Items[0])
		&& Request(12, 0x5150, &loaded.StartingUnits.Items[0]->Unit)
		&& Request(13, 0x5160, &loaded.StartingUnits.Items[1]->Unit);
	Check("load: the swizzle requests", order && swizzle.Swizzles_Old.Count == 14);
	Check("load: the pointers cleared for the manager, the earlier scout null", loaded.Type == nullptr
		&& loaded.Supers.Items[1] == nullptr && loaded.ScoutNodes.Items[0].House == nullptr
		&& loaded.ScoutNodes.Items[1].House == nullptr && loaded.StartingUnits.Items[1]->Unit == nullptr);
	Check("load: the house announced under its saved address", swizzle.Swizzles_New.Count == 1
		&& swizzle.Swizzles_New.Items[0].ID == IdOf(&house) && swizzle.Swizzles_New.Items[0].Pointer == &loaded);
	Check("load: no outside AI", loaded.AIGeneral == nullptr);

	// Cut after the second starting unit's type: its X and Y reads move
	// nothing, so the words keep the first unit's X and Y.
	std::size_t const cut = bytes.size() - 4 - 4;
	{
		Loaders loaders;
		Clear_Swizzles();
		int live = 0;
		int commits = 0;
		std::vector<unsigned char> shorter(bytes.begin(), bytes.begin() + static_cast<std::ptrdiff_t>(cut));
		auto * const stream = new W15uStorage::MemoryStream(shorter, live, commits);
		result = loaded.Load(stream);
		stream->Release();
		Check("load: short reads keep the words", result == 0 && loaded.StartingUnits.Count == 2
			&& loaded.StartingUnits.Items[1]->Cell.X == 12 && loaded.StartingUnits.Items[1]->Cell.Y == -3);
	}

	// A set AI word: the AI is made from the stream; without a class id
	// there the answer is STG_E_READFAULT, with an unknown one
	// REGDB_E_CLASSNOTREG.
	{
		Loaders loaders;
		Clear_Swizzles();
		int live = 0;
		int commits = 0;
		std::vector<unsigned char> flagged = bytes;
		flagged[flagged.size() - 4] = 1;
		auto * stream = new W15uStorage::MemoryStream(flagged, live, commits);
		result = loaded.Load(stream);
		stream->Release();
		Check("load: an AI word without the AI", result == static_cast<long>(0x8003001Eu) && loaded.AIGeneral == nullptr);
		Clear_Swizzles();
		for (int i = 0; i < 16; ++i) {
			flagged.push_back(static_cast<unsigned char>(0x10 + i));
		}
		stream = new W15uStorage::MemoryStream(flagged, live, commits);
		result = loaded.Load(stream);
		stream->Release();
		Check("load: an AI of a class nobody registered", result == static_cast<long>(0x80040154u));
	}

	// A failed read ends the load with its answer: the address (read 1),
	// then, after the base plan's (3) and the counters' (4 to 15) reads,
	// Supers' count (16); the AI word is the last read.
	{
		Loaders loaders;
		Clear_Swizzles();
		ReadFailing failing;
		failing.Bytes = bytes;
		failing.FailAt = 1;
		CountedSuper::Deleted = 0;
		loaded.Supers.AddItem(new CountedSuper);
		Check("load: a failed address read", loaded.Load(&failing) == static_cast<long>(0x8003001Eu)
			&& loaders.Events.empty() && CountedSuper::Deleted == 1 && loaded.Supers.Count == 0);
	}
	{
		Loaders loaders;
		Clear_Swizzles();
		ReadFailing failing;
		failing.Bytes = bytes;
		failing.FailAt = 16;
		Check("load: a failed count read", loaded.Load(&failing) == static_cast<long>(0x8003001Eu)
			&& loaders.Events == "CCCCCCCCCCCCBLcccccccccccc" && failing.Reads == 16 && loaded.Supers.Count == 0);
	}
	{
		// Supers 1 + 2, RelatedTags 2, Anger 2, Scout 3, the lists
		// 1 + 4 + 8 + 2 = 15, the units 1 + 6: 32 after the 15.
		Loaders loaders;
		Clear_Swizzles();
		ReadFailing failing;
		failing.Bytes = bytes;
		failing.FailAt = 15 + 32 + 1;
		Check("load: a failed AI word read", loaded.Load(&failing) == static_cast<long>(0x8003001Eu)
			&& failing.Reads == 48 && loaded.StartingUnits.Count == 2);
		Clear_Swizzles();
		failing.Position = 0;
		failing.Reads = 0;
		failing.FailAt = 15 + 32;
		Check("load: a failed Y read", loaded.Load(&failing) == static_cast<long>(0x8003001Eu)
			&& loaded.StartingUnits.Count == 1);
	}
	Clear_Swizzles();
	Unsorted::CurrentFrame = 0;
}

void TestConnectionPoints()
{
	static HouseClass house;
	Point first;
	first.Names = ClassID{1, 2, 3, {4, 5, 6, 7, 8, 9, 10, 11}};
	Point silent;
	silent.Writes = false;
	Point second;
	second.Names = ClassID{1, 2, 3, {4, 5, 6, 7, 8, 9, 10, 12}};
	house.WaypointPath.AddItem(&first);
	house.WaypointPath.AddItem(&silent);
	house.WaypointPath.AddItem(&second);
	Check("points: E_POINTER without out", house.FindConnectionPoint(second.Names, nullptr) == static_cast<long>(0x80004003u));
	IConnectionPoint * out = &first;
	Check("points: the second's interface", house.FindConnectionPoint(second.Names, &out) == 0 && out == &second
		&& second.AddRefs == 1 && second.References == 2 && first.AddRefs == 0 && first.Asked == 1 && silent.Asked == 1);
	Check("points: the first's interface, found at once", house.FindConnectionPoint(first.Names, &out) == 0 && out == &first
		&& first.AddRefs == 1 && silent.AddRefs == 0);
	ClassID const none{9, 9, 9, {9, 9, 9, 9, 9, 9, 9, 9}};
	out = &first;
	Check("points: none names it", house.FindConnectionPoint(none, &out) == static_cast<long>(0x80040202u)
		&& out == nullptr && second.Asked == 2);
	house.WaypointPath.Clear();
	out = &first;
	Check("points: no points", house.FindConnectionPoint(none, &out) == static_cast<long>(0x80040202u) && out == nullptr);
}

} // namespace

int main()
{
	TestImage();
	// VERIFIES 0x504080
	TestSave();
	// VERIFIES 0x4F5190
	TestNoInit();
	// VERIFIES 0x4B6BB0
	// VERIFIES 0x4B69D0
	TestShips();
	// VERIFIES 0x503040
	TestLoad();
	// VERIFIES 0x502550
	TestConnectionPoints();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("all passed\n");
	return 0;
}
