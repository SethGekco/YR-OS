#include "text/convert.h"

namespace {

int const RingSlots = 8;
int const RingSlotLength = 0x400;

// 8 x 1,024 bytes at 0xB0FE94 with the slot index at 0xB1CF90, and 8 x 1,024
// units at 0xB13F24 with the index at 0xB1CF94. One spare element each: when
// a text fills a slot the original writes its terminator one past the slot
// (into the next slot's first unit, or past the ring from slot 7) before
// forcing the slot's last unit to zero. The write is kept; the spare keeps
// it inside the array.
char NarrowRing[RingSlots * RingSlotLength + 1];
int NarrowRingIndex = 0;
WideChar WideRing[RingSlots * RingSlotLength + 1];
int WideRingIndex = 0;

} // namespace

// gamemd 0x735060 CharToWideString(WideChar * buffer, char const * text, int capacity)
void CharToWideString(WideChar * buffer, char const * text, int capacity)
{
	while (*text != 0 && capacity != 0) {
		*buffer++ = static_cast<unsigned char>(*text++);
		if (capacity != -1) {
			--capacity;
		}
	}
	*buffer = 0;
}

// gamemd 0x735090 WideToCharString(char * buffer, WideChar const * text, int capacity)
void WideToCharString(char * buffer, WideChar const * text, int capacity)
{
	while (*text != 0 && capacity != 0) {
		// Truncated to the low byte.
		*buffer++ = static_cast<char>(*text++);
		if (capacity != -1) {
			--capacity;
		}
	}
	*buffer = 0;
}

// gamemd 0x7350C0 WideToCharRing(WideChar const * text)
// (?) named by behavior, see the header
char * WideToCharRing(WideChar const * text)
{
	if (text == nullptr) {
		return nullptr;
	}
	char * slot = NarrowRing + NarrowRingIndex * RingSlotLength;
	char * out = slot;
	int capacity = RingSlotLength;
	while (*text != 0 && capacity != 0) {
		*out++ = static_cast<char>(*text++);
		if (capacity != -1) {  // never -1 here; kept from the shared loop shape
			--capacity;
		}
	}
	*out = 0;                       // may be slot[0x400], see above
	slot[RingSlotLength - 1] = 0;   // the slot always ends terminated
	NarrowRingIndex = (NarrowRingIndex + 1) & 7;
	return slot;
}

// gamemd 0x735120 CharToWideRing(char const * text)
// (?) named by behavior, see the header
WideChar * CharToWideRing(char const * text)
{
	if (text == nullptr) {
		return nullptr;
	}
	WideChar * slot = WideRing + WideRingIndex * RingSlotLength;
	WideChar * out = slot;
	int capacity = RingSlotLength;
	while (*text != 0 && capacity != 0) {
		*out++ = static_cast<unsigned char>(*text++);
		if (capacity != -1) {
			--capacity;
		}
	}
	*out = 0;
	slot[RingSlotLength - 1] = 0;
	WideRingIndex = (WideRingIndex + 1) & 7;
	return slot;
}
