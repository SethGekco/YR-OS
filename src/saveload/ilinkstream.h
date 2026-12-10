#pragma once

#include "core/basicstructures.h"
#include "platform/storage.h"

// ILinkStream (YRpp Interfaces.h), {0D5CD78E-6470-11D2-9B74-00104B972FE8}:
// how a stream that works over another stream is tied to it. The save
// stream (CStreamClass) has it as its second interface (vtable 0x7E5D94,
// at +0x04 of the object). Slots after IUnknown's three, in the
// platform's order: Link_Stream (+0x0C) ties the object to `stream` (an
// IUnknown that has IStream), Unlink_Stream (+0x10) lets it go, handing it
// back in `*stream` with one more reference when `stream` is given.
struct ILinkStream : Platform::StorageUnknown
{
	virtual long OPENYR_SYSTEM_CALL Link_Stream(Platform::StorageUnknown * stream) = 0;  // +0x0C
	virtual long OPENYR_SYSTEM_CALL Unlink_Stream(Platform::StorageStream ** stream) = 0; // +0x10

	// The interface id, read from the executable's data at 0x7E9530 (the
	// one CStreamClass::QueryInterface compares) and again at 0x83D598
	// (the one ScenarioClass::SaveGame asks for).
	static constexpr ClassID IID{0x0D5CD78Eu, 0x6470, 0x11D2, {0x9B, 0x74, 0x00, 0x10, 0x4B, 0x97, 0x2F, 0xE8}};

protected:
	~ILinkStream() = default;
};
