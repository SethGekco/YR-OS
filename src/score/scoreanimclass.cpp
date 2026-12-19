#include "score/scoreanimclass.h"

#include "drawing/shapedraw.h"
#include "graphics/surface.h"
#include "runtime/systemtimer.h"
#include "score/scorefontclass.h"

#include <initializer_list>

bool ScorePrintClass::Printing = false; // 0xB05584

namespace {

// The time the timer has left, as each body inlines it: the kept time less
// the ticks since the start, 0 once those have used it up; the kept time
// as it is for a stopped timer.
int TimeLeftOf(CDTimerClass const & timer)
{
	int const remain = timer.TimeLeft;
	if (timer.StartTime != -1) {
		int const passed = static_cast<int>(SystemTimer::GetTime()) - timer.StartTime; // 0x6C8C40
		if (passed < remain) {
			return remain - passed;
		} else {
			return 0;
		}
	}
	return remain;
}

// Starts the timer again with `delay`. Modelling: the executable also
// copies the clock word of a temporary timer it never set into the timer's
// own (the clock carries no data, nothing reads the word); that copy is
// left out.
void RestartTimer(CDTimerClass & timer, int delay)
{
	timer.StartTime = static_cast<int>(SystemTimer::GetTime()); // 0x6C8C40
	timer.TimeLeft = delay;
}

// wcslen (0x7CA405).
unsigned WideLength(WideChar const * text)
{
	unsigned length = 0;
	while (text[length] != 0) {
		++length;
	}
	return length;
}

} // namespace

// gamemd 0x690F30 ScoreAnimClass::ScoreAnimClass(int, int, void const *) (?)
ScoreAnimClass::ScoreAnimClass(int x, int y, void const * data) : XPos(x), YPos(y), Data(data)
{
	Timer.StartTime = static_cast<int>(SystemTimer::GetTime()); // 0x6C8C40
	Timer.TimeLeft = 0;
}

// gamemd 0x690FE0 ScoreAnimClass::~ScoreAnimClass() (deleting)
ScoreAnimClass::~ScoreAnimClass() = default;

// gamemd 0x690F70 ScoreAnimClass::Pause() (?)
void ScoreAnimClass::Pause()
{
	if (Timer.StartTime == -1) {
		return;
	}
	Timer.TimeLeft = TimeLeftOf(Timer);
	Timer.StartTime = -1;
}

// gamemd 0x690FC0 ScoreAnimClass::Resume() (?)
void ScoreAnimClass::Resume()
{
	if (Timer.StartTime == -1) {
		Timer.StartTime = static_cast<int>(SystemTimer::GetTime()); // 0x6C8C40
	}
}

bool ScoreAnimClass::Update(Surface * surface)
{
	// The shared return-zero stub (0x4C9150, no marker here).
	(void)surface;
	return false;
}

// gamemd 0x690BB0 ScoreTimeClass::ScoreTimeClass(int, int, SHPStruct const *, int, int, ConvertClass *) (?)
ScoreTimeClass::ScoreTimeClass(int x, int y, SHPStruct const * shape, int stages, int delay, ConvertClass * convert)
	: ScoreAnimClass(x, y, shape), Stages(stages), Delay(delay), Convert(convert)
{
}

// gamemd 0x690C00 ScoreTimeClass::Update(Surface *) (?)
bool ScoreTimeClass::Update(Surface * surface)
{
	(void)surface;
	if (TimeLeftOf(Timer) != 0) {
		return false;
	}
	RestartTimer(Timer, Delay);
	++Stage;
	if (Stage >= Stages) {
		Stage = 0;
	}
	SHPStruct * const shape = const_cast<SHPStruct *>(static_cast<SHPStruct const *>(Data));
	Point2D const where{XPos, YPos};
	for (Surface * const page : {DSurface::Hidden, DSurface::Alternate}) { // 0x88730C, 0x887310
		RectangleStruct bounds;
		page->GetRect(&bounds); // slot 30
		CC_Draw_Shape(page, Convert, shape, Stage, &where, &bounds, 0x400, nullptr, 0, 0, 1000, 0, nullptr, 0, 0,
			0); // 0x4AED70
	}
	return false;
}

// gamemd 0x690D10 ScorePrintClass::ScorePrintClass(WideChar const *, int, int, ScoreFontClass *, bool) (?)
ScorePrintClass::ScorePrintClass(WideChar const * text, int x, int y, ScoreFontClass * font, bool plain)
	: ScoreAnimClass(x, y, text), Plain(plain), Font(font)
{
}

// gamemd 0x690D60 ScorePrintClass::Update(Surface *) (?)
bool ScorePrintClass::Update(Surface * surface)
{
	(void)surface;
	Printing = true;
	if (TimeLeftOf(Timer) != 0) {
		return false;
	}
	RestartTimer(Timer, 2);
	WideChar const * const text = static_cast<WideChar const *>(Data);
	if (static_cast<unsigned>(Stage) > WideLength(text) && Passes > 2) {
		return true;
	}
	if (!Plain) {
		int const width = Font->GetTextWidth(text); // slot 2
		int const left = XPos - 8;
		RectangleStruct line{left > 0 ? left : 0, YPos, width + 10, Font->Height};
		DSurface::Hidden->CopyFromPart(&line, DSurface::Alternate, &line, false, true); // slot 2
	}
	if (Stage >= 0) {
		int x = XPos;
		for (int i = 0;; ++i) {
			char const byte = static_cast<char>(text[i] & 0xFF);
			if (byte == 0) {
				++Passes;
				break;
			}
			int fade = 2;
			if (!Plain && Stage - i < 2) {
				fade = Stage - i;
			}
			// The low byte sign-extended to 16 bits (movsbw), as slot 1
			// is handed it; slot 4 reads the byte.
			WideChar const character = static_cast<WideChar>(static_cast<signed char>(byte));
			Font->DrawChar(DSurface::Hidden, byte, x, YPos, fade, 1); // slot 4
			if (fade == 2) {
				Font->DrawChar(DSurface::Alternate, byte, x, YPos, 2, 0);
			}
			x += Font->GetCharWidth(character) + 1; // slot 1
			if (i + 1 > Stage) {
				break;
			}
		}
	}
	++Stage;
	return false;
}
