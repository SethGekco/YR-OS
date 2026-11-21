// AircraftClass::Mission_Guard (wave 20b, lower range), run by its
// qualified name on a fake aircraft in the wave 10a world. Expected values
// by hand from the pseudocode and the disassembly of 0x41A5C0: Rate 0.5
// for Guard gives 450 frames (exact); the draws of 0 to 2 are read from a
// twin of the scenario's generator. The aircraft records, in order, the
// missions queued (slot 122), its destination (slot 288), its target (slot
// 242) and idling (slot 289); its armament (slot 171), flight (slot 21),
// first weapon (slot 254) and dock search (slot 330) are scripted. The
// house's nearest enemy vehicle (HouseClass::Nearest_Enemy_Unit 0x500300)
// is real since wave 21a: a vehicle of another house stands on the bridge
// level of the next cell while Game::IsActive is on (CellClass::GetUnit
// finds nothing otherwise). FootClass's guard
// (0x4D5070, real) answers the last cases: the idle action counted, the
// rate and a draw.
// VERIFIES 0x41A5C0
#include "w12n_common.h"
#include "w12a_typerules.h"

#include "aircraft/aircraftclass.h"
#include "game/globals.h"
#include "aircrafttype/aircrafttypeclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "house/houseclass.h"
#include "mission/missioncontrolclass.h"
#include "runtime/randomizer.h"
#include "scenario/scenarioclass.h"
#include "session/sessionclass.h"
#include "types/weapontypeclass.h"

#include <cstdio>
#include <cstring>
#include <string>

using namespace W12n;

namespace {

World * world = nullptr;

struct Plane : FakeAircraft
{
	void QueueMission(Mission mission, bool start) override
	{
		Log += "Q" + std::to_string(static_cast<int>(mission)) + (start ? "s;" : ";");
	}
	void SetDestination(AbstractClass * destination, bool unknown) override
	{
		Log += std::string(destination == nullptr ? "D-" : "D+") + (unknown ? "1;" : "0;");
		Destination = destination;
	}
	void SetTarget(AbstractClass * target) override
	{
		Log += target == nullptr ? "T-;" : "T+;";
		Target = target;
	}
	bool EnterIdleMode(bool initial, bool unused) override
	{
		Log += std::string("I") + (initial ? "1" : "0") + (unused ? "1;" : "0;");
		return false;
	}
	bool IsArmed() const override
	{
		++ArmedAsked;
		return Armed;
	}
	bool IsInAir() const override { return Air; }
	WeaponStruct * GetWeapon(int index) override { return index == 0 ? &Primary : &Other; }
	BuildingClass * TryNearestDockBuilding(DynamicVectorClass<BuildingTypeClass *> const * types, int unknown2,
		int unknown3) override
	{
		++DocksAsked;
		LastDockTypes = types;
		LastDockArgs = unknown2 * 10 + unknown3;
		return Dock;
	}

	std::string Log;
	bool Armed = true;
	mutable int ArmedAsked = 0;
	bool Air = true;
	WeaponStruct Primary{};
	WeaponStruct Other{};
	int DocksAsked = 0;
	DynamicVectorClass<BuildingTypeClass *> const * LastDockTypes = nullptr;
	int LastDockArgs = -1;
	BuildingClass * Dock = nullptr;
};

HouseClass * computer = nullptr;
HouseClass * human = nullptr;
WeaponTypeClass * gun = nullptr;
BuildingTypeClass * padType = nullptr;
BuildingTypeClass * reloadType = nullptr;
unsigned char teamBytes[16] = {}; // a team stand-in; Mission_Guard never reads it

// An aircraft at cell (5, 5), 100 leptons up (its type flies at 600), of
// the computer house, guarding, armed (its first weapon has a type), 1 of
// 4 rounds, nothing targeted, no team, no contact.
Plane * Fresh()
{
	world->Reset();
	SessionClass::Instance.GameMode = 0;
	MissionControlClass::Array[static_cast<int>(Mission::Guard)].Rate = 0.5;
	ScenarioClass::Instance->Random = Randomizer(41u);
	AircraftClass::RearmOnlyWhenEmpty = false;
	AircraftClass::RearmBelowHalf = false;
	Plane * const plane = new Plane; // never deleted
	AircraftTypeClass * const type = new AircraftTypeClass; // never deleted
	type->FlightLevel = 600;
	type->Ammo = 4;
	plane->Type = type;
	plane->Owner = computer;
	plane->Location = Centre(5, 5, 100);
	plane->Height = 100;
	plane->CurrentMission = Mission::Guard;
	plane->Ammo = 1;
	plane->Primary.WeaponType = gun;
	return plane;
}

// 450 plus the next draw of 0 to 2 of the scenario's generator.
int RateAndDraw()
{
	Randomizer twin = ScenarioClass::Instance->Random;
	return 450 + twin.RandomRanged(0, 2);
}

FakeBuilding * Pad(BuildingTypeClass * type)
{
	FakeBuilding * const pad = new FakeBuilding; // never deleted
	pad->Type = type;
	return pad;
}

// An enemy vehicle (of another house, not allied with the computer) on the
// bridge level of cell (6, 5), next to the aircraft's, for the length of a
// scope, with Game::IsActive on (CellClass::GetUnit answers nothing
// otherwise).
struct EnemyNearby
{
	EnemyNearby()
	{
		static HouseClass * const enemy = [] {
			HouseClass * const house = new HouseClass; // never deleted
			house->ArrayIndex = 1;
			return house;
		}();
		Truck->Owner = enemy;
		Truck->InLimbo = false;
		Truck->Location = Centre(6, 5);
		world->At(6, 5).AltObject = Truck;
		Game::IsActive = true;
	}
	~EnemyNearby()
	{
		Game::IsActive = false;
		world->At(6, 5).AltObject = nullptr;
	}
	Vehicle * const Truck = new Vehicle; // never deleted
};

void TestFlightLevel()
{
	// A team aircraft with a destination: Move queued, not landing, the
	// rate alone.
	{
		Plane * const plane = Fresh();
		plane->Height = 600;
		plane->Team = reinterpret_cast<TeamClass *>(teamBytes);
		plane->Destination = &world->At(7, 7);
		plane->IsCarryallNotLanding = false;
		CheckIs("flight level, a team and a destination: 450", plane->AircraftClass::Mission_Guard(), 450);
		Check("flight level, a team and a destination: Move queued, not landing",
			plane->Log == "Q2;" && plane->IsCarryallNotLanding);
		plane->Team = nullptr;
	}
	{
		Plane * const plane = Fresh();
		plane->Height = 600;
		plane->Team = reinterpret_cast<TeamClass *>(teamBytes);
		plane->IsCarryallNotLanding = false;
		CheckIs("flight level, a team, no destination: 450", plane->AircraftClass::Mission_Guard(), 450);
		Check("flight level, a team, no destination: nothing", plane->Log.empty() && !plane->IsCarryallNotLanding);
		plane->Team = nullptr;
	}
	// No team, armed: idle (not initial), not landing.
	{
		Plane * const plane = Fresh();
		plane->Height = 600;
		plane->IsCarryallNotLanding = false;
		CheckIs("flight level, armed: 1", plane->AircraftClass::Mission_Guard(), 1);
		Check("flight level, armed: idle, not landing", plane->Log == "I01;" && plane->IsCarryallNotLanding);
	}
	// No team, unarmed: the cell under it, Move.
	{
		Plane * const plane = Fresh();
		plane->Height = 600;
		plane->Primary.WeaponType = nullptr;
		plane->IsCarryallNotLanding = false;
		CheckIs("flight level, unarmed: 1", plane->AircraftClass::Mission_Guard(), 1);
		Check("flight level, unarmed: heads for its own cell (with true), Move queued", plane->Log == "D+1;Q2;"
			&& plane->Destination == &world->At(5, 5) && !plane->IsCarryallNotLanding);
	}
}

void TestRearm()
{
	FakeBuilding * const dock = Pad(padType);
	// Short of rounds (1 of 4), no contact: the dock found is entered.
	{
		Plane * const plane = Fresh();
		plane->Dock = dock;
		CheckIs("short of rounds, a dock: 1", plane->AircraftClass::Mission_Guard(), 1);
		Check("short of rounds, a dock: Enter queued, heading there, no target", plane->Log == "Q7;D+1;T-;"
			&& plane->Destination == dock);
		Check("short of rounds: the type's Dock list asked, 0 and 0", plane->DocksAsked == 1
			&& plane->LastDockTypes == &plane->Type->Dock && plane->LastDockArgs == 0);
	}
	struct Case
	{
		char const * label;
		void (*set)(Plane *);
		bool asked;
	};
	Case const cases[] = {
		{"full rounds: no dock asked", [](Plane * p) { p->Ammo = 4; }, false},
		{"3 of 4: asked", [](Plane * p) { p->Ammo = 3; }, true},
		{"unarmed: no dock asked", [](Plane * p) { p->Armed = false; }, false},
		{"with a contact: no dock asked", [](Plane * p) { p->RadioLinks.Items[0] = p; }, false},
		{"RearmBelowHalf, 1 of 4: asked", [](Plane *) { AircraftClass::RearmBelowHalf = true; }, true},
		{"RearmBelowHalf, 2 of 4: no dock asked",
			[](Plane * p) {
				AircraftClass::RearmBelowHalf = true;
				p->Ammo = 2;
			},
			false},
		{"RearmBelowHalf, 2 of 5 (5 / 2 = 2): no dock asked",
			[](Plane * p) {
				AircraftClass::RearmBelowHalf = true;
				p->Ammo = 2;
				p->Type->Ammo = 5;
			},
			false},
		{"RearmOnlyWhenEmpty, 1 of 4: no dock asked", [](Plane *) { AircraftClass::RearmOnlyWhenEmpty = true; }, false},
		{"RearmOnlyWhenEmpty, 0 of 4: asked",
			[](Plane * p) {
				AircraftClass::RearmOnlyWhenEmpty = true;
				p->Ammo = 0;
			},
			true},
		{"RearmOnlyWhenEmpty wins over RearmBelowHalf, 1 of 4: no dock asked",
			[](Plane *) {
				AircraftClass::RearmOnlyWhenEmpty = true;
				AircraftClass::RearmBelowHalf = true;
			},
			false},
	};
	for (Case const & one : cases) {
		// (Reached with a contact: no vehicle on the map, no target.)
		Plane * const plane = Fresh();
		plane->Dock = dock;
		plane->Height = 0; // and then 45 (or FootClass's guard with a contact) when no dock is asked
		one.set(plane);
		int const answer = plane->AircraftClass::Mission_Guard();
		Check(one.label, plane->DocksAsked == (one.asked ? 1 : 0)
			&& (one.asked ? answer == 1 && plane->Log == "Q7;D+1;T-;" : plane->Log.empty()));
		plane->RadioLinks.Items[0] = nullptr;
	}
	// With RearmOnlyWhenEmpty the rounds are looked at before the
	// armament; otherwise the armament first.
	{
		Plane * const plane = Fresh();
		plane->Height = 0;
		plane->Armed = false;
		AircraftClass::RearmOnlyWhenEmpty = true;
		plane->AircraftClass::Mission_Guard();
		// The armament is asked once more, below (unarmed: 45).
		CheckIs("RearmOnlyWhenEmpty with rounds: the armament not asked for the rearm", plane->ArmedAsked, 1);
	}
	// No dock answers: on to the rest (on the ground without a contact:
	// 45).
	{
		Plane * const plane = Fresh();
		plane->Height = 0;
		CheckIs("no dock: 45 on the ground", plane->AircraftClass::Mission_Guard(), 45);
		Check("no dock: asked, nothing done", plane->DocksAsked == 1 && plane->Log.empty());
	}
}

void TestPad()
{
	FakeBuilding * const reload = Pad(reloadType);
	FakeBuilding * const plain = Pad(padType);
	// Below half its rounds on a UnitReload pad: it waits.
	{
		Plane * const plane = Fresh();
		plane->RadioLinks.Items[0] = reload;
		plane->Target = &world->At(9, 9);
		CheckIs("on a UnitReload pad, 1 of 4: waits (1)", plane->AircraftClass::Mission_Guard(), 1);
		Check("on a UnitReload pad: nothing queued", plane->Log.empty());
		plane->RadioLinks.Items[0] = nullptr;
	}
	struct Case
	{
		char const * label;
		void (*set)(Plane *, FakeBuilding *, FakeBuilding *);
	};
	Case const cases[] = {
		{"a pad that does not reload: on to the target",
			[](Plane * p, FakeBuilding *, FakeBuilding * other) { p->RadioLinks.Items[0] = other; }},
		{"2 of 4 (not below half): on to the target",
			[](Plane * p, FakeBuilding * pad, FakeBuilding *) {
				p->RadioLinks.Items[0] = pad;
				p->Ammo = 2;
			}},
		{"unlimited rounds (-1): on to the target",
			[](Plane * p, FakeBuilding * pad, FakeBuilding *) {
				p->RadioLinks.Items[0] = pad;
				p->Ammo = -1;
			}},
		{"a vehicle as the contact: on to the target",
			[](Plane * p, FakeBuilding *, FakeBuilding *) { p->RadioLinks.Items[0] = new Vehicle; /* never deleted */ }},
	};
	for (Case const & one : cases) {
		Plane * const plane = Fresh();
		plane->Target = &world->At(9, 9);
		one.set(plane, reload, plain);
		int const answer = plane->AircraftClass::Mission_Guard();
		Check(one.label, answer == 1 && plane->Log == "Q1;");
		plane->RadioLinks.Items[0] = nullptr;
	}
}

void TestRest()
{
	// A target: Attack (queued), 1.
	{
		Plane * const plane = Fresh();
		plane->Ammo = 4;
		plane->Target = &world->At(9, 9);
		CheckIs("a target: 1", plane->AircraftClass::Mission_Guard(), 1);
		Check("a target: Attack queued", plane->Log == "Q1;");
	}
	// Unarmed: 45.
	{
		Plane * const plane = Fresh();
		plane->Armed = false;
		CheckIs("unarmed: 45", plane->AircraftClass::Mission_Guard(), 45);
	}
	// On the ground without a contact: 45.
	{
		Plane * const plane = Fresh();
		plane->Ammo = 4;
		plane->Height = 0;
		CheckIs("on the ground, no contact: 45", plane->AircraftClass::Mission_Guard(), 45);
	}
	// A computer's aircraft attacks the nearest enemy vehicle, then
	// FootClass's guard answers (with a target: no idle action).
	{
		Plane * const plane = Fresh();
		plane->Ammo = 4;
		EnemyNearby nearby;
		Vehicle * const truck = nearby.Truck;
		int const expected = RateAndDraw();
		int const answer = plane->AircraftClass::Mission_Guard();
		Check("computer, a vehicle found: targeted, Attack queued", plane->Log == "T+;Q1;" && plane->Target == truck);
		CheckIs("computer, a vehicle found: FootClass's guard answers", answer, expected);
		CheckIs("computer, a vehicle found: no idle action", plane->IdleActionUpdates, 0);
	}
	{
		Plane * const plane = Fresh();
		plane->Ammo = 4;
		int const expected = RateAndDraw();
		int const answer = plane->AircraftClass::Mission_Guard();
		Check("computer, none found: nothing targeted", plane->Log.empty());
		Check("computer, none found: FootClass's guard (the idle action)", answer == expected
			&& plane->IdleActionUpdates == 1);
	}
	// A human player's aircraft is not given a target. Not in the air:
	// the rate and a draw; in the air: FootClass's guard.
	{
		Plane * const plane = Fresh();
		plane->Owner = human;
		plane->Ammo = 4;
		plane->Air = false;
		int const expected = RateAndDraw();
		CheckIs("human, not in the air: 450 and a draw", plane->AircraftClass::Mission_Guard(), expected);
		Check("human, not in the air: nothing else", plane->Log.empty() && plane->IdleActionUpdates == 0);
	}
	{
		Plane * const plane = Fresh();
		plane->Owner = human;
		plane->Ammo = 4;
		int const expected = RateAndDraw();
		CheckIs("human, in the air: FootClass's guard", plane->AircraftClass::Mission_Guard(), expected);
		CheckIs("human, in the air: the idle action", plane->IdleActionUpdates, 1);
	}
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft and building types die announcing themselves to the rules
	world = new World;
	computer = new HouseClass; // never deleted
	computer->IsHumanPlayer = false;
	computer->IsInPlayerControl = false;
	computer->ArrayIndex = 0; // apart from the enemy's 1
	human = new HouseClass; // never deleted
	human->IsHumanPlayer = true;
	gun = new WeaponTypeClass; // never deleted
	padType = new BuildingTypeClass; // never deleted
	reloadType = new BuildingTypeClass; // never deleted
	reloadType->UnitReload = true;
	TestFlightLevel();
	TestRearm();
	TestPad();
	TestRest();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
