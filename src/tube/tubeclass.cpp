#include "tube/tubeclass.h"

#include "cell/cellclass.h"
#include "game/initialvalues.h"
#include "map/mapclass.h"
#include "ini/cciniclass.h"
#include "runtime/crc.h"
#include "runtime/fixes.h"
#include "runtime/gamenew.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>

DynamicVectorClass<TubeClass *> & TubeClass::Array = InitialValues::TubeClass_Array; // 0x8B4138
TubeClass **& TubeClass::ArrayItems = InitialValues::TubeClass_Array.Items;
int & TubeClass::ArrayCount = InitialValues::TubeClass_Array.Count;

namespace {

// atoi (0x7C9BFD) of the next token (strtok, 0x7C9CC2, over the ","
// at 0x817F70).
// FIX TubeShortLine: the executable hands atoi strtok's null for a
// missing token, so a line too short (or faces without the closing -1)
// faults there; this reads a missing token as 0.
int Next_Number(char * line)
{
	char const * const token = std::strtok(line, ",");
	if constexpr (Fixes::Enabled) {
		if (token == nullptr) {
			return 0;
		}
	}
	return std::atoi(token);
}

} // namespace

// gamemd 0x7283C0 TubeClass::Read_INI(CCINIClass &) (?)
void TubeClass::Read_INI(CCINIClass & ini)
{
	char const * const section = "Tubes"; // 0x844A60
	ini.Reset(); // 0x526B00
	int const count = ini.GetKeyCount(section); // 0x526960
	for (int line = 0; line < count; ++line) {
		char buffer[512];
		ini.ReadString(section, ini.GetKeyName(section, line), nullptr, buffer, sizeof(buffer)); // 0x526CC0; 0x528A10
		CellStruct const zero{0, 0};
		TubeClass * const tube = GameNew<TubeClass>(&zero, 0); // 0x1C4 bytes; 0x727FD0
		if constexpr (Fixes::Enabled) {
			// FIX TubeAllocFailed: the executable writes the cells through
			// the null tube a failed allocation gives (a fault); this skips
			// the line.
			if (tube == nullptr) {
				continue;
			}
		}
		tube->EnterCell.X = static_cast<short>(Next_Number(buffer)); // +0x24
		tube->EnterCell.Y = static_cast<short>(Next_Number(nullptr)); // +0x26
		tube->ExitFace = Next_Number(nullptr);                        // +0x2C
		tube->ExitCell.X = static_cast<short>(Next_Number(nullptr));  // +0x28
		tube->ExitCell.Y = static_cast<short>(Next_Number(nullptr));  // +0x2A
		tube->FaceCount = -1; // +0x1C0
		for (int step = 0; step < 100; ++step) {
			tube->Faces[step] = Next_Number(nullptr); // +0x30
			++tube->FaceCount;
			if (tube->Faces[step] == -1) {
				break;
			}
		}
		MapClass::Instance.GetCellAt(tube->EnterCell)->TubeIndex = static_cast<short>(line); // 0x87F7E8; 0x5657A0; +0x116
	}
}

// gamemd 0x728280 TubeClass::Write_INI(CCINIClass &) (?)
void TubeClass::Write_INI(CCINIClass & ini)
{
	char const * const section = "Tubes"; // through the pointer at 0x844A60, read at each use
	ini.Clear(section, nullptr); // 0x5257C0
	// The tubes whose entrance is no tunnel deleted, the others' entrances
	// numbered. The count is the loop's own copy (0x8B4148 read once and
	// counted down with each deletion).
	int count = ArrayCount; // 0x8B4148
	short number = -1;
	for (int i = 0; i < count; ++i) {
		TubeClass * const tube = ArrayItems[i]; // 0x8B413C
		CellClass * const cell = MapClass::Instance.GetCellAt(tube->EnterCell); // 0x87F7E8; 0x5657A0; +0x24
		if (!cell->Tile_Is_Tunnel()) { // 0x484AB0
			if (tube != nullptr) {
				delete tube; // slot 8 with 1: the tube leaves Array
			}
			--count;
			cell->TubeIndex = -1; // +0x116
			--i; // the next tube has moved into this place
		} else {
			cell->TubeIndex = ++number; // +0x116
		}
	}
	for (int i = 0; i < ArrayCount; ++i) { // the count read each round
		TubeClass const * const tube = ArrayItems[i];
		if (tube == nullptr) {
			continue;
		}
		char key[12];
		std::snprintf(key, sizeof(key), "%d", i); // 0x7C8EF4; 0x817F6C
		// Modelling: the executable's text buffer is 0x218 bytes, which
		// 100 steps of extreme values (12 characters each) could overrun;
		// this one holds any text whole.
		char value[16 * 106];
		std::snprintf(value, sizeof(value), "%d,%d,%d,%d,%d", tube->EnterCell.X, tube->EnterCell.Y, tube->ExitFace,
			tube->ExitCell.X, tube->ExitCell.Y); // 0x844A88; +0x24, +0x26, +0x2C, +0x28, +0x2A
		for (int step = 0; step < 100; ++step) {
			std::size_t const length = std::strlen(value);
			std::snprintf(value + length, sizeof(value) - length, ",%d", tube->Faces[step]); // 0x8190DC; +0x30
		}
		ini.WriteString(section, key, value); // 0x528660
	}
}

// gamemd 0x727FD0 TubeClass::TubeClass(CellStruct const *, int)
TubeClass::TubeClass(CellStruct const * cell, int exitFace)
	: EnterCell(*cell)
	, ExitCell(*cell)
	, ExitFace(exitFace)
{
	Create_ID();
	for (int i = 0; i < 100; ++i) {
		Faces[i] = -1;
	}
	TubeClass * const self = this;
	Array.AddItem(self);
	if (cell->X != 0 || cell->Y != 0) {
		// The index is searched for (the vector's own search, inlined):
		// -1 when the array could not grow.
		MapClass::Instance.GetCellAt(*cell)->TubeIndex = static_cast<short>(Array.FindItemIndex(self));
	}
}

// gamemd 0x7280D0 TubeClass::~TubeClass()
// gamemd 0x728710 TubeClass::~TubeClass() (deleting)
TubeClass::~TubeClass()
{
	AbstractClass::AnnounceExpiredPointer(this, true);
	TubeClass * const self = this;
	CellClass * const cell = MapClass::Instance.GetCellAt(EnterCell);
	if (cell != nullptr) {
		if (cell->TubeIndex == Array.FindItemIndex(self)) {
			cell->TubeIndex = -1;
		}
	}
	// DynamicVectorClass::RemoveItem inlined after the search (slot 4).
	int const index = Array.FindItemIndex(self);
	if (index != -1 && index < Array.Count) {
		Array.RemoveItem(index);
	}
}

// gamemd 0x7286D0 TubeClass::GetClassID(CLSID *) const
long OPENYR_SYSTEM_CALL TubeClass::GetClassID(ClassID * id) const
{
	if (id == nullptr) {
		return static_cast<long>(0x80004003u); // E_POINTER
	}
	// The four dwords: 0B4CA41C, 11D1B3A7, 600057B4, 79A9C697.
	*id = ClassID{0x0B4CA41Cu, 0xB3A7, 0x11D1, {0xB4, 0x57, 0x00, 0x60, 0x97, 0xC6, 0xA9, 0x79}};
	return 0;
}

// gamemd 0x728630 TubeClass::ComputeCRC(CRCEngine &) const
void TubeClass::ComputeCRC(CRCEngine & crc) const
{
	AbstractClass::ComputeCRC(crc);
	crc(EnterCell.X);
	crc(EnterCell.Y);
	crc(ExitCell.X);
	crc(ExitCell.Y);
	crc(ExitFace);
	for (int i = 0; i < 100; ++i) {
		crc(Faces[i]);
	}
	crc(FaceCount);
}

namespace {

void Put32At(unsigned char * image, int offset, unsigned value)
{
	image[offset] = static_cast<unsigned char>(value);
	image[offset + 1] = static_cast<unsigned char>(value >> 8);
	image[offset + 2] = static_cast<unsigned char>(value >> 16);
	image[offset + 3] = static_cast<unsigned char>(value >> 24);
}

unsigned Get32At(unsigned char const * image, int offset)
{
	return static_cast<unsigned>(image[offset]) | static_cast<unsigned>(image[offset + 1]) << 8
		| static_cast<unsigned>(image[offset + 2]) << 16 | static_cast<unsigned>(image[offset + 3]) << 24;
}

} // namespace

// Not game functions: the image helpers of AbstractClass, extended with
// the tube's fields.
void TubeClass::Pack_Image(unsigned char * image) const
{
	AbstractClass::Pack_Image(image);
	Put32At(image, 0x24, static_cast<unsigned short>(EnterCell.X) | static_cast<unsigned>(static_cast<unsigned short>(EnterCell.Y)) << 16);
	Put32At(image, 0x28, static_cast<unsigned short>(ExitCell.X) | static_cast<unsigned>(static_cast<unsigned short>(ExitCell.Y)) << 16);
	Put32At(image, 0x2C, static_cast<unsigned>(ExitFace));
	for (int i = 0; i < 100; ++i) {
		Put32At(image, 0x30 + i * 4, static_cast<unsigned>(Faces[i]));
	}
	Put32At(image, 0x1C0, static_cast<unsigned>(FaceCount));
}

void TubeClass::Unpack_Image(unsigned char const * image)
{
	AbstractClass::Unpack_Image(image);
	unsigned word = Get32At(image, 0x24);
	EnterCell = CellStruct{static_cast<short>(word), static_cast<short>(word >> 16)};
	word = Get32At(image, 0x28);
	ExitCell = CellStruct{static_cast<short>(word), static_cast<short>(word >> 16)};
	ExitFace = static_cast<int>(Get32At(image, 0x2C));
	for (int i = 0; i < 100; ++i) {
		Faces[i] = static_cast<int>(Get32At(image, 0x30 + i * 4));
	}
	FaceCount = static_cast<int>(Get32At(image, 0x1C0));
}

// gamemd 0x7281A0 TubeClass::Load(IStream *)
long OPENYR_SYSTEM_CALL TubeClass::Load(IStream * stream)
{
	long const result = Internal_Load(stream); // 0x410380
	if (static_cast<int>(result) < 0) {
		return result;
	}
	// The AbstractClass constructor 0x410170 in place, then the tube's
	// vtables (the language's part here).
	UniqueID = -1;          // +0x10
	Unknown18 = nullptr;    // +0x18
	RefCount = 0;           // +0x1C
	Dirty = false;          // +0x20
	AbstractFlags &= 0xF8;  // +0x14
	return 0;
}

// gamemd 0x7281E0 TubeClass::Save(IStream *, BOOL)
long OPENYR_SYSTEM_CALL TubeClass::Save(IStream * stream, int clearDirty)
{
	long const result = Internal_Save(stream, clearDirty); // 0x410320
	if (static_cast<int>(result) < 0) {
		return result;
	}
	return 0;
}

#include "runtime/vectorclass.h"

// The vector functions the executable holds for TubeClass *: each is a
// template body of runtime/vectorclass.h again (tools/vectors.py compared its
// normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x4EFAD0 VectorClass<TubeClass *>::~VectorClass() (deleting)
// gamemd 0x4EFB20 DynamicVectorClass<TubeClass *>::~DynamicVectorClass() (deleting)
template VectorClass<TubeClass *>::~VectorClass();
// gamemd 0x4EA8E0 VectorClass<TubeClass *>::operator==(VectorClass<TubeClass *> const &) const
template bool VectorClass<TubeClass *>::operator==(VectorClass<TubeClass *> const &) const;
// gamemd 0x4EA920 VectorClass<TubeClass *>::SetCapacity(int, TubeClass * *)
template bool VectorClass<TubeClass *>::SetCapacity(int, TubeClass * *);
// gamemd 0x4EAA60 DynamicVectorClass<TubeClass *>::SetCapacity(int, TubeClass * *)
template bool DynamicVectorClass<TubeClass *>::SetCapacity(int, TubeClass * *);
// gamemd 0x4EA9D0 VectorClass<TubeClass *>::Clear()
template void VectorClass<TubeClass *>::Clear();
// gamemd 0x4E8600 DynamicVectorClass<TubeClass *>::Clear()
template void DynamicVectorClass<TubeClass *>::Clear();
// gamemd 0x4EAA00 VectorClass<TubeClass *>::FindItemIndex(TubeClass * const &) const
template int VectorClass<TubeClass *>::FindItemIndex(TubeClass * const &) const;
// gamemd 0x4EAB10 DynamicVectorClass<TubeClass *>::FindItemIndex(TubeClass * const &) const
template int DynamicVectorClass<TubeClass *>::FindItemIndex(TubeClass * const &) const;
// gamemd 0x4EAA40 VectorClass<TubeClass *>::GetItemIndex(TubeClass * const *) const
// gamemd 0x4E8630 VectorClass<TubeClass *>::GetItemIndex(TubeClass * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<TubeClass *>::GetItemIndex(TubeClass * const *) const;
// gamemd 0x4E8650 VectorClass<TubeClass *>::GetItem(int) const
template TubeClass * VectorClass<TubeClass *>::GetItem(int) const;

#include "runtime/structures.h"

// gamemd 0x728200 TubeClass::Validate_All() (?)
void TubeClass::Validate_All()
{
	short number = -1;
	int count = ArrayCount; // 0x8B4148
	for (int i = 0; i < count; ++i) {
		TubeClass * const tube = ArrayItems[i]; // 0x8B413C
		CellClass * const cell = MapClass::Instance.GetCellAt(tube->EnterCell); // +0x24; 0x5657A0
		if (!cell->Tile_Is_Tunnel()) { // 0x484AB0
			if (tube != nullptr) {
				delete tube; // slot 8 with 1
			}
			--count;
			cell->TubeIndex = -1; // +0x116
			--i;
		} else {
			++number;
			cell->TubeIndex = number;
		}
	}
}

// gamemd 0x728540 TubeClass::StepsAvoid(CellStruct const *) const (?)
bool TubeClass::StepsAvoid(CellStruct const * cell) const
{
	CellStruct at = EnterCell; // +0x24
	if (at.X == cell->X && at.Y == cell->Y) {
		return true;
	}
	if (Faces[0] == -1) { // +0x30
		return true;
	}
	for (int const * face = Faces;; ) {
		CellStruct const offset = Unsorted::AdjacentCell[*face & 7]; // 0x89F688
		++face;
		at.X = static_cast<short>(at.X + offset.X);
		at.Y = static_cast<short>(at.Y + offset.Y);
		if (at.X == cell->X && at.Y == cell->Y) {
			return false;
		}
		if (*face == -1) {
			return true;
		}
	}
}

// gamemd 0x7285D0 TubeClass::AddStep(int) (?)
void TubeClass::AddStep(int face)
{
	if (FaceCount < 99) { // +0x1C0
		Faces[FaceCount] = face; // +0x30
		++FaceCount;
		Faces[FaceCount] = -1;
	}
	CellStruct const offset = Unsorted::AdjacentCell[face & 7]; // 0x89F688
	ExitCell = CellStruct{static_cast<short>(ExitCell.X + offset.X), static_cast<short>(ExitCell.Y + offset.Y)}; // +0x28
}
