#pragma once

#include "abstract/abstractclass.h"
#include "runtime/structures.h"
#include "runtime/vectorclass.h"

class CCINIClass;

// A tunnel tube (YRpp TubeClass.h): the way a unit takes from a tunnel's
// entrance cell to its exit, 0x1C4 bytes: an AbstractClass, the two cells,
// the facing at the exit and up to 100 steps. The constructor, the
// destructor, the kind, the size, the class id, ComputeCRC, Load and Save
// are converted. AbstractClass does not declare the Load and Save slots
// (5 and 6) yet, so the two are plain methods here (MERGE: overrides once
// the base has the slots).
class TubeClass : public AbstractClass
{
public:
	// Every tube, in creation order: the DynamicVectorClass<TubeClass*>
	// at 0x8B4138 (the generated TubeClass_Array of
	// game/initialvalues.h). ArrayItems and ArrayCount are references
	// into it (0x8B413C, 0x8B4148), kept for the code written before the
	// array existed.
	static DynamicVectorClass<TubeClass *> & Array; // 0x8B4138
	static TubeClass **& ArrayItems;
	static int & ArrayCount;

	// A tube entered at `cell` and (so far) leaving there too, facing
	// `exitFace`, with no steps (every one of the 100 is -1): a new unique
	// id, appended to Array. Unless `cell` is the zero cell, the map cell
	// there (MapClass::GetCellAt) takes the tube's index in Array as its
	// TubeIndex (-1 when the array did not take the tube).
	TubeClass(CellStruct const * cell, int exitFace);

	// (?) The map's [Tubes] (ini in ECX): the INI's reader reset, then for
	// every key in order a new tube (at the zero cell, exit facing 0: no
	// map cell told) read from the key's value (511 characters at most;
	// strtok over ",", each token atoi'd): EnterCell X and Y, ExitFace,
	// ExitCell X and Y, then up to 100 Faces, FaceCount from -1 counting
	// every one read, the first -1 too, which ends the list (so the steps
	// before it). The entrance's map cell
	// then takes the key's position in the section as its TubeIndex (quirk
	// kept: the line, not the tube's index in Array, which differ when
	// Array held tubes before). Named by behavior (YRpp has no name);
	// ReadScenarioINI calls it.
	static void Read_INI(CCINIClass & ini);

	// (?) The tubes written into `ini` (0x728280, a static with the INI in
	// ECX; ScenarioClass::Write_Scenario_INI calls it): [Tubes] emptied;
	// every tube whose entrance cell fails Tile_Is_Tunnel deleted (slot 8)
	// and that cell's TubeIndex set to -1, the others' entrance cells
	// numbered from 0 in Array's order (the count of the loop read once,
	// so the tubes after a deleted one are still all seen). Then each tube
	// of Array written as "<index>=<enter x>,<enter y>,<exit face>,<exit
	// x>,<exit y>" and all 100 Faces as ",<face>" (the unused -1s too).
	// Named after Read_INI.
	static void Write_INI(CCINIClass & ini);

	// (?) The tubes checked against the map (0x728200): each, in Array's
	// order (the items read again each time, the count kept in a local),
	// whose entry cell's tile is no tunnel (CellClass::Tile_Is_Tunnel) is
	// deleted (slot 8 with 1, which takes it out of Array; a null entry is
	// read through for its cell first) and that cell's TubeIndex set to
	// -1; every other tube's entry cell takes the number of the tubes kept
	// so far (0, 1, ...). Nothing calls it. Named by behavior.
	static void Validate_All();

	// (?) Whether the tube's steps keep off `cell` (0x728540): true when
	// `cell` is the entry cell or the step list is empty; else the steps
	// walked from the entry cell (Unsorted::AdjacentCell of each face & 7,
	// 16-bit sums) up to the -1 that ends the list, false at the first
	// that lands on `cell`. Nothing calls it. Named by behavior.
	bool StepsAvoid(CellStruct const * cell) const;

	// (?) One step added (0x7285D0): with fewer than 99 faces, `face` is
	// appended and -1 written after it; either way ExitCell moves one cell
	// by Unsorted::AdjacentCell[face & 7]. Nothing calls it. Named by
	// behavior.
	void AddStep(int face);

	// The death is announced (AbstractClass::AnnounceExpiredPointer with
	// "removed"); the entrance's map cell forgets the tube when its
	// TubeIndex is this tube's index (the cells of the tubes after it keep
	// their now stale indices), and the tube leaves Array.
	~TubeClass() override;

	// Slot 3 (+0x0C), IPersist: the class id
	// {0B4CA41C-B3A7-11D1-B457-006097C6A979}; E_POINTER without `id`.
	long OPENYR_SYSTEM_CALL GetClassID(ClassID * id) const override;

	// 0x7286C0: mov eax, 0x35.
	// gamemd 0x7286C0 TubeClass::WhatAmI() const
	AbstractType WhatAmI() const override { return AbstractType::Tube; }

	// Slot 12 (+0x30): the object's size, 0x1C4 bytes.
	// gamemd 0x7286B0 TubeClass::Size() const
	int Size() const override { return 0x1C4; }

	// Slot 13 (+0x34): AbstractClass's words, then the two cells (four
	// shorts), the exit facing, all 100 steps and the step count.
	void ComputeCRC(CRCEngine & crc) const override;

	// Slot 5 (+0x14), IPersistStream: AbstractClass's part
	// (Internal_Load), whose failure it answers; 0 otherwise. Quirk kept:
	// after a load that succeeded the AbstractClass constructor 0x410170
	// runs over the object (the default one, not the loading one), so the
	// tube ends up with UniqueID -1, Unknown18 and RefCount 0, Dirty clear
	// and the low three AbstractFlags bits clear, whatever was saved.
	long OPENYR_SYSTEM_CALL Load(IStream * stream) override;

	// Slot 6 (+0x18): AbstractClass's part (Internal_Save); a success of
	// any value answers 0.
	long OPENYR_SYSTEM_CALL Save(IStream * stream, int clearDirty) override;

	// The memory image (see AbstractClass): the base's part and the
	// fields below.
	void Pack_Image(unsigned char * image) const override;
	void Unpack_Image(unsigned char const * image) override;

	CellStruct EnterCell{};  // +0x24
	CellStruct ExitCell{};   // +0x28
	int ExitFace = 0;        // +0x2C
	int Faces[100];          // +0x30  the direction of each step; -1 unused
	int FaceCount = 0;       // +0x1C0
};
