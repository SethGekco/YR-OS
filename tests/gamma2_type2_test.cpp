// Library Gamma 2 (Ares 0.2), part b: Type 2 fixes. The hijacker's
// grinder refund, slaves following their master, the AnimList entry for
// a large negative damage, reinforcements for an absent house, the wall's
// owner's colours, the airstrike without SovParaDropInf, and Hospitals
// and Armories not reloading (Gamma 1's reload changed).

#include "w10a_world.h"
#include "fakes.h"

#include "buildingtype/buildingtypeclass.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "library/gamma1.h"
#include "library/gamma2.h"
#include "library/library.h"
#include "team/teamtypeclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <memory>

using namespace W10a;

namespace {

void TestHijacker(World & world)
{
	InfantryTypeClass thief;
	thief.Cost = 300;
	InfantryTypeClass * types[1] = {&thief};
	LentArray<InfantryTypeClass *> lent(InfantryTypeClass::Array, types, 1);
	world.Rules.RefundPercent = 0.5;
	UnitTypeClass truck;
	FakeUnit unit;
	unit.Type = &truck;
	unit.Owner = nullptr;
	unit.HijackerInfantryType = 0;
	Library::Clear();
	Check("gamemd: no hijacker refund", Library::Gamma2::Hijacker_Refund(&unit) == 0);
	Library::Select(Library::Id::Gamma2);
	Check("the hijacker's refund", Library::Gamma2::Hijacker_Refund(&unit) == thief.GetRefund(nullptr, false)
		&& Library::Gamma2::Hijacker_Refund(&unit) == 150);
	unit.HijackerInfantryType = -1;
	Check("none inside: nothing", Library::Gamma2::Hijacker_Refund(&unit) == 0);
	unit.HijackerInfantryType = 1;
	Check("an index past the list: nothing", Library::Gamma2::Hijacker_Refund(&unit) == 0);
	Check("no unit", Library::Gamma2::Hijacker_Refund(nullptr) == 0);
	FakeUnit master;
	master.Type = &truck;
	Library::Gamma2::Slaves_Follow(&master, nullptr);
	Library::Gamma2::Slaves_Follow(nullptr, nullptr);
	Check("no slave manager: nothing to do", master.SlaveManager == nullptr);
	Library::Clear();
}

void TestAnimList()
{
	Library::Clear();
	Check("gamemd: before the list", Library::Gamma2::Anim_List_Index(-2) == -2);
	Library::Select(Library::Id::Gamma2);
	Check("the first entry", Library::Gamma2::Anim_List_Index(-2) == 0 && Library::Gamma2::Anim_List_Index(-1) == 0);
	Check("others as they are", Library::Gamma2::Anim_List_Index(0) == 0 && Library::Gamma2::Anim_List_Index(3) == 3);
	Library::Clear();
}

void TestReinforcements()
{
	HouseTypeClass country;
	auto house = std::make_unique<HouseClass>();
	house->Type = &country;
	TeamTypeClass owned;
	owned.Owner = house.get();
	TeamTypeClass absent;
	absent.Owner = nullptr;
	absent.idxHouse = -1;
	Library::Clear();
	Check("gamemd: sent", !Library::Gamma2::No_Team_House(&absent));
	Library::Select(Library::Id::Gamma2);
	Check("no house: no team", Library::Gamma2::No_Team_House(&absent));
	Check("a house: sent", !Library::Gamma2::No_Team_House(&owned));
	Check("no type: gamemd's checks", !Library::Gamma2::No_Team_House(nullptr));
	Library::Clear();
}

void TestWalls()
{
	HouseTypeClass country;
	auto first = std::make_unique<HouseClass>();
	first->Type = &country;
	first->ColorSchemeIndex = 3;
	auto second = std::make_unique<HouseClass>();
	second->Type = &country;
	second->ColorSchemeIndex = 6;
	HouseClass * houses[2] = {first.get(), second.get()};
	HouseClass ** const items = HouseClass::ArrayItems;
	int const count = HouseClass::ArrayCount;
	HouseClass::ArrayItems = houses;
	HouseClass::ArrayCount = 2;
	Library::Clear();
	Check("gamemd: the player's", Library::Gamma2::Wall_Scheme(1, 9) == 9);
	Library::Select(Library::Id::Gamma2);
	Check("the owner's", Library::Gamma2::Wall_Scheme(1, 9) == 6 && Library::Gamma2::Wall_Scheme(0, 9) == 3);
	Check("no owner: the player's", Library::Gamma2::Wall_Scheme(-1, 9) == 9 && Library::Gamma2::Wall_Scheme(2, 9) == 9);
	Library::Clear();
	HouseClass::ArrayItems = items;
	HouseClass::ArrayCount = count;
}

void TestAirstrike()
{
	Library::Clear();
	Check("gamemd: the list's first", !Library::Gamma2::Airstrike_Without_Paradrop(0));
	Library::Select(Library::Id::Gamma2);
	Check("an empty list: no passenger type", Library::Gamma2::Airstrike_Without_Paradrop(0));
	Check("a list: its first", !Library::Gamma2::Airstrike_Without_Paradrop(2));
	Library::Clear();
}

void TestReload()
{
	BuildingTypeClass hospital;
	hospital.Hospital = true;
	hospital.Ammo = 3;
	BuildingTypeClass bunker;
	bunker.Ammo = 3;
	FakeBuilding healer;
	healer.Type = &hospital;
	healer.Ammo = 1;
	FakeBuilding pillbox;
	pillbox.Type = &bunker;
	pillbox.Ammo = 1;
	// The constructors may start the timers; each starts here stopped.
	auto const stop = [](FakeBuilding & building) {
		building.ReloadTimer.StartTime = -1;
		building.ReloadTimer.TimeLeft = 0;
	};
	stop(healer);
	stop(pillbox);
	Library::Clear();
	Library::Select(Library::Id::Gamma1);
	Library::Gamma1::Fired(&healer);
	Check("gamma1: a Hospital's use starts the reload", healer.ReloadTimer.TimeLeft != 0 || healer.ReloadTimer.StartTime != -1);
	Library::Select(Library::Id::Gamma2);
	FakeBuilding healer2;
	healer2.Type = &hospital;
	healer2.Ammo = 1;
	stop(healer2);
	Library::Gamma1::Fired(&healer2);
	Check("gamma2: none for a Hospital", healer2.ReloadTimer.TimeLeft == 0 && healer2.ReloadTimer.StartTime == -1);
	Library::Gamma1::Fired(&pillbox);
	Check("gamma2: another building reloads", pillbox.ReloadTimer.TimeLeft != 0 || pillbox.ReloadTimer.StartTime != -1);
	Library::Clear();
}

} // namespace

int main()
{
	static World world;
	TestHijacker(world);
	TestAnimList();
	TestReinforcements();
	TestWalls();
	TestAirstrike();
	TestReload();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
