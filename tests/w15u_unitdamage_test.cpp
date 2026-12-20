// UnitClass slot 91 (wave 15b, upper range): a vehicle's damage, run by
// its qualified name on the wave 10a ground. Expected values by hand from
// the disassembly of 0x737C90; the damage itself is FootClass's,
// TechnoClass's and ObjectClass's converted bodies with the defenses
// ignored (the health taken is the damage), as in w13l_footslots_test.
// VERIFIES 0x737C90
#include "w12n_common.h"
#include "w12a_typerules.h"
#include "w24l_standinlocomotor.h"

#include "building/buildingclass.h"
#include "game/game.h"
#include "buildingtype/buildingtypeclass.h"
#include "housetype/housetypeclass.h"
#include "infantry/infantryclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "ini/cciniclass.h"
#include "library/library.h"
#include "mission/missioncontrolclass.h"
#include "radar/radareventclass.h"
#include "types/warheadtypeclass.h"

#include <cstdio>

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

} // namespace

int main()
{
	world = new World; // never freed, as the other tests on this world
	RulesToTheEnd();
	static Houses h;
	RulesClass & rules = *RulesClass::Instance;
	rules.MaxDamage = 10000;
	rules.ConditionYellow = 0.5;
	rules.ConditionRed = 0.25;
	rules.ShipSinkingWeight = 3.0;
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
	LentLocomotor lent(tank, enemy); // the damage asks the tank's destination
	int const anims = AnimClass::Array.Count;
	int const destroyed = DestroyedObjects.Count;
	auto ready = [&]() {
		Place(tank, Centre(5, 5));
		tank.Health = 200;
		tank.CurrentMission = Mission::Guard;
		tank.Team = nullptr;
		tank.DestroyedCalls = 0;
		tank.UnInits = 0;
		tank.Marks = 0;
		tank.Crashes = 0;
		tank.Stuns = 0;
		tank.DestinationsSet = 0;
		tank.DeathFrameCounter = -1;
		tank.IsSinking = false;
	};
	auto hit = [&](int damage, ObjectClass * attacker, bool ignoreDefenses = true) {
		return tank.UnitClass::ReceiveDamage(&damage, 0, &warhead, attacker, ignoreDefenses, false, nullptr);
	};

	// A plain hit: the health taken, nothing else.
	ready();
	Check("hit: unchanged", hit(50, &enemy) == DamageState::Unchanged && tank.Health == 150);
	Check("hit: still there", tank.UnInits == 0 && tank.DestroyedCalls == 0 && tank.DestinationsSet == 0);

	// Inside the weapons factory building it (its first link, on its
	// cell): no damage unless the defenses are ignored.
	BuildingTypeClass factoryType;
	factoryType.WeaponsFactory = true;
	Concrete<BuildingClass> factory;
	factory.Type = &factoryType;
	factory.Owner = &h.House;
	Place(factory, Centre(5, 5));
	factory.NextObject = nullptr;
	world->At(5, 5).FirstObject = &factory;
	tank.SetLinkCount(1);
	tank.RadioLinks.Items[0] = &factory;
	Game::IsActive = true; // CellClass::GetBuilding answers only in a running game
	ready();
	Check("in the factory: unaffected", hit(50, &enemy, false) == DamageState::Unaffected && tank.Health == 200);
	ready();
	Check("in the factory, defenses ignored: hit", hit(50, &enemy) == DamageState::Unchanged && tank.Health == 150);
	// A factory that is not a weapons factory does not shield it.
	factoryType.WeaponsFactory = false;
	ready();
	int fifty = 50;
	DamageState const outside = tank.UnitClass::ReceiveDamage(&fifty, 0, &warhead, &enemy, false, false, nullptr);
	Check("not a weapons factory: damaged", outside != DamageState::Unaffected && tank.Health < 200);
	Game::IsActive = false;
	tank.RadioLinks.Items[0] = nullptr;
	world->At(5, 5).FirstObject = nullptr;
	// Retired, not untyped: the building stays listed and hears the
	// announcements that follow, and BuildingClass::PointerExpired (0x44E8F0)
	// and its destructor read the type unchecked (FIX PointerExpiredNoType).
	Retire(factory);

	// The player's harvester under attack: a radar event (4) at its cell.
	type.Harvester = true;
	HouseClass * const savedPlayer = HouseClass::CurrentPlayer;
	HouseClass::CurrentPlayer = &h.House;
	int const events = RadarEventClass::Array.Count;
	ready();
	hit(50, &enemy);
	Check("harvester: a radar event", RadarEventClass::Array.Count == events + 1
		&& RadarEventClass::Array.Items[events]->Type == 4
		&& RadarEventClass::Array.Items[events]->MapCoords.X == 5 && RadarEventClass::Array.Items[events]->MapCoords.Y == 5);
	// The destructor does not leave the array: the count is cut by hand.
	while (RadarEventClass::Array.Count > events) {
		delete RadarEventClass::Array.Items[RadarEventClass::Array.Count - 1];
		--RadarEventClass::Array.Count;
	}
	// Not when the hit does nothing.
	ready();
	hit(0, &enemy);
	Check("harvester, unaffected: no event", RadarEventClass::Array.Count == events);
	HouseClass::CurrentPlayer = savedPlayer;
	type.Harvester = false;

	// Killed: Destroyed by the attacker, marked up, then UnInit.
	ready();
	tank.Health = 50;
	Check("killed: now dead", hit(100, &enemy) == DamageState::NowDead);
	Check("killed: destroyed, marked, uninit", tank.DestroyedCalls == 1 && tank.LastDestroyedBy == &enemy
		&& tank.Marks >= 1 && tank.UnInits == 1);
	// The stuns of a plain death (the bodies under this one stun it too).
	int const deathStuns = tank.Stuns;
	DropAnims(anims, destroyed);

	// Death frames: the counter starts, alive at 1 point, Destroyed once;
	// UnInit all the same (quirk kept).
	type.DeathFrames = 5;
	ready();
	tank.Health = 50;
	hit(100, &enemy);
	Check("death frames: counter, alive at 1", tank.DeathFrameCounter == 0 && tank.Health == 1 && tank.IsAlive);
	Check("death frames: destroyed once, uninit", tank.DestroyedCalls == 1 && tank.UnInits == 1);
	type.DeathFrames = 0;
	DropAnims(anims, destroyed);

	// A heavy ship on water sinks: alive at 1 point, stunned, not UnInit.
	type.Naval = true;
	type.Weight = 5.0;
	world->At(5, 5).Land = LandType::Water;
	ready();
	tank.Health = 50;
	hit(100, &enemy);
	Check("ship: sinking", tank.IsSinking && tank.Health == 1 && tank.IsAlive && tank.Stuns == deathStuns + 1);
	Check("ship: destroyed, not uninit", tank.DestroyedCalls == 1 && tank.UnInits == 0);
	// A light one does not sink.
	type.Weight = 1.0;
	ready();
	tank.Health = 50;
	hit(100, &enemy);
	Check("light ship: uninit", !tank.IsSinking && tank.Stuns == deathStuns && tank.UnInits == 1);
	// LIBRARY Delta4 (Phobos 0.4): a heavy one on a bridge over the water
	// explodes there; gamemd sinks it.
	type.Weight = 5.0;
	for (Library::Id id : {Library::Id::Delta3, Library::Id::Delta4}) {
		Library::Clear();
		Library::Select(id);
		ready();
		tank.OnBridge = true;
		tank.Health = 50;
		hit(100, &enemy);
		bool const sank = tank.IsSinking && tank.UnInits == 0;
		bool const exploded = !tank.IsSinking && tank.UnInits == 1;
		Check(id == Library::Id::Delta3 ? "on a bridge, delta3: sinks" : "on a bridge, delta4: explodes",
			id == Library::Id::Delta3 ? sank : exploded);
		tank.OnBridge = false;
	}
	Library::Clear();
	ready();
	tank.Health = 50;
	hit(100, &enemy);
	Check("off the bridge, delta3 again: sinks", tank.IsSinking);
	// LIBRARY Delta6 (Phobos 0.5's fix): a heavy one killed in the air (a
	// magnetron's lift) does not sink; gamemd sinks it.
	for (Library::Id id : {Library::Id::Delta5, Library::Id::Delta6}) {
		Library::Clear();
		Library::Select(id);
		ready();
		tank.Height = Unsorted::LevelHeight * 4; // the fake's GetHeight
		Check("in the air: IsInAir", tank.IsInAir());
		tank.Health = 50;
		hit(100, &enemy);
		bool const sank = tank.IsSinking && tank.UnInits == 0;
		bool const exploded = !tank.IsSinking && tank.UnInits == 1;
		Check(id == Library::Id::Delta5 ? "in the air, delta5: sinks" : "in the air, delta6: explodes",
			id == Library::Id::Delta5 ? sank : exploded);
		tank.Height = 0;
	}
	// LIBRARY Delta6 Sinkable= (Phobos 0.5): [General] no keeps a heavy
	// ship up; yes sinks a light one and a land vehicle on water.
	{
		CCINIClass rules;
		auto sinkable = [&](char const * value) {
			rules.WriteString("General", "Sinkable", value);
			Library::Clear();
			Library::Select(Library::Id::Delta6);
			Library::Read_General(&rules);
		};
		sinkable("no");
		ready();
		tank.Health = 50;
		hit(100, &enemy);
		Check("Sinkable=no: a heavy ship explodes", !tank.IsSinking && tank.UnInits == 1);
		type.Weight = 1.0;
		sinkable("yes");
		ready();
		tank.Health = 50;
		hit(100, &enemy);
		Check("Sinkable=yes: a light ship sinks", tank.IsSinking && tank.UnInits == 0);
		type.Naval = false;
		ready();
		tank.Health = 50;
		hit(100, &enemy);
		Check("Sinkable=yes: a land vehicle on water sinks", tank.IsSinking && tank.UnInits == 0);
		type.Naval = true;
		type.Weight = 5.0;
	}
	Library::Clear();
	type.Naval = false;
	type.Weight = 0.0;
	world->At(5, 5).Land = LandType::Clear;
	DropAnims(anims, destroyed);

	// A Crashable type crashes (TechnoClass's Crash: false), then UnInit.
	type.Crashable = true;
	ready();
	tank.Health = 50;
	hit(100, &enemy);
	Check("crashable: crash, then uninit", tank.Crashes == 1 && tank.UnInits == 1);
	type.Crashable = false;
	DropAnims(anims, destroyed);

	guard = savedGuard;
	tank.SetLinkCount(0);
	tank.Type = nullptr;
	tank.Owner = nullptr;
	tank.InLimbo = true;
	enemy.Type = nullptr;
	enemy.Owner = nullptr;
	enemy.InLimbo = true;
	world->Reset();
	if (failures == 0) {
		std::printf("w15u_unitdamage: all passed\n");
	}
	return failures == 0 ? 0 : 1;
}
