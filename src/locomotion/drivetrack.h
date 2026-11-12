#pragma once

#include "core/basicstructures.h"
#include "locomotion/locomotionclass.h"
#include "map/mapclass.h"
#include "object/objectclass.h"
#include "pending/seams_middle.h"
#include "types/technotypeclass.h"
#include "unit/unitclass.h"

// The tracks of the locomotors that drive (YRpp LocomotionClass.h's
// TrackType, RawTrackType and TurnTrackType; DriveLocomotionClass::TurnTrack
// 0x7E7B28 and RawTrack 0x7E7A28, read-only data), and the bodies Drive
// and Ship share.
//
// A raw track is a run of points, each an offset in leptons from the cell
// the track ends in and the facing there; a turn track picks the raw track
// (a normal one and a short one) for a turn from one of eight facings to
// another, plus the facing it starts from and how the raw track is turned
// to fit (Flag: 1 swaps X and Y, 2 negates X, 4 negates Y, in that order).
//
// ShipLocomotionClass's copies (RawTrack 0x7F2960, 14 entries; TurnTrack
// 0x7F2A40, 67 entries; its points from 0x7F1320) are byte for byte the
// first 14 and 67 entries of Drive's and the same points: both classes read
// Drive's here.
//
// Drive and Ship carry the functions below twice, instruction for
// instruction after renaming the addresses of these tables, the zero
// coordinate (0x8A0790 / 0xB077F8), the level (0x8A07D0 / 0xB07838) and
// 0.3 (0x7E6240 / 0x7F1308) (compared mechanically on the disassembly).
// Each class's member, at its own address, runs the one body here with
// its file's copies.

struct TrackType
{
	Point2D Point; // +0x0
	int Face;      // +0x8  the facing (0 to 255)
};

struct RawTrackType
{
	TrackType const * TrackPoint; // +0x0
	int JumpIndex;                // +0x4  the point where a turn may jump to another track (-1: none)
	int EntryIndex;               // +0x8
	int CellIndex;                // +0xC  the point where the vehicle enters the next cell (-1: none)
};

struct TurnTrackType
{
	char NormalTrackStructIndex; // +0x0  the raw track (0: none)
	char ShortTrackStructIndex;  // +0x1
	int Face;                    // +0x4  the low byte is read
	int Flag;                    // +0x8
};

namespace DriveTrack {

extern TurnTrackType const TurnTrack[72]; // 0x7E7B28
extern RawTrackType const RawTrack[16];   // 0x7E7A28

inline bool Same(CoordStruct const & left, CoordStruct const & right)
{
	return left.X == right.X && left.Y == right.Y && left.Z == right.Z;
}

// The cell number of a lepton: toward zero, compared as 16 bits.
inline short CellOf(int leptons)
{
	return static_cast<short>(leptons / 256);
}

// The raw track the current turn track drives (its normal track; never on
// a short track), and the point where it enters the next cell; nullptr
// when there is none.
template<class L>
TrackType const * CellPoint(L const & loco, int & cellIndex)
{
	if (loco.IsOnShortTrack || loco.TrackNumber == -1) { // +0x60, +0x58
		return nullptr;
	}
	int const raw = TurnTrack[loco.TrackNumber].NormalTrackStructIndex;
	if (raw == 0) {
		return nullptr;
	}
	cellIndex = RawTrack[raw].CellIndex;
	if (cellIndex <= -1) {
		return nullptr;
	}
	return &RawTrack[raw].TrackPoint[cellIndex];
}

// 0x4B4780 / 0x6A3DB0: `offset` turned by the current turn track's Flag,
// from HeadToCoord (X and Y); `face` turned the same way.
template<class L>
Point2D Track_Point_Coord(L const & loco, Point2D const & offset, int & face)
{
	int const flag = TurnTrack[loco.TrackNumber].Flag; // +0x58
	int x = offset.X;
	int y = offset.Y;
	int turned = face;
	if ((flag & 1) != 0) {
		int const swap = x;
		x = y;
		y = swap;
		turned = (-0x40 - turned) & 0xFF;
	}
	if ((flag & 2) != 0) {
		turned = -turned & 0xFF;
		x = -x;
	}
	if ((flag & 4) != 0) {
		turned = (-0x80 - turned) & 0xFF;
		y = -y;
	}
	face = turned;
	return Point2D{loco.HeadToCoord.X + x, loco.HeadToCoord.Y + y}; // +0x40, +0x44
}

// 0x4B0AD0 / 0x6A01A0: marks (Down, ChangeRedraw) or unmarks (Up) the
// linked object at `coord`, and first at the point where the current track
// enters its next cell (at the object's height) while the vehicle has not
// passed it; other marks do nothing. Nothing for the zero coordinate.
template<class L>
void Mark_Track_Occupation(L & loco, CoordStruct const & coord, MarkType mark, CoordStruct const & zero)
{
	if (Same(coord, zero)) {
		return;
	}
	ObjectClass * const object = loco.LinkedTo; // +0x0C
	bool const up = mark == MarkType::Up;
	bool const down = mark == MarkType::Down || mark == MarkType::ChangeRedraw;
	int cellIndex = -1;
	if (TrackType const * point = CellPoint(loco, cellIndex)) {
		int face = point->Face;
		if (loco.TrackIndex < cellIndex) { // +0x5C
			Point2D const at = loco.Track_Point_Coord(point->Point, face);
			if (up) {
				CoordStruct const there{at.X, at.Y, object->GetZ()}; // slot 116
				object->UnmarkAllOccupationBits(there);             // slot 61
				object->UnmarkAllOccupationBits(coord);
				return;
			}
			if (down) {
				CoordStruct const there{at.X, at.Y, object->GetZ()};
				object->MarkAllOccupationBits(there); // slot 60
			}
		}
	}
	if (up) {
		object->UnmarkAllOccupationBits(coord);
	} else if (down) {
		object->MarkAllOccupationBits(coord);
	}
}

// Slot 18 (0x4AFE00 / 0x69F510).
template<class L>
void Stop_Moving(L & loco, CoordStruct const & zero, double const & limit)
{
	if (!Same(loco.HeadToCoord, zero)) {
		// A train's engine stops the cars that follow it; a car that
		// follows itself ends the chain unstopped.
		UnitClass * const unit = static_cast<UnitClass *>(loco.LinkedTo); // +0x0C
		if (unit->GetTechnoType()->IsTrain && !unit->IsFollowerCar) { // slot 33; +0xC94, +0x6D0
			UnitClass * car = unit->FollowerCar; // +0x6C8
			while (car != nullptr) {
				// The original raises a COM error (0x7DC720 with E_POINTER)
				// for a car without a locomotor; here it is passed over.
				if (car->Locomotor != nullptr) {    // +0x674
					car->Locomotor->Stop_Moving(); // ILocomotion slot 18
				}
				car = car->FollowerCar;
				if (car == nullptr || car == car->FollowerCar) {
					break;
				}
			}
		}
	}
	// At most 0.3 (as a float); a NaN stays (fcomp sets C0 for it).
	if (loco.movementspeed_50 >= limit) { // +0x50
		loco.movementspeed_50 = limit;
	}
	loco.MovingDestination = zero; // +0x34
}

// Slot 28 (0x4B0C40 / 0x6A0310).
template<class L>
void Force_Track(L & loco, int track, CoordStruct const & coord, CoordStruct const & zero)
{
	loco.TrackNumber = track; // +0x58
	loco.TrackIndex = 0;      // +0x5C
	if (Same(coord, zero)) {
		return;
	}
	if (!Same(loco.HeadToCoord, zero)) { // +0x40
		loco.HeadToCoord = zero;
		loco.IsDriving = false; // +0x63
	}
	loco.IsDriving = true;
	loco.HeadToCoord = coord;
	ObjectClass * const object = loco.LinkedTo; // +0x0C
	CellClass * const cell = MapClass::Instance.GetTargetCell(Point2D{coord.X, coord.Y}); // 0x565730
	if (Seam::CellClass_CollectCrate(cell, static_cast<FootClass *>(object)) && !object->InLimbo) { // 0x481A00; +0x81
		loco.Mark_Track_Occupation(coord, MarkType::Down);
		loco.MovingDestination = coord; // +0x34
		loco.movementspeed_50 = 1.0;    // +0x50
	} else if (object->IsAlive) { // +0x90
		loco.HeadToCoord = zero;
		loco.IsDriving = false;
	}
}

// Slot 39 (0x4B48D0 / 0x6A3F00).
template<class L>
void Mark_All_Occupation_Bits(L & loco, MarkType mark, CoordStruct const & zero)
{
	if (!Same(loco.HeadToCoord, zero)) {
		loco.Mark_Track_Occupation(loco.HeadToCoord, mark);
	}
}

// Slot 40 (0x4B4920 / 0x6A3F50).
template<class L>
bool Is_Moving_Here(L & loco, CoordStruct const & to, CoordStruct const & zero, int level)
{
	CoordStruct const head = loco.Head_To_Coord(); // slot 6
	if (Same(head, zero)) {
		return false;
	}
	// Short of the point where the track enters its next cell: that cell,
	// at the height of the object.
	int cellIndex = -1;
	if (TrackType const * point = CellPoint(loco, cellIndex)) {
		int face = point->Face;
		if (loco.TrackIndex < cellIndex) { // +0x5C
			Point2D const at = loco.Track_Point_Coord(point->Point, face);
			int const height = loco.LinkedTo->Location.Z; // +0x0C, +0x9C
			int const apart = height - to.Z;
			if (CellOf(to.X) == CellOf(at.X) && CellOf(to.Y) == CellOf(at.Y) && (apart < 0 ? -apart : apart) <= level) {
				return true;
			}
		}
	}
	int const apart = head.Z - to.Z;
	return CellOf(to.X) == CellOf(head.X) && CellOf(to.Y) == CellOf(head.Y) && (apart < 0 ? -apart : apart) <= level;
}

// Slot 41 (0x4B4B00 / 0x6A4130): the vehicle is at the jump point of its
// turn track and the first step of its path turns it from the turn's
// facing to a facing a track with an entry leads to.
template<class L>
bool Will_Jump_Tracks(L const & loco)
{
	int const direction = static_cast<FootClass *>(loco.LinkedTo)->PathDirections[0]; // +0x0C, +0x5E0
	if (direction < -1 || direction > 8) {
		return false;
	}
	// A TrackNumber off the table (-1 when on no track) reads the bytes
	// before it in the original (RawTrack[15]'s, then point data: a jump
	// index of 16); here it answers no.
	if (loco.TrackNumber < 0 || loco.TrackNumber >= 72) {
		return false;
	}
	TurnTrackType const & turn = TurnTrack[loco.TrackNumber]; // +0x58
	int const raw = loco.IsOnShortTrack ? turn.ShortTrackStructIndex : turn.NormalTrackStructIndex; // +0x60
	if (direction == 8 || direction == -1) {
		return false;
	}
	// The turn's facing as one of eight (the byte as a DirStruct, rounded).
	int const facing = (((((turn.Face & 0xFF) << 8) >> 12) + 1) >> 1) & 7;
	if (facing == direction) {
		return false;
	}
	if (RawTrack[raw].JumpIndex != loco.TrackIndex || loco.TrackIndex == 0) { // +0x5C
		return false;
	}
	int const next = TurnTrack[direction + facing * 8].NormalTrackStructIndex;
	return next != 0 && RawTrack[next].EntryIndex != 0;
}

} // namespace DriveTrack
