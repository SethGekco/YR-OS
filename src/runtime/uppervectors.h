#pragma once

// Element types of vector instantiations in 0x600000-0x7C8361 that the tree
// has no other use for yet (wave 19b, upper range); uppervectors.cpp holds
// the instantiations. The type keys are the executable's RTTI names; the
// members are not known yet beyond what the vector bodies show.
#include "core/basicstructures.h"
#include "runtime/vectorclass.h"

// The CD a multiplayer map wants (RTTI DiskID, 4 bytes; (?) by its name).
// Each MultiMission keeps a VectorClass of them at +0x188 (SessionClass
// frees them in 0x69A1F0); the vector bodies compare the whole word.
enum class DiskID : int
{
};

// An entry of the undo list at 0xB0B650 (RTTI UndoInfoStruct, 12 bytes;
// built at 0x6B23B0). Its constructor zeroes the three words, and the
// vector bodies compare all three, the first one first.
struct UndoInfoStruct
{
	int unknown_00 = 0; // +0x00
	int unknown_04 = 0; // +0x04
	int unknown_08 = 0; // +0x08

	friend bool operator==(UndoInfoStruct const & left, UndoInfoStruct const & right)
	{
		return left.unknown_00 == right.unknown_00 && left.unknown_04 == right.unknown_04
			&& left.unknown_08 == right.unknown_08;
	}
	friend bool operator!=(UndoInfoStruct const & left, UndoInfoStruct const & right)
	{
		return !(left == right);
	}
};

namespace WorldDominationTour
{

// A point of the World Domination Tour map (RTTI
// WorldDominationTour::Centroid, 12 bytes): zeroed by its constructor, the
// three words compared in order by the vector bodies.
struct Centroid
{
	// (?) Zeroed (0x769480; the vector constructions hand it to the
	// executable's array constructor). Named by behavior.
	Centroid();

	// (?) `point` added: its X to unknown_00, its Y to unknown_04, and
	// unknown_08 (the count) one up (0x769490, `this` answered). Named by
	// behavior.
	Centroid & Add(Point2D const & point);

	// (?) The mean point (0x7694C0, answered through a hidden result): the
	// sums divided by the count (signed, idiv: toward zero), (0, 0) for a
	// count below 1. Named by behavior.
	Point2D Center() const;

	// (?) The sums of the points' X and Y, and their count.
	int unknown_00 = 0; // +0x00
	int unknown_04 = 0; // +0x04
	int unknown_08 = 0; // +0x08

	// gamemd 0x769510 WorldDominationTour::Centroid::operator==(Centroid const &) const (?)
	friend bool operator==(Centroid const & left, Centroid const & right)
	{
		return left.unknown_00 == right.unknown_00 && left.unknown_04 == right.unknown_04
			&& left.unknown_08 == right.unknown_08;
	}
	friend bool operator!=(Centroid const & left, Centroid const & right)
	{
		return !(left == right);
	}
};

// The World Domination Tour map (RTTI WorldDominationTour::Map). Only its
// nested AnimationPalette is named here, for the vectors of pointers to
// it (vtables 0x7F7144 and 0x7F71A4).
class Map
{
public:
	class AnimationPalette;
};

} // namespace WorldDominationTour

// The executable's SetCapacity bodies for the two 12-byte types construct
// every element of the new block (all three words zeroed), the caller's
// block too, before the kept items are copied over it: not the template's
// raw block (uppervectors.cpp).
template<>
bool VectorClass<UndoInfoStruct>::SetCapacity(int capacity, UndoInfoStruct * items);
template<>
bool DynamicVectorClass<UndoInfoStruct>::SetCapacity(int capacity, UndoInfoStruct * items);
template<>
bool VectorClass<WorldDominationTour::Centroid>::SetCapacity(int capacity, WorldDominationTour::Centroid * items);
