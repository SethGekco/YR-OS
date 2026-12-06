// The host's game setup dialog's procedure (WOL::Host_Setup_Proc, the
// executable's 0x78F7F0, a dialog procedure in the ledger since wave 25b;
// wave 25a, with Fix_Tournament_Options 0x78F720) on the stage of tests/w23d_stage.h (GetDlgItem
// 0x10000 + id): the check boxes answer BM_GETCHECK from Checks, the
// sliders 0x400 from Positions, the chat box (0x540) its text, the combos
// are modelled (their items' data and selection), the chat output (0x53F)
// is a list box of tests/w20w_chatlist.h. The real callees run: the lobby's
// rows (nodes, placeholders), the maps (files of the test's directory,
// w25w_hostsetup.d, where Write_Settings also writes), the chat and
// utility objects of tests/w21w_fakes.h (the game start recorded), a game
// mode of the test, the map list answered from the game's callback (where
// its idle work 0x5E66F0 ends, through WOL::Pump). Expected values by hand
// from the disassembly.
// VERIFIES 0x78F7F0
// VERIFIES 0x78F720
#include "w24m_g1_standins.h"
#include "w24u_b_standins.h"
#include "runtime/fixes.h"
#include "w20w_chatlist.h"
#include "w20w_strings.h"
#include "w21w_fakes.h"
#include "w19l_callbackprobe.h"
#include "w23d_stage.h"

#include "drawing/drawing.h"
#include "file/rawfileclass.h"
#include "game/gameoptionsclass.h"
#include "game/globals.h"
#include "game/initialvalues.h"
#include "game/versionclass.h"
#include "graphics/surface.h"
#include "ipx/modemlobby.h"
#include "lobby/lobby.h"
#include "mapseed/mapseedclass.h"
#include "mpgamemode/mpgamemodeclass.h"
#include "platform/com.h"
#include "platform/sleep.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "platform/wintimer.h"
#include "rules/rulesclass.h"
#include "runtime/pending.h"
#include "runtime/wstring.h"
#include "scenario/previewclass.h"
#include "scenario/scenarioclass.h"
#include "session/multimission.h"
#include "session/netsharequery.h"
#include "session/nodenametype.h"
#include "session/sessionclass.h"
#include "session/wol.h"
#include "ui/dialogshims.h"
#include "ui/gdlgsupp.h"
#include "ui/netshare.h"
#include "ui/ownerdraw.h"
#include "ui/pcx.h"
#include "ui/progressscreenclass.h"
#include "ui/ui.h"
#include "wol/channelusers.h"
#include "wol/lists.h"
#include "wol/setupprocs.h"
#include "wol/sinkoptions.h"

#include <sys/stat.h>
#include <unistd.h>

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <functional>
#include <map>
#include <optional>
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

void * Item(int id)
{
	return W23dStage::Item(id);
}

int Id_Of(void * window)
{
	std::uintptr_t const value = reinterpret_cast<std::uintptr_t>(window);
	return value >= 0x10000 && value < 0x20000 ? static_cast<int>(value - 0x10000) : -0x10000;
}

// ---- the controls -------------------------------------------------------

std::map<int, std::intptr_t> Checks;    // BM_GETCHECK's answers
std::map<int, std::intptr_t> Positions; // the sliders' 0x400
std::u16string ChatText;                // the chat box's (0x540) text
std::set<int> Gone;                     // controls GetDlgItem does not find

struct Combo
{
	std::vector<std::intptr_t> Data;
	std::intptr_t Selected = -1;
};
std::map<int, Combo> Combos;

W20wChat::Box Output; // the chat output 0x53F

std::intptr_t Answer(void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	int const id = Id_Of(window);
	std::intptr_t const index = static_cast<std::intptr_t>(wParam);
	switch (message) {
	case 0xF0: { // BM_GETCHECK
		auto const found = Checks.find(id);
		return found != Checks.end() ? found->second : 0;
	}
	case 0x400: { // the slider's position
		auto const found = Positions.find(id);
		return found != Positions.end() ? found->second : 0;
	}
	case 0x0E: // WM_GETTEXTLENGTH
		return id == 0x540 ? static_cast<std::intptr_t>(ChatText.size()) : 0;
	case 0x4B3: // the wide text into lParam (at most wParam - 1 characters)
		if (id == 0x540 && wParam > 0) {
			std::size_t const n = std::min(ChatText.size(), static_cast<std::size_t>(wParam) - 1);
			auto * const out = reinterpret_cast<char16_t *>(lParam);
			std::copy(ChatText.begin(), ChatText.begin() + static_cast<std::ptrdiff_t>(n), out);
			out[n] = 0;
			return static_cast<std::intptr_t>(n);
		}
		return 0;
	default:
		break;
	}
	if (id < 0) {
		return 0;
	}
	Combo & combo = Combos[id];
	switch (message) {
	case 0x14B: // CB_RESETCONTENT
		combo.Data.clear();
		combo.Selected = -1;
		return 0;
	case 0x143: // CB_ADDSTRING
	case 0x4C2:
	case 0x4C1:
		combo.Data.push_back(0);
		return static_cast<std::intptr_t>(combo.Data.size()) - 1;
	case 0x151: // CB_SETITEMDATA
		if (index >= 0 && index < static_cast<std::intptr_t>(combo.Data.size())) {
			combo.Data[static_cast<std::size_t>(index)] = lParam;
		}
		return 0;
	case 0x146: // CB_GETCOUNT
		return static_cast<std::intptr_t>(combo.Data.size());
	case 0x150: // CB_GETITEMDATA
	case 0x199: // LB_GETITEMDATA
		return index >= 0 && index < static_cast<std::intptr_t>(combo.Data.size())
			? combo.Data[static_cast<std::size_t>(index)] : -1;
	case 0x147: // CB_GETCURSEL
	case 0x188: // LB_GETCURSEL
		return combo.Selected;
	case 0x14E: // CB_SETCURSEL
		combo.Selected = index;
		return index;
	default:
		return 0;
	}
}

void * Item_Of(void *, int id)
{
	if (id == 0x53F) {
		return &Output;
	}
	return Gone.count(id) != 0 ? nullptr : Item(id);
}

std::vector<void *> Focused;
void * On_Focus(void * window)
{
	Focused.push_back(window);
	return nullptr;
}

std::vector<void *> Validated;
int On_Validate(void * window, void const *)
{
	Validated.push_back(window);
	return 1;
}

// No client rectangle (zeros written, 0 answered): the frame drawn on the
// hidden surface goes no further (DisplayClass::UpdatePrimarySurface).
int Client_Rect(void *, LTRBStruct * rect)
{
	*rect = LTRBStruct{0, 0, 0, 0};
	return 0;
}

// The calls of `kind` to control `id` (any message when `message` is 0).
int Count(char kind, void * window, unsigned message = 0)
{
	int count = 0;
	for (W23dStage::Call const & call : W23dStage::Calls(kind)) {
		if (call.Window == window && (message == 0 || call.Message == message)) {
			++count;
		}
	}
	return count;
}

// The wParam of each `kind` call to `window` (and `message`, when not 0).
std::vector<std::uintptr_t> WParams(char kind, void * window, unsigned message = 0)
{
	std::vector<std::uintptr_t> values;
	for (W23dStage::Call const & call : W23dStage::Calls(kind)) {
		if (call.Window == window && (message == 0 || call.Message == message)) {
			values.push_back(call.WParam);
		}
	}
	return values;
}

std::vector<std::u16string> Printed()
{
	std::vector<std::u16string> texts;
	for (auto const & item : Output.Items) {
		texts.push_back(item.Text);
	}
	return texts;
}

std::vector<int> Colors()
{
	std::vector<int> colors;
	for (auto const & item : Output.Items) {
		colors.push_back(item.Color);
	}
	return colors;
}

// ---- the online objects ---------------------------------------------------

struct HostChat : W21w::Chat
{
	std::vector<std::vector<std::string>> Starts;
	long OPENYR_SYSTEM_CALL RequestGameStart(WOL::TUser * users) override
	{
		Starts.push_back(W21w::Names(users));
		return 0;
	}
};

HostChat * TheChat = nullptr;
W21w::NetUtil * TheNetUtil = nullptr;

// The options sent publicly since `from` (the chat object's record).
std::vector<std::string> Sent_From(std::size_t from)
{
	std::vector<std::string> sent;
	for (std::size_t i = from; i < TheChat->PublicOptions.size(); ++i) {
		sent.push_back(TheChat->PublicOptions[i]);
	}
	return sent;
}

// The game options among the sends (they start with a digit, the slot
// list with 'L', a row's message with 'O').
std::size_t Options_Sends(std::vector<std::string> const & sent)
{
	return static_cast<std::size_t>(std::count_if(sent.begin(), sent.end(),
		[](std::string const & text) { return !text.empty() && text[0] >= '0' && text[0] <= '9'; }));
}

bool Any_Starting(std::vector<std::string> const & sent, char first)
{
	for (std::string const & text : sent) {
		if (!text.empty() && text[0] == first) {
			return true;
		}
	}
	return false;
}

// ---- the game mode --------------------------------------------------------

struct Mode : MPGameModeClass
{
	bool Coop = false;      // slot 1
	bool Refuse = false;    // slot 5
	int Country = 4;        // slot 10
	int Team = 1;           // slot 11
	bool Computers = true;  // slot 16
	int First = 0;          // slot 17
	bool Observers = true;  // slot 47
	std::vector<std::string> Calls;

	void Reset()
	{
		Coop = false;
		Refuse = false;
		Country = 4;
		Team = 1;
		Computers = true;
		First = 0;
		Observers = true;
		Calls.clear();
		MPModeIndex = 1;
	}

	bool vt_entry_04() override { return Coop; }
	bool vt_entry_14(WideWstring * message) override
	{
		if (Refuse) {
			*message = WideWstring(u"no start");
		}
		return !Refuse;
	}
	void vt_entry_20() override { Calls.push_back("20"); }
	void vt_entry_24() override { Calls.push_back("24"); }
	int vt_entry_28() override { return Country; }
	int vt_entry_2C() override { return Team; }
	bool vt_entry_40() override { return Computers; }
	int FirstValidMapIndex() override { return First; }
	bool vt_entry_64() override { Calls.push_back("64"); return true; }
	bool vt_entry_68() override { Calls.push_back("68"); return true; }
	bool vt_entry_BC() override { return Observers; }
	void PopulateTeamDropdown(void *, DynamicVectorClass<MPTeam *> *, MPTeam *) override {}
	void DrawTeamDropdown(void *, DynamicVectorClass<MPTeam *> *, MPTeam *) override {}
	void PopulateTeamDropdownForPlayer(void *, int) override {}
	int RandomHumanCountryIndex() override { return 0; }
	bool StartingPositionsToHouseBaseCells(char) override { return false; }
	bool StartingPositionsToHouseBaseCells2(bool) override { return false; }
	bool AllyTeams() override { return false; }
	void CreateMPTeams(DynamicVectorClass<MPTeam *> *) override {}
	bool SpawnBaseUnits(HouseClass *, unsigned) override { return false; }
	bool GenerateStartingUnits(HouseClass *, int &) override { return false; }
};

Mode TheMode;

// ---- the lobby ----------------------------------------------------------

NodeNameType openSlot{}, closedSlot{}, easySlot{}, normalSlot{}, hardSlot{}, waitingSlot{}, observerSlot{};
NodeNameType me{}, alice{}, bob{}, carol{};

void Name(NodeNameType & node, char16_t const * name)
{
	std::memset(node.Name, 0, sizeof(node.Name));
	for (int i = 0; name[i] != 0 && i < 19; ++i) {
		node.Name[i] = static_cast<WideChar>(name[i]);
	}
}

// A player node: settled choices, the map there.
void Player(NodeNameType & node, char16_t const * name, int team)
{
	node = NodeNameType{};
	Name(node, name);
	node.Country = 1;
	node.InitialCountry = -1;
	node.Color = 2;
	node.InitialColor = -1;
	node.StartPoint = -1;
	node.InitialStartPoint = -1;
	node.Team = team;
	node.InitialTeam = -1;
	node.unknown_int_7F = 1;
}

void Placeholders()
{
	NetShare::OpenSlot = &openSlot;
	NetShare::ClosedSlot = &closedSlot;
	NetShare::EasyAISlot = &easySlot;
	NetShare::NormalAISlot = &normalSlot;
	NetShare::HardAISlot = &hardSlot;
	NetShare::WaitingSlot = &waitingSlot;
	NodeNameType::OpenObserverSlot = &observerSlot;
	Name(openSlot, u"Open");
	Name(closedSlot, u"Closed");
	Name(easySlot, u"Easy");
	Name(normalSlot, u"Normal");
	Name(hardSlot, u"Hard");
	Name(waitingSlot, u"Waiting");
	Name(observerSlot, u"Observer");
}

// The rows: `nodes` first, then open rows up to four, then closed.
void Rows(std::vector<NodeNameType *> const & nodes)
{
	SessionClass & session = SessionClass::Instance;
	for (int row = 0; row < 8; ++row) {
		std::size_t const at = static_cast<std::size_t>(row);
		session.PlayerRowNodes[row] = at < nodes.size() ? nodes[at] : row < 4 ? &openSlot : &closedSlot;
	}
	// The name combos hold their row's node.
	for (int row = 0; row < 8; ++row) {
		Combos[0x411 + row] = Combo{{reinterpret_cast<std::intptr_t>(session.PlayerRowNodes[row])}, 0};
	}
}

void Nodes(std::vector<NodeNameType *> const & nodes)
{
	NodeNameType::Array.Clear();
	for (NodeNameType * node : nodes) {
		NodeNameType::Array.AddItem(node);
	}
}

void Users(std::vector<WOL::TUser> const & users)
{
	WOL::Users.Clear();
	int at = 0;
	for (WOL::TUser const & user : users) {
		WOL::Users.Insert(user, at++);
	}
}

void Accept_All()
{
	for (WOL::GameSeat & seat : WOL::GameSeats) {
		seat.Accepted = 1;
		seat.Side = 0;
	}
}

// The team combos: the four letters and none, the selection their row's
// node's team.
void Team_Combos()
{
	for (int row = 0; row < 8; ++row) {
		Combos[0x76D + row] = Combo{{0, 1, 2, 3, -2}, -1};
	}
}

::MultiMission FourMap;
::MultiMission SixMap;

void WriteText(char const * name, char const * text)
{
	RawFileClass file(name);
	file.Open(FileAccessMode::Write);
	file.WriteBytes(text, static_cast<int>(std::strlen(text)));
	file.Close();
}

void Maps()
{
	SessionClass & session = SessionClass::Instance;
	session.MultiMission.Clear();
	std::strcpy(FourMap.FileName, "w25w_four.map");
	std::memcpy(FourMap.Description, u"Four", sizeof(u"Four"));
	std::strcpy(SixMap.FileName, "w25w_six.map");
	std::memcpy(SixMap.Description, u"Six", sizeof(u"Six"));
	session.MultiMission.AddItem(&FourMap);
	session.MultiMission.AddItem(&SixMap);
}

// ---- the stage --------------------------------------------------------------

std::optional<W20wChat::Scope> ChatBoxes;
void * Dialog = nullptr;

// A fresh stage with the host's dialog (0xC2) open, the session in an
// internet lobby in `phase`: this player (me, "host") in row 0 and alice in
// row 1, both users, every seat accepted, map 0 chosen.
void Fresh(int phase = 0)
{
	ChatBoxes.reset();
	W23dStage::Install();
	ChatBoxes.emplace();
	Output = W20wChat::Box{};
	Output.Rect = LTRBStruct{0, 0, 400, 100};
	W20wChat::Boxes() = {&Output};
	W23dStage::Answer = &Answer;
	Platform::DialogItemHandler = &Item_Of;
	Platform::FocusHandler = &On_Focus;
	Platform::ValidateRectHandler = &On_Validate;
	Platform::ClientRectHandler = &Client_Rect;
	Checks.clear();
	Positions.clear();
	ChatText.clear();
	Gone.clear();
	Combos.clear();
	Focused.clear();
	Validated.clear();
	Output.Items.clear();
	W20wChat::Log().clear();
	Team_Combos();
	Dialog = UI::BeginDialog(reinterpret_cast<char const *>(static_cast<std::uintptr_t>(0xC2)), &WOL::Host_Setup_Proc, 0);

	SessionClass & session = SessionClass::Instance;
	session.GameMode = 4;
	session.unknown_0C = 0;
	session.InLobby = true;
	session.MPGameMode = &TheMode;
	session.OwnRow = 0;
	session.MultiplayerObserver = 0;
	session.Config.ScenarioIndex = 0;
	session.Config.AIPlayers = 0;
	for (int slot = 0; slot < 8; ++slot) {
		session.Config.AISlots.Countries[slot] = -1;
		session.Config.AISlots.Colors[slot] = -1;
		session.Config.AISlots.Starts[slot] = -1;
		session.Config.AISlots.Allies[slot] = -1;
		session.Config.AISlots.Difficulties[slot] = -1;
	}
	std::strcpy(session.Handle, "host");
	std::memcpy(Game::NetworkText, u"host", sizeof(u"host"));
	TheMode.Reset();
	NetShare::Choose_Scenario(0);
	NetShare::ObserverRow = -1;
	Game::ObserverMode = 0;
	WOL::GamePhase = phase;
	WOL::GameStartSent = false;
	WOL::GameFlags = 0;
	WOL::GameTournament = 0;
	WOL::JoinLobbyNow = 0;
	std::memset(WOL::Channel.name, 0, sizeof(WOL::Channel.name));
	WOL::Channel.maxUsers = 8;
	NetShare::OptionsSentTime = 0;
	NetShare::OptionsForcePending = false;
	Player(me, u"host", 0);
	Player(alice, u"alice", 1);
	Nodes({&me, &alice});
	Rows({&me, &alice});
	Users({W21w::User("host", 0, 5, 0x0100007Fu), W21w::User("alice", 0, 6, 0x0200000Au)});
	Accept_All();
	TheChat->PublicOptions.clear();
	TheChat->Starts.clear();
	TheChat->Leaves = 0;
	TheNetUtil->Pings.clear();
	TheNetUtil->Averages = {{0x0100007Fu, 30}, {0x0200000Au, 40}, {0x0300000Au, 50}};
}

std::intptr_t Proc(unsigned message, std::uintptr_t wParam = 0, std::intptr_t lParam = 0)
{
	return WOL::Host_Setup_Proc(Dialog, message, wParam, lParam);
}

std::intptr_t Command(int id, unsigned code = 0)
{
	return Proc(0x111, static_cast<std::uintptr_t>(id) | static_cast<std::uintptr_t>(code) << 16,
		reinterpret_cast<std::intptr_t>(Item(id)));
}

bool Seats_Withdrawn()
{
	if (WOL::GameSeats[0].Accepted != 1) {
		return false;
	}
	for (int seat = 1; seat < 8; ++seat) {
		if (WOL::GameSeats[seat].Accepted != 0) {
			return false;
		}
	}
	return WOL::GameSeats[8].Accepted == 1;
}

bool Seats_Kept()
{
	for (WOL::GameSeat const & seat : WOL::GameSeats) {
		if (seat.Accepted != 1) {
			return false;
		}
	}
	return true;
}

// ---- the tests ------------------------------------------------------------

void TestPlainMessages()
{
	// WM_ERASEBKGND and WM_DRAWITEM are answered by UI::StandardWndProc
	// first (1): the procedure's own branches are not reached.
	Fresh();
	Check("erase: 1", Proc(0x14) == 1);
	// WM_NCHITTEST: StandardWndProc's tooltip, then the procedure's: the
	// tooltip control 0x695 given an empty text twice (nothing under the
	// mouse).
	W23dStage::Log.clear();
	Check("hit test: 0", Proc(0x84, 0, 0x00050005) == 0);
	Check("hit test: the tooltip's text twice", Count('S', Item(0x695), 0x4B2) == 2);
	// 0x49B: control wParam's text into lParam (0x4B3, 0x7F).
	ChatText = u"typed";
	char16_t buffer[0x80] = {};
	W23dStage::Log.clear();
	Check("0x49B: 0", Proc(0x49B, 0x540, reinterpret_cast<std::intptr_t>(buffer)) == 0);
	Check("0x49B: the text", std::u16string(buffer) == u"typed" && WParams('S', Item(0x540), 0x4B3)
		== std::vector<std::uintptr_t>{0x7F});
	// 0x4E9: a tooltip's text (none for no control): 1.
	OwnerDraw::TooltipTextRequest request;
	request.Text = WideWstring(u"stale");
	Check("0x4E9: 1", Proc(0x4E9, 0, reinterpret_cast<std::intptr_t>(&request)) == 1);
	Check("0x4E9: emptied", request.Text.Length() == 0);
	request.Control = Item(0x5A8);
	request.Value = -1;
	Proc(0x4E9, 0, reinterpret_cast<std::intptr_t>(&request));
	Check("0x4E9: no text for another control", request.Text.Length() == 0);
	// 0x4ED: hidden.
	W23dStage::Log.clear();
	Check("0x4ED: 0", Proc(0x4ED) == 0);
	Check("0x4ED: hidden", WParams('W', Dialog) == std::vector<std::uintptr_t>{0});
	// Other messages and commands: 0, nothing.
	W23dStage::Log.clear();
	Check("other: 0", Proc(0x4DC, 1, 2) == 0 && Command(0x5AB) == 0 && Command(0x5AB, 1) == 0);
	Check("other: nothing", W23dStage::Log.empty() && Seats_Kept());

	// WM_DESTROY: the preview deleted, the progress window forgotten.
	ProgressScreenClass & progress = ProgressScreenClass::Instance;
	char progressWindow = 0;
	ModemLobby::Preview = new PreviewClass;
	progress.hWnd = &progressWindow;
	Check("destroy: 0", Proc(0x2) == 0);
	Check("destroy: preview and progress window gone", ModemLobby::Preview == nullptr && !progress.HasWindow());
	Check("destroy: no preview, no window: 0", Proc(0x2) == 0);

	// WM_PAINT: validated; the preview's start points first (an empty
	// preview: validated there too). The standard procedure paints the
	// dialog's owner-draw element first and validates it too (the first
	// entry each time).
	Validated.clear();
	Check("paint: 0", Proc(0xF) == 0);
	Check("paint: validated", Validated == std::vector<void *>({Dialog, Dialog}));
	ModemLobby::Preview = new PreviewClass;
	Validated.clear();
	Proc(0xF);
	Check("paint, a preview: its start points", Validated == std::vector<void *>({Dialog, Dialog, Dialog}));
	delete ModemLobby::Preview;
	ModemLobby::Preview = nullptr;
	// The random map's preview only with no map chosen.
	MapSeedClass::Instance.Preview = new PreviewClass;
	Validated.clear();
	Proc(0xF);
	Check("paint, a map chosen: not the random map's", Validated == std::vector<void *>({Dialog, Dialog}));
	SessionClass::Instance.Config.ScenarioIndex = -1;
	Validated.clear();
	Proc(0xF);
	Check("paint, no map: the random map's", Validated == std::vector<void *>({Dialog, Dialog, Dialog}));
	delete MapSeedClass::Instance.Preview;
	MapSeedClass::Instance.Preview = nullptr;
	SessionClass::Instance.Config.ScenarioIndex = 0;
	// The progress window drawn (nothing to draw here).
	progress.hWnd = &progressWindow;
	Validated.clear();
	Proc(0xF);
	Check("paint, the progress window: validated", Validated == std::vector<void *>({Dialog, Dialog}) && progress.HasWindow());
	progress.ClearWindow();
}

void TestOptionBoxes()
{
	GameOptionsType & config = SessionClass::Instance.Config;
	struct Box
	{
		int Id;
		bool GameOptionsType::*Option;
		bool Withdraws;
	};
	Box const boxes[] = {
		{0x3E8, &GameOptionsType::MCVRedeploy, true},
		{0x54D, &GameOptionsType::Crates, true},
		{0x551, &GameOptionsType::MultiEngineer, true},
		{0x596, &GameOptionsType::HarvesterTruce, true},
		{0x597, &GameOptionsType::AlliesAllowed, true},
		{0x599, &GameOptionsType::FogOfWar, true},
		{0x624, &GameOptionsType::BridgeDestruction, true},
		{0x69A, &GameOptionsType::SWAllowed, false},
		{0x69D, &GameOptionsType::BuildOffAlly, false},
	};
	for (Box const & box : boxes) {
		char what[64];
		Fresh();
		config.*box.Option = false;
		Checks[box.Id] = 1;
		Check("option box: 0", Command(box.Id) == 0);
		std::snprintf(what, sizeof what, "option box %X: checked, read", box.Id);
		Check(what, config.*box.Option);
		std::snprintf(what, sizeof what, "option box %X: acceptance", box.Id);
		Check(what, box.Withdraws ? Seats_Withdrawn() && Count('E', Item(0x59F)) == 1 : Seats_Kept());
		Accept_All();
		Checks[box.Id] = 2; // only 1 counts as checked
		Command(box.Id);
		std::snprintf(what, sizeof what, "option box %X: not 1, cleared", box.Id);
		Check(what, !(config.*box.Option));
		// After the game starts: nothing read.
		Fresh(1);
		config.*box.Option = false;
		Checks[box.Id] = 1;
		Command(box.Id);
		std::snprintf(what, sizeof what, "option box %X: game started, nothing", box.Id);
		Check(what, !(config.*box.Option) && Seats_Kept());
	}

	// Bases (0x54B): checked sets them; unchecked clears the short game
	// too (its box unchecked).
	Fresh();
	config.Bases = false;
	config.ShortGame = true;
	Checks[0x54B] = 1;
	Command(0x54B);
	Check("bases checked", config.Bases && config.ShortGame && Count('S', Item(0x54E), 0xF1) == 0 && Seats_Withdrawn());
	Fresh();
	config.Bases = true;
	config.ShortGame = true;
	Command(0x54B);
	Check("bases unchecked: no short game", !config.Bases && !config.ShortGame
		&& WParams('S', Item(0x54E), 0xF1) == std::vector<std::uintptr_t>{0} && Seats_Withdrawn());
	// The short game (0x54E) on sets bases (their box checked).
	Fresh();
	config.Bases = false;
	config.ShortGame = false;
	Checks[0x54E] = 1;
	Command(0x54E);
	Check("short game on: bases", config.ShortGame && config.Bases
		&& WParams('S', Item(0x54B), 0xF1) == std::vector<std::uintptr_t>{1} && Seats_Withdrawn());
	Fresh();
	config.Bases = true;
	Checks[0x54E] = 1;
	Command(0x54E);
	Check("short game on, bases on: no check", config.ShortGame && Count('S', Item(0x54B), 0xF1) == 0);
	Fresh();
	config.ShortGame = true;
	config.Bases = false;
	Command(0x54E);
	Check("short game off", !config.ShortGame && !config.Bases && Count('S', Item(0x54B), 0xF1) == 0
		&& Seats_Withdrawn());
}

void TestSliders()
{
	GameOptionsType & config = SessionClass::Instance.Config;
	auto const set = [] {
		Positions[0x54F] = 7;
		Positions[0x402] = 5000;
		Positions[0x529] = 2;
		Positions[0x732] = 3;
	};
	// A slider let go (SB_ENDSCROLL) before the game starts: the three read
	// and the acceptance withdrawn, then read again (the main switch).
	Fresh();
	set();
	Check("slider let go: 0", Proc(0x114, 8, reinterpret_cast<std::intptr_t>(Item(0x54F))) == 0);
	Check("slider let go: read", config.UnitCount == 7 && config.Money == 5000 && config.GameSpeed == 4);
	Check("slider let go: read twice", Count('S', Item(0x54F), 0x400) == 2 && Count('S', Item(0x402), 0x400) == 2
		&& Count('S', Item(0x529), 0x400) == 2 && Seats_Withdrawn());
	// Moving (SB_THUMBTRACK): read once, the acceptance kept.
	Fresh();
	set();
	Proc(0x114, 5, reinterpret_cast<std::intptr_t>(Item(0x402)));
	Check("slider moving: read once", config.Money == 5000 && Count('S', Item(0x402), 0x400) == 1 && Seats_Kept());
	// Let go with the money slider missing: the first read passes it over,
	// the second asks the missing control (0).
	Fresh();
	set();
	Gone = {0x402};
	config.Money = 1234;
	Proc(0x114, 8, reinterpret_cast<std::intptr_t>(Item(0x54F)));
	Check("slider let go, one missing: read through no control once", config.Money == 0
		&& Count('S', nullptr, 0x400) == 1 && Count('S', Item(0x54F), 0x400) == 2);
	// The campaign difficulty slider (0x732), vertical or horizontal.
	Fresh();
	set();
	GameOptionsClass::Instance.CampDifficulty = 0;
	config.UnitCount = 0;
	Proc(0x115, 5, reinterpret_cast<std::intptr_t>(Item(0x732)));
	Check("difficulty slider: read alone", GameOptionsClass::Instance.CampDifficulty == 3 && config.UnitCount == 0);
	GameOptionsClass::Instance.CampDifficulty = 0;
	Proc(0x114, 8, reinterpret_cast<std::intptr_t>(Item(0x732)));
	Check("difficulty slider let go: the three first", GameOptionsClass::Instance.CampDifficulty == 3
		&& config.UnitCount == 7 && Count('S', Item(0x54F), 0x400) == 1 && Seats_Withdrawn());
	// WM_VSCROLL of another slider: the three read.
	Fresh();
	set();
	Proc(0x115, 5, reinterpret_cast<std::intptr_t>(Item(0x529)));
	Check("vertical scroll: the three", config.GameSpeed == 4 && Count('S', Item(0x529), 0x400) == 1);
	// After the game starts: nothing.
	Fresh(1);
	set();
	config.UnitCount = 0;
	GameOptionsClass::Instance.CampDifficulty = 0;
	Proc(0x114, 8, reinterpret_cast<std::intptr_t>(Item(0x54F)));
	Proc(0x115, 8, reinterpret_cast<std::intptr_t>(Item(0x732)));
	Check("sliders, game started: nothing", config.UnitCount == 0 && GameOptionsClass::Instance.CampDifficulty == 0
		&& Count('S', Item(0x54F), 0x400) == 0 && Seats_Kept());
	GameOptionsClass::Instance.CampDifficulty = 0;
}

void TestCombos()
{
	SessionClass & session = SessionClass::Instance;
	// A row's name combo (0x411 .. 0x418) changed: the row's node from it
	// (mode 2) on this player's own name only.
	Fresh();
	Combos[0x412] = Combo{{reinterpret_cast<std::intptr_t>(&closedSlot)}, 0};
	Check("name combo: 0", Command(0x412, 1) == 0);
	Check("name combo: the row's node", session.PlayerRowNodes[1] == &closedSlot);
	Fresh();
	Combos[0x413] = Combo{{reinterpret_cast<std::intptr_t>(&closedSlot)}, 0};
	std::memcpy(Game::NetworkText, u"other", sizeof(u"other"));
	Command(0x413, 1);
	Check("name combo, another name: nothing", session.PlayerRowNodes[2] == &openSlot);
	std::memcpy(Game::NetworkText, u"host", sizeof(u"host"));
	Command(0x413, 2);
	Check("name combo, another notification: nothing", session.PlayerRowNodes[2] == &openSlot);
	Fresh(1);
	Combos[0x413] = Combo{{reinterpret_cast<std::intptr_t>(&closedSlot)}, 0};
	Command(0x413, 1);
	Check("name combo, game started: nothing", session.PlayerRowNodes[2] == &openSlot);

	// The side, colour, start and team combos: the change handled, the
	// options sent (forced) and the rows refreshed.
	int const ids[] = {0x510, 0x513, 0x514, 0x51E, 0x51F, 0x520, 0x521, 0x6A1, 0x522, 0x523, 0x524, 0x525, 0x526,
		0x527, 0x528, 0x6A2, 0x6A3, 0x6A4, 0x6A5, 0x6A6, 0x6A7, 0x6A8, 0x6AA, 0x6AB, 0x76D, 0x76E, 0x76F, 0x770,
		0x771, 0x772, 0x773, 0x774};
	for (int const id : ids) {
		Fresh();
		std::size_t const from = TheChat->PublicOptions.size();
		Command(id, 1);
		char what[64];
		std::snprintf(what, sizeof what, "combo %X: the options sent", id);
		Check(what, Sent_From(from).size() == 1);
		Fresh();
		Command(id, 0);
		Command(id, 9);
		std::snprintf(what, sizeof what, "combo %X: another notification, nothing", id);
		Check(what, TheChat->PublicOptions.empty());
		Fresh(1);
		Command(id, 1);
		std::snprintf(what, sizeof what, "combo %X: game started, nothing", id);
		Check(what, TheChat->PublicOptions.empty());
	}
	// The own side combo (0x6A1, row 0: GDlgSupp::RowOfControlA) sets this
	// player's country.
	Fresh();
	Combos[0x6A1] = Combo{{3}, 0};
	Command(0x6A1, 1);
	Check("side combo: the country", me.Country == 3);
	// The own team combo (0x76D) sets this player's team.
	Fresh();
	Combos[0x76D] = Combo{{2}, 0};
	Command(0x76D, 1);
	Check("team combo: the team", me.Team == 2);
	// Ids between the groups: nothing.
	for (int const id : {0x511, 0x512, 0x515, 0x51D, 0x529, 0x6A0, 0x6A9, 0x6AC, 0x76C, 0x775}) {
		Fresh();
		Command(id, 1);
		char what[64];
		std::snprintf(what, sizeof what, "id %X: nothing", id);
		Check(what, TheChat->PublicOptions.empty());
	}
}

void TestTimer()
{
	// The ping timer on this player's own name: the users' pings sent and
	// asked for again.
	Fresh();
	Check("timer: 0", Proc(0x113, 0x14AF8) == 0);
	Check("timer: the pings sent", TheChat->PublicOptions == std::vector<std::string>{"P2,host,30,alice,40"});
	Check("timer: asked for", TheNetUtil->Pings == std::vector<std::string>({"127.0.0.1/1000", "10.0.0.2/1000"}));
	// After the game starts: nothing (Send_User_Pings stops too).
	Fresh(1);
	Proc(0x113, 0x14AF8);
	Check("timer, game started: nothing", TheChat->PublicOptions.empty() && TheNetUtil->Pings.empty());
	// Another name, another timer: nothing.
	Fresh();
	std::memcpy(Game::NetworkText, u"other", sizeof(u"other"));
	Proc(0x113, 0x14AF8);
	std::memcpy(Game::NetworkText, u"host", sizeof(u"host"));
	Proc(0x113, 0x14AF7);
	Check("timer, another name or timer: nothing", TheChat->PublicOptions.empty() && TheNetUtil->Pings.empty());
}

void TestChat()
{
	// The chat box's line entered (0x501): sent to the channel and shown.
	Fresh();
	ChatText = u"hello";
	Check("chat line: 0", Command(0x540, 0x501) == 0);
	Check("chat line: shown", Printed() == std::vector<std::u16string>{u"[host] hello"}
		&& Colors() == std::vector<int>{0x40FFFF} && Count('S', Item(0x540), 0x4B2) == 1);
	Fresh();
	ChatText = u"hello";
	Command(0x540, 0x400);
	Check("chat box, another notification: nothing", Printed().empty() && Count('S', Item(0x540), 0x4B2) == 0);
	// After the game starts too.
	Fresh(1);
	ChatText = u"late";
	Command(0x540, 0x501);
	Check("chat line, game started: shown", Printed() == std::vector<std::u16string>{u"[host] late"});

	// The action button (0x3ED): outside a channel, an empty line, a line.
	Fresh();
	ChatText = u"waves";
	Check("action: 0", Command(0x3ED) == 0);
	Check("action, no channel", Printed() == std::vector<std::u16string>{u"MISSING:'TXT_NOT_IN_CHAN'"}
		&& Focused == std::vector<void *>{Item(0x540)} && Count('S', Item(0x540), 0x4B2) == 1);
	Fresh();
	std::strcpy(WOL::Channel.name, "game");
	Command(0x3ED);
	Check("action, empty", Printed() == std::vector<std::u16string>{u"MISSING:'TXT_ENTER_MESSAGE'"});
	Fresh();
	std::strcpy(WOL::Channel.name, "game");
	ChatText = u"waves";
	Command(0x3ED);
	Check("action: shown", Printed() == std::vector<std::u16string>{u"host waves"} && Colors() == std::vector<int>{0x3050FF});
	std::memset(WOL::Channel.name, 0, sizeof(WOL::Channel.name));
}

void TestFindPage()
{
	// The find page (dialog 0xCF) run modally; its Cancel pressed by the
	// pump.
	Fresh();
	bool pressed = false;
	W23dStage::OnPump = [&pressed](int) {
		if (!pressed && W23dStage::Opened.back().Template == 0xCF) {
			pressed = true;
			W23dStage::Press(2);
		}
	};
	ScenarioClass::Instance->UserInputLocked = true;
	Unsorted::UserInputLocked = false;
	Check("find page: 0", Command(0x5C2) == 0);
	Check("find page: run and closed", pressed && W23dStage::Opened.back().Proc == &WOL::Find_Page_Proc
		&& UI::FindDialog(0xCF) == nullptr && UI::FindDialog(0xC2) == Dialog);
	Check("find page: input lock from the scenario", Unsorted::UserInputLocked);
	ScenarioClass::Instance->UserInputLocked = false;
	Unsorted::UserInputLocked = false;
	W23dStage::OnPump = nullptr;
}

void TestCancel()
{
	// After the game starts: nothing.
	Fresh(1);
	Check("cancel, game started: 0", Command(2) == 0);
	Check("cancel, game started: nothing", TheChat->Leaves == 0 && W23dStage::Destroyed.empty() && WOL::JoinLobbyNow == 0);
	// Before: the options saved, the preview deleted, the dialog closed and
	// hidden, the channel left.
	Fresh();
	std::remove("RA2MD.INI");
	ModemLobby::Preview = new PreviewClass;
	Check("cancel: 0", Command(2) == 0);
	Check("cancel: saved", RawFileClass("RA2MD.INI").Exists(false));
	Check("cancel: closed and hidden", ModemLobby::Preview == nullptr && W23dStage::Destroyed == std::vector<void *>{Dialog}
		&& UI::FindDialog(0xC2) == nullptr && WParams('W', Dialog) == std::vector<std::uintptr_t>{0});
	Check("cancel: the channel left", TheChat->Leaves == 1 && WOL::JoinLobbyNow == 1);
	std::remove("RA2MD.INI");
	WOL::JoinLobbyNow = 0;
}

// The start button pressed; the lines printed.
std::vector<std::u16string> Start()
{
	Output.Items.clear();
	Command(0x588);
	return Printed();
}

void TestStart()
{
	SessionClass & session = SessionClass::Instance;
	using P = std::vector<std::u16string>;
	// Already sent: the chat box focused, nothing more.
	Fresh();
	WOL::GameStartSent = true;
	Check("start, sent: nothing", Start().empty() && Focused == std::vector<void *>{Item(0x540)} && TheChat->Starts.empty());

	// One player apart from the observers.
	Fresh();
	alice.SpectatorFlag = 0xFFFFFFFFu;
	Check("start: only one", Start() == P{u"MISSING:'TXT_ONLY_ONE'"} && TheChat->Starts.empty());
	// Observers with computer players.
	Fresh();
	Player(carol, u"carol", 2);
	carol.SpectatorFlag = 0xFFFFFFFFu;
	Nodes({&me, &alice, &carol});
	Users({W21w::User("host"), W21w::User("alice"), W21w::User("carol")});
	session.Config.AIPlayers = 1;
	Check("start: no computers with observers", Start() == P{u"MISSING:'TXT_NO_AI_OBSERVATION'"});
	// Players without the map: each named.
	Fresh();
	Player(bob, u"bob", 2);
	alice.unknown_int_7F = 0;
	bob.unknown_int_7F = 0;
	Nodes({&me, &alice, &bob});
	Check("start: no map", Start() == P({u"alice lacks Four", u"bob lacks Four"}));
	// Everyone on one team in a mode that does not ally them itself.
	Fresh();
	me.Team = 1;
	alice.Team = 1;
	Check("start: one team", Start() == P{u"MISSING:'TXT_CANNOT_ALLY'"});
	Fresh();
	me.Team = 1;
	alice.Team = 1;
	TheMode.Coop = true;
	Start();
	Check("start: one team, a cooperative mode: started", TheChat->Starts.size() == 1);
	// A user who has not accepted: the acceptance asked for.
	Fresh();
	WOL::GameSeats[1].Accepted = 0;
	Check("start: not accepted", Start() == P{u"MISSING:'GUI:HostGameStartHost'"}
		&& TheChat->PublicOptions == std::vector<std::string>{"G"});
	// A tournament quick match: the channel's players, even sides.
	Fresh();
	session.unknown_0C = 3;
	WOL::Channel.maxUsers = 4;
	Check("start: more players", Start() == P{u"need 4"});
	Fresh();
	session.unknown_0C = 3;
	WOL::Channel.maxUsers = 2;
	Check("start: uneven sides", Start() == P{u"MISSING:'TXT_NEED_EQUAL_TEAMS'"});
	Fresh();
	session.unknown_0C = 3;
	WOL::Channel.maxUsers = 2;
	WOL::GameSeats[1].Side = 1;
	Start();
	Check("start: a tournament match: started", TheChat->Starts.size() == 1);
	// Too many for the map (the computers counted).
	Fresh();
	Positions[0x552] = 3;
	Check("start: map too small", Start() == P{u"room 4"});
	// More than six users (no map chosen: room for eight).
	Fresh();
	Users({W21w::User("host"), W21w::User("u1"), W21w::User("u2"), W21w::User("u3"), W21w::User("u4"),
		W21w::User("u5"), W21w::User("u6")});
	NetShare::Choose_Scenario(-1);
	session.Config.ScenarioIndex = -1;
	Check("start: too many", Start() == P{u"MISSING:'TXT_TOO_MANY_PLAYERS'"});
	// The mode's own refusal: its text, the start button enabled.
	Fresh();
	TheMode.Refuse = true;
	Check("start: the mode refuses", Start() == P{u"no start"} && WParams('E', Item(0x588)) == std::vector<std::uintptr_t>{1});

	// A clan game (GameFlags 0x100): two squads of as many users, the
	// observer aside.
	Fresh();
	WOL::GameFlags = 0x100;
	Users({W21w::User("host", 0, 5), W21w::User("alice", 0, 0)});
	Check("start, clan: no squad", Start() == P{u"MISSING:'TXT_CLAN_NOSTART'"});
	Fresh();
	WOL::GameFlags = 0x100;
	Player(bob, u"bob", 2);
	Nodes({&me, &alice, &bob});
	Users({W21w::User("host", 0, 5), W21w::User("alice", 0, 6), W21w::User("bob", 0, 7)});
	Check("start, clan: a third squad", Start() == P{u"MISSING:'TXT_CLAN_NOSTART'"});
	Fresh();
	WOL::GameFlags = 0x100;
	Player(bob, u"bob", 2);
	Nodes({&me, &alice, &bob});
	Users({W21w::User("host", 0, 5), W21w::User("alice", 0, 5), W21w::User("bob", 0, 6)});
	Check("start, clan: uneven squads", Start() == P{u"MISSING:'TXT_CLAN_NOSTART'"});
	Fresh();
	WOL::GameFlags = 0x100;
	Player(carol, u"Carol", 2);
	carol.SpectatorFlag = 0xFFFFFFFFu;
	Nodes({&me, &alice, &carol});
	Rows({&me, &alice, &carol});
	NetShare::ObserverRow = 2;
	Users({W21w::User("host", 0, 5), W21w::User("alice", 0, 6), W21w::User("carol", 0, 0)});
	Start();
	Check("start, clan: the observer aside: started", TheChat->Starts.size() == 1);
	// The same with the observer row not an observer's: refused.
	Fresh();
	WOL::GameFlags = 0x100;
	Player(carol, u"carol", 2);
	Nodes({&me, &alice, &carol});
	Rows({&me, &alice, &carol});
	NetShare::ObserverRow = 2;
	Users({W21w::User("host", 0, 5), W21w::User("alice", 0, 6), W21w::User("carol", 0, 0)});
	Check("start, clan: no observer", Start() == P{u"MISSING:'TXT_CLAN_NOSTART'"});

	// Started: the mode readied, the slots and options sent, the users
	// chained the last one first for the start, the phase set.
	Fresh();
	std::size_t const from = TheChat->PublicOptions.size();
	Check("start: nothing printed", Start().empty());
	Check("start: the mode's calls", TheMode.Calls == std::vector<std::string>({"68", "64", "24"}));
	Check("start: the start asked", TheChat->Starts == std::vector<std::vector<std::string>>{{"alice", "host"}});
	Check("start: the phase", WOL::GamePhase == 1 && WOL::GameStartSent);
	std::vector<std::string> const sent = Sent_From(from);
	Check("start: the slots and options sent", sent.size() == 2 && sent[0][0] == 'L');
	// Again: sent already.
	Output.Items.clear();
	Command(0x588);
	Check("start again: nothing", TheChat->Starts.size() == 1);
	WOL::GamePhase = 0;
	WOL::GameStartSent = false;
}


// The map list's idle work (0x5E66F0): `Pick` chosen (the list closed with
// 1), or cancelled (-1: the list closed with 2); `Before` runs first.
int Pick = -1;
std::function<void()> Before;
int ServiceCalls = 0;

bool Map_Service()
{
	++ServiceCalls;
	if (Before) {
		Before();
	}
	if (Pick >= 0) {
		SessionClass::Instance.Config.ScenarioIndex = Pick;
		UI::CloseDialog(NetShare::MapDialog, 1);
		return false;
	}
	return true;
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

void TestMap()
{
	SessionClass & session = SessionClass::Instance;
	// The list's idle work (0x5E66F0, converted in wave 25b) ends, in an
	// internet game, in WOL::Pump, whose game callback answers the open list.
	CallBackProbe::Probe service{[] {
		if (Map_List_Open() && Map_Service()) {
			UI::CloseDialog(NetShare::MapDialog, 2);
		}
	}};
	// After the game starts: nothing.
	Fresh(1);
	ServiceCalls = 0;
	Check("map, game started: 0", Command(0x5AA) == 0);
	Check("map, game started: nothing", ServiceCalls == 0);

	// Cancelled: the map before chosen again, shown, the options sent.
	Fresh();
	Pick = -1;
	Before = [] { SessionClass::Instance.Config.ScenarioIndex = 1; };
	ServiceCalls = 0;
	std::size_t from = TheChat->PublicOptions.size();
	WOL::PreviewReady = false;
	Check("map, cancelled: 0", Command(0x5AA) == 0);
	Check("map, cancelled: the list run", ServiceCalls == 1 && W23dStage::Opened.back().Template == 0x6B);
	Check("map, cancelled: the map before", session.Config.ScenarioIndex == 0
		&& std::strcmp(session.ScenarioFilename, "w25w_four.map") == 0 && WOL::PreviewReady);
	Check("map, cancelled: shown twice, focused", WParams('W', Dialog) == std::vector<std::uintptr_t>({5, 5})
		&& std::find(Focused.begin(), Focused.end(), Item(0x540)) != Focused.end());
	// Invalidated four times: by the map list's closing (UI::CloseDialog,
	// the dialog below on top again), the preview fetched, the preview
	// shown (Show_Map_Preview fetches it again) and at the end.
	Check("map, cancelled: the options sent, invalidated", Sent_From(from).size() == 1
		&& WParams('I', Dialog) == std::vector<std::uintptr_t>({0, 0, 0, 0}) && Seats_Kept());

	// Another map: chosen, the rows fitted, the acceptance withdrawn (its
	// name changed).
	Fresh();
	Pick = 1;
	Before = nullptr;
	from = TheChat->PublicOptions.size();
	Command(0x5AA);
	Check("map, another: chosen", session.Config.ScenarioIndex == 1
		&& std::strcmp(session.ScenarioFilename, "w25w_six.map") == 0 && WOL::PreviewReady);
	Check("map, another: acceptance withdrawn", Seats_Withdrawn());
	// The options sent twice: by Fit_Rows_To_Map, then here at the end; a
	// second send in the same second is held for the next call
	// (OptionsForcePending). Invalidated by the list's closing, the preview
	// shown and at the end.
	Check("map, another: shown, the options sent, invalidated", WParams('W', Dialog) == std::vector<std::uintptr_t>({5, 5})
		&& Options_Sends(Sent_From(from)) + (NetShare::OptionsForcePending ? 1 : 0) == 2
		&& WParams('I', Dialog) == std::vector<std::uintptr_t>({0, 0, 0}));
	NetShare::OptionsForcePending = false;
	// The same map again: the acceptance kept.
	Fresh();
	Pick = 0;
	Command(0x5AA);
	Check("map, the same: acceptance kept", session.Config.ScenarioIndex == 0 && Seats_Kept());
	// The same file with another description: withdrawn.
	Fresh();
	Pick = 0;
	Before = [] { std::memcpy(FourMap.Description, u"Quad", sizeof(u"Quad")); };
	Command(0x5AA);
	Check("map, another description: withdrawn", WOL::GameSeats[1].Accepted == 0 && WOL::GameSeats[0].Accepted == 1);
	std::memcpy(FourMap.Description, u"Four", sizeof(u"Four"));

	// A mode that took computers and no longer does: the computer rows
	// opened, none left: the slots sent.
	Fresh();
	Rows({&me, &alice, &easySlot});
	session.Config.AIPlayers = 1;
	Pick = 0;
	Before = [] { TheMode.Computers = false; };
	from = TheChat->PublicOptions.size();
	Command(0x5AA);
	Check("map, no computers: the row opened", session.PlayerRowNodes[2] == &openSlot && session.Config.AIPlayers == 0);
	Check("map, no computers: the slots sent", Any_Starting(Sent_From(from), 'L'));
	// No computer rows: only the lists refreshed.
	Fresh();
	session.Config.AIPlayers = 1;
	Pick = 0;
	Before = [] { TheMode.Computers = false; };
	from = TheChat->PublicOptions.size();
	Command(0x5AA);
	Check("map, no computers, none there: kept", session.Config.AIPlayers == 1 && !Any_Starting(Sent_From(from), 'L'));
	// A mode that took observers and no longer does: the observer rows
	// settled (a player in the observer row past the map's four rows: the
	// row closed). Fit_Rows_To_Map settles them again after, so the
	// procedure's own call is not told apart from its.
	Fresh();
	Player(carol, u"carol", 2);
	Nodes({&me, &alice, &carol});
	Rows({&me, &alice, &openSlot, &openSlot, &closedSlot, &carol});
	NetShare::ObserverRow = 5;
	Pick = 0;
	Before = [] { TheMode.Observers = false; };
	Command(0x5AA);
	Check("map, no observers: the observer row settled", session.PlayerRowNodes[5] == &closedSlot);
	Before = nullptr;
	Pick = -1;
	NetShare::ObserverRow = -1;
}

void TestSetUp()
{
	SessionClass & session = SessionClass::Instance;
	// 0x497 before the game starts, in a tournament game: the options
	// fixed and shown first, then the dialog set up.
	Fresh();
	WOL::GameTournament = 1;
	session.Config.AIPlayers = 2;
	session.Config.AlliesAllowed = true;
	session.Config.ShortGame = false;
	session.Config.Bases = false;
	me.SpectatorFlag = 0xFFFFFFFFu;
	TheMode.Observers = false;
	TheMode.Country = 4;
	TheMode.Team = 1;
	TheMode.MPModeIndex = 7;
	session.Config.MPModeIndex = 0;
	session.Config.ScenarioIndex = 1;
	// The saved internet options (Apply_Session_Options): the first mode's
	// first map.
	session.WOL.MPGameMode = 0;
	session.WOL.ScenIndex = 0;
	NetShare::ObserverRow = 3;
	Game::ObserverMode = 1;
	Platform::Timer_Sets = 0;
	Check("set up: 0", Proc(0x497) == 0);
	Check("set up: the tournament's options", session.Config.AIPlayers == 0 && !session.Config.AlliesAllowed
		&& session.Config.ShortGame && session.Config.Bases);
	// Fixed twice (before the switch and in Set_Up_Host), each time shown
	// after (Show_Game_Options checks the short game box again).
	Check("set up: the tournament's controls", WParams('E', Item(0x552)) == std::vector<std::uintptr_t>({0, 0})
		&& WParams('E', Item(0x54B)) == std::vector<std::uintptr_t>({0, 0})
		&& WParams('S', Item(0x54E), 0xF1) == std::vector<std::uintptr_t>({1, 1, 1, 1}));
	Check("set up: the action button's pictures", Count('S', Item(0x3ED), 0x49C) == 1 && Count('S', Item(0x3ED), 0x4AA) == 1);
	Check("set up: the first mode", session.MPGameMode == &TheMode && session.Config.MPModeIndex == 7
		&& !TheMode.Calls.empty() && TheMode.Calls[0] == "20");
	Check("set up: its first map", session.Config.ScenarioIndex == 0 && std::strcmp(session.ScenarioFilename, "w25w_four.map") == 0);
	Check("set up: no observers in this mode", NetShare::ObserverRow == -1 && Game::ObserverMode == 0 && me.SpectatorFlag == 0);
	Check("set up: this player's row", me.Country == 4 && me.InitialColor == -2 && me.InitialStartPoint == -2 && me.Team == 1);
	Check("set up: the version", session.GameVersion == static_cast<int>(VersionClass::Instance.Version_Number()));
	Check("set up: the ping timer", Platform::Timer_Sets == 1 && Platform::Timer_Window == Dialog
		&& Platform::Timer_ID == 0x14AF8 && Platform::Timer_Delay == 5000);
	Check("set up: the chat box focused", !Focused.empty() && Focused.back() == Item(0x540));
	Check("set up: the pings asked", TheNetUtil->Pings == std::vector<std::string>({"127.0.0.1/1000", "10.0.0.2/1000"}));
	Check("set up: the start choices of the map", GDlgSupp::StartChoices[4].Owner == -2 && GDlgSupp::StartChoices[3].Owner != -2);

	// A mode with observers: the observer row kept, the node untouched; a
	// cooperative mode's start spots.
	Fresh();
	me.SpectatorFlag = 0xFFFFFFFFu;
	me.Country = 1;
	TheMode.Observers = true;
	TheMode.Coop = true;
	ScenarioClass::Instance->NumCoopHumanStartSpots = 2;
	NetShare::ObserverRow = 3;
	Proc(0x497);
	Check("set up, observers: kept", NetShare::ObserverRow == 3 && me.SpectatorFlag == 0xFFFFFFFFu && me.Country == 1);
	Check("set up, cooperative: two starts", GDlgSupp::StartChoices[2].Owner == -2 && GDlgSupp::StartChoices[1].Owner != -2);
	// More spots than the map's players: the map's.
	Fresh();
	TheMode.Coop = true;
	ScenarioClass::Instance->NumCoopHumanStartSpots = 5;
	Proc(0x497);
	Check("set up, cooperative, five spots: the map's four", GDlgSupp::StartChoices[4].Owner == -2
		&& GDlgSupp::StartChoices[3].Owner != -2);
	ScenarioClass::Instance->NumCoopHumanStartSpots = 0;
	NetShare::ObserverRow = -1;

	// After the game starts: the options fixed and shown once (Set_Up_Host;
	// not before the switch), no pings.
	Fresh(1);
	WOL::GameTournament = 1;
	session.Config.AIPlayers = 2;
	Proc(0x497);
	Check("set up, game started: the options fixed once", session.Config.AIPlayers == 0
		&& WParams('S', Item(0x54E), 0xF1) == std::vector<std::uintptr_t>({1, 1}));
	Check("set up, game started: no pings", TheNetUtil->Pings.empty());
	WOL::GamePhase = 0;
	WOL::GameTournament = 0;

	if constexpr (Fixes::Enabled) {
		// No nodes in a mode without observers: no node's word cleared (FIX
		// WOLHostObserverNoNodes); no utility object: no pings (FIX
		// WOLHostPingNullNetUtil).
		Fresh();
		TheMode.Observers = false;
		Nodes({});
		WOL::INetUtil * const kept = WOL::NetUtil;
		WOL::NetUtil = nullptr;
		Check("set up, no nodes, no utility: 0 (fixes)", Proc(0x497) == 0);
		WOL::NetUtil = kept;
		Check("set up, no utility: no pings (fixes)", TheNetUtil->Pings.empty());
	}
}

// The hidden surface's stand-in for the map dialog's frame.
struct Target : BSurface
{
	Target() : BSurface(32, 20) {}
	bool Fill(unsigned) override { return true; }
	bool CopyFromWhole(Surface *, bool, bool) override { return true; }
};

} // namespace

int main()
{
	mkdir("w25w_hostsetup.d", 0755);
	if (chdir("w25w_hostsetup.d") != 0) {
		std::printf("FAIL chdir\n");
		return 1;
	}
	WriteText("w25w_four.map", "[Waypoints]\n0=100\n1=200\n2=300\n3=400\n");
	WriteText("w25w_six.map", "[Waypoints]\n0=100\n1=200\n2=300\n3=400\n4=500\n5=600\n");
	W20wStrings::Scope strings({{"GUI:HostNoMap", u"%s lacks %s"}, {"TXT_NEED_MORE_PLAYERS", u"need %d"},
		{"TXT_SCENARIO_TOO_SMALL", u"room %d"}});
	RulesClass::Instance = new RulesClass;
	ScenarioClass::Instance = new ScenarioClass;
	static RectangleStruct none{0, 0, 0, 0};
	OwnerDraw::MainScreenRect = &none;
	OwnerDraw::SideTopRect = &none;
	OwnerDraw::ButtonBackgroundRect = &none;
	OwnerDraw::SmallButtonAnimRect = &none;
	OwnerDraw::SideBottomRect = &none;
	OwnerDraw::LowerScreenRect = &none;
	OwnerDraw::MapButtonRect = &none; // the slide (DrawCampaignMenuTransition) reads these two
	OwnerDraw::WarningTemplateRect = &none;
	OwnerDraw::ButtonBackgroundCount = 0;
	OwnerDraw::FrameLoaded = true;
	// The screens the map dialog's slide (DrawCampaignMenuTransition) draws
	// on and copies between: the executable reads them unchecked (FIX
	// TransitionNoScreens).
	static BSurface primaryScreen(640, 480);
	static BSurface alternateScreen(640, 480);
	Surface * const savedPrimary = DSurface::Primary;
	Surface * const savedAlternate = DSurface::Alternate;
	DSurface::Primary = &primaryScreen;
	DSurface::Alternate = &alternateScreen;
	Platform::SleepHandler = [](unsigned) {}; // the slide's ticks
	Target hidden;
	Surface * const savedHidden = DSurface::Hidden;
	DSurface::Hidden = &hidden;
	InitialValues::g_b73e40 = Wstring("host");
	Placeholders();
	Maps();
	MPGameModeClass::ModeList()->Clear();
	MPGameModeClass::ModeList()->AddItem(&TheMode);
	{
		HostChat chat;
		W21w::NetUtil netUtil;
		TheChat = &chat;
		TheNetUtil = &netUtil;
		TestPlainMessages();
		TestOptionBoxes();
		TestSliders();
		TestCombos();
		TestTimer();
		TestChat();
		TestFindPage();
		TestCancel();
		TestStart();
		TestMap();
		TestSetUp();
		ChatBoxes.reset();
		W23dStage::Remove();
		TheChat = nullptr;
		TheNetUtil = nullptr;
	}
	MPGameModeClass::ModeList()->Clear();
	SessionClass::Instance.MPGameMode = nullptr;
	SessionClass::Instance.MultiMission.Clear();
	NodeNameType::Array.Clear();
	WOL::Users.Clear();
	DSurface::Hidden = savedHidden;
	DSurface::Primary = savedPrimary;
	DSurface::Alternate = savedAlternate;
	Platform::SleepHandler = nullptr;
	InitialValues::g_b73e40 = Wstring();
	RawFileClass("w25w_four.map").DeleteFile();
	RawFileClass("w25w_six.map").DeleteFile();
	std::remove("RA2MD.INI");
	if (chdir("..") != 0) {
		std::printf("FAIL chdir back\n");
		++failures;
	}
	rmdir("w25w_hostsetup.d");
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w25w_hostsetup_proc_test: all passed\n");
	return 0;
}
