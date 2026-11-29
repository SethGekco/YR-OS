// The serial settings editor (wave 24d, dialogs): its run (the dialog
// 0xED, its loop, OK with the settings written back, cancel, OK refused by
// the port, no dialog), the controls set (the copy and its defaults, the
// port combo with the session's COM ports, a registry modem and the custom
// item, the baud combo, the call waiting combo from the session's wait
// texts, the dial buttons, "ATZ" for an empty init string list) and read
// back (each control, the custom texts after their '-', the port tried
// through a stand-in serial device, a box when it cannot be opened), and
// its procedure (0x695760, not in the ledger: no VERIFIES line), on the
// stage of tests/w23d_stage.h; the loops idle through CallBackProbe::Probe
// in the lobby. The test's answer keeps each control's items, data,
// selection, check and edit text. The four callees the procedure hands
// the custom edits and the init string buttons to are real since wave 25a
// (tests/w25a_serialsettings_test.cpp): the procedure's cases check their
// effects. Expected values by hand from the disassembly.
// VERIFIES 0x6956D0
// VERIFIES 0x695BC0
// VERIFIES 0x695FD0
// VERIFIES 0x696200
// VERIFIES 0x6964C0
// VERIFIES 0x696610
#include "w24u_b_standins.h" // the input manager and dialog scale the game always has (FIX UIFocusNoInputManager, ScaleControlZeroBase)
#include "w19l_callbackprobe.h"
#include "w20w_strings.h"
#include "w23d_stage.h"

#include "drawing/drawing.h"
#include "graphics/surface.h"
#include "lobby/registrykeys.h"
#include "platform/comm.h"
#include "platform/osversion.h"
#include "scenario/scenarioclass.h"
#include "serial/winmodemclass.h"
#include "session/sessionclass.h"
#include "ui/ownerdraw.h"
#include "ui/serialsettingsdialog.h"
#include "w24m_g1_standins.h" // a mouse and a glyphless game font (FIX MessageBoxMouseNull, ChatTextFontNull)

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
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

// A control of the stage as the test's answer keeps it.
struct Control
{
	std::vector<std::u16string> Texts;
	std::vector<std::intptr_t> Data;
	int Selected = -1;
	std::uintptr_t Check = 0;
	std::string Edit;
};

std::map<int, Control> Controls;
std::set<int> Gone;                 // the controls GetDlgItem does not find
std::vector<std::u16string> Shown;  // 0x4B2 (the message box's texts)
std::vector<void *> Focused;

int Id_Of(void * window)
{
	std::uintptr_t const value = reinterpret_cast<std::uintptr_t>(window);
	return value >= 0x10000 && value < 0x20000 ? static_cast<int>(value - 0x10000) : -1;
}

int Index(std::uintptr_t wParam)
{
	return static_cast<int>(static_cast<std::intptr_t>(wParam));
}

std::intptr_t Answer(void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	int const id = Id_Of(window);
	if (id < 0) {
		return 0;
	}
	Control & c = Controls[id];
	int const at = Index(wParam);
	bool const inside = at >= 0 && at < static_cast<int>(c.Texts.size());
	switch (message) {
	case 0x14B: // CB_RESETCONTENT
	case 0x184: // LB_RESETCONTENT
		c.Texts.clear();
		c.Data.clear();
		c.Selected = -1;
		return 0;
	case 0x4C2: // a wide item
		c.Texts.emplace_back(reinterpret_cast<char16_t const *>(lParam));
		c.Data.push_back(0);
		return static_cast<std::intptr_t>(c.Texts.size() - 1);
	case 0x4BC: // a narrow item
	case 0x4C8:
		c.Texts.push_back(Widen(reinterpret_cast<char const *>(lParam)));
		c.Data.push_back(0);
		return static_cast<std::intptr_t>(c.Texts.size() - 1);
	case 0x151: // CB_SETITEMDATA
		if (inside) {
			c.Data[static_cast<std::size_t>(at)] = lParam;
		}
		return 0;
	case 0x150: // CB_GETITEMDATA
		return inside ? c.Data[static_cast<std::size_t>(at)] : -1;
	case 0x146: // CB_GETCOUNT
	case 0x18B: // LB_GETCOUNT
		return static_cast<std::intptr_t>(c.Texts.size());
	case 0x14E: // CB_SETCURSEL
	case 0x186: // LB_SETCURSEL
		c.Selected = at;
		return 0;
	case 0x147: // CB_GETCURSEL
	case 0x188: // LB_GETCURSEL
		return c.Selected;
	case 0x4BD: // an item's narrow text
	case 0x4B7:
		if (!inside) {
			return -1;
		}
		std::strcpy(reinterpret_cast<char *>(lParam), Narrow(c.Texts[static_cast<std::size_t>(at)]).c_str());
		return static_cast<std::intptr_t>(c.Texts[static_cast<std::size_t>(at)].size());
	case 0x4B8: { // the item of a narrow text
		std::u16string const text = Widen(reinterpret_cast<char const *>(lParam));
		for (std::size_t i = 0; i < c.Texts.size(); ++i) {
			if (c.Texts[i] == text) {
				return static_cast<std::intptr_t>(i);
			}
		}
		return -1;
	}
	case 0x4C4: { // the row of a narrow text, exactly (Add_Init_String)
		std::u16string const text = Widen(reinterpret_cast<char const *>(lParam));
		for (std::size_t i = 0; i < c.Texts.size(); ++i) {
			if (c.Texts[i] == text) {
				return static_cast<std::intptr_t>(i);
			}
		}
		return -1;
	}
	case 0x144: // CB_DELETESTRING
	case 0x182: // LB_DELETESTRING
		if (inside) {
			c.Texts.erase(c.Texts.begin() + at);
			c.Data.erase(c.Data.begin() + at);
		}
		return 0;
	case 0xF1: // BM_SETCHECK
		c.Check = wParam;
		return 0;
	case 0xF0: // BM_GETCHECK
		return static_cast<std::intptr_t>(c.Check);
	case 0x4B4: // a narrow edit text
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

// The stand-in serial device: the ports opened, a handle unless failing.
class Device : public Platform::CommDevice
{
public:
	std::vector<std::string> Opened;
	bool Fail = false;

	int Open(char const * name) override
	{
		Opened.emplace_back(name);
		return Fail ? -1 : 7;
	}
};

Device Port;

void Stage(std::function<void(int)> onPump = nullptr)
{
	W23dStage::Install(std::move(onPump));
	W23dStage::Answer = Answer;
	Platform::DialogItemHandler = [](void *, int id) -> void * {
		return Gone.count(id) != 0 ? nullptr : W23dStage::Item(id);
	};
	Platform::FocusHandler = [](void * window) -> void * {
		Focused.push_back(window);
		return nullptr;
	};
	Controls.clear();
	Gone.clear();
	Shown.clear();
	Focused.clear();
	Port.Opened.clear();
	Port.Fail = false;
}

bool Sent(W23dStage::Call const & call, int id, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	return call.Kind == 'S' && call.Window == W23dStage::Item(id) && call.Message == message && call.WParam == wParam
		&& call.LParam == lParam;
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

std::vector<std::u16string> const Bauds = Texts({u"14400", u"19200", u"28800", u"38400", u"57600", u"115200"});
std::vector<std::u16string> const Ports = Texts({u"COM1", u"COM2", u"COM3", u"COM4", u"Custom"});

// The hidden surface of the message box's frame.
struct Target : BSurface
{
	Target() : BSurface(32, 20) {}
	bool Fill(unsigned) override { return true; }
	bool CopyFromWhole(Surface *, bool, bool) override { return true; }
};

// What the message box's frame reads.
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

void TestFillBauds()
{
	Stage();
	SerialSettingsDialog dialog;
	dialog.Window = &W23dStage::Windows[0];
	int const rates[] = {14400, 19200, 28800, 38400, 57600, 115200, 9600, -1};
	int const items[] = {0, 1, 2, 3, 4, 5, 3, 3};
	bool ok = true;
	for (int i = 0; i < 8; ++i) {
		dialog.Settings.Baud = rates[i];
		dialog.Fill_Bauds();
		Control const & c = Controls[0x658];
		ok = ok && c.Texts == Bauds && c.Data == Data({0, 1, 2, 3, 4, 5}) && c.Selected == items[i];
	}
	Check("bauds: the six rates, the rate's item (38,400 for any other)", ok);
	W23dStage::Log.clear();
	Gone.insert(0x658);
	dialog.Fill_Bauds();
	Check("bauds: no combo, nothing", W23dStage::Log.empty());
	W23dStage::Remove();
}

void TestFillInitStrings()
{
	Stage();
	Clear_Init_Strings();
	Add_Init_String("ATZ");
	Add_Init_String("AT&F");
	SerialSettingsDialog dialog;
	dialog.Window = &W23dStage::Windows[0];
	Control & list = Controls[0x65E];
	dialog.Settings.InitStringIndex = 1;
	dialog.Fill_Init_Strings();
	Check("init: the strings, the index's row", list.Texts == Texts({u"ATZ", u"AT&F"}) && list.Selected == 1
		&& dialog.Settings.InitStringIndex == 1);
	dialog.Settings.InitStringIndex = 2;
	dialog.Fill_Init_Strings();
	Check("init: past the end, 0", dialog.Settings.InitStringIndex == 0 && list.Selected == 0);
	W23dStage::Log.clear();
	dialog.Settings.InitStringIndex = -1;
	dialog.Fill_Init_Strings();
	Check("init: -1 kept, nothing selected", dialog.Settings.InitStringIndex == -1 && list.Selected == -1
		&& !Sent_To(0x65E, 0x186));
	dialog.Settings.InitStringIndex = -2;
	dialog.Fill_Init_Strings();
	Check("init: below -1, -1", dialog.Settings.InitStringIndex == -1 && list.Selected == -1);
	Clear_Init_Strings();
	dialog.Settings.InitStringIndex = 0;
	dialog.Fill_Init_Strings();
	Check("init: none, -1", dialog.Settings.InitStringIndex == -1 && list.Texts.empty());
	W23dStage::Log.clear();
	Gone.insert(0x65E);
	dialog.Fill_Init_Strings();
	Check("init: no list, nothing", W23dStage::Log.empty());
	W23dStage::Remove();
}

void TestFillPorts()
{
	Stage();
	SerialSettingsDialog dialog;
	dialog.Window = &W23dStage::Windows[0];
	Control & combo = Controls[0x657];
	int const ports[] = {0x3F8, 0x2F8, 0x3E8, 0x2E8};
	bool ok = true;
	for (int i = 0; i < 4; ++i) {
		dialog.Settings.Port = ports[i];
		dialog.Fill_Ports();
		ok = ok && combo.Texts == Ports && combo.Data == Data({0, 1, 2, 3, 4}) && combo.Selected == i;
	}
	Check("ports: the four ports and the custom item, the port's item", ok && dialog.ModemCount == 0);

	// Another port: the custom item replaced by "Custom 123".
	W23dStage::Log.clear();
	dialog.Settings.Port = 0x123;
	dialog.Fill_Ports();
	Check("ports: another port, the custom item replaced", combo.Texts == Texts({u"COM1", u"COM2", u"COM3", u"COM4",
		u"Custom 123"}) && combo.Data == Data({0, 1, 2, 3, 4}) && combo.Selected == 4 && Sent_To(0x657, 0x144));

	// A modem name: the item of that text, else the custom item replaced.
	dialog.Settings.Port = 0x3F8;
	std::strcpy(dialog.Settings.ModemName, "COM3");
	dialog.Fill_Ports();
	Check("ports: a modem named as an item, that item", combo.Selected == 2 && combo.Texts == Ports);
	std::strcpy(dialog.Settings.ModemName, "HAYES");
	dialog.Fill_Ports();
	Check("ports: another modem, the custom item replaced", combo.Texts.size() == 5 && combo.Texts[4] == u"Custom HAYES"
		&& combo.Data[4] == 4 && combo.Selected == 4);

	// A modem of the registry (the Windows 95 key, modem 1): its name
	// added with the data 5 before the custom item.
	bool const win9x = OSVersionClass::Instance.IsWin9x;
	OSVersionClass::Instance.IsWin9x = true;
	RegistryKeys::Clear();
	RegistryKeys::Set_String(RegistryKeys::LocalMachine, "System\\CurrentControlSet\\Services\\Class\\Modem\\0001", "Model",
		"USR 56K");
	std::strcpy(dialog.Settings.ModemName, "USR 56K");
	dialog.Fill_Ports();
	Check("ports: the registry's modem", combo.Texts == Texts({u"COM1", u"COM2", u"COM3", u"COM4", u"USR 56K", u"Custom"})
		&& combo.Data == Data({0, 1, 2, 3, 5, 4}) && dialog.ModemCount == 1
		&& std::strcmp(dialog.ModemNames[0], "USR 56K") == 0);
	Check("ports: the registry's modem selected by its name", combo.Selected == 4);
	RegistryKeys::Clear();
	OSVersionClass::Instance.IsWin9x = win9x;

	W23dStage::Log.clear();
	Gone.insert(0x657);
	dialog.Fill_Ports();
	Check("ports: no combo, nothing", W23dStage::Log.empty());
	W23dStage::Remove();
}

SerialSettingsType Plain()
{
	SerialSettingsType settings;
	settings.Port = 0;
	settings.IRQ = -1;
	settings.Baud = -1;
	settings.DialMethod = 1;
	settings.InitStringIndex = 5;
	settings.CallWaitStringIndex = 2;
	settings.Compression = 1;
	settings.ErrorCorrection = 0;
	return settings;
}

void TestSetControls()
{
	Stage();
	Clear_Init_Strings();
	SerialSettingsDialog dialog;
	dialog.Window = &W23dStage::Windows[0];
	SerialSettingsType const settings = Plain();
	dialog.Set_Controls(&settings);
	Check("set: the copy's defaults", dialog.Settings.Port == 0x2F8 && dialog.Settings.IRQ == 3
		&& dialog.Settings.Baud == 0xE100 && dialog.Settings.DialMethod == 1 && dialog.Settings.CallWaitStringIndex == 2);
	Check("set: the settings themselves kept", settings.Port == 0 && settings.IRQ == -1 && settings.Baud == -1);
	Check("set: the port combo, COM2", Controls[0x657].Texts == Ports && Controls[0x657].Selected == 1);
	Check("set: the baud combo, 57,600", Controls[0x658].Texts == Bauds && Controls[0x658].Selected == 4);
	Control const & wait = Controls[0x659];
	Check("set: the wait texts, the index's item", wait.Texts == Texts({u"*70", u"70#", u"1170", u"Custom"})
		&& wait.Data == Data({0, 1, 2, 3}) && wait.Selected == 2);
	Check("set: pulse", Controls[0x65C].Check == 0 && Controls[0x65B].Check == 1);
	SessionClass & session = SessionClass::Instance;
	Check("set: ATZ added, its index", session.InitStrings.Count == 1 && std::strcmp(session.InitStrings.Items[0], "ATZ") == 0
		&& dialog.Settings.InitStringIndex == 0 && Controls[0x65E].Texts == Texts({u"ATZ"})
		&& Controls[0x65E].Selected == 0);
	Check("set: compression on, error correction off", Controls[0x3EB].Check == 1 && Controls[0x3EA].Check == 0);
	// The order: ports, bauds, waits, tone, pulse, the list, compression,
	// error correction.
	std::vector<int> order;
	for (W23dStage::Call const & call : W23dStage::Log) {
		int const id = Id_Of(call.Window);
		if (order.empty() || order.back() != id) {
			order.push_back(id);
		}
	}
	Check("set: the controls in order", order == std::vector<int>{0x657, 0x658, 0x659, 0x65C, 0x65B, 0x65E, 0x3EB, 0x3EA});

	// Init strings there: none added, the index as the settings have it.
	Add_Init_String("AT&F");
	SerialSettingsType other = Plain();
	other.DialMethod = 0;
	other.InitStringIndex = 1;
	other.Compression = 0;
	other.ErrorCorrection = 2;
	other.Port = 0x3E8;
	other.Baud = 19200;
	dialog.Set_Controls(&other);
	Check("set: init strings there, none added", session.InitStrings.Count == 2 && dialog.Settings.InitStringIndex == 1
		&& Controls[0x65E].Selected == 1);
	Check("set: tone, COM3, 19,200", Controls[0x65C].Check == 1 && Controls[0x65B].Check == 0
		&& Controls[0x657].Selected == 2 && Controls[0x658].Selected == 1);
	Check("set: compression off, error correction on", Controls[0x3EB].Check == 0 && Controls[0x3EA].Check == 1);

	W23dStage::Log.clear();
	Gone = {0x657, 0x658, 0x659, 0x65B, 0x65C, 0x65E, 0x3EA, 0x3EB};
	dialog.Set_Controls(&settings);
	Check("set: no controls, nothing sent, the copy made", W23dStage::Log.empty() && dialog.Settings.Port == 0x2F8);
	Clear_Init_Strings();
	W23dStage::Remove();
}

// The controls of a dialog to read: COM1 selected, 28,800, the first init
// string, the second wait text, pulse, error correction on.
void Controls_To_Read()
{
	Controls[0x657].Texts = Texts({u"COM1", u"COM2", u"COM3", u"COM4", u"Custom-USR", u"Hayes"});
	Controls[0x657].Data = Data({0, 1, 2, 3, 4, 5});
	Controls[0x657].Selected = 0;
	Controls[0x658].Texts = Bauds;
	Controls[0x658].Data = Data({0, 1, 2, 3, 4, 5});
	Controls[0x658].Selected = 2;
	Controls[0x65E].Texts = Texts({u"ATZ"});
	Controls[0x65E].Data = Data({0});
	Controls[0x65E].Selected = 0;
	Controls[0x659].Texts = Texts({u"*70", u"70#", u"1170", u"Custom-*99"});
	Controls[0x659].Data = Data({0, 1, 2, 3});
	Controls[0x659].Selected = 1;
	Controls[0x65B].Check = 1;
	Controls[0x3EA].Check = 1;
	Controls[0x3EB].Check = 0;
}

void TestReadControls()
{
	Stage();
	Clear_Init_Strings();
	Add_Init_String("ATZ");
	SerialSettingsDialog dialog;
	dialog.Window = &W23dStage::Windows[0];
	dialog.Settings = Plain();
	std::strcpy(dialog.Settings.CallWaitString, "old");
	Controls_To_Read();
	SerialSettingsType & s = dialog.Settings;
	Check("read: the port opens, true", dialog.Read_Controls());
	Check("read: COM1, no modem", s.Port == 0x3F8 && s.ModemName[0] == 0);
	Check("read: 28,800", s.Baud == 28800);
	Check("read: the init string", s.InitStringIndex == 0);
	Check("read: the second wait text, no string", s.CallWaitStringIndex == 1 && s.CallWaitString[0] == 0);
	Check("read: pulse, error correction on, compression off", s.DialMethod == 1 && s.ErrorCorrection == 1
		&& s.Compression == 0);
	Check("read: COM1 tried", Port.Opened == std::vector<std::string>{"\\\\.\\COM1"});

	int const ports[] = {0x3F8, 0x2F8, 0x3E8, 0x2E8};
	bool ok = true;
	for (int i = 0; i < 4; ++i) {
		Controls[0x657].Selected = i;
		dialog.Read_Controls();
		ok = ok && s.Port == ports[i];
	}
	Check("read: the four ports", ok);

	// Custom: Port 1, the modem after the '-'; a modem: its text.
	Port.Opened.clear();
	Controls[0x657].Selected = 4;
	Check("read: custom, true", dialog.Read_Controls());
	Check("read: custom, Port 1, the modem after the '-'", s.Port == 1 && std::strcmp(s.ModemName, "USR") == 0
		&& Port.Opened == std::vector<std::string>{"\\\\.\\USR"});
	Controls[0x657].Texts[4] = u"Custom 3f8";
	dialog.Read_Controls();
	Check("read: custom without a '-', no modem", s.Port == 1 && s.ModemName[0] == 0);
	Controls[0x657].Selected = 5;
	dialog.Read_Controls();
	Check("read: a modem, its text", s.Port == 1 && std::strcmp(s.ModemName, "Hayes") == 0);
	std::u16string const longName(70, u'M');
	Controls[0x657].Texts[5] = longName;
	dialog.Read_Controls();
	Check("read: a modem's text ended at 0x3E", std::strlen(s.ModemName) == 0x3E);

	// No baud selected: the rate kept (the word before the table).
	Controls[0x658].Selected = -1;
	s.Baud = 1234;
	dialog.Read_Controls();
	Check("read: no baud selected, the rate kept", s.Baud == 1234);

	// The init string list: none selected, or no init strings.
	Controls[0x65E].Selected = -1;
	s.InitStringIndex = 3;
	dialog.Read_Controls();
	Check("read: no init string selected, -1", s.InitStringIndex == -1);
	Controls[0x65E].Selected = 0;
	Clear_Init_Strings();
	dialog.Read_Controls();
	Check("read: no init strings, -1", s.InitStringIndex == -1);

	// The custom wait text: after the '-', the item's text ended at 0xF.
	Controls[0x659].Selected = 3;
	dialog.Read_Controls();
	Check("read: the custom wait text", s.CallWaitStringIndex == 3 && std::strcmp(s.CallWaitString, "*99") == 0);
	Controls[0x659].Texts[3] = u"Custom-ABCDEFGHIJKLMNOP";
	dialog.Read_Controls();
	Check("read: the custom wait text ended at 0xF", std::strcmp(s.CallWaitString, "ABCDEFGH") == 0);
	Controls[0x65B].Check = 2;
	dialog.Read_Controls();
	Check("read: a check of 2, tone", s.DialMethod == 0);

	// No controls: only the dial method cleared; the port still tried.
	Gone = {0x657, 0x658, 0x659, 0x65B, 0x65E, 0x3EA, 0x3EB};
	SerialSettingsType const before = s;
	s.DialMethod = 1;
	Port.Opened.clear();
	Check("read: no controls, true", dialog.Read_Controls());
	Check("read: no controls, the settings kept but tone", s.DialMethod == 0 && s.Port == before.Port
		&& s.Baud == before.Baud && s.CallWaitStringIndex == before.CallWaitStringIndex
		&& std::strcmp(s.ModemName, before.ModemName) == 0 && Port.Opened.size() == 1);
	W23dStage::Remove();

	// The port cannot be opened: the box, false.
	Frame();
	SessionClass::Instance.InLobby = true;
	CallBackProbe::Probe callback([] {});
	Stage([](int) {
		if (!W23dStage::Opened.empty() && W23dStage::Opened.back().Template == 0xCE) {
			W23dStage::Press(0x5AE);
		}
	});
	Controls_To_Read();
	Port.Fail = true;
	SerialSettingsDialog failing;
	failing.Window = &W23dStage::Windows[7];
	failing.Settings = Plain();
	Check("read: the port does not open, false", !failing.Read_Controls());
	Check("read: the box", W23dStage::Opened.size() == 1 && W23dStage::Opened[0].Template == 0xCE
		&& Shown == Texts({u"No port", u"OK"}));
	Check("read: refused, the settings read", failing.Settings.Port == 0x3F8 && failing.Settings.Baud == 28800);
	W23dStage::Remove();
	SessionClass::Instance.InLobby = false;
}

void TestProcedure()
{
	Stage();
	void * const window = &W23dStage::Windows[0];
	SerialSettingsDialog dialog;
	dialog.Window = window;
	dialog.Result = -1;
	dialog.Settings = Plain();
	W23dStage::Values[0] = reinterpret_cast<std::intptr_t>(&dialog);
	auto command = [window](int id, unsigned code) {
		return SerialSettingsDialog::Dialog_Proc(window, 0x111, static_cast<std::uintptr_t>(id) | (code << 16),
			reinterpret_cast<std::intptr_t>(W23dStage::Item(id)));
	};

	Check("proc: WM_ERASEBKGND, the standard 1", SerialSettingsDialog::Dialog_Proc(window, 0x14, 0, 0) == 1);
	W23dStage::Log.clear();
	Check("proc: 0x497, 0", SerialSettingsDialog::Dialog_Proc(window, 0x497, 0, 0) == 0);
	std::vector<W23dStage::Call> sent = W23dStage::Calls('S');
	Check("proc: 0x497, the standard 0x4A9, three edits limited", sent.size() == 4 && sent[0].Message == 0x4A9
		&& Sent(sent[1], 0x65D, 0xC5, 0x28, 0) && Sent(sent[2], 0x65F, 0xC5, 0x3E, 0) && Sent(sent[3], 0x65A, 0xC5, 0xF, 0));

	// OK and cancel.
	Controls_To_Read();
	Clear_Init_Strings();
	command(1, 1);
	Check("proc: OK, code 1, nothing", dialog.Result == -1);
	Check("proc: OK, 0", command(1, 0) == 0);
	Check("proc: OK, read, Result 1", dialog.Result == 1 && dialog.Settings.Port == 0x3F8 && dialog.Settings.Baud == 28800);
	dialog.Result = -1;
	Port.Fail = true;
	Controls[0x65B].Check = 0;
	command(2, 1);
	Check("proc: cancel, code 1, nothing", dialog.Result == -1);
	command(2, 0);
	Check("proc: cancel, Result 2", dialog.Result == 2);
	Port.Fail = false;

	// The buttons.
	W23dStage::Log.clear();
	command(0x3EA, 0);
	command(0x3EB, 0);
	command(0x65B, 0);
	command(0x65C, 0);
	Check("proc: the buttons, code 0, nothing", W23dStage::Log.empty());
	command(0x3EA, 5);
	command(0x3EB, 1);
	sent = W23dStage::Calls('S');
	Check("proc: error correction, compression: checked", sent.size() == 2 && Sent(sent[0], 0x3EA, 0xF1, 1, 0)
		&& Sent(sent[1], 0x3EB, 0xF1, 1, 0));
	W23dStage::Log.clear();
	command(0x65B, 1);
	command(0x65C, 1);
	sent = W23dStage::Calls('S');
	Check("proc: pulse, then tone: each checked, the other not", sent.size() == 4 && Sent(sent[0], 0x65B, 0xF1, 1, 0)
		&& Sent(sent[1], 0x65C, 0xF1, 0, 0) && Sent(sent[2], 0x65C, 0xF1, 1, 0) && Sent(sent[3], 0x65B, 0xF1, 0, 0));

	// The port combo's custom item: its edit shown with the text after the
	// '-', trimmed, and focused; another item takes the focus away.
	Controls[0x657].Texts[4] = u"Custom -  usr ";
	Controls[0x657].Selected = 4;
	W23dStage::Log.clear();
	command(0x657, 0);
	Check("proc: the port combo, code 0, nothing", W23dStage::Log.empty());
	Check("proc: the port combo changed, 0", command(0x657, 1) == 0);
	std::vector<W23dStage::Call> const & log = W23dStage::Log;
	Check("proc: the custom port edit shown, enabled, given the name, focused", Controls[0x65F].Edit == "usr"
		&& std::find_if(log.begin(), log.end(), [](W23dStage::Call const & call) {
			   return call.Kind == 'W' && call.Window == W23dStage::Item(0x65F) && call.WParam == 5;
		   }) != log.end()
		&& std::find_if(log.begin(), log.end(), [](W23dStage::Call const & call) {
			   return call.Kind == 'E' && call.Window == W23dStage::Item(0x65F) && call.WParam == 1;
		   }) != log.end()
		&& Focused == std::vector<void *>{W23dStage::Item(0x65F)});
	Focused.clear();
	Controls[0x657].Selected = 1;
	command(0x657, 1);
	Check("proc: the port combo, another item, no focus", Focused == std::vector<void *>{nullptr});

	// The call waiting combo's custom item (data 3), its edit 0x65A; no
	// '-', an empty text.
	Focused.clear();
	Controls[0x659].Texts[3] = u"Custom-*70,";
	Controls[0x659].Selected = 3;
	command(0x659, 1);
	Check("proc: the custom wait edit given the text", Controls[0x65A].Edit == "*70,"
		&& Focused == std::vector<void *>{W23dStage::Item(0x65A)});
	Controls[0x659].Texts[3] = u"Custom";
	command(0x659, 1);
	Check("proc: the custom wait without a '-', empty", Controls[0x65A].Edit.empty());
	Focused.clear();
	Controls[0x659].Selected = 0;
	command(0x659, 1);
	Check("proc: the wait combo, another item, no focus", Focused == std::vector<void *>{nullptr});

	// The custom wait edit left: hidden, disabled, its text (15
	// characters) trimmed and upper-cased for the combo's custom item.
	Controls[0x65A].Edit = " ab,cdefghijklmnopq";
	W23dStage::Log.clear();
	command(0x65A, 0);
	Check("proc: the wait edit, code 0, nothing", W23dStage::Log.empty());
	Controls[0x659].Texts[3] = u"Custom-*99";
	Controls[0x659].Selected = 0;
	command(0x65A, 0x200);
	Check("proc: the wait edit left, the custom item given the text", Controls[0x659].Texts.size() == 4
		&& Controls[0x659].Texts[3] == u"Custom AB,CDEFGHIJKLM" && Controls[0x659].Data[3] == 3
		&& Controls[0x659].Selected == 3);
	std::vector<W23dStage::Call> const hidden = W23dStage::Calls('W');
	std::vector<W23dStage::Call> const disabled = W23dStage::Calls('E');
	Check("proc: the wait edit hidden and disabled", hidden.size() == 1 && hidden[0].Window == W23dStage::Item(0x65A)
		&& hidden[0].WParam == 0 && disabled.size() == 1 && disabled[0].WParam == 0);
	Controls[0x659].Texts[3] = u"Custom-AB";
	Controls[0x65A].Edit = "x";
	command(0x65A, 0x501);
	Check("proc: the wait edit, 0x501, the custom item given the text", Controls[0x659].Texts[3] == u"Custom X");

	// The custom port edit and the init string controls: the custom port
	// read back (the item of 2F8, then of 3E8), the init strings added and
	// the selected one removed.
	W23dStage::Log.clear();
	command(0x65F, 0);
	command(0x65D, 0);
	command(0x661, 1);
	command(0x660, 1);
	Check("proc: the edits and buttons, other codes, nothing", W23dStage::Log.empty());
	Controls[0x65F].Edit = "2f8";
	command(0x65F, 0x200);
	Check("proc: the custom port edit left, its item", Controls[0x657].Selected == 1);
	Controls[0x65F].Edit = "3e8";
	command(0x65F, 0x501);
	Check("proc: the custom port edit, 0x501, its item", Controls[0x657].Selected == 2);
	Clear_Init_Strings();
	Controls[0x65E].Texts.clear();
	Controls[0x65E].Data.clear();
	Controls[0x65D].Edit = "atz";
	command(0x65D, 0x501);
	Controls[0x65D].Edit = "at&f";
	command(0x661, 0);
	Check("proc: the init string edit and the add button, added", Controls[0x65E].Texts == Texts({u"ATZ", u"AT&F"})
		&& Controls[0x65E].Selected == 1 && SessionClass::Instance.InitStrings.Count == 2);
	char * const added = SessionClass::Instance.InitStrings.Items[1];
	command(0x660, 0);
	Check("proc: the remove button, removed", Controls[0x65E].Texts == Texts({u"ATZ"}) && Controls[0x65E].Selected == 0
		&& SessionClass::Instance.InitStrings.Count == 1 && dialog.Settings.InitStringIndex == 0);
	::operator delete(added); // taken out, not freed
	Clear_Init_Strings();

	// The init string list double-clicked: the row's text to the edit.
	Controls[0x65E].Texts = Texts({u"ATZ", u"AT&F"});
	Controls[0x65E].Selected = 1;
	Focused.clear();
	command(0x65E, 1);
	Check("proc: the list, code 1, nothing", Controls[0x65D].Edit.empty() && Focused.empty());
	command(0x65E, 2);
	Check("proc: the list double-clicked, the row's text in the edit", Controls[0x65D].Edit == "AT&F"
		&& std::strcmp(dialog.Text, "AT&F") == 0 && Focused == std::vector<void *>{W23dStage::Item(0x65D)});
	Controls[0x65D].Edit.clear();
	Controls[0x65E].Selected = -1;
	command(0x65E, 2);
	Controls[0x65E].Texts.clear();
	Controls[0x65E].Selected = 0;
	command(0x65E, 2);
	Check("proc: the list, none selected or no rows, nothing", Controls[0x65D].Edit.empty());
	Check("proc: another message, 0", SerialSettingsDialog::Dialog_Proc(window, 0x200, 0, 0) == 0);
	Check("proc: another id, 0", command(0x700, 0) == 0);
	W23dStage::Remove();
}

void TestRun()
{
	SessionClass & session = SessionClass::Instance;
	session.InLobby = true;
	int idles = 0;
	CallBackProbe::Probe callback([&idles] { ++idles; });
	Clear_Init_Strings();

	// OK on the loop's first round: the controls as set read back. The
	// lent input manager (w24u_b_standins.h) pumps twice when a dialog
	// comes to the front (UI::FocusOnWindow: rounds 0 and 1) and twice as
	// it ends.
	static std::intptr_t value = 0;
	Stage([](int round) {
		if (round == 2) {
			value = W23dStage::Values[0];
			W23dStage::Press(1);
		}
	});
	SerialSettingsType settings = Plain();
	settings.DialMethod = 0;
	settings.CallWaitStringIndex = 3;
	SerialSettingsDialog dialog;
	Check("run: OK, true", dialog.Run(&settings));
	Check("run: the dialog 0xED made", W23dStage::Opened.size() == 1 && W23dStage::Opened[0].Template == 0xED
		&& W23dStage::Opened[0].Proc == &SerialSettingsDialog::Dialog_Proc);
	Check("run: the object the dialog's value", value == reinterpret_cast<std::intptr_t>(&dialog));
	Check("run: the dialog ended, one round, Result 1", W23dStage::Destroyed.size() == 1
		&& W23dStage::Destroyed[0] == dialog.Window && W23dStage::Rounds == 5 && dialog.Result == 1);
	Check("run: written back", settings.Port == 0x2F8 && settings.IRQ == 3 && settings.Baud == 57600
		&& settings.DialMethod == 0 && settings.InitStringIndex == 0 && settings.CallWaitStringIndex == 3
		&& settings.Compression == 1 && settings.ErrorCorrection == 0);
	Check("run: COM2 tried", Port.Opened == std::vector<std::string>{"\\\\.\\COM2"});
	Check("run: the dialog stack empty again", UI::DialogCount == 0);
	W23dStage::Remove();

	// Cancel on the loop's second round: the settings kept.
	Stage([](int round) {
		if (round == 3) {
			W23dStage::Press(2);
		}
	});
	SerialSettingsType kept = Plain();
	Check("run: cancel, false", !dialog.Run(&kept));
	Check("run: cancel, Result 2, two rounds, kept", dialog.Result == 2 && W23dStage::Rounds == 6 && kept.Port == 0
		&& kept.Baud == -1 && kept.IRQ == -1);
	W23dStage::Remove();

	// OK refused (the port does not open: the box, answered on its loop's
	// first round), then cancel once the box is gone. With the lent input
	// manager: the settings' three pumps, the box's three and its two
	// ending, the cancel's one and the settings' two ending, eleven.
	Frame();
	static int boxPumps = 0;
	static bool cancelled = false;
	boxPumps = 0;
	cancelled = false;
	Stage([](int round) {
		if (round == 2) {
			W23dStage::Press(1);
		} else if (W23dStage::Opened.back().Template == 0xCE && W23dStage::Destroyed.empty()) {
			if (++boxPumps == 3) {
				W23dStage::Press(0x5AE);
			}
		} else if (!W23dStage::Destroyed.empty() && !cancelled) {
			cancelled = true;
			SerialSettingsDialog::Dialog_Proc(&W23dStage::Windows[0], 0x111, 2, 0);
		}
	});
	Port.Fail = true;
	SerialSettingsType refused = Plain();
	Check("run: refused then cancel, false", !dialog.Run(&refused));
	Check("run: refused, the box, three rounds", W23dStage::Opened.size() == 2 && W23dStage::Opened[1].Template == 0xCE
		&& W23dStage::Rounds == 11 && dialog.Result == 2 && refused.Port == 0);
	W23dStage::Remove();

	// No dialog: false, Result -1, nothing set.
	Stage();
	W23dStage::Missing.push_back(0xED);
	dialog.Result = 1;
	SerialSettingsType none = Plain();
	Check("run: no dialog, false", !dialog.Run(&none) && dialog.Result == -1 && dialog.Window == nullptr
		&& W23dStage::Log.empty() && none.Port == 0);
	W23dStage::Remove();
	Check("run: the loop idled", idles >= 3);
	Clear_Init_Strings();
	session.InLobby = false;
}

} // namespace

int main()
{
	W20wStrings::Scope strings({{"TXT_COM1", u"COM1"}, {"TXT_COM2", u"COM2"}, {"TXT_COM3", u"COM3"},
		{"TXT_COM4", u"COM4"}, {"TXT_CUSTOM", u"Custom"}, {"TXT_CWAIT_STAR70", u"*70"}, {"TXT_CWAIT_70NUM", u"70#"},
		{"TXT_CWAIT_1170", u"1170"}, {"TXT_OK", u"OK"}, {"TXT_UNABLE_TO_OPEN_PORT", u"No port"},
		{"TXT_IRQ_ALREADY_IN_USE", u"IRQ used"}});
	SessionClass & session = SessionClass::Instance;
	session.LoadWaitTexts();
	Platform::Comm = &Port;
	TestFillBauds();
	TestFillInitStrings();
	TestFillPorts();
	TestSetControls();
	TestReadControls();
	TestProcedure();
	TestRun();
	Platform::Comm = &Platform::Default_Comm();
	delete WinModemClass::Instance;
	WinModemClass::Instance = nullptr;
	for (int i = 0; i < session.WaitTexts.Count; ++i) {
		std::free(session.WaitTexts.Items[i]);
	}
	session.WaitTexts.Clear();
	if (failures != 0) {
		std::printf("%d failures\n", failures);
		return 1;
	}
	std::printf("all passed\n");
	return 0;
}
