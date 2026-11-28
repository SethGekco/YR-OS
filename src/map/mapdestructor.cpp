#include "map/mapclass.h"

#include "cell/cellclass.h"

#include "terrain/veinholemonsterclass.h"
#include "types/tiberiumclass.h"

#include <new>

// gamemd 0x565090 MapClass::MapClass()
MapClass::MapClass()
{
	// GScreenClass's constructor first (0x4F4220, its vtable 0x7EA6FC; the
	// GScreenClass part is declared in this class).
	ScreenShakeX = 0;   // +0x04
	ScreenShakeY = 0;   // +0x08
	RedrawBitfield = 2; // +0x0C
	// The vectors are the members' own constructors, in the executable's
	// order: ZoneConnections (+0x50; 0x58ADB0 with 0 and null, the
	// dynamic part in line: Count 0, growth 10), the three SubzoneTracking
	// (+0x8C, 0x18 apart; 0x58AE60 each), CellStructs1 (+0xD4; 0x42FCB0),
	// Cells (+0x138; in line: no storage, initialized, not allocated).
	for (Crate & crate : Crates) { // +0x158, 0x100 of 0x10 bytes
		crate.Location = CellStruct{0, 0}; // +0x0C; the timer is not written
	}
	// The tagged cells' vector (+0x115C) is built in line in the
	// executable; here it is CellClass::TaggedCells, a static built by its
	// own constructor. The vtable (0x7ED404) is the language's part.
	LowestLevel = 13; // +0x148
}

// gamemd 0x588BF0 MapClass::~MapClass() (deleting)
// gamemd 0x5652C0 MapClass::~MapClass()
MapClass::~MapClass()
{
	// The deleting form (0x588BF0, slot 4 of MapClass's vtable 0x7ED404)
	// runs this body, then frees the object when its flag's bit 0 is set:
	// `delete` here.
	// (The executable stores MapClass's vtable 0x7ED404 first, and
	// GScreenClass's 0x7EA6FC last: the map hierarchy has no virtuals
	// here.)
	VeinholeMonsterClass::DeleteAll();                // 0x74D760
	VeinholeMonsterClass::DeleteVeinholeGrowthData(); // 0x74E880
	TiberiumClass::FreeAllSpreadLogic();              // 0x722390
	TiberiumClass::FreeAllGrowthLogic();              // 0x722E50

	if (LevelAndPassability != nullptr) { // +0x68
		::operator delete(LevelAndPassability); // 0x7C8B3D
		LevelAndPassability = nullptr;
	}
	if (unknown_pointer_14 != nullptr) { // +0x14
		// The buckets' vector deleting destructor (slot 0, flag 3) when
		// there are buckets, then the table.
		delete[] unknown_pointer_14->Buckets;
		delete unknown_pointer_14;
		unknown_pointer_14 = nullptr;
	}
	if (LevelAndPassabilityStruct2pointer_70 != nullptr) { // +0x70
		::operator delete(LevelAndPassabilityStruct2pointer_70);
		LevelAndPassabilityStruct2pointer_70 = nullptr;
	}
	for (HashTable<unsigned, SubzoneConnectionStruct> *& table : unknown_80) { // +0x80, 3 of them
		if (table != nullptr) {
			delete[] table->Buckets;
			delete table;
			table = nullptr;
		}
	}

	// The tagged cells' vector at +0x115C (vtable 0x7E38D0) is a member in
	// the executable, the static CellClass::TaggedCells here, which is the
	// one map's (MapClass::Instance). Its destructor's body (VectorClass's:
	// the owned block freed, Capacity 0, the count left) runs on it when
	// the one map goes. Modelling: the count is zeroed too (the static
	// outlives the map, where the executable's member goes with it, and a
	// count over no storage would be read), and a map of a test's own
	// leaves the one map's vector alone.
	if (this == &MapClass::Instance) {
		CellClass::TaggedCells.VectorClass<CellStruct>::Clear();
		CellClass::TaggedCells.Count = 0;
	}

	// Then the members, as the executable destroys them: Cells (+0x138),
	// CellStructs1 (+0xD4), SubzoneTracking[2..0] (+0xBC, +0xA4, +0x8C;
	// their elements through 0x40B070) and ZoneConnections (+0x50).
}
