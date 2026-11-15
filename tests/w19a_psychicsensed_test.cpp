// VERIFIES 0x43B150 (TechnoClass::IsPsychicSensed)
//
// Whether the player's psychic detectors sense what an object is after
// (wave 19a, foundation pass): never for an allied owner; each working
// detector (IsPowerOnline) whose type's radius (x 256 leptons) reaches the
// object's Target (a techno's coordinates, a cell's centre; nothing else)
// or, for a foot, where it is going (the last of the array at +0x588, else
// Destination; a cell or a techno). Expected values by hand from the
// disassembly: 3-4-5 triangles and the radius's edge, with the table
// root's truncation as tests/w18a_psychic_test.cpp found it (513 in, 514
// out at 512).
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "fakes.h"
#include "house/houseclass.h"

#include <cstdio>
#include <cstring>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

// A building whose power and position the test sets (never destroyed);
// also the techno targets (its flags set by the test).
struct Spot : BuildingClass
{
	bool Online = true;
	CoordStruct At{};
	bool IsPowerOnline() const override { return Online; }
	CoordStruct * GetCoords(CoordStruct * coords) const override
	{
		*coords = At;
		return coords;
	}
};

// Zeroed storage read as the class (only the fields set are read).
template<class T>
T * Raw()
{
	alignas(T) static unsigned char bytes[sizeof(T)];
	std::memset(bytes, 0, sizeof(bytes));
	return reinterpret_cast<T *>(bytes);
}

unsigned char const TechnoFlags = static_cast<unsigned char>(AbstractFlag::Techno)
	| static_cast<unsigned char>(AbstractFlag::Object);
unsigned char const FootFlags = TechnoFlags | static_cast<unsigned char>(AbstractFlag::Foot);

} // namespace

int main()
{
	HouseClass * const player = Raw<HouseClass>();
	player->ArrayIndex = 0;
	alignas(HouseClass) static unsigned char enemyBytes[sizeof(HouseClass)];
	std::memset(enemyBytes, 0, sizeof(enemyBytes));
	HouseClass * const enemy = reinterpret_cast<HouseClass *>(enemyBytes);
	enemy->ArrayIndex = 1;
	BuildingTypeClass * const type = Raw<BuildingTypeClass>();
	type->PsychicDetectionRadius = 2; // 512 leptons
	HouseClass * const savedPlayer = HouseClass::CurrentPlayer;
	HouseClass::CurrentPlayer = player;

	Spot * const first = new Spot;
	Spot * const second = new Spot;
	first->Type = type;
	second->Type = type;
	BuildingClass * detectors[2] = {first, second};
	player->PsychicDetectionBuildings.Items = detectors;
	player->PsychicDetectionBuildings.Count = 1;

	FakeUnit * const unit = new FakeUnit;
	unit->Owner = enemy;
	unit->AbstractFlags = TechnoFlags; // not a foot until said
	Spot * const prey = new Spot;
	prey->AbstractFlags = TechnoFlags;
	prey->At = CoordStruct{10000, 10000, 0};

	// The target, a techno: 300, 400 from the detector is 500, in; 600 out.
	unit->Target = prey;
	first->At = CoordStruct{10300, 10400, 0};
	Check("a techno target at 500", unit->IsPsychicSensed());
	first->At = CoordStruct{10600, 10000, 0};
	Check("a techno target at 600", !unit->IsPsychicSensed());
	// The height counts: 0, 300, 400.
	first->At = CoordStruct{10000, 10300, 400};
	Check("the height counts", unit->IsPsychicSensed());

	// Allied (the player's own house, an ally): false whatever the reach.
	unit->Owner = player;
	Check("the player's own", !unit->IsPsychicSensed());
	unit->Owner = enemy;
	player->Allies = 1u << 1;
	Check("an ally", !unit->IsPsychicSensed());
	player->Allies = 0;

	// No detectors; a detector without power; then the second one.
	player->PsychicDetectionBuildings.Count = 0;
	Check("no detectors", !unit->IsPsychicSensed());
	player->PsychicDetectionBuildings.Count = 2;
	first->Online = false;
	second->At = CoordStruct{20000, 20000, 0};
	Check("without power, the second out of reach", !unit->IsPsychicSensed());
	second->At = CoordStruct{10000, 10000 - 100, 0};
	Check("the second detector", unit->IsPsychicSensed());
	first->Online = true;
	player->PsychicDetectionBuildings.Count = 1;

	// The target, a cell: its centre (10, 20: 2688, 5248).
	CellClass cell;
	cell.MapCoords = CellStruct{10, 20};
	CoordStruct centre;
	cell.GetCellCoords(&centre);
	unit->Target = &cell;
	first->At = CoordStruct{centre.X + 513, centre.Y, centre.Z};
	Check("a cell target, 513 (the table root keeps it in)", unit->IsPsychicSensed());
	first->At = CoordStruct{centre.X + 514, centre.Y, centre.Z};
	Check("a cell target, 514", !unit->IsPsychicSensed());

	// A target that is no techno and no cell (its flags cleared): skipped.
	Spot * const other = new Spot;
	other->AbstractFlags = 0;
	other->At = first->At;
	unit->Target = other;
	Check("another kind of target", !unit->IsPsychicSensed());

	// A foot: where it is going. Destination, a cell (the inline length).
	unit->Target = nullptr;
	first->At = CoordStruct{centre.X - 300, centre.Y + 400, centre.Z};
	unit->Destination = &cell;
	Check("not a foot: the destination is not asked", !unit->IsPsychicSensed());
	unit->AbstractFlags = FootFlags;
	Check("a foot going to a cell at 500", unit->IsPsychicSensed());
	first->At = CoordStruct{centre.X + 514, centre.Y, centre.Z};
	Check("a foot going to a cell at 514", !unit->IsPsychicSensed());
	// The last of the array at +0x588 before Destination.
	first->At = CoordStruct{10300, 10400, 0};
	AbstractClass * queue[2] = {&cell, prey};
	unit->unknown_abstract_array_588.Items = queue;
	unit->unknown_abstract_array_588.Count = 2;
	Check("the array's last (a techno at 500)", unit->IsPsychicSensed());
	unit->unknown_abstract_array_588.Count = 1;
	Check("the array's last (the cell, far)", !unit->IsPsychicSensed());
	unit->unknown_abstract_array_588.Count = 0;
	unit->Destination = other;
	Check("a destination of another kind", !unit->IsPsychicSensed());
	unit->Destination = prey;
	Check("a destination techno at 500", unit->IsPsychicSensed());
	// The target is asked first, then the destination, for each detector.
	unit->Target = &cell;
	Check("a far target, a near destination", unit->IsPsychicSensed());
	unit->Destination = nullptr;
	Check("a far target, no destination", !unit->IsPsychicSensed());

	unit->unknown_abstract_array_588.Items = nullptr;
	unit->Target = nullptr;
	player->PsychicDetectionBuildings.Items = nullptr;
	player->PsychicDetectionBuildings.Count = 0;
	HouseClass::CurrentPlayer = savedPlayer;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w19a_psychicsensed: all passed\n");
	return 0;
}
