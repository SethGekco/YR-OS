// The order and view commands of command/commands.h (wave 18b, middle
// range): their INI names, the texts the options dialog shows, their
// deletion through the base, and what Execute does, on the wave 10a world.
// Expected values by hand from the disassembly. No string table is loaded,
// so each label gives its own "missing" text, asked of the table again here.
//
// The selected object is a recorder (as in tests/w17u_uicommands_test.cpp):
// what it is asked (ClickedEvent, ClickedMission) is noted. The view's
// place is TacticalCoord1 with ArmageddonMode on, so nothing is clamped:
// X = (60x / 2 - 60y / 2) / 256 and Y = (30x / 2 + 30y / 2) / 256 at
// height 0 (the arithmetic of w17u's view checks); the base jump's view
// is TacticalClass::SetTacticalPosition's for the construction yard, asked
// by hand first (as in tests/w11x_map_test.cpp). The voices are off.
//
// Not covered: Delete's Execute (the beacon manager, tested with its
// helper in tests/w18a_beacondelete_test.cpp).
// VERIFIES 0x538280
// VERIFIES 0x536B10
// VERIFIES 0x536B20
// VERIFIES 0x536B40
// VERIFIES 0x536B60
// VERIFIES 0x536B80
// VERIFIES 0x5382C0
// VERIFIES 0x536C10
// VERIFIES 0x536C20
// VERIFIES 0x536C40
// VERIFIES 0x536C60
// VERIFIES 0x536C80
// VERIFIES 0x5382A0
// VERIFIES 0x536B90
// VERIFIES 0x536BA0
// VERIFIES 0x536BC0
// VERIFIES 0x536BE0
// VERIFIES 0x536C00
// VERIFIES 0x538260
// VERIFIES 0x536C90
// VERIFIES 0x536CA0
// VERIFIES 0x536CC0
// VERIFIES 0x536CE0
// VERIFIES 0x536D00
// VERIFIES 0x538240
// VERIFIES 0x536D10
// VERIFIES 0x536D20
// VERIFIES 0x536D40
// VERIFIES 0x536D60
// VERIFIES 0x536D80
// VERIFIES 0x538220
// VERIFIES 0x536D90
// VERIFIES 0x536DA0
// VERIFIES 0x536DC0
// VERIFIES 0x536DE0
// VERIFIES 0x536E00
// VERIFIES 0x538200
// VERIFIES 0x536E30
// VERIFIES 0x536E40
// VERIFIES 0x536E60
// VERIFIES 0x536E80
// VERIFIES 0x536EA0
// VERIFIES 0x5381E0
// VERIFIES 0x536EB0
// VERIFIES 0x536EC0
// VERIFIES 0x536EE0
// VERIFIES 0x536F00
// VERIFIES 0x536F20
// VERIFIES 0x5381C0
// VERIFIES 0x536F30
// VERIFIES 0x536F40
// VERIFIES 0x536F60
// VERIFIES 0x536F80
// VERIFIES 0x536FA0
// VERIFIES 0x5381A0
// VERIFIES 0x536FB0
// VERIFIES 0x536FC0
// VERIFIES 0x536FE0
// VERIFIES 0x537000
// VERIFIES 0x537020
// VERIFIES 0x538160
// VERIFIES 0x5370C0
// VERIFIES 0x5370D0
// VERIFIES 0x5370F0
// VERIFIES 0x537110
// VERIFIES 0x537130
// VERIFIES 0x5384A0
// VERIFIES 0x537F20
// VERIFIES 0x537F30
// VERIFIES 0x537F50
// VERIFIES 0x537F70
#include "w10a_world.h"

#include "audio/vocclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "command/commands.h"
#include "display/displayclass.h"
#include "event/eventclass.h"
#include "object/objectclass.h"
#include "planning/planningtokenclass.h"
#include "platform/time.h"
#include "radar/radareventclass.h"
#include "session/sessionclass.h"
#include "techno/technoclass.h"
#include "text/stringtable.h"
#include "ui/wwmouseclass.h"

#include <cstring>
#include <string>
#include <vector>

using namespace W10a;

namespace {

World * world = nullptr;

bool Same(WideChar const * text, char const * label)
{
	WideChar const * const expected = StringTable::LoadString(label, nullptr, "", 0);
	if (text == nullptr || expected == nullptr) {
		return false;
	}
	for (int i = 0;; ++i) {
		if (text[i] != expected[i]) {
			return false;
		}
		if (text[i] == 0) {
			return true;
		}
	}
}

template<class Command>
void CheckTexts(char const * what, char const * name, char const * label, char const * category,
	char const * description)
{
	Command command;
	CommandClass const & base = command;
	std::string const prefix = what;
	Check((prefix + ": name").c_str(), base.GetName() != nullptr && std::strcmp(base.GetName(), name) == 0);
	Check((prefix + ": UI name").c_str(), Same(base.GetUIName(), label));
	Check((prefix + ": category").c_str(), Same(base.GetUICategory(), category));
	Check((prefix + ": description").c_str(), Same(base.GetUIDescription(), description));
	Check((prefix + ": CommandClass's slots").c_str(), !base.PreventCombinationOverride(0) && base.ExtraTriggerCondition(0)
		&& !base.ExtraTriggerCondition(0x800) && !base.CheckLoop55E020(0));
	// The deleting destructor through the base.
	CommandClass * const made = new Command;
	delete made;
}

void TestTexts()
{
	CheckTexts<StopCommandClass>("stop", "StopObject", "TXT_STOP_OBJECT", "TXT_CONTROL", "TXT_STOP_OBJECT_DESC");
	CheckTexts<DeployCommandClass>("deploy", "DeployObject", "TXT_DEPLOY_OBJECT", "TXT_CONTROL",
		"TXT_DEPLOY_OBJECT_DESC");
	CheckTexts<AllToCheerCommandClass>("cheer", "AllToCheer", "Cmnd:AllCheer", "TXT_CONTROL", "Cmnd:AllCheerDesc");
	CheckTexts<GuardCommandClass>("guard", "GuardObject", "TXT_GUARD", "TXT_CONTROL", "TXT_GUARD_DESC");
	CheckTexts<ScatterCommandClass>("scatter", "ScatterObject", "TXT_SCATTER", "TXT_CONTROL", "TXT_SCATTER_DESC");
	CheckTexts<CenterViewCommandClass>("centre view", "CenterView", "TXT_CENTER_VIEW", "TXT_SELECTION",
		"TXT_CENTER_VIEW_DESC");
	CheckTexts<CenterBaseCommandClass>("centre base", "CenterBase", "TXT_CENTER_BASE", "TXT_SELECTION",
		"TXT_CENTER_BASE_DESC");
	CheckTexts<AllianceCommandClass>("alliance", "ToggleAlliance", "TXT_ALLIANCE", "TXT_CONTROL", "TXT_ALLIANCE_DESC");
	CheckTexts<ToggleRepairCommandClass>("repair", "ToggleRepair", "TXT_REPAIR_MODE", "TXT_INTERFACE",
		"TXT_REPAIR_MODE_DESC");
	CheckTexts<ToggleSellCommandClass>("sell", "ToggleSell", "TXT_SELL_MODE", "TXT_INTERFACE", "TXT_SELL_MODE_DESC");
	CheckTexts<CenterREventCommandClass>("radar event", "CenterOnRadarEvent", "TXT_RADAR_EVENT", "TXT_INTERFACE",
		"TXT_RADAR_EVENT_DESC");
	CheckTexts<DeleteCommandClass>("delete", "Delete", "Cmnd:Delete", "TXT_INTERFACE", "Cmnd:DeleteDesc");
}

struct MissionAsked
{
	Mission What;
	AbstractClass * Target;
};

// What the commands ask of a techno (a foot of the kind Aircraft: no Unit
// or Infantry cast).
struct Recorder : FakeFoot
{
	Recorder() : FakeFoot(AbstractType::Aircraft) {}
	bool IsControllable() const override { return true; }
	bool IsActive() const override { return true; }
	bool vt_entry_310() const override { return true; }
	bool CanDeploySlashUnload() const override { return true; }
	CellClass * GetCellAgain() const override { return Cell; }
	bool ClickedEvent(EventType type) override
	{
		Events.push_back(type);
		return true;
	}
	bool ClickedMission(Mission mission, AbstractClass * target, AbstractClass *, AbstractClass *) override
	{
		Missions.push_back(MissionAsked{mission, target});
		return true;
	}
	void Forget()
	{
		Events.clear();
		Missions.clear();
	}
	CellClass * Cell = nullptr;
	std::vector<EventType> Events;
	std::vector<MissionAsked> Missions;
};

class TestMouse : public WWMouseClass
{
public:
	void ShowCursor() override {}
};

HouseClass * player = nullptr;
HouseClass * enemy = nullptr;

void ClearOut()
{
	EventClass::OutList.Count = 0;
	EventClass::OutList.Head = 0;
	EventClass::OutList.Tail = 0;
}

bool Asked(std::vector<EventType> const & events, EventType type)
{
	return events.size() == 1 && events[0] == type;
}

bool ViewAt(int x, int y)
{
	return world->Tactical.TacticalCoord1.X == x && world->Tactical.TacticalCoord1.Y == y;
}

void Select(Recorder & object)
{
	ObjectClass::CurrentObjects.Clear();
	ObjectClass * const self = &object;
	ObjectClass::CurrentObjects.AddItem(self);
	object.IsSelected = true;
}

void TestOrders()
{
	Recorder pick;
	pick.Owner = player;
	pick.Cell = &world->At(5, 5);
	pick.Location = CoordStruct{1280, 1280, 0};
	ObjectClass::CurrentObjects.Clear();
	PlanningNodeClass::PlanningModeActive = false;

	// Nothing selected: nothing asked.
	StopCommandClass().Execute(0);
	ScatterCommandClass().Execute(0);
	DeployCommandClass().Execute(0);
	GuardCommandClass().Execute(0);
	Check("orders: nothing selected, nothing asked", pick.Events.empty() && pick.Missions.empty());

	Select(pick);
	StopCommandClass().Execute(0);
	Check("stop: an Idle event", Asked(pick.Events, EventType::Idle));
	pick.Forget();
	ScatterCommandClass().Execute(0);
	Check("scatter: a Scatter event", Asked(pick.Events, EventType::Scatter));
	pick.Forget();
	DeployCommandClass().Execute(0);
	Check("deploy: a Deploy event", Asked(pick.Events, EventType::Deploy));
	pick.Forget();
	GuardCommandClass().Execute(0);
	Check("guard: Area_Guard on its cell", pick.Missions.size() == 1 && pick.Missions[0].What == Mission::Area_Guard
		&& pick.Missions[0].Target == &world->At(5, 5) && pick.Events.empty());
	pick.Forget();
	ObjectClass::CurrentObjects.Clear();
	pick.IsSelected = false;
}

void TestCheer()
{
	ClearOut();
	world->Rules.MaximumCheerRate = 50;
	TechnoClass::CheerFrame = 40;
	Unsorted::CurrentFrame = 90;
	SessionClass::Instance.MultiplayerObserver = 0;
	AllToCheerCommandClass command;
	command.Execute(0);
	Check("cheer: 50 frames, not more: nothing", EventClass::OutList.Count == 0 && TechnoClass::CheerFrame == 40);
	Unsorted::CurrentFrame = 91;
	command.Execute(0);
	Check("cheer: an AllCheer of the player's", EventClass::OutList.Count == 1
		&& EventClass::OutList[0].Type == EventType::AllCheer && EventClass::OutList[0].HouseIndex == 2
		&& EventClass::OutList[0].Frame == 91u);
	Check("cheer: the frame noted", TechnoClass::CheerFrame == 91);
	ClearOut();
	TechnoClass::CheerFrame = 0;
	Unsorted::CurrentFrame = 100;
	world->Rules.MaximumCheerRate = 1;
}

void TestAlliance()
{
	ClearOut();
	RulesClass & rules = world->Rules;
	rules.AlliesAllowed = true;
	rules.AllyChangeAllowed = true;
	world->Scenario.SpecialFlags = 0;
	SessionClass::Instance.GameMode = 3;
	player->Defeated = false;
	enemy->IsHumanPlayer = true;
	AllianceCommandClass command;
	ObjectClass::CurrentObjects.Clear();
	command.Execute(0);
	Check("alliance: nothing selected, nothing", EventClass::OutList.Count == 0);

	Recorder theirs;
	theirs.Owner = enemy;
	Select(theirs);
	command.Execute(0);
	Check("alliance: an Ally event for the owner", EventClass::OutList.Count == 1
		&& EventClass::OutList[0].Type == EventType::Ally && EventClass::OutList[0].HouseIndex == 2
		&& EventClass::OutList[0].Ally.HouseID == 3 && EventClass::OutList[0].Frame == 100u);
	ClearOut();
	// The player's own object: nothing.
	theirs.Owner = player;
	command.Execute(0);
	Check("alliance: one's own, nothing", EventClass::OutList.Count == 0);
	ObjectClass::CurrentObjects.Clear();
	theirs.IsSelected = false;
	enemy->IsHumanPlayer = false;
	SessionClass::Instance.GameMode = 0;
}

void TestModes()
{
	DisplayClass & display = DisplayClass::Instance;
	display.CurrentBuildingType = nullptr;
	display.RepairMode = display.SellMode = display.PowerToggleMode = display.PlanningMode = false;
	display.PlaceBeaconMode = false;
	player->OwnedBuildings = 1;

	ToggleRepairCommandClass repair;
	ToggleSellCommandClass sell;
	repair.Execute(0);
	Check("repair: on", display.RepairMode && !display.SellMode);
	sell.Execute(0);
	Check("sell: on, repair off", display.SellMode && !display.RepairMode);
	sell.Execute(0);
	Check("sell: off again", !display.SellMode && !display.RepairMode);
	repair.Execute(0);
	repair.Execute(0);
	Check("repair: toggled twice, off", !display.RepairMode);

	// Without a building of the player's the modes stay off.
	player->OwnedBuildings = 0;
	repair.Execute(0);
	sell.Execute(0);
	Check("modes: no building, off", !display.RepairMode && !display.SellMode);
}

void TestView()
{
	Unsorted::ArmageddonMode = true;
	CenterViewCommandClass centre;

	// Nothing selected: the view stays, nothing redrawn.
	ObjectClass::CurrentObjects.Clear();
	world->Tactical.TacticalCoord1 = Point2D{-1, -1};
	unsigned char redraws = MapClass::Instance.Redraws;
	centre.Execute(0);
	Check("centre view: nothing selected, nothing", ViewAt(-1, -1) && MapClass::Instance.Redraws == redraws);

	// One object at (1280, 1280, 0): X = (38400 - 38400) / 256 = 0,
	// Y = (19200 + 19200) / 256 = 150; the sidebar redrawn once.
	Recorder pick;
	pick.Location = CoordStruct{1280, 1280, 0};
	Select(pick);
	centre.Execute(0);
	Check("centre view: on the selection", ViewAt(0, 150));
	Check("centre view: the sidebar redrawn", MapClass::Instance.Redraws == static_cast<unsigned char>(redraws + 1));
	ObjectClass::CurrentObjects.Clear();
	pick.IsSelected = false;

	// The radar event: the newest one, (5, 6) at level 2: the cell's
	// centre (1408, 1664) less 256 each: (1152, 1408), the view at
	// (-30, 150); the time noted.
	for (CellStruct & cell : RadarEventClass::LastEventCells) {
		cell = CellStruct{0, 0};
	}
	RadarEventClass::LastEventCells[2] = CellStruct{5, 6};
	RadarEventClass::LastEventIndex = 2;
	RadarEventClass::LastEventCursor = 0;
	world->At(5, 6).Level = 2;
	world->Tactical.TacticalCoord1 = Point2D{-1, -1};
	TechnoClass::EventJumpTime = Platform_TimeGetTime() - 10000;
	unsigned const before = Platform_TimeGetTime();
	CenterREventCommandClass().Execute(0);
	unsigned const after = Platform_TimeGetTime();
	Check("radar event: the newest", ViewAt(-30, 150) && RadarEventClass::LastEventCursor == 2);
	Check("radar event: the time noted", TechnoClass::EventJumpTime - before <= after - before);
	world->At(5, 6).Level = 0;
	RadarEventClass::LastEventIndex = -1;
	Unsorted::ArmageddonMode = false;
}

void TestCenterBase()
{
	Unsorted::ArmageddonMode = true;
	static BuildingTypeClass yardType;
	yardType.ConstructionYard = true;
	FakeBuilding yard;
	yard.Type = &yardType;
	yard.Owner = player;
	yard.InLimbo = false;
	yard.Location = CoordStruct{4 * 256 + 128, 9 * 256 + 128, 0};
	BuildingClass * buildings[1] = {&yard};
	LentArray<BuildingClass *> lent(player->Buildings, buildings, 1);
	CoordStruct where;
	yard.GetCoords(&where);
	world->Tactical.SetTacticalPosition(&where);
	Point2D const expected = world->Tactical.TacticalCoord1;
	world->Tactical.TacticalCoord1 = Point2D{-1, -1};
	DisplayClass::Instance.CurrentBuildingType = nullptr;
	unsigned char const redraws = MapClass::Instance.Redraws;
	CenterBaseCommandClass().Execute(0);
	Check("centre base: the view on the construction yard", ViewAt(expected.X, expected.Y) && !ViewAt(-1, -1));
	Check("centre base: the sidebar redrawn", MapClass::Instance.Redraws == static_cast<unsigned char>(redraws + 1));
	Retire(yard); // the destructor is real (tests/fakes.h)
	Unsorted::ArmageddonMode = false;
}

} // namespace

int main()
{
	static World theWorld;
	world = &theWorld;
	VocClass::VoicesEnabled = false;
	static TestMouse mouse;
	WWMouseClass::Instance = &mouse;
	DisplayClass::MouseShape = nullptr;
	DisplayClass::CursorShown = true; // the cursor calls change nothing

	player = new HouseClass;
	player->ArrayIndex = 2;
	player->IsInPlayerControl = true;
	enemy = new HouseClass;
	enemy->ArrayIndex = 3;
	HouseClass::CurrentPlayer = player;

	TestTexts();
	TestOrders();
	TestCheer();
	TestAlliance();
	TestModes();
	TestView();
	TestCenterBase();

	ObjectClass::CurrentObjects.Clear();
	HouseClass::CurrentPlayer = nullptr;
	WWMouseClass::Instance = nullptr;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
