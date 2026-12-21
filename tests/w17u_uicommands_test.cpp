// The keyboard commands' helpers of UICmnds.cpp (wave 17b, upper range) and
// TechnoClass::ClickedEvent, on the wave 10a world.
//
// Expected values by hand from the pseudocode and the disassembly. The
// objects are recorders: what each is asked (ClickedEvent, ClickedMission,
// Select, Deselect) is noted, and their answers to the slots the commands
// test are the test's. Select and Deselect put the object into the
// selection and take it out (UnselectAll asks the first one until the list
// is empty). The command sounds go through VocClass::PlayGlobal with the
// voices off, so they are not seen here. The string table is empty: a
// message comes out as "MISSING:'<label>'" (as w16a_clicks_test sets it
// up). The view's place is TacticalCoord1 after SetTacticalPosition, with
// ArmageddonMode on so that nothing is clamped: X = (Half(60x) +
// Half(-60y)) / 256 and Y = (Half(30x) + Half(30y)) / 256 at height 0.
// VERIFIES 0x6FFE00
// VERIFIES 0x730970
// VERIFIES 0x730990
// VERIFIES 0x730A10
// VERIFIES 0x730AF0
// VERIFIES 0x730D60
// VERIFIES 0x730EA0
// VERIFIES 0x730F30
// VERIFIES 0x730FE0
// VERIFIES 0x731060
// VERIFIES 0x7310D0
// VERIFIES 0x7311C0
// VERIFIES 0x7313A0
// VERIFIES 0x7314C0
// VERIFIES 0x731840
// VERIFIES 0x7318F0
// VERIFIES 0x731A30
// VERIFIES 0x731AF0
// VERIFIES 0x734120
#include "w10a_world.h"

#include "audio/audiocontroller.h"
#include "audio/vocclass.h"
#include "bitfont/bitfont.h"
#include "buildingtype/buildingtypeclass.h"
#include "display/displayclass.h"
#include "event/eventclass.h"
#include "game/typeselecting.h"
#include "game/uicommands.h"
#include "ini/cciniclass.h"
#include "infantry/infantryclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "library/delta6.h"
#include "library/library.h"
#include "messagelist/messagelistclass.h"
#include "planning/planningtokenclass.h"
#include "platform/time.h"
#include "radar/radareventclass.h"
#include "session/sessionclass.h"
#include "text/stringtable.h"
#include "ui/textlabelclass.h"
#include "ui/wwmouseclass.h"
#include "unit/unitclass.h"
#include "unittype/unittypeclass.h"
#include "w15a_ownedfont.h"

#include <cstring>
#include <vector>

using namespace W10a;

namespace {

bool SameText(WideChar const * left, char const * right)
{
	if (left == nullptr) {
		return false;
	}
	while (*left != 0 && *left == static_cast<WideChar>(*right)) {
		++left;
		++right;
	}
	return *left == static_cast<WideChar>(*right);
}

struct MissionAsked
{
	Mission What;
	AbstractClass * Target;
	AbstractClass * TargetCell;
	AbstractClass * NearestCell;
};

// What the commands ask of a techno and do to it.
template<class Base>
struct Recorder : Base
{
	using Base::Base;

	bool IsControllable() const override { return Controllable; }
	bool IsActive() const override { return Active; }
	bool vt_entry_310() const override { return Slot196; }
	bool CanDeploySlashUnload() const override { return Slot197; }
	bool CanAttackOnTheMove() const override { return AttacksMoving; }
	int GetOccupantCount() const override { return Occupants; }
	CellClass * GetCellAgain() const override { return Cell; }
	bool ClickedEvent(EventType type) override
	{
		Events.push_back(type);
		return EventAnswer;
	}
	bool ClickedMission(Mission mission, AbstractClass * target, AbstractClass * targetCell,
		AbstractClass * nearestCell) override
	{
		Missions.push_back(MissionAsked{mission, target, targetCell, nearestCell});
		return MissionAnswer;
	}
	bool Select() override
	{
		++Selects;
		FeedbackAtSelect = TechnoClass::MoveFeedback;
		this->IsSelected = true;
		ObjectClass * const self = this;
		ObjectClass::CurrentObjects.AddItem(self);
		return true;
	}
	void Deselect() override
	{
		++Deselects;
		this->IsSelected = false;
		ObjectClass * const self = this;
		int const index = ObjectClass::CurrentObjects.FindItemIndex(self);
		if (index >= 0) {
			ObjectClass::CurrentObjects.RemoveItem(index);
		}
	}

	void Forget()
	{
		Controllable = Active = Slot196 = Slot197 = AttacksMoving = true;
		EventAnswer = MissionAnswer = true;
		Occupants = 0;
		Events.clear();
		Missions.clear();
		Selects = Deselects = 0;
		FeedbackAtSelect = false;
		this->Group = -1;
		this->IsSelected = false;
		this->InLimbo = false;
		this->Berzerk = false;
	}

	bool Controllable = true;
	bool Active = true;
	bool Slot196 = true;
	bool Slot197 = true;
	bool AttacksMoving = true;
	bool EventAnswer = true;
	bool MissionAnswer = true;
	int Occupants = 0;
	CellClass * Cell = nullptr;
	std::vector<EventType> Events;
	std::vector<MissionAsked> Missions;
	int Selects = 0;
	int Deselects = 0;
	bool FeedbackAtSelect = false;
};

using Pick = Recorder<FakeFoot>; // a foot of the kind Aircraft (no Unit or Infantry cast)
using Structure = Recorder<FakeBuilding>;
using Vehicle = Recorder<FakeUnit>;
using Soldier = Recorder<FakeInfantry>;

// The message lines (as w16a_clicks_test).
struct Lines
{
	Lines()
	{
		static std::vector<unsigned short> symbols(0x10000, 1);
		static unsigned char bitmaps[32] = {4};
		static BitFont::InternalData data{};
		data.SymbolDataSize = 1;
		data.SymbolTable = symbols.data();
		data.Bitmaps = bitmaps;
		W15aFont::Own(font, data, sizeof bitmaps);
		font.DefaultGlyph = nullptr;
		font.LineHeight = 10;
		font.TabWidth = 8;
		font.CharSpacing = 1;
		savedFont = BitFont::Instance;
		BitFont::Instance = &font;
		savedLabels = StringTable::Labels;
		savedCount = StringTable::LabelCount;
		StringTable::Labels = &noLabel;
		StringTable::LabelCount = 0;
		Clear();
	}
	~Lines()
	{
		Clear();
		BitFont::Instance = savedFont;
		StringTable::Labels = savedLabels;
		StringTable::LabelCount = savedCount;
	}
	static void Clear() { MessageListClass::Instance.Init(10, 20, 3, 100, 0, 5, 5, 0, 0, 0, 400); }
	static TextLabelClass * Line(int index)
	{
		TextLabelClass * label = MessageListClass::Instance.MessageList;
		while (label != nullptr && index-- > 0) {
			label = static_cast<TextLabelClass *>(label->GetNext());
		}
		return label;
	}
	static int Count()
	{
		int count = 0;
		while (Line(count) != nullptr) {
			++count;
		}
		return count;
	}
	static bool Only(char const * text) { return Count() == 1 && SameText(Line(0)->Text, text); }

	BitFont font;
	BitFont * savedFont = nullptr;
	CSFLabel noLabel{};
	CSFLabel * savedLabels = nullptr;
	int savedCount = 0;
};

class TestMouse : public WWMouseClass
{
public:
	void ShowCursor() override {}
};

void ClearOut()
{
	EventClass::OutList.Count = 0;
	EventClass::OutList.Head = 0;
	EventClass::OutList.Tail = 0;
}

EventClass const & Out(int index)
{
	return EventClass::OutList[index];
}

bool Asked(std::vector<EventType> const & events, EventType type)
{
	return events.size() == 1 && events[0] == type;
}

// The objects, all made once and kept (TechnoClass's constructor puts each
// into TechnoClass::Array, which the team commands go through in this
// order: a, b, c, d, e, f, the building, u1, u2, u3, i1, i2).
struct Scene
{
	explicit Scene(World & world)
	{
		player = new HouseClass;
		player->ArrayIndex = 2;
		player->IsInPlayerControl = true;
		player->ColorSchemeIndex = 6;
		enemy = new HouseClass;
		enemy->ArrayIndex = 3;
		ally = new HouseClass; // in the player's control, not the player
		ally->ArrayIndex = 4;
		ally->IsInPlayerControl = true;
		HouseClass::CurrentPlayer = player;

		deployerVehicle.IsSimpleDeployer = true;
		harvester.Harvester = true;
		deployerSoldier.Deployer = true;

		int id = 101;
		for (Pick * pick : {&a, &b, &c, &d, &e, &f}) {
			pick->Owner = player;
			pick->UniqueID = id++;
		}
		e.Owner = enemy;
		f.Owner = ally;
		building.Owner = player;
		for (Vehicle * unit : {&u1, &u2, &u3}) {
			unit->Owner = player;
			unit->Type = &deployerVehicle;
		}
		u3.Type = &harvester;
		for (Soldier * soldier : {&i1, &i2}) {
			soldier->Owner = player;
			soldier->Type = &deployerSoldier;
		}
		a.Cell = &world.At(5, 5);
		u1.Cell = &world.At(6, 5);
		u3.Cell = &world.At(7, 5);
		a.Location = CoordStruct{1280, 1280, 0};
		b.Location = CoordStruct{1792, 1280, 0};
		d.Location = CoordStruct{0, 0, 0};
		building.Location = CoordStruct{0, 0, 0};
	}

	void Fresh()
	{
		for (Pick * pick : {&a, &b, &c, &d, &e, &f}) {
			pick->Forget();
		}
		building.Forget();
		for (Vehicle * unit : {&u1, &u2, &u3}) {
			unit->Forget();
			unit->Deployed = false;
			unit->Deploying = false;
			unit->SlaveManager = nullptr;
		}
		for (Soldier * soldier : {&i1, &i2}) {
			soldier->Forget();
			soldier->SequenceAnim = Sequence::Ready;
		}
		ObjectClass::CurrentObjects.Clear();
		ClearOut();
		TechnoClass::MoveFeedback = true;
		SessionClass::Instance.GameMode = 0;
		SessionClass::Instance.MultiplayerObserver = 0;
		PlanningNodeClass::PlanningModeActive = false;
		Planning::WarningShown = false;
		player->Defeated = false;
		enemy->IsHumanPlayer = false;
		Game::SelectionCommandFlag = false;
		Game::LastSelectionCommand = 0;
		DisplayClass & display = DisplayClass::Instance;
		display.CurrentBuildingType = nullptr;
		display.RepairMode = display.SellMode = display.PowerToggleMode = display.PlanningMode = false;
		display.PlaceBeaconMode = false;
		Lines::Clear();
	}

	// Into the selection without being asked.
	static void Selected(std::initializer_list<ObjectClass *> objects)
	{
		for (ObjectClass * object : objects) {
			ObjectClass::CurrentObjects.AddItem(object);
			if (object != nullptr) {
				object->IsSelected = true;
			}
		}
	}

	HouseClass * player = nullptr;
	HouseClass * enemy = nullptr;
	HouseClass * ally = nullptr;
	UnitTypeClass deployerVehicle;
	UnitTypeClass harvester;
	InfantryTypeClass deployerSoldier;
	Pick a{AbstractType::Aircraft};
	Pick b{AbstractType::Aircraft};
	Pick c{AbstractType::Aircraft};
	Pick d{AbstractType::Aircraft};
	Pick e{AbstractType::Aircraft};
	Pick f{AbstractType::Aircraft};
	Structure building;
	Vehicle u1;
	Vehicle u2;
	Vehicle u3;
	Soldier i1;
	Soldier i2;
	FakeObject thing{AbstractType::Terrain};
};

Scene * scene = nullptr;
World * world = nullptr;

void TestClickedEvent()
{
	Scene & s = *scene;
	s.Fresh();
	Unsorted::CurrentFrame = 100;
	// Its own body (slot 221 of TechnoClass, called by name).
	Check("event: taken", s.a.TechnoClass::ClickedEvent(EventType::Deploy));
	Check("event: queued", EventClass::OutList.Count == 1);
	EventClass const & event = Out(0);
	Check("event: a Deploy of the player's house on this frame", event.Type == EventType::Deploy
		&& event.HouseIndex == 2 && event.Frame == 100u);
	Check("event: the techno as its target (id, kind 52)", event.Target.Whom.ID == 101 && event.Target.Whom.RTTI == 52);

	// In planning mode: the refusal told, nothing queued, false.
	PlanningNodeClass::PlanningModeActive = true;
	Check("event, planning: refused", !s.a.TechnoClass::ClickedEvent(EventType::Idle));
	Check("event, planning: nothing queued", EventClass::OutList.Count == 1);
	Check("event, planning: told", Lines::Only("MISSING:'MSG:PlanningModeNoStop'"));
	PlanningNodeClass::PlanningModeActive = false;

	// A full queue: still true (the queue's answer is not looked at).
	EventClass::OutList.Count = 128;
	Check("event, queue full: true", s.b.TechnoClass::ClickedEvent(EventType::Scatter));
	Check("event, queue full: nothing added", EventClass::OutList.Count == 128 && EventClass::OutList.Tail == 1);
	ClearOut();
}

struct CountedSelection : DynamicVectorClass<ObjectClass *>
{
	~CountedSelection() override { ++Deleted; }
	static inline int Deleted = 0;
};

void TestDeleteCommandSelection()
{
	Game::CommandSelection = nullptr;
	Game::DeleteCommandSelection();
	Check("command selection: none, nothing", Game::CommandSelection == nullptr && CountedSelection::Deleted == 0);
	Game::CommandSelection = new CountedSelection;
	Game::DeleteCommandSelection();
	Check("command selection: deleted and forgotten", Game::CommandSelection == nullptr && CountedSelection::Deleted == 1);
}

void TestDeploy()
{
	Scene & s = *scene;
	s.Fresh();
	Game::DeploySelected();
	Check("deploy: nothing selected, nothing asked", s.a.Events.empty() && s.building.Events.empty());

	// A building of the player's with occupants first: only it is asked.
	s.building.Occupants = 2;
	Scene::Selected({&s.building, &s.a});
	Game::DeploySelected();
	Check("deploy, occupied building: it alone", Asked(s.building.Events, EventType::Deploy) && s.a.Events.empty());
	// Of a house nobody controls: the common way, both asked.
	s.Fresh();
	s.building.Occupants = 2;
	s.building.Owner = s.enemy;
	Scene::Selected({&s.building, &s.a});
	Game::DeploySelected();
	Check("deploy, an enemy's occupied building: everyone", Asked(s.building.Events, EventType::Deploy)
		&& Asked(s.a.Events, EventType::Deploy));
	s.building.Owner = s.player;
	// Without occupants: the common way too.
	s.Fresh();
	Scene::Selected({&s.building, &s.a});
	Game::DeploySelected();
	Check("deploy, empty building: everyone", Asked(s.building.Events, EventType::Deploy) && Asked(s.a.Events, EventType::Deploy));

	// The common way: controllable or else active, slots 196 and 197, not
	// berzerk; a thing that is no techno is passed over.
	s.Fresh();
	s.b.Controllable = false;
	s.c.Controllable = false;
	s.c.Active = false;
	s.d.Slot196 = false;
	s.e.Slot197 = false;
	s.f.Berzerk = true;
	Scene::Selected({&s.a, &s.b, &s.c, &s.thing, &s.d, &s.e, &s.f});
	Game::DeploySelected();
	Check("deploy: the controllable one", Asked(s.a.Events, EventType::Deploy));
	Check("deploy: the active one", Asked(s.b.Events, EventType::Deploy));
	Check("deploy: neither, not asked", s.c.Events.empty());
	Check("deploy: slot 196 or 197 no, berzerk: not asked", s.d.Events.empty() && s.e.Events.empty() && s.f.Events.empty());
	// The refusals change nothing for the others.
	s.Fresh();
	s.a.EventAnswer = false;
	Scene::Selected({&s.a, &s.b});
	Game::DeploySelected();
	Check("deploy: a refusal, the next asked", Asked(s.a.Events, EventType::Deploy) && Asked(s.b.Events, EventType::Deploy));

	// Deployers deployed and not, mixed: the deployed ones stay.
	s.Fresh();
	s.u1.Deployed = true;
	s.i1.SequenceAnim = Sequence::Deployed;
	Scene::Selected({&s.u1, &s.i2, &s.u2, &s.i1});
	Game::DeploySelected();
	Check("deploy, mixed: the deployed vehicle stays", s.u1.Events.empty());
	Check("deploy, mixed: the deployed soldier stays", s.i1.Events.empty());
	Check("deploy, mixed: the others deploy", Asked(s.u2.Events, EventType::Deploy) && Asked(s.i2.Events, EventType::Deploy));
	// A deploying vehicle counts as deployed, against a soldier that is not.
	s.Fresh();
	s.u1.Deploying = true;
	Scene::Selected({&s.u1, &s.i2});
	Game::DeploySelected();
	Check("deploy, deploying and not: the deploying one stays", s.u1.Events.empty() && Asked(s.i2.Events, EventType::Deploy));
	// All deployed: all asked (to undeploy).
	s.Fresh();
	s.u1.Deployed = true;
	s.i1.SequenceAnim = Sequence::Deploy;
	Scene::Selected({&s.u1, &s.i1});
	Game::DeploySelected();
	Check("deploy, all deployed: all asked", Asked(s.u1.Events, EventType::Deploy) && Asked(s.i1.Events, EventType::Deploy));
	// A deployed vehicle of a type that is no simple deployer does not
	// count: no mixture, both asked.
	s.Fresh();
	s.u3.Deployed = true;
	Scene::Selected({&s.u3, &s.u2});
	Game::DeploySelected();
	Check("deploy, not a simple deployer: no mixture", Asked(s.u3.Events, EventType::Deploy) && Asked(s.u2.Events, EventType::Deploy));
	// A soldier of a type that is no deployer neither.
	s.Fresh();
	s.deployerSoldier.Deployer = false;
	s.i1.SequenceAnim = Sequence::Deployed;
	Scene::Selected({&s.i1, &s.u2});
	Game::DeploySelected();
	Check("deploy, not a deployer: no mixture", Asked(s.i1.Events, EventType::Deploy) && Asked(s.u2.Events, EventType::Deploy));
	s.deployerSoldier.Deployer = true;
	s.Fresh();

	// LIBRARY Delta6 LowDeployPriority=, RA2MD.INI [Phobos]
	// PriorityDeployFiltering= (Phobos 0.5): the low ones left out beside one
	// of normal priority that deploys.
	std::strcpy(s.deployerSoldier.ID, "D6LDSOLD");
	CCINIClass ini;
	ini.WriteString("D6LDSOLD", "LowDeployPriority", "yes");
	auto read = [&](Library::Id id) {
		Library::Clear();
		Library::Select(id);
		Library::Read_General(&ini);
		Library::Read_Techno_Type(&s.deployerSoldier, &ini);
	};
	read(Library::Id::Delta5);
	Scene::Selected({&s.i2, &s.u2});
	Game::DeploySelected();
	Check("delta5 low priority: both deploy", Asked(s.i2.Events, EventType::Deploy) && Asked(s.u2.Events, EventType::Deploy));
	read(Library::Id::Delta6);
	s.Fresh();
	Scene::Selected({&s.i2, &s.u2});
	Game::DeploySelected();
	Check("delta6 low priority: beside a normal one, left out", s.i2.Events.empty() && Asked(s.u2.Events, EventType::Deploy));
	s.Fresh();
	Scene::Selected({&s.i1, &s.i2});
	Game::DeploySelected();
	Check("delta6 low priority: only low ones, all deploy", Asked(s.i1.Events, EventType::Deploy)
		&& Asked(s.i2.Events, EventType::Deploy));
	s.Fresh();
	s.u2.Berzerk = true;
	Scene::Selected({&s.i2, &s.u2});
	Game::DeploySelected();
	Check("delta6 low priority: the normal one berserk, the low one deploys", Asked(s.i2.Events, EventType::Deploy)
		&& s.u2.Events.empty());
	s.u2.Berzerk = false;
	CCINIClass::INI_RA2MD.WriteString("Phobos", "PriorityDeployFiltering", "no");
	read(Library::Id::Delta6);
	s.Fresh();
	Scene::Selected({&s.i2, &s.u2});
	Game::DeploySelected();
	Check("delta6 low priority: PriorityDeployFiltering=no: both deploy", Asked(s.i2.Events, EventType::Deploy)
		&& Asked(s.u2.Events, EventType::Deploy));
	CCINIClass::INI_RA2MD.WriteString("Phobos", "PriorityDeployFiltering", "yes");
	Library::Clear();
	s.deployerSoldier.ID[0] = '\0';
	s.Fresh();
}

// Library Delta 6 (Phobos 0.5) [AudioVisual] DeploySound=: the deploy
// order's sound (gamemd never reads the key; the sound itself is not heard
// here).
void TestDeploySound()
{
	// A named sound needs the audio system started (as beta4_test).
	int const started = AudioController::SystemStarted;
	AudioController::SystemStarted = 1;
	AudioEventClassTag::List.InitHead();
	VocClass::TrackedList.InitHead();
	new VocClass("W17UDEPLOY"); // kept
	int const index = VocClass::FindIndex("W17UDEPLOY");
	CCINIClass ini;
	ini.WriteString("AudioVisual", "DeploySound", "W17UDEPLOY");
	Library::Clear();
	Library::Select(Library::Id::Delta5);
	Library::Read_General(&ini);
	Check("delta5 DeploySound=: the rules' unread field", Library::Delta6::Deploy_Sound(-1) == -1);
	Library::Clear();
	Library::Select(Library::Id::Delta6);
	Check("delta6 not given: the rules' field", Library::Delta6::Deploy_Sound(-1) == -1);
	Library::Read_General(&ini);
	Check("delta6 DeploySound=: that sound", index != -1 && Library::Delta6::Deploy_Sound(-1) == index);
	Library::Clear();
	AudioController::SystemStarted = started;
}

void TestGuard()
{
	Scene & s = *scene;
	s.Fresh();
	PlanningNodeClass::PlanningModeActive = true;
	Scene::Selected({&s.a});
	Game::GuardSelected();
	Check("guard, planning: told", Lines::Only("MISSING:'MSG:PlanningModeNoGuardArea'") && Planning::WarningShown);
	Check("guard, planning: nobody asked", s.a.Missions.empty());

	s.Fresh();
	Game::GuardSelected();
	Check("guard: nothing selected, nothing", Lines::Count() == 0);

	// Controllable and active and no building; or else a vehicle with a
	// slave manager or of a harvester type.
	s.Fresh();
	s.b.Active = false;
	s.u1.Controllable = false;
	s.u1.SlaveManager = reinterpret_cast<SlaveManagerClass *>(&s.thing); // only tested for null
	s.u2.Controllable = false;
	s.u3.Controllable = false;
	Scene::Selected({&s.a, &s.thing, &s.b, &s.building, &s.u1, &s.u2, &s.u3});
	Game::GuardSelected();
	Check("guard: asked to guard its cell", s.a.Missions.size() == 1 && s.a.Missions[0].What == Mission::Area_Guard
		&& s.a.Missions[0].Target == &world->At(5, 5) && s.a.Missions[0].TargetCell == nullptr
		&& s.a.Missions[0].NearestCell == nullptr);
	Check("guard: not active, not asked", s.b.Missions.empty());
	Check("guard: a building, not asked", s.building.Missions.empty());
	Check("guard: a vehicle with slaves", s.u1.Missions.size() == 1 && s.u1.Missions[0].Target == &world->At(6, 5));
	Check("guard: a plain vehicle out of control, not asked", s.u2.Missions.empty());
	Check("guard: a harvester", s.u3.Missions.size() == 1 && s.u3.Missions[0].What == Mission::Area_Guard
		&& s.u3.Missions[0].Target == &world->At(7, 5));
	Check("guard: no events", s.a.Events.empty());

	// The first refusal ends it.
	s.Fresh();
	s.a.MissionAnswer = false;
	s.u3.Controllable = false;
	Scene::Selected({&s.a, &s.u3});
	Game::GuardSelected();
	Check("guard: refused, the rest not asked", s.a.Missions.size() == 1 && s.u3.Missions.empty());
	s.Fresh();
}

void TestStopScatter()
{
	Scene & s = *scene;
	s.Fresh();
	Game::StopSelected();
	Game::ScatterSelected();
	Check("stop/scatter: nothing selected", s.a.Events.empty());

	s.b.Controllable = false;
	s.c.Controllable = false;
	s.c.Active = false;
	Scene::Selected({&s.a, &s.thing, &s.b, &s.c});
	Game::StopSelected();
	Check("stop: the controllable one", Asked(s.a.Events, EventType::Idle));
	Check("stop: the active one", Asked(s.b.Events, EventType::Idle));
	Check("stop: neither, not asked", s.c.Events.empty());
	s.a.Events.clear();
	s.b.Events.clear();
	Game::ScatterSelected();
	Check("scatter: the controllable one", Asked(s.a.Events, EventType::Scatter));
	Check("scatter: only active, not asked", s.b.Events.empty() && s.c.Events.empty());

	// The first refusal ends each.
	s.Fresh();
	s.a.EventAnswer = false;
	Scene::Selected({&s.a, &s.d});
	Game::StopSelected();
	Check("stop: refused, the rest not asked", Asked(s.a.Events, EventType::Idle) && s.d.Events.empty());
	s.a.Events.clear();
	Game::ScatterSelected();
	Check("scatter: refused, the rest not asked", Asked(s.a.Events, EventType::Scatter) && s.d.Events.empty());
	s.Fresh();
}

void TestCheer()
{
	Scene & s = *scene;
	s.Fresh();
	world->Rules.MaximumCheerRate = 50;
	TechnoClass::CheerFrame = 40;
	Unsorted::CurrentFrame = 90;
	Game::Cheer();
	Check("cheer: 50 frames, not more: nothing", EventClass::OutList.Count == 0 && TechnoClass::CheerFrame == 40);
	Unsorted::CurrentFrame = 91;
	Game::Cheer();
	Check("cheer: queued", EventClass::OutList.Count == 1 && Out(0).Type == EventType::AllCheer && Out(0).HouseIndex == 2
		&& Out(0).Frame == 91u);
	Check("cheer: the frame noted", TechnoClass::CheerFrame == 91);

	ClearOut();
	SessionClass::Instance.MultiplayerObserver = 1;
	TechnoClass::CheerFrame = 0;
	Unsorted::CurrentFrame = 1000;
	Game::Cheer();
	Check("cheer, observer: nothing", EventClass::OutList.Count == 0 && TechnoClass::CheerFrame == 0);
	SessionClass::Instance.MultiplayerObserver = 0;

	EventClass::OutList.Count = 128;
	Game::Cheer();
	Check("cheer, queue full: the frame noted all the same", EventClass::OutList.Count == 128 && TechnoClass::CheerFrame == 1000);
	ClearOut();
	TechnoClass::CheerFrame = 0;
	Unsorted::CurrentFrame = 100;
	world->Rules.MaximumCheerRate = 1;
}

void TestTeams()
{
	Scene & s = *scene;
	s.Fresh();
	// Team 1: a, b, c (in limbo), e (the enemy's), f (the ally's, in the
	// player's control).
	for (Pick * pick : {&s.a, &s.b, &s.c, &s.e, &s.f}) {
		pick->Group = 0;
	}
	s.c.InLimbo = true;
	CheckIs("team size, campaign: a, b, f", Game::TeamSize(1), 3);
	CheckIs("team size: an empty team", Game::TeamSize(3), 0);
	SessionClass::Instance.GameMode = 3;
	CheckIs("team size, LAN: a, b", Game::TeamSize(1), 2);
	SessionClass::Instance.GameMode = 0;

	Check("team selected: none selected", !Game::IsTeamSelected(1));
	s.a.IsSelected = true;
	s.b.IsSelected = true;
	Check("team selected: f not", !Game::IsTeamSelected(1));
	s.f.IsSelected = true;
	Check("team selected: all on the map", Game::IsTeamSelected(1));
	s.f.IsSelected = false;
	SessionClass::Instance.GameMode = 3;
	Check("team selected, LAN: f not the player's", Game::IsTeamSelected(1));
	SessionClass::Instance.GameMode = 0;
	Check("team selected: an empty team", Game::IsTeamSelected(3));

	// Team 2 made of a and b: d, c (in limbo) and nobody else leave it.
	for (Pick * pick : {&s.a, &s.b, &s.c, &s.e, &s.f}) {
		pick->Group = -1;
	}
	s.d.Group = 1;
	s.c.Group = 1;
	s.e.Group = 1;
	Game::CreateTeam(2);
	Check("create team: the selected join", s.a.Group == 1 && s.b.Group == 1);
	Check("create team: the old members leave, in limbo too", s.d.Group == -1 && s.c.Group == -1);
	Check("create team: the enemy's stays", s.e.Group == 1);
	Check("create team: others untouched", s.f.Group == -1 && s.building.Group == -1);

	s.c.Group = 1;
	s.f.Group = 1;
	SessionClass::Instance.GameMode = 3;
	Game::ClearTeam(2);
	Check("clear team, LAN: the player's leave", s.a.Group == -1 && s.b.Group == -1 && s.c.Group == -1);
	Check("clear team, LAN: the ally's and the enemy's stay", s.f.Group == 1 && s.e.Group == 1);
	SessionClass::Instance.GameMode = 0;
	Game::ClearTeam(2);
	Check("clear team, campaign: the ally's leaves too", s.f.Group == -1 && s.e.Group == 1);
	s.Fresh();
}

// Team 1 of the selection tests: a and b at (1280, 1280) and (1792, 1280),
// whose middle (1536, 1280) puts the view at (30, 165); c in limbo, e the
// enemy's.
void TeamOne()
{
	Scene & s = *scene;
	for (Pick * pick : {&s.a, &s.b, &s.c, &s.e}) {
		pick->Group = 0;
	}
	s.c.InLimbo = true;
}

bool ViewAt(int x, int y)
{
	return world->Tactical.TacticalCoord1.X == x && world->Tactical.TacticalCoord1.Y == y;
}

void TestSelectTeam()
{
	Scene & s = *scene;
	s.Fresh();
	TeamOne();
	s.f.Group = 0; // the ally's too
	world->Rules.RadarCombatFlashTime = 33;
	Unsorted::CurrentFrame = 100;
	TechnoClass::Timer_B0EA80 = CDTimerClass{};
	TechnoClass::TeamSelectNumber = 1;
	TechnoClass::TeamSelectTime = Platform_TimeGetTime() - 5000;
	Game::LastSelectionCommand = 5;
	DisplayClass::Instance.SellMode = true;
	Scene::Selected({&s.d});
	unsigned const before = Platform_TimeGetTime();
	Game::SelectTeam(1);
	unsigned const after = Platform_TimeGetTime();
	Check("select team: the modes off", !DisplayClass::Instance.SellMode);
	Check("select team: the time and number noted", TechnoClass::TeamSelectNumber == 1
		&& TechnoClass::TeamSelectTime - before <= after - before);
	Check("select team: the selection dropped", s.d.Deselects == 1 && !s.d.IsSelected && Game::LastSelectionCommand == 0);
	Check("select team: the members selected", s.a.Selects == 1 && s.b.Selects == 1 && s.f.Selects == 1);
	Check("select team: not in limbo, not the enemy's", s.c.Selects == 0 && s.e.Selects == 0);
	Check("select team: the feedback for the first only", s.a.FeedbackAtSelect && !s.b.FeedbackAtSelect
		&& !s.f.FeedbackAtSelect && TechnoClass::MoveFeedback);
	Check("select team: the flash timer started", s.a.RadarFlashTimer.StartTime == 100 && s.a.RadarFlashTimer.TimeLeft == 33
		&& s.f.RadarFlashTimer.TimeLeft == 33);
	Check("select team: the timer at 0xB0EA80", TechnoClass::Timer_B0EA80.StartTime == 100
		&& TechnoClass::Timer_B0EA80.TimeLeft == 0x19);
	CheckIs("select team: three selected", ObjectClass::CurrentObjects.Count, 3);

	// The same number again at once, the selection exactly the team (the
	// ally's not in it now, LAN): the view centred, nothing reselected.
	s.Fresh();
	TeamOne();
	SessionClass::Instance.GameMode = 3;
	s.f.Group = 0;
	Scene::Selected({&s.a, &s.b});
	Unsorted::ArmageddonMode = true;
	world->Tactical.TacticalCoord1 = Point2D{-1, -1};
	unsigned const recent = Platform_TimeGetTime() - 100;
	TechnoClass::TeamSelectTime = recent;
	TechnoClass::TeamSelectNumber = 1;
	unsigned char const redraws = MapClass::Instance.Redraws;
	Game::SelectTeam(1);
	Check("again: no one deselected or selected", s.a.Deselects == 0 && s.b.Deselects == 0 && s.a.Selects == 0
		&& s.b.Selects == 0 && s.f.Selects == 0);
	Check("again: the view centred", ViewAt(30, 165));
	Check("again: the sidebar redrawn", MapClass::Instance.Redraws == static_cast<unsigned char>(redraws + 1));
	Check("again: the time kept", TechnoClass::TeamSelectTime == recent);

	// Again, with one more selected: not exact, selected anew.
	s.Fresh();
	TeamOne();
	Scene::Selected({&s.a, &s.b, &s.d});
	TechnoClass::TeamSelectTime = Platform_TimeGetTime() - 100;
	TechnoClass::TeamSelectNumber = 1;
	Game::SelectTeam(1);
	Check("again, one more: all dropped", s.a.Deselects == 1 && s.b.Deselects == 1 && s.d.Deselects == 1);
	Check("again, one more: the team selected", s.a.Selects == 1 && s.b.Selects == 1 && !s.d.IsSelected);
	// Again, one member not selected: not exact.
	s.Fresh();
	TeamOne();
	Scene::Selected({&s.a});
	TechnoClass::TeamSelectTime = Platform_TimeGetTime() - 100;
	TechnoClass::TeamSelectNumber = 1;
	Game::SelectTeam(1);
	Check("again, one missing: selected anew", s.a.Deselects == 1 && s.a.Selects == 1 && s.b.Selects == 1);
	// Another number at once: selected anew.
	s.Fresh();
	TeamOne();
	s.d.Group = 1;
	Scene::Selected({&s.a, &s.b});
	TechnoClass::TeamSelectTime = Platform_TimeGetTime() - 100;
	TechnoClass::TeamSelectNumber = 1;
	Game::SelectTeam(2);
	Check("another number: team 2", s.a.Deselects == 1 && s.b.Deselects == 1 && s.d.Selects == 1 && s.a.Selects == 0
		&& TechnoClass::TeamSelectNumber == 2);
	Unsorted::ArmageddonMode = false;
	s.Fresh();
}

void TestCenterAndAdd()
{
	Scene & s = *scene;
	Unsorted::ArmageddonMode = true;

	// A foot of the team first: the selection kept.
	s.Fresh();
	TeamOne();
	Scene::Selected({&s.a, &s.d});
	world->Tactical.TacticalCoord1 = Point2D{-1, -1};
	MapClass::Instance.RedrawBitfield = 0;
	unsigned char redraws = MapClass::Instance.Redraws;
	Game::LastSelectionCommand = 5;
	Game::CenterOnTeam(1);
	Check("centre: kept", s.a.Deselects == 0 && s.d.Deselects == 0 && Game::LastSelectionCommand == 5);
	Check("centre: b selected with the feedback, no more", s.b.Selects == 1 && s.b.FeedbackAtSelect && s.a.Selects == 0
		&& s.c.Selects == 0 && s.e.Selects == 0);
	// The selection a, d, b (three): CenterMap leaves out the one farthest
	// from the middle (1024, 853), d at (0, 0): (1280 + 1792) / 2 and 1280,
	// (1536, 1280), the view at (30, 165).
	Check("centre: the view on the selection", ViewAt(30, 165));
	Check("centre: the sidebar redrawn", MapClass::Instance.Redraws == static_cast<unsigned char>(redraws + 1)
		&& MapClass::Instance.RedrawBitfield == 1);
	Check("centre: the feedback on", TechnoClass::MoveFeedback);

	// Another first: dropped.
	s.Fresh();
	TeamOne();
	Scene::Selected({&s.d, &s.a});
	Game::LastSelectionCommand = 5;
	Game::CenterOnTeam(1);
	Check("centre, another first: dropped", s.d.Deselects == 1 && s.a.Deselects == 1 && Game::LastSelectionCommand == 0);
	Check("centre, another first: the team selected", s.a.Selects == 1 && s.b.Selects == 1 && s.a.FeedbackAtSelect
		&& !s.b.FeedbackAtSelect);
	// A building of the team first (no foot): dropped.
	s.Fresh();
	TeamOne();
	s.building.Group = 0;
	Scene::Selected({&s.building});
	Game::CenterOnTeam(1);
	Check("centre, a building first: dropped", s.building.Deselects == 1);
	Check("centre, a building first: it is selected again", s.building.Selects == 1 && s.a.Selects == 1);
	// Nothing selected: nothing dropped.
	s.Fresh();
	TeamOne();
	Game::LastSelectionCommand = 5;
	world->Tactical.TacticalCoord1 = Point2D{-1, -1};
	Game::CenterOnTeam(1);
	Check("centre, nothing selected: nothing dropped", Game::LastSelectionCommand == 5);
	Check("centre, nothing selected: a and b, the view on them", s.a.Selects == 1 && s.b.Selects == 1 && ViewAt(30, 165));
	// The modes off.
	s.Fresh();
	TeamOne();
	DisplayClass::Instance.RepairMode = true;
	Game::CenterOnTeam(1);
	Check("centre: the modes off", !DisplayClass::Instance.RepairMode);

	// Added: the selection kept, the feedback on for the first.
	s.Fresh();
	TeamOne();
	Scene::Selected({&s.d});
	TechnoClass::MoveFeedback = false;
	DisplayClass::Instance.SellMode = true;
	redraws = MapClass::Instance.Redraws;
	world->Tactical.TacticalCoord1 = Point2D{-1, -1};
	Game::AddTeam(1);
	Check("add: the modes off", !DisplayClass::Instance.SellMode);
	Check("add: kept", s.d.Deselects == 0 && s.d.IsSelected);
	Check("add: the team selected", s.a.Selects == 1 && s.b.Selects == 1 && s.c.Selects == 0 && s.e.Selects == 0);
	Check("add: the feedback for the first only", s.a.FeedbackAtSelect && !s.b.FeedbackAtSelect && TechnoClass::MoveFeedback);
	Check("add: the view not moved, nothing redrawn", ViewAt(-1, -1) && MapClass::Instance.Redraws == redraws);
	// The selected ones are not selected again.
	s.Fresh();
	TeamOne();
	Scene::Selected({&s.a});
	Game::AddTeam(1);
	Check("add: a selected one not again", s.a.Selects == 0 && s.b.Selects == 1 && s.b.FeedbackAtSelect);

	Unsorted::ArmageddonMode = false;
	s.Fresh();
}

void TestAlly()
{
	Scene & s = *scene;
	s.Fresh();
	RulesClass & rules = world->Rules;
	rules.AlliesAllowed = true;
	rules.AllyChangeAllowed = true;
	world->Scenario.SpecialFlags = 0;

	Game::RequestAlly(3);
	Check("ally: a campaign, nothing", EventClass::OutList.Count == 0);
	SessionClass::Instance.GameMode = 3;
	Game::RequestAlly(3);
	Check("ally: queued", EventClass::OutList.Count == 1 && Out(0).Type == EventType::Ally && Out(0).HouseIndex == 2
		&& Out(0).Ally.HouseID == 3 && Out(0).Frame == 100u);
	ClearOut();
	world->Scenario.SpecialFlags = static_cast<unsigned>(ScenarioFlag::FixedAlliance);
	Game::RequestAlly(3);
	Check("ally: fixed alliances, nothing", EventClass::OutList.Count == 0);
	world->Scenario.SpecialFlags = 0;
	rules.AlliesAllowed = false;
	Game::RequestAlly(3);
	Check("ally: not allowed, nothing", EventClass::OutList.Count == 0);
	rules.AlliesAllowed = true;
	rules.AllyChangeAllowed = false;
	Game::RequestAlly(3);
	Check("ally: no changes allowed, nothing", EventClass::OutList.Count == 0);
	rules.AllyChangeAllowed = true;
	EventClass::OutList.Count = 128;
	Game::RequestAlly(3);
	Check("ally: queue full, nothing", EventClass::OutList.Count == 128 && EventClass::OutList.Tail == 0);
	ClearOut();

	// With the first selected object's owner.
	Game::AllyWithSelectedOwner();
	Check("ally with: nothing selected", EventClass::OutList.Count == 0);
	s.enemy->IsHumanPlayer = true;
	Scene::Selected({&s.e, &s.a});
	Game::AllyWithSelectedOwner();
	Check("ally with: the owner's index", EventClass::OutList.Count == 1 && Out(0).Type == EventType::Ally
		&& Out(0).Ally.HouseID == 3);
	ClearOut();
	s.player->Defeated = true;
	Game::AllyWithSelectedOwner();
	Check("ally with: the player defeated, nothing", EventClass::OutList.Count == 0);
	s.player->Defeated = false;
	s.enemy->IsHumanPlayer = false;
	Game::AllyWithSelectedOwner();
	Check("ally with: a computer's, nothing", EventClass::OutList.Count == 0);
	s.enemy->IsHumanPlayer = true;
	SessionClass::Instance.GameMode = 0;
	Game::AllyWithSelectedOwner();
	Check("ally with: a campaign, nothing", EventClass::OutList.Count == 0);
	SessionClass::Instance.GameMode = 3;
	ObjectClass::CurrentObjects.Clear();
	Scene::Selected({&s.a, &s.e});
	Game::AllyWithSelectedOwner();
	Check("ally with: the player's own first, nothing", EventClass::OutList.Count == 0);
	ObjectClass::CurrentObjects.Clear();
	Scene::Selected({nullptr, &s.e});
	Game::AllyWithSelectedOwner();
	Check("ally with: no first object, nothing", EventClass::OutList.Count == 0);
	rules.AlliesAllowed = false;
	s.Fresh();
}

void TestBeaconAndAttackMove()
{
	Scene & s = *scene;
	s.Fresh();
	DisplayClass & display = DisplayClass::Instance;
	// The beacon mode on, and the repair mode (which the toggle reads).
	display.PlaceBeaconMode = true;
	display.RepairMode = true;
	SessionClass::Instance.MultiplayerObserver = 1;
	Game::CancelBeaconMode();
	Check("beacon, observer: untouched", display.PlaceBeaconMode && display.RepairMode);
	SessionClass::Instance.MultiplayerObserver = 0;
	Game::CancelBeaconMode();
	Check("beacon: off", !display.PlaceBeaconMode && !display.RepairMode);

	s.Fresh();
	Game::BeginAttackMove();
	Check("attack move, nothing selected: told", Lines::Only("MISSING:'MSG:NothingSelected'"));
	Check("attack move, nothing selected: the flag set", Game::SelectionCommandFlag);
	s.Fresh();
	s.b.AttacksMoving = false;
	Scene::Selected({&s.a, &s.b});
	Game::BeginAttackMove();
	Check("attack move, one cannot: told", Lines::Only("MISSING:'MSG:AttackMoveUnsupported'"));
	Check("attack move, one cannot: no flag", !Game::SelectionCommandFlag);
	s.Fresh();
	Scene::Selected({&s.thing, &s.a});
	Game::BeginAttackMove();
	Check("attack move: the flag set, nothing told", Game::SelectionCommandFlag && Lines::Count() == 0);
	s.Fresh();
}

void TestJump()
{
	Scene & s = *scene;
	s.Fresh();
	Unsorted::ArmageddonMode = true;
	for (CellStruct & cell : RadarEventClass::LastEventCells) {
		cell = CellStruct{0, 0};
	}
	RadarEventClass::LastEventCells[1] = CellStruct{7, 3};
	RadarEventClass::LastEventCells[2] = CellStruct{5, 6};
	RadarEventClass::LastEventIndex = 2;
	RadarEventClass::LastEventCursor = 0;
	world->At(5, 6).Level = 2;
	world->Tactical.TacticalCoord1 = Point2D{-1, -1};

	// Long after the last jump: the newest event, (5, 6) at level 2: the
	// cell's centre (1408, 1664) less 256 each: (1152, 1408), the view at
	// (-30, 150) (without the lowering (-30, 180)).
	TechnoClass::EventJumpTime = Platform_TimeGetTime() - 10000;
	unsigned before = Platform_TimeGetTime();
	Game::JumpToLastEvent();
	unsigned after = Platform_TimeGetTime();
	Check("jump: the newest event", ViewAt(-30, 150) && RadarEventClass::LastEventCursor == 2);
	Check("jump: the time noted", TechnoClass::EventJumpTime - before <= after - before);
	// At once again: the one before, (7, 3) at level 0: (1920, 896), the
	// view at (120, 165).
	Game::JumpToLastEvent();
	Check("jump again: the one before", ViewAt(120, 165) && RadarEventClass::LastEventCursor == 1);
	// And again: none before that (the cell (0, 0)), back to the newest.
	Game::JumpToLastEvent();
	Check("jump again: back to the newest", ViewAt(-30, 150) && RadarEventClass::LastEventCursor == 2);

	// No event: the cell (0, 0), nothing moved; the time noted all the
	// same.
	RadarEventClass::LastEventIndex = -1;
	world->Tactical.TacticalCoord1 = Point2D{-1, -1};
	TechnoClass::EventJumpTime = Platform_TimeGetTime() - 10000;
	before = Platform_TimeGetTime();
	Game::JumpToLastEvent();
	after = Platform_TimeGetTime();
	Check("jump, no event: the view stays", ViewAt(-1, -1));
	Check("jump, no event: the time noted", TechnoClass::EventJumpTime - before <= after - before);

	// While a building is placed: the placement cursor goes to the cell
	// (0, 0), which DisplayClass::SetCursorPos takes as the mouse's cell:
	// the mouse outside the view, the cell TacticalClass::CoordsToCell
	// gives for its place.
	RadarEventClass::LastEventIndex = 2;
	DisplayClass & display = DisplayClass::Instance;
	BuildingTypeClass placing;
	display.CurrentBuildingType = &placing;
	display.CurrentFoundation_Data = nullptr;
	display.CurrentFoundation_CenterCell = CellStruct{99, 99};
	WWMouseClass::Instance->XY1 = Point2D{-5, -5};
	TechnoClass::EventJumpTime = Platform_TimeGetTime() - 10000;
	Game::JumpToLastEvent();
	Check("jump, placing: the view moved", ViewAt(-30, 150));
	// The view as SetCursorPos found it (moved first).
	Point2D const mouse{-5, -5};
	CellStruct expected{};
	world->Tactical.CoordsToCell(&expected, &mouse);
	Check("jump, placing: a cell other than (99, 99) expected", expected.X != 99 || expected.Y != 99);
	Check("jump, placing: the cursor at the mouse's cell", display.CurrentFoundation_CenterCell.X == expected.X
		&& display.CurrentFoundation_CenterCell.Y == expected.Y);
	display.CurrentBuildingType = nullptr;
	display.CurrentFoundation_CenterCell = CellStruct{99, 99};
	TechnoClass::EventJumpTime = Platform_TimeGetTime() - 10000;
	Game::JumpToLastEvent();
	Check("jump, not placing: the cursor untouched", display.CurrentFoundation_CenterCell.X == 99);

	world->At(5, 6).Level = 0;
	RadarEventClass::LastEventIndex = -1;
	Unsorted::ArmageddonMode = false;
	s.Fresh();
}

} // namespace

int main()
{
	static World theWorld;
	world = &theWorld;
	static Lines lines;
	(void)lines;
	static Scene theScene(theWorld);
	scene = &theScene;

	VocClass::VoicesEnabled = false;
	static TestMouse mouse;
	WWMouseClass::Instance = &mouse;
	DisplayClass::MouseShape = nullptr;
	DisplayClass::CursorShown = true; // the cursor calls change nothing

	TestClickedEvent();
	TestDeleteCommandSelection();
	TestDeploy();
	TestDeploySound();
	TestGuard();
	TestStopScatter();
	TestCheer();
	TestTeams();
	TestSelectTeam();
	TestCenterAndAdd();
	TestAlly();
	TestBeaconAndAttackMove();
	TestJump();

	ObjectClass::CurrentObjects.Clear();
	WWMouseClass::Instance = nullptr;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w17u_uicommands: all passed\n");
	return 0;
}
