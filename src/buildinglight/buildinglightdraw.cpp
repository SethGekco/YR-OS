// BuildingLightClass's drawing (wave 19a, foundation pass).

#include "buildinglight/buildinglightclass.h"

#include "building/buildingclass.h"
#include "drawing/clip.h"
#include "graphics/matrix3dmath.h"
#include "graphics/surface.h"
#include "library/gamma1.h"
#include "library/gamma8.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "rules/rulesclass.h"
#include "runtime/fixes.h"
#include "runtime/fpu.h"
#include "runtime/math.h"
#include "scenario/scenarioclass.h"
#include "spotlight/spotlightclass.h"
#include "tactical/tacticalclass.h"

// gamemd 0x435BE0 BuildingLightClass::DrawIt(Point2D const *, RectangleStruct const *) const
void BuildingLightClass::DrawIt(Point2D const * /*location*/, RectangleStruct const * /*bounds*/) const
{
	if (BehaviourMode == SpotlightBehaviour::None || OwnerObject == nullptr) { // +0xDC, +0xE4
		return;
	}
	if constexpr (Library::Points) {
		// LIBRARY Gamma8 (Ares 0.C): no light while the owner is cloaked,
		// deactivated, being warped out or burrowed.
		if (Library::Gamma8::Spotlight_Hidden(OwnerObject)) {
			return;
		}
	}
	bool unit = false;
	if constexpr (Library::Points) {
		// LIBRARY Gamma1 (Ares 0.1): a vehicle's, an infantryman's or an
		// aircraft's light, while it is on the map.
		unit = Library::Gamma1::Draws_Spotlight(OwnerObject);
	}
	if (!unit) {
		if (OwnerObject->WhatAmI() != AbstractType::Building) { // slot 11
			return;
		}
		BuildingClass const * const building = static_cast<BuildingClass const *>(OwnerObject);
		if (!building->IsAlive || !building->IsPowerOnline() || building->IsFogged) { // +0x90; slot 212; +0x6E7
			return;
		}
	}
	if ((ScenarioClass::Instance->SpecialFlags & static_cast<unsigned>(ScenarioFlag::FogOfWar)) != 0) { // 0xA8B230
		CoordStruct const here = Location; // +0x9C
		if (MapClass::Instance.IsLocationFogged(here)) { // 0x87F7E8, 0x5865E0
			return;
		}
	}

	// The circle on the ground. (The original stores to a null spotlight
	// when operator new fails; new does not answer null here.)
	SpotlightClass * const spot = new SpotlightClass(Location, 0x10); // 0x7C8E17 (0x18 bytes), 0x5FF250
	if constexpr (Library::Points) {
		// LIBRARY Gamma1 (Ares 0.1): Spotlight.DisableRed/Green/Blue/Color.
		spot->DisableFlags = Library::Gamma1::Spotlight_Flags(OwnerObject);
	}
	CoordStruct ownerBuffer;
	CoordStruct const * home = OwnerObject->GetCoords(&ownerBuffer); // slot 18
	CoordStruct lightBuffer;
	CoordStruct const * here = GetCoords(&lightBuffer);
	CoordStruct apart = *here - *home; // 0x437160
	double const x = static_cast<double>(apart.X);
	double const y = static_cast<double>(apart.Y);
	double const z = static_cast<double>(apart.Z);
	double sum = FPU::Chop_Add(FPU::Chop_Multiply(x, x), FPU::Chop_Multiply(y, y));
	sum = FPU::Chop_Add(sum, FPU::Chop_Multiply(z, z));
	int const reach = FPU::Ftol(Math::sqrt(sum)); // 0x4CAC40, 0x7C5F00
	home = OwnerObject->GetCoords(&ownerBuffer);
	here = GetCoords(&lightBuffer);
	apart = *here - *home;
	int const strayed = Math::Length(apart); // 0x41C380
	RulesClass const & rules = *RulesClass::Instance; // 0x8871E0
	int const inner = rules.SpotlightLocationRadius;  // +0x78C
	// GetStrayStep in line, on the second distance.
	int step = 0;
	if (strayed >= inner) {
		int const tenth = (rules.SpotlightMovementRadius - inner) / 10; // +0x788
		bool divide = true;
		if constexpr (Fixes::Enabled) {
			// FIX SpotlightDrawStrayStepZero: the executable divides by a
			// step of zero (radii fewer than ten leptons apart: idiv, a
			// division fault); this takes a stray step of 0 then.
			divide = tenth != 0;
		}
		if (divide) {
			step = (strayed - inner) / tenth;
		}
	}
	if constexpr (Library::Points) {
		if (unit) {
			step = 0; // LIBRARY Gamma1: a unit's light does not stray
		}
	}
	if (reach > inner && BehaviourMode == SpotlightBehaviour::Follow) {
		int radius = step + 0x50;
		if (radius <= 0) {
			radius = 0;
		}
		if (radius >= 0x59) {
			radius = 0x59;
		}
		spot->MovementRadius = radius; // +0x0C
	} else {
		spot->MovementRadius = 0x50;
	}
	spot->Draw(); // 0x5FF850
	delete spot;  // 0x5FF2D0, 0x7C8B3D

	// The beam.
	CoordStruct const light = Location; // +0x9C
	CoordStruct const owner = *OwnerObject->GetCoords(&ownerBuffer);
	here = GetCoords(&lightBuffer);
	Vector3D<int> const gap(here->X - owner.X, here->Y - owner.Y, here->Z - owner.Z); // 0x41C230
	int const length = Math::Length(gap);
	int stray = GetStrayStep(); // 0x436E80
	if constexpr (Library::Points) {
		if (unit) {
			stray = 0; // LIBRARY Gamma1: as above
		}
	}
	int const width = FPU::Ftol(FPU::Chop_Multiply(static_cast<double>(stray), 5.973333333333333)) // 0x7E3A98
		+ RulesClass::Instance->SpotlightRadius; // +0x7A8
	if (length < width) {
		return;
	}
	double const angle = Math::asin(FPU::Chop_Divide(static_cast<double>(width), static_cast<double>(length))); // 0x4CAD80

	// The light's Location less the owner's coordinates, as floats, turned
	// about Z by the angle, then by its negative.
	Vector3D<float> const offset(FPU::Chop_To_Float(static_cast<double>(light.X - owner.X)),
		FPU::Chop_To_Float(static_cast<double>(light.Y - owner.Y)),
		FPU::Chop_To_Float(static_cast<double>(light.Z - owner.Z)));
	Matrix3D matrix;
	Matrix3D_MakeIdentity(&matrix);                         // 0x5AE860
	Matrix3D_RotateZ(&matrix, FPU::Chop_To_Float(angle));   // 0x5AF1A0
	Vector3D<float> turned;
	Matrix3D_MatrixApply(&turned, &matrix, &offset);        // 0x5AFB80
	// The first end: the owner's int coordinates plus the floats; the
	// second's base is those coordinates stored as floats (fsts) and
	// loaded again.
	CoordStruct const first(FPU::Ftol(FPU::Chop_Add(static_cast<double>(owner.X), static_cast<double>(turned.X))),
		FPU::Ftol(FPU::Chop_Add(static_cast<double>(owner.Y), static_cast<double>(turned.Y))),
		FPU::Ftol(FPU::Chop_Add(static_cast<double>(owner.Z), static_cast<double>(turned.Z))));
	float const baseX = FPU::Chop_To_Float(static_cast<double>(owner.X));
	float const baseY = FPU::Chop_To_Float(static_cast<double>(owner.Y));
	float const baseZ = FPU::Chop_To_Float(static_cast<double>(owner.Z));
	Matrix3D_MakeIdentity(&matrix);
	Matrix3D_RotateZ(&matrix, FPU::Chop_To_Float(-angle));
	Matrix3D_MatrixApply(&turned, &matrix, &offset);
	CoordStruct const second(FPU::Ftol(FPU::Chop_Add(static_cast<double>(baseX), static_cast<double>(turned.X))),
		FPU::Ftol(FPU::Chop_Add(static_cast<double>(baseY), static_cast<double>(turned.Y))),
		FPU::Ftol(FPU::Chop_Add(static_cast<double>(baseZ), static_cast<double>(turned.Z))));

	// On the screen (the answers are not tested), moved by the view's
	// corner.
	TacticalClass const * const tactical = TacticalClass::Instance; // 0x887324
	Point2D firstEnd;
	tactical->CoordsToClient(&first, &firstEnd); // 0x6D2140
	Point2D secondEnd;
	tactical->CoordsToClient(&second, &secondEnd);
	int height = 0x1AE;
	if constexpr (Library::Points) {
		// LIBRARY Gamma1 (Ares 0.1): Spotlight.StartHeight.
		height = Library::Gamma1::Spotlight_Height(OwnerObject, height);
	}
	CoordStruct const source(owner.X, owner.Y, owner.Z + height);
	Point2D start;
	tactical->CoordsToClient(&source, &start);
	RectangleStruct const & view = DSurface::ViewBounds; // 0x886FA0
	firstEnd = Point2D(firstEnd.X + view.X, firstEnd.Y + view.Y);
	secondEnd = Point2D(secondEnd.X + view.X, secondEnd.Y + view.Y);
	start = Point2D(start.X + view.X, start.Y + view.Y);
	Point2D secondStart = start;
	unsigned const startZ = static_cast<unsigned>(-TacticalClass::AdjustForZ(owner.Z + (height - 0x1E))); // 0x6D20E0
	unsigned const endZ = static_cast<unsigned>(-TacticalClass::AdjustForZ(Location.Z + 0xFA));
	unsigned const brightening = static_cast<unsigned>(0x4B - step * 6);
	Surface * const surface = DSurface::Temp; // 0x887314
	bool surfaced = true;
	if constexpr (Fixes::Enabled) {
		// FIX SpotlightDrawNoTempSurface: the executable calls GetRect and
		// DrawMultiplyingLine_AZ (slots 30, 14) through a null
		// DSurface::Temp (a fault); this draws no beam then.
		surfaced = surface != nullptr;
	}
	if (Line_In_Bounds(&start, &firstEnd, &DSurface::ViewBounds) && surfaced) { // 0x7BC2B0
		RectangleStruct whole;
		surface->DrawMultiplyingLine_AZ(surface->GetRect(&whole), &start, &firstEnd, brightening, startZ, endZ,
			false); // slots 30, 14
	}
	if (Line_In_Bounds(&secondStart, &secondEnd, &DSurface::ViewBounds) && surfaced) { // FIX SpotlightDrawNoTempSurface (as above)
		RectangleStruct whole;
		surface->DrawMultiplyingLine_AZ(surface->GetRect(&whole), &secondStart, &secondEnd, brightening, startZ,
			endZ, false);
	}
}
