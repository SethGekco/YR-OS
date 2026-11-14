// SuperClass::ClickFire (wave 13b, upper range): the charge-drain switch
// of a human house and a computer one, the refusals, the lightning storm
// and dominator messages, the one-time weapon taken away, ManualControl,
// PreClick and PostClick, and the recharge restarted; and the out-of-line
// RemoveItem it takes a one-time weapon off ShowTimers with. The launch
// (SuperClass::Launch 0x6CC390) is a pending seam and a handler here.
// Expected values by hand from the disassembly, but for the charge times
// of the switch, from a Python model of the x87 (exact rationals rounded
// toward zero): 250 * 0.3 is 74 there, 75 under nearest rounding.
// VERIFIES 0x6CB920
// VERIFIES 0x6CE320
#include "bitfont/bitfont.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "messagelist/messagelistclass.h"
#include "object/pointerexpirednotification.h"
#include "rules/rulesclass.h"
#include "runtime/pending.h"
#include "session/sessionclass.h"
#include "super/lightningstorm.h"
#include "super/psydom.h"
#include "super/superclass.h"
#include "super/superweapontypeclass.h"
#include "text/stringtable.h"
#include "ui/textlabelclass.h"

#include <cstdio>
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

bool SameText(WideChar const * left, char const * right)
{
	while (*left != 0 && *left == static_cast<WideChar>(*right)) {
		++left;
		++right;
	}
	return *left == static_cast<WideChar>(*right);
}

struct Launch
{
	int Count = 0;
	SuperClass * Super = nullptr;
	CellStruct Cell{};
	bool IsPlayer = false;
	// What the weapon looked like when it was launched.
	bool ReadyThen = false;
	int StateThen = 0;
	int LeftThen = 0;
};

Launch launch;

void Install()
{
	Pending::Install(0x6CC390, [](SuperClass * super, CellStruct const * cell, bool isPlayer) {
		++launch.Count;
		launch.Super = super;
		launch.Cell = *cell;
		launch.IsPlayer = isPlayer;
		launch.ReadyThen = super->IsReady;
		launch.StateThen = super->ChargeDrainState;
		launch.LeftThen = super->RechargeTimer.TimeLeft;
	});
}

SuperWeaponTypeClass type;
HouseClass house;
RulesClass rules; // the message list's AddMessage reads IncomingMessage too
SuperClass super{};
CellStruct const cell{12, 34};

// A present, ready weapon of an ordinary type (kind 0), its timer running
// since frame 900 with 50 frames on it, at frame 1000.
void Fresh()
{
	type.RechargeTime = 600;
	type.Type = 0;
	type.UseChargeDrain = false;
	type.PreClick = false;
	type.PostClick = false;
	type.ManualControl = false;
	super.Type = &type;
	super.Owner = &house;
	super.CustomChargeTime = -1;
	super.RechargeTimer.StartTime = 900;
	super.RechargeTimer.TimeLeft = 50;
	super.IsPresent = true;
	super.IsReady = true;
	super.IsOneTime = false;
	super.IsSuspended = false;
	super.Animation = nullptr;
	super.AnimationGotInvalid = false;
	super.CameoChargeState = 17;
	super.ChargeDrainState = 5;
	Unsorted::CurrentFrame = 1000;
	launch = Launch{};
}

void TestChargeDrain()
{
	int const savedMode = SessionClass::Instance.GameMode;
	SessionClass::Instance.GameMode = 0; // a campaign: in player control counts as human

	// A human house's draining weapon (state 2) is switched off: back to
	// charging, the 200 frames left of its drain turned back into charge,
	// 600 - 200 / 3 = 533.33, so 533 frames; not launched.
	rules.ChargeToDrainRatio = 3.0;
	Fresh();
	type.UseChargeDrain = true;
	house.IsHumanPlayer = false;
	house.IsInPlayerControl = true;
	super.ChargeDrainState = 2;
	super.RechargeTimer.StartTime = 900;
	super.RechargeTimer.TimeLeft = 300;
	Check("drain off: false, not launched", !super.ClickFire(true, cell) && launch.Count == 0);
	Check("drain off: charging, 533 frames from now", super.ChargeDrainState == 1
		&& super.RechargeTimer.StartTime == 1000 && super.RechargeTimer.TimeLeft == 533);
	Check("drain off: nothing else", super.IsReady && super.IsPresent && super.CameoChargeState == 17);

	// A timer run out has nothing left: the full time; a stopped one keeps
	// its frames; a custom time counts.
	Fresh();
	type.UseChargeDrain = true;
	super.ChargeDrainState = 2;
	super.RechargeTimer.StartTime = 100;
	super.RechargeTimer.TimeLeft = 300;
	super.ClickFire(true, cell);
	Check("drain off, run out: the full time", super.RechargeTimer.TimeLeft == 600 && super.RechargeTimer.StartTime == 1000);
	Fresh();
	type.UseChargeDrain = true;
	rules.ChargeToDrainRatio = 0.3;
	super.CustomChargeTime = 450;
	super.ChargeDrainState = 2;
	super.RechargeTimer.StartTime = -1;
	super.RechargeTimer.TimeLeft = 70;
	super.ClickFire(false, cell);
	// 450 - 70 / 0.3 = 216.67.
	Check("drain off, stopped, custom: 216", super.RechargeTimer.TimeLeft == 216 && super.ChargeDrainState == 1);

	// A charging weapon (state 1) is switched on: it drains for the charge
	// it holds, (600 - 350) * 0.3 = 74 under the game's rounding, and is
	// launched with its state already 2.
	Fresh();
	type.UseChargeDrain = true;
	rules.ChargeToDrainRatio = 0.3;
	super.ChargeDrainState = 1;
	super.RechargeTimer.StartTime = 950;
	super.RechargeTimer.TimeLeft = 400;
	Check("drain on: false", !super.ClickFire(true, cell));
	Check("drain on: launched at the cell by the player", launch.Count == 1 && launch.Super == &super
		&& launch.Cell.X == 12 && launch.Cell.Y == 34 && launch.IsPlayer);
	Check("drain on: draining before the launch", launch.StateThen == 2 && launch.LeftThen == 74);
	Check("drain on: 74 frames from now", super.ChargeDrainState == 2 && super.RechargeTimer.StartTime == 1000
		&& super.RechargeTimer.TimeLeft == 74);

	// Any other state: nothing.
	for (int state : {0, -1, 3}) {
		Fresh();
		type.UseChargeDrain = true;
		super.ChargeDrainState = state;
		Check("drain, other state: nothing", !super.ClickFire(true, cell) && launch.Count == 0
			&& super.ChargeDrainState == state && super.RechargeTimer.StartTime == 900 && super.RechargeTimer.TimeLeft == 50);
	}

	// A computer house's weapon is launched while its firestorm is off,
	// whatever its state, which stays.
	Fresh();
	type.UseChargeDrain = true;
	house.IsInPlayerControl = false;
	house.FirestormActive = false;
	super.ChargeDrainState = 0;
	Check("computer: false, launched", !super.ClickFire(false, cell) && launch.Count == 1 && !launch.IsPlayer
		&& super.ChargeDrainState == 0 && super.RechargeTimer.TimeLeft == 50);
	Fresh();
	type.UseChargeDrain = true;
	house.FirestormActive = true;
	Check("computer, firestorm on: nothing", !super.ClickFire(false, cell) && launch.Count == 0);
	house.FirestormActive = false;

	// Outside a campaign only a human player counts as human.
	Fresh();
	type.UseChargeDrain = true;
	SessionClass::Instance.GameMode = 1;
	house.IsInPlayerControl = true;
	super.ChargeDrainState = 2;
	Check("skirmish, in player control: a computer's launch", !super.ClickFire(true, cell) && launch.Count == 1
		&& super.ChargeDrainState == 2);
	house.IsInPlayerControl = false;

	SessionClass::Instance.GameMode = savedMode;
}

void TestRefused()
{
	// Not ready, not present, or a stopped timer: nothing.
	Fresh();
	super.IsReady = false;
	Check("not ready: nothing", !super.ClickFire(true, cell) && launch.Count == 0);
	Fresh();
	super.IsPresent = false;
	Check("not present: nothing", !super.ClickFire(true, cell) && launch.Count == 0);
	Fresh();
	super.RechargeTimer.StartTime = -1;
	Check("stopped: nothing", !super.ClickFire(true, cell) && launch.Count == 0 && super.IsReady
		&& super.CameoChargeState == 17);
}

void TestMessages()
{
	// A font whose every character is glyph 1, and an empty string table:
	// a label comes back as "MISSING:'<label>'" (as w11m_supereffects_test
	// sets it up).
	static std::vector<unsigned short> symbols(0x10000, 1);
	static unsigned char bitmaps[32] = {4};
	static BitFont::InternalData data{};
	data.SymbolDataSize = 1;
	data.SymbolTable = symbols.data();
	data.Bitmaps = bitmaps;
	static BitFont font;
	font.InternalPTR = &data;
	font.DefaultGlyph = nullptr;
	font.LineHeight = 10;
	font.TabWidth = 8;
	font.CharSpacing = 1;
	BitFont * const savedFont = BitFont::Instance;
	BitFont::Instance = &font;
	static CSFLabel noLabel{};
	CSFLabel * const savedLabels = StringTable::Labels;
	int const savedCount = StringTable::LabelCount;
	StringTable::Labels = &noLabel;
	StringTable::LabelCount = 0;
	HouseClass * const savedPlayer = HouseClass::CurrentPlayer;
	HouseClass::CurrentPlayer = nullptr;
	MessageListClass & list = MessageListClass::Instance;

	// A lightning storm while one is deferred: refused; the player is
	// told, the computer not.
	list.Init(10, 20, 3, 100, 0, 5, 5, 0, 0, 0, 400);
	Fresh();
	type.Type = 2;
	LightningStorm::Active = false;
	LightningStorm::Deferment = 5;
	Check("storm deferred, computer: refused, no line", !super.ClickFire(false, cell) && launch.Count == 0
		&& list.MessageList == nullptr && super.IsReady);
	Check("storm deferred, player: refused", !super.ClickFire(true, cell) && launch.Count == 0 && super.IsReady);
	Check("storm deferred, player: told", list.MessageList != nullptr
		&& SameText(list.MessageList->Text, "MISSING:'Msg:LightningStormActive'"));
	LightningStorm::Deferment = 0;
	Check("storm, none deferred: launched", !super.ClickFire(true, cell) && launch.Count == 1 && !super.IsReady);

	// A dominator while one is active.
	list.Init(10, 20, 3, 100, 0, 5, 5, 0, 0, 0, 400);
	Fresh();
	type.Type = 7;
	PsyDom::Status = 1;
	Check("dominator active, computer: refused, no line", !super.ClickFire(false, cell) && launch.Count == 0
		&& list.MessageList == nullptr);
	Check("dominator active, player: refused, told", !super.ClickFire(true, cell) && launch.Count == 0
		&& list.MessageList != nullptr && SameText(list.MessageList->Text, "MISSING:'Msg:DominatorActive'"));
	PsyDom::Status = 0;
	Check("dominator, none active: launched", !super.ClickFire(true, cell) && launch.Count == 1);

	// Another kind ignores both.
	list.Init(10, 20, 3, 100, 0, 5, 5, 0, 0, 0, 400);
	Fresh();
	type.Type = 3;
	LightningStorm::Deferment = 5;
	PsyDom::Status = 1;
	Check("chronosphere: launched whatever the storm", !super.ClickFire(true, cell) && launch.Count == 1
		&& list.MessageList == nullptr);
	LightningStorm::Deferment = 0;
	PsyDom::Status = 0;

	list.Init(10, 20, 3, 100, 0, 5, 5, 0, 0, 0, 400);
	HouseClass::CurrentPlayer = savedPlayer;
	StringTable::Labels = savedLabels;
	StringTable::LabelCount = savedCount;
	BitFont::Instance = savedFont;
}

void TestOneTime()
{
	SuperClass other1{};
	SuperClass other2{};
	SuperClass::ShowTimers.Clear();
	SuperClass::ShowTimers.AddItem(&other1);
	SuperClass::ShowTimers.AddItem(&super);
	SuperClass::ShowTimers.AddItem(&other2);

	// Fired and taken away: off ShowTimers, the gap closed; true.
	Fresh();
	super.IsOneTime = true;
	Check("one-time: true", super.ClickFire(true, cell) && launch.Count == 1 && launch.ReadyThen);
	Check("one-time: gone", !super.IsOneTime && !super.IsPresent && !super.IsReady);
	Check("one-time: off ShowTimers", SuperClass::ShowTimers.Count == 2 && SuperClass::ShowTimers.Items[0] == &other1
		&& SuperClass::ShowTimers.Items[1] == &other2);
	Check("one-time: the timer left alone", super.RechargeTimer.StartTime == 900 && super.RechargeTimer.TimeLeft == 50
		&& super.CameoChargeState == 17);

	// Not listed: still true.
	Fresh();
	super.IsOneTime = true;
	Check("one-time, not listed: true", super.ClickFire(false, cell) && SuperClass::ShowTimers.Count == 2);

	// A PostClick one-time weapon that is not present: fired, no longer
	// one-time, still ready (PostClick), false.
	Fresh();
	type.PostClick = true;
	super.IsOneTime = true;
	super.IsPresent = false;
	Check("one-time, absent, PostClick: false", !super.ClickFire(true, cell) && launch.Count == 1);
	Check("one-time, absent, PostClick: still ready, no longer one-time", super.IsReady && !super.IsOneTime);

	// 0x6CE320 by itself: an index past the end, the last one, the first.
	DynamicVectorClass<SuperClass *> & timers = SuperClass::ShowTimers;
	Check("remove: past the end", !timers.RemoveItem(2) && timers.Count == 2);
	Check("remove: the last", timers.RemoveItem(1) && timers.Count == 1 && timers.Items[0] == &other1);
	timers.AddItem(&other2);
	Check("remove: the first", timers.RemoveItem(0) && timers.Count == 1 && timers.Items[0] == &other2);
	SuperClass::ShowTimers.Clear();
}

void TestRecharge()
{
	// ManualControl: the timer set to the full time and stopped.
	Fresh();
	type.ManualControl = true;
	Check("manual: false", !super.ClickFire(true, cell) && launch.Count == 1);
	Check("manual: stopped with the full time", super.RechargeTimer.StartTime == -1 && super.RechargeTimer.TimeLeft == 600
		&& super.CameoChargeState == -1 && !super.IsReady);
	Fresh();
	type.ManualControl = true;
	type.RechargeTime = -5;
	super.ClickFire(true, cell);
	Check("manual, a negative time: none left", super.RechargeTimer.StartTime == -1 && super.RechargeTimer.TimeLeft == 0);

	// PreClick or PostClick: the timer left alone; PostClick fires without
	// being charged and stays ready.
	Fresh();
	type.PreClick = true;
	Check("preclick: false, fired", !super.ClickFire(true, cell) && launch.Count == 1 && !super.IsReady);
	Check("preclick: the timer left alone", super.RechargeTimer.StartTime == 900 && super.CameoChargeState == 17);
	Fresh();
	type.PostClick = true;
	super.IsReady = false;
	super.RechargeTimer.StartTime = -1;
	Check("postclick, not charged: fired", !super.ClickFire(true, cell) && launch.Count == 1 && !launch.ReadyThen);
	Check("postclick: the timer left alone", super.RechargeTimer.StartTime == -1 && super.RechargeTimer.TimeLeft == 50
		&& super.CameoChargeState == 17 && !super.IsReady);

	// An ordinary weapon recharges: the full time from now, the cameo
	// state forgotten, a dead animation's entry gone; the charge-drain
	// state left alone (not a charge-drain type).
	DynamicVectorClass<AbstractClass *> & watchers = PointerExpiredNotification::NotifyInvalidAnim.Array;
	Fresh();
	super.AnimationGotInvalid = true;
	watchers.AddItem(&super);
	int const listed = watchers.Count;
	Check("recharge: false", !super.ClickFire(true, cell) && launch.Count == 1 && launch.ReadyThen);
	Check("recharge: restarted", !super.IsReady && super.RechargeTimer.StartTime == 1000
		&& super.RechargeTimer.TimeLeft == 600 && super.CameoChargeState == -1 && super.ChargeDrainState == 5);
	Check("recharge: the dead animation forgotten", !super.AnimationGotInvalid && watchers.Count == listed - 1
		&& watchers.FindItemIndex(&super) == -1);

	// Suspended: not restarted.
	Fresh();
	super.IsSuspended = true;
	Check("suspended: fired, not restarted", !super.ClickFire(true, cell) && launch.Count == 1
		&& super.RechargeTimer.StartTime == 900 && super.RechargeTimer.TimeLeft == 50 && super.CameoChargeState == 17);
}

} // namespace

int main()
{
	RulesClass::Instance = &rules;
	Install();
	TestChargeDrain();
	TestRefused();
	TestMessages();
	TestOneTime();
	TestRecharge();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
