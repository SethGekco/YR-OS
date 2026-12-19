#include "platform/systemcall.h"
#include "score/scoreclass.h"

#include "audio/vocclass.h"
#include "display/displayclass.h"
#include "graphics/surface.h"
#include "house/houseclass.h"
#include "library/delta1.h"
#include "library/gamma6.h"
#include "library/library.h"
#include "platform/postmessage.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "platform/wprintf.h"
#include "rules/rulesclass.h"
#include "runtime/systemtimer.h"
#include "scenario/scenarioclass.h"
#include "text/stringtable.h"
#include "theme/themeclass.h"
#include "ui/ownerdraw.h"
#include "ui/ui.h"

#include <cstdarg>
#include <cstddef>

namespace {

char const SourceFile[] = "D:\\ra2mdpost\\stlscore.cpp"; // 0x842178

WideChar const TimeFormat[] = u"%02d:%02d:%02d"; // 0x842158
WideChar const NumberFormat[] = u"%d";           // 0x81B3D0

// swprintf (0x7CA564) into a 0x40-byte stack buffer (32 characters; the
// executable gives no bound, and nothing it formats here is longer).
void Format(WideChar * out, WideChar const * format, ...)
{
	std::va_list args;
	va_start(args, format);
	Platform_Vswprintf(out, 32, format, args);
	va_end(args);
}

// The text into control `id` (GetDlgItem 0x7E14A8, then SendMessageA
// 0x7E14A4 of 0x4B2 with the text in lParam).
void Show_Text(void * dialog, int id, WideChar const * text)
{
	Platform::Send_Message(Platform::Get_Dialog_Item(dialog, id), 0x4B2, 0, reinterpret_cast<std::intptr_t>(text));
}

// A time counted in sixtieths of a second, as the start message shows it:
// three divisions by 60 (toward zero) and the remainders of the first two.
void Show_Sixtieths(void * dialog, int id, int sixtieths)
{
	int const seconds = sixtieths / 60;
	int const minutes = seconds / 60;
	int const hours = minutes / 60;
	WideChar text[32];
	Format(text, TimeFormat, hours, minutes - hours * 60, seconds - minutes * 60);
	Show_Text(dialog, id, text);
}

} // namespace

AudioController ScoreClass::Sound; // 0xB0BF28
int ScoreClass::SoundMade = 0;     // 0xB0BF64

// gamemd 0x6C8E70 ScoreClass::ScoreClass() (?)
ScoreClass::ScoreClass()
{
}

// gamemd 0x6C8E80 ScoreClass::Presentation() (?)
void ScoreClass::Presentation()
{
	OwnerDraw::LoadScoreArt(ScenarioClass::Instance->PlayerSideIndex); // 0x72D300; 0xA8B230 +0x34B8
	RectangleStruct const screen{0, 0, Drawing::RenderWidth, Drawing::RenderHeight}; // 0x8A00A4, 0x8A00A8
	OwnerDraw::DrawBackgroundFrame(DSurface::Hidden, &screen); // 0x72E9F0; 0x88730C
	DisplayClass::UpdatePrimarySurface(true, DSurface::Hidden, nullptr); // 0x4F4780
	UI::RunModalDialog(reinterpret_cast<char const *>(std::uintptr_t{0x103}), &Dialog_Procedure, false); // 0x60D380
	OwnerDraw::DrawBackgroundFrame(DSurface::Hidden, &screen);
	DisplayClass::UpdatePrimarySurface(true, DSurface::Hidden, nullptr);
	OwnerDraw::UnloadScoreArt(); // 0x72D350
}

// gamemd 0x6C8F10 ScoreClass::Show_Time(void *, int, int) (?)
// (?) no caller in the executable.
void ScoreClass::Show_Time(void * dialog, int id, int seconds)
{
	int const minutes = seconds / 60;
	int const hours = minutes / 60;
	WideChar text[32];
	Format(text, TimeFormat, hours, minutes - hours * 60, seconds - minutes * 60);
	Show_Text(dialog, id, text);
}

// gamemd 0x6C8FA0 ScoreClass::Show_Number(void *, int, int) (?)
// (?) no caller in the executable.
void ScoreClass::Show_Number(void * dialog, int id, int value)
{
	WideChar text[32];
	Format(text, NumberFormat, value);
	Show_Text(dialog, id, text);
}

// gamemd 0x6C8FF0 ScoreClass::Dialog_Procedure(void *, unsigned, unsigned, long) (?)
// Converted in wave 24a from the disassembly (there was no pseudocode);
// in the ledger since wave 25b.
std::intptr_t OPENYR_CALLBACK ScoreClass::Dialog_Procedure(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	if (std::intptr_t const handled = UI::StandardWndProc(dialog, message, wParam, lParam)) { // 0x622B50
		return handled;
	}
	int * const answer = reinterpret_cast<int *>(Platform::Get_Window_Long(dialog, 8)); // GetWindowLongA 0x7E1474; DWL_USER
	switch (message) {
	case 0x2: // WM_DESTROY
		if (SoundMade != 0) {
			Sound.End(); // 0x405FD0
			Sound.~AudioController(); // 0x405C00
			SoundMade = 0;
		}
		return 0;

	case 0x111: // WM_COMMAND
		if ((wParam & 0xFFFF) == 0x423) {
			*answer = 1;
			Sound.End();
		}
		return 0;

	case 0x497: { // the dialog's start
		new (&Sound) AudioController(); // 0x405BE0
		SoundMade = 1;
		ScenarioClass const * const scenario = ScenarioClass::Instance; // 0xA8B230
		int par = 0;
		if (scenario->Difficulty1 == 0) { // +0x60C
			par = scenario->ParTimeEasy; // +0x35A4
		} else if (scenario->Difficulty1 == 1) {
			par = scenario->ParTimeMedium; // +0x35A8
		} else if (scenario->Difficulty1 == 2) {
			par = scenario->ParTimeDifficult; // +0x35AC
		}
		Show_Sixtieths(dialog, 0x6F1, par);
		int const parSeconds = par / 60;
		// The elapsed timer's reading in line (+0x614).
		CDTimerClass const & timer = ScenarioClass::Instance->ElapsedTimer;
		int elapsed = timer.TimeLeft; // +0x61C
		if (timer.StartTime != -1) {
			elapsed += static_cast<int>(SystemTimer::GetTime()) - timer.StartTime; // 0x6C8C40 on +0x618
		}
		Show_Sixtieths(dialog, 0x6F2, elapsed);
		int const elapsedSeconds = elapsed / 60;
		bool const underPar = elapsedSeconds <= parSeconds;
		ScenarioClass const * const now = ScenarioClass::Instance;
		char const * const titleLabel = underPar ? now->UnderParTitle : now->OverParTitle;       // +0x35B0, +0x35EE
		char const * const messageLabel = underPar ? now->UnderParMessage : now->OverParMessage; // +0x35CF, +0x360D
		WideChar const * const title = StringTable::LoadString(titleLabel, nullptr, SourceFile, 0x8A); // 0x734E60
		WideChar const * const text = StringTable::LoadString(messageLabel, nullptr, SourceFile, 0x8B);
		Show_Text(dialog, 0x6F3, title);
		Show_Text(dialog, 0x6F4, text);
		int kills = 0;
		int const houses = HouseClass::ArrayCount; // 0xA80238, read once
		for (int i = 0; i < houses; ++i) {
			HouseClass const * const house = HouseClass::ArrayItems[i]; // 0xA8022C
			if (house->IsInPlayerControl) { // +0x1ED
				kills += house->KilledAircraftTypes.GetUnitCount();  // +0x2348; 0x7490A0
				kills += house->KilledInfantryTypes.GetUnitCount();  // +0x2B50
				kills += house->KilledUnitTypes.GetUnitCount();      // +0x3358
				kills += house->KilledBuildingTypes.GetUnitCount();  // +0x3B60
			}
		}
		Platform::Post_Message(Platform::Get_Dialog_Item(dialog, 0x72B), 0x4D7, 0, reinterpret_cast<std::intptr_t>(dialog)); // PostMessageA 0x7E14AC
		WideChar number[32];
		Format(number, NumberFormat, kills);
		Show_Text(dialog, 0x6F6, number);
		// LIBRARY Gamma6 [Side] CampaignScore.UnderParTheme=,
		// .OverParTheme= (Ares 0.7); LIBRARY Delta1 IngameScore.WinTheme=,
		// .LoseTheme= (Phobos 0.1).
		ThemeClass::Instance.Play((Library::Points
				? Library::Delta1::Score_Theme(Library::Gamma6::Campaign_Score_Theme(underPar, ThemeClass::Instance.FindIndex("SCORE")))
				: ThemeClass::Instance.FindIndex("SCORE"))); // 0x721210, 0x720BB0; 0x82FEBC
		return 0;
	}

	case 0x4D8:
		if (wParam == 0) {
			Platform::Send_Dialog_Item_Message(dialog, 0x72B, 0x4D5, 0, 0x1D); // SendDlgItemMessageA 0x7E1490
		}
		return 0;

	case 0x4EC:
		Sound.Stop(); // 0x405D40
		Sound.SetEvent(VocClass::PlayGlobal(RulesClass::Instance->ScoreAnimSound, 0x2000, 1.0f, nullptr), nullptr); // 0x8871E0 +0x1B0; 0x750920, 0x4060F0
		Platform::Send_Dialog_Item_Message(dialog, 0x72B, 0x4D3, 0, 0);
		return 0;

	default:
		return 0;
	}
}
