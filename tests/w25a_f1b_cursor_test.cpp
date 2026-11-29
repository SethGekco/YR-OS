// The old score screen's blinking cursor without a caller (wave 25a, fork
// 1 second batch): LegacyScoreClass::Blink_Cursor. Expected values by hand
// from the disassembly: the cursor is an 11 by 1 place 14 below `y`; a
// move erases the old place from Alternate; shown, a line from x to x + 10
// in unknown_18's colour, hidden, its place copied from Work; the state
// flips when its timer (5 system ticks, started with none left on the
// first call) runs out. The clock is the test's (TimeGetTimeHandler, 16 ms
// a tick). The timer is a static of the function, so the calls run in
// one sequence.
// VERIFIES 0x68FFE0
#include "graphics/surface.h"
#include "platform/time.h"
#include "score/legacyscore.h"

#include <cstdio>
#include <vector>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

unsigned Now = 0;

unsigned Clock()
{
	return Now;
}

void AtTick(unsigned tick)
{
	Now = tick << 4;
}

struct Call
{
	char What; // 'c' CopyFromPart, 'l' DrawLine
	Surface * Source;
	RectangleStruct To;
	RectangleStruct From;
	Point2D Start;
	Point2D End;
	unsigned Color;
	int Flags; // the copy's two flags (1, 2)
};

// A surface of no size that keeps what it is asked to copy and draw.
struct Page : Surface
{
	Page() : Surface(0, 0) {}
	void * Lock(int, int) override { return nullptr; }
	bool Unlock() override { return true; }
	bool CopyFromPart(RectangleStruct const * to, Surface * source, RectangleStruct const * from, bool unknown1,
		bool unknown2) override
	{
		Calls.push_back(Call{'c', source, *to, *from, Point2D{}, Point2D{}, 0, (unknown1 ? 1 : 0) | (unknown2 ? 2 : 0)});
		return true;
	}
	bool DrawLine(Point2D const * start, Point2D const * end, unsigned color) override
	{
		Calls.push_back(Call{'l', nullptr, RectangleStruct{}, RectangleStruct{}, *start, *end, color, 0});
		return true;
	}
	std::vector<Call> Calls;
};

bool Same(RectangleStruct const & a, RectangleStruct const & b)
{
	return a.X == b.X && a.Y == b.Y && a.Width == b.Width && a.Height == b.Height;
}

// One copy onto Hidden of {x, y, 11, 1} from `source`, flags false, true.
bool IsCopy(Call const & call, Surface * source, int x, int y)
{
	RectangleStruct const place{x, y, 11, 1};
	return call.What == 'c' && call.Source == source && Same(call.To, place) && Same(call.From, place) && call.Flags == 2;
}

// One line from (x, y) to (x + 10, y) in `color`.
bool IsLine(Call const & call, int x, int y, unsigned color)
{
	return call.What == 'l' && call.Start.X == x && call.Start.Y == y && call.End.X == x + 10 && call.End.Y == y
		&& call.Color == color;
}

} // namespace

int main()
{
	auto * const savedClock = TimeGetTimeHandler;
	TimeGetTimeHandler = Clock;
	Surface * const savedHidden = DSurface::Hidden;
	Surface * const savedAlternate = DSurface::Alternate;
	Page hidden;
	Page alternate;
	Page work;
	DSurface::Hidden = &hidden;
	DSurface::Alternate = &alternate;
	{
		LegacyScoreClass score;
		score.Work = &work;
		score.unknown_18 = 0x1234;
		Check("start: no cursor, at 0", LegacyScoreClass::LastCursorX == 0 && LegacyScoreClass::CursorShown == 0);

		// The first call at tick 100: the old place (x 0) erased from
		// Alternate, the hidden cursor's place restored from Work; the timer
		// starts with none left, so the state flips at once (shown, 5 ticks).
		AtTick(100);
		score.Blink_Cursor(50, 20);
		Check("first: two copies", hidden.Calls.size() == 2 && IsCopy(hidden.Calls[0], &alternate, 0, 34)
			&& IsCopy(hidden.Calls[1], &work, 50, 34));
		Check("first: shown now", LegacyScoreClass::CursorShown == 1 && LegacyScoreClass::LastCursorX == 50);
		Check("first: nothing on the others", alternate.Calls.empty() && work.Calls.empty());

		// Same place, same tick: the line, no flip.
		hidden.Calls.clear();
		score.Blink_Cursor(50, 20);
		Check("shown: the line", hidden.Calls.size() == 1 && IsLine(hidden.Calls[0], 50, 34, 0x1234));
		Check("shown: no flip", LegacyScoreClass::CursorShown == 1);
		// Four ticks on: still shown.
		AtTick(104);
		hidden.Calls.clear();
		score.Blink_Cursor(50, 20);
		Check("4 ticks: the line, no flip", hidden.Calls.size() == 1 && IsLine(hidden.Calls[0], 50, 34, 0x1234)
			&& LegacyScoreClass::CursorShown == 1);
		// Five: drawn once more, then hidden (the timer restarted at 105).
		AtTick(105);
		hidden.Calls.clear();
		score.Blink_Cursor(50, 20);
		Check("5 ticks: the line, then the flip", hidden.Calls.size() == 1 && IsLine(hidden.Calls[0], 50, 34, 0x1234)
			&& LegacyScoreClass::CursorShown == 0);

		// A move while hidden: the old place erased, the new one restored.
		hidden.Calls.clear();
		score.Blink_Cursor(70, -14);
		Check("moved: erased, restored", hidden.Calls.size() == 2 && IsCopy(hidden.Calls[0], &alternate, 50, 0)
			&& IsCopy(hidden.Calls[1], &work, 70, 0));
		Check("moved: noted, no flip", LegacyScoreClass::LastCursorX == 70 && LegacyScoreClass::CursorShown == 0);
		// Five ticks after the restart: shown again.
		AtTick(110);
		hidden.Calls.clear();
		score.Blink_Cursor(70, -14);
		Check("10 ticks: restored, then shown", hidden.Calls.size() == 1 && IsCopy(hidden.Calls[0], &work, 70, 0)
			&& LegacyScoreClass::CursorShown == 1);
		// A move while shown: erased, then the line at the new place.
		AtTick(111);
		hidden.Calls.clear();
		score.unknown_18 = 7;
		score.Blink_Cursor(-3, 0);
		Check("moved shown: erased, the line", hidden.Calls.size() == 2 && IsCopy(hidden.Calls[0], &alternate, 70, 14)
			&& IsLine(hidden.Calls[1], -3, 14, 7));
		Check("moved shown: no flip", LegacyScoreClass::CursorShown == 1 && LegacyScoreClass::LastCursorX == -3);
		// The clock far on: the timer (no wait between) flips once per call.
		AtTick(1000);
		score.Blink_Cursor(-3, 0);
		Check("late: flipped", LegacyScoreClass::CursorShown == 0);
		score.Blink_Cursor(-3, 0);
		Check("late: restarted, no flip", LegacyScoreClass::CursorShown == 0);
		score.Work = nullptr;
	}
	DSurface::Hidden = savedHidden;
	DSurface::Alternate = savedAlternate;
	TimeGetTimeHandler = savedClock;
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
