// The serial settings editor's dial buttons (0x6966D0, called by nothing)
// and the four callees of its procedure (wave 25a): the combo item of a
// custom text replaced (Set_Custom_Item), the custom port edit read back
// (the four port numbers and COM1 to COM4 select their items, COM5 to
// COM9 and anything else become the custom item, a bad COM number shows a
// box), and the init string edit added to the list and the session
// (Add_Init_String) or the selected row taken out (Remove_Init_String). On
// the stage of tests/w23d_stage.h with the control answer of
// tests/w24d_serialsettings_test.cpp (each control's items, data,
// selection, check and edit text), plus the list's exact search (0x4C4),
// LB_DELETESTRING and LB_SETTOPINDEX. Expected values by hand from the
// disassembly. TXT_CUSTOM is "Custom" here.
// VERIFIES 0x6966D0
// VERIFIES 0x6969C0
// VERIFIES 0x6967B0
// VERIFIES 0x696AE0
// VERIFIES 0x696C40
#include "w24u_b_standins.h" // the input manager and dialog scale the game always has (FIX UIFocusNoInputManager, ScaleControlZeroBase)
#include "w19l_callbackprobe.h"
#include "w20w_strings.h"
#include "w23d_stage.h"

#include "drawing/drawing.h"
#include "graphics/surface.h"
#include "scenario/scenarioclass.h"
#include "session/sessionclass.h"
#include "ui/ownerdraw.h"
#include "ui/serialsettingsdialog.h"
#include "w24m_g1_standins.h" // a mouse and a glyphless game font (FIX MessageBoxMouseNull, ChatTextFontNull)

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
	int Top = -1;
	std::uintptr_t Check = 0;
	std::string Edit;
};

std::map<int, Control> Controls;
std::set<int> Gone;
std::vector<std::u16string> Shown;
bool RefuseRows = false;       // 0x4C8 answers -1
std::vector<char *> Refused;   // the copies a refused 0x4C8 was handed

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
	case 0x4C2:
		c.Texts.emplace_back(reinterpret_cast<char16_t const *>(lParam));
		c.Data.push_back(0);
		return static_cast<std::intptr_t>(c.Texts.size() - 1);
	case 0x4C8:
		if (RefuseRows) {
			Refused.push_back(reinterpret_cast<char *>(lParam));
			return -1;
		}
		[[fallthrough]];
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
	case 0x18B:
		return static_cast<std::intptr_t>(c.Texts.size());
	case 0x14E:
	case 0x186:
		c.Selected = at;
		return 0;
	case 0x197: // LB_SETTOPINDEX
		c.Top = at;
		return 0;
	case 0x147:
	case 0x188:
		return c.Selected;
	case 0x4BD:
	case 0x4B7:
		if (!inside) {
			return -1;
		}
		std::strcpy(reinterpret_cast<char *>(lParam), Narrow(c.Texts[static_cast<std::size_t>(at)]).c_str());
		return static_cast<std::intptr_t>(c.Texts[static_cast<std::size_t>(at)].size());
	case 0x4C4: { // the row of a narrow text, exactly, from after wParam
		std::u16string const text = Widen(reinterpret_cast<char const *>(lParam));
		for (std::size_t i = 0; i < c.Texts.size(); ++i) {
			if (c.Texts[i] == text) {
				return static_cast<std::intptr_t>(i);
			}
		}
		return -1;
	}
	case 0x144:
	case 0x182: // LB_DELETESTRING
		if (inside) {
			c.Texts.erase(c.Texts.begin() + at);
			c.Data.erase(c.Data.begin() + at);
		}
		return 0;
	case 0xF1:
		c.Check = wParam;
		return 0;
	case 0x4B4:
		c.Edit = reinterpret_cast<char const *>(lParam);
		return 0;
	case 0x4B5: {
		std::string const text = c.Edit.substr(0, wParam - 1);
		std::memcpy(reinterpret_cast<void *>(lParam), text.c_str(), text.size() + 1);
		return static_cast<std::intptr_t>(text.size());
	}
	case 0x4B2:
		Shown.emplace_back(reinterpret_cast<char16_t const *>(lParam));
		return 0;
	default:
		return 0;
	}
}

void Stage(std::function<void(int)> onPump = nullptr)
{
	W23dStage::Install(std::move(onPump));
	W23dStage::Answer = Answer;
	Platform::DialogItemHandler = [](void *, int id) -> void * {
		return Gone.count(id) != 0 ? nullptr : W23dStage::Item(id);
	};
	Controls.clear();
	Gone.clear();
	Shown.clear();
}

std::vector<std::u16string> Texts(std::initializer_list<char16_t const *> texts)
{
	std::vector<std::u16string> out;
	for (char16_t const * text : texts) {
		out.emplace_back(text);
	}
	return out;
}

std::vector<std::intptr_t> Data(std::initializer_list<std::intptr_t> data)
{
	return std::vector<std::intptr_t>(data);
}

bool Sent_To(int id, unsigned message)
{
	for (W23dStage::Call const & call : W23dStage::Log) {
		if (call.Kind == 'S' && call.Window == W23dStage::Item(id) && call.Message == message) {
			return true;
		}
	}
	return false;
}

void Clear_Init_Strings()
{
	SessionClass & session = SessionClass::Instance;
	for (int i = 0; i < session.InitStrings.Count; ++i) {
		::operator delete(session.InitStrings.Items[i]);
	}
	session.InitStrings.Clear();
}

void Add_Init_String(char const * text)
{
	char * const copy = static_cast<char *>(::operator new(std::strlen(text) + 1));
	std::strcpy(copy, text);
	SessionClass::Instance.InitStrings.AddItem(copy);
}

bool Session_Has(std::initializer_list<char const *> texts)
{
	DynamicVectorClass<char *> const & strings = SessionClass::Instance.InitStrings;
	if (strings.Count != static_cast<int>(texts.size())) {
		return false;
	}
	int i = 0;
	for (char const * text : texts) {
		if (std::strcmp(strings.Items[i++], text) != 0) {
			return false;
		}
	}
	return true;
}

struct Target : BSurface
{
	Target() : BSurface(32, 20) {}
	bool Fill(unsigned) override { return true; }
	bool CopyFromWhole(Surface *, bool, bool) override { return true; }
};

void Frame()
{
	Drawing::RenderWidth = 640;
	Drawing::RenderHeight = 480;
	static RectangleStruct none{0, 0, 0, 0};
	OwnerDraw::MainScreenRect = &none;
	OwnerDraw::SideTopRect = &none;
	OwnerDraw::ButtonBackgroundRect = &none;
	OwnerDraw::SmallButtonAnimRect = &none;
	OwnerDraw::SideBottomRect = &none;
	OwnerDraw::LowerScreenRect = &none;
	OwnerDraw::ButtonBackgroundCount = 0;
	OwnerDraw::FrameLoaded = true;
	static Target hidden;
	DSurface::Hidden = &hidden;
	Game::IsActive = true;
	static ScenarioClass scenario;
	ScenarioClass::Instance = &scenario;
}

void * Window()
{
	return &W23dStage::Windows[0];
}

void TestDialButtons()
{
	Stage();
	SerialSettingsDialog dialog;
	dialog.Window = Window();
	dialog.Settings.DialMethod = 0;
	dialog.Set_Dial_Buttons();
	std::vector<W23dStage::Call> sent = W23dStage::Calls('S');
	Check("dial: tone checked, pulse not", sent.size() == 2 && sent[0].Window == W23dStage::Item(0x65C)
		&& sent[0].Message == 0xF1 && sent[0].WParam == 1 && sent[1].Window == W23dStage::Item(0x65B)
		&& sent[1].WParam == 0);
	dialog.Settings.DialMethod = 2;
	dialog.Set_Dial_Buttons();
	Check("dial: another method, pulse", Controls[0x65C].Check == 0 && Controls[0x65B].Check == 1);
	W23dStage::Log.clear();
	Gone = {0x65C};
	dialog.Settings.DialMethod = 0;
	dialog.Set_Dial_Buttons();
	sent = W23dStage::Calls('S');
	Check("dial: no tone button, the pulse one still", sent.size() == 1 && sent[0].Window == W23dStage::Item(0x65B)
		&& sent[0].WParam == 0);
	W23dStage::Remove();
}

void Wait_Combo()
{
	Controls[0x659].Texts = Texts({u"*70", u"70#", u"1170", u"Custom-*99"});
	Controls[0x659].Data = Data({0, 1, 2, 3});
	Controls[0x659].Selected = 0;
}

void Port_Combo()
{
	Controls[0x657].Texts = Texts({u"COM1", u"COM2", u"COM3", u"COM4", u"Custom-USR", u"Hayes"});
	Controls[0x657].Data = Data({0, 1, 2, 3, 4, 5});
	Controls[0x657].Selected = 5;
}

void TestSetCustomItem()
{
	Stage();
	SerialSettingsDialog dialog;
	dialog.Window = Window();

	// The item of data 3 replaced by "Custom *88" at the end, selected.
	Wait_Combo();
	dialog.Set_Custom_Item(0x659, 3, "*88");
	Check("custom: replaced", Controls[0x659].Texts == Texts({u"*70", u"70#", u"1170", u"Custom *88"})
		&& Controls[0x659].Data == Data({0, 1, 2, 3}) && Controls[0x659].Selected == 3);

	// A middle item: deleted there, the new one last.
	Port_Combo();
	dialog.Set_Custom_Item(0x657, 4, "COM7");
	Check("custom: the port item moved last", Controls[0x657].Texts
			== Texts({u"COM1", u"COM2", u"COM3", u"COM4", u"Hayes", u"Custom COM7"})
		&& Controls[0x657].Data == Data({0, 1, 2, 3, 5, 4}) && Controls[0x657].Selected == 5);

	// The same text after the '-' (case aside): nothing.
	Wait_Combo();
	Controls[0x659].Texts[3] = u"Custom-*ab";
	W23dStage::Log.clear();
	dialog.Set_Custom_Item(0x659, 3, "*AB");
	Check("custom: the same text, nothing", Controls[0x659].Texts[3] == u"Custom-*ab" && !Sent_To(0x659, 0x144)
		&& Controls[0x659].Selected == 0);

	// The text after the '-' is not trimmed: " X" is not "X".
	Controls[0x659].Texts[3] = u"Custom - X";
	dialog.Set_Custom_Item(0x659, 3, "X");
	Check("custom: untrimmed, replaced", Controls[0x659].Texts[3] == u"Custom X" && Controls[0x659].Selected == 3);

	// No '-': nothing.
	Wait_Combo();
	Controls[0x659].Texts[3] = u"Custom";
	W23dStage::Log.clear();
	dialog.Set_Custom_Item(0x659, 3, "*88");
	Check("custom: no '-', nothing", Controls[0x659].Texts[3] == u"Custom" && !Sent_To(0x659, 0x144));

	// No combo: nothing.
	Gone = {0x659};
	W23dStage::Log.clear();
	dialog.Set_Custom_Item(0x659, 3, "*88");
	Check("custom: no combo, nothing sent", W23dStage::Calls('S').empty());
	W23dStage::Remove();
}

void TestCustomPortEdited()
{
	Stage();
	SerialSettingsDialog dialog;
	dialog.Window = Window();
	auto edited = [&dialog](char const * text) {
		Port_Combo();
		Controls[0x65F].Edit = text;
		W23dStage::Log.clear();
		dialog.Custom_Port_Edited();
	};

	edited(" 2f8 ");
	Check("port: 2F8, the item of data 1", Controls[0x657].Selected == 1 && std::strcmp(dialog.Text, "2F8") == 0);
	std::vector<W23dStage::Call> const hidden = W23dStage::Calls('W');
	std::vector<W23dStage::Call> const disabled = W23dStage::Calls('E');
	Check("port: the edit hidden and disabled", hidden.size() == 1 && hidden[0].Window == W23dStage::Item(0x65F)
		&& hidden[0].WParam == 0 && disabled.size() == 1 && disabled[0].WParam == 0);
	char const * const numbers[4] = {"3f8", "2F8", "3e8", "2E8"};
	bool ok = true;
	for (int i = 0; i < 4; ++i) {
		edited(numbers[i]);
		ok = ok && Controls[0x657].Selected == i && Controls[0x657].Texts.size() == 6;
	}
	Check("port: the four port numbers", ok);
	edited("com3");
	Check("port: COM3, the item of data 2", Controls[0x657].Selected == 2 && std::strcmp(dialog.Text, "COM3") == 0);
	edited("COM4XYZ");
	Check("port: COM4 and more, the item of data 3", Controls[0x657].Selected == 3);

	// COM5 to COM9: cut after the digit, the custom item.
	edited("com9extra");
	Check("port: COM9 and more, cut, the custom item", std::strcmp(dialog.Text, "COM9") == 0
		&& Controls[0x657].Texts.back() == u"Custom COM9" && Controls[0x657].Data.back() == 4
		&& Controls[0x657].Selected == 5);
	// Anything else: the custom item, uncut.
	edited("2a0 x");
	Check("port: another text, the custom item", Controls[0x657].Texts.back() == u"Custom 2A0 X"
		&& Controls[0x657].Selected == 5);
	// The edit's text read 0x3F long.
	edited(std::string(70, 'p').c_str());
	Check("port: the text read 0x3F long", std::strlen(dialog.Text) == 0x3F
		&& Controls[0x657].Texts.back() == u"Custom " + std::u16string(0x3F, u'P'));

	// No combo or no edit: nothing.
	Gone = {0x657};
	edited("2f8");
	Check("port: no combo, nothing", W23dStage::Log.empty());
	Gone = {0x65F};
	edited("2f8");
	Check("port: no edit, nothing", W23dStage::Log.empty());
	W23dStage::Remove();

	// A bad COM number: the box, nothing selected.
	Frame();
	SessionClass::Instance.InLobby = true;
	CallBackProbe::Probe callback([] {});
	Stage([](int) {
		if (!W23dStage::Opened.empty() && W23dStage::Opened.back().Template == 0xCE) {
			W23dStage::Press(0x5AE);
		}
	});
	SerialSettingsDialog boxed;
	boxed.Window = &W23dStage::Windows[7];
	for (char const * text : {"COM0", "COM", "COMX", "com:"}) {
		Port_Combo();
		Controls[0x65F].Edit = text;
		Shown.clear();
		std::size_t const opened = W23dStage::Opened.size();
		W23dStage::Log.clear();
		boxed.Custom_Port_Edited();
		Check("port: a bad COM number, the box", W23dStage::Opened.size() == opened + 1
			&& W23dStage::Opened.back().Template == 0xCE && Shown == Texts({u"Bad port", u"OK"}));
		Check("port: a bad COM number, nothing selected or replaced", Controls[0x657].Selected == 5
			&& Controls[0x657].Texts.size() == 6 && !Sent_To(0x657, 0x14E));
	}
	W23dStage::Remove();
	SessionClass::Instance.InLobby = false;
}

void TestAddInitString()
{
	Stage();
	Clear_Init_Strings();
	Add_Init_String("ATZ");
	SerialSettingsDialog dialog;
	dialog.Window = Window();
	dialog.Settings.InitStringIndex = 9;
	Controls[0x65E].Texts = Texts({u"ATZ"});
	Controls[0x65E].Selected = 0;

	// A new text: trimmed, upper-cased, the edit emptied, a row and an
	// init string of its own, selected.
	Controls[0x65D].Edit = "  at&f  ";
	dialog.Add_Init_String();
	Check("add: the edit emptied", Controls[0x65D].Edit.empty());
	Check("add: a row, selected, on top", Controls[0x65E].Texts == Texts({u"ATZ", u"AT&F"})
		&& Controls[0x65E].Selected == 1 && Controls[0x65E].Top == 1 && dialog.Settings.InitStringIndex == 1);
	Check("add: the session's", Session_Has({"ATZ", "AT&F"}));

	// A text the list has: its row selected, nothing added.
	Controls[0x65D].Edit = "atz";
	dialog.Add_Init_String();
	Check("add: known, its row", Controls[0x65E].Texts.size() == 2 && Controls[0x65E].Selected == 0
		&& Controls[0x65E].Top == 0 && dialog.Settings.InitStringIndex == 0 && Session_Has({"ATZ", "AT&F"}));

	// Blank: the edit emptied, nothing more.
	Controls[0x65D].Edit = "   ";
	W23dStage::Log.clear();
	dialog.Add_Init_String();
	Check("add: blank, nothing more", Controls[0x65D].Edit.empty() && !Sent_To(0x65E, 0x4C4)
		&& dialog.Settings.InitStringIndex == 0);

	// The list refuses the row: nothing more (the copy lost).
	RefuseRows = true;
	Controls[0x65D].Edit = "atx";
	dialog.Add_Init_String();
	RefuseRows = false;
	Check("add: refused, nothing more", Refused.size() == 1 && std::strcmp(Refused[0], "ATX") == 0
		&& Controls[0x65E].Selected == 0 && dialog.Settings.InitStringIndex == 0 && Session_Has({"ATZ", "AT&F"}));
	::operator delete(Refused[0]);
	Refused.clear();

	// The session's list full and not its own: the row selected, the
	// string kept out.
	DynamicVectorClass<char *> & strings = SessionClass::Instance.InitStrings;
	char * lent[2] = {strings.Items[0], strings.Items[1]};
	strings.Clear();
	strings.SetCapacity(2, lent);
	strings.Count = 2;
	Controls[0x65D].Edit = "atm0";
	dialog.Add_Init_String();
	Check("add: the session full, the row still selected", Controls[0x65E].Texts.back() == u"ATM0"
		&& Controls[0x65E].Selected == 2 && dialog.Settings.InitStringIndex == 2 && strings.Count == 2);
	// The copy: the third row's, found by its text in the stage's log.
	char * kept = nullptr;
	for (W23dStage::Call const & call : W23dStage::Log) {
		if (call.Kind == 'S' && call.Message == 0x4C8) {
			kept = reinterpret_cast<char *>(call.LParam);
		}
	}
	::operator delete(kept);
	::operator delete(lent[0]);
	::operator delete(lent[1]);
	strings.Clear();
	strings.Items = nullptr; // Clear leaves a lent block in Items
	strings.Count = 0;

	// No edit or no list: nothing.
	Gone = {0x65D};
	W23dStage::Log.clear();
	dialog.Add_Init_String();
	Check("add: no edit, nothing sent", W23dStage::Calls('S').empty());
	Gone = {0x65E};
	dialog.Add_Init_String();
	Check("add: no list, nothing sent", W23dStage::Calls('S').empty());
	W23dStage::Remove();
}

void TestRemoveInitString()
{
	Stage();
	Clear_Init_Strings();
	Add_Init_String("ATZ");
	Add_Init_String("AT&F");
	Add_Init_String("ATX");
	char * const middle = SessionClass::Instance.InitStrings.Items[1];
	SerialSettingsDialog dialog;
	dialog.Window = Window();
	Controls[0x65E].Texts = Texts({u"ATZ", u"AT&F", u"ATX"});
	Controls[0x65E].Data = Data({0, 0, 0});
	Controls[0x65E].Selected = 1;

	// The middle row: gone from the list and the session (not freed), the
	// same index selected again.
	dialog.Remove_Init_String();
	Check("remove: the row gone", Controls[0x65E].Texts == Texts({u"ATZ", u"ATX"}));
	Check("remove: the session's gone, not freed", Session_Has({"ATZ", "ATX"}) && std::strcmp(middle, "AT&F") == 0);
	Check("remove: the same index", Controls[0x65E].Selected == 1 && Controls[0x65E].Top == 1
		&& dialog.Settings.InitStringIndex == 1);
	::operator delete(middle);

	// The last row: the one before it.
	char * const last = SessionClass::Instance.InitStrings.Items[1];
	dialog.Remove_Init_String();
	Check("remove: the last row, the one before", Controls[0x65E].Texts == Texts({u"ATZ"})
		&& Controls[0x65E].Selected == 0 && dialog.Settings.InitStringIndex == 0 && Session_Has({"ATZ"}));
	::operator delete(last);
	char * const only = SessionClass::Instance.InitStrings.Items[0];

	// The only row: -1.
	dialog.Remove_Init_String();
	Check("remove: the only row, -1", Controls[0x65E].Texts.empty() && Controls[0x65E].Selected == -1
		&& Controls[0x65E].Top == -1 && dialog.Settings.InitStringIndex == -1 && Session_Has({}));
	::operator delete(only);

	// No rows, no selection, no list: nothing.
	W23dStage::Log.clear();
	dialog.Settings.InitStringIndex = 4;
	dialog.Remove_Init_String();
	Check("remove: no rows, nothing more", !Sent_To(0x65E, 0x188) && dialog.Settings.InitStringIndex == 4);
	Controls[0x65E].Texts = Texts({u"ATZ"});
	Controls[0x65E].Data = Data({0});
	Controls[0x65E].Selected = -1;
	dialog.Remove_Init_String();
	Check("remove: none selected, nothing more", !Sent_To(0x65E, 0x182) && Controls[0x65E].Texts.size() == 1);
	// A row the session does not have: the row deleted, the session kept.
	Controls[0x65E].Selected = 0;
	dialog.Remove_Init_String();
	Check("remove: a row past the session's, the session kept", Controls[0x65E].Texts.empty()
		&& Session_Has({}) && dialog.Settings.InitStringIndex == -1);
	Gone = {0x65E};
	W23dStage::Log.clear();
	dialog.Remove_Init_String();
	Check("remove: no list, nothing sent", W23dStage::Calls('S').empty());
	W23dStage::Remove();
}

} // namespace

int main()
{
	W20wStrings::Scope strings({{"TXT_CUSTOM", u"Custom"}, {"TXT_OK", u"OK"},
		{"TXT_INVALID_PORT_ADDRESS", u"Bad port"}});
	TestDialButtons();
	TestSetCustomItem();
	TestCustomPortEdited();
	TestAddInitString();
	TestRemoveInitString();
	Clear_Init_Strings();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
