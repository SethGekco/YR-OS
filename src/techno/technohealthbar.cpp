#include "techno/technoclass.h"

#include "library/delta1.h"
#include "library/delta2.h"
#include "library/delta3.h"
#include "library/delta4.h"
#include "library/delta6.h"
#include "library/gamma10.h"
#include "library/gamma5.h"
#include "library/library.h"
#include "runtime/fixes.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "capture/capturemanagerclass.h"
#include "drawing/drawing.h"
#include "drawing/shapedraw.h"
#include "drawing/textprint.h"
#include "game/globals.h"
#include "graphics/pipshapes.h"
#include "graphics/surface.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "infantry/infantryclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "rules/rulesclass.h"
#include "runtime/fpu.h"
#include "spawn/spawnmanagerclass.h"
#include "tactical/tacticalclass.h"
#include "types/technotypeclass.h"
#include "ui/shapebuttonclass.h"

#include <vector>

namespace {

// One pip of PIPS.SHP (or the bracket of PIPBRD.SHP) the way the health
// bar draws it: no remap, depth or tint, full brightness.
void DrawPip(SHPStruct * shape, int frame, Point2D const & where, RectangleStruct const * bounds, unsigned flags)
{
	CC_Draw_Shape(DSurface::Temp, ShapeButtonClass::PalettePal, shape, frame, &where, bounds, flags, nullptr, 0, 0,
		1000, 0, nullptr, 0, 0, 0); // 0x4AED70; 0x887314, 0x87F6C4
}

// The pip count for a health fraction of `most` pips: the product rounded
// toward zero (fimul, then the truncating conversion), at least 1, at most
// `most` (which wins when it is below 1).
int FilledPips(double health, int most)
{
	int filled = FPU::Ftol(FPU::Chop_Multiply(health, static_cast<double>(most))); // 0x7C5F00
	if (filled <= 1) {
		filled = 1;
	}
	if (filled >= most) {
		filled = most;
	}
	return filled;
}

// Whether the player sees this techno's pip-scale pips: its owner is
// allied with the player, or the player's house type has its bit in
// DisplayProductionTo. The player's house type is read unchecked, as in
// the original.
bool ShownToPlayer(TechnoClass const & techno)
{
	HouseClass * const player = HouseClass::CurrentPlayer; // 0xA83D4C
	if (techno.Owner->IsAlliedWith(player)) { // +0x21C; 0x4F9A50
		return true;
	}
	if constexpr (Fixes::Enabled) {
		// FIX HealthBarNoPlayer: the executable reads the house type of a
		// null player (a fault); this shows nothing then.
		if (player == nullptr) {
			return false;
		}
	}
	unsigned const bit = 1u << (player->Type->ArrayIndex & 31); // +0x34; +0xB8 (shl takes the low five bits)
	return (techno.DisplayProductionTo & bit) != 0; // +0x210
}

} // namespace

// gamemd 0x6F64A0 TechnoClass::DrawHealthBar(Point2D *, RectangleStruct *, bool) const
void TechnoClass::DrawHealthBar(Point2D const * location, RectangleStruct const * bounds, bool infoPanel) const
{
	(void)infoPanel; // not read
	if constexpr (Library::Points) {
		// LIBRARY Delta1 HealthBar.Hide= (Phobos 0.1).
		if (Library::Delta1::Health_Bar_Hidden(this)) {
			return;
		}
	}
	if (WhatAmI() == AbstractType::Building) {
		GetHeight(); // slot 114; the answer is not used
		CoordStruct extent{};
		GetTechnoType()->Dimension2(&extent); // slot 33; type slot 31
		// Vector3D(int, int, int) (0x41C230) over the halves, each divided
		// rounding toward zero.
		CoordStruct const half{extent.X / 2, extent.Y / 2, extent.Z / 2};
		int const farX = extent.X - half.X;
		int const farY = extent.Y - half.Y;
		TacticalClass const * const tactical = TacticalClass::Instance; // 0x887324
		Point2D top{};
		CoordStruct corner{-farX, farY, extent.Z};
		tactical->CoordsToScreen(&top, &corner); // 0x6D1F10
		Point2D side{};
		corner.Y = -farY;
		tactical->CoordsToScreen(&side, &corner);
		Point2D ground{};
		corner.Y = farY;
		corner.Z = 0;
		tactical->CoordsToScreen(&ground, &corner);

		int const bars = (top.Y - side.Y) / 2;
		int const filled = FilledPips(GetHealthPercentage(), bars); // 0x5F5C60
		int frame = 1;
		if (IsYellowHP()) { // 0x5F5D20
			frame = 2;
		} else if (IsRedHP()) { // 0x5F5CD0
			frame = 4;
		}
		int const startX = location->X + top.X + 3 + bars * 4;
		int const startY = location->Y + top.Y + 2 + (2 - bars * 2);
		// LIBRARY Delta6 HealthBar.HidePips= and HealthBar.Permanent=
		// (Phobos 0.5): the health pips left out.
		if (!(Library::Points && Library::Delta6::Bar_Pips_Hidden(this))) {
			for (int i = 0; i < filled; ++i) {
				DrawPip(FileSystem::PIPS_SHP, frame, Point2D{startX - i * 4, startY + i * 2}, bounds, 0x600); // 0xAC147C
			}
			for (int i = filled; i < bars; ++i) {
				DrawPip(FileSystem::PIPS_SHP, 0, Point2D{startX - i * 4, startY + i * 2}, bounds, 0x600);
			}
		}
		if constexpr (Library::Points) {
			// LIBRARY Delta2 shields (Phobos 0.2): the shield's line over it.
			if (!Library::Delta6::Bar_Health_Off(this)) {
				Library::Delta2::Draw_Building_Shield(this, Point2D{startX, startY}, bars, bounds);
			}
		}

		bool shown = ShownToPlayer(*this);
		// The building cast is written out again (a null `this` tested,
		// the type asked twice).
		if (WhatAmI() == AbstractType::Building
			&& static_cast<BuildingClass const *>(this)->Type->CanBeOccupied) { // +0x520; +0x157B
			shown = true;
		}
		// LIBRARY Delta6 HealthBar.Permanent.PipScale= (Phobos 0.5).
		if ((GetTechnoType()->PipsDrawForAll || shown) && !(Library::Points && Library::Delta6::Bar_Scale_Off(this))) { // +0x3D8
			Point2D const pips{location->X + ground.X, location->Y + ground.Y};
			DrawPipScalePips(&pips, location, bounds); // slot 276
		}
		if constexpr (Library::Points) {
			// LIBRARY Delta4 digital display (Phobos 0.4).
			if (!Library::Delta6::Bar_Health_Off(this)) {
				Library::Delta4::Draw_Digits(this, location, bounds);
			}
		}
		return;
	}

	bool const infantry = WhatAmI() == AbstractType::Infantry;
	int offsetX = 0;
	int offsetY = 0;
	int most = 0;
	if (infantry) {
		if (IsSelected) { // +0x83
			int const delta = GetTechnoType()->PixelSelectionBracketDelta; // +0x3E0
			DrawPip(FileSystem::PIPBRD_SHP, 1, Point2D{location->X + 11, location->Y + delta - 25}, bounds, 0xE00); // 0xAC1478
		}
		offsetX = -5;
		offsetY = GetTechnoType()->PixelSelectionBracketDelta - 24;
		most = 8;
	} else {
		if (IsSelected) {
			int const delta = GetTechnoType()->PixelSelectionBracketDelta;
			DrawPip(FileSystem::PIPBRD_SHP, 0, Point2D{location->X + 1, location->Y + delta - 26}, bounds, 0xE00);
		}
		offsetX = -15;
		offsetY = GetTechnoType()->PixelSelectionBracketDelta - 25;
		most = 17;
	}
	int const filled = FilledPips(GetHealthPercentage(), most);
	// Each compare asks for the health afresh; at or below a condition
	// (an unordered compare included) takes its frame.
	int frame = 16;
	if (!(GetHealthPercentage() > RulesClass::Instance->ConditionYellow)) { // +0x1700
		frame = 17;
	}
	if (!(GetHealthPercentage() > RulesClass::Instance->ConditionRed)) { // +0x1708
		frame = 18;
	}
	// LIBRARY Delta6 HealthBar.HidePips= and HealthBar.Permanent=
	// (Phobos 0.5): the health pips left out.
	if (!(Library::Points && Library::Delta6::Bar_Pips_Hidden(this))) {
		for (int i = 0; i < filled; ++i) {
			DrawPip(FileSystem::PIPS_SHP, frame, Point2D{location->X + offsetX + i * 2, location->Y + offsetY}, bounds, 0x600);
		}
	}
	if constexpr (Library::Points) {
		// LIBRARY Delta2 shields (Phobos 0.2): the shield's bar over it.
		if (!Library::Delta6::Bar_Health_Off(this)) {
			Library::Delta2::Draw_Shield(this, location, bounds, offsetY);
		}
	}
	// LIBRARY Delta6 HealthBar.Permanent.PipScale= (Phobos 0.5).
	if (ShownToPlayer(*this) && !(Library::Points && Library::Delta6::Bar_Scale_Off(this))) {
		Point2D const pips{location->X - 10, location->Y + 10};
		DrawPipScalePips(&pips, location, bounds); // slot 276
	}
	if constexpr (Library::Points) {
		// LIBRARY Delta4 digital display (Phobos 0.4).
		if (!Library::Delta6::Bar_Health_Off(this)) {
			Library::Delta4::Draw_Digits(this, location, bounds);
		}
	}
}

namespace {

// The pips are drawn as the health bar's (DSurface::Temp, PALETTE_PAL,
// flag 0x600 unless given, full brightness).
void DrawScalePip(SHPStruct * shape, int frame, Point2D const & where, RectangleStruct const * bounds,
	unsigned flags = 0x600)
{
	CC_Draw_Shape(DSurface::Temp, ShapeButtonClass::PalettePal, shape, frame, &where, bounds, flags, nullptr, 0, 0,
		1000, 0, nullptr, 0, 0, 0); // 0x4AED70; 0x887314, 0x87F6C4
}

// One passenger's pips in the cargo row from `index` down: an infantry or
// a vehicle fills Size - 1 places with frame 3 below its own pip.
// The row is written without bounds: a passenger list larger than the
// type's pips writes before the block (see FIX CargoPipRowBound in
// DrawPipScalePips).
void FillCargoPip(std::vector<int> & row, int & index, int pip, double size)
{
	int const extra = FPU::Ftol(FPU::Chop_Subtract(size, 1.0)); // 0x7E1718; 0x7C5F00
	auto put = [&](int at, int value) {
		if constexpr (Fixes::Enabled) {
			if (at < 0 || at >= static_cast<int>(row.size())) {
				return; // FIX CargoPipRowBound
			}
		}
		row.data()[at] = value; // unchecked
	};
	for (int i = 0; i < extra; ++i) {
		put(index, 3);
		--index;
	}
	put(index, pip);
}

} // namespace

// gamemd 0x709A90 TechnoClass::DrawPipScalePips(Point2D *, Point2D *, RectangleStruct *) const
void TechnoClass::DrawPipScalePips(Point2D const * location, Point2D const * original, RectangleStruct const * bounds) const
{
	// A building's pips run from (X + 6, Y - 1) four right and two down
	// each; anything else's from (X - 5, Y) four right in a row, in
	// PIPS2.SHP; an infantry's start 11 further right. The type is asked
	// three times (slot 34) and not used.
	int stepX = 4;
	int stepY = 2;
	int x = location->X + 6;
	int y = location->Y - 1;
	GetType();
	SHPStruct * shape = FileSystem::PIPS_SHP; // 0xAC147C
	GetType();
	SHPStruct * const healShape = FileSystem::PIPS_SHP;
	GetType();
	SHPStruct * const ammoShape = FileSystem::PIPS2_SHP; // 0xAC1480
	bool const isBuilding = WhatAmI() == AbstractType::Building; // slot 11
	if (!isBuilding) {
		y = location->Y;
		x = location->X - 5;
		stepY = 0;
		stepX = 4;
		shape = ammoShape;
	}
	if (WhatAmI() == AbstractType::Infantry) {
		x += 11;
	}
	if constexpr (Library::Points) {
		// LIBRARY Delta4 Pips.Generic.(Buildings.)Size= (Phobos 0.4).
		Library::Delta4::Pip_Size(this, &stepX, &stepY);
	}
	if (isBuilding && GetTechnoType()->PipScale == 2) { // slot 33; +0x3D4 (Tiberium)
		if constexpr (Library::Points) {
			// LIBRARY Gamma5 PipScale=Tiberium (Ares 0.5): a storage
			// building's load, drawn below as a vehicle's.
			if (!Library::Gamma5::Tiberium_Pips(this)) {
				return;
			}
		} else {
			return;
		}
	}

	// The spawns: docked ones frame 1, the others frame 0.
	int const spawns = GetTechnoType()->SpawnsNumber; // +0xD5C
	// LIBRARY Delta4 ShowSpawnsPips=, SpawnsPip*= (Phobos 0.4).
	if (spawns > 0 && !(Library::Points && Library::Delta4::Draw_Spawn_Pips(this, Point2D{x, y}, bounds))) {
		// The original asks the manager (+0x2D0) unchecked; none counts
		// as none docked here.
		int const docked = SpawnManager != nullptr ? SpawnManager->CountDockedSpawns() : 0; // 0x6B7D50
		for (int i = 0; i < spawns; ++i) {
			DrawScalePip(shape, i < docked ? 1 : 0, Point2D{x + i * stepX, y + i * stepY}, bounds);
		}
	}

	// A building's occupants: the occupant's OccupyPip, frame 6 for an
	// empty place.
	if (isBuilding) {
		BuildingClass const * const building = static_cast<BuildingClass const *>(this);
		int const places = building->Type->MaxNumberOccupants; // +0x520, +0x1580
		int const occupants = GetOccupantCount(); // slot 258
		if (building->Type->ShowOccupantPips && places > 0) { // +0x1584
			for (int i = 0; i < places; ++i) {
				int frame = 6;
				if (i < occupants && building->Occupants.Items[i] != nullptr) { // +0x688
					frame = building->Occupants.Items[i]->Type->OccupyPip; // +0x6C0, +0xE00
				}
				DrawScalePip(shape, frame, Point2D{x + i * stepX, y + i * stepY}, bounds);
			}
		}
	}

	// LIBRARY Gamma10 (Ares 0.E): a tunnel entrance's places are the
	// tunnel's.
	if ((Library::Points ? Library::Gamma10::Cargo_Places(this, GetTechnoType()->Passengers)
			: GetTechnoType()->Passengers) > 0) { // +0x5E0
		// The cargo row: one place per pip (type slot 29), 0 each.
		int const places = GetType()->GetPipMax();
		GetTechnoType();
		std::vector<int> row(places > 0 ? static_cast<std::size_t>(places) : 0, 0); // 0x7C8E17
		int const count = Passengers.NumPassengers; // +0x114
		int index = Passengers.GetTotalSize() - 1; // 0x473460
		BuildingClass const * const absorber = isBuilding && WhatAmI() == AbstractType::Building
			? static_cast<BuildingClass const *>(this) : nullptr;
		if (absorber != nullptr && absorber->IsAbsorbAllowed()) { // 0x4598A0
			// From the first place on: an infantry's Pip, 4 for a
			// vehicle, 1 for anything else (bounded here as above).
			FootClass const * passenger = Passengers.GetFirstPassenger(); // 0x473450
			for (int i = 0; i < count && passenger != nullptr; ++i) {
				int pip = 1;
				if (passenger->WhatAmI() == AbstractType::Infantry) {
					pip = static_cast<InfantryClass const *>(passenger)->Type->Pip; // +0x6C0, +0xDFC
				} else if (passenger->WhatAmI() == AbstractType::Unit) {
					pip = 4;
				}
				if (i < places) {
					row[static_cast<std::size_t>(i)] = pip;
				}
				passenger = static_cast<FootClass const *>(passenger->NextObject); // +0x30
			}
		} else {
			if (index >= places) {
				// More cargo than places: nothing more is drawn.
				return; // the row freed (0x7C8B3D)
			}
			// From the last occupied place back: an infantry's Pip below
			// its extra places, 5 for a vehicle, 1 for anything else.
			// FIX CargoPipRowBound: the executable writes the cargo row
			// without bounds (a passenger list larger than the type's pips
			// writes before the block); this writes no place outside the row.
			FootClass const * passenger = Passengers.GetFirstPassenger();
			for (int i = 0; i < count && passenger != nullptr; ++i) {
				if (passenger->WhatAmI() == AbstractType::Infantry) {
					double const size = passenger->GetTechnoType()->Size; // slot 33; +0x380
					FillCargoPip(row, index, static_cast<InfantryClass const *>(passenger)->Type->Pip, size);
				} else if (passenger->WhatAmI() == AbstractType::Unit) {
					FillCargoPip(row, index, 5, passenger->GetTechnoType()->Size);
				} else if constexpr (Fixes::Enabled) {
					if (index >= 0 && index < places) {
						row[static_cast<std::size_t>(index)] = 1; // FIX CargoPipRowBound
					}
				} else {
					row.data()[index] = 1; // unchecked
				}
				passenger = static_cast<FootClass const *>(passenger->NextObject);
				--index;
			}
		}
		if constexpr (Library::Points) {
			// LIBRARY Gamma10 (Ares 0.E): a tunnel entrance shows its
			// network's occupants.
			Library::Gamma10::Tunnel_Pips(this, row.data(), places);
		}
		// A Gunner type's first place is drawn at the start, the rest two
		// steps further on.
		int first = 0;
		int offsetX = 0;
		int offsetY = 0;
		if (GetTechnoType()->Gunner) { // +0x805
			DrawScalePip(shape, row.empty() ? 0 : row[0], Point2D{x, y}, bounds);
			first = 1;
			offsetX = stepX * 2;
			offsetY = stepY * 2;
		}
		for (int i = first; i < places; ++i) {
			DrawScalePip(shape, row[static_cast<std::size_t>(i)],
				Point2D{x + offsetX + i * stepX, y + offsetY + i * stepY}, bounds);
		}
	} else {
		int const filled = GetPipFillLevel(); // slot 174
		int const pips = GetTechnoType()->GetPipMax(); // type slot 29
		if (GetTechnoType()->PipScale == 5) { // MindControl
			int i = 0;
			for (; i < pips; ++i) {
				DrawScalePip(shape, i < filled ? 1 : 0, Point2D{x + i * stepX, y + i * stepY}, bounds);
			}
			// One more for an overloading capture manager: frame 3 in its
			// warning phase, 4 otherwise.
			bool warning = false;
			if (CaptureManager != nullptr && CaptureManager->IsOverloading(&warning)) { // +0x2BC; 0x4726C0
				DrawScalePip(shape, warning ? 3 : 4, Point2D{x + i * stepX, y + i * stepY}, bounds);
			}
		}
		// LIBRARY Delta4 Pips.Tiberiums.*= (Phobos 0.4).
		if (GetTechnoType()->PipScale == 2 // Tiberium
			&& !(Library::Points && Library::Delta4::Draw_Tiberium_Pips(this, Point2D{x, y}, Point2D{stepX, stepY}, pips, bounds))) {
			// The gems' share and the other three's, each of the pips
			// rounded (0.5 added, then truncated); gems first (frame 5),
			// then the rest (frame 2), then empty (0).
			float const riparius = Tiberium.GetAmount(0); // +0x33C; 0x6C9680
			float const vinifera = Tiberium.GetAmount(2);
			float const aboreus = Tiberium.GetAmount(3);
			float const cruentus = Tiberium.GetAmount(1);
			double const most = static_cast<double>(pips);
			double const others = FPU::Chop_Add(FPU::Chop_Add(aboreus, vinifera), riparius);
			double const storage = static_cast<double>(GetTechnoType()->Storage); // +0x800
			int otherPips = FPU::Ftol(FPU::Chop_Add(FPU::Chop_Multiply(FPU::Chop_Divide(others, storage), most), 0.5)); // 0x7E1738
			double const gems = cruentus;
			double const storage2 = static_cast<double>(GetTechnoType()->Storage);
			int gemPips = FPU::Ftol(FPU::Chop_Add(FPU::Chop_Multiply(FPU::Chop_Divide(gems, storage2), most), 0.5));
			for (int i = 0; i < pips; ++i) {
				int frame = 0;
				if (gemPips > 0) {
					--gemPips;
					frame = 5;
				} else if (otherPips > 0) {
					--otherPips;
					frame = 2;
				}
				DrawScalePip(shape, frame, Point2D{x + i * stepX, y + i * stepY}, bounds);
			}
		} else if (GetTechnoType()->PipScale == 1 // Ammo; LIBRARY Delta4 AmmoPip*= (Phobos 0.4)
			&& !(Library::Points && Library::Delta4::Draw_Ammo_Pips(this, Point2D{x, y}, filled, pips, bounds))) {
			// PIPS2.SHP 3 higher: without PipWrap one frame 13 per
			// filled pip; with it PipWrap pips whose frame (15 plus the
			// highest full row, 14 for none) shows how many rows of
			// ammo are left.
			int const wrap = GetTechnoType()->PipWrap; // +0x3E4
			if (wrap == 0) {
				int left = filled;
				for (int i = 0; i < pips; ++i) {
					if (left > 0) {
						--left;
						DrawScalePip(ammoShape, 13, Point2D{x + i * stepX, y - 3 + i * stepY}, bounds);
					}
				}
			} else {
				int const rows = pips / wrap; // idiv before the sign test
				if (wrap > 0) {
					for (int i = 0; i < wrap; ++i) {
						int frame = 14;
						for (int row = rows - 1; row >= 0; --row) {
							if (row * wrap + i < Ammo) { // +0x2FC
								frame = row + 15;
								break;
							}
						}
						DrawScalePip(ammoShape, frame, Point2D{x + i * stepX, y - 3 + i * stepY}, bounds);
					}
				}
			}
		}
	}

	// The self-heal sign: an infantry or Organic unit of an owner that
	// heals infantry (frame 13), any other unit of one that heals units
	// (frame 20); it flashes (flag 0x601) during the first 6 frames of the
	// heal period while the object is hurt.
	bool show = false;
	bool flash = false;
	int frame = 13;
	if ((WhatAmI() == AbstractType::Infantry
			|| (WhatAmI() == AbstractType::Unit && GetTechnoType()->Organic)) // +0xD97
		&& Owner->HasInfantrySelfHeal()) { // +0x21C; 0x50D9C0
		show = true;
		if (Unsorted::CurrentFrame % RulesClass::Instance->SelfHealInfantryFrames <= 5 // 0xA8ED84; +0x30
			&& Health < GetTechnoType()->Strength) { // +0x6C; +0xA0
			flash = true;
		}
		frame = 13;
	}
	if (WhatAmI() == AbstractType::Unit && !GetTechnoType()->Organic && Owner->HasUnitsSelfHeal()) { // 0x50D9D0
		show = true;
		if (Unsorted::CurrentFrame % RulesClass::Instance->SelfHealUnitFrames <= 5 // +0x38
			&& Health < GetTechnoType()->Strength) {
			flash = true;
		}
		frame = 20;
	}
	int healX = 0;
	int healY = 0;
	if (WhatAmI() == AbstractType::Unit) {
		healX = 38;
		healY = -32;
	} else if (WhatAmI() == AbstractType::Infantry) {
		healX = 19;
		healY = -35;
	}
	if constexpr (Library::Points) {
		// LIBRARY Delta3 (Phobos 0.3): SelfHealGainType= and
		// Pips.SelfHeal.*= decide the sign, its frame and its place.
		Library::Delta3::Heal_Pip(this, &show, &flash, &frame, &healX, &healY);
		// LIBRARY Delta3 (Phobos 0.3): PixelSelectionBracketDelta= moves the
		// sign as it moves the health pips.
		healY += Library::Delta3::Heal_Pip_Lift(this);
	}
	if (show) {
		DrawScalePip(healShape, frame, Point2D{x + healX, y + healY}, bounds, flash ? 0x601 : 0x600);
	}

	if (WhatAmI() != AbstractType::Building) {
		Point2D const extra{location->X - 10, location->Y + 10};
		DrawExtraInfo(&extra, location, bounds); // slot 278
	}
	(void)original; // not read

	// The group number (1 to 9, 0 for group 9) in a black box outlined in
	// the owner's colour, 4 left of the location and 36 above it (39 for
	// an infantry).
	if (Group < 0 || Group >= 10) { // +0x214
		return;
	}
	int number = Group + 1;
	if (number == 10) {
		number = 0;
	}
	int const lift = WhatAmI() != AbstractType::Infantry ? -36 : -39;
	// swprintf(L"%d") (0x7CA564, 0x81B3D0) of the digit.
	WideChar const text[2] = {static_cast<WideChar>(u'0' + number), 0};
	Point2D const at{location->X - 4, location->Y + lift};
	RectangleStruct dimensions;
	Drawing::GetTextDimensions(&dimensions, text, at, 0x49, 2, -2); // 0x4A59E0
	// Cut to the bounds (0x421B60 in line), one pixel wider to the left.
	RectangleStruct box;
	Drawing::Intersect(&box, dimensions, *bounds, nullptr, nullptr);
	box.X -= 1;
	box.Width += 1;
	ColorStruct const & colour = Owner->Color; // +0x56F9
	unsigned const color = Drawing::RGB_To_Int(colour.R, colour.G, colour.B);
	Surface * const surface = DSurface::Temp;
	surface->FillRect(box, 0);      // slot 5
	surface->DrawRect(&box, color); // slot 22
	Point2D printed;
	Scheme_Text_Print_Wide(&printed, text, surface, bounds, &at, color, 0, 0x49, -1, true); // 0x4A66D0
}

#include "library/delta4.h"
#include "library/gamma1.h"
#include "library/library.h"

// gamemd 0x70A990 TechnoClass::DrawVeterancyPips(Point2D *, RectangleStruct *) const
void TechnoClass::DrawVeterancyPips(Point2D const * location, RectangleStruct const * bounds) const
{
	GetType(); // slot 34; the answer is not used
	if constexpr (Library::Points) {
		// LIBRARY Delta4 custom insignias, their visibility and position
		// (Phobos 0.4): over Gamma's when in the series.
		if (Library::Delta4::Draw_Insignia(this, location, bounds)) {
			return;
		}
		// LIBRARY Gamma5 [General] EnemyInsignia=, Insignia.ShowEnemy= (Ares
		// 0.5): none on an enemy's.
		if (Library::Gamma5::Insignia_Hidden(this)) {
			return;
		}
		// LIBRARY Gamma1 (Ares 0.1): Insignia.Rookie=, .Veteran=, .Elite=.
		if (Library::Gamma1::Draw_Insignia(this, location, bounds)) {
			return;
		}
	}
	SHPStruct * const shape = FileSystem::PIPS_SHP; // 0xAC147C
	int frame = -1;
	if (Veterancy.IsVeteran()) { // +0x150; 0x74FF90
		frame = 14;
	}
	if (Veterancy.IsElite()) { // 0x750010
		frame = 15;
	}
	if (Veterancy.IsNegative()) { // 0x74FFF0
		frame = 19;
	} else if (frame == -1) {
		return;
	}
	Point2D where{location->X + 5, location->Y + 2};
	if (WhatAmI() != AbstractType::Infantry) {
		where.X += 5;
		where.Y += 4;
	}
	CC_Draw_Shape(DSurface::Temp, ShapeButtonClass::PalettePal, shape, frame, &where, bounds, 0xE00, nullptr, -2, 0,
		1000, 0, nullptr, 0, 0, 0); // 0x4AED70
}
