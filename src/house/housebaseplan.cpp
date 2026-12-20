// HouseClass: the AI's base plan, where its next buildings go (wave 18b,
// middle range).

#include "house/houseclass.h"

#include "astar/astarclass.h"
#include "base/baseclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "core/basicstructures.h"
#include "housetype/housetypeclass.h"
#include "library/alpha2.h"
#include "library/alpha3.h"
#include "library/alpha7.h"
#include "library/alpha8.h"
#include "library/beta4.h"
#include "library/delta4.h"
#include "library/gamma1.h"
#include "library/gamma12.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "rules/rulesclass.h"
#include "runtime/discretedistributionclass.h"
#include "runtime/fixes.h"
#include "runtime/fpu.h"
#include "runtime/math.h"
#include "runtime/qsort.h"
#include "runtime/structures.h"
#include "scenario/scenarioclass.h"
#include "unit/unitclass.h"
#include "unittype/unittypeclass.h"

#include <cstdlib>
#include <vector>

namespace {

// The 16-bit facing of atan2(y, x) (0 north, 0x4000 east): less a quarter
// turn (0x7E2820), times -65536 / 2 pi (0x7E2818), truncated (0x7C5F00),
// the low word kept.
unsigned FacingOf(int y, int x)
{
	double const quarterTurn = 0x1.921fb54442d18p+0;     // 0x7E2820
	double const unitsPerRadian = -0x1.45f07af68ecefp+13; // 0x7E2818
	double const radians = Math::atan2(static_cast<double>(y), static_cast<double>(x)); // 0x4CAE30
	return static_cast<unsigned short>(FPU::Ftol(FPU::Chop_Multiply(FPU::Chop_Subtract(radians, quarterTurn),
		unitsPerRadian)));
}

// The quarter of the base (0 north, 1 east, 2 south, 3 west) a cell `dx`,
// `dy` from Base.Center (16-bit differences) lies in.
int QuarterOf(short dx, short dy)
{
	return static_cast<int>(((FacingOf(-static_cast<int>(dy), dx) >> 13) + 1) >> 1) & 3;
}

// A BasePlanningCellContainer that hands its storage back (the callers
// free Items with operator delete on every way out).
struct PlanningCells : BasePlanningCellContainer
{
	PlanningCells() = default;
	PlanningCells(PlanningCells const &) = delete;
	PlanningCells & operator=(PlanningCells const &) = delete;
	~PlanningCells() { delete[] Items; }
};

// The container's add, in line in the executable: full, it grows by its
// capacity (10 when it has none, BasePlanningCellContainer::AddCapacity)
// and nothing is added when that fails; the new cell leaves it unsorted.
void AddPlanningCell(BasePlanningCellContainer & cells, int weight, CellStruct position)
{
	if (cells.Count + 1 > cells.Capacity) {
		if (!cells.AddCapacity(cells.Capacity != 0 ? cells.Capacity : 10)) {
			return;
		}
	}
	cells.Items[cells.Count].Weight = weight;
	cells.Items[cells.Count].Position = position;
	++cells.Count;
	cells.Sorted = false;
}

// The container's cells by weight, lightest first, appended to
// `positions`: the in-line walk sorts once (qsort with
// BasePlanningCellContainer::Comparator, 0x5108F0) before its first item.
void AppendSortedPositions(BasePlanningCellContainer & cells, DynamicVectorClass<CellStruct> & positions)
{
	for (int i = 0; i < cells.Count; ++i) {
		if (!cells.Sorted) {
			CRT_qsort(cells.Items, static_cast<std::size_t>(cells.Count), sizeof(BasePlanningCell),
				&BasePlanningCellContainer::Comparator); // 0x7C8B48
			cells.Unknown_10 = 0;
			cells.Sorted = true;
		}
		positions.AddItem(cells.Items[i].Position);
	}
}

// Three ints added as the executable's 32-bit adds do (wrapping).
int WrappingSum(int a, int b, int c)
{
	return static_cast<int>(static_cast<unsigned>(a) + static_cast<unsigned>(b) + static_cast<unsigned>(c));
}

bool IsZero(CellStruct const & cell)
{
	return cell.X == 0 && cell.Y == 0; // against the zero cell, 0xA8EF98
}

// The three bodies of 0x507B80, 0x507D70 and 0x507F60, which differ only in
// the value read (+0x1524, +0x1528, +0x152C).
DynamicVectorClass<BuildingTypeClass *> BaseDefensesOf(HouseClass const & house,
	DynamicVectorClass<BuildingTypeClass *> const & owned, int BuildingTypeClass::*value)
{
	// The owner bit of the parent country (the shift takes the index
	// modulo 32, so a country not found, -1, reads as bit 31).
	unsigned const ownerBit = 1u << (HouseTypeClass::FindIndexOfName(house.Type->ParentCountry) & 31); // +0x98; 0x5117D0
	RulesClass const & rules = *RulesClass::Instance;
	int const side = house.Type->SideIndex; // +0xBC
	if constexpr (Library::Points) {
		// LIBRARY Alpha3 FourthBaseDefenses (1.06): the fourth side's list
		// (gamemd's: the third side's), taken the same way; Beta3 (NPatch
		// AE) any side's own section's; Gamma1 (Ares 0.1) any side's own
		// AI.BaseDefenses=.
		int const count = Library::Alpha3::Fourth_Base_Defenses(side);
		if (count != -1) {
			DynamicVectorClass<BuildingTypeClass *> result;
			for (int i = count - 1; i >= 0; --i) {
				BuildingTypeClass * const type = Library::Alpha3::Fourth_Base_Defense(side, i);
				if (type != nullptr && (type->OwnerFlags & ownerBit) != 0 && type->TechLevel <= house.TechLevel
					&& type->*value > 0 && house.AllPrerequisitesAvailable(type, owned, owned.Count)) {
					result.AddItem(type);
				}
			}
			return result;
		}
	}
	DynamicVectorClass<BuildingTypeClass *> const & list = side == 0 ? rules.AlliedBaseDefenses // +0x954
		: side == 1 ? rules.SovietBaseDefenses                                                    // +0x970
		: rules.ThirdBaseDefenses;                                                                // +0x98C
	DynamicVectorClass<BuildingTypeClass *> result;
	for (int i = list.Count - 1; i >= 0; --i) {
		BuildingTypeClass * const type = list.Items[i]; // the list's GetItem slot
		if ((type->OwnerFlags & ownerBit) != 0              // +0x6CC
			&& type->TechLevel <= house.TechLevel           // +0x634, +0x1D4
			&& type->*value > 0
			&& house.AllPrerequisitesAvailable(type, owned, owned.Count)) { // 0x505360
			result.AddItem(type);
		}
	}
	return result;
}

} // namespace

// gamemd 0x505F80 HouseClass::ScoreByDistance(CellStruct const &, int, int) const (?)
int HouseClass::ScoreByDistance(CellStruct const & cell, int index, int direction) const
{
	static_cast<void>(direction); // not read
	int const dx = std::abs(cell.X - Base.Center.X); // +0x5750
	int const dy = std::abs(cell.Y - Base.Center.Y);
	int const distance = dx > dy ? dx : dy;
	return static_cast<int>(static_cast<unsigned>(index) + 1000u * static_cast<unsigned>(distance));
}

// gamemd 0x505FD0 HouseClass::ScoreByDefense(CellStruct const &, int, int) const (?)
int HouseClass::ScoreByDefense(CellStruct const & cell, int index, int direction) const
{
	// The grid's value at the cell (+0x16060 over the base area, +0x5754 ..
	// +0x5760), read unchecked.
	int const at = (cell.Y - Base.BaseAreaY) * Base.BaseAreaWidth - Base.BaseAreaX + cell.X;
	int defense;
	if constexpr (Fixes::Enabled) {
		// FIX HouseDefenseGridBound: the executable reads the grid at a cell
		// outside the base area, or through a null grid, unchecked; this
		// counts such a cell 0.
		long long const size = static_cast<long long>(Base.BaseAreaWidth) * Base.BaseAreaHeight;
		defense = PlanningGrid != nullptr && at >= 0 && at < size ? PlanningGrid[at] : 0;
	} else {
		defense = PlanningGrid[at];
	}

	unsigned gap = 0;
	if (direction != -1) {
		int const dx = cell.X - Base.Center.X;
		int const dy = cell.Y - Base.Center.Y;
		// The facing in 256 steps against `direction` in eighths (32
		// steps each). Quirk kept: a gap of half a turn or more becomes 255
		// less it (so 128 reads 127 and 255 reads 0), not 256 less it.
		unsigned const bearing = (((FacingOf(-dy, dx) >> 7) + 1) >> 1) & 0xFF;
		int difference = std::abs(direction * 32 - static_cast<int>(bearing));
		if (difference >= 128) {
			difference = 255 - difference;
		}
		gap = static_cast<unsigned>(difference);
	}
	return static_cast<int>(static_cast<unsigned>(index)
		+ (static_cast<unsigned>(defense) * 128u + gap) * 1000u);
}

// gamemd 0x5060B0 HouseClass::FindBuildLocation(CellStruct *, BuildingTypeClass *, int (HouseClass::*)(CellStruct const &, int, int) const, int) (?)
CellStruct * HouseClass::FindBuildLocation(CellStruct * result, BuildingTypeClass * type, BaseCellScorer scorer,
	int direction)
{
	if (type == nullptr) {
		*result = CellStruct{0, 0};
		return result;
	}
	RulesClass const & rules = *RulesClass::Instance;

	if (type->Naval) { // +0xCCE
		BuildingTypeClass * const yard = FirstBuildableFromArray(rules.Shipyard); // +0x880
		if constexpr (Fixes::Enabled) {
			// FIX HouseNoShipyardType: the executable asks the first buildable
			// shipyard for its size unchecked, a null one when none can be
			// built (a fault); this answers the zero cell.
			if (yard == nullptr) {
				*result = CellStruct{0, 0};
				return result;
			}
		}
		int const width = yard->GetFoundationWidth() + 2;
		int const height = FirstBuildableFromArray(rules.Shipyard)->GetFoundationHeight(false) + 2;
		CellStruct const start = IsZero(BaseCenter) ? BaseSpawnCell : BaseCenter; // +0x5494, +0x5490
		CellStruct found{};
		// Afloat (speed type 5), any zone, bridges allowed.
		MapClass::Instance.NearByLocation(found, start, 5, -1, static_cast<MovementZone>(0), false, width, height,
			false, false, false, true, CellStruct{0, 0}, false, false); // 0x56DC20
		if (!IsZero(found)) {
			// The first item of the list, read without a look at its count.
			BuildingClass * conYard;
			if constexpr (Fixes::Enabled) {
				// FIX HouseConYardsFirstItem: the executable reads the list's
				// first item whatever its count (a stale pointer, or through
				// the null storage of a list never filled); this takes none
				// from an empty list.
				conYard = ConYards.Count > 0 ? ConYards.Items[0] : nullptr; // +0x54
			} else {
				conYard = ConYards.Items[0]; // +0x54
			}
			if (conYard != nullptr) {
				CoordStruct yardCoords{};
				conYard->GetCoords(&yardCoords); // slot 18
				CoordStruct cellCoords{};
				MapClass::Instance.GetCellAt(found)->GetCoords(&cellCoords);
				if (Math::Length(cellCoords - yardCoords) > rules.AINavalYardAdjacency * 256) { // +0xE0C; 0x41C380
					*result = CellStruct{0, 0};
					return result;
				}
			}
		}
		*result = found;
		return result;
	}

	if (IsZero(Base.Center)) { // against a literal 0 here
		*result = IsZero(BaseCenter) ? BaseSpawnCell : BaseCenter;
		return result;
	}

	// The rim cells of the base spacing (Base.Cells_24, its count read on
	// every step), weighed by the scorer, a cloak generator by its distance
	// in leptons from the base centre's cell instead.
	PlanningCells weighed;
	for (int i = 0; i < Base.Cells_24.Count; ++i) {
		CellStruct const cell = Base.Cells_24.Items[i]; // +0x5724, +0x5730
		int weight;
		// LIBRARY Gamma12 AIInnerBase= (Ares 3.0).
		if (!(Library::Points ? Library::Gamma12::AI_Inner_Base(type) : type->CloakGenerator)) { // +0x16C7
			weight = (this->*scorer)(cell, i, direction);
		} else {
			int const x = cell.X * 256 + 128;
			int const y = cell.Y * 256 + 128;
			CellStruct center{};
			GetBaseCenter(&center); // 0x50DEF0
			CoordStruct coords{}; // the zero CoordStruct, 0xA8EFF8
			if (!IsZero(center)) {
				MapClass::Instance.GetCellAt(center)->GetCoords(&coords);
			}
			double const dx = static_cast<double>(coords.X - x);
			double const dy = static_cast<double>(coords.Y - y);
			double const dz = static_cast<double>(coords.Z);
			double const squared = FPU::Chop_Add(FPU::Chop_Add(FPU::Chop_Multiply(dx, dx), FPU::Chop_Multiply(dz, dz)),
				FPU::Chop_Multiply(dy, dy));
			int const distance = FPU::Ftol(Math::sqrt(squared)); // 0x4CAC40
			weight = static_cast<int>(static_cast<unsigned>(i) + 1000u * static_cast<unsigned>(distance));
		}
		AddPlanningCell(weighed, weight, cell);
	}
	DynamicVectorClass<CellStruct> ranked;
	AppendSortedPositions(weighed, ranked);

	// The steps of each direction (static tables built on first use,
	// 0xA8EF78 and 0xA8EFA8 behind bits 1 and 2 of 0xA8F004): where the
	// first place lies, and how the next two follow it.
	// gamemd 0x506B80 HouseClass::FindBuildLocation FirstStep exit routine (?)
	static CellStruct const FirstStep[8] = {
		{-1, 0}, {-1, -1}, {0, -1}, {1, -1}, {1, 0}, {1, 1}, {0, 1}, {-1, 1}};
	// gamemd 0x506B70 HouseClass::FindBuildLocation NextStep exit routine (?)
	static CellStruct const NextStep[8] = {
		{1, 0}, {1, 1}, {0, 1}, {-1, 1}, {-1, 0}, {-1, -1}, {0, -1}, {1, -1}};

	int const level = MapClass::Instance.GetCellAt(Base.Center)->Level; // +0x11B
	unsigned const spacer = 1u << (ArrayIndex & 31);
	// Quirk kept: the whole walk runs twice; nothing changes in between,
	// so the second finds nothing the first did not.
	for (int walk = 0; walk < 2; ++walk) {
		for (int i = 0; i < ranked.Count; ++i) {
			CellStruct const cell = ranked.Items[i];
			// The sum of the directions toward this house's spacer cells.
			CellStruct toward{0, 0};
			for (int facing = 0; facing < 8; ++facing) {
				CellStruct const offset = Unsorted::AdjacentCell[facing & 7];
				if ((MapClass::Instance.GetCellAt(cell + offset)->BaseSpacerOfHouses & spacer) != 0) { // +0xDC
					toward = toward + offset;
				}
			}
			if (IsZero(toward)) {
				continue;
			}
			// The eighth pointing away from them.
			int const away = static_cast<int>(((FacingOf(toward.Y, -toward.X) >> 12) + 1) >> 1) & 7;
			int const width = type->GetFoundationWidth();
			int const height = type->GetFoundationHeight(false);
			int gap = rules.AIBaseSpacing + ((type->ProtectWithWall || type->WantsExtraSpace) ? 1 : 0); // +0x1460, +0x1765, +0x1578
			// Quirk kept: east of the cell the foundation starts `gap`
			// away, south of it one more.
			short offsetX = 0;
			short offsetY = 0;
			if (away >= 1 && away <= 3) {
				offsetX = static_cast<short>(gap);
			} else if (away >= 5 && away <= 7) {
				offsetX = static_cast<short>(1 - width - gap);
			}
			if (away >= 3 && away <= 5) {
				offsetY = static_cast<short>(gap + 1);
			} else if (away >= 7 || away <= 1) {
				offsetY = static_cast<short>(1 - height - gap);
			}
			for (int pass = 0; pass < 2; ++pass) {
				CellStruct place = FirstStep[away]
					+ CellStruct{static_cast<short>(cell.X + offsetX), static_cast<short>(cell.Y + offsetY)};
				if (pass == 1) {
					// A step back toward the cell, without the spacing.
					place = place + Unsorted::AdjacentCell[(away - 4) & 7];
					gap -= rules.AIBaseSpacing;
				}
				for (int attempt = 0; attempt < 3; ++attempt) {
					RectangleStruct const area(place.X - gap, place.Y - gap, width + 2 * gap, height + 2 * gap);
					if (MapClass::Instance.IsAreaFree(&area, ArrayIndex)                          // 0x586780
						&& type->CanPlaceHere(&place, this)                                        // slot 42
						&& std::abs(level - MapClass::Instance.GetCellAt(place)->Level) < 3
						&& IsNearBaseSpacer(type, place)) {                                        // 0x50B760
						*result = place;
						return result;
					}
					place = place + NextStep[away];
				}
			}
		}
	}
	*result = CellStruct{0, 0};
	return result;
}

// gamemd 0x506D50 HouseClass::AddDefenseValue(ObjectClass const *, int, int *, BaseClass const &) (?)
void HouseClass::AddDefenseValue(ObjectClass const * object, int value, int * grid, BaseClass const & base)
{
	if (value <= 0) {
		value = 1;
	}
	int const cx = static_cast<short>(object->Location.X / 256); // +0x9C
	int const cy = static_cast<short>(object->Location.Y / 256);
	int const left = cx - 6 > base.BaseAreaX ? cx - 6 : base.BaseAreaX;
	int right = base.BaseAreaX + base.BaseAreaWidth;
	if (right >= cx + 6) {
		right = cx + 6;
	}
	int const top = cy - 6 > base.BaseAreaY ? cy - 6 : base.BaseAreaY;
	int bottom = base.BaseAreaY + base.BaseAreaHeight;
	if (bottom >= cy + 6) {
		bottom = cy + 6;
	}
	for (int y = top; y < bottom; ++y) {
		for (int x = left; x < right; ++x) {
			int const squared = (x - cx) * (x - cx) + (y - cy) * (y - cy);
			double const distance = Math::sqrt(static_cast<double>(squared)); // 0x4CAC40
			if (!(distance < 6.0)) { // 0x7EAA98
				continue;
			}
			double const taken = distance < 1.0 ? 1.0 : distance; // 0x7E1718
			double const falloff = FPU::Chop_Add(FPU::Chop_Multiply(FPU::Chop_Subtract(taken, 1.0), 0.1), 1.0); // 0x7E3860
			double const share = FPU::Chop_Divide(static_cast<double>(value), falloff);
			int & cell = grid[(y - base.BaseAreaY) * base.BaseAreaWidth + (x - base.BaseAreaX)];
			cell = FPU::Ftol(FPU::Chop_Add(share, static_cast<double>(cell)));
		}
	}
}

// gamemd 0x507B80 HouseClass::AntiAirDefenses(DynamicVectorClass<BuildingTypeClass *> const &) const (?)
DynamicVectorClass<BuildingTypeClass *> HouseClass::AntiAirDefenses(DynamicVectorClass<BuildingTypeClass *> const & owned) const
{
	return BaseDefensesOf(*this, owned, &BuildingTypeClass::AntiAirValue); // +0x1524
}

// gamemd 0x507D70 HouseClass::AntiArmorDefenses(DynamicVectorClass<BuildingTypeClass *> const &) const (?)
DynamicVectorClass<BuildingTypeClass *> HouseClass::AntiArmorDefenses(DynamicVectorClass<BuildingTypeClass *> const & owned) const
{
	return BaseDefensesOf(*this, owned, &BuildingTypeClass::AntiArmorValue); // +0x1528
}

// gamemd 0x507F60 HouseClass::AntiInfantryDefenses(DynamicVectorClass<BuildingTypeClass *> const &) const (?)
DynamicVectorClass<BuildingTypeClass *> HouseClass::AntiInfantryDefenses(DynamicVectorClass<BuildingTypeClass *> const & owned) const
{
	return BaseDefensesOf(*this, owned, &BuildingTypeClass::AntiInfantryValue); // +0x152C
}

// gamemd 0x506EF0 HouseClass::PlanBaseDefense(int, DynamicVectorClass<CellStruct> *) (?)
bool HouseClass::PlanBaseDefense(int nodeIndex, DynamicVectorClass<CellStruct> * cells)
{
	RulesClass const & rules = *RulesClass::Instance;
	int best = -1;
	int bestTotal = 999999;
	int air[4] = {};
	int armor[4] = {};
	int infantry[4] = {};
	DynamicVectorClass<CellStruct> quarters[4];

	// One grid per kind over the base area, zeroed.
	int const area = Base.BaseAreaWidth * Base.BaseAreaHeight;
	std::size_t const size = area > 0 ? static_cast<std::size_t>(area) : 0;
	std::vector<int> airGrid(size);
	std::vector<int> armorGrid(size);
	std::vector<int> infantryGrid(size);

	if (cells != nullptr) {
		for (int i = 0; i < cells->Count; ++i) {
			CellStruct const cell = cells->Items[i];
			quarters[QuarterOf(static_cast<short>(cell.X - Base.Center.X), static_cast<short>(cell.Y - Base.Center.Y))]
				.AddItem(cell);
		}
	}

	// What the house's buildings defend, by quarter and on the grids (the
	// count read once). The centre's own cell has no quarter.
	int const count = Buildings.Count; // +0x78
	for (int i = 0; i < count; ++i) {
		BuildingClass * const building = Buildings.Items[i]; // +0x6C
		CellStruct cell{};
		building->GetMapCoords(&cell); // slot 110
		short const dx = static_cast<short>(cell.X - Base.Center.X);
		short const dy = static_cast<short>(cell.Y - Base.Center.Y);
		if (dx == 0 && dy == 0) {
			continue;
		}
		int const quarter = QuarterOf(dx, dy);
		int const antiAir = building->GetAntiAirValue();             // slot 181
		int const antiArmor = building->GetAntiArmorValue();         // slot 182
		int const antiInfantry = building->GetAntiInfantryValue();   // slot 183
		if (WrappingSum(antiInfantry, antiArmor, antiAir) > 0) {
			air[quarter] = WrappingSum(air[quarter], antiAir, 0);
			armor[quarter] = WrappingSum(armor[quarter], antiArmor, 0);
			infantry[quarter] = WrappingSum(infantry[quarter], antiInfantry, 0);
			AddDefenseValue(building, antiAir, airGrid.data(), Base);
			AddDefenseValue(building, antiArmor, armorGrid.data(), Base);
			AddDefenseValue(building, antiInfantry, infantryGrid.data(), Base);
		}
	}

	// The weakest quarter (with candidate cells, when there are cells).
	for (int quarter = 0; quarter < 4; ++quarter) {
		int const total = WrappingSum(infantry[quarter], armor[quarter], air[quarter]);
		if (total < bestTotal && (cells == nullptr || quarters[quarter].Count > 0)) {
			best = quarter;
			bestTotal = total;
		}
	}
	// The weak quarter's sums, read unchecked.
	int airSum;
	int armorSum;
	int infantrySum;
	if constexpr (Fixes::Enabled) {
		// FIX HousePlanNoQuarter: with no quarter chosen (-1) the executable
		// reads the stack words in front of the sums (and of the quarters'
		// cell lists below), garbage C++ cannot reproduce; this counts them
		// 0 and takes no cells.
		airSum = best >= 0 ? air[best] : 0;
		armorSum = best >= 0 ? armor[best] : 0;
		infantrySum = best >= 0 ? infantry[best] : 0;
	} else {
		airSum = air[best];
		armorSum = armor[best];
		infantrySum = infantry[best];
	}

	UpdateEnemyPrediction(); // 0x508150

	// The types the house has up, base defences and the wall tower aside.
	DynamicVectorClass<BuildingTypeClass *> owned;
	for (int i = 0; i < count; ++i) {
		BuildingTypeClass * const type = Buildings.Items[i]->Type; // +0x520
		if (!type->IsBaseDefense && type != rules.WallTower) { // +0x1706, +0x87C
			owned.AddItem(type);
		}
	}

	int const nodeType = Base.BaseNodes.Items[nodeIndex].BuildingTypeIndex;

	// How far each kind's share of the weak quarter's defence falls short
	// of the enemy prediction, in float.
	double airShare = 0.0;
	double armorShare = 0.0;
	double infantryShare = 0.0;
	if (bestTotal != 0) {
		double const total = FPU::Chop_To_Float(static_cast<double>(bestTotal));
		airShare = FPU::Chop_Divide(static_cast<double>(airSum), total);
		armorShare = FPU::Chop_Divide(static_cast<double>(armorSum), total);
		infantryShare = FPU::Chop_Divide(static_cast<double>(infantrySum), total);
	}
	float const airNeed = FPU::Chop_To_Float(FPU::Chop_Subtract(PredictionEnemyAir, airShare));                // +0x160A0
	float const armorNeed = FPU::Chop_To_Float(FPU::Chop_Subtract(PredictionEnemyArmor, armorShare));          // +0x1609C
	float const infantryNeed = FPU::Chop_To_Float(FPU::Chop_Subtract(PredictionEnemyInfantry, infantryShare)); // +0x160A4

	DynamicVectorClass<BuildingTypeClass *> const lists[3] = {
		AntiAirDefenses(owned), AntiArmorDefenses(owned), AntiInfantryDefenses(owned)};
	int * const grids[3] = {airGrid.data(), armorGrid.data(), infantryGrid.data()};

	int kind;
	if (airNeed > armorNeed && airNeed > infantryNeed) {
		kind = 0;
	} else if (armorNeed > infantryNeed) {
		kind = 1;
	} else {
		kind = 2;
	}
	PlanningGrid = grids[kind];

	bool planned = true;
	if (lists[kind].Count == 0) {
		// The first kind with a type: armor, infantry, air.
		if (lists[1].Count >= 1) {
			kind = 1;
		} else if (lists[2].Count >= 1) {
			kind = 2;
		} else if (lists[0].Count >= 1) {
			kind = 0;
		} else {
			planned = false;
		}
		PlanningGrid = grids[kind];
	}

	if (planned) {
		DynamicVectorClass<BuildingTypeClass *> const & list = lists[kind];
		BuildingTypeClass * pick = nullptr;
		if (list.Count == 1) {
			pick = list.Items[0];
		} else {
			// DiscreteDistributionClass<BuildingTypeClass>: each type by its
			// value of the kind.
			DynamicVectorClass<BuildingTypeDistributionObject> choices;
			unsigned int totalWeight = 0;
			choices.Clear(); // 0x50E760
			for (int i = 0; i < list.Count; ++i) {
				BuildingTypeClass * const type = list.Items[i];
				int const weight = kind == 2 ? type->AntiInfantryValue : kind == 1 ? type->AntiArmorValue
					: type->AntiAirValue;
				BuildingTypeDistributionObject item;
				item.Value = type;
				item.Weight = static_cast<unsigned int>(weight);
				choices.AddItem(item); // 0x50FF50
				totalWeight += static_cast<unsigned int>(weight);
			}
			if (totalWeight != 0 && choices.Count != 0) {
				unsigned int const roll = static_cast<unsigned int>(
					ScenarioClass::Instance->Random.RandomRanged(1, static_cast<int>(totalWeight))); // +0x218; 0x65C7E0
				unsigned int sum = 0;
				for (int i = 0; i < choices.Count; ++i) {
					sum += choices.Items[i].Weight;
					if (roll <= sum) {
						pick = choices.Items[i].Value;
						break;
					}
				}
			}
		}

		// A node of a type keeps it (the pick goes in the next node); a -1
		// node becomes the pick.
		BuildingTypeClass * place = pick;
		BuildingTypeClass * second = nullptr;
		if (nodeType >= 0) {
			place = BuildingTypeClass::ArrayItems[nodeType];
			second = pick;
		}

		CellStruct cell{0, 0};
		if (cells == nullptr) {
			FindBuildLocation(&cell, place, &HouseClass::ScoreByDefense, best * 2);
		} else {
			// The least defended cell of the weak quarter (by the chosen
			// grid), which leaves the list.
			PlanningCells weighed;
			DynamicVectorClass<CellStruct> const none;
			DynamicVectorClass<CellStruct> const & quarter = !Fixes::Enabled || best >= 0 ? quarters[best] : none; // FIX HousePlanNoQuarter
			for (int i = 0; i < quarter.Count; ++i) {
				AddPlanningCell(weighed, ScoreByDefense(quarter.Items[i], i, -1), quarter.Items[i]);
			}
			DynamicVectorClass<CellStruct> ranked;
			AppendSortedPositions(weighed, ranked);
			// The first item, read whatever the count; the cell leaves the
			// list by its index (slot 4), unchecked.
			if constexpr (Fixes::Enabled) {
				// FIX HousePlanEmptyRanked: the executable reads the first item
				// of an empty list (through its null storage) and removes the
				// index FindItemIndex answers, -1 too (writing in front of the
				// list); this finds no cell for an empty list and removes only
				// a cell the list has.
				if (ranked.Count > 0) {
					cell = ranked.Items[0];
					int const at = cells->FindItemIndex(cell);
					if (at >= 0) {
						cells->RemoveItem(at);
					}
				}
			} else {
				cell = ranked.Items[0];
				cells->RemoveItem(cells->FindItemIndex(cell));
			}
		}

		// FIX HousePlanNoPick: the executable reads the index of a null type
		// (no pick when every weight is 0) for a cell found (a fault); this
		// plans nothing then.
		if (IsZero(cell) || (Fixes::Enabled && place == nullptr)) {
			planned = false;
		} else if (second == nullptr) {
			Base.BaseNodes.Items[nodeIndex].BuildingTypeIndex = place->ArrayIndex; // +0xDF8
			Base.BaseNodes.Items[nodeIndex].MapCoords = cell;
		} else {
			Base.BaseNodes.Items[nodeIndex].MapCoords = cell;
			// The next node, read unchecked.
			// FIX HousePlanNextNode: the executable reads (and may write) the
			// node after the last one, past the list's count; this leaves it
			// alone.
			if ((!Fixes::Enabled || nodeIndex + 1 < Base.BaseNodes.Count)
				&& Base.BaseNodes.Items[nodeIndex + 1].BuildingTypeIndex == -1) {
				Base.BaseNodes.Items[nodeIndex + 1].BuildingTypeIndex = second->ArrayIndex;
				Base.BaseNodes.Items[nodeIndex + 1].MapCoords = cell;
				if (cells != nullptr) {
					// A wall planned on the cell leaves the plan (the last such).
					BuildingTypeClass * const wall = FirstBuildableFromArray(rules.ConcreteWalls); // +0xA50
					// FIX HousePlanNoWallType: the executable reads a null wall
					// type's index (none buildable) for a node at the cell (a
					// fault); this removes nothing then.
					if (!Fixes::Enabled || wall != nullptr) {
						for (int i = Base.BaseNodes.Count - 1; i >= 0; --i) {
							BaseNodeClass const & node = Base.BaseNodes.Items[i];
							if (node.MapCoords.X == cell.X && node.MapCoords.Y == cell.Y
								&& node.BuildingTypeIndex == wall->ArrayIndex) {
								Base.BaseNodes.RemoveItem(i);
								break;
							}
						}
					}
				}
			}
		}
	}

	PlanningGrid = nullptr;
	return planned;
}

// gamemd 0x5082C0 HouseClass::PlanBaseWalls() (?)
void HouseClass::PlanBaseWalls()
{
	RulesClass const & rules = *RulesClass::Instance;
	// The base area grown by a cell each way, kept as the wall area.
	int const left = Base.BaseAreaX - 1; // +0x5754
	int const top = Base.BaseAreaY - 1;
	int const width = Base.BaseAreaWidth + 2;
	int const height = Base.BaseAreaHeight + 2;
	Base.WallAreaX = left; // +0x5764
	Base.WallAreaY = top;
	Base.WallAreaWidth = width;
	Base.WallAreaHeight = height;

	// The sides, in 16 bits: top and bottom walk east, left and right
	// south; each ends before its end cell (the corners belong to the top
	// and bottom rows).
	short const x0 = static_cast<short>(left);
	short const y0 = static_cast<short>(top);
	short const x1 = static_cast<short>(width + x0);      // one past the right column
	short const y1 = static_cast<short>(height - 1 + y0); // the bottom row
	CellStruct const starts[4] = {{x0, y0}, {x0, y1}, {x0, static_cast<short>(y0 + 1)},
		{static_cast<short>(x1 - 1), static_cast<short>(y0 + 1)}};
	CellStruct const ends[4] = {{x1, y0}, {x1, y1}, {x0, y1}, {static_cast<short>(x1 - 1), y1}};
	static constexpr int Walk[4] = {2, 2, 4, 4};    // 0x7EA790
	static constexpr int Outside[4] = {0, 4, 6, 2}; // 0x7EA7A0

	BuildingTypeClass * const wall = FirstBuildableFromArray(rules.ConcreteWalls); // +0xA50
	BuildingTypeClass * const eastWestGate = FirstBuildableFromArray(rules.EWGates);  // +0xA88
	BuildingTypeClass * const northSouthGate = FirstBuildableFromArray(rules.NSGates); // +0xA6C
	BuildingTypeClass * const gates[4] = {eastWestGate, eastWestGate, northSouthGate, northSouthGate};
	int const level = MapClass::Instance.GetCellAt(Base.Center)->Level; // +0x5750, +0x11B

	DynamicVectorClass<BaseNodeClass> walls;
	DynamicVectorClass<BaseNodeClass> gateNodes;
	CellStruct runStart{0, 0};
	for (int side = 0; side < 4; ++side) {
		CellStruct const step = Unsorted::AdjacentCell[Walk[side] & 7];
		CellStruct const outward = Unsorted::AdjacentCell[Outside[side] & 7];
		int runLength = 0;
		bool open = false;
		int covered = 0;

		// Walls along the run, a three-cell gate at its middle when asked,
		// each type's index read unchecked.
		auto placeRun = [&](bool gate) {
			int const middle = runLength / 2 - 1;
			CellStruct at = runStart;
			for (int i = 0; i < runLength;) {
				if (i == middle && gate) {
					// FIX HouseWallsNoType: the executable reads the index of a
					// null gate or wall type (none buildable) through null (a
					// fault); this adds no node for it.
					if (!Fixes::Enabled || gates[side] != nullptr) {
						gateNodes.AddItem(BaseNodeClass{gates[side]->ArrayIndex, at, false, 0});
					}
					i += 3;
					at = at + step + step + step;
				} else {
					if (!Fixes::Enabled || wall != nullptr) { // FIX HouseWallsNoType
						walls.AddItem(BaseNodeClass{wall->ArrayIndex, at, false, 0});
					}
					++i;
					at = at + step;
				}
			}
		};

		for (CellStruct cell = starts[side]; cell != ends[side]; cell = cell + step) {
			CellClass * const here = MapClass::Instance.GetCellAt(cell);
			CellClass * const beyond = MapClass::Instance.GetCellAt(cell + outward);
			bool const levelOk = std::abs(here->Level - level) < 3;
			auto hard = [](LandType land) {
				return land == LandType::Rock || land == LandType::Water || land == LandType::Ice;
			};
			bool const landOk = !hard(here->Land) && !hard(beyond->Land); // +0xEC
			bool const noOverlay = here->OverlayTypeIndex == -1;          // +0x44
			bool const noBuilding = here->GetBuilding() == nullptr && beyond->GetBuilding() == nullptr;
			bool const noTerrain = here->GetTerrain(false) == nullptr && beyond->GetTerrain(false) == nullptr;
			bool const flat = here->SlopeIndex == 0; // +0x11C
			bool const usable = MapClass::Instance.IsWithinUsableArea(cell, true);
			if (levelOk && landOk && noOverlay && noBuilding && noTerrain && flat && usable) {
				if (open) {
					++runLength;
				} else {
					open = true;
					runLength = 1;
					runStart = cell;
				}
				continue;
			}
			bool gate;
			if (levelOk && landOk && noBuilding && noTerrain && usable) {
				// Only covered (an overlay or a slope): the run so far is
				// walled whatever its length, without a gate.
				gate = false;
				++covered;
			} else {
				// A bad cell; after covered ones the run is walled without
				// a gate too.
				gate = true;
				if (covered > 0) {
					gate = false;
					covered = 0;
				}
			}
			if (runLength > 4 || !gate) {
				placeRun(gate);
			}
			runLength = 0;
			open = false;
		}
		if (runLength > 4) {
			placeRun(true);
		}
	}

	// The walls, then the gates, at the end of the plan.
	for (int i = 0; i < walls.Count; ++i) {
		Base.BaseNodes.AddItem(walls.Items[i]);
	}
	for (int i = 0; i < gateNodes.Count; ++i) {
		Base.BaseNodes.AddItem(gateNodes.Items[i]);
	}
	// The wall area becomes the base area (read back from the house).
	Base.BaseAreaX = Base.WallAreaX;
	Base.BaseAreaY = Base.WallAreaY;
	Base.BaseAreaWidth = Base.WallAreaWidth;
	Base.BaseAreaHeight = Base.WallAreaHeight;
}

// gamemd 0x50C340 HouseClass::PlanWallAroundBuilding(int) (?)
bool HouseClass::PlanWallAroundBuilding(int index)
{
	RulesClass const & rules = *RulesClass::Instance;
	// The first ConcreteWalls type of the country's side, or of any side.
	int wallIndex = -1;
	for (int i = 0; i < rules.ConcreteWalls.Count; ++i) {
		BuildingTypeClass * const wall = rules.ConcreteWalls.Items[i];
		if (wall->AIBasePlanningSide == Type->SideIndex || wall->AIBasePlanningSide == -1) { // +0x6D0, +0xBC
			wallIndex = wall->ArrayIndex;
			break;
		}
	}

	// The last built ProtectWithWall building before the node whose next
	// node is not a wall already.
	int at = index - 1;
	BuildingClass * building = nullptr;
	for (; at >= 0; --at) {
		building = Base.GetBuilding(at); // 0x42E820
		if (building != nullptr && building->Type->ProtectWithWall
			&& Base.BaseNodes.Items[at + 1].BuildingTypeIndex != wallIndex) {
			break;
		}
	}
	if (at < 0) {
		return false;
	}

	short const cx = static_cast<short>(building->Location.X / 256); // +0x9C
	short const cy = static_cast<short>(building->Location.Y / 256);
	int const width = building->Type->GetFoundationWidth();
	int const height = building->Type->GetFoundationHeight(false);
	CellStruct const corner{static_cast<short>(cx - 1), static_cast<short>(cy - 1)};

	// Each wall node goes right after the building's (0x50E450, 0x50EB70),
	// so the ring ends up in the reverse of this order.
	auto put = [&](CellStruct const & cell) {
		InsertBaseNode(Base.BaseNodes, BaseNodeClass{wallIndex, cell, false, 0}, at);
	};
	for (int k = 1; k <= width; ++k) {
		put(CellStruct{static_cast<short>(corner.X + k), corner.Y});
		put(CellStruct{static_cast<short>(corner.X + k), static_cast<short>(corner.Y + height + 1)});
	}
	for (int k = 1; k <= height; ++k) {
		put(CellStruct{corner.X, static_cast<short>(corner.Y + k)});
		put(CellStruct{static_cast<short>(corner.X + width + 1), static_cast<short>(corner.Y + k)});
	}
	put(corner);
	put(corner + CellStruct{static_cast<short>(width + 1), 0});
	put(corner + CellStruct{0, static_cast<short>(height + 1)});
	put(corner + CellStruct{static_cast<short>(width + 1), static_cast<short>(height + 1)});
	return true;
}

// gamemd 0x4FE3E0 HouseClass::AI_BaseConstructionUpdate()
int HouseClass::AI_BaseConstructionUpdate()
{
	if (ProducingBuildingTypeIndex != -1 || ConYards.Count == 0) { // +0x564C, +0x60
		return 15;
	}
	DynamicVectorClass<BaseNodeClass> & nodes = Base.BaseNodes; // +0x5704
	BaseNodeClass * node = Base.NextBuildable(-1); // 0x42EB20
	if (node == nullptr) {
		return 15;
	}
	// A naval node goes unless NodeLogic_1F0 keeps it (the one after is
	// taken as it is).
	if (node->BuildingTypeIndex >= 0 && BuildingTypeClass::ArrayItems[node->BuildingTypeIndex]->Naval
		&& !NodeLogic_1F0) { // +0x1F0
		nodes.RemoveItem(nodes.GetItemIndex(node)); // slot 5
		node = Base.NextBuildable(-1);
		if (node == nullptr) {
			return 15;
		}
	}
	if (node->BuildingTypeIndex == -3) {
		nodes.RemoveItem(nodes.GetItemIndex(node));
		// LIBRARY Beta6 AIBuildWalls=no (NPSE 2.0): no walls.
		if (!(Library::Points && Library::Beta4::No_Walls())) {
			PlanBaseWalls();
		}
		return 1;
	}

	RulesClass const & rules = *RulesClass::Instance;
	BaseNodeClass const copy = *node;
	int const type = node->BuildingTypeIndex;
	// A defence gap (-1), or a wall tower with no cell yet.
	// FIX HouseBaseNodeTypeIndex: the executable indexes the type array with
	// any value but -1 here (-2 reads in front of it) and with any but -2
	// below; this reads it only for an index of 0 or more (and answers 15
	// for another negative one below).
	if (type == -1 || ((!Fixes::Enabled || type >= 0) && BuildingTypeClass::ArrayItems[type] == rules.WallTower
		&& IsZero(node->MapCoords))) {
		int const index = nodes.GetItemIndex(node);
		int const roll = ScenarioClass::Instance->Random.RandomRanged(0, 99); // +0x218; 0x65C7E0
		// The list read by difficulty, unchecked.
		DynamicVectorClass<int> const & percents = rules.AIPickWallDefensePercent; // +0xDD4
		int percent;
		if constexpr (Fixes::Enabled) {
			// FIX HouseWallPercentBound: the executable reads the percent list
			// at the house's difficulty unchecked (past a shorter list);
			// this counts 0 outside it.
			percent = AIDifficulty >= 0 && AIDifficulty < percents.Count ? percents.Items[AIDifficulty] : 0; // +0x184
		} else {
			percent = percents.Items[AIDifficulty];
		}
		if (roll < percent && PlanWallAroundBuilding(index)) {
			// The node moved with the walls put in before it.
			int const at = nodes.FindItemIndex(copy); // slot 4
			if (at >= 0) {
				nodes.RemoveItem(at);
			}
			return 1;
		}
		DynamicVectorClass<CellStruct> * const cells = Base.Cells_38.Count > 0 ? &Base.Cells_38 : nullptr; // +0x5748
		if (!PlanBaseDefense(index, cells)) {
			if (rules.WallTower != nullptr && node->BuildingTypeIndex == rules.WallTower->ArrayIndex) {
				nodes.RemoveItem(index);
			}
			nodes.RemoveItem(index);
			return 1;
		}
	}

	// Through the same pointer, which may now see the node after (when
	// the defence plan took a wall before it out).
	if (node->BuildingTypeIndex == -2) {
		return 15;
	}
	if constexpr (Fixes::Enabled) {
		if (node->BuildingTypeIndex < 0) {
			return 15; // FIX HouseBaseNodeTypeIndex
		}
	}
	BuildingTypeClass * const buildingType = BuildingTypeClass::ArrayItems[node->BuildingTypeIndex];

	bool isConstructionYard = false;
	for (int i = 0; i < rules.BuildConst.Count; ++i) { // +0x8AC
		if (rules.BuildConst.Items[i] == buildingType) {
			isConstructionYard = true;
			break;
		}
	}
	// LIBRARY Delta4 EnablePowerSurplus= (Phobos 0.4).
	if (PowerDrain + buildingType->Drain > PowerOutput - (Library::Points ? Library::Delta4::Power_Surplus(this) : PowerSurplus) // +0x53A8, +0xEE4, +0x53A4, +0x160B4
		&& !isConstructionYard && buildingType->Drain > 0
		&& PowerBlackoutTimer.GetTimeLeft() == 0 // +0x2A4
		&& !IsBeingDrained) { // +0x577B
		// Short of power: the side's plant goes in before the node.
		BuildingTypeClass * plant;
		if (SideIndex == 0) { // +0x1E8
			plant = rules.GDIPowerPlant; // +0x89C
		} else if (SideIndex == 2) {
			plant = rules.ThirdPowerPlant; // +0x8A8
		} else {
			// Quirk kept: the list handed over holds the buildings
			// themselves, last first, not their types, so no prerequisite
			// is ever met by them (only pointers are compared).
			DynamicVectorClass<BuildingTypeClass *> owned;
			for (int i = Buildings.Count - 1; i >= 0; --i) {
				owned.AddItem(reinterpret_cast<BuildingTypeClass *>(Buildings.Items[i]));
			}
			if constexpr (Library::Points) {
				// LIBRARY Alpha7 SovietAdvancedPower (CE): its building in
				// NodAdvancedPower's place.
				BuildingTypeClass * const advanced = Library::Alpha7::Advanced_Power(rules.NodAdvancedPower);
				plant = advanced != nullptr && AllPrerequisitesAvailable(advanced, owned, owned.Count)
					? advanced
					: rules.NodRegularPower;
			} else {
				plant = rules.NodAdvancedPower != nullptr
						&& AllPrerequisitesAvailable(rules.NodAdvancedPower, owned, owned.Count) // 0x505360
					? rules.NodAdvancedPower // +0x8A4
					: rules.NodRegularPower; // +0x8A0
			}
		}
		if constexpr (Library::Points) {
			// LIBRARY Alpha2 FourthPowerPlant (1.05): the fourth side's.
			if (BuildingTypeClass * const fourth = Library::Alpha2::Fourth_Power_Plant(SideIndex)) {
				plant = fourth;
			}
			// LIBRARY Alpha8 PowerPlant= and PowerPlants= (1.10): the
			// side section's plants.
			plant = Library::Alpha8::Ai_Power_Plant(this, plant);
			// LIBRARY Gamma1 [Country] AI.PowerPlants= (Ares 0.1): the
			// country's plants.
			plant = Library::Gamma1::Ai_Power_Plant(this, plant);
		}
		if constexpr (Fixes::Enabled) {
			// FIX HouseNoPowerPlantType: the executable reads a null plant
			// type's index (the rules name none) through null (a fault);
			// this puts no node in.
			if (plant == nullptr) {
				return 1;
			}
		}
		InsertBaseNode(nodes, BaseNodeClass{plant->ArrayIndex, CellStruct{0, 0}, false, 0},
			nodes.GetItemIndex(node) - 1);
		return 1;
	}

	// An upgrade node loses its cell when the building there is not of the
	// upgraded type or can take no more.
	if (buildingType->PowersUpToLevel == -1 && !IsZero(node->MapCoords) && buildingType->PowersUpBuilding[0] != '\0') { // +0x16FC, +0xE88
		BuildingClass * const there = static_cast<BuildingClass *>(MapClass::Instance.GetCellAt(node->MapCoords)->GetBuilding());
		int const targetIndex = BuildingTypeClass::FindIndex(buildingType->PowersUpBuilding); // 0x45E7B0
		BuildingTypeClass * target;
		if constexpr (Fixes::Enabled) {
			// FIX HouseUpgradeTargetUnknown: the executable indexes the type
			// array with -1 when the name is not found (the word in front of
			// it, garbage C++ cannot reproduce); this takes no type.
			target = targetIndex >= 0 ? BuildingTypeClass::ArrayItems[targetIndex] : nullptr;
		} else {
			target = BuildingTypeClass::ArrayItems[targetIndex];
		}
		bool full = false;
		if (there == nullptr || there->Type != target) {
			full = true;
		} else if (target->PowersUpToLevel == -1) {
			full = static_cast<signed char>(there->UpgradeLevel) >= target->Upgrades; // +0x702, +0x14E0
		} else {
			full = target->PowersUpToLevel > 0 && static_cast<signed char>(there->UpgradeLevel) > 0;
		}
		if (full) {
			node->MapCoords = CellStruct{0, 0};
		}
	}
	ProducingBuildingTypeIndex = node->BuildingTypeIndex;
	return 15;
}

// gamemd 0x50D250 HouseClass::ShiftBaseNodes(CellStruct) (?)
void HouseClass::ShiftBaseNodes(CellStruct delta)
{
	// The count is read once; the nodes' storage on every step.
	int const count = Base.BaseNodes.Count; // +0x5714
	for (int i = count - 1; i >= 0; --i) {
		Base.BaseNodes.Items[i].ShiftBy(delta); // +0x5708; 0x42E6D0
	}
}

void HouseClass::InsertBaseNode(DynamicVectorClass<BaseNodeClass> & nodes, BaseNodeClass const & node, int after)
{
	if (nodes.Capacity <= nodes.Count) {
		if ((!nodes.IsAllocated && nodes.Capacity != 0) || nodes.CapacityIncrement <= 0) {
			return;
		}
		if (!nodes.SetCapacity(nodes.Capacity + nodes.CapacityIncrement, nullptr)) { // slot 2
			return;
		}
	}
	if (after < nodes.Count - 1) {
		for (int i = nodes.Count; i > after + 1; --i) { // memcpy over the overlap (memmove)
			nodes.Items[i] = nodes.Items[i - 1];
		}
	}
	nodes.Items[after + 1] = node;
	++nodes.Count;
}

// The naval yard's planning (wave 26, w26c05). The frame of 0x5048A0 holds
// the path finder's facings in 0x2000 bytes (2,048 words).
namespace {

// The ways the planner asks the path finder for: at most this long.
int const NavalYardMostSteps = 25;

// Quirk: the facings buffer of the executable is 2,048 words of its frame,
// and the path finder writes a path's facings unbounded (a found path is at
// most 10,000 cells deep, the search's own limit): a longer path runs over
// the frame (the saved registers, the return address and the node index),
// which C++ cannot reproduce. The buffer here holds the longest path. A
// path that long is longer than NavalYardMostSteps and passed over, so
// both builds go on the same way.
int const NavalYardFacingWords = 10001;

// The search's cell near `position` (NearByLocation 0x56DC20) as 0x5048A0
// asks it: a 1 x 1 space for a tracked mover (SpeedType 0) in `zone` of
// MovementZone Normal, bridges allowed, the nearest to the zero cell taken
// as no preference.
CellStruct NavalNearBy(CellStruct const & position, int zone)
{
	CellStruct const noCell{0, 0}; // the frame's cell, zeroed before each call
	CellStruct found{};
	return *MapClass::Instance.NearByLocation(found, position, 0, zone, MovementZone::Normal, false, 1, 1, false,
		false, false, true, noCell, false, false); // 0x87F7E8
}

} // namespace

// gamemd 0x5048A0 HouseClass::PlanNavalYard(int) (?)
// gamemd 0x504C40 HouseClass::PlanNavalYard(int) (?) (no function starts there: part of 0x5048A0)
void HouseClass::PlanNavalYard(int nodeIndex)
{
	MapClass & map = MapClass::Instance; // 0x87F7E8
	// The base's cell: its centre, or the house's start while the centre
	// is the zero cell (CellStruct compared word by word with 0xA8EF98).
	CellStruct cell = IsZero(BaseCenter) ? BaseSpawnCell : BaseCenter; // +0x5494, +0x5490
	int const landZone = map.GetMovementZoneType(cell, MovementZone::Normal, false); // 0x56D230
	CellStruct start = NavalNearBy(cell, landZone); // the harvester's cell and the way's start
	int waterZone = -1;
	if (map.LargestWaterZone(&waterZone) < 3000) { // 0x583AD0
		// The node leaves the plan (RemoveItem in line, the count re-read
		// on every step).
		Base.BaseNodes.RemoveItem(nodeIndex); // +0x5704
		NodeLogic_1F0 = false;                // +0x1F0
		return;
	}

	// The side's first naval yard (or one of no side): the spot is its
	// foundation plus one cell each way (1 x 1 when there is none).
	RulesClass const & rules = *RulesClass::Instance; // 0x8871E0
	int width = 1;
	int height = 1;
	int const side = Type->SideIndex; // +0x34; +0xBC
	for (int i = 0; i < rules.BuildNavalYard.Count; ++i) { // +0xAB4
		int const planningSide = rules.BuildNavalYard.Items[i]->AIBasePlanningSide; // +0xAA8; +0x6D0
		if (planningSide == side || planningSide == -1) {
			width = rules.BuildNavalYard.Items[i]->GetFoundationWidth() + 1;        // 0x45EC90
			height = rules.BuildNavalYard.Items[i]->GetFoundationHeight(false) + 1; // 0x45ECA0
			break;
		}
	}

	// The spots: ring by ring, up to 25 out, until a ring ends with more
	// than 30 (DynamicVectorClass<CellStruct> 0x42FCB0, growing by 10).
	DynamicVectorClass<CellStruct> spots(0, nullptr);
	map.FindWaterSpots(&cell, 25, 30, MovementZone::Water, waterZone, &spots, width, height); // 0x583C60
	if (spots.Count == 0) {
		Base.BaseNodes.RemoveItem(nodeIndex);
		NodeLogic_1F0 = false;
		return; // the list's destructor (0x42F7C0 after the vtable 0x7E38D0)
	}

	// Each spot weighs the estimate of the way from the base's cell to the
	// land next to it (AttemptPath, no mover) times the spots' count, plus
	// its index (32-bit products, wrapping: no way is 0x7FFFFFFF).
	PlanningCells weighed; // BasePlanningCellContainer on the frame
	for (int i = 0; i < spots.Count; ++i) {
		CellStruct shore = NavalNearBy(spots.Items[i], landZone);
		int const estimate = AStarClass::Instance.AttemptPath(&cell, &shore, nullptr, false, false,
			MovementZone::Normal); // 0x87E8B8; 0x42D170
		int const weight = static_cast<int>(static_cast<unsigned>(spots.Count) * static_cast<unsigned>(estimate)
			+ static_cast<unsigned>(i));
		AddPlanningCell(weighed, weight, spots.Items[i]);
	}
	// The spots again, lightest first: the list emptied in line (the
	// count, then its storage), each weighed cell appended (AddItem in
	// line, the sort before the first).
	spots.Clear();
	AppendSortedPositions(weighed, spots);

	// A harvester made for the search (0x8E8 bytes, 0x7353C0), put on the
	// map at the start's centre (facing 0; the answer is not read).
	int const harvester = UnitTypeClass::FindIndex("HARV"); // 0x747370; 0x824E64
	if constexpr (Fixes::Enabled) {
		if (harvester < 0) {
			// FIX NavalYardUnknownHarvester: the executable reads the
			// unit type list's entry -1 when the rules have no HARV;
			// here the node leaves the plan as when no way is found.
			Base.BaseNodes.RemoveItem(nodeIndex);
			NodeLogic_1F0 = false;
			return;
		}
	}
	// Modelling: the executable checks operator new's answer (and calls
	// Limbo through a null pointer when it failed); new does not answer
	// null here.
	UnitClass * const unit = new UnitClass(UnitTypeClass::Array.Items[harvester], this); // 0xA83CE4, unchecked
	CoordStruct const centre{start.X * 256 + 128, start.Y * 256 + 128, 0};
	unit->Unlimbo(centre, static_cast<DirType>(0)); // slot 54

	// The spots in that order: the way from the start to the land next to
	// the first (none when that is the zero cell) must be at most 25
	// cells; else the spot goes from the list (RemoveItem(0) in line).
	std::vector<int> directions(NavalYardFacingWords); // the frame's buffer (+0x8C there)
	bool found = false;
	PathFinderData * path = nullptr;
	CellStruct spot{};
	while (spots.Count > 0) {
		spot = spots.Items[0];
		CellStruct target = NavalNearBy(spots.Items[0], landZone);
		path = nullptr;
		if (!IsZero(target)) {
			path = AStarClass::Instance.FindPath(&start, &target, unit, directions.data(), -1, MovementZone::Normal,
				0); // 0x42C900
			if (path != nullptr && path->PathLength <= NavalYardMostSteps) { // +0x08
				found = true;
				break;
			}
		}
		spots.RemoveItem(0);
	}
	unit->Limbo(); // slot 53
	delete unit;   // slot 8 (+0x20) with 1

	if (!found) {
		Base.BaseNodes.RemoveItem(nodeIndex);
		NodeLogic_1F0 = false;
		return;
	}

	// The way's cells, from the start: the last one that is a base-spacing
	// cell of this house (BaseSpacerOfHouses, the bit of ArrayIndex modulo
	// 32) and its step count. Quirk kept: the walk takes PathLength steps,
	// the last one along the facings' end mark (-1, read as 7: north
	// west), one cell past the way's end.
	int const * const faces = directions.data();
	unsigned const bit = 1u << (ArrayIndex & 31); // +0x30
	int steps = 0;
	CellStruct from = start;
	CellStruct walk = start;
	for (int i = 0; i < path->PathLength; ++i) {
		walk += Unsorted::AdjacentCell[faces[i] & 7]; // 0x89F688, word by word
		if ((map.GetCellAt(walk)->BaseSpacerOfHouses & bit) != 0) { // 0x5657A0; +0xDC
			steps = i + 1;
			from = walk;
		}
	}

	// The side's first dummy (or one of no side): -1 when there is none.
	int dummy = -1;
	for (int i = 0; i < rules.BuildDummy.Count; ++i) { // +0xAD0
		BuildingTypeClass const * const type = rules.BuildDummy.Items[i]; // +0xAC4
		if (type->AIBasePlanningSide == Type->SideIndex || type->AIBasePlanningSide == -1) { // +0x6D0
			dummy = type->ArrayIndex; // +0xDF8
			break;
		}
	}

	// From there to the way's end (the last cell included): a dummy node
	// at the third cell and every fourth after it, each put in before the
	// yard's node (InsertBaseNode's body in line, after node `after`;
	// `after` moves on even when the list could not grow).
	int after = nodeIndex - 1;
	int countdown = 2;
	CellStruct at = from;
	for (int i = steps; i < path->PathLength; ++i) {
		if (countdown == 0) {
			countdown = 3;
			InsertBaseNode(Base.BaseNodes, BaseNodeClass{dummy, at, false, 0}, after);
			++after;
		} else {
			--countdown;
		}
		at += Unsorted::AdjacentCell[faces[i] & 7]; // the end mark too, as above
	}
	// The yard's node (moved up by the dummies) gets the spot. Quirk kept:
	// unchecked, so an insert that could not grow the list moves the
	// write one node on (past the count at the end).
	Base.BaseNodes.Items[after + 1].MapCoords = spot; // +0x5708, +0x04
}
