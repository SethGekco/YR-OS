#pragma once

#include "runtime/vectorclass.h"

class AbstractClass;
class BombClass;
class ObjectClass;
class TechnoClass;
struct IStream;

// Every planted bomb and every object that can see bombs (YRpp
// BombListClass.h). One instance, at 0x87F5D8.
class BombListClass
{
public:
	BombListClass() = default;
	// (?) What the exit routine 0x40B5C0 does to the instance: Clear (the
	// lists emptied and their storage made again at the old capacity),
	// then both vectors' destructors (the storage freed), the detectors
	// first. The executable has no destructor function of its own for the
	// class; the exit routine holds the body.
	~BombListClass();
	BombListClass(BombListClass const &) = delete;
	BombListClass & operator=(BombListClass const &) = delete;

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

	// YRpp's: an infantry `planter` attaches a new bomb to `target` (which
	// has none): the planter's house, the planter and the target, planted
	// now, going off the rules' IvanTimedDelay frames later. It joins the
	// list, the next Update works out the visibility, and the player's own
	// planter hears the rules' BombAttachSound at the target.
	void Plant(TechnoClass * planter, ObjectClass * target);

	// (?) The saved game's part: the count and the ids of the bombs, then
	// of the detectors (4 bytes each). The last write's answer, or the
	// first failure. Named by behavior.
	long Save(IStream * stream);

	// (?) Save's counterpart: both lists are appended to (AddItem; an id
	// the list cannot take is lost) and their first `count` entries go to
	// the swizzle manager. The last read's answer, or the first failure.
	// Named by behavior.
	long Load(IStream * stream);

	DynamicVectorClass<BombClass *> Bombs;       // +0x00
	DynamicVectorClass<TechnoClass *> Detectors; // +0x18
	int UpdateDelay = 100;                       // +0x30

	static BombListClass Instance; // 0x87F5D8
};
