// Wave 22b (middle range, fork L): the modem game's setup, the rest of
// ipx/modemlobby: the two dialogs' loops, the guest's message handler,
// options display and preview download, the host's dialog fill and map
// choice; the map list dialog it runs and the map's preview shown
// (NetShare::Show_Map_Preview, lobby/lobbyguest); MotLib's
// transforms freed; the MIX list and movie list initializers.
//
// Expected values by hand from the disassembly. The harness is
// w22k_modem_test's (copied: the packets go through NullModemClass::Instance
// to a connection that records what is sent and answers Get_Packet from a
// queue; boxes and status dialogs through the window shims, answered from
// the game's callback; GetDlgItem answers 0x10000 + the id unless the id is
// listed as missing), with the setup dialogs (0xF1, 0xF2) and the map list
// (0x6B) made as windows of their own; their repaints, shows and posted
// messages are logged. The map list's idle work (0x5E66F0, converted in
// wave 25b) ends in the game's callback, where the tests answer the list
// (MapIdle, while it is open). The preview pictures
// are made on the DirectDraw fakes of w13s_ddraw.h. Files are written in
// this test's own directory (w22m_modem.d).
// VERIFIES 0x5B5BC0
// VERIFIES 0x5B6020
// VERIFIES 0x5B7360
// VERIFIES 0x5B49B0
// VERIFIES 0x5B77E0
// VERIFIES 0x5B82F0
// VERIFIES 0x5B9A60
// VERIFIES 0x5E68A0
// VERIFIES 0x5ED370
// VERIFIES 0x5BD7C0
// VERIFIES 0x5B3AC0
// VERIFIES 0x5BF7D0
#include "w24u_b_standins.h"
#include "w24m_g1_standins.h"
#include "w19l_callbackprobe.h"

#include "drawing/drawing.h"
#include "event/eventclass.h"
#include "game/gameoptionsclass.h"
#include "game/globals.h"
#include "game/versionclass.h"
#include "housetype/housetypeclass.h"
#include "graphics/surface.h"
#include "ipx/commbufferclass.h"
#include "ipx/connectionclass.h"
#include "ipx/modemlobby.h"
#include "ipx/nullmodemclass.h"
#include "ipx/nullmodemdialogs.h"
#include "lobby/modemdialogs.h"
#include "messagelist/messagelistclass.h"
#include "platform/comm.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "platform/wprintf.h"
#include "rules/rulesclass.h"
#include "scenario/previewclass.h"
#include "scenario/scenarioclass.h"
#include "serial/winmodemclass.h"
#include "session/multimission.h"
#include "session/nodenametype.h"
#include "session/sessionclass.h"
#include "text/stringtable.h"
#include "ui/ownerdraw.h"
#include "ui/ui.h"
#include "ui/wwmessagebox.h"
#include "wol/options.h"
#include "graphics/motlib.h"
#include "ini/cciniclass.h"
#include "platform/postmessage.h"
#include "rules/inicrc.h"
#include "lobby/lobby.h"
#include "mix/mixfileclass.h"
#include "movie/movie.h"
#include "runtime/bufferpipe.h"
#include "runtime/crtrand.h"
#include "runtime/lzopipe.h"
#include "runtime/pending.h"
#include "runtime/randomizer.h"
#include "ui/netshare.h"
#include "w13s_ddraw.h"
#include "wol/waitdialog.h"

#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <deque>
#include <functional>
#include <initializer_list>
#include <map>
#include <memory>
#include <set>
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
V Log;   // dialogs made and ended, list lines, buttons enabled
V Texts; // "control text" sent with 0x4B2

void Show(char const * what, V const & got)
{
	std::printf("  %s:", what);
	for (std::string const & line : got) {
		std::printf(" [%s]", line.c_str());
	}
	std::printf("\n");
}

void Check_Is(char const * what, V const & got, V const & expected)
{
	if (got != expected) {
		Check(what, false);
		Show("got", got);
		Show("expected", expected);
	}
}

std::string Narrow(WideChar const * text)
{
	std::string out;
	for (; text != nullptr && *text != 0; ++text) {
		out += static_cast<char>(*text);
	}
	return out;
}

std::string Load(char const * label, char const * file, int line)
{
	return Narrow(StringTable::LoadString(label, nullptr, file, line));
}

char const * const Host = "D:\\ra2mdpost\\ModemHst.cpp";
char const * const Guest = "D:\\ra2mdpost\\ModemGst.cpp";

V Ok_Box(std::string const & text, std::string const & ok)
{
	return V{"1456 " + text, "1454 " + ok};
}

// --- the windows ---------------------------------------------------------------

char dialogTemplate = 0;
char statusWindow = 0;
char boxWindow = 0;
char gameWindow = 0;
char setupWindow = 0;
char mapWindow = 0;
void * const Dialog = &setupWindow;
unsigned lastTemplate = 0;
bool TemplateMissing = false;
std::intptr_t statusValue = 0;
std::intptr_t boxValue = 0;
std::intptr_t SetupValue = 0; // the setup dialog's window long 8
std::deque<unsigned> Presses;

int IdOf(void * window)
{
	return static_cast<int>(reinterpret_cast<std::uintptr_t>(window) & 0xFFFF);
}

std::set<int> Missing;                       // setup controls GetDlgItem does not find
std::map<int, std::intptr_t> Selected;       // CB_GETCURSEL per combo
std::map<int, std::map<int, std::intptr_t>> ItemData;
std::map<int, std::intptr_t> Positions;      // TBM_GETPOS per trackbar
std::map<int, std::intptr_t> States;         // BM_GETCHECK per box
std::u16string NameText;                     // the name box's text (0x4B3)
bool InListAdd = false;
// With Recording on, what is sent to the setup controls (but the chat
// list) is kept as "id message wParam lParam" (hexadecimal but wParam;
// the text for 0x4B2, 0x4C1 and 0x4C2); a combo counts the items added
// with 0x4C2 (CB_GETCOUNT answers it) and keeps CB_SETITEMDATA.
bool Recording = false;
V Sends;
std::map<int, int> Counts;

void Install()
{
	Platform::FindResourceHandler = [](void *, char const * name, char const *) -> void * {
		lastTemplate = static_cast<unsigned>(reinterpret_cast<std::uintptr_t>(name) & 0xFFFF);
		return TemplateMissing ? nullptr : &dialogTemplate;
	};
	Platform::LoadResourceHandler = [](void *, void * resource) -> void * { return resource; };
	Platform::LockResourceHandler = [](void * loaded) -> void * { return loaded; };
	Platform::CreateDialogIndirectHandler = [](void *, void const *, void *, Platform::DialogProc,
		std::intptr_t) -> void * {
		Log.push_back("dialog " + std::to_string(lastTemplate));
		if (lastTemplate == 0xF1 || lastTemplate == 0xF2) {
			return &setupWindow; // the two setup dialogs
		}
		if (lastTemplate == 0x6B) {
			return &mapWindow; // the map list
		}
		return lastTemplate == 0xF0 ? static_cast<void *>(&statusWindow) : static_cast<void *>(&boxWindow);
	};
	Platform::SetWindowLongHandler = [](void * window, int index, std::intptr_t value) -> std::intptr_t {
		if (window == Dialog) {
			if (index == 8) {
				SetupValue = value;
			}
			return 0;
		}
		if (index == 8) {
			(window == &boxWindow ? boxValue : statusValue) = value;
		}
		return 0;
	};
	Platform::WindowLongHandler = [](void * window, int index) -> std::intptr_t {
		return index != 8 ? 0 : window == &boxWindow ? boxValue : statusValue;
	};
	Platform::DialogItemHandler = [](void * dialog, int id) -> void * {
		if (dialog == Dialog && Missing.count(id) != 0) {
			return nullptr;
		}
		return reinterpret_cast<void *>(static_cast<std::uintptr_t>(0x10000u + static_cast<unsigned>(id)
			+ (dialog == &boxWindow ? 0x100000u : 0u)));
	};
	Platform::SendMessageHandler = [](void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
		-> std::intptr_t {
		int const id = IdOf(window);
		if (Recording && reinterpret_cast<std::uintptr_t>(window) >> 16 == 1 && id != 0x53F) {
			char head[64];
			std::snprintf(head, sizeof head, "%X %X %d ", static_cast<unsigned>(id), message,
				static_cast<int>(static_cast<std::intptr_t>(wParam)));
			bool const text = message == 0x4B2 || message == 0x4C1 || message == 0x4C2;
			char tail[32];
			std::snprintf(tail, sizeof tail, "%X", static_cast<unsigned>(lParam));
			Sends.push_back(head + (text ? Narrow(reinterpret_cast<WideChar const *>(lParam)) : std::string(tail)));
			if (message == 0x4C2) {
				return Counts[id]++;
			}
			if (message == 0x146) {
				return Counts[id];
			}
			if (message == 0x151) {
				ItemData[id][static_cast<int>(wParam)] = lParam;
				return 0;
			}
		}
		if (message == 0x4B2) {
			Texts.push_back(std::to_string(id) + " " + Narrow(reinterpret_cast<WideChar const *>(lParam)));
			return 1;
		}
		if (id == 0x53F) {
			if (message == 0x49D) {
				InListAdd = lParam == 1;
			} else if (InListAdd && message == 0x4CD) {
				Log.push_back("list " + Narrow(reinterpret_cast<WideChar const *>(lParam)));
			} else if (InListAdd && message == 0x498) {
				Log.back() += " colour " + std::to_string(lParam);
			}
			// An item taller than the box: no whole row (w24m_g1_standins.h).
			return InListAdd && message == 0x1A1 ? 1000 : 0;
		}
		switch (message) {
		case 0x147:
			return Selected.count(id) != 0 ? Selected[id] : -1;
		case 0x150:
			return ItemData[id][static_cast<int>(wParam)];
		case 0x400:
			return Positions[id];
		case 0xF0:
			return States[id];
		case 0x4B3: {
			WideChar * const out = reinterpret_cast<WideChar *>(lParam);
			std::size_t i = 0;
			for (; i < NameText.size(); ++i) {
				out[i] = NameText[i];
			}
			out[i] = 0;
			return static_cast<std::intptr_t>(i);
		}
		default:
			return 0;
		}
	};
	Platform::ShowWindowHandler = [](void * window, int command) {
		if (window == Dialog) {
			Log.push_back("show " + std::to_string(command));
		}
		return 0;
	};
	Platform::InvalidateRectHandler = [](void * window, void const *, int) {
		if (window == Dialog) {
			Log.push_back("paint");
		}
		return 1;
	};
	Platform::PostMessageHandler = [](void * window, unsigned message, std::uintptr_t, std::intptr_t) {
		Log.push_back(std::string(window == Dialog ? "post " : "post? ") + std::to_string(message));
		return 1;
	};
	Platform::ForegroundWindowHandler = [](void *) { return 1; };
	Platform::DestroyWindowHandler = [](void * gone) {
		Log.push_back(gone == &statusWindow ? "end status" : gone == &boxWindow ? "end box"
			: gone == &setupWindow ? "end setup" : gone == &mapWindow ? "end map" : "end?");
		if (gone == &boxWindow) {
			boxValue = 0;
		}
		return 1;
	};
	Platform::FocusHandler = [](void *) -> void * { return nullptr; };
	Platform::EnableWindowHandler = [](void * window, int enable) {
		Log.push_back("enable " + std::to_string(IdOf(window)) + " " + std::to_string(enable));
		return 0;
	};
	Platform::ClientRectHandler = [](void *, LTRBStruct *) { return 0; };
	// The chat list's rectangle (List_Add_Text fits the line into it).
	Platform::WindowRectHandler = [](void *, LTRBStruct * rect) {
		*rect = LTRBStruct{0, 0, 600, 200};
		return 1;
	};
	Platform::SystemMetricsHandler = [](int index) { return index == 0x10 ? 640 : 480; };
}

// --- the clock and the callback ------------------------------------------------

int Step = 0;          // ticks the game's callback moves the stopwatch on
int Callbacks = 0;     // how many times it ran
std::function<void()> Extra;
// The map list answered from the callback (Map_Idle sets it; Fresh does
// not clear it).
std::function<void()> MapIdle;

void At(int ticks)
{
	TickStopwatch::Instance.Started = -1;
	TickStopwatch::Instance.Accumulated = ticks;
}

int Now()
{
	return TickStopwatch::Instance.Value();
}

void On_Callback()
{
	++Callbacks;
	TickStopwatch::Instance.Accumulated += Step;
	if (boxValue != 0 && !Presses.empty()) {
		unsigned const button = Presses.front();
		Presses.pop_front();
		WWMessageBox::DialogProc(&boxWindow, 0x111, button, 0);
	}
	if (Extra) {
		Extra();
	}
	if (MapIdle) {
		MapIdle();
	}
}

// --- the modem's connection ------------------------------------------------------

struct Recorder : ConnectionClass
{
	using ConnectionClass::ConnectionClass;
	std::vector<std::vector<unsigned char>> Packets;
	std::vector<int> Acks;
	std::deque<std::vector<unsigned char>> Replies;
	int Send_Packet(void const * buf, int buflen, int ack_req, unsigned char) override
	{
		unsigned char const * const bytes = static_cast<unsigned char const *>(buf);
		Packets.emplace_back(bytes, bytes + buflen);
		Acks.push_back(ack_req);
		return 1;
	}
	int Get_Packet(void * buf, int * buflen) override
	{
		if (Replies.empty()) {
			return 0;
		}
		std::vector<unsigned char> const reply = Replies.front();
		Replies.pop_front();
		std::memcpy(buf, reply.data(), reply.size());
		*buflen = static_cast<int>(reply.size());
		return 1;
	}
};

Recorder * Link = nullptr;

unsigned U32(std::vector<unsigned char> const & p, int at)
{
	unsigned value = 0;
	std::memcpy(&value, p.data() + at, 4);
	return value;
}

std::string Text(std::vector<unsigned char> const & p, int at)
{
	return std::string(reinterpret_cast<char const *>(p.data() + at));
}

// Every byte of `p` outside the listed ranges is zero.
bool ZeroElsewhere(std::vector<unsigned char> const & p, std::vector<std::pair<int, int>> const & used)
{
	for (int i = 0; i < static_cast<int>(p.size()); ++i) {
		bool inside = false;
		for (auto const & range : used) {
			inside = inside || (i >= range.first && i < range.first + range.second);
		}
		if (!inside && p[i] != 0) {
			std::printf("  byte +0x%X is 0x%X\n", i, p[i]);
			return false;
		}
	}
	return true;
}

std::vector<unsigned char> Packet(ModemPacketType const & packet)
{
	unsigned char const * const bytes = reinterpret_cast<unsigned char const *>(&packet);
	return std::vector<unsigned char>(bytes, bytes + sizeof packet);
}

std::vector<unsigned char> Command(int command, int stamp = 0)
{
	ModemPacketType packet;
	packet.Command = command;
	packet.Stamp = static_cast<unsigned char>(stamp);
	return Packet(packet);
}

void Queued(int count)
{
	Link->Queue->SendQueued = count;
}

void Clear_Nodes()
{
	for (int i = 0; i < NodeNameType::Array.Count; ++i) {
		delete NodeNameType::Array.Items[i];
	}
	NodeNameType::Array.Clear();
}

void Fresh()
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
	Presses.clear();
	statusValue = 0;
	boxValue = 0;
	SetupValue = 0;
	TemplateMissing = false;
	Recording = false;
	Sends.clear();
	Counts.clear();
	Step = 0;
	Callbacks = 0;
	Extra = nullptr;
	Missing.clear();
	Selected.clear();
	ItemData.clear();
	Positions.clear();
	States.clear();
	NameText.clear();
	Link->Packets.clear();
	Link->Acks.clear();
	Link->Replies.clear();
	Queued(0);
	SessionClass & session = SessionClass::Instance;
	session.GameMode = 0;
	session.Config = GameOptionsType{};
	session.unknown_28F8 = 0x2A;
	session.PlayerColor = 3;
	session.idxSide = 1;
	std::strcpy(session.Handle, "Hostess");
	Clear_Nodes();
	At(1000);
}

ModemPacketType Agreeing()
{
	SessionClass & session = SessionClass::Instance;
	GameOptionsType & config = session.Config;
	config.Bases = true;
	config.MCVRedeploy = true;
	config.HarvesterTruce = false;
	config.BridgeDestruction = true;
	config.Crates = false;
	config.FogOfWar = true;
	config.AIPlayers = 2;
	config.AIDifficulty = 1;
	Unsorted::TechLevel = 7;
	config.Money = 10000;
	config.UnitCount = 5;
	Unsorted::Seed = 0x5EED;
	EventClass::SpecialFlags = 0xC0;
	config.GameSpeed = 4;
	config.ShortGame = true;
	config.SWAllowed = false;
	config.BuildOffAlly = true;
	config.MultiEngineer = false;
	config.MapDescription[0] = u'D';
	config.MapDescription[1] = 0;
	std::strcpy(session.ScenarioFilename, "Duel.map");
	std::strcpy(session.unknown_8AA, "Digest");
	session.unknown_8CC = 1234;
	session.unknown_8D0 = false;
	ModemPacketType packet;
	packet.Command = 0x65;
	packet.Flags1 = 1u | 2u;                     // Bases, BridgeDestruction
	packet.Flags2 = 4u | 8u | 0x10u | 0x40u;     // MCVRedeploy, FogOfWar, ShortGame, BuildOffAlly
	packet.AIPlayers = 2;
	packet.AIDifficulty = 1;
	packet.TechLevel = 7;
	packet.Money = 10000;
	packet.UnitCount = 5;
	packet.Seed = 0x5EED;
	packet.SpecialFlags = 0x80000C0; // bit 27: not compared
	packet.GameSpeed = 4;
	packet.FileSize = 1234;
	std::strcpy(packet.FileName, "DUEL.MAP");
	std::strcpy(packet.Digest, "Digest");
	return packet;
}

std::string Node_Name(NodeNameType const * node)
{
	WideChar name[20];
	std::memcpy(name, node->Name, sizeof name);
	return Narrow(name);
}

// --- this test's own ------------------------------------------------------------

std::string S(char const * format, ...)
{
	char line[160];
	va_list args;
	va_start(args, format);
	std::vsnprintf(line, sizeof line, format, args);
	va_end(args);
	return line;
}

// The setup dialog's shows and repaints, in order.
V Shows()
{
	V out;
	for (std::string const & line : Log) {
		if (line.rfind("show", 0) == 0 || line == "paint") {
			out.push_back(line);
		}
	}
	return out;
}

bool Has(V const & lines, std::string const & line)
{
	for (std::string const & each : lines) {
		if (each == line) {
			return true;
		}
	}
	return false;
}

// `expected` appears in `got` in this order (other lines between).
void Check_In_Order(char const * what, V const & got, V const & expected)
{
	std::size_t at = 0;
	for (std::string const & line : got) {
		if (at < expected.size() && line == expected[at]) {
			++at;
		}
	}
	if (at != expected.size()) {
		Check(what, false);
		std::printf("  missing from [%s] on\n", at < expected.size() ? expected[at].c_str() : "");
		Show("got", got);
	}
}

void Write_File(char const * name, std::string const & bytes)
{
	FILE * const file = std::fopen(name, "wb");
	if (file != nullptr) {
		std::fwrite(bytes.data(), 1, bytes.size(), file);
		std::fclose(file);
	}
}

// The DirectDraw fake the preview pictures are made on.
struct MakingDirectDraw : Platform::IDirectDraw
{
	int CreateSurface(Platform::DDSurfaceDesc * desc, Platform::IDirectDrawSurface ** surface, void *) override
	{
		Made.push_back(std::make_unique<FakeDDSurface>(static_cast<int>(desc->Width), static_cast<int>(desc->Height)));
		*surface = Made.back().get();
		return Platform::DD_OK;
	}

	std::vector<std::unique_ptr<FakeDDSurface>> Made;
};

MakingDirectDraw directDraw;

// The setup's maps: duel.map (a file here) and the random map (also a
// file here), and gone.map (no file).
::MultiMission * Duel = nullptr;
std::string const DuelBytes = "[Basic]\nName=Duel\n";

void Maps()
{
	if (Duel != nullptr) {
		return;
	}
	SessionClass & session = SessionClass::Instance;
	session.MultiMission.Clear();
	Duel = new ::MultiMission;
	std::strcpy(Duel->FileName, "duel.map");
	Duel->Description[0] = u'D';
	Duel->Description[1] = u'u';
	Duel->Description[2] = u'e';
	Duel->Description[3] = u'l';
	::MultiMission * const random = new ::MultiMission;
	std::strcpy(random->FileName, "RandMap.Sed");
	random->Description[0] = u'R';
	::MultiMission * const gone = new ::MultiMission;
	std::strcpy(gone->FileName, "gone.map");
	session.MultiMission.AddItem(Duel);
	session.MultiMission.AddItem(random);
	session.MultiMission.AddItem(gone);
	Write_File("duel.map", DuelBytes);
	Write_File("RandMap.Sed", "[Basic]\n");
}

// A preview that has a picture (a stand-in pointer, taken out before the
// preview is deleted).
char standInPicture = 0;

PreviewClass * Pictured()
{
	PreviewClass * const preview = new PreviewClass;
	preview->ImageSurface = reinterpret_cast<DSurface *>(&standInPicture);
	return preview;
}

void Drop_Previews()
{
	if (ModemLobby::Preview != nullptr) {
		if (ModemLobby::Preview->ImageSurface == reinterpret_cast<DSurface *>(&standInPicture)) {
			ModemLobby::Preview->ImageSurface = nullptr;
		}
		delete ModemLobby::Preview;
		ModemLobby::Preview = nullptr;
	}
}

// --- 0x5B3AC0, 0x5BF7D0, 0x5BD7C0 ------------------------------------------------

void TestInitializers()
{
	Check("initializer: the MIX list is empty", !IsLinked(MixFileClass::MIXes.FirstLink()));
	DynamicVectorClass<char const *> const & movies = MovieInfo::Array;
	Check("initializer: the movie list", movies.Items == nullptr && movies.Capacity == 0 && movies.IsInitialized
		&& !movies.IsAllocated && movies.Count == 0 && movies.CapacityIncrement == 10);

	MotLib motion;
	motion.Matrixes = static_cast<Matrix3D *>(::operator new(0x30));
	motion.Free_Transforms();
	Check("motlib: the transforms freed", motion.Matrixes == nullptr);
	motion.Free_Transforms();
	Check("motlib: none to free", motion.Matrixes == nullptr);
}

// --- 0x5B5BC0 --------------------------------------------------------------------

void TestShowOptions()
{
	Fresh();
	SessionClass & session = SessionClass::Instance;
	GameOptionsType & config = session.Config;
	ModemGuest guest;
	guest.Window = Dialog;
	config.UnitCount = 7;
	Unsorted::TechLevel = 4;
	config.Money = 5000;
	config.AIPlayers = 2;
	config.GameSpeed = 1;
	config.AIDifficulty = 2;
	config.MCVRedeploy = true;
	config.Bases = false;
	config.MultiEngineer = true;
	config.ShortGame = false;
	config.SWAllowed = true;
	config.BuildOffAlly = false;
	config.Crates = true;
	config.FogOfWar = false;
	config.BridgeDestruction = true;
	config.HarvesterTruce = false;
	config.MapDescription[0] = u'M';
	config.MapDescription[1] = 0;
	PreviewClass * const pictured = Pictured();
	ModemLobby::Preview = pictured;
	Recording = true;
	guest.Show_Options();
	Recording = false;
	Check_Is("show options: the controls", Sends,
		V{"669 405 1 7", "550 405 1 4", "402 405 1 1388", "552 405 1 2", "529 405 1 5", "553 405 1 2", "66B F1 1 0",
			"66A F1 0 0", "551 F1 1 0", "54E F1 0 0", "69A F1 1 0", "69D F1 0 0", "54C F1 1 0", "54D F1 0 0",
			"624 F1 1 0", "596 F1 0 0", "5A8 4B2 0 M"});
	Check_Is("show options: OK enabled", Log, V{"enable 1 1"});
	Check("show options: the preview kept", ModemLobby::Preview == pictured);

	// No controls; a preview without a picture is fetched again (the map
	// file is not here: none left).
	Fresh();
	for (int id : {0x669, 0x550, 0x402, 0x552, 0x529, 0x553, 0x66B, 0x66A, 0x551, 0x54E, 0x69A, 0x69D, 0x54C, 0x54D,
			 0x624, 0x596, 0x5A8, 1}) {
		Missing.insert(id);
	}
	std::strcpy(session.ScenarioFilename, "nowhere.map");
	Drop_Previews();
	ModemLobby::Preview = new PreviewClass;
	Recording = true;
	guest.Show_Options();
	Recording = false;
	Check("show options: no controls", Sends.empty() && Log.empty());
	Check("show options: the preview fetched", ModemLobby::Preview == nullptr);
}

// --- 0x5B6020 --------------------------------------------------------------------

ModemPacketType Go(int command, unsigned response)
{
	ModemPacketType go;
	go.Command = command;
	go.ResponseTime = response;
	return go;
}

void Map_Here()
{
	SessionClass & session = SessionClass::Instance;
	std::strcpy(session.ScenarioFilename, "DUEL.MAP");
	session.unknown_8CC = static_cast<int>(DuelBytes.size());
	session.unknown_8AA[0] = 0; // any digest
	session.unknown_8D0 = false;
}

void TestGuestMessages()
{
	Maps();
	Fresh();
	SessionClass & session = SessionClass::Instance;
	ModemGuest guest;
	guest.Window = Dialog;
	guest.RulesCRC = 0x11;
	guest.ArtCRC = 0x22;
	guest.AICRC = 0x33;
	// No packet, heard 0x4B0 ticks ago: not yet; one more: the box.
	guest.HeardAt = 1000;
	guest.Timeout = 0x4B0;
	At(1000 + 0x4B0);
	Check("guest message: none", !guest.Handle_Message() && Texts.empty());
	At(1000 + 0x4B1);
	Presses = {0x5AE};
	Check("guest message: timed out", guest.Handle_Message());
	Check_Is("guest message: timed out, the box", Texts,
		Ok_Box(Load("TXT_SYSTEM_NOT_RESPONDING", Guest, 0x56F), Load("TXT_OK", Guest, 0x56F)));

	// Our own packet back.
	Fresh();
	guest.HeardAt = 0;
	guest.Timeout = 5;
	Link->Replies.push_back(Command(0x6C, 0x2A));
	Presses = {0x5AE};
	Check("guest message: our own", guest.Handle_Message() && guest.HeardAt == 1000 && guest.Timeout == 0x4B0);
	Check_Is("guest message: our own, the box", Texts,
		Ok_Box(Load("TXT_SYSTEM_NOT_RESPONDING", Guest, 0x499), Load("TXT_OK", Guest, 0x499)));
	// A chat line (0x68) with the stamp is not ours: shown in the stamp's
	// colour (0x2A: none of the eight).
	Fresh();
	ModemPacketType chat;
	chat.Command = 0x68;
	std::strcpy(chat.Name, "Bob");
	std::vector<unsigned char> line = Packet(chat);
	line[0x18] = 0x2A;
	line[0x19] = 'h';
	line[0x1B] = 'i';
	Link->Replies.push_back(line);
	Check("guest message: a chat line", !guest.Handle_Message());
	Check_Is("guest message: a chat line, shown", Log, V{"list [Bob] hi colour " + std::to_string(0x40FFFF)});
	Fresh();
	line[0x18] = 1;
	Missing.insert(0x53F);
	Link->Replies.push_back(line);
	Check("guest message: a chat line, no list", !guest.Handle_Message() && Log.empty());

	// The host's options: the same as the setup's (not shown), then one
	// changed (shown: the OK button enabled).
	VersionClass & version = VersionClass::Instance;
	Fresh();
	version.Init_Clipping(); // 0x20000 .. 0x20000
	ModemPacketType options = Agreeing();
	std::strcpy(options.Name, "Bob");
	options.Side = 4;
	options.Color = 0xFE; // -2 as a signed byte
	options.RulesCRC = 0x11;
	options.ArtCRC = 0x22;
	options.AICRC = 0x33;
	options.MinVersion = 0x10000;
	options.MaxVersion = 0x30000;
	Missing.insert(0x668);
	session.CommProtocol = 0;
	Link->Replies.push_back(Packet(options));
	Check("guest message: options", !guest.Handle_Message()
		&& session.CommProtocol == VersionClass::Version_Protocol(0x20000) && guest.HostColor == -2
		&& guest.HostCountry == 4 && Narrow(guest.HostName) == "Bob");
	Check("guest message: options, the same: not shown", Log.empty());
	Fresh();
	Agreeing(); // the setup as the packet has it again (Fresh empties it)
	Missing.insert(0x668);
	ModemLobby::Preview = Pictured();
	options.AIPlayers = 3;
	Link->Replies.push_back(Packet(options));
	Check("guest message: options changed", !guest.Handle_Message() && session.Config.AIPlayers == 3);
	Check_Is("guest message: options changed, shown", Log, V{"enable 1 1"});
	Drop_Previews();
	struct Failure
	{
		unsigned Min;
		unsigned Max;
		unsigned Art;
		char const * Label;
		int Line;
	};
	for (Failure const & failure : {Failure{0x30000, 0x40000, 0x22, "TXT_YOURGAME_OUTDATED", 0x4BF},
			 Failure{0x1000, 0x10000, 0x22, "TXT_DESTGAME_OUTDATED", 0x4B9},
			 Failure{0x10000, 0x30000, 0x23, "TXT_MISMATCH", 0x4EE}}) {
		Fresh();
		version.Init_Clipping();
		guest.HeardAt = 0;
		guest.HostColor = 7;
		options.MinVersion = failure.Min;
		options.MaxVersion = failure.Max;
		options.ArtCRC = failure.Art;
		Link->Replies.push_back(Packet(options));
		Presses = {0x5AE};
		std::string const what = std::string("guest message: ") + failure.Label;
		Check(what.c_str(), guest.Handle_Message() && guest.HeardAt == 1000 && guest.HostColor == 7);
		Check_Is((what + ", the box").c_str(), Texts,
			Ok_Box(Load(failure.Label, Guest, failure.Line), Load("TXT_OK", Guest, failure.Line)));
	}
	version.Init_Clipping();

	// The host signs off: 60 ticks, the box.
	Fresh();
	Step = 30;
	Link->Replies.push_back(Command(0x66, 1));
	Presses = {0x5AE};
	Check("guest message: signed off", guest.Handle_Message() && guest.HeardAt == Now() && Now() >= 1060);
	Check_Is("guest message: signed off, the box", V(Texts.end() - 2, Texts.end()),
		Ok_Box(Load("TXT_USER_SIGNED_OFF", Guest, 0x4A9), Load("TXT_OK", Guest, 0x4A9)));

	// The go, cancelled (0x6B), the map here: acknowledged (0x72), the
	// scenario's file, the timing (protocol 2: 200 / 8 + 4 rounded down to
	// 25), no start: Result 2.
	Fresh();
	Map_Here();
	session.CommProtocol = 2;
	Game::Network::FrameSendRate = 9;
	Game::Network::LatencyFudge = 9;
	session.PrecalcMaxAhead = 9;
	session.PrecalcDesiredFrameRate = 9;
	std::strcpy(ScenarioClass::Instance->FileName, "old.map");
	guest.Result = -1;
	Link->Replies.push_back(Packet(Go(0x6B, 200)));
	Check("guest message: go, cancelled", !guest.Handle_Message() && guest.Result == 2 && Callbacks == 0);
	Check("guest message: go, the map acknowledged", Link->Packets.size() == 1 && Link->Acks[0] == 1
		&& U32(Link->Packets[0], 0) == 0x72 && ZeroElsewhere(Link->Packets[0], {{0, 1}}));
	Check("guest message: go, the map's name", std::string(session.ScenarioFilename) == "duel.map"
		&& std::string(ScenarioClass::Instance->FileName) == "duel.map");
	Check("guest message: go, the timing", Game::Network::FrameSendRate == 5 && Game::Network::LatencyFudge == 0
		&& session.PrecalcMaxAhead == 0 && session.PrecalcDesiredFrameRate == 0 && Game::Network::MaxAhead == 25);
	struct Timing
	{
		int Protocol;
		unsigned Response;
		int Ahead;
	};
	for (Timing const & timing : {Timing{2, 40, 10}, Timing{2, 0x58, 15}, Timing{1, 30, 5}, Timing{1, 80, 10}}) {
		Fresh();
		Map_Here();
		session.CommProtocol = timing.Protocol;
		Link->Replies.push_back(Packet(Go(0x6B, timing.Response)));
		guest.Handle_Message();
		Check(S("guest message: go, protocol %d, response %u", timing.Protocol, timing.Response).c_str(),
			Game::Network::MaxAhead == timing.Ahead);
	}
	// The go: the game starts (Start_Game, 60 ticks): Result 1.
	Fresh();
	Map_Here();
	Step = 20;
	guest.Result = -1;
	Link->Replies.push_back(Packet(Go(0x67, 100)));
	Check("guest message: go, started", !guest.Handle_Message() && guest.Result == 1
		&& NodeNameType::Array.Count == 2 && session.CommProtocol == 2);
	Clear_Nodes();
	// A tournament map that is not here: refused (0x73), the box.
	Fresh();
	std::strcpy(session.ScenarioFilename, "lost.map");
	session.unknown_8D0 = true;
	guest.HeardAt = 0;
	guest.Result = -1;
	Link->Replies.push_back(Packet(Go(0x67, 100)));
	Presses = {0x5AE};
	Check("guest message: go, refused", guest.Handle_Message() && guest.HeardAt == 1000 && guest.Result == -1);
	Check("guest message: go, refused, 0x73", Link->Packets.size() == 1 && Link->Acks[0] == 1
		&& U32(Link->Packets[0], 0) == 0x73 && ZeroElsewhere(Link->Packets[0], {{0, 1}}));
	Check_Is("guest message: go, refused, the box", Texts,
		Ok_Box(Load("TXT_UNABLE_PLAY_WAAUGH", Guest, 0x51C), Load("TXT_OK", Guest, 0x51C)));
	session.unknown_8D0 = false;

	// 0x6A: the options sent again; 0x69: heard, nothing else.
	Fresh();
	guest.OptionsChanged = false;
	guest.OptionsSentAt = 0;
	guest.HeardAt = 0;
	Link->Replies.push_back(Command(0x6A));
	Check("guest message: 0x6A", !guest.Handle_Message() && guest.OptionsChanged && guest.OptionsSentAt == 1000
		&& guest.HeardAt == 1000);
	Fresh();
	guest.OptionsChanged = false;
	guest.HeardAt = 0;
	Link->Replies.push_back(Command(0x69));
	Check("guest message: heartbeat", !guest.Handle_Message() && !guest.OptionsChanged && guest.HeardAt == 1000
		&& Log.empty() && Texts.empty() && Link->Packets.empty());
}

// --- 0x5B7360 --------------------------------------------------------------------

void TestReceivePreview()
{
	Fresh();
	ModemGuest guest;
	guest.Window = Dialog;
	// The picture: 2 x 1, one colour (0x0F0F), both pixels of it.
	unsigned char picture[16] = {};
	int const sizes[3] = {2, 1, 1};
	std::memcpy(picture, sizes, sizeof sizes);
	picture[12] = 0x0F;
	picture[13] = 0x0F;
	std::vector<unsigned char> packed(256, 0);
	int size = 0;
	{
		BufferPipe sink(packed.data(), static_cast<int>(packed.size()));
		LZOPipe packer(0, 0x2000);
		packer.Put_To(&sink);
		size = packer.Put(picture, sizeof picture);
		size += packer.Flush();
	}
	std::vector<unsigned char> file(4 + static_cast<std::size_t>(size));
	int const count = sizeof picture;
	std::memcpy(file.data(), &count, 4);
	std::memcpy(file.data() + 4, packed.data(), static_cast<std::size_t>(size));
	ModemPacketType info;
	info.Command = 0x6F;
	std::strcpy(info.FileName, "Preview.bin");
	info.FileSize = static_cast<int>(file.size());
	std::vector<unsigned char> chunk(0xFA, 0);
	chunk[0] = 0x70;
	unsigned short const length = static_cast<unsigned short>(file.size());
	std::memcpy(chunk.data() + 0x1A, &length, 2);
	std::memcpy(chunk.data() + 0x1C, file.data(), file.size());
	std::remove("Preview.bin");
	Drop_Previews();
	ModemLobby::Preview = new PreviewClass; // replaced
	// Through the message handler: the offer (0x75), then the host's file.
	guest.HeardAt = 0;
	Link->Replies.push_back(Command(0x75));
	Link->Replies.push_back(Packet(info));
	Link->Replies.push_back(chunk);
	Check("receive preview: through 0x75", !guest.Handle_Message() && guest.HeardAt == Now());
	Check("receive preview: the answer first", !Link->Packets.empty() && U32(Link->Packets[0], 0) == 0x76
		&& Link->Acks[0] == 1 && ZeroElsewhere(Link->Packets[0], {{0, 1}}));
	Check("receive preview: the file asked for", Link->Packets.size() >= 2 && U32(Link->Packets[1], 0) == 0x6E);
	Check("receive preview: the picture", ModemLobby::Preview != nullptr && ModemLobby::Preview->ImageSurface != nullptr
		&& ModemLobby::Preview->ImageSurface->GetWidth() == 2 && ModemLobby::Preview->ImageSurface->GetHeight() == 1);
	Check_Is("receive preview: repainted", Shows(), V{"paint"});
	Drop_Previews();
}

// --- 0x5E68A0 --------------------------------------------------------------------

int ServiceCalls = 0;
int ServiceChoice = -1; // a map picked (ScenarioIndex) and the list closed with 1; -1: cancelled

bool Map_Service()
{
	++ServiceCalls;
	if (ServiceChoice >= 0) {
		SessionClass::Instance.Config.ScenarioIndex = ServiceChoice;
		UI::CloseDialog(NetShare::MapDialog, 1);
		return false;
	}
	return true; // closed with 2
}

// Whether the map list is on the dialog stack.
bool Map_List_Open()
{
	for (int i = 0; i < UI::DialogCount; ++i) {
		if (UI::DialogStack[i].Window == NetShare::MapDialog) {
			return true;
		}
	}
	return false;
}

// While alive, the game's callback answers the open map list with
// Map_Service, closing it with 2 for true as the modal loop does for its
// service's true.
struct Map_Idle
{
	Map_Idle()
	{
		MapIdle = [] {
			if (Map_List_Open() && Map_Service()) {
				UI::CloseDialog(NetShare::MapDialog, 2);
			}
		};
	}
	~Map_Idle() { MapIdle = nullptr; }
	Map_Idle(Map_Idle const &) = delete;
	Map_Idle & operator=(Map_Idle const &) = delete;
};

void TestMapDialog()
{
	Fresh();
	Map_Idle const service;
	ServiceCalls = 0;
	ServiceChoice = -1;
	NetShare::MapDialog = nullptr;
	Check("map list: cancelled", NetShare::Map_Dialog(&gameWindow) == 2 && ServiceCalls == 1);
	Check("map list: the dialog", NetShare::MapDialog == &mapWindow && !Log.empty() && Log[0] == "dialog 107");
	Fresh();
	ServiceCalls = 0;
	ServiceChoice = 0;
	Check("map list: a map picked", NetShare::Map_Dialog(&gameWindow) == 1 && ServiceCalls == 1);
}

// --- 0x5B9A60 --------------------------------------------------------------------

void TestSelectMap()
{
	Maps();
	SessionClass & session = SessionClass::Instance;
	Map_Idle const service;
	ModemHost host;
	host.Window = Dialog;
	// Cancelled, an ordinary map kept: chosen again, its preview fetched
	// (a repaint), the dialog shown, fetched again (a repaint) and one more.
	Fresh();
	Drop_Previews();
	session.Config.ScenarioIndex = 0;
	ServiceChoice = -1;
	host.OptionsChanged = false;
	host.Select_Map();
	Check_Is("select map: cancelled", Shows(), V{"show 0", "paint", "show 5", "paint", "paint"});
	Check("select map: cancelled, the map", session.Config.ScenarioIndex == 0
		&& std::string(session.ScenarioFilename) == "duel.map" && host.OptionsChanged && ModemLobby::Preview != nullptr);
	// Cancelled, the random map kept: its picture from RandMap.img (none
	// here: fetched again), two repaints.
	Fresh();
	session.Config.ScenarioIndex = 1;
	host.Select_Map();
	Check_Is("select map: cancelled, random", Shows(), V{"show 0", "paint", "show 5", "paint", "paint", "paint"});
	Check("select map: cancelled, random, a preview", ModemLobby::Preview != nullptr
		&& std::string(session.ScenarioFilename) == "RandMap.Sed");
	// Picked: duel.map with the random map kept: its description, its
	// preview fetched (its repaint only).
	Fresh();
	session.Config.ScenarioIndex = 1;
	ServiceChoice = 0;
	host.OptionsChanged = false;
	host.Select_Map();
	Check_Is("select map: picked", Shows(), V{"show 0", "show 5", "paint"});
	Check("select map: picked, the map", session.Config.ScenarioIndex == 0 && Has(Texts, "1448 Duel")
		&& host.OptionsChanged);
	// Picked: the random map: its picture made, one repaint more.
	Fresh();
	ServiceChoice = 1;
	host.Select_Map();
	Check_Is("select map: picked random", Shows(), V{"show 0", "show 5", "paint", "paint"});
	Check("select map: picked random, the map", session.Config.ScenarioIndex == 1 && Has(Texts, "1448 R"));
	// Picked a map whose file is missing (and no CD to ask for): the box,
	// the kept map back.
	Fresh();
	session.Config.ScenarioIndex = 0;
	ServiceChoice = 2;
	int const savedCD = Game::RequiredCD;
	Game::RequiredCD = -2;
	Presses = {0x5AE};
	host.OptionsChanged = false;
	host.Select_Map();
	Game::RequiredCD = savedCD;
	Check_Is("select map: missing", Shows(), V{"show 0", "show 5"});
	Check("select map: missing, kept", session.Config.ScenarioIndex == 0 && host.OptionsChanged);
	ServiceChoice = -1;
	Drop_Previews();
}

// --- 0x5ED370 --------------------------------------------------------------------

void TestShowMapPreview()
{
	Maps();
	SessionClass & session = SessionClass::Instance;
	// An ordinary map: fetched (its repaint), nothing more.
	Fresh();
	Drop_Previews();
	session.Config.ScenarioIndex = 0;
	NetShare::Show_Map_Preview(Dialog);
	Check_Is("map preview: fetched", Shows(), V{"paint"});
	Check("map preview: fetched, a preview", ModemLobby::Preview != nullptr);
	// The random map: made anew from RandMap.img (none here: fetched, its
	// repaint), then one repaint more.
	Fresh();
	session.Config.ScenarioIndex = 1;
	NetShare::Show_Map_Preview(Dialog);
	Check_Is("map preview: random", Shows(), V{"paint", "paint"});
	Check("map preview: random, a preview", ModemLobby::Preview != nullptr);
	Drop_Previews();
}

// --- 0x5B82F0 --------------------------------------------------------------------

void TestHostInit()
{
	Maps();
	Fresh();
	SessionClass & session = SessionClass::Instance;
	GameOptionsType & config = session.Config;
	RulesClass & rules = *RulesClass::Instance;
	rules.MinUnitCount = 1;
	rules.MaxUnitCount = 20;
	rules.MinMoney = 2500;
	rules.MaxMoney = 10000;
	rules.Money = 7000;
	rules.Bases = false;
	rules.BridgeDestruction = true;
	rules.Crates = false;
	rules.UnitCount = 12;
	rules.SuperWeaponsAllowed = false;
	rules.BuildOffAlly = true;
	rules.CaptureTheFlag = true;
	GameOptionsClass::Instance.GameSpeed = 2;
	config.AIPlayers = 4;
	config.ShortGame = true;
	config.MultiEngineer = true;
	config.MCVRedeploy = true;
	config.FogOfWar = true;
	config.HarvesterTruce = false;
	config.AIDifficulty = 1;
	config.ScenarioIndex = 2;
	Unsorted::TechLevel = 6;
	session.Color = 5;
	std::strcpy(NullModemDialogs::ConnectText, "CONNECT 9600");
	EventClass::SpecialFlags = 0xFFFFFFEFu;
	Drop_Previews();
	ModemLobby::Preview = new PreviewClass; // deleted
	NodeNameType::Array.AddItem(new NodeNameType{});
	session.InLobby = false;
	VersionClass::Instance.MinClipVer = 5;
	Randomizer twin = Randomizer::Global;
	int const seedFrom = twin.RandomRanged(1, 0x7FFF);
	ModemHost::FirstInit = true;
	ModemHost host;
	host.Window = Dialog;
	ItemData[0x667][-1] = -1;
	Recording = true;
	host.InitDialog();
	Recording = false;
	CRT_srand(static_cast<unsigned>(seedFrom));
	int const seed = CRT_rand();
	Check("host init: the rules' defaults", !ModemHost::FirstInit && config.Money == 7000 && !config.Bases
		&& config.BridgeDestruction && !config.Crates && config.AIPlayers == 0 && config.UnitCount == 12
		&& !config.ShortGame && !config.SWAllowed && config.BuildOffAlly && config.GameSpeed == 2
		&& !config.MultiEngineer);
	V expected{"5C1 C5 19 0", "5C1 4B2 0 Hostess", "405 14B 0 0"};
	char const * const colors[8] = {"TXT_GOLD", "TXT_RED", "TXT_BLUE", "TXT_GREEN", "TXT_ORANGE", "TXT_SKY_BLUE",
		"TXT_PURPLE", "TXT_PINK"};
	for (int i = 0; i < 8; ++i) {
		expected.push_back("405 4C1 -1 " + Load(colors[i], Host, 0x197 + i));
	}
	for (char const * line : {"405 498 7 EB9AFF", "405 14E 5 0", "667 14B 0 0", "669 406 1 140001", "669 405 1 C",
			 "550 406 1 A0001", "550 405 1 6", "402 406 1 271009C4", "402 405 1 1B58", "402 4AB 0 FA",
			 "552 406 1 60000", "552 405 1 0", "529 406 1 60000", "529 405 1 4", "553 406 1 20000", "553 405 1 1",
			 "66B F1 1 0", "66A F1 0 0", "54C F1 0 0", "54D F1 1 0", "624 F1 1 0", "596 F1 0 0", "54E F1 0 0",
			 "69A F1 0 0", "69D F1 1 0", "551 F1 0 0", "5A8 4B2 0 Duel"}) {
		expected.push_back(line);
	}
	Check_In_Order("host init: the controls", Sends, expected);
	Check("host init: the colour", session.PlayerColor == 5);
	Check("host init: the seed", Unsorted::Seed == seed);
	Check("host init: the flag", EventClass::SpecialFlags == 0xFFFFFFFFu);
	Check("host init: the map", config.ScenarioIndex == 0 && std::string(session.ScenarioFilename) == "duel.map"
		&& session.InLobby && NodeNameType::Array.Count == 0 && VersionClass::Instance.MinClipVer == 0x20000);
	Check("host init: a new preview", ModemLobby::Preview != nullptr);
	Check_Is("host init: painted, the connect message, OK disabled", Log,
		V{"post 15", "list [CONNECT 9600]  colour " + std::to_string(0x40FFFF), "enable 1 0"});
	Check("host init: the connect message cleared", NullModemDialogs::ConnectText[0] == 0);

	// Again: no defaults; no map file: no preview, nothing posted.
	Fresh();
	Drop_Previews();
	rules.CaptureTheFlag = false;
	config.AIPlayers = 4;
	EventClass::SpecialFlags = 0x10;
	::MultiMission * const kept = session.MultiMission.Items[0];
	session.MultiMission.Items[0] = session.MultiMission.Items[2]; // gone.map
	Game::RequiredCD = -2;
	Presses = {0x5AE}; // Choose_Scenario's box
	std::strcpy(session.ScenarioFilename, "gone.map"); // a failed choice keeps the name it found
	host.InitDialog();
	session.MultiMission.Items[0] = kept;
	Check("host init: again, no defaults", config.AIPlayers == 4 && EventClass::SpecialFlags == 0);
	Check("host init: again, no preview", ModemLobby::Preview == nullptr && !Has(Log, "post 15") && Has(Log, "enable 1 0"));
	rules.CaptureTheFlag = false;
}

// --- 0x5B49B0 --------------------------------------------------------------------

void TestGuestDialog()
{
	Maps();
	SessionClass & session = SessionClass::Instance;
	// No dialog: false, nothing else.
	Fresh();
	ModemGuest guest;
	TemplateMissing = true;
	Check("guest dialog: none", !guest.Dialog() && guest.Window == nullptr && guest.Result == -1
		&& Link->Packets.empty() && Log.size() == 0);
	// The host stays quiet: the wait times out (the box): false, no
	// sign-off.
	Fresh();
	Step = 100;
	Presses = {0x5AE};
	guest.HostColor = 3;
	guest.unknown_10 = 0;
	Check("guest dialog: timed out", !guest.Dialog() && guest.Result == -1);
	Check("guest dialog: set up", guest.Window == Dialog && SetupValue == reinterpret_cast<std::intptr_t>(&guest)
		&& guest.unknown_10 == 10000 && guest.Timeout == 0x4B0 && guest.HostColor == -1 && guest.HostCountry == -1
		&& guest.HostName[0] == 0 && guest.RulesCRC == Rules_INI_CRC() && guest.ArtCRC == Art_INI_CRC()
		&& guest.AICRC == AI_INI_CRC());
	Check("guest dialog: timed out, the box", Has(Texts, "1456 " + Load("TXT_SYSTEM_NOT_RESPONDING", Guest, 0x56F)));
	Check("guest dialog: opened and ended", !Log.empty() && Log[0] == "dialog 242" && Has(Log, "end setup"));
	bool signedOff = false;
	for (std::vector<unsigned char> const & p : Link->Packets) {
		signedOff = signedOff || U32(p, 0) == 0x66;
	}
	Check("guest dialog: timed out, no sign-off", !signedOff && session.InLobby);
	// The go comes with the map here: started, true.
	Fresh();
	Map_Here();
	Step = 20;
	Link->Replies.push_back(Packet(Go(0x67, 100)));
	Check("guest dialog: started", guest.Dialog() && guest.Result == 1 && NodeNameType::Array.Count == 2);
	Clear_Nodes();
	// Cancelled while it runs (Result 2): signed off, false.
	Fresh();
	Step = 20;
	Extra = [&guest] {
		if (Callbacks == 2) {
			guest.Result = 2;
		}
	};
	Check("guest dialog: cancelled", !guest.Dialog() && guest.Result == 2);
	Check("guest dialog: cancelled, signed off", !Link->Packets.empty() && U32(Link->Packets.back(), 0) == 0x66);
	Extra = nullptr;
}

// --- 0x5B77E0 --------------------------------------------------------------------

void TestHostDialog()
{
	Maps();
	SessionClass & session = SessionClass::Instance;
	Fresh();
	ModemHost host;
	TemplateMissing = true;
	Check("host dialog: none", !host.Dialog() && host.Window == nullptr && ModemHost::Active == nullptr
		&& Link->Packets.empty());
	// The guest stays quiet: timed out, false; Active while it ran.
	Fresh();
	Step = 100;
	Presses = {0x5AE};
	ModemHost * seen = nullptr;
	Extra = [&seen] {
		if (seen == nullptr) {
			seen = ModemHost::Active;
		}
	};
	host.GuestJoined = true;
	host.GuestColor = 3;
	Check("host dialog: timed out", !host.Dialog() && host.Result == -1 && seen == &host
		&& ModemHost::Active == nullptr);
	Check("host dialog: set up", host.Window == Dialog && SetupValue == reinterpret_cast<std::intptr_t>(&host)
		&& host.GuestResponseTime == 10000 && host.Timeout == 0x4B0 && !host.GuestJoined && host.GuestColor == -1
		&& host.GuestCountry == -1 && host.RulesCRC == Rules_INI_CRC() && host.AICRC == AI_INI_CRC());
	Check("host dialog: opened and ended", !Log.empty() && Log[0] == "dialog 241" && Has(Log, "end setup")
		&& !Has(Log, "show 0"));
	// Started (Result 1; no answer from the guest: Start_Game still true
	// after 1,200 ticks): hidden, true.
	Fresh();
	Step = 20;
	Extra = [&host] {
		if (Callbacks == 2) {
			host.Result = 1;
		}
	};
	Check("host dialog: started", host.Dialog() && host.Result == 1 && ModemHost::Active == nullptr);
	// Shown first by FocusOnWindow (SW_SHOWNORMAL).
	Check_Is("host dialog: started, hidden", Shows(), V{"show 1", "show 0"});
	Clear_Nodes();
	// Started, the guest lacks the map (0x73): shown again, then
	// cancelled: signed off, false.
	Fresh();
	Step = 20;
	Presses = {0x5AE};
	Extra = [&host] {
		if (Callbacks == 2) {
			host.Result = 1;
		} else if (Callbacks == 3) {
			Link->Replies.push_back(Command(0x73));
		} else if (Has(Log, "show 5") && host.Result < 0) {
			host.Result = 2;
		}
	};
	Check("host dialog: refused, cancelled", !host.Dialog() && host.Result == 2);
	Check_Is("host dialog: refused, shown again", Shows(), V{"show 1", "show 0", "show 5"});
	Check("host dialog: cancelled, signed off", !Link->Packets.empty() && U32(Link->Packets.back(), 0) == 0x66);
	Extra = nullptr;
	Clear_Nodes();
	session.InLobby = false;
}

// The hidden surface's stand-in.
struct Target : BSurface
{
	Target() : BSurface(32, 20) {}
	bool Fill(unsigned) override { return true; }
	bool CopyFromWhole(Surface *, bool, bool) override { return true; }
};

} // namespace

int main()
{
	TestInitializers(); // before anything fills the lists
	mkdir("w22m_modem.d", 0755);
	if (chdir("w22m_modem.d") != 0) {
		std::printf("FAIL chdir\n");
		return 1;
	}
	RulesClass::Instance = new RulesClass;
	ScenarioClass::Instance = new ScenarioClass;
	static CCINIClass rulesIni; // the CRCs the dialogs keep read from it (empty)
	CCINIClass::INI_Rules = &rulesIni;
	Drawing::RenderWidth = 640;
	Drawing::RenderHeight = 480;
	Drawing::RedShiftLeft = 11;
	Drawing::RedShiftRight = 3;
	Drawing::GreenShiftLeft = 5;
	Drawing::GreenShiftRight = 2;
	Drawing::BlueShiftLeft = 0;
	Drawing::BlueShiftRight = 3;
	Platform::DirectDraw = &directDraw;
	DSurface::WindowedMode = true;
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
	CallBackProbe::Probe callback{[]() { On_Callback(); }};
	Link = new Recorder(4, 4, 700, 0x1234, 2, 3, 60, 0);
	Link->Init();
	NullModemClass & modem = NullModemClass::Instance;
	modem.Connection = Link;
	modem.Connected = 1;
	// NullModemClass::Service reads through the serial port object
	// unchecked (FIX NullModemServiceUnready guards it): one with no port.
	WinModemClass * const serialPort = WinModemClass::Instance == nullptr ? new WinModemClass : nullptr;
	if (serialPort != nullptr) {
		WinModemClass::Instance = serialPort;
	}

	TestShowOptions();
	TestGuestMessages();
	TestReceivePreview();
	TestMapDialog();
	TestSelectMap();
	TestShowMapPreview();
	TestHostInit();
	TestGuestDialog();
	TestHostDialog();

	Clear_Nodes();
	Drop_Previews();
	if (serialPort != nullptr) {
		WinModemClass::Instance = nullptr;
		delete serialPort;
	}
	modem.Connected = 0;
	modem.Connection = nullptr;
	delete Link;
	DSurface::Hidden = savedHidden;
	Platform::DirectDraw = nullptr;
	if (chdir("..") != 0) {
		std::printf("FAIL chdir back\n");
		return 1;
	}
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
