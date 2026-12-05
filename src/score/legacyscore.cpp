#include "score/legacyscore.h"

#include "audio/audiocontroller.h"
#include "game/game.h"
#include "game/globals.h"
#include "graphics/surface.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "ipx/modemlobby.h"
#include "ipx/nullmodemclass.h"
#include "messagelist/messagelistclass.h"
#include "platform/wprintf.h"
#include "runtime/fpu.h"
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
#include "ui/inputmanagerclass.h"
#include "ui/wwmouseclass.h"

#include <cstdarg>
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
