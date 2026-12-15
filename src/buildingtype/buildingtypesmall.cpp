#include "buildingtype/buildingtypeclass.h"

#include "building/buildingclass.h"
#include "cell/cellclass.h"
#include "foot/footclass.h"
#include "game/initialvalues.h"
#include "graphics/shpstruct.h"
#include "house/houseclass.h"
#include "library/delta3.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "mix/mixfileclass.h"
#include "platform/stricmp.h"
#include "rules/rulesclass.h"

// The six shapes a type may have read for itself go back to operator delete
// when they are the type's own (the Loaded flag), like the build-up shape
// in ClearBuildUp. Names by behavior.

// gamemd 0x464AC0 BuildingTypeClass::CanPlaceHere(CellStruct *, HouseClass *)
bool BuildingTypeClass::CanPlaceHere(CellStruct * cell, HouseClass * owner) const
{
	if (PlaceAnywhere) { // +0x1703
		return true;
	}
	return TechnoTypeClass::CanPlaceHere(cell, owner); // 0x716150, called directly
}

// gamemd 0x465B30 BuildingTypeClass::FreeBibShape() (?)
void BuildingTypeClass::FreeBibShape()
{
	if (BibShapeLoaded && BibShape != nullptr) { // +0x151C, +0x1518
		::operator delete(static_cast<void *>(BibShape));
		BibShape = nullptr;
		BibShapeLoaded = false;
	}
}

// gamemd 0x465B70 BuildingTypeClass::FreeDeployingAnim() (?)
void BuildingTypeClass::FreeDeployingAnim()
{
	if (DeployingAnimLoaded && DeployingAnim != nullptr) { // +0x14E8, +0x14E4
		::operator delete(static_cast<void *>(DeployingAnim));
		DeployingAnim = nullptr;
		DeployingAnimLoaded = false;
	}
}

// gamemd 0x465BB0 BuildingTypeClass::FreeUnderDoorAnim() (?)
void BuildingTypeClass::FreeUnderDoorAnim()
{
	if (UnderDoorAnimLoaded && UnderDoorAnim != nullptr) { // +0x14F0, +0x14EC
		::operator delete(static_cast<void *>(UnderDoorAnim));
		UnderDoorAnim = nullptr;
		UnderDoorAnimLoaded = false;
	}
}

// gamemd 0x465BF0 BuildingTypeClass::FreeRubble() (?)
void BuildingTypeClass::FreeRubble()
{
	if (RubbleLoaded && Rubble != nullptr) { // +0x14F8, +0x14F4
		::operator delete(static_cast<void *>(Rubble));
		Rubble = nullptr;
		RubbleLoaded = false;
	}
}

// gamemd 0x465C30 BuildingTypeClass::FreeRoofDeployingAnim() (?)
void BuildingTypeClass::FreeRoofDeployingAnim()
{
	if (RoofDeployingAnimLoaded && RoofDeployingAnim != nullptr) { // +0x1500, +0x14FC
		::operator delete(static_cast<void *>(RoofDeployingAnim));
		RoofDeployingAnim = nullptr;
		RoofDeployingAnimLoaded = false;
	}
}

// gamemd 0x465C70 BuildingTypeClass::FreeUnderRoofDoorAnim() (?)
void BuildingTypeClass::FreeUnderRoofDoorAnim()
{
	if (UnderRoofDoorAnimLoaded && UnderRoofDoorAnim != nullptr) { // +0x1508, +0x1504
		::operator delete(static_cast<void *>(UnderRoofDoorAnim));
		UnderRoofDoorAnim = nullptr;
		UnderRoofDoorAnimLoaded = false;
	}
}

// gamemd 0x465D70 BuildingTypeClass::GetDeployFacing() const (?)
// (Ghidra's FUN_00465D70. Named by behavior.)
int BuildingTypeClass::GetDeployFacing() const
{
	return DeployFacing; // +0xEDC
}

// gamemd 0x45EBD0 BuildingTypeClass::vt_entry_78(CoordStruct *) const
// (Ghidra's FUN_0045EBD0; slot 30 of BuildingTypeClass's vtable.)
CoordStruct * BuildingTypeClass::vt_entry_78(CoordStruct * result) const
{
	int width = 0;
	int height = 0;
	if (SHPStruct * const image = GetImage()) { // slot 39
		RectangleStruct bounds;
		image->GetFrameBounds(&bounds, 0);
		width = bounds.Width;
		height = bounds.Height;
	}
	// The width of the first frame both ways, its height upward.
	result->X = width;
	result->Y = width;
	result->Z = height;
	return result;
}

// gamemd 0x45ECE0 BuildingTypeClass::GetPipMax() const
// (Ghidra's FUN_0045ECE0; slot 29 of BuildingTypeClass's vtable.)
int BuildingTypeClass::GetPipMax() const
{
	// What fits under the building: 60 pixels a cell of width, 8 a pip
	// (toward zero).
	int const room = GetFoundationWidth() * 60 / 8; // 0x8192B8[Shape]
	if (PipScale == 2) { // +0x3D4: ore
		if (!Weeder) { // +0x16BC
			if (Storage < 0) { // +0x800
				return 0;
			}
			return Storage <= room ? Storage : room;
		}
		int const weeds = RulesClass::Instance->WeedCapacity; // +0x17D0
		if (weeds < 0) {
			return 0;
		}
		return weeds <= room ? weeds : room;
	}
	if (PipScale != 4) { // power
		return TechnoTypeClass::GetPipMax(); // 0x716290
	}
	return room;
}

// gamemd 0x45E750 BuildingTypeClass::One_Time() (?)
void BuildingTypeClass::One_Time()
{
}

// gamemd 0x45E760 BuildingTypeClass::FindIndexByName(char const *) (?)
// (Ghidra's FUN_0045E760. Named by behavior.)
int BuildingTypeClass::FindIndexByName(char const * name)
{
	if (name == nullptr) {
		return -1;
	}
	for (int i = 0; i < ArrayCount; ++i) { // 0xA83C78
		if (Platform_Stricmp(ArrayItems[i]->Name, name) == 0) { // 0xA83C6C; +0x64
			return i;
		}
	}
	return -1;
}

// gamemd 0x45E8F0 BuildingTypeClass::LoadBuildingZShape() (?)
// (Ghidra's FUN_0045E8F0. Named by behavior.)
void BuildingTypeClass::LoadBuildingZShape()
{
	if (BuildingClass::BuildingZShape != nullptr) { // 0x89DDBC
		return;
	}
	SHPStruct * const shape = static_cast<SHPStruct *>(MixFileClass::Retrieve("BUILDNGZ.SHA", false)); // 0x8193F4
	BuildingClass::BuildingZShape = shape;
	// The original goes on with a file that was not found; here there is
	// nothing to adjust then.
	if (shape == nullptr) {
		return;
	}
	RectangleStruct unused;
	shape->GetFrameBounds(&unused, 0);
	unsigned char * row = shape->GetPixels(0);
	if (row == nullptr) {
		return;
	}
	// Every pixel of the first frame that is not 0 goes down by 0x41: the
	// file's depths become offsets.
	int const width = shape->Width;   // +0x02
	int const height = shape->Height; // +0x04
	for (int y = 0; y < height; ++y) {
		for (int x = 0; x < width; ++x) {
			if (row[x] != 0) {
				row[x] = static_cast<unsigned char>(row[x] - 0x41);
			}
		}
		row += width;
	}
}

// gamemd 0x45F1D0 BuildingTypeClass::GetDamagedRubbleImage(SHPStruct **, int *) (?)
// (Ghidra's FUN_0045F1D0. Named by behavior.)
bool BuildingTypeClass::GetDamagedRubbleImage(SHPStruct ** image, int * frame)
{
	if (!LeaveRubble || image == nullptr) { // +0x1768
		return false;
	}
	if (Rubble != nullptr) { // +0x14F4
		// Quirk kept: the Rubble shape and its middle frame are written,
		// and the answer is still false.
		*image = Rubble;
		*frame = Rubble->Frames / 2; // +0x06, toward zero
		return false;
	}
	SHPStruct * const shape = GetImage(); // slot 39
	*image = shape;
	if (shape != nullptr) {
		int const half = shape->Frames / 2;
		if (half > 3) {
			*frame = half + 3;
			return true;
		}
	}
	return false;
}

#include "runtime/gamenew.h"

// gamemd 0x45E880 BuildingTypeClass::CreateObject(HouseClass *)
// (Ghidra's FUN_0045E880; slot 35 of BuildingTypeClass's vtable.)
ObjectClass * BuildingTypeClass::CreateObject(HouseClass * owner)
{
	return GameNew<BuildingClass>(this, owner);
}

// gamemd 0x45E800 BuildingTypeClass::SpawnAtMapCoords(CellStruct *, HouseClass *)
// (Ghidra's FUN_0045E800; slot 32 of BuildingTypeClass's vtable.)
bool BuildingTypeClass::SpawnAtMapCoords(CellStruct * mapCoords, HouseClass * owner)
{
	BuildingClass * const building = GameNew<BuildingClass>(this, owner);
	if (building == nullptr) {
		return false;
	}
	CoordStruct const where{mapCoords->X * 256 + 128, mapCoords->Y * 256 + 128, 0};
	return building->Unlimbo(where, static_cast<DirType>(0)); // slot 54
}

// gamemd 0x45EE70 BuildingTypeClass::FlushForPlacement(CellStruct *, HouseClass *) (?)
int BuildingTypeClass::FlushForPlacement(CellStruct const * cell, HouseClass * owner) const
{
	if (cell->X == InitialValues::g_89c8b0 && cell->Y == InitialValues::g_89c8b2) { // the zero cell, 0x89C8B0
		return 0;
	}
	bool found = false;
	for (CellStruct const * offset = GetFoundationData(true); !(offset->X == 0x7FFF && offset->Y == 0x7FFF); ++offset) { // slot 36
		CellStruct const at{static_cast<short>(cell->X + offset->X), static_cast<short>(cell->Y + offset->Y)};
		if (!MapClass::Instance.CoordinatesLegal(at)) { // 0x87F7E8; 0x568300
			continue;
		}
		CellClass * const target = MapClass::Instance.GetCellAt(at); // 0x5657A0
		if (target->OverlayTypeIndex != -1) { // +0x44
			if (this != RulesClass::Instance->WallTower || target->OverlayTypeIndex != 2) { // 0x8871E0; +0x87C
				return 2;
			}
		}
		ObjectClass * const object = target->FirstObject; // +0xE4
		if (object == nullptr) {
			continue;
		}
		if (object->WhatAmI() == AbstractType::Terrain) { // slot 11
			// LIBRARY Delta3 CanBeBuiltOn= (Phobos 0.3): one the building
			// may stand on.
			if (!(Library::Points && Library::Delta3::Buildable_Terrain(object))) {
				return 2;
			}
			continue;
		}
		if ((object->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Techno)) == 0) { // +0x14
			continue;
		}
		if (object->WhatAmI() == AbstractType::Building) {
			if (!static_cast<BuildingClass *>(object)->CanTakeUpgrade(this, owner)) { // 0x452670
				return 2;
			}
			continue;
		}
		TechnoClass * const techno = static_cast<TechnoClass *>(object);
		if (!techno->Owner->IsAlliedWith(owner)) { // +0x21C; 0x4F9A50
			return 2;
		}
		if ((object->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Foot)) == 0) {
			return 2;
		}
		found = true;
		FootClass * const foot = static_cast<FootClass *>(object);
		if (foot->Destination != nullptr) { // +0x5A4
			// Only a foot heading for the cell it stands in (X and Y of
			// its position read as a point) is moved along.
			Point2D const where{object->Location.X, object->Location.Y}; // +0x9C
			if (MapClass::Instance.GetTargetCell(where) != foot->Destination) { // 0x565730
				continue;
			}
		}
		CoordStruct const zero{InitialValues::g_89c8d0, InitialValues::g_89c8d4, InitialValues::g_89c8d8}; // 0x89C8D0
		MapClass::Instance.GetCellAt(at)->ScatterContent(zero, true, true, false); // 0x481670
	}
	return found ? 1 : 0;
}

#include "graphics/surface.h"
#include "ini/cciniclass.h"
#include "isotiletype/isometrictiletypeclass.h"

// gamemd 0x465450 BuildingTypeClass::Init_Cloak_And_ToTile() (?)
void BuildingTypeClass::Init_Cloak_And_ToTile()
{
	if (Array.Count > 0) { // 0xA83C78
		// The largest radius, the byte read signed, from 0.
		int largest = 0;
		for (int i = 0; i < Array.Count; ++i) {
			int const radius = static_cast<signed char>(Array.Items[i]->CloakRadiusInCells); // +0x1707
			if (largest <= radius) {
				largest = radius;
			}
		}
		if (largest != 0) {
			// The old mask deleted (slot 0 with 1); operator new(0x20) and
			// BSurface's inline constructor (vtables 0x7E2104, then
			// 0x7E2070): one byte a pixel, a buffer of its own.
			delete BuildingClass::CloakMask; // 0x89DDC0
			int const size = largest + 16;
			BuildingClass::CloakMask = GameNew<BSurface>(size, size, 1, nullptr);
		}
	}
	for (int i = 0; i < Array.Count; ++i) { // read anew each time
		BuildingTypeClass * const type = Array.Items[i]; // 0xA83C6C
		char tile[0x3C];
		tile[0] = '\0';
		CCINIClass::INI_Rules->ReadString(type->ID, "ToTile", nullptr, tile, sizeof tile); // 0x887048; 0x528A10
		int const index = IsometricTileTypeClass::FindIndex(tile); // 0x544CE0
		if (index >= 0 && index < IsometricTileTypeClass::Array.Count) { // 0xA8ED38
			type->ToTile = IsometricTileTypeClass::Array.Items[index]; // 0xA8ED2C; +0xE58
		}
	}
}

// gamemd 0x465550 BuildingTypeClass::GetOutsideCells() const (?)
CellStruct * BuildingTypeClass::GetOutsideCells() const
{
	int shape = static_cast<int>(Shape); // +0xEF0
	if (shape == static_cast<int>(Foundation::_3x3Refinery)) {
		shape = static_cast<int>(Foundation::_3x3);
	}
	// Unchecked: a shape past the 22 lists points past the table (only
	// the pointer is made here).
	return &FoundationOutsideCells[0][0] + shape * 30; // 0x89D368, 0x78 bytes a shape
}

// gamemd 0x465930 BuildingTypeClass::MaxDrain(DynamicVectorClass<BuildingTypeClass *> const &) (?)
int BuildingTypeClass::MaxDrain(DynamicVectorClass<BuildingTypeClass *> const & types)
{
	// The list in ECX; Items +0x04, Count +0x10.
	int largest = 0;
	for (int i = 0; i < types.Count; ++i) {
		int const drain = types.Items[i]->Drain; // +0xEE4
		if (drain > largest) {
			largest = drain;
		}
	}
	return largest;
}

// gamemd 0x45E8B0 BuildingTypeClass::SetAnimFrame(int, int, int, int) (?)
void BuildingTypeClass::SetAnimFrame(int state, int start, int count, int duration)
{
	// No bound on `state`.
	BuildingAnimFrame[state].Start = start;       // +0xF04 + state * 12
	BuildingAnimFrame[state].Count = count;       // +0xF08
	BuildingAnimFrame[state].Duration = duration; // +0xF0C
}
