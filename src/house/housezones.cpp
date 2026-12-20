// HouseClass: the zones around the base.

#include "house/houseclass.h"

#include <bit>

#include "library/delta4.h"
#include "library/delta6.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "runtime/fpu.h"
#include "runtime/math.h"
#include "scenario/scenarioclass.h"
#include "techno/technoclass.h"

// gamemd 0x501AC0 HouseClass::RandomCellInZone(CellStruct *, int) (?)
CellStruct * HouseClass::RandomCellInZone(CellStruct * result, int zone)
{
	// The zero CoordStruct at 0xA8EFF8: "no position".
	CoordStruct place{0, 0, 0};

	int radius = Radius; // +0x5498
	if (radius >= 0x800) {
		radius = 0x800;
	} else if (radius < 0x300) {
		radius = 0x300;
	}

	Randomizer & random = ScenarioClass::Instance->Random; // [0xA8B230] + 0x218

	// The base centre as a position: the centre of its cell (the cell's
	// GetCoords slot), or the zero position for the unset (zero) cell.
	auto const centre = [this]() {
		CellStruct cell;
		GetBaseCenter(&cell);
		if (cell.X == 0 && cell.Y == 0) { // the zero cell at 0xA8EF98
			return CoordStruct{0, 0, 0};
		}
		CoordStruct coords;
		return *MapClass::Instance.GetCellAt(cell)->GetCoords(&coords);
	};

	// A point `distance` leptons from `from` in direction `facing` (a
	// 16-bit turn, north 0, clockwise): the angle is (facing - 0x3FFF)
	// times the constant at 0x7E2810 (-2 pi / 65536, a hair short);
	// Y less the sine and X plus the cosine, each product and sum chopped
	// and truncated.
	// The arithmetic is CoordAlong's (0x50E3A0), inline here.
	auto const offset = [](CoordStruct const & from, int distance, short facing) {
		DirStruct const dir{static_cast<unsigned short>(facing), 0};
		CoordStruct point;
		return *CoordAlong(&point, from, dir, distance);
	};

	// A random direction within an eighth of a turn of `middle` (0, 0x4000,
	// 0x8000 or 0xC000): the two top bits of the random word are replaced
	// by the quarter's, and the top three bits by those of the word below
	// the start of the eighth it then lies in, which turns the quarter
	// back by an eighth.
	auto const direction = [](unsigned word, unsigned middle) {
		unsigned value = (word & 0x3FFF) | middle;
		value ^= (((value & 0xE000) - 1) ^ value) & 0xE000;
		return static_cast<short>(value);
	};

	switch (zone) {
	case 0: {
		int const distance = random.RandomRanged(0, radius);
		CoordStruct const from = centre();
		CoordStruct near;
		place = *MapClass::GetRandomCoordsNear(near, from, distance, true);
		break;
	}
	case 1:
	case 2:
	case 3: {
		static unsigned const Middle[4] = {0, 0, 0x4000, 0x8000};
		int const distance = random.RandomRanged(radius, radius * 2);
		short const facing = direction(static_cast<unsigned>(random.Random()), Middle[zone]);
		place = offset(centre(), distance, facing);
		break;
	}
	case 4: {
		int const distance = random.RandomRanged(radius, radius * 2);
		short const facing = direction(static_cast<unsigned>(random.Random()), 0xC000);
		// This zone alone asks GetBaseCenterCoords.
		CoordStruct from;
		GetBaseCenterCoords(&from);
		place = offset(from, distance, facing);
		break;
	}
	default:
		break;
	}

	CellStruct cell;
	if (place.X == 0 && place.Y == 0 && place.Z == 0) { // CoordStruct::operator== against the zero position
		if (zone == 0) {
			GetBaseCenter(&cell);
		} else {
			RandomCellInZone(&cell, 0);
		}
	} else {
		cell = Coord2Cell(place);
	}
	if (MapClass::Instance.IsWithinUsableArea(cell, true)) {
		*result = cell;
		return result;
	}
	CellStruct inside;
	*result = *MapClass::Instance.ClampToUsableArea(&inside, &cell);
	return result;
}

// gamemd 0x4FFDD0 HouseClass::ZoneCenterCell(CellStruct *, int) const (?)
CellStruct * HouseClass::ZoneCenterCell(CellStruct * result, int zone) const
{
	// The angles of zones 1, 2 and 4 as the executable holds them.
	static double const angles[5] = {
		0.0,
		std::bit_cast<double>(0x3FF921C90FE8FBDAull), // 1.5707483884323126
		std::bit_cast<double>(0xBF19222D989F5E57ull), // -9.587672516830327e-05
		0.0,
		std::bit_cast<double>(0x400921FB54442D18ull), // pi
	};
	switch (zone) {
	case 0:
		// GetBaseCenter's rule, in line: the spawn cell while BaseCenter
		// is the zero cell (0xA8EF98).
		if (BaseCenter.X == 0 && BaseCenter.Y == 0) { // +0x5494
			*result = BaseSpawnCell; // +0x5490
		} else {
			*result = BaseCenter;
		}
		return result;
	case 1:
	case 2:
	case 4: {
		// GetBaseCenterCoords' rule, in line (GetBaseCenter 0x50DF30, the
		// zero cell's test, the cell's GetCoords slot +0x48).
		CoordStruct centre;
		GetBaseCenterCoords(&centre);
		double const distance = static_cast<double>(Radius * 3); // +0x5498
		double const angle = angles[zone];
		int const y = FPU::Ftol(FPU::Chop_Subtract(static_cast<double>(centre.Y),
			FPU::Chop_Multiply(Math::sin(angle), distance))); // 0x4CACB0; 0x7C5F00
		int const x = FPU::Ftol(FPU::Chop_Add(FPU::Chop_Multiply(Math::cos(angle), distance),
			static_cast<double>(centre.X))); // 0x4CAD00
		*result = Coord2Cell(CoordStruct{x, y, centre.Z}); // the division by 256 in line
		return result;
	}
	case 3: {
		CoordStruct centre;
		GetBaseCenterCoords(&centre); // 0x50DF30
		DirStruct const south{0x8000, 0};
		CoordStruct point;
		CoordAlong(&point, centre, south, Radius * 3); // 0x50E3A0
		*result = Coord2Cell(point); // 0x413A30
		return result;
	}
	default:
		*result = CellStruct{0, 0}; // the zero cell (0xA8EF98)
		return result;
	}
}

// gamemd 0x500200 HouseClass::WhereToGo(CellStruct *, TechnoClass *) (?)
CellStruct * HouseClass::WhereToGo(CellStruct * result, TechnoClass * techno)
{
	int const worth = techno->GetAntiInfantryValue() // slot 183
		+ techno->GetAntiArmorValue()               // slot 182
		+ techno->GetAntiAirValue();                // slot 181
	int zone = 0;
	if (worth != 0) {
		zone = ScenarioClass::Instance->Random.RandomRanged(1, 4);
	}
	CellStruct zoneCell;
	RandomCellInZone(&zoneCell, zone);

	// The techno's own cell (Location, +0x9C, divided by 256 toward zero).
	CoordStruct const & location = techno->Location;
	CellStruct const here{static_cast<short>((location.X + ((location.X >> 31) & 0xFF)) >> 8),
		static_cast<short>((location.Y + ((location.Y >> 31) & 0xFF)) >> 8)};
	CellStruct const noPreference{0, 0};
	int const zoneType = MapClass::Instance.GetMovementZoneType(here, MovementZone::Normal, false);
	CellStruct place;
	*result = *MapClass::Instance.NearByLocation(place, zoneCell, 1, zoneType, MovementZone::Normal, false, 1, 1,
		false, false, false, true, noPreference, false, false);
	return result;
}

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "game/globals.h"
#include "session/sessionclass.h"

// gamemd 0x50E3A0 HouseClass::CoordAlong(CoordStruct *, CoordStruct const &, DirStruct const &, int) (?)
CoordStruct * HouseClass::CoordAlong(CoordStruct * result, CoordStruct const & from, DirStruct const & facing,
	int distance)
{
	// The facing is read sign-extended (movsx), so 0x8000 is -32768; the
	// angle is (facing - 0x3FFF) times the constant at 0x7E2810 (-2 pi /
	// 65536, a hair short). Y less the sine and X plus the cosine, each
	// product and sum chopped and truncated; Z is copied.
	int const turn = static_cast<short>(facing.Raw) - 0x3FFF;
	double const angle = FPU::Chop_Multiply(static_cast<double>(turn), -9.587672516830327e-05);
	double const reach = static_cast<double>(distance);
	int const y = FPU::Ftol(FPU::Chop_Subtract(static_cast<double>(from.Y), FPU::Chop_Multiply(Math::sin(angle), reach)));
	int const x = FPU::Ftol(FPU::Chop_Add(FPU::Chop_Multiply(Math::cos(angle), reach), static_cast<double>(from.X)));
	result->X = x;
	result->Y = y;
	result->Z = from.Z;
	return result;
}

// gamemd 0x4FFB20 HouseClass::WhichZone(CoordStruct const &) const (?)
int HouseClass::WhichZone(CoordStruct const & coords) const
{
	if (coords.X == 0 && coords.Y == 0 && coords.Z == 0) { // the zero position at 0xA8EFF8
		return -1;
	}

	// The base centre as a position (GetBaseCenter and the cell's
	// GetCoords slot in line; the zero position for the unset cell).
	auto const centre = [this]() {
		CellStruct cell;
		GetBaseCenter(&cell);
		if (cell.X == 0 && cell.Y == 0) { // the zero cell at 0xA8EF98
			return CoordStruct{0, 0, 0};
		}
		CoordStruct at;
		return *MapClass::Instance.GetCellAt(cell)->GetCoords(&at);
	};

	CoordStruct const from = centre();
	CoordStruct const difference{from.X - coords.X, from.Y - coords.Y, from.Z - coords.Z};
	int const distance = Math::Length(difference); // 0x41C380
	if (distance <= Radius) { // +0x5498
		return 0;
	}
	if (distance > Radius * 4) {
		return -1;
	}

	// The direction from the centre as an eight-bit facing (north 0,
	// clockwise): atan2 less pi / 2 (0x7E2820), times -65536 / (2 pi)
	// (0x7E2818), truncated to 16 bits and rounded to its high byte.
	CoordStruct const again = centre();
	double const angle = Math::atan2(static_cast<double>(again.Y) - static_cast<double>(coords.Y),
		static_cast<double>(coords.X) - static_cast<double>(again.X));
	double const quarterTurn = 0x1.921fb54442d18p+0;
	double const unitsPerRadian = -0x1.45f07af68ecefp+13;
	unsigned const raw = static_cast<unsigned short>(
		FPU::Ftol(FPU::Chop_Multiply(FPU::Chop_Subtract(angle, quarterTurn), unitsPerRadian)));
	int const facing = static_cast<int>(((raw >> 7) + 1) >> 1 & 0xFF);

	// Quirk kept: the four quarters are tested with comparisons that
	// cannot all be meant. As written, everything from 0x21 to 0xDF is
	// zone 1, 0x20 and below zone 2, 0xE0 and above zone 4; the test for
	// zone 3 (above 0xA0 and below 0x60) never holds.
	if (facing > 0x20 && facing < 0xE0) {
		return 1;
	}
	if (facing > 0xA0 && facing < 0x60) {
		return 3;
	}
	if (facing > 0x20 || facing >= 0x60) {
		return 4;
	}
	return 2;
}

// gamemd 0x50A490 HouseClass::ForgetBaseNode(BuildingClass *) (?)
void HouseClass::ForgetBaseNode(BuildingClass * building)
{
	if (Unsorted::ArmageddonMode) { // 0xA8ED6B
		return;
	}
	DynamicVectorClass<BaseNodeClass> & nodes = Base.BaseNodes; // +0x5704 (Items +0x5708, Count +0x5714)
	// The building's cell: each lepton coordinate divided by 256 toward
	// zero, cut to a word.
	short const x = static_cast<short>((building->Location.X + ((building->Location.X >> 31) & 0xFF)) >> 8); // +0x9C
	short const y = static_cast<short>((building->Location.Y + ((building->Location.Y >> 31) & 0xFF)) >> 8); // +0xA0
	int const count = nodes.Count; // +0x5714
	if (count <= 0) {
		return;
	}
	// The type is read only once there are nodes (a building without a
	// type faults only then, as in the original).
	int const type = building->Type->ArrayIndex; // +0x520; +0xDF8
	for (int i = 0; i < count; ++i) {
		BaseNodeClass & node = nodes.Items[i];
		if (node.BuildingTypeIndex != type || node.MapCoords.X != x || node.MapCoords.Y != y) {
			continue;
		}
		CellStruct const cell = node.MapCoords;
		// The count is read again after every step.
		for (int j = 0; j < nodes.Count; ++j) {
			if (j != i && nodes.Items[j].MapCoords.X == cell.X && nodes.Items[j].MapCoords.Y == cell.Y) {
				nodes.Items[j].MapCoords = CellStruct{0, 0}; // the zero cell at 0xA8EF98
			}
		}
		if (building->Type->IsBaseDefense && SessionClass::Instance.GameMode != 0) { // +0x1706; 0xA8B238
			node.BuildingTypeIndex = -1;
			node.MapCoords = CellStruct{0, 0}; // 0xA8EF98
		}
		return;
	}
}

// gamemd 0x4FD150 HouseClass::RecalcCenter() (?)
void HouseClass::RecalcCenter()
{
	BaseSpawnCell = CellStruct{0, 0}; // +0x5490; the zero cell at 0xA8EF98
	Radius = 0;                       // +0x5498
	for (ZoneInfoStruct & zone : ZoneInfos) { // +0x549C, five of 12 bytes
		zone.Aircraft = 0;
		zone.Armor = 0;
		zone.Infantry = 0;
	}
	if (OwnedBuildings <= 0) { // +0x2F0
		return;
	}

	// The buildings that count: on the map and not destroyed.
	// LIBRARY Delta4 (Phobos 0.4): none off the map. LIBRARY Delta6
	// IgnoreForBaseCenter= (Phobos 0.5): none of such a type.
	auto const counts = [](BuildingClass const * building) {
		return building != nullptr && !building->InLimbo && building->Health > 0 // +0x81, +0x6C
			&& !(Library::Points && Library::Delta4::Off_Map(building))
			&& !(Library::Points && Library::Delta6::Ignored_For_Center(building));
	};

	// The centre: the average position of the buildings, each weighted by
	// one more than its cost for this house in thousands (the position is
	// added that many times, asked for anew each time).
	int const count = Buildings.Count; // +0x78
	int sumX = 0;
	int sumY = 0;
	int weight = 0;
	for (int i = 0; i < count; ++i) {
		BuildingClass * const building = Buildings.Items[i]; // +0x6C
		if (!counts(building)) {
			continue;
		}
		int const share = building->Type->GetActualCost(this) / 1000 + 1; // type slot 33
		if (share > 0) {
			weight += share;
			for (int n = share; n != 0; --n) {
				CoordStruct at;
				sumX += building->GetCoords(&at)->X; // slot 18
				CoordStruct again;
				sumY += building->GetCoords(&again)->Y;
			}
		}
	}
	if (weight > 0) {
		int const x = sumX / weight;
		int const y = sumY / weight;
		// Leptons to cells, toward zero.
		CellStruct const middle{static_cast<short>((x + ((x >> 31) & 0xFF)) >> 8),
			static_cast<short>((y + ((y >> 31) & 0xFF)) >> 8)};
		CellStruct const noPreference{0, 0};
		CellStruct place;
		BaseSpawnCell = *MapClass::Instance.NearByLocation(place, middle, 0, -1, MovementZone::Normal, false, 1, 1,
			false, false, false, true, noPreference, false, false);
	}
	if (weight <= 1) {
		Radius = 0x200;
		return;
	}

	// The radius: the average distance of the buildings from the centre
	// (each counted once, but divided by the summed weights), at least
	// 0x200 leptons.
	int total = 0;
	int const listed = Buildings.Count;
	for (int i = 0; i < listed; ++i) {
		BuildingClass * const building = Buildings.Items[i];
		if (!counts(building)) {
			continue;
		}
		CellStruct cell;
		GetBaseCenter(&cell);
		CoordStruct from{0, 0, 0};
		if (cell.X != 0 || cell.Y != 0) {
			CoordStruct at;
			from = *MapClass::Instance.GetCellAt(cell)->GetCoords(&at);
		}
		CoordStruct at;
		CoordStruct const * const where = building->GetCoords(&at);
		double const dy = static_cast<double>(from.Y - where->Y);
		double const dx = static_cast<double>(from.X - where->X);
		double const dz = static_cast<double>(from.Z - where->Z);
		// dx * dx + dz * dz, then + dy * dy (exact in double).
		total += FPU::Ftol(Math::sqrt(dx * dx + dz * dz + dy * dy));
	}
	int radius = total / weight;
	if (radius <= 0x200) {
		radius = 0x200;
	}
	Radius = radius;

	// What the buildings of each zone are worth against armor, air and
	// infantry (slots 182, 181, 183).
	int const buildings = Buildings.Count;
	for (int i = 0; i < buildings; ++i) {
		BuildingClass * const building = Buildings.Items[i];
		if (!counts(building)) {
			continue;
		}
		CoordStruct at;
		int const zone = WhichZone(*building->GetCoords(&at));
		if (zone != -1) {
			ZoneInfos[zone].Armor += building->GetAntiArmorValue();
			ZoneInfos[zone].Aircraft += building->GetAntiAirValue();
			ZoneInfos[zone].Infantry += building->GetAntiInfantryValue();
		}
	}
}

#include "cell/cellclass.h"
#include "map/cellspread.h"
#include "unit/unitclass.h"

// gamemd 0x500300 HouseClass::Nearest_Enemy_Unit(CoordStruct const &) (?)
UnitClass * HouseClass::Nearest_Enemy_Unit(CoordStruct const & coords) const
{
	// The cell of `coords`, each coordinate divided by 256 toward zero.
	short const cellX = static_cast<short>((coords.X + ((coords.X >> 31) & 0xFF)) >> 8);
	short const cellY = static_cast<short>((coords.Y + ((coords.Y >> 31) & 0xFF)) >> 8);
	UnitClass * nearest = nullptr;
	int best = 0;
	// The whole spread table: CellSpread::NumCells[11] entries (0x7ED3FC).
	int const count = CellSpread::NumCells[11];
	for (int i = 0; i < count; ++i) {
		CellStruct const & offset = Unsorted::CellSpreadTable[i]; // 0xABD490
		CellStruct const cell{static_cast<short>(cellX + offset.X), static_cast<short>(cellY + offset.Y)};
		// Quirk kept: the bridge-level occupants only (GetUnit(true), the
		// cell's AltObject list); nothing while no game is running.
		UnitClass * const unit
			= static_cast<UnitClass *>(MapClass::Instance.GetCellAt(cell)->GetUnit(true)); // 0x5657A0; 0x47EBA0
		if (unit == nullptr || unit->InLimbo) { // +0x81
			continue;
		}
		HouseClass const * const house = unit->GetOwningHouse(); // slot 15
		if (house != nullptr) {
			if (house == this) {
				continue;
			}
			// The alliance test inlined: the same index, or the house's bit
			// of Allies (the shift takes the index modulo 32, as the
			// executable's shl does); a house without an index is no ally.
			bool allied;
			if (house->ArrayIndex == ArrayIndex) { // +0x30
				allied = true;
			} else if (house->ArrayIndex == -1) {
				allied = false;
			} else {
				allied = ((1u << (static_cast<unsigned>(house->ArrayIndex) & 31u)) & Allies) != 0; // +0x5788
			}
			if (allied) {
				continue;
			}
		}
		// Quirk kept: the zone is asked of the vehicle's own owner (+0x21C,
		// unchecked), not of this house: a vehicle inside its own base is
		// passed over.
		CoordStruct where;
		if (unit->Owner->WhichZone(*unit->GetCoords(&where)) != -1) { // slot 18; 0x4FFB20
			continue;
		}
		if (unit->GetHeight() < -20) { // slot 114
			continue;
		}
		if (unit->CloakState == 2) { // +0x220, cloaked
			continue;
		}
		CoordStruct at;
		unit->GetCoords(&at);
		int const dx = coords.X - at.X;
		int const dy = coords.Y - at.Y;
		int const dz = coords.Z - at.Z;
		// fild/fmul/faddp in the order dx*dx + dz*dz + dy*dy; 0x4CAC40; _ftol.
		double const sum = FPU::Chop_Add(FPU::Chop_Add(FPU::Chop_Multiply(static_cast<double>(dx), static_cast<double>(dx)),
			FPU::Chop_Multiply(static_cast<double>(dz), static_cast<double>(dz))),
			FPU::Chop_Multiply(static_cast<double>(dy), static_cast<double>(dy)));
		int const distance = FPU::Ftol(Math::sqrt(sum));
		// Quirk kept: 0 stands for "none yet", so a vehicle at distance 0
		// is replaced by the next one found.
		if (best == 0 || distance < best) {
			best = distance;
			nearest = unit;
		}
	}
	return nearest;
}
