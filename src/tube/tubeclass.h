#pragma once

#include "abstract/abstractclass.h"
#include "runtime/structures.h"
#include "runtime/vectorclass.h"

// A tunnel tube (YRpp TubeClass.h): the way a unit takes from a tunnel's
// entrance cell to its exit, 0x1C4 bytes: an AbstractClass, the two cells,
// the facing at the exit and up to 100 steps. The constructor, the
// destructor, the kind, the size, the class id and ComputeCRC are
// converted; Load (0x7281A0, waits for 0x410380) and Save (0x7281E0, waits
// for 0x410320) are not, and AbstractClass does not declare those slots.
class TubeClass : public AbstractClass
{
public:
	// Every tube, in creation order: the DynamicVectorClass<TubeClass*>
	// at 0x8B4138 (the generated TubeClass_Array of
	// game/initialvalues.h). ArrayItems and ArrayCount are references
	// into it (0x8B413C, 0x8B4148), kept for the code written before the
	// array existed.
	static DynamicVectorClass<TubeClass *> & Array;
	static TubeClass **& ArrayItems;
	static int & ArrayCount;

	// A tube entered at `cell` and (so far) leaving there too, facing
	// `exitFace`, with no steps (every one of the 100 is -1): a new unique
	// id, appended to Array. Unless `cell` is the zero cell, the map cell
	// there (MapClass::GetCellAt) takes the tube's index in Array as its
	// TubeIndex (-1 when the array did not take the tube).
	TubeClass(CellStruct const * cell, int exitFace);

	// The death is announced (AbstractClass::AnnounceExpiredPointer with
	// "removed"); the entrance's map cell forgets the tube when its
	// TubeIndex is this tube's index (the cells of the tubes after it keep
	// their now stale indices), and the tube leaves Array.
	~TubeClass() override;

	// Slot 3 (+0x0C), IPersist: the class id
	// {0B4CA41C-B3A7-11D1-B457-006097C6A979}; E_POINTER without `id`.
	long GetClassID(ClassID * id) const override;

	// 0x7286C0: mov eax, 0x35.
	// gamemd 0x7286C0 TubeClass::WhatAmI() const
	AbstractType WhatAmI() const override { return AbstractType::Tube; }

	// Slot 12 (+0x30): the object's size, 0x1C4 bytes.
	// gamemd 0x7286B0 TubeClass::Size() const
	int Size() const override { return 0x1C4; }

	// Slot 13 (+0x34): AbstractClass's words, then the two cells (four
	// shorts), the exit facing, all 100 steps and the step count.
	void ComputeCRC(CRCEngine & crc) const override;

	CellStruct EnterCell{};  // +0x24
	CellStruct ExitCell{};   // +0x28
	int ExitFace = 0;        // +0x2C
	int Faces[100];          // +0x30  the direction of each step; -1 unused
	int FaceCount = 0;       // +0x1C0
};
