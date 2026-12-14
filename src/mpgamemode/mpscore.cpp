#include "mpgamemode/mpscore.h"

#include "display/displayclass.h"
#include "graphics/surface.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "library/delta1.h"
#include "library/gamma6.h"
#include "library/library.h"
#include "platform/wprintf.h"
#include "runtime/qsort.h"
#include "runtime/systemtimer.h"
#include "runtime/timer.h"
#include "runtime/color.h"
#include "convert/colorscheme.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "session/wol.h"
#include "theme/themeclass.h"
#include "ui/loadscreenbars.h"
#include "runtime/debuglog.h"
#include "runtime/fixes.h"
#include "scenario/scenarioclass.h"
#include "session/sessionclass.h"
#include "text/stringtable.h"
#include "ui/ownerdraw.h"
#include "ui/ui.h"

#include <cstdarg>
#include <cstddef>

namespace {

char const SourceFile[] = "D:\\ra2mdpost\\MPScore.cpp"; // 0x82FE24

// swprintf (0x7CA564), unbounded (FIX MPScoreTimeTextBound: cut at 127
// characters; see Format_Time).
void Format(WideChar * out, WideChar const * format, ...)
{
	std::va_list args;
	va_start(args, format);
	Platform_Vswprintf(out, Fixes::Enabled ? std::size_t{128} : static_cast<std::size_t>(-1) / 2, format, args);
	va_end(args);
}

} // namespace

// gamemd 0x5C9700 MPScore globals initializer (?)
int MPScore::unknown_ABF958[8] = {};
int MPScore::unknown_ABF9F4 = 0;
int MPScore::unknown_ABF9F8 = 0;

// gamemd 0x5C9720 MPScore::Presentation() (?)
void MPScore::Presentation()
{
	OwnerDraw::LoadEndScoreArt(ScenarioClass::Instance->PlayerSideIndex); // 0x72D730; 0xA8B230 +0x34B8
	RectangleStruct const screen{0, 0, Drawing::RenderWidth, Drawing::RenderHeight}; // 0x8A00A4, 0x8A00A8
	OwnerDraw::DrawScoreFrame(DSurface::Hidden, &screen); // 0x72EAD0; 0x88730C
	DisplayClass::UpdatePrimarySurface(true, DSurface::Hidden, nullptr); // 0x4F4780
	UI::RunModalDialog(reinterpret_cast<char const *>(std::uintptr_t{0x108}), &Dialog_Procedure, false); // 0x60D380; 0x5C9B10
	OwnerDraw::DrawScoreFrame(DSurface::Hidden, &screen);
	DisplayClass::UpdatePrimarySurface(true, DSurface::Hidden, nullptr);
	OwnerDraw::UnloadEndScoreArt(); // 0x72D780
}

// Modelling: the executable keeps the eight line pointers in the words at
// 0xABF958 (unknown_ABF958, which the initializer 0x5C9700 and the
// scenario's end zero); a 64-bit pointer does not fit such a word, so the
// lines are kept here and the words stay as those writers leave them.
CampaignScoreType * MPScore::Lines[8] = {};

namespace {

// The controls of the score lines (0x82FD5C, eight rows of five ids): the
// name, then the numbers of Kills (+0x40), Lost (+0x30), Built (+0x50)
// and Score (+0x60).
int const LineControls[8][5] = {
	{0x411, 0x419, 0x6A3, 0x6A5, 0x6A6},
	{0x412, 0x41A, 0x6A4, 0x6A7, 0x6A8},
	{0x413, 0x41B, 0x6A9, 0x6AA, 0x6AB},
	{0x414, 0x41C, 0x6AC, 0x6AD, 0x6AE},
	{0x415, 0x41D, 0x6AF, 0x6B0, 0x6B1},
	{0x416, 0x41E, 0x6B2, 0x6B3, 0x6B4},
	{0x417, 0x41F, 0x6B5, 0x6B6, 0x6B7},
	{0x418, 0x420, 0x6B8, 0x6B9, 0x6BA},
};

// The two bars above the lines (0x82FDFC) and the bar of each line
// (0x82FE04).
int const TopBarControls[2] = {0x790, 0x791};
int const LineBarControls[8] = {0x78F, 0x792, 0x793, 0x794, 0x795, 0x796, 0x797, 0x798};

// The id the paint reads for the last line's score control: the table's
// entry, or for no lines at all the word before the table, the end of the
// source file's name ("cpp", 0x82FD58).
int Last_Score_Control(int count)
{
	if (count <= 0) {
		return 0x707063; // 0x82FD58, inside "D:\\ra2mdpost\\MPObserver.cpp"
	}
	return LineControls[count - 1][4];
}

// A number shown in a control: swprintf "%d" (0x81B3D0) into a 0x20
// character buffer, then the text (0x4B2) and the colour (0x498).
void Show_Value(void * dialog, int id, int value, std::intptr_t color)
{
	WideChar text[0x20];
	Format(text, u"%d", value); // 0x7CA564
	Platform::Send_Message(Platform::Get_Dialog_Item(dialog, id), 0x4B2, 0, reinterpret_cast<std::intptr_t>(text)); // 0x7E14A8, 0x7E14A4
	Platform::Send_Message(Platform::Get_Dialog_Item(dialog, id), 0x498, 0, color);
}

} // namespace

// gamemd 0x5C9850 MPScore::Show_Number(HWND, int, int) (?)
void MPScore::Show_Number(void * dialog, int id, int value)
{
	// No caller reaches it. A __fastcall (the dialog in ECX, `id` in EDX).
	WideChar text[0x20];
	Format(text, u"%d", value); // 0x7CA564, 0x81B3D0
	Platform::Send_Message(Platform::Get_Dialog_Item(dialog, id), 0x4B2, 0, reinterpret_cast<std::intptr_t>(text)); // 0x7E14A8, 0x7E14A4
}

// gamemd 0x5C9AE0 MPScore::Compare_Lines(void const *, void const *) (?)
int MPScore::Compare_Lines(void const * left, void const * right)
{
	int const a = (*static_cast<CampaignScoreType * const *>(left))->Score[0];  // +0x60
	int const b = (*static_cast<CampaignScoreType * const *>(right))->Score[0];
	if (a == b) {
		return 0;
	}
	return a <= b ? 1 : -1; // the higher score first
}

// gamemd 0x5C9AA0 MPScore::Sort_Lines() (?)
void MPScore::Sort_Lines()
{
	// No caller reaches it: the dialog's start carries the same code in
	// line.
	SessionClass & session = SessionClass::Instance;
	int const count = session.ScoreCount; // 0xA8D580
	// Without a bound, as the executable (more than eight lines run past
	// the table; Fill_Score_Table makes at most eight in a game of eight
	// players).
	for (int i = 0; i < count; ++i) {
		Lines[i] = &session.Scores[i]; // 0xA8D1FC + 0x70 each
	}
	if (count > 1) {
		CRT_qsort(Lines, static_cast<std::size_t>(count), sizeof(CampaignScoreType *),
			&Compare_Lines); // 0x7C8B48
	}
}

// gamemd 0x5C9B10 MPScore::Dialog_Procedure(HWND, unsigned, WPARAM, LPARAM) (?)
std::intptr_t MPScore::Dialog_Procedure(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	if (std::intptr_t const handled = UI::StandardWndProc(dialog, message, wParam, lParam)) { // 0x622B50
		return handled;
	}
	// The answer (window long 8), read for every message.
	int * const answer = reinterpret_cast<int *>(Platform::Get_Window_Long(dialog, 8)); // 0x7E1474
	SessionClass & session = SessionClass::Instance;
	if (message == 0xF) { // WM_PAINT: the area from the title (0x6D2) to the last line's score darkened
		LTRBStruct title;
		UI::GetDisplayRect(Platform::Get_Dialog_Item(dialog, 0x6D2), &title); // 0x775690
		// For no lines the id is the source file name's last word: no
		// such control, and the rectangle is what the stack held.
		LTRBStruct last;
		UI::GetDisplayRect(Platform::Get_Dialog_Item(dialog, Last_Score_Control(session.ScoreCount)), &last);
		RectangleStruct area{title.Left, title.Top, last.Right - title.Left, last.Bottom - title.Top};
		OwnerDraw::Inset_Rect(&area, -4, -8); // 0x72AA10
		OwnerDraw::BlendRect(&area, DSurface::Alternate, 0, 0x9F); // 0x621B80; 0x887310
		return 0;
	}
	if (message == 0x111) { // WM_COMMAND: the continue button
		if (static_cast<short>(wParam & 0xFFFF) == 0x6D1) {
			*answer = 1;
		}
		return 0;
	}
	if (message != 0x497) { // the dialog's start
		return 0;
	}
	// LIBRARY Gamma6 [Side] MultiplayerScore.WinTheme=, .LoseTheme= (Ares
	// 0.7); LIBRARY Delta1 IngameScore.WinTheme=, .LoseTheme= (Phobos 0.1).
	ThemeClass::Instance.Play((Library::Points
			? Library::Delta1::Score_Theme(Library::Gamma6::Multiplayer_Score_Theme(ThemeClass::Instance.FindIndex("SCORE")))
		: ThemeClass::Instance.FindIndex("SCORE"))); // 0xA83D10; 0x721210, 0x720BB0; 0x82FEBC
	// The line under the title: the game's number. Modelling: a buffer of
	// 0x80 characters for the executable's 0x20 (a long TXT_GAME runs on
	// into the next buffers of its stack; FIX MPScoreTimeTextBound, see
	// Format_Time, cuts it at 127).
	WideChar text[0x80];
	if (session.GameMode == static_cast<int>(GameMode::Internet)) {
		Format(text, StringTable::LoadString("TXT_GAME", nullptr, SourceFile, 0x174), WOL::WOLGameID); // 0x82FEB0; 0xB779D4
	} else {
		Format(text, StringTable::LoadString("TXT_GAME", nullptr, SourceFile, 0x176), session.unknown_2344); // 0xA8D57C
	}
	WideChar const * const title = session.GameMode == static_cast<int>(GameMode::Skirmish)
		? StringTable::LoadString("GUI:SkirmishScore", nullptr, SourceFile, 0x17A)      // 0x82FE9C
		: StringTable::LoadString("GUI:MultiplayerScore", nullptr, SourceFile, 0x17C); // 0x82FE84
	Platform::Send_Message(Platform::Get_Dialog_Item(dialog, 0x694), 0x4B2, 0, reinterpret_cast<std::intptr_t>(title));
	Platform::Send_Message(Platform::Get_Dialog_Item(dialog, 0x6D2), 0x4B2, 0, reinterpret_cast<std::intptr_t>(text));
	// The game's length: the scenario's elapsed timer read in line (the
	// ticks gathered, plus those since it started when it runs), in
	// seconds of 60 ticks, into the same buffer (Format_Time in line).
	CDTimerClass const & timer = ScenarioClass::Instance->ElapsedTimer; // 0xA8B230 +0x614
	int elapsed = timer.TimeLeft; // +0x61C
	if (timer.StartTime != -1) {
		elapsed += static_cast<int>(SystemTimer::GetTime()) - timer.StartTime; // 0x6C8C40
	}
	Format_Time(text, elapsed / 60);
	Platform::Send_Message(Platform::Get_Dialog_Item(dialog, 0x3EA), 0x4B2, 0, reinterpret_cast<std::intptr_t>(text));
	Fill_Score_Table(); // 0x5C98A0
	Sort_Lines();       // 0x5C9AA0 in line
	for (int bar = 0; bar < 2; ++bar) {
		void * const control = Platform::Get_Dialog_Item(dialog, TopBarControls[bar]);
		BSurface * const picture = LoadScreen::Bar_Picture(bar); // 0x5CA110
		if (control != nullptr && picture != nullptr) {
			OwnerDraw::SetStaticPCX(control, picture); // 0x603D30
		}
	}
	for (int line = 0; line < session.ScoreCount; ++line) {
		CampaignScoreType * const score = Lines[line];
		// The line's colour: its scheme's (ColorScheme::Array, read
		// unchecked) base colour as RGB.
		ColorScheme const * const scheme = ColorScheme::Array.Items[score->Color]; // 0xB054D4; +0x28
		HsvColor const hsv{scheme->BaseColor.R, scheme->BaseColor.G, scheme->BaseColor.B}; // +0x308
		ColorStruct rgb;
		hsv.ToRgb(&rgb); // 0x517440
		std::intptr_t const color = rgb.R | (rgb.G << 8) | (rgb.B << 16);
		void * const control = Platform::Get_Dialog_Item(dialog, LineBarControls[line]); // 0x82FE04
		BSurface * const picture = LoadScreen::Bar_Picture(line + 2);
		if (control != nullptr && picture != nullptr) {
			OwnerDraw::SetStaticPCX(control, picture);
		}
		int const * const ids = LineControls[line];
		Platform::Send_Message(Platform::Get_Dialog_Item(dialog, ids[0]), 0x4B2, 0, reinterpret_cast<std::intptr_t>(score->Name));
		Platform::Send_Message(Platform::Get_Dialog_Item(dialog, ids[0]), 0x498, 0, color);
		Show_Value(dialog, ids[1], score->Kills[0], color); // +0x40
		Show_Value(dialog, ids[2], score->Lost[0], color);  // +0x30
		Show_Value(dialog, ids[3], score->Built[0], color); // +0x50
		Show_Value(dialog, ids[4], score->Score[0], color); // +0x60
	}
	return 0;
}

// gamemd 0x5C97B0 MPScore::Format_Time(wchar_t *, int) (?)
void MPScore::Format_Time(WideChar * buffer, int seconds)
{
	if (buffer == nullptr) {
		return;
	}
	if (seconds / 3600 > 99) {
		seconds = 359999; // 0x57E3F
	}
	int const hours = seconds / 3600;
	seconds -= hours * 3600;
	int const minutes = seconds / 60;
	seconds -= minutes * 60;
	WideChar const * const format = StringTable::LoadString("TXT_TIME_FORMAT_HOURS", nullptr, SourceFile, 0xD9); // 0x734E60, 0x81B2EC
	// FIX MPScoreTimeTextBound: the executable swprintf's the string
	// table's format into the caller's buffer unbounded (a long
	// TXT_TIME_FORMAT_HOURS overruns it); this writes at most 127
	// characters (Format).
	Format(buffer, format, hours, minutes, seconds);
}

// gamemd 0x5C98A0 MPScore::Fill_Score_Table() (?)
void MPScore::Fill_Score_Table()
{
	SessionClass & session = SessionClass::Instance;
	int const houses = HouseClass::ArrayCount; // 0xA80238, read once
	session.ScoreCount = 0; // 0xA8D580
	for (int i = 0; i < houses; ++i) {
		HouseClass * const house = HouseClass::ArrayItems[i]; // 0xA8022C
		if (house == nullptr || house->Type->MultiplayPassive || house == HouseClass::Observer) { // +0x34 +0x1A6; 0xAC1198
			continue;
		}
		if constexpr (Fixes::Enabled) {
			// FIX MPScoreTableBound: the executable has no bound here and
			// writes a ninth line past the eight-line table (0xA8D1FC, on
			// into the session's fields after it); this leaves houses past
			// the eighth out.
			if (session.ScoreCount >= 8) {
				continue;
			}
		}
		int const line = session.ScoreCount++;
		CampaignScoreType & score = session.Scores[line]; // 0xA8D1FC + 0x70 each
		score.Survived = 0; // +0x2C
		// wcscpy (0x7CA489): a 20-character name's terminator lands in
		// Color, written next.
		int c = 0;
		for (; c < 20 && house->UIName[c] != 0; ++c) { // +0x1602A
			score.Name[c] = house->UIName[c];
		}
		if (c < 20) {
			score.Name[c] = 0;
		}
		score.Lost[0] = 0;
		score.Kills[0] = 0;
		score.Built[0] = 0;
		score.Score[0] = 0;
		score.Color = house->ColorSchemeIndex; // +0x16054
		if (!house->Defeated) { // +0x1F5
			++score.Survived;
			session.ScoreSurvivor = line; // 0xA8D584
		}
		int kills = 0;
		for (int k = 0; k < 20; ++k) {
			kills += house->KilledUnitsOfHouses[k]; // +0x53E4
		}
		for (int k = 0; k < 20; ++k) {
			kills += house->KilledBuildingsOfHouses[k]; // +0x5438
		}
		score.Kills[0] = kills;
		score.Lost[0] = house->TotalKilledBuildings + house->TotalKilledUnits; // +0x5488, +0x5434
		score.Built[0] = house->FactoryProducedBuildingTypes.GetTotal() + house->FactoryProducedUnitTypes.GetTotal() // 0x49FB60
			+ house->FactoryProducedInfantryTypes.GetTotal() + house->FactoryProducedAircraftTypes.GetTotal();
		if (house->PointTotal > 0) { // +0x54E8
			score.Score[0] += house->PointTotal;
		}
		if (!house->Defeated) {
			int const points = score.Score[0];
			int const half = points / 2;
			score.Score[0] = ScenarioClass::Instance->Random.RandomRanged(half, points) + half + points; // 0x65C7E0; +0x218
		}
		// The name goes to "%hs" as the executable passes it (its first
		// byte, a wide name read as narrow).
		Debug::Log("%hs: %s\n Scheme: %d\n Lost = %d\n Kills = %d\n Built = %d\n Score = %d\n", // 0x82FE40
			reinterpret_cast<char const *>(score.Name), score.Survived > 0 ? "Winner" : "Loser", // 0x81B424, 0x81B41C
			score.Color, score.Lost[0], score.Kills[0], score.Built[0], score.Score[0]);
	}
}
