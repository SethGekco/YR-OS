#pragma once

#include "abstract/abstractclass.h"
#include "runtime/vectorclass.h"

class TechnoClass;

// An electromagnetic pulse (YRpp EMPulseClass), 0x34 bytes: made where an
// EMP warhead or weapon goes off, it disables at once what it reaches
// (Pulse) and stays listed in Array until its time is up. The vtable
// (0x7E87A8) holds AbstractClass's entries but for the slots below.
class EMPulseClass : public AbstractClass
{
public:
	// The pulses alive (YRpp EMPulseClass::Array, 0x8A3870).
	static DynamicVectorClass<EMPulseClass *> Array;

	// A pulse of `spread` cells around `cell`, made now (CreationTime),
	// lasting `duration` frames: listed in Array, given an id, then
	// Pulse(generator).
	EMPulseClass(CellStruct cell, int spread, int duration, TechnoClass * generator);

	// (?) The blank pulse the loading code makes: the zero cell, nothing
	// else; neither listed nor given an id.
	EMPulseClass();

	// Slot 8 (+0x20): during a game the cells' EMPPresent flags in the
	// circle go (ClearCells); the pointer is announced as gone for good
	// and the pulse leaves Array.
	~EMPulseClass() override;

	// (?) What the executable's no-init constructor (0x4C53B0) does:
	// AbstractClass's (0x4101C0), then the four vtable words: nothing.
	// The C++ object is made by its own constructor first.
	void ConstructNoInit();

	// Slot 3 (+0x0C), IPersist.
	long OPENYR_SYSTEM_CALL GetClassID(ClassID * id) const override;
	// Slots 5 and 6 (+0x14, +0x18): AbstractClass's parts and nothing
	// more (no pointers to swizzle).
	long OPENYR_SYSTEM_CALL Load(IStream * stream) override;
	long OPENYR_SYSTEM_CALL Save(IStream * stream, int clearDirty) override;
	// Slot 11 (+0x2C).
	AbstractType WhatAmI() const override;
	// Slot 12 (+0x30).
	int Size() const override;
	// Slot 13 (+0x34): AbstractClass's part, then the cell (X, Y as
	// shorts), the spread, the creation frame and the duration.
	void ComputeCRC(CRCEngine & crc) const override;

	// (?) Deletes every pulse (slot 8 on the first one until none is
	// left). Named by behavior.
	static void DeleteAll();

	// (?) Deletes the pulses whose time is up (CreationTime + Duration at
	// or before the current frame), from the last one down. Named by
	// behavior.
	static void UpdateAll();

	// (?) What the pulse does when it is made, while its time is not up:
	// every aircraft on the map, alive, not in the air (slot 21: IsInAir
	// false) within Spread cells (in leptons, from the cell's centre)
	// crashes (slot 247) with `generator` as the killer; then over the
	// circle of Spread cells around the cell (its legal, allocated
	// cells): a building whose centre cell it is and that is not
	// InvisibleInGame is disabled (DisableStuff) for Duration frames
	// (EMPLockRemaining), its owner told to recheck its radar when it is
	// a radar; on a cell without a building, the techno nearest the
	// corner that is a vehicle or a soldier with a locomotor (and no
	// visceroid of both kinds) has its locomotor switched off and
	// stopped when moving, is locked for Duration frames and gets an
	// EMPulseSparkles animation (a random delay of 0..25 frames).
	// Named by behavior.
	void Pulse(TechnoClass * generator);

	// (?) Takes the EMPPresent flag off the legal, allocated cells within
	// Spread cells of the pulse's cell. Named by behavior.
	void ClearCells();

	CellStruct BaseCoords{};  // +0x24
	int Spread = 0;           // +0x28  radius in cells
	int CreationTime = 0;     // +0x2C  the frame it was made
	int Duration = 0;         // +0x30  frames

	void Pack_Image(unsigned char * image) const override;
	void Unpack_Image(unsigned char const * image) override;
};
