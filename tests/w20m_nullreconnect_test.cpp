// VERIFIES 0x5F0120
// VERIFIES 0x5F03B0
//
// Wave 20b, middle range: the null-modem link brought back
// (NullModemDialogs::Reconnect, 0x5F0120) and the cable's reconnection
// dialog (Reconnect_Cable, 0x5F03B0). Expected values by hand from the
// disassembly: hellos (command 100, the player's colour at +0x18, 0xFA
// bytes) every 31 ticks of the stopwatch, an answer to the other side's
// hello acknowledged and followed by 60 ticks of service, a hello in the
// player's own colour a "not responding" box, 900 ticks without a message
// the end. The stopwatch stands (TickStopwatch::Instance.Started -1): each
// serial port read the connection's service makes moves it on one tick.
// The modem's dial and answer (0x5F0690, 0x5F0D60) are converted (wave
// 21a): the port reports the carrier when they read the line again, so a
// reconnection is back at once.
#include "w24m_g1_standins.h"
#include "w24u_b_standins.h"
#include "w19l_callbackprobe.h"

#include "drawing/drawing.h"
#include "game/globals.h"
#include "graphics/surface.h"
#include "ipx/connectionclass.h"
#include "ipx/nullmodemclass.h"
#include "ipx/nullmodemdialogs.h"
#include "messagelist/messagelistclass.h"
#include "platform/comm.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "rules/rulesclass.h"
#include "runtime/pending.h"
#include "serial/winmodemclass.h"
#include "session/sessionclass.h"
#include "text/stringtable.h"
#include "ui/dialogshims.h"
#include "ui/ownerdraw.h"
#include "ui/ui.h"
#include "ui/wwmessagebox.h"

#include <cstdio>
#include <cstring>
#include <functional>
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

using V = std::vector<std::string>;
V Log;

std::string Narrow(WideChar const * text)
{
	std::string out;
	for (; text != nullptr && *text != 0; ++text) {
		out += static_cast<char>(*text);
	}
	return out;
}

int Now()
{
	return TickStopwatch::Instance.Accumulated;
}

// A sent hello: its command, colour byte, acknowledgement and time.
struct Sent
{
	int Command;
	int Color;
	int Ack;
	int Time;
	bool Zero; // every other byte zero
};

// The connection: records what is sent, hands out what the test queued
// for a time.
struct Connection : ConnectionClass
{
	int Send_Packet(void const * buf, int buflen, int ack_req, unsigned char) override
	{
		unsigned char const * const bytes = static_cast<unsigned char const *>(buf);
		int command = 0;
		std::memcpy(&command, bytes, sizeof command);
		bool zero = buflen == 0xFA;
		for (int i = 4; zero && i < buflen; ++i) {
			zero = i == 0x18 || bytes[i] == 0;
		}
		Sends.push_back(Sent{command, bytes[0x18], ack_req, Now(), zero});
		return 1;
	}
	int Get_Packet(void * buf, int * buflen) override
	{
		if (ReplyAt < 0 || Now() < ReplyAt) {
			return 0;
		}
		ReplyAt = -1;
		std::memset(buf, 0, 0xFA);
		std::memcpy(buf, &ReplyCommand, sizeof ReplyCommand);
		static_cast<unsigned char *>(buf)[0x18] = static_cast<unsigned char>(ReplyColor);
		*buflen = 0xFA;
		return 1;
	}
	int Service() override { return 0; }

	std::vector<Sent> Sends;
	int ReplyAt = -1;
	int ReplyCommand = 100;
	int ReplyColor = 0;
};

// The serial port: each read of the service is one tick.
class Device : public Platform::CommDevice
{
public:
	bool Clear_Error(int, unsigned * errors, Platform::CommStatus * status) override
	{
		++TickStopwatch::Instance.Accumulated;
		*errors = 0;
		status->Flags = 0;
		status->InQueue = 0;
		status->OutQueue = 0;
		return true;
	}
	bool Read(int, void *, unsigned, unsigned * read, Platform::CommOverlapped *) override
	{
		*read = 0;
		return false;
	}
	unsigned Last_Error() override { return 0; }
};

// The modem's status lines: Statuses in turn, then Status.
struct Port : WinModemClass
{
	unsigned Get_Modem_Status() override
	{
		if (!Statuses.empty()) {
			unsigned const status = Statuses.front();
			Statuses.erase(Statuses.begin());
			return status;
		}
		return Status;
	}
	int Send_Command_To_Modem(char const *, char, char *, int, int, int, int) override { return 0; }
	unsigned Status = 0;
	std::vector<unsigned> Statuses;
};

// The hidden surface the box's frame is drawn on.
struct Target : BSurface
{
	Target() : BSurface(32, 20) {}
	bool Fill(unsigned) override { return true; }
	bool CopyFromWhole(Surface *, bool, bool) override { return true; }
};

char dialogTemplate = 0;
char statusWindow = 0;
char boxWindow = 0;
char gameWindow = 0;
unsigned lastTemplate = 0;
bool noDialog = false;
std::intptr_t statusValue = 0;
std::intptr_t boxValue = 0;
std::function<void()> OnCallback;
std::vector<std::string> Texts; // "control text" sent with 0x4B2

void * Item(void * dialog, int id)
{
	return reinterpret_cast<void *>(static_cast<std::uintptr_t>(0x10000u + static_cast<unsigned>(id)
		+ (dialog == &boxWindow ? 0x100000u : 0u)));
}

void Install()
{
	Platform::FindResourceHandler = [](void *, char const * name, char const *) -> void * {
		lastTemplate = static_cast<unsigned>(reinterpret_cast<std::uintptr_t>(name) & 0xFFFF);
		return &dialogTemplate;
	};
	Platform::LoadResourceHandler = [](void *, void * resource) -> void * { return resource; };
	Platform::LockResourceHandler = [](void * loaded) -> void * { return loaded; };
	Platform::CreateDialogIndirectHandler = [](void *, void const *, void *, Platform::DialogProc,
		std::intptr_t) -> void * {
		if (noDialog) {
			return nullptr;
		}
		Log.push_back("dialog " + std::to_string(lastTemplate));
		return lastTemplate == 0xF0 ? static_cast<void *>(&statusWindow) : static_cast<void *>(&boxWindow);
	};
	Platform::SetWindowLongHandler = [](void * window, int index, std::intptr_t value) -> std::intptr_t {
		if (index == 8) {
			(window == &boxWindow ? boxValue : statusValue) = value;
		}
		return 0;
	};
	Platform::WindowLongHandler = [](void * window, int index) -> std::intptr_t {
		return index != 8 ? 0 : window == &boxWindow ? boxValue : statusValue;
	};
	Platform::DialogItemHandler = [](void * dialog, int id) { return Item(dialog, id); };
	Platform::SendMessageHandler = [](void * window, unsigned message, std::uintptr_t, std::intptr_t lParam)
		-> std::intptr_t {
		if (message == 0x4B2) {
			unsigned const id = static_cast<unsigned>(reinterpret_cast<std::uintptr_t>(window)) & 0xFFFF;
			Texts.push_back(std::to_string(id) + " " + Narrow(reinterpret_cast<WideChar const *>(lParam)));
		}
		return 0;
	};
	Platform::ShowWindowHandler = [](void *, int) { return 0; };
	Platform::ForegroundWindowHandler = [](void *) { return 1; };
	Platform::DestroyWindowHandler = [](void * gone) {
		Log.push_back(gone == &statusWindow ? "end status" : gone == &boxWindow ? "end box" : "end?");
		return 1;
	};
	Platform::FocusHandler = [](void *) -> void * { return nullptr; };
	Platform::EnableWindowHandler = [](void *, int) { return 0; };
	Platform::ClientRectHandler = [](void *, LTRBStruct *) { return 0; };
	Platform::SystemMetricsHandler = [](int index) { return index == 0x10 ? 640 : 480; };
}

void Reset()
{
	for (UI::DialogStackEntry & entry : UI::DialogStack) {
		entry = UI::DialogStackEntry{};
	}
	UI::DialogCount = 0;
	UI::TopDialog = nullptr;
	UI::TopDialogValue = 0;
	UI::ModelessDialogs.Clear();
	Log.clear();
	Texts.clear();
	noDialog = false;
	statusValue = 0;
	boxValue = 0;
	OnCallback = nullptr;
	SessionClass & session = SessionClass::Instance;
	session.GameMode = 0;
	session.InLobby = false;
	session.Suspended = 0;
	session.PlayerColor = 5;
	TickStopwatch::Instance.Started = -1;
	TickStopwatch::Instance.Accumulated = 1000;
}

Connection * connection = nullptr;

void Fresh()
{
	Reset();
	connection->Sends.clear();
	connection->ReplyAt = -1;
	connection->ReplyCommand = 100;
	connection->ReplyColor = 3;
}

std::string Text(char const * label, int line)
{
	return Narrow(StringTable::LoadString(label, nullptr, "D:\\ra2mdpost\\NullDlg.CPP", line));
}

void TestNoDialog()
{
	Fresh();
	noDialog = true;
	NullModemDialogs::Cancelled = true;
	Check("no dialog: false", !NullModemDialogs::Reconnect_Cable());
	Check("no dialog: the flag cleared, nothing sent", !NullModemDialogs::Cancelled && connection->Sends.empty());
}

void TestBack()
{
	Fresh();
	connection->ReplyAt = 1040;
	Check("back: true", NullModemDialogs::Reconnect_Cable());
	Check("back: the status dialog's texts", Texts == (V{"1456 " + Text("TXT_NULL_CONNERR_CHECK_CABLES", 0x1959),
		"1472 " + Text("TXT_CANCEL", 0x1959)}));
	Check("back: made and ended", Log == (V{"dialog 240", "end status"}));
	// A hello at 1031 (31 ticks after the start), the answer at 1040, then
	// 60 ticks of service.
	bool const sends = connection->Sends.size() == 2 && connection->Sends[0].Command == 100
		&& connection->Sends[0].Color == 5 && connection->Sends[0].Ack == 0 && connection->Sends[0].Time == 1031
		&& connection->Sends[0].Zero && connection->Sends[1].Command == 100 && connection->Sends[1].Color == 5
		&& connection->Sends[1].Ack == 1 && connection->Sends[1].Time == 1040 && connection->Sends[1].Zero;
	Check("back: the hello and the answer", sends);
	Check("back: 60 ticks served after", Now() == 1100);
	if (!sends) {
		for (Sent const & s : connection->Sends) {
			std::printf("  sent %d %d ack %d at %d\n", s.Command, s.Color, s.Ack, s.Time);
		}
	}
}

void TestOtherMessage()
{
	// A message that is not a hello counts as heard, nothing more; the
	// hello comes later.
	Fresh();
	connection->ReplyAt = 1500;
	connection->ReplyCommand = 7;
	int heardAgain = 0;
	OnCallback = [&heardAgain]() {
		if (connection->ReplyAt < 0 && heardAgain == 0) {
			heardAgain = Now();
			connection->ReplyAt = 2300; // past 900 ticks after the start: heard at 1500 keeps it alive
			connection->ReplyCommand = 100;
		}
	};
	Check("other message: true at last", NullModemDialogs::Reconnect_Cable());
	Check("other message: kept alive", heardAgain == 1500 && Now() == 2360);
}

void TestTimeout()
{
	Fresh();
	Check("timeout: false", !NullModemDialogs::Reconnect_Cable());
	// Hellos at 1031, 1062, ... 1899 (29); the end at 1901.
	bool every = connection->Sends.size() == 29;
	for (std::size_t i = 0; every && i < connection->Sends.size(); ++i) {
		every = connection->Sends[i].Time == 1031 + 31 * static_cast<int>(i) && connection->Sends[i].Ack == 0;
	}
	Check("timeout: a hello every 31 ticks", every);
	if (!every) {
		std::printf("  %zu sends, first %d last %d\n", connection->Sends.size(),
			connection->Sends.empty() ? -1 : connection->Sends.front().Time,
			connection->Sends.empty() ? -1 : connection->Sends.back().Time);
	}
	Check("timeout: after 900 ticks", Now() == 1901 && Log.back() == "end status");
}

void TestCancel()
{
	Fresh();
	OnCallback = []() {
		if (Now() >= 1010) {
			NullModemDialogs::Cancelled = true;
		}
	};
	Check("cancel: false", !NullModemDialogs::Reconnect_Cable());
	Check("cancel: at once, nothing sent", Now() == 1010 && connection->Sends.empty() && Log.back() == "end status");
}

void TestOwnHello()
{
	Fresh();
	connection->ReplyAt = 1005;
	connection->ReplyColor = 5;
	OnCallback = []() {
		if (boxValue != 0) {
			WWMessageBox::DialogProc(&boxWindow, 0x111, 0x5AE, 0); // the box's button
		}
	};
	Check("own hello: false", !NullModemDialogs::Reconnect_Cable());
	Check("own hello: the box over the status dialog", Log == (V{"dialog 240", "dialog 206", "end box", "end status"}));
	Check("own hello: the box's texts", Texts.size() == 4 && Texts[2] == "1456 " + Text("TXT_SYSTEM_NOT_RESPONDING", 0x1982)
		&& Texts[3] == "1454 " + Text("TXT_OK", 0x1982));
	Check("own hello: no answer sent", connection->Sends.empty());
}

void TestReconnect()
{
	Port port;
	WinModemClass * const saved = WinModemClass::Instance;
	WinModemClass::Instance = &port;
	SerialSettingsType settings;
	NullModemDialogs::Settings = &settings;
	SessionClass & session = SessionClass::Instance;

	// Kinds 0 and 1: the cable (no dialog here: false).
	for (int kind : {0, 1}) {
		Fresh();
		noDialog = true;
		session.unknown_28F8 = kind;
		NullModemDialogs::Cancelled = true;
		Check("reconnect: a cable", !NullModemDialogs::Reconnect() && !NullModemDialogs::Cancelled);
	}
	// Kind 2: the carrier there, the cable's way; else dialled again
	// (Dial_Modem with Settings and `reconnect`, which finds the carrier
	// up on its own read of the line and answers true at once, the modem
	// flag set).
	Fresh();
	noDialog = true;
	session.unknown_28F8 = 2;
	port.Status = 0x80;
	NullModemDialogs::Cancelled = true;
	Check("reconnect: dialled, carrier", !NullModemDialogs::Reconnect() && !NullModemDialogs::Cancelled);
	port.Statuses = {0x30, 0xB0};
	session.ModemFlags = 0;
	NullModemDialogs::Settings = &settings;
	Check("reconnect: dialled, no carrier", NullModemDialogs::Reconnect() && port.Statuses.empty()
		&& NullModemDialogs::Settings == &settings && session.ModemFlags == 1 && Log.empty());
	// Kind 3: answered.
	session.unknown_28F8 = 3;
	port.Status = 0x80;
	NullModemDialogs::Cancelled = true;
	Check("reconnect: answered, carrier", !NullModemDialogs::Reconnect() && !NullModemDialogs::Cancelled);
	port.Statuses = {0, 0x80};
	session.ModemFlags = 0;
	Check("reconnect: answered, no carrier", NullModemDialogs::Reconnect() && port.Statuses.empty()
		&& NullModemDialogs::Settings == &settings && session.ModemFlags == 1 && Log.empty());
	// Any other kind: false.
	for (int kind : {4, -1}) {
		session.unknown_28F8 = kind;
		port.Statuses = {0, 0x80};
		Check("reconnect: another kind", !NullModemDialogs::Reconnect() && port.Statuses.size() == 2);
	}
	session.unknown_28F8 = 0;
	session.ModemFlags = 0;
	NullModemDialogs::Settings = nullptr;
	WinModemClass::Instance = saved;
}

} // namespace

int main()
{
	RulesClass::Instance = new RulesClass;
	Drawing::RenderWidth = 640;
	Drawing::RenderHeight = 480;
	Game::hWnd = &gameWindow;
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
	Install();
	CallBackProbe::Probe callback{[]() {
		if (OnCallback) {
			OnCallback();
		}
	}};

	// The game's modem connection, its serial port a device of this test's.
	Device device;
	Platform::CommDevice * const savedComm = Platform::Comm;
	Platform::Comm = &device;
	WinModemClass * const port = new WinModemClass;
	WinModemClass::Instance = port;
	NullModemClass & modem = NullModemClass::Instance;
	connection = new Connection;
	modem.Connection = connection;
	modem.Connected = 1;
	modem.SerialBufferSize = 0x100;
	modem.SerialBuffer = static_cast<char *>(::operator new(0x100));
	std::memset(modem.SerialBuffer, 0, 0x100);
	modem.SerialBufferUsed = 0;

	TestNoDialog();
	TestBack();
	TestOtherMessage();
	TestTimeout();
	TestCancel();
	TestOwnHello();
	TestReconnect();

	modem.Connection = nullptr;
	modem.Connected = 0;
	::operator delete(modem.SerialBuffer);
	modem.SerialBuffer = nullptr;
	modem.SerialBufferSize = 0;
	delete connection;
	WinModemClass::Instance = nullptr;
	delete port;
	Platform::Comm = savedComm;
	DSurface::Hidden = savedHidden;
	Reset();
	TickStopwatch::Instance.Accumulated = 0;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
