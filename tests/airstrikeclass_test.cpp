// AirstrikeClass: the air strike a unit calls.
//
// VERIFIES 0x41D380 (constructor), VERIFIES 0x41DD50 (destructor),
// VERIFIES 0x41D4C0 (AirstrikeClass::~AirstrikeClass, the plain destructor: the same body)
// VERIFIES 0x41D7A0 (GetClassID), VERIFIES 0x41DD40 (WhatAmI),
// VERIFIES 0x41DD30 (Size), VERIFIES 0x41D6E0 (ComputeCRC),
// VERIFIES 0x41DC50 (Update), VERIFIES 0x41DB40 (ClearTarget).
//
// Expected values by hand from the pseudocode: the constructor copies six
// fields of the owner's type; ClearTarget's flight of three and its two
// rivals for one building are small enough to follow on paper.

#include "fakes.h"
#include "w12a_typerules.h"

#include "aircrafttype/aircrafttypeclass.h"
#include "airstrike/airstrikeclass.h"
#include "game/globals.h"
#include "infantrytype/infantrytypeclass.h"
#include "runtime/crc.h"
#include "types/technotypeclass.h"

#include <cstdio>
#include <cstring>
#include <initializer_list>

static int failures = 0;

static void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	AirstrikeClass::Array.Clear();

	InfantryTypeClass callerType;
	AircraftTypeClass fighter;
	AircraftTypeClass eliteFighter;
	callerType.AirstrikeTeam = 3;
	callerType.EliteAirstrikeTeam = 5;
	callerType.AirstrikeRechargeTime = 450;
	callerType.EliteAirstrikeRechargeTime = 300;
	callerType.AirstrikeTeamType = &fighter;
	callerType.EliteAirstrikeTeamType = &eliteFighter;
	FakeTechno caller(AbstractType::Infantry);
	caller.TypePtr = &callerType;

	// Constructor, the small slots, destructor.
	{
		AirstrikeClass * strike = new AirstrikeClass(&caller);
		Check("constructor: the type's teams", strike->AirstrikeTeam == 3 && strike->EliteAirstrikeTeam == 5);
		Check("constructor: the type's recharge times", strike->AirstrikeRechargeTime == 450
			&& strike->EliteAirstrikeRechargeTime == 300);
		Check("constructor: the type's aircraft", strike->AirstrikeTeamType == callerType.AirstrikeTeamType
			&& strike->EliteAirstrikeTeamType == callerType.EliteAirstrikeTeamType);
		Check("constructor: owner, nothing else", strike->Owner == &caller && strike->Target == nullptr
			&& strike->FirstObject == nullptr && !strike->IsOnMission && !strike->unknown_bool_3D);
		Check("constructor: in the array", AirstrikeClass::Array.Count == 1 && AirstrikeClass::Array.Items[0] == strike);

		Check("WhatAmI", strike->WhatAmI() == AbstractType::Airstrike && static_cast<int>(strike->WhatAmI()) == 71);
		Check("Size", strike->Size() == 0x60);
		ClassID id;
		unsigned words[4];
		long const result = strike->GetClassID(&id);
		std::memcpy(words, &id, sizeof words);
		Check("GetClassID", result == 0 && words[0] == 0x70DE3921u && words[1] == 0x11D51E26u && words[2] == 0xA000958Fu
			&& words[3] == 0x9C4B8324u);
		Check("GetClassID(null)", strike->GetClassID(nullptr) == static_cast<long>(0x80004003u));

		// The checksum is the base's: the fields of the air strike do not count.
		CRCEngine own;
		strike->ComputeCRC(own);
		CRCEngine base;
		strike->AbstractClass::ComputeCRC(base);
		strike->AirstrikeTeam = 77;
		strike->IsOnMission = true;
		CRCEngine changed;
		strike->ComputeCRC(changed);
		Check("ComputeCRC is AbstractClass's", own() == base() && own() == changed());

		// Update does nothing.
		strike->Target = &caller;
		strike->Update();
		Check("Update changes nothing", strike->AirstrikeTeam == 77 && strike->IsOnMission && strike->Target == &caller
			&& strike->FirstObject == nullptr && AirstrikeClass::Array.Count == 1);

		AirstrikeClass * second = new AirstrikeClass(&caller);
		Check("a second one follows", AirstrikeClass::Array.Count == 2 && AirstrikeClass::Array.Items[1] == second);
		delete strike;
		Check("destructor: out of the array, the rest moves down", AirstrikeClass::Array.Count == 1
			&& AirstrikeClass::Array.Items[0] == second);
		delete second;
		Check("destructor: empty again", AirstrikeClass::Array.Count == 0);
	}

	// ClearTarget.
	{
		AirstrikeClass strike(&caller);
		AirstrikeClass rivalA(&caller);
		AirstrikeClass rivalB(&caller);
		AirstrikeClass elsewhere(&caller);

		FakeFoot a(AbstractType::Aircraft);
		FakeFoot b(AbstractType::Aircraft);
		FakeFoot c(AbstractType::Aircraft);
		a.NextTeamMember = &b;
		b.NextTeamMember = &c;
		a.Ammo = 2;
		b.Ammo = 1;
		c.Ammo = 4;
		strike.FirstObject = &a;
		strike.unknown_bool_3D = true;

		FakeBuilding building;
		FakeBuilding other;
		strike.Target = &building;
		building.Airstrike = &strike;
		elsewhere.Target = &other;

		// Not in a game: nothing at all.
		Game::IsActive = false;
		strike.ClearTarget();
		Check("no game: untouched", strike.Target == &building && strike.unknown_bool_3D && a.TargetsSet == 0
			&& a.QueuedMission == Mission::None && building.Airstrike == &strike && building.Marks == 0);

		// In a game, every aircraft with ammunition: all three retreat and
		// keep it; no rival, so the building loses the marker and is told
		// to redraw.
		Game::IsActive = true;
		strike.ClearTarget();
		bool retreat = true;
		for (FakeFoot * each : {&a, &b, &c}) {
			retreat = retreat && each->QueuedMission == Mission::Retreat && each->TargetsSet == 1
				&& each->LastTargetSet == nullptr && each->DestinationsSet == 1 && each->LastDestinationSet == nullptr;
		}
		Check("the flight retreats, no target, no destination", retreat);
		Check("ammunition kept", a.Ammo == 2 && b.Ammo == 1 && c.Ammo == 4);
		Check("the flag and the target are cleared", !strike.unknown_bool_3D && strike.Target == nullptr);
		Check("no rival: marker gone, building redrawn", building.Airstrike == nullptr && building.Marks == 1
			&& building.LastMark == MarkType::Change);
		Check("the flight stays linked", strike.FirstObject == &a);

		// One aircraft empty: the whole flight is emptied. Two rivals aim
		// at the building: the later one takes the marker, no redraw.
		b.Ammo = 0;
		strike.Target = &building;
		building.Airstrike = &strike;
		rivalA.Target = &building;
		rivalB.Target = &building;
		building.Marks = 0;
		strike.ClearTarget();
		Check("one empty aircraft empties all", a.Ammo == 0 && b.Ammo == 0 && c.Ammo == 0);
		Check("the last rival takes over, no redraw", building.Airstrike == &rivalB && building.Marks == 0
			&& strike.Target == nullptr);
		Check("the rivals keep their target", rivalA.Target == &building && rivalB.Target == &building
			&& elsewhere.Target == &other);

		// A building that shows another air strike's marker keeps it.
		strike.Target = &building;
		strike.ClearTarget();
		Check("another's marker stays", building.Airstrike == &rivalB && building.Marks == 0 && strike.Target == nullptr);

		// A target that is no building: only forgotten.
		FakeTechno tank(AbstractType::Unit);
		tank.Airstrike = &strike;
		strike.Target = &tank;
		strike.ClearTarget();
		Check("a unit target keeps its marker", tank.Airstrike == &strike && tank.Marks == 0 && strike.Target == nullptr);
		tank.Airstrike = nullptr;

		// No flight and no target: nothing to do, nothing breaks.
		strike.FirstObject = nullptr;
		strike.ClearTarget();
		Check("empty air strike", strike.Target == nullptr && !strike.unknown_bool_3D);

		// A flight of 103: the first 101 are called off, the last two not.
		static FakeFoot many[103];
		for (int i = 0; i < 103; ++i) {
			many[i].Kind = AbstractType::Aircraft;
			many[i].Ammo = 1;
			many[i].NextTeamMember = i + 1 < 103 ? &many[i + 1] : nullptr;
		}
		strike.FirstObject = &many[0];
		strike.ClearTarget();
		Check("101 called off", many[0].QueuedMission == Mission::Retreat && many[100].QueuedMission == Mission::Retreat
			&& many[100].TargetsSet == 1);
		Check("the 102nd and 103rd are not", many[101].QueuedMission == Mission::None && many[101].TargetsSet == 0
			&& many[102].TargetsSet == 0);
		strike.FirstObject = nullptr;
		Game::IsActive = false;
	}
	Check("all destroyed", AirstrikeClass::Array.Count == 0);

	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
