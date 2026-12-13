// What a spy does to a building it walks into (wave 18, lower range):
// BuildingClass::Infiltrate.
//
// Expected values by hand from the disassembly, on the wave 10a world (a
// skirmish: the current player is the one house). Speech is seen as the
// announcement waiting in the announcer's queues (a stream without a
// device: nothing plays); radar events of kind 9 are never suppressed, so
// one is made whenever either house is the current player.
// VERIFIES 0x4571E0
#include "w10a_world.h"
#include "w12a_typerules.h"

#include "audio/audiostream.h"
#include "audio/voxclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "housetype/housetypeclass.h"
#include "ini/cciniclass.h"
#include "library/alpha8.h"
#include "library/library.h"
#include "radar/radareventclass.h"
#include "session/sessionclass.h"
#include "super/superclass.h"
#include "ui/cctooltip.h"

#include <cstring>
#include <string>
#include <vector>

using namespace W10a;

namespace {

char const * const Names[9] = {"EVA_RadarSabotaged", "EVA_BuildingInfRadarSabotaged", "EVA_PowerSabotaged",
	"EVA_BuildingInfiltrated", "EVA_EnemyBasePoweredDown", "EVA_CashStolen", "EVA_BuildingInfCashStolen",
	"EVA_TechnologyStolen", "EVA_NewTechnologyAcquired"};

// The announcer with a stream and no device, and the nine announcements.
struct Announcer
{
	Announcer()
	{
		VoxClass::QueuedInterrupts.InitHead();
		VoxClass::Criticals.InitHead();
		for (AudioListNode & queue : VoxClass::PriorityQueues) {
			queue.InitHead();
		}
		VoxClass::Reserved = nullptr;
		VoxClass::Current = nullptr;
		VoxClass::DisableCount = 0;
		Ready = VoxClass::QueuesReady;
		VoxClass::QueuesReady = 1;
		VoxClass::Stream = &Stream;
		// Queued announcements (one queue), so that two in a row both wait.
		for (char const * name : Names) {
			VoxClass * const vox = new VoxClass(name);
			vox->Type = VoxType::Queue;
			vox->Priority = static_cast<VoxPriority>(0);
			Voices.push_back(vox);
		}
	}
	~Announcer()
	{
		Quiet();
		for (auto it = Voices.rbegin(); it != Voices.rend(); ++it) {
			delete *it;
		}
		VoxClass::Stream = nullptr;
		VoxClass::QueuesReady = Ready;
	}
	void Quiet()
	{
		VoxClass::ClearQueues();
		VoxClass::Current = nullptr;
	}
	// The announcements waiting, by name, in the order of Names; then quiet.
	std::string Heard()
	{
		std::string heard;
		for (std::size_t i = 0; i < Voices.size(); ++i) {
			if (Voices[i]->State == VoxClass::Waiting || Voices[i] == VoxClass::Current) {
				heard += Names[i];
				heard += ' ';
			}
		}
		Quiet();
		return heard;
	}
	AudioStream Stream;
	std::vector<VoxClass *> Voices;
	int Ready = 0;
};

// A building that notes slot 73 (Mark).
struct Spied : FakeBuilding
{
	bool Mark(MarkType mark) override
	{
		Marks.push_back(static_cast<int>(mark));
		return true;
	}
	std::vector<int> Marks;
};

struct Fixture
{
	Fixture()
	{
		country.IncomeMult = 1.0f;
		owner.Type = &country;
		spy.Type = &country;
		owner.ArrayIndex = 0;
		spy.ArrayIndex = 1;
		building.Type = &type;
		building.Owner = &owner;
		building.Location = CoordStruct{5 * 256 + 128, 6 * 256 + 128, 0}; // cell (5, 6)
		oldMode = SessionClass::Instance.GameMode;
		SessionClass::Instance.GameMode = 1;
		oldPlayer = HouseClass::CurrentPlayer;
		events0 = RadarEventClass::Array.Count;
		third.Type = &country;
		third.ArrayIndex = 2;
		// MapClass::Reshroud marks the house through the house array.
		oldItems = HouseClass::ArrayItems;
		oldCount = HouseClass::ArrayCount;
		HouseClass::ArrayItems = houses;
		HouseClass::ArrayCount = 3;
	}
	~Fixture()
	{
		Drop();
		building.Owner = nullptr;
		building.Type = nullptr;
		HouseClass::CurrentPlayer = oldPlayer;
		SessionClass::Instance.GameMode = oldMode;
		HouseClass::ArrayItems = oldItems;
		HouseClass::ArrayCount = oldCount;
	}
	// The radar events made since the start, dropped; how many there were
	// and whether each is of kind 9 at (5, 6).
	int Drop()
	{
		int made = 0;
		while (RadarEventClass::Array.Count > events0) {
			RadarEventClass * const event = RadarEventClass::Array.Items[RadarEventClass::Array.Count - 1];
			if (event->Type == 9 && event->MapCoords.X == 5 && event->MapCoords.Y == 6) {
				++made;
			} else {
				made += 100;
			}
			delete event;
			if (RadarEventClass::Array.Count > events0) {
				--RadarEventClass::Array.Count;
			}
		}
		return made;
	}
	HouseTypeClass country;
	HouseClass owner;
	HouseClass spy;
	HouseClass third;
	BuildingTypeClass type;
	Spied building;
	int oldMode = 0;
	HouseClass * oldPlayer = nullptr;
	int events0 = 0;
	HouseClass * houses[3] = {&owner, &spy, &third};
	HouseClass ** oldItems = nullptr;
	int oldCount = 0;
};

void TestSameHouse(Announcer & eva)
{
	Fixture fx;
	HouseClass::CurrentPlayer = &fx.owner;
	fx.type.Radar = true;
	fx.owner.SpySatActive = true;
	fx.building.Infiltrate(&fx.owner);
	Check("same house: nothing at all", fx.building.Marks.empty() && fx.Drop() == 0 && eva.Heard().empty());
}

void TestRadar(Announcer & eva)
{
	Fixture fx;
	fx.type.Radar = true;
	// The owner's spy satellite up: the shroud stays (ReshroudMap does
	// nothing) and no voice.
	fx.owner.SpySatActive = true;
	HouseClass::CurrentPlayer = &fx.owner;
	fx.building.Infiltrate(&fx.spy);
	Check("radar, satellite up: the event, no voice, the mark", fx.Drop() == 1 && eva.Heard().empty()
		&& fx.building.Marks == std::vector<int>{2});
	// Without it: the shroud reset; the owner hears it.
	fx.owner.SpySatActive = false;
	fx.building.Infiltrate(&fx.spy);
	Check("radar: the owner hears", fx.Drop() == 1 && eva.Heard() == "EVA_RadarSabotaged ");
	// The spy's house hears its own.
	HouseClass::CurrentPlayer = &fx.spy;
	fx.building.Infiltrate(&fx.spy);
	Check("radar: the spy hears", fx.Drop() == 1 && eva.Heard() == "EVA_BuildingInfRadarSabotaged ");
	// Neither: no event, no voice.
	HouseClass::CurrentPlayer = &fx.third;
	fx.building.Infiltrate(&fx.spy);
	Check("radar: neither", fx.Drop() == 0 && eva.Heard().empty() && fx.building.Marks.size() == 4);
}

void TestPower(Announcer & eva, World & world)
{
	Fixture fx;
	fx.type.Power = 100;
	world.Rules.SpyPowerBlackout = 777;
	Unsorted::CurrentFrame = 50;
	HouseClass::CurrentPlayer = &fx.owner;
	fx.building.Infiltrate(&fx.spy);
	Check("power: the blackout", fx.owner.RecheckPower && fx.owner.PowerBlackoutTimer.StartTime == 50
		&& fx.owner.PowerBlackoutTimer.TimeLeft == 777 && !fx.spy.RecheckPower);
	Check("power: the owner hears", fx.Drop() == 1 && eva.Heard() == "EVA_PowerSabotaged ");
	HouseClass::CurrentPlayer = &fx.spy;
	fx.building.Infiltrate(&fx.spy);
	Check("power: the spy hears two", fx.Drop() == 1
		&& eva.Heard() == "EVA_BuildingInfiltrated EVA_EnemyBasePoweredDown ");
	// Power 0 is no power plant (nothing else either: only the mark).
	fx.type.Power = 0;
	fx.owner.RecheckPower = false;
	fx.building.Infiltrate(&fx.spy);
	Check("power 0: nothing", !fx.owner.RecheckPower && fx.Drop() == 1 && eva.Heard().empty()
		&& fx.building.Marks.size() == 3);
	world.Rules.SpyPowerBlackout = 0;
}

void TestTech(Announcer & eva, World & world)
{
	Fixture fx;
	world.Rules.BuildTech.AddItem(nullptr);
	world.Rules.BuildTech.AddItem(&fx.type);
	HouseClass::CurrentPlayer = &fx.owner;
	fx.type.AIBasePlanningSide = 0;
	fx.building.Infiltrate(&fx.spy);
	Check("tech side 0", fx.spy.Side0TechInfiltrated && !fx.spy.Side1TechInfiltrated && !fx.spy.Side2TechInfiltrated
		&& fx.spy.RecheckTechTree && !fx.owner.RecheckTechTree);
	Check("tech: the owner hears", fx.Drop() == 1 && eva.Heard() == "EVA_TechnologyStolen ");
	HouseClass::CurrentPlayer = &fx.spy;
	fx.type.AIBasePlanningSide = 1;
	fx.building.Infiltrate(&fx.spy);
	Check("tech side 1", fx.spy.Side1TechInfiltrated && !fx.spy.Side2TechInfiltrated);
	Check("tech: the spy hears two", fx.Drop() == 1
		&& eva.Heard() == "EVA_BuildingInfiltrated EVA_NewTechnologyAcquired ");
	fx.type.AIBasePlanningSide = 7;
	fx.building.Infiltrate(&fx.spy);
	Check("tech: any other side is 2", fx.spy.Side2TechInfiltrated);
	eva.Quiet();
	// A tech building wins over a superweapon, storage or factory.
	fx.spy.WarFactoryInfiltrated = false;
	fx.type.Factory = AbstractType::UnitType;
	fx.building.Infiltrate(&fx.spy);
	Check("tech first", !fx.spy.WarFactoryInfiltrated);
	fx.Drop();
	eva.Quiet();
	world.Rules.BuildTech.Clear();
}

// Library Alpha 8 (RockPatch 1.10, New_Prerequisite_System.htm):
// IsStolenTech=yes before every other spy effect, told as a tech
// building's theft is; series 7 has the plant's own effect.
void TestStolenTech(Announcer & eva)
{
	Fixture fx;
	std::strcpy(fx.type.ID, "A8DEPT");
	fx.type.Power = 50;
	fx.type.ArrayIndex = 0;
	BuildingTypeClass * types[1] = {&fx.type};
	LentArray<BuildingTypeClass *> lent(BuildingTypeClass::Array, types, 1);
	CCINIClass ini;
	ini.WriteString("A8DEPT", "IsStolenTech", "yes");
	Library::Clear();
	Library::Select(Library::Id::Alpha7);
	Library::Read_Techno_Type(&fx.type, &ini);
	HouseClass::CurrentPlayer = &fx.spy;
	fx.building.Infiltrate(&fx.spy);
	Check("alpha7: the plant's effect", fx.Drop() == 1
		&& eva.Heard() == "EVA_BuildingInfiltrated EVA_EnemyBasePoweredDown "
		&& !Library::Alpha8::Has_Stolen_Tech(&fx.spy, 0));
	Library::Clear();
	Library::Select(Library::Id::Alpha8);
	Library::Read_Techno_Type(&fx.type, &ini);
	fx.spy.RecheckTechTree = false;
	fx.building.Marks.clear();
	fx.building.Infiltrate(&fx.spy);
	Check("alpha8: stolen, the spy hears two", fx.Drop() == 1 && Library::Alpha8::Has_Stolen_Tech(&fx.spy, 0)
		&& !Library::Alpha8::Has_Stolen_Tech(&fx.owner, 0) && fx.spy.RecheckTechTree
		&& eva.Heard() == "EVA_BuildingInfiltrated EVA_NewTechnologyAcquired "
		&& fx.building.Marks.size() == 1 && fx.building.Marks[0] == static_cast<int>(MarkType::Change));
	HouseClass::CurrentPlayer = &fx.owner;
	fx.building.Infiltrate(&fx.spy);
	Check("alpha8: the owner hears the theft", fx.Drop() == 1 && eva.Heard() == "EVA_TechnologyStolen ");
	Library::Clear();
	eva.Quiet();
}

void TestSuper(Announcer & eva)
{
	Fixture fx;
	SuperClass super{};
	super.CustomChargeTime = 300;
	super.IsReady = true;
	super.CameoChargeState = 4;
	super.RechargeTimer = CDTimerClass{1, 0, 2};
	SuperClass * supers[2] = {nullptr, &super};
	fx.owner.Supers.Items = supers;
	fx.owner.Supers.Count = 2;
	fx.owner.Supers.Capacity = 2;
	fx.type.SuperWeapon = 1;
	Unsorted::CurrentFrame = 70;
	// Neither house the player: reset, no event, no voice.
	HouseClass::CurrentPlayer = &fx.third;
	fx.building.Infiltrate(&fx.spy);
	Check("super: reset", !super.IsReady && super.CameoChargeState == -1 && super.RechargeTimer.StartTime == 70
		&& super.RechargeTimer.TimeLeft == 300);
	Check("super: neither hears", fx.Drop() == 0 && eva.Heard().empty());
	HouseClass::CurrentPlayer = &fx.owner;
	fx.building.Infiltrate(&fx.spy);
	Check("super: the owner hears", fx.Drop() == 1 && eva.Heard() == "EVA_BuildingInfiltrated ");
	HouseClass::CurrentPlayer = &fx.spy;
	fx.building.Infiltrate(&fx.spy);
	Check("super: the spy hears", fx.Drop() == 1 && eva.Heard() == "EVA_BuildingInfiltrated ");
	fx.owner.Supers.Items = nullptr;
	fx.owner.Supers.Count = 0;
	fx.owner.Supers.Capacity = 0;
}

void TestStorage(Announcer & eva, World & world)
{
	Fixture fx;
	fx.type.Storage = 100;
	float const oldPercent = world.Rules.SpyMoneyStealPercent;
	world.Rules.SpyMoneyStealPercent = 0.5f;
	fx.owner.Balance = 1000;
	fx.spy.Balance = 10;
	HouseClass::CurrentPlayer = &fx.owner;
	fx.building.Infiltrate(&fx.spy);
	Check("storage: half moved", fx.owner.Balance == 500 && fx.spy.Balance == 510);
	Check("storage: the owner hears", fx.Drop() == 1 && eva.Heard() == "EVA_CashStolen ");
	// A quarter of 1,001 is 250.25: truncated.
	world.Rules.SpyMoneyStealPercent = 0.25f;
	fx.owner.Balance = 1001;
	HouseClass::CurrentPlayer = &fx.spy;
	fx.building.Infiltrate(&fx.spy);
	Check("storage: truncated", fx.owner.Balance == 751 && fx.spy.Balance == 760);
	Check("storage: the spy hears", fx.Drop() == 1 && eva.Heard() == "EVA_BuildingInfCashStolen ");
	world.Rules.SpyMoneyStealPercent = oldPercent;
}

void TestFactories(Announcer & eva)
{
	Fixture fx;
	fx.type.Factory = AbstractType::UnitType;
	CCToolTip::SidebarDirty = false;
	HouseClass::CurrentPlayer = &fx.owner;
	fx.building.Infiltrate(&fx.spy);
	Check("war factory: veteran vehicles, no sidebar", fx.spy.WarFactoryInfiltrated && !fx.spy.BarracksInfiltrated
		&& fx.spy.RecheckTechTree && !CCToolTip::SidebarDirty);
	Check("war factory: the owner hears", fx.Drop() == 1 && eva.Heard() == "EVA_TechnologyStolen ");
	fx.type.Factory = AbstractType::InfantryType;
	HouseClass::CurrentPlayer = &fx.spy;
	fx.building.Infiltrate(&fx.spy);
	Check("barracks: veteran infantry, the sidebar", fx.spy.BarracksInfiltrated && CCToolTip::SidebarDirty);
	Check("barracks: the spy hears two", fx.Drop() == 1
		&& eva.Heard() == "EVA_BuildingInfiltrated EVA_NewTechnologyAcquired ");
	CCToolTip::SidebarDirty = false;
	// Another factory kind: nothing.
	fx.type.Factory = AbstractType::AircraftType;
	fx.spy.RecheckTechTree = false;
	fx.building.Infiltrate(&fx.spy);
	Check("aircraft factory: nothing", !fx.spy.RecheckTechTree && !CCToolTip::SidebarDirty && fx.Drop() == 1
		&& eva.Heard().empty() && fx.building.Marks.size() == 3);
}

} // namespace

int main()
{
	RulesToTheEnd();
	static World world;
	Announcer eva;
	TestSameHouse(eva);
	TestRadar(eva);
	TestPower(eva, world);
	TestTech(eva, world);
	TestStolenTech(eva);
	TestSuper(eva);
	TestStorage(eva, world);
	TestFactories(eva);
	if (failures == 0) {
		std::printf("w18l_infiltrate: all passed\n");
	}
	return failures == 0 ? 0 : 1;
}
