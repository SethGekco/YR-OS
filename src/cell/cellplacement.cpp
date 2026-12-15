// CellClass: the placement grid's square (wave 18, lower range).

#include "cell/cellclass.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "display/displayclass.h"
#include "drawing/shapedraw.h"
#include "graphics/surface.h"
#include "house/houseclass.h"
#include "library/delta3.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "ui/shapebuttonclass.h"

namespace {

// The placed type when it is a building type; null for none or another
// kind (WhatAmI, slot 11).
BuildingTypeClass * AsBuildingType(ObjectTypeClass * type)
{
	if (type != nullptr && type->WhatAmI() == AbstractType::BuildingType) {
		return static_cast<BuildingTypeClass *>(type);
	}
	return nullptr;
}

} // namespace

// gamemd 0x47EC90 CellClass::DrawPlacement(Point2D const *, RectangleStruct const *, bool) (?)
bool CellClass::DrawPlacement(Point2D const * where, RectangleStruct const * bounds, bool alpha)
{
	bool legal = false;
	bool const placed = (AltFlags & static_cast<unsigned>(AltCellFlag::ContainsBuilding)) != 0; // +0x12C
	bool const copy = (AltFlags & static_cast<unsigned>(AltCellFlag::Unknown_4)) != 0;
	if (!placed && !copy) {
		return false;
	}
	DisplayClass & display = DisplayClass::Instance; // 0x87F7E8
	// The speed type of the placed type (or of the copy's for a cell only
	// in the copy), -1 for none or a type that is no building type. Only
	// the placed type's branch below reads it.
	ObjectTypeClass * const asked = placed ? display.CurrentBuildingType : display.CurrentBuildingTypeCopy; // 0x880990, 0x88097C
	int speedType = -1;
	if (BuildingTypeClass * const type = AsBuildingType(asked)) {
		speedType = type->SpeedType; // +0x67C
	}
	int const yOffset = -1 - 15 * Level;          // +0x11B, signed
	int zAdjust = -2 - 15 * Level;
	if (SlopeIndex != 0) {                         // +0x11C
		zAdjust -= 10;
	}

	// The placed type is asked for its kind without a null check in the
	// original (a cell can be flagged while nothing is placed only in a
	// broken state); null counts as no building type here.
	BuildingTypeClass * const type = placed ? AsBuildingType(display.CurrentBuildingType) : nullptr;
	if (type != nullptr) {
		CoordStruct center{MapCoords.X * 256 + 0x80, MapCoords.Y * 256 + 0x80, 0}; // +0x24, +0x26
		center.Z = MapClass::Instance.GetZPos(center); // 0x578080
		HouseClass * const player = HouseClass::CurrentPlayer; // 0xA83D4C
		if (MapClass::Instance.IsLocationShrouded(center)) { // 0x586360
			// The kind is asked again (it is the same type).
			legal = display.PlacementNearBase && type->ToTile != nullptr; // +0x1180, +0xE58
		} else if (type->PowersUpBuilding[0] != '\0') { // +0xE88
			// The object an upgrade goes on: the first aircraft here
			// (GetAircraft, in line), else the techno nearest the cell's
			// corner, else the terrain object (GetTerrain, in line); both
			// in-line searches find nothing outside a game.
			ObjectClass * found = GetAircraft(false);
			if (found == nullptr) {
				found = FindTechnoNearestTo(Point2D{0, 0}, false, nullptr); // 0x47C3D0
				if (found == nullptr) {
					found = GetTerrain(false);
				}
			}
			if (found != nullptr && found->WhatAmI() == AbstractType::Building
				&& static_cast<BuildingClass *>(found)->CanTakeUpgrade(type, player)) { // 0x452670
				legal = true;
			}
		} else if (display.PlacementNearBase && CanThisExistHere(speedType, type, player)) { // 0x47C620
			// A ToTile type (a paved building) is not placed on a road.
			legal = type->ToTile == nullptr || Land != LandType::Road; // +0xEC
		}
	}

	int frame;
	if (copy) {
		frame = 1;
	} else if (legal) {
		frame = 0;
	} else {
		frame = SlopeIndex + 2;
	}
	Point2D point{where->X + 30, where->Y + yOffset};
	// LIBRARY Delta3 PlacementGrid.Translucency= (Phobos 0.3).
	unsigned const flags = (alpha ? 0x10600u : 0x20600u) | (Library::Points ? Library::Delta3::Grid_Translucency() : 0u);
	CC_Draw_Shape(DSurface::Temp, ShapeButtonClass::PalettePal, static_cast<SHPStruct *>(DisplayClass::PlaceShape), // 0x887314, 0x87F6C4, 0x8A03FC
		frame, &point, bounds, flags, nullptr, zAdjust, 0, 1000, 0, nullptr, 0, 0, 0); // 0x4AED70
	return legal;
}
