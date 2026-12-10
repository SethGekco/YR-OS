#pragma once

#include "platform/com.h"
#include "runtime/vectorclass.h"

// The enumerator HouseClass's IConnectionPointContainer hands out
// (EnumConnectionPoints, 0x5024F0): a copy of the house's connection points,
// each held with a reference, and a position in them. The class name is the
// executable's RTTI name (vtable 0x7E5D28, 0x24 bytes); YRpp does not
// declare it, so the field names are chosen by behavior. The vector's
// vtables are 0x7E5D08 (VectorClass) and 0x7E5D48 (DynamicVectorClass).
class EnumConnectionPointsClass final : public IEnumConnectionPoints
{
public:
	// A copy of `points` (DynamicVectorClass's copy, in line: storage of
	// its own as large as theirs, every slot of the capacity copied, then
	// Count and CapacityIncrement), position 0, no reference yet; then
	// every point counted gets one (AddRef, slot 1).
	explicit EnumConnectionPointsClass(DynamicVectorClass<IConnectionPoint *> const & points);

	// Slot 0: `this` with a reference (AddRef through the vtable) for
	// IEnumConnectionPoints {B196B285-...} (0x7F7CE0) and IUnknown
	// (0x7F7C90), 0; otherwise `*out` null and 0x80004002
	// (E_NOINTERFACE). 0x80004003 (E_POINTER) without `out`.
	long OPENYR_SYSTEM_CALL QueryInterface(ClassID const & interfaceId, void ** out) override;

	// Slot 1: the game's count of COM objects
	// (LocomotionClass::LocomotorCount, 0xABCD3C) and RefCount go up
	// (InterlockedIncrement); answers the new RefCount.
	unsigned long OPENYR_SYSTEM_CALL AddRef() override;

	// Slot 2: both counts go down; at no references left the points are
	// released (slot 2 of each), the vector is cleared (its slot 3) and
	// freed, and the object deleted. Answers the RefCount left.
	unsigned long OPENYR_SYSTEM_CALL Release() override;

	// Slot 3: up to `count` points from the position on into `points`,
	// each with a reference, moving the position; their number into
	// `*fetched` when given (cleared first). 0x80004003 (E_POINTER)
	// without `points`, or without `fetched` when `count` is 2 or more.
	// Quirk kept: 0 (S_OK) when any point was given, else 0x80004005
	// (E_FAIL), not S_FALSE, also when fewer than `count` were.
	long OPENYR_SYSTEM_CALL Next(unsigned long count, IConnectionPoint ** points, unsigned long * fetched) override;

	// Slot 4: the position moves on by `count`, unchecked; 0.
	long OPENYR_SYSTEM_CALL Skip(unsigned long count) override;

	// Slot 5: the position back to 0; 0.
	long OPENYR_SYSTEM_CALL Reset() override;

	// Slot 6: a new enumerator (operator new(0x24)) with this one's
	// position and a copy of its points (each given a reference), handed
	// out with one reference, 0; 0x80004003 (E_POINTER) without `out`,
	// 0x8007000E (E_OUTOFMEMORY) without memory (the constructor is in
	// line: not 0x4A0C20's).
	long OPENYR_SYSTEM_CALL Clone(IEnumConnectionPoints ** out) override;

	int Index = 0;                                 // +0x04 (?) the position of the next point
	long RefCount = 0;                             // +0x08 (?)
	DynamicVectorClass<IConnectionPoint *> Points; // +0x0C (?) the copy

private:
	// Clone's copy.
	EnumConnectionPointsClass(EnumConnectionPointsClass const & other);

	// Only Release deletes.
	~EnumConnectionPointsClass();
};
