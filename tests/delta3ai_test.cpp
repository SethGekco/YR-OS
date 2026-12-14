// Library Delta 3 (Phobos 0.3 and 0.3.0.1), batch b, fifth part: fixes for
// the AI, the map and the interface (src/library/delta3ai.cpp). Gates of
// [General] EWGates=/NSGates= joining walls (CellClass::ConnectsToOverlay);
// AITriggerType conditions counting building upgrades
// (AITriggerTypeClass::OwnerHouseOwns); who sees a building's radial
// indicator ([AudioVisual] RadialIndicatorVisibility=, observers); the Iron
// Curtain kept through a deploy (IronCurtain.KeptOnDeploy=). Delta 2 keeps
// gamemd's ways. Expected values by hand.
#include "fakes.h"

#include "aitrigger/aitriggertypeclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "ini/cciniclass.h"
#include "library/delta3.h"
#include "library/library.h"
#include "overlaytype/overlaytypeclass.h"
#include "rules/rulesclass.h"
#include "session/sessionclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

void CheckIs(char const * what, int got, int want)
{
	if (got != want) {
		std::printf("FAIL %s: %d, not %d\n", what, got, want);
		++failures;
	}
}

void Series(Library::Id id)
{
	Library::Clear();
	Library::Select(id);
}

void TestGates(RulesClass & rules)
{
	BuildingTypeClass & ew = *new BuildingTypeClass("D3AGATEA"); // kept
	BuildingTypeClass & ns = *new BuildingTypeClass("D3AGATEB"); // kept
	BuildingTypeClass & stock = *new BuildingTypeClass("D3AGATES"); // kept: the stock first gate
	BuildingTypeClass & hut = *new BuildingTypeClass("D3AHUT"); // kept
	rules.GDIGateOne = &stock;
	rules.EWGates.AddItem(&ew);
	rules.EWGates.AddItem(&stock);
	rules.NSGates.AddItem(&ns);
	// Fillers first: the stock gates look at overlays 0, 2 and 26 by number.
	while (OverlayTypeClass::Array.Count < 3) {
		new OverlayTypeClass("D3AFILL"); // kept
	}
	OverlayTypeClass & wall = *new OverlayTypeClass("D3AWALL"); // kept
	wall.Wall = true;
	OverlayTypeClass & rocks = *new OverlayTypeClass("D3AROCK"); // kept

	FakeBuilding gate;
	gate.Type = &ew;
	gate.Health = 100;
	CellClass cell;
	cell.FirstObject = &gate;

	Series(Library::Id::Delta3);
	CheckIs("delta3: an EWGates gate runs east-west", Library::Delta3::Gate_Axis(&ew), 1);
	CheckIs("delta3: an NSGates gate north-south", Library::Delta3::Gate_Axis(&ns), 2);
	CheckIs("delta3: a stock gate keeps its own walls", Library::Delta3::Gate_Axis(&stock), 0);
	CheckIs("delta3: a hut is no gate", Library::Delta3::Gate_Axis(&hut), 0);
	Check("delta3: joins a wall from the east", cell.ConnectsToOverlay(wall.ArrayIndex, 2));
	Check("delta3: and the west", cell.ConnectsToOverlay(wall.ArrayIndex, 6));
	Check("delta3: not from the north", !cell.ConnectsToOverlay(wall.ArrayIndex, 0));
	Check("delta3: not rocks", !cell.ConnectsToOverlay(rocks.ArrayIndex, 2));
	gate.Type = &ns;
	Check("delta3: the other kind from the north and south", cell.ConnectsToOverlay(wall.ArrayIndex, 0)
		&& cell.ConnectsToOverlay(wall.ArrayIndex, 4) && !cell.ConnectsToOverlay(wall.ArrayIndex, 2));
	gate.Health = 0;
	Check("delta3: a dead gate joins nothing", !cell.ConnectsToOverlay(wall.ArrayIndex, 0));
	gate.Health = 100;
	gate.Type = &stock;
	Check("delta3: the stock gate not on a new wall", !cell.ConnectsToOverlay(wall.ArrayIndex, 2));
	gate.Type = &ew;
	Series(Library::Id::Delta2);
	CheckIs("delta2: no list gates", Library::Delta3::Gate_Axis(&ew), 0);
	Check("delta2: the gate joins no wall", !cell.ConnectsToOverlay(wall.ArrayIndex, 2));
	Library::Clear();
	cell.FirstObject = nullptr;
	rules.EWGates.Clear();
	rules.NSGates.Clear();
	rules.GDIGateOne = nullptr;
	gate.Type = nullptr;
}

void TestUpgrades()
{
	HouseTypeClass & country = *new HouseTypeClass; // kept: one dying announces itself to the rules
	HouseClass owner;
	owner.Type = &country;
	HouseClass enemy;
	enemy.Type = &country;
	BuildingTypeClass & plant = *new BuildingTypeClass("D3APLANT"); // kept
	BuildingTypeClass & turbine = *new BuildingTypeClass("D3ATURB"); // kept: an upgrade of the plant
	std::snprintf(turbine.PowersUpBuilding, sizeof turbine.PowersUpBuilding, "%s", "D3APLANT");
	FakeBuilding first;
	first.Type = &plant;
	first.Upgrades[0] = &turbine;
	first.IsAlive = true;
	FakeBuilding second;
	second.Type = &plant;
	second.Upgrades[0] = &turbine;
	second.Upgrades[1] = &turbine;
	second.IsAlive = true;
	owner.Buildings.AddItem(&first);
	owner.Buildings.AddItem(&second);

	AITriggerTypeClass trigger;
	trigger.ConditionObject = &turbine;
	trigger.Conditions[0] = 3;
	trigger.Conditions[1] = 2; // ==
	Series(Library::Id::Delta3);
	CheckIs("delta3: three turbines on the plants", Library::Delta3::Building_Count(&owner, &turbine, 0), 3);
	Check("delta3: the owner owns three", trigger.OwnerHouseOwns(&owner, &enemy));
	Check("delta3: the enemy none", !trigger.EnemyHouseOwns(&owner, &enemy));
	second.IsAlive = false;
	CheckIs("delta3: a dead plant's do not count", Library::Delta3::Building_Count(&owner, &turbine, 0), 1);
	second.IsAlive = true;
	CheckIs("delta3: no upgrade, the count as it is", Library::Delta3::Building_Count(&owner, &plant, 4), 4);
	Series(Library::Id::Delta2);
	Check("delta2: upgrades are not seen", !trigger.OwnerHouseOwns(&owner, &enemy));
	CheckIs("delta2: the count as it is", Library::Delta3::Building_Count(&owner, &turbine, 0), 0);
	Library::Clear();
	owner.Buildings.Clear();
	first.Type = nullptr;
	second.Type = nullptr;
}

void TestRadial()
{
	HouseTypeClass & country = *new HouseTypeClass; // kept
	HouseClass owner;
	owner.Type = &country;
	owner.ArrayIndex = 0;
	HouseClass ally;
	ally.Type = &country;
	ally.ArrayIndex = 1;
	HouseClass enemy;
	enemy.Type = &country;
	enemy.ArrayIndex = 2;
	HouseClass watcher;
	watcher.Type = &country;
	watcher.ArrayIndex = 3;
	owner.Allies = 1u << 1;
	ally.Allies = 1u << 0;
	BuildingTypeClass & tower = *new BuildingTypeClass("D3ATOWER"); // kept
	FakeBuilding building;
	building.Type = &tower;
	building.Owner = &owner;

	int const savedMode = SessionClass::Instance.GameMode;
	SessionClass::Instance.GameMode = 1; // a skirmish: the current player's house alone
	HouseClass * const savedPlayer = HouseClass::CurrentPlayer;
	HouseClass * const savedObserver = HouseClass::Observer;
	HouseClass::Observer = &watcher;

	Series(Library::Id::Delta3);
	HouseClass::CurrentPlayer = &owner;
	Check("delta3: the owner sees it", Library::Delta3::Radial_Visible(&building));
	HouseClass::CurrentPlayer = &ally;
	Check("delta3: an ally by default", Library::Delta3::Radial_Visible(&building));
	HouseClass::CurrentPlayer = &enemy;
	Check("delta3: not an enemy", !Library::Delta3::Radial_Visible(&building));
	HouseClass::CurrentPlayer = &watcher;
	Check("delta3: an observer", Library::Delta3::Radial_Visible(&building));
	CCINIClass ini;
	ini.WriteString("AudioVisual", "RadialIndicatorVisibility", "Enemy");
	Library::Delta3::Read_AI_Rules(&ini);
	HouseClass::CurrentPlayer = &enemy;
	Check("delta3: enemies listed, the enemy", Library::Delta3::Radial_Visible(&building));
	HouseClass::CurrentPlayer = &ally;
	Check("delta3: enemies listed, not the ally", !Library::Delta3::Radial_Visible(&building));
	HouseClass::CurrentPlayer = &owner;
	Check("delta3: the owner always", Library::Delta3::Radial_Visible(&building));
	Series(Library::Id::Delta2);
	HouseClass::CurrentPlayer = &ally;
	Check("delta2: the owner's player alone", !Library::Delta3::Radial_Visible(&building));
	HouseClass::CurrentPlayer = &watcher;
	Check("delta2: no observer", !Library::Delta3::Radial_Visible(&building));
	HouseClass::CurrentPlayer = &owner;
	Check("delta2: the owner", Library::Delta3::Radial_Visible(&building));
	Library::Clear();

	HouseClass::CurrentPlayer = savedPlayer;
	HouseClass::Observer = savedObserver;
	SessionClass::Instance.GameMode = savedMode;
	building.Owner = nullptr;
}

void TestCurtain()
{
	UnitTypeClass & mcvType = *new UnitTypeClass("D3AMCV"); // kept
	BuildingTypeClass & yardType = *new BuildingTypeClass("D3AYARD"); // kept
	FakeUnit mcv;
	mcv.Type = &mcvType;
	FakeBuilding yard;
	yard.Type = &yardType;
	int const savedFrame = Unsorted::CurrentFrame;

	Series(Library::Id::Delta3);
	mcv.TechnoClass::IronCurtain(300, nullptr, false);
	Unsorted::CurrentFrame += 100;
	Library::Delta3::Keep_Iron_Curtain(&mcv, &yard);
	Check("delta3: the yard under the curtain", yard.IsIronCurtained() && yard.ForceShielded == 0);
	CheckIs("delta3: the 200 frames left", yard.IronCurtainTimer.GetTimeLeft(), 200);
	yard.IronCurtainTimer.TimeLeft = 0;
	CCINIClass ini;
	ini.WriteString("D3AMCV", "IronCurtain.KeptOnDeploy", "no");
	Library::Delta3::Read_Curtain_Type(&mcvType, &ini);
	Library::Delta3::Keep_Iron_Curtain(&mcv, &yard);
	Check("delta3: KeptOnDeploy=no on the type, lost", !yard.IsIronCurtained());
	Series(Library::Id::Delta3);
	CCINIClass rules;
	rules.WriteString("CombatDamage", "IronCurtain.KeptOnDeploy", "no");
	Library::Delta3::Read_AI_Rules(&rules);
	Library::Delta3::Keep_Iron_Curtain(&mcv, &yard);
	Check("delta3: [CombatDamage] no, lost", !yard.IsIronCurtained());
	CCINIClass yes;
	yes.WriteString("D3AMCV", "IronCurtain.KeptOnDeploy", "yes");
	Library::Delta3::Read_Curtain_Type(&mcvType, &yes);
	Library::Delta3::Keep_Iron_Curtain(&mcv, &yard);
	Check("delta3: the type's yes over [CombatDamage]", yard.IsIronCurtained());
	yard.IronCurtainTimer.TimeLeft = 0;
	Series(Library::Id::Delta2);
	Library::Delta3::Keep_Iron_Curtain(&mcv, &yard);
	Check("delta2: lost on deploying", !yard.IsIronCurtained());
	Library::Clear();
	Unsorted::CurrentFrame = savedFrame;
	mcv.Type = nullptr;
}

} // namespace

int main()
{
	static RulesClass rules;
	RulesClass * const savedRules = RulesClass::Instance;
	RulesClass::Instance = &rules;
	TestGates(rules);
	TestUpgrades();
	TestRadial();
	TestCurtain();
	RulesClass::Instance = savedRules;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
