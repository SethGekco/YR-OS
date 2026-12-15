// VERIFIES 0x4D7330
// VERIFIES 0x4DBED0
// VERIFIES 0x4DED70
// FootClass's ReceiveDamage, SetOwningHouse and GetImage (slots 91, 245
// and 27; wave 13b, lower range), run by their qualified names on the
// wave 10a ground. Expected values by hand from the disassembly; the
// damage itself is TechnoClass's and ObjectClass's converted bodies with
// the defenses ignored (the health taken is the damage), and the owner
// change is TechnoClass's body on a soldier in limbo (as in
// w11a_owner_test).
#include "w12n_common.h"
#include "w12a_typerules.h"
#include "ini/cciniclass.h"
#include "library/library.h"

#include "housetype/housetypeclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "mission/missioncontrolclass.h"
#include "parasite/parasiteclass.h"
#include "runtime/fixes.h"
#include "team/teamclass.h"
#include "team/teamtypeclass.h"
#include "types/warheadtypeclass.h"

#include <cstdio>
#include <vector>

using namespace W12n;

namespace {

World * world = nullptr;

struct Houses
{
	HouseTypeClass Country;
	HouseClass House;
	HouseClass Enemy;
	Houses()
	{
		House.Type = &Country;
		House.ArrayIndex = 0;
		Enemy.Type = &Country;
		Enemy.ArrayIndex = 1;
	}
};

void TestReceiveDamage(Houses & h)
{
	RulesClass & rules = *RulesClass::Instance;
	rules.MaxDamage = 10000;
	rules.ConditionYellow = 0.5;
	rules.ConditionRed = 0.25;
	MissionControlClass & guard = MissionControlClass::Array[static_cast<int>(Mission::Guard)];
	MissionControlClass const savedGuard = guard;
	guard.Scatter = false;
	guard.Retaliate = false;
	guard.NoThreat = false;
	guard.Zombie = false;

	UnitTypeClass type;
	type.Strength = 200;
	WarheadTypeClass warhead;
	for (double & verses : warhead.Verses) {
		verses = 1.0;
	}
	warhead.AffectsAllies = true;
	FakeUnit tank;
	tank.Type = &type;
	tank.Owner = &h.House;
	UnitTypeClass enemyType;
	enemyType.Strength = 100;
	FakeUnit enemy;
	enemy.Type = &enemyType;
	enemy.Owner = &h.Enemy;
	Place(enemy, Centre(9, 9));
	auto ready = [&]() {
		Place(tank, Centre(5, 5));
		tank.Health = 200;
		tank.CurrentMission = Mission::Guard;
		tank.EnterIdles = 0;
		tank.Team = nullptr;
		tank.ParasiteEatingMe = nullptr;
		enemy.TargetsSet = 0;
	};
	auto hit = [&](int damage, ObjectClass * attacker) {
		return tank.FootClass::ReceiveDamage(&damage, 0, &warhead, attacker, true, false, nullptr);
	};

	// Hit by an enemy: the health taken; nothing else on Guard.
	ready();
	Check("hit: unchanged", hit(50, &enemy) == DamageState::Unchanged && tank.Health == 150);
	Check("hit: no idle", tank.EnterIdles == 0);
	// A mission that takes no threat: idle (false, true).
	ready();
	guard.NoThreat = true;
	Check("no threat: unchanged", hit(50, &enemy) == DamageState::Unchanged);
	Check("no threat: idle", tank.EnterIdles == 1 && !tank.LastEnterIdleInitial && tank.LastEnterIdleUnused);
	// Not a zombie's; not without an attacker; not when unaffected or
	// killed.
	ready();
	guard.Zombie = true;
	hit(50, &enemy);
	Check("no threat, zombie: no idle", tank.EnterIdles == 0);
	guard.Zombie = false;
	ready();
	hit(50, nullptr);
	Check("no threat, no attacker: no idle", tank.EnterIdles == 0 && tank.Health == 150);
	// No damage: unaffected (no health would be NowDead: TechnoClass's
	// body answers that for Health 0).
	ready();
	Check("no damage: unaffected", hit(0, &enemy) == DamageState::Unaffected && tank.EnterIdles == 0);

	// A team member tells its team (not moving: it regroups) and does not
	// idle.
	TeamTypeClass teamType;
	TeamClass team;
	team.Type = &teamType;
	ready();
	tank.Team = &team;
	team.IsMoving = false;
	team.NeedsReGrouping = false;
	team.IsReforming = false;
	Check("team: unchanged", hit(50, &enemy) == DamageState::Unchanged);
	Check("team: told, regrouping", team.NeedsReGrouping && team.IsReforming && tank.EnterIdles == 0);
	// Unaffected: the team is not told.
	ready();
	tank.Team = &team;
	team.NeedsReGrouping = false;
	hit(0, &enemy);
	Check("team, unaffected: not told", !team.NeedsReGrouping && tank.EnterIdles == 0);
	tank.Team = nullptr;
	guard.NoThreat = false;

	// A parasite inside: a hit above its SuppressionThreshold (20) holds it
	// off for 2 x 50 - 20 frames; not one at the threshold, not one from
	// the parasite.
	UnitTypeClass droneType;
	droneType.SuppressionThreshold = 20;
	droneType.Strength = 50;
	FakeUnit drone;
	drone.Type = &droneType;
	drone.Owner = &h.Enemy;
	ParasiteClass parasite(&drone);
	parasite.Victim = &tank;
	drone.ParasiteImUsing = &parasite;
	auto infested = [&]() {
		ready();
		tank.ParasiteEatingMe = &drone;
		parasite.Victim = &tank;
		Place(drone, Centre(5, 5));
		drone.UnInits = 0;
		parasite.SuppressionTimer = CDTimerClass{};
	};
	infested();
	hit(50, &enemy);
	Check("parasite: suppressed", parasite.SuppressionTimer.StartTime == Unsorted::CurrentFrame
		&& parasite.SuppressionTimer.TimeLeft == 80 && tank.Health == 150 && tank.ParasiteEatingMe == &drone);
	infested();
	hit(20, &enemy);
	Check("parasite, at the threshold: not", parasite.SuppressionTimer.StartTime == -1);
	infested();
	hit(50, &drone);
	Check("parasite, by the parasite: not", parasite.SuppressionTimer.StartTime == -1 && tank.Health == 150);
	// Healing: 50 frames, and it leaves (still suppressed: the drone dies
	// where it is, ParasiteClass::ExitUnit).
	infested();
	tank.Health = 100;
	hit(-30, &enemy);
	Check("healing: suppressed for 50", parasite.SuppressionTimer.TimeLeft == 50 && tank.Health == 130);
	Check("healing: the parasite gone", tank.ParasiteEatingMe == nullptr && parasite.Victim == nullptr
		&& drone.Health == 0 && drone.UnInits == 1);
	// A sonic warhead shakes it off, the attacker dropping its target.
	warhead.Sonic = true;
	infested();
	parasite.SuppressionTimer.Start(100);
	hit(10, &enemy);
	Check("sonic: the parasite gone", tank.ParasiteEatingMe == nullptr && parasite.Victim == nullptr
		&& drone.UnInits == 1 && tank.Health == 190);
	Check("sonic: the attacker's target dropped", enemy.TargetsSet == 1 && enemy.LastTargetSet == nullptr);
	// An attacker that is no techno is left alone.
	FakeObject rock;
	infested();
	parasite.SuppressionTimer.Start(100);
	hit(10, &rock);
	Check("sonic, a rock: the parasite gone all the same", tank.ParasiteEatingMe == nullptr && drone.UnInits == 1);
	warhead.Sonic = false;
	drone.ParasiteImUsing = nullptr;
	parasite.Victim = nullptr;
	parasite.Owner = nullptr;

	guard = savedGuard;
	tank.Type = nullptr;
	tank.Owner = nullptr;
	tank.InLimbo = true;
	enemy.Type = nullptr;
	enemy.Owner = nullptr;
	enemy.InLimbo = true;
	drone.Type = nullptr;
	drone.Owner = nullptr;
	drone.InLimbo = true;
	world->Reset();
}

void TestSetOwningHouse(Houses & h)
{
	HouseClass::CurrentPlayer = nullptr;
	InfantryTypeClass type;
	type.SensorsSight = 3;
	type.ArrayIndex = 2; // the tracking counters' index
	FakeInfantry soldier;
	soldier.Type = &type;
	soldier.Owner = &h.House;
	soldier.Location = CoordStruct{5 * 256 + 10, 6 * 256 + 20, 0};
	soldier.InLimbo = true;
	soldier.CurrentMission = Mission::Move;
	h.House.AddTracking(&soldier);

	// The owner already: TechnoClass's answers false; the sensors come off
	// and go back on the soldier's cell; LastMapCoords untouched.
	soldier.LastMapCoords = CellStruct{1, 1};
	Check("same owner: false", !soldier.FootClass::SetOwningHouse(&h.House, true));
	Check("same owner: sensors off and on", soldier.SensorsRemoved == 1 && soldier.SensorsAdded == 1
		&& soldier.LastSensorsCell == CellStruct{5, 6});
	Check("same owner: the cell untouched", soldier.LastMapCoords == CellStruct{1, 1} && soldier.Owner == &h.House);

	// Another house (a human player's): the change, the team left, the
	// cell remembered.
	TeamTypeClass teamType;
	TeamClass team;
	team.Type = &teamType;
	soldier.Team = &team;
	team.FirstUnit = &soldier;
	h.Enemy.IsHumanPlayer = true;
	Check("change: true", soldier.FootClass::SetOwningHouse(&h.Enemy, false));
	Check("change: the new owner", soldier.Owner == &h.Enemy);
	Check("change: out of the team", soldier.Team == nullptr && team.FirstUnit == nullptr);
	Check("change: the cell remembered", soldier.LastMapCoords == CellStruct{5, 6});
	Check("change: sensors off and on again", soldier.SensorsRemoved == 2 && soldier.SensorsAdded == 2);
	// Back to a computer player's house: the team stays.
	soldier.Team = &team;
	team.FirstUnit = &soldier;
	soldier.LastMapCoords = CellStruct{1, 1};
	Check("change back: true", soldier.FootClass::SetOwningHouse(&h.House, true));
	Check("change back: still in the team", soldier.Team == &team && team.FirstUnit == &soldier
		&& soldier.LastMapCoords == CellStruct{5, 6});
	soldier.Team = nullptr;
	team.FirstUnit = nullptr;
	h.Enemy.IsHumanPlayer = false;
	// No sensors: none moved.
	type.SensorsSight = 0;
	soldier.FootClass::SetOwningHouse(&h.House, true);
	Check("no sensors: none moved", soldier.SensorsRemoved == 3 && soldier.SensorsAdded == 3);

	soldier.Owner->RemoveTracking(&soldier);
	soldier.Type = nullptr;
	soldier.Owner = nullptr;
}

// A unit whose disguise (slot 51) and clear visibility (slot 272) the
// test sets; the disguise asked is recorded.
struct Masked : FakeUnit
{
	ObjectTypeClass * GetDisguise(bool disguisedAgainstAllies) const override
	{
		Asked.push_back(disguisedAgainstAllies);
		return Mask;
	}
	bool IsClearlyVisibleTo(HouseClass * house) const override
	{
		LastSeer = house;
		return Clear;
	}
	ObjectTypeClass * Mask = nullptr;
	bool Clear = true;
	mutable std::vector<bool> Asked;
	mutable HouseClass * LastSeer = nullptr;
};

void TestGetImage(Houses & h)
{
	alignas(8) static unsigned char ownBytes[16];
	alignas(8) static unsigned char maskBytes[16];
	SHPStruct * const own = reinterpret_cast<SHPStruct *>(ownBytes);
	SHPStruct * const masked = reinterpret_cast<SHPStruct *>(maskBytes);
	UnitTypeClass type;
	type.Image = own;
	UnitTypeClass maskType;
	maskType.Image = masked;
	Masked unit;
	unit.Type = &type;
	unit.Owner = &h.Enemy;
	unit.Location = Centre(5, 5);
	unit.Mask = &maskType;
	HouseClass::CurrentPlayer = &h.House;
	CellClass & cell = world->At(5, 5);

	// Seen clearly and not disguised: its own.
	Check("plain: its own image", unit.FootClass::GetImage() == own && unit.Asked.empty() && unit.LastSeer == &h.House);
	// Disguised, an enemy's, no sensors on the cell: the disguise (false).
	unit.Disguised = true;
	unit.LastSeer = nullptr;
	Check("disguised: the disguise", unit.FootClass::GetImage() == masked && unit.Asked.size() == 1 && !unit.Asked[0]
		&& unit.LastSeer == nullptr);
	// The player's sensors on the cell: as visibility says.
	cell.DisguiseSensorsOfHouses[0] = 1;
	unit.Asked.clear();
	Check("sensed, seen clearly: its own", unit.FootClass::GetImage() == own && unit.Asked.empty());
	unit.Clear = false;
	Check("sensed, not seen clearly: the disguise (true)", unit.FootClass::GetImage() == masked
		&& unit.Asked.size() == 1 && unit.Asked[0]);
	cell.DisguiseSensorsOfHouses[0] = 0;
	// Library Delta 4 DisguiseBlinkingVisibility=enemies (Phobos 0.4): an
	// enemy's disguise blinking to the player goes as visibility says.
	{
		CCINIClass ini;
		ini.WriteString("General", "DisguiseBlinkingVisibility", "enemies");
		Library::Clear();
		Library::Select(Library::Id::Delta4);
		Library::Read_General(&ini);
		unit.Asked.clear();
		unit.Clear = true;
		Check("delta4 enemies: blinking, seen clearly: its own", unit.FootClass::GetImage() == own && unit.Asked.empty());
		unit.Clear = false;
		Check("delta4 enemies: blinking, not seen clearly: the disguise (true)", unit.FootClass::GetImage() == masked
			&& unit.Asked.size() == 1 && unit.Asked[0]);
		Library::Clear();
		unit.Asked.clear();
		Check("out of the series: the disguise (false) again", unit.FootClass::GetImage() == masked
			&& unit.Asked.size() == 1 && !unit.Asked[0]);
	}
	// An allied unit: as visibility says.
	unit.Owner = &h.House;
	unit.Asked.clear();
	unit.Clear = true;
	Check("allied: its own", unit.FootClass::GetImage() == own && unit.Asked.empty());
	unit.Clear = false;
	Check("allied, not seen clearly: the disguise (true)", unit.FootClass::GetImage() == masked && unit.Asked[0]);
	// Without a disguise type the executable reads the Image through the
	// null; FIX FootDisguiseImageNoType shows its own.
	if constexpr (Fixes::Enabled) {
		unit.Mask = nullptr;
		Check("no disguise type: its own (fixed)", unit.FootClass::GetImage() == own);
	}

	HouseClass::CurrentPlayer = nullptr;
	unit.Type = nullptr;
	unit.Owner = nullptr;
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	static World w;
	world = &w;
	{
		Houses h;
		TestReceiveDamage(h);
		TestSetOwningHouse(h);
		TestGetImage(h);
	}
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
