// VERIFIES 0x4C6C50
// EventClass's AddressChange constructor (wave 14b, lower range). Expected
// bytes by hand from the constructor's stores: kind 0x29, the house index,
// the frame at +0x03, the player byte at +0x07 and the first four bytes of
// the address's node at +0x08; a negative house index makes an Empty event
// for house -1 with the data untouched.
#include "event/eventclass.h"

#include "game/globals.h"
#include "ipx/ipxaddressclass.h"

#include <cstdio>
#include <cstring>
#include <new>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

unsigned char Byte(EventClass const & event, int offset)
{
	return reinterpret_cast<unsigned char const *>(&event)[offset];
}

unsigned Word(EventClass const & event, int offset)
{
	unsigned char bytes[4];
	std::memcpy(bytes, reinterpret_cast<char const *>(&event) + offset, 4);
	return bytes[0] | (bytes[1] << 8) | (bytes[2] << 16) | (static_cast<unsigned>(bytes[3]) << 24);
}

} // namespace

int main()
{
	unsigned char const network[4] = {0xAA, 0xBB, 0xCC, 0xDD};
	unsigned char const node[6] = {192, 168, 1, 7, 0x12, 0x34};
	IPXAddressClass address;
	std::memcpy(address.NetworkNumber, network, 4);
	std::memcpy(address.NodeAddress, node, 6);
	Unsorted::CurrentFrame = 0x01020304;

	alignas(EventClass) unsigned char storage[sizeof(EventClass)];
	std::memset(storage, 0x5A, sizeof storage);
	EventClass * const event = new (storage) EventClass(3, &address, 6);
	Check("kind AddressChange (0x29), house 3", Byte(*event, 0) == 0x29 && event->Type == EventType::AddressChange
		&& Byte(*event, 2) == 3);
	Check("the frame at +0x03", Word(*event, 3) == 0x01020304u);
	Check("the player at +0x07", Byte(*event, 7) == 6 && event->AddressChange.PlayerID == 6);
	Check("the node's first four bytes at +0x08", Byte(*event, 8) == 192 && Byte(*event, 9) == 168
		&& Byte(*event, 10) == 1 && Byte(*event, 11) == 7);
	Check("the rest untouched (no network number, no last node bytes)", Byte(*event, 12) == 0x5A
		&& Byte(*event, 13) == 0x5A);

	std::memset(storage, 0x5A, sizeof storage);
	EventClass * const empty = new (storage) EventClass(-1, &address, 6);
	Check("no house: Empty for house -1, the frame", Byte(*empty, 0) == 0 && Byte(*empty, 2) == 0xFF
		&& Word(*empty, 3) == 0x01020304u);
	Check("no house: the data untouched", Byte(*empty, 7) == 0x5A && Byte(*empty, 8) == 0x5A);
	Unsorted::CurrentFrame = 0;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
