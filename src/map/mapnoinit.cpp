#include "map/mapclass.h"

#include "cell/cellclass.h"

#include <new>

// The loading constructor's MapClass part (map/mapclass.h).

namespace {

// A vector member made anew in place by its (0, null) constructor: no
// storage, no items, a step of 10. The executable runs the constructor
// over the words the saved image left (a pointer of the saving process),
// so the storage the vector had before the read is never freed; here the
// live storage is freed first (Clear, slot 3), the rest as the executable.
template<class T>
void RemakeEmpty(DynamicVectorClass<T> & vector)
{
	vector.Clear();
	new (&vector) DynamicVectorClass<T>(0, nullptr);
}

} // namespace

// gamemd 0x565190 MapClass::MapClass(NoInitClass const &) (?)
void MapClass::ConstructNoInit()
{
	// The vtables (0x7EA6FC, then 0x7ED404) are the language's part.
	unknown_10 &= ~0xFFu;      // +0x10, a byte store
	unknown_pointer_14 = nullptr; // +0x14
	RemakeEmpty(ZoneConnections); // +0x50; 0x58ADB0, then the dynamic part in line
	for (DynamicVectorClass<SubzoneTrackingStruct> & tracking : SubzoneTracking) { // +0x8C, 0x18 each
		RemakeEmpty(tracking); // 0x58AE60, then the dynamic part in line
	}
	RemakeEmpty(CellStructs1); // +0xD4; 0x42FCB0, then the dynamic part in line
	// Cells (+0x138) takes its vtable only: its words stay as the image
	// left them (AllocateCells makes the vector anew).
	for (Crate & crate : Crates) { // +0x158, 0x100 of 0x10 bytes
		crate.Location = CellStruct{0, 0}; // +0x0C; the timer is not touched
	}
	RemakeEmpty(CellClass::TaggedCells); // +0x115C (0x880944), in line
	for (unsigned short *& zones : MovementZones) { // +0x18, rep stosd 13
		zones = nullptr;
	}
	for (HashTable<unsigned, SubzoneConnectionStruct> *& table : unknown_80) { // +0x80
		table = nullptr;
	}
	for (int level = 0; level < 3; ++level) {
		SubzoneTracking[level].Clear(); // slot 3
		unknown_80[level] = nullptr;
	}
	unknown_pointer_14 = nullptr; // +0x14 again
}

#include "runtime/pending.h"

// pending 0x565C10 MapClass::CreateEmptyMap(RectangleStruct const &, bool, char, bool)
void MapClass::CreateEmptyMap(RectangleStruct const & rect, bool reuse, char level, bool unknown)
{
	Pending::Call<void>(0x565C10, this, &rect, reuse, level, unknown);
}
