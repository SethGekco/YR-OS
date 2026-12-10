// The multiplayer sync log of a frame (wave 17a): Game::LogFrameCRC.
// VERIFIES 0x650A90
//
// Expected values by hand from the disassembly. Each logged run is made
// twice: the first allocates the slot's buffer, then the buffer and the
// player lines are filled with 0xAB and the second run is compared byte for
// byte with records built by hand from 0xAB, so that the fields the
// function leaves alone are seen to stay. Places pack as X / 10 plus
// Y / 10 times 0x10000 (toward zero, the sum wrapping); facings as
// ((Raw >> 7) + 1) >> 1 in a byte; speeds as SpeedPercentage times 256,
// truncated, in a byte. The scenario's draws are replayed on a copy of its
// randomizer.
#include "fakes.h"

#include "aircraft/aircraftclass.h"
#include "aircrafttype/aircrafttypeclass.h"
#include "animtype/animtypeclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "convert/colorscheme.h"
#include "display/displayclass.h"
#include "event/eventclass.h"
#include "game/globals.h"
#include "game/synclog.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "infantry/infantryclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "layer/logicclass.h"
#include "locomotion/locomotionclass.h"
#include "scenario/scenarioclass.h"
#include "session/nodenametype.h"
#include "unit/unitclass.h"
#include "unittype/unittypeclass.h"
#include "runtime/fixes.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>
#include <string>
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

// Byte for byte; the first difference is printed.
void CheckBytes(char const * what, void const * got, void const * expected, std::size_t size)
{
	unsigned char const * const a = static_cast<unsigned char const *>(got);
	unsigned char const * const b = static_cast<unsigned char const *>(expected);
	for (std::size_t i = 0; i < size; ++i) {
		if (a[i] != b[i]) {
			std::printf("FAIL %s: byte +0x%zX is 0x%02X, expected 0x%02X\n", what, i, a[i], b[i]);
			++failures;
			return;
		}
	}
}

unsigned char const Fill = 0xAB;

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

// Something a techno aims at that is a techno (the flag) and answers slot
// 16 with Index.
struct Mark : FakeObject
{
	Mark(AbstractType kind, int index) : FakeObject(kind), Index(index)
	{
		AbstractFlags = static_cast<unsigned char>(AbstractFlag::Techno) | static_cast<unsigned char>(AbstractFlag::Object);
	}
	int GetArrayIndex() const override { return Index; }
	int Index;
};

// A locomotor whose track answers are given.
struct Track : FakeLocomotion
{
	int OPENYR_SYSTEM_CALL Get_Track_Number() override { return 7; }
	int OPENYR_SYSTEM_CALL Get_Track_Index() override { return 3; }
	int OPENYR_SYSTEM_CALL Get_Speed_Accum() override { return 0x12345; }
};

DirStruct Dir(unsigned short raw)
{
	return DirStruct{raw, 0};
}

template<class Type>
Type * MakeType(char const * id, int index)
{
	Type * const type = new Type; // never deleted
	std::strcpy(type->ID, id);
	type->ArrayIndex = index;
	return type;
}

SyncLogTechno BlankTechno()
{
	SyncLogTechno record;
	std::memset(&record, Fill, sizeof(record));
	return record;
}

SyncLogObject BlankObject()
{
	SyncLogObject record;
	std::memset(&record, Fill, sizeof(record));
	return record;
}

SyncLogHouse BlankHouse()
{
	SyncLogHouse line;
	std::memset(&line, Fill, sizeof(line));
	return line;
}

// The scene: four players, two soldiers, two vehicles, an aircraft, a
// building, five layer objects (one skipped) and two logic objects (one
// skipped). Everything is made once and never deleted.
struct Scene
{
	Scene()
	{
		// Countries: the array holds Americans, Neutral, SPECIAL, Arabs and
		// Confed; the fourth player's country is a Russians whose
		// TypeIndex is 4, so its line names the array's fourth: Confed.
		char const * const ids[5] = {"Americans", "Neutral", "SPECIAL", "Arabs", "Confed"};
		for (int i = 0; i < 5; ++i) {
			Countries[i] = new HouseTypeClass;
			std::strcpy(Countries[i]->ID, ids[i]);
			Countries[i]->TypeIndex = i;
		}
		Russians = new HouseTypeClass;
		std::strcpy(Russians->ID, "Russians");
		Russians->TypeIndex = 4;

		// Colour schemes (added to ColorScheme::Array by the constructor).
		Gold = new ColorScheme;
		Gold->ID = static_cast<char *>(std::malloc(8));
		std::strcpy(Gold->ID, "Gold");
		Long = new ColorScheme;
		Long->ID = static_cast<char *>(std::malloc(40));
		std::strcpy(Long->ID, "ABCDEFGHIJKLMNOPQRSTUVWXYZ012345678"); // 35 characters
		GoldIndex = ColorScheme::Array.FindItemIndex(Gold);
		LongIndex = ColorScheme::Array.FindItemIndex(Long);

		HouseTypeClass * const types[4] = {Countries[0], Countries[1], Countries[2], Russians};
		for (int i = 0; i < 4; ++i) {
			Houses[i] = new HouseClass;
			Houses[i]->Type = types[i];
			Houses[i]->ArrayIndex = i;
			Houses[i]->ColorSchemeIndex = i == 1 ? LongIndex : GoldIndex;
		}
		Houses[0]->IsHumanPlayer = true;

		// Lobby players: house 0 twice (the second, a long name, wins),
		// house 2 once, and one of a house that does not exist.
		char16_t const * const names[4] = {u"First", u"Gamma", u"ABCDEFGHIJKLMNOPQRSTUVWX", u"Nobody"};
		int const of[4] = {0, 2, 0, 9};
		for (int i = 0; i < 4; ++i) {
			Nodes[i] = new NodeNameType{};
			std::memcpy(Nodes[i]->Name, names[i], (std::char_traits<char16_t>::length(names[i]) + 1) * 2);
			Nodes[i]->HouseIndex = of[i];
		}

		InfantryTypeClass * const e1 = MakeType<InfantryTypeClass>("E1", 3);
		UnitTypeClass * const mtnk = MakeType<UnitTypeClass>("MTNK", 5);
		AircraftTypeClass * const orca = MakeType<AircraftTypeClass>("ORCA", 1);
		BuildingTypeClass * const power = MakeType<BuildingTypeClass>("GAPOWR", 8);
		AnimTypeClass * const fire = MakeType<AnimTypeClass>("FIRE3", 12);

		// What they aim at.
		Near = new CellClass;
		Near->MapCoords = CellStruct{12, 34};
		West = new CellClass;
		West->MapCoords = CellStruct{-3, 5};
		Tank = new Mark(AbstractType::Unit, 77);
		Rifle = new Mark(AbstractType::Infantry, 4);
		Shell = new FakeObject(AbstractType::Bullet);
		Shell->AbstractFlags = static_cast<unsigned char>(AbstractFlag::Object);

		// Soldiers.
		FakeInfantry * soldier = new FakeInfantry;
		soldier->Type = e1;
		soldier->Owner = Houses[1];
		soldier->Location = CoordStruct{1234, -567, 80};
		soldier->PrimaryFacing.SetCurrent(Dir(0x4000));
		soldier->CurrentMission = Mission::Guard;
		soldier->SpeedPercentage = 0.3;
		soldier->Destination = Near;
		soldier->Target = Tank;
		Infantry.push_back(soldier);
		soldier = new FakeInfantry;
		soldier->Type = e1;
		soldier->Owner = Houses[0];
		soldier->Location = CoordStruct{-1239, 2560, 0};
		soldier->PrimaryFacing.SetCurrent(Dir(0xFFC0));
		soldier->QueuedMission = Mission::Move;
		soldier->SpeedPercentage = 1.0;
		soldier->Target = West;
		Infantry.push_back(soldier);

		// Vehicles: the second has no locomotor.
		FakeUnit * unit = new FakeUnit;
		unit->Type = mtnk;
		unit->Owner = Houses[2];
		unit->Location = CoordStruct{2560, 2560, 0};
		unit->PrimaryFacing.SetCurrent(Dir(0x00BF));
		unit->SecondaryFacing.SetCurrent(Dir(0x8000));
		unit->CurrentMission = Mission::Attack;
		unit->SpeedPercentage = 0.75;
		unit->Locomotor = new Track;
		unit->Destination = Shell;
		Units.push_back(unit);
		unit = new FakeUnit;
		unit->Type = mtnk;
		unit->Owner = Houses[0];
		unit->Location = CoordStruct{0, 0, 0};
		unit->SecondaryFacing.SetCurrent(Dir(0x0080));
		if constexpr (!Fixes::Enabled) {
			// FIX SyncLogNoLocomotor: without one the executable raises
			// E_POINTER; the default build gives it the track too.
			unit->Locomotor = new Track;
		}
		Units.push_back(unit);

		FakeAircraft * const plane = new FakeAircraft;
		plane->Type = orca;
		plane->Owner = Houses[1];
		plane->Location = CoordStruct{99, 19, 0};
		plane->PrimaryFacing.SetCurrent(Dir(0x2000));
		plane->CurrentMission = Mission::Move;
		plane->SpeedPercentage = 0.5;
		plane->Destination = Tank;
		plane->Target = Rifle;
		Aircraft.push_back(plane);

		FakeBuilding * const building = new FakeBuilding;
		building->Type = power;
		building->Owner = Houses[2];
		building->Location = CoordStruct{10, 10, 0};
		building->CurrentMission = Mission::Sleep;
		building->Target = Rifle;
		Buildings.push_back(building);

		// Layer and logic objects.
		Skipped = new FakeObject(AbstractType::Anim);
		Skipped->UniqueID = -2;
		FakeObject * object = new FakeObject(AbstractType::Unit, Houses[2]);
		object->TypePtr = mtnk;
		object->Location = CoordStruct{100, 200, 0};
		Layer0 = {object, Skipped};
		object = new FakeObject(AbstractType::Wave);
		object->Location = CoordStruct{-10, -10, 0};
		Layer1 = {object};
		object = new FakeObject(AbstractType::BuildingLight, Houses[0]);
		Layer3.push_back(object);
		object = new FakeObject(AbstractType::Anim);
		object->UniqueID = 9;
		object->TypePtr = fire;
		object->Location = CoordStruct{30, 40, 0};
		Layer3.push_back(object);
		object = new FakeObject(AbstractType::Infantry, Houses[1]);
		object->TypePtr = e1;
		object->Location = CoordStruct{55, 0, 0};
		Logic = {Skipped, object};
	}

	HouseTypeClass * Countries[5] = {};
	HouseTypeClass * Russians = nullptr;
	ColorScheme * Gold = nullptr;
	ColorScheme * Long = nullptr;
	int GoldIndex = -1;
	int LongIndex = -1;
	HouseClass * Houses[4] = {};
	NodeNameType * Nodes[4] = {};
	CellClass * Near = nullptr;
	CellClass * West = nullptr;
	Mark * Tank = nullptr;
	Mark * Rifle = nullptr;
	FakeObject * Shell = nullptr;
	FakeObject * Skipped = nullptr;
	std::vector<InfantryClass *> Infantry;
	std::vector<UnitClass *> Units;
	std::vector<AircraftClass *> Aircraft;
	std::vector<BuildingClass *> Buildings;
	std::vector<ObjectClass *> Layer0;
	std::vector<ObjectClass *> Layer1;
	std::vector<ObjectClass *> Layer3;
	std::vector<ObjectClass *> Logic;
};

Scene * scene = nullptr;
ScenarioClass * scenario = nullptr;

// The scene lent to the arrays the function reads.
struct Installed
{
	explicit Installed(Scene & s)
		: CountryArray(HouseTypeClass::Array, s.Countries, 5)
		, NodeArray(NodeNameType::Array, s.Nodes, 4)
		, InfantryArray(InfantryClass::Array, s.Infantry.data(), static_cast<int>(s.Infantry.size()))
		, UnitArray(UnitClass::Array, s.Units.data(), static_cast<int>(s.Units.size()))
		, AircraftArray(AircraftClass::Array, s.Aircraft.data(), static_cast<int>(s.Aircraft.size()))
		, BuildingArray(BuildingClass::Array, s.Buildings.data(), static_cast<int>(s.Buildings.size()))
		, L0(LayerArray[0], s.Layer0.data(), static_cast<int>(s.Layer0.size()))
		, L1(LayerArray[1], s.Layer1.data(), static_cast<int>(s.Layer1.size()))
		, L2(LayerArray[2], nullptr, 0)
		, L3(LayerArray[3], s.Layer3.data(), static_cast<int>(s.Layer3.size()))
		, L4(LayerArray[4], nullptr, 0)
		, LogicArray(LogicClass::Instance, s.Logic.data(), static_cast<int>(s.Logic.size()))
		, SavedHouses(HouseClass::ArrayItems)
		, SavedHouseCount(HouseClass::ArrayCount)
	{
		HouseClass::ArrayItems = s.Houses;
		HouseClass::ArrayCount = 4;
	}
	~Installed()
	{
		HouseClass::ArrayItems = SavedHouses;
		HouseClass::ArrayCount = SavedHouseCount;
	}
	Lend<HouseTypeClass *> CountryArray;
	Lend<NodeNameType *> NodeArray;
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

void Release(SyncLogFrame & frame)
{
	::operator delete(frame.Buffer);
	frame.Buffer = nullptr;
	frame.BufferSize = 0;
}

void TestDisabled()
{
	Game::EnableMPSyncDebug = false;
	SyncLogFrame & frame = Game::SyncLog[3];
	frame.CRC = 0x5A5A;
	frame.Frame = 77;
	EventClass::CurrentFrameCRC = 0x1111;
	Unsorted::CurrentFrame = 900;
	Randomizer twin = scenario->Random;
	int const expected = twin.Random();
	Game::FrameRandom = 0;
	Game::LogFrameCRC(3);
	Check("off: the draw goes to FrameRandom", Game::FrameRandom == expected);
	Check("off: the slot's CRC is left", frame.CRC == 0x5A5A);
	Check("off: the slot's frame is left", frame.Frame == 77);
	Check("off: no buffer, the start-up's size", frame.Buffer == nullptr && frame.BufferSize == 0x20000);
	int const next = twin.Random();
	Check("off: one draw taken", scenario->Random.Random() == next);
}

void TestLogged()
{
	Installed installed(*scene);
	Game::EnableMPSyncDebug = true;
	EventClass::CurrentFrameCRC = 0xDEADBEEFu;
	Unsorted::CurrentFrame = 4321;
	SyncLogFrame & frame = Game::SyncLog[5];
	Game::FrameRandom = 0x77;

	Game::LogFrameCRC(5);
	// Six technos and seven listed objects: 6 * 0x68 + 7 * 0x28 = 0x388,
	// plus 0x400: room in the 128 KB the start-up gave the slot (0x646E10).
	Check("first run: the start-up's 128 KB allocated", frame.Buffer != nullptr && frame.BufferSize == 0x20000);
	unsigned char * const buffer = frame.Buffer;

	// Again, over 0xAB.
	std::memset(frame.Buffer, Fill, frame.BufferSize);
	std::memset(frame.Houses, Fill, sizeof(frame.Houses));
	Randomizer twin = scenario->Random;
	int const draw = twin.Random();
	Game::LogFrameCRC(5);
	Check("second run: the buffer kept", frame.Buffer == buffer && frame.BufferSize == 0x20000);
	Check("FrameRandom left", Game::FrameRandom == 0x77);
	Check("CRC", frame.CRC == 0xDEADBEEFu);
	Check("the draw", frame.Random == draw);
	Check("one draw taken", scenario->Random.Random() == twin.Random());
	Check("frame", frame.Frame == 4321);

	// The players.
	SyncLogHouse line = BlankHouse();
	std::memcpy(line.Name, "ABCDEFGHIJKLMNOPQRST", 0x14); // the last of house 0's lobby names, cut, unterminated
	line.IsHuman = 1;
	std::strncpy(line.ColorScheme, "Gold", 0x1F);
	line.ColorSchemeEnd = 0;
	line.Index = 0;
	std::strncpy(line.Country, "Americans", 0x1F);
	line.CountryEnd = 0;
	CheckBytes("player 0", &frame.Houses[0], &line, sizeof(line));

	line = BlankHouse();
	std::memcpy(line.Name, "Neutral", 8); // strcpy: the rest left
	line.IsHuman = 0;
	std::memcpy(line.ColorScheme, "ABCDEFGHIJKLMNOPQRSTUVWXYZ01234", 0x1F);
	line.ColorSchemeEnd = 0;
	line.Index = 1;
	std::strncpy(line.Country, "Neutral", 0x1F);
	line.CountryEnd = 0;
	CheckBytes("player 1 (Neutral)", &frame.Houses[1], &line, sizeof(line));

	line = BlankHouse();
	std::strncpy(line.Name, "Gamma", 0x14); // a lobby name before the country
	line.IsHuman = 0;
	std::strncpy(line.ColorScheme, "Gold", 0x1F);
	line.ColorSchemeEnd = 0;
	line.Index = 2;
	std::strncpy(line.Country, "SPECIAL", 0x1F);
	line.CountryEnd = 0;
	CheckBytes("player 2 (SPECIAL, named)", &frame.Houses[2], &line, sizeof(line));

	line = BlankHouse();
	line.Name[0] = 0; // no lobby name, not Neutral or Special
	line.IsHuman = 0;
	std::strncpy(line.ColorScheme, "Gold", 0x1F);
	line.ColorSchemeEnd = 0;
	line.Index = 3;
	std::strncpy(line.Country, "Confed", 0x1F); // the array's entry of the type's index
	line.CountryEnd = 0;
	CheckBytes("player 3 (Russians of index 4)", &frame.Houses[3], &line, sizeof(line));

	for (int i = 4; i < 8; ++i) {
		line = BlankHouse();
		line.Index = -1;
		CheckBytes("players 4 to 7: index -1 only", &frame.Houses[i], &line, sizeof(line));
	}

	// The counts and where the parts start.
	SyncLogTechno const * const technos = reinterpret_cast<SyncLogTechno const *>(buffer);
	SyncLogObject const * const objects = reinterpret_cast<SyncLogObject const *>(technos + 6);
	Check("technos at the start", frame.Technos == technos);
	Check("counts", frame.TechnoCount == 6 && frame.InfantryCount == 2 && frame.UnitCount == 2
		&& frame.AircraftCount == 1 && frame.BuildingCount == 1);
	Check("layer counts", frame.LayerCounts[0] == 1 && frame.LayerCounts[1] == 1 && frame.LayerCounts[2] == 0
		&& frame.LayerCounts[3] == 2 && frame.LayerCounts[4] == 0);
	Check("layer starts", frame.Layers[0] == objects && frame.Layers[1] == objects + 1
		&& frame.Layers[2] == objects + 2 && frame.Layers[3] == objects + 2 && frame.Layers[4] == objects + 4);
	Check("logic", frame.Logic == objects + 4 && frame.LogicCount == 1);

	// Soldier 0: (1234, -567) is 123 and -56: 0x7B + 0xFFC80000.
	SyncLogTechno t = BlankTechno();
	t.Coords = static_cast<int>(0xFFC8007Bu);
	t.TypeIndex = 3;
	std::strncpy(t.TypeID, "E1", 0x17);
	t.TypeIDEnd = 0;
	t.House = 1;
	t.TargetID = 77;
	std::strncpy(t.TargetKind, "Unit", 0x17);
	t.TargetKindEnd = 0;
	t.DestinationID = 0x0022000C; // cell (12, 34)
	std::strncpy(t.DestinationKind, "Cell", 0x17);
	t.DestinationKindEnd = 0;
	t.Facing = 0x40;  // 0x4000
	t.Mission = 5;    // Guard
	t.Speed = 76;     // 0.3 * 256 = 76.8
	CheckBytes("soldier 0", &technos[0], &t, sizeof(t));

	// Soldier 1: (-1239, 2560) is -123 and 256: 0xFFFFFF85 + 0x01000000
	// wraps to 0x00FFFF85; facing 0xFFC0 rounds up to 0x100, kept as 0;
	// speed 1.0 is 256, kept as 0; no destination (the id and the first
	// byte of the kind only); the cell (-3, 5): the X's sign covers the Y.
	t = BlankTechno();
	t.Coords = 0x00FFFF85;
	t.TypeIndex = 3;
	std::strncpy(t.TypeID, "E1", 0x17);
	t.TypeIDEnd = 0;
	t.House = 0;
	t.TargetID = -3;
	std::strncpy(t.TargetKind, "Cell", 0x17);
	t.TargetKindEnd = 0;
	t.DestinationID = 0;
	t.DestinationKind[0] = 0;
	t.Facing = 0;
	t.Mission = 2; // the queued Move
	t.Speed = 0;
	CheckBytes("soldier 1", &technos[1], &t, sizeof(t));

	// Vehicle 0: the locomotor's words; a bullet as destination (id 0).
	t = BlankTechno();
	t.Coords = 0x01000100;
	t.TypeIndex = 5;
	std::strncpy(t.TypeID, "MTNK", 0x17);
	t.TypeIDEnd = 0;
	t.House = 2;
	t.TargetID = 0;
	t.TargetKind[0] = 0;
	t.DestinationID = 0;
	std::strncpy(t.DestinationKind, "Bullet", 0x17);
	t.DestinationKindEnd = 0;
	t.SpeedAccum = 0x12345;
	t.TrackNumber = 7;
	t.TrackIndex = 3;
	t.Facing = 1;          // 0x00BF
	t.TurretFacing = 0x80; // 0x8000
	t.Mission = 1;         // Attack
	t.Speed = 192;         // 0.75
	CheckBytes("vehicle 0", &technos[2], &t, sizeof(t));

	// Vehicle 1: no locomotor under FIX SyncLogNoLocomotor, its words left
	// (the default build gives it the track); no mission at all is -1.
	t = BlankTechno();
	t.Coords = 0;
	t.TypeIndex = 5;
	std::strncpy(t.TypeID, "MTNK", 0x17);
	t.TypeIDEnd = 0;
	t.House = 0;
	t.TargetID = 0;
	t.TargetKind[0] = 0;
	t.DestinationID = 0;
	t.DestinationKind[0] = 0;
	t.Facing = 0;
	t.TurretFacing = 1; // 0x0080
	t.Mission = 0xFF;
	t.Speed = 0;
	if constexpr (!Fixes::Enabled) {
		t.SpeedAccum = 0x12345;
		t.TrackNumber = 7;
		t.TrackIndex = 3;
	}
	CheckBytes("vehicle 1", &technos[3], &t, sizeof(t));

	// The aircraft: (99, 19) is 9 and 1.
	t = BlankTechno();
	t.Coords = 0x00010009;
	t.TypeIndex = 1;
	std::strncpy(t.TypeID, "ORCA", 0x17);
	t.TypeIDEnd = 0;
	t.House = 1;
	t.TargetID = 4;
	std::strncpy(t.TargetKind, "Infantry", 0x17);
	t.TargetKindEnd = 0;
	t.DestinationID = 77;
	std::strncpy(t.DestinationKind, "Unit", 0x17);
	t.DestinationKindEnd = 0;
	t.Facing = 0x20; // 0x2000
	t.Mission = 2;
	t.Speed = 128;
	CheckBytes("aircraft", &technos[4], &t, sizeof(t));

	// The building: destination written as none, no speed.
	t = BlankTechno();
	t.Coords = 0x00010001;
	t.TypeIndex = 8;
	std::strncpy(t.TypeID, "GAPOWR", 0x17);
	t.TypeIDEnd = 0;
	t.House = 2;
	t.TargetID = 4;
	std::strncpy(t.TargetKind, "Infantry", 0x17);
	t.TargetKindEnd = 0;
	t.DestinationID = 0;
	t.DestinationKind[0] = 0;
	t.Facing = 0;
	t.Mission = 0; // Sleep
	CheckBytes("building", &technos[5], &t, sizeof(t));

	// Layer 0: the vehicle-like object; the animation of Fetch_ID -2 skipped.
	SyncLogObject o = BlankObject();
	o.Coords = 0x0014000A;
	o.TypeIndex = 5;
	std::strncpy(o.TypeID, "MTNK", 0x17);
	o.TypeIDEnd = 0;
	o.House = 2;
	o.Kind = 1;
	CheckBytes("layer 0 object", &objects[0], &o, sizeof(o));
	// Layer 1: a wave without a house: (-10, -10) is -1 and -1.
	o = BlankObject();
	o.Coords = static_cast<int>(0xFFFEFFFFu);
	o.TypeIndex = -1;
	o.TypeID[0] = 0;
	o.House = 0xFF;
	o.Kind = 43;
	CheckBytes("layer 1 wave", &objects[1], &o, sizeof(o));
	// Layer 3: a building light, then an animation of another id.
	o = BlankObject();
	o.Coords = 0;
	o.TypeIndex = -1;
	o.TypeID[0] = 0;
	o.House = 0;
	o.Kind = 19;
	CheckBytes("layer 3 light", &objects[2], &o, sizeof(o));
	o = BlankObject();
	o.Coords = 0x00040003;
	o.TypeIndex = 12;
	std::strncpy(o.TypeID, "FIRE3", 0x17);
	o.TypeIDEnd = 0;
	o.House = 0xFF;
	o.Kind = 4;
	CheckBytes("layer 3 animation", &objects[3], &o, sizeof(o));
	// Logic: the skipped animation, then a soldier-like object.
	o = BlankObject();
	o.Coords = 5;
	o.TypeIndex = 3;
	std::strncpy(o.TypeID, "E1", 0x17);
	o.TypeIDEnd = 0;
	o.House = 1;
	o.Kind = 15;
	CheckBytes("logic object", &objects[4], &o, sizeof(o));
	unsigned char after[0x28];
	std::memset(after, Fill, sizeof(after));
	CheckBytes("nothing after the last record", &objects[5], after, sizeof(after));

	Game::EnableMPSyncDebug = false;
	Release(frame);
}

// The buffer: 1,700 logic objects need 68,000 bytes (0x109A0), so 128 KB;
// room enough is the need plus exactly 1 KB.
void TestGrowth()
{
	std::vector<ObjectClass *> many(1700, scene->Logic[1]);
	Lend<ObjectClass *> logic(LogicClass::Instance, many.data(), 1700);
	Lend<InfantryClass *> infantry(InfantryClass::Array, nullptr, 0);
	Lend<UnitClass *> units(UnitClass::Array, nullptr, 0);
	Lend<AircraftClass *> aircraft(AircraftClass::Array, nullptr, 0);
	Lend<BuildingClass *> buildings(BuildingClass::Array, nullptr, 0);
	Lend<ObjectClass *> l0(LayerArray[0], nullptr, 0);
	Lend<ObjectClass *> l1(LayerArray[1], nullptr, 0);
	Lend<ObjectClass *> l2(LayerArray[2], nullptr, 0);
	Lend<ObjectClass *> l3(LayerArray[3], nullptr, 0);
	Lend<ObjectClass *> l4(LayerArray[4], nullptr, 0);
	HouseClass ** const savedHouses = HouseClass::ArrayItems;
	int const savedCount = HouseClass::ArrayCount;
	HouseClass::ArrayItems = nullptr;
	HouseClass::ArrayCount = 0;
	Game::EnableMPSyncDebug = true;
	SyncLogFrame & frame = Game::SyncLog[255];

	Game::LogFrameCRC(255);
	Check("grown to 128 KB", frame.Buffer != nullptr && frame.BufferSize == 0x20000);
	Check("no players: every index -1", frame.Houses[0].Index == -1 && frame.Houses[7].Index == -1);
	Check("1,700 logged", frame.LogicCount == 1700 && frame.TechnoCount == 0);
	SyncLogObject const * const objects = reinterpret_cast<SyncLogObject const *>(frame.Buffer);
	Check("the last record", frame.Logic == objects && objects[1699].Coords == 5 && objects[1699].Kind == 15);

	// Exactly the need plus 1 KB: kept (the size is the test's, smaller
	// than the block).
	unsigned char * const block = frame.Buffer;
	frame.BufferSize = 0x109A0 + 0x400;
	Game::LogFrameCRC(255);
	Check("need plus 1 KB: kept", frame.Buffer == block && frame.BufferSize == 0x109A0 + 0x400);
	// One byte short: grown again.
	frame.BufferSize = 0x109A0 + 0x3FF;
	Game::LogFrameCRC(255);
	Check("one byte short: 128 KB again", frame.Buffer != nullptr && frame.BufferSize == 0x20000);
	Release(frame);

	// No buffer yet but a size: that size is allocated and is room enough.
	frame.BufferSize = 0x30000;
	Game::LogFrameCRC(255);
	Check("first allocation of the slot's size", frame.Buffer != nullptr && frame.BufferSize == 0x30000);
	Release(frame);

	Game::EnableMPSyncDebug = false;
	HouseClass::ArrayItems = savedHouses;
	HouseClass::ArrayCount = savedCount;
}

} // namespace

int main()
{
	static ScenarioClass theScenario;
	scenario = &theScenario;
	ScenarioClass * const savedScenario = ScenarioClass::Instance;
	ScenarioClass::Instance = scenario;
	int const savedFrame = Unsorted::CurrentFrame;
	scene = new Scene; // never deleted, but for the colour schemes

	TestDisabled();
	TestLogged();
	TestGrowth();

	delete scene->Gold;
	delete scene->Long;
	Unsorted::CurrentFrame = savedFrame;
	ScenarioClass::Instance = savedScenario;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
