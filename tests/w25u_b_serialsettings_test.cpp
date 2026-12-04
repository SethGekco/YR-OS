// The serial settings editor's three in-line pieces the executable also
// keeps alone (wave 25b, upper range, fork B; nothing calls them): the call
// waiting combo filled (0x696590), a custom edit shown (0x696740) and the
// call waiting edit read back (0x696950, a function the ledger lacks, in the
// gap after Custom_Port_Edited's jump table), and the procedure (0x695760,
// in the ledger since wave 25b; tests/w24d_serialsettings_test.cpp drives
// every case) run for its cancel and call waiting cases. On the stage of
// tests/w23d_stage.h with a control answer like
// tests/w25a_serialsettings_test.cpp's (each control's items, data,
// selection, check and edit text) plus CB_RESETCONTENT. Expected values by
// hand from the disassembly. TXT_CUSTOM is "Custom" here.
// VERIFIES 0x696590
// VERIFIES 0x696740
// VERIFIES 0x696950
// VERIFIES 0x695760
#include "w24u_b_standins.h" // the input manager and dialog scale the game always has (FIX UIFocusNoInputManager, ScaleControlZeroBase)
#include "w20w_strings.h"
#include "w23d_stage.h"

#include "platform/windowops.h"
#include "session/sessionclass.h"
#include "ui/serialsettingsdialog.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <map>
#include <set>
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

std::u16string Widen(char const * text)
{
	std::u16string out;
	for (; *text != '\0'; ++text) {
		out += static_cast<char16_t>(static_cast<unsigned char>(*text));
	}
	return out;
}

std::string Narrow(std::u16string const & text)
{
	std::string out;
	for (char16_t const unit : text) {
		out += static_cast<char>(unit);
	}
	return out;
}

struct Control
{
	std::vector<std::u16string> Texts;
	std::vector<std::intptr_t> Data;
	int Selected = -1;
	std::string Edit;
};

std::map<int, Control> Controls;
std::set<int> Gone;
void * Focused = nullptr;
int FocusCalls = 0;

int Id_Of(void * window)
{
	std::uintptr_t const value = reinterpret_cast<std::uintptr_t>(window);
	return value >= 0x10000 && value < 0x20000 ? static_cast<int>(value - 0x10000) : -1;
}

std::intptr_t Answer(void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	int const id = Id_Of(window);
	if (id < 0) {
		return 0;
	}
	Control & c = Controls[id];
	int const at = static_cast<int>(static_cast<std::intptr_t>(wParam));
	bool const inside = at >= 0 && at < static_cast<int>(c.Texts.size());
	switch (message) {
	case 0x14B: // CB_RESETCONTENT
		c.Texts.clear();
		c.Data.clear();
		c.Selected = -1;
		return 0;
	case 0x4C2:
		c.Texts.emplace_back(reinterpret_cast<char16_t const *>(lParam));
		c.Data.push_back(0);
		return static_cast<std::intptr_t>(c.Texts.size() - 1);
	case 0x4BC:
		c.Texts.push_back(Widen(reinterpret_cast<char const *>(lParam)));
		c.Data.push_back(0);
		return static_cast<std::intptr_t>(c.Texts.size() - 1);
	case 0x151:
		if (inside) {
			c.Data[static_cast<std::size_t>(at)] = lParam;
		}
		return 0;
	case 0x150:
		return inside ? c.Data[static_cast<std::size_t>(at)] : -1;
	case 0x146:
		return static_cast<std::intptr_t>(c.Texts.size());
	case 0x14E:
		c.Selected = at;
		return 0;
	case 0x147:
		return c.Selected;
	case 0x4BD:
		if (!inside) {
			return -1;
		}
		std::strcpy(reinterpret_cast<char *>(lParam), Narrow(c.Texts[static_cast<std::size_t>(at)]).c_str());
		return static_cast<std::intptr_t>(c.Texts[static_cast<std::size_t>(at)].size());
	case 0x144:
		if (inside) {
			c.Texts.erase(c.Texts.begin() + at);
			c.Data.erase(c.Data.begin() + at);
		}
		return 0;
	case 0x4B4:
		c.Edit = reinterpret_cast<char const *>(lParam);
		return 0;
	case 0x4B5: {
		std::string const text = c.Edit.substr(0, wParam - 1);
		std::memcpy(reinterpret_cast<void *>(lParam), text.c_str(), text.size() + 1);
		return static_cast<std::intptr_t>(text.size());
	}
	default:
		return 0;
	}
}

void Stage()
{
	W23dStage::Install();
	W23dStage::Answer = Answer;
	Platform::DialogItemHandler = [](void *, int id) -> void * {
		return Gone.count(id) != 0 ? nullptr : W23dStage::Item(id);
	};
	Platform::FocusHandler = [](void * window) -> void * {
		Focused = window;
		++FocusCalls;
		return nullptr;
	};
	Controls.clear();
	Gone.clear();
	Focused = nullptr;
	FocusCalls = 0;
}

void Unstage()
{
	Platform::FocusHandler = nullptr;
	W23dStage::Remove();
}

std::vector<std::u16string> Texts(std::initializer_list<char16_t const *> texts)
{
	std::vector<std::u16string> out;
	for (char16_t const * text : texts) {
		out.emplace_back(text);
	}
	return out;
}

void * Window()
{
	return &W23dStage::Windows[0];
}

void Wait_Combo()
{
	Controls[0x659].Texts = Texts({u"*70", u"70#", u"1170", u"Custom-*99"});
	Controls[0x659].Data = {0, 1, 2, 3};
	Controls[0x659].Selected = 0;
}

// The session's four wait texts, lent for a test.
struct LentWaitTexts
{
	LentWaitTexts()
		: Vector(SessionClass::Instance.WaitTexts)
		, Items(Vector.Items)
		, Count(Vector.Count)
		, Capacity(Vector.Capacity)
		, Allocated(Vector.IsAllocated)
	{
		Vector.Items = Lent;
		Vector.Count = 4;
		Vector.Capacity = 4;
		Vector.IsAllocated = false;
	}
	~LentWaitTexts()
	{
		Vector.Items = Items;
		Vector.Count = Count;
		Vector.Capacity = Capacity;
		Vector.IsAllocated = Allocated;
	}
	WideChar Texts[4][8] = {u"*70", u"70#", u"1170", u"*71"};
	WideChar * Lent[4] = {Texts[0], Texts[1], Texts[2], Texts[3]};
	DynamicVectorClass<WideChar *> & Vector;
	WideChar ** Items;
	int Count;
	int Capacity;
	bool Allocated;
};

void TestFillCallWaiting()
{
	Stage();
	LentWaitTexts waits;
	SerialSettingsDialog dialog;
	dialog.Window = Window();
	Controls[0x659].Texts = Texts({u"old"});
	Controls[0x659].Data = {9};
	dialog.Settings.CallWaitStringIndex = 2;
	dialog.Fill_Call_Waiting();
	Control const & combo = Controls[0x659];
	Check("wait: the four texts, the old one gone", combo.Texts == Texts({u"*70", u"70#", u"1170", u"*71"}));
	Check("wait: the data 0 to 3", combo.Data == std::vector<std::intptr_t>({0, 1, 2, 3}));
	Check("wait: the index's item selected", combo.Selected == 2);
	dialog.Settings.CallWaitStringIndex = 7;
	dialog.Fill_Call_Waiting();
	Check("wait: no item of the index, -1 selected", Controls[0x659].Selected == -1
		&& Controls[0x659].Texts.size() == 4);
	W23dStage::Log.clear();
	Gone = {0x659};
	dialog.Fill_Call_Waiting();
	Check("wait: no combo, nothing", W23dStage::Log.empty());
	Unstage();
}

void TestShowCustomEdit()
{
	Stage();
	SerialSettingsDialog dialog;
	dialog.Window = Window();
	std::strcpy(dialog.Text, "Custom-  usr ");
	dialog.Show_Custom_Edit(0x65F);
	std::vector<W23dStage::Call> const shown = W23dStage::Calls('W');
	std::vector<W23dStage::Call> const enabled = W23dStage::Calls('E');
	Check("edit: shown and enabled", shown.size() == 1 && shown[0].Window == W23dStage::Item(0x65F)
		&& shown[0].WParam == 5 && enabled.size() == 1 && enabled[0].WParam == 1);
	Check("edit: the text after the dash, trimmed", Controls[0x65F].Edit == "usr");
	Check("edit: the text trimmed in place", std::strcmp(dialog.Text + 7, "usr") == 0);
	Check("edit: focused", FocusCalls == 1 && Focused == W23dStage::Item(0x65F));
	std::strcpy(dialog.Text, "Hayes");
	dialog.Show_Custom_Edit(0x65A);
	Check("edit: no dash, empty", Controls[0x65A].Edit.empty() && Focused == W23dStage::Item(0x65A));
	W23dStage::Log.clear();
	FocusCalls = 0;
	Gone = {0x65F};
	dialog.Show_Custom_Edit(0x65F);
	Check("edit: no edit, nothing", W23dStage::Log.empty() && FocusCalls == 0);
	Unstage();
}

void TestCustomWaitEdited()
{
	Stage();
	SerialSettingsDialog dialog;
	dialog.Window = Window();
	auto edited = [&dialog](char const * text) {
		Wait_Combo();
		Controls[0x65A].Edit = text;
		W23dStage::Log.clear();
		dialog.Custom_Wait_Edited();
	};

	edited(" *71 ");
	std::vector<W23dStage::Call> const hidden = W23dStage::Calls('W');
	std::vector<W23dStage::Call> const disabled = W23dStage::Calls('E');
	Check("wait edit: hidden and disabled", hidden.size() == 1 && hidden[0].Window == W23dStage::Item(0x65A)
		&& hidden[0].WParam == 0 && disabled.size() == 1 && disabled[0].WParam == 0);
	Check("wait edit: trimmed", std::strcmp(dialog.Text, "*71") == 0);
	Check("wait edit: the custom item replaced", Controls[0x659].Texts.back() == u"Custom *71"
		&& Controls[0x659].Data.back() == 3 && Controls[0x659].Texts.size() == 4 && Controls[0x659].Selected == 3);
	edited("abc");
	Check("wait edit: upper-cased", std::strcmp(dialog.Text, "ABC") == 0
		&& Controls[0x659].Texts.back() == u"Custom ABC");
	// The same text as the item's: left as it is.
	edited("*99");
	Check("wait edit: the same text, nothing replaced", Controls[0x659].Texts.back() == u"Custom-*99"
		&& Controls[0x659].Selected == 0);
	// The edit's text read 0x10 long, ended at 0xF.
	edited(std::string(20, 'q').c_str());
	Check("wait edit: the text read 0xF long", std::strlen(dialog.Text) == 0xF
		&& Controls[0x659].Texts.back() == u"Custom " + std::u16string(0xF, u'Q'));
	Gone = {0x65A};
	edited("abc");
	Check("wait edit: no edit, nothing", W23dStage::Log.empty());
	Unstage();
}

void TestProcedure()
{
	Stage();
	void * const window = Window();
	SerialSettingsDialog dialog;
	dialog.Window = window;
	dialog.Result = -1;
	W23dStage::Values[0] = reinterpret_cast<std::intptr_t>(&dialog);
	auto command = [window](int id, unsigned code) {
		return SerialSettingsDialog::Dialog_Proc(window, 0x111, static_cast<std::uintptr_t>(id) | (code << 16),
			reinterpret_cast<std::intptr_t>(W23dStage::Item(id)));
	};
	// The call waiting edit left (EN_KILLFOCUS): as Custom_Wait_Edited.
	Wait_Combo();
	Controls[0x65A].Edit = " x9 ";
	Check("proc: the wait edit left, 0", command(0x65A, 0x200) == 0);
	Check("proc: the wait edit read", std::strcmp(dialog.Text, "X9") == 0
		&& Controls[0x659].Texts.back() == u"Custom X9" && Controls[0x659].Data.back() == 3);
	// Cancel.
	command(2, 1);
	Check("proc: cancel, code 1, nothing", dialog.Result == -1);
	Check("proc: cancel, 0", command(2, 0) == 0);
	Check("proc: cancel, Result 2", dialog.Result == 2);
	Unstage();
}

} // namespace

int main()
{
	W20wStrings::Scope strings({{"TXT_CUSTOM", u"Custom"}, {"TXT_OK", u"OK"}});
	TestFillCallWaiting();
	TestShowCustomEdit();
	TestCustomWaitEdited();
	TestProcedure();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
