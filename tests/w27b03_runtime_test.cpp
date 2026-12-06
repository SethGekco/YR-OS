// Three runtime helpers (wave 27, batch b03). Expected values by hand from
// the disassembly:
// - 0x661C70, RandomStraw's deleting destructor (vtable 0x7F0AFC slot 0):
//   the counts and generators cleared, Straw::~Straw (0x6C9850: the straw
//   it reads from forgets it, the straw reading from it is told
//   Get_From(null)), then operator delete of the object when bit 0 of the
//   flag is set (a delete through a Straw pointer).
// - 0x6C8C40, SystemTimer::GetTime: timeGetTime (the import at 0x7E1530)
//   shifted right by 4, unsigned (shr).
// - 0x7B7ED0, WideWstring::FromNarrow: the narrow buffer's length (0 for
//   null), each byte widened into a block (CharToWideString, from "" for a
//   null buffer), copied through a second block into a third that becomes
//   the buffer; the old buffer is set to null without being freed (a
//   leak, freed under FIX WideWstringFromNarrowLeak). A null narrow string
//   gives u"".
// The allocator is replaced to record what is freed.
#include "platform/time.h"
#include "runtime/fixes.h"
#include "runtime/randomstraw.h"
#include "runtime/straw.h"
#include "runtime/systemtimer.h"
#include "runtime/wstring.h"

#include <cstdio>
#include <cstdlib>
#include <new>

namespace {

bool recording = false;
void * freed[16];
int freedCount = 0;

void Forget(void * block)
{
	if (recording && freedCount < 16) {
		freed[freedCount++] = block;
	}
	std::free(block);
}

void * Take(std::size_t size)
{
	void * const block = std::malloc(size != 0 ? size : 1);
	if (block == nullptr) {
		std::abort();
	}
	return block;
}

} // namespace

void * operator new(std::size_t size)
{
	return Take(size);
}

void * operator new[](std::size_t size)
{
	return Take(size);
}

void * operator new(std::size_t size, std::nothrow_t const &) noexcept
{
	return std::malloc(size != 0 ? size : 1);
}

void * operator new[](std::size_t size, std::nothrow_t const &) noexcept
{
	return std::malloc(size != 0 ? size : 1);
}

void operator delete(void * block) noexcept
{
	if (block != nullptr) {
		Forget(block);
	}
}

void operator delete[](void * block) noexcept
{
	if (block != nullptr) {
		Forget(block);
	}
}

void operator delete(void * block, std::size_t) noexcept
{
	operator delete(block);
}

void operator delete[](void * block, std::size_t) noexcept
{
	operator delete[](block);
}

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

void Record()
{
	freedCount = 0;
	recording = true;
}

void StopRecording()
{
	recording = false;
}

bool WasFreed(void const * block)
{
	for (int i = 0; i < freedCount; ++i) {
		if (freed[i] == block) {
			return true;
		}
	}
	return false;
}

// A straw that records what slot 1 is told, in order.
struct Listener : Straw
{
	void Get_From(Straw * source) override
	{
		if (Calls < 4) {
			Told[Calls] = source;
		}
		++Calls;
		Straw::Get_From(source);
	}
	int Calls = 0;
	Straw * Told[4] = {};
};

void TestRandomStraw()
{
	// VERIFIES 0x661C70
	{
		Straw * const straw = new RandomStraw;
		void * const self = straw;
		Record();
		delete straw;
		StopRecording();
		Check("delete: the object freed, nothing else", freedCount == 1 && freed[0] == self);
	}
	{
		// The reader's source: the reader is told Get_From(null).
		Listener reader;
		RandomStraw * const random = new RandomStraw;
		reader.Get_From(random);
		reader.Calls = 0;
		void * const self = random;
		Record();
		delete static_cast<Straw *>(random);
		StopRecording();
		Check("a source: the object freed once", freedCount == 1 && freed[0] == self);
		Check("a source: the reader told Get_From(null)", reader.Calls == 1 && reader.Told[0] == nullptr);
		Check("a source: the reader unchained", reader.ChainTo == nullptr && reader.ChainFrom == nullptr);
	}
	{
		// Chained both ways, reader <- random <- source: spliced out. The
		// source's reader becomes the reader, which is told
		// Get_From(source); that detaches the source's reader first, the
		// reader itself, with Get_From(null).
		Listener reader;
		Straw source;
		RandomStraw * const random = new RandomStraw;
		random->Seed_Long(0x1234);
		random->Get_From(&source);
		reader.Get_From(random);
		reader.Calls = 0;
		void * const self = random;
		Record();
		delete static_cast<Straw *>(random);
		StopRecording();
		Check("chained: the object freed once", freedCount == 1 && freed[0] == self);
		Check("chained: the reader told Get_From(source), then Get_From(null)",
			reader.Calls == 2 && reader.Told[0] == &source && reader.Told[1] == nullptr);
		Check("chained: the reader reads from the source", reader.ChainTo == &source && source.ChainFrom == &reader);
		reader.Get_From(nullptr);
	}
}

unsigned clock = 0;

unsigned Clock()
{
	return clock;
}

void TestSystemTimer()
{
	// VERIFIES 0x6C8C40
	struct Case
	{
		unsigned Now;
		unsigned Expected;
	};
	Case const cases[] = {
		{0u, 0u},
		{15u, 0u},
		{16u, 1u},
		{0x12345678u, 0x01234567u},
		{0x80000000u, 0x08000000u},  // shr, not sar
		{0xFFFFFFFFu, 0x0FFFFFFFu},
	};
	TimeGetTimeHandler = &Clock;
	for (Case const & item : cases) {
		clock = item.Now;
		if (SystemTimer::GetTime() != item.Expected) {
			std::printf("FAIL GetTime at %#x: %#x, expected %#x\n", item.Now, SystemTimer::GetTime(), item.Expected);
			++failures;
		}
	}
	TimeGetTimeHandler = nullptr;
}

bool Equal(WideChar const * text, WideChar const * expected)
{
	if (text == nullptr) {
		return false;
	}
	for (int i = 0;; ++i) {
		if (text[i] != expected[i]) {
			return false;
		}
		if (text[i] == 0) {
			return true;
		}
	}
}

void TestFromNarrow()
{
	// VERIFIES 0x7B7ED0
	{
		Wstring const narrow("Tank");
		WideWstring wide;
		wide.FromNarrow(narrow);
		Check("Tank widened", Equal(wide.Buffer, u"Tank"));
	}
	{
		// Bytes above 0x7F are widened without a sign.
		Wstring const narrow("\xE9t\xFF");
		WideWstring wide;
		wide.FromNarrow(narrow);
		WideChar const expected[] = {0x00E9, u't', 0x00FF, 0};
		Check("high bytes widened unsigned", Equal(wide.Buffer, expected));
	}
	{
		Wstring const narrow;
		WideWstring wide;
		wide.FromNarrow(narrow);
		Check("null narrow: u\"\", not null", wide.Buffer != nullptr && wide.Buffer[0] == 0);
	}
	{
		Wstring const narrow("");
		WideWstring wide(u"x");
		WideChar * const old = wide.Buffer;
		wide.FromNarrow(narrow);
		Check("empty narrow: u\"\"", Equal(wide.Buffer, u""));
		if constexpr (!Fixes::Enabled) {
			delete[] old; // leaked by FromNarrow
		}
	}
	{
		// The old buffer is left, not freed; the blocks of the work are.
		Wstring const narrow("GI");
		WideWstring wide(u"old text");
		WideChar * const old = wide.Buffer;
		Record();
		wide.FromNarrow(narrow);
		StopRecording();
		Check("replaced: GI", Equal(wide.Buffer, u"GI"));
		Check("the work blocks freed", freedCount >= 1);
		if constexpr (Fixes::Enabled) {
			// Freed first, so the new block may take its address.
			Check("FIX: the old buffer freed", WasFreed(old));
		} else {
			Check("a new buffer", wide.Buffer != old);
			Check("the new buffer not freed", !WasFreed(wide.Buffer));
			Check("the old buffer not freed (leaked)", !WasFreed(old));
			Check("the old buffer still holds its text", Equal(old, u"old text"));
			delete[] old;
		}
	}
}

} // namespace

int main()
{
	TestRandomStraw();
	TestSystemTimer();
	TestFromNarrow();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
