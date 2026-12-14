#include "wave/waveclass.h"

#include "cell/cellclass.h"
#include "game/initialvalues.h"
#include "library/gamma1.h"
#include "library/gamma7.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "pending/seams_upper.h"
#include "runtime/cellcoords.h"
#include "runtime/fpu.h"
#include "runtime/math.h"
#include "techno/technoclass.h"

namespace {

// What a wave's scales move by each frame (0x7F6BB0, 0.05 as a float).
constexpr float Step = 0.05f;

// The leptons of a cell's diagonal, the root of 131,072 (0xB45D80, set at
// start-up).
double const & CellDiagonal = InitialValues::g_b45d80;

// to * scale + from * (1 - scale) on the x87, truncated (_ftol). The
// scale is a double here (the wave's MatrixScale fields).
int Along(int from, int to, double scale, double rest)
{
	return FPU::Ftol(FPU::Chop_Add(FPU::Chop_Multiply(static_cast<double>(to), scale),
		FPU::Chop_Multiply(static_cast<double>(from), rest)));
}

Point2D Along(Point2D const & from, Point2D const & to, double scale)
{
	double const rest = FPU::Chop_Subtract(1.0, scale); // 0x7E1718, fsubr
	Point2D point;
	point.X = Along(from.X, to.X, scale, rest);
	point.Y = Along(from.Y, to.Y, scale, rest);
	return point;
}

// The three coordinates are worked out Z first (pushed for the
// Vector3D<int> constructor, 0x437090), as in the original.
CoordStruct Along(CoordStruct const & from, CoordStruct const & to, double scale)
{
	double const rest = FPU::Chop_Subtract(1.0, scale);
	int const z = Along(from.Z, to.Z, scale, rest);
	int const y = Along(from.Y, to.Y, scale, rest);
	int const x = Along(from.X, to.X, scale, rest);
	return CoordStruct{x, y, z};
}

// The cell of a position, inlined in the original (cdq / and / add / sar:
// division by 256 toward zero, the low words kept; CellStruct's
// constructor 0x42D470).
CellStruct CellOf(CoordStruct const & coords)
{
	return CellStruct(static_cast<short>(coords.X / 256), static_cast<short>(coords.Y / 256));
}

double Square(int value)
{
	return FPU::Chop_Multiply(static_cast<double>(value), static_cast<double>(value));
}

} // namespace

// gamemd 0x7610F0 WaveClass::FindCells() (?)
void WaveClass::FindCells()
{
	Cells.Clear(); // slot 3

	// The scale reached plus half a step; a NaN ends the walk at once.
	double const reach = FPU::Chop_Add(FPU::Chop_Multiply(Step, 0.5), MatrixScale1); // 0x7E1738; +0x138

	if (IsTraveling) { // +0x12C
		// Steps of 0.05 from LimboCoords toward Pos0; the cell under each
		// point joins when it differs from the last one met (the start's
		// own cell counts as met: it is not added).
		CellStruct last = CellOf(LimboCoords); // +0xB4
		for (double along = Step; !(reach < along); along = FPU::Chop_Add(Step, along)) {
			CellStruct const cell = CellOf(Along(LimboCoords, Pos0, along)); // +0xC0
			if (cell.X != last.X || cell.Y != last.Y) {
				last = cell;
				CellClass * const found = MapClass::Instance.GetCellAt(last); // 0x87F7E8; 0x5657A0
				if (Cells.FindItemIndex(found) == -1) { // slot 4
					Cells.AddItem(found); // 0x763330
				}
			}
		}
		return;
	}

	// A wave that has stopped: from MatrixScale2 on, the middle line from
	// LimboCoords to Pos0 and one side (side 1 for a FacingIndex below 4,
	// side 2 from 4 on) are walked; each starts from the cell of its end.
	CellStruct side1 = CellOf(WaveEndSide1Coord); // +0xFC
	CellStruct side2 = CellOf(WaveEndSide2Coord); // +0x108
	CellStruct middle = CellOf(Pos0);             // +0xC0
	// (A CoordStruct read from 0xB46248, zero, is copied first on each
	// step; it is overwritten before any use.)
	for (double along = MatrixScale2; !(reach < along); along = FPU::Chop_Add(Step, along)) { // +0x140
		if (FacingIndex < 4) { // +0x1CC
			CellStruct const cell = CellOf(Along(WaveStartSide1Coord, WaveEndSide1Coord, along)); // +0x114
			if (cell.X != side1.X || cell.Y != side1.Y) {
				side1 = cell;
				CellClass * const found = MapClass::Instance.GetCellAt(side1);
				if (Cells.FindItemIndex(found) == -1) {
					Cells.AddItem(found);
				}
			}
		}
		float const scale = FPU::Chop_To_Float(along); // fsts
		CoordStruct const point = Along(LimboCoords, Pos0, along);
		CellStruct const cell = CellOf(point);
		if (middle != cell) { // 0x5AC370
			middle = Coord2Cell(point); // 0x413A30
			AddCell(middle);            // 0x75F4C0
		}
		if (FacingIndex >= 4) {
			// This side goes through LerpCoords with the scale as a float.
			CoordStruct side;
			LerpCoords(&side, &WaveStartSide2Coord, &WaveEndSide2Coord, scale); // 0x75F540; +0x120
			CellStruct const here = Coord2Cell(side);
			if (side2 != here) { // 0x5AC370
				side2 = Coord2Cell(side);
				AddCell(side2);
			}
		}
	}
}

// gamemd 0x762AF0 WaveClass::Update_Wave()
void WaveClass::Update_Wave()
{
	// A sonic wave whose tail lags more than 0.1 behind its head ends.
	if (FPU::Chop_Subtract(MatrixScale1, MatrixScale2) > 0.1 && Type == WaveType::Sonic) { // 0x7E3860; +0x138, +0x140
		ShouldEnd = true; // +0x12D
	}
	// 1 / 0.05 on the x87, truncated: 19 (the float is a little above 0.05).
	int const nineteen = FPU::Ftol(FPU::Chop_Divide(1.0, Step));
	if (WaveEC == nineteen && Type == WaveType::Magnetron) { // +0x130
		WaveEC = 64;
		++WaveCount; // +0x134
	}

	// The wave goes on while its owner still aims at its target; other
	// kinds than the magnetron also stop beyond six cell diagonals (the
	// owner's Location to the target's centre, truncated).
	bool lost = true;
	if (Target != nullptr && Owner != nullptr && WaveEC != nineteen && Owner->Target == Target) { // +0xAC, +0x1D4; +0x2B4
		if (Type == WaveType::Magnetron) {
			lost = false;
		} else {
			CoordStruct const & from = Owner->Location; // +0x9C
			CoordStruct buffer;
			CoordStruct const * const centre = Target->GetCoords(&buffer); // slot 22
			int const dx = from.X - centre->X;
			int const dy = from.Y - centre->Y;
			int const dz = from.Z - centre->Z;
			int const distance = FPU::Ftol(Math::sqrt(FPU::Chop_Add(FPU::Chop_Add(Square(dx), Square(dz)), Square(dy))));
			// fcompp: lost when six diagonals are below the distance (or
			// the comparison is unordered).
			lost = !(FPU::Chop_Multiply(CellDiagonal, 6.0) >= static_cast<double>(distance)); // 0x7EAA98
		}
	}
	if constexpr (Library::Points) {
		// LIBRARY Gamma7 (Ares 0.B): magnetron and sonic waves to the
		// weapon's range.
		lost = Library::Gamma7::Wave_Lost(this, lost);
	}
	if (lost) {
		IsTraveling = false;
		ShouldEnd = true;
	}

	// A traveling wave is laid out again between the owner's FLH (weapon
	// 0 over no offset, slot 44) and the target's centre (slot 22). A
	// magnetron on a vehicle runs from the vehicle to the owner; on
	// anything else from the owner to it.
	if constexpr (Library::Points) {
		// LIBRARY Gamma1 (Ares 0.1): from the FLH of the weapon that made
		// the wave (as below otherwise).
		if (IsTraveling) {
			int const weapon = Library::Gamma1::Wave_Weapon(this);
			CoordStruct flhBuffer;
			CoordStruct centreBuffer;
			if (Type == WaveType::Magnetron) {
				if (Target != nullptr && Target->WhatAmI() == AbstractType::Unit) {
					CoordStruct const * const flh = Owner->GetFLH(&flhBuffer, weapon, CoordStruct{0, 0, 0});
					CoordStruct const * const centre = Target->GetCoords(&centreBuffer);
					Draw_Magnetic(*centre, *flh);
				} else {
					CoordStruct const * const centre = Target->GetCoords(&centreBuffer);
					CoordStruct const * const flh = Owner->GetFLH(&flhBuffer, weapon, CoordStruct{0, 0, 0});
					Draw_Magnetic(*flh, *centre);
				}
			} else {
				CoordStruct const * const centre = Target->GetCoords(&centreBuffer);
				CoordStruct const * const flh = Owner->GetFLH(&flhBuffer, weapon, CoordStruct{0, 0, 0});
				Draw_NonMagnetic(*flh, *centre);
			}
		}
	} else if (IsTraveling) {
		CoordStruct flhBuffer;
		CoordStruct centreBuffer;
		if (Type == WaveType::Magnetron) {
			if (Target != nullptr && Target->WhatAmI() == AbstractType::Unit) { // slot 11
				CoordStruct const * const flh = Owner->GetFLH(&flhBuffer, 0, CoordStruct{0, 0, 0});
				CoordStruct const * const centre = Target->GetCoords(&centreBuffer);
				Draw_Magnetic(*centre, *flh); // 0x762070
			} else {
				CoordStruct const * const centre = Target->GetCoords(&centreBuffer);
				CoordStruct const * const flh = Owner->GetFLH(&flhBuffer, 0, CoordStruct{0, 0, 0});
				Draw_Magnetic(*flh, *centre);
			}
		} else {
			CoordStruct const * const centre = Target->GetCoords(&centreBuffer);
			CoordStruct const * const flh = Owner->GetFLH(&flhBuffer, 0, CoordStruct{0, 0, 0});
			Draw_NonMagnetic(*flh, *centre); // 0x761640
		}
	}

	// The head (MatrixScale1) grows by a step while below 1 (or NaN) and
	// traveling, set to 1 above 0.98; the tail (MatrixScale2) follows once
	// the wave ends, and the wave is gone (UnInit, slot 62) when the tail
	// reaches the head. The points of PointData_Pointer follow them: the
	// head's on the sides (and the middle) from the start to the end, the
	// tail's after them.
	bool const growing = !(MatrixScale1 >= 1.0); // 0x7E1718
	Point2D * const points = PointData_Pointer;  // +0x14C
	if (Type == WaveType::Magnetron) {
		if (growing && IsTraveling) {
			MatrixScale1 = FPU::Chop_Add(Step, MatrixScale1);
			if (MatrixScale1 > 0.98) { // 0x7F6DE8
				MatrixScale1 = 1.0;
			}
			points[0] = Along(WaveStartSide1, WaveEndSide1, MatrixScale1); // +0xEC, +0xDC
			points[1] = Along(WaveStartSide2, WaveEndSide2, MatrixScale1); // +0xF4, +0xE4
		}
		if (ShouldEnd && FPU::Chop_Add(FPU::Chop_Multiply(Step, 0.5), MatrixScale1) >= MatrixScale2) {
			MatrixScale2 = FPU::Chop_Add(Step, MatrixScale2);
			if (MatrixScale2 >= MatrixScale1) {
				UnInit(); // slot 62
				return;
			}
			points[2] = Along(WaveStartSide2, WaveEndSide2, MatrixScale2);
			points[3] = Along(WaveStartSide1, WaveEndSide1, MatrixScale2);
		}
	} else {
		if (growing && IsTraveling) {
			MatrixScale1 = FPU::Chop_Add(Step, MatrixScale1);
			if (MatrixScale1 > 0.98) {
				MatrixScale1 = 1.0;
			}
			points[0] = Along(WaveStartSide1, WaveEndSide1, MatrixScale1);
			points[1] = Along(WaveStartMiddle, WaveEndMiddle, MatrixScale1); // +0xCC, +0xD4
			points[2] = Along(WaveStartSide2, WaveEndSide2, MatrixScale1);
		}
		if (ShouldEnd && FPU::Chop_Add(FPU::Chop_Multiply(Step, 0.5), MatrixScale1) >= MatrixScale2) {
			MatrixScale2 = FPU::Chop_Add(Step, MatrixScale2);
			if (MatrixScale2 >= MatrixScale1) {
				UnInit();
				return;
			}
			points[3] = Along(WaveStartSide2, WaveEndSide2, MatrixScale2);
			points[4] = Along(WaveStartMiddle, WaveEndMiddle, MatrixScale2);
			points[5] = Along(WaveStartSide1, WaveEndSide1, MatrixScale2);
		}
	}
	FindCells(); // 0x7610F0
}
