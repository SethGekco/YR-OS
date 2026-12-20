#include "voxelanim/voxelanimclass.h"

#include "anim/animclass.h"
#include "audio/vocclass.h"
#include "bounce/bounceclass.h"
#include "cell/cellclass.h"
#include "drawing/drawing.h"
#include "game/globals.h"
#include "game/initialvalues.h"
#include "graphics/surface.h"
#include "library/delta3.h"
#include "library/delta4.h"
#include "library/delta6.h"
#include "library/gamma10.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "overlay/overlayclass.h"
#include "overlaytype/overlaytypeclass.h"
#include "radar/radarclass.h"
#include "rules/rulesclass.h"
#include "runtime/fpu.h"
#include "runtime/gamenew.h"
#include "runtime/randomizer.h"
#include "scenario/scenarioclass.h"
#include "tactical/tacticalclass.h"
#include "types/tiberiumclass.h"
#include "voxelanim/voxelanimtypeclass.h"

namespace {

Randomizer & Random()
{
	return ScenarioClass::Instance->Random; // 0xA8B230, +0x218
}

// cdq / xor / sub.
int Abs32(int value)
{
	int const sign = value >> 31;
	return static_cast<int>((static_cast<unsigned>(value) ^ static_cast<unsigned>(sign)) - static_cast<unsigned>(sign));
}

// An animation of `type` at `coords` with the given loop delay and the
// usual one loop and no reverse play; the original leaves the object to
// the animation lists (operator new(0x1C8) and 0x421EA0).
void MakeAnim(AnimTypeClass * type, CoordStruct const & coords, int loopDelay, unsigned flags, int zAdjust)
{
	GameNew<AnimClass>(type, coords, loopDelay, 1, flags, zAdjust, false);
}

// The ore a tiberium debris piece leaves on `cell` (the cell must take it,
// CanTiberiumGerminate of no particular ore): an overlay of the ore of
// overlay 0x7F (OverlayClass::GetTiberiumType), on a ramp its ramp image
// (the ore's first image plus twice the slope, NumImages and one of two
// draws, less 2), on flat ground one of its first twelve images; the ore
// is registered for growth and the overlay's frame set to 0. Whether the
// overlay was placed. The random number is drawn only when the overlay's
// memory was had (always here).
bool SeedOre(CellClass * cell)
{
	if (!cell->CanTiberiumGerminate(nullptr)) { // 0x4838E0
		return false;
	}
	TiberiumClass * const ore = TiberiumClass::Array.Items[OverlayClass::GetTiberiumType(0x7F)]; // 0x5FDD20; 0xB0F4EC
	CellStruct const where = cell->MapCoords; // +0x24
	int index;
	if (cell->SlopeIndex != 0) { // +0x11C
		int const pick = Random().RandomRanged(0, 1);
		index = ore->Image->ArrayIndex + cell->SlopeIndex * 2 + ore->NumImages + pick - 2; // +0xE0, +0x294; +0xE8
	} else {
		index = ore->Image->ArrayIndex + Random().RandomRanged(0, 11);
	}
	new OverlayClass(OverlayTypeClass::ArrayItems[index], where, -1); // operator new(0xB0), 0x5FC380
	ore->RegisterForGrowth(&cell->MapCoords); // 0x7235A0
	cell->OverlayData = 0; // +0x11E
	return true;
}

} // namespace

// gamemd 0x749F00 VoxelAnimClass::DeleteAll() (?)
void VoxelAnimClass::DeleteAll()
{
	// The destructor takes the animation out of Array.
	while (Array.Count != 0) { // 0x887398
		VoxelAnimClass * const first = Array.Items[0]; // 0x88738C
		if (first != nullptr) {
			delete first; // slot 8 with 1
		}
	}
}

// gamemd 0x749F30 VoxelAnimClass::Update()
void VoxelAnimClass::Update()
{
	if (Type->StartSound != -1) { // +0x104; +0x2DC
		CoordStruct here;
		VocClass::UpdateAt(*GetCoords(&here), &Audio3); // slot 18; 0x750D40; +0x114
	}
	if (TimeToDie) { // +0x110
		UnInit(); // slot 62
		return;
	}
	if (Duration != 0) { // +0x140
		--Duration;
	}

	if (Duration > 0) {
		// Every other frame a trailer, at the position truncated, the
		// height scaled by sqrt(131072) (0xB1D170) and 0.019245008972988385
		// (0x7F6500) and rounded (a quirk of the executable kept).
		// LIBRARY Delta6 Trailer.SpawnDelay= (Phobos 0.5): its frames.
		if (Type->TrailerAnim != nullptr
			&& Unsorted::CurrentFrame % (Library::Points ? Library::Delta6::Trailer_Delay(Type) : 2) == 0) { // +0x2EC
			// LIBRARY Delta4 (Phobos 0.4): at the piece's own height.
			CoordStruct const at{FPU::Ftol(Bounce.Coords.X), FPU::Ftol(Bounce.Coords.Y), // +0xC8
				Library::Points
					? Library::Delta4::Trailer_Height(Bounce.Coords.Z, FPU::Ftol(FPU::Chop_Add(FPU::Chop_Multiply(
						FPU::Chop_Multiply(Bounce.Coords.Z, InitialValues::g_b1d170), 0.019245008972988385), 0.5)))
					: FPU::Ftol(FPU::Chop_Add(FPU::Chop_Multiply(FPU::Chop_Multiply(Bounce.Coords.Z, InitialValues::g_b1d170),
						0.019245008972988385), 0.5))};
			MakeAnim(Type->TrailerAnim, at, 1, 0x600u, 0);
		}
		int const bounce = Bounce.Update(); // 0x439B00, +0xB0
		if (Type->IsMeteor) { // +0x2D0
			// A meteor gets its gravity back: it falls at its own speed.
			Bounce.Velocity.Z = FPU::Chop_To_Float(FPU::Chop_Add(Bounce.Velocity.Z, Bounce.Gravity)); // +0xDC, +0xB8
		}
		if (bounce == 1) {
			if (MapClass::Instance.GetTargetCell(Point2D{Location.X, Location.Y})->Land == LandType::Water) { // +0xEC
				Duration = 0;
			} else {
				if (Type->BounceAnim != nullptr) { // +0x2E4
					MakeAnim(Type->BounceAnim, Location, 0, 0x600u, 0);
				}
				CoordStruct spot;
				Bounce.GetCoords(&spot); // 0x4399A0
				ObjectClass * object = MapClass::Instance.GetTargetCell(Point2D{spot.X, spot.Y})->FirstObject; // +0xE4
				while (object != nullptr) {
					CoordStruct const there = object->Location; // +0x9C
					CoordStruct now;
					Bounce.GetCoords(&now);
					int const distance = Abs32(now.Y - there.Y) + Abs32(now.X - there.X);
					if (distance <= Type->DamageRadius) { // +0x2F4
						if constexpr (Library::Points) {
							// LIBRARY Gamma10 (Ares 0.E): a copy of the type's
							// damage, none without a warhead.
							if (Library::Gamma10::Voxel_Damage(object, Type, TacticalClass::AdjustForZ(distance))) {
								object = object->NextObject;
								continue;
							}
						}
						// The damage is passed as the type's own field (it
						// may be changed by the call, as in the original).
						object->ReceiveDamage(&Type->Damage, TacticalClass::AdjustForZ(distance), Type->Warhead, nullptr,
							false, false, nullptr); // slot 91; +0x2F0, +0x2F8
					}
					object = object->NextObject; // +0x30, read after the damage
				}
			}
		} else if (bounce == 2) {
			Duration = 0;
		}
		CoordStruct place;
		SetLocation(*Bounce.GetCoords(&place)); // slot 109
		if constexpr (Library::Points) {
			// LIBRARY Delta3 LaserTrail.Types= (Phobos 0.3).
			Library::Delta3::Update_Trails(this);
		}
		return;
	}

	// The end: on water below the bridge height (0xB1D1BC) above the
	// ground it splashes; elsewhere it expires.
	bool const water = MapClass::Instance.GetTargetCell(Point2D{Location.X, Location.Y})->Land == LandType::Water;
	bool const high = Location.Z >= MapClass::Instance.GetZPos(Location) + InitialValues::g_b1d1bc; // 0x578080
	RulesClass const * const rules = RulesClass::Instance; // 0x8871E0
	// LIBRARY Delta4 ExplodeOnWater=, WakeAnim=, SplashAnims= (Phobos 0.4).
	if (!water || high
		|| (Library::Points && Library::Delta4::Water_Impact(Type, Type->IsMeteor, Location, Type->IsMeteor ? 5 : 10))) {
		if (Type->ExpireAnim != nullptr // +0x2E8
			&& !(Library::Points && Library::Delta4::Splash_Only(Type, water && !high))) {
			CoordStruct const at{FPU::Ftol(Bounce.Coords.X), FPU::Ftol(Bounce.Coords.Y), FPU::Ftol(Bounce.Coords.Z)};
			MakeAnim(Type->ExpireAnim, at, 0, 0x2600u, -30);
			CoordStruct spot;
			if constexpr (Library::Points) {
				// LIBRARY Delta4 Warhead.Detonate= (Phobos 0.4).
				if (!Library::Delta4::Impact_Detonated(this, Type, Type->Warhead, Type->Damage, *Bounce.GetCoords(&spot),
						OwnerHouse)) {
					MapClass::DamageArea(*Bounce.GetCoords(&spot), Type->Damage, nullptr, Type->Warhead, true, nullptr);
				}
			} else {
				MapClass::DamageArea(*Bounce.GetCoords(&spot), Type->Damage, nullptr, Type->Warhead, true, nullptr); // 0x489280
			}
			MapClass::FlashbangWarheadAt(Type->Damage,
				Library::Points ? Library::Delta4::Flash_Warhead(this, Type->Warhead) : Type->Warhead,
				*Bounce.GetCoords(&spot), false, 0); // 0x48A620
		}
	} else if (!Type->IsMeteor) {
		MakeAnim(rules->Wake, Location, 0, 0x600u, 0); // +0x94
		CoordStruct const splash{Location.X, Location.Y, Location.Z + 10};
		MakeAnim(rules->SplashList.Items[0], splash, 0, 0x600u, 0); // +0xBC4
	} else {
		CoordStruct const splash{Location.X, Location.Y, Location.Z + 5};
		MakeAnim(rules->SplashList.Items[rules->SplashList.Count - 1], splash, 0, 0x600u, 0); // +0xBD0
	}
	if (water && !high) {
		UnInit();
		return;
	}

	RectangleStruct dirty{0, 0, 0, 0};
	if (Type->IsMeteor) {
		CoordStruct spot;
		Bounce.GetCoords(&spot);
		CoordStruct const impact = spot;
		if (Type->Spawns != nullptr && Type->SpawnCount > 0) { // +0x2D4, +0x2D8
			int const first = Random().RandomRanged(0, Type->SpawnCount);
			int const count = Random().RandomRanged(0, Type->SpawnCount) + first;
			for (int left = count; left > 0; --left) {
				GameNew<VoxelAnimClass>(Type->Spawns, &impact, nullptr); // operator new(0x148), 0x7493B0
			}
		}
		if (Type->IsTiberium && !high) { // +0x300
			// Ore on the eight cells around the impact.
			CellStruct const centre{static_cast<short>(impact.X / 256), static_cast<short>(impact.Y / 256)};
			for (int direction = 0; direction < 8; ++direction) {
				CellStruct const step = Unsorted::AdjacentCell[direction & 7]; // 0x89F688
				CellStruct const at{static_cast<short>(step.X + centre.X), static_cast<short>(step.Y + centre.Y)};
				CellClass * const cell = MapClass::Instance.GetCellAt(at); // 0x5657A0
				if (!SeedOre(cell)) {
					continue;
				}
				RectangleStruct area;
				cell->GetContainingRect(&area); // 0x47FB90
				area.Y -= DSurface::ViewBounds.Y; // 0x886FA4
				Drawing::Union(&dirty, dirty, area); // 0x487F40, inlined
				RadarClass::Instance.QueueCell(&cell->MapCoords); // the Map object 0x87F7E8; 0x6551C0
			}
			TacticalClass::Instance->RegisterDirtyArea(dirty, false); // 0x887324; 0x6D2790
			UnInit();
			return;
		}
	} else if (Type->IsTiberium && !high) {
		CoordStruct spot;
		CellClass * const cell = MapClass::Instance.GetTargetCell(Point2D{Bounce.GetCoords(&spot)->X, spot.Y});
		if (SeedOre(cell)) {
			cell->GetContainingRect(&dirty); // the answer is not used
			RadarClass::Instance.QueueCell(&cell->MapCoords);
		}
	}
	UnInit();
}
