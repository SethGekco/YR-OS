// VERIFIES 0x509140 (HouseClass::Update_FactoriesQueues) and
// VERIFIES 0x50B1D0 (HouseClass::AISupers).
// Expected values worked out by hand from the disassembly.
//
// FactoryClass::StartProduction and Unsuspend are the real ones (pinned in
// w11a_factory_test): a started order is seen by its leaving the queue (the
// test types have no array index, so nothing more happens), a resumed line
// by its stage running. SidebarClass::AddCameo (0x6A6300) is the real
// one: the cameo is seen on the strip of its tab; the map's Activate it
// calls (TabClass's 0x6D04F0 and SidebarClass's 0x6A7D70, converted in
// waves 13b and 14b) finds the sidebar shown and changes nothing.
// SuperClass::Grant is the real one:
// a granted weapon is seen by its IsPresent flag, one put on hold by
// IsSuspended (the test weapons can be held); whether it was announced
// cannot be seen (only a one-time weapon speaks, and AISupers grants none).
#include "fakes.h"
#include "w12a_typerules.h"

#include "buildingtype/buildingtypeclass.h"
#include "display/displayclass.h"
#include "factory/factoryclass.h"
#include "game/globals.h"
#include "housetype/housetypeclass.h"
#include "map/mapclass.h"
#include "rules/rulesclass.h"
#include "runtime/pending.h"
#include "scenario/scenarioclass.h"
#include "sidebar/sidebarclass.h"
#include "super/superclass.h"
#include "super/superweapontypeclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <memory>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

// A vehicle type whose slot 37 answers what the test says: a factory when
// power is not required, and another answer when it is.
class Buildable : public UnitTypeClass
{
public:
	BuildingClass * FindFactory(bool allowOccupied, bool requirePower, bool requireCanBuild,
		HouseClass const * house) const override
	{
		++Asked;
		LastAllowOccupied = allowOccupied;
		LastRequireCanBuild = requireCanBuild;
		LastHouse = house;
		return requirePower ? Powered : Any;
	}
	BuildingClass * Any = nullptr;
	BuildingClass * Powered = nullptr;
	mutable int Asked = 0;
	mutable bool LastAllowOccupied = false;
	mutable bool LastRequireCanBuild = false;
	mutable HouseClass const * LastHouse = nullptr;
};

// A production line that says when it is destroyed.
class WatchedFactory : public FactoryClass
{
public:
	~WatchedFactory() override { ++Destroyed; }
	static inline int Destroyed = 0;
};

struct Things
{
	RulesClass Rules;
	HouseTypeClass Country;
	Buildable Good;
	Buildable Gone;
	Buildable Unpowered;
	BuildingTypeClass GivesFirst;
	BuildingTypeClass GivesSecond;
	BuildingTypeClass Plain;
	BuildingTypeClass Upgrade;
	SuperWeaponTypeClass SuperTypes[4];
};

Things * thingsPointer = nullptr;
#define things (*thingsPointer)

void TestQueues()
{
	auto house = std::make_unique<HouseClass>();
	house->Type = &things.Country;
	BuildingClass * const someFactory = reinterpret_cast<BuildingClass *>(0x1000);
	things.Good.Any = someFactory;
	things.Good.Powered = someFactory;
	things.Unpowered.Any = someFactory;
	things.Unpowered.Powered = nullptr;
	HouseClass * const savedPlayer = HouseClass::CurrentPlayer;
	HouseClass::CurrentPlayer = nullptr;

	// A kind without a line, and a kind that is no type: nothing.
	house->Update_FactoriesQueues(AbstractType::UnitType, false, 0);
	house->Update_FactoriesQueues(AbstractType::Unit, false, 0);

	// The queue loses the orders nothing can build; a line that keeps
	// orders stays.
	WatchedFactory * line = new WatchedFactory;
	line->Owner = house.get();
	TechnoTypeClass * queue[5] = {&things.Good, &things.Gone, &things.Good, &things.Gone, nullptr};
	line->QueuedObjects.Items = queue;
	line->QueuedObjects.Capacity = 5;
	line->QueuedObjects.Count = 4;
	house->Primary_ForVehicles = line;
	WatchedFactory::Destroyed = 0;
	house->Update_FactoriesQueues(AbstractType::UnitType, false, 0);
	Check("queues: unbuildable orders leave", line->QueuedObjects.Count == 2 && queue[0] == &things.Good
		&& queue[1] == &things.Good);
	Check("queues: each asked with occupied factories allowed, CanBuild required, for this house",
		things.Gone.LastAllowOccupied && things.Gone.LastRequireCanBuild && things.Gone.LastHouse == house.get());
	Check("queues: a line with orders stays", WatchedFactory::Destroyed == 0 && line->QueuedObjects.Count == 2);

	// The ships' line is the one looked at with `naval`; the vehicles'
	// line is left alone.
	TechnoTypeClass * shipQueue[2] = {&things.Gone, nullptr};
	WatchedFactory * ships = new WatchedFactory;
	ships->Owner = house.get();
	ships->QueuedObjects.Items = shipQueue;
	ships->QueuedObjects.Capacity = 2;
	ships->QueuedObjects.Count = 1;
	house->Primary_ForShips = ships;
	house->Update_FactoriesQueues(AbstractType::UnitType, true, 0);
	Check("queues: an emptied line without an object is deleted", WatchedFactory::Destroyed == 1
		&& line->QueuedObjects.Count == 2);
	house->Primary_ForShips = nullptr;

	// The object in production can no longer be built: abandoned (the
	// object is deleted), and the next order started.
	FakeUnit * product = new FakeUnit;
	product->Type = &things.Gone;
	product->Owner = house.get();
	line->Object = product;
	line->Balance = 0;
	things.Gone.Cost = 300;
	house->Update_FactoriesQueues(AbstractType::UnitType, false, 0);
	Check("queues: an unbuildable object is abandoned", line->Object == nullptr && house->Balance == 300);
	Check("queues: and the next order started (it leaves the queue)", line->QueuedObjects.Count == 1
		&& queue[0] == &things.Good);
	Check("queues: the line stays for its orders", WatchedFactory::Destroyed == 1);

	// Only unpowered factories can build it: on hold; the player's sidebar
	// tab (3 for vehicles) is repainted.
	product = new FakeUnit;
	product->Type = &things.Unpowered;
	product->Owner = house.get();
	line->Object = product;
	line->IsSuspended = false;
	line->IsManual = true;
	TabClass::Instance.ActiveTabIndex = 3;
	TabClass::Instance.SidebarNeedsRedraw = false;
	house->Update_FactoriesQueues(AbstractType::UnitType, false, 0);
	Check("queues: without power the line is put on hold, not by hand", line->IsSuspended && !line->IsManual);
	Check("queues: another house's sidebar is left alone", !TabClass::Instance.SidebarNeedsRedraw);
	line->IsSuspended = false;
	HouseClass::CurrentPlayer = house.get();
	house->Update_FactoriesQueues(AbstractType::UnitType, false, 0);
	Check("queues: the player's tab is repainted", TabClass::Instance.SidebarNeedsRedraw
		&& TabClass::Instance.Tabs[3].NeedsRedraw);
	TabClass::Instance.SidebarNeedsRedraw = false;
	TabClass::Instance.Tabs[3].NeedsRedraw = false;
	HouseClass::CurrentPlayer = nullptr;

	// Buildable again: a line on hold resumes unless it was held by hand.
	product->Type = &things.Good;
	line->IsSuspended = true;
	line->IsManual = true;
	line->Production.Rate = 0;
	house->Update_FactoriesQueues(AbstractType::UnitType, false, 0);
	Check("queues: held by hand stays held", line->IsSuspended && line->Production.Rate == 0);
	line->IsManual = false;
	house->Update_FactoriesQueues(AbstractType::UnitType, false, 0);
	// Unsuspend(false): the stage runs (a build time of 0 is one frame a
	// step) and the line is not put on hold again.
	Check("queues: held for power resumes", !line->IsSuspended && line->Production.Rate == 1
		&& line->Production.Timer.TimeLeft == 1 && line->IsManual);
	line->Production.Rate = 7;
	house->Update_FactoriesQueues(AbstractType::UnitType, false, 0);
	Check("queues: a running line is left alone", line->Production.Rate == 7 && line->QueuedObjects.Count == 1);

	// The other kinds pick their own lines; a building type of BuildCat 5
	// the defenses' line.
	line->Object = nullptr;
	delete product;
	house->Primary_ForVehicles = nullptr;
	line->QueuedObjects.Count = 1;
	queue[0] = &things.Gone;
	house->Primary_ForDefenses = line;
	house->Update_FactoriesQueues(AbstractType::BuildingType, false, 4);
	Check("queues: BuildCat 4 does not look at the defenses' line", line->QueuedObjects.Count == 1);
	WatchedFactory::Destroyed = 0;
	house->Update_FactoriesQueues(AbstractType::BuildingType, false, 5);
	Check("queues: BuildCat 5 does (and the emptied line goes)", WatchedFactory::Destroyed == 1);
	house->Primary_ForDefenses = nullptr;
	for (int pass = 0; pass < 3; ++pass) {
		WatchedFactory * const other = new WatchedFactory;
		other->Owner = house.get();
		TechnoTypeClass * one[1] = {&things.Gone};
		other->QueuedObjects.Items = one;
		other->QueuedObjects.Capacity = 1;
		other->QueuedObjects.Count = 1;
		WatchedFactory::Destroyed = 0;
		if (pass == 0) {
			house->Primary_ForAircraft = other;
			house->Update_FactoriesQueues(AbstractType::AircraftType, false, 0);
			house->Primary_ForAircraft = nullptr;
		} else if (pass == 1) {
			house->Primary_ForInfantry = other;
			house->Update_FactoriesQueues(AbstractType::InfantryType, false, 0);
			house->Primary_ForInfantry = nullptr;
		} else {
			house->Primary_ForBuildings = other;
			house->Update_FactoriesQueues(AbstractType::BuildingType, false, 0);
			house->Primary_ForBuildings = nullptr;
		}
		Check("queues: the aircraft, infantry and building lines", WatchedFactory::Destroyed == 1);
	}
	HouseClass::CurrentPlayer = savedPlayer;
}

// A building on the map of a given type.
struct Placed : FakeBuilding
{
	explicit Placed(BuildingTypeClass * type, HouseClass * owner)
	{
		Type = type;
		Owner = owner;
		IsAlive = true;
		InLimbo = false;
	}
	~Placed() override { Retire(*this); } // the destructor is real (tests/fakes.h)
};

void TestSupers()
{
	// The map's Activate (TabClass's 0x6D04F0 and SidebarClass's 0x6A7D70,
	// converted in waves 13b and 14b) finds the sidebar shown: "nothing
	// changed", so no button or gadget is listed.
	bool const savedActive = TabClass::Instance.IsSidebarActive;
	TabClass::Instance.IsSidebarActive = true;
	GadgetClass * const savedButtons = DisplayClass::Buttons;
	// AddCameo counts the visible cameo slots, which reads the scenario's
	// side.
	static ScenarioClass scenario;
	ScenarioClass * const savedScenario = ScenarioClass::Instance;
	ScenarioClass::Instance = &scenario;
	// The superweapon cameos go to tab 1; the strip starts empty.
	StripClass & strip = TabClass::Instance.Tabs[1];
	int const cameosBefore = strip.CameoCount;
	auto const cameos = [&]() { return strip.CameoCount - cameosBefore; };
	auto const hasCameo = [&](AbstractType kind, int index) {
		for (int i = 0; i < strip.CameoCount; ++i) {
			if (strip.Cameos[i].ItemType == kind && strip.Cameos[i].ItemIndex == index) {
				return true;
			}
		}
		return false;
	};

	auto house = std::make_unique<HouseClass>();
	house->Type = &things.Country;
	HouseClass * const savedPlayer = HouseClass::CurrentPlayer;
	HouseClass::CurrentPlayer = nullptr;
	bool const savedAllowed = Unsorted::SWAllowed;
	Unsorted::SWAllowed = true;

	// Four superweapons, the house's list and (the same objects) the
	// global one the buildings' getters read.
	static SuperClass supers[4];
	SuperClass * list[4];
	for (int i = 0; i < 4; ++i) {
		supers[i].Type = &things.SuperTypes[i];
		supers[i].Owner = house.get();
		supers[i].CustomChargeTime = -1;
		supers[i].CanHold = true;
		supers[i].IsPresent = false;
		supers[i].IsOneTime = false;
		supers[i].IsSuspended = false;
		things.SuperTypes[i].RechargeTime = 100;
		things.SuperTypes[i].ArrayIndex = 10 + i;
		list[i] = &supers[i];
	}
	house->Supers.Items = list;
	house->Supers.Capacity = 4;
	house->Supers.Count = 4;
	SuperClass ** const savedItems = SuperClass::Array.Items;
	int const savedCount = SuperClass::Array.Count;
	int const savedCapacity = SuperClass::Array.Capacity;
	SuperClass::Array.Items = list;
	SuperClass::Array.Count = 4;
	SuperClass::Array.Capacity = 4;

	things.GivesFirst.SuperWeapon = 0;
	things.GivesSecond.SuperWeapon2 = 1;
	things.Upgrade.SuperWeapon = 2;
	things.Plain.SuperWeapon = -1;
	things.Plain.SuperWeapon2 = -1;

	// Which of the four the house has now, as a bit set; Clear takes them
	// all away again.
	auto const present = []() {
		int bits = 0;
		for (int i = 0; i < 4; ++i) {
			if (supers[i].IsPresent) {
				bits |= 1 << i;
			}
		}
		return bits;
	};
	auto const clear = []() {
		for (SuperClass & super : supers) {
			super.IsPresent = false;
			super.IsOneTime = false;
			super.IsSuspended = false;
		}
	};

	// No buildings: nothing granted.
	house->AISupers();
	Check("supers: nothing without buildings", present() == 0);

	// Buildings: one giving 0 as its first, one giving 1 as its second,
	// one giving 2 through an upgrade; 3 is given by nobody. A building in
	// limbo gives nothing.
	Placed first(&things.GivesFirst, house.get());
	Placed second(&things.GivesSecond, house.get());
	Placed upgraded(&things.Plain, house.get());
	upgraded.Upgrades[1] = &things.Upgrade;
	BuildingClass * buildings[3] = {&first, &second, &upgraded};
	house->Buildings.Items = buildings;
	house->Buildings.Capacity = 3;
	house->Buildings.Count = 3;
	first.InLimbo = true;
	house->PowerOutput = 100;
	house->PowerDrain = 50;
	house->AISupers();
	Check("supers: a building in limbo gives nothing; the others do", present() == 0b0110);
	Check("supers: not one-time, not on hold with enough power", !supers[1].IsOneTime && !supers[1].IsSuspended
		&& !supers[2].IsSuspended);
	Check("supers: another house gets no cameo", cameos() == 0);
	first.InLimbo = false;
	// A dead building gives nothing either.
	first.IsAlive = false;
	house->AISupers();
	Check("supers: nor does a dead building", present() == 0b0110);
	first.IsAlive = true;

	// What the house has already is passed over (a weapon on hold stays on
	// hold); a one-time one is granted again, which makes it lasting.
	supers[1].IsSuspended = true;
	supers[2].IsOneTime = true;
	supers[2].IsPresent = true;
	house->AISupers();
	Check("supers: the missing one is granted", present() == 0b0111);
	Check("supers: a present one is passed over", supers[1].IsSuspended);
	Check("supers: a one-time one is not granted while present (Grant refuses), but asked",
		supers[2].IsOneTime && supers[2].IsPresent);

	// Low power: on hold. A quotient below 1, and no output at all.
	clear();
	house->PowerOutput = 49;
	house->PowerDrain = 50;
	house->AISupers();
	Check("supers: on hold below full power", present() == 0b0111 && supers[0].IsSuspended && supers[1].IsSuspended
		&& supers[2].IsSuspended);
	clear();
	house->PowerOutput = 0;
	house->AISupers();
	Check("supers: on hold without output", present() == 0b0111 && supers[0].IsSuspended);
	clear();
	house->PowerDrain = 0;
	house->AISupers();
	Check("supers: no drain is enough power", present() == 0b0111 && !supers[0].IsSuspended);
	clear();
	house->PowerOutput = 50;
	house->PowerDrain = 50;
	house->AISupers();
	Check("supers: output equal to the drain is enough", present() == 0b0111 && !supers[0].IsSuspended);

	// Superweapons switched off: a DisableableFromShell type is not
	// granted.
	clear();
	Unsorted::SWAllowed = false;
	things.SuperTypes[0].DisableableFromShell = true;
	house->AISupers();
	Check("supers: a type the game option switches off", present() == 0b0110);
	Unsorted::SWAllowed = true;
	house->AISupers();
	Check("supers: with the option on it is granted", present() == 0b0111);
	things.SuperTypes[0].DisableableFromShell = false;

	// The player: the cameo is added (kind Special, the super's index in
	// the house's list) and the tab of the type repainted (tab 1, which
	// GetObjectTabIdx answers for a Super).
	clear();
	for (SuperClass & super : supers) {
		super.IsPresent = true;
	}
	supers[1].IsPresent = false;
	HouseClass::CurrentPlayer = house.get();
	TabClass::Instance.ActiveTabIndex = 1;
	TabClass::Instance.SidebarNeedsRedraw = false;
	house->AISupers();
	Check("supers: the player's is granted", present() == 0b1111);
	Check("supers: the cameo is added", cameos() == 1 && hasCameo(AbstractType::Special, 1));
	Check("supers: the sidebar left shown, no button listed", TabClass::Instance.IsSidebarActive
		&& DisplayClass::Buttons == savedButtons);
	Check("supers: the tab is repainted", TabClass::Instance.SidebarNeedsRedraw && TabClass::Instance.Tabs[1].NeedsRedraw);
	TabClass::Instance.SidebarNeedsRedraw = false;
	TabClass::Instance.Tabs[1].NeedsRedraw = false;
	strip.CameoCount = cameosBefore;
	ScenarioClass::Instance = savedScenario;
	HouseClass::CurrentPlayer = nullptr;

	// A defeated house gets nothing.
	clear();
	house->Defeated = true;
	house->AISupers();
	Check("supers: a defeated house gets nothing", present() == 0);
	house->Defeated = false;

	house->Buildings.Items = nullptr;
	house->Buildings.Capacity = 0;
	house->Buildings.Count = 0;
	house->Supers.Items = nullptr;
	house->Supers.Capacity = 0;
	house->Supers.Count = 0;
	SuperClass::Array.Items = savedItems;
	SuperClass::Array.Count = savedCount;
	SuperClass::Array.Capacity = savedCapacity;
	Unsorted::SWAllowed = savedAllowed;
	HouseClass::CurrentPlayer = savedPlayer;
	TabClass::Instance.IsSidebarActive = savedActive;
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	static Things theThings;
	thingsPointer = &theThings;
	RulesClass::Instance = &things.Rules;

	TestQueues();
	TestSupers();

	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
