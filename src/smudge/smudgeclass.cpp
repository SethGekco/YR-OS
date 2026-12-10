#include "smudge/smudgeclass.h"

#include "game/globals.h"
#include "smudge/smudgetypeclass.h"
#include "cell/cellclass.h"
#include "map/mapclass.h"
#include "swizzle/swizzlemanagerclass.h"
#include "trigger/triggerimage.h"
#include "ini/cciniclass.h"
#include "runtime/gamenew.h"
#include "runtime/fixes.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include <cstdint>

// gamemd 0x4E69E0 SmudgeClass::Array initializer (?)
// gamemd 0x4E6A20 SmudgeClass::Array exit routine (?)
DynamicVectorClass<SmudgeClass *> SmudgeClass::Array; // 0xA8B1E0
int SmudgeClass::PlacingOwnerIndex = -1;             // 0x83FFD8

// gamemd 0x6B4A50 SmudgeClass::SmudgeClass(SmudgeTypeClass *, CoordStruct const &, int)
SmudgeClass::SmudgeClass(SmudgeTypeClass * type, CoordStruct const & coords, int ownerIndex)
	: Type(type)
{
	Create_ID();
	Array.AddItem(this);
	// The zero coordinates at 0xB0B728 mean "put it nowhere".
	if (coords.X != 0 || coords.Y != 0 || coords.Z != 0) {
		PlacingOwnerIndex = ownerIndex;
		// Direct calls of ObjectClass's bodies, not through the vtable.
		if (!ObjectClass::Unlimbo(coords, DirType::North)) {
			// Quirk kept: the index is not set back on this path.
			ObjectClass::UnInit();
			return;
		}
		PlacingOwnerIndex = -1;
	}
}

// gamemd 0x6B4B40 SmudgeClass::~SmudgeClass()
// gamemd 0x6B4FA0 SmudgeClass::~SmudgeClass() (deleting)
SmudgeClass::~SmudgeClass()
{
	AbstractClass::AnnounceExpiredPointer(this, true);
	// DynamicVectorClass::RemoveItem inlined after the search (slot 4).
	SmudgeClass * const self = this;
	int const index = Array.FindItemIndex(self);
	if (index != -1 && index < Array.Count) {
		Array.RemoveItem(index);
	}
	if (Game::IsActive) { // 0xA8E9A0
		ObjectClass::Limbo(); // a direct call
	}
	Type = nullptr;
	// ObjectClass::~ObjectClass (0x5F3B80) follows.
}

// gamemd 0x6B4F50 SmudgeClass::GetClassID(CLSID *) const
long OPENYR_SYSTEM_CALL SmudgeClass::GetClassID(ClassID * id) const
{
	if (id == nullptr) {
		return static_cast<long>(0x80004003u); // E_POINTER
	}
	// The four dwords: 0E272DC5, 11D19C0F, A00009B7, D1AFDD24.
	*id = ClassID{0x0E272DC5u, 0x9C0F, 0x11D1, {0xB7, 0x09, 0x00, 0xA0, 0x24, 0xDD, 0xAF, 0xD1}};
	return 0;
}

// gamemd 0x6B4EA0 SmudgeClass::Load(IStream *)
long OPENYR_SYSTEM_CALL SmudgeClass::Load(IStream * stream)
{
	long const result = ObjectClass::Load(stream); // 0x5F5E80
	if (static_cast<int>(result) < 0) {
		return result;
	}
	// The no-init constructor (0x5F3B50, then the four vtable words) sets
	// nothing the object does not have.
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&Type)); // 0xB0C110; 0x6CF240; +0xAC
	return result;
}

// gamemd 0x6B4F00 SmudgeClass::Save(IStream *, BOOL)
long OPENYR_SYSTEM_CALL SmudgeClass::Save(IStream * stream, int clearDirty)
{
	return Internal_Save(stream, clearDirty); // 0x410320
}

// gamemd 0x6B4F20 SmudgeClass::GetType() const
ObjectTypeClass * SmudgeClass::GetType() const
{
	return Type;
}

// gamemd 0x6B4BE0 SmudgeClass::Mark(MarkType)
bool SmudgeClass::Mark(MarkType mark)
{
	if (!ObjectClass::Mark(mark) || (mark != MarkType::Down && mark != MarkType::ChangeRedraw)) {
		return false;
	}
	CellStruct buffer;
	CellStruct const cell = *GetMapCoords(&buffer); // slot 110
	// During scenario setup and in Armageddon mode the cells are not
	// asked.
	if (Unsorted::ScenarioInit > 0 || Unsorted::ArmageddonMode || Type->CanPlaceHere(&cell, true)) { // 0xA8E7AC, 0xA8ED6B
		Type->PlaceAt(&cell);
	}
	IsOnMap = false; // +0x74
	UnInit();        // slot 62
	return true;
}

void SmudgeClass::Pack_Image(unsigned char * image) const
{
	using namespace TriggerImage;
	ObjectClass::Pack_Image(image);
	// The pointer as a four-byte id: the low 32 bits of the host address.
	Put32(image, 0xAC, IdOf(Type));
}

void SmudgeClass::Unpack_Image(unsigned char const * image)
{
	using namespace TriggerImage;
	ObjectClass::Unpack_Image(image);
	// The saving process's id; Load hands it to the swizzle manager.
	Type = FromId<SmudgeTypeClass>(Get32(image, 0xAC));
}

#include "runtime/vectorclass.h"

// The vector functions the executable holds for SmudgeClass *: each is a
// template body of runtime/vectorclass.h again (tools/vectors.py compared its
// normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x4EFD50 VectorClass<SmudgeClass *>::~VectorClass() (deleting)
// gamemd 0x4EFDA0 DynamicVectorClass<SmudgeClass *>::~DynamicVectorClass() (deleting)
template VectorClass<SmudgeClass *>::~VectorClass();
// gamemd 0x4EB260 VectorClass<SmudgeClass *>::operator==(VectorClass<SmudgeClass *> const &) const
template bool VectorClass<SmudgeClass *>::operator==(VectorClass<SmudgeClass *> const &) const;
// gamemd 0x4EB2A0 VectorClass<SmudgeClass *>::SetCapacity(int, SmudgeClass * *)
template bool VectorClass<SmudgeClass *>::SetCapacity(int, SmudgeClass * *);
// gamemd 0x4EB3E0 DynamicVectorClass<SmudgeClass *>::SetCapacity(int, SmudgeClass * *)
template bool DynamicVectorClass<SmudgeClass *>::SetCapacity(int, SmudgeClass * *);
// gamemd 0x4EB350 VectorClass<SmudgeClass *>::Clear()
template void VectorClass<SmudgeClass *>::Clear();
// gamemd 0x4E8780 DynamicVectorClass<SmudgeClass *>::Clear()
template void DynamicVectorClass<SmudgeClass *>::Clear();
// gamemd 0x4EB380 VectorClass<SmudgeClass *>::FindItemIndex(SmudgeClass * const &) const
template int VectorClass<SmudgeClass *>::FindItemIndex(SmudgeClass * const &) const;
// gamemd 0x4EB490 DynamicVectorClass<SmudgeClass *>::FindItemIndex(SmudgeClass * const &) const
template int DynamicVectorClass<SmudgeClass *>::FindItemIndex(SmudgeClass * const &) const;
// gamemd 0x4EB3C0 VectorClass<SmudgeClass *>::GetItemIndex(SmudgeClass * const *) const
// gamemd 0x4E87B0 VectorClass<SmudgeClass *>::GetItemIndex(SmudgeClass * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<SmudgeClass *>::GetItemIndex(SmudgeClass * const *) const;
// gamemd 0x4E87D0 VectorClass<SmudgeClass *>::GetItem(int) const
template SmudgeClass * VectorClass<SmudgeClass *>::GetItem(int) const;

// gamemd 0x6B4C80 SmudgeClass::Read_INI(CCINIClass &) (?)
void SmudgeClass::Read_INI(CCINIClass & ini)
{
	ini.Reset(); // 0x526B00
	int const count = ini.GetKeyCount("Smudge"); // 0x81732C; 0x526960
	for (int i = 0; i < count; ++i) {
		char line[0x80];
		ini.ReadString("Smudge", ini.GetKeyName("Smudge", i), nullptr, line, sizeof(line)); // 0x526CC0, 0x528A10
		// strtok (0x7C9CC2) over "," (0x817F70); atoi (0x7C9BFD).
		char const * const name = std::strtok(line, ",");
		// An empty entry: the executable looks the null up, which answers
		// -1 (FindIndex tests for null), so it is skipped.
		int const type = SmudgeTypeClass::FindIndex(name); // 0x6B5440
		if (type == -1) {
			continue;
		}
		char const * const xText = std::strtok(nullptr, ",");
		if (xText == nullptr) {
			continue;
		}
		short const x = static_cast<short>(std::atoi(xText));
		char const * const yText = std::strtok(nullptr, ",");
		if constexpr (Fixes::Enabled) {
			// FIX SmudgeIniMissingY: the executable hands atoi the null of
			// an entry without a y (a read through it, a fault); this skips
			// the entry.
			if (yText == nullptr) {
				continue;
			}
		}
		short const y = static_cast<short>(std::atoi(yText)); // not tested for null
		char const * const flag = std::strtok(nullptr, ",");
		if (flag != nullptr && std::atoi(flag) != 0) {
			continue;
		}
		CoordStruct const where{x * 0x100 + 0x80, y * 0x100 + 0x80, 0};
		GameNew<SmudgeClass>(SmudgeTypeClass::Array.Items[type], where, -1); // operator new 0xB0; 0x6B4A50; 0xA8EC1C
	}
}

// gamemd 0x6B4DD0 SmudgeClass::Write_INI(CCINIClass &) (?)
void SmudgeClass::Write_INI(CCINIClass & ini)
{
	char const * const section = "Smudge"; // through the pointer at 0x7F32C8 (0x81732C), read at each use
	ini.Clear(section, nullptr); // 0x5257C0
	int written = 0;
	for (int y = 0; y < 0x200; ++y) {
		for (int x = 0; x < 0x200; ++x) {
			CellStruct const at{static_cast<short>(x), static_cast<short>(y)};
			CellClass const * const cell = MapClass::Instance.GetCellAt(at); // 0x87F7E8; 0x5657A0
			if (cell->SmudgeTypeIndex == -1 || cell->SmudgeData != 0) { // +0x48; +0x11F
				continue;
			}
			SmudgeTypeClass const * const type = SmudgeTypeClass::Array.Items[cell->SmudgeTypeIndex]; // 0xA8EC1C
			char key[12];
			std::snprintf(key, sizeof(key), "%d", written); // 0x817F6C; 0x7C8EF4
			char value[128];
			// The data byte is read again for the text: always 0 here.
			std::snprintf(value, sizeof(value), "%s,%d,%d,%d", type->ID, x, y, cell->SmudgeData); // 0x83FFFC; +0x24
			ini.WriteString(section, key, value); // 0x528660
			++written;
		}
	}
}
