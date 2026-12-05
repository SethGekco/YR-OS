// The World Domination Tour's screens (wave 24w). The faction control
// read from three tiny PCX files (each picture made, the plain map shown),
// its pictures deleted with it. Hover over the map's rectangles: the
// Allies (2) and their picture, the Soviets (3) and theirs, none (0) and
// the plain map; the dialog invalidated only when the faction changes;
// nothing once the control is done. The faction dialog's procedure
// (in the ledger since wave 26): WM_INITDIALOG keeps the control, WM_ERASEBKGND
// 1, WM_NCHITTEST hovers with lParam's words, WM_LBUTTONUP over a
// faction ends the control with 1 (not over one: nothing), the back
// button 0x686 ends it with -1. Request_WDT_Cycle on the w23d stage with
// the waiting dialog up: the WDT state of type 3 asked of WDTHost and
// WDTPort, then (event 11) type 5; event 11 again: true, the waiting
// dialog closed; the abort first: false, only type 3 asked, the dialog
// closed. Theater_Choice without WDTChoiceMD.ini: 0. WDT_Screen at 640
// wide without WDT.MIX: false, no dialog opened. Expected values by hand
// from the disassembly (/tmp/w24w_P_7af540.s, 0x7AF6C0, 0x797800,
// 0x7AFAD0, 0x7AFB90).
// VERIFIES 0x7B0490
// VERIFIES 0x7AF540
// VERIFIES 0x7AF6C0
// VERIFIES 0x797800
// VERIFIES 0x7AFAD0
// VERIFIES 0x7AFB90
#include "w24u_b_standins.h"
#include "file/rawfileclass.h"
#include "graphics/surface.h"
#include "platform/window.h"
#include "session/wol.h"
#include "ui/ui.h"
#include "w21w_fakes.h"
#include "w23d_stage.h"
#include "wol/channellist.h"
#include "wol/eventsinks.h"
#include "wol/wdtfaction.h"
#include "wol/wdtscreen.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <deque>
#include <sys/stat.h>
#include <unistd.h>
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

void Write(char const * name, void const * bytes, int count)
{
	RawFileClass file(name);
	file.Open(FileAccessMode::Write);
	file.WriteBytes(bytes, count);
	file.Close();
}

// A 3 x 2 picture of 8 bits a pixel (as tests/w14u_ownerframe_test.cpp).
void Write_Picture(char const * name)
{
	unsigned char bytes[0x80 + 6 + 1 + 768] = {};
	bytes[0] = 10;   // ZSoft
	bytes[1] = 5;    // version
	bytes[2] = 1;    // run-length
	bytes[3] = 8;    // bits a pixel
	bytes[8] = 2;    // XMax
	bytes[10] = 1;   // YMax
	bytes[0x41] = 1; // planes
	bytes[0x42] = 3; // bytes a line
	for (int i = 0; i < 6; ++i) {
		bytes[0x80 + i] = 1;
	}
	bytes[0x80 + 6] = 12;
	Write(name, bytes, sizeof(bytes));
}

std::intptr_t Quiet_Proc(void *, unsigned, std::uintptr_t, std::intptr_t)
{
	return 0;
}

int Invalidations()
{
	return static_cast<int>(W23dStage::Calls('I').size());
}

using Control = WorldDominationTour::FactionSelectDialogControl;

void TestPictures()
{
	Write_Picture("WDTFSBSm.pcx");
	Write_Picture("WDTFSAsm.pcx");
	Write_Picture("WDTFSSsm.pcx");
	auto * const control = new Control; // 0x7B0490
	Check("pictures: the three read", control->unknown_10 != nullptr && control->unknown_14 != nullptr
		&& control->unknown_18 != nullptr);
	Check("pictures: 3 x 2", control->unknown_10 != nullptr && control->unknown_10->GetWidth() == 3
		&& control->unknown_10->GetHeight() == 2);
	Check("pictures: the plain map shown, no faction", control->unknown_1C == control->unknown_10
		&& control->unknown_0C == 0);
	delete control; // 0x7B0440: the pictures deleted
}

void TestHover(void * dialog)
{
	Control control(Control::NoPictures{});
	int plain = 0;
	int allies = 0;
	int soviets = 0;
	control.unknown_10 = reinterpret_cast<Surface *>(&plain);
	control.unknown_14 = reinterpret_cast<Surface *>(&allies);
	control.unknown_18 = reinterpret_cast<Surface *>(&soviets);
	W23dStage::Log.clear();

	Point2D const allied{20, 30}; // x 16..363, y 20..135
	control.Hover(dialog, &allied);
	Check("hover: the Allies", control.unknown_0C == 2 && control.unknown_1C == control.unknown_14);
	Check("hover: invalidated", Invalidations() == 1);
	Point2D const lower{175, 216}; // x 175..244, y 216..261 (the bounds kept)
	control.Hover(dialog, &lower);
	Check("hover: the Allies' lower corner, not invalidated again", control.unknown_0C == 2 && Invalidations() == 1);
	Point2D const soviet{300, 300}; // x 252..465, y 180..381
	control.Hover(dialog, &soviet);
	Check("hover: the Soviets", control.unknown_0C == 3 && control.unknown_1C == control.unknown_18
		&& Invalidations() == 2);
	Point2D const edge{251, 300}; // outside the first Soviet rectangle, inside the second (x 212..495, y 262..421)
	control.Hover(dialog, &edge);
	Check("hover: x 251, y 300 the Soviets' second rectangle", control.unknown_0C == 3 && Invalidations() == 2);
	Point2D const sea{600, 10};
	control.Hover(dialog, &sea);
	Check("hover: none, the plain map", control.unknown_0C == 0 && control.unknown_1C == control.unknown_10
		&& Invalidations() == 3);
	control.End(dialog, 1);
	control.Hover(dialog, &allied);
	Check("hover: done, nothing", control.unknown_0C == 0 && Invalidations() == 3);
	control.unknown_10 = nullptr;
	control.unknown_14 = nullptr;
	control.unknown_18 = nullptr;
}

std::intptr_t Init(void * dialog, Control & control)
{
	// UI::BeginDialog's init block: the control's pointer at +4.
	unsigned char block[4 + sizeof(void *)] = {};
	Control * const pointer = &control;
	std::memcpy(block + 4, &pointer, sizeof pointer);
	return WorldDominationTour::Faction_Select_Proc(dialog, 0x110, 0, reinterpret_cast<std::intptr_t>(block));
}

void TestProc(void * dialog)
{
	using WorldDominationTour::Faction_Select_Proc;
	{
		Control control(Control::NoPictures{});
		Init(dialog, control);
		Check("proc: the control kept", Platform::Get_Window_Long(dialog, 8) == reinterpret_cast<std::intptr_t>(&control));
		Check("proc: WM_ERASEBKGND 1", Faction_Select_Proc(dialog, 0x14, 0, 0) == 1);
		Check("proc: WM_LBUTTONUP over no faction 0", Faction_Select_Proc(dialog, 0x202, 0, 0) == 0);
		Check("proc: not over a faction, not done", !control.IsDone());
		Check("proc: WM_NCHITTEST 0", Faction_Select_Proc(dialog, 0x84, 0, (300 << 16) | 300) == 0);
		Check("proc: WM_NCHITTEST hovers (the Soviets)", control.unknown_0C == 3);
		Check("proc: WM_LBUTTONUP 0", Faction_Select_Proc(dialog, 0x202, 0, 0) == 0);
		Check("proc: over a faction, done with 1", control.IsDone() && control.GetResult() == 1);
	}
	{
		Control control(Control::NoPictures{});
		Init(dialog, control);
		Check("proc: another command 0", Faction_Select_Proc(dialog, 0x111, 0x687, 0) == 0 && !control.IsDone());
		Check("proc: back 0", Faction_Select_Proc(dialog, 0x111, 0x686, 0) == 0);
		Check("proc: back, done with -1", control.IsDone() && control.GetResult() == -1);
	}
	Platform::Set_Window_Long(dialog, 8, 0);
}

char EventMarks[18];
std::deque<unsigned> Waits;

unsigned On_Wait(void * const *, unsigned, unsigned)
{
	if (Waits.empty()) {
		return 0;
	}
	unsigned const answer = Waits.front();
	Waits.pop_front();
	return answer;
}

void TestCycle()
{
	W21w::NetUtil netUtil;
	std::strcpy(WOL::WDTHost, "wdt.host");
	WOL::WDTPort = 4007;
	for (int i = 0; i < 18; ++i) {
		WOL::Events[i] = &EventMarks[i];
	}
	WOL::WaitEventsHandler = &On_Wait;
	WOL::ResetEventHandler = [](void *) { return true; };

	UI::BeginDialog(reinterpret_cast<char const *>(static_cast<std::uintptr_t>(0xC4)), &Quiet_Proc, 0);
	Waits.assign({11, 11});
	Check("cycle: true", WOL::Request_WDT_Cycle());
	Check("cycle: types 3 and 5 asked", netUtil.States.size() == 2 && netUtil.States[0].Host == "wdt.host"
		&& netUtil.States[0].Port == 4007 && netUtil.States[0].Request == 3 && netUtil.States[1].Request == 5);
	Check("cycle: the waiting dialog closed", UI::FindDialog(0xC4) == nullptr && WOL::AwaitedAnswers == 0);

	netUtil.States.clear();
	UI::BeginDialog(reinterpret_cast<char const *>(static_cast<std::uintptr_t>(0xC4)), &Quiet_Proc, 0);
	Waits.assign({WOL::EventAbort});
	Check("cycle: aborted, false", !WOL::Request_WDT_Cycle());
	Check("cycle: aborted, type 3 only", netUtil.States.size() == 1 && netUtil.States[0].Request == 3);
	Check("cycle: aborted, the waiting dialog closed", UI::FindDialog(0xC4) == nullptr);

	WOL::WaitEventsHandler = nullptr;
	WOL::ResetEventHandler = nullptr;
	for (void *& event : WOL::Events) {
		event = nullptr;
	}
}

void TestScreens()
{
	Check("theater: no WDTChoiceMD.ini, 0", WOL::Theater_Choice(2) == 0);
	std::size_t const opened = W23dStage::Opened.size();
	Drawing::RenderWidth = 640;
	Check("screen: no WDT.MIX, false", !WOL::WDT_Screen(false));
	Check("screen: no dialog opened", W23dStage::Opened.size() == opened);
}

} // namespace

int main()
{
	mkdir("w24w_wdtscreen.d", 0755);
	if (chdir("w24w_wdtscreen.d") != 0) {
		std::printf("FAIL no directory\n");
		return 1;
	}
	W23dStage::Install();
	void * const dialog = UI::BeginDialog(reinterpret_cast<char const *>(static_cast<std::uintptr_t>(0x125)),
		&Quiet_Proc, 0);

	TestPictures();
	TestHover(dialog);
	TestProc(dialog);
	UI::CloseDialog(dialog, 0);
	TestCycle();
	TestScreens();

	W23dStage::Remove();
	if (chdir("..") != 0) {
		std::printf("FAIL leaving the directory\n");
		++failures;
	}
	if (failures == 0) {
		std::printf("w24w_wdtscreen: ok\n");
	}
	return failures == 0 ? 0 : 1;
}
