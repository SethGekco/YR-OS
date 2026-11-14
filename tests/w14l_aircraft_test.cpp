// VERIFIES 0x4165C0
// AircraftClass's ReceiveDamage (slot 91; wave 14b, lower range), run by
// its qualified name on the wave 10a ground. Expected values by hand from
// the disassembly. The damage itself is FootClass's converted body
// (0x4D7330) with the defenses ignored (the health taken is the damage);
// the explosion pick is checked against a twin of the scenario's
// generator.
#include "w12n_common.h"
#include "w12a_typerules.h"

#include "aircraft/aircraftclass.h"
#include "aircrafttype/aircrafttypeclass.h"
#include "housetype/housetypeclass.h"
#include "mission/missioncontrolclass.h"
#include "runtime/randomizer.h"
#include "scenario/scenarioclass.h"
#include "types/warheadtypeclass.h"

#include <cstdio>

using namespace W12n;

namespace {

void TestReceiveDamage()
{
	RulesClass & rules = *RulesClass::Instance;
	rules.MaxDamage = 10000;
	rules.ConditionYellow = 0.5;
	rules.ConditionRed = 0.25;
	MissionControlClass & guard = MissionControlClass::Array[static_cast<int>(Mission::Guard)];
	MissionControlClass const savedGuard = guard;
	guard.NoThreat = false;
	guard.Zombie = false;

	HouseTypeClass country;
	HouseClass house;
	house.Type = &country;
	house.ArrayIndex = 0;
	AircraftTypeClass type("W14LJET");
	type.Strength = 100;
	AnimTypeClass boom("W14LBOOM");
	AnimTypeClass bang("W14LBANG");
	AnimTypeClass pop("W14LPOP");
	WarheadTypeClass warhead;
	for (double & verses : warhead.Verses) {
		verses = 1.0;
	}
	warhead.AffectsAllies = true;
	FakeAircraft jet;
	jet.Type = &type;
	jet.Owner = &house;
	FakeAircraft attacker;
	attacker.Owner = &house;
	attacker.Type = &type;
	Place(attacker, Centre(9, 9));
	int const anims = AnimClass::Array.Count;
	int const destroyed = DestroyedObjects.Count;
	auto ready = [&](int health) {
		Place(jet, Centre(5, 5, 400));
		jet.Health = health;
		jet.CurrentMission = Mission::Guard;
		jet.Team = nullptr;
		jet.ParasiteEatingMe = nullptr;
		jet.DestroyedCalls = 0;
		jet.LastDestroyedBy = &attacker;
		jet.Crashes = 0;
		jet.LastCrashKiller = nullptr;
		jet.UnInits = 0;
	};
	auto hit = [&](int damage, ObjectClass * by) {
		return jet.AircraftClass::ReceiveDamage(&damage, 0, &warhead, by, true, false, nullptr);
	};

	// Not killed: FootClass's answer, nothing more.
	ready(100);
	Check("hit: unchanged, the health taken", hit(30, &attacker) == DamageState::Unchanged && jet.Health == 70);
	Check("hit: not destroyed, no crash, no removal", jet.DestroyedCalls == 0 && jet.Crashes == 0 && jet.UnInits == 0
		&& AnimClass::Array.Count == anims);
	ready(100);
	Check("no damage: unaffected", hit(0, &attacker) == DamageState::Unaffected && jet.DestroyedCalls == 0);

	// Killed with no Explosion: destroyed (no killer), asked to crash with
	// the attacker; the fake's crash answers false (TechnoClass's body), so
	// it is removed.
	ready(30);
	DamageState state = hit(50, &attacker);
	Check("death: dead", state == DamageState::NowDead && jet.Health == 0);
	Check("death: destroyed with no killer", jet.DestroyedCalls == 1 && jet.LastDestroyedBy == nullptr);
	Check("death: crash asked with the attacker, removed", jet.Crashes == 1 && jet.LastCrashKiller == &attacker
		&& jet.UnInits == 1);
	Check("death: no explosion type, no animation", AnimClass::Array.Count == anims);

	// Three Explosion types: the scenario's next draw, unsigned modulo 3,
	// picks one, made at the target coordinates (ObjectClass's: the
	// location).
	// (With the game active the animation is put on the map, so its
	// location shows where it was made.)
	bool const wasActive = Game::IsActive;
	Game::IsActive = true;
	type.Explosion.AddItem(&boom);
	type.Explosion.AddItem(&bang);
	type.Explosion.AddItem(&pop);
	for (int round = 0; round < 4; ++round) {
		ready(10);
		Randomizer twin = ScenarioClass::Instance->Random;
		unsigned const expected = static_cast<unsigned>(twin.Random()) % 3u;
		state = hit(10, nullptr);
		Check("explosion: dead", state == DamageState::NowDead);
		Check("explosion: one animation", AnimClass::Array.Count == anims + 1);
		if (AnimClass::Array.Count == anims + 1) {
			AnimClass const * const made = AnimClass::Array.Items[anims];
			Check("explosion: the drawn type at the aircraft", made->Type == type.Explosion.Items[expected]
				&& made->Location.X == Centre(5, 5).X && made->Location.Y == Centre(5, 5).Y
				&& made->Location.Z == 400);
		}
		Check("explosion: the generator drew once", ScenarioClass::Instance->Random.Next1 == twin.Next1
			&& ScenarioClass::Instance->Random.Next2 == twin.Next2);
		Check("explosion: crash asked with no attacker, removed", jet.Crashes == 1 && jet.LastCrashKiller == nullptr
			&& jet.UnInits == 1 && jet.DestroyedCalls == 1);
		DropAnims(anims, destroyed);
	}
	Game::IsActive = wasActive;

	// Gone already (PostMortem from the base: no longer alive): answered as
	// it is, nothing more.
	ready(50);
	jet.IsAlive = false;
	state = hit(10, &attacker);
	Check("post mortem: answered, nothing more", state == DamageState::PostMortem && jet.DestroyedCalls == 0
		&& jet.Crashes == 0 && jet.UnInits == 0 && AnimClass::Array.Count == anims);

	DropAnims(anims, destroyed);
	type.Explosion.Clear();
	guard = savedGuard;
	jet.Type = nullptr;
	jet.Owner = nullptr;
	jet.InLimbo = true;
	attacker.Type = nullptr;
	attacker.Owner = nullptr;
	attacker.InLimbo = true;
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	static World w;
	TestReceiveDamage();
	w.Reset();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
