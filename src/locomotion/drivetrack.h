#pragma once

#include "anim/animclass.h"
#include "audio/vocclass.h"
#include "cell/cellclass.h"
#include "core/basicstructures.h"
#include "foot/footclass.h"
#include "game/globals.h"
#include "ground/groundtype.h"
#include "house/houseclass.h"
#include "library/delta4.h"
#include "library/delta6.h"
#include "library/library.h"
#include "locomotion/locomotionclass.h"
#include "map/mapclass.h"
#include "object/objectclass.h"
#include "overlaytype/overlaytypeclass.h"
#include "rules/rulesclass.h"
#include "runtime/cellcoords.h"
#include "runtime/fpu.h"
#include "runtime/gamenew.h"
#include "runtime/math.h"
#include "spawn/spawnmanagerclass.h"
#include "team/teamclass.h"
#include "techno/technoclass.h"
#include "tube/tubeclass.h"
#include "types/technotypeclass.h"
#include "unit/unitclass.h"
#include "unittype/unittypeclass.h"

#include <cstdlib>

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
//
// Process and its two workers (the track step and the start of the next
// track) were compared the same way (wave 14a): 414 of 485, 1,371 of 1,655
// and 2,522 of 2,600 instructions equal, the rest register and stack
// allocation but for the few places the Hull parameter names.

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
	if (cell->CollectCrate(static_cast<FootClass *>(object)) && !object->InLimbo) { // 0x481A00; +0x81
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

// ---------------------------------------------------------------------
// Process and its workers (wave 14a).

// Which copy runs: the bodies differ only where a test of Hull says so.
enum class Hull
{
	Drive, // DriveLocomotionClass: 0x4B0500, 0x4B0F20, 0x4B2630
	Ship,  // ShipLocomotionClass: 0x69FC10, 0x6A05F0, 0x6A1C80
};

// Each file's copies of the zero coordinate, the height of a bridge and a
// level in leptons.
struct TrackGlobals
{
	CoordStruct const & Zero;
	int const & BridgeHeight;
	int const & LevelHeight;
};

// The constants of the speed rules, the same doubles in both copies.
inline constexpr double SlowestBraking = 0.30000001192092896;  // 0.3f (0x7E6240 / 0x7F1308)
inline constexpr double SlowestSinking = 0.10000000149011612;  // 0.1f (0x7E6248 / 0x7F1310)
inline constexpr double SinkingBrake = 0.001500000013038516;   // 0.0015f (0x7E6250 / 0x7F1318)
inline constexpr double CrushingSpeed = 0.2;                   // 0x7E3548
inline constexpr double OneEleventh = 0.09090909090909091;     // 0x7E7FB8
inline constexpr double OneSeventh = 0.14285714285714285;      // 0x7E7FA8
inline constexpr double PathDelayFrames = 900.0;               // 0x7E27F8: frames a minute
inline constexpr double DamagedSpeed = 0.75;                   // 0x7E7FC0

// The coordinate headed to given up (inline at each place in both
// copies): when it is set, it becomes the zero coordinate and the vehicle
// no longer drives.
template<class L>
void Reset_Head(L & loco, CoordStruct const & zero)
{
	if (!Same(loco.HeadToCoord, zero)) { // +0x40
		loco.HeadToCoord = zero;
		loco.IsDriving = false; // +0x63
	}
}

// The cell of a lepton position (each component toward zero, 16 bits).
inline CellStruct CellOfCoord(int x, int y)
{
	return CellStruct{CellOf(x), CellOf(y)};
}

inline bool SameCell(CellStruct const & left, CellStruct const & right)
{
	return left.X == right.X && left.Y == right.Y;
}

// The cell under a lepton position (0x565730 with the coordinate's X and
// Y).
inline CellClass * TargetCell(CoordStruct const & coord)
{
	return MapClass::Instance.GetTargetCell(Point2D{coord.X, coord.Y});
}

// A raw facing as one of eight, rounded (the bits above the 16 that the
// original reads with it cannot reach the result).
inline int Facing8(unsigned raw)
{
	return static_cast<int>((((raw & 0xFFFFu) >> 12) + 1) >> 1) & 7;
}

// The path moves up `steps` places (rep movsd over PathDirections) and the
// places freed at its end become -1 (none).
inline void Shift_Path(FootClass * foot, int steps)
{
	for (int i = 0; i + steps < 24; ++i) {
		foot->PathDirections[i] = foot->PathDirections[i + steps]; // +0x5E0
	}
	for (int i = 24 - steps; i < 24; ++i) {
		foot->PathDirections[i] = -1;
	}
}

// Moved within its cell: placed while IsOnMap is held clear, so that no
// cell is marked or unmarked.
inline void Place_Quietly(ObjectClass * object, CoordStruct const & coord)
{
	bool const onMap = object->IsOnMap; // +0x74
	object->IsOnMap = false;
	object->SetLocation(coord); // slot 109
	object->IsOnMap = onMap;
}

// From cell `from` into cell `to`: onto a bridge head four levels below
// where it was, the object is on the bridge; from a bridge head onto other
// ground, off it.
inline void Cross_Bridge(ObjectClass * object, CellClass const * from, CellClass const * to)
{
	bool const toHead = (to->Flags & static_cast<unsigned>(CellFlag::BridgeHead)) != 0; // +0x140
	if (to->Level == from->Level - 4 && toHead) { // +0x11B, signed
		object->OnBridge = true; // +0x8C
	}
	if (!toHead && (from->Flags & static_cast<unsigned>(CellFlag::BridgeHead)) != 0) {
		object->OnBridge = false;
	}
}

// Whether the cell's contents are on the bridge over it: a bridge head
// with the object more than two levels from the cell's.
inline bool Over_Bridge(ObjectClass const * object, CellClass const * cell, int levelHeight)
{
	if ((cell->Flags & static_cast<unsigned>(CellFlag::BridgeHead)) == 0) {
		return false;
	}
	int const apart = object->Location.Z / levelHeight - cell->Level; // +0xA4; +0x11B
	return (apart < 0 ? -apart : apart) > 2;
}

// The object's coordinate (slot 18) less the destination: its length as
// Math::Length gives it (the original inlines the sum of the squares and
// the root at some places; the same value).
template<class L>
int Distance_To_Destination(L const & loco)
{
	CoordStruct at;
	loco.LinkedTo->GetCoords(&at); // slot 18
	CoordStruct const & to = loco.MovingDestination; // +0x34
	return Math::Length(Vector3D<int>(at.X - to.X, at.Y - to.Y, at.Z - to.Z)); // 0x41C230, 0x41C380
}

// Close enough to the destination to stop for what blocks the way: nearer
// than CloseEnough, less than two levels from its height and not in a
// tunnel.
template<class L>
bool Near_Destination(L const & loco, int levelHeight)
{
	ObjectClass const * const object = loco.LinkedTo;
	if (Distance_To_Destination(loco) >= RulesClass::Instance->CloseEnough) { // +0x1718
		return false;
	}
	int const apart = loco.MovingDestination.Z - object->Location.Z; // +0x3C; +0xA4
	if ((apart < 0 ? -apart : apart) >= 2 * levelHeight) {
		return false;
	}
	return TargetCell(object->Location)->Land != LandType::Tunnel; // +0xEC
}

// 0x4B4890 / 0x6A3EC0 (and inline in the bodies below): with no queued
// destinations the destination is dropped (answering false); otherwise
// the motion is aborted and the answer is EnterIdleMode's.
template<class L>
bool Give_Up_Move(L & loco)
{
	FootClass * const foot = static_cast<FootClass *>(loco.LinkedTo); // +0x0C
	if (foot->unknown_abstract_array_588.Count == 0) { // +0x598
		foot->SetDestination(nullptr, true); // slot 288
		return false;
	}
	foot->AbortMotion();                     // 0x4DF0D0
	return foot->EnterIdleMode(false, true); // slot 289
}

// The end of Process (both copies): the wake on water, the speed dropped
// to 0 once nothing is left to drive to, and Is_Moving's answer.
template<Hull H, class L>
bool Process_Tail(L & loco, TrackGlobals const & g)
{
	FootClass * const foot = static_cast<FootClass *>(loco.LinkedTo);
	if (loco.Is_Moving_Now()) { // slot 32
		bool due;
		if constexpr (H == Hull::Drive) {
			due = Unsorted::CurrentFrame % 10 == 0;
		} else {
			// Every eighth frame, and not under water.
			due = Unsorted::CurrentFrame % 8 == 0 && !foot->GetTechnoType()->Underwater; // slot 33; +0xD69
		}
		// LIBRARY Delta6 DriveLocomotorMakesWake=, ShipLocomotorMakesWake= and
		// MakesWake= (Phobos 0.5), with Delta4 Wake= (Phobos 0.4).
		constexpr int kind = H == Hull::Drive ? Library::Delta6::WakeDrive : Library::Delta6::WakeShip;
		if (due && !foot->OnBridge && foot->GetCell()->Land == LandType::Water // +0x8C; slot 111; +0xEC
			&& (Library::Points ? Library::Delta6::Moving_Wake(foot, kind) : RulesClass::Instance->Wake) != nullptr) { // +0x94
			GameNew<AnimClass>(Library::Points ? Library::Delta6::Moving_Wake(foot, kind) : RulesClass::Instance->Wake,
				foot->Location, 0, 1, 0x600u, 0, false); // 0x421EA0
		}
	}
	// A speed over 0 (a NaN is not) with no destination, no coordinate
	// headed to and no path: stopped.
	if (Same(loco.MovingDestination, g.Zero) && Same(loco.HeadToCoord, g.Zero) && foot->PathDirections[0] == -1
		&& foot->SpeedPercentage > 0.0) { // +0x578
		foot->SetSpeedPercentage(0.0); // slot 337
	}
	return loco.Is_Moving(); // slot 4
}

// After a track step: the Drive copy also asks for a linked object.
template<Hull H, class L>
bool Still_There(L const & loco)
{
	ObjectClass const * const object = loco.LinkedTo; // +0x0C
	if constexpr (H == Hull::Drive) {
		if (object == nullptr) {
			return false;
		}
	}
	return object->IsAlive; // +0x90
}

// Slot 16 (0x4B0500 / 0x69FC10): a frame of driving. The slope under the
// vehicle is taken; a vehicle on a track drives it (Drive_Along_Track),
// starts the next one where it ended and drives on with what is left of
// the step; one off a track gives up a destination it has reached,
// waits while its body turns, asks for a destination's coordinate, gives
// up one in another zone, or starts a track and drives it. Then the wake
// and the speed (Process_Tail).
template<Hull H, class L>
bool Process(L & loco, TrackGlobals const & g)
{
	FootClass * const foot = static_cast<FootClass *>(loco.LinkedTo); // +0x0C
	CoordStruct const & zero = g.Zero;

	// A new slope: the body tips onto it over three frames (CDTimerClass::
	// Start on a stack timer copied whole; its clock word, uninitialized
	// there, is left alone here).
	int const ramp = foot->GetCell()->SlopeIndex; // slot 111; +0x11C
	if (ramp != loco.CurrentRamp) {               // +0x1C
		loco.PreviousRamp = loco.CurrentRamp;      // +0x20
		loco.CurrentRamp = ramp;
		loco.SlopeTimer.Start(3); // +0x24; 0x46B640
		loco.SlopeRate = 3;       // +0x30
	}

	if (loco.TrackNumber != -1 && loco.IsDriving) { // +0x58, +0x63
		if (loco.Drive_Along_Track(false) || !foot->IsAlive) {
			return false;
		}
		if (loco.TrackNumber != -1) {
			return Process_Tail<H>(loco, g);
		}
		if (!loco.Is_Moving() && foot->PathDirections[0] == -1) { // slot 4; +0x5E0
			return Process_Tail<H>(loco, g);
		}
		if (foot->WhatAmI() == AbstractType::Unit && static_cast<UnitClass *>(foot)->Unloading) { // +0x6D1
			return Process_Tail<H>(loco, g);
		}
		bool stop = false;
		if constexpr (H == Hull::Drive) {
			// A vehicle bound for an infantryman heads where he is going.
			if (foot->WhatAmI() == AbstractType::Unit && foot->Destination != nullptr // +0x5A4
				&& foot->Destination->WhatAmI() == AbstractType::Infantry) {
				CoordStruct there;
				foot->Destination->GetDestination(&there, foot); // slot 19
				if (!Same(there, loco.MovingDestination)) {
					loco.Move_To(there); // slot 17
				}
			}
		}
		loco.Start_Next_Track(stop, true, false);
		if (stop || !foot->IsAlive) {
			return false;
		}
		loco.Drive_Along_Track(true);
		if (!Still_There<H>(loco)) {
			return false;
		}
		return Process_Tail<H>(loco, g);
	}

	// Arrived: the cell aimed at is the one it stands in, or, guarding
	// with nothing to drive, the destination is where it stands. The
	// answer is false either way (the move given up inline, as 0x4B4890).
	AbstractClass * const destination = foot->Destination; // +0x5A4
	if (destination != nullptr && destination->WhatAmI() == AbstractType::Cell) {
		CellStruct here;
		foot->GetMapCoords(&here); // slot 110
		if (SameCell(here, static_cast<CellClass *>(destination)->MapCoords)) { // +0x24
			Give_Up_Move(loco);
			return false;
		}
	}
	if (foot->CurrentMission == Mission::Guard && !loco.IsDriving && !Same(loco.MovingDestination, zero) // +0xAC
		&& Same(foot->Location, loco.MovingDestination)) {
		Give_Up_Move(loco);
		return false;
	}

	if (foot->PrimaryFacing.IsRotating()) { // +0x388; 0x4C9480
		loco.IsRotating = true;             // +0x62
		return Process_Tail<H>(loco, g);
	}
	if (loco.IsRotating) {
		loco.IsRotating = false;
		foot->UpdatePosition(0); // slot 99
		if (!foot->IsAlive || foot->InLimbo || foot->IsFallingDown) { // +0x90, +0x81, +0x8D
			return false;
		}
	}
	if (foot->GetCurrentMission() == Mission::Guard && !loco.Is_Moving()) { // slot 97
		return Process_Tail<H>(loco, g);
	}
	if (foot->GetCurrentMission() == Mission::Unload) {
		return Process_Tail<H>(loco, g);
	}
	if (!loco.Is_Moving() && foot->PathDirections[0] == -1) {
		if (foot->IsSinking) { // +0x3CD
			Reset_Head(loco, zero);
			loco.movementspeed_50 = 0.0; // +0x50
		} else if (foot->Destination != nullptr) {
			CoordStruct there;
			foot->Destination->GetDestination(&there, foot);
			loco.Move_To(there);
		}
		return Process_Tail<H>(loco, g);
	}
	// Bound for a coordinate in another zone: given up.
	if (foot->IsInPlayfield && foot->GetCurrentMission() != Mission::Enter && loco.Is_Moving() // +0x3D5
		&& !foot->IsInSameZoneAsCoords(loco.MovingDestination)) { // slot 179
		Reset_Head(loco, zero);
		if (foot->unknown_abstract_array_588.Count == 0) {
			foot->SetDestination(nullptr, true);
		} else {
			foot->AbortMotion();
			if (foot->EnterIdleMode(false, true)) {
				return false;
			}
		}
		return Process_Tail<H>(loco, g);
	}
	bool stop = false;
	loco.Start_Next_Track(stop, true, false); // its answer is not used
	if (stop || !foot->IsAlive) {
		return false;
	}
	loco.Drive_Along_Track(false);
	if (!Still_There<H>(loco)) {
		return false;
	}
	return Process_Tail<H>(loco, g);
}

// 0x4B0F20 / 0x6A05F0: the track step. Off a track (and not entering a
// tunnel), or turning in place without a turret: nothing (the step's
// leftover cleared). The speed is set (accelerating vehicles speed up or
// slow down toward movementspeed_50, braking near the destination, sinking
// or crushing; a train's cars take the engine's), then the vehicle drives
// its track seven units a point, `again` meaning the frame's speed is not
// added once more. A path into a tunnel enters it. At the end of the track
// the vehicle stands at the coordinate headed to, idles at an arrived
// destination, and true answers that it went idle or left the map. Passing
// a track's jump point toward a turn it may take now, it jumps to that
// turn's track. What is left of the step moves it part of the way to the
// next point. False otherwise.
template<Hull H, class L>
bool Drive_Along_Track(L & loco, bool again, TrackGlobals const & g)
{
	FootClass * const foot = static_cast<FootClass *>(loco.LinkedTo); // +0x0C
	CoordStruct const & zero = g.Zero;

	if (((!loco.IsDriving || loco.TrackNumber == -1) && foot->PathDirections[0] != 8) // +0x63, +0x58; +0x5E0
		|| (loco.IsRotating && !foot->GetTechnoType()->Turret)) { // +0x62; slot 33; +0xCA1
		loco.SpeedAccum = 0; // +0x4C
		return false;
	}

	if (foot->GetTechnoType()->Accelerates) { // +0xDBD
		bool const free = !(foot->WhatAmI() == AbstractType::Unit && static_cast<UnitClass *>(foot)->Type->Passive); // +0x6C4, +0xE0C
		if (loco.TrackNumber < 0x40 && free) {
			// The distance left to the destination at its ground (or bridge)
			// height.
			CoordStruct goal = loco.MovingDestination; // +0x34
			int const bridge = (TargetCell(goal)->Flags & static_cast<unsigned>(CellFlag::BridgeHead)) != 0 ? g.BridgeHeight : 0;
			goal.Z = MapClass::Instance.GetZPos(goal) + bridge; // 0x578080
			CoordStruct const & at = foot->Location;            // +0x9C
			int const left = Math::Length(Vector3D<int>(at.X - goal.X, at.Y - goal.Y, at.Z - goal.Z)); // inline: 0x4CAC40, _ftol
			double speed = foot->SpeedPercentage; // +0x578
			TechnoTypeClass const * const type = foot->GetTechnoType();
			int fullSpeed;
			if constexpr (H == Hull::Drive) {
				fullSpeed = foot->GetDefaultSpeed(); // slot 227
			} else {
				fullSpeed = type->Speed; // +0x678
			}
			bool braking = false;
			if (left < type->SlowdownDistance) { // +0x2F8
				braking = true;
				double const slower = FPU::Chop_Subtract(speed, FPU::Chop_Multiply(static_cast<double>(fullSpeed), type->DecelerationFactor)); // +0x300
				speed = SlowestBraking > slower ? SlowestBraking : slower; // a NaN stays
			} else if (foot->IsSinking) { // +0x3CD
				double const slower = FPU::Chop_Subtract(speed, FPU::Chop_Multiply(static_cast<double>(fullSpeed), SinkingBrake));
				speed = SlowestSinking > slower ? SlowestSinking : slower;
				braking = true;
			}
			// LIBRARY Delta6 SkipCrushSlowdown= (Phobos 0.5): as when not
			// crushing.
			if (foot->IsCrushingSomething && !(Library::Points && Library::Delta6::Skip_Crush_Slowdown(foot))) { // +0x6B5
				// At most 0.2 while crushing (a NaN stays), kept as the speed
				// to reach as well. LIBRARY Delta4 CrushSlowdownMultiplier=
				// (Phobos 0.4; Delta 6 its [General] default).
				double const crawl = !(loco.movementspeed_50 >= (Library::Points ? Library::Delta6::Crush_Slowdown(foot, CrushingSpeed) : CrushingSpeed))
					? loco.movementspeed_50
					: (Library::Points ? Library::Delta6::Crush_Slowdown(foot, CrushingSpeed) : CrushingSpeed);
				loco.movementspeed_50 = crawl; // +0x50
				foot->SetSpeedPercentage(crawl); // slot 337
			} else if (braking) {
				foot->SetSpeedPercentage(speed);
			} else if (!(foot->SpeedPercentage >= loco.movementspeed_50)) {
				// Below the speed to reach (or a NaN): up by the
				// acceleration factor, to at most that speed.
				double const faster = FPU::Chop_Add(type->AccelerationFactor, foot->SpeedPercentage); // +0x308
				foot->SetSpeedPercentage(!(loco.movementspeed_50 >= faster) ? loco.movementspeed_50 : faster);
			} else if (foot->SpeedPercentage > loco.movementspeed_50) {
				double const slower = FPU::Chop_Subtract(foot->SpeedPercentage,
					FPU::Chop_Multiply(static_cast<double>(fullSpeed), type->DecelerationFactor));
				foot->SetSpeedPercentage(loco.movementspeed_50 > slower ? loco.movementspeed_50 : slower);
			}
			// A train's cars run at the engine's speed; a car that follows
			// itself ends the chain.
			if (foot->WhatAmI() == AbstractType::Unit) {
				UnitClass * car = static_cast<UnitClass *>(foot)->FollowerCar; // +0x6C8
				while (car != nullptr) {
					car->SetSpeedPercentage(foot->SpeedPercentage);
					car = car->FollowerCar;
					if (car == nullptr || car == car->FollowerCar) {
						break;
					}
				}
			}
		}
	} else {
		foot->SetSpeedPercentage(loco.movementspeed_50);
	}

	int const speedNow = foot->GetCurrentSpeed(); // slot 334, asked either way
	int step = (again ? 0 : speedNow) + loco.SpeedAccum;
	int const direction = foot->PathDirections[0];

	if (direction == 8 && loco.TrackNumber == -1) {
		// Into a tunnel: through its first face toward its exit.
		foot->Mark(MarkType::Up); // slot 73
		Reset_Head(loco, zero);
		int const tube = foot->GetCell()->TubeIndex; // slot 111; +0x116
		if (tube >= 0 && tube < TubeClass::Array.Count) {
			TubeClass const * const way = TubeClass::Array.Items[tube];
			CoordStruct const exit{way->ExitCell.X * 256 + 0x80, way->ExitCell.Y * 256 + 0x80, 0}; // +0x28
			loco.HeadToCoord = exit;
			Shift_Path(foot, 1);
			foot->TubeIndex = static_cast<signed char>(tube); // +0x684
			foot->TubeFaceIndex = 0;                          // +0x685
			CellStruct const& offset = Unsorted::AdjacentCell[way->Faces[0] & 7]; // +0x30
			CellStruct const first{static_cast<short>(way->EnterCell.X + offset.X), static_cast<short>(way->EnterCell.Y + offset.Y)}; // +0x24
			CoordStruct entry;
			MapClass::Instance.GetCellAt(first)->GetCellCoords(&entry); // 0x5657A0, 0x480A30
			foot->CurrentTunnelCoords = entry; // +0x568
			int const from = MapClass::Instance.GetZPos(foot->Location);
			int const to = MapClass::Instance.GetZPos(exit);
			foot->CurrentTunnelCoords.Z = (to - from) / way->FaceCount + from; // +0x570; +0x1C0
			loco.IsDriving = true;
			loco.TrackNumber = -1;
			return false;
		}
		foot->PathDirections[0] = -1;
		loco.TrackNumber = -1;
		// The coordinate headed to is set to the zero coordinate and then
		// compared with it: IsDriving stays as it was (the original's).
		loco.HeadToCoord = zero;
		return false;
	}

	if (step > 7) {
		TurnTrackType const * turn = &TurnTrack[loco.TrackNumber];
		int raw = loco.IsOnShortTrack ? turn->ShortTrackStructIndex : turn->NormalTrackStructIndex; // +0x60
		TrackType const * points = RawTrack[raw].TrackPoint;
		if (direction < -1 || direction > 8) {
			foot->PathDirections[0] = -1;
			return false;
		}
		// The path turns away from the facing this track ends in.
		bool turning = direction != 8 && direction != -1 && Facing8(static_cast<unsigned>(turn->Face & 0xFF) << 8) != direction;
		do {
			step -= 7;
			TrackType const point = points[loco.TrackIndex]; // +0x5C
			if (point.Point.X == 0 && point.Point.Y == 0 && loco.TrackIndex != 0) {
				// The end of the track. What is left of the step gains the
				// part of the last stretch not driven: 7 less 7/11 a lepton
				// of the distance (on the axes) still to the coordinate
				// headed to.
				int const offX = loco.HeadToCoord.X - foot->Location.X;
				int const offY = loco.HeadToCoord.Y - foot->Location.Y;
				int const apart = (offX < 0 ? -offX : offX) + (offY < 0 ? -offY : offY);
				step += FPU::Ftol(FPU::Chop_Multiply(FPU::Chop_Subtract(1.0, FPU::Chop_Multiply(static_cast<double>(apart), OneEleventh)), 7.0)); // 0x7E1718, 0x7E7FB0
				foot->FrozenStill = true;            // +0x6B6
				foot->IsWaitingBlockagePath = false; // +0x6B7
				CoordStruct const & head = loco.HeadToCoord;
				if (!SameCell(CellOfCoord(foot->Location.X, foot->Location.Y), CellOfCoord(head.X, head.Y))) {
					foot->Mark(MarkType::Up);
					foot->SetLocation(head); // slot 109
					foot->SetHeight(0);      // slot 115
					foot->Mark(MarkType::Down);
				} else {
					bool const onMap = foot->IsOnMap;
					foot->IsOnMap = false;
					foot->SetLocation(head);
					foot->SetHeight(0);
					foot->IsOnMap = onMap;
				}
				Reset_Head(loco, zero);
				loco.TrackNumber = -1;
				loco.TrackIndex = 0;
				// At the destination's cell and within two levels of the
				// height the object itself reports: arrived.
				bool arrived = false;
				if (foot->Destination != nullptr) {
					CoordStruct there;
					foot->Destination->GetDestination(&there, foot); // slot 19
					CellStruct here;
					foot->GetMapCoords(&here); // slot 110
					if (SameCell(here, CellOfCoord(there.X, there.Y))) {
						CoordStruct own;
						foot->GetDestination(&own, foot);
						int const apartZ = own.Z - loco.MovingDestination.Z; // +0x3C
						if ((apartZ < 0 ? -apartZ : apartZ) < 2 * g.LevelHeight) {
							arrived = true;
							loco.MovingDestination = zero;
							Reset_Head(loco, zero);
							loco.IsDriving = false;
						}
					}
				}
				foot->UpdatePosition(2); // slot 99
				ObjectClass const * const linked = loco.LinkedTo;
				if constexpr (H == Hull::Drive) {
					if (linked == nullptr) {
						return true;
					}
				}
				if (!linked->IsAlive || linked->InLimbo || linked->IsFallingDown) {
					return true;
				}
				if (arrived) {
					foot->AbortMotion();
					foot->PathDirections[0] = -1;
					if (foot->GetCurrentMission() == Mission::Move && foot->EnterIdleMode(false, true)) {
						return true;
					}
				}
				if (foot->TryEnterIdle()) { // slot 321
					return true;
				}
				if (!foot->IsAlive) {
					return false;
				}
				break;
			}

			if (foot->IsStandingStill()) { // slot 48
				CoordStruct const at = foot->Location;
				foot->UnmarkAllOccupationBits(at); // slot 61
				foot->FrozenStill = false;
				foot->IsWaitingBlockagePath = false;
			}
			// The cell of the point before (or where the object stands at
			// the start of the track).
			CellStruct before;
			if (loco.TrackIndex == 0) {
				foot->GetMapCoords(&before);
			} else {
				TrackType const & last = points[loco.TrackIndex - 1];
				int lastFace = last.Face;
				Point2D const at = loco.Track_Point_Coord(last.Point, lastFace); // 0x4B4780 / 0x6A3DB0
				before = CellOfCoord(at.X, at.Y);
			}
			int face = point.Face;
			Point2D const target = loco.Track_Point_Coord(point.Point, face);
			// Location plus the offset to the point: the point, at the
			// object's height.
			CoordStruct const next{target.X, target.Y, foot->Location.Z};
			CellStruct const nextCell = CellOfCoord(next.X, next.Y);
			if (SameCell(nextCell, CellOfCoord(foot->Location.X, foot->Location.Y))) {
				Place_Quietly(foot, next);
			} else {
				foot->Mark(MarkType::Up);
				foot->SetLocation(next);
				CellClass * const from = MapClass::Instance.GetCellAt(before);   // 0x5657A0
				CellClass * const into = MapClass::Instance.GetCellAt(nextCell);
				Cross_Bridge(foot, from, into);
				// A train's engine wrecks what it cannot crush in the cell it
				// enters (on the bridge or under it), taking 20 itself for
				// each.
				if (foot->GetTechnoType()->IsTrain && !static_cast<UnitClass *>(foot)->IsFollowerCar) { // +0xC94; +0x6D0
					ObjectClass * object;
					if (!foot->OnBridge && foot->Location.Z < MapClass::Instance.GetZPos(foot->Location) + g.BridgeHeight) {
						object = into->FirstObject; // +0xE4
					} else {
						object = into->AltObject;   // +0xE8
					}
					while (object != nullptr) {
						ObjectClass * const following = object->NextObject; // +0x30
						if (!object->IsCrushable(foot)) { // 0x5F6CD0
							int damage = 10000;
							object->ReceiveDamage(&damage, 0, RulesClass::Instance->C4Warhead, nullptr, true, true, nullptr); // slot 91; +0xFA8
							int recoil = 20;
							foot->ReceiveDamage(&recoil, 0, RulesClass::Instance->C4Warhead, nullptr, true, false, nullptr);
						}
						object = following;
					}
				}
				if (!foot->IsAlive) {
					return false;
				}
				foot->Mark(MarkType::Down);
				int const overlay = into->OverlayTypeIndex; // +0x44
				if (overlay != -1 && loco.IsRocking) { // +0x64
					OverlayTypeClass const * const kind = OverlayTypeClass::ArrayItems[overlay]; // 0xA83D84
					TechnoTypeClass const * const type = foot->GetTechnoType();
					if constexpr (H == Hull::Drive) {
						// Over a wall it crushes: the body rocks.
						// LIBRARY Delta4 TiltsWhenCrushes.Overlays=,
						// CrushForwardTiltPerFrame= (Phobos 0.4).
						if ((type->Crusher || foot->HasAbility(0x11)) && kind->Wall // +0xD28; 0x70D0D0; +0x2A8
							&& (Library::Points ? Library::Delta4::Tilts_When_Crushing(foot, false, foot->GetTechnoType()->TiltsWhenCrushes)
												: foot->GetTechnoType()->TiltsWhenCrushes)) { // +0xD2B
							foot->RockingForwardsPerFrame = Library::Points ? Library::Delta4::Crush_Tilt(foot, -0.05f) : -0.05f; // +0x334 (0xBD4CCCCD)
						}
					} else {
						// Over the first overlay type: crushing.
						if ((type->Crusher || foot->HasAbility(0x11)) && kind->ArrayIndex == 0) { // +0x294
							foot->IsCrushingSomething = true;
							if (Library::Points ? Library::Delta4::Tilts_When_Crushing(foot, false, foot->GetTechnoType()->TiltsWhenCrushes)
												: foot->GetTechnoType()->TiltsWhenCrushes) {
								foot->RockingForwardsPerFrame = Library::Points ? Library::Delta4::Crush_Tilt(foot, -0.02f) : -0.02f; // 0xBCA3D70A
							}
						}
					}
				}
				if constexpr (H == Hull::Drive) {
					// Over a vehicle, moving as one that crushes (zone 12).
					if (loco.IsRocking && into->GetUnit(false) != nullptr // 0x47EBA0
						&& foot->GetTechnoType()->MovementZone == 0xC) { // +0x5B4
						foot->IsCrushingSomething = true;
						// LIBRARY Delta4 TiltsWhenCrushes.Vehicles= (Phobos 0.4).
						if (Library::Points ? Library::Delta4::Tilts_When_Crushing(foot, true, foot->GetTechnoType()->TiltsWhenCrushes)
											: foot->GetTechnoType()->TiltsWhenCrushes) {
							foot->RockingForwardsPerFrame = Library::Points ? Library::Delta4::Crush_Tilt(foot, -0.05f) : -0.05f;
						}
					}
				}
			}

			if (!foot->IsAlive) {
				return false;
			}
			{
				bool const onMap = foot->IsOnMap;
				foot->IsOnMap = false;
				foot->SetHeight(0);
				foot->IsOnMap = onMap;
			}
			foot->PrimaryFacing.SetCurrent(DirStruct{static_cast<unsigned short>((face & 0xFF) << 8), 0}); // +0x388; 0x4C9300
			// Past the point where the track enters its next cell: the
			// cell left is free.
			if (loco.TrackIndex != 0 && RawTrack[raw].CellIndex == loco.TrackIndex) {
				CoordStruct const at = foot->Location;
				foot->UnmarkAllOccupationBits(at);
			}
			// At the jump point of the track, turning: onto the track of the
			// turn from this track's facing to the path's, when that track
			// has an entry.
			if (direction != 8 && direction != -1 && turning && RawTrack[raw].JumpIndex == loco.TrackIndex && loco.TrackIndex != 0) {
				int const jump = direction + Facing8(static_cast<unsigned>(turn->Face & 0xFF) << 8) * 8;
				TurnTrackType const * const other = &TurnTrack[jump];
				if (other->NormalTrackStructIndex != 0 && RawTrack[static_cast<int>(other->NormalTrackStructIndex)].EntryIndex != 0) {
					double const speed = foot->SpeedPercentage;
					Point2D const & offset = Unsorted::AdjacentCoord[direction & 7];
					CoordStruct const ahead{loco.HeadToCoord.X + offset.X, loco.HeadToCoord.Y + offset.Y, loco.HeadToCoord.Z};
					CellStruct const aheadCell = CellOfCoord(ahead.X, ahead.Y);
					int const level = foot->GetCellLevel(); // 0x5F5F00
					int const move = foot->IsCellOccupied(MapClass::Instance.GetCellAt(aheadCell), static_cast<FacingType>(direction), level, nullptr, true); // slot 107
					switch (move) {
					case 0:
					case 2:
						// Taken by vehicles of passive types and by other
						// feet only.
						if (foot->WhatAmI() != AbstractType::Unit || static_cast<UnitClass *>(foot)->Type->Passive) {
							loco.IsOnShortTrack = false;
							loco.TrackNumber = jump;
							turn = other;
							turning = false;
							raw = other->NormalTrackStructIndex;
							loco.TrackIndex = RawTrack[raw].EntryIndex - 1;
							points = RawTrack[raw].TrackPoint;
							Reset_Head(loco, zero);
							loco.IsDriving = true;
							foot->UpdatePosition(2);
							loco.IsDriving = false;
							if (!foot->IsAlive || foot->InLimbo || foot->IsFallingDown) {
								return false;
							}
							Reset_Head(loco, zero);
							if (!Same(ahead, zero)) {
								loco.IsDriving = true;
								loco.HeadToCoord = ahead;
								if (TargetCell(ahead)->CollectCrate(foot) && !foot->InLimbo) { // 0x481A00
									loco.Mark_Track_Occupation(ahead, MarkType::Down); // 0x4B0AD0 / 0x6A01A0
									foot->SetSpeedPercentage(speed);
									Shift_Path(foot, 1);
								} else if (foot->IsAlive) {
									loco.HeadToCoord = zero;
									loco.IsDriving = false;
								}
							}
						}
						break;
					case 1:
						TargetCell(ahead)->RevealCellObjects(); // 0x483480
						break;
					case 3:
						MapClass::Instance.MakeTraversable(foot, aheadCell); // 0x578AD0
						break;
					case 6:
						// Scattered: the cell headed to, not the one ahead (the
						// original's); the contents of the bridge when the cell
						// ahead is a bridge head away from the vehicle's level.
						TargetCell(loco.HeadToCoord)->ScatterContent(zero, true, true, Over_Bridge(foot, TargetCell(ahead), g.LevelHeight)); // 0x481670
						break;
					default:
						break;
					}
				}
			}
			++loco.TrackIndex;
		} while (step > 7);
	}

	// What is left of the step: part of the way to the next point.
	loco.SpeedAccum = step;
	if (step <= 0 || loco.TrackNumber <= -1) {
		return false;
	}
	TurnTrackType const & turnNow = TurnTrack[loco.TrackNumber];
	int const rawNow = loco.IsOnShortTrack ? turnNow.ShortTrackStructIndex : turnNow.NormalTrackStructIndex;
	TrackType const & point = RawTrack[rawNow].TrackPoint[loco.TrackIndex];
	if (point.Point.X == 0 && point.Point.Y == 0 && loco.TrackIndex != 0) {
		return false;
	}
	CoordStruct const start = foot->Location;
	int face = point.Face;
	Point2D const target = loco.Track_Point_Coord(point.Point, face);
	CoordStruct const delta{target.X - start.X, target.Y - start.Y, 0};
	CoordStruct const next{start.X + delta.X, start.Y + delta.Y, start.Z};
	CellClass * const nextCell = TargetCell(next);
	// The leftover sevenths of the way, as a float.
	float const share = FPU::Chop_To_Float(FPU::Chop_Multiply(static_cast<double>(loco.SpeedAccum), OneSeventh));
	CoordStruct const none{0, 0, 0};
	CoordStruct part;
	LerpCoords(&part, &none, &delta, share); // 0x75F540
	CoordStruct const between{start.X + part.X, start.Y + part.Y, start.Z + part.Z};
	CellClass * const startCell = TargetCell(start);
	CellClass * const betweenCell = TargetCell(between);
	// Between the two cells: there; else the next point after more than
	// three units, or where it stands.
	CoordStruct place = foot->Location;
	if (betweenCell == nextCell || betweenCell == startCell) {
		place = between;
	} else if (loco.SpeedAccum > 3) {
		place = next;
	}
	CellClass * const placeCell = TargetCell(place);
	if (SameCell(CellOfCoord(foot->Location.X, foot->Location.Y), CellOfCoord(place.X, place.Y))) {
		Place_Quietly(foot, place);
		return false;
	}
	foot->Mark(MarkType::Up);
	foot->SetLocation(place);
	Cross_Bridge(foot, startCell, placeCell);
	foot->Mark(MarkType::Down);
	return false;
}

// What lies in the cell a step leads into when it answered 6 (a temporary
// blocker): an allied techno (not for a train) makes a vehicle near its
// destination give the move up (the answer then: 1 for true, 0 for false);
// otherwise the contents are scattered. -1: go on.
template<class L>
int Clear_The_Way(L & loco, CellStruct const & cellAt, TrackGlobals const & g)
{
	FootClass * const foot = static_cast<FootClass *>(loco.LinkedTo);
	CellClass * const cell = MapClass::Instance.GetCellAt(cellAt);
	CoordStruct const centre{cellAt.X * 256 + 0x80, cellAt.Y * 256 + 0x80, 0};
	bool const above = foot->Location.Z > MapClass::Instance.GetZPos(centre) + 2 * g.LevelHeight;
	ObjectClass * const techno = cell->FindTechnoNearestTo(Point2D{0, 0}, above, nullptr); // 0x47C3D0
	if (techno == nullptr || !foot->Owner->IsAlliedWith(techno) || foot->GetTechnoType()->IsTrain) { // +0x21C; 0x4F9A90
		return -1;
	}
	if (Distance_To_Destination(loco) < RulesClass::Instance->CloseEnough && !foot->HasAnyLink() // 0x65AE30
		&& [&] {
			int const apart = loco.MovingDestination.Z - foot->Location.Z;
			return (apart < 0 ? -apart : apart) < 2 * g.LevelHeight;
		}()
		&& TargetCell(foot->Location)->Land != LandType::Tunnel) {
		Reset_Head(loco, g.Zero);
		return Give_Up_Move(loco) ? 1 : 0;
	}
	cell->ScatterContent(g.Zero, true, true, Over_Bridge(foot, cell, g.LevelHeight));
	return -1;
}

// After a failed path search (and the waits it allows) or a reached
// destination: a target out of reach while standing is dropped, the
// coordinate headed to and the track too.
template<class L>
bool Finish_Track(L & loco, CoordStruct const & zero)
{
	FootClass * const foot = static_cast<FootClass *>(loco.LinkedTo);
	if (!loco.Is_Moving() && foot->Target != nullptr && !foot->IsCloseEnoughToAttack(foot->Target)) { // +0x2B4; slot 235
		foot->IsScanLimited = true; // +0x688
		if (foot->Team != nullptr) {
			foot->Team->ScanLimit(); // 0x6EC3A0
		}
		foot->SetTarget(nullptr); // slot 242
	}
	Reset_Head(loco, zero);
	loco.TrackNumber = -1;
	loco.IsTurretLockedDown = false; // +0x61
	return false;
}

// 0x4B2630 / 0x6A1C80: the start of the next track. With nothing to do,
// the turret is unlocked (and a moving foot idles, `stop` its answer).
// Warped, launching spawns, under EMP or paralyzed: nothing yet. A path
// to a vehicle or infantryman is cut where it reaches it. Without a path,
// one is looked for once the path delay runs out (a failed search waits
// PathWaitTimes, then gives the move up; a found one clears or scatters
// the first cell). Then the first step: a closed door, a gate or a body
// still to turn answer true (trying again next frame); the cell is asked
// whether the vehicle may enter (a blocked one is opened, revealed,
// scattered, attacked, waited for or searched around, `retry` allowing
// one more try with a new path), and a free one sets the speed for its
// ground and slope, picks the turn track toward the next step (straight
// on to crush, or with `straight`) and, for a track over two cells, the
// second cell too. The vehicle then heads for the end of the track.
template<Hull H, class L>
bool Start_Next_Track(L & loco, bool & stop, bool retry, bool straight, TrackGlobals const & g)
{
	FootClass * const foot = static_cast<FootClass *>(loco.LinkedTo); // +0x0C
	CoordStruct const & zero = g.Zero;
	CoordStruct const & goal = loco.MovingDestination; // +0x34
	int direction = foot->PathDirections[0]; // +0x5E0

	if (!loco.Is_Moving() && direction == -1) { // slot 4
		loco.IsTurretLockedDown = false;
		Reset_Head(loco, zero);
		if (foot->GetCurrentMission() == Mission::Move) { // slot 97
			stop = foot->EnterIdleMode(false, true);
		}
		return false;
	}
	if (Same(goal, zero)) {
		return false;
	}
	auto const launching = [foot] {
		return foot->SpawnManager != nullptr && foot->SpawnManager->CountLaunchingSpawns() != 0; // +0x2D0; 0x6B7D80
	};
	if constexpr (H == Hull::Drive) {
		if (foot->IsBeingWarpedOut() || foot->IsWarpingIn()) { // slots 117, 118
			return false;
		}
		if (launching()) {
			return true;
		}
	} else {
		if (launching()) {
			return true;
		}
		if (foot->IsBeingWarpedOut() || foot->IsWarpingIn()) {
			return false;
		}
	}
	if (foot->IsUnderEMP() || foot->IsParalyzed()) { // slots 223, 224
		return true;
	}

	if (direction != -1) {
		// Bound for a vehicle or an infantryman: the path ends where it
		// reaches him (a cell a step).
		if ((foot->Destination != nullptr && foot->Destination->WhatAmI() == AbstractType::Unit)
			|| (foot->Destination != nullptr && foot->Destination->WhatAmI() == AbstractType::Infantry)) {
			int const steps = Distance_To_Destination(loco) / 256;
			if (steps < 24) {
				foot->PathDirections[steps] = -1;
				direction = foot->PathDirections[0];
			}
		}
	}

	if (direction == -1) {
		if (foot->PathDelayTimer.GetTimeLeft() != 0) { // +0x640, inline
			return false;
		}
		// The clock word of the timer gets an uninitialized stack word in
		// the original; left alone here.
		foot->PathDelayTimer.Start(FPU::Ftol(FPU::Chop_Multiply(RulesClass::Instance->PathDelay, PathDelayFrames))); // +0x1760
		bool const found = foot->UpdatePathfinding(CellOfCoord(goal.X, goal.Y), 0, 0); // 0x4D3920
		if (!found) {
			if (loco.LinkedTo == nullptr) {
				stop = true;
				return false;
			}
			if (!foot->IsInSameZoneAsCoords(goal)) { // slot 179
				foot->SetDestination(nullptr, true);
				return false;
			}
			if (Same(goal, zero)) {
				return false;
			}
			// Close to a destination while moving or guarding an area:
			// given up there.
			if (!foot->IsEntering() && Distance_To_Destination(loco) < RulesClass::Instance->CloseEnough // 0x4DA2A0
				&& (foot->GetCurrentMission() == Mission::Move || foot->GetCurrentMission() == Mission::Area_Guard)) {
				Reset_Head(loco, zero);
				if (foot->unknown_abstract_array_588.Count == 0) {
					foot->SetDestination(nullptr, true);
				} else {
					foot->AbortMotion();
					if (foot->EnterIdleMode(false, true)) {
						return true;
					}
				}
				if (!foot->IsAlive) {
					return false;
				}
				return Finish_Track(loco, zero);
			}
			// The cell the body faces: a closed gate is opened, the way
			// cleared.
			CoordStruct at;
			foot->GetCoords(&at); // slot 18
			CellStruct const& offset = Unsorted::AdjacentCell[Facing8(foot->PrimaryFacing.Current().Raw)]; // 0x4C93D0
			CellStruct const ahead{static_cast<short>(CellOf(at.X) + offset.X), static_cast<short>(CellOf(at.Y) + offset.Y)};
			if (MapClass::Instance.IsWithinUsableArea(ahead, true)) { // 0x578460
				int const facing = Facing8(foot->PrimaryFacing.Current().Raw);
				int const level = foot->GetCellLevel();
				int const move = foot->IsCellOccupied(MapClass::Instance.GetCellAt(ahead), static_cast<FacingType>(facing), level, nullptr, true);
				if (move == 3) {
					MapClass::Instance.MakeTraversable(foot, ahead);
				} else if (move == 6) {
					int const said = Clear_The_Way(loco, ahead, g);
					if (said >= 0) {
						return said != 0;
					}
				}
			}
			if (foot->PathWaitTimes > 0) { // +0x64C
				--foot->PathWaitTimes;
				return Finish_Track(loco, zero);
			}
			Reset_Head(loco, zero);
			if (foot->unknown_abstract_array_588.Count == 0) {
				foot->SetDestination(nullptr, true);
			} else {
				foot->AbortMotion();
				if (foot->EnterIdleMode(false, true)) {
					return true;
				}
			}
			if (!foot->IsAlive) {
				return false;
			}
			if (foot->ShouldScanForTarget) { // +0x68A
				VocClass::PlayGlobal(RulesClass::Instance->ScoldSound, 0x2000, 1.0f, nullptr); // 0x750920; +0x700
			}
			foot->ShouldScanForTarget = false;
			return Finish_Track(loco, zero);
		}
		// A path: its first cell is opened or cleared.
		if (foot->PathDirections[0] == 8) {
			return false;
		}
		CoordStruct at;
		foot->GetCoords(&at);
		CellStruct const& offset = Unsorted::AdjacentCell[foot->PathDirections[0] & 7];
		CellStruct const ahead{static_cast<short>(CellOf(at.X) + offset.X), static_cast<short>(CellOf(at.Y) + offset.Y)};
		if (MapClass::Instance.IsWithinUsableArea(ahead, true)) {
			int const level = foot->GetCellLevel();
			int const move = foot->IsCellOccupied(MapClass::Instance.GetCellAt(ahead), static_cast<FacingType>(foot->PathDirections[0]), level, nullptr, true);
			if (move == 3) {
				MapClass::Instance.MakeTraversable(foot, ahead);
			} else if (move == 6) {
				int const said = Clear_The_Way(loco, ahead, g);
				if (said >= 0) {
					return said != 0;
				}
			}
		}
		foot->PathWaitTimes = 10;
		direction = foot->PathDirections[0];
	}

	if (direction == 8) {
		return false;
	}
	// The first step.
	Point2D const & step = Unsorted::AdjacentCoord[direction & 7];
	CoordStruct next{foot->Location.X + step.X, foot->Location.Y + step.Y, foot->Location.Z}; // 0x41C230
	int const level = TargetCell(foot->Location)->Level + (foot->OnBridge ? 4 : 0);
	// Onto or off a bridge head's level.
	bool const nextHead = (TargetCell(next)->Flags & static_cast<unsigned>(CellFlag::BridgeHead)) != 0;
	if (nextHead != foot->OnBridge) {
		foot->unknown_bool_68B = true; // +0x68B
	}
	if (!foot->IsDoorClosed()) { // slot 167
		return true;
	}
	CellStruct nextCell = CellOfCoord(next.X, next.Y);
	if (!MapClass::Instance.MakeTraversable(foot, nextCell)) {
		return true;
	}
	// The body faces the step first.
	unsigned short const toward = static_cast<unsigned short>(direction << 13);
	if (foot->PrimaryFacing.Current().Raw != toward) {
		loco.Do_Turn(DirStruct{toward, 0}); // slot 19
		return true;
	}
	CellClass * const cell = MapClass::Instance.GetCellAt(nextCell);
	bool crush = false;
	foot->Mark(MarkType::Up);
	int move = foot->IsCellOccupied(cell, static_cast<FacingType>(direction), level, nullptr, true); // slot 107
	foot->Mark(MarkType::Down);
	// A train goes through all but 7; a crusher through what it may crush
	// on the cell of overlay type 0 (the original tests the index for 0,
	// not for -1).
	if (move < 7 && foot->GetTechnoType()->IsTrain) {
		move = 0;
	} else if ((move == 5 || move == 4) && foot->GetTechnoType()->Crusher && cell->OverlayTypeIndex == 0) {
		move = 0;
	}
	int const overlay = cell->OverlayTypeIndex;
	if (overlay != -1 && move == 0) {
		OverlayTypeClass const * const kind = OverlayTypeClass::ArrayItems[overlay];
		if (kind->Crushable) { // +0x22D
			crush = true;
		} else if (kind->Wall && foot->GetTechnoType()->MovementZone == 0xC) {
			crush = true;
		}
	}

	if (move != 0) {
		switch (move) {
		case 3:
			MapClass::Instance.MakeTraversable(foot, nextCell);
			break;
		case 6:
			if (foot->GetTechnoType()->IsTrain) {
				break;
			}
			if (retry) {
				foot->PathDirections[0] = -1;
				foot->PathDelayTimer.Start(0);
				return loco.Start_Next_Track(stop, false, false);
			}
			if (Near_Destination(loco, g.LevelHeight)) {
				Reset_Head(loco, zero);
				if (foot->unknown_abstract_array_588.Count == 0) {
					foot->SetDestination(nullptr, true);
				} else {
					foot->AbortMotion();
					if (foot->EnterIdleMode(false, true)) {
						return true;
					}
				}
			} else {
				CellClass * const there = MapClass::Instance.GetCellAt(nextCell);
				there->ScatterContent(zero, true, true, Over_Bridge(foot, MapClass::Instance.GetCellAt(nextCell), g.LevelHeight));
			}
			break;
		case 1:
			MapClass::Instance.GetCellAt(nextCell)->RevealCellObjects();
			if (retry) {
				foot->PathDirections[0] = -1;
				return loco.Start_Next_Track(stop, false, false);
			}
			Reset_Head(loco, zero);
			return Give_Up_Move(loco);
		default:
			break;
		}
		Reset_Head(loco, zero);
		bool scold = true;
		if (move == 2) {
			// Blocked by a moving object: wait BlockagePathDelay, then
			// search again (around the blockage once that wait is over).
			if (!foot->IsWaitingBlockagePath) { // +0x6B7
				foot->IsWaitingBlockagePath = true;
				foot->BlockagePathTimer.Start(RulesClass::Instance->BlockagePathDelay); // +0x668; +0x1768
			}
			if (foot->PathDelayTimer.GetTimeLeft() == 0) {
				bool const waited = foot->IsWaitingBlockagePath && foot->BlockagePathTimer.GetTimeLeft() == 0;
				bool const found = foot->UpdatePathfinding(CellOfCoord(goal.X, goal.Y), 0, waited ? 2 : 1);
				if (loco.LinkedTo == nullptr) {
					stop = true;
					return false;
				}
				if (!found && !foot->IsInSameZoneAsCoords(goal)) {
					foot->SetDestination(nullptr, true);
					return false;
				}
				foot->PathDelayTimer.Start(FPU::Ftol(FPU::Chop_Multiply(RulesClass::Instance->PathDelay, PathDelayFrames)));
				return true;
			}
		} else if (move == 5 || move == 4) {
			// Blocked by something to destroy: attacked, unless allied; a
			// wall too.
			if (retry) {
				foot->PathDirections[0] = -1;
				foot->PathDelayTimer.Start(0);
				return loco.Start_Next_Track(stop, false, false);
			}
			CoordStruct const corner{0, 0, 0};
			if (MapClass::Instance.GetCellAt(nextCell)->GetSomeObject(corner, false) != nullptr) { // 0x47C5A0
				if (!foot->Owner->IsAlliedWith(MapClass::Instance.GetCellAt(nextCell)->GetSomeObject(corner, false))) {
					foot->Override_Mission(Mission::Attack, MapClass::Instance.GetCellAt(nextCell)->GetSomeObject(corner, false), nullptr); // slot 125
				}
			} else {
				CellClass * const there = MapClass::Instance.GetCellAt(nextCell);
				if (there->OverlayTypeIndex != -1 && OverlayTypeClass::ArrayItems[MapClass::Instance.GetCellAt(nextCell)->OverlayTypeIndex]->Wall) {
					foot->Override_Mission(Mission::Attack, MapClass::Instance.GetCellAt(nextCell), nullptr);
				}
			}
			scold = false;
		}
		if (scold && foot->ShouldScanForTarget) {
			VocClass::PlayGlobal(RulesClass::Instance->ScoldSound, 0x2000, 1.0f, nullptr);
		}
		if (move == 7) {
			if (retry) {
				foot->PathDirections[0] = -1;
				foot->PathDelayTimer.Start(0);
				return loco.Start_Next_Track(stop, false, false);
			}
			Reset_Head(loco, zero);
			return Give_Up_Move(loco);
		}
		foot->ShouldScanForTarget = false;
		loco.TrackNumber = -1;
		return true;
	}

	// Free: the speed for its ground. A cell two or more levels from the
	// vehicle's (a bridge over it) counts as road at the vehicle's level.
	int nextLevel;
	LandType land;
	if (std::abs(level - MapClass::Instance.GetCellAt(nextCell)->Level) >= 2) {
		nextLevel = level;
		land = LandType::Road;
	} else {
		nextLevel = MapClass::Instance.GetCellAt(nextCell)->Level;
		land = MapClass::Instance.GetCellAt(nextCell)->Land;
	}
	int const speedType = foot->GetTechnoType()->SpeedType; // +0x67C
	double factor = GroundType::Array[static_cast<int>(land)].Cost[speedType]; // 0x89EA40
	if (factor > 1.0) {
		factor = 1.0;
	}
	CoordStruct centre;
	MapClass::Instance.GetCellAt(nextCell)->GetCellCoords(&centre); // 0x480A30
	int const there = MapClass::Instance.GetZPos(centre);
	int const here = MapClass::Instance.GetZPos(foot->Location);
	if (there > here) {
		if (foot->WhatAmI() == AbstractType::Unit) {
			RulesClass const * const rules = RulesClass::Instance;
			factor = FPU::Chop_Multiply(factor, foot->GetTechnoType()->SpeedType == 1 ? rules->TrackedUphill : rules->WheeledUphill); // +0x768, +0x778
		}
	} else if (there < here) {
		if (foot->WhatAmI() == AbstractType::Unit) {
			RulesClass const * const rules = RulesClass::Instance;
			factor = FPU::Chop_Multiply(factor, foot->GetTechnoType()->SpeedType == 1 ? rules->TrackedDownhill : rules->WheeledDownhill); // +0x770, +0x780
		}
	}
	if (!(factor < 0.0) && !(factor > 0.0)) { // 0 or a NaN
		factor = 0.5;
	}
	if (!(foot->GetHealthPercentage() > RulesClass::Instance->ConditionYellow)) { // 0x5F5C60; +0x1700
		// LIBRARY Delta6 DamagedSpeed= (Phobos 0.5).
		factor = FPU::Chop_Multiply(factor, Library::Points
			? Library::Delta6::Damaged_Speed(foot->GetTechnoType(), DamagedSpeed) : DamagedSpeed);
	}
	if (loco.TrackNumber < 0x40) {
		loco.movementspeed_50 = factor;
	} else if (factor < foot->SpeedPercentage || factor > foot->SpeedPercentage) {
		foot->SetSpeedPercentage(factor);
	}
	foot->TryCrushCell(nextCell, true); // slot 333

	// The step after: the turn track goes from this step's facing to that
	// one's. Far from the destination without one, the path is searched
	// again first.
	int second = foot->PathDirections[1]; // +0x5E4
	if (second == -1) {
		if (Distance_To_Destination(loco) > 0x200) {
			bool const train = foot->GetTechnoType()->IsTrain;
			if (!foot->UpdatePathfinding(CellOfCoord(goal.X, goal.Y), train ? 1 : 0, 0)) {
				if (loco.LinkedTo == nullptr) {
					stop = true;
					return false;
				}
				if (!foot->IsInSameZoneAsCoords(goal)) {
					foot->SetDestination(nullptr, true);
				}
			}
			second = foot->PathDirections[1];
		} else {
			second = direction;
		}
	}
	if (second == 8 || second == -1 || straight) {
		second = direction;
	}
	// Straight on to crush what lies in this cell or the one after.
	bool crushNext = false;
	if (CellClass * const beyond = cell->GetNeighbourCell(static_cast<FacingType>(second))) { // 0x481810
		if (beyond->OverlayTypeIndex != -1) {
			OverlayTypeClass const * const kind = OverlayTypeClass::ArrayItems[beyond->OverlayTypeIndex];
			if (kind->Crushable || (kind->Wall && foot->GetTechnoType()->MovementZone == 0xC)) {
				crushNext = true;
			} else if constexpr (H == Hull::Drive) {
				if (foot->GetTechnoType()->MovementZone == 0xC && beyond->GetUnit(false) != nullptr) {
					crushNext = true;
				}
			}
		}
	}
	if (crushNext || crush) {
		second = direction;
		loco.IsRocking = true; // +0x64
	} else {
		loco.IsRocking = false;
	}
	loco.TrackNumber = second + direction * 8;
	loco.IsOnShortTrack = false;
	if (TurnTrack[loco.TrackNumber].NormalTrackStructIndex == 0) {
		loco.TrackNumber = direction * 9; // straight on
	}

	if ((TurnTrack[loco.TrackNumber].Flag & 8) != 0) {
		// A track over two cells: the second cell is asked too (after the
		// crate in the first).
		int moveOn;
		if (!MapClass::Instance.GetCellAt(nextCell)->CollectCrate(foot) && !foot->InLimbo) {
			moveOn = 7;
			if (!foot->IsAlive) {
				return false;
			}
		} else {
			if (!foot->IsAlive) {
				return false;
			}
			Point2D const & further = Unsorted::AdjacentCoord[second & 7];
			next.X += further.X;
			next.Y += further.Y;
			nextCell = CellOfCoord(next.X, next.Y);
			moveOn = foot->IsCellOccupied(MapClass::Instance.GetCellAt(nextCell), static_cast<FacingType>(second), nextLevel, nullptr, true);
			if (moveOn < 7 && foot->GetTechnoType()->IsTrain) {
				moveOn = 0;
			} else if ((moveOn == 4 || moveOn == 5) && foot->GetTechnoType()->Crusher
				&& MapClass::Instance.GetCellAt(nextCell)->OverlayTypeIndex == 0) {
				moveOn = 0;
			}
		}
		if (!foot->IsAlive) {
			return false;
		}
		if (moveOn == 0) {
			Shift_Path(foot, 2);
			foot->unknown_bool_68B = true;
		} else {
			switch (moveOn) {
			case 3:
				MapClass::Instance.MakeTraversable(foot, nextCell);
				break;
			case 2:
				return loco.Start_Next_Track(stop, retry, true);
			case 6:
				if (foot->GetTechnoType()->IsTrain) {
					break;
				}
				if (retry) {
					foot->PathDirections[0] = -1;
					foot->PathDelayTimer.Start(0);
					return loco.Start_Next_Track(stop, false, false);
				}
				if (Near_Destination(loco, g.LevelHeight)) {
					Reset_Head(loco, zero);
					if (foot->unknown_abstract_array_588.Count == 0) {
						foot->SetDestination(nullptr, true);
					} else {
						foot->AbortMotion();
						if (foot->EnterIdleMode(false, true)) {
							return true;
						}
					}
				} else {
					CellClass * const there = MapClass::Instance.GetCellAt(nextCell);
					there->ScatterContent(zero, true, true, Over_Bridge(foot, there, g.LevelHeight));
				}
				break;
			case 1:
				MapClass::Instance.GetCellAt(nextCell)->RevealCellObjects();
				if (retry) {
					foot->PathDirections[0] = -1;
					return loco.Start_Next_Track(stop, false, false);
				}
				Reset_Head(loco, zero);
				return Give_Up_Move(loco);
			case 7:
				if (retry) {
					foot->PathDirections[0] = -1;
					foot->PathDelayTimer.Start(0);
					return loco.Start_Next_Track(stop, false, false);
				}
				Reset_Head(loco, zero);
				return Give_Up_Move(loco);
			default:
				break;
			}
			// No track this time: one cell at a time.
			foot->PathDirections[0] = -1;
			loco.TrackNumber = -1;
			next = zero;
			if (moveOn == 5 || moveOn == 4) {
				return loco.Start_Next_Track(stop, retry, true);
			}
		}
	} else {
		Shift_Path(foot, 1);
	}

	// Heading for the end of the track (the last step of the path is
	// dropped in every case).
	foot->PathDirections[23] = -1;
	foot->CurrentMapCoords = CellOfCoord(next.X, next.Y); // +0x558
	foot->ShouldScanForTarget = false;
	loco.TrackIndex = 0; // +0x5C
	Reset_Head(loco, zero);
	if (!Same(next, zero)) {
		loco.IsDriving = true;
		loco.HeadToCoord = next;
		if (TargetCell(next)->CollectCrate(foot) && !foot->InLimbo) {
			loco.Mark_Track_Occupation(next, MarkType::Down);
			return false;
		}
		if (foot->IsAlive) {
			loco.HeadToCoord = zero;
			loco.IsDriving = false;
		}
	}
	loco.TrackNumber = -1;
	foot->PathDirections[0] = -1;
	foot->SetSpeedPercentage(0.0);
	return false;
}

} // namespace DriveTrack
