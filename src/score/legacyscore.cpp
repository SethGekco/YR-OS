#include "score/legacyscore.h"

#include "audio/audiocontroller.h"
#include "game/game.h"
#include "game/globals.h"
#include "graphics/surface.h"
#include "platform/sleep.h"
#include "platform/stricmp.h"
#include "platform/windowops.h"
#include "runtime/fixes.h"
#include "runtime/systemtimer.h"
#include "runtime/timer.h"
#include "score/scoreanimclass.h"
#include "score/scorefontclass.h"
#include "shell/msengine.h"
#include "ui/inputmanagerclass.h"
#include "ui/wwmouseclass.h"

#include <cstdlib>
#include <initializer_list>
#include <cstring>

// gamemd 0x691160 DynamicVectorClass<ScoreAnimClass *>::AddItem(ScoreAnimClass * const &) (as 0x477EC0)
template bool DynamicVectorClass<ScoreAnimClass *>::AddItem(ScoreAnimClass * const &);

namespace {

// 32-bit arithmetic as the executable's: wrapping.
int Wrap(long long value)
{
	return static_cast<int>(static_cast<unsigned>(value));
}

// swprintf(text, L"%d", value) (0x7CA564, 0x81B3D0): the decimal digits,
// a '-' before a negative value.
void Format(WideChar (&text)[16], int value)
{
	unsigned magnitude = value < 0 ? 0u - static_cast<unsigned>(value) : static_cast<unsigned>(value);
	WideChar digits[12];
	int count = 0;
	do {
		digits[count++] = static_cast<WideChar>(u'0' + magnitude % 10);
		magnitude /= 10;
	} while (magnitude != 0);
	int at = 0;
	if (value < 0) {
		text[at++] = u'-';
	}
	while (count > 0) {
		text[at++] = digits[--count];
	}
	text[at] = 0;
}

// The time a timer on the system clock has left, as the bodies inline it.
int TimeLeftOf(CDTimerClass const & timer)
{
	int left = timer.TimeLeft;
	if (timer.StartTime != -1) {
		int const passed = static_cast<int>(SystemTimer::GetTime()) - timer.StartTime; // 0x6C8C40
		if (passed >= left) {
			return 0;
		}
		left -= passed;
	}
	return left;
}

// One stripe of a bar: `rect` of Work in `color` at `opacity` (slot 7).
void Stripe(Surface * work, RectangleStruct const & rect, ColorStruct const & color, int opacity)
{
	work->FillRectTrans(&rect, &color, opacity);
}

} // namespace

// gamemd 0x690EF0 ScoreSoundClass::ScoreSoundClass(char const *, int) (?)
ScoreSoundClass::ScoreSoundClass(char const * name, int unused)
{
	(void)unused;
	if (Audio::HasDevice()) { // 0x407000
		// _strdup (0x7D5408): a copy from malloc.
		std::size_t const length = std::strlen(name) + 1;
		Name = static_cast<char *>(std::malloc(length));
		if (Name != nullptr) {
			std::memcpy(Name, name, length);
		}
	}
}

ScoreSoundClass::~ScoreSoundClass()
{
	std::free(Name); // 0x7C93E8
}

// gamemd 0x68F060 LegacyScoreClass::Draw_Bar_Graph(int, int, int) (?)
void LegacyScoreClass::Draw_Bar_Graph(int first, int second, int xOffset)
{
	int const x = Wrap(static_cast<long long>(xOffset) + X);
	int const x2 = Wrap(static_cast<long long>(x) + 0x84);
	int const bottom = Wrap(static_cast<long long>(Y) + 0xF4);
	RectangleStruct firstLabel{0, 0, 0, 0};
	RectangleStruct secondLabel{0, 0, 0, 0};

	int larger = first > second ? first : second;
	if (larger == 0) {
		larger = 1;
	}
	int firstRows = Wrap(static_cast<long long>(first) * 140) / larger;
	int secondRows = Wrap(static_cast<long long>(second) * 140) / larger;
	if (larger < 20) {
		firstRows = Wrap(static_cast<long long>(first) * 5);
		secondRows = Wrap(static_cast<long long>(second) * 5);
	}
	int tallest = firstRows > secondRows ? firstRows : secondRows;
	if (tallest == 0) {
		tallest = 1;
	}
	int const firstTop = Wrap(static_cast<long long>(bottom) - firstRows);
	int const secondTop = Wrap(static_cast<long long>(bottom) - secondRows);

	ColorStruct const firstColor{0xFD, 0xB5, 0x1C};
	ColorStruct const secondColor{0xFA, 0x1C, 0x1C};
	Stripe(Work, RectangleStruct{x, firstTop, 4, firstRows}, firstColor, 0x19);
	Stripe(Work, RectangleStruct{x + 4, firstTop, 7, firstRows}, firstColor, 0x32);
	Stripe(Work, RectangleStruct{x + 0xB, firstTop, 4, firstRows}, firstColor, 0x19);
	Stripe(Work, RectangleStruct{x2, secondTop, 4, secondRows}, secondColor, 0x19);
	Stripe(Work, RectangleStruct{x2 + 4, secondTop, 7, secondRows}, secondColor, 0x32);
	Stripe(Work, RectangleStruct{x2 + 0xB, secondTop, 4, secondRows}, secondColor, 0x19);

	WideChar text[16];
	int row = bottom - 1;
	int firstSum = first;
	int secondSum = second;
	for (int rows = 1; rows <= (firstRows > secondRows ? firstRows : secondRows); rows += 2) {
		if (firstLabel.Width > 0 && firstLabel.Height > 0) {
			DSurface::Hidden->CopyFromPart(&firstLabel, DSurface::Alternate, &firstLabel, false, true); // slot 2
		}
		if (rows <= firstRows) {
			RectangleStruct const grown{x, row, 15, rows};
			DSurface::Hidden->CopyFromPart(&grown, Work, &grown, false, true);
			int shown = firstSum / tallest;
			if (shown >= first) {
				shown = first;
			}
			Format(text, shown);
			int const y = row - Font->Height; // +0x08
			Font->Print(DSurface::Hidden, text, x, y, 2); // slot 3
			int const height = Font->Height;
			firstLabel = RectangleStruct{x, y, Font->GetTextWidth(text), height}; // slot 2
		} else {
			Format(text, first);
			int const y = bottom - Font->Height - firstRows;
			Font->Print(DSurface::Hidden, text, x, y, 2);
			int const height = Font->Height;
			firstLabel = RectangleStruct{x, y, Font->GetTextWidth(text), height};
		}
		if (secondLabel.Width > 0 && secondLabel.Height > 0) {
			DSurface::Hidden->CopyFromPart(&secondLabel, DSurface::Alternate, &secondLabel, false, true);
		}
		if (rows <= secondRows) {
			RectangleStruct const grown{x2, row, 15, rows};
			DSurface::Hidden->CopyFromPart(&grown, Work, &grown, false, true);
			int shown = secondSum / tallest;
			if (shown >= second) {
				shown = second;
			}
			Format(text, shown);
			int const y = row - Font->Height;
			Font->Print(DSurface::Hidden, text, x2, y, 2);
			int const height = Font->Height;
			secondLabel = RectangleStruct{x2, y, Font->GetTextWidth(text), height};
		} else {
			Format(text, second);
			int const y = bottom - Font->Height - secondRows;
			Font->Print(DSurface::Hidden, text, x2, y, 2);
			int const height = Font->Height;
			secondLabel = RectangleStruct{x2, y, Font->GetTextWidth(text), height};
		}
		// The search's answer is not used (the sound it would have played
		// is gone). A sound made without a device has no name, and the
		// executable's _stricmp faults on it.
		if (Audio::HasDevice()) { // 0x407000
			for (int i = 0; i < Sounds.Count; ++i) { // +0x44, +0x38
				char const * const name = Sounds.Items[i]->Name;
				if constexpr (Fixes::Enabled) {
					// FIX score-sound-no-name: the executable compares
					// "BarGraph" with a null name; this passes over it.
					if (name == nullptr) {
						continue;
					}
				}
				if (Platform_Stricmp("BarGraph", name) == 0) { // 0x7C8D20, 0x83E3F0
					break;
				}
			}
		}
		Delay(1); // 0x690160
		row -= 2;
		firstSum = Wrap(static_cast<long long>(firstSum) + 2LL * first);
		secondSum = Wrap(static_cast<long long>(secondSum) + 2LL * second);
	}

	// The bars and their counts for good: on Alternate as well.
	if (firstLabel.Width > 0 && firstLabel.Height > 0) {
		DSurface::Hidden->CopyFromPart(&firstLabel, DSurface::Alternate, &firstLabel, false, true);
	}
	RectangleStruct const firstBar{x, firstTop, 15, firstRows};
	DSurface::Alternate->CopyFromPart(&firstBar, Work, &firstBar, false, true);
	for (Surface * const page : {DSurface::Hidden, DSurface::Alternate}) {
		Format(text, first);
		Font->Print(page, text, x, bottom - Font->Height - firstRows, 2);
		Font->GetTextWidth(text); // the answer is not used
	}
	if (secondLabel.Width > 0 && secondLabel.Height > 0) {
		DSurface::Hidden->CopyFromPart(&secondLabel, DSurface::Alternate, &secondLabel, false, true);
	}
	RectangleStruct const secondBar{x2, secondTop, 15, secondRows};
	DSurface::Alternate->CopyFromPart(&secondBar, Work, &secondBar, false, true);
	for (Surface * const page : {DSurface::Hidden, DSurface::Alternate}) {
		Format(text, second);
		Font->Print(page, text, x2, bottom - Font->Height - secondRows, 2);
		Font->GetTextWidth(text);
	}
	Delay(20);
}

int LegacyScoreClass::LastCursorX = 0; // 0xB05588
int LegacyScoreClass::CursorShown = 0; // 0xB05560

// gamemd 0x68FFE0 LegacyScoreClass::Blink_Cursor(int, int) (?)
// (?) no caller in the executable.
void LegacyScoreClass::Blink_Cursor(int x, int y)
{
	// A static timer (guard bit 0 of 0xB054F0, its exit routine 0x690150 a
	// bare return): started on the system clock with no time left, the
	// clock word (0xB0552C) not written.
	// gamemd 0x690150 LegacyScoreClass::Blink_Cursor timer exit routine (?)
	static CDTimerClass timer{static_cast<int>(SystemTimer::GetTime()), 0, 0}; // 0xB05528; 0x6C8C40
	int const line = y + 0xE;
	if (x != LastCursorX) {
		RectangleStruct const old{LastCursorX, line, 0xB, 1};
		DSurface::Hidden->CopyFromPart(&old, DSurface::Alternate, &old, false, true); // slot 2
		LastCursorX = x;
	}
	if (CursorShown != 0) {
		Point2D const start{x, line};
		Point2D const end{x + 10, line};
		DSurface::Hidden->DrawLine(&start, &end, static_cast<unsigned>(unknown_18)); // slot 12; +0x18
	} else {
		RectangleStruct const place{x, line, 0xB, 1};
		DSurface::Hidden->CopyFromPart(&place, Work, &place, false, true); // +0x08
	}
	if (timer.GetSystemTimeLeft() != 0) { // in line
		return;
	}
	CursorShown ^= 1;
	// Modelling: the executable assigns a new timer made on the stack, its
	// clock word (which nothing reads) included: that word is y + 14 when
	// the line was drawn, else what the stack held; the port keeps it.
	timer.StartTime = static_cast<int>(SystemTimer::GetTime());
	timer.TimeLeft = 5;
}

// gamemd 0x690160 LegacyScoreClass::Delay(int) (?)
void LegacyScoreClass::Delay(int ticks)
{
	CDTimerClass timer;
	timer.StartTime = static_cast<int>(SystemTimer::GetTime()); // 0x6C8C40
	timer.TimeLeft = 1;
	do {
		Animate_Score_Objs(); // 0x690360

		// Modelling: without a handler the platform shims write nothing;
		// the corner is then (0, 0) here (the executable's rectangle is
		// left as the stack had it when GetClientRect fails).
		LTRBStruct client{0, 0, 0, 0};
		Platform::Get_Client_Rect(Game::hWnd, &client); // 0x7E14C4; 0xB73550
		Point2D corner{client.Left, client.Top};
		Platform::Client_To_Screen(Game::hWnd, &corner); // 0x7E14B8
		RectangleStruct const screen{X + corner.X, corner.Y + Y, 640, 400};
		RectangleStruct const page{X, Y, 640, 400}; // 0x42E410
		if (WWMouseClass::Instance != nullptr) { // 0x887640
			WWMouseClass::Instance->func_3C(DSurface::Hidden, false); // slot 15
		}
		DSurface::Primary->CopyFromPart(&screen, DSurface::Hidden, &page, false, true); // 0x887308, slot 2
		if (WWMouseClass::Instance != nullptr) {
			WWMouseClass::Instance->func_40(DSurface::Hidden, false); // slot 16
		}

		for (;;) {
			Game::CallBack(); // 0x48D080
			Message_Pump();   // 0x5D4D50
			if (!DSurface::IsFocused) { // 0xA8ED80
				bool pause = true;
				if (timer.StartTime != -1) {
					timer.TimeLeft = TimeLeftOf(timer);
					timer.StartTime = -1;
					pause = !DSurface::IsFocused;
				}
				if (pause) {
					for (int i = 0; i < Animations.Count; ++i) {
						Animations.Items[i]->Pause(); // slot 1
					}
					while (!DSurface::IsFocused) {
						Platform::Sleep_For(500); // 0x7E11F0
						Message_Pump();
					}
					for (int i = 0; i < Animations.Count; ++i) {
						Animations.Items[i]->Resume(); // slot 2
					}
				}
				if (timer.StartTime == -1) {
					timer.StartTime = static_cast<int>(SystemTimer::GetTime());
				}
			}
			Platform::Sleep_For(0);
			if (TimeLeftOf(timer) <= 0) {
				break;
			}
		}

		timer.StartTime = static_cast<int>(SystemTimer::GetTime());
		timer.TimeLeft = 1;
		--ticks;
	} while (ticks > 0);
}

// gamemd 0x690360 LegacyScoreClass::Animate_Score_Objs() (?)
void LegacyScoreClass::Animate_Score_Objs()
{
	ScorePrintClass::Printing = false; // 0xB05584
	if (MSEngine::RedrawPending) { // 0x8A00A0
		MSEngine::RedrawPending = false;
		DSurface::Hidden->Fill(0); // slot 6
		DSurface::Hidden->CopyFromWhole(DSurface::Alternate, false, true); // slot 1
	}
	for (int i = 0; i < Animations.Count; ++i) {
		if (Animations.Items[i]->Update(Work)) { // slot 3
			delete Animations.Items[i]; // slot 0 with 1, when not null
			// The removal in line: everything after it moves down one.
			if (i < Animations.Count) {
				--Animations.Count;
				for (int j = i; j < Animations.Count; ++j) {
					Animations.Items[j] = Animations.Items[j + 1];
				}
			}
		}
	}
}

// gamemd 0x68EB90 LegacyScoreClass::Add_Animation(ScoreAnimClass *) (?)
bool LegacyScoreClass::Add_Animation(ScoreAnimClass * anim)
{
	return Animations.AddItem(anim); // +0x1C, in line (SetCapacity through slot 2)
}

// gamemd 0x68EC00 LegacyScoreClass::Lacks_Animation(ScoreAnimClass *) const (?)
bool LegacyScoreClass::Lacks_Animation(ScoreAnimClass * anim) const
{
	return Animations.FindItemIndex(anim) == -1; // +0x1C; slot 4 (+0x10)
}

// gamemd 0x690400 LegacyScoreClass::Copy_To_Screen() (?)
void LegacyScoreClass::Copy_To_Screen()
{
	// Modelling: as in Delay, the corner is (0, 0) when the platform shims
	// write nothing.
	LTRBStruct client{0, 0, 0, 0};
	Platform::Get_Client_Rect(Game::hWnd, &client); // 0x7E14C4; 0xB73550
	Point2D corner{client.Left, client.Top};
	Platform::Client_To_Screen(Game::hWnd, &corner); // 0x7E14B8
	RectangleStruct const page{X, Y, 640, 400};                         // +0x00, +0x04
	RectangleStruct const screen{X + corner.X, Y + corner.Y, 640, 400};
	if (WWMouseClass::Instance != nullptr) { // 0x887640
		WWMouseClass::Instance->func_3C(DSurface::Hidden, false); // slot 15; 0x88730C
	}
	DSurface::Primary->CopyFromPart(&screen, DSurface::Hidden, &page, false, true); // 0x887308, slot 2
	if (WWMouseClass::Instance != nullptr) {
		WWMouseClass::Instance->func_40(DSurface::Hidden, false); // slot 16
	}
}

// gamemd 0x6904C0 LegacyScoreClass::Wait_For_Focus() (?)
void LegacyScoreClass::Wait_For_Focus()
{
	if (DSurface::IsFocused) { // 0xA8ED80 compared with 1
		return;
	}
	for (int i = 0; i < Animations.Count; ++i) { // +0x2C
		Animations.Items[i]->Pause(); // +0x20; slot 1
	}
	while (!DSurface::IsFocused) {
		Platform::Sleep_For(500); // 0x7E11F0
		Message_Pump();           // 0x5D4D50
	}
	for (int i = 0; i < Animations.Count; ++i) {
		Animations.Items[i]->Resume(); // slot 2
	}
}

// gamemd 0x690530 LegacyScoreClass::Play_Sound(char const *) (?)
void LegacyScoreClass::Play_Sound(char const * name)
{
	if (name == nullptr || !Audio::HasDevice()) { // 0x407000
		return;
	}
	for (int i = 0; i < Sounds.Count; ++i) { // +0x44
		if (Platform_Stricmp(name, Sounds.Items[i]->Name) == 0) { // +0x38; 0x7C8D20
			return; // found: nothing more
		}
	}
}
