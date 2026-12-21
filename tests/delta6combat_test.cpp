// Library Delta 6 (Phobos 0.5): delta6combat.cpp. AircraftFiringForceScatter=
// and FiringForceScatter=, BerzerkTargeting=, Bolt.Duration=,
// EngineerRepairAmount= and BuildingRepairedSound= (the hooks in the
// aircraft's attack, GetFireError, CreateEBolt, OnFinishRepair and the
// engineer's entry are checked by the code review).

#include "w12n_common.h"
#include "fakes.h"

#include "aircrafttype/aircrafttypeclass.h"
#include "audio/vocclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "capture/capturemanagerclass.h"
#include "ebolt/ebolt.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "ini/cciniclass.h"
#include "library/delta4.h"
#include "library/delta6.h"
#include "library/library.h"
#include "saveload/classids.h"
#include "types/warheadtypeclass.h"
#include "types/weapontypeclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <initializer_list>
#include <memory>
#include <vector>

using namespace W12n;

namespace {

void Read(Library::Id id, CCINIClass & ini, std::initializer_list<TechnoTypeClass *> types,
	std::initializer_list<WeaponTypeClass *> weapons = {})
{
	Library::Clear();
	Library::Select(id);
	Library::Read_General(&ini);
	for (WeaponTypeClass * weapon : weapons) {
		Library::Read_Weapon_Type(weapon, &ini);
	}
	for (TechnoTypeClass * type : types) {
		Library::Read_Techno_Type(type, &ini);
	}
}

void TestScatter()
{
	AircraftTypeClass & quiet = *new AircraftTypeClass("D6CQUIET"); // kept
	AircraftTypeClass & loud = *new AircraftTypeClass("D6CLOUD");   // kept
	FakeAircraft quietOne;
	quietOne.Type = &quiet;
	FakeAircraft loudOne;
	loudOne.Type = &loud;
	CCINIClass ini;
	ini.WriteString("D6CQUIET", "FiringForceScatter", "no");
	auto const types = {static_cast<TechnoTypeClass *>(&quiet), static_cast<TechnoTypeClass *>(&loud)};
	Read(Library::Id::Delta5, ini, types);
	Check("Delta5: scatters", Library::Delta6::Firing_Scatters(&quietOne));
	Read(Library::Id::Delta6, ini, types);
	Check("FiringForceScatter=no: none", !Library::Delta6::Firing_Scatters(&quietOne));
	Check("[General] default yes", Library::Delta6::Firing_Scatters(&loudOne));
	ini.WriteString("General", "AircraftFiringForceScatter", "no");
	ini.WriteString("D6CLOUD", "FiringForceScatter", "yes");
	Read(Library::Id::Delta6, ini, types);
	Check("[General] no, the type's own yes", Library::Delta6::Firing_Scatters(&loudOne)
		&& !Library::Delta6::Firing_Scatters(&quietOne));
	Library::Clear();
}

void TestBerzerk()
{
	HouseTypeClass & land = *new HouseTypeClass("D6CLAND"); // kept
	HouseClass & own = *new HouseClass;   // kept
	HouseClass & enemy = *new HouseClass; // kept
	own.Type = enemy.Type = &land;
	own.ArrayIndex = 0;
	enemy.ArrayIndex = 3;
	UnitTypeClass & tank = *new UnitTypeClass("D6CTANK"); // kept
	FakeUnit mad;
	mad.Type = &tank;
	mad.Owner = &own;
	mad.Berzerk = true;
	FakeUnit friendOne;
	friendOne.Type = &tank;
	friendOne.Owner = &own;
	FakeUnit foe;
	foe.Type = &tank;
	foe.Owner = &enemy;
	CCINIClass ini;
	ini.WriteString("General", "BerzerkTargeting", "enemies");
	Read(Library::Id::Delta5, ini, {&tank});
	Check("Delta5: anyone", !Library::Delta6::Berzerk_Refuses(&mad, &friendOne));
	Read(Library::Id::Delta6, ini, {&tank});
	Check("enemies: not its own house's", Library::Delta6::Berzerk_Refuses(&mad, &friendOne));
	Check("enemies: an enemy's", !Library::Delta6::Berzerk_Refuses(&mad, &foe));
	mad.Berzerk = false;
	Check("not berserk: not asked", !Library::Delta6::Berzerk_Refuses(&mad, &friendOne));
	Library::Clear();
}

void TestBolt()
{
	WeaponTypeClass & quick = *new WeaponTypeClass("D6CQUICK"); // kept
	WeaponTypeClass & slow = *new WeaponTypeClass("D6CSLOW");   // kept
	WeaponTypeClass & none = *new WeaponTypeClass("D6CNONE");   // kept
	WeaponTypeClass & plain = *new WeaponTypeClass("D6CPLAIN"); // kept
	CCINIClass ini;
	ini.WriteString("D6CQUICK", "Bolt.Duration", "5");
	ini.WriteString("D6CSLOW", "Bolt.Duration", "40");
	ini.WriteString("D6CNONE", "Bolt.Duration", "0");
	auto const weapons = {&quick, &slow, &none, &plain};
	Read(Library::Id::Delta5, ini, {}, weapons);
	{
		EBolt bolt;
		Library::Delta6::Bolt_Duration(&bolt, &quick);
		CheckIs("Delta5: gamemd's 0x10000 (17 frames)", bolt.Lifetime, 0x10000);
	}
	Read(Library::Id::Delta6, ini, {}, weapons);
	auto frames = [](WeaponTypeClass const * weapon) {
		EBolt bolt;
		Library::Delta6::Bolt_Duration(&bolt, weapon);
		int count = 0;
		while (bolt.Lifetime != 0) {
			bolt.Lifetime >>= 1; // as Draw_And_Fade, drawn while not 0
			++count;
		}
		return count;
	};
	CheckIs("not given: 17 frames", frames(&plain), 17);
	CheckIs("Bolt.Duration=5: 5 frames", frames(&quick), 5);
	CheckIs("40: 31 at most", frames(&slow), 31);
	CheckIs("0: 1 at least", frames(&none), 1);
	Library::Clear();
}

void TestEngineer()
{
	BuildingTypeClass & depot = *new BuildingTypeClass("D6CDEPOT"); // kept
	depot.Strength = 1000;
	BuildingTypeClass & hall = *new BuildingTypeClass("D6CHALL"); // kept
	hall.Strength = 1000;
	InfantryTypeClass & fixer = *new InfantryTypeClass("D6CFIXER"); // kept
	InfantryTypeClass & helper = *new InfantryTypeClass("D6CHELPER"); // kept
	FakeBuilding depotOne;
	depotOne.Type = &depot;
	depotOne.Health = 200;
	FakeBuilding hallOne;
	hallOne.Type = &hall;
	hallOne.Health = 200;
	FakeInfantry fixerOne;
	fixerOne.Type = &fixer;
	FakeInfantry helperOne;
	helperOne.Type = &helper;
	CCINIClass ini;
	ini.WriteString("D6CDEPOT", "EngineerRepairAmount", "-50");
	ini.WriteString("D6CDEPOT", "BuildingRepairedSound", "D6CNOSUCHSOUND");
	ini.WriteString("D6CFIXER", "EngineerRepairAmount", "300");
	auto const types = {static_cast<TechnoTypeClass *>(&depot), static_cast<TechnoTypeClass *>(&hall),
		static_cast<TechnoTypeClass *>(&fixer), static_cast<TechnoTypeClass *>(&helper)};

	Read(Library::Id::Delta5, ini, types);
	Library::Delta6::Engineer_Repair(&depotOne, &helperOne);
	CheckIs("Delta5: full health", Library::Delta6::Repaired_Health(&depotOne, 1000), 1000);

	Read(Library::Id::Delta6, ini, types);
	Library::Delta6::Engineer_Repair(&depotOne, &helperOne);
	CheckIs("the building's -50: half its Strength more", Library::Delta6::Repaired_Health(&depotOne, 1000), 700);
	CheckIs("given once", Library::Delta6::Repaired_Health(&depotOne, 1000), 1000);
	Library::Delta6::Engineer_Repair(&depotOne, &fixerOne);
	CheckIs("both given: the smaller, 300", Library::Delta6::Repaired_Health(&depotOne, 1000), 500);
	Library::Delta6::Engineer_Repair(&hallOne, &fixerOne);
	CheckIs("the engineer's alone: 300", Library::Delta6::Repaired_Health(&hallOne, 1000), 500);
	Library::Delta6::Engineer_Repair(&hallOne, &helperOne);
	CheckIs("neither: full", Library::Delta6::Repaired_Health(&hallOne, 1000), 1000);
	hallOne.Health = 900;
	Library::Delta6::Engineer_Repair(&hallOne, &fixerOne);
	CheckIs("not past Strength=", Library::Delta6::Repaired_Health(&hallOne, 1000), 1000);
	Library::Delta6::Engineer_Repair(&hallOne, &fixerOne);
	CheckIs("another building's repair is not this one's", Library::Delta6::Repaired_Health(&depotOne, 1000), 1000);
	CheckIs("the building's own sound (an unknown name: -1)", Library::Delta6::Repaired_Sound(&depotOne, 7), -1);
	CheckIs("no sound of its own: [AudioVisual]'s", Library::Delta6::Repaired_Sound(&hallOne, 7), 7);
	Library::Clear();
}

void TestHolds()
{
	UnitTypeClass & tank = *new UnitTypeClass("D6CHOLD");   // kept
	UnitTypeClass & other = *new UnitTypeClass("D6CFREE"); // kept
	FakeUnit held;
	held.Type = &tank;
	FakeUnit loose;
	loose.Type = &other;
	CCINIClass ini;
	ini.WriteString("General", "NoRearm.UnderEMP", "yes");
	ini.WriteString("D6CHOLD", "NoReload.Temporal", "yes");
	ini.WriteString("D6CFREE", "NoRearm.UnderEMP", "no");
	auto const types = {static_cast<TechnoTypeClass *>(&tank), static_cast<TechnoTypeClass *>(&other)};
	auto start = [](FakeUnit & unit) {
		unit.RearmTimer.StartTime = Unsorted::CurrentFrame;
		unit.RearmTimer.TimeLeft = 30;
		unit.ReloadTimer.StartTime = Unsorted::CurrentFrame;
		unit.ReloadTimer.TimeLeft = 40;
	};
	int const frame = Unsorted::CurrentFrame;
	Read(Library::Id::Delta5, ini, types);
	start(held);
	held.EMPLockRemaining = 50;
	Library::Delta6::Hold_Timers(&held);
	Check("Delta5: the rearm runs", held.RearmTimer.StartTime == frame);
	Read(Library::Id::Delta6, ini, types);
	Library::Delta6::Hold_Timers(&held);
	Check("under EMP, [General] NoRearm.UnderEMP=yes: the rearm held a frame",
		held.RearmTimer.StartTime == frame + 1 && held.ReloadTimer.StartTime == frame);
	start(loose);
	loose.EMPLockRemaining = 50;
	Library::Delta6::Hold_Timers(&loose);
	Check("the type's own no: runs", loose.RearmTimer.StartTime == frame);
	held.EMPLockRemaining = 0;
	start(held);
	int warp = 0;
	held.TemporalTargetingMe = reinterpret_cast<TemporalClass *>(&warp); // only asked for null
	Library::Delta6::Hold_Timers(&held);
	Check("held by a temporal weapon, the type's NoReload.Temporal=yes: the reload held",
		held.ReloadTimer.StartTime == frame + 1 && held.RearmTimer.StartTime == frame);
	held.TemporalTargetingMe = nullptr;
	start(held);
	Library::Delta6::Hold_Timers(&held);
	Check("neither: both run", held.ReloadTimer.StartTime == frame && held.RearmTimer.StartTime == frame);
	held.EMPLockRemaining = 50;
	held.RearmTimer.TimeLeft = 0;
	Library::Delta6::Hold_Timers(&held);
	Check("a timer with no time left is left alone", held.RearmTimer.StartTime == frame);
	held.EMPLockRemaining = 0;
	loose.EMPLockRemaining = 0;
	Library::Clear();
}

void TestThreatDelay()
{
	HouseTypeClass & land = *new HouseTypeClass("D6CTLAND"); // kept
	HouseClass & victimHouse = *new HouseClass; // kept
	HouseClass & friendHouse = *new HouseClass; // kept
	HouseClass & yuri = *new HouseClass;        // kept
	victimHouse.Type = friendHouse.Type = yuri.Type = &land;
	victimHouse.ArrayIndex = 4;
	friendHouse.ArrayIndex = 5;
	yuri.ArrayIndex = 6;
	victimHouse.Allies = 1u << 5;
	friendHouse.Allies = 1u << 4;
	UnitTypeClass & tank = *new UnitTypeClass("D6CTTANK"); // kept
	FakeUnit master;
	master.Type = &tank;
	master.Owner = &yuri;
	FakeUnit victim;
	victim.Type = &tank;
	victim.Owner = &yuri; // taken
	victim.MindControlledBy = &master;
	FakeUnit former;
	former.Type = &tank;
	former.Owner = &victimHouse;
	FakeUnit ally;
	ally.Type = &tank;
	ally.Owner = &friendHouse;
	FakeUnit third;
	third.Type = &tank;
	HouseClass & other = *new HouseClass; // kept
	other.Type = &land;
	other.ArrayIndex = 7;
	third.Owner = &other;
	WarheadTypeClass & psi = *new WarheadTypeClass("D6CTPSI");   // kept
	WarheadTypeClass & quick = *new WarheadTypeClass("D6CTFAST"); // kept
	CCINIClass ini;
	ini.WriteString("General", "MindControl.ThreatDelay", "30");
	ini.WriteString("D6CTFAST", "MindControl.ThreatDelay", "0");
	auto read = [&](Library::Id id) {
		Library::Clear();
		Library::Select(id);
		Library::Read_General(&ini);
		Library::Read_Warhead_Type(&psi, &ini);
		Library::Read_Warhead_Type(&quick, &ini);
	};
	int const now = Unsorted::CurrentFrame;
	read(Library::Id::Delta5);
	Library::Delta6::Note_Captured(&victim, &psi, &victimHouse);
	Check("Delta5: targeted", !Library::Delta6::Threat_Delayed(&former, &victim));
	read(Library::Id::Delta6);
	Library::Delta6::Note_Captured(&victim, &psi, &victimHouse);
	Check("its former owner leaves it", Library::Delta6::Threat_Delayed(&former, &victim));
	Check("... and its ally", Library::Delta6::Threat_Delayed(&ally, &victim));
	Check("another house does not", !Library::Delta6::Threat_Delayed(&third, &victim));
	Unsorted::CurrentFrame = now + 29;
	Check("29 frames on: still", Library::Delta6::Threat_Delayed(&former, &victim));
	Unsorted::CurrentFrame = now + 30;
	Check("30 frames on: over", !Library::Delta6::Threat_Delayed(&former, &victim));
	Unsorted::CurrentFrame = now;
	Library::Delta6::Note_Captured(&victim, &quick, &victimHouse);
	Check("the warhead's own 0: none", !Library::Delta6::Threat_Delayed(&former, &victim));
	victim.MindControlledBy = nullptr;
	Library::Delta6::Note_Captured(&victim, &psi, &victimHouse);
	Check("held by no controller (permanent): none", !Library::Delta6::Threat_Delayed(&former, &victim));
	Library::Clear();
}

void TestRecount()
{
	UnitTypeClass & tank = *new UnitTypeClass("D6CRTANK"); // kept
	UnitTypeClass & stubborn = *new UnitTypeClass("D6CRSTUB"); // kept
	WeaponTypeClass & cannon = *new WeaponTypeClass("D6CRGUN"); // kept
	cannon.ROF = 50;
	WeaponTypeClass & mg = *new WeaponTypeClass("D6CRMG"); // kept
	mg.ROF = 10;
	FakeUnit unit;
	unit.Type = &tank;
	FakeUnit other;
	other.Type = &stubborn;
	FakeUnit foe;
	foe.Type = &tank;
	CCINIClass ini;
	ini.WriteString("General", "RecountBurst", "yes");
	ini.WriteString("D6CRSTUB", "RecountBurst", "no");
	auto const types = {static_cast<TechnoTypeClass *>(&tank), static_cast<TechnoTypeClass *>(&stubborn)};
	Read(Library::Id::Delta5, ini, types);
	Library::Delta6::Recount_Burst(&unit, &cannon);
	unit.CurrentBurstIndex = 2;
	Library::Delta6::Recount_Burst(&unit, &mg);
	CheckIs("Delta5: the count goes on", unit.CurrentBurstIndex, 2);
	Read(Library::Id::Delta6, ini, types);
	Library::Delta6::Recount_Burst(&unit, &cannon);
	unit.CurrentBurstIndex = 2;
	Library::Delta6::Recount_Burst(&unit, &cannon);
	CheckIs("the same weapon: goes on", unit.CurrentBurstIndex, 2);
	Library::Delta6::Recount_Burst(&unit, &mg);
	CheckIs("another weapon: from its first shot", unit.CurrentBurstIndex, 0);
	Library::Delta6::Recount_Burst(&other, &cannon);
	other.CurrentBurstIndex = 3;
	Library::Delta6::Recount_Burst(&other, &mg);
	CheckIs("the type's own no: goes on", other.CurrentBurstIndex, 3);

	// Without a target for longer than the larger of ROF= (10 here) and 30.
	int const now = Unsorted::CurrentFrame;
	unit.CurrentBurstIndex = 1;
	unit.Target = nullptr;
	Library::Delta6::Burst_Idle(&unit); // the target went now
	Unsorted::CurrentFrame = now + 30;
	Library::Delta6::Burst_Idle(&unit);
	CheckIs("30 frames without one: goes on", unit.CurrentBurstIndex, 1);
	Unsorted::CurrentFrame = now + 31;
	Library::Delta6::Burst_Idle(&unit);
	CheckIs("31: over", unit.CurrentBurstIndex, 0);
	Library::Delta6::Recount_Burst(&unit, &cannon); // ROF 50 now
	unit.CurrentBurstIndex = 1;
	unit.Target = &foe;
	Library::Delta6::Burst_Idle(&unit);
	unit.Target = nullptr;
	Library::Delta6::Burst_Idle(&unit);
	Unsorted::CurrentFrame = now + 31 + 50;
	Library::Delta6::Burst_Idle(&unit);
	CheckIs("ROF 50: 50 frames without one goes on", unit.CurrentBurstIndex, 1);
	Unsorted::CurrentFrame = now + 31 + 51;
	Library::Delta6::Burst_Idle(&unit);
	CheckIs("... 51: over", unit.CurrentBurstIndex, 0);
	Unsorted::CurrentFrame = now;
	Library::Clear();
}

void TestRateDown()
{
	UnitTypeClass & gun = *new UnitTypeClass("D6CGGUN"); // kept
	gun.IsGattling = true;
	UnitTypeClass & plain = *new UnitTypeClass("D6CGPLAIN"); // kept
	plain.IsGattling = true;
	FakeUnit spinner;
	spinner.Type = &gun;
	FakeUnit other;
	other.Type = &plain;
	FakeUnit first;
	first.Type = &plain;
	FakeUnit second;
	second.Type = &plain;
	CCINIClass ini;
	ini.WriteString("D6CGGUN", "RateDown.Delay", "10");
	ini.WriteString("D6CGGUN", "RateDown.Reset", "yes");
	ini.WriteString("D6CGGUN", "RateDown.Cover.Value", "7");
	ini.WriteString("D6CGGUN", "RateDown.Cover.AmmoBelow", "2");
	auto const types = {static_cast<TechnoTypeClass *>(&gun), static_cast<TechnoTypeClass *>(&plain)};
	int const now = Unsorted::CurrentFrame;
	Read(Library::Id::Delta5, ini, types);
	CheckIs("Delta5: RateDown=", Library::Delta6::Rate_Down(&spinner, 3), 3);
	Read(Library::Id::Delta6, ini, types);
	CheckIs("no keys: RateDown=", Library::Delta6::Rate_Down(&other, 3), 3);
	spinner.Target = &first;
	spinner.Ammo = 5;
	Library::Delta6::Rate_Up(&spinner);
	spinner.GattlingValue = 40;
	spinner.CurrentGattlingStage = 1;
	Check("the delay: held", Library::Delta6::Rate_Down(&spinner, 3) == Library::Delta6::RateHold);
	Unsorted::CurrentFrame = now + 9;
	Check("9 frames on: held", Library::Delta6::Rate_Down(&spinner, 3) == Library::Delta6::RateHold);
	Unsorted::CurrentFrame = now + 10;
	CheckIs("10: RateDown=", Library::Delta6::Rate_Down(&spinner, 3), 3);
	spinner.Ammo = 1;
	CheckIs("ammo below 2: the cover's 7", Library::Delta6::Rate_Down(&spinner, 3), 7);
	CheckIs("... the value kept with a target", spinner.GattlingValue, 40);
	Library::Delta6::Rate_Up(&spinner);
	Unsorted::CurrentFrame = now + 11;
	Check("gone up again: the delay anew", Library::Delta6::Rate_Down(&spinner, 3) == Library::Delta6::RateHold);
	spinner.Target = nullptr;
	Library::Delta6::Rate_Down(&spinner, 3);
	Check("Reset=yes, no target: nothing at once", spinner.GattlingValue == 0 && spinner.CurrentGattlingStage == 0);
	spinner.Target = &first;
	Library::Delta6::Rate_Up(&spinner);
	spinner.GattlingValue = 40;
	spinner.CurrentGattlingStage = 1;
	Library::Delta6::Rate_Up(&spinner);
	CheckIs("the same target: kept", spinner.GattlingValue, 40);
	spinner.Target = &second;
	Library::Delta6::Rate_Up(&spinner);
	Check("another target: nothing", spinner.GattlingValue == 0 && spinner.CurrentGattlingStage == 0);
	spinner.Target = nullptr;
	Unsorted::CurrentFrame = now;
	Library::Clear();
}

// Bolt.FollowFLH= (Follow_Bolt, Bolt_Source, Bolt_Gone, Drop_Followed;
// the calls in FireEBolt, EBolt::DrawAll and the two destructors are
// checked by the code review).
void TestFollowFLH()
{
	WeaponTypeClass & follows = *new WeaponTypeClass("D6CFOLLOW"); // kept
	WeaponTypeClass & stays = *new WeaponTypeClass("D6CSTAY");     // kept
	WeaponTypeClass & plain = *new WeaponTypeClass("D6CFPLAIN");   // kept
	CCINIClass ini;
	ini.WriteString("D6CFOLLOW", "Bolt.FollowFLH", "yes");
	ini.WriteString("D6CSTAY", "Bolt.FollowFLH", "no");
	auto const weapons = {&follows, &stays, &plain};
	FakeInfantry soldier;
	soldier.IsAlive = true;
	soldier.Location = CoordStruct{1000, 2000, 30};
	FakeUnit tesla;
	tesla.IsAlive = true;
	tesla.InLimbo = false;
	CoordStruct where{0, 0, 0};

	Read(Library::Id::Delta5, ini, {}, weapons);
	{
		EBolt bolt;
		Library::Delta6::Follow_Bolt(&soldier, &bolt, 0, &follows);
		Check("Delta5: a soldier's bolt stays", !Library::Delta6::Bolt_Source(&bolt, &where));
	}

	Read(Library::Id::Delta6, ini, {}, weapons);
	{
		EBolt bolt;
		Library::Delta6::Follow_Bolt(&soldier, &bolt, 1, &follows);
		Check("yes: a soldier's bolt follows", Library::Delta6::Bolt_Source(&bolt, &where)
			&& where.X == 1000 && where.Y == 2000 && where.Z == 30);
		soldier.Location = CoordStruct{1500, 2000, 30};
		Check("... where it is now", Library::Delta6::Bolt_Source(&bolt, &where) && where.X == 1500);
		soldier.IsAlive = false;
		Check("... not once it is dead", !Library::Delta6::Bolt_Source(&bolt, &where));
		soldier.IsAlive = true;
		Library::Delta6::Drop_Followed(&soldier);
		Check("the soldier gone: forgotten", !Library::Delta6::Bolt_Source(&bolt, &where));
		Library::Delta6::Follow_Bolt(&soldier, &bolt, 1, &plain);
		Check("not given: the soldier's stays (gamemd)", !Library::Delta6::Bolt_Source(&bolt, &where));
		Library::Delta6::Follow_Bolt(&soldier, &bolt, 1, &follows);
	}
	{
		EBolt later;
		Check("a bolt gone: forgotten", !Library::Delta6::Bolt_Source(&later, &where));
	}
	EBolt * first = new EBolt;
	tesla.ElectricBolt = first;
	first->SetOwner(&tesla, 0);
	EBolt * second = new EBolt;
	Library::Delta4::Own_Bolt(&tesla, second, 1);
	Library::Delta6::Follow_Bolt(&tesla, second, 1, &stays);
	Check("no: Delta 4's second bolt let go", second->Owner == nullptr);
	Check("... the vehicle's own kept", tesla.ElectricBolt == first && first->Owner == &tesla);
	Library::Delta6::Follow_Bolt(&tesla, first, 0, &follows);
	Check("yes: a vehicle's left to gamemd", first->Owner == &tesla
		&& !Library::Delta6::Bolt_Source(first, &where));
	Library::Delta6::Follow_Bolt(&tesla, first, 0, &stays);
	Check("no: the vehicle's own let go", first->Owner == nullptr && tesla.ElectricBolt == nullptr);
	delete second;
	delete first;
	Library::Clear();
}

// MindControl.IgnoreSize=, MindControlSize= through CaptureManagerClass::
// CanCapture, and Make_Room (its call in CaptureUnit is checked by the code
// review).
void TestControlSize()
{
	HouseTypeClass & country = *new HouseTypeClass; // kept
	auto masters = std::make_unique<HouseClass>();
	masters->Type = &country;
	masters->ArrayIndex = 0;
	auto victims = std::make_unique<HouseClass>();
	victims->Type = &country;
	victims->ArrayIndex = 1;
	InfantryTypeClass & yuri = *new InfantryTypeClass("D6CSYURI");   // kept
	InfantryTypeClass & keen = *new InfantryTypeClass("D6CSKEEN");   // kept
	UnitTypeClass & heavy = *new UnitTypeClass("D6CSHEAVY");         // kept
	UnitTypeClass & light = *new UnitTypeClass("D6CSLIGHT");         // kept
	UnitTypeClass & huge = *new UnitTypeClass("D6CSHUGE");           // kept
	CCINIClass ini;
	ini.WriteString("General", "MindControl.IgnoreSize", "no");
	ini.WriteString("D6CSKEEN", "MindControl.IgnoreSize", "yes");
	ini.WriteString("D6CSKEEN", "MultiMindControl.ReleaseVictim", "yes");
	ini.WriteString("D6CSHEAVY", "MindControlSize", "2");
	ini.WriteString("D6CSHUGE", "MindControlSize", "4");
	auto read = [&](Library::Id id) {
		Library::Clear();
		Library::Select(id);
		Library::Read_General(&ini);
		for (TechnoTypeClass * type : std::initializer_list<TechnoTypeClass *>{&yuri, &keen, &heavy, &light, &huge}) {
			Library::Read_Techno_Type(type, &ini);
		}
	};
	FakeInfantry master;
	master.Type = &yuri;
	master.Owner = masters.get();
	master.IsAlive = true;
	CaptureManagerClass manager(&master, 3, false);
	master.CaptureManager = &manager;
	auto make = [&](FakeUnit & unit, UnitTypeClass & type) {
		unit.Type = &type;
		unit.Owner = victims.get();
		unit.IsAlive = true;
		unit.IsOnMap = true;
		unit.InLimbo = false;
	};
	FakeUnit held;
	make(held, heavy);
	FakeUnit next;
	make(next, heavy);
	FakeUnit small;
	make(small, light);
	FakeUnit giant;
	make(giant, huge);
	ControlNode * const node = new ControlNode;
	node->Unit = &held;
	node->OriginalOwner = victims.get();
	manager.ControlNodes.AddItem(node);
	held.MindControlledBy = &master;
	held.Owner = masters.get();

	read(Library::Id::Delta5);
	Check("Delta5: one of three held, another heavy taken", manager.CanCapture(&next));
	read(Library::Id::Delta6);
	Check("sizes: 2 held, a 2 does not fit in 3", !manager.CanCapture(&next));
	Check("sizes: a 1 fits", manager.CanCapture(&small));
	Check("sizes: a 4 never fits in 3", !manager.CanCapture(&giant));
	master.Type = &keen;
	Check("the controller's IgnoreSize=yes: the heavy taken", manager.CanCapture(&next));
	ini.WriteString("D6CSKEEN", "MindControl.IgnoreSize", "no");
	read(Library::Id::Delta6);
	Check("releasing: the heavy may be taken", manager.CanCapture(&next));
	Library::Delta6::Make_Room(&manager, &small);
	Check("releasing, a 1: room already, none freed", manager.ControlNodes.Count == 1);
	Library::Delta6::Make_Room(&manager, &next);
	Check("releasing, a 2: the first freed", manager.ControlNodes.Count == 0 && held.MindControlledBy == nullptr);
	master.CaptureManager = nullptr;
	Library::Clear();
}

// RemoveMindControl.Silent= ([AudioVisual]'s and a warhead's) and
// MindControl.Permanent.ReplaceSilent=: Clear_Silent by the case; through
// Free_Controlled the unit freed (the hush asked by FreeUnit's sound is
// checked by the code review: the test has no audio).
void TestSilentClear()
{
	HouseTypeClass & country = *new HouseTypeClass; // kept
	auto masters = std::make_unique<HouseClass>();
	masters->Type = &country;
	masters->ArrayIndex = 0;
	auto victims = std::make_unique<HouseClass>();
	victims->Type = &country;
	victims->ArrayIndex = 1;
	InfantryTypeClass & yuri = *new InfantryTypeClass("D6CQYURI"); // kept
	UnitTypeClass & tank = *new UnitTypeClass("D6CQTANK");         // kept
	WarheadTypeClass & loud = *new WarheadTypeClass("D6CQLOUD");   // kept
	WarheadTypeClass & quiet = *new WarheadTypeClass("D6CQQUIET"); // kept
	WarheadTypeClass & plain = *new WarheadTypeClass("D6CQPLAIN"); // kept
	CCINIClass ini;
	ini.WriteString("D6CQLOUD", "RemoveMindControl.Silent", "no");
	ini.WriteString("D6CQQUIET", "RemoveMindControl.Silent", "yes");
	auto read = [&](Library::Id id) {
		Library::Clear();
		Library::Select(id);
		Library::Read_General(&ini);
		for (WarheadTypeClass * warhead : {&loud, &quiet, &plain}) {
			Library::Read_Warhead_Type(warhead, &ini);
		}
	};
	using Library::Delta6::Clear_Silent;
	read(Library::Id::Delta5);
	Check("Delta5: never silent", !Clear_Silent(&quiet, false) && !Clear_Silent(&quiet, true));
	read(Library::Id::Delta6);
	Check("defaults: not silent", !Clear_Silent(&plain, false) && !Clear_Silent(&plain, true));
	Check("the warhead's yes, both cases", Clear_Silent(&quiet, false) && Clear_Silent(&quiet, true));
	ini.WriteString("AudioVisual", "RemoveMindControl.Silent", "yes");
	read(Library::Id::Delta6);
	Check("[AudioVisual] RemoveMindControl.Silent: the removal only", Clear_Silent(&plain, false)
		&& !Clear_Silent(&plain, true));
	Check("the warhead's no over it", !Clear_Silent(&loud, false));
	ini.WriteString("AudioVisual", "MindControl.Permanent.ReplaceSilent", "yes");
	read(Library::Id::Delta6);
	Check("[AudioVisual] MindControl.Permanent.ReplaceSilent: the replacing", Clear_Silent(&plain, true)
		&& !Clear_Silent(&loud, true) && Clear_Silent(nullptr, false));

	FakeInfantry master;
	master.Type = &yuri;
	master.Owner = masters.get();
	master.IsAlive = true;
	CaptureManagerClass manager(&master, 3, false);
	master.CaptureManager = &manager;
	FakeUnit held;
	held.Type = &tank;
	held.Owner = masters.get();
	held.IsAlive = true;
	held.IsOnMap = true;
	held.InLimbo = false;
	ControlNode * const node = new ControlNode;
	node->Unit = &held;
	node->OriginalOwner = victims.get();
	manager.ControlNodes.AddItem(node);
	held.MindControlledBy = &master;
	Library::Delta6::Free_Controlled(&held, &quiet, false);
	Check("Free_Controlled: freed, its owner back, the hush over", manager.ControlNodes.Count == 0
		&& held.MindControlledBy == nullptr && held.LastOwningHouseSet == victims.get()
		&& !Library::Delta6::Mind_Clear_Hushed());
	master.CaptureManager = nullptr;
	Library::Clear();
}

// [AudioVisual] LeptonMindControlOffset=, MindControlRingOffset=: the
// default of a type without its own (kept across a second INI).
void TestControlOffsets()
{
	UnitTypeClass & bare = *new UnitTypeClass("D6COBARE"); // kept
	UnitTypeClass & own = *new UnitTypeClass("D6COOWN");   // kept
	CCINIClass rules;
	rules.WriteString("AudioVisual", "LeptonMindControlOffset", "33");
	rules.WriteString("AudioVisual", "MindControlRingOffset", "44");
	rules.WriteString("D6COOWN", "LeptonMindControlOffset", "10");
	rules.WriteString("D6COOWN", "MindControlRingOffset", "20");
	CCINIClass map;
	map.WriteString("D6COOWN", "Strength", "50");
	auto read = [&](Library::Id id) {
		Library::Clear();
		Library::Select(id);
		Library::Read_General(&rules);
		Library::Read_Techno_Type(&bare, &rules);
		Library::Read_Techno_Type(&own, &rules);
		Library::Read_Techno_Type(&own, &map);
	};
	using Library::Delta6::Lepton_Offset;
	using Library::Delta6::Ring_Offset;
	read(Library::Id::Delta5);
	Check("Delta5: the type's fields", Lepton_Offset(&bare, 70) == 70 && Ring_Offset(&bare, 140) == 140);
	read(Library::Id::Delta6);
	Check("no own keys: [AudioVisual]'s", Lepton_Offset(&bare, 70) == 33 && Ring_Offset(&bare, 140) == 44);
	Check("its own (from the rules, a map after): its field", Lepton_Offset(&own, 10) == 10
		&& Ring_Offset(&own, 20) == 20);
	CCINIClass none;
	Library::Clear();
	Library::Select(Library::Id::Delta6);
	Library::Read_General(&none);
	Library::Read_Techno_Type(&bare, &none);
	Check("no [AudioVisual] keys: the field", Lepton_Offset(&bare, 70) == 70 && Ring_Offset(&bare, 140) == 140);
	Library::Clear();
}

// CrashSpin.Multiplier= on a Locomotor=Fly type: the crash's rocking
// scaled; not for other locomotors, not before Delta 6.
void TestCrashSpin()
{
	UnitTypeClass & copter = *new UnitTypeClass("D6CCCOPT"); // kept
	UnitTypeClass & tank = *new UnitTypeClass("D6CCTANK");   // kept
	copter.Locomotor = ClassIds::FlyLocomotion;
	CCINIClass ini;
	ini.WriteString("D6CCCOPT", "CrashSpin.Multiplier", "0.5");
	ini.WriteString("D6CCTANK", "CrashSpin.Multiplier", "0.5");
	FakeUnit flier;
	flier.Type = &copter;
	FakeUnit driver;
	driver.Type = &tank;
	auto spin = [&](Library::Id id, FakeUnit & unit) {
		Library::Clear();
		Library::Select(id);
		Library::Read_Techno_Type(&copter, &ini);
		Library::Read_Techno_Type(&tank, &ini);
		unit.RockingSidewaysPerFrame = 0.2f;
		unit.RockingForwardsPerFrame = -0.08f;
		Library::Delta6::Crash_Spin(&unit);
	};
	spin(Library::Id::Delta5, flier);
	Check("Delta5: as drawn", flier.RockingSidewaysPerFrame == 0.2f && flier.RockingForwardsPerFrame == -0.08f);
	spin(Library::Id::Delta6, flier);
	Check("Fly, 0.5: halved", flier.RockingSidewaysPerFrame == 0.1f && flier.RockingForwardsPerFrame == -0.04f);
	spin(Library::Id::Delta6, driver);
	Check("not Fly: as drawn", driver.RockingSidewaysPerFrame == 0.2f && driver.RockingForwardsPerFrame == -0.08f);
	copter.Locomotor = ClassID{};
	Library::Clear();
}

} // namespace

struct KillShot
{
	WeaponTypeClass * Weapon;
	CoordStruct Where;
	TechnoClass * Firer;
	HouseClass * House;
};
std::vector<KillShot> killShots;

void RecordKill(WeaponTypeClass * weapon, CoordStruct const & where, TechnoClass * firer, HouseClass * house)
{
	killShots.push_back(KillShot{weapon, where, firer, house});
}

bool Same(CoordStruct const & a, CoordStruct const & b)
{
	return a.X == b.X && a.Y == b.Y && a.Z == b.Z;
}

// Delta 6 KillWeapon= (Phobos 0.5): the warhead's kill sets off its
// weapons, by the house and kind lists; SuppressKillWeapons=.
void TestKillWeapon()
{
	HouseTypeClass & country = *new HouseTypeClass; // kept
	auto killers = std::make_unique<HouseClass>();
	killers->Type = &country;
	killers->ArrayIndex = 0;
	auto victims = std::make_unique<HouseClass>();
	victims->Type = &country;
	victims->ArrayIndex = 1;
	WarheadTypeClass * const head = new WarheadTypeClass("D6KWHEAD");   // kept
	WarheadTypeClass * const boom = new WarheadTypeClass("D6KWBOOM");   // kept
	WeaponTypeClass * const there = new WeaponTypeClass("D6KWTHERE");   // kept
	WeaponTypeClass * const back = new WeaponTypeClass("D6KWBACK");     // kept
	there->Warhead = boom;
	there->Damage = 50;
	back->Warhead = boom;
	UnitTypeClass & tankType = *new UnitTypeClass("D6KWTANK");          // kept
	InfantryTypeClass & manType = *new InfantryTypeClass("D6KWMAN");    // kept
	InfantryTypeClass & quietType = *new InfantryTypeClass("D6KWQUIET"); // kept
	CCINIClass ini;
	ini.WriteString("D6KWHEAD", "KillWeapon", "D6KWTHERE");
	ini.WriteString("D6KWHEAD", "KillWeapon.OnFirer", "D6KWBACK");
	ini.WriteString("D6KWHEAD", "KillWeapon.AffectsHouse", "enemies");
	ini.WriteString("D6KWHEAD", "KillWeapon.OnFirer.AffectsTarget", "infantry");
	ini.WriteString("D6KWQUIET", "SuppressKillWeapons", "yes");
	ini.WriteString("D6KWQUIET", "SuppressKillWeapons.Types", "D6KWBACK");
	auto read = [&](Library::Id id) {
		Read(id, ini, {&tankType, &manType, &quietType});
		Library::Read_Warhead_Type(head, &ini);
	};
	auto const saved = Library::Delta6::Kill_Detonation;
	Library::Delta6::Kill_Detonation = &RecordKill;
	FakeUnit killer;
	killer.Type = &tankType;
	killer.Owner = killers.get();
	killer.IsAlive = true;
	killer.Location = CoordStruct{100, 200, 0};
	FakeUnit tank;
	tank.Type = &tankType;
	tank.Owner = victims.get();
	tank.Location = CoordStruct{300, 400, 0};
	FakeInfantry man;
	man.Type = &manType;
	man.Owner = victims.get();
	man.Location = CoordStruct{500, 600, 0};
	FakeInfantry quiet;
	quiet.Type = &quietType;
	quiet.Owner = victims.get();
	CoordStruct tankAt;
	tank.GetCoords(&tankAt);
	CoordStruct killerAt;
	killer.GetCoords(&killerAt);

	read(Library::Id::Delta5);
	Library::Delta6::Kill_Weapons(&tank, &killer, head, killers.get());
	CheckIs("Delta5: nothing", static_cast<int>(killShots.size()), 0);

	read(Library::Id::Delta6);
	Library::Delta6::Kill_Weapons(&tank, &killer, head, killers.get());
	Check("an enemy vehicle: KillWeapon at it, the killer firing; OnFirer only for infantry", killShots.size() == 1
		&& killShots[0].Weapon == there && Same(killShots[0].Where, tankAt) && killShots[0].Firer == &killer
		&& killShots[0].House == killers.get());
	killShots.clear();
	Library::Delta6::Kill_Weapons(&man, &killer, head, killers.get());
	Check("an enemy soldier: both, OnFirer at the killer", killShots.size() == 2 && killShots[0].Weapon == there
		&& killShots[1].Weapon == back && Same(killShots[1].Where, killerAt) && killShots[1].Firer == &killer);
	killShots.clear();
	man.Owner = killers.get();
	Library::Delta6::Kill_Weapons(&man, &killer, head, killers.get());
	Check("one of its own: not KillWeapon (enemies), OnFirer (all)", killShots.size() == 1
		&& killShots[0].Weapon == back);
	killShots.clear();
	Library::Delta6::Kill_Weapons(&man, nullptr, head, victims.get());
	Check("no techno killing: KillWeapon whatever the lists, not OnFirer", killShots.size() == 1
		&& killShots[0].Weapon == there && killShots[0].Firer == nullptr && killShots[0].House == victims.get());
	killShots.clear();
	killer.IsAlive = false;
	man.Owner = victims.get();
	Library::Delta6::Kill_Weapons(&man, &killer, head, killers.get());
	Check("a dead killer: not OnFirer", killShots.size() == 1 && killShots[0].Weapon == there);
	killShots.clear();
	killer.IsAlive = true;
	Library::Delta6::Kill_Weapons(&quiet, &killer, head, killers.get());
	Check("SuppressKillWeapons.Types=: only that one held", killShots.size() == 1 && killShots[0].Weapon == there);
	killShots.clear();
	ini.WriteString("D6KWQUIET", "SuppressKillWeapons.Types", "");
	read(Library::Id::Delta6);
	Library::Delta6::Kill_Weapons(&quiet, &killer, head, killers.get());
	CheckIs("SuppressKillWeapons=yes: none", static_cast<int>(killShots.size()), 0);
	Library::Delta6::Kill_Weapons(&tank, &killer, boom, killers.get());
	CheckIs("another warhead: none", static_cast<int>(killShots.size()), 0);

	Library::Delta6::Kill_Detonation = saved;
	Library::Clear();
}

int main()
{
	static World world;
	TestScatter();
	TestBerzerk();
	TestBolt();
	TestEngineer();
	TestHolds();
	TestThreatDelay();
	TestControlSize();
	TestSilentClear();
	TestControlOffsets();
	TestCrashSpin();
	TestRecount();
	TestRateDown();
	TestFollowFLH();
	TestKillWeapon();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
