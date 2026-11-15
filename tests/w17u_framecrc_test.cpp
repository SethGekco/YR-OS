// The frame's sync check value (wave 17b, upper range):
// Game::ComputeFrameCRC.
// VERIFIES 0x64DAB0
//
// Expected values from a Python model of the disassembly (each step the
// value rotated left by one bit plus the term; places as X / 10 plus
// Y / 10 times 0x10000 toward zero; facings ((Raw >> 7) + 1) >> 1 in a
// byte): for the scene below, 0x23770462 before the randomizer's draw, so
// 0x46EE08C4 plus the draw at the end. The scenario's draws are replayed on
// a copy of its randomizer: the first goes into the CRC, the second is
// LogFrameCRC's (FrameRandom while the sync log is off).
#include "fakes.h"

#include "aircraft/aircraftclass.h"
#include "building/buildingclass.h"
#include "display/displayclass.h"
#include "event/eventclass.h"
#include "game/globals.h"
#include "game/synclog.h"
#include "house/houseclass.h"
#include "infantry/infantryclass.h"
#include "layer/logicclass.h"
#include "scenario/scenarioclass.h"
#include "unit/unitclass.h"

#include <cstdio>
#include <new>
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

// A vector pointed at the test's items for the length of a scope.
template<class T>
struct Lend
{
	Lend(DynamicVectorClass<T> & vector, T * items, int count)
		: Vector(vector), Items(vector.Items), Count(vector.Count), Capacity(vector.Capacity), Allocated(vector.IsAllocated)
	{
		vector.Items = items;
		vector.Count = count;
		vector.Capacity = count;
		vector.IsAllocated = false;
	}
	~Lend()
	{
		Vector.Items = Items;
		Vector.Count = Count;
		Vector.Capacity = Capacity;
		Vector.IsAllocated = Allocated;
	}
	Lend(Lend const &) = delete;
	Lend & operator=(Lend const &) = delete;
	DynamicVectorClass<T> & Vector;
	T * Items;
	int Count;
	int Capacity;
	bool Allocated;
};

DirStruct Dir(unsigned short raw)
{
	return DirStruct{raw, 0};
}

// The scene: two soldiers, two vehicles, an aircraft (not counted), a
// building, three houses, layer objects (an animation of id -2 skipped, one
// of id 9 counted, an infantry-kind object of id -2 counted) and logic
// objects (the skipped animation again, a building-kind object). Made once,
// never deleted.
struct Scene
{
	Scene()
	{
		FakeInfantry * soldier = new FakeInfantry;
		soldier->Location = CoordStruct{1234, -567, 80};
		soldier->PrimaryFacing.SetCurrent(Dir(0x4000));
		Infantry.push_back(soldier);
		soldier = new FakeInfantry;
		soldier->Location = CoordStruct{-1239, 2560, 0};
		soldier->PrimaryFacing.SetCurrent(Dir(0xFFC0)); // rounds to 256: the byte 0
		Infantry.push_back(soldier);

		FakeUnit * unit = new FakeUnit;
		unit->Location = CoordStruct{2560, 2560, 0};
		unit->PrimaryFacing.SetCurrent(Dir(0x00BF));
		unit->SecondaryFacing.SetCurrent(Dir(0x8000));
		Units.push_back(unit);
		unit = new FakeUnit;
		unit->Location = CoordStruct{0, 0, 0};
		unit->SecondaryFacing.SetCurrent(Dir(0x0080));
		Units.push_back(unit);

		FakeAircraft * const plane = new FakeAircraft;
		plane->Location = CoordStruct{99, 19, 0};
		plane->PrimaryFacing.SetCurrent(Dir(0x2000));
		Aircraft.push_back(plane);

		FakeBuilding * const building = new FakeBuilding;
		building->Location = CoordStruct{10, 10, 0};
		building->PrimaryFacing.SetCurrent(Dir(0x2000));
		Buildings.push_back(building);

		bool const clear[3] = {true, false, true};
		for (int i = 0; i < 3; ++i) {
			Houses[i] = new HouseClass;
			Houses[i]->MapIsClear = clear[i];
		}

		Skipped = new FakeObject(AbstractType::Anim);
		Skipped->UniqueID = -2;
		Skipped->Location = CoordStruct{7000, 7000, 0};
		FakeObject * object = new FakeObject(AbstractType::Unit);
		object->UniqueID = 3;
		object->Location = CoordStruct{100, 200, 0};
		Layer0 = {object, Skipped};
		object = new FakeObject(AbstractType::Anim);
		object->UniqueID = 9;
		object->Location = CoordStruct{30, 40, 0};
		Layer2 = {object};
		object = new FakeObject(AbstractType::Infantry);
		object->UniqueID = -2;
		object->Location = CoordStruct{-55, -7, 0};
		Layer4 = {object};
		object = new FakeObject(AbstractType::Building);
		object->UniqueID = 4;
		object->Location = CoordStruct{5, 1234567, 0};
		Logic = {Skipped, object};
	}

	HouseClass * Houses[3] = {};
	FakeObject * Skipped = nullptr;
	std::vector<InfantryClass *> Infantry;
	std::vector<UnitClass *> Units;
	std::vector<AircraftClass *> Aircraft;
	std::vector<BuildingClass *> Buildings;
	std::vector<ObjectClass *> Layer0;
	std::vector<ObjectClass *> Layer2;
	std::vector<ObjectClass *> Layer4;
	std::vector<ObjectClass *> Logic;
};

// The scene (or nothing) lent to the arrays the function reads.
struct Installed
{
	Installed(Scene * s)
		: InfantryArray(InfantryClass::Array, s ? s->Infantry.data() : nullptr, s ? static_cast<int>(s->Infantry.size()) : 0)
		, UnitArray(UnitClass::Array, s ? s->Units.data() : nullptr, s ? static_cast<int>(s->Units.size()) : 0)
		, AircraftArray(AircraftClass::Array, s ? s->Aircraft.data() : nullptr, s ? static_cast<int>(s->Aircraft.size()) : 0)
		, BuildingArray(BuildingClass::Array, s ? s->Buildings.data() : nullptr, s ? static_cast<int>(s->Buildings.size()) : 0)
		, L0(LayerArray[0], s ? s->Layer0.data() : nullptr, s ? static_cast<int>(s->Layer0.size()) : 0)
		, L1(LayerArray[1], nullptr, 0)
		, L2(LayerArray[2], s ? s->Layer2.data() : nullptr, s ? static_cast<int>(s->Layer2.size()) : 0)
		, L3(LayerArray[3], nullptr, 0)
		, L4(LayerArray[4], s ? s->Layer4.data() : nullptr, s ? static_cast<int>(s->Layer4.size()) : 0)
		, LogicArray(LogicClass::Instance, s ? s->Logic.data() : nullptr, s ? static_cast<int>(s->Logic.size()) : 0)
		, SavedHouses(HouseClass::ArrayItems)
		, SavedHouseCount(HouseClass::ArrayCount)
	{
		HouseClass::ArrayItems = s ? s->Houses : nullptr;
		HouseClass::ArrayCount = s ? 3 : 0;
	}
	~Installed()
	{
		HouseClass::ArrayItems = SavedHouses;
		HouseClass::ArrayCount = SavedHouseCount;
	}
	Lend<InfantryClass *> InfantryArray;
	Lend<UnitClass *> UnitArray;
	Lend<AircraftClass *> AircraftArray;
	Lend<BuildingClass *> BuildingArray;
	Lend<ObjectClass *> L0;
	Lend<ObjectClass *> L1;
	Lend<ObjectClass *> L2;
	Lend<ObjectClass *> L3;
	Lend<ObjectClass *> L4;
	Lend<ObjectClass *> LogicArray;
	HouseClass ** SavedHouses;
	int SavedHouseCount;
};

ScenarioClass * scenario = nullptr;

void TestScene(Scene & scene)
{
	Installed installed(&scene);
	Game::EnableMPSyncDebug = false;
	EventClass::CurrentFrameCRC = 0xFFFFFFFFu; // started from 0
	Unsorted::CurrentFrame = 77;
	Randomizer twin = scenario->Random;
	int const draw = twin.Random();
	int const logged = twin.Random();
	Game::FrameRandom = 0;
	Game::ComputeFrameCRC();
	Check("scene: the CRC (0x23770462 rotated, plus the draw)",
		EventClass::CurrentFrameCRC == 0x46EE08C4u + static_cast<unsigned>(draw));
	Check("scene: LogFrameCRC drew the next (the sync log off)", Game::FrameRandom == logged);
	Check("scene: two draws taken", scenario->Random.Random() == twin.Random());

	// The third house's MapIsClear now false: the model gives 0x23770452
	// before the draw (the houses are read).
	scene.Houses[2]->MapIsClear = false;
	twin = scenario->Random;
	int const again = twin.Random();
	Game::ComputeFrameCRC();
	Check("scene: the third house's byte counted", EventClass::CurrentFrameCRC == 0x46EE08A4u + static_cast<unsigned>(again));
	scene.Houses[2]->MapIsClear = true;
}

void TestEmptyLogged()
{
	Installed installed(nullptr);
	Game::EnableMPSyncDebug = true;
	Unsorted::CurrentFrame = 0x1FF; // slot 0xFF
	SyncLogFrame & frame = Game::SyncLog[0xFF];
	Randomizer twin = scenario->Random;
	int const draw = twin.Random();
	int const logged = twin.Random();
	Game::ComputeFrameCRC();
	Check("empty: the CRC is the draw alone", EventClass::CurrentFrameCRC == static_cast<unsigned>(draw));
	Check("empty: logged into slot CurrentFrame % 256", frame.CRC == static_cast<unsigned>(draw) && frame.Frame == 0x1FF
		&& frame.Random == logged);
	::operator delete(frame.Buffer);
	frame.Buffer = nullptr;
	frame.BufferSize = 0;
	Game::EnableMPSyncDebug = false;
}

} // namespace

int main()
{
	static ScenarioClass theScenario;
	ScenarioClass * const saved = ScenarioClass::Instance;
	ScenarioClass::Instance = &theScenario;
	scenario = &theScenario;
	scenario->Random = Randomizer(0x1234);
	Scene * const scene = new Scene;

	TestScene(*scene);
	TestEmptyLogged();

	ScenarioClass::Instance = saved;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w17u_framecrc: all passed\n");
	return 0;
}
