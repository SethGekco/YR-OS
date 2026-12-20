// TechnoClass's greatest-threat search (slot 241) on the wave 10a ground,
// watched through tests/w14u_threatwatch.h: which candidates it weighs
// (CanAutoTargetObject's SelectWeapon), asks the fire error about, lets
// past the class bits, which guard range it asks and what it answers.
// Expected values by hand from the disassembly: the candidates stand in
// TechnoClass::Array in the order they were made (vehicle, soldier,
// building, aircraft, prey); a candidate the class bits let through stops
// at its disguise except the prey, which is weighed a second time by
// ThreatCoeffients and found. The rings around cell (5, 5): ring 1 is
// looked at as (4, 4), (4, 6), (5, 4), (5, 6), (6, 4), (6, 6), (4, 5),
// (6, 5). The wall margin: a gun of 1280 leptons 362 leptons from the
// middle of (4, 4) (sqrt(2 * 256^2) = 362.04).
// VERIFIES 0x6F8DF0
#include "w14u_threatwatch.h"
#include "w12a_typerules.h"
#include "w24l_standinlocomotor.h"

#include "aircraft/aircrafttrackerclass.h"
#include "bullettype/bullettypeclass.h"
#include "library/library.h"
#include "overlaytype/overlaytypeclass.h"
#include "session/sessionclass.h"
#include "types/warheadtypeclass.h"
#include "types/weapontypeclass.h"

#include <cstdio>
#include <initializer_list>

using W10a::Check;
using W10a::CheckIs;
using W14u::Seen;
using W14u::Watch;

namespace {

using List = std::vector<AbstractClass const *>;

CoordStruct Centre(int x, int y)
{
	return CoordStruct{x * 256 + 128, y * 256 + 128, 0};
}

void Place(TechnoClass & t, HouseClass & owner, int x, int y)
{
	t.Owner = &owner;
	t.Location = Centre(x, y);
	t.InLimbo = false;
	t.IsOnMap = true;
	t.IsAlive = true;
	t.Health = 100;
	t.EstimatedHealth = 100;
	t.IsInPlayfield = true;
	t.CurrentMission = Mission::Guard;
}

bool Is(Seen const & seen, std::vector<int> const & ranges, List const & weighed, List const & errors,
	List const & classed, AbstractClass const * result)
{
	return seen.Searches == 1 && seen.Ranges == ranges && seen.Weighed == weighed && seen.Errors == errors
		&& seen.Classed == classed && seen.Result == result;
}

void Run(W10a::World & world)
{
	W14u::Field & f = W14u::TheField();
	// The search asks the candidates' layers: the stand-in's ground
	// unless Layered says otherwise.
	LentLocomotor lent(f.Vehicle, f.Soldier, f.Plane, f.Prey);
	f.In();
	AbstractClass const * const V = &f.Vehicle;
	AbstractClass const * const S = &f.Soldier;
	AbstractClass const * const W = &f.Works;
	AbstractClass const * const P = &f.Plane;
	AbstractClass const * const Prey = &f.Prey;

	HouseTypeClass country;
	HouseClass home;
	home.Type = &country;
	home.ArrayIndex = 0;
	home.EnemyHouseIndex = W14u::Field::EnemyIndex;
	RulesClass & rules = *RulesClass::Instance;
	for (auto & difficulty : rules.Difficulties) {
		difficulty.DestroyWalls = false;
	}
	SessionClass::Instance.GameMode = 0;

	UnitTypeClass mine;
	W14u::Searcher<FakeUnit> me;
	me.Type = &mine;
	Place(me, home, 5, 5);
	CoordStruct where = Centre(5, 5);
	auto search = [&](unsigned threat, bool only = false) {
		return Watch([&] { return me.TechnoClass::GreatestThreat(threat, &where, only); });
	};

	// The calls are counted (0xA8EC34), also those that look at nothing:
	// a human player's NoAutoFire type.
	mine.NoAutoFire = true;
	home.IsHumanPlayer = true;
	int const calls = TechnoClass::GreatestThreatCalls;
	Seen seen = search(0x10);
	Check("NoAutoFire, human: nothing", Is(seen, {}, {}, {}, {}, nullptr));
	CheckIs("counted", TechnoClass::GreatestThreatCalls, calls + 1);
	home.IsHumanPlayer = false;
	Check("NoAutoFire, computer: searched", search(0x10).Result == Prey);
	mine.NoAutoFire = false;

	// Neither bit 0 nor 1: every techno on the ground layer (its own
	// house's skipped), the class bits per threat.
	Check("infantry (8)", Is(search(0x8), {}, {V, S, W, P, Prey}, {V, S, W, P, Prey}, {S}, nullptr));
	Check("vehicles (0x10), aircraft added after",
		Is(search(0x10), {}, {V, S, W, P, Prey, Prey}, {V, S, W, P, Prey}, {V, P, Prey}, Prey));
	Check("aircraft (4): AircraftClass::Array first",
		Is(search(0x4), {}, {P, V, S, W, P, Prey}, {P, V, S, W, P, Prey}, {P, P}, nullptr));
	// 0x8000 is one of 0x1BA60 (buildings) and skips the fire error; the
	// prey is weighed, then refused as no occupiable building.
	Check("occupiable (0x8010)",
		Is(search(0x8010), {}, {V, S, W, P, Prey, Prey}, {}, {V, W, P, Prey}, nullptr));
	// Civilians: all three classes (the standing aircraft as strange),
	// never picked.
	Check("civilians (0x100)", Is(search(0x100), {}, {V, S, W, P, Prey}, {V, S, W, P, Prey}, {V, S, W, P, Prey}, nullptr));

	// Only the chosen enemy; only allies (0x4000).
	Check("only the enemy, it", search(0x10, true).Result == Prey);
	home.EnemyHouseIndex = -1;
	Check("only the enemy, none", Is(search(0x10, true), {}, {}, {}, {}, nullptr));
	Check("no enemy, not only", search(0x10).Result == Prey);
	home.EnemyHouseIndex = W14u::Field::EnemyIndex;
	Check("allies only", Is(search(0x4010), {}, {}, {}, {}, nullptr));

	// A healing vehicle: allies only (0x4010 for 0), an ally on the
	// ground weighed and let past the class bits (a vehicle mends what is
	// strange, slot 32: any vehicle but a NonVehicle). Its warhead must do
	// something (Verses above 0.02).
	W14u::Candidate<FakeUnit> pal;
	pal.Type = &f.VehicleType;
	Place(pal, home, 7, 7);
	pal.LastLayer = Layer::Ground;
	WarheadTypeClass mend;
	WeaponTypeClass heal;
	heal.Damage = -10;
	heal.Warhead = &mend;
	for (double & verses : mend.Verses) {
		verses = 1.0;
	}
	mine.Weapon[0].WeaponType = &heal;
	Check("healer: the ally", Is(search(0), {}, {&pal}, {&pal}, {&pal}, nullptr));
	mine.Weapon[0].WeaponType = nullptr;
	Check("not a healer: no ally", search(0x10).Weighed == List({V, S, W, P, Prey, Prey}));
	pal.LastLayer = Layer::None;

	// Library Delta 4 (Phobos 0.4): a healing vehicle whose healing
	// projectile may be fired at aircraft takes an allied wounded aircraft
	// in the air: the aircraft bit kept (AircraftClass::Array weighed
	// first, its ally not passed over) and the height let pass. Delta 3:
	// gamemd's, the aircraft weighed by the techno scan only and refused
	// for its height; without AA= the same.
	{
		BulletTypeClass shell;
		shell.AA = true;
		heal.Projectile = &shell;
		mine.Weapon[0].WeaponType = &heal;
		HouseClass * const enemy = f.Plane.Owner;
		int const health = f.Plane.Health;
		f.Plane.Owner = &home;
		f.Plane.Health = 50;
		f.Plane.Height = 600;
		f.Plane.Layered = Layer::Air;
		f.Plane.Disguised = false;
		Library::Clear();
		Library::Select(Library::Id::Delta3);
		Seen const before = search(0);
		Library::Clear();
		Library::Select(Library::Id::Delta4);
		Seen const after = search(0);
		shell.AA = false;
		Seen const ground = search(0);
		Library::Clear();
		// Delta 3: the techno scan's aircraft refused for its height before
		// the disguise is asked.
		Check("delta3: refused in the air", Is(before, {}, {P}, {P}, {}, nullptr));
		// Delta 4: AircraftClass::Array's, past the classes and weighed again
		// by the threat coefficients, then the techno scan's the same.
		Check("delta4: the aircraft taken", Is(after, {}, {P, P, P, P}, {P, P}, {P, P}, P));
		Check("delta4, no AA=: refused", Is(ground, {}, {P}, {P}, {}, nullptr));
		f.Plane.Owner = enemy;
		f.Plane.Health = health;
		f.Plane.Height = 0;
		f.Plane.Layered = Layer::None;
		f.Plane.Disguised = true;
		heal.Projectile = nullptr;
		mine.Weapon[0].WeaponType = nullptr;
	}

	// Infantry: an engineer drops 8 and 0x10 (nothing passes); a soldier
	// keeps them.
	InfantryTypeClass sapperType;
	sapperType.Engineer = true;
	W14u::Searcher<FakeInfantry> sapper;
	sapper.Type = &sapperType;
	Place(sapper, home, 5, 5);
	Check("engineer: 8 and 0x10 dropped", Is(Watch([&] { return sapper.TechnoClass::GreatestThreat(0x18, &where, false); }),
		{}, {V, S, W, P, Prey}, {V, S, W, P, Prey}, {}, nullptr));
	sapperType.Engineer = false;
	Check("soldier: 8 and 0x10 kept", Is(Watch([&] { return sapper.TechnoClass::GreatestThreat(0x18, &where, false); }),
		{}, {V, S, W, P, Prey, Prey}, {V, S, W, P, Prey}, {V, S, P, Prey}, Prey));
	sapper.Owner = nullptr;
	sapper.Type = nullptr;

	// Bit 0: the rings out to GetGuardRange(0) (1024: four rings), the
	// guard range the distance limit; the prey found in ring 1 ends it
	// there (a quarter of the way).
	Check("rings (0x11)", Is(search(0x11), {0}, {Prey, Prey, S, W, P, V}, {Prey, S, W, P, V}, {Prey, P, V}, Prey));
	// Bit 1: GetGuardRange(1), on patrol 2.
	Check("bit 1: range 1", search(0x12).Ranges == std::vector<int>{1});
	me.CurrentMission = Mission::Patrol;
	Check("bit 1, patrol: range 2", search(0x12).Ranges == std::vector<int>{2});
	me.CurrentMission = Mission::Guard;
	// A target found in ring 1 of 4 ends the search: the vehicle moved to
	// ring 2 is not looked at; without one it is.
	f.Out();
	f.Vehicle.Location = Centre(7, 5);
	f.In();
	Check("ring 1 of 4: ended", search(0x11).Weighed == List({Prey, Prey, S, W, P}));
	Check("nothing found: on to ring 2", search(0x9).Weighed == List({Prey, S, W, P, V}));
	f.Out();
	f.Vehicle.Location = Centre(6, 5);
	f.In();
	// No guard range: an underwater organic self-healer's GuardRange (512:
	// rings 0 to 2; the prey found in ring 1, half the way).
	me.GuardAnswer = 0;
	mine.Underwater = true;
	mine.Organic = true;
	mine.SelfHealing = true;
	mine.GuardRange = 512;
	Check("no guard range: the type's", search(0x11).Result == Prey);
	mine.GuardRange = 200; // one ring (the centre), nothing nearer than 200
	Check("no guard range: the type's, too short", search(0x11).Result == nullptr);
	mine.Underwater = mine.Organic = mine.SelfHealing = false;
	mine.GuardRange = 0;
	me.GuardAnswer = 1024;

	// Threat 5: the aircraft near enough (only those not on the ground
	// layer), then no rings.
	f.Plane.Height = 600;
	f.Plane.Layered = Layer::Air;
	AircraftTrackerClass::Instance.Add(&f.Plane);
	Check("5: the tracker's aircraft, no rings", Is(search(5), {0}, {P}, {P}, {P}, nullptr));
	f.Plane.Layered = Layer::None; // the stand-in's ground layer
	Check("5: not on the ground layer", Is(search(5), {0}, {}, {}, {}, nullptr));
	AircraftTrackerClass::Instance.Remove(&f.Plane);
	f.Plane.Height = 0;
	// The soldier falling (a paratrooper, not ConsideredAircraft, so not
	// in the tracker): gamemd's threat 5 never sees it. LIBRARY Delta6
	// (Phobos 0.5's fix): it is asked; with ground bits (0x11) the rings
	// ask for its kind and the extra look leaves it to them.
	f.Soldier.IsFallingDown = true;
	Check("5, falling: not seen", Is(search(5), {0}, {}, {}, {}, nullptr));
	Library::Select(Library::Id::Delta6);
	Check("5, falling, delta6: asked", Is(search(5), {0}, {S}, {S}, {S}, nullptr));
	Check("0x11, falling, delta6: only by the rings",
		Is(search(0x11), {0}, {Prey, Prey, S, W, P, V}, {Prey, S, W, P, V}, {Prey, P, V}, Prey));
	f.Soldier.IsFallingDown = false;
	Check("5, not falling, delta6: not seen", Is(search(5), {0}, {}, {}, {}, nullptr));
	Library::Clear();

	// DistributedFire: the lists emptied, then each target found in the
	// rings listed with its value (the global scan lists nothing).
	mine.DistributedFire = true;
	me.CurrentTargets.AddItem(&f.Works);
	me.CurrentTargetThreatValues.AddItem(5);
	search(0x10);
	Check("distributed, global: emptied", me.CurrentTargets.Count == 0 && me.CurrentTargetThreatValues.Count == 0);
	search(0x11);
	Check("distributed, rings: the prey", me.CurrentTargets.Count == 1 && me.CurrentTargets.Items[0] == Prey
		&& me.CurrentTargetThreatValues.Count == 1 && me.CurrentTargetThreatValues.Items[0] >= 100000);
	mine.DistributedFire = false;

	// A computer's gun that breaks walls: an enemy wall at (4, 4), 918
	// leptons inside the reach, answered as its cell when nothing is
	// found in its ring; also when a target is found after it in ring 1
	// of 8 (no quarter or half way there).
	HouseClass * houses[8] = {&home, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, &f.Enemy};
	HouseClass ** const savedHouses = HouseClass::ArrayItems;
	HouseClass::ArrayItems = houses;
	static OverlayTypeClass wallType;
	wallType.Wall = true;
	int const savedOverlays = OverlayTypeClass::Array.Count;
	OverlayTypeClass::Array.AddItem(&wallType);
	CellClass & wallCell = world.At(4, 4);
	wallCell.OverlayTypeIndex = savedOverlays;
	wallCell.WallOwnerIndex = W14u::Field::EnemyIndex;
	rules.Difficulties[0].DestroyWalls = true;
	WarheadTypeClass blast;
	blast.Wall = true;
	for (double & verses : blast.Verses) {
		verses = 1.0;
	}
	WeaponTypeClass gun;
	gun.Damage = 10;
	gun.Range = 1280;
	gun.Warhead = &blast;
	mine.Weapon[0].WeaponType = &gun;
	me.CloseEnough = true;
	CheckIs("wall margin", me.WallTargetMargin(&wallCell.MapCoords), 918);
	Check("wall: its cell", search(0x9).Result == &wallCell);
	Check("wall, a target in ring 1 of 4: the target", search(0x11).Result == Prey);
	me.GuardAnswer = 2048;
	Check("wall, a target after it in ring 1 of 8: the wall", search(0x11).Result == &wallCell);
	me.GuardAnswer = 1024;
	home.IsHumanPlayer = true;
	Check("wall, human: nothing", search(0x9).Result == nullptr);
	home.IsHumanPlayer = false;
	mine.Weapon[0].WeaponType = nullptr;
	rules.Difficulties[0].DestroyWalls = false;
	wallCell.OverlayTypeIndex = -1;
	wallCell.WallOwnerIndex = -1;
	OverlayTypeClass::Array.Count = savedOverlays;
	HouseClass::ArrayItems = savedHouses;

	pal.Owner = nullptr;
	pal.Type = nullptr;
	me.Owner = nullptr;
	me.Type = nullptr;
	f.Out();
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	static W10a::World world;
	Run(world);
	if (W10a::failures != 0) {
		std::printf("%d failure(s)\n", W10a::failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
