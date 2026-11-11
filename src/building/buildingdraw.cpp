#include "building/buildingclass.h"

#include "anim/animclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "drawing/drawing.h"
#include "graphics/shpstruct.h"
#include "map/mapclass.h"
#include "mission/missioncontrolclass.h"
#include "pending/seams_building.h"
#include "radar/radarclass.h"
#include "rules/rulesclass.h"
#include "runtime/fpu.h"
#include "tactical/tacticalclass.h"
#include "types/technotypeclass.h"

SHPStruct * BuildingClass::BuildingZShape = nullptr; // 0x89DDBC

namespace {

// MERGE: RulesClass::LaserTargetColor (+0x18A4) and ForceShieldColor
// (+0x18B0), YRpp's names, are not declared in src/rules/rulesclass.h yet.
// Both are indices into RulesClass::ColorAdd. Until the fields exist the
// index reads 0, the value an unread key leaves there.
template<class Rules>
int LaserTargetColorOf(Rules const * rules)
{
	if constexpr (requires { rules->LaserTargetColor; }) {
		return rules->LaserTargetColor;
	} else {
		return 0;
	}
}

template<class Rules>
int ForceShieldColorOf(Rules const * rules)
{
	if constexpr (requires { rules->ForceShieldColor; }) {
		return rules->ForceShieldColor;
	} else {
		return 0;
	}
}

// The colour word DrawIt adds to the picture for entry `index` of
// [ColorAdd]. The executable's switch on the screen's colour mode has no
// breaks: mode 2 ors three packings together, mode 1 the last two, any
// other mode only the last (kept). The bytes are packed unmasked, so red
// spills past bit 15 and green into red's bits (kept); the bits above the
// word are dropped here, where the executable ors in what the address
// arithmetic before left in the upper halves of its registers.
unsigned TintWord(int index)
{
	ColorStruct const & colour = RulesClass::Instance->ColorAdd[index]; // +0x1874, unchecked
	unsigned const red = colour.R;
	unsigned const green = colour.G;
	unsigned const blue = colour.B;
	int const mode = Drawing::GetColorMode();
	unsigned word = 0;
	if (mode == 2) {
		word |= (((red << 6) | green) << 5) | blue;
	}
	if (mode == 1 || mode == 2) {
		word |= ((((green >> 1) | (red << 5)) << 6) | blue);
	}
	word |= ((((green >> 1) | (red << 5)) << 5) | blue);
	return word & 0xFFFFu;
}

// The cell under a lepton position, each coordinate divided by 256 toward
// zero (the sign-corrected shift the executable inlines).
CellStruct CellUnder(CoordStruct const & coords)
{
	return CellStruct{static_cast<short>((coords.X + ((coords.X >> 31) & 0xFF)) >> 8),
		static_cast<short>((coords.Y + ((coords.Y >> 31) & 0xFF)) >> 8)};
}

} // namespace

// gamemd 0x43D290 BuildingClass::DrawIt(Point2D const *, RectangleStruct const *) const
// (Ghidra's FUN_0043D290; slot 69 of BuildingClass's vtable. From the
// disassembly: the pseudocode loses the arguments of the draw calls.)
void BuildingClass::DrawIt(Point2D const * location, RectangleStruct const * bounds) const
{
	CellStruct temporary;
	CellStruct const origin = *GetMapCoords(&temporary); // slot 110
	SHPStruct * shape = GetImage();                      // slot 27
	if (shape == nullptr) {
		return;
	}
	// A building that is sold from its build-up state hides its
	// animations. (The null test of `this` and the kind test are the
	// executable's inlined cast.)
	if (WhatAmI() == AbstractType::Building && BState == 0 && GetCurrentMission() == Mission::Selling) { // slots 11, 97
		for (AnimClass * anim : Anims) { // +0x55C
			if (anim != nullptr) {
				anim->Invisible = true; // +0x19D
			}
		}
	}
	BuildingTypeClass const * const type = Type; // +0x520
	if (type->InvisibleInGame) { // +0x1701
		return;
	}
	int zAdjust = type->NormalZAdjust; // +0x1520
	int zShapeX = 198;
	int zShapeY = 446;

	// A unit driving out under a roof: the first radio link is a jumpjet
	// or a balloon hoverer.
	bool roof = false;
	if (GetCurrentMission() == Mission::Unload) {
		if (TechnoClass const * const link = GetNthLink(0)) {
			if (link->GetTechnoType()->JumpJet || link->GetTechnoType()->BalloonHover) { // slot 33, asked twice; +0xD94, +0xD6A
				roof = true;
			}
		}
	}

	unsigned tint = 0;
	if (Airstrike != nullptr) { // +0x294
		tint |= TintWord(LaserTargetColorOf(RulesClass::Instance));
	}
	if (IsIronCurtained() && ForceShielded == 1) { // slot 88; +0x1C4
		tint |= TintWord(ForceShieldColorOf(RulesClass::Instance));
	}
	CoordStruct centre;
	GetCoords(&centre); // slot 18
	if (MapClass::Instance.GetCellAt(CellUnder(centre))->IsShrouded()) {
		tint = 0;
	}

	if (GetCurrentMission() == Mission::Open
		&& (UnloadTimer.AreStates11() || UnloadTimer.AreStates10() || UnloadTimer.AreStates01())) { // +0x350
		// A gate on the move: the stage is the transition's share of
		// GateStages (the x87 product, truncated), counted down while
		// closing.
		int const stages = type->GateStages; // +0x16F8
		int stage = FPU::Ftol(FPU::Chop_Multiply(UnloadTimer.PercentageDone(), static_cast<double>(stages)));
		if (UnloadTimer.AreStates10()) {
			stage = stages - stage;
		}
		if (UnloadTimer.AreStates00()) {
			stage = 0;
		}
		if (UnloadTimer.AreStates01()) {
			stage = stages - 1;
		}
		if (stage >= stages) {
			stage = stages - 1;
		}
		if (stage < 0) {
			stage = 0;
		}
		SHPStruct * const gate = GetImage(); // slot 27, asked again
		// fcomp against ConditionYellow with C0 | C3: the damaged set for
		// "not above" (an unordered compare included).
		int const first = GetHealthPercentage() > RulesClass::Instance->ConditionYellow ? 0 : stages + 1;
		// The gate is drawn with the cell's light alone (no ExtraLight).
		int const light = static_cast<short>(MapClass::Instance.GetCellAt(origin)->Intensity_Normal); // +0x10A
		int const height = TacticalClass::AdjustForZ(GetZ()); // slot 116
		Seam::TechnoClass_DrawObject(this, gate, first + stage, location, bounds, 0, 0x100, zAdjust - height, 2, 1,
			light, static_cast<int>(tint), nullptr, 0, 0, 0, 0);
		return;
	}

	if (GetCurrentMission() == Mission::Unload) {
		if (roof) {
			if (type->RoofDeployingAnim != nullptr) { // +0x14FC
				shape = type->RoofDeployingAnim;
				zAdjust = -40;
			}
		} else if (type->DeployingAnim != nullptr) { // +0x14E4
			shape = type->DeployingAnim;
			zAdjust = -20;
		}
	}
	Mission const mission = GetCurrentMission();
	if (mission != Mission::Construction && mission != Mission::Selling) {
		zShapeX = type->ZShapePointMove.X + 198; // +0x1530
		zShapeY = type->ZShapePointMove.Y + 446;
	}
	int const cellsDown = type->GetFoundationHeight(false);
	int const cellsAcross = type->GetFoundationWidth();
	Point2D const span{cellsAcross * 256 - 256, cellsDown * 256 - 256};
	Point2D moved;
	// 0x887324, unchecked as in the original (the function reads nothing
	// of the view).
	TacticalClass::Instance->AdjustForZShapeMove(&moved, &span);
	zShapeX -= moved.X;
	zShapeY -= moved.Y;
	// The depth shape (BUILDNGZ.SHA) covers footprints up to seven cells
	// across.
	SHPStruct * const zShape = type->GetFoundationWidth() >= 8 ? nullptr : BuildingZShape;

	if (bounds->Height > 0) {
		// The shape number, held to the first half of the frames (the
		// second half are the shadows); GetShapeNumber is asked twice.
		int frame;
		if (GetShapeNumber() < shape->Frames / 2) {
			frame = GetShapeNumber();
		} else {
			frame = shape->Frames / 2;
		}
		int const light = static_cast<short>(MapClass::Instance.GetCellAt(origin)->Intensity_Normal)
			+ static_cast<short>(type->ExtraLight); // +0x10A; type +0x1548
		int const height = TacticalClass::AdjustForZ(GetZ()); // slot 116
		Seam::TechnoClass_DrawObject(this, shape, frame, location, bounds, 0, 0x100, zAdjust - height, 2, 1, light,
			static_cast<int>(tint), zShape, 0, zShapeX, zShapeY, 0);
	}

	if (type->BibShape != nullptr && BState != 0) { // +0x1518; +0x534
		int const light = static_cast<short>(MapClass::Instance.GetCellAt(origin)->Intensity_Normal)
			+ static_cast<short>(type->ExtraLight);
		int const height = TacticalClass::AdjustForZ(GetZ());
		int const frame = GetShapeNumber();
		Seam::TechnoClass_DrawObject(this, type->BibShape, frame, location, bounds, 0, 0x100, -1 - height, 0, 1, light,
			static_cast<int>(tint), nullptr, 0, 0, 0, 0);
	}

	if (GetCurrentMission() != Mission::Unload) {
		return;
	}
	// What shows under the open door: frame 1 when damaged.
	SHPStruct * const under = roof ? type->UnderRoofDoorAnim : type->UnderDoorAnim; // +0x1504, +0x14EC
	if (under == nullptr) {
		return;
	}
	int const frame = GetHealthPercentage() > RulesClass::Instance->ConditionYellow ? 0 : 1;
	int const light = static_cast<short>(MapClass::Instance.GetCellAt(origin)->Intensity_Normal)
		+ static_cast<short>(type->ExtraLight);
	int const height = TacticalClass::AdjustForZ(GetZ());
	Seam::TechnoClass_DrawObject(this, under, frame, location, bounds, 0, 0x100, -height, 0, 1, light,
		static_cast<int>(tint), nullptr, 0, 0, 0, 0);
}

// gamemd 0x455C20 BuildingClass::GetRenderDimensions(RectangleStruct *)
// (Ghidra's FUN_00455C20; slot 75 of BuildingClass's vtable.)
RectangleStruct * BuildingClass::GetRenderDimensions(RectangleStruct * result)
{
	CoordStruct temporary;
	CoordStruct const where = *GetRenderCoords(&temporary); // slot 43
	// 0x887324. The original reads the view unchecked; without one the
	// corner counts as (0, 0) and the position as the screen's corner, as
	// ObjectClass's slot 75 has it.
	TacticalClass * const view = TacticalClass::Instance;
	Point2D const corner = view != nullptr ? view->TacticalPos : Point2D{0, 0}; // +0xB0
	if (where.X == RenderCoordsDrawn.X && where.Y == RenderCoordsDrawn.Y && where.Z == RenderCoordsDrawn.Z
		&& corner.X == TacticalPosDrawn.X && corner.Y == TacticalPosDrawn.Y) {
		*result = RenderDimensionsDrawn;
		return result;
	}
	Point2D point{0, 0};
	if (view != nullptr) {
		view->CoordsToClient(&where, &point);
	}
	RectangleStruct picture;
	Type->GetImageBounds(&picture);
	picture.X += point.X;
	picture.Y += point.Y;
	RenderCoordsDrawn = where;      // +0x64C
	TacticalPosDrawn = corner;      // +0x658
	RenderDimensionsDrawn = picture; // +0x63C
	*result = picture;
	return result;
}

// gamemd 0x456580 BuildingClass::RadarTrackingStart()
// (Ghidra's FUN_00456580; slot 293 of BuildingClass's vtable.)
void BuildingClass::RadarTrackingStart()
{
	DynamicVectorClass<Point2D> const * const pixels = Seam::RadarClass_GetFoundationPixels(&RadarClass::Instance, Type);
	for (int i = 0; i < pixels->Count; ++i) {
		RadarClass::Instance.TrackObject(this, RadarPosition.X + pixels->Items[i].X, RadarPosition.Y + pixels->Items[i].Y); // +0x208, +0x20C
	}
	IsRadarTracked = true; // +0x423
}

// gamemd 0x4565E0 BuildingClass::RadarTrackingStop()
// (Ghidra's FUN_004565E0; slot 294 of BuildingClass's vtable.)
void BuildingClass::RadarTrackingStop()
{
	DynamicVectorClass<Point2D> const * const pixels = Seam::RadarClass_GetFoundationPixels(&RadarClass::Instance, Type);
	for (int i = 0; i < pixels->Count; ++i) {
		RadarClass::Instance.UntrackObject(this, RadarPosition.X + pixels->Items[i].X, RadarPosition.Y + pixels->Items[i].Y);
	}
	IsRadarTracked = false;
}
