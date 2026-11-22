// The LAN lobby's game options procedure (Options_Dialog_Proc) and the
// computer players taken off the rows (Remove_AI_Rows) (wave 23a, dialog
// pass), on the stage of tests/w23d_stage.h: check boxes, sliders and
// combo boxes answered by a small model of their own. Expected values by
// hand from the disassembly.
// VERIFIES 0x5DF180
// VERIFIES 0x5EB660
#include "w23d_stage.h"

#include "lobby/lobby.h"
#include "lobby/lobbypackets.h"
#include "rules/rulesclass.h"
#include "session/nodenametype.h"
#include "session/sessionclass.h"
#include "session/wol.h"
#include "text/stringtable.h"
#include "ui/gdlgsupp.h"
#include "ui/netshare.h"

#include <cstdint>
#include <cstdio>
#include <map>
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

void * Dialog()
{
	return &W23dStage::Windows[0];
}

int Id_Of(void * window)
{
	std::uintptr_t const value = reinterpret_cast<std::uintptr_t>(window);
	return value >= 0x10000 && value < 0x20000 ? static_cast<int>(value - 0x10000) : -0x10000;
}

std::intptr_t Handle(int id)
{
	return reinterpret_cast<std::intptr_t>(W23dStage::Item(id));
}

// The controls' model: a check box's state (BM_GETCHECK), a slider's
// position (TBM_GETPOS) and a combo box's items and choice.
struct Combo
{
	std::vector<std::intptr_t> Data;
	std::intptr_t Selected = -1;
};

std::map<int, std::intptr_t> Checks;
std::map<int, std::intptr_t> Positions;
std::map<int, Combo> Combos;

std::intptr_t Answer(void * window, unsigned message, std::uintptr_t wParam, std::intptr_t)
{
	int const id = Id_Of(window);
	std::intptr_t const index = static_cast<std::intptr_t>(wParam);
	switch (message) {
	case 0xF0:
		return Checks.count(id) != 0 ? Checks[id] : 0;
	case 0x400:
		return Positions.count(id) != 0 ? Positions[id] : 0;
	case 0x147:
		return Combos.count(id) != 0 ? Combos[id].Selected : -1;
	case 0x150: {
		if (Combos.count(id) == 0) {
			return -1;
		}
		Combo const & combo = Combos[id];
		return index >= 0 && index < static_cast<std::intptr_t>(combo.Data.size())
			? combo.Data[static_cast<std::size_t>(index)] : -1;
	}
	default:
		return 0;
	}
}

void Install()
{
	W23dStage::Install();
	W23dStage::Answer = Answer;
	Checks.clear();
	Positions.clear();
	Combos.clear();
}

// The messages sent to control `id` (in order).
std::vector<W23dStage::Call> Sent_To(int id)
{
	std::vector<W23dStage::Call> found;
	for (W23dStage::Call const & call : W23dStage::Calls('S')) {
		if (call.Window == W23dStage::Item(id)) {
			found.push_back(call);
		}
	}
	return found;
}

std::intptr_t Command(int id, int code = 0)
{
	return NetShare::Options_Dialog_Proc(Dialog(), 0x111,
		static_cast<std::uintptr_t>(id) | (static_cast<std::uintptr_t>(code) << 16), Handle(id));
}

void TestOptions()
{
	GameOptionsType & config = SessionClass::Instance.Config;
	Install();
	config = GameOptionsType{};

	// Each switch is read from its check box (1 = checked); the
	// notification code is not looked at.
	Checks = {{0x624, 1}, {1000, 1}, {0x54D, 1}, {0x69A, 1}, {0x69D, 1}};
	Check("options: answer 0", Command(0x624) == 0);
	Command(1000, 5);
	Command(0x54D);
	Command(0x69A);
	Command(0x69D);
	Check("options: switches on", config.BridgeDestruction && config.MCVRedeploy && config.Crates && config.SWAllowed
		&& config.BuildOffAlly);
	// A state other than 1 (2, indeterminate) turns the switch off.
	Checks = {{0x624, 0}, {1000, 2}, {0x54D, 0}, {0x69A, 0}, {0x69D, 0}};
	for (int const id : {0x624, 1000, 0x54D, 0x69A, 0x69D}) {
		Command(id);
	}
	Check("options: switches off", !config.BridgeDestruction && !config.MCVRedeploy && !config.Crates
		&& !config.SWAllowed && !config.BuildOffAlly);

	// The short game turns bases on (and checks their box) when they were
	// off.
	W23dStage::Log.clear();
	Checks = {{0x54E, 1}};
	config.Bases = false;
	Command(0x54E);
	std::vector<W23dStage::Call> const bases = Sent_To(0x54B);
	Check("options: short game, bases on", config.ShortGame && config.Bases && bases.size() == 1
		&& bases[0].Message == 0xF1 && bases[0].WParam == 1);
	W23dStage::Log.clear();
	Command(0x54E);
	Check("options: short game, bases already on", config.ShortGame && Sent_To(0x54B).empty());
	Checks = {{0x54E, 0}};
	Command(0x54E);
	Check("options: short game off, bases kept", !config.ShortGame && config.Bases);

	// An id the procedure does not know: nothing.
	W23dStage::Log.clear();
	Command(0x54B);
	Check("options: other id", W23dStage::Log.empty());

	// The sliders: only the one named by lParam is read.
	Positions = {{0x529, 2}, {0x402, 7500}, {0x54F, 9}};
	config.GameSpeed = 1;
	config.Money = 10;
	config.UnitCount = 11;
	Check("slider: answer 0", NetShare::Options_Dialog_Proc(Dialog(), 0x114, 0, Handle(0x529)) == 0);
	Check("slider: speed", config.GameSpeed == 4 && config.Money == 10 && config.UnitCount == 11);
	NetShare::Options_Dialog_Proc(Dialog(), 0x114, 0, Handle(0x402));
	Check("slider: money", config.Money == 7500 && config.UnitCount == 11);
	NetShare::Options_Dialog_Proc(Dialog(), 0x114, 0, Handle(0x54F));
	Check("slider: units", config.UnitCount == 9 && config.GameSpeed == 4);
	Positions[0x529] = 6;
	NetShare::Options_Dialog_Proc(Dialog(), 0x114, 0, Handle(0x55));
	Check("slider: another control", config.GameSpeed == 4);

	// 0x497: the options shown again, with the ranges set up first.
	RulesClass * const savedRules = RulesClass::Instance;
	RulesClass::Instance = new RulesClass;
	RulesClass::Instance->MinMoney = 2500;
	RulesClass::Instance->MaxMoney = 10000;
	RulesClass::Instance->MinUnitCount = 0;
	RulesClass::Instance->MaxUnitCount = 10;
	SessionClass::Instance.GameMode = 3;
	W23dStage::Log.clear();
	NetShare::Options_Dialog_Proc(Dialog(), 0x497, 0, 0);
	std::vector<W23dStage::Call> const speed = Sent_To(0x529);
	Check("show again: speed range then position", speed.size() == 2 && speed[0].Message == 0x406
		&& speed[0].LParam == 0x60000 && speed[1].Message == 0x405 && speed[1].LParam == 2);
	std::vector<W23dStage::Call> const money = Sent_To(0x402);
	Check("show again: money range", !money.empty() && money[0].Message == 0x406
		&& money[0].LParam == ((10000 << 16) | 2500));
	delete RulesClass::Instance;
	RulesClass::Instance = savedRules;

	// After the launch: every message ignored.
	NetShare::LobbyLaunched = true;
	W23dStage::Log.clear();
	Checks = {{0x624, 1}};
	Command(0x624);
	NetShare::Options_Dialog_Proc(Dialog(), 0x114, 0, Handle(0x529));
	NetShare::Options_Dialog_Proc(Dialog(), 0x497, 0, 0);
	Check("launched: ignored", !config.BridgeDestruction && config.GameSpeed == 4 && W23dStage::Log.empty());
	NetShare::LobbyLaunched = false;
	config = GameOptionsType{};
	W23dStage::Remove();
}

std::intptr_t Node(NodeNameType * node)
{
	return reinterpret_cast<std::intptr_t>(node);
}

NodeNameType openSlot{}, closedSlot{}, easySlot{}, normalSlot{}, hardSlot{}, me{}, player{};

void Choose(int id, std::intptr_t data)
{
	Combos[id] = Combo{{data}, 0};
}

// Every row's node `node` and every computer's settings 2, 3, 4 and 5.
void Reset_Rows(NodeNameType * node)
{
	SessionClass & session = SessionClass::Instance;
	AISlotsStruct & slots = session.Config.AISlots;
	for (int row = 0; row < 8; ++row) {
		session.PlayerRowNodes[row] = node;
		slots.Difficulties[row] = 2;
		slots.Countries[row] = 3;
		slots.Colors[row] = 4;
		slots.Starts[row] = 5;
	}
}

bool Cleared(int row)
{
	AISlotsStruct const & slots = SessionClass::Instance.Config.AISlots;
	return slots.Difficulties[row] == -1 && slots.Countries[row] == -1 && slots.Colors[row] == -1
		&& slots.Starts[row] == 5;
}

bool Kept(int row)
{
	AISlotsStruct const & slots = SessionClass::Instance.Config.AISlots;
	return slots.Difficulties[row] == 2 && slots.Countries[row] == 3 && slots.Colors[row] == 4 && slots.Starts[row] == 5;
}

// Whether row `row`'s side column was disabled (EnableRow with false).
bool Disabled(int row)
{
	void * const side = W23dStage::Item(GDlgSupp::ControlAId(row));
	for (W23dStage::Call const & call : W23dStage::Calls('E')) {
		if (call.Window == side && call.WParam == 0) {
			return true;
		}
	}
	return false;
}

void TestRemoveAI()
{
	SessionClass & session = SessionClass::Instance;
	NetShare::OpenSlot = &openSlot;
	NetShare::ClosedSlot = &closedSlot;
	NetShare::EasyAISlot = &easySlot;
	NetShare::NormalAISlot = &normalSlot;
	NetShare::HardAISlot = &hardSlot;
	int const savedObserver = NetShare::ObserverRow;
	NetShare::ObserverRow = -1;
	session.Config.ScenarioIndex = -1;
	session.MPGameMode = nullptr;

	// A LAN game: every computer row opened.
	Install();
	session.GameMode = 3;
	Reset_Rows(&me);
	Choose(0x411, Node(&me));
	Choose(0x412, Node(&easySlot));
	Choose(0x413, Node(&normalSlot));
	Choose(0x414, Node(&hardSlot));
	Choose(0x415, Node(&player));
	// 0x416: no combo (CB_ERR); 0x417: a null item.
	Choose(0x417, 0);
	Choose(0x418, Node(&hardSlot));
	Check("lan: changed", NetShare::Remove_AI_Rows(Dialog()));
	Check("lan: computers opened", session.PlayerRowNodes[1] == &openSlot && session.PlayerRowNodes[2] == &openSlot
		&& session.PlayerRowNodes[3] == &openSlot && session.PlayerRowNodes[7] == &openSlot);
	Check("lan: others kept", session.PlayerRowNodes[0] == &me && session.PlayerRowNodes[4] == &me
		&& session.PlayerRowNodes[5] == &me && session.PlayerRowNodes[6] == &me);
	Check("lan: settings cleared", Cleared(1) && Cleared(2) && Cleared(3) && Cleared(7));
	Check("lan: settings kept", Kept(0) && Kept(4) && Kept(5) && Kept(6));
	Check("lan: rows disabled", Disabled(1) && Disabled(7) && !Disabled(0) && !Disabled(4));
	// The combos are not changed: a second call takes them again.
	Reset_Rows(&me);
	Check("lan: again", NetShare::Remove_AI_Rows(Dialog()) && session.PlayerRowNodes[2] == &openSlot);

	// Online, not a tournament: six rows open, the rest closed.
	Install();
	session.GameMode = 4;
	unsigned const savedFlags = WOL::GameFlags;
	int const savedTournament = WOL::GameTournament;
	WOL::GameFlags = 0;
	WOL::GameTournament = 0;
	Reset_Rows(&me);
	Choose(0x416, Node(&easySlot));
	Choose(0x417, Node(&normalSlot));
	Check("online: changed", NetShare::Remove_AI_Rows(Dialog()));
	Check("online: limit 6", session.PlayerRowNodes[5] == &openSlot && session.PlayerRowNodes[6] == &closedSlot
		&& Cleared(5) && Cleared(6));

	// A tournament that does not lock teams: two.
	WOL::GameTournament = 1;
	Reset_Rows(&me);
	Choose(0x412, Node(&hardSlot));
	Choose(0x413, Node(&hardSlot));
	NetShare::Remove_AI_Rows(Dialog());
	Check("tournament: limit 2", session.PlayerRowNodes[1] == &openSlot && session.PlayerRowNodes[2] == &closedSlot);
	// Teams locked: six again.
	WOL::GameFlags = 0x100;
	Reset_Rows(&me);
	NetShare::Remove_AI_Rows(Dialog());
	Check("team locked: limit 6", session.PlayerRowNodes[2] == &openSlot && session.PlayerRowNodes[6] == &closedSlot);
	WOL::GameFlags = savedFlags;
	WOL::GameTournament = savedTournament;

	// No computer: false, nothing changed.
	Install();
	session.GameMode = 3;
	Reset_Rows(&me);
	Choose(0x411, Node(&me));
	Choose(0x412, Node(&openSlot));
	Check("none: false", !NetShare::Remove_AI_Rows(Dialog()) && session.PlayerRowNodes[1] == &me && Kept(1)
		&& W23dStage::Calls('E').empty());

	Reset_Rows(nullptr);
	session.Config.AISlots = AISlotsStruct{};
	NetShare::ObserverRow = savedObserver;
	session.GameMode = 0;
	W23dStage::Remove();
}

} // namespace

int main()
{
	StringTable::Labels = new CSFLabel[1]; // a loaded table without labels, kept to the end
	StringTable::LabelCount = 0;
	StringTable::ValueCount = 0;
	StringTable::IsLoaded = true;
	TestOptions();
	TestRemoveAI();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w23d_lobbyprocs: all passed\n");
	return 0;
}
