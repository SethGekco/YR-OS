// A house's superweapons checked against its buildings (wave 12a).
// VERIFIES 0x50AF10 (HouseClass::UpdateSuperWeaponsUnavailable)
// VERIFIES 0x6CC2A0 (SuperClass::IsPowered)
//
// Expected values by hand from the disassembly. The weapons' own steps are
// converted and separately verified and are read through their effects:
// SuperClass::SetOnHold (0x6CB4D0) holds a weapon (IsSuspended, the timer's
// frames left frozen into TimeLeft, StartTime -1) or lets it go on (a
// stopped timer restarted at the current frame), SuperClass::Lose
// (0x6CB7B0) clears IsPresent; the buildings' FirstActiveSWIdx and
// SecondActiveSWIdx (0x457630, 0x457690) answer the type's weapon (no
// AuxBuilding); the tab (0x6ABC60) of a superweapon is 1 and the sidebar's
// repaint (0x6A60A0) flags the active tab's strip.
#include "w10a_world.h"
#include "w12a_typerules.h"

#include "buildingtype/buildingtypeclass.h"
#include "sidebar/sidebarclass.h"
#include "super/superclass.h"
#include "super/superweapontypeclass.h"

using namespace W10a;

namespace {

// Four weapons of the house: 0 granted by a powered building, 1 by an
// upgrade on an unpowered one, 2 only by buildings that do not count
// (another house's, one in limbo, a dead one), 3 by none and not to be held.
struct Scene
{
	Scene()
	{
		for (int i = 0; i < 4; ++i) {
			Kinds[i].ArrayIndex = i;
			Supers[i].Type = &Kinds[i];
			Items[i] = &Supers[i];
		}
		// The ids the buildings' owners are told apart by (slot 4 of the
		// IRTTITypeInfo interface).
		Own.UniqueID = 7;
		Other.UniqueID = 8;
		GrantType.SuperWeapon = 0;
		UpgradeType.SuperWeapon2 = 1;
		ThirdType.SuperWeapon = 2;
		for (FakeBuilding * building : All) {
			building->IsAlive = true;
			building->InLimbo = false;
			building->Owner = &Own;
			building->HasPower = true;
		}
		Granting.Type = &GrantType;
		Upgraded.Type = &PlainType;
		Upgraded.HasPower = false;
		Upgraded.Upgrades[2] = &UpgradeType;
		Foreign.Type = &ThirdType;
		Foreign.Owner = &Other;
		Limboed.Type = &ThirdType;
		Limboed.InLimbo = true;
		Dead.Type = &ThirdType;
		Dead.IsAlive = false;
		for (int i = 0; i < 5; ++i) {
			BuildingItems[i] = All[i];
		}
	}

	// Every weapon present and holdable, 1 and 2 running (started at frame
	// 100, 50 to go), 0 on hold with its timer stopped (30 to go); 3 may
	// not be held. Frame 120, the player's house, weapon 1 aimed, tab 1
	// shown, enough power.
	void Reset()
	{
		for (int i = 0; i < 4; ++i) {
			SuperClass & super = Supers[i];
			super.IsPresent = true;
			super.CanHold = true;
			super.IsOneTime = false;
			super.IsSuspended = false;
			super.IsReady = false;
			super.RechargeTimer.StartTime = 100;
			super.RechargeTimer.TimeLeft = 50;
			Kinds[i].IsPowered = true;
			Kinds[i].DisableableFromShell = false;
		}
		Supers[0].IsSuspended = true;
		Supers[0].RechargeTimer.StartTime = -1;
		Supers[0].RechargeTimer.TimeLeft = 30;
		Supers[3].CanHold = false;
		Granting.HasPower = true;
		Own.Defeated = false;
		Own.PowerOutput = 100;
		Own.PowerDrain = 50;
		Own.RecheckTechTree = false;
		Unsorted::CurrentFrame = 120;
		Unsorted::CurrentSWType = 1;
		Unsorted::SWAllowed = true;
		HouseClass::CurrentPlayer = &Own;
		TabClass::Instance.ActiveTabIndex = 1;
		TabClass::Instance.Tabs[1].NeedsRedraw = false;
		TabClass::Instance.SidebarNeedsRedraw = false;
		Game::IsActive = true;
	}

	// Whether weapon `i` runs (not held, its timer going since `start`).
	bool Running(int i, int start) const
	{
		return Supers[i].IsPresent && !Supers[i].IsSuspended && Supers[i].RechargeTimer.StartTime == start;
	}

	// Whether weapon `i` is held with `left` frames to go.
	bool Held(int i, int left) const
	{
		return Supers[i].IsPresent && Supers[i].IsSuspended && Supers[i].RechargeTimer.StartTime == -1
			&& Supers[i].RechargeTimer.TimeLeft == left;
	}

	SuperWeaponTypeClass Kinds[4]{};
	SuperClass Supers[4]{};
	SuperClass * Items[4];
	HouseClass Own;
	HouseClass Other;
	BuildingTypeClass PlainType;
	BuildingTypeClass GrantType;
	BuildingTypeClass UpgradeType;
	BuildingTypeClass ThirdType;
	FakeBuilding Granting;
	FakeBuilding Upgraded;
	FakeBuilding Foreign;
	FakeBuilding Limboed;
	FakeBuilding Dead;
	FakeBuilding * const All[5] = {&Granting, &Upgraded, &Foreign, &Limboed, &Dead};
	BuildingClass * BuildingItems[5];
};

void Test_Inactive(Scene & scene)
{
	scene.Reset();
	Game::IsActive = false;
	scene.Own.UpdateSuperWeaponsUnavailable();
	Check("inactive: nothing", scene.Held(0, 30) && scene.Running(1, 100) && scene.Running(2, 100)
		&& scene.Supers[3].IsPresent && !scene.Own.RecheckTechTree && Unsorted::CurrentSWType == 1);
}

void Test_Player(Scene & scene)
{
	scene.Reset();
	scene.Own.UpdateSuperWeaponsUnavailable();
	Check("player: a powered granting building lets the held weapon go on", scene.Running(0, 120));
	Check("player: an upgrade on an unpowered building holds its weapon, 20 of 50 frames gone",
		scene.Held(1, 30));
	Check("player: another house's, a limboed and a dead building grant nothing: lost",
		!scene.Supers[2].IsPresent);
	Check("player: a weapon that may not be held is passed over", scene.Supers[3].IsPresent);
	Check("player: the aimed weapon (1) changed: aimed at nothing", Unsorted::CurrentSWType == -1);
	Check("player: the superweapon tab repainted", TabClass::Instance.Tabs[1].NeedsRedraw
		&& TabClass::Instance.SidebarNeedsRedraw);
	Check("player: the tech tree rechecked", scene.Own.RecheckTechTree);

	// Again: nothing left to change.
	scene.Own.RecheckTechTree = false;
	Unsorted::CurrentSWType = 0;
	TabClass::Instance.Tabs[1].NeedsRedraw = false;
	scene.Own.UpdateSuperWeaponsUnavailable();
	Check("again: no change, no recheck", scene.Running(0, 120) && scene.Held(1, 30) && !scene.Own.RecheckTechTree
		&& Unsorted::CurrentSWType == 0 && !TabClass::Instance.Tabs[1].NeedsRedraw);
}

void Test_Power(Scene & scene)
{
	// Output below the drain (50 / 100 < 1): every weapon counts as
	// unpowered; the running one is held.
	scene.Reset();
	scene.Supers[0].IsSuspended = false;
	scene.Supers[0].RechargeTimer.StartTime = 100;
	scene.Supers[0].RechargeTimer.TimeLeft = 50;
	scene.Own.PowerOutput = 50;
	scene.Own.PowerDrain = 100;
	scene.Own.UpdateSuperWeaponsUnavailable();
	Check("low power: the powered building's weapon held", scene.Held(0, 30) && scene.Held(1, 30));

	// No output at all: unpowered without the division.
	scene.Reset();
	scene.Own.PowerOutput = 0;
	scene.Own.PowerDrain = 100;
	scene.Own.UpdateSuperWeaponsUnavailable();
	Check("no output: the held weapon stays held", scene.Held(0, 30));

	// No drain: never short of power, whatever the output.
	scene.Reset();
	scene.Own.PowerOutput = -10;
	scene.Own.PowerDrain = 0;
	scene.Own.UpdateSuperWeaponsUnavailable();
	Check("no drain: powered", scene.Running(0, 120));

	// A weapon is powered when any of its buildings is: an unpowered one
	// first, a powered one after it.
	scene.Reset();
	FakeBuilding second;
	second.Type = &scene.GrantType;
	second.Owner = &scene.Own;
	second.IsAlive = true;
	second.InLimbo = false;
	second.HasPower = true;
	scene.Granting.HasPower = false;
	BuildingClass * items[2] = {&scene.Granting, &second};
	{
		LentArray<BuildingClass *> lent(BuildingClass::Array, items, 2);
		scene.Own.UpdateSuperWeaponsUnavailable();
	}
	Check("two buildings: the second one's power counts", scene.Running(0, 120));
	scene.Granting.HasPower = false;
	items[1] = nullptr;
	{
		LentArray<BuildingClass *> lent(BuildingClass::Array, items, 1);
		scene.Supers[0].IsSuspended = false;
		scene.Own.UpdateSuperWeaponsUnavailable();
	}
	// Started at frame 120 with 30 to go; none gone yet.
	Check("the unpowered one alone: held", scene.Held(0, 30));
	Retire(second); // the destructor is real (tests/fakes.h)
}

void Test_IsPowered(Scene & scene)
{
	scene.Reset();
	scene.Kinds[1].IsPowered = false;
	Check("IsPowered: the type's flag", !scene.Supers[1].IsPowered() && scene.Supers[0].IsPowered());
	scene.Own.UpdateSuperWeaponsUnavailable();
	Check("a weapon that needs no power is not held", scene.Running(1, 100));
}

void Test_Shell(Scene & scene)
{
	scene.Reset();
	scene.Kinds[0].DisableableFromShell = true;
	Unsorted::SWAllowed = false;
	scene.Own.UpdateSuperWeaponsUnavailable();
	Check("superweapons switched off: a weapon that obeys is lost", !scene.Supers[0].IsPresent);
	Check("the others go on as usual", scene.Held(1, 30));

	scene.Reset();
	scene.Kinds[0].DisableableFromShell = true;
	scene.Own.UpdateSuperWeaponsUnavailable();
	Check("superweapons allowed: kept", scene.Running(0, 120));
}

void Test_Defeated(Scene & scene)
{
	scene.Reset();
	scene.Own.Defeated = true;
	scene.Own.UpdateSuperWeaponsUnavailable();
	bool lost = true;
	for (SuperClass const & super : scene.Supers) {
		lost = lost && !super.IsPresent;
	}
	Check("defeated: every weapon lost, the unholdable one too, the buildings not asked", lost);
	Check("defeated: rechecked", scene.Own.RecheckTechTree && Unsorted::CurrentSWType == -1);
}

void Test_OneTime(Scene & scene)
{
	scene.Reset();
	scene.Supers[2].IsOneTime = true;
	scene.Own.UpdateSuperWeaponsUnavailable();
	Check("a present one-time weapon is passed over", scene.Supers[2].IsPresent);
}

void Test_OtherPlayer(Scene & scene)
{
	// Another house is the player: the changes still count, but the
	// sidebar and the aimed weapon are the player's.
	scene.Reset();
	HouseClass::CurrentPlayer = &scene.Other;
	scene.Own.UpdateSuperWeaponsUnavailable();
	Check("not the player: changed and rechecked", scene.Running(0, 120) && !scene.Supers[2].IsPresent
		&& scene.Own.RecheckTechTree);
	Check("not the player: the aim and the sidebar left", Unsorted::CurrentSWType == 1
		&& !TabClass::Instance.Tabs[1].NeedsRedraw);

	// No player at all: a lost weapon is not counted as a change. The
	// other two have nothing to change (0 runs, 1 is held).
	scene.Reset();
	scene.Supers[0].IsSuspended = false;
	scene.Supers[0].RechargeTimer.StartTime = 100;
	scene.Supers[1].IsSuspended = true;
	HouseClass::CurrentPlayer = nullptr;
	scene.Own.UpdateSuperWeaponsUnavailable();
	Check("no player: lost, not rechecked", !scene.Supers[2].IsPresent && !scene.Own.RecheckTechTree);

	// Another tab shown: the aim is reset, no repaint.
	scene.Reset();
	TabClass::Instance.ActiveTabIndex = 0;
	scene.Own.UpdateSuperWeaponsUnavailable();
	Check("another tab: the aim reset, no repaint", Unsorted::CurrentSWType == -1
		&& !TabClass::Instance.Tabs[1].NeedsRedraw && !TabClass::Instance.SidebarNeedsRedraw);
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	static World world;
	static Scene scene;
	{
		LentArray<SuperClass *> supers(scene.Own.Supers, scene.Items, 4);
		LentArray<SuperClass *> instances(SuperClass::Array, scene.Items, 4);
		LentArray<BuildingClass *> buildings(BuildingClass::Array, scene.BuildingItems, 5);
		Test_Inactive(scene);
		Test_Player(scene);
		Test_Power(scene);
		Test_IsPowered(scene);
		Test_Shell(scene);
		Test_Defeated(scene);
		Test_OneTime(scene);
		Test_OtherPlayer(scene);
	}
	for (FakeBuilding * building : scene.All) {
		Retire(*building); // the destructor is real (tests/fakes.h)
	}
	SuperClass::ShowTimers.Clear();
	HouseClass::CurrentPlayer = nullptr;
	Unsorted::CurrentSWType = 0;
	Game::IsActive = false;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
