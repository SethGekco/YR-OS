// VERIFIES 0x4C6720
// EventClass's one-word constructor (wave 17b, lower range). Expected bytes
// by hand from the constructor's stores: the kind byte, the house index at
// +0x02, the frame at +0x03 and the word at +0x07; a negative house index
// makes an Empty event for house -1 with the word untouched.
#include "event/eventclass.h"

#include "game/globals.h"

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
	Unsorted::CurrentFrame = 0x0A0B0C0D;

	alignas(EventClass) unsigned char storage[sizeof(EventClass)];
	std::memset(storage, 0x5A, sizeof storage);
	EventClass * event = new (storage) EventClass(2, EventType::GameSpeed, 5);
	Check("speed: kind GameSpeed (0x0D), house 2", Byte(*event, 0) == 0x0D && Byte(*event, 2) == 2);
	Check("speed: the frame at +0x03", Word(*event, 3) == 0x0A0B0C0Du);
	Check("speed: the word at +0x07", Word(*event, 7) == 5u && event->Ally.HouseID == 5);
	Check("speed: the byte after the word untouched", Byte(*event, 11) == 0x5A);

	std::memset(storage, 0x5A, sizeof storage);
	event = new (storage) EventClass(0, EventType::RemovePlayer, -7);
	Check("remove: kind 0x23, house 0, the whole word", Byte(*event, 0) == 0x23 && Byte(*event, 2) == 0
		&& Word(*event, 7) == 0xFFFFFFF9u);

	// The house index is stored as its low byte.
	std::memset(storage, 0x5A, sizeof storage);
	event = new (storage) EventClass(0x105, EventType::Ally, 1);
	Check("ally: the house's low byte", Byte(*event, 0) == 0x03 && Byte(*event, 2) == 0x05 && Word(*event, 7) == 1u);

	std::memset(storage, 0x5A, sizeof storage);
	event = new (storage) EventClass(-1, EventType::FallbackHost, 9);
	Check("negative house: Empty for house -1", Byte(*event, 0) == 0 && Byte(*event, 2) == 0xFF
		&& event->Type == EventType::Empty);
	Check("negative house: the frame still", Word(*event, 3) == 0x0A0B0C0Du);
	Check("negative house: the word untouched", Word(*event, 7) == 0x5A5A5A5Au);

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
