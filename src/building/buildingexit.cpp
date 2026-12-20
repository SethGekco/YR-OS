// BuildingClass's choice of the cell an object leaves it by (slot 309;
// wave 17b, lower range).

#include "building/buildingclass.h"

#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "game/initialvalues.h"
#include "library/delta6.h"
#include "library/library.h"
#include "map/mapclass.h"

// gamemd 0x44EFB0 BuildingClass::FindExitCell(CellStruct *, TechnoClass *, CellStruct) const (?)
CellStruct * BuildingClass::FindExitCell(CellStruct * result, TechnoClass * techno, CellStruct preferred) const
{
	MapClass & map = MapClass::Instance; // 0x87F7E8
	// Legal (0x568300) and free for `techno` (slot 107 on the cell,
	// 0x5657A0).
	auto const free = [&](CellStruct const & cell, bool alt) {
		return map.CoordinatesLegal(cell)
			&& techno->IsCellOccupied(map.GetCellAt(cell), FacingType::None, -1, nullptr, alt) == 0;
	};
	auto const at = [](int x, int y) {
		return CellStruct{static_cast<short>(x), static_cast<short>(y)}; // 16-bit sums
	};

	CellStruct here;
	GetMapCoords(&here); // slot 110
	CellStruct cell;
	// LIBRARY Delta6 BarracksExitCell= (Phobos 0.5): that cell in place of
	// the barracks flags' own.
	int exitX = 0;
	int exitY = 0;
	bool const custom = Library::Points && Library::Delta6::Barracks_Exit(this, techno, &exitX, &exitY);
	if (custom && free(cell = at(here.X + exitX, here.Y + exitY), true)) {
		*result = cell;
		return result;
	}
	if (!custom && Type->GDIBarracks && free(cell = at(here.X + 1, here.Y + 2), true)) { // +0x520; +0x16E4
		*result = cell;
		return result;
	}
	if (!custom && Type->NODBarracks && free(cell = at(here.X + 2, here.Y + 2), true)) { // +0x16E5
		*result = cell;
		return result;
	}
	if (!custom && Type->YuriBarracks && free(cell = at(here.X + 2, here.Y + 1), true)) { // +0x16E6
		*result = cell;
		return result;
	}
	if (Type->Naval && Type->WeaponsFactory) { // +0xCCE; +0x16BD
		CoordStruct dock;
		GetDockCoords(&dock, techno); // slot 42
		CellStruct const yard{static_cast<short>(dock.X / 256), static_cast<short>(dock.Y / 256)};
		if (free(cell = at(yard.X + 1, yard.Y + 1), false) || free(cell = at(yard.X + 1, yard.Y), false)
			|| free(cell = at(yard.X, yard.Y + 1), false)) {
			*result = cell;
			return result;
		}
	}
	// 0x89C818: this file's copy of the zero cell.
	if ((preferred.X != InitialValues::g_89c818 || preferred.Y != InitialValues::g_89c81a) && free(preferred, false)) {
		*result = preferred;
		return result;
	}

	CellStruct const * outside = Type->FoundationOutside; // +0xED4
	if (outside != nullptr && !Type->Hospital) { // +0x16C1
		for (; outside->X != 0x7FFF || outside->Y != 0x7FFF; ++outside) {
			if (free(cell = at(here.X + outside->X, here.Y + outside->Y), false)) {
				*result = cell;
				return result;
			}
		}
	} else {
		// The bounds are asked again on every pass (0x45EC90, 0x45ECA0);
		// the row below and the column right are fixed before.
		short const below = static_cast<short>(here.Y + Type->GetFoundationHeight(false));
		for (int i = -1; i <= Type->GetFoundationWidth(); ++i) {
			if (free(cell = at(here.X + i, below), true) || free(cell = at(here.X + i, here.Y - 1), true)) {
				*result = cell;
				return result;
			}
		}
		short const right = static_cast<short>(here.X + Type->GetFoundationWidth());
		for (int i = -1; i <= Type->GetFoundationHeight(false); ++i) {
			if (free(cell = at(right, here.Y + i), true) || free(cell = at(here.X - 1, here.Y + i), true)) {
				*result = cell;
				return result;
			}
		}
	}
	*result = CellStruct{InitialValues::g_89c818, InitialValues::g_89c81a};
	return result;
}
