// Render's pass over the objects of the drawing layers (wave 18g).
#include "tactical/tacticalclass.h"

#include "anim/animclass.h"
#include "animtype/animtypeclass.h"
#include "building/buildingclass.h"
#include "display/displayclass.h"
#include "game/globals.h"
#include "graphics/matrix3dmath.h"
#include "graphics/surface.h"
#include "layer/layerclass.h"
#include "library/delta4.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "object/objectclass.h"
#include "runtime/fixes.h"
#include "runtime/fpu.h"
#include "scenario/scenarioclass.h"
#include "terrain/terrainclass.h"
#include "terraintype/terraintypeclass.h"

namespace {

// The lepton rectangle around the view an object's position must lie in,
// the left and top edges inclusive.
struct LeptonBox
{
	int X;
	int Y;
	int Width;
	int Height;

	bool Holds(CoordStruct const & coords) const
	{
		return coords.X >= X && coords.X < X + Width && coords.Y >= Y && coords.Y < Y + Height;
	}
};

// The view pixel (x, y) through `view`'s IsoTransformMatrix at Z 0
// (Matrix3D_MatrixApply 0x5AFB80), the coordinates truncated (0x7C5F00)
// by the caller.
Vector3D<float> ThroughMatrix(TacticalClass const & view, int x, int y)
{
	Vector3D<float> pixel;
	pixel.X = static_cast<float>(x);
	pixel.Y = static_cast<float>(y);
	pixel.Z = 0.0f;
	Vector3D<float> leptons;
	Matrix3D_MatrixApply(&leptons, &view.IsoTransformMatrix, &pixel);
	return leptons;
}

// Whether a view position lies within 360 pixels left and right and 180
// up and down of view_bound (0xB0CE30, 0xB0CE34), every edge inclusive.
bool NearView(Point2D const & point)
{
	return point.X >= -360 && point.X <= TacticalClass::view_bound.Width + 360 && point.Y >= -180
		&& point.Y <= TacticalClass::view_bound.Height + 180;
}

int Div256(int value)
{
	return (value + ((value >> 31) & 0xFF)) >> 8;
}

// The view position of `coords` as the original spells it out: the
// ProjectLeptons pixel (0x6D1EB0) / 256 toward zero, the rise (AdjustForZ,
// 0x6D20E0) off Y, less the view's TacticalPos (0x887324, +0xB0).
Point2D Projected(CoordStruct const & coords)
{
	Point2D pixel;
	TacticalClass::ProjectLeptons(&pixel, coords.X, coords.Y);
	Point2D point{Div256(pixel.X), Div256(pixel.Y) - TacticalClass::AdjustForZ(coords.Z)};
	return point -= TacticalClass::Instance->TacticalPos; // 0x6DC4C0
}

// Whether FogOfWar is on (0xA8B230, bit 0x1000) and `coords` fogged
// (MapClass::IsLocationFogged 0x5865E0 on 0x87F7E8).
bool FogHides(CoordStruct const & coords)
{
	return (ScenarioClass::Instance->SpecialFlags & 0x1000u) != 0 && MapClass::Instance.IsLocationFogged(coords);
}

constexpr unsigned char TechnoFlag = static_cast<unsigned char>(AbstractFlag::Techno);
constexpr unsigned char FootFlag = static_cast<unsigned char>(AbstractFlag::Foot);

// LIBRARY Delta4 (Phobos 0.4): the buildings' info tips and spied
// production cameos, as DrawObjects' ground layer step draws them, from
// the building's centre (GetCoords, slot 18, where DrawExtras puts its
// pips) and after everything else.
void Draw_Tips_Last(RectangleStruct const & bounds)
{
	DynamicVectorClass<BuildingClass *> const & buildings = BuildingClass::Array; // 0xA8EB40
	for (int i = 0; i < buildings.Count; ++i) {
		BuildingClass * const building = buildings.Items[i];
		if (!building->IsOnMap || !building->IsVisible) { // +0x74, +0x99
			continue;
		}
		CoordStruct buffer;
		Point2D const client = Projected(*building->GetCoords(&buffer)); // slot 18
		if (!NearView(client)) {
			continue;
		}
		RectangleStruct const clip = bounds;
		building->DrawInfoTipAndSpiedSelection(&client, &clip); // 0x43E7B0
	}
}

} // namespace

// gamemd 0x6D8C60 TacticalClass::DrawObjectExtras(ObjectClass *, RectangleStruct const *) (?)
void TacticalClass::DrawObjectExtras(ObjectClass * object, RectangleStruct const * clip)
{
	CoordStruct buffer;
	CoordStruct const coords = *object->GetCoords(&buffer); // slot 18
	Point2D const point = Projected(coords);
	if (NearView(point)) {
		object->DrawBehind(&point, clip); // slot 67
		object->DrawExtras(&point, clip); // slot 68
	}
}

// gamemd 0x6D8DB0 TacticalClass::DrawObjects(bool) (?)
void TacticalClass::DrawObjects(bool force)
{
	// The box: the corners of a view widened by half a screen on each side,
	// through this view's matrix; its size twice the distance from the
	// first corner to the others (the right one's X, the bottom one's Y).
	RectangleStruct & bounds = DSurface::ViewBounds; // 0x886FA0
	int const width = bounds.Width;   // 0x886FA8
	int const height = bounds.Height; // 0x886FAC
	Vector3D<float> const top = ThroughMatrix(*this, TacticalPos.X + width / 2, TacticalPos.Y - height); // +0xB0, +0xB4
	int const left = FPU::Ftol(top.X);
	int const upper = FPU::Ftol(top.Y);
	int const right = FPU::Ftol(ThroughMatrix(*this, TacticalPos.X + width * 2, TacticalPos.Y + height / 2).X);
	int const bottom = FPU::Ftol(ThroughMatrix(*this, TacticalPos.X - width, TacticalPos.Y + height / 2).Y);
	LeptonBox const box{left, upper, (right - left) * 2, (bottom - upper) * 2};

	// The view the objects are put on is TacticalClass::Instance (0x887324),
	// read at each use.
	for (int layer = 0; layer < 5; ++layer) {
		LayerClass & objects = LayerArray[layer]; // 0x8A0360, 0x18 bytes each
		for (int i = 0; i < objects.Count; ++i) { // +0x10, read each time
			ObjectClass * const object = objects.Items[i];
			if constexpr (Fixes::Enabled) {
				// FIX TacticalDrawNullObject: the executable clears
				// IsVisible through a null entry of a layer and then calls
				// through it (a fault); this skips the entry.
				if (object == nullptr) {
					continue;
				}
			}
			object->IsVisible = false; // +0x99, unchecked
			unsigned char const flags = object->AbstractFlags; // +0x14
			if ((flags & FootFlag) != 0) {
				CoordStruct const at = object->Location; // +0x9C
				if (!box.Holds(at)) {
					continue;
				}
				CoordStruct ignored;
				object->GetDestination(&ignored, nullptr); // slot 19, the answer not read
				if (FogHides(at)) {
					continue;
				}
				CoordStruct buffer;
				Point2D screen;
				TacticalClass::Instance->CoordsToScreen(&screen, object->GetCoords(&buffer)); // slot 18; 0x6D1F10
				Point2D const client{screen.X - TacticalClass::Instance->TacticalPos.X,
					screen.Y - TacticalClass::Instance->TacticalPos.Y};
				if (!NearView(client)) {
					continue;
				}
				object->IsVisible = true;
				object->DrawBehind(&client, &bounds); // slot 67
				object->DrawIfVisible(&bounds, force, 0); // slot 65
			} else if ((flags & TechnoFlag) != 0) {
				if (!box.Holds(object->Location)) {
					continue;
				}
				object->IsVisible = true;
				CoordStruct buffer;
				Point2D client;
				if (TacticalClass::Instance->CoordsToClient(object->GetCoords(&buffer), &client)) { // 0x6D2140
					object->DrawBehind(&client, &bounds);
					object->DrawExtras(&client, &bounds); // slot 68
				}
				object->DrawIfVisible(&bounds, force, 1);
			} else {
				AbstractType const kind = object->WhatAmI(); // slot 11
				if (kind == AbstractType::Anim) {
					CoordStruct buffer;
					if (!box.Holds(*object->GetCoords(&buffer))) {
						continue;
					}
					object->IsVisible = true;
					AnimClass const * const anim = static_cast<AnimClass const *>(object);
					// Not FogOfWar's bit: the fog alone is asked.
					if (!anim->IsBuildingAnim && anim->Type->ShouldFogRemove) { // +0x118; +0xC8, +0x374
						CoordStruct again;
						if (MapClass::Instance.IsLocationFogged(*object->GetCoords(&again))) {
							continue;
						}
					}
					object->DrawIfVisible(&bounds, force, 0);
				} else if (kind == AbstractType::Terrain) {
					TerrainClass const * const terrain = static_cast<TerrainClass const *>(object);
					if (!terrain->Type->IsAnimated && !terrain->IsCrumbling) { // +0xC8, +0x2B3; +0xCD
						continue;
					}
					CoordStruct const at = object->Location;
					if (!box.Holds(at)) {
						continue;
					}
					if (MapClass::Instance.IsLocationFogged(at)) { // not FogOfWar's bit either
						continue;
					}
					object->IsVisible = true;
					object->DrawIfVisible(&bounds, force, 0);
				} else {
					if (!box.Holds(object->Location)) {
						continue;
					}
					CoordStruct buffer;
					Point2D const client = Projected(*object->GetCoords(&buffer));
					if (!NearView(client)) {
						continue;
					}
					object->IsVisible = true;
					object->DrawBehind(&client, &bounds);
					object->DrawIfVisible(&bounds, force, 0);
				}
			}
		}

		// LIBRARY Delta4 (Phobos 0.4): the tips last instead (below).
		if (layer == 2 && !(Library::Points && Library::Delta4::Tips_Last())) {
			DynamicVectorClass<BuildingClass *> const & buildings = BuildingClass::Array; // 0xA8EB40
			for (int i = 0; i < buildings.Count; ++i) {
				BuildingClass * const building = buildings.Items[i];
				if (!building->IsOnMap || !building->IsVisible) { // +0x74, +0x99
					continue;
				}
				CoordStruct buffer;
				// Here the subtraction of TacticalPos is in line.
				Point2D const client = Projected(*building->GetRenderCoords(&buffer)); // slot 43
				if (!NearView(client)) {
					continue;
				}
				// A copy of the view's rectangle; the original then moves
				// the point by how far the copy's corner lies past the
				// view's own, which is never.
				RectangleStruct const clip = bounds;
				building->DrawInfoTipAndSpiedSelection(&client, &clip); // 0x43E7B0
			}
		}
	}

	for (int layer = 0; layer < 5; ++layer) {
		LayerClass & objects = LayerArray[layer];
		int const count = objects.Count; // read once here
		for (int i = 0; i < count; ++i) {
			ObjectClass * const object = objects.Items[i];
			// The original reads IsVisible before it tests for null.
			if (object == nullptr || !object->IsVisible) {
				continue;
			}
			unsigned char const flags = object->AbstractFlags;
			if ((flags & TechnoFlag) == 0) {
				continue;
			}
			if ((flags & FootFlag) != 0) {
				CoordStruct ignored;
				object->GetDestination(&ignored, nullptr);
				if (Game::hWnd != nullptr && !Unsorted::ArmageddonMode && FogHides(object->Location)) { // 0xB73550, 0xA8ED6B
					continue;
				}
			}
			// CoordsToClient in line.
			CoordStruct buffer;
			Point2D client;
			if (TacticalClass::Instance->CoordsToClient(object->GetCoords(&buffer), &client)) {
				object->DrawExtras(&client, &bounds);
			}
		}
	}
	if constexpr (Library::Points) {
		if (Library::Delta4::Tips_Last()) {
			Draw_Tips_Last(bounds);
		}
	}
}
