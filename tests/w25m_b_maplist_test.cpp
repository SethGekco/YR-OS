// The map list dialog's procedure (0x5E6920) and idle work (0x5E66F0),
// wave 25b (middle range), with the modem host's idle work (0x5BB260) the
// latter ends in for a modem game. On the stage of tests/w23d_stage.h with
// a model of the list boxes (each control's item data and selection), a
// game mode of the test in the mode list and three maps (two ordinary, the
// random map). The game's callback is seen through tests/w19l_callbackprobe.h.
// Expected values by hand from the disassembly.
// VERIFIES 0x5E6920
// VERIFIES 0x5E66F0
// VERIFIES 0x5E67B0
// VERIFIES 0x5BB260
#include "w19l_callbackprobe.h"
#include "w23d_stage.h"

#include "game/globals.h"
#include "ipx/modemlobby.h"
#include "lobby/lobby.h"
#include "mpgamemode/mpgamemodeclass.h"
#include "runtime/wstring.h"
#include "scenario/previewclass.h"
#include "scenario/scenarioclass.h"
#include "session/multimission.h"
#include "session/sessionclass.h"
#include "ui/netshare.h"
#include "ui/ownerdraw.h"
#include "ui/ui.h"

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

using W23dStage::Item;

void * Dialog()
{
	return &W23dStage::Windows[0];
}

int Id_Of(void * window)
{
	std::uintptr_t const value = reinterpret_cast<std::uintptr_t>(window);
	return value >= 0x10000 && value < 0x20000 ? static_cast<int>(value - 0x10000) : -1;
}

// --- the list boxes ----------------------------------------------------------

struct List
{
	std::vector<std::intptr_t> Data;
	std::intptr_t Selected = -1;
	std::intptr_t Top = -1;
};

std::map<int, List> Lists;

std::intptr_t List_Answer(void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	int const id = Id_Of(window);
	if (id < 0) {
		return 0;
	}
	List & list = Lists[id];
	std::intptr_t const index = static_cast<std::intptr_t>(wParam);
	bool const inside = index >= 0 && index < static_cast<std::intptr_t>(list.Data.size());
	switch (message) {
	case 0x184: // LB_RESETCONTENT
		list.Data.clear();
		list.Selected = -1;
		return 0;
	case 0x4CD: // the owner-drawn list's add
		list.Data.push_back(0);
		return static_cast<std::intptr_t>(list.Data.size()) - 1;
	case 0x19A: // LB_SETITEMDATA
		if (inside) {
			list.Data[static_cast<std::size_t>(index)] = lParam;
		}
		return 0;
	case 0x18B: // LB_GETCOUNT
		return static_cast<std::intptr_t>(list.Data.size());
	case 0x199: // LB_GETITEMDATA
		return inside ? list.Data[static_cast<std::size_t>(index)] : -1;
	case 0x188: // LB_GETCURSEL
		return list.Selected;
	case 0x186: // LB_SETCURSEL
		list.Selected = index;
		return index;
	case 0x197: // LB_SETTOPINDEX
		list.Top = index;
		return 0;
	default:
		return 0;
	}
}

// The messages sent to control `id` of the stage, in order.
std::vector<W23dStage::Call> Sent_To(int id)
{
	std::vector<W23dStage::Call> out;
	for (W23dStage::Call const & call : W23dStage::Log) {
		if (call.Kind == 'S' && call.Window == Item(id)) {
			out.push_back(call);
		}
	}
	return out;
}

// --- the mode and the maps ---------------------------------------------------

struct Mode : MPGameModeClass
{
	int Calls10 = 0;
	bool vt_entry_10() override
	{
		++Calls10;
		return true;
	}
};

Mode TheMode;
MultiMission Alpha;
MultiMission Beta;
MultiMission Random;

void Name(MultiMission & map, char16_t const * description, char const * file)
{
	std::memset(map.Description, 0, sizeof map.Description);
	std::memcpy(map.Description, description, std::char_traits<char16_t>::length(description) * 2);
	std::strcpy(map.FileName, file);
}

void Fresh()
{
	W23dStage::Install();
	W23dStage::Answer = &List_Answer;
	Lists.clear();
	SessionClass & session = SessionClass::Instance;
	session.GameMode = 0;
	session.MultiMission.Clear();
	session.MultiMission.AddItem(&Alpha);
	session.MultiMission.AddItem(&Beta);
	session.MultiMission.AddItem(&Random);
	MPGameModeClass::ModeList()->Clear();
	MPGameModeClass::ModeList()->AddItem(&TheMode);
	TheMode.MPModeIndex = 4;
	TheMode.MapFilter = "standard";
	TheMode.AIAllowed = true;
	TheMode.CSFTooltip = u"Mode tip";
	TheMode.Calls10 = 0;
	session.Config.MPModeIndex = 4;
	session.Config.ScenarioIndex = 1;
	NetShare::MapDialog = Dialog();
	NetShare::MapListName[0] = 0;
	NetShare::MapListShown = 0;
	NetShare::MapListScenario = 0;
	NetShare::MapListFilling = false;
	NetShare::MapListRefused = false;
	NetShare::MapListModeItem = -1;
	NetShare::ObserverRow = -1;
}

std::intptr_t Proc(unsigned message, std::uintptr_t wParam = 0, std::intptr_t lParam = 0)
{
	return NetShare::Map_Dialog_Proc(Dialog(), message, wParam, lParam);
}

std::intptr_t Command(int id, unsigned code = 0)
{
	return Proc(0x111, static_cast<std::uintptr_t>(id) | static_cast<std::uintptr_t>(code) << 16,
		reinterpret_cast<std::intptr_t>(Item(id)));
}

std::intptr_t Data(MultiMission & map)
{
	return reinterpret_cast<std::intptr_t>(&map);
}

std::u16string Kept()
{
	return std::u16string(NetShare::MapListName);
}

// --- the tests ---------------------------------------------------------------

void TestSmallMessages()
{
	Fresh();
	Check("erase background: 1", Proc(0x14) == 1);
	Check("nc destroy: 0", Proc(0x82) == 0);
	Check("another message: 0, nothing", Proc(0x400) == 0 && W23dStage::Log.empty());
	Check("another command: 0, nothing", Command(0x123) == 0 && W23dStage::Log.empty());
	// Back: closed with 2 (the list opened on the stack first; the
	// scaling's base set, which the default build divides by).
	int const baseWidth = OwnerDraw::ScaleBaseWidth;
	int const baseHeight = OwnerDraw::ScaleBaseHeight;
	OwnerDraw::ScaleBaseWidth = 300;
	OwnerDraw::ScaleBaseHeight = 163;
	Check("back: the list opened", UI::OpenDialog(Game::hInstance, 0x6B, nullptr, &NetShare::Map_Dialog_Proc, false)
		== Dialog());
	UI::DialogResult = 0;
	Check("back: 0", Command(0x5C0) == 0);
	Check("back: closed with 2", UI::DialogResult == 2);
	OwnerDraw::ScaleBaseWidth = baseWidth;
	OwnerDraw::ScaleBaseHeight = baseHeight;
}

void TestTooltip()
{
	Fresh();
	Lists[0x6EB].Data = {reinterpret_cast<std::intptr_t>(&TheMode), 0};
	OwnerDraw::TooltipTextRequest request;
	request.Control = Item(0x6EB);
	request.Value = 0;
	request.Text = u"old";
	Check("tooltip: 1", Proc(0x4E9, 0, reinterpret_cast<std::intptr_t>(&request)) == 1);
	Check("tooltip: the mode's", std::u16string(request.Text.PeekBuffer()) == u"Mode tip");
	// An item without a mode, item -1 and another control: emptied.
	request.Value = 1;
	request.Text = u"old";
	Proc(0x4E9, 0, reinterpret_cast<std::intptr_t>(&request));
	Check("tooltip, no mode: empty", request.Text.PeekBuffer() == nullptr || request.Text.PeekBuffer()[0] == 0);
	request.Value = -1;
	request.Text = u"old";
	Proc(0x4E9, 0, reinterpret_cast<std::intptr_t>(&request));
	Check("tooltip, item -1: empty", request.Text.PeekBuffer() == nullptr || request.Text.PeekBuffer()[0] == 0);
	request.Control = Item(0x553);
	request.Value = 0;
	request.Text = u"old";
	Proc(0x4E9, 0, reinterpret_cast<std::intptr_t>(&request));
	Check("tooltip, the map list: empty", request.Text.PeekBuffer() == nullptr || request.Text.PeekBuffer()[0] == 0);
}

void TestInit()
{
	Fresh();
	Check("set up: 0", Proc(0x497) == 0);
	// The mode list filled (its one mode), the maps the mode allows (the
	// random map too: computer players allowed), the session's map (1)
	// selected and scrolled to.
	Check("set up: the mode list", Lists[0x6EB].Data.size() == 1);
	Check("set up: the maps", Lists[0x553].Data == std::vector<std::intptr_t>({Data(Alpha), Data(Beta), Data(Random)}));
	Check("set up: Beta selected", Lists[0x553].Selected == 1 && Lists[0x553].Top == 1);
	std::vector<W23dStage::Call> const enabled = W23dStage::Calls('E');
	Check("set up: random map button enabled", enabled.size() == 1 && enabled[0].Window == Item(0x583)
		&& enabled[0].WParam == 1);
	Check("set up: the state", NetShare::MapListScenario == 1 && NetShare::MapListShown == -1
		&& !NetShare::MapListFilling);

	// No computer players: the random map left out, the button disabled;
	// the session's map past the list: nothing selected.
	Fresh();
	TheMode.AIAllowed = false;
	SessionClass::Instance.Config.ScenarioIndex = 7;
	Proc(0x497);
	Check("set up, no computers: two maps", Lists[0x553].Data == std::vector<std::intptr_t>({Data(Alpha), Data(Beta)}));
	Check("set up, no computers: button disabled", W23dStage::Calls('E').size() == 1
		&& W23dStage::Calls('E')[0].WParam == 0);
	Check("set up, past the list: none selected", Lists[0x553].Selected == -1 && NetShare::MapListScenario == 7);
}

void TestModeChanged()
{
	// Chosen: slot 4, the maps again, the kept name's map (Beta) selected,
	// its name kept again.
	Fresh();
	Name(Alpha, u"Alpha", "alpha.map");
	Name(Beta, u"Beta", "beta.map");
	Name(Random, u"Random", "RandMap.Sed");
	Lists[0x6EB].Data = {reinterpret_cast<std::intptr_t>(&TheMode)};
	Lists[0x6EB].Selected = 0;
	std::memcpy(NetShare::MapListName, u"Beta", sizeof(u"Beta"));
	NetShare::MapListRefused = true;
	Check("mode: 0", Command(0x6EB, 1) == 0);
	Check("mode: slot 4", TheMode.Calls10 == 1);
	Check("mode: the maps", Lists[0x553].Data.size() == 3);
	Check("mode: Beta selected", Lists[0x553].Selected == 1 && Lists[0x553].Top == 1);
	Check("mode: the name kept, the refusal cleared", Kept() == u"Beta" && !NetShare::MapListRefused
		&& NetShare::MapListModeItem == 0);
	// The same item again: nothing.
	W23dStage::Log.clear();
	Command(0x6EB, 1);
	Check("mode, the same item: only asked", TheMode.Calls10 == 1 && Sent_To(0x553).empty());
	// Another notification, or while the lists are set up: nothing.
	NetShare::MapListModeItem = -1;
	Command(0x6EB, 2);
	NetShare::MapListFilling = true;
	Command(0x6EB, 1);
	Check("mode, not a change or setting up: nothing", TheMode.Calls10 == 1 && NetShare::MapListModeItem == -1);
	// A kept name no map has: the first item.
	NetShare::MapListFilling = false;
	std::memcpy(NetShare::MapListName, u"Gamma", sizeof(u"Gamma"));
	Command(0x6EB, 1);
	Check("mode, an unknown name: the first map", Lists[0x553].Selected == 0 && Kept() == u"Alpha");
}

void TestService()
{
	int callbacks = 0;
	CallBackProbe::Probe const probe{[&callbacks] { ++callbacks; }};
	// The map shown already selected: its name kept, the callback, false.
	Fresh();
	Name(Beta, u"Beta", "beta.map");
	Lists[0x553].Data = {Data(Alpha), Data(Beta)};
	Lists[0x553].Selected = 1;
	NetShare::MapListShown = 1;
	SessionClass::Instance.Config.ScenarioIndex = 0;
	Check("service: false", !NetShare::Map_Dialog_Service());
	Check("service: the name kept, the callback", Kept() == u"Beta" && callbacks == 1);
	Check("service: the map not chosen", SessionClass::Instance.Config.ScenarioIndex == 0
		&& NetShare::MapListShown == 1);
	// Nothing selected: the name emptied.
	Lists[0x553].Selected = -1;
	NetShare::Map_Dialog_Service();
	Check("service, none selected: name emptied", Kept().empty() && callbacks == 2);
	// An item that is no map of the session's: the name still kept from it.
	MultiMission other;
	Name(other, u"Other", "other.map");
	Lists[0x553].Data = {reinterpret_cast<std::intptr_t>(&other)};
	Lists[0x553].Selected = 0;
	NetShare::Map_Dialog_Service();
	Check("service, not a session map: its name", Kept() == u"Other" && NetShare::MapListShown == 1);

	// A modem game: the host's idle work (no Active dialog: the callback
	// only), false. The callback's modem part reads the scenario's
	// progress flag (a scenario lent, the flag clear).
	ScenarioClass * const scenario = ScenarioClass::Instance;
	ScenarioClass::Instance = new ScenarioClass;
	ScenarioClass::Instance->unknown_3598 = 0;
	SessionClass::Instance.GameMode = 1;
	ModemHost * const active = ModemHost::Active;
	ModemHost::Active = nullptr;
	Check("service, modem: false", !NetShare::Map_Dialog_Service());
	Check("service, modem: the callback", callbacks == 4);
	Check("modem host's idle work: false", !ModemHost::Lobby_Service() && callbacks == 5);
	SessionClass::Instance.GameMode = 2;
	NetShare::Map_Dialog_Service();
	Check("service, null modem: the callback", callbacks == 6);
	ModemHost::Active = active;
	SessionClass::Instance.GameMode = 0;
	SessionClass::Instance.MultiMission.Clear();
	delete ScenarioClass::Instance;
	ScenarioClass::Instance = scenario;
}

} // namespace

int main()
{
	// The maps' names and files, for every test (the third is the random
	// map by its file name).
	Name(Alpha, u"Alpha", "alpha.map");
	Name(Beta, u"Beta", "beta.map");
	Name(Random, u"Random", "RandMap.Sed");
	TestSmallMessages();
	TestTooltip();
	TestInit();
	TestModeChanged();
	TestService();
	W23dStage::Remove();
	MPGameModeClass::ModeList()->Clear();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
