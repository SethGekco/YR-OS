// Library Delta 3 (Phobos 0.3), batch d-9c: trigger actions 505 and 506
// (src/library/delta3triggers.cpp) through TActionClass::Execute, the
// houses they pick and the readiness lent for the launch (Launch_Unready);
// event 600 from Raise_Shield_Broken through a tag, its trigger and an
// action. The launch itself is the seam's (SuperClass::Launch is not run);
// Delta 2's shield break calling the raise is checked by the code review.

#include "w12n_common.h"
#include "fakes.h"

#include "game/globals.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "library/delta3.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "scenario/scenarioclass.h"
#include "super/superclass.h"
#include "super/superweapontypeclass.h"
#include "trigger/tactionclass.h"
#include "trigger/tagclass.h"
#include "trigger/tagtypeclass.h"
#include "trigger/teventclass.h"
#include "trigger/triggerclass.h"
#include "trigger/triggertypeclass.h"

#include <cstdio>
#include <memory>
#include <vector>

using namespace W12n;

namespace Library {
namespace Delta3 {
extern void (*Super_Launch)(SuperClass *, CellStruct const &, bool);
}
} // namespace Library

namespace {

void Choose(Library::Id id)
{
	Library::Clear();
	Library::Select(id);
}

struct Launched
{
	SuperClass * Super;
	CellStruct Cell;
	bool Player;
	bool Ready;
};
std::vector<Launched> launched;

void Record(SuperClass * super, CellStruct const & cell, bool isPlayer)
{
	launched.push_back(Launched{super, cell, isPlayer, super->IsReady});
}

bool Fire(int kind, int weapon, int house, int x, int y = 0)
{
	TActionClass action;
	action.ActionKind = kind;
	action.Param3 = weapon;
	action.Param4 = house;
	action.Param5 = x;
	action.Param6 = y;
	launched.clear();
	return action.Execute(nullptr, nullptr, nullptr, CellStruct{0, 0});
}

} // namespace

int main()
{
	static World world;
	world.Reset();
	ScenarioClass & scenario = *ScenarioClass::Instance;

	SuperWeaponTypeClass & first = *new SuperWeaponTypeClass("D3TSW1");  // kept
	SuperWeaponTypeClass & second = *new SuperWeaponTypeClass("D3TSW2"); // kept
	HouseTypeClass & land = *new HouseTypeClass("D3TLAND");       // kept
	HouseTypeClass & foe = *new HouseTypeClass("D3TFOE");         // kept
	HouseTypeClass & quiet = *new HouseTypeClass("D3TNEUTRAL");   // kept
	HouseTypeClass & lost = *new HouseTypeClass("D3TBEATEN");     // kept
	quiet.MultiplayPassive = true;
	HouseTypeClass * const countries[] = {&land, &foe, &quiet, &lost};
	std::unique_ptr<HouseClass> houses[4];
	std::unique_ptr<SuperClass> supers[4][2];
	int const savedCount = HouseClass::Array.Count;
	for (int i = 0; i < 4; ++i) {
		houses[i] = std::make_unique<HouseClass>();
		houses[i]->Type = countries[i];
		houses[i]->ArrayIndex = HouseClass::Array.Count;
		HouseClass::Array.AddItem(houses[i].get());
		for (int k = 0; k < 2; ++k) {
			supers[i][k] = std::make_unique<SuperClass>();
			supers[i][k]->Type = k == 0 ? &first : &second;
			supers[i][k]->Owner = houses[i].get();
			supers[i][k]->IsReady = false;
			houses[i]->Supers.AddItem(supers[i][k].get());
		}
	}
	HouseClass & own = *houses[0];
	HouseClass & enemy = *houses[1];
	HouseClass & neutral = *houses[2];
	HouseClass & beaten = *houses[3];
	own.IsHumanPlayer = true;
	beaten.IsHumanPlayer = true;
	beaten.Defeated = true;
	HouseClass * const savedPlayer = HouseClass::CurrentPlayer;
	HouseClass::CurrentPlayer = &own;
	scenario.HouseIndices[1] = enemy.ArrayIndex;
	auto const realLaunch = Library::Delta3::Super_Launch;
	Library::Delta3::Super_Launch = &Record;

	// Delta 2: none.
	Choose(Library::Id::Delta2);
	Check("Delta2: 505 not taken", Fire(505, 1, land.ArrayIndex, 5, 7) && launched.empty());

	Choose(Library::Id::Delta3);
	Check("505: the country's second weapon at 5,7, the player's, ready for it",
		Fire(505, 1, land.ArrayIndex, 5, 7) && launched.size() == 1 && launched[0].Super == supers[0][1].get()
		&& launched[0].Cell.X == 5 && launched[0].Cell.Y == 7 && launched[0].Player && launched[0].Ready);
	Check("the readiness given back", !supers[0][1]->IsReady);
	supers[0][0]->IsReady = true;
	Fire(505, 0, land.ArrayIndex, 5, 7);
	Check("a ready one stays ready", launched.size() == 1 && supers[0][0]->IsReady);
	supers[0][0]->IsReady = false;
	Check("another country's: not the player's", Fire(505, 0, foe.ArrayIndex, 2, 2) && launched.size() == 1
		&& launched[0].Super == supers[1][0].get() && !launched[0].Player);
	Fire(505, 0, 0x117C, 2, 2);
	Check("Player @ B", launched.size() == 1 && launched[0].Super == supers[1][0].get());
	Fire(505, 0, -2, 2, 2);
	Check("-2: the first neutral house", launched.size() == 1 && launched[0].Super == neutral.Supers.Items[0]);
	bool onlyOwn = true;
	for (int i = 0; i < 20; ++i) {
		Fire(505, 0, -3, 2, 2);
		onlyOwn = onlyOwn && launched.size() == 1 && launched[0].Super == supers[0][0].get();
	}
	Check("-3: a human player, not a beaten one", onlyOwn);
	bool notNeutral = true;
	bool sawOwn = false;
	bool sawEnemy = false;
	for (int i = 0; i < 40; ++i) {
		Fire(505, 0, -1, 2, 2);
		notNeutral = notNeutral && launched.size() == 1
			&& (launched[0].Super == supers[0][0].get() || launched[0].Super == supers[1][0].get());
		sawOwn = sawOwn || (launched.size() == 1 && launched[0].Super == supers[0][0].get());
		sawEnemy = sawEnemy || (launched.size() == 1 && launched[0].Super == supers[1][0].get());
	}
	Check("-1: a house not neutral, not beaten", notNeutral && sawOwn && sawEnemy);
	Check("-4: none", Fire(505, 0, -4, 2, 2) && launched.empty());
	Check("no such weapon: none", Fire(505, 5, land.ArrayIndex, 2, 2) && launched.empty());
	Check("no such country: none", Fire(505, 0, 99, 2, 2) && launched.empty());
	bool usable = true;
	for (int i = 0; i < 20; ++i) {
		Fire(505, 0, land.ArrayIndex, -1, -1);
		usable = usable && launched.size() == 1 && MapClass::Instance.IsWithinUsableArea(launched[0].Cell, true);
	}
	Check("-1, -1: a random cell in the playable area", usable);
	bool row = true;
	for (int i = 0; i < 20; ++i) {
		Fire(505, 0, land.ArrayIndex, 3, -1);
		row = row && launched.size() == 1 && launched[0].Cell.X == 3
			&& MapClass::Instance.IsWithinUsableArea(launched[0].Cell, true);
	}
	Check("3, -1: x kept, y random", row);

	// 506: at a waypoint.
	scenario.ClearWaypoints();
	scenario.SetWaypoint(3, CellStruct{6, 9});
	Check("506: at waypoint 3", Fire(506, 1, foe.ArrayIndex, 3) && launched.size() == 1
		&& launched[0].Super == supers[1][1].get() && launched[0].Cell.X == 6 && launched[0].Cell.Y == 9);
	Check("506: an undefined waypoint, none", Fire(506, 1, foe.ArrayIndex, 4) && launched.empty());

	// Event 600 through a tag: its trigger's action sets global 0 to 1.
	Check("600: the object's", (TEventClass::GetAttachType(600) & 2) != 0);
	static TriggerTypeClass triggerType;
	static TEventClass broken;
	static TActionClass mark;
	static TriggerClass trigger;
	static TagTypeClass tagType;
	broken.EventKind = 600;
	mark.ActionKind = 501;
	mark.Value = 0;
	mark.Param3 = 0;
	mark.Param4 = 1;
	mark.Param5 = 1;
	triggerType.FirstEvent = &broken;
	triggerType.FirstAction = &mark;
	trigger.Type = &triggerType;
	trigger.Enabled = true;
	tagType.Persistence = 2;
	TagClass tag;
	tag.Type = &tagType;
	tag.FirstTrigger = &trigger;
	tag.InstanceCount = 1;
	Vehicle tank;
	tank.Owner = &own;
	tank.IsAlive = true;
	tank.AttachedTag = &tag;
	Library::Delta3::Set_Variable(0, true, 0);
	int value = -1;
	TEventClass other;
	other.EventKind = 600;
	bool persistent = false;
	Check("600: not for another raise", !other.HasOccured(6, nullptr, &tank, nullptr, &persistent, nullptr));
	Library::Delta3::Raise_Shield_Broken(&tank);
	Check("600: the trigger fired", Library::Delta3::Variable(0, true, &value) && value == 1);
	Library::Delta3::Set_Variable(0, true, 0);
	tank.AttachedTag = nullptr;
	Library::Delta3::Raise_Shield_Broken(&tank);
	Check("no tag: nothing", Library::Delta3::Variable(0, true, &value) && value == 0);

	triggerType.FirstEvent = nullptr;
	triggerType.FirstAction = nullptr;
	tag.FirstTrigger = nullptr;
	Library::Delta3::Super_Launch = realLaunch;
	HouseClass::CurrentPlayer = savedPlayer;
	for (int i = 0; i < 4; ++i) {
		houses[i]->Supers.Clear();
	}
	while (HouseClass::Array.Count > savedCount) {
		HouseClass::Array.RemoveItem(HouseClass::Array.Count - 1);
	}
	scenario.HouseIndices[1] = -1;
	Library::Clear();

	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
