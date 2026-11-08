// VERIFIES 0x6C9850
// VERIFIES 0x6C9890
// VERIFIES 0x6C98E0
// VERIFIES 0x631C80
// VERIFIES 0x631CC0
// VERIFIES 0x631D10
// VERIFIES 0x631D30
// VERIFIES 0x6C9850, 0x6C9890, 0x6C98E0 (Straw) and 0x631C80, 0x631CC0,
// 0x631D10, 0x631D30 (Pipe). Expected chain states worked out by hand from
// the pseudocode.
#include "runtime/pipe.h"
#include "runtime/straw.h"

#include <cstdio>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

// A straw that answers every Get with a fixed byte count.
class CountingStraw : public Straw
{
public:
	explicit CountingStraw(int answer) : Answer(answer) {}
	int Get(void *, int) override { return Answer; }
	int Answer;
};

// A pipe that counts bytes and flushes.
class CountingPipe : public Pipe
{
public:
	int Flush() override { ++Flushes; return 7; }
	int End() override { return 0; }
	int Put(void const *, int length) override { Received += length; return length; }
	int Flushes = 0;
	int Received = 0;
};

class PlainPipe : public Pipe
{
public:
	int End() override { return 0; }
};

} // namespace

int main()
{
	// --- Straw ---
	{
		Straw a;
		CountingStraw b(5);
		char buffer[4];
		Check("straw Get with no chain is 0", a.Get(buffer, 4) == 0);
		a.Get_From(&b);
		Check("straw ChainTo set", a.ChainTo == &b);
		Check("straw ChainFrom set", b.ChainFrom == &a);
		Check("straw Get forwards", a.Get(buffer, 4) == 5);

		a.Get_From(&b);  // same source: no change
		Check("straw Get_From same is a no-op", a.ChainTo == &b && b.ChainFrom == &a);

		// Taking b away from a and giving it to c detaches a.
		Straw c;
		c.Get_From(&b);
		Check("straw old reader detached", a.ChainTo == nullptr);
		Check("straw new reader attached", c.ChainTo == &b && b.ChainFrom == &c);

		// Pointing c elsewhere clears b's back link.
		CountingStraw d(9);
		c.Get_From(&d);
		Check("straw old source back link cleared", b.ChainFrom == nullptr);
		Check("straw new source", c.ChainTo == &d && d.ChainFrom == &c);
		c.Get_From(nullptr);
		Check("straw detach by null", c.ChainTo == nullptr && d.ChainFrom == nullptr);
	}
	{
		// Destroying the middle link of a three-link chain re-links the ends.
		Straw reader;
		CountingStraw source(3);
		{
			Straw middle;
			middle.Get_From(&source);
			reader.Get_From(&middle);
			Check("straw chain built", reader.ChainTo == &middle && middle.ChainTo == &source && source.ChainFrom == &middle);
		}
		Check("straw dtor splices reader to source", reader.ChainTo == &source);
		Check("straw dtor splices source to reader", source.ChainFrom == &reader);
		char buffer[1];
		Check("straw Get across spliced chain", reader.Get(buffer, 1) == 3);
	}

	// --- Pipe ---
	{
		PlainPipe a;
		CountingPipe b;
		Check("pipe Put with no chain reports length", a.Put("xyz", 3) == 3);
		Check("pipe Flush with no chain is 0", a.Flush() == 0);
		a.Put_To(&b);
		Check("pipe ChainTo set", a.ChainTo == &b && b.ChainFrom == &a);
		Check("pipe Put forwards", a.Put("xyz", 3) == 3 && b.Received == 3);
		Check("pipe Flush forwards", a.Flush() == 7 && b.Flushes == 1);

		a.Put_To(&b);
		Check("pipe Put_To same is a no-op", b.Flushes == 1);

		// Redirecting a to c flushes b once more and clears its back link.
		CountingPipe c;
		a.Put_To(&c);
		Check("pipe old sink flushed on detach", b.Flushes == 2);
		Check("pipe old sink back link cleared", b.ChainFrom == nullptr);
		Check("pipe new sink", a.ChainTo == &c && c.ChainFrom == &a);

		// Stealing c for d detaches a (a's Put_To(null) flushes c).
		PlainPipe d;
		d.Put_To(&c);
		Check("pipe stolen sink flushed", c.Flushes == 1);
		Check("pipe old writer detached", a.ChainTo == nullptr);
		Check("pipe new writer attached", d.ChainTo == &c && c.ChainFrom == &d);
	}
	{
		PlainPipe writer;
		CountingPipe sink;
		{
			PlainPipe middle;
			middle.Put_To(&sink);
			writer.Put_To(&middle);
		}
		Check("pipe dtor splices writer to sink", writer.ChainTo == &sink);
		Check("pipe dtor splices sink to writer", sink.ChainFrom == &writer);
		// Re-pointing writer at sink through the dtor flushed the middle's old
		// sink once (Put_To on writer with ChainTo == middle: middle flushed).
		Check("pipe dtor flush count", sink.Flushes == 1);
		Check("pipe Put across spliced chain", writer.Put("ab", 2) == 2 && sink.Received == 2);
	}

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
