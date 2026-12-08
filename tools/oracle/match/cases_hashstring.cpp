// HashString (src/runtime/hashstring.cpp) and the seven-bit packing
// (src/runtime/sevenbits.cpp) against the executable. A HashString is its
// 0x100 text bytes in both; a SevenBitCursor is the byte pointer (+0x00)
// and the bit (+0x04), 8 bytes with padding.
//
// Texts are kept to 255 characters: a longer one runs past the key in the
// executable (strcpy), which only FIX HashStringKeyBound changes.
#include "match.h"

#include <new>

#include "runtime/hashstring.h"
#include "runtime/sevenbits.h"

using Match::Fastcall;
using Match::Thiscall;

namespace {

static_assert(sizeof(HashString) == 0x100);

// A text of 0 to 255 characters: letters of both cases mostly (the keys
// are names), digits, punctuation, and bytes above 0x7F.
void Any_Text(Match::Context & c, char * text, int longest = 255)
{
	static char const alphabet[] = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-. ";
	int const length = c.Random.Chance(10) ? 0 : c.Random.Chance(80) ? c.Random.Range(1, 24) : c.Random.Range(0, longest);
	for (int i = 0; i < length; ++i) {
		text[i] = c.Random.Chance(90) ? alphabet[c.Random.Range(0, static_cast<int>(sizeof alphabet) - 2)]
									  : static_cast<char>(c.Random.Range(1, 255));
	}
	text[length] = '\0';
}

// A key's bytes: a text and what lies after its terminator (random).
void Any_Key(Match::Context & c, unsigned char (&key)[0x100])
{
	c.Random.Fill(key, sizeof key);
	Any_Text(c, reinterpret_cast<char *>(key));
}

} // namespace

MATCH(0x4F4C30, "HashString::HashString(char const *)", 3000)
{
	char text[256];
	Any_Text(c, text);
	alignas(4) unsigned char theirs[0x100];
	alignas(HashString) unsigned char mine[0x100];
	c.Random.Fill(theirs, sizeof theirs);
	std::memcpy(mine, theirs, sizeof mine);
	c.Note("\"%s\"", text);
	if (!c.Theirs([&] { Thiscall<void *>(0x4F4C30, theirs, static_cast<char const *>(text)); })
		|| !c.Ours([&] { new (mine) HashString(text); }))
		return;
	c.Expect_Bytes("key", theirs, mine, sizeof mine);
}

MATCH(0x4F4C70, "HashString::HashString(HashString const &)")
{
	alignas(HashString) unsigned char source[0x100];
	Any_Key(c, source);
	alignas(4) unsigned char theirs[0x100];
	alignas(HashString) unsigned char mine[0x100];
	c.Random.Fill(theirs, sizeof theirs);
	std::memcpy(mine, theirs, sizeof mine);
	if (!c.Theirs([&] { Thiscall<void *>(0x4F4C70, theirs, source); })
		|| !c.Ours([&] { new (mine) HashString(*reinterpret_cast<HashString const *>(source)); }))
		return;
	c.Expect_Bytes("key", theirs, mine, sizeof mine);
}

MATCH(0x4F4CB0, "HashString::operator=")
{
	alignas(HashString) unsigned char source[0x100];
	Any_Key(c, source);
	alignas(4) unsigned char theirs[0x100];
	alignas(HashString) unsigned char mine[0x100];
	c.Random.Fill(theirs, sizeof theirs);
	std::memcpy(mine, theirs, sizeof mine);
	void * theirReturn = nullptr;
	void * myReturn = nullptr;
	if (!c.Theirs([&] { theirReturn = Thiscall<void *>(0x4F4CB0, theirs, source); })
		|| !c.Ours([&] { myReturn = &(*reinterpret_cast<HashString *>(mine) = *reinterpret_cast<HashString const *>(source)); }))
		return;
	c.Expect_Bytes("key", theirs, mine, sizeof mine);
	c.Expect("returns this", theirReturn == theirs, myReturn == mine);
}

MATCH(0x4F4CA0, "HashString::IsEmpty")
{
	alignas(HashString) unsigned char key[0x100];
	Any_Key(c, key);
	bool theirs = false, ours = false;
	if (!c.Theirs([&] { theirs = Thiscall<bool>(0x4F4CA0, key); }) || !c.Ours([&] { ours = reinterpret_cast<HashString const *>(key)->IsEmpty(); }))
		return;
	c.Expect("result", theirs, ours);
}

namespace {

// Two keys, alike about half the time (the bytes after the text may
// differ).
void Two_Keys(Match::Context & c, unsigned char (&a)[0x100], unsigned char (&b)[0x100])
{
	Any_Key(c, a);
	Any_Key(c, b);
	if (c.Random.Chance(50)) {
		std::strcpy(reinterpret_cast<char *>(b), reinterpret_cast<char const *>(a));
		std::size_t const length = std::strlen(reinterpret_cast<char const *>(a));
		if (length > 0 && c.Random.Chance(30))
			b[c.Random.Range(0, static_cast<int>(length) - 1)] ^= static_cast<unsigned char>(1 << c.Random.Range(0, 7));
	}
	c.Note("\"%s\", \"%s\"", reinterpret_cast<char const *>(a), reinterpret_cast<char const *>(b));
}

} // namespace

MATCH(0x4F4CE0, "HashString::operator==")
{
	alignas(HashString) unsigned char a[0x100], b[0x100];
	Two_Keys(c, a, b);
	bool theirs = false, ours = false;
	if (!c.Theirs([&] { theirs = Thiscall<bool>(0x4F4CE0, a, b); })
		|| !c.Ours([&] { ours = *reinterpret_cast<HashString const *>(a) == *reinterpret_cast<HashString const *>(b); }))
		return;
	c.Expect("result", theirs, ours);
}

MATCH(0x4F4D30, "HashString::operator!=")
{
	alignas(HashString) unsigned char a[0x100], b[0x100];
	Two_Keys(c, a, b);
	bool theirs = false, ours = false;
	if (!c.Theirs([&] { theirs = Thiscall<bool>(0x4F4D30, a, b); })
		|| !c.Ours([&] { ours = *reinterpret_cast<HashString const *>(a) != *reinterpret_cast<HashString const *>(b); }))
		return;
	c.Expect("result", theirs, ours);
}

// ---------------------------------------------------------------------------
// The seven-bit packing: a cursor is the executable's __fastcall method
// (the object in ECX, the first argument in EDX).

namespace {

struct Cursor
{
	unsigned char * At;
	unsigned char Bit;
	unsigned char Pad[3];
};

// Both cursors over their own copy of the same bytes, at the same offset
// and bit.
struct Cursors
{
	unsigned char TheirBytes[64];
	unsigned char MyBytes[64];
	Cursor Theirs;
	SevenBitCursor Ours;

	explicit Cursors(Match::Context & c)
	{
		c.Random.Fill(TheirBytes, sizeof TheirBytes);
		std::memcpy(MyBytes, TheirBytes, sizeof MyBytes);
		int const at = c.Random.Range(0, 40);
		unsigned char const bit = static_cast<unsigned char>(c.Random.Range(0, 7));
		Theirs.At = TheirBytes + at;
		Theirs.Bit = bit;
		c.Random.Fill(Theirs.Pad, sizeof Theirs.Pad);
		Ours.At = MyBytes + at;
		Ours.Bit = bit;
		c.Note("byte %d, bit %u", at, bit);
	}

	void Compare(Match::Context & c)
	{
		c.Expect("offset", static_cast<int>(Theirs.At - TheirBytes), static_cast<int>(Ours.At - MyBytes));
		c.Expect("bit", Theirs.Bit, Ours.Bit);
		c.Expect_Bytes("bytes", TheirBytes, MyBytes, sizeof MyBytes);
	}
};

} // namespace

MATCH(0x433560, "SevenBitCursor::StartRead")
{
	Cursors k(c);
	int const at = c.Random.Range(0, 40);
	bool theirs = false, ours = false;
	if (!c.Theirs([&] { theirs = Fastcall<bool>(0x433560, &k.Theirs, k.TheirBytes + at); })
		|| !c.Ours([&] { ours = k.Ours.StartRead(k.MyBytes + at); }))
		return;
	c.Expect("bit", theirs, ours);
	k.Compare(c);
}

MATCH(0x433570, "SevenBitCursor::NextBit")
{
	Cursors k(c);
	for (int i = c.Random.Range(1, 20); i > 0; --i) {
		bool theirs = false, ours = false;
		if (!c.Theirs([&] { theirs = Thiscall<bool>(0x433570, &k.Theirs); }) || !c.Ours([&] { ours = k.Ours.NextBit(); }))
			return;
		c.Expect("bit", theirs, ours);
	}
	k.Compare(c);
}

MATCH(0x4335A0, "SevenBitCursor::StartWrite")
{
	Cursors k(c);
	int const at = c.Random.Range(0, 40);
	unsigned char const first = static_cast<unsigned char>(c.Random.Bits());
	if (!c.Theirs([&] { Fastcall<void>(0x4335A0, &k.Theirs, k.TheirBytes + at, first); })
		|| !c.Ours([&] { k.Ours.StartWrite(k.MyBytes + at, first); }))
		return;
	k.Compare(c);
}

// Bits of 0 and 1 (the packer's), and other bytes, whose shifted value is
// or-ed in whole.
MATCH(0x4335B0, "SevenBitCursor::PutBit")
{
	Cursors k(c);
	for (int i = c.Random.Range(1, 20); i > 0; --i) {
		unsigned char const bit = static_cast<unsigned char>(c.Random.Chance(85) ? c.Random.Range(0, 1) : c.Random.Bits());
		if (!c.Theirs([&] { Fastcall<void>(0x4335B0, &k.Theirs, bit); }) || !c.Ours([&] { k.Ours.PutBit(bit); }))
			return;
	}
	k.Compare(c);
}

// At least one bit (a count of 0 runs on for 2^32 bits in both).
MATCH(0x4336C0, "SevenBits::Unpack", 3000)
{
	unsigned char packed[160];
	c.Random.Fill(packed, sizeof packed);
	int const bits = c.Random.Chance(20) ? c.Random.Range(1, 16) : c.Random.Range(1, 1000);
	unsigned char theirs[160], mine[160];
	c.Random.Fill(theirs, sizeof theirs);
	std::memcpy(mine, theirs, sizeof mine);
	c.Note("%d bits", bits);
	unsigned a = 0, b = 0;
	if (!c.Theirs([&] { a = Fastcall<unsigned>(0x4336C0, packed, theirs, bits); }) || !c.Ours([&] { b = SevenBits::Unpack(packed, mine, bits); }))
		return;
	c.Expect("bytes out", a, b);
	c.Expect_Bytes("unpacked", theirs, mine, sizeof mine);
}
