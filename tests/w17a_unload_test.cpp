// A vehicle's unload mission (wave 17a): UnitClass::Mission_Unload for a
// transport (statuses 0 to 4, the search for a way out, the passenger put
// out or taken back), a DeployFire type, a harvester and a weeder at the
// refinery (the turn, the start, the dump with the purifier bonus, the
// end), a DeploysInto type and a simple deployer; with it the
// ParticleSystemClass Lifetime setter and TechnoClass's empty slot 282.
// Expected values by hand from the disassembly (the bonus and credits
// worked out by hand: whole and quarter amounts, exact in floating
// point). The vehicle records its own slots (idle, stop, next mission,
// first-link send, destination, fire, the way out); the passengers record
// the cell questions, Unlimbo and the slots they are sent. Not exercised:
// LeaveTransportSound (no sounds in the test world) and the team join.
// Library Delta 4 (Phobos 0.4): a burrowed subterranean vehicle waits to
// come up before its DeployFire shot or its simple deploy (Emerges_First).
// The dump's refinery smoke (BuildingClass::UpdateRefinerySmokeSystems,
// 0x459900, pinned by w27c2_refinerysmoke_test) is checked as made: one
// system of the refinery's type, for the refinery, with its lifetime.
// VERIFIES 0x73D630
// VERIFIES 0x6301F0
// VERIFIES 0x41C000
#include "ini/cciniclass.h"
#include "library/delta3.h"
#include "library/delta6.h"
#include "library/library.h"
#include "types/weapontypeclass.h"
#include "w12n_common.h"
#include "w27c2_systems.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "infantry/infantryclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "mission/missioncontrolclass.h"
#include "particle/particlesystemclass.h"
#include "rules/rulesclass.h"
#include "runtime/gamenew.h"
#include "session/sessionclass.h"
#include "types/tiberiumclass.h"
#include "unittype/unittypeclass.h"

#include "saveload/classids.h"

#include <cstring>
#include <set>
#include <vector>

using namespace W12n;

namespace {

World * world = nullptr;

struct Wheels : FakeLocomotion
{
	bool OPENYR_SYSTEM_CALL Is_Moving() override { return Moving; }
	void OPENYR_SYSTEM_CALL Do_Turn(DirStruct facing) override { Turns.push_back(facing.Raw); }
	bool Moving = false;
	std::vector<unsigned> Turns;
};

// The vehicle: its idle, stop, next-mission, link, destination, fire and
// way-out slots recorded (the way out scripted when ExitScripted).
struct Truck : Vehicle
{
	bool EnterIdleMode(bool initial, bool unused) override
	{
		Idles.push_back(initial ? 1 : 0);
		Idles.push_back(unused ? 1 : 0);
		return false;
	}
	void StopMoving() override { ++Stops; }
	bool NextMission() override
	{
		++Nexts;
		return false;
	}
	bool ReadyToNextMission() const override { return Ready; }
	bool CanDeploySlashUnload() const override { return true; }
	RadioCommand SendToFirstLink(RadioCommand command) override
	{
		Sent.push_back(command);
		return RadioCommand::AnswerPositive;
	}
	void SetDestination(AbstractClass * destination, bool) override
	{
		Destination = destination;
		++Destinations;
	}
	// Slot 242: the target taken as it is (the fakes' recorder leaves
	// Target alone).
	void SetTarget(AbstractClass * target) override { Target = target; }
	BulletClass * Fire(AbstractClass * target, int weaponIndex) override
	{
		Fired.push_back(target);
		FiredWeapon = weaponIndex;
		return nullptr;
	}
	int vt_entry_304(ObjectClass * object, CellStruct * cell) override
	{
		if (!ExitScripted) {
			return UnitClass::vt_entry_304(object, cell);
		}
		*cell = Exit;
		return Face;
	}
	std::vector<int> Idles;
	int Stops = 0;
	int Nexts = 0;
	bool Ready = true;
	std::vector<RadioCommand> Sent;
	int Destinations = 0;
	std::vector<AbstractClass *> Fired;
	int FiredWeapon = -1;
	bool ExitScripted = true;
	CellStruct Exit{6, 5};
	int Face = 3;
};

// What a passenger records. The cell question answers "blocked" (1) for
// the cells in Blocked.
struct Record
{
	std::set<CellClass const *> Blocked;
	mutable std::vector<CellClass *> Asked;
	mutable std::vector<int> Facings;
	mutable std::vector<int> Levels;
	mutable bool SourceAndAlt = true;
	bool Accept = true;
	std::vector<CoordStruct> Placed;
	std::vector<int> PlacedFacing;
	std::vector<int> PlacedInit;
	int Limbos = 0;
	int Undiscovers = 0;
	std::vector<AbstractClass *> Destinations;
	std::vector<AbstractClass *> Targets;

	int Ask(CellClass * destination, FacingType facing, int level, CellClass * source, bool alt) const
	{
		Asked.push_back(destination);
		Facings.push_back(static_cast<int>(facing));
		Levels.push_back(level);
		SourceAndAlt = SourceAndAlt && source == nullptr && alt;
		return Blocked.count(destination) != 0 ? 1 : 0;
	}
	void Clear()
	{
		Blocked.clear();
		Asked.clear();
		Facings.clear();
		Levels.clear();
		SourceAndAlt = true;
		Accept = true;
		Placed.clear();
		PlacedFacing.clear();
		PlacedInit.clear();
		Limbos = 0;
		Undiscovers = 0;
		Destinations.clear();
		Targets.clear();
	}
};

template<class Base>
struct Rider : Base
{
	int IsCellOccupied(CellClass * destination, FacingType facing, int level, CellClass * source, bool alt) const override
	{
		return Log.Ask(destination, facing, level, source, alt);
	}
	bool Unlimbo(CoordStruct const & coords, DirType facing) override
	{
		Log.Placed.push_back(coords);
		Log.PlacedFacing.push_back(static_cast<int>(facing));
		Log.PlacedInit.push_back(Unsorted::ScenarioInit);
		return Log.Accept;
	}
	bool Limbo() override
	{
		++Log.Limbos;
		return true;
	}
	void Undiscover() override { ++Log.Undiscovers; }
	void SetDestination(AbstractClass * destination, bool) override { Log.Destinations.push_back(destination); }
	void SetTarget(AbstractClass * target) override { Log.Targets.push_back(target); }
	Record Log;
};

struct Smoke : ParticleSystemClass
{
	void Update() override {}
	void DrawIt(Point2D const *, RectangleStruct const *) const override {}
};

bool At(CoordStruct const & coords, int x, int y)
{
	return coords.X / 256 == x && coords.Y / 256 == y;
}

} // namespace

int main()
{
	world = new World; // never freed, as the other tests on this world
	int const savedMode = SessionClass::Instance.GameMode;
	SessionClass::Instance.GameMode = 0;
	MissionControlClass & control = MissionControlClass::Array[static_cast<int>(Mission::Unload)];
	double const savedRate = control.Rate;
	control.Rate = 0.5; // 450 frames plus 0 to 2
	auto delayed = [](int answer) { return answer >= 450 && answer <= 452; };

	// The Lifetime setter, and TechnoClass's slot 282 (nothing).
	{
		Smoke smoke;
		smoke.Set_Lifetime(77);
		Check("Set_Lifetime: +0xEC", smoke.Lifetime == 77);
	}

	static HouseTypeClass country;
	country.IncomeMult = 1.0f;
	static HouseClass player;
	player.Type = &country;
	player.IsHumanPlayer = true;
	static HouseClass other;
	other.Type = &country;
	other.IsHumanPlayer = true;

	static UnitTypeClass type;
	type.Passengers = 3;
	type.LeaveTransportSound = -1;
	type.DeploySound = -1;
	type.UndeploySound = -1;
	Truck unit;
	unit.Type = &type;
	unit.Owner = &player;
	Place(unit, Centre(5, 5));
	unit.CurrentMission = Mission::Unload;
	Wheels wheels;
	wheels.RefCount = 1; // the unit's reference: a Query and Release leave it alive
	unit.Locomotor = &wheels;
	unit.UpdateRefinerySmokeSystems();
	Check("slot 282: nothing for a vehicle", unit.IsAlive && unit.Animation.Value == 0);

	auto reset = [&] {
		unit.MissionStatus = 0;
		unit.QueuedMission = Mission::None;
		unit.unknown_bool_B8 = false;
		unit.Destination = nullptr;
		unit.Destinations = 0;
		unit.Idles.clear();
		unit.Stops = 0;
		unit.Nexts = 0;
		unit.Sent.clear();
		unit.Fired.clear();
		wheels.Turns.clear();
		wheels.Moving = false;
	};

	// ---- A transport, status 0.
	reset();
	wheels.Moving = true;
	Check("status 0, moving: 10", unit.Mission_Unload() == 10 && unit.MissionStatus == 0 && wheels.Turns.empty());
	wheels.Moving = false;
	// On water without a destination: to a dry cell first.
	world->At(5, 5).Land = LandType::Water;
	reset();
	Check("status 0, on water: 10", unit.Mission_Unload() == 10);
	Check("status 0, on water: a destination off the water", unit.Destinations == 1 && unit.Destination != nullptr
		&& unit.Destination != &world->At(5, 5) && wheels.Turns.empty() && unit.MissionStatus == 0);
	// With a destination already: no new one (on to the passengers).
	reset();
	unit.Destination = &world->At(9, 9);
	unit.Passengers.NumPassengers = 0;
	Check("status 0, on water with a destination: no passengers, guard", delayed(unit.Mission_Unload())
		&& unit.Destinations == 0 && unit.QueuedMission == Mission::Guard);
	world->At(5, 5).Land = LandType::Clear;
	// Passengers and a way out: the turn toward it (face 3 << 13), status 1.
	Rider<FakeInfantry> rider;
	rider.InLimbo = true;
	rider.Owner = &player;
	unit.Passengers.FirstPassenger = &rider;
	unit.Passengers.NumPassengers = 1;
	reset();
	unit.NonPassengerCount = 7;
	Check("status 0, a way out: 1", unit.Mission_Unload() == 1 && unit.MissionStatus == 1);
	Check("status 0, a way out: turned to face 3", wheels.Turns.size() == 1 && wheels.Turns[0] == 0x6000);
	Check("status 0, one turret: NonPassengerCount untouched", unit.NonPassengerCount == 7);
	// A multi-turret vehicle keeps one aboard, none with one passenger.
	type.TurretCount = 1;
	reset();
	unit.Mission_Unload();
	Check("status 0, multi-turret, one passenger: keeps none", unit.NonPassengerCount == 0 && unit.MissionStatus == 1);
	unit.Passengers.NumPassengers = 2;
	reset();
	unit.Mission_Unload();
	Check("status 0, multi-turret, two passengers: keeps one", unit.NonPassengerCount == 1);
	unit.Passengers.NumPassengers = 1;
	type.TurretCount = 0;
	unit.NonPassengerCount = 0;
	// No way out (the zero cell): guard.
	unit.Exit = CellStruct{0, 0};
	reset();
	Check("status 0, no way out: guard", delayed(unit.Mission_Unload()) && unit.QueuedMission == Mission::Guard
		&& unit.MissionStatus == 0 && wheels.Turns.empty());
	unit.Exit = CellStruct{6, 5};

	// ---- Status 1: on to 3 unless the turret still turns.
	reset();
	unit.MissionStatus = 1;
	unit.unknown_bool_6AF = true;
	Check("status 1, turret turning: waits", delayed(unit.Mission_Unload()) && unit.MissionStatus == 1);
	unit.unknown_bool_6AF = false;
	Check("status 1: status 3, answer 1", unit.Mission_Unload() == 1 && unit.MissionStatus == 3);
	// Status 2: nothing.
	reset();
	unit.MissionStatus = 2;
	Check("status 2: nothing", delayed(unit.Mission_Unload()) && unit.MissionStatus == 2 && unit.QueuedMission == Mission::None);

	// ---- Status 3. Facing raw 0: behind is direction 4 (0x7FFF >> 12,
	// plus 1, halved), the cell (5, 6), the one beyond (5, 7).
	unit.PrimaryFacing.SetCurrent(Dir(0));
	auto load = [&] {
		rider.Log.Clear();
		rider.InLimbo = true;
		rider.NextObject = nullptr;
		rider.Transporter = &unit;
		rider.QueuedMission = Mission::None;
		rider.CurrentMission = Mission::None;
		unit.Passengers.FirstPassenger = &rider;
		unit.Passengers.NumPassengers = 1;
		reset();
		unit.MissionStatus = 3;
	};
	load();
	Check("status 3: delay", delayed(unit.Mission_Unload()));
	Check("status 3: far then near asked, direction 4", rider.Log.Asked.size() == 2 && rider.Log.Asked[0] == &world->At(5, 7)
		&& rider.Log.Asked[1] == &world->At(5, 6) && rider.Log.Facings[0] == 4 && rider.Log.Facings[1] == 4);
	Check("status 3: at the transport's level, from nowhere, alt", rider.Log.Levels[0] == unit.GetCellLevel()
		&& rider.Log.SourceAndAlt);
	Check("status 3: unlimboed in (5, 6) facing 128, ScenarioInit raised",
		rider.Log.Placed.size() == 1 && At(rider.Log.Placed[0], 5, 6) && rider.Log.PlacedFacing[0] == 128
		&& rider.Log.PlacedInit[0] == 1 && Unsorted::ScenarioInit == 0);
	Check("status 3: out of the transport, moving to (5, 7)", unit.Passengers.NumPassengers == 0
		&& unit.Passengers.FirstPassenger == nullptr && rider.Transporter == nullptr && rider.QueuedMission == Mission::Move
		&& rider.Log.Destinations.size() == 1 && rider.Log.Destinations[0] == &world->At(5, 7));
	Check("status 3: no target change (not open-topped)", rider.Log.Targets.empty() && unit.MissionStatus == 3);
	// The far cells all blocked: a whole turn, then from the second
	// direction (5: the cell (4, 6)) one step out does, going there.
	load();
	for (int d = 0; d < 8; ++d) {
		CellStruct const & step = Unsorted::AdjacentCell[d];
		rider.Log.Blocked.insert(&world->At(5 + 2 * step.X, 5 + 2 * step.Y));
	}
	unit.Mission_Unload();
	Check("status 3, far blocked: 18 questions", rider.Log.Asked.size() == 18);
	Check("status 3, far blocked: direction 5 the second time", rider.Log.Facings[16] == 5 && rider.Log.Placed.size() == 1
		&& At(rider.Log.Placed[0], 4, 6) && rider.Log.PlacedFacing[0] == 160);
	Check("status 3, far blocked: to the near cell", rider.Log.Destinations.size() == 1
		&& rider.Log.Destinations[0] == &world->At(4, 6));
	// A bridge head next door is passed over: direction 5.
	load();
	world->At(5, 6).Flags = static_cast<unsigned>(CellFlag::BridgeHead);
	unit.Mission_Unload();
	Check("status 3, bridge head: the next direction", rider.Log.Asked.size() == 4 && rider.Log.Placed.size() == 1
		&& At(rider.Log.Placed[0], 4, 6) && rider.Log.Destinations.size() == 1
		&& rider.Log.Destinations[0] == &world->At(3, 7));
	world->At(5, 6).Flags = 0;
	// Every neighbour blocked: 8 + 7 turns asked, back aboard.
	load();
	for (int d = 0; d < 8; ++d) {
		CellStruct const & step = Unsorted::AdjacentCell[d];
		rider.Log.Blocked.insert(&world->At(5 + step.X, 5 + step.Y));
	}
	Check("status 3, boxed in: delay", delayed(unit.Mission_Unload()));
	Check("status 3, boxed in: 30 questions, none placed", rider.Log.Asked.size() == 30 && rider.Log.Placed.empty());
	Check("status 3, boxed in: back aboard, forgotten", unit.Passengers.NumPassengers == 1
		&& unit.Passengers.FirstPassenger == &rider && rider.Log.Limbos == 1 && rider.Log.Undiscovers == 1
		&& rider.Log.Destinations.empty());
	// Unlimbo refusing: back aboard too.
	load();
	rider.Log.Accept = false;
	unit.Mission_Unload();
	Check("status 3, Unlimbo refuses: back aboard", rider.Log.Placed.size() == 1 && unit.Passengers.NumPassengers == 1
		&& rider.Log.Undiscovers == 1 && Unsorted::ScenarioInit == 0 && rider.Log.Destinations.empty());
	// Open-topped, a passenger of another house: its target dropped.
	load();
	type.OpenTopped = true;
	rider.Owner = &other;
	rider.InOpenToppedTransport = true;
	unit.Mission_Unload();
	Check("status 3, open-topped: out of it, target dropped", !rider.InOpenToppedTransport
		&& rider.Log.Targets.size() == 1 && rider.Log.Targets[0] == nullptr);
	rider.Owner = &player;
	load();
	rider.InOpenToppedTransport = true;
	unit.Mission_Unload();
	Check("status 3, open-topped, same house: target kept", !rider.InOpenToppedTransport && rider.Log.Targets.empty());
	type.OpenTopped = false;
	// A vehicle passenger: the nearest cell its speed type may use (the
	// free cell itself), at its centre, height 0.
	static UnitTypeClass buggyType;
	buggyType.SpeedType = 2;
	Rider<FakeUnit> buggy;
	buggy.Type = &buggyType;
	buggy.InLimbo = true;
	buggy.Owner = &player;
	reset();
	unit.MissionStatus = 3;
	unit.Passengers.FirstPassenger = &buggy;
	unit.Passengers.NumPassengers = 1;
	unit.Mission_Unload();
	Check("status 3, a vehicle: at (5, 6)'s centre, height 0", buggy.Log.Placed.size() == 1
		&& buggy.Log.Placed[0].X == 5 * 256 + 128 && buggy.Log.Placed[0].Y == 6 * 256 + 128 && buggy.Log.Placed[0].Z == 0);
	Check("status 3, a vehicle: to (5, 7)", buggy.Log.Destinations.size() == 1 && buggy.Log.Destinations[0] == &world->At(5, 7));
	// Only NonPassengerCount left: status 4.
	reset();
	unit.MissionStatus = 3;
	unit.Passengers.FirstPassenger = &rider;
	unit.Passengers.NumPassengers = 1;
	unit.NonPassengerCount = 1;
	rider.Log.Clear();
	Check("status 3, only the kept one: status 4", delayed(unit.Mission_Unload()) && unit.MissionStatus == 4
		&& rider.Log.Asked.empty() && unit.Passengers.NumPassengers == 1);
	unit.NonPassengerCount = 0;
	// Status 4: guard, B8 set.
	reset();
	unit.MissionStatus = 4;
	Check("status 4: guard, B8", delayed(unit.Mission_Unload()) && unit.QueuedMission == Mission::Guard && unit.unknown_bool_B8);
	unit.Passengers.FirstPassenger = nullptr;
	unit.Passengers.NumPassengers = 0;

	// ---- No passenger room, DeployFire: fires at its own cell.
	type.Passengers = 0;
	type.DeployFire = true;
	unit.ErrorScripted = true;
	unit.FireError = 0;
	reset();
	int answer = unit.Mission_Unload();
	Check("deploy fire: 14 to 16", answer >= 14 && answer <= 16);
	Check("deploy fire: its cell targeted", unit.Target == &world->At(5, 5));
	Check("deploy fire: fired at with weapon 0", unit.Fired.size() == 1 && unit.Fired[0] == &world->At(5, 5)
		&& unit.FiredWeapon == 0);
	unit.FireError = 1;
	reset();
	unit.Mission_Unload();
	Check("deploy fire, a fire error: no shot", unit.Fired.empty() && unit.FireErrorsAsked == 2);
	// LIBRARY Delta3 (Phobos 0.3.0.1): DeployFireWeapon= only when the type
	// sets it, else the weapon chosen for the cell (the fakes choose 0); a
	// FireOnce deploy weapon then refuses deploying for the smaller of its
	// ROF and [Unload] Rate x 900 frames. Delta 2 takes the default 1.
	{
		WeaponTypeClass & first = *new WeaponTypeClass("D3DFIRST"); // kept
		WeaponTypeClass & second = *new WeaponTypeClass("D3DSECOND"); // kept
		second.FireOnce = true;
		second.ROF = 60; // less than the 450 of the Rate
		type.Weapon[0].WeaponType = &first;
		type.Weapon[1].WeaponType = &second;
		std::strcpy(type.ID, "D3DTRUCK");
		int const savedDeployWeapon = type.DeployFireWeapon;
		type.DeployFireWeapon = 1; // the INI default
		unit.FireError = 0;
		Library::Clear();
		Library::Select(Library::Id::Delta2);
		reset();
		unit.Mission_Unload();
		Check("delta2 deploy fire: DeployFireWeapon's default, 1", unit.Fired.size() == 1 && unit.FiredWeapon == 1);
		Library::Clear();
		Library::Select(Library::Id::Delta3);
		reset();
		unit.Mission_Unload();
		Check("delta3 deploy fire: not set, the weapon for the cell", unit.Fired.size() == 1 && unit.FiredWeapon == 0);
		Check("delta3: no FireOnce, no wait", !Library::Delta3::Deploy_Cooling(&unit));
		CCINIClass ini;
		ini.WriteString("D3DTRUCK", "DeployFireWeapon", "1");
		Library::Delta3::Read_Deploy_Weapon(&type, &ini);
		reset();
		int const once = unit.Mission_Unload();
		Check("delta3 deploy fire: set, its weapon", unit.Fired.size() == 1 && unit.FiredWeapon == 1);
		Check("delta3 deploy fire: FireOnce, guard next", once == 1 && unit.QueuedMission == Mission::Guard);
		Check("delta3: FireOnce, no deploying", Library::Delta3::Deploy_Cooling(&unit)
			&& !unit.TechnoClass::CanDeploySlashUnload());
		int const savedFrame = Unsorted::CurrentFrame;
		Unsorted::CurrentFrame += 59;
		Check("delta3: still none at 59 frames", Library::Delta3::Deploy_Cooling(&unit));
		Unsorted::CurrentFrame += 1;
		Check("delta3: deploying again at the ROF's 60", !Library::Delta3::Deploy_Cooling(&unit)
			&& unit.TechnoClass::CanDeploySlashUnload());
		Unsorted::CurrentFrame = savedFrame;
		second.ROF = 900;
		reset();
		unit.Mission_Unload();
		Unsorted::CurrentFrame += 449;
		Check("delta3: a longer ROF, the Rate's 450 instead", Library::Delta3::Deploy_Cooling(&unit));
		Unsorted::CurrentFrame += 1;
		Check("delta3: free at 450", !Library::Delta3::Deploy_Cooling(&unit));
		Unsorted::CurrentFrame = savedFrame;
		Library::Clear();
		type.Weapon[0].WeaponType = nullptr;
		type.Weapon[1].WeaponType = nullptr;
		type.ID[0] = '\0';
		type.DeployFireWeapon = savedDeployWeapon;
		unit.FireError = 1;
	}
	// LIBRARY Delta4 (Phobos 0.4): a subterranean vehicle below the ground,
	// or on the ground with its Tunnel locomotor digging (Is_Moving), waits
	// (10, a transport's answer while it moves) before the DeployFire shot
	// or a simple deployer's deploy; gamemd fires and deploys there. A
	// vehicle that is not subterranean, or on another locomotor (a Drive
	// one carrying the Tunnel one on the surface), is not held.
	{
		struct Digger : Wheels
		{
			long OPENYR_SYSTEM_CALL GetClassID(ClassID * id) const override
			{
				*id = ClassIds::TunnelLocomotion;
				return 0;
			}
		};
		Digger digger;
		digger.RefCount = 1;
		type.IsSubterranean = true;
		unit.FireError = 0;
		auto fired = [&] {
			reset();
			int const answer = unit.Mission_Unload();
			return answer >= 14 && answer <= 16 && unit.Fired.size() == 1;
		};
		auto held = [&] {
			reset();
			unit.Target = nullptr;
			return unit.Mission_Unload() == 10 && unit.Fired.empty() && unit.Target == nullptr;
		};
		Library::Clear();
		unit.Height = -100;
		Check("delta4 burrow: none, below the ground: fires (gamemd)", fired());
		Library::Select(Library::Id::Delta3);
		Check("delta4 burrow: Delta3, below: fires", fired());
		Library::Clear();
		Library::Select(Library::Id::Delta4);
		Check("delta4 burrow: below the ground: waits", held());
		unit.Height = 0;
		unit.Locomotor = &digger;
		reset();
		digger.Moving = true;
		unit.Target = nullptr;
		Check("delta4 burrow: digging in or out: waits", unit.Mission_Unload() == 10 && unit.Fired.empty());
		reset();
		digger.Moving = false;
		{
			int const answer = unit.Mission_Unload();
			Check("delta4 burrow: up and idle: fires", answer >= 14 && answer <= 16 && unit.Fired.size() == 1);
		}
		unit.Locomotor = &wheels;
		reset();
		wheels.Moving = true;
		{
			int const answer = unit.Mission_Unload();
			Check("delta4 burrow: driving on the surface: fires", answer >= 14 && answer <= 16 && unit.Fired.size() == 1);
		}
		unit.Height = -100;
		type.IsSubterranean = false;
		Check("delta4 burrow: not subterranean, below: fires", fired());
		type.IsSubterranean = true;
		// A simple deployer below: waits under Delta 4; deploys under none.
		type.IsSimpleDeployer = true;
		unit.Deployed = false;
		Check("delta4 burrow: simple deployer below: waits", held() && !unit.Deployed);
		Library::Clear();
		reset();
		unit.Mission_Unload();
		Check("delta4 burrow: none, simple deployer below: deploys (gamemd)", unit.Deployed);
		unit.Deployed = false;
		type.IsSimpleDeployer = false;
		type.IsSubterranean = false;
		unit.Height = 0;
		unit.Target = nullptr;
		unit.FireError = 1;
		Library::Clear();
	}
	// A simple deployer that fires on deploying is a deployer instead.
	type.IsSimpleDeployer = true;
	reset();
	answer = unit.Mission_Unload();
	Check("deploy fire, simple deployer: deploys", unit.Deployed && unit.Fired.empty() && answer == 450);
	Check("simple deployer, done: guard, next mission", unit.QueuedMission == Mission::Guard && unit.Nexts == 1);
	// Deployed: undeploys.
	reset();
	unit.Mission_Unload();
	Check("simple deployer, deployed: undeploys", !unit.Deployed);
	type.IsSimpleDeployer = false;
	type.DeployFire = false;
	unit.ErrorScripted = false;
	unit.Target = nullptr;
	// Nothing at all: FootClass's (450).
	reset();
	Check("plain vehicle: FootClass's", unit.Mission_Unload() == 450 && unit.QueuedMission == Mission::None && unit.Nexts == 0);

	// ---- In a bunker with no building in the cell: as a plain vehicle.
	unit.BunkerLinkedItem = &rider;
	type.Passengers = 3;
	reset();
	Check("bunkered: the transport part skipped", unit.Mission_Unload() == 450 && unit.MissionStatus == 0);
	type.Passengers = 0;
	// A simple deployer goes on to deploy (gamemd); not with Delta 6
	// (Phobos 0.6), nor a DeploysInto type to unpack.
	type.IsSimpleDeployer = true;
	unit.Deployed = false;
	reset();
	unit.Mission_Unload();
	Check("bunkered simple deployer: deploys too (gamemd)", unit.Deployed);
	unit.Deployed = false;
	Library::Select(Library::Id::Delta6);
	reset();
	Check("delta6 bunkered simple deployer: FootClass's, no deploy", unit.Mission_Unload() == 450 && !unit.Deployed
		&& unit.QueuedMission == Mission::None);
	type.IsSimpleDeployer = false;
	static BuildingTypeClass bunkeredYard;
	type.DeploysInto = &bunkeredYard;
	reset();
	Check("delta6 bunkered DeploysInto: FootClass's, not unpacking", unit.Mission_Unload() == 450 && unit.MissionStatus == 0
		&& unit.Sent.empty());
	type.DeploysInto = nullptr;
	Library::Clear();
	unit.BunkerLinkedItem = nullptr;

	// ---- A DeploysInto type.
	static BuildingTypeClass yard;
	type.DeploysInto = &yard;
	reset();
	wheels.Moving = true;
	unit.QueuedMission = Mission::Guard;
	Check("deploys into, status 0: on to 1", delayed(unit.Mission_Unload()) && unit.MissionStatus == 1
		&& unit.PathDirections[0] == -1 && unit.Sent.size() == 1 && unit.Sent[0] == RadioCommand::NotifyUnlink);
	Check("deploys into, moving with Guard queued: next mission", unit.Nexts == 1);
	reset();
	unit.MissionStatus = 1;
	wheels.Moving = true;
	unit.QueuedMission = Mission::Unload;
	unit.Mission_Unload();
	Check("deploys into, moving with Unload queued: nothing", unit.Nexts == 0 && unit.MissionStatus == 1);
	// At rest: TryToDeploy (here refused: a Destination), not deploying,
	// guard for a human; hunt for a computer in a multiplayer game.
	reset();
	unit.MissionStatus = 1;
	unit.Destination = &world->At(9, 9);
	unit.IsDeploying = true;
	unit.Mission_Unload();
	Check("deploys into, refused: deploying left, status 2", unit.MissionStatus == 2);
	reset();
	unit.MissionStatus = 1;
	unit.IsDeploying = false;
	unit.Destination = &world->At(9, 9);
	unit.Mission_Unload();
	Check("deploys into, not deploying, human: guard", unit.QueuedMission == Mission::Guard && unit.MissionStatus == 1);
	player.IsHumanPlayer = false;
	SessionClass::Instance.GameMode = 1;
	reset();
	unit.MissionStatus = 1;
	unit.Destination = &world->At(9, 9);
	unit.Mission_Unload();
	Check("deploys into, computer, multiplayer: hunt", unit.QueuedMission == Mission::Hunt);
	player.IsHumanPlayer = true;
	SessionClass::Instance.GameMode = 0;
	// Status 2: still deploying and refused with a destination: stops.
	reset();
	unit.MissionStatus = 2;
	unit.IsDeploying = true;
	unit.Destination = &world->At(9, 9);
	unit.Mission_Unload();
	Check("deploys into, status 2, refused: not deploying", !unit.IsDeploying && unit.MissionStatus == 2);
	unit.Mission_Unload();
	Check("deploys into, status 2, done: idle, next mission", unit.Idles.size() == 2 && unit.Idles[0] == 0
		&& unit.Idles[1] == 1 && unit.Nexts == 1);
	type.DeploysInto = nullptr;

	// ---- A harvester. The refinery at direction 6 of (5, 5): (4, 5).
	type.Harvester = true;
	static TiberiumClass ore;
	ore.Value = 25;
	TiberiumClass * ores[1] = {&ore};
	LentArray<TiberiumClass *> lent(TiberiumClass::Array, ores, 1);
	static BuildingTypeClass refineryType;
	refineryType.Refinery = true;
	refineryType.Strength = 100;
	FakeBuilding refinery;
	refinery.Type = &refineryType;
	refinery.Owner = &other;
	Place(refinery, Centre(4, 5));
	Game::IsActive = true;
	world->At(4, 5).FirstObject = &refinery;
	refinery.NextObject = nullptr;
	// No radio link: idle, Unloading cleared, stopped, next mission.
	reset();
	unit.Unloading = true;
	wheels.Moving = true;
	Check("harvester, no link: 1", unit.Mission_Unload() == 1);
	Check("harvester, no link: idle, stop, next", unit.Idles.size() == 2 && unit.Idles[0] == 0 && unit.Idles[1] == 1
		&& !unit.Unloading && unit.Stops == 1 && unit.Nexts == 1);
	unit.SetLinkCount(1);
	unit.RadioLinks.Items[0] = &refinery;
	// Facing 0: turned to 0x4000 first (5); not while the turret turns.
	reset();
	Check("harvester, facing 0: turns, 5", unit.Mission_Unload() == 5 && wheels.Turns.size() == 1 && wheels.Turns[0] == 0x4000);
	reset();
	unit.unknown_bool_6AF = true;
	Check("harvester, turret turning: 5, no turn", unit.Mission_Unload() == 5 && wheels.Turns.empty());
	unit.unknown_bool_6AF = false;
	// Facing 0x4000: starts unloading.
	unit.PrimaryFacing.SetCurrent(Dir(0x4000));
	reset();
	unit.Unloading = false;
	unit.Animation.Value = 9;
	unit.Animation.Rate = 0;
	unit.Animation.Timer.TimeLeft = 0;
	Check("harvester, docked: starts", delayed(unit.Mission_Unload()) && unit.Unloading && unit.MissionStatus == 3);
	Check("harvester, docked: the animation started", unit.Animation.Value == 0 && unit.Animation.Rate == 1
		&& unit.Animation.Timer.TimeLeft == 1 && unit.Animation.Timer.StartTime == Unsorted::CurrentFrame);
	// With passenger room or DeployFire: gamemd never unloads the ore (the
	// transport's or the shot's branch first); LIBRARY Delta6 (Phobos 0.5's
	// fix) docked it does; unlinked (a deploy order) as gamemd.
	for (int const variant : {0, 1}) {
		if (variant == 0) {
			type.Passengers = 2;
		} else {
			type.DeployFire = true;
		}
		reset();
		unit.Unloading = false;
		unit.MissionStatus = 0;
		unit.Mission_Unload();
		Check(variant == 0 ? "harvester, Passengers: the ore not unloaded" : "harvester, DeployFire: the ore not unloaded",
			!unit.Unloading);
		Library::Select(Library::Id::Delta6);
		reset();
		unit.MissionStatus = 0;
		Check(variant == 0 ? "harvester, Passengers, delta6: unloads" : "harvester, DeployFire, delta6: unloads",
			delayed(unit.Mission_Unload()) && unit.Unloading && unit.MissionStatus == 3);
		unit.RadioLinks.Items[0] = nullptr;
		reset();
		unit.Unloading = false;
		unit.MissionStatus = 0;
		unit.Mission_Unload();
		Check(variant == 0 ? "harvester, Passengers, delta6, unlinked: as gamemd" : "harvester, DeployFire, delta6, unlinked: as gamemd",
			!unit.Unloading);
		Library::Clear();
		unit.RadioLinks.Items[0] = &refinery;
		type.Passengers = 0;
		type.DeployFire = false;
		unit.Target = nullptr;
	}
	reset();
	unit.Unloading = false;
	unit.Animation.Value = 9;
	unit.Animation.Rate = 0;
	unit.Animation.Timer.TimeLeft = 0;
	Check("harvester, docked again: starts", delayed(unit.Mission_Unload()) && unit.Unloading && unit.MissionStatus == 3);
	// Status 3 below HarvesterDumpRate x 900 (0.016: 14.4): nothing.
	world->Rules.HarvesterDumpRate = 0.016;
	world->Rules.PurifierBonus = 0.25f;
	unit.Tiberium.AddAmount(3.0f, 0);
	player.Balance = 0;
	other.Balance = 0;
	other.PointTotal = 0;
	other.NumOrePurifiers = 1;
	reset();
	unit.MissionStatus = 3;
	unit.Animation.Value = 14;
	Check("dump, 14 of 14.4: waits", unit.Mission_Unload() == 1 && unit.Tiberium.GetAmount(0) == 3.0f && other.Balance == 0);
	// 15: the load to the refinery's house, 3 x 25 = 75, then the bonus
	// 1 x 0.25 x 3 = 0.75 x 25 = 18.75: 93; the score 15 then 18.
	int const systems = ParticleSystemClass::Array.Count;
	ParticleSystemTypeClass * const smoke = W27c2::SystemType();
	refineryType.RefinerySmokeParticleSystem = smoke;
	refineryType.RefinerySmokeOffsetOne = CoordStruct{10, 20, 30};
	refineryType.RefinerySmokeFrames = 44;
	unit.Animation.Value = 15;
	Check("dump: 1", unit.Mission_Unload() == 1);
	Check("dump: credits with the bonus", other.Balance == 93 && other.PointTotal == 18 && player.Balance == 0);
	Check("dump: emptied, the count restarted", unit.Tiberium.GetAmount(0) == 0.0f && unit.Animation.Value == 0
		&& unit.MissionStatus == 3);
	// Offset one only (the other three are zero): one system for the
	// refinery, living RefinerySmokeFrames, placed (the game runs here) at
	// the refinery's centre (1152, 1408, 0) plus the offset.
	Check("dump: the refinery's smoke, one system", W27c2::MadeSystems(systems, 1, smoke, &refinery, refinery.Target, nullptr)
		&& ParticleSystemClass::Array.Items[systems]->Lifetime == 44);
	Check("dump: the smoke at the refinery plus offset one", ParticleSystemClass::Array.Count == systems + 1
		&& ParticleSystemClass::Array.Items[systems]->Location == CoordStruct{1162, 1428, 30}
		&& !ParticleSystemClass::Array.Items[systems]->InLimbo);
	W27c2::DropSystems(systems);
	refineryType.RefinerySmokeParticleSystem = nullptr;
	refineryType.RefinerySmokeOffsetOne = CoordStruct{0, 0, 0};
	refineryType.RefinerySmokeFrames = 0;
	// Nothing left: the refinery's end, status 4.
	unit.Animation.Value = 15;
	Check("dump, empty: status 4", unit.Mission_Unload() == 1 && unit.MissionStatus == 4);
	// A computer house in a multiplayer game: the AI's virtual purifiers
	// for its difficulty (2 at 0): 3 x 0.25 x 3 = 2.25 x 25 = 56.25.
	world->Rules.AIVirtualPurifiers.AddItem(2);
	world->Rules.AIVirtualPurifiers.AddItem(1);
	world->Rules.AIVirtualPurifiers.AddItem(0);
	other.IsHumanPlayer = false;
	other.AIDifficulty = 0;
	other.Balance = 0;
	SessionClass::Instance.GameMode = 1;
	unit.Tiberium.AddAmount(3.0f, 0);
	reset();
	unit.MissionStatus = 3;
	unit.Animation.Value = 15;
	unit.Mission_Unload();
	Check("dump, AI: virtual purifiers counted", other.Balance == 131);
	other.IsHumanPlayer = true;
	SessionClass::Instance.GameMode = 0;
	world->Rules.AIVirtualPurifiers.Clear();
	// Delta 6 (Phobos 0.5): the type's own HarvesterDumpRate= (0.02: 18)
	// and HarvesterDumpAmount= (1.5): half the load a dump, the rest at
	// the next.
	Library::Select(Library::Id::Delta6);
	std::strcpy(type.ID, "D6HARV");
	{
		CCINIClass ini;
		ini.WriteString("D6HARV", "HarvesterDumpRate", "0.02");
		ini.WriteString("D6HARV", "HarvesterDumpAmount", "1.5");
		Library::Delta6::Read_Harvest_Techno(&type, &ini);
	}
	unit.Tiberium.AddAmount(3.0f, 0);
	other.Balance = 0;
	reset();
	unit.MissionStatus = 3;
	unit.Animation.Value = 17;
	Check("delta6: its dump rate, 17 of 18: waits", unit.Mission_Unload() == 1 && unit.Tiberium.GetAmount(0) == 3.0f
		&& other.Balance == 0);
	unit.Animation.Value = 18;
	unit.Mission_Unload();
	int const firstDump = other.Balance;
	Check("delta6: 1.5 of the 3 dumped", unit.Tiberium.GetAmount(0) == 1.5f && firstDump > 0 && firstDump < 93
		&& unit.MissionStatus == 3 && unit.Animation.Value == 0);
	unit.Animation.Value = 18;
	unit.Mission_Unload();
	Check("delta6: the rest at the next", unit.Tiberium.GetAmount(0) == 0.0f && other.Balance > firstDump
		&& unit.MissionStatus == 3);
	// [General] HarvesterDumpAmount= for a type without its own; the
	// [General] dump rate again.
	Library::Clear();
	Library::Select(Library::Id::Delta6);
	{
		CCINIClass ini;
		ini.WriteString("General", "HarvesterDumpAmount", "1");
		Library::Delta6::Read_Harvest_Rules(&ini);
	}
	unit.Tiberium.AddAmount(3.0f, 0);
	reset();
	unit.MissionStatus = 3;
	unit.Animation.Value = 15;
	unit.Mission_Unload();
	Check("delta6: [General] HarvesterDumpAmount=1", unit.Tiberium.GetAmount(0) == 2.0f);
	// Not chosen: the rest at once (gamemd).
	Library::Clear();
	unit.Animation.Value = 15;
	unit.Mission_Unload();
	Check("not chosen: the whole kind at once", unit.Tiberium.GetAmount(0) == 0.0f);
	type.ID[0] = '\0';
	// A destination with another mission queued: the refinery's end.
	unit.Tiberium.AddAmount(3.0f, 0);
	reset();
	unit.MissionStatus = 3;
	unit.Animation.Value = 0;
	unit.Destination = &world->At(9, 9);
	unit.QueuedMission = Mission::Guard;
	Check("dump, leaving: status 4", unit.Mission_Unload() == 1 && unit.MissionStatus == 4 && unit.Tiberium.GetAmount(0) == 3.0f);
	// Status 4: waits while the refinery plays Production.
	AnimClass * const playing = reinterpret_cast<AnimClass *>(&ore); // compared only
	refinery.Anims[static_cast<int>(BuildingAnimSlot::Production)] = playing;
	reset();
	unit.MissionStatus = 4;
	unit.Unloading = true;
	Check("status 4, refinery busy: 1", unit.Mission_Unload() == 1 && unit.Unloading && unit.Nexts == 0);
	refinery.Anims[static_cast<int>(BuildingAnimSlot::Production)] = nullptr;
	// Then off again: Harvest, the link let go, next mission.
	reset();
	unit.MissionStatus = 4;
	unit.Unloading = true;
	Check("status 4: leaves", delayed(unit.Mission_Unload()) && !unit.Unloading && unit.QueuedMission == Mission::Harvest
		&& unit.Sent.size() == 1 && unit.Sent[0] == RadioCommand::NotifyUnlink && unit.Nexts == 1);
	// With a destination and another mission: stops, next mission.
	reset();
	unit.MissionStatus = 4;
	unit.Unloading = true;
	unit.Destination = &world->At(9, 9);
	unit.QueuedMission = Mission::Guard;
	wheels.Moving = true;
	unit.Mission_Unload();
	Check("status 4, elsewhere to go: stop, next", !unit.Unloading && unit.Stops == 1 && unit.Nexts == 1
		&& unit.QueuedMission == Mission::Guard && unit.Sent.empty());
	// No refinery at the dock: the link let go, Harvest at once.
	world->At(4, 5).FirstObject = nullptr;
	reset();
	unit.MissionStatus = 3;
	unit.Unloading = true;
	unit.Ready = false;
	Check("dump, no refinery: harvest", delayed(unit.Mission_Unload()) && unit.QueuedMission == Mission::Harvest
		&& unit.Sent.size() == 1 && unit.Nexts == 0);
	unit.Ready = true;
	world->At(4, 5).FirstObject = &refinery;

	// ---- A weeder: the weed to its own house, not the building's.
	type.Harvester = false;
	type.Weeder = true;
	world->Rules.WeedCapacity = 100;
	unit.Tiberium.RemoveAmount(100.0f, 0);
	unit.Tiberium.AddAmount(3.0f, 0);
	other.Balance = 0;
	reset();
	unit.MissionStatus = 3;
	unit.Unloading = true;
	unit.Animation.Value = 15;
	unit.Mission_Unload();
	Check("weeder: the weed to its own house", player.OwnedWeed.GetAmount(0) == 3.0f && other.Balance == 0
		&& other.OwnedWeed.GetAmount(0) == 0.0f && unit.Animation.Value == 0);
	// Status 4: no refinery wait for a weeder.
	refinery.Anims[static_cast<int>(BuildingAnimSlot::Production)] = playing;
	reset();
	unit.MissionStatus = 4;
	unit.Unloading = true;
	unit.Mission_Unload();
	Check("weeder, status 4: leaves at once", !unit.Unloading && unit.QueuedMission == Mission::Harvest);
	refinery.Anims[static_cast<int>(BuildingAnimSlot::Production)] = nullptr;
	type.Weeder = false;

	// ---- LIBRARY Delta6 Deploy.SkipPassengerUnload=, Deploy.NoPassenger=,
	// Deploy.NoTiberium= (Phobos 0.5): a transport's or a harvester's other
	// deploy.
	unit.RadioLinks.Items[0] = nullptr; // no dock
	{
		std::strcpy(type.ID, "D6VDTRUCK");
		CCINIClass ini;
		auto read = [&](Library::Id id) {
			Library::Clear();
			Library::Select(id);
			Library::Read_Techno_Type(&type, &ini);
		};
		type.Passengers = 3;
		type.IsSimpleDeployer = true;
		unit.Deployed = false;
		unit.Unloading = false;
		ini.WriteString("D6VDTRUCK", "Deploy.SkipPassengerUnload", "yes");
		read(Library::Id::Delta5);
		reset();
		unit.Mission_Unload();
		Check("delta5 skip unload: the transport's unload, no deploy", !unit.Deployed);
		read(Library::Id::Delta6);
		reset();
		unit.Mission_Unload();
		Check("delta6 skip unload: deploys instead", unit.Deployed);
		reset();
		unit.Mission_Unload();
		Check("delta6 skip unload: undeploys", !unit.Deployed);
		unit.OnBridge = true;
		Check("delta6 skip unload: no bridge to mind", unit.TechnoClass::CanDeploySlashUnload());
		read(Library::Id::Delta5);
		Check("delta5 skip unload: a transport on a bridge may not", !unit.TechnoClass::CanDeploySlashUnload());
		unit.OnBridge = false;
		ini.WriteString("D6VDTRUCK", "Deploy.SkipPassengerUnload", "no");
		ini.WriteString("D6VDTRUCK", "Deploy.NoPassenger", "yes");
		read(Library::Id::Delta6);
		reset();
		unit.Mission_Unload();
		Check("delta6 no passenger, empty: deploys", unit.Deployed);
		reset();
		unit.Mission_Unload();
		unit.Passengers.NumPassengers = 1;
		Check("delta6 no passenger, one aboard: the unload", !Library::Delta6::Skips_Passengers(&unit));
		// Into a building with one aboard: not (the vehicle's passengers die
		// with it).
		static BuildingTypeClass yard;
		type.IsSimpleDeployer = false;
		type.DeploysInto = &yard;
		ini.WriteString("D6VDTRUCK", "Deploy.SkipPassengerUnload", "yes");
		read(Library::Id::Delta6);
		Check("delta6 skip unload: into a building, one aboard: refused", Library::Delta6::Vehicle_Deploy_Refused(&unit)
			&& !unit.TechnoClass::CanDeploySlashUnload());
		unit.Passengers.NumPassengers = 0;
		Check("delta6 skip unload: into a building, empty: allowed", !Library::Delta6::Vehicle_Deploy_Refused(&unit));
		type.DeploysInto = nullptr;
		type.IsSimpleDeployer = true;

		// A harvester that is a simple deployer: gamemd idles it.
		type.Passengers = 0;
		type.Harvester = true;
		ini.WriteString("D6VDTRUCK", "Deploy.SkipPassengerUnload", "no");
		ini.WriteString("D6VDTRUCK", "Deploy.NoPassenger", "no");
		read(Library::Id::Delta5);
		reset();
		unit.Mission_Unload();
		Check("delta5 harvester, simple deployer: idles (gamemd)", !unit.Deployed && unit.Idles.size() == 2);
		read(Library::Id::Delta6);
		reset();
		unit.Mission_Unload();
		Check("delta6 harvester, simple deployer: deploys", unit.Deployed);
		reset();
		unit.Mission_Unload();
		Check("delta6 harvester: undeploys", !unit.Deployed);
		unit.Unloading = true;
		Check("delta6 harvester, unloading: refused", Library::Delta6::Vehicle_Deploy_Refused(&unit)
			&& !Library::Delta6::Harvester_Deploys(&unit));
		unit.Unloading = false;
		unit.Tiberium.AddAmount(2.0f, 0);
		Check("delta6 harvester, ore aboard, NoTiberium=no: deploys", Library::Delta6::Harvester_Deploys(&unit)
			&& !Library::Delta6::Vehicle_Deploy_Refused(&unit));
		ini.WriteString("D6VDTRUCK", "Deploy.NoTiberium", "yes");
		read(Library::Id::Delta6);
		Check("delta6 harvester, ore aboard, NoTiberium=yes: refused", !Library::Delta6::Harvester_Deploys(&unit)
			&& Library::Delta6::Vehicle_Deploy_Refused(&unit));
		unit.Tiberium.RemoveAmount(2.0f, 0);
		Check("delta6 harvester, empty, NoTiberium=yes: deploys", Library::Delta6::Harvester_Deploys(&unit));
		Library::Clear();
		type.Harvester = false;
		type.IsSimpleDeployer = false;
		type.ID[0] = '\0';
	}

	world->At(4, 5).FirstObject = nullptr;
	Game::IsActive = false;
	unit.RadioLinks.Items[0] = nullptr;
	unit.Locomotor = nullptr;
	control.Rate = savedRate;
	SessionClass::Instance.GameMode = savedMode;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w17a_unload: all passed\n");
	return 0;
}
