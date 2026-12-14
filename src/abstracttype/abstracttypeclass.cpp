#include "abstracttype/abstracttypeclass.h"

#include "ini/iniclass.h"
#include "library/gamma12.h"
#include "library/library.h"
#include "text/stringtable.h"

#include <cstdint>
#include <cstdio>
#include <cstring>

// gamemd 0x4E7B60 AbstractTypeClass::Array initializer (?)
// gamemd 0x4E7BA0 AbstractTypeClass::Array exit routine (?)
DynamicVectorClass<AbstractTypeClass *> AbstractTypeClass::Array;

namespace {

// The empty wide string at 0x887734 every new type's UIName points at.
WideChar const EmptyUIName[1] = {0};

} // namespace

// gamemd 0x410800 AbstractTypeClass::AbstractTypeClass(char const *)
AbstractTypeClass::AbstractTypeClass(char const * id)
	: AbstractClass()
{
	ID[0] = '\0';
	UINameLabel[0] = '\0';
	Name[0] = '\0';
	// The original stores the four vtable pointers here.

	// The ID is strncpy'd into a 25-byte local (24 characters and a
	// terminator) and that local copied whole into the object. A null
	// `id` gets the object's own address printed with "%08X" (the string at
	// 0x817828); on a 64-bit host that is the low 32 bits of the address.
	if constexpr (Library::Points) {
		// LIBRARY Gamma12 "Warning When a Too Long ID is Used" (Ares 3.0).
		Library::Gamma12::Long_Id(id);
	}
	char buffer[0x18 + 1];
	if (id == nullptr) {
		char address[16];
		std::snprintf(address, sizeof(address), "%08X",
		              static_cast<unsigned>(reinterpret_cast<std::uintptr_t>(this)));
		std::strncpy(buffer, address, 0x18);
	} else {
		std::strncpy(buffer, id, 0x18);
	}
	buffer[0x18] = '\0';
	std::memcpy(ID, buffer, sizeof(ID));

	// Name starts as the ID, through a 49-byte local the same way.
	char name[0x30 + 1];
	std::strncpy(name, ID, 0x30);
	name[0x30] = '\0';
	std::memcpy(Name, name, sizeof(Name));

	UIName = EmptyUIName;

	// DynamicVectorClass::AddItem, inlined in the original: appended when
	// there is room, or when the vector may grow and does.
	Array.AddItem(this);
}

AbstractTypeClass::AbstractTypeClass(NoInit tag)
	: AbstractClass(tag) // 0x4101C0
{
	ConstructNoInit();
}

// gamemd 0x410960 AbstractTypeClass::AbstractTypeClass(noinit_t)
void AbstractTypeClass::ConstructNoInit()
{
	// (The original runs AbstractClass's no-init constructor, 0x4101C0, and
	// stores the four vtable pointers 0x7E2000, 0x7E1FE4, 0x7E1FDC,
	// 0x7E1FD4 first: the compiler's part, or the caller's when this runs
	// in place.)
	if (UINameLabel[0] != '\0') { // +0x3D
		UIName = StringTable::LoadString(UINameLabel, nullptr, "D:\\ra2mdpost\\AbsType.cpp", 0x7F); // +0x60; 0x734E60
	} else {
		UIName = EmptyUIName; // 0x887734
	}
}

// The destructor and, in the vtable (slot 8), its deleting variant, which
// holds the same body inlined. The AbstractClass part that follows only
// puts the base vtable pointers back (0x4101F0, the same bytes as the
// loading constructor).
// gamemd 0x4109C0 AbstractTypeClass::~AbstractTypeClass()
// gamemd 0x410C30 AbstractTypeClass::~AbstractTypeClass() (deleting)
AbstractTypeClass::~AbstractTypeClass()
{
	// DynamicVectorClass::RemoveItem inlined after the search (slot 4).
	AbstractTypeClass * const self = this;
	int const index = Array.FindItemIndex(self);
	if (index != -1 && index < Array.Count) {
		Array.RemoveItem(index);
	}
}

// gamemd 0x410A60 AbstractTypeClass::LoadFromINI(CCINIClass*)
bool AbstractTypeClass::LoadFromINI(INIClass * ini)
{
	ini->Reset();
	if (ini->GetSection(ID) == nullptr) {
		return false;
	}
	// Each value is read into a 1024-byte buffer with the current field as
	// the default, then strncpy'd into a local of the field's size (one
	// character fewer, plus the terminator) and copied over the field.
	char buffer[0x400];
	ini->ReadString(ID, "Name", Name, buffer, 0x31);
	char name[0x31];
	std::strncpy(name, buffer, 0x30);
	name[0x30] = '\0';
	std::memcpy(Name, name, sizeof(Name));
	ini->ReadString(ID, "UIName", UINameLabel, buffer, 0x20);
	char label[0x20];
	std::strncpy(label, buffer, 0x1F);
	label[0x1F] = '\0';
	std::memcpy(UINameLabel, label, sizeof(UINameLabel));
	if (UINameLabel[0] != '\0') {
		// The pseudocode keeps only the debug arguments of the call (the
		// source file and line 215); the label is the lookup key and no
		// extra value is asked for.
		UIName = StringTable::LoadString(UINameLabel, nullptr, "D:\\ra2mdpost\\AbsType.cpp", 0xD7);
	} else {
		UIName = EmptyUIName;
	}
	return true;
}

// gamemd 0x410B90 AbstractTypeClass::SaveToINI(CCINIClass*)
bool AbstractTypeClass::SaveToINI(INIClass * ini)
{
	ini->Clear(ID, nullptr);
	ini->WriteString(ID, "Name", Name);
	if (UINameLabel[0] != '\0') {
		ini->WriteString(ID, "UIName", UINameLabel);
	}
	return true;
}

#include "runtime/crc.h"

// gamemd 0x410BE0 AbstractTypeClass::ComputeCRC(CRCEngine &) const
void AbstractTypeClass::ComputeCRC(CRCEngine & crc) const
{
	AbstractClass::ComputeCRC(crc);
	crc(static_cast<char const *>(ID));          // +0x24
	crc(static_cast<char const *>(Name));        // +0x64
	crc(static_cast<char const *>(UINameLabel)); // +0x3D
}

#include "runtime/vectorclass.h"

// The vector functions the executable holds for AbstractTypeClass *: each is a
// template body of runtime/vectorclass.h again (tools/vectors.py compared its
// normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x4F0E30 VectorClass<AbstractTypeClass *>::~VectorClass() (deleting)
// gamemd 0x4F0E80 DynamicVectorClass<AbstractTypeClass *>::~DynamicVectorClass() (deleting)
template VectorClass<AbstractTypeClass *>::~VectorClass();
// gamemd 0x4EF280 VectorClass<AbstractTypeClass *>::operator==(VectorClass<AbstractTypeClass *> const &) const
template bool VectorClass<AbstractTypeClass *>::operator==(VectorClass<AbstractTypeClass *> const &) const;
// gamemd 0x4EF2C0 VectorClass<AbstractTypeClass *>::SetCapacity(int, AbstractTypeClass * *)
template bool VectorClass<AbstractTypeClass *>::SetCapacity(int, AbstractTypeClass * *);
// gamemd 0x4EF400 DynamicVectorClass<AbstractTypeClass *>::SetCapacity(int, AbstractTypeClass * *)
template bool DynamicVectorClass<AbstractTypeClass *>::SetCapacity(int, AbstractTypeClass * *);
// gamemd 0x4EF370 VectorClass<AbstractTypeClass *>::Clear()
template void VectorClass<AbstractTypeClass *>::Clear();
// gamemd 0x4E91A0 DynamicVectorClass<AbstractTypeClass *>::Clear()
template void DynamicVectorClass<AbstractTypeClass *>::Clear();
// gamemd 0x4EF3A0 VectorClass<AbstractTypeClass *>::FindItemIndex(AbstractTypeClass * const &) const
template int VectorClass<AbstractTypeClass *>::FindItemIndex(AbstractTypeClass * const &) const;
// gamemd 0x4EF4B0 DynamicVectorClass<AbstractTypeClass *>::FindItemIndex(AbstractTypeClass * const &) const
template int DynamicVectorClass<AbstractTypeClass *>::FindItemIndex(AbstractTypeClass * const &) const;
// gamemd 0x4EF3E0 VectorClass<AbstractTypeClass *>::GetItemIndex(AbstractTypeClass * const *) const
// gamemd 0x4E91D0 VectorClass<AbstractTypeClass *>::GetItemIndex(AbstractTypeClass * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<AbstractTypeClass *>::GetItemIndex(AbstractTypeClass * const *) const;
// gamemd 0x4E91F0 VectorClass<AbstractTypeClass *>::GetItem(int) const
template AbstractTypeClass * VectorClass<AbstractTypeClass *>::GetItem(int) const;

#include "platform/stricmp.h"

// gamemd 0x410A40 AbstractTypeClass::IsNamed(char const *) const (?)
bool AbstractTypeClass::IsNamed(char const * id) const
{
	return Platform_Stricmp(id, ID) == 0;
}

#include "trigger/triggerimage.h"

void AbstractTypeClass::Pack_Image(unsigned char * image) const
{
	AbstractClass::Pack_Image(image);
	std::memcpy(image + 0x24, ID, sizeof ID);
	std::memcpy(image + 0x3D, UINameLabel, sizeof UINameLabel);
	TriggerImage::Put32(image, 0x60, static_cast<unsigned>(reinterpret_cast<std::uintptr_t>(UIName)));
	std::memcpy(image + 0x64, Name, sizeof Name);
}

void AbstractTypeClass::Unpack_Image(unsigned char const * image)
{
	AbstractClass::Unpack_Image(image);
	std::memcpy(ID, image + 0x24, sizeof ID);
	std::memcpy(UINameLabel, image + 0x3D, sizeof UINameLabel);
	std::memcpy(Name, image + 0x64, sizeof Name);
}
