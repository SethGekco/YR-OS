// VERIFIES 0x4114B0 (ABuffer::GetBuffer), VERIFIES 0x410E50 (ReleaseSurface),
// VERIFIES 0x410E70 (Blitter), VERIFIES 0x410ED0 (BlitAt), VERIFIES 0x4112D0
// (Fill), VERIFIES 0x411310 (FillRect) and VERIFIES 0x411330 (BlitRect).
// Expected values worked out by hand from the disassembly: the buffer is a
// ring of Width * Height words; scrolling by (x, y) must leave view pixel
// (c, r) holding what (c + x, r + y) held, and the fill color where that
// lies outside the view, except for the one word the Blitter quirk loses
// (a run of a single word at a dword-aligned address, which happens when a
// vertical step wraps and leaves exactly one word at the ring's start).
#include "graphics/abuffer.h"

#include "graphics/surface.h"

#include <cstdio>
#include <cstring>
#include <initializer_list>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

constexpr int W = 8;
constexpr int H = 4;
constexpr int Words = W * H;

int deleted = 0;

// A surface of W x H words that lives in an array.
class WordSurface : public Surface
{
public:
	~WordSurface() override { ++deleted; }
	bool FillRect(RectangleStruct const & rect, unsigned color) override
	{
		++Fills;
		LastRect = rect;
		LastColor = color;
		for (int y = rect.Y; y < rect.Y + rect.Height; ++y) {
			for (int x = rect.X; x < rect.X + rect.Width; ++x) {
				if (x >= 0 && x < W && y >= 0 && y < H) {
					Data[y * W + x] = static_cast<unsigned short>(color);
				}
			}
		}
		return Answer;
	}
	void * Lock(int x, int y) override
	{
		++Locks;
		return &Data[y * W + x];
	}
	bool Unlock() override
	{
		++Unlocks;
		return true;
	}

	alignas(8) unsigned short Data[Words] = {};
	int Fills = 0;
	int Locks = 0;
	int Unlocks = 0;
	bool Answer = true;
	RectangleStruct LastRect{};
	unsigned LastColor = 0;
};

ABuffer Buffer_On(WordSurface & surface, int positionWords)
{
	ABuffer buffer{};
	buffer.Bounds = RectangleStruct{0, 0, W, H};
	buffer.Surface = &surface;
	buffer.BufferHead = surface.Data;
	buffer.BufferTail = surface.Data + Words;
	buffer.BufferSize = Words * 2;
	buffer.BufferPosition = positionWords * 2;
	buffer.MaxValue = 100;
	buffer.Width = W;
	buffer.Height = H;
	return buffer;
}

bool Same(unsigned short const * words, unsigned short const * expected, int count)
{
	return std::memcmp(words, expected, static_cast<unsigned>(count) * sizeof(unsigned short)) == 0;
}

} // namespace

int main()
{
	// GetBuffer
	{
		WordSurface surface;
		ABuffer buffer = Buffer_On(surface, 5);
		Check("GetBuffer: the pixel plus the ring's start", buffer.GetBuffer(1, 0) == &surface.Data[6]);
		Check("GetBuffer: wrapped past the end", buffer.GetBuffer(7, 3) == &surface.Data[4]);
		Check("GetBuffer: the last word before the end", buffer.GetBuffer(2, 3) == &surface.Data[31]);
		Check("GetBuffer: exactly the end wraps", buffer.GetBuffer(3, 3) == &surface.Data[0]);
		Check("GetBuffer: locked and unlocked each time", surface.Locks == 4 && surface.Unlocks == 4);
	}

	// ReleaseSurface
	{
		WordSurface * const surface = new WordSurface;
		ABuffer buffer = Buffer_On(*surface, 0);
		deleted = 0;
		buffer.ReleaseSurface();
		Check("ReleaseSurface: deleted and forgotten", deleted == 1 && buffer.Surface == nullptr);
		buffer.ReleaseSurface();
		Check("ReleaseSurface: nothing to delete twice", deleted == 1 && buffer.Surface == nullptr);
	}

	// Fill / FillRect
	{
		WordSurface surface;
		ABuffer buffer = Buffer_On(surface, 3);
		Check("Fill: the surface's answer", buffer.Fill(0xFFFF));
		Check("Fill: the whole surface", surface.Fills == 1 && surface.LastRect.X == 0 && surface.LastRect.Y == 0
			&& surface.LastRect.Width == W && surface.LastRect.Height == H && surface.LastColor == 0xFFFF);
		surface.Answer = false;
		Check("FillRect: the surface's answer", !buffer.FillRect(7, RectangleStruct{1, 2, 3, 4}));
		Check("FillRect: the rectangle passed on", surface.Fills == 2 && surface.LastRect.X == 1 && surface.LastRect.Y == 2
			&& surface.LastRect.Width == 3 && surface.LastRect.Height == 4 && surface.LastColor == 7);
	}

	// Blitter
	{
		alignas(8) unsigned short words[8] = {};
		ABuffer::Blitter(words, 5, 0x1234);
		unsigned short const five[8] = {0x1234, 0x1234, 0x1234, 0x1234, 0x1234, 0, 0, 0};
		Check("Blitter: five words from an aligned address", Same(words, five, 8));
		std::memset(words, 0, sizeof(words));
		ABuffer::Blitter(words + 1, 4, 0x1234);
		unsigned short const four[8] = {0, 0x1234, 0x1234, 0x1234, 0x1234, 0, 0, 0};
		Check("Blitter: four words from an unaligned address", Same(words, four, 8));
		std::memset(words, 0, sizeof(words));
		ABuffer::Blitter(words, 1, 0x1234);
		unsigned short const none[8] = {};
		Check("Blitter: a single aligned word is lost (quirk)", Same(words, none, 8));
		ABuffer::Blitter(words + 1, 1, 0x1234);
		unsigned short const one[8] = {0, 0x1234, 0, 0, 0, 0, 0, 0};
		Check("Blitter: a single unaligned word is written", Same(words, one, 8));
		ABuffer::Blitter(words + 1, 2, 0x4321);
		unsigned short const lead[8] = {0, 0x4321, 0, 0, 0, 0, 0, 0};
		Check("Blitter: two unaligned words: only the first (quirk)", Same(words, lead, 8));
		std::memset(words, 0, sizeof(words));
		ABuffer::Blitter(words, 2, 0x10007);
		unsigned short const pair[8] = {7, 7, 0, 0, 0, 0, 0, 0};
		Check("Blitter: only the low word of the value", Same(words, pair, 8));
		std::memset(words, 0, sizeof(words));
		ABuffer::Blitter(words, 0, 1);
		ABuffer::Blitter(words + 1, 0, 1);
		ABuffer::Blitter(words, -3, 1);
		Check("Blitter: nothing for no count", Same(words, none, 8));
	}

	// BlitRect
	{
		WordSurface surface;
		ABuffer buffer = Buffer_On(surface, 0);
		buffer.BlitRect(RectangleStruct{1, 1, 3, 2});
		unsigned short expected[Words] = {};
		for (int index : {9, 10, 11, 17, 18, 19}) {
			expected[index] = 0x7F;
		}
		Check("BlitRect: a rectangle inside", Same(surface.Data, expected, Words) && surface.Locks == 1 && surface.Unlocks == 1);

		// The ring starts at word 20: view row 1 starts at word 28 and its
		// columns 4 to 7 are words 0 to 3; row 2 starts at word 4.
		WordSurface wrapped;
		ABuffer ring = Buffer_On(wrapped, 20);
		ring.BlitRect(RectangleStruct{2, 1, 5, 2});
		unsigned short around[Words] = {};
		for (int index : {30, 31, 0, 1, 2, 6, 7, 8, 9, 10}) {
			around[index] = 0x7F;
		}
		Check("BlitRect: a line across the ring's end", Same(wrapped.Data, around, Words));

		// A line that ends exactly at the end: the run for the start is
		// empty. One that leaves a single word for the start loses it.
		WordSurface edge;
		ABuffer exact = Buffer_On(edge, 20);
		exact.BlitRect(RectangleStruct{2, 1, 2, 1});
		exact.BlitRect(RectangleStruct{1, 0, 3, 1});
		unsigned short ends[Words] = {};
		for (int index : {30, 31, 21, 22, 23}) {
			ends[index] = 0x7F;
		}
		Check("BlitRect: a line up to the ring's end", Same(edge.Data, ends, Words));
		WordSurface lost;
		ABuffer loser = Buffer_On(lost, 20);
		loser.BlitRect(RectangleStruct{2, 1, 3, 1});
		unsigned short losing[Words] = {};
		losing[30] = 0x7F;
		losing[31] = 0x7F;
		Check("BlitRect: a single word at the ring's start is lost (quirk)", Same(lost.Data, losing, Words));
	}

	// BlitAt: every start of the ring, every step up to one past the view.
	{
		bool scrolled = true;
		bool positions = true;
		bool values = true;
		int quirks = 0;
		for (int start = 0; start < Words; ++start) {
			for (int x = -(W + 1); x <= W + 1; ++x) {
				for (int y = -(H + 1); y <= H + 1; ++y) {
					WordSurface surface;
					for (int i = 0; i < Words; ++i) {
						surface.Data[i] = static_cast<unsigned short>(0x100 + i);
					}
					ABuffer buffer = Buffer_On(surface, start);
					unsigned short before[Words];
					for (int i = 0; i < Words; ++i) {
						before[i] = surface.Data[(start + i) % Words];
					}
					buffer.BlitAt(x, y, 0xABCDE);

					bool const all = x > W || x < -W || y > H || y < -H;
					int const moved = all ? start : ((start + x + y * W) % Words + Words) % Words;
					positions = positions && buffer.BufferPosition == moved * 2;
					values = values && buffer.MaxValue == (all ? 0x8000 : 100 - y);

					// The word the Blitter quirk leaves stale: the ring's
					// first, when a vertical step that crosses the ring's
					// end leaves one word there.
					int const afterX = ((start + x) % Words + Words) % Words;
					int const row = afterX / W + y;
					bool const stale = !all && ((y > 0 && row >= H && moved == 1) || (y < 0 && row < 0 && afterX == 1));
					quirks += stale ? 1 : 0;
					// Unless the horizontal step already filled surface
					// column 0 (the columns from the ring's old start
					// column on).
					bool columnZero = false;
					for (int k = 0; k < (x < 0 ? -x : x); ++k) {
						int const filled = start % W + (x < 0 ? -1 - k : k);
						columnZero = columnZero || ((filled % W) + W) % W == 0;
					}

					for (int r = 0; r < H; ++r) {
						for (int c = 0; c < W; ++c) {
							int const physical = (moved + r * W + c) % Words;
							unsigned short expected = 0xBCDE;
							if (!all && c + x >= 0 && c + x < W && r + y >= 0 && r + y < H) {
								expected = before[(r + y) * W + c + x];
							} else if (stale && physical == 0 && !columnZero) {
								expected = 0x100;
							}
							scrolled = scrolled && surface.Data[physical] == expected;
						}
					}
				}
			}
		}
		Check("BlitAt: the view scrolls and the new part is filled", scrolled);
		Check("BlitAt: the ring's start moves x words and y rows", positions);
		Check("BlitAt: MaxValue falls by y, and is reset by a full fill", values);
		// By hand: a downward wrap ends at word 1 for the starts 1, 9, 17
		// and 25 less the horizontal step, and an upward one starts there;
		// the count only has to be above zero for the sweep to have met the
		// quirk.
		Check("BlitAt: the sweep met the stale word", quirks > 0);
	}

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
