// AnimClass: where a burning infantryman's animation runs, and the end of
// the fires on an object (wave 17b, lower range).

#include "anim/animclass.h"

#include "animtype/animtypeclass.h"
#include "cell/cellclass.h"
#include "game/globals.h"
#include "game/initialvalues.h"
#include "graphics/shpstruct.h"
#include "map/mapclass.h"
#include "overlaytype/overlaytypeclass.h"
#include "runtime/fixes.h"
#include "runtime/fpu.h"
#include "runtime/math.h"
#include "runtime/randomizer.h"
#include "runtime/structures.h"
#include "scenario/scenarioclass.h"

// gamemd 0x4260F0 AnimClass::CanFlamingGuyEnter(CellStruct const &) const (?)
bool AnimClass::CanFlamingGuyEnter(CellStruct const & where) const
{
	CellClass const * const cell = MapClass::Instance.GetCellAt(where); // 0x87F7E8; 0x5657A0
	// The animation code's own copy of the level height (0x89A1C0), one
	// variable here.
	int const level = Unsorted::LevelHeight;
	int const ground = static_cast<signed char>(cell->Level) * level; // +0x11B
	if ((cell->Flags & static_cast<unsigned>(CellFlag::BridgeHead)) != 0 // +0x140
		&& Location.Z - ground > level * 2) { // +0xA4
		return (cell->AltOccupationFlags & 0xE0u) == 0; // +0x128
	}
	LandType const land = cell->Land; // +0xEC
	if (land == LandType::Rock || land == LandType::Tunnel || land == LandType::Wall) {
		return false;
	}
	int const overlay = cell->OverlayTypeIndex; // +0x44
	if (overlay != -1 && OverlayTypeClass::Array.Items[overlay]->Wall) { // 0xA83D84; +0x2A8
		return false;
	}
	if ((cell->OccupationFlags & 0xE0u) != 0) { // +0x124
		return false;
	}
	return ground - Location.Z <= level * 2;
}

// gamemd 0x425D10 AnimClass::FindFlamingGuyStep(CoordStruct *) const (?)
CoordStruct * AnimClass::FindFlamingGuyStep(CoordStruct * result) const
{
	// The cell under the animation (rounded toward zero).
	short const ownX = static_cast<short>(Location.X / 256); // +0x9C
	short const ownY = static_cast<short>(Location.Y / 256);
	int const x0 = ownX;
	int const y0 = ownY;
	// The cell at 0x89A150 ((0, 0)) stands for none; a water cell at (0, 0)
	// is taken for none too.
	CellStruct best{InitialValues::g_89a150, InitialValues::g_89a152};
	int bestDistance = 10000;
	for (int x = x0 - 5; x < x0 + 5; ++x) {
		for (int y = y0 - 5; y < y0 + 5; ++y) {
			CellStruct const here{static_cast<short>(x), static_cast<short>(y)};
			if (!MapClass::Instance.IsWithinUsableArea(here, true)) { // 0x578460
				continue;
			}
			CellClass * const cell = MapClass::Instance.GetCellAt(here);
			unsigned const bridgeHead = static_cast<unsigned>(CellFlag::BridgeHead);
			if (cell->Land != LandType::Water || (cell->Flags & bridgeHead) != 0
				|| (cell->GetNeighbourCell(FacingType::West)->Flags & bridgeHead) != 0 // 0x481810
				|| (cell->GetNeighbourCell(FacingType::North)->Flags & bridgeHead) != 0) {
				continue;
			}
			int distance = 0;
			if (cell->MapCoords.X != ownX || cell->MapCoords.Y != ownY) { // +0x24
				int const dx = x - x0;
				int const dy = y - y0;
				// The squares summed exactly, the game's root (0x4CAC40),
				// truncated (0x7C5F00).
				distance = FPU::Ftol(Math::sqrt(static_cast<double>(dx * dx + dy * dy)));
			}
			// Cells south or east of its own count 3 nearer.
			if (x > x0 || y > y0) {
				distance -= 3;
			}
			if (distance < bestDistance) {
				bestDistance = distance;
				best = here;
			}
		}
	}
	auto const centre = [result](int x, int y) {
		*result = CoordStruct{x * 256 + 128, y * 256 + 128, 0};
		return result;
	};
	if (best.X != InitialValues::g_89a150 || best.Y != InitialValues::g_89a152) {
		int const stepX = best.X < x0 ? -1 : (best.X > x0 ? 1 : 0);
		int const stepY = best.Y < y0 ? -1 : (best.Y > y0 ? 1 : 0);
		short const nextX = static_cast<short>(ownX + stepX);
		short const nextY = static_cast<short>(ownY + stepY);
		if (CanFlamingGuyEnter(CellStruct{nextX, nextY})) {
			return centre(nextX, nextY);
		}
		if (CanFlamingGuyEnter(CellStruct{nextX, ownY})) {
			return centre(nextX, ownY);
		}
		if (CanFlamingGuyEnter(CellStruct{ownX, nextY})) {
			return centre(ownX, nextY);
		}
	}
	// The original tests the cell at 0x89A150 here, not the search's
	// answer: it is (0, 0), so a random neighbour is always tried.
	if (InitialValues::g_89a150 == 0 && InitialValues::g_89a152 == 0) {
		int const start = ScenarioClass::Instance->Random.RandomRanged(0, 7); // 0xA8B230, +0x218; 0x65C7E0
		for (int i = 0; i < 8; ++i) {
			CellStruct const & step = Unsorted::AdjacentCell[(start + i) & 7]; // 0x89F688
			CellStruct const next{static_cast<short>(ownX + step.X), static_cast<short>(ownY + step.Y)};
			if (CanFlamingGuyEnter(next)) {
				return centre(next.X, next.Y);
			}
		}
	}
	// The zero coordinates at 0x89A178.
	*result = CoordStruct{InitialValues::g_89a178, InitialValues::g_89a17c, InitialValues::g_89a180};
	return result;
}

// gamemd 0x425670 AnimClass::UpdateFlamingGuy() (?)
void AnimClass::UpdateFlamingGuy()
{
	// The zero coordinates (0x89A178) stand for no target.
	CoordStruct const none{InitialValues::g_89a178, InitialValues::g_89a17c, InitialValues::g_89a180};
	auto const isNone = [&none](CoordStruct const & coords) {
		return coords.X == none.X && coords.Y == none.Y && coords.Z == none.Z;
	};
	// Burning out: no target, the flag set, the frames stepped one a
	// frame from the dying frames (after the 8 facings).
	auto const burnOut = [&]() {
		FlamingGuyCoords = none; // +0x108
		FlamingGuyExpire = true; // +0x19A
		Animation.Timer.StartTime = Unsorted::CurrentFrame; // +0xB4; 0xA8ED84
		// Timer.Clock (+0xB8) gets an uninitialized stack word in the
		// original; left as it is.
		Animation.Timer.TimeLeft = 1; // +0xBC
		Animation.Rate = 1;           // +0xC0
		Animation.Value = Type->RunningFrames * 8 + 1; // +0xAC; +0xC8, +0x350
	};
	// The ground under `at`, raised by the bridge height when the
	// animation is more than two levels above it (0x89A1C0, 0x89A1B4).
	// The ground is asked for twice, as the original does.
	auto const heightAt = [this](CoordStruct const & at) {
		int const ground = MapClass::Instance.GetZPos(at); // 0x578080
		if (Location.Z > ground + Unsorted::LevelHeight * 2) {
			return MapClass::Instance.GetZPos(at) + Unsorted::BridgeHeight;
		}
		return MapClass::Instance.GetZPos(at);
	};

	if (!FlamingGuyExpire) {
		// The animation's own stepping stopped: the frames are set here.
		Animation.Timer.StartTime = Unsorted::CurrentFrame;
		// Timer.Clock: the uninitialized stack word again, left as it is.
		Animation.Timer.TimeLeft = 0;
		Animation.Rate = 0;
	}

	if (!isNone(FlamingGuyCoords) && !FlamingGuyExpire) {
		CoordStruct const target = FlamingGuyCoords;
		Vector3D<int> const offset(Location.X - target.X, Location.Y - target.Y, 0); // +0x9C; 0x41C230
		if (Math::Length(offset) <= 18) { // 0x41C380
			// Arrived: the next cell.
			if (!IsFallingDown) { // +0x8D
				CoordStruct next;
				FindFlamingGuyStep(&next); // 0x425D10
				LandType const land = MapClass::Instance.GetTargetCell(Point2D{target.X, target.Y})->Land; // 0x565730; +0xEC
				bool const inWater = (land == LandType::Water || land == LandType::Beach)
					&& GetHeight() <= Unsorted::LevelHeight; // slot 114
				if (isNone(next) || FlamingGuyRetries >= 7 || inWater) { // +0x114
					burnOut();
					return;
				}
				++FlamingGuyRetries;
				CoordStruct at = target;
				at.Z = heightAt(at);
				SetLocation(at); // slot 109
				FlamingGuyCoords = next;
			}
		} else {
			// On the way: 18 leptons along the direction to the target,
			// from where it is now (its Location, not the centre the
			// direction is taken from). The angle is the direction's
			// raw value less a quarter turn, scaled to radians (0x7E2810);
			// each product and sum chops, the coordinates are truncated
			// (_ftol).
			CoordStruct centre;
			GetCoords(&centre); // slot 18
			DirStruct direction;
			Direction_Between(&direction, centre, target); // 0x4265B0
			double const angle = FPU::Chop_Multiply(static_cast<double>(static_cast<short>(direction.Raw) - 0x3FFF),
				-9.587672516830327e-05);
			CoordStruct at;
			at.Y = FPU::Ftol(FPU::Chop_Subtract(static_cast<double>(Location.Y),
				FPU::Chop_Multiply(Math::sin(angle), 18.0))); // 0x4CACB0; 0x7E3578
			at.X = FPU::Ftol(FPU::Chop_Add(FPU::Chop_Multiply(Math::cos(angle), 18.0),
				static_cast<double>(Location.X))); // 0x4CAD00
			at.Z = Location.Z;
			at.Z = heightAt(at);
			SetLocation(at);
		}

		// Off a bridge deck: at the deck's height or above, with no bridge
		// head under it, in the cell west of it or north of it (the
		// neighbour table, 0x89F6A0 and 0x89F688), it falls.
		if (!IsFallingDown && Location.Z >= MapClass::Instance.GetZPos(Location) + Unsorted::BridgeHeight) {
			short const x = static_cast<short>(Location.X / 256);
			short const y = static_cast<short>(Location.Y / 256);
			unsigned const bridgeHead = static_cast<unsigned>(CellFlag::BridgeHead);
			auto const headAt = [bridgeHead](CellStruct const & cell) {
				return (MapClass::Instance.GetCellAt(cell)->Flags & bridgeHead) != 0; // 0x5657A0; +0x140
			};
			CellStruct const & west = Unsorted::AdjacentCell[6];
			CellStruct const & north = Unsorted::AdjacentCell[0];
			if ((MapClass::Instance.GetTargetCell(Point2D{Location.X, Location.Y})->Flags & bridgeHead) == 0
				&& !headAt(CellStruct{static_cast<short>(x + west.X), static_cast<short>(y + west.Y)})
				&& !headAt(CellStruct{static_cast<short>(x + north.X), static_cast<short>(y + north.Y)})) {
				IsFallingDown = true;
			}
		}
	} else if (!IsFallingDown && !FlamingGuyExpire) {
		// No target: the next cell, or burn out (and go on below).
		CoordStruct next;
		FindFlamingGuyStep(&next);
		if (!isNone(next)) {
			FlamingGuyCoords = next;
		} else {
			burnOut();
		}
	}

	if (FlamingGuyExpire) {
		// Burnt out: the animation ends at half its shape's frames less 1
		// (the frames and shadow frames). The frame count is read through
		// the shape unchecked.
		SHPStruct const * const image = GetImage(); // slot 27
		int frames;
		if constexpr (Fixes::Enabled) {
			// FIX FlamingGuyNoShape: the executable reads the frame count
			// through a null shape (a fault); this counts none as 0 frames.
			frames = image != nullptr ? image->Frames : 0; // +0x06
		} else {
			frames = image->Frames; // +0x06
		}
		if (Animation.Value >= frames / 2 - 1) {
			UnInit(); // slot 62
		}
		return;
	}

	// The frame: one of 8 facings toward the target (none without one), the
	// running frames stepping every 3 game frames. The angle is the table
	// atan2 of the centre's Y less the target's over the target's X less
	// the centre's, turned a quarter and scaled to the 16-bit direction
	// (0x7E2820, 0x7E2818), truncated to a word; the facing counts the
	// other way round from 7.
	int facing = 0;
	if (!isNone(FlamingGuyCoords)) {
		CoordStruct centre;
		GetCoords(&centre);
		CoordStruct const & target = FlamingGuyCoords;
		double const angle = Math::atan2(static_cast<double>(centre.Y) - static_cast<double>(target.Y),
			static_cast<double>(target.X) - static_cast<double>(centre.X)); // 0x4CAE30
		double const scaled = FPU::Chop_Multiply(FPU::Chop_Subtract(angle, 1.5707963267948966), -10430.060040584269);
		unsigned const raw = static_cast<unsigned short>(FPU::Ftol(scaled));
		unsigned const eighth = (((raw >> 12) + 1) >> 1) & 7;
		facing = static_cast<int>((~eighth) & 7) * Type->RunningFrames;
	}
	// The running frames divide unchecked: none is an integer divide fault.
	int const running = Type->RunningFrames;
	if constexpr (Fixes::Enabled) {
		// FIX FlamingGuyNoRunningFrames: the executable divides by
		// RunningFrames (+0x350) of 0 (an integer divide fault); this keeps
		// the facing alone then.
		if (running == 0) {
			Animation.Value = facing;
			return;
		}
	}
	Animation.Value = (Unsorted::CurrentFrame / 3) % running + facing;
}

// gamemd 0x422B80 AnimClass::EndAnimsFollowing(ObjectClass *) (?)
void AnimClass::EndAnimsFollowing(ObjectClass * owner)
{
	if (owner == nullptr) {
		return;
	}
	for (int i = 0; i < Array.Count; ++i) { // 0xA8E9A8; the count read each pass
		AnimClass * const anim = Array.Items[i];
		if (anim->OwnerObject == owner) { // +0xCC
			anim->RemainingIterations = 0; // +0x195
		}
	}
}
