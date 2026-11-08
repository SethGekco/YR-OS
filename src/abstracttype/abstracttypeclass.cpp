#include "abstracttype/abstracttypeclass.h"

#include <cstdint>
#include <cstdio>
#include <cstring>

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
