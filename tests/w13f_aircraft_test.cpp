// VERIFIES 0x41C8B0
// VERIFIES 0x41CEF0
// VERIFIES 0x41CB20
// VERIFIES 0x41CB50
// VERIFIES 0x41CB60
// VERIFIES 0x41CBF0
// VERIFIES 0x41CDB0
// VERIFIES 0x41CAF0
// VERIFIES 0x41BA90
// VERIFIES 0x41B9F0
// VERIFIES 0x41B980
// VERIFIES 0x41B920
// VERIFIES 0x41B6A0
// VERIFIES 0x41B760
// VERIFIES 0x41B7D0
// VERIFIES 0x41B7F0
// VERIFIES 0x41B840
// VERIFIES 0x41B860
// VERIFIES 0x41C650
// VERIFIES 0x41C660
// VERIFIES 0x41C680
// VERIFIES 0x41C690
// VERIFIES 0x41B890
// VERIFIES 0x414A80
// VERIFIES 0x4158E0
// VERIFIES 0x415B10
// VERIFIES 0x41ADF0
// VERIFIES 0x4196B0
// VERIFIES 0x41A9E0
// VERIFIES 0x414080
// VERIFIES 0x41C210
// VERIFIES 0x41C500
// The aircraft type's leftovers and the first AircraftClass slots of wave
// 13a, on the wave 10a ground. Expected values by hand from the pseudocode
// and the disassembly; the hunt's delay is predicted with a copy of the
// scenario's generator.
#include "w13f_common.h"
#include "w12a_typerules.h"
#include "w24l_standinlocomotor.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "bullettype/bullettypeclass.h"
#include "cell/cellclass.h"
#include "game/globals.h"
#include "game/initialvalues.h"
#include "housetype/housetypeclass.h"
#include "mission/missioncontrolclass.h"
#include "runtime/fixes.h"
#include "runtime/crc.h"
#include "runtime/gamenew.h"
#include "runtime/indexclass.h"
#include "session/sessionclass.h"
#include "target/targetindex.h"
#include "types/warheadtypeclass.h"
#include "types/weapontypeclass.h"
#include "unittype/unittypeclass.h"

#include <cstring>

using namespace W13f;

namespace {

World * world = nullptr;

// --- the type --------------------------------------------------------------

void TestType()
{
	int const before = AircraftTypeClass::Array.Count;
	AircraftTypeClass * const type = new AircraftTypeClass("W13FJET");
	Check("type: listed at the end", AircraftTypeClass::Array.Count == before + 1
		&& AircraftTypeClass::Array.Items[before] == type);
	CheckIs("type: its index", type->ArrayIndex, before);
	Check("type: the ID", std::strcmp(type->ID, "W13FJET") == 0);
	Check("type: flags off", !type->Carryall && !type->Rotors && !type->CustomRotor && !type->Landable && !type->FlyBy
		&& !type->FlyBack && !type->AirportBound && !type->Fighter);
	Check("type: no trailer", type->Trailer == nullptr);
	CheckIs("type: spawn delay", type->SpawnDelay, 3);
	CheckIs("type: winged", type->SpeedType, 4);
	CheckIs("type: rate of turn", type->RotCount, 0x20);
	Check("type: parasiteable, considered an aircraft", type->Parasiteable && type->ConsideredAircraft);
	Check("type: no psionics, not organic, not bunkerable, not to the shroud", !type->ImmuneToPsionics
		&& !type->ImmuneToPsionicWeapons && !type->ImmuneToPoison && !type->Organic && !type->Bunkerable
		&& !type->MoveToShroud);

	// Find or make.
	Check("find or make: found, any case", AircraftTypeClass::FindOrAllocate("w13fjet") == type);
	Check("find or make: <none>", AircraftTypeClass::FindOrAllocate("<NONE>") == nullptr);
	Check("find or make: none", AircraftTypeClass::FindOrAllocate("None") == nullptr);
	CheckIs("find or make: nothing added", AircraftTypeClass::Array.Count, before + 1);
	AircraftTypeClass * const made = AircraftTypeClass::FindOrAllocate("W13FNEW");
	Check("find or make: a new type, listed", made != nullptr && made != type && std::strcmp(made->ID, "W13FNEW") == 0
		&& AircraftTypeClass::Array.Count == before + 2 && made->ArrayIndex == before + 1);

	// The CRC: TechnoTypeClass's part, then five flags and the index.
	type->Rotors = true;
	type->Fighter = true;
	CRCEngine mine;
	type->ComputeCRC(mine);
	CRCEngine expected;
	type->TechnoTypeClass::ComputeCRC(expected);
	expected(true);  // Rotors
	expected(false); // CustomRotor
	expected(false); // Landable
	expected(false); // AirportBound
	expected(true);  // Fighter
	expected(before); // ArrayIndex
	CheckIs("crc: the flags and the index after the base", mine(), expected());
	CRCEngine without;
	type->TechnoTypeClass::ComputeCRC(without);
	Check("crc: differs from the base's alone", mine() != without());

	CoordStruct size{};
	Check("dimension: one cell, two heights", type->Dimension2(&size) == &size && size.X == 0x100 && size.Y == 0x100
		&& size.Z == InitialValues::g_889f58 * 2);
	Check("no waypoints, no attack-move", !type->CanUseWaypoint() && !type->CanAttackMove());
	// AircraftClass is concrete since wave 21a: an aircraft of the type
	// for the house (left allocated, as the executable's objects are).
	static HouseTypeClass country; // Init reads the owner's country
	static HouseClass owner;
	owner.Type = &country;
	// The game registers its locomotor classes at start-up; the aircraft's
	// constructor makes the type's and raises a COM error without one, as
	// the executable does (FIX AircraftNewNoLocomotor).
	Platform_RegisterComClass(type->Locomotor, MakeStandInLocomotor);
	ObjectClass * const aircraft = type->CreateObject(&owner);
	Check("create: an aircraft of the type for the house", GameNewWorks<AircraftClass> && aircraft != nullptr
		&& aircraft->WhatAmI() == AbstractType::Aircraft && static_cast<AircraftClass *>(aircraft)->Type == type
		&& static_cast<AircraftClass *>(aircraft)->Owner == &owner);

	// The rotor shapes: no mix files in a test, so both come back null.
	AircraftTypeClass::LeftRotor = type;
	AircraftTypeClass::RightRotor = type;
	AircraftTypeClass::Load_Rotors();
	Check("rotors: asked for (none found)", AircraftTypeClass::LeftRotor == nullptr && AircraftTypeClass::RightRotor == nullptr);

	// The types stay allocated (the destructor is not converted).
	AircraftTypeClass::Array.Count = before;
}

// --- the aircraft ----------------------------------------------------------

struct Things
{
	HouseTypeClass Country;
	HouseClass House;
	HouseClass Enemy;
	AircraftTypeClass Type;
	Plane Jet;
	Motor Loco;
	Things()
	{
		House.Type = &Country;
		Enemy.Type = &Country;
		House.ArrayIndex = 0;
		Enemy.ArrayIndex = 1;
		Jet.Type = &Type;
		Jet.Owner = &House;
	}
	~Things()
	{
		Jet.Locomotor = nullptr;
		Jet.Airstrike = nullptr;
		Jet.Target = nullptr;
		Jet.Destination = nullptr;
		Jet.Passengers.FirstPassenger = nullptr;
		Jet.Type = nullptr;
		Jet.Owner = nullptr;
	}
};

void TestMissions()
{
	Things t;
	Plane & jet = t.Jet;
	// On a run without an airstrike only another run is taken.
	for (Mission const run : {Mission::Retreat, Mission::ParadropApproach, Mission::ParadropOverfly,
		Mission::SpyplaneApproach, Mission::SpyplaneOverfly}) {
		jet.CurrentMission = run;
		jet.QueuedMission = Mission::None;
		jet.AircraftClass::QueueMission(Mission::Attack, false);
		Check("queue: a run keeps out Attack", jet.QueuedMission == Mission::None);
		jet.AircraftClass::QueueMission(Mission::SpyplaneOverfly, false);
		Check("queue: a run takes another run", jet.QueuedMission == Mission::SpyplaneOverfly || run == Mission::SpyplaneOverfly);
		jet.AircraftClass::ForceMission(Mission::Guard);
		Check("force: a run keeps out Guard", jet.CurrentMission == run);
		jet.AircraftClass::ForceMission(Mission::Retreat);
		Check("force: a run takes Retreat", jet.CurrentMission == Mission::Retreat);
	}
	// With an airstrike anything goes.
	int strike = 0;
	jet.Airstrike = reinterpret_cast<AirstrikeClass *>(&strike);
	jet.CurrentMission = Mission::Retreat;
	jet.QueuedMission = Mission::None;
	jet.AircraftClass::QueueMission(Mission::Attack, false);
	Check("queue: an airstrike plane on a run takes Attack", jet.QueuedMission == Mission::Attack);
	jet.AircraftClass::ForceMission(Mission::Guard);
	Check("force: likewise Guard", jet.CurrentMission == Mission::Guard);
	jet.Airstrike = nullptr;
	// Off a run anything goes.
	jet.CurrentMission = Mission::Guard;
	jet.QueuedMission = Mission::None;
	jet.AircraftClass::QueueMission(Mission::Hunt, false);
	Check("queue: off a run, Hunt", jet.QueuedMission == Mission::Hunt);
	jet.AircraftClass::ForceMission(Mission::Move);
	Check("force: off a run, Move", jet.CurrentMission == Mission::Move && jet.QueuedMission == Mission::None);
}

void TestFloor()
{
	Things t;
	Plane & jet = t.Jet;
	RulesClass & rules = *RulesClass::Instance;
	Place(jet, Centre(5, 5));
	jet.Height = 0;
	Check("plain: on the floor at height 0", jet.AircraftClass::IsOnFloor() && !jet.AircraftClass::IsInAir());
	jet.Height = Unsorted::LevelHeight * 2;
	Check("plain: in the air two levels up", !jet.AircraftClass::IsOnFloor() && jet.AircraftClass::IsInAir());
	Check("plain: strange on the floor only", !jet.IsStrange());
	// A V3 rocket and a dreadnought missile: as their locomotor moves.
	jet.Locomotor = &t.Loco;
	for (int which = 0; which < 2; ++which) {
		AircraftTypeClass ** const slot = which == 0 ? &rules.V3Rocket.Type : &rules.DMisl.Type;
		*slot = &t.Type;
		t.Loco.Moving = true;
		Check("missile: moving is in the air (whatever the height)", !jet.AircraftClass::IsOnFloor()
			&& jet.AircraftClass::IsInAir());
		t.Loco.Moving = false;
		jet.Height = Unsorted::LevelHeight * 4;
		Check("missile: standing is on the floor", jet.AircraftClass::IsOnFloor() && !jet.AircraftClass::IsInAir());
		*slot = nullptr;
	}
	// No type at all: compared with the rules' types, both null here, it
	// is a missile (the locomotor standing: on the floor). FIX
	// AircraftMissileNoType: no missile, ObjectClass's answer.
	jet.Type = nullptr;
	if constexpr (Fixes::Enabled) {
		Check("no type: ObjectClass's answer", !jet.AircraftClass::IsOnFloor() && jet.AircraftClass::IsInAir());
	} else {
		Check("no type: a missile, as its locomotor stands", jet.AircraftClass::IsOnFloor()
			&& !jet.AircraftClass::IsInAir());
	}
	jet.Type = &t.Type;
}

void TestFlyControl()
{
	Things t;
	Plane & jet = t.Jet;
	RulesClass & rules = *RulesClass::Instance;
	TechnoClass * links[1] = {nullptr};
	TechnoClass ** const savedItems = jet.RadioLinks.Items;
	int const savedCapacity = jet.RadioLinks.Capacity;
	jet.RadioLinks.Items = links;
	jet.RadioLinks.Capacity = 1;
	static BuildingTypeClass padType;
	static FakeBuilding pad;
	pad.Type = &padType;
	FakeUnit cargo;

	// Landing altitude.
	t.Type.Carryall = false;
	CheckIs("altitude: not a carryall", jet.Landing_Altitude(), 0);
	t.Type.Carryall = true;
	CheckIs("altitude: an empty carryall out of contact", jet.Landing_Altitude(), 0);
	jet.Passengers.FirstPassenger = &cargo;
	CheckIs("altitude: a loaded carryall", jet.Landing_Altitude(), 100);
	jet.Passengers.FirstPassenger = nullptr;
	links[0] = &pad;
	jet.CurrentMission = Mission::Guard;
	CheckIs("altitude: an empty carryall in contact", jet.Landing_Altitude(), 100);
	jet.CurrentMission = Mission::Enter;
	CheckIs("altitude: entering a plain building", jet.Landing_Altitude(), 100);
	padType.UnitRepair = true;
	CheckIs("altitude: entering a repair bay", jet.Landing_Altitude(), 0);
	padType.UnitRepair = false;
	padType.Helipad = true;
	CheckIs("altitude: entering a helipad", jet.Landing_Altitude(), 0);
	jet.Passengers.FirstPassenger = &cargo;
	CheckIs("altitude: a loaded carryall entering a helipad", jet.Landing_Altitude(), 100);
	jet.Passengers.FirstPassenger = nullptr;
	padType.Helipad = false;
	t.Type.Carryall = false;
	CheckIs("altitude: in contact, not a carryall", jet.Landing_Altitude(), 0);

	// Landing direction: the link's body facing, the aircraft's own turret
	// facing when loaded, else PoseDir.
	pad.PrimaryFacing.SetCurrent(Dir(0x5000)); // (0x5000 >> 12 = 5, +1 = 6) >> 1 = 3
	CheckIs("direction: the link's facing", jet.Landing_Direction(), 3);
	pad.PrimaryFacing.SetCurrent(Dir(0xF000)); // (15 + 1) >> 1 = 8, & 7 = 0
	CheckIs("direction: the link's facing wraps", jet.Landing_Direction(), 0);
	links[0] = nullptr;
	jet.Passengers.FirstPassenger = &cargo;
	jet.SecondaryFacing.SetCurrent(Dir(0x2000)); // (2 + 1) >> 1 = 1
	jet.PrimaryFacing.SetCurrent(Dir(0x8000));
	CheckIs("direction: loaded, the turret's facing", jet.Landing_Direction(), 1);
	CheckIs("loaded", jet.Is_Loaded(), 1);
	jet.Passengers.FirstPassenger = nullptr;
	CheckIs("not loaded", jet.Is_Loaded(), 0);
	int const savedPose = rules.PoseDir;
	rules.PoseDir = 77;
	CheckIs("direction: PoseDir as it stands", jet.Landing_Direction(), 77);
	rules.PoseDir = savedPose;

	// Strafing: weapon 0 with a projectile of ROT 0 or 1 that is not Inviso.
	WeaponTypeClass gun;
	BulletTypeClass shell;
	gun.Projectile = &shell;
	CheckIs("strafe: no weapon", jet.Is_Strafe(), 0);
	t.Type.Weapon[0].WeaponType = &gun;
	shell.ROT = 1;
	CheckIs("strafe: ROT 1", jet.Is_Strafe(), 1);
	shell.ROT = 2;
	CheckIs("strafe: ROT 2 homes", jet.Is_Strafe(), 0);
	shell.ROT = 0;
	shell.Inviso = true;
	CheckIs("strafe: Inviso", jet.Is_Strafe(), 0);
	t.Type.Weapon[0].WeaponType = nullptr;

	CheckIs("fighter: no", jet.Is_Fighter(), 0);
	t.Type.Fighter = true;
	CheckIs("fighter: yes", jet.Is_Fighter(), 1);
	t.Type.Fighter = false;
	jet.IsLocked = true;
	CheckIs("locked", jet.Is_Locked(), 1);
	jet.IsLocked = false;
	CheckIs("not locked", jet.Is_Locked(), 0);

	// The interface entries of AddRef / Release: AbstractClass's answer.
	CheckIs("add ref", static_cast<long long>(jet.AddRef()), 1);
	CheckIs("release", static_cast<long long>(jet.Release()), 1);

	jet.RadioLinks.Items = savedItems;
	jet.RadioLinks.Capacity = savedCapacity;
	pad.Type = nullptr;
}

void TestLeavingMap()
{
	Things t;
	Plane & jet = t.Jet;
	FakeObject thing;
	jet.IsInPlayfield = true;
	jet.CurrentMission = Mission::Guard;
	jet.Spawned = true;
	Check("leaving: spawned, no team", jet.IsLeavingMap());
	jet.Spawned = false;
	Check("staying: not spawned", !jet.IsLeavingMap());
	jet.Spawned = true;
	jet.Target = &thing;
	Check("staying: a target", !jet.IsLeavingMap());
	jet.CurrentMission = Mission::SpyplaneOverfly;
	Check("leaving: a target on the spy plane's overfly", jet.IsLeavingMap());
	jet.Target = nullptr;
	jet.CurrentMission = Mission::ParadropApproach;
	Check("staying: paradrop approach", !jet.IsLeavingMap());
	jet.CurrentMission = Mission::ParadropOverfly;
	Check("staying: paradrop overfly", !jet.IsLeavingMap());
	jet.CurrentMission = Mission::Guard;
	jet.IsInPlayfield = false;
	Check("staying: off the playfield", !jet.IsLeavingMap());
}

// The generator's next draw from 0 to 2.
int NextDraw()
{
	Randomizer copy = ScenarioClass::Instance->Random;
	return copy.RandomRanged(0, 2);
}

void TestHunt()
{
	Things t;
	Plane & jet = t.Jet;
	FakeObject prey;
	FakeObject bird;
	Place(jet, Centre(5, 5, 600));
	jet.CurrentMission = Mission::Hunt;
	MissionControlClass & control = MissionControlClass::Array[static_cast<int>(Mission::Hunt)];
	double const savedRate = control.Rate;
	control.Rate = 0.5; // 450 frames
	jet.Ammo = 0;
	int const draw = NextDraw();
	CheckIs("hunt, no ammo: back in 450 frames and a draw", jet.AircraftClass::Mission_Hunt(), 450 + draw);
	CheckIs("hunt, no ammo: idle", jet.EnterIdles, 1);
	Check("hunt, no ammo: idle as (false, true)", !jet.LastEnterIdleInitial && jet.LastEnterIdleUnused);
	control.Rate = 0.1; // 90.00000000000001 chopped: 90
	int const draw2 = NextDraw();
	CheckIs("hunt, no ammo: 0.1 of 900", jet.AircraftClass::Mission_Hunt(), 90 + draw2);
	control.Rate = savedRate;

	jet.Ammo = 5;
	jet.EnterIdles = 0;
	int const savedMode = SessionClass::Instance.GameMode;
	SessionClass::Instance.GameMode = 0;
	jet.Threat = nullptr;
	CheckIs("hunt: nothing found", jet.AircraftClass::Mission_Hunt(), 1);
	Check("hunt: a campaign asks for kind 0 only", jet.ThreatsAsked.size() == 1 && jet.ThreatsAsked[0] == 0
		&& jet.LastThreatCoords.X == jet.Location.X && jet.LastThreatCoords.Z == 600);
	CheckIs("hunt: nothing found, idle", jet.EnterIdles, 1);
	jet.ThreatsAsked.clear();
	jet.Threat = &prey;
	jet.QueuedMission = Mission::None;
	CheckIs("hunt: found", jet.AircraftClass::Mission_Hunt(), 1);
	Check("hunt: found, the target taken, Attack queued", jet.Target == &prey && jet.QueuedMission == Mission::Attack
		&& jet.EnterIdles == 1);
	jet.ThreatsAsked.clear();
	jet.Target = nullptr;
	SessionClass::Instance.GameMode = 1;
	jet.AirThreat = &bird;
	jet.AircraftClass::Mission_Hunt();
	Check("hunt, skirmish: 0x40 first, found", jet.ThreatsAsked.size() == 1 && jet.ThreatsAsked[0] == 0x40
		&& jet.Target == &bird);
	jet.ThreatsAsked.clear();
	jet.Target = nullptr;
	jet.AirThreat = nullptr;
	jet.AircraftClass::Mission_Hunt();
	Check("hunt, skirmish: then 0", jet.ThreatsAsked.size() == 2 && jet.ThreatsAsked[0] == 0x40
		&& jet.ThreatsAsked[1] == 0 && jet.Target == &prey);
	jet.ThreatsAsked.clear();
	jet.QueuedMission = Mission::None;
	jet.AircraftClass::Mission_Hunt();
	Check("hunt: with a target, Attack at once", jet.ThreatsAsked.empty() && jet.QueuedMission == Mission::Attack);
	SessionClass::Instance.GameMode = savedMode;
	jet.Target = nullptr;
}

void TestParadrop()
{
	Things t;
	Plane & jet = t.Jet;
	FakeObject zone;
	Place(jet, Centre(2, 2));
	Place(zone, Centre(8, 2));
	jet.CurrentMission = Mission::ParadropApproach;
	jet.NumParadropsLeft = 5;
	CheckIs("approach, no target", jet.AircraftClass::Mission_ParaDropApproach(), 3);
	Check("approach, no target: no destination, Retreat", jet.DestinationsSet == 1 && jet.LastDestinationSet == nullptr
		&& jet.QueuedMission == Mission::Retreat);
	jet.Target = &zone;
	jet.QueuedMission = Mission::None;
	CheckIs("approach, no destination", jet.AircraftClass::Mission_ParaDropApproach(), 3);
	Check("approach, no destination: heads for the target", jet.DestinationsSet == 2 && jet.LastDestinationSet == &zone
		&& jet.QueuedMission == Mission::None);
	jet.Destination = &zone;
	// 6 cells away: 1536 leptons, over the radius (0x400).
	CheckIs("approach, far", jet.AircraftClass::Mission_ParaDropApproach(), 3);
	Check("approach, far: nothing", jet.QueuedMission == Mission::None && jet.NumParadropsLeft == 5);
	Place(zone, Centre(6, 2)); // 1024: within
	CheckIs("approach, near", jet.AircraftClass::Mission_ParaDropApproach(), 3);
	Check("approach, near: overfly, one drop fewer", jet.QueuedMission == Mission::ParadropOverfly
		&& jet.NumParadropsLeft == 4);
}

void TestKickOut()
{
	Things t;
	Plane & jet = t.Jet;
	Passenger soldier;
	Place(jet, Centre(5, 5, 300));
	// The table at 0x817A58: 4, 5, 3, 7, 1, 0, 6, 2 (south, south-west,
	// south-east, north-west, north-east, north, west, east).
	soldier.Answers = {7, 7, 0};
	CheckIs("kick out: placed", jet.AircraftClass::KickOutUnit(&soldier, CellStruct{9, 9}), 1);
	Check("kick out: three cells asked", soldier.Asked.size() == 3 && soldier.Asked[0] == &world->At(5, 6)
		&& soldier.Asked[1] == &world->At(4, 6) && soldier.Asked[2] == &world->At(6, 6));
	Check("kick out: the question's arguments", soldier.LastFacing == -1 && soldier.LastLevel == -1
		&& soldier.LastSource == nullptr && soldier.LastAlt);
	Check("kick out: put down where the aircraft is, facing south-east (3 * 32)", soldier.Unlimbos == 1
		&& soldier.LastUnlimboCoords.X == jet.Location.X && soldier.LastUnlimboCoords.Z == 300
		&& soldier.LastUnlimboFacing == static_cast<DirType>(0x60));
	Check("kick out: told to move to the cell (0, 0)", soldier.QueuedMission == Mission::Move
		&& soldier.LastDestinationSet == MapClass::Instance.GetCellAt(CellStruct{0, 0}));
	Check("kick out: the link asked, then unload", jet.Sends.size() == 1 && jet.Sends[0] == RadioCommand::RequestLink
		&& jet.LastSendTarget == &soldier && jet.FirstLinkSends.size() == 1
		&& jet.FirstLinkSends[0] == RadioCommand::RequestUnload);

	// Every cell taken: the entry after the table (4, south) is the facing.
	Passenger second;
	second.Answers = {1, 1, 1, 1, 1, 1, 1, 1};
	jet.SendAnswer = RadioCommand::AnswerNegative;
	CheckIs("kick out, all taken: placed anyway", jet.AircraftClass::KickOutUnit(&second, CellStruct{0, 0}), 1);
	Check("kick out, all taken: eight asked, facing south", second.Asked.size() == 8
		&& second.LastUnlimboFacing == static_cast<DirType>(0x80));
	Check("kick out: a refused link asks no unload", jet.Sends.size() == 2 && jet.FirstLinkSends.size() == 1);

	// A failed Unlimbo: 0, nothing more.
	Passenger third;
	third.UnlimboResult = false;
	CheckIs("kick out: not placed", jet.AircraftClass::KickOutUnit(&third, CellStruct{0, 0}), 0);
	Check("kick out: not placed, no move", third.QueuedMission == Mission::None && third.DestinationsSet == 0
		&& jet.Sends.size() == 2);
}

// The see test's measure (wave 12b): the cells walked lose the plot mark.
unsigned const Plot = static_cast<unsigned>(CellFlag::IsPlot);

int Reach(int cx, int cy)
{
	auto walked = [](int x, int y) { return (world->At(x, y).Flags & Plot) == 0; };
	if (!walked(cx, cy)) {
		return 0;
	}
	int reach = 0;
	for (int r = 1; r <= 6; ++r) {
		if (cx + r < World::Side && walked(cx + r, cy)) {
			reach = r;
		}
	}
	return reach;
}

void Unwalk()
{
	for (int y = 0; y < World::Side; ++y) {
		for (int x = 0; x < World::Side; ++x) {
			world->At(x, y).Flags |= Plot;
			world->At(x, y).AltFlags = 0;
		}
	}
}

// The cells walked, as a list of flags.
std::vector<bool> WalkedCells()
{
	std::vector<bool> walked;
	for (int y = 0; y < World::Side; ++y) {
		for (int x = 0; x < World::Side; ++x) {
			walked.push_back((world->At(x, y).Flags & Plot) == 0);
		}
	}
	return walked;
}

int Look(Plane & jet, unsigned first)
{
	Unwalk();
	jet.AircraftClass::See(first, 0);
	return Reach(7, 7);
}

// What RevealArea2 walks by itself for these arguments (the map clips the
// larger radii, so the walks are compared, not their reach).
std::vector<bool> Walk(Plane & jet, int radius, bool outer, bool fog, bool heightCheck)
{
	Unwalk();
	MapClass::Instance.RevealArea2(&jet.Location, radius, jet.Owner, outer, false, fog, heightCheck, false);
	return WalkedCells();
}

void TestSee()
{
	Things t;
	Plane & jet = t.Jet;
	HouseClass * const savedPlayer = HouseClass::CurrentPlayer;
	HouseClass::CurrentPlayer = &t.House;
	RulesClass & rules = *RulesClass::Instance;
	bool const savedHeight = rules.RevealByHeight;
	rules.RevealByHeight = false;
	jet.Location = CoordStruct{7 * 256 + 128, 7 * 256 + 128, 0};
	t.Type.Sight = 3;
	jet.Height = 0;
	CheckIs("on the ground: one cell", Look(jet, 0), 1);
	jet.Height = 500;
	CheckIs("in the air: its sight", Look(jet, 0), 3);
	// The first argument's low byte is RevealArea2's outerRingsOnly: with
	// a radius of 3 the centre is left out.
	CheckIs("in the air, outer rings: not the centre", Look(jet, 0x101), 0);
	std::vector<bool> const outerSeen = WalkedCells();
	Check("in the air, outer rings: RevealArea2's outer walk", outerSeen == Walk(jet, 3, true, false, true)
		&& outerSeen != Walk(jet, 3, false, false, true));
	CheckIs("in the air, the high bytes do not count", Look(jet, 0x100), 3);
	t.Type.Sight = 0;
	unsigned const savedFlags = ScenarioClass::Instance->SpecialFlags;
	ScenarioClass::Instance->SpecialFlags &= ~static_cast<unsigned>(ScenarioFlag::FogOfWar);
	CheckIs("in the air without sight, no fog: nothing", Look(jet, 0), 0);
	ScenarioClass::Instance->SpecialFlags |= static_cast<unsigned>(ScenarioFlag::FogOfWar);
	// AircraftFogReveal (the constructor's 6 until the rules declare it).
	// (The height check, under half the flight level, counts only with
	// RevealByHeight, off here.)
	bool const low = jet.Height < rules.FlightLevel / 2;
	Look(jet, 0);
	std::vector<bool> const fogSeen = WalkedCells();
	Check("in the air without sight, fog: the fog reveal's walk", fogSeen == Walk(jet, 6, false, true, low)
		&& fogSeen != Walk(jet, 3, false, true, low));
	ScenarioClass::Instance->SpecialFlags = savedFlags;
	HouseClass::CurrentPlayer = nullptr;
	t.Type.Sight = 3;
	CheckIs("not the player's: nothing", Look(jet, 0), 0);
	HouseClass::CurrentPlayer = savedPlayer;
	rules.RevealByHeight = savedHeight;
}

void TestCellOccupied()
{
	Things t;
	Plane & jet = t.Jet;
	CellClass & cell = world->At(6, 6);
	world->Reset();
	CheckIs("clear cell: free", jet.AircraftClass::IsCellOccupied(&cell, FacingType::North, 0, nullptr, false), 0);
	// An enemy unit standing there: the cell must be clear for a Winged
	// mover, which a unit does not block (IsClearToMove ignores ground
	// units for speed type 4? no: it is asked; see the answer).
	FakeUnit enemy;
	enemy.Owner = &t.Enemy;
	FakeUnit friendUnit;
	friendUnit.Owner = &t.House;
	// The answer the cell gives a Winged mover with this object on it.
	cell.FirstObject = &enemy;
	int const clear = cell.IsClearToMove(4, false, false, -1, static_cast<MovementZone>(0), -1, true) ? 0 : 7;
	CheckIs("enemy unit: as the cell answers", jet.AircraftClass::IsCellOccupied(&cell, FacingType::North, 0, nullptr, false), clear);
	enemy.CloakState = 2;
	CheckIs("cloaked enemy: free", jet.AircraftClass::IsCellOccupied(&cell, FacingType::North, 0, nullptr, false), 0);
	enemy.CloakState = 0;
	Unsorted::ScenarioInit = 1;
	CheckIs("enemy while loading: free", jet.AircraftClass::IsCellOccupied(&cell, FacingType::North, 0, nullptr, false), 0);
	Unsorted::ScenarioInit = 0;
	cell.FirstObject = &friendUnit;
	friendUnit.CloakState = 2;
	int const clearFriend = cell.IsClearToMove(4, false, false, -1, static_cast<MovementZone>(0), -1, true) ? 0 : 7;
	CheckIs("cloaked friend: as the cell answers", jet.AircraftClass::IsCellOccupied(&cell, FacingType::North, 0, nullptr, false),
		clearFriend);
	cell.FirstObject = nullptr;

	// The player's own aircraft in a campaign avoids the shroud.
	int const savedMode = SessionClass::Instance.GameMode;
	SessionClass::Instance.GameMode = 0;
	jet.IsOwnedByCurrentPlayer = true;
	CoordStruct centre{};
	cell.GetCoords(&centre);
	int const shrouded = MapClass::Instance.IsLocationShrouded(centre) ? 7 : 0;
	CheckIs("player's, campaign: the shroud decides", jet.AircraftClass::IsCellOccupied(&cell, FacingType::North, 0, nullptr, false),
		shrouded);
	jet.Spawned = true;
	CheckIs("player's spawned: free", jet.AircraftClass::IsCellOccupied(&cell, FacingType::North, 0, nullptr, false), 0);
	SessionClass::Instance.GameMode = savedMode;
	jet.IsOwnedByCurrentPlayer = false;
	jet.Spawned = false;
}

void TestFireError()
{
	Things t;
	Plane & jet = t.Jet;
	// The wave 11u fire test's armed shooter, as an aircraft, at a vehicle
	// one cell east.
	WeaponTypeClass gun;
	WarheadTypeClass warhead;
	BulletTypeClass bullet;
	bullet.AG = true;
	gun.Projectile = &bullet;
	gun.Warhead = &warhead;
	gun.Range = 1024;
	gun.Damage = 50;
	gun.Burst = 1;
	for (double & verse : warhead.Verses) {
		verse = 1.0;
	}
	t.Type.Weapon[0].WeaponType = &gun;
	t.Type.Strength = 100;
	UnitTypeClass targetType;
	targetType.Strength = 100;
	FakeUnit east;
	east.Type = &targetType;
	east.Owner = &t.Enemy;
	Place(jet, Centre(5, 5));
	Place(east, Centre(6, 5));
	LentLocomotor eastLegs(east); // the executable asks a target's layer
	jet.Ammo = 3;
	DirStruct toward;
	jet.GetTargetDirection(&toward, &east);
	jet.PrimaryFacing.SetCurrent(toward);
	jet.SecondaryFacing.SetCurrent(toward);
	CheckIs("fire error: the base allows it", jet.TechnoClass::GetFireError(&east, 0, false), 0);
	CheckIs("fire error: facing it", jet.AircraftClass::GetFireError(&east, 0, false), 0);
	// The base's refusals come first.
	CheckIs("fire error: no target, the base's ILLEGAL", jet.AircraftClass::GetFireError(nullptr, 0, false), 5);
	// Passengers announced but none aboard: AMMO.
	jet.HasPassengers = true;
	CheckIs("fire error: passengers to drop, none aboard", jet.AircraftClass::GetFireError(&east, 0, false), 1);
	FakeUnit cargo;
	jet.Passengers.FirstPassenger = &cargo;
	CheckIs("fire error: passengers aboard", jet.AircraftClass::GetFireError(&east, 0, false), 0);
	jet.Passengers.FirstPassenger = nullptr;
	jet.HasPassengers = false;
	// The turret (secondary facing) more than 0x800 off: FACING.
	jet.SecondaryFacing.SetCurrent(Dir(static_cast<unsigned short>(toward.Raw + 0x801)));
	CheckIs("fire error: 0x801 off", jet.AircraftClass::GetFireError(&east, 0, false), 2);
	jet.SecondaryFacing.SetCurrent(Dir(static_cast<unsigned short>(toward.Raw - 0x800)));
	CheckIs("fire error: 0x800 off is close enough", jet.AircraftClass::GetFireError(&east, 0, false), 0);
	jet.SecondaryFacing.SetCurrent(Dir(static_cast<unsigned short>(toward.Raw + 0x8000)));
	CheckIs("fire error: behind", jet.AircraftClass::GetFireError(&east, 0, false), 2);
	jet.PrimaryFacing.SetCurrent(Dir(static_cast<unsigned short>(toward.Raw + 0x8000)));
	jet.SecondaryFacing.SetCurrent(toward);
	CheckIs("fire error: the body's facing does not count", jet.AircraftClass::GetFireError(&east, 0, false), 0);
	jet.SecondaryFacing.SetCurrent(Dir(static_cast<unsigned short>(toward.Raw + 0x8000)));
	t.Type.Fighter = true;
	CheckIs("fire error: a fighter fires any way", jet.AircraftClass::GetFireError(&east, 0, false), 0);
	t.Type.Fighter = false;
	t.Type.Weapon[0].WeaponType = nullptr;
}

void TestDestructor()
{
	int const before = AircraftClass::Array.Count;
	{
		HouseTypeClass country;
		HouseClass owner;
		owner.Type = &country;
		AircraftTypeClass type;
		type.ArrayIndex = 0; // the owner's counts are indexed by it
		// A locomotor class for the type (FIX AircraftNewNoLocomotor, as
		// in TestType).
		Platform_RegisterComClass(type.Locomotor, MakeStandInLocomotor);
		// The constructor lists the aircraft and indexes it.
		Concrete<AircraftClass> * const jet = new Concrete<AircraftClass>(&type, &owner);
		int const id = jet->Fetch_ID();
		Check("dtor: listed and indexed", AircraftClass::Array.Count == before + 1 && TargetIndex.Is_Present(id));
		Game::IsActive = false;
		jet->Locomotor = nullptr;
		delete jet;
		Check("dtor: no longer listed nor indexed", AircraftClass::Array.Count == before && !TargetIndex.Is_Present(id));
	}
	// The index's growth (0x41C500): by `amount`, the pairs kept.
	IndexClass<AbstractClass *> index;
	FakeObject a;
	index.Add_Index(3, &a);
	Check("index growth: negative refused", !index.Increase_Table_Size(-1));
	int const size = index.IndexSize;
	Check("index growth: by 5", index.Increase_Table_Size(5) && index.IndexSize == size + 5 && index.IndexCount == 1
		&& index.IndexTable[0].ID == 3 && index.IndexTable[0].Data == &a);
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	static World w;
	world = &w;
	TestType();
	TestMissions();
	TestFloor();
	TestFlyControl();
	TestLeavingMap();
	TestHunt();
	TestParadrop();
	TestKickOut();
	TestSee();
	TestCellOccupied();
	TestFireError();
	TestDestructor();
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
