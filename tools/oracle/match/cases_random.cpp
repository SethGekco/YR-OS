// The random number generators against the executable: RandomClass
// (src/runtime/randomclass.cpp, one seed word), Randomizer
// (src/runtime/randomizer.cpp, 0x3F4 bytes: Disabled +0x00, Next1 +0x04,
// Next2 +0x08, Table +0x0C) and the C runtime's srand and rand
// (src/runtime/crtrand.cpp, a per-thread seed). Each side is seeded alike
// and the sequences compared draw by draw.
#include "match.h"

#include <new>

#include "runtime/crtrand.h"
#include "runtime/randomclass.h"
#include "runtime/randomizer.h"

using Match::Cdecl;
using Match::Global;
using Match::Thiscall;

namespace {

static_assert(sizeof(RandomClass) == 4);
static_assert(sizeof(Randomizer) == 0x3F4);

// A range as the game asks for one: small spans, either order, equal ends,
// and the extremes.
void Any_Range(Match::Context & c, int & low, int & high)
{
	switch (c.Random.Range(0, 4)) {
	case 0:
		low = c.Random.Range(-10, 10);
		high = low + c.Random.Range(0, 100);
		break;
	case 1:
		low = c.Random.Range(0, 1000);
		high = c.Random.Range(0, 1000);
		break;
	case 2:
		low = high = c.Random.AnyInt();
		break;
	default:
		// Spans of 2^31 or more never end in the executable (nor in ours):
		// the draw is compared signed with the span, which is then
		// negative. Kept out.
		do {
			low = c.Random.AnyInt();
			high = c.Random.AnyInt();
		} while (static_cast<int>(static_cast<unsigned>(low > high ? low : high) - static_cast<unsigned>(low > high ? high : low)) < 0);
		break;
	}
}

// The Randomizer's bytes but for the three padding bytes after Disabled.
void Compare_Randomizer(Match::Context & c, unsigned char const * theirs, Randomizer const & ours)
{
	unsigned char a[sizeof(Randomizer)], b[sizeof(Randomizer)];
	std::memcpy(a, theirs, sizeof a);
	std::memcpy(b, &ours, sizeof b);
	a[1] = a[2] = a[3] = b[1] = b[2] = b[3] = 0;
	c.Expect_Bytes("generator", a, b, sizeof a);
}

} // namespace

MATCH(0x65C630, "RandomClass::RandomClass")
{
	unsigned const seed = c.Random.AnyUnsigned();
	unsigned theirs = 0xA5A5A5A5u;
	alignas(RandomClass) unsigned char mine[4];
	std::memset(mine, 0xA5, 4);
	c.Note("seed 0x%08x", seed);
	if (!c.Theirs([&] { Thiscall<void *>(0x65C630, &theirs, seed); }) || !c.Ours([&] { new (mine) RandomClass(seed); }))
		return;
	c.Expect_Bytes("object", &theirs, mine, 4);
}

MATCH(0x65C640, "RandomClass::operator()()", 300)
{
	unsigned const seed = c.Random.AnyUnsigned();
	unsigned theirs = seed;
	RandomClass ours(seed);
	c.Note("seed 0x%08x", seed);
	for (int i = 0; i < 100; ++i) {
		int a = 0, b = 0;
		if (!c.Theirs([&] { a = Thiscall<int>(0x65C640, &theirs); }) || !c.Ours([&] { b = ours(); }))
			return;
		c.Expect("draw", a, b);
	}
	c.Expect("seed", theirs, ours.Seed);
}

MATCH(0x65C660, "RandomClass::operator()(int, int)", 300)
{
	unsigned const seed = c.Random.AnyUnsigned();
	unsigned theirs = seed;
	RandomClass ours(seed);
	c.Note("seed 0x%08x", seed);
	for (int i = 0; i < 100; ++i) {
		int low, high;
		Any_Range(c, low, high);
		int a = 0, b = 0;
		if (!c.Theirs([&] { a = Thiscall<int>(0x65C660, &theirs, low, high); }) || !c.Ours([&] { b = ours(low, high); }))
			return;
		if (a != b) {
			c.Note("draw %d of %d .. %d", i, low, high);
			c.Expect("draw", a, b);
			return;
		}
	}
	c.Expect("seed", theirs, ours.Seed);
}

MATCH(0x65C6D0, "Randomizer::Randomizer", 300)
{
	unsigned const seed = c.Random.AnyUnsigned();
	alignas(4) static unsigned char theirs[sizeof(Randomizer)];
	alignas(Randomizer) static unsigned char mine[sizeof(Randomizer)];
	c.Random.Fill(theirs, sizeof theirs);
	std::memcpy(mine, theirs, sizeof mine);
	c.Note("seed 0x%08x", seed);
	if (!c.Theirs([&] { Thiscall<void *>(0x65C6D0, theirs, seed); }) || !c.Ours([&] { new (mine) Randomizer(seed); }))
		return;
	Compare_Randomizer(c, theirs, *reinterpret_cast<Randomizer const *>(mine));
}

MATCH(0x65C780, "Randomizer::Random", 100)
{
	unsigned const seed = c.Random.AnyUnsigned();
	alignas(4) static unsigned char theirs[sizeof(Randomizer)];
	static Randomizer ours(0);
	new (&ours) Randomizer(seed);
	ours.Disabled = c.Random.Chance(5);
	std::memcpy(theirs, &ours, sizeof theirs);
	c.Note("seed 0x%08x, disabled %d", seed, ours.Disabled);
	for (int i = 0; i < 600; ++i) {
		int a = 0, b = 0;
		if (!c.Theirs([&] { a = Thiscall<int>(0x65C780, theirs); }) || !c.Ours([&] { b = ours.Random(); }))
			return;
		if (a != b) {
			c.Note("draw %d", i);
			c.Expect("draw", a, b);
			return;
		}
	}
	Compare_Randomizer(c, theirs, ours);
}

MATCH(0x65C7E0, "Randomizer::RandomRanged", 100)
{
	unsigned const seed = c.Random.AnyUnsigned();
	alignas(4) static unsigned char theirs[sizeof(Randomizer)];
	static Randomizer ours(0);
	new (&ours) Randomizer(seed);
	ours.Disabled = c.Random.Chance(5);
	std::memcpy(theirs, &ours, sizeof theirs);
	c.Note("seed 0x%08x, disabled %d", seed, ours.Disabled);
	for (int i = 0; i < 600; ++i) {
		int low, high;
		Any_Range(c, low, high);
		int a = 0, b = 0;
		if (!c.Theirs([&] { a = Thiscall<int>(0x65C7E0, theirs, low, high); }) || !c.Ours([&] { b = ours.RandomRanged(low, high); }))
			return;
		if (a != b) {
			c.Note("draw %d of %d .. %d", i, low, high);
			c.Expect("draw", a, b);
			return;
		}
	}
	Compare_Randomizer(c, theirs, ours);
}

// The global generator as both start-ups left it (seed 0).
MATCH(0x40D9F0, "Randomizer::Global initializer", 1)
{
	Compare_Randomizer(c, &Global<unsigned char>(0x886B88), Randomizer::Global);
}

// srand and rand on this thread's seed (the executable's per-thread data,
// which its _mtinit set up for the host's thread; ours thread_local).
namespace {

void Srand_Rand(Match::Context & c)
{
	unsigned const seed = c.Random.AnyUnsigned();
	c.Note("seed 0x%08x", seed);
	if (!c.Theirs([&] { Cdecl<void>(0x7CB49D, seed); }) || !c.Ours([&] { CRT_srand(seed); }))
		return;
	for (int i = 0; i < 100; ++i) {
		int a = 0, b = 0;
		if (!c.Theirs([&] { a = Cdecl<int>(0x7CB4AA); }) || !c.Ours([&] { b = CRT_rand(); }))
			return;
		if (a != b) {
			c.Note("draw %d", i);
			c.Expect("draw", a, b);
			return;
		}
	}
}

} // namespace

MATCH(0x7CB49D, "CRT::srand", 300) { Srand_Rand(c); }
MATCH(0x7CB4AA, "CRT::rand", 300) { Srand_Rand(c); }
