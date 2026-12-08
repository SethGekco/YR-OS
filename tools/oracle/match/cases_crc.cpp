// CRCEngine (src/runtime/crc.cpp) against the executable. The engine is
// 12 bytes in both: CRC +0x00, Index +0x04, the staging word +0x08.
//
// Compared after each call: CRC, Index and the staged bytes below Index,
// and the value (operator()(nullptr, 0)). Not compared: the staging bytes
// at and above Index, where the value computation writes its padding (the
// next bytes overwrite them before they are read, so no value differs;
// whether ours keeps that padding is wave 33c's), and the byte past the engine
// (+0x0C) that the executable's flush of a full word writes (its padding
// store with the count 4); the executable's engine is given 16 bytes.
#include "match.h"

#include "runtime/crc.h"

using Match::Thiscall;

namespace {

static_assert(sizeof(CRCEngine) == 12);

struct State
{
	unsigned CRC;
	unsigned Index;
	unsigned char Staging[4];
	unsigned char Past[4];
};

struct Pair
{
	State Theirs;
	CRCEngine Ours;

	explicit Pair(Match::Context & c)
	{
		c.Random.Fill(&Theirs, sizeof Theirs);
		if (c.Random.Chance(30))
			Theirs.CRC = 0;
		// Index 0 to 3: what the engine's own calls leave.
		Theirs.Index = static_cast<unsigned>(c.Random.Chance(40) ? 0 : c.Random.Range(1, 3));
		std::memcpy(static_cast<void *>(&Ours), &Theirs, sizeof Ours);
		c.Note("crc 0x%08x, index %u", Theirs.CRC, Theirs.Index);
	}

	void Compare(Match::Context & c)
	{
		State mine;
		std::memcpy(&mine, &Ours, sizeof Ours);
		c.Expect("CRC", Theirs.CRC, mine.CRC);
		c.Expect("Index", Theirs.Index, mine.Index);
		if (Theirs.Index == mine.Index && Theirs.Index <= 4)
			c.Expect_Bytes("staged bytes", Theirs.Staging, mine.Staging, Theirs.Index);
		unsigned theirs = 0, ours = 0;
		State copy = Theirs; // the value pads the executable's staging
		if (c.Theirs([&] { theirs = Thiscall<unsigned>(0x4A1DE0, &copy, static_cast<void const *>(nullptr), 0); })
			&& c.Ours([&] { ours = Ours(); }))
			c.Expect("value", theirs, ours);
	}
};

// A few calls of one operator, then the comparison.
template<class F>
void Calls(Match::Context & c, F call)
{
	Pair p(c);
	int const count = c.Random.Range(1, 9);
	for (int i = 0; i < count; ++i) {
		if (!call(p))
			return;
	}
	p.Compare(c);
}

} // namespace

MATCH(0x4A1C10, "CRCEngine::operator()(char)")
{
	Calls(c, [&](Pair & p) {
		char const datum = static_cast<char>(c.Random.Bits());
		return c.Theirs([&] { Thiscall<void>(0x4A1C10, &p.Theirs, datum); }) && c.Ours([&] { p.Ours(datum); });
	});
}

// The executable takes any non-zero byte as true; a C++ bool is 0 or 1,
// so the other bytes go to the executable only.
MATCH(0x4A1CA0, "CRCEngine::operator()(bool)")
{
	Calls(c, [&](Pair & p) {
		unsigned char const byte = static_cast<unsigned char>(c.Random.Chance(70) ? c.Random.Range(0, 1) : c.Random.Bits());
		unsigned const word = byte | (c.Random.Bits() & 0xFFFFFF00u);
		return c.Theirs([&] { Thiscall<void>(0x4A1CA0, &p.Theirs, word); }) && c.Ours([&] { p.Ours(byte != 0); });
	});
}

MATCH(0x4A1D30, "CRCEngine::operator()(short)")
{
	Calls(c, [&](Pair & p) {
		short const datum = c.Random.AnyShort();
		return c.Theirs([&] { Thiscall<void>(0x4A1D30, &p.Theirs, datum); }) && c.Ours([&] { p.Ours(datum); });
	});
}

MATCH(0x4A1D50, "CRCEngine::operator()(int)")
{
	Calls(c, [&](Pair & p) {
		int const datum = c.Random.AnyInt();
		return c.Theirs([&] { Thiscall<void>(0x4A1D50, &p.Theirs, datum); }) && c.Ours([&] { p.Ours(datum); });
	});
}

MATCH(0x4A1D70, "CRCEngine::operator()(float)")
{
	Calls(c, [&](Pair & p) {
		float const datum = c.Random.AnyFloat();
		return c.Theirs([&] { Thiscall<void>(0x4A1D70, &p.Theirs, datum); }) && c.Ours([&] { p.Ours(datum); });
	});
}

MATCH(0x4A1D90, "CRCEngine::operator()(double)")
{
	Calls(c, [&](Pair & p) {
		double const datum = c.Random.AnyDouble();
		return c.Theirs([&] { Thiscall<void>(0x4A1D90, &p.Theirs, datum); }) && c.Ours([&] { p.Ours(datum); });
	});
}

MATCH(0x4A1DB0, "CRCEngine::operator()(char const *)")
{
	Calls(c, [&](Pair & p) {
		char text[40];
		int const length = c.Random.Range(0, 39);
		for (int i = 0; i < length; ++i)
			text[i] = static_cast<char>(c.Random.Range(1, 255));
		text[length] = '\0';
		char const * const t = c.Random.Chance(5) ? nullptr : text;
		return c.Theirs([&] { Thiscall<void>(0x4A1DB0, &p.Theirs, t); }) && c.Ours([&] { p.Ours(t); });
	});
}

MATCH(0x4A1DE0, "CRCEngine::operator()(void const *, int)", 3000)
{
	Calls(c, [&](Pair & p) {
		unsigned char bytes[64];
		c.Random.Fill(bytes, sizeof bytes);
		int const length = c.Random.Chance(10) ? -c.Random.Range(0, 5) : c.Random.Range(0, 64);
		void const * const b = c.Random.Chance(5) ? nullptr : bytes;
		unsigned theirs = 0, ours = 0;
		if (!c.Theirs([&] { theirs = Thiscall<unsigned>(0x4A1DE0, &p.Theirs, b, length); }) || !c.Ours([&] { ours = p.Ours(b, length); }))
			return false;
		c.Expect("answer", theirs, ours);
		return true;
	});
}
