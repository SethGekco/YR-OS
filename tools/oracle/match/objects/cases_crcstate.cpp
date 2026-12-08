// The whole CRC engine (value, staged count and all four staging bytes)
// after bytes are staged, one at a time or through the buffer form, and
// (every other run) the value taken: the executable writes a short word's
// padding into the staging buffer itself.
#include "runtime/crc.h"

#include "match.h"

#include <cstring>

using namespace Match;

MATCH(0x4A1DE0, "CRCEngine: the whole engine after staged bytes (and a value)", 1200)
{
	CRCEngine mine(static_cast<unsigned>(c.Random.AnyInt()));
	// Room past the engine: with a word full, the executable's inlined
	// value stores its padding byte one past the object.
	unsigned char theirs[sizeof mine + 4] = {};
	std::memcpy(theirs, &mine, sizeof mine);
	int const count = c.Random.Range(0, 9);
	char bytes[9];
	for (int i = 0; i < count; ++i)
		bytes[i] = static_cast<char>(c.Random.Range(0, 255));
	// One at a time (operator()(char)) or in one or two buffers
	// (operator()(void const *, int), which answers the value, padded).
	int const how = c.Random.Range(0, 2);
	int const cut = c.Random.Range(0, count);
	c.Note("%d bytes staged %s (cut at %d)", count, how == 0 ? "one at a time" : how == 1 ? "in one buffer" : "in two buffers", cut);
	unsigned theirValue = 0, myValue = 0;
	if (!c.Theirs([&] {
		if (how == 0) {
			for (int i = 0; i < count; ++i)
				Thiscall<void>(0x4A1C10, theirs, bytes[i]); // operator()(char)
		} else if (how == 1) {
			Thiscall<unsigned>(0x4A1DE0, theirs, static_cast<void const *>(bytes), count);
		} else {
			Thiscall<unsigned>(0x4A1DE0, theirs, static_cast<void const *>(bytes), cut);
			Thiscall<unsigned>(0x4A1DE0, theirs, static_cast<void const *>(bytes + cut), count - cut);
		}
		if (c.Run % 2 == 0)
			theirValue = Thiscall<unsigned>(0x4A1DE0, theirs, static_cast<void const *>(nullptr), 0);
	}))
		return;
	if (!c.Ours([&] {
		if (how == 0) {
			for (int i = 0; i < count; ++i)
				mine(bytes[i]);
		} else if (how == 1) {
			mine(bytes, count);
		} else {
			mine(bytes, cut);
			mine(bytes + cut, count - cut);
		}
		if (c.Run % 2 == 0)
			myValue = mine();
	}))
		return;
	c.Expect("the value", theirValue, myValue);
	c.Expect_Bytes("the engine", theirs, &mine, sizeof mine);
}
