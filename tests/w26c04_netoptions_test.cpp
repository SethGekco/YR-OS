// Wave 26 (w26c04): the network options' procedure (dialog 0xD7,
// Options_Network_Dialog_Procedure in game/optionsdialog.cpp, 0x560480).
// The dialog is staged by W23dStage (its controls Item(id), SendMessage
// logged and answered by this test: the list's count and choice, the
// edits' texts, the check box); boxes are answered from the pump by
// pressing their button (0x5AE). The card list comes from an IPX interface
// the test lends (its Winsock calls answered as in w16u_ipxinterface:
// two cards) or one the procedure makes (its WSAStartup refused). RA2MD.INI
// is written in the test's own directory (w26c04_netoptions.d). Expected
// values by hand from the disassembly.
// VERIFIES 0x560480
#include "w24m_g1_standins.h"
#include "w24u_b_standins.h"
#include "w19l_callbackprobe.h"
#include "w23d_stage.h"

#include "drawing/drawing.h"
#include "game/gameoptionsclass.h"
#include "game/globals.h"
#include "game/optionsdialog.h"
#include "graphics/surface.h"
#include "ini/cciniclass.h"
#include "platform/windowtree.h"
#include "platform/winsock.h"
#include "rules/rulesclass.h"
#include "runtime/fixes.h"
#include "session/sessionclass.h"
#include "text/stringtable.h"
#include "ui/dialogshims.h"
#include "ui/ownerdraw.h"
#include "ui/ui.h"
#include "winsock/firewallhelperclass.h"
#include "winsock/ipxinterfaceclass.h"
#include "winsock/winsockinterfaceclass.h"

#include <cstdio>
#include <cstring>
#include <fstream>
#include <map>
#include <memory>
#include <sstream>
#include <string>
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

using V = std::vector<std::string>;

std::string Narrow(WideChar const * text)
{
	std::string out;
	for (; text != nullptr && *text != 0; ++text) {
		out += static_cast<char>(*text);
	}
	return out;
}

std::string Text(char const * label, int line)
{
	return Narrow(StringTable::LoadString(label, nullptr, "D:\\ra2mdpost\\MainOpt.cpp", line));
}

int Id(void * window)
{
	std::uintptr_t const value = reinterpret_cast<std::uintptr_t>(window);
	return value >= 0x10000 && value < 0x20000 ? static_cast<int>(value - 0x10000) : -1;
}

// What the controls answer.
int Count = 0;              // the list's CB_GETCOUNT
int Choice = 0;             // its CB_GETCURSEL
std::vector<int> FindAnswers; // 0x4B8 in turn, -1 after
int Checked = 0;            // the check box's BM_GETCHECK
std::map<int, std::string> Typed; // the edits' texts (0x4B5)
V Texts;                    // "id message text" of 0x4B2, 0x4B4 and 0x4C2
std::vector<int> AskedLengths; // wParam of each 0x4B5

// The hidden surface the box's frame is drawn on.
struct Target : BSurface
{
	Target() : BSurface(32, 20) {}
	bool Fill(unsigned) override { return true; }
	bool CopyFromWhole(Surface *, bool, bool) override { return true; }
};

std::intptr_t Answer(void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	int const id = Id(window);
	switch (message) {
	case 0x146:
		return Count;
	case 0x147:
		return Choice;
	case 0x4B8: {
		if (FindAnswers.empty()) {
			return -1;
		}
		int const found = FindAnswers.front();
		FindAnswers.erase(FindAnswers.begin());
		return found;
	}
	case 0xF0:
		return Checked;
	case 0x4B5: {
		AskedLengths.push_back(static_cast<int>(wParam));
		char * const buffer = reinterpret_cast<char *>(lParam);
		std::string const text = Typed[id];
		std::size_t const room = wParam != 0 ? wParam - 1 : 0;
		std::size_t const length = text.size() < room ? text.size() : room;
		std::memcpy(buffer, text.data(), length);
		buffer[length] = 0;
		return static_cast<std::intptr_t>(length);
	}
	case 0x4B2:
	case 0x4C2:
		Texts.push_back(std::to_string(id) + " " + std::to_string(message) + " "
			+ Narrow(reinterpret_cast<WideChar const *>(lParam)));
		return 0;
	case 0x4B4:
	case 0x4BC:
		Texts.push_back(std::to_string(id) + " " + std::to_string(message) + " "
			+ std::string(reinterpret_cast<char const *>(lParam)));
		return 0;
	default:
		return 0;
	}
}

void * Dialog = nullptr;
int AnswerWord = -1;
std::size_t Pressed = 0; // the dialogs the pump has answered

void Fresh()
{
	W23dStage::Install([](int) {
		std::size_t const opened = W23dStage::Opened.size();
		if (opened > Pressed && W23dStage::Opened.back().Template == 0xCE) {
			Pressed = opened;
			W23dStage::Press(0x5AE); // the box's button
		}
	});
	W23dStage::Answer = &Answer;
	Pressed = 0;
	Count = 0;
	Choice = 0;
	FindAnswers.clear();
	Checked = 0;
	Typed.clear();
	Texts.clear();
	AskedLengths.clear();
	AnswerWord = -1;
	Dialog = UI::BeginDialog(reinterpret_cast<char const *>(static_cast<std::uintptr_t>(0xD7)),
		&Options_Network_Dialog_Procedure, 0);
	Pressed = W23dStage::Opened.size();
	Platform::Set_Window_Long(Dialog, 8, reinterpret_cast<std::intptr_t>(&AnswerWord));
	W23dStage::Log.clear();
}

std::intptr_t Send(unsigned message, std::uintptr_t wParam = 0, std::intptr_t lParam = 0)
{
	return Options_Network_Dialog_Procedure(Dialog, message, wParam, lParam);
}

// The calls logged, as "id message wParam" ('S' only; the dialog is -2).
V Sends()
{
	V out;
	for (W23dStage::Call const & call : W23dStage::Log) {
		if (call.Kind != 'S') {
			continue;
		}
		int const id = call.Window == Dialog ? -2 : Id(call.Window);
		out.push_back(std::to_string(id) + " " + std::to_string(call.Message) + " " + std::to_string(call.WParam));
	}
	return out;
}

void Print(V const & lines)
{
	for (std::string const & line : lines) {
		std::printf("  %s\n", line.c_str());
	}
}

// ---- The IPX interface's Winsock calls (two cards).

int SocketsMade = 0;
int Startups = 0;
unsigned char const CardNetwork[4] = {0x0A, 0x0B, 0x0C, 0x0D};
unsigned char const CardNode[6] = {1, 2, 3, 4, 5, 6};

void Install_Winsock()
{
	Platform::SocketHandler = [](int, int, int) { return 40 + SocketsMade++; };
	Platform::BindHandler = [](int, Platform::WinsockAddress const *, int) { return 0; };
	Platform::CloseSocketHandler = [](int) { return 0; };
	Platform::GetSockOptHandler = [](int, int level, int option, void * value, int * length) {
		if (level == 1000 && option == 0x400D) { // IPX_MAX_ADAPTER_NUM
			int const cards = 2;
			std::memcpy(value, &cards, 4);
			return 0;
		}
		if (level == 1000 && option == 0x4007) { // IPX_ADDRESS
			unsigned char * const data = static_cast<unsigned char *>(value);
			std::memcpy(data + 4, CardNetwork, 4);
			std::memcpy(data + 8, CardNode, 6);
			return 0;
		}
		std::memset(value, 0, static_cast<std::size_t>(*length));
		return 0;
	};
}

void Remove_Winsock()
{
	Platform::SocketHandler = nullptr;
	Platform::BindHandler = nullptr;
	Platform::CloseSocketHandler = nullptr;
	Platform::GetSockOptHandler = nullptr;
	Platform::StartupHandler = nullptr;
}

void TestFillMade()
{
	// No interface: an IPX one made and initialised (WSAStartup refused,
	// so no card), then deleted. The list empty: its text without items;
	// NetCard 3 past it: the first chosen.
	Fresh();
	Startups = 0;
	Platform::StartupHandler = [](unsigned short, void *) {
		++Startups;
		return 10091; // WSASYSNOTREADY
	};
	WinsockInterfaceClass::Instance = nullptr;
	GameOptionsClass & options = GameOptionsClass::Instance;
	options.NetCard = 3;
	options.Socket = -1;
	options.NetID[0] = 0;
	SessionClass & session = SessionClass::Instance;
	session.unknown_2F48 = false;
	session.unknown_301C = 0;
	NetworkCardChoice = 9;
	Check("fill, made: 0", Send(0x497) == 0);
	Check("fill, made: initialised once, gone after", Startups == 1 && WinsockInterfaceClass::Instance == nullptr);
	V const expected{"-2 1193 " + std::to_string(reinterpret_cast<std::uintptr_t>(Dialog)), // the standard procedure's 0x4A9
		"1492 326 0", "1492 1218 0", "1492 326 0", "1492 334 0", "-2 1124 0", "1489 197 5", "1491 197 11",
		"1890 241 0"};
	V const sends = Sends();
	Check("fill, made: the messages", sends == expected);
	if (sends != expected) {
		Print(sends);
	}
	Check("fill, made: the empty list's text", Texts == (V{"1492 1218 " + Text("TXT_NO_BOUND_NET_CARD", 0x37E)}));
	Check("fill, made: the choice cleared", NetworkCardChoice == -1);
	Platform::StartupHandler = nullptr;
}

void TestFillLent()
{
	// A lent interface: cards 0 and 1 found ("Got address ...") and put in
	// the list (0x4B8 answers -1 for the first: added with 0x4BC; 2 for the
	// second: not added); the lent interface kept. NetCard 1 in a list of
	// two kept; the socket, the destination, SendDelay and the port shown.
	Fresh();
	Install_Winsock();
	auto ipx = std::make_unique<IPXInterfaceClass>();
	ipx->WinsockInitialised = true;
	WinsockInterfaceClass::Instance = ipx.get();
	FindAnswers = {-1, 2};
	Count = 2;
	GameOptionsClass & options = GameOptionsClass::Instance;
	options.NetCard = 1;
	options.Socket = 0x1234;
	std::strcpy(options.NetID, "1.2.3.4");
	SessionClass & session = SessionClass::Instance;
	session.unknown_2F48 = true;
	session.unknown_301C = 5000;
	Check("fill, lent: 0", Send(0x497) == 0);
	Check("fill, lent: kept", WinsockInterfaceClass::Instance == ipx.get());
	std::string const address = "0a 0b 0c 0d : 01 02 03 04 05 06";
	V const expected{"-2 1193 " + std::to_string(reinterpret_cast<std::uintptr_t>(Dialog)), "1492 1208 0",
		"1492 1212 0", "1492 1208 0", "1492 326 0", "1492 326 0", "1492 334 1", "-2 1124 0", "1489 1204 0",
		"1489 197 5", "1491 1204 0", "1491 197 11", "1890 241 1", "1495 1204 0"};
	V const sends = Sends();
	Check("fill, lent: the messages", sends == expected);
	if (sends != expected) {
		Print(sends);
	}
	V const texts{"1492 1212 " + address, "1489 1204 4660", "1491 1204 1.2.3.4", "1495 1204 5000"};
	Check("fill, lent: the texts", Texts == texts);
	if (Texts != texts) {
		Print(Texts);
	}

	// NetCard negative: the first, without asking the count again.
	Fresh();
	options.NetCard = -1;
	options.Socket = -1;
	options.NetID[0] = 0;
	session.unknown_2F48 = false;
	session.unknown_301C = 7;
	Count = 4;
	FindAnswers = {0, 0};
	Send(0x497);
	V const negative = Sends();
	Check("fill, NetCard -1: the first", negative.size() == 10 && negative[3] == "1492 326 0"
		&& negative[4] == "1492 334 0" && negative[5] == "-2 1124 0");
	// The port control compared with -1, not null: -1 gets no text.
	Check("fill: the port shown", Texts == (V{"1495 1204 7"}));
	Fresh();
	Platform::DialogItemHandler = [](void *, int id) {
		return id == 0x5D7 ? reinterpret_cast<void *>(static_cast<std::intptr_t>(-1)) : W23dStage::Item(id);
	};
	FindAnswers = {0, 0};
	Count = 2;
	Send(0x497);
	Check("fill: the port control -1 (quirk): nothing", Texts.empty());
	if (!Texts.empty()) {
		Print(Texts);
	}
	WinsockInterfaceClass::Instance = nullptr;
	ipx->WinsockInitialised = false;
	Remove_Winsock();
}

void TestCommands()
{
	Fresh();
	Check("cancel: 0", Send(0x111, 2) == 0 && AnswerWord == 2);
	Fresh();
	Check("cancel with a notification: 0", Send(0x111, 0x30002) == 0 && AnswerWord == 2);
	Fresh();
	Choice = 6;
	NetworkCardChoice = -1;
	Check("the list's command: its choice kept", Send(0x111, 0x105D4) == 0 && NetworkCardChoice == 6
		&& AnswerWord == -1);
	Fresh();
	Check("another command: nothing", Send(0x111, 0x5D1) == 0 && AnswerWord == -1 && Sends().empty());
	Fresh();
	Check("another message: nothing", Send(0x200, 1, 2) == 0 && Sends().empty());

	// 0x4DB: the focus moved from the control in lParam.
	static void * parentAsked = nullptr;
	static int previousAsked = -1;
	static void * focused = nullptr;
	Fresh();
	Platform::ParentHandler = [](void *) { return Dialog; };
	Platform::NextDialogTabItemHandler = [](void * dialog, void *, int previous) {
		parentAsked = dialog;
		previousAsked = previous;
		return W23dStage::Item(0x5D3);
	};
	Platform::FocusHandler = [](void * window) -> void * {
		focused = window;
		return nullptr;
	};
	Check("tab: 0", Send(0x4DB, 1, reinterpret_cast<std::intptr_t>(W23dStage::Item(0x5D1))) == 0);
	Check("tab: backwards from the control", parentAsked == Dialog && previousAsked == 1
		&& focused == W23dStage::Item(0x5D3));
	Send(0x4DB, 0, reinterpret_cast<std::intptr_t>(W23dStage::Item(0x5D1)));
	Check("tab: forwards", previousAsked == 0);
	Platform::ParentHandler = nullptr;
	Platform::NextDialogTabItemHandler = nullptr;
}

std::string File_Text()
{
	std::ifstream file("RA2MD.INI");
	std::stringstream text;
	text << file.rdbuf();
	return text.str();
}

struct Entry
{
	char const * Socket;
	char const * Destination;
	char const * Port;
};

// OK pressed with these entries; whether the dialog answered.
bool Ok(Entry const & entry, int checked = 0)
{
	Typed[0x5D1] = entry.Socket;
	Typed[0x5D3] = entry.Destination;
	Typed[0x5D7] = entry.Port;
	Checked = checked;
	Check("OK: 0", Send(0x111, 1) == 0);
	return AnswerWord == 2;
}

void TestOk()
{
	GameOptionsClass & options = GameOptionsClass::Instance;
	SessionClass & session = SessionClass::Instance;

	// Taken: SendDelay newly set warns, a port where there was none warns.
	Fresh();
	std::remove("RA2MD.INI");
	Choice = 1;
	options.NetCard = 0;
	options.Socket = -1;
	std::strcpy(options.NetID, "old");
	session.unknown_2F48 = false;
	session.unknown_301C = 0;
	FirewallHelperClass::Instance.Behavior = 5;
	Check("OK: taken", Ok({"1234", "c0.A8.1.ff", "6000"}, 1));
	Check("OK: the options", options.NetCard == 1 && options.Socket == 1234 && std::strcmp(options.NetID, "c0.A8.1.ff") == 0);
	Check("OK: the session", session.unknown_2F48 && session.unknown_301C == 6000);
	Check("OK: the firewall helper reset", FirewallHelperClass::Instance.Behavior == 0);
	Check("OK: the two warnings", Texts == (V{"1456 1202 " + Text("TXT_FIREWALL_SETTINGS_WARNING1", 0x42B),
		"1454 1202 " + Text("TXT_OK", 0x42B), "1456 1202 " + Text("TXT_FIREWALL_SETTINGS_WARNING2", 0x436),
		"1454 1202 " + Text("TXT_OK", 0x436)}));
	Check("OK: the lengths asked", AskedLengths == (std::vector<int>{0x10, 0x20, 8}));
	std::string const written = File_Text();
	Check("OK: RA2MD.INI written", written.find("[MultiPlayer]") != std::string::npos
		&& written.find("SendDelay=yes") != std::string::npos
		&& written.find("PortNumberOverride=6000") != std::string::npos);

	// Again with the same: no warnings; the box unchecked clears SendDelay.
	Fresh();
	Choice = -1;
	Check("OK: again", Ok({"", "", "-5"}, 0));
	Check("OK: no socket is 0xFFFF, no destination empty", options.Socket == -1 && options.NetID[0] == 0
		&& options.NetCard == -1);
	Check("OK: a negative port taken without a warning", Texts.empty() && session.unknown_301C == -5
		&& !session.unknown_2F48);
	Check("OK: RA2MD.INI written again", File_Text().find("SendDelay=no") != std::string::npos);
	Fresh();
	Check("OK: SendDelay set again warns again", Ok({"", "", "0"}, 1) && session.unknown_2F48 && Texts.size() == 2
		&& Texts[0] == "1456 1202 " + Text("TXT_FIREWALL_SETTINGS_WARNING1", 0x42B));
	Fresh();
	Check("OK: SendDelay kept set, no warning", Ok({"", "", "0"}, 1) && session.unknown_2F48 && Texts.empty());

	// Quirk: a socket number's low word is compared.
	Fresh();
	Check("OK: 65536 has a low word of 0", Ok({"65536", "", "0"}) && options.Socket == 0);
	Fresh();
	Check("OK: 70000 has a low word of 0x1170", Ok({"70000", "", "0"}) && options.Socket == 0x1170);
	Fresh();
	Check("OK: 0x3FFF passes", Ok({"16383", "", "0"}) && options.Socket == 0x3FFF);

	// Refused: the box, nothing taken.
	struct Refusal
	{
		Entry entry;
		char const * label;
		int line;
	};
	Refusal const refusals[] = {
		{{"123456", "", "0"}, "TXT_INVALID_SOCKET", 0x3D7},
		{{"16384", "", "0"}, "TXT_INVALID_SOCKET", 0x3D7},
		{{"-1", "", "0"}, "TXT_INVALID_SOCKET", 0x3D7},
		{{"", "1.2.3", "0"}, "TXT_DESTNET_ADDR_ERROR", 0x3F9},
		{{"", "1.2.3.100", "0"}, "TXT_DESTNET_ADDR_ERROR", 0x3F9},
		{{"", "1.2.zz.4", "0"}, "TXT_DESTNET_ADDR_ERROR", 0x3F9},
		{{"", "1..2.3", "0"}, "TXT_DESTNET_ADDR_ERROR", 0x3F9},
		{{"", "", "65536"}, "TXT_PORT_NUMBER_ERROR", 0x422},
	};
	for (Refusal const & refusal : refusals) {
		Fresh();
		options.Socket = 77;
		std::strcpy(options.NetID, "kept");
		session.unknown_301C = 9;
		bool const answered = Ok(refusal.entry);
		// The port is read last: the socket and the destination are taken
		// before its refusal.
		bool const port = std::strcmp(refusal.label, "TXT_PORT_NUMBER_ERROR") == 0;
		bool const ok = !answered && options.Socket == (port ? -1 : 77)
			&& std::strcmp(options.NetID, port ? "" : "kept") == 0 && session.unknown_301C == 9
			&& Texts == (V{"1456 1202 " + Text(refusal.label, refusal.line), "1454 1202 " + Text("TXT_OK", refusal.line)});
		Check(refusal.label, ok);
		if (!ok) {
			std::printf("  with %s / %s / %s\n", refusal.entry.Socket, refusal.entry.Destination, refusal.entry.Port);
			Print(Texts);
		}
	}
	// 65535 is the last port taken.
	Fresh();
	Check("OK: port 65535", Ok({"", "", "65535"}) && session.unknown_301C == 65535);
	// The destination's fields: four, past the fifth character limit of
	// nothing; three dots and hexadecimal.
	Fresh();
	Check("OK: 0.0.0.0", Ok({"", "0.0.0.0", "0"}) && std::strcmp(options.NetID, "0.0.0.0") == 0);
	if constexpr (Fixes::Enabled) {
		// A fifth field: the executable writes it over the answer word's
		// pointer (and faults at the end); with the fix only four are kept.
		Fresh();
		Check("OK: five fields (fix)", Ok({"", "1.2.3.4.5", "0"}) && std::strcmp(options.NetID, "1.2.3.4.5") == 0);
	}
	std::remove("RA2MD.INI");
}

} // namespace

int main()
{
	mkdir("w26c04_netoptions.d", 0755);
	if (chdir("w26c04_netoptions.d") != 0) {
		std::printf("FAIL no directory\n");
		return 1;
	}
	RulesClass::Instance = new RulesClass;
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
	Target hidden;
	Surface * const savedHidden = DSurface::Hidden;
	DSurface::Hidden = &hidden;
	Game::IsActive = true;
	CallBackProbe::Probe callback{[]() {}};

	TestFillMade();
	TestFillLent();
	TestCommands();
	TestOk();

	W23dStage::Remove();
	DSurface::Hidden = savedHidden;
	if (chdir("..") != 0) {
		std::printf("FAIL no way back\n");
		return 1;
	}
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w26c04_netoptions: ok\n");
	return 0;
}
