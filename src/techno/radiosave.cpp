// RadioClass's own slots of the AbstractClass interface (wave 15b, upper
// range): the link vector in a saved game, in the sync CRC and when a
// pointer expires, and the destructor.

#include "techno/radioclass.h"

#include "platform/com.h"
#include "runtime/crc.h"
#include "swizzle/swizzlemanagerclass.h"
#include "techno/technoclass.h"
#include "trigger/triggerimage.h"

#include <cstdint>

namespace {

unsigned Word(unsigned char const (&bytes)[4])
{
	return static_cast<unsigned>(bytes[0]) | static_cast<unsigned>(bytes[1]) << 8
		| static_cast<unsigned>(bytes[2]) << 16 | static_cast<unsigned>(bytes[3]) << 24;
}

void PutWord(unsigned char (&bytes)[4], unsigned value)
{
	for (int i = 0; i < 4; ++i) {
		bytes[i] = static_cast<unsigned char>(value >> (8 * i));
	}
}

} // namespace

// gamemd 0x65AEB0 RadioClass::~RadioClass() (deleting)
RadioClass::~RadioClass()
{
	// The vtables are set back to RadioClass's; RadioLinks' destructor
	// (inline: vtable 0x7E180C, Items freed when the vector allocated
	// them, IsAllocated and Capacity cleared) runs here as the member's;
	// then ObjectClass's destructor (0x5F3B80) and, with flag 1, the
	// memory is freed.
}

// gamemd 0x65AAC0 RadioClass::PointerExpired(AbstractClass *, bool)
void RadioClass::PointerExpired(AbstractClass * object, bool removed)
{
	ObjectClass::PointerExpired(object, removed); // 0x5F5230
	for (int i = 0; i < RadioLinks.Capacity; ++i) { // +0xE8
		// The flag is tested inside the loop: a link is dropped only when
		// the object is removed.
		if (RadioLinks.Items[i] == object && removed) { // +0xE4
			RadioLinks.Items[i] = nullptr;
		}
	}
}

// gamemd 0x65AB10 RadioClass::ComputeCRC(CRCEngine &) const
void RadioClass::ComputeCRC(CRCEngine & crc) const
{
	MissionClass::ComputeCRC(crc); // 0x5B3970
	crc(RadioLinks.Capacity);      // +0xE8; 0x4A1D50
	for (int i = 0; i < RadioLinks.Capacity; ++i) {
		TechnoClass const * const link = RadioLinks.Items[i];
		if (link != nullptr) {
			crc(link->Fetch_ID());                     // the IRTTITypeInfo interface's slot 4
			crc(static_cast<int>(link->WhatAmI()));    // slot 11
		}
	}
}

// gamemd 0x65AB80 RadioClass::Load(IStream *)
long OPENYR_SYSTEM_CALL RadioClass::Load(IStream * stream)
{
	long result = ObjectClass::Load(stream); // 0x5F5E80
	if (static_cast<int>(result) < 0) {
		return result;
	}
	// The vector's no-init constructor over the image (vtable 0x7E180C):
	// what the image held is forgotten, nothing freed.
	RadioLinks.Items = nullptr;      // +0xE4
	RadioLinks.Capacity = 0;         // +0xE8
	RadioLinks.IsInitialized = true; // +0xEC
	RadioLinks.IsAllocated = false;  // +0xED
	unsigned char bytes[4] = {};
	result = stream->Read(bytes, 4, nullptr); // slot 3 (+0x0C)
	if (static_cast<int>(result) < 0) {
		return result;
	}
	int const count = static_cast<int>(Word(bytes));
	RadioLinks.SetCapacity(count, nullptr); // through the vtable (+0x08)
	for (int i = 0; i < count; ++i) {
		result = stream->Read(bytes, 4, nullptr);
		if (static_cast<int>(result) < 0) {
			return result;
		}
		// The saving process's address, an id until the swizzle manager
		// takes it.
		RadioLinks.Items[i] = reinterpret_cast<TechnoClass *>(static_cast<std::uintptr_t>(Word(bytes)));
	}
	for (int i = 0; i < count; ++i) {
		SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&RadioLinks.Items[i])); // 0xB0C110; 0x6CF240
	}
	return 0;
}

// gamemd 0x65AC40 RadioClass::Save(IStream *, BOOL)
long OPENYR_SYSTEM_CALL RadioClass::Save(IStream * stream, int clearDirty)
{
	long result = Internal_Save(stream, clearDirty); // 0x410320
	if (static_cast<int>(result) < 0) {
		return result;
	}
	int const count = RadioLinks.Capacity; // +0xE8
	unsigned char bytes[4];
	PutWord(bytes, static_cast<unsigned>(count));
	result = stream->Write(bytes, 4, nullptr); // slot 4 (+0x10)
	if (static_cast<int>(result) < 0) {
		return result;
	}
	for (int i = 0; i < count; ++i) {
		PutWord(bytes, static_cast<unsigned>(reinterpret_cast<std::uintptr_t>(RadioLinks.Items[i])));
		result = stream->Write(bytes, 4, nullptr);
		if (static_cast<int>(result) < 0) {
			return result;
		}
	}
	return 0;
}

void RadioClass::Pack_Image(unsigned char * image) const
{
	MissionClass::Pack_Image(image);
	if (Size() < 0xF0) {
		return;
	}
	for (int i = 0; i < 3; ++i) {
		TriggerImage::Put32(image, 0xD4 + 4 * i, static_cast<unsigned>(LastCommands[i])); // +0xD4
	}
}

void RadioClass::Unpack_Image(unsigned char const * image)
{
	MissionClass::Unpack_Image(image);
	if (Size() < 0xF0) {
		return;
	}
	for (int i = 0; i < 3; ++i) {
		LastCommands[i] = static_cast<int>(TriggerImage::Get32(image, 0xD4 + 4 * i));
	}
}
