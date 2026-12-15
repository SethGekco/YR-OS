// Render's range rings (wave 18g).
#include "tactical/tacticalclass.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "color/colorstruct.h"
#include "display/displayclass.h"
#include "game/gameoptionsclass.h"
#include "house/houseclass.h"
#include "library/delta4.h"
#include "library/gamma12.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "object/objectclass.h"
#include "runtime/fpu.h"
#include "runtime/math.h"
#include "shell/radialindicator.h"
#include "super/superweapontypeclass.h"
#include "types/objecttypeclass.h"

namespace PlacementPulse {

int Building = 0;
int BuildingStep = 1;
int Super = 0;
int SuperStep = 1;

} // namespace PlacementPulse

namespace {

// The whole distance in cells between the placement's centre cell and
// where `building` stands (slot 18, divided by 256 toward zero): each
// difference as 16 bits, the root (0x4CAC40) truncated (0x7C5F00) and
// kept as 16 bits.
int CellsAway(CellStruct const & centre, ObjectClass const * building)
{
	CoordStruct buffer;
	CoordStruct const * const coords = building->GetCoords(&buffer);
	short const x = static_cast<short>((coords->X + ((coords->X >> 31) & 0xFF)) >> 8);
	short const y = static_cast<short>((coords->Y + ((coords->Y >> 31) & 0xFF)) >> 8);
	double const dy = static_cast<short>(centre.Y - y);
	double const dx = static_cast<short>(centre.X - x);
	return static_cast<short>(FPU::Ftol(Math::sqrt(dx * dx + dy * dy)));
}

// Whether `building` is one of the player's others like `placed`: alive
// (+0x90), not it, of its type (+0x520).
bool Like(BuildingClass const * building, BuildingClass const * placed)
{
	return building != nullptr && building->IsAlive && building != placed && building->Type == placed->Type;
}

// A pulse moved one step (ten times `step`), the step turned at the ends.
void Advance(int & pulse, int & step)
{
	pulse += step * 10;
	if (pulse >= 100) {
		step = -1;
	} else if (pulse <= 0) {
		step = 1;
	}
}

} // namespace

// gamemd 0x6DBE20 TacticalClass::DrawRadialIndicators() const (?)
void TacticalClass::DrawRadialIndicators() const
{
	if constexpr (Library::Points) {
		// LIBRARY Delta4 ShowDesignatorRange= (Phobos 0.4).
		Library::Delta4::Draw_Designator_Ranges();
	}
	DynamicVectorClass<ObjectClass *> const & selected = ObjectClass::CurrentObjects; // 0xA8ECB8
	int const count = selected.Count;
	for (int i = 0; i < count; ++i) {
		ObjectClass * const object = selected.Items[i];
		if (object->GetType() != nullptr && object->GetType()->HasRadialIndicator) { // slot 34; +0x238
			object->DrawRadialIndicator(1); // slot 76
			if constexpr (Library::Points) {
				// LIBRARY Gamma12 radial indicators on units (Ares 3.0).
				Library::Gamma12::Draw_Unit_Radial(object);
			}
		}
	}

	if (!GameOptionsClass::Instance.UnitActionLines) { // 0xA8EB7E
		return;
	}
	DisplayClass & display = DisplayClass::Instance;
	ObjectClass * const current = display.CurrentBuilding; // +0x11A4
	if (current != nullptr && current->WhatAmI() == AbstractType::Building) {
		BuildingClass * const placed = static_cast<BuildingClass *>(current);
		if (placed->GetRadialIndicatorRange() <= 0) { // 0x4566B0
			return;
		}
		CellStruct const centre = display.CurrentFoundation_CenterCell; // +0x1174
		CoordStruct buffer;
		CoordStruct const at = *MapClass::Instance.GetCellAt(centre)->GetCellCoords(&buffer); // 0x480A30
		// gamemd 0x6DC410 TacticalClass::DrawRadialIndicators building black exit routine (?)
		static ColorStruct const black{0, 0, 0}; // 0xB0CE14
		int step = PlacementPulse::BuildingStep;
		Advance(PlacementPulse::Building, step);
		PlacementPulse::BuildingStep = step;
		ColorStruct color = placed->Owner->Color; // +0x21C, +0x56F9
		AdjustColor(color, PlacementPulse::Building, black); // 0x6612C0
		int const range = placed->GetRadialIndicatorRange();
		Game::DrawRadialIndicator(false, true, at, color, FPU::Chop_To_Float(range), false, true); // 0x456980

		// The player's buildings of that type at the nearest distance, if
		// it is at most twice the range, draw their own rings (the
		// distances whole cells, so ties draw together).
		HouseClass * const player = HouseClass::CurrentPlayer; // 0xA83D4C
		int const buildings = player->Buildings.Count; // +0x78
		int nearest = 0x7FFFFFFF;
		for (int i = 0; i < buildings; ++i) {
			BuildingClass * const other = player->Buildings.Items[i]; // +0x6C
			if (Like(other, placed)) {
				int const away = CellsAway(centre, other);
				if (away <= range * 2 && away < nearest) {
					nearest = away;
				}
			}
		}
		for (int i = 0; i < buildings; ++i) {
			BuildingClass * const other = player->Buildings.Items[i];
			if (Like(other, placed) && CellsAway(centre, other) == nearest) {
				other->DrawRadialIndicator(0);
			}
		}
		return;
	}

	if (display.CurrentSWTypeIndex == -1) { // +0x11B8
		return;
	}
	SuperWeaponTypeClass const * const super = SuperWeaponTypeClass::ArrayItems[display.CurrentSWTypeIndex]; // 0xA8E334
	float const range = super->Range; // +0xF8
	if (!(range > 0.0f)) { // 0x7E1748
		return;
	}
	CoordStruct buffer;
	CoordStruct const * const cellCoords
		= MapClass::Instance.GetCellAt(display.CurrentFoundation_CenterCell)->GetCellCoords(&buffer);
	CoordStruct const at{cellCoords->X - 126, cellCoords->Y - 126, cellCoords->Z};
	// gamemd 0x6DC400 TacticalClass::DrawRadialIndicators super black exit routine (?)
	static ColorStruct const black{0, 0, 0}; // 0xB0CD70
	int step = PlacementPulse::SuperStep;
	int pulse = PlacementPulse::Super + step * 10;
	PlacementPulse::Super = pulse;
	if (pulse >= 100) {
		step = -1;
		PlacementPulse::SuperStep = step;
	} else if (pulse <= 0) {
		step = 1;
		PlacementPulse::SuperStep = step;
	}
	ColorStruct const own = HouseClass::ArrayItems[HouseClass::CurrentPlayer->ArrayIndex]->Color; // 0xA8022C; +0x30
	int const lines = super->LineMultiplier; // +0xFC
	if (lines <= 0) {
		ColorStruct color = own;
		AdjustColor(color, pulse, black);
		Game::DrawRadialIndicator(false, true, at, color, range, false, true);
		return;
	}
	// Never true (both are above 0); kept.
	if (FPU::Chop_Multiply(lines, range) < 0.0) {
		return;
	}
	// Rings from the centre out by 1 / LineMultiplier cells while within
	// LineMultiplier * Range of them, each a pulse step further on; these
	// steps are not kept.
	int ring = 0;
	float done = 0.0f;
	do {
		ColorStruct color = own;
		Advance(pulse, step);
		AdjustColor(color, pulse, black);
		Game::DrawRadialIndicator(false, true, at, color, FPU::Chop_To_Float(FPU::Chop_Divide(done, lines)), false,
			false);
		++ring;
		done = FPU::Chop_To_Float(ring);
	} while (done <= FPU::Chop_Multiply(lines, range));
}
