#pragma once

#include "runtime/vectorclass.h"

class AbstractClass;
class BombClass;
class TechnoClass;

// Every planted bomb and every object that can see bombs (YRpp
// BombListClass.h). One instance, at 0x87F5D8.
class BombListClass
{
public:
	// Registers / forgets a bomb-detecting object.
	void AddDetector(TechnoClass * detector);
	void RemoveDetector(TechnoClass * detector);

	// An object is going away: it leaves the bomb list if it is a bomb,
	// and no bomb keeps it as its planter.
	void PointerGotInvalid(AbstractClass * invalid);

	// (YRpp's name) Once a frame. Bombs that are gone (null) or no longer
	// on a target (deleted, through the deleting destructor) leave the
	// list, from the last to the first. Each bomb with a ticking sound
	// (TickSound not -1) on a target in limbo stops it
	// (AudioController::Stop) and is to start it again; one on the map
	// starts it at the target's Location (VocClass::PlayAt) or keeps it
	// there (VocClass::UpdateAt). Every 46th call (UpdateDelay counts down
	// from 45; it starts at 100, Plant sets it to 1) each target's
	// BombVisible is worked out again: true for a bomb of a house the
	// player controls (HouseClass::IsControlledByCurrentPlayer), or when a
	// detector of such a house is less than its type's BombSight cells
	// (in leptons) away, the distance the game's square root of the
	// squared differences (the x87 sum of dx, dy, dz squares), truncated;
	// a target whose flag changes needs a redraw.
	void Update();

	// (?) Both lists emptied (their storage kept at the same capacity:
	// Clear, then SetCapacity with the old capacity, through the vtables)
	// and UpdateDelay set to 45. Named by behavior; the scenario's
	// clear-out calls it.
	void Clear();

	DynamicVectorClass<BombClass *> Bombs;       // +0x00
	DynamicVectorClass<TechnoClass *> Detectors; // +0x18
	int UpdateDelay = 100;                       // +0x30

	static BombListClass Instance; // 0x87F5D8
};
