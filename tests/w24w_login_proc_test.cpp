// The locale question's dialog procedure and its runner (wave 24w, fork
// L1): the executable's 0x796B90 and 0x796B30, outside the ledger (no
// VERIFIES line), expected values by hand from the disassembly. 0x497 fills
// the list 0x3F0 (emptied first, last locale first, 0x4CC for the two
// first, 0x4CD after, the locale as item data, none selected); OK ends
// with the chosen row's item data (0 without a row), Cancel with 0; the
// list's selection change enables OK while a row is chosen; WM_PAINT
// answers 0, WM_ERASEBKGND and WM_DRAWITEM 1. The runner shows dialog 0xFE
// and answers what it ended with.
#include "w24u_b_standins.h"
#include "w24u_paint_standins.h"
#include "runtime/wstring.h"
#include "session/wol.h"
#include "ui/dialogshims.h"
#include "ui/ownerdraw.h"
#include "ui/simpledialogcontrol.h"
#include "w20w_strings.h"
#include "w21w_fakes.h"
#include "w23d_stage.h"
#include "wol/login.h"

#include <cstdio>
#include <cstring>
#include <string>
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

struct LocaleChat : W21w::Chat
{
	long OPENYR_SYSTEM_CALL GetLocaleCount(int * count) override
	{
		*count = 3;
		return 0;
	}
};

std::string Text(std::intptr_t lParam)
{
	std::string out;
	for (auto const * text = reinterpret_cast<WideChar const *>(lParam); text != nullptr && *text != 0; ++text) {
		out += static_cast<char>(*text);
	}
	return out;
}

int Validations = 0;
int On_Validate(void *, void const * rect)
{
	Validations += rect == nullptr ? 1 : 100;
	return 1;
}

std::intptr_t Selected = -1;
std::vector<std::string> Added; // the names, read when they are sent
std::intptr_t Answer(void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	if (window == W23dStage::Item(0x3F0) && message == 0x188) {
		return Selected; // LB_GETCURSEL
	}
	if (window == W23dStage::Item(0x3F0) && message == 0x199) {
		return static_cast<std::intptr_t>(wParam) + 40; // LB_GETITEMDATA
	}
	if (window == W23dStage::Item(0x3F0) && (message == 0x4CC || message == 0x4CD)) {
		Added.push_back(Text(lParam));
		return 10 + static_cast<std::intptr_t>(Added.size());
	}
	return 0;
}

void Test_Proc()
{
	W23dStage::Install();
	W23dStage::Answer = &Answer;
	Platform::ValidateRectHandler = &On_Validate;
	void * const dialog = &W23dStage::Windows[2];
	OwnerDraw::SimpleDialogControl control;
	unsigned char block[16] = {};
	OwnerDraw::DialogControl * const pointer = &control;
	std::memcpy(block + 4, &pointer, sizeof(pointer));
	Check("proc: WM_INITDIALOG 0", WOL::Locale_Query_Proc(dialog, 0x110, 0, reinterpret_cast<std::intptr_t>(block)) == 0);
	Check("proc: the control kept", W23dStage::Values[2] == reinterpret_cast<std::intptr_t>(pointer));
	Check("proc: WM_ERASEBKGND 1", WOL::Locale_Query_Proc(dialog, 0x14, 0, 0) == 1);
	// Validated whole twice: by the owner-draw paint, then by the procedure.
	Check("proc: WM_PAINT 0, validated", WOL::Locale_Query_Proc(dialog, 0xF, 0, 0) == 0 && Validations == 2);

	LocaleChat chat;
	W23dStage::Log.clear();
	Check("proc: 0x497 0", WOL::Locale_Query_Proc(dialog, 0x497, 0, 0) == 0);
	std::vector<std::string> sent;
	for (W23dStage::Call const & call : W23dStage::Calls('S')) {
		if (call.Window != W23dStage::Item(0x3F0)) {
			continue; // UI::StandardWndProc's own
		}
		char line[96];
		std::string const value = call.Message == 0x4CC || call.Message == 0x4CD
			? std::string()
			: std::to_string(static_cast<long long>(call.LParam));
		std::snprintf(line, sizeof(line), "%X:%X:%lld:%s", static_cast<unsigned>(reinterpret_cast<std::uintptr_t>(call.Window) - 0x10000),
			call.Message, static_cast<long long>(static_cast<std::intptr_t>(call.WParam)),
			value.c_str());
		sent.emplace_back(line);
	}
	Check("proc: the list filled", sent == std::vector<std::string>{"3F0:184:0:0", "3F0:4CD:0:", "3F0:19A:11:2",
		"3F0:4CC:0:", "3F0:19A:12:1", "3F0:4CC:0:", "3F0:19A:13:0", "3F0:186:-1:0"}
		&& Added == std::vector<std::string>{"L2", "L1", "L0"});

	W23dStage::Log.clear();
	Selected = -1;
	WOL::Locale_Query_Proc(dialog, 0x111, 0x3F0 | (1u << 16), reinterpret_cast<std::intptr_t>(W23dStage::Item(0x3F0)));
	auto enables = W23dStage::Calls('E');
	Check("proc: no row, OK disabled", enables.size() == 1 && enables[0].Window == W23dStage::Item(1) && enables[0].WParam == 0);
	Selected = 2;
	WOL::Locale_Query_Proc(dialog, 0x111, 0x3F0 | (1u << 16), reinterpret_cast<std::intptr_t>(W23dStage::Item(0x3F0)));
	enables = W23dStage::Calls('E');
	Check("proc: a row, OK enabled", enables.size() == 2 && enables[1].WParam == 1);
	WOL::Locale_Query_Proc(dialog, 0x111, 0x3F0 | (2u << 16), reinterpret_cast<std::intptr_t>(W23dStage::Item(0x3F0)));
	Check("proc: another notification nothing", W23dStage::Calls('E').size() == 2 && !control.Done);

	Check("proc: OK 0", WOL::Locale_Query_Proc(dialog, 0x111, 1, 0) == 0);
	Check("proc: OK ends with the row's locale", control.Done && control.ResultValue == 42);
	control.Done = false;
	Selected = -1;
	WOL::Locale_Query_Proc(dialog, 0x111, 1, 0);
	Check("proc: OK without a row ends with 0", control.Done && control.ResultValue == 0);
	control.Done = false;
	control.ResultValue = 7;
	WOL::Locale_Query_Proc(dialog, 0x111, 2, 0);
	Check("proc: Cancel ends with 0", control.Done && control.ResultValue == 0);
	Check("proc: other messages 0", WOL::Locale_Query_Proc(dialog, 0x200, 0, 0) == 0);
	Platform::ValidateRectHandler = nullptr;
	W23dStage::Remove();
}

decltype(Platform::CreateDialogIndirectHandler) StageCreate = nullptr;

// The stage's dialog made, then WM_INITDIALOG with the init data, as
// Windows sends it.
void * Create_And_Init(void * instance, void const * dialogTemplate, void * parent, Platform::DialogProc proc,
	std::intptr_t param)
{
	void * const window = StageCreate(instance, dialogTemplate, parent, proc, param);
	proc(window, 0x110, 0, param);
	return window;
}

void Test_Runner()
{
	LocaleChat chat;
	Selected = 1;
	W23dStage::Install([](int round) {
		if (round == 1) {
			W23dStage::Press(1);
		}
	});
	W23dStage::Answer = &Answer;
	StageCreate = Platform::CreateDialogIndirectHandler;
	Platform::CreateDialogIndirectHandler = &Create_And_Init;
	int const answer = WOL::Ask_Locale();
	Platform::CreateDialogIndirectHandler = StageCreate;
	Check("runner: dialog 0xFE", !W23dStage::Opened.empty() && W23dStage::Opened[0].Template == 0xFE);
	Check("runner: the chosen locale", answer == 41);
	W23dStage::Remove();
}

} // namespace

int main()
{
	W20wStrings::Scope strings({{"WOL:Locale00", u"L0"}, {"WOL:Locale01", u"L1"}, {"WOL:Locale02", u"L2"}});
	// The paint's screen and picture, which the game always has (FIX
	// PaintNoScreen, FIX PaintNoPicture).
	W24uPaint::StandIns paint;
	Test_Proc();
	Test_Runner();
	if (failures == 0) {
		std::printf("w24w_login_proc_test: all passed\n");
	}
	return failures == 0 ? 0 : 1;
}
