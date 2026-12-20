#include "score/legacyscore.h"

#include "audio/audiocontroller.h"
#include "convert/convertclass.h"
#include "drawing/drawing.h"
#include "drawing/shapedraw.h"
#include "file/ccfileclass.h"
#include "game/game.h"
#include "game/globals.h"
#include "graphics/surface.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "ipx/modemlobby.h"
#include "ipx/nullmodemclass.h"
#include "messagelist/messagelistclass.h"
#include "movie/movie.h"
#include "platform/wprintf.h"
#include "runtime/fpu.h"
#include "scenario/scenarioclass.h"
#include "session/sessionclass.h"
#include "platform/sleep.h"
#include "platform/stricmp.h"
#include "platform/windowops.h"
#include "runtime/fixes.h"
#include "runtime/systemtimer.h"
#include "runtime/timer.h"
#include "score/scoreanimclass.h"
#include "score/scorefontclass.h"
#include "shell/msengine.h"
#include "shell/msfont.h"
#include "text/stringtable.h"
#include "theme/themeclass.h"
#include "ui/inputmanagerclass.h"
#include "ui/titlepicture.h"
#include "ui/wwmouseclass.h"

#include <cstdarg>
#include <cstddef>
#include <cstdio>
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

// gamemd 0x690F20 ScoreSoundClass::~ScoreSoundClass() (?)
ScoreSoundClass::~ScoreSoundClass()
{
	if (Name != nullptr) {
		std::free(Name); // 0x7C93E8
	}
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

namespace {

// swprintf (0x7CA564) into a buffer of `capacity` characters.
int Format(WideChar * out, std::size_t capacity, WideChar const * format, ...)
{
	std::va_list args;
	va_start(args, format);
	int const written = Platform_Vswprintf(out, capacity, format, args);
	va_end(args);
	return written;
}

} // namespace

// gamemd 0x68EC20 LegacyScoreClass::Wait_For_Key(int) (?)
void LegacyScoreClass::Wait_For_Key(int unused)
{
	(void)unused;
	int rounds = 20;
	int sent = TickStopwatch::Instance.Value(); // 0x887338, in line
	InputManagerClass::Instance->DoSomething(); // 0x87F770; 0x54F720
	for (;;) {
		if (rounds == 0 && InputManagerClass::Instance->Check() != 0) { // 0x54F000
			InputManagerClass::Instance->DoSomething();
			return;
		}
		int const mode = SessionClass::Instance.GameMode; // 0xA8B238
		if (mode == 2 || mode == 1) {
			NullModemClass & modem = NullModemClass::Instance; // 0xA8EA70
			// The elapsed ticks are compared unsigned.
			if (static_cast<unsigned>(TickStopwatch::Instance.Value() - sent) > 0x28) {
				ModemPacketType packet; // cleared (rep stosd)
				packet.Command = 0x6A;
				packet.ResponseTime = modem.Response_Time(); // 0x5F1EE0; +0x9A
				packet.Stamp = static_cast<unsigned char>(SessionClass::Instance.unknown_28F8); // 0xA8DB30; +0x18
				modem.Send_Message(&packet, 0xFA, 0); // 0x5F1BF0
				sent = TickStopwatch::Instance.Value();
			}
			// Modelling: the executable leaves the buffer and the length
			// uninitialized; Get_Packet only writes them.
			unsigned char reply[0x100] = {};
			int length = 0;
			modem.Get_Message(reply, &length); // 0x5F1C30, the message dropped
			modem.Service();                   // 0x5F1C60
		}
		Delay(1); // 0x690160
		if (rounds != 0) {
			--rounds;
			InputManagerClass::Instance->DoSomething();
		}
	}
}

// gamemd 0x68ED80 LegacyScoreClass::Efficiency(HouseClass *) (?)
int LegacyScoreClass::Efficiency(HouseClass * house)
{
	int remaining = 0;
	int total = 0;
	for (int i = 0; i < HouseClass::ArrayCount; ++i) { // 0xA80238
		HouseClass * const other = HouseClass::ArrayItems[i]; // 0xA8022C
		if ((house->IsAlliedWith(other) && other->IsAlliedWith(house)) || house == other) { // 0x4F9A50
			remaining += other->ActiveBuildingTypes.GetTotal();  // +0x5550; 0x49FB60
			remaining += other->ActiveUnitTypes.GetTotal();      // +0x5564
			remaining += other->ActiveInfantryTypes.GetTotal();  // +0x5578
			remaining += other->ActiveAircraftTypes.GetTotal();  // +0x558C
			total += other->TotalKilledBuildings + other->TotalKilledUnits; // +0x5488, +0x5434
		}
	}
	total += remaining;
	// fild / fidiv, stored as a float (both chop).
	float build = 0.0f;
	if (total > 0) {
		build = FPU::Chop_To_Float(FPU::Chop_Divide(remaining, total));
	}
	// The Debug::Log of Available_Money, HarvestedCredits and
	// StartingCredits is dropped (Available_Money only reads).
	int const credits = house->StartingCredits + house->HarvestedCredits; // +0x1DC, +0x2E0
	float money = 0.0f;
	if (credits > 0) {
		money = FPU::Chop_To_Float(FPU::Chop_Divide(house->Available_Money(), credits)); // IHouse slot 6
	}
	// (money + build) * 0.5 (0x7E1738) * 100.0 (0x7E2AC0), _ftol.
	return FPU::Ftol(FPU::Chop_Multiply(FPU::Chop_Multiply(FPU::Chop_Add(money, build), 0.5), 100.0)); // 0x7C5F00
}

// gamemd 0x68EF20 LegacyScoreClass::Draw_Losses() (?)
void LegacyScoreClass::Draw_Losses()
{
	int allyBuildings = 0;
	int allyUnits = 0;
	int enemyUnits = 0;
	int enemyBuildings = 0;
	for (int i = 0; i < HouseClass::ArrayCount; ++i) {
		HouseClass * const house = HouseClass::ArrayItems[i];
		HouseClass * const player = HouseClass::CurrentPlayer; // 0xA83D4C
		if ((player->IsAlliedWith(house) && house->IsAlliedWith(player)) || player == house) {
			allyUnits += house->TotalKilledUnits;         // +0x5434
			allyBuildings += house->TotalKilledBuildings; // +0x5488
		} else {
			enemyUnits += house->TotalKilledUnits;
			enemyBuildings += house->TotalKilledBuildings;
		}
	}
	if (HouseClass::CurrentPlayer->Type->SideIndex == 0) { // +0x34, +0xBC
		Draw_Bar_Graph(allyBuildings, enemyBuildings, 0xE3);
		Draw_Bar_Graph(allyUnits, enemyUnits, 0x11B);
	} else {
		Draw_Bar_Graph(enemyBuildings, allyBuildings, 0xE3);
		Draw_Bar_Graph(enemyUnits, allyUnits, 0x11B);
	}
}

// gamemd 0x68F8A0 LegacyScoreClass::Print_Money() (?)
void LegacyScoreClass::Print_Money()
{
	// Modelling: the executable's 24-byte buffer is uninitialized past the
	// NUL, which the 16-bit reading runs into; here it is zeroed.
	char text[24] = {};
	std::snprintf(text, sizeof(text), "%d", static_cast<int>(HouseClass::CurrentPlayer->Available_Money())); // 0x7C8EF4; 0x817F6C
	int const length = static_cast<int>(std::strlen(text));
	// Quirk: the narrow text is handed over as 16-bit characters.
	ScoreAnimClass * const print = new ScorePrintClass(reinterpret_cast<WideChar const *>(text),
		X + 0x24E - length * 12, Y + 0xD6, Font, false); // 0x7C8E17, the constructor in line
	Animations.AddItem(print); // +0x1C, in line
	while (Animations.FindItemIndex(print) != -1) { // slot 4
		Delay(1);
	}
}

// gamemd 0x68F9B0 LegacyScoreClass::Print_Time(unsigned int) (?)
void LegacyScoreClass::Print_Time(unsigned int seconds)
{
	if (seconds / 3600 > 99) {
		seconds = 359999;
	}
	unsigned int const hours = seconds / 3600;
	unsigned int const rest = seconds - hours * 3600;
	unsigned int const minutes = rest / 60;
	WideChar text[20];
	Format(text, 20, u"%02ld:%02ld:%02ld", static_cast<long>(hours), static_cast<long>(minutes),
		static_cast<long>(rest - minutes * 60)); // 0x7CA564; 0x83E584
	int const width = TimeFont->GetTextWidth(text); // +0x10; slot 2
	ScoreAnimClass * const print = new ScorePrintClass(text, X - width / 2 + 0x21E, Y + 0x142, TimeFont, false);
	Animations.AddItem(print);
	while (Animations.FindItemIndex(print) != -1) {
		Delay(1);
	}
}

// gamemd 0x68FB10 LegacyScoreClass::Print_Number(Surface *, WideChar const *, int, int, int, int) (?)
RectangleStruct LegacyScoreClass::Print_Number(Surface * surface, WideChar const * format, int value, int limit,
	int x, int y)
{
	if (value >= limit) {
		value = limit;
	}
	WideChar text[0x40];
	Format(text, 0x40, format, value); // 0x7CA564
	int const top = y - Font->Height; // +0x0C; +0x08
	Font->Print(surface, text, x, top, 2); // slot 3
	int const height = Font->Height;
	int const width = Font->GetTextWidth(text); // slot 2
	return RectangleStruct{x, top, width, height};
}

// gamemd 0x68FBB0 LegacyScoreClass::Input_Name(char *, int, int) (?)
// gamemd 0x68FD40 LegacyScoreClass::Input_Name(char *, int, int) (?) (no function starts there: part of 0x68FBB0)
void LegacyScoreClass::Input_Name(char * name, int x, int y)
{
	// Converted from the disassembly (the pseudocode loses the cursor's
	// rectangles). The executable's body runs from 0x68FBB0 to 0x68FFD3;
	// the ledger's 0x68FD40 is the backspace's middle.
	unsigned key = 0;  // esp+0x14: the character read last (a byte); 13 ends the entry
	int index = 0;     // esp+0x10: where the next character goes in `name`
	int cursor = x;    // EBP: the cursor's x
	// The cell under the cursor (`width` wide, 16 rows from y + 1) put back
	// from Work on Hidden and Alternate (slot 2 each).
	auto const erase = [this, y](int left, int width) {
		RectangleStruct const cell{left, y + 1, width, 0x10};
		DSurface::Hidden->CopyFromPart(&cell, Work, &cell, false, true);    // 0x88730C; +0x08
		DSurface::Alternate->CopyFromPart(&cell, Work, &cell, false, true); // 0x887310
	};
	do {
		Wait_For_Focus(); // its body in line (0x6904C0)
		if (InputManagerClass::Instance->Check() != 0) { // 0x87F770; 0x54F000
			unsigned short const read = InputManagerClass::Instance->Get(); // 0x54F050
			key = InputManagerClass::Instance->Key_Character(read);        // 0x54F530; the byte
			Game::CallBack(); // 0x48D080
			int const limit = x + 0x5A;
			if (cursor >= limit) {
				// At the end of the field: the rest of the queue dropped.
				while (InputManagerClass::Instance->Check() != 0) {
					InputManagerClass::Instance->Get();
				}
			}
			bool type = false;
			if (key == 8) { // backspace
				if (cursor >= x + 0x54 && name[index] != 0 && name[index] != ' ') {
					// At the field's end a character stands under the
					// cursor (the last one, not moved past): it is erased
					// and a space typed in its place.
					erase(cursor, Font->GetCharWidth(static_cast<WideChar>(static_cast<signed char>(name[index]))) + 1); // +0x0C, slot 1
					key = 0x20;
					type = true;
				} else if (index != 0) {
					--index;
					int const width = Font->GetCharWidth(static_cast<WideChar>(static_cast<signed char>(name[index]))) + 1;
					cursor -= width;
					erase(cursor, width);
					name[index] = 0;
					Play_Sound("Back"); // its body in line (0x690530); 0x83E3E8
				}
			} else if (key != 0xD && static_cast<int>(key) >= 0x20) {
				type = true;
			}
			if (type) {
				// 0x68FE13: the character fits while the cursor plus the
				// font's cell width stays within the field.
				int const width = Font->GetCharWidth(static_cast<WideChar>(key)) + 1;
				if (cursor + Font->Width <= limit) { // +0x04
					if (cursor + width >= x + 0x54) {
						// The field's last places: what stands under the
						// cursor is erased first.
						erase(cursor, Font->GetCharWidth(static_cast<WideChar>(static_cast<signed char>(name[index]))) + 1);
					}
					name[index] = static_cast<char>(key);
					name[index + 1] = 0;
					// A typed line of the character (operator new 0x2C, the
					// constructor 0x690D10 in line). Modelling: the
					// executable adds a failed allocation's null to the
					// list; operator new throws here. Quirk kept: the narrow
					// text is read as 16-bit characters, the character and
					// its NUL making the first one; the reading runs on
					// through the bytes after them (each misaligned at an odd
					// index).
					ScoreAnimClass * const print = new ScorePrintClass(reinterpret_cast<WideChar const *>(name + index),
						cursor, y, Font, false); // 0x7C8E17
					Animations.AddItem(print); // +0x1C, in line
					Play_Sound("Type"); // in line; 0x824314
					if (cursor < x + 0x57) {
						// Past x + 0x57 the cursor stays: the next
						// character replaces this one.
						++index;
						cursor += Font->GetCharWidth(static_cast<WideChar>(key)) + 1;
					}
				}
			}
		}
		Blink_Cursor(cursor, y); // 0x68FFE0
		Delay(1);                // 0x690160
	} while (key != 0xD);
}

// gamemd 0x68CD20 LegacyScoreClass::Presentation() (?)
// gamemd 0x68E2E0 LegacyScoreClass::Presentation() (?) (no function starts there: part of 0x68CD20)
void LegacyScoreClass::Presentation()
{
	// Converted from the disassembly (the pseudocode loses the stack
	// arguments). The executable's frame offsets are given where a buffer's
	// place matters.
	static_assert(sizeof(HallOfFameEntry) == 0x74, "a hall of fame line is 0x74 bytes");
	char const * const source = "D:\\ra2mdpost\\Score.CPP"; // 0x83E3C4, StringTable::LoadString's file

	CCFileClass file; // 0x473A80; its destructor in line at the end

	X = (DSurface::Hidden->GetWidth() - 640) / 2;  // 0x88730C, slot 31; +0x00
	Y = (DSurface::Hidden->GetHeight() - 400) / 2; // slot 32; +0x04
	WWMouseClass::Instance->HideCursor();          // 0x887640, slot 3, unchecked
	InputManagerClass::Instance->DoSomething();    // 0x87F770; 0x54F720
	ThemeClass::Instance.Stop(false);              // 0xA83D10; 0x720EA0
	ThemeClass::Instance.Play(ThemeClass::Instance.FindIndex("SCORE")); // 0x82FEBC; 0x721210, 0x720BB0

	// The palette: each of the first 0x300 bytes moved up two bits (8-bit
	// arithmetic) into MSFont::Palette (the index taken as a remainder by
	// 256, the index itself); entry 68 packed from the bytes as read, moved
	// up two bits without the cut. A palette that cannot be read is read
	// through null (a fault).
	file.SetFileName("SIDEFNT3.PAL");  // 0x830630; slot 2
	file.Open(FileAccessMode::Read);   // slot 7, the answer not read
	auto * const palette = static_cast<unsigned char *>(file.ReadWholeFile()); // 0x4A3890
	file.Close();                      // 0x473CE0
	for (int index = 0; index < 0x100; ++index) {
		unsigned char const * const entry = palette + index * 3;
		MSFont::Palette.Entries[index].R = static_cast<unsigned char>(entry[0] << 2); // 0x886080
		MSFont::Palette.Entries[index].G = static_cast<unsigned char>(entry[1] << 2);
		MSFont::Palette.Entries[index].B = static_cast<unsigned char>(entry[2] << 2);
	}
	// The shifts of 0x8A0DD0 .. 0x8A0DE4 in line (Drawing::RGB_To_Int's work).
	unknown_18 = static_cast<int>(Drawing::RGB_To_Int(palette[0xCC] << 2, palette[0xCD] << 2, palette[0xCE] << 2)); // +0x18
	operator delete(palette); // 0x7C8B3D
	ConvertClass * const fontConvert = new ConvertClass(MSFont::Palette, MSFont::Palette, DSurface::Primary, 1, false); // 0x48E740; 0x887308

	Work = new DSurface(DSurface::Hidden->GetWidth(), DSurface::Hidden->GetHeight(), false, false); // 0x4BA5A0; +0x08
	Work->Fill(0); // slot 6
	Draw_Picture_File("SCORE.PCX", Work, &MSFont::Palette); // 0x83E480; 0x778210

	// The shapes, each read whole through the same file (SetFileName slot 2,
	// Open slot 7 with the answer not read, ReadWholeFile, Close). Quirk
	// kept: none of them is ever freed.
	auto const readShape = [&file](char const * name) {
		file.SetFileName(name);
		file.Open(FileAccessMode::Read);
		SHPStruct * const shape = static_cast<SHPStruct *>(file.ReadWholeFile());
		file.Close();
		return shape;
	};
	SHPStruct * const bestShape1 = readShape("BEST01.SHP"); // 0x83E474; the frame's +0x34
	SHPStruct * const bestShape2 = readShape("BEST02.SHP"); // 0x83E468; +0x30
	Game::CallBack(); // 0x48D080
	SHPStruct * const logoShape = readShape("LOGO01.SHP");       // 0x83E45C; +0x38
	SHPStruct * const efficiencyShape = readShape("EFIC01.SHP"); // 0x83E450; +0x10
	SHPStruct * const timeShape = readShape("TIME01.SHP");       // 0x83E444; +0x2C
	SHPStruct * const casualtiesShape1 = readShape("CASU01.SHP"); // 0x83E438; +0xD0
	Game::CallBack();
	SHPStruct * const casualtiesShape2 = readShape("CASU02.SHP"); // 0x83E42C; +0x50
	SHPStruct * const currencyShape = readShape("CURR01.SHP");    // 0x83E420; +0x48

	// The sounds (ScoreSoundClass's constructor in line, the list's AddItem
	// in line).
	Sounds.Clear(); // +0x34, slot 3
	for (char const * const name : {"Wipe", "Emblem", "BestBox", "Efficiency", "BarGraph", "Type", "Back"}) {
		Sounds.AddItem(new ScoreSoundClass(name, 0)); // 0x83E418 .. 0x83E3E8, 0x824314
	}

	Font = new ScoreFullFontClass(fontConvert);    // 0x690A10; +0x0C
	TimeFont = new ScoreBigFontClass(fontConvert); // 0x690AE0; +0x10
	Game::CallBack();
	Animations.Clear(); // +0x1C, slot 3
	InputManagerClass::Instance->DoSomething();
	Play_Sound("Wipe"); // in line
	Game::PlayMovie("SCORE.VQA", -1, 0, 0, 1, 0); // 0x83E3DC; 0x5BED40
	DSurface::Hidden->CopyFromWhole(Work, false, true);    // slot 1
	DSurface::Alternate->CopyFromWhole(Work, false, true); // 0x887310
	Convert = new ConvertClass(MSFont::Palette, MSFont::Palette, DSurface::Primary, 1, false); // +0x14

	// A panel's frame of a shape on Hidden (CC_Draw_Shape within Hidden's
	// rectangle, slot 30: flag 0x400, full brightness, through Convert).
	auto const drawFrame = [this](SHPStruct * shape, int frame, int x, int y) {
		Point2D const where{x, y};
		RectangleStruct bounds;
		DSurface::Hidden->GetRect(&bounds);
		CC_Draw_Shape(DSurface::Hidden, Convert, shape, frame, &where, &bounds, 0x400, nullptr, 0, 0, 1000, 0, nullptr,
			0, 0, 0); // 0x4AED70
	};
	// What Hidden shows of a panel, kept on Work and on Alternate (slot 2).
	auto const keep = [this](RectangleStruct const & area) {
		Work->CopyFromPart(&area, DSurface::Hidden, &area, false, true);
		DSurface::Alternate->CopyFromPart(&area, DSurface::Hidden, &area, false, true);
	};
	// A line typed out in `font` at (`x`, Y + `y`), added to the list.
	auto const type = [this](WideChar const * text, int x, int y, ScoreFontClass * font) {
		ScoreAnimClass * const print = new ScorePrintClass(text, x, Y + y, font, false); // 0x690D10's work in line
		Animations.AddItem(print); // 0x691160 or in line
		return print;
	};
	// Delay(1) while `print` is in the list (FindItemIndex, slot 4).
	auto const waitFor = [this](ScoreAnimClass * print) {
		while (Animations.FindItemIndex(print) != -1) {
			Delay(1);
		}
	};
	// A panel's title: the label's text (the font asked its width twice,
	// the first answer not used), centred on X + `centre`, typed and waited
	// for.
	auto const title = [&](char const * label, int line, int centre, int y) {
		WideChar const * const text = StringTable::LoadString(label, nullptr, source, line); // 0x734E60; +0x18
		Font->GetTextWidth(text); // slot 2, the answer not used
		int const width = Font->GetTextWidth(text);
		waitFor(type(text, X - width / 2 + centre, y, Font));
	};

	// Efficiency: the logo loops at (X + 7, Y + 6), 60 stages 3 ticks
	// apart.
	Animations.AddItem(new ScoreTimeClass(X + 7, Y + 6, logoShape, 60, 3, Convert)); // 0x690BB0's work in line; 0x691160
	Play_Sound("Efficiency"); // in line
	for (int frame = 0; frame < 10; ++frame) {
		drawFrame(efficiencyShape, frame, X + 0x1E0, Y + 0x17);
		Delay(4); // 0x690160
	}
	keep(RectangleStruct{X + 0x1E0, Y + 0x17, 0xA0, 0x78});
	title("TXT_MISSION_EFFICIENCY", 0x1FA, 0x228, 0xD); // 0x83E3AC
	InputManagerClass::Instance->DoSomething();
	int const score = Efficiency(HouseClass::CurrentPlayer); // 0xA83D4C; 0x68ED80; the frame's +0x38
	// The number in TimeFont: "%3d%%" (0x83E3A0) at the frame's +0x104.
	// The money's narrow text (Print_Money's, at +0xF0) lies 20 bytes
	// below it.
	WideChar scoreText[0x40];
	Format(scoreText, 0x40, u"%3d%%", score); // 0x7CA564
	waitFor(type(scoreText, X + 0x208, 0x3C, TimeFont));

	// Money.
	for (int frame = 0; frame < 10; ++frame) {
		drawFrame(currencyShape, frame, X + 0x1E1, Y + 0x94);
		Delay(4);
	}
	keep(RectangleStruct{X + 0x1E1, Y + 0x94, 0x90, 0x56});
	title("TXT_CURRENCY", 0x21F, 0x230, 0xC1); // 0x83E390
	keep(RectangleStruct{X + 0x1E1, Y + 0x94, 0x96, 0x78});
	// Print_Money's body in line (its wait through Lacks_Animation,
	// 0x68EC00, the same answers); the 16-bit reading of the narrow text is
	// modelled as there.
	Print_Money();

	// Time.
	for (int frame = 0; frame < 10; ++frame) {
		drawFrame(timeShape, frame, X + 0x1BC, Y + 0x111);
		Delay(4);
	}
	keep(RectangleStruct{X + 0x1BC, Y + 0x111, 0xC4, 0x76});
	title("TXT_MISSION_TIME_LAPSE", 0x23B, 0x21E, 0x16E); // 0x83E378
	// The scenario's elapsed timer read in line (the ticks gathered, plus
	// those since it started when it runs), in seconds of 60 ticks (a
	// signed division).
	CDTimerClass const & elapsedTimer = ScenarioClass::Instance->ElapsedTimer; // 0xA8B230; +0x614
	int elapsed = elapsedTimer.TimeLeft; // +0x61C
	if (elapsedTimer.StartTime != -1) {
		elapsed = Wrap(static_cast<long long>(elapsed) + static_cast<int>(SystemTimer::GetTime()) - elapsedTimer.StartTime); // 0x6C8C40
	}
	Print_Time(static_cast<unsigned int>(elapsed / 60)); // 0x68F9B0

	// Casualties: two shapes, their frames drawn together.
	Play_Sound("Emblem"); // in line
	for (int frame = 0; frame < 10; ++frame) {
		drawFrame(casualtiesShape1, frame, X + 0xBA, Y + 0x36);
		drawFrame(casualtiesShape2, frame, X + 0xBA, Y + 0xFE);
		Delay(4);
	}
	keep(RectangleStruct{X + 0xBA, Y + 0x36, 0x106, 0x146});
	title("TXT_CASUALTIES", 0x259, 0x13C, 0x12C); // 0x83E368
	// The two columns' heads: TXT_STRUCTURES at fixed places (no width
	// asked), TXT_UNITS centred (the width asked for each); only the second
	// of each pair is waited for.
	WideChar const * const structures = StringTable::LoadString("TXT_STRUCTURES", nullptr, source, 0x265); // 0x83E358
	type(structures, X + 0xC2, 0xF7, Font);
	waitFor(type(structures, X + 0x148, 0xF7, Font));
	WideChar const * const units = StringTable::LoadString("TXT_UNITS", nullptr, source, 0x274); // 0x83E34C
	type(units, X - Font->GetTextWidth(units) / 2 + 0x122, 0xF7, Font);
	waitFor(type(units, X - Font->GetTextWidth(units) / 2 + 0x1A6, 0xF7, Font));
	Draw_Losses(); // 0x68EF20
	while (ScorePrintClass::Printing) { // 0xB05584
		Delay(1);
	}
	InputManagerClass::Instance->DoSomething();

	// The hall of fame.
	Play_Sound("BestBox"); // in line
	for (int frame = 0; frame < 10; ++frame) {
		drawFrame(bestShape1, frame, X, Y + 0xBC);
		drawFrame(bestShape2, frame, X, Y + 0x184);
		Delay(4);
	}
	keep(RectangleStruct{X, Y + 0xBC, 0xB6, 0xD4});
	{
		// Not waited for.
		WideChar const * const text = StringTable::LoadString("TXT_BEST_SCORES", nullptr, source, 0x29D); // 0x83E33C
		Font->GetTextWidth(text); // the answer not used
		type(text, X - Font->GetTextWidth(text) / 2 + 0x54, 0xD9, Font);
	}

	// The table (the frame's +0x184) and, right after it, the lines' texts
	// (+0x598, 0x20 bytes a line: the score at +0, the mission at +0x10).
	// Modelling: the executable clears only the table; the texts are
	// zeroed here (the 16-bit reading of the narrow texts below stops at
	// their ends).
	struct Tables
	{
		HallOfFameEntry Table[9];
		char Texts[9][0x20];
	};
	static_assert(offsetof(Tables, Texts) == 0x414, "the texts follow the table");
	Tables tables{};
	file.Close();
	file.SetFileName("HALLFAME.DAT"); // 0x83E32C; 0x473FC0, called directly
	if (file.Exists(false)) {          // 0x473C50
		file.ReadBytes(tables.Table, 0x414); // 0x473B10
		file.Close();
	}
	// Quirk kept: a last line scoring at least as well as the player loses
	// its score.
	if (tables.Table[8].Score >= score) {
		tables.Table[8].Score = 0;
	}
	// Quirk kept: the rank is looked for with the panels' stale frame
	// counter (10) as the line's index: nine times the score is compared
	// with the word where a tenth line's score would be, past the table, in
	// the texts (line 6's +0x1C), which nothing has written. The first
	// comparison decides: rank 0 or none (9). Modelling: that word is the
	// texts' zero here (the executable reads what the stack held).
	int rank = 0;
	for (; rank < 9; ++rank) {
		int stray;
		std::memcpy(&stray, &tables.Texts[6][0x1C], sizeof(stray));
		if constexpr (Fixes::Enabled) {
			// FIX HallOfFameRank: the executable compares with the word past
			// the table every time; this compares with each line's score,
			// so the player's line goes in above the first that scored less.
			stray = tables.Table[rank].Score;
		}
		if (score > stray) {
			break;
		}
	}
	if (rank < 9) {
		// The lines from the rank on move down one; the last is lost.
		if (rank < 8) {
			std::memmove(&tables.Table[rank + 1], &tables.Table[rank],
				static_cast<std::size_t>(8 - rank) * sizeof(HallOfFameEntry)); // rep movsd, one line at a time from the bottom
		}
		// Only the name's first byte is cleared: the rest is the moved
		// line's.
		HallOfFameEntry & entry = tables.Table[rank];
		entry.Name[0] = 0;
		entry.Score = score;
		entry.Mission = ScenarioClass::Instance->TechLevel;        // +0x1254
		entry.Side = HouseClass::CurrentPlayer->Type->SideIndex;  // +0x34, +0xBC
	}
	// The nine lines: the name at X + 7, the score ("%d%%", 0x83E324) at X +
	// 0x6D and the mission ("%02d", 0x8291B0) at X + 0x97 for a line that
	// has a score (whose mission is waited for), 16 rows apart from Y +
	// 0xF2; Delay(1) after each line. Quirk kept: the texts are narrow and
	// the animations read them as 16-bit characters (a name's reading runs
	// on into the next fields when it fills its 0x68 bytes).
	for (int line = 0; line < 9; ++line) {
		HallOfFameEntry const & entry = tables.Table[line];
		int const y = line * 16 + 0xF2;
		type(reinterpret_cast<WideChar const *>(entry.Name), X + 7, y, Font);
		if (entry.Score != 0) {
			char * const text = tables.Texts[line];
			std::snprintf(text, 0x10, "%d%%", entry.Score); // 0x7C8EF4
			type(reinterpret_cast<WideChar const *>(text), X + 0x6D, y, Font);
			std::snprintf(text + 0x10, 0x10, "%02d", entry.Mission);
			waitFor(type(reinterpret_cast<WideChar const *>(text + 0x10), X + 0x97, y, Font));
		}
		Delay(1);
	}
	while (ScorePrintClass::Printing) {
		Delay(1);
	}
	InputManagerClass::Instance->DoSomething();
	WWMouseClass::Instance->ShowCursor(); // slot 4

	if (rank < 9) {
		Input_Name(tables.Table[rank].Name, X + 7, Y + rank * 16 + 0xF2); // 0x68FBB0
	} else {
		WideChar const * const text = StringTable::LoadString("TXT_CLICK_CONTINUE", nullptr, source, 0x2ED); // 0x83E310
		int const x = (640 - Font->GetTextWidth(text)) / 2 + X;
		type(text, x, 0x165 - Font->Height / 2, Font); // +0x08
		Wait_For_Key(1); // 0x68EC20
	}
	InputManagerClass::Instance->DoSomething();

	file.SetFileName("HALLFAME.DAT");     // slot 2
	if (file.Open(FileAccessMode::Write)) { // slot 7
		file.WriteBytes(tables.Table, 0x414); // 0x473AE0
		file.Close();
	}
	ThemeClass::Instance.Stop(true);

	// Everything made is freed (slot 0 with 1 each, the null ones
	// skipped; ScoreSoundClass's destructor in line).
	for (int i = 0; i < Sounds.Count; ++i) {
		delete Sounds.Items[i];
	}
	Sounds.Clear();
	for (int i = 0; i < Animations.Count; ++i) {
		delete Animations.Items[i];
	}
	Animations.Clear();
	delete Convert;
	Convert = nullptr;
	delete Font;
	Font = nullptr;
	delete TimeFont;
	TimeFont = nullptr;
	delete Work;
	Work = nullptr;
	delete fontConvert;

	DSurface::Hidden->Fill(0); // slot 6
	Copy_To_Screen();          // its body in line (0x690400)
	ThemeClass::Instance.Queue(-1); // 0x720B20
}

// Not one of the executable's functions: GCC optimizing (OPENYR_OPTIMIZE)
// devirtualizes the Sounds list's Clear (through the vtable unoptimized)
// into a direct call that no unit emits; this instance is that call's
// target.
#if defined(__GNUC__)
template void DynamicVectorClass<ScoreSoundClass *>::Clear();
#endif
