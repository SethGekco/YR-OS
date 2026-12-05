// The LAN lobby's two dialog procedures pinned (wave 26c03), checked
// against the disassembly: NetShare::LAN_Dialog_Proc (0x5DDBD0) and
// NetShare::Host_Lobby_Proc (0x5DE520), on the stage of
// tests/w23d_stage.h (GetDlgItem answers 0x10000 + id). The paths
// tests/w24d_lobbyprocs_test.cpp runs (buttons, the observer choices, the
// games' list without packets, the name's guards, the tooltip, the
// sliders, cancel and start) are not repeated; here the others. The LAN
// dialog: its start (0x497) with the lists made again and the packets it
// broadcasts, a new name and a game's selection with theirs (the global
// channel with a real queue, nothing leaves the process; the clock stands
// still, so a countdown restarted does not run out), leave (RA2MD.INI in
// the test's own directory), the chat box, WM_PAINT, WM_DRAWITEM and
// 0x4EC. The host's lobby: the options' procedure first, WM_DESTROY with
// a progress window, WM_PAINT, the rows' combos through each of the three
// jump tables (the slots of rows other than this computer's, the options
// sent), a name combo, the tooltip texts (0x4E9) of a name, side and
// colour combo, the chat and 0x4EC. The host lobby's start (0x497) and its
// choice of map (0x5AA, a modal dialog over the whole lobby) are not run
// here. Expected values by hand from the disassembly.
// VERIFIES 0x5DDBD0
// VERIFIES 0x5DE520
#include "w23d_stage.h"

#include "file/rawfileclass.h"
#include "game/globals.h"
#include "ipx/commbufferclass.h"
#include "ipx/ipxglobalconnclass.h"
#include "ipx/ipxmanagerclass.h"
#include "ipx/modemlobby.h"
#include "lobby/lobbymain.h"
#include "lobby/lobbypackets.h"
#include "platform/time.h"
#include "platform/windowops.h"
#include "runtime/wstring.h"
#include "session/netsharequery.h"
#include "session/nodenametype.h"
#include "session/sessionclass.h"
#include "text/stringtable.h"
#include "ui/dialogshims.h"
#include "ui/gdlgsupp.h"
#include "ui/netshare.h"
#include "ui/ownerdraw.h"
#include "ui/progressscreenclass.h"

#include <sys/stat.h>
#include <unistd.h>

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <map>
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

void * const Dialog = &W23dStage::Windows[1];

// What the stage's controls answer.
std::u16string NameText;
std::u16string ChatText;
std::intptr_t Selected = -1;
std::map<int, std::intptr_t> Checks;   // BM_GETCHECK by control id
std::map<int, std::intptr_t> ItemData; // CB_GETITEMDATA by control id (CB_GETCURSEL answers 0)
std::vector<std::u16string> Texts;

int Id_Of(void * window)
{
	return static_cast<int>(reinterpret_cast<std::uintptr_t>(window)) - 0x10000;
}

void Copy_Text(std::u16string const & text, std::uintptr_t room, std::intptr_t to)
{
	std::u16string const cut = text.substr(0, room - 1);
	std::memcpy(reinterpret_cast<void *>(to), cut.c_str(), (cut.size() + 1) * sizeof(char16_t));
}

std::intptr_t Answer(void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	int const id = Id_Of(window);
	if (id == 0x541 && message == 0x4B3) {
		Copy_Text(NameText, wParam, lParam);
		return 0;
	}
	if (id == 0x540 && message == 0x4B3 && wParam > 0) {
		Copy_Text(ChatText, wParam, lParam);
		return 0;
	}
	if (message == 0x4B2) {
		Texts.emplace_back(reinterpret_cast<char16_t const *>(lParam));
		return 0;
	}
	if (id == 0x549 && message == 0x188) {
		return Selected;
	}
	if (message == 0xF0) {
		auto const found = Checks.find(id);
		return found != Checks.end() ? found->second : 0;
	}
	if (message == 0x150) {
		auto const found = ItemData.find(id);
		return found != ItemData.end() ? found->second : -1;
	}
	return 0;
}

void Fresh()
{
	W23dStage::Log.clear();
	Texts.clear();
}

// The messages logged to control `id`, in order.
std::vector<W23dStage::Call> To(int id)
{
	std::vector<W23dStage::Call> found;
	for (W23dStage::Call const & call : W23dStage::Calls('S')) {
		if (call.Window == W23dStage::Item(id)) {
			found.push_back(call);
		}
	}
	return found;
}

bool Is(W23dStage::Call const & call, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	return call.Message == message && call.WParam == wParam && call.LParam == lParam;
}

std::intptr_t Lan(unsigned message, std::uintptr_t wParam = 0, std::intptr_t lParam = 0)
{
	return NetShare::LAN_Dialog_Proc(Dialog, message, wParam, lParam);
}

std::intptr_t Lan_Command(int id, unsigned code)
{
	return Lan(0x111, static_cast<std::uintptr_t>(id) | (code << 16), reinterpret_cast<std::intptr_t>(W23dStage::Item(id)));
}

std::intptr_t Host(unsigned message, std::uintptr_t wParam = 0, std::intptr_t lParam = 0)
{
	return NetShare::Host_Lobby_Proc(Dialog, message, wParam, lParam);
}

std::intptr_t Host_Command(int id, unsigned code)
{
	return Host(0x111, static_cast<std::uintptr_t>(id) | (code << 16), reinterpret_cast<std::intptr_t>(W23dStage::Item(id)));
}

// The clock stands still.
unsigned Still_Time()
{
	return 0x40000;
}

// The global channel with a real queue (no socket: nothing is sent on).
struct Channel
{
	IPXGlobalConnClass Global{16, 4, 0x300, 0x1234, 0x5555};

	Channel()
	{
		Global.Init();
		IPXManagerClass & manager = IPXManagerClass::Instance;
		manager.GlobalChannel = &Global;
		manager.IPXStatus = 1;
		manager.Listening = 1;
	}
	~Channel()
	{
		IPXManagerClass & manager = IPXManagerClass::Instance;
		manager.GlobalChannel = nullptr;
		manager.IPXStatus = 0;
		manager.Listening = 0;
		manager.SendOverflows = 0;
	}

	int Queued() const { return Global.Queue->SendQueued; }

	// The lobby packet's bytes (the last 0x1C7 of the entry).
	char const * Data(int index) const
	{
		CommBufferClass::SendEntry const * const entry = Global.Queue->Get_Send(index);
		return entry != nullptr ? entry->Buffer + entry->BufLen - 0x1C7 : nullptr;
	}

	int Command(int index) const
	{
		char const * const data = Data(index);
		int value = -1;
		if (data != nullptr) {
			std::memcpy(&value, data, sizeof value);
		}
		return value;
	}
};

int Int_At(void const * base, int offset)
{
	int value;
	std::memcpy(&value, static_cast<unsigned char const *>(base) + offset, sizeof value);
	return value;
}

unsigned char Byte_At(void const * base, int offset)
{
	return static_cast<unsigned char const *>(base)[offset];
}

NodeNameType * Node(char16_t const * name)
{
	NodeNameType * const node = new NodeNameType();
	std::u16string const text(name);
	std::memcpy(node->Name, text.c_str(), (text.size() + 1) * sizeof(char16_t));
	return node;
}

std::vector<void *> Focused;
std::vector<void *> Validated;
std::vector<void *> Enumerated;

void TestLanStart()
{
	using namespace NetShare;
	SessionClass & session = SessionClass::Instance;
	Channel channel;
	DynamicVectorClass<NodeNameType *> & games = session.unknown_vector_2824;
	DynamicVectorClass<NodeNameType *> & players = session.unknown_vector_280C;
	games.AddItem(Node(u"Old game"));
	games.AddItem(Node(u"Other"));
	players.AddItem(Node(u"Old player"));
	NodeNameType::Array.AddItem(Node(u"Old lobby"));
	std::strcpy(session.Handle, "Joe");
	session.UniqueID = 0x5A5A;
	session.Color = 5;
	session.Color2 = -1;
	session.PlayerColor = 0;
	session.unknown_160 = 9;
	session.Config.MapDescription[0] = u'x';
	// The word the last packet left at +0x33 of the receive packet.
	int const stale = 0x11223344;
	std::memcpy(reinterpret_cast<unsigned char *>(&session.GlobalReceivePacket) + 0x33, &stale, sizeof stale);
	PlayerListMode = 3;
	OutsideGameLobby = false;
	Focused.clear();
	Fresh();

	Check("lan start: 0", Lan(0x497) == 0);
	Check("lan start: PlayerListMode 0, outside a game's lobby", PlayerListMode == 0 && OutsideGameLobby);
	std::vector<W23dStage::Call> const edit = To(0x541);
	Check("lan start: the name edit: 16, no ',', 0x4D1, the Handle", edit.size() == 4 && Is(edit[0], 0xC5, 0x10, 0)
		&& edit[1].Message == 0x4EB && edit[1].WParam == 0
		&& std::u16string(reinterpret_cast<char16_t const *>(edit[1].LParam)) == u"," && Is(edit[2], 0x4D1, 1, 0)
		&& edit[3].Message == 0x4B2 && edit[3].WParam == 0
		&& std::u16string(reinterpret_cast<char16_t const *>(edit[3].LParam)) == u"Joe");
	Check("lan start: the description emptied, the colour taken over", session.Config.MapDescription[0] == 0
		&& session.PlayerColor == 5 && session.unknown_160 == -1);
	Check("lan start: the lobby's list emptied", NodeNameType::Array.Count == 0);
	Check("lan start: one player, this computer", players.Count == 1
		&& std::u16string(players.Items[0]->Name) == u"Joe" && Int_At(players.Items[0], 0x34) == 0
		&& Byte_At(players.Items[0], 0x38) == 0);
	Check("lan start: the player's +0x39 the receive packet's +0x33 (quirk)",
		players.Count == 1 && Int_At(players.Items[0], 0x39) == stale);
	Check("lan start: one game, empty", games.Count == 1 && games.Items[0]->Name[0] == 0
		&& Byte_At(games.Items[0], 0x34) == 0 && Int_At(games.Items[0], 0x35) == 0);
	Check("lan start: two packets broadcast", channel.Queued() == 2);
	if (channel.Queued() == 2) {
		Check("lan start: announce (0) with the Handle", channel.Command(0) == 0
			&& std::strcmp(channel.Data(0) + 4, "Joe") == 0);
		Check("lan start: present (4), the id and the colour taken over", channel.Command(1) == 4
			&& std::strcmp(channel.Data(1) + 4, "Joe") == 0 && Int_At(channel.Data(1), 0x2F) == 0x5A5A
			&& Int_At(channel.Data(1), 0x33) == 5);
	}
	Check("lan start: the chat box focused", Focused == std::vector<void *>{W23dStage::Item(0x540)});
}

void TestLanName()
{
	using namespace NetShare;
	SessionClass & session = SessionClass::Instance;
	Channel channel;
	Platform::WindowEnabledHandler = [](void *) { return 1; };
	LobbyResult = 0;
	std::strcpy(session.Handle, "Joe");
	NameText = u"Bea";
	Fresh();
	Check("name: 0", Lan_Command(0x541, 0x300) == 0);
	Check("name: the Handle", std::strcmp(session.Handle, "Bea") == 0);
	// The announce countdown restarted by the start has not run out: only
	// the present packet.
	Check("name: present (4) with the new Handle", channel.Queued() == 1 && channel.Command(0) == 4
		&& std::strcmp(channel.Data(0) + 4, "Bea") == 0);
	Platform::WindowEnabledHandler = nullptr;
}

void TestLanSelection()
{
	using namespace NetShare;
	SessionClass & session = SessionClass::Instance;
	DynamicVectorClass<NodeNameType *> & games = session.unknown_vector_2824;
	games.AddItem(Node(u"Big game"));
	LobbyState = 0;
	OutsideGameLobby = true;
	PlayerListMode = 0;
	Game::NetworkText[0] = 0;
	{
		Channel channel;
		NodeNameType::Array.AddItem(Node(u"Host"));
		Selected = 1;
		Fresh();
		Check("selection: 0", Lan_Command(0x549, 1) == 0);
		Check("selection: the game and its name", PlayerListMode == 1 && std::u16string(Game::NetworkText) == u"Big game");
		Check("selection: the lobby's list emptied", NodeNameType::Array.Count == 0);
		Check("selection: changed, three packets", channel.Queued() == 3);
		if (channel.Queued() == 3) {
			Check("selection: announce, join the game, present", channel.Command(0) == 0 && channel.Command(1) == 2
				&& channel.Command(2) == 4 && std::strcmp(channel.Data(1) + 4, "Big game") == 0
				&& std::strcmp(channel.Data(2) + 4, "Bea") == 0);
		}
	}
	{
		Channel channel;
		NodeNameType::Array.AddItem(Node(u"Host"));
		Lan_Command(0x549, 1);
		Check("selection: the same, emptied, nothing sent", PlayerListMode == 1 && NodeNameType::Array.Count == 0
			&& channel.Queued() == 0);
		// Inside a game's lobby the selection is not taken: no change.
		OutsideGameLobby = false;
		Selected = 0;
		NodeNameType::Array.AddItem(Node(u"Host"));
		Lan_Command(0x549, 1);
		Check("selection: inside a game's lobby, emptied, nothing sent", PlayerListMode == 1
			&& NodeNameType::Array.Count == 0 && channel.Queued() == 0);
		// Another notification: the selection taken, nothing else.
		OutsideGameLobby = true;
		NodeNameType::Array.AddItem(Node(u"Host"));
		Fresh();
		Lan_Command(0x549, 3);
		Check("selection: code 3, taken only", PlayerListMode == 0 && Game::NetworkText[0] == 0
			&& NodeNameType::Array.Count == 1 && channel.Queued() == 0 && W23dStage::Calls('E').empty());
		DeleteNodes(NodeNameType::Array);
	}
	PlayerListMode = 0;
	Selected = -1;
	Game::NetworkText[0] = 0;
	DeleteNodes(games);
	DeleteNodes(session.unknown_vector_280C);
}

void TestLanOthers()
{
	using namespace NetShare;
	// Leave: the observer mode saved in RA2MD.INI.
	Game::ObserverMode = 1;
	LobbyResult = 0;
	Check("leave: 0", Lan_Command(0x5C0, 0) == 0);
	Check("leave: 0x5C0", LobbyResult == 0x5C0);
	std::string ini;
	if (std::FILE * const file = std::fopen("RA2MD.INI", "rb")) {
		char buffer[512];
		std::size_t got;
		while ((got = std::fread(buffer, 1, sizeof buffer, file)) > 0) {
			ini.append(buffer, got);
		}
		std::fclose(file);
	}
	Check("leave: ObserverMode=1 written", ini.find("[MultiPlayer]") != std::string::npos
		&& ini.find("ObserverMode=1") != std::string::npos);
	RawFileClass("RA2MD.INI").DeleteFile();
	LobbyResult = 0;
	Game::ObserverMode = 0;

	// The chat box: its text fitted (WM_GETTEXTLENGTH to the control in
	// lParam); an entered line (0x501) taken from the box and the box
	// emptied, the dialog repainted (a line of two characters goes no
	// further).
	Fresh();
	Check("chat: 0", Lan_Command(0x540, 0x300) == 0);
	std::vector<W23dStage::Call> chat = To(0x540);
	Check("chat: fitted only", chat.size() == 1 && Is(chat[0], 0x0E, 0, 0) && W23dStage::Calls('I').empty());
	Fresh();
	ChatText = u"hi";
	Check("chat: 0x501, 0", Lan_Command(0x540, 0x501) == 0);
	chat = To(0x540);
	std::vector<W23dStage::Call> const repainted = W23dStage::Calls('I');
	Check("chat: 0x501, the line taken and the box emptied", chat.size() == 3 && Is(chat[0], 0x0E, 0, 0)
		&& chat[1].Message == 0x4B3 && chat[1].WParam == 0x6F && chat[2].Message == 0x4B2
		&& Texts == std::vector<std::u16string>{u""});
	Check("chat: 0x501, the dialog repainted", repainted.size() == 1 && repainted[0].Window == Dialog
		&& repainted[0].WParam == 1);

	// WM_PAINT: the dialog validated (Paint and the fade-out do nothing
	// for a dialog OwnerDraw does not keep).
	Validated.clear();
	Check("lan paint: 0", Lan(0xF) == 0);
	Check("lan paint: validated", Validated == std::vector<void *>{Dialog});
	Check("lan draw item: 1", Lan(0x2B, 0, 0) == 1); // DrawItem returns at once without the screens
	Enumerated.clear();
	Check("lan 0x4EC: 0", Lan(0x4EC) == 0);
	Check("lan 0x4EC: the children told", Enumerated == std::vector<void *>{Dialog});
	Check("lan: messages without a case 0", Lan(0x10) == 0 && Lan(0x2C) == 0 && Lan(0x4DA) == 0 && Lan(0x4ED) == 0);
	Check("lan: ids without a case 0", Lan_Command(0x542, 0) == 0 && Lan_Command(0x6CF, 0) == 0
		&& Lan_Command(0x761, 0) == 0);
}

void TestHostMessages()
{
	using namespace NetShare;
	SessionClass & session = SessionClass::Instance;
	LobbyLaunched = false;

	// The options' procedure first: a check box it reads.
	session.Config.BridgeDestruction = false;
	Checks[0x624] = 1;
	Fresh();
	Check("host options: 0", Host_Command(0x624, 0) == 0);
	Check("host options: the options' procedure ran", session.Config.BridgeDestruction);
	Checks.clear();

	// WM_DESTROY: the progress window gone.
	ProgressScreenClass & progress = ProgressScreenClass::Instance;
	char window = 0;
	progress.hWnd = &window;
	Check("host destroy: 0", Host(0x2) == 0);
	Check("host destroy: the progress window cleared", progress.hWnd == nullptr);

	ModemLobby::Preview = nullptr;
	Validated.clear();
	Check("host paint: 0", Host(0xF) == 0);
	Check("host paint: validated", Validated == std::vector<void *>{Dialog});
	Check("host draw item: 1", Host(0x2B, 0, 0) == 1);
	Enumerated.clear();
	Check("host 0x4EC: 0", Host(0x4EC) == 0);
	Check("host 0x4EC: the children told", Enumerated == std::vector<void *>{Dialog});
	Check("host: messages without a case 0", Host(0x3) == 0 && Host(0x10) == 0 && Host(0x83) == 0 && Host(0x85) == 0
		&& Host(0x113) == 0 && Host(0x116) == 0 && Host(0x498) == 0 && Host(0x4EA) == 0);

	// The chat through the ids' jump table.
	Fresh();
	ChatText = u"hi";
	Check("host chat: 0x501, 0", Host_Command(0x540, 0x501) == 0);
	std::vector<W23dStage::Call> const repainted = W23dStage::Calls('I');
	Check("host chat: the line taken, the dialog repainted", To(0x540).size() == 3 && repainted.size() == 1
		&& repainted[0].Window == Dialog && repainted[0].WParam == 1);
}

void TestHostCombos()
{
	using namespace NetShare;
	SessionClass & session = SessionClass::Instance;
	AISlotsStruct & slots = session.Config.AISlots;
	NodeNameType ai;
	NodeNameType * const savedEasy = EasyAISlot;
	EasyAISlot = &ai;
	session.OwnRow = 1;
	for (NodeNameType *& node : session.PlayerRowNodes) {
		node = &ai;
	}
	LobbyLaunched = false;
	session.Config.GameSpeed = 3;

	// Each: the change taken (a row other than this computer's: its slot),
	// then the options sent (forced: the copy of the speed taken) and the
	// rows shown.
	auto const run = [&](int id, std::intptr_t data) {
		ItemData.clear();
		ItemData[id] = data;
		SentGameSpeed = -1;
		OptionsSentTime = 0;
		return Host_Command(id, 1);
	};
	Check("combos: side 0x513, 0", run(0x513, 4) == 0);
	Check("combos: side 0x513, row 2's country, sent", slots.Countries[2] == 4 && SentGameSpeed == 3);
	run(0x6A1, 6);
	Check("combos: side 0x6A1 (row 0)", slots.Countries[0] == 6 && SentGameSpeed == 3);
	run(0x51F, 7); // through the ids' table
	Check("combos: side 0x51F", slots.Countries[GDlgSupp::RowOfControlA(0x51F)] == 7 && SentGameSpeed == 3);
	slots.Countries[1] = -5;
	run(0x510, 2);
	Check("combos: side 0x510 (row 1, this computer's: no slot)", slots.Countries[1] == -5 && SentGameSpeed == 3);
	run(0x524, 3);
	Check("combos: colour 0x524 (table)", slots.Colors[3] == 3 && SentGameSpeed == 3);
	run(0x6A2, 2);
	Check("combos: colour 0x6A2 (row 0)", slots.Colors[0] == 2 && SentGameSpeed == 3);
	run(0x6A5, 1);
	Check("combos: start 0x6A5 (row 2)", slots.Starts[2] == 1 && SentGameSpeed == 3);
	run(0x6AB, 0); // through the second table
	Check("combos: start 0x6AB", slots.Starts[GDlgSupp::RowOfControlC(0x6AB)] == 0 && SentGameSpeed == 3);
	run(0x774, 2);
	Check("combos: team 0x774", slots.Allies[GDlgSupp::RowOfControlD(0x774)] == 2 && SentGameSpeed == 3);
	run(0x76D, 1);
	Check("combos: team 0x76D (row 0)", slots.Allies[0] == 1 && SentGameSpeed == 3);
	// Ids between the cases: nothing.
	ItemData.clear();
	SentGameSpeed = -1;
	OptionsSentTime = 0;
	Fresh();
	Host_Command(0x529, 1);
	Host_Command(0x6A9, 1);
	Host_Command(0x6AC, 1);
	Host_Command(0x775, 1);
	Host_Command(0x419, 1);
	Host_Command(0x515, 1);
	Check("combos: ids between, nothing", SentGameSpeed == -1 && W23dStage::Calls('S').empty());

	// A name combo: its node taken (the selection's item) only while the
	// Handle is the network's name; the same node changes nothing.
	NodeNameType human;
	session.PlayerRowNodes[1] = &human;
	std::strcpy(session.Handle, "Bea");
	std::memcpy(Game::NetworkText, u"Ann", sizeof u"Ann");
	Fresh();
	Host_Command(0x412, 1);
	Check("name combo: not the network's name, nothing", W23dStage::Log.empty());
	std::memcpy(Game::NetworkText, u"Bea", sizeof u"Bea");
	ItemData[0x412] = reinterpret_cast<std::intptr_t>(&human);
	Fresh();
	Check("name combo: 0", Host_Command(0x412, 1) == 0);
	std::vector<W23dStage::Call> const asked = To(0x412);
	Check("name combo: the selection's item asked", asked.size() == 2 && Is(asked[0], 0x147, 0, 0)
		&& Is(asked[1], 0x150, 0, 0) && session.PlayerRowNodes[1] == &human);
	Game::NetworkText[0] = 0;
	session.Handle[0] = 0;

	// The tooltip texts: a name combo's item, a side, a colour.
	ItemData.clear();
	ItemData[0x413] = reinterpret_cast<std::intptr_t>(&human);
	ItemData[0x514] = 3;
	ItemData[0x51E] = -1;
	ItemData[0x524] = 1;
	auto const tooltip = [](int id, int value) {
		OwnerDraw::TooltipTextRequest request;
		request.Control = W23dStage::Item(id);
		request.Value = value;
		request.Text = u"old";
		std::intptr_t const answer = Host(0x4E9, 0, reinterpret_cast<std::intptr_t>(&request));
		std::u16string text = request.Text.PeekBuffer() != nullptr ? std::u16string(request.Text.PeekBuffer()) : u"";
		return answer == 1 ? text : std::u16string(u"(answer)");
	};
	Fresh();
	Check("tooltip: a name combo, the row's text", tooltip(0x413, 2) == u"MISSING:'STT:PlayerHuman'");
	Check("tooltip: the item asked by its index", To(0x413).size() == 1 && Is(To(0x413)[0], 0x150, 2, 0));
	Check("tooltip: a side", tooltip(0x514, 1) == u"MISSING:'STT:PlayerSideGermany'");
	Check("tooltip: a side of -1, empty", tooltip(0x51E, 1).empty());
	Check("tooltip: a colour", tooltip(0x524, 1) == u"MISSING:'STT:PlayerColorRed'");
	Check("tooltip: another control, empty", tooltip(0x5AA, 1).empty());
	ItemData.clear();

	for (NodeNameType *& node : session.PlayerRowNodes) {
		node = nullptr;
	}
	session.OwnRow = 0;
	EasyAISlot = savedEasy;
	slots = AISlotsStruct{};
	SentGameSpeed = -1;
	OptionsSentTime = 0;
}

} // namespace

int main()
{
	StringTable::Labels = new CSFLabel[1]; // a loaded table without labels, kept to the end
	StringTable::LabelCount = 0;
	StringTable::ValueCount = 0;
	StringTable::IsLoaded = true;
	TimeGetTimeHandler = &Still_Time;
	mkdir("w26c03_lobbyprocs.d", 0755);
	if (chdir("w26c03_lobbyprocs.d") != 0) {
		std::printf("FAIL chdir\n");
		return 1;
	}
	SessionClass::Instance.InLobby = true;
	W23dStage::Install();
	W23dStage::Answer = Answer;
	Platform::FocusHandler = [](void * window) -> void * {
		Focused.push_back(window);
		return nullptr;
	};
	Platform::ValidateRectHandler = [](void * window, void const * rect) {
		Validated.push_back(rect == nullptr ? window : nullptr);
		return 1;
	};
	Platform::EnumChildWindowsHandler = [](void * parent, Platform::EnumChildProc, std::intptr_t) {
		Enumerated.push_back(parent);
		return 1;
	};
	TestLanStart();
	TestLanName();
	TestLanSelection();
	TestLanOthers();
	TestHostMessages();
	TestHostCombos();
	Platform::ValidateRectHandler = nullptr;
	Platform::EnumChildWindowsHandler = nullptr;
	W23dStage::Remove();
	SessionClass::Instance.InLobby = false;
	NetShare::DeleteNodes(SessionClass::Instance.unknown_vector_2824);
	NetShare::DeleteNodes(SessionClass::Instance.unknown_vector_280C);
	NetShare::DeleteNodes(NodeNameType::Array);
	TimeGetTimeHandler = nullptr;
	if (chdir("..") != 0) {
		std::printf("FAIL chdir back\n");
		++failures;
	}
	rmdir("w26c03_lobbyprocs.d");
	if (failures != 0) {
		std::printf("%d failures\n", failures);
		return 1;
	}
	std::printf("all passed\n");
	return 0;
}
