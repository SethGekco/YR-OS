// VERIFIES 0x43B4C0 (BuildingClass::PsychicDetects)
//
// The psychic detection test AnimClass::Update asks for a PsiWarning
// animation (wave 18a, foundation pass; the world pass's one seam): the
// player's working PsychicDetectionBuildings within their type's radius
// (times 256 leptons) of the cell's centre, unless the player is allied
// with the animation's house. Expected values by hand from the
// disassembly: 3-4-5 triangles and the radius's edge (the table root
// of the edge cases from the verified Math::sqrt).
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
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

// A building whose power and position the test sets (never destroyed).
struct Detector : BuildingClass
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

} // namespace

int main()
{
	HouseClass * const player = Raw<HouseClass>();
	player->ArrayIndex = 0;
	alignas(HouseClass) static unsigned char otherBytes[sizeof(HouseClass)];
	std::memset(otherBytes, 0, sizeof(otherBytes));
	HouseClass * const enemy = reinterpret_cast<HouseClass *>(otherBytes);
	enemy->ArrayIndex = 1;
	BuildingTypeClass * const type = Raw<BuildingTypeClass>();
	type->PsychicDetectionRadius = 2; // 512 leptons

	HouseClass * const savedPlayer = HouseClass::CurrentPlayer;
	HouseClass::CurrentPlayer = player;

	CellClass cell;
	cell.MapCoords = CellStruct{10, 20};
	CoordStruct centre;
	cell.GetCellCoords(&centre);
	Check("the cell's centre", centre.X == 2688 && centre.Y == 5248);

	Detector * const first = new Detector;
	Detector * const second = new Detector;
	first->Type = type;
	second->Type = type;
	BuildingClass * items[2] = {first, second};
	player->PsychicDetectionBuildings.Items = items;
	player->PsychicDetectionBuildings.Count = 0;

	Check("no detectors", !BuildingClass::PsychicDetects(enemy, &cell));

	player->PsychicDetectionBuildings.Count = 1;
	first->At = CoordStruct{centre.X + 512, centre.Y, centre.Z};
	Check("at the radius's edge", BuildingClass::PsychicDetects(enemy, &cell));
	// The game's table root has float precision: 513 * 513 gives
	// 512.999..., truncated to 512, still in; 514 * 514 gives 513.996...,
	// 513, out (the roots from the verified Math::sqrt, 0x4CAC40).
	first->At = CoordStruct{centre.X + 513, centre.Y, centre.Z};
	Check("a lepton past it: the table root keeps it in", BuildingClass::PsychicDetects(enemy, &cell));
	first->At = CoordStruct{centre.X + 514, centre.Y, centre.Z};
	Check("two leptons past it", !BuildingClass::PsychicDetects(enemy, &cell));
	// 300, 400: 500 leptons.
	first->At = CoordStruct{centre.X - 300, centre.Y + 400, centre.Z};
	Check("a 3-4-5 distance", BuildingClass::PsychicDetects(enemy, &cell));
	// The height counts: 0, 300, 400 again 500; with 1 cell (256) not.
	first->At = CoordStruct{centre.X, centre.Y + 300, centre.Z + 400};
	Check("height counts", BuildingClass::PsychicDetects(enemy, &cell));
	type->PsychicDetectionRadius = 1;
	Check("radius 1", !BuildingClass::PsychicDetects(enemy, &cell));
	// sqrt(65,537) = 256.0019..., truncated to 256: in.
	first->At = CoordStruct{centre.X + 256, centre.Y + 1, centre.Z};
	Check("truncated to the radius", BuildingClass::PsychicDetects(enemy, &cell));
	type->PsychicDetectionRadius = 2;

	// A detector without power is passed over; the next one counts.
	first->At = centre;
	first->Online = false;
	Check("without power", !BuildingClass::PsychicDetects(enemy, &cell));
	player->PsychicDetectionBuildings.Count = 2;
	second->At = CoordStruct{centre.X, centre.Y - 100, centre.Z};
	Check("the second detector", BuildingClass::PsychicDetects(enemy, &cell));

	// Allied with the house (itself, an ally, the same index): false.
	first->Online = true;
	Check("the player's own", !BuildingClass::PsychicDetects(player, &cell));
	player->Allies = 1u << 1;
	Check("an ally", !BuildingClass::PsychicDetects(enemy, &cell));
	player->Allies = 0;
	Check("not allied again", BuildingClass::PsychicDetects(enemy, &cell));
	// No house: IsAlliedWith answers false, so the detectors decide.
	Check("no house", BuildingClass::PsychicDetects(nullptr, &cell));

	player->PsychicDetectionBuildings.Items = nullptr;
	player->PsychicDetectionBuildings.Count = 0;
	HouseClass::CurrentPlayer = savedPlayer;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w18a_psychic: all passed\n");
	return 0;
}
