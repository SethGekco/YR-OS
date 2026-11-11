#pragma once

#include "core/basicstructures.h"
#include "runtime/timer.h"

// One powerup crate of the map (YRpp MapClass.h, class Crate; MapClass
// carries 0x100 of them at +0x154), 0x10 bytes: the timer that says when
// the crate comes back and the cell it lies on. "No cell" is the CellStruct
// at 0x89F7F8, which its initializer (0x4A1700) zeroes: the cell 0,0.
class Crate
{
public:
	// (?) Puts this crate on `cell`. A crate that lies somewhere is taken
	// off the map first (Take's work, inlined in the executable). When
	// PutOverlay succeeds on `cell`, the cell is noted as visible
	// (TacticalClass::RegisterCellAsVisible), becomes Location, and the
	// timer starts now: its length is drawn from the scenario's generator
	// between [CrateRules] CrateRegen times 450 and times 1800 frames
	// (15 and 60 seconds a minute of CrateRegen), truncated. True then;
	// false, with the crate left off the map and its timer stopped, when
	// the overlay could not be put. Named by behavior;
	// MapClass::PlacePowerupCrate calls it.
	//
	// Quirk kept: the timer's clock word (+0x04) receives the high half
	// of the double CrateRegen * 1800.0 (the executable copies a
	// CDTimerClass built on the stack over the scratch double).
	bool Place(CellStruct const & cell);

	// (?) Takes the crate off the map: false when it lies nowhere;
	// otherwise the overlay is removed (RemoveOverlay), Location becomes
	// "no cell", a running timer is stopped with the time it had left, and
	// the answer is true. Named by behavior.
	bool Take();

	// (?) Makes the crate overlay on `cell`: only on a cell inside the
	// usable area (level checked) that carries no overlay. On water
	// (LandType 2) an OverlayClass of [General] WaterCrateImg, elsewhere of
	// WoodCrateImg, is made there; then the cell's picture rectangles
	// (GetContainingRect joined with ShapeRect, Drawing::Union's rule) are
	// registered for redraw, relative to the battlefield view. The
	// "scenario is being set up" counter (Unsorted::ScenarioInit) is zero
	// for the duration. True when the overlay was (to be) made. Not a
	// member in the executable (the cell arrives in ECX); named by
	// behavior.
	static bool PutOverlay(CellStruct const & cell);

	// (?) Takes a crate overlay off `cell`: only for legal coordinates and
	// an overlay that is [General] WoodCrateImg, CrateImg or WaterCrateImg.
	// The cell's rectangles are registered for redraw as in PutOverlay, the
	// overlay index becomes -1 and OverlayData 0; true then. Not a member
	// in the executable either; named by behavior.
	//
	// Quirk kept: here only the rectangle's Y is made relative to the
	// battlefield view; X stays a screen coordinate.
	static bool RemoveOverlay(CellStruct const & cell);

	CDTimerClass CrateTimer; // +0x00
	CellStruct Location{};   // +0x0C  the cell 0,0 for a crate that is nowhere
};
