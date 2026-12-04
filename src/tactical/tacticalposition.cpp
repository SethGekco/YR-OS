#include "tactical/tacticalclass.h"

#include "game/globals.h"
#include "graphics/matrix3dmath.h"
#include "graphics/surface.h"
#include "map/mapclass.h"
#include "runtime/fpu.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "display/displayclass.h"
#include "game/initialvalues.h"
#include "game/uicommands.h"
#include "house/houseclass.h"
#include "rules/rulesclass.h"
#include "unit/unitclass.h"

namespace {

// Division by 2 and by 256 toward zero, as the executable's cdq sequences.
int Half(int value)
{
	return (value - (value >> 31)) >> 1;
}

int Over256(int value)
{
	return (value + ((value >> 31) & 0xFF)) >> 8;
}

} // namespace

// gamemd 0x6D6070 TacticalClass::SetTacticalPosition(CoordStruct*)
void TacticalClass::SetTacticalPosition(CoordStruct const * coords)
{
	int const x = coords->X;
	int const y = coords->Y;
	Point2D point;
	point.X = Over256(Half(x * 60) + Half(y * -60));
	point.Y = Over256(Half(x * 30) + Half(y * 30)) - AdjustForZ(coords->Z); // 0x6D20E0
	// (The original takes TacticalPos off both numbers and adds it back.)
	Point2D clamped = point;
	if (ClampTacticalPos(&clamped) && !Unsorted::ArmageddonMode) { // 0x6D8640; 0xA8ED6B
		point = clamped;
	}
	TacticalCoord1 = point; // +0xD64
	TacticalCoord2 = point; // +0xD74
	UpdateViewOrigin(); // 0x6D8B30
	Redrawing = true; // +0xD7D
}

// gamemd 0x6D8640 TacticalClass::ClampTacticalPos(Point2D *) const (?)
bool TacticalClass::ClampTacticalPos(Point2D * point) const
{
	MapClass const & map = MapClass::Instance;
	int const viewWidth = DSurface::ViewBounds.Width;   // 0x886FA8
	int const viewHeight = DSurface::ViewBounds.Height; // 0x886FAC
	int const left = viewWidth / 2 + (map.VisibleRect.X * 2 - map.MapRect.Width) * 30; // 0x87F8E4, 0x87F8DC
	int const right = map.VisibleRect.Width * 60 - viewWidth + left; // 0x87F8EC
	int const top = (map.MapRect.Width - 5 + map.VisibleRect.Y * 2) * 15 + viewHeight / 2; // 0x87F8E8
	int const bottom = (map.VisibleRect.Height * 60 + 0x10E) / 2 - viewHeight + top; // 0x87F8F0
	bool changed = false;
	if (point->Y < top) {
		changed = true;
		point->Y = top;
	} else if (bottom < point->Y) {
		point->Y = bottom;
		changed = true;
	}
	if (point->X < left) {
		point->X = left;
		return true;
	}
	if (right < point->X) {
		point->X = right;
		return true;
	}
	return changed;
}

// gamemd 0x6D8B30 TacticalClass::UpdateViewOrigin() (?)
void TacticalClass::UpdateViewOrigin()
{
	TacticalPos.X = TacticalCoord1.X - view_bound.Width / 2; // +0xB0; 0xB0CE30
	TacticalPos.Y = TacticalCoord1.Y - view_bound.Height / 2; // +0xB4; 0xB0CE34
	Vector3D<float> corner;
	corner.X = static_cast<float>(TacticalPos.X - 60);
	corner.Y = static_cast<float>(TacticalPos.Y - 30);
	corner.Z = 0.0f;
	Vector3D<float> onMap;
	Matrix3D_MatrixApply(&onMap, &IsoTransformMatrix, &corner); // 0x5AFB80; +0xDE4
	ContainingMapCoords.X = Over256(FPU::Ftol(onMap.X)); // +0xD80
	ContainingMapCoords.Y = Over256(FPU::Ftol(onMap.Y)); // +0xD84
	ContainingMapCoords.Width = view_bound.Width / 60 + 2;   // +0xD88
	ContainingMapCoords.Height = view_bound.Height / 15 + 4; // +0xD8C
}

namespace {

// The executable's file-level coordinates JumpToPlayerBase compares with:
// "no coordinates" (0, 0, 0) at 0xB0FE10 and the center of cell (0, 0)
// at 0xB0FE38 (initializers 0x730930 and 0x730950). The cell (0, 0) at
// 0xB0FDF0 (0x730920) is Game::CellZero (game/uicommands.h), which the
// radar event jump shares.
CoordStruct NoCoords = {InitialValues::g_b0fe10, InitialValues::g_b0fe14, InitialValues::g_b0fe18}; // 0xB0FE10
CoordStruct CellZeroCenter = {InitialValues::g_b0fe38, InitialValues::g_b0fe3c, InitialValues::g_b0fe40}; // 0xB0FE38

bool Same(CoordStruct const & left, CoordStruct const & right)
{
	return left.X == right.X && left.Y == right.Y && left.Z == right.Z;
}

} // namespace

// gamemd 0x7315A0 TacticalClass::JumpToPlayerBase() (?)
void TacticalClass::JumpToPlayerBase()
{
	CoordStruct yard = NoCoords;  // a construction yard's (or base unit's) coordinates
	CoordStruct other = NoCoords; // another building's, or the base center
	HouseClass * const player = HouseClass::CurrentPlayer; // 0xA83D4C
	bool search = true;
	for (int i = player->Buildings.Count - 1; i >= 0; --i) { // +0x78, +0x6C
		BuildingClass * const building = player->Buildings.Items[i];
		if (building == nullptr || building->InLimbo) { // +0x81
			continue;
		}
		if (building->Type->ConstructionYard) { // +0x520; +0x16B9
			building->GetCoords(&yard); // slot 18
			if (building->IsPrimaryFactory) { // +0x3D3
				break;
			}
		} else if (Same(other, NoCoords)) {
			building->GetCoords(&other);
		}
	}
	if (!Same(other, NoCoords) || !Same(yard, NoCoords)) {
		search = false;
	}
	if (search && player->OwnedUnits != 0) { // +0x2E8
		bool found = false;
		for (int i = UnitClass::Array.Count - 1; i >= 0 && !found; --i) { // 0x8B4118, 0x8B410C
			UnitClass * const unit = UnitClass::Array.Items[i];
			if (unit == nullptr || unit->InLimbo || !unit->Owner->IsControlledByCurrentPlayer()) { // +0x21C
				continue;
			}
			DynamicVectorClass<UnitTypeClass *> const & baseUnits = RulesClass::Instance->BaseUnit; // +0xB20
			for (int j = 0; j < baseUnits.Count; ++j) { // +0xB30, +0xB24
				if (baseUnits.Items[j] == unit->Type) { // +0x6C4
					unit->GetCoords(&yard);
					found = true;
					break;
				}
			}
		}
	}
	CoordStruct buffer;
	CoordStruct const center = *player->GetBaseCenterCoords(&buffer); // 0x50DF30
	if (!Same(center, NoCoords) && !Same(center, CellZeroCenter)) {
		other = center;
	}
	if (!Same(yard, NoCoords)) {
		Instance->SetTacticalPosition(&yard); // 0x887324; 0x6D6070
	} else if (!Same(other, NoCoords)) {
		Instance->SetTacticalPosition(&other);
	}
	if (DisplayClass::Instance.CurrentBuildingType != nullptr) { // 0x880990
		CellStruct result;
		DisplayClass::Instance.SetCursorPos(&result, &Game::CellZero); // 0x4A91B0 on 0x87F7E8
	}
	DisplayClass::Instance.SetObjectToFollow(nullptr); // 0x4AEB30
	MapClass::Instance.RedrawSidebar(1); // 0x4F42F0
}

// gamemd 0x6D5F60 TacticalClass::SetViewBound(RectangleStruct const *) (?)
void TacticalClass::SetViewBound(RectangleStruct const * bounds)
{
	view_bound = *bounds; // 0xB0CE28
	Point2D point = TacticalCoord2; // +0xD74
	Point2D clamped = point;
	if (ClampTacticalPos(&clamped) && !Unsorted::ArmageddonMode) { // 0x6D8640; 0xA8ED6B
		point = clamped;
	}
	TacticalCoord1 = point; // +0xD64
	TacticalCoord2 = point;
	UpdateViewOrigin(); // 0x6D8B30
	Redrawing = true; // +0xD7D
}

// gamemd 0x6D6000 TacticalClass::SetTacticalCoord(Point2D const *) (?)
void TacticalClass::SetTacticalCoord(Point2D const * point)
{
	Point2D target = *point;
	Point2D clamped = *point;
	if (ClampTacticalPos(&clamped) && !Unsorted::ArmageddonMode) { // 0x6D8640; 0xA8ED6B
		target = clamped;
	}
	TacticalCoord1 = target; // +0xD64
	TacticalCoord2 = target; // +0xD74
	UpdateViewOrigin(); // 0x6D8B30
	Redrawing = true; // +0xD7D
}

// gamemd 0x6D8530 TacticalClass::ScrollBy(int, int) (?)
void TacticalClass::ScrollBy(int direction, int distance)
{
	// A function-local table in the original (0xB0CE38, filled on the
	// first call under the guard bit at 0xB0CDE0), the same every time.
	// gamemd 0x6D8630 TacticalClass::ScrollBy steps exit routine (?)
	static Point2D const steps[8] = {
		{0, -1}, {1, -1}, {1, 0}, {1, 1}, {0, 1}, {-1, 1}, {-1, 0}, {-1, -1},
	};
	int const x = steps[direction].X * distance + TacticalCoord1.X; // +0xD64
	int const y = steps[direction].Y * distance + TacticalCoord1.Y; // +0xD68
	if (x != TacticalCoord1.X || y != TacticalCoord1.Y) {
		TacticalCoord2.X += x - TacticalCoord1.X; // +0xD74
		TacticalCoord2.Y += y - TacticalCoord1.Y; // +0xD78
	}
}
