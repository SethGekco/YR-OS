// FoggedObjectClass's drawing (wave 19a, foundation pass).

#include "foggedobject/foggedobjectclass.h"

#include "animtype/animtypeclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "convert/colorscheme.h"
#include "drawing/drawing.h"
#include "drawing/shapedraw.h"
#include "game/gameoptionsclass.h"
#include "game/globals.h"
#include "graphics/shpstruct.h"
#include "graphics/surface.h"
#include "house/houseclass.h"
#include "lighting/lightconvertclass.h"
#include "map/mapclass.h"
#include "particle/particleclass.h"
#include "smudge/smudgetypeclass.h"
#include "tactical/tacticalclass.h"
#include "techno/technoclass.h"
#include "types/objecttypeclass.h"

namespace {

// CC_Draw_Shape (0x4AED70) onto DSurface::Temp (0x887314) with no remap,
// tint or depth-shape frame, as every call here makes it. Guard: without
// a surface or a palette nothing is drawn (CC_Draw_Shape asks the surface
// its size and writes through the palette once the shape lies in the
// bounds).
void Draw(ConvertClass * convert, SHPStruct * shape, int frame, Point2D const & where, RectangleStruct const & bounds,
	unsigned flags, int zAdjust, int zGradient, int brightness, SHPStruct * zShape = nullptr, int xOffset = 0,
	int yOffset = 0)
{
	if (DSurface::Temp == nullptr || convert == nullptr) {
		return;
	}
	CC_Draw_Shape(DSurface::Temp, convert, shape, frame, &where, &bounds, flags, nullptr, zAdjust, zGradient, brightness, 0,
		zShape, 0, xOffset, yOffset);
}

// The cell under a lepton position (MapClass::GetTargetCell 0x565730 with
// its X and Y).
CellClass * CellUnder(CoordStruct const & where)
{
	return MapClass::Instance.GetTargetCell(Point2D{where.X, where.Y}); // 0x87F7E8
}

// The client point of `where` (TacticalClass::CoordsToClient 0x6D2140,
// its answer unused) moved from the view onto `area`: plus ViewBounds'
// corner, less `area`'s.
Point2D OnArea(TacticalClass const * tactical, CoordStruct const & where, RectangleStruct const & area)
{
	Point2D client{};
	tactical->CoordsToClient(&where, &client);
	client.X += DSurface::ViewBounds.X - area.X; // 0x886FA0
	client.Y += DSurface::ViewBounds.Y - area.Y; // 0x886FA4
	return client;
}

// The light the owner's colour scheme draws through (ColorScheme::Array
// 0xB054D0, item HouseClass +0x16054, LightConvert +0x30C), read for every
// picture. Guard: null without an owner or a listed scheme.
ConvertClass * HousePalette(HouseClass const * owner)
{
	if (owner == nullptr) {
		return nullptr;
	}
	int const index = owner->ColorSchemeIndex;
	if (index < 0 || index >= ColorScheme::Array.Count || ColorScheme::Array.Items[index] == nullptr) {
		return nullptr;
	}
	return ColorScheme::Array.Items[index]->LightConvert;
}

void DrawOverlay(FoggedObjectClass const & object, TacticalClass const * tactical, RectangleStruct const & area)
{
	// Guard: the cell's drawers draw on DSurface::Temp unchecked.
	if (DSurface::Temp == nullptr) {
		return;
	}
	CellClass * const cell = CellUnder(object.Location); // +0x34
	int const ownOverlay = cell->OverlayTypeIndex; // +0x44
	unsigned char const ownFrame = cell->OverlayData; // +0x11E
	cell->OverlayTypeIndex = object.unknown_24;
	cell->OverlayData = static_cast<unsigned char>(object.unknown_2C);
	// The cell's corner: each cell coordinate * 256 + 128, over 256
	// toward zero, * 256 (0x41C230, Z 0).
	CoordStruct const corner{(cell->MapCoords.X * 256 + 128) / 256 * 256, // +0x24
		(cell->MapCoords.Y * 256 + 128) / 256 * 256, 0};                   // +0x26
	Point2D client{};
	tactical->CoordsToClient(&corner, &client); // 0x6D2140
	client.X -= 30;
	cell->DrawOverlay(client, area);       // 0x47F6A0
	cell->DrawOverlayShadow(client, area); // 0x47F510
	cell->OverlayTypeIndex = ownOverlay;
	cell->OverlayData = ownFrame;
}

void DrawTerrain(FoggedObjectClass const & object, TacticalClass const * tactical, RectangleStruct const & area)
{
	// Guards: the original reads the first record of any vector and calls
	// its type.
	if (object.DrawRecords.Count <= 0 || object.DrawRecords.Items[0].Type == nullptr) { // +0x6C, +0x60
		return;
	}
	ObjectTypeClass * const type = object.DrawRecords.Items[0].Type;
	CellClass * const cell = CellUnder(object.Location);
	int const frame = object.DrawRecords.Items[0].Frame;
	SHPStruct * const shape = type->GetImage(); // slot 39
	Point2D const where = OnArea(tactical, object.Location, area);
	int const height = -TacticalClass::AdjustForZ(object.Location.Z); // 0x6D20E0
	if (cell->LightConvert == nullptr) { // +0x34
		cell->InitLightConvert(nullptr, 0x10000, 0, 1000, 1000, 1000); // 0x483E30
	}
	Draw(cell->LightConvert, shape, frame, where, area, 0x4E00, height - 4, 2,
		static_cast<short>(cell->Intensity_Terrain)); // +0x10C, signed
	// Guard: the original reads the frame count of a missing shape.
	if (TechnoClass::DrawShadows && shape != nullptr) { // 0x822CF1
		Draw(cell->LightConvert, shape, frame + shape->Frames / 2, where, area, 0x4601, height - 2, 0, 1000); // +0x06, signed halving
	}
}

void DrawSmudge(FoggedObjectClass const & object, TacticalClass const * tactical, RectangleStruct const & area)
{
	Point2D const where{object.Bounds.X - tactical->TacticalPos.X + DSurface::ViewBounds.X + 30 - area.X, // +0x40; +0xB0
		object.Bounds.Y - tactical->TacticalPos.Y + DSurface::ViewBounds.Y - area.Y};                   // +0x44; +0xB4
	int const index = object.unknown_54;
	// Guard: the original indexes the list unchecked.
	if (index < 0 || index >= SmudgeTypeClass::Array.Count || SmudgeTypeClass::Array.Items[index] == nullptr) { // 0xA8EC18
		return;
	}
	SHPStruct * const shape = SmudgeTypeClass::Array.Items[index]->GetImage(); // slot 39
	if (shape == nullptr) {
		return;
	}
	CellClass * const cell = CellUnder(object.Location);
	// The cell's light as it is: no light is made here.
	Draw(cell->LightConvert, shape, object.unknown_58, where, area, 0xE00,
		-TacticalClass::AdjustForZ(object.Location.Z), 2, static_cast<short>(cell->Intensity_Terrain)); // +0x34, +0x10C
}

void DrawBuilding(FoggedObjectClass const & object, TacticalClass const * tactical, RectangleStruct const & area)
{
	CoordStruct const location = object.Location;
	CoordStruct const corner{location.X - 128, location.Y - 128, location.Z};
	for (int i = 0; i < object.DrawRecords.Count; ++i) { // +0x6C, re-read
		ObjectTypeClass * const type = object.DrawRecords.Items[i].Type; // +0x60
		// Guard: the original calls the type's slot first.
		if (type == nullptr) {
			continue;
		}
		int const frame = object.DrawRecords.Items[i].Frame;
		SHPStruct * const shape = type->GetImage(); // slot 39
		bool const flagged = object.DrawRecords.Items[i].Flag08;
		ConvertClass * const house = HousePalette(object.Owner); // +0x28

		if (i != 0) {
			// The building's animations.
			if (type->WhatAmI() != AbstractType::AnimType) { // slot 11
				continue;
			}
			AnimTypeClass const * const anim = static_cast<AnimTypeClass const *>(type);
			if (anim->DetailLevel > GameOptionsClass::Instance.DetailLevel || shape == nullptr) { // +0x2D4; 0xA8EB78
				continue;
			}
			Point2D const where = OnArea(tactical, corner, area);
			int brightness = 1000;
			if (!anim->UseNormalLight) { // +0x35D
				brightness = static_cast<short>(CellUnder(location)->Intensity_Normal); // +0x10A, signed
			}
			ConvertClass * const convert = house != nullptr && anim->ShouldUseCellDrawer // +0x35C
				? house
				: ParticleClass::AnimPalette; // 0x87F6C0
			int const zAdjust = object.DrawRecords.Items[i].Unknown0C - TacticalClass::AdjustForZ(location.Z) - 2;
			Draw(convert, shape, frame, where, area, 0x2E00, zAdjust, anim->Flat ? 0 : 2, brightness); // +0x369
			continue;
		}

		// The building's own picture.
		BuildingTypeClass const * const building = static_cast<BuildingTypeClass const *>(type);
		Point2D const where = OnArea(tactical, corner, area);
		CellClass * const cell = CellUnder(location);
		if (building->InvisibleInGame) { // +0x1701
			// Quirk kept: the object is done, its animations undrawn.
			break;
		}
		int const zAdjust = building->NormalZAdjust; // +0x1520
		// The picture is cut at half the shape's height below its point.
		// Guard: the original reads the height of a missing shape.
		RectangleStruct clip = area;
		if (shape != nullptr) {
			int const bottom = shape->Height / 2 + where.Y; // +0x04, signed halving
			if (clip.Height > bottom) {
				clip.Height = bottom;
			}
		}
		Point2D depthOffset{building->ZShapePointMove.X + 0x90, building->ZShapePointMove.Y + 0xAC}; // +0x1530, +0x1534
		int const footHeight = building->GetFoundationHeight(false) * 256 - 256; // 0x45ECA0, first
		int const footWidth = building->GetFoundationWidth() * 256 - 256;        // 0x45EC90
		Point2D const foot{footWidth, footHeight};
		Point2D moved{};
		tactical->AdjustForZShapeMove(&moved, &foot); // 0x6D1FE0
		depthOffset.X -= moved.X;
		depthOffset.Y -= moved.Y;
		SHPStruct * const depthShape = BuildingClass::BuildingZShape; // 0x89DDBC
		int const height = -TacticalClass::AdjustForZ(location.Z);
		// Read before the light is made (making it resets the cell's
		// lights).
		int const brightness = static_cast<short>(CellUnder(location)->Intensity_Normal) + building->ExtraLight; // +0x10A, +0x1548
		if (cell->LightConvert == nullptr) {
			cell->InitLightConvert(nullptr, 0x10000, 0, 1000, 1000, 1000); // 0x483E30
		}
		ConvertClass * const convert = building->TerrainPalette ? cell->LightConvert : house; // +0x1702
		if (clip.Height > 0 && shape != nullptr) {
			if (flagged) {
				// A firestorm wall or a lit laser fence: no depth shape.
				Draw(convert, shape, frame, where, clip, 0x4E00, height - 2, 0, brightness);
			} else {
				Draw(convert, shape, frame, where, clip, 0x4E00, height + zAdjust - 2, 2, brightness, depthShape,
					depthOffset.X, depthOffset.Y);
			}
			Draw(convert, shape, frame + shape->Frames / 2, where, clip, 0x4E01, height - 2, 0, 1000);
		}
		if (building->BibShape != nullptr) { // +0x1518
			Draw(convert, building->BibShape, frame, where, area, 0x4E00, height - 3, 0, brightness);
		}
	}
}

} // namespace

// gamemd 0x4D1890 FoggedObjectClass::DrawIn(RectangleStruct const &) (?)
void FoggedObjectClass::DrawIn(RectangleStruct const & area)
{
	if (Game::hWnd == nullptr) { // 0xB73550
		return;
	}
	TacticalClass const * const tactical = TacticalClass::Instance; // 0x887324
	// Guard: the original reads the view for every object.
	if (tactical == nullptr) {
		return;
	}
	for (int i = 0; i < Index.IndexCount; ++i) { // 0x8B3CC4, re-read
		// In line: the CRT qsort with 0x4D2ED0 unless IsSorted (0x8B3CCC),
		// the archive (0x8B3CD0) forgotten.
		Index.Sort_Table();
		FoggedObjectClass const * const object = Index.IndexTable[i].Data; // 0x8B3CC0
		// Guard: the original reads the entry unchecked.
		if (object == nullptr || !object->unknown_74) { // +0x74
			continue;
		}
		RectangleStruct placed = object->Bounds; // +0x40
		placed.X = placed.X - tactical->TacticalPos.X + DSurface::ViewBounds.X;
		placed.Y = placed.Y - tactical->TacticalPos.Y + DSurface::ViewBounds.Y;
		RectangleStruct cut{};
		Drawing::Intersect(&cut, area, placed, nullptr, nullptr); // 0x421B60
		if (cut.Width <= 0 || cut.Height <= 0) {
			continue;
		}
		// The jump table at 0x4D2334 by the byte table at 0x4D2348.
		switch (object->CoveredType) { // +0x30
		case AbstractType::Overlay:
			DrawOverlay(*object, tactical, area);
			break;
		case AbstractType::Terrain:
			DrawTerrain(*object, tactical, area);
			break;
		case AbstractType::Smudge:
			DrawSmudge(*object, tactical, area);
			break;
		case AbstractType::Building:
			DrawBuilding(*object, tactical, area);
			break;
		default:
			break;
		}
	}
}
