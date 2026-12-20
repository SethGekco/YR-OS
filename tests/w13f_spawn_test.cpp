// VERIFIES 0x6B7230
// VERIFIES 0x6B6EA0
// VERIFIES 0x6B7F10
// VERIFIES 0x6B83A0
// VERIFIES 0x6B80B0
// The spawn manager's update, the class factory's constructor, and the save
// and load (wave 13a). Expected values by hand from the disassembly: the
// carrier is a unit whose FLH and range answer from the test; the spawns
// are wave 13a planes (their target, radio and threat recorded).
#include "w13f_common.h"
#include "w12a_typerules.h"

#include "game/globals.h"
#include "buildingtype/buildingtypeclass.h"
#include "housetype/housetypeclass.h"
#include "library/library.h"
#include "kamikaze/kamikaze.h"
#include "platform/com.h"
#include "rules/rulesclass.h"
#include "runtime/fixes.h"
#include "spawn/spawnmanagerclass.h"
#include "swizzle/swizzlemanagerclass.h"
#include "types/weapontypeclass.h"
#include "unittype/unittypeclass.h"

#include <cstdint>
#include <cstring>

using namespace W13f;

namespace {

World * world = nullptr;

// The carrier: its FLH (slot 44) answers Flh plus the base offset and
// records the weapon index; its range check (slot 235) answers InRange.
struct Carrier : FakeUnit
{
	CoordStruct * GetFLH(CoordStruct * result, int weaponIndex, CoordStruct base) const override
	{
		++FlhAsked;
		LastFlhWeapon = weaponIndex;
		LastFlhBase = base;
		*result = CoordStruct{Flh.X + base.X, Flh.Y + base.Y, Flh.Z + base.Z};
		return result;
	}
	bool IsCloseEnoughToAttack(AbstractClass * target) const override
	{
		LastRangeTarget = target;
		return InRange;
	}
	CoordStruct Flh{};
	bool InRange = true;
	mutable int FlhAsked = 0;
	mutable int LastFlhWeapon = -1;
	mutable CoordStruct LastFlhBase{};
	mutable AbstractClass * LastRangeTarget = nullptr;
};

// A spawn type that hands out the plane the test prepared (type slot 35).
struct SpawnType : AircraftTypeClass
{
	ObjectClass * CreateObject(HouseClass * owner) override
	{
		++Made;
		LastHouse = owner;
		return Next;
	}
	ObjectClass * Next = nullptr;
	int Made = 0;
	HouseClass * LastHouse = nullptr;
};

struct Things
{
	HouseTypeClass Country;
	HouseClass House;
	UnitTypeClass CarrierType;
	WeaponTypeClass Launcher;
	SpawnType Kind;
	Carrier Ship;
	Motor Legs;
	Plane Jet;
	Plane Other;
	FakeObject Prey;
	SpawnControl Node{};
	SpawnControl Second{};
	SpawnControl * Items[2] = {&Node, &Second};
	SpawnManagerClass Manager{};
	LentNodes<SpawnControl *> Lent{Manager.SpawnedNodes};

	Things()
	{
		House.Type = &Country;
		Launcher.Spawner = true;
		Launcher.Burst = 1;
		CarrierType.Weapon[0].WeaponType = &Launcher;
		Ship.Type = &CarrierType;
		Ship.Owner = &House;
		Ship.Locomotor = &Legs;
		Place(Ship, Centre(6, 6));
		Ship.Flh = CoordStruct{6 * 256 + 128, 6 * 256 + 100, 50};
		Kind.Ammo = 4;
		Kind.Strength = 120;
		Jet.Type = &Kind;
		Jet.Owner = &House;
		Other.Type = &Kind;
		Other.Owner = &House;
		Place(Prey, Centre(12, 6));
		Manager.Owner = &Ship;
		Manager.SpawnType = &Kind;
		Manager.RegenRate = 300;
		Manager.ReloadRate = 50;
		Manager.SpawnedNodes.Items = Items;
		Manager.SpawnedNodes.Count = 1;
		Node.Unit = &Jet;
		Node.Status = SpawnControl::Idle;
		Node.SpawnTimer.StartTime = -1;
		Node.SpawnTimer.TimeLeft = 0;
		Second.SpawnTimer.StartTime = -1;
	}
	~Things()
	{
		Ship.Locomotor = nullptr;
		Jet.Target = nullptr;
		Other.Target = nullptr;
		Jet.Locomotor = nullptr;
		Other.Locomotor = nullptr;
	}
};

// One update at `frame`, the update timer run out.
void Tick(SpawnManagerClass & manager, int frame)
{
	Unsorted::CurrentFrame = frame;
	manager.UpdateTimer.StartTime = -1;
	manager.UpdateTimer.TimeLeft = 0;
	manager.Update();
}

void TestGate()
{
	Things t;
	t.Manager.Target = &t.Prey;
	Unsorted::CurrentFrame = 100;
	t.Manager.UpdateTimer.StartTime = 95;
	t.Manager.UpdateTimer.TimeLeft = 10;
	t.Manager.Update();
	Check("gate: the update timer running, nothing", t.Node.Status == SpawnControl::Idle && t.Ship.FlhAsked == 0
		&& t.Manager.UpdateTimer.StartTime == 95);
	Unsorted::CurrentFrame = 105;
	t.Manager.Update();
	Check("gate: run out, restarted with 10 and the node launched", t.Manager.UpdateTimer.StartTime == 105
		&& t.Manager.UpdateTimer.TimeLeft == 10 && t.Node.Status == SpawnControl::Preparing);
}

void TestAircraftCycle()
{
	Things t;
	SpawnManagerClass & m = t.Manager;
	Plane & jet = t.Jet;
	m.Target = &t.Prey;
	t.Ship.PrimaryFacing.SetCurrent(Dir(0x4000)); // east: ((0x4000 >> 7) + 1) >> 1 = 0x40
	Tick(m, 200);
	// The launch.
	Check("launch: preparing", t.Node.Status == SpawnControl::Preparing);
	Check("launch: the next in 20 frames", m.SpawnTimer.StartTime == 200 && m.SpawnTimer.TimeLeft == 20);
	Check("launch: weapon 0's FLH for a Spawner, no offset", t.Ship.FlhAsked == 1 && t.Ship.LastFlhWeapon == 0
		&& t.Ship.LastFlhBase.X == 0 && t.Ship.LastFlhBase.Y == 0 && t.Ship.LastFlhBase.Z == 0);
	Check("launch: put out 10 leptons above the FLH, facing as the carrier", jet.Unlimbos == 1
		&& jet.LastUnlimboCoords.X == t.Ship.Flh.X && jet.LastUnlimboCoords.Y == t.Ship.Flh.Y
		&& jet.LastUnlimboCoords.Z == 60 && jet.LastUnlimboFacing == static_cast<DirType>(0x40));
	Check("launch: north of the carrier, moving", jet.DestinationsSet == 1
		&& jet.LastDestinationSet == &world->At(6, 5) && jet.QueuedMission == Mission::Move);
	// The manager: a target in range starts the launch.
	Check("launch: the manager launching", m.Status == 1 && t.Ship.LastRangeTarget == &t.Prey);

	// Preparing: south of the carrier; then everyone is ready, attack.
	jet.QueuedMission = Mission::None;
	Tick(m, 210);
	Check("prepared: south of the carrier first", jet.DestinationsSet >= 2);
	Check("prepared: then attacking", t.Node.Status == SpawnControl::Attacking && jet.Target == &t.Prey
		&& jet.QueuedMission == Mission::Attack && m.Status == 2);

	// Attacking with ammo: the target again.
	jet.Ammo = 2;
	int const targetsBefore = jet.TargetsSet;
	jet.QueuedMission = Mission::None;
	Tick(m, 220);
	Check("attacking: the target again", t.Node.Status == SpawnControl::Attacking && jet.TargetsSet == targetsBefore + 1
		&& jet.QueuedMission == Mission::Attack && m.Status == 2);

	// Out of ammo: home.
	jet.Ammo = 0;
	Tick(m, 230);
	Check("attacking without ammo: returning to the carrier", t.Node.Status == SpawnControl::Returning
		&& jet.LastDestinationSet == &t.Ship && jet.Target == nullptr && jet.QueuedMission == Mission::Move
		&& m.Status == 2);

	// Returning, still away.
	Place(jet, Centre(9, 9, 400));
	int const destinationsBefore = jet.DestinationsSet;
	Tick(m, 240);
	Check("returning, away: home again", t.Node.Status == SpawnControl::Returning
		&& jet.DestinationsSet == destinationsBefore + 1 && jet.LastDestinationSet == &t.Ship);
	// Over the carrier but 20 leptons up: not landed.
	Place(jet, Centre(6, 6, 20));
	Tick(m, 250);
	Check("returning, 20 up: not landed", t.Node.Status == SpawnControl::Returning);
	// 19 up: landed, reloading.
	Place(jet, Centre(6, 6, 19));
	Tick(m, 260);
	Check("returning, 19 up: landed and reloading", t.Node.Status == SpawnControl::Reloading && jet.Limbos == 1
		&& t.Node.SpawnTimer.StartTime == 260 && t.Node.SpawnTimer.TimeLeft == 50);
	Check("returning: no spawn out, the manager waits again", m.Status == 0);

	// Reloading: 50 frames.
	jet.Health = 3;
	m.Target = nullptr;
	Tick(m, 300);
	Check("reloading: not yet", t.Node.Status == SpawnControl::Reloading);
	Tick(m, 310);
	Check("reloading: done, rearmed and repaired", t.Node.Status == SpawnControl::Idle && jet.Ammo == 4
		&& jet.Health == 120 && jet.EstimatedHealth == 120);
}

// A building carrier bigger than 1x1 (3x3 from (6, 6)): its spawn is sent
// to its centre, cell (7, 7). gamemd lands it only in the top-left cell
// (6, 6), so it circles; LIBRARY Delta6 (Phobos 0.5's fix): any cell of
// the foundation.
void TestBuildingHome()
{
	Things t;
	SpawnManagerClass & m = t.Manager;
	static BuildingTypeClass pad;
	pad.Shape = Foundation::_3x3;
	FakeBuilding base;
	base.Type = &pad;
	base.Owner = &t.House;
	Place(base, Centre(6, 6));
	m.Owner = &base;
	m.Target = nullptr;
	t.Node.Status = SpawnControl::Returning;
	t.Jet.Ammo = 0;
	Place(t.Jet, Centre(7, 7, 10));
	Tick(m, 100);
	Check("building carrier, over its centre: not landed", t.Node.Status == SpawnControl::Returning
		&& t.Jet.Limbos == 0 && t.Jet.LastDestinationSet == &base);
	Library::Select(Library::Id::Delta6);
	Place(t.Jet, Centre(9, 7, 10));
	Tick(m, 110);
	Check("building carrier, delta6: beside it, not landed", t.Node.Status == SpawnControl::Returning);
	Place(t.Jet, Centre(5, 7, 10));
	Tick(m, 120);
	Check("building carrier, delta6: the west side, not landed", t.Node.Status == SpawnControl::Returning);
	Place(t.Jet, Centre(7, 7, 20));
	Tick(m, 130);
	Check("building carrier, delta6: 20 up, not landed", t.Node.Status == SpawnControl::Returning);
	Place(t.Jet, Centre(8, 8, 10));
	Tick(m, 140);
	Check("building carrier, delta6: its corner cell, landed", t.Node.Status == SpawnControl::Reloading
		&& t.Jet.Limbos == 1);
	t.Node.Status = SpawnControl::Returning;
	Place(t.Jet, Centre(7, 7, 10));
	Tick(m, 150);
	Check("building carrier, delta6: its centre, landed", t.Node.Status == SpawnControl::Reloading
		&& t.Jet.Limbos == 2);
	Library::Clear();
	m.Owner = &t.Ship;
}

void TestLaunchRefusals()
{
	Things t;
	SpawnManagerClass & m = t.Manager;
	// No target.
	Tick(m, 100);
	Check("idle: no target, no launch", t.Node.Status == SpawnControl::Idle && t.Ship.FlhAsked == 0);
	// The launch timer running.
	m.Target = &t.Prey;
	m.SpawnTimer.StartTime = 95;
	m.SpawnTimer.TimeLeft = 10;
	Tick(m, 100);
	Check("idle: the launch timer running", t.Node.Status == SpawnControl::Idle && t.Ship.FlhAsked == 0);
	m.SpawnTimer.StartTime = -1;
	m.SpawnTimer.TimeLeft = 0;
	// The manager attacking already.
	m.Status = 2;
	Tick(m, 100);
	Check("idle: the manager attacking", t.Node.Status == SpawnControl::Idle && t.Ship.FlhAsked == 0);
	m.Status = 0;
	// Held by a magnetron.
	t.Ship.IsAttackedByLocomotor = true;
	Tick(m, 100);
	Check("idle: the carrier held", t.Node.Status == SpawnControl::Idle && t.Ship.FlhAsked == 0);
	t.Ship.IsAttackedByLocomotor = false;
	// A missile node of a moving carrier.
	t.Node.IsSpawnMissile = 1;
	t.Legs.Moving = true;
	Tick(m, 100);
	Check("idle: a missile from a moving carrier", t.Node.Status == SpawnControl::Idle && t.Ship.FlhAsked == 0);
	t.Legs.Moving = false;
	t.Node.IsSpawnMissile = 0;
	// Out of range: the target reset.
	t.Ship.InRange = false;
	m.Status = 0;
	m.Target = nullptr;
	m.NewTarget = &t.Prey;
	t.Node.Status = SpawnControl::Dead;
	t.Node.SpawnTimer.StartTime = 100;
	t.Node.SpawnTimer.TimeLeft = 1000;
	Tick(m, 100);
	Check("waiting: a target out of range given up", m.Target == nullptr && m.NewTarget == nullptr && m.Status == 0
		&& t.Ship.LastRangeTarget == &t.Prey);
	// Launching without a target: reset.
	m.Status = 1;
	Tick(m, 100);
	Check("launching: no target, reset", m.Status == 0 && m.Target == nullptr);
	// Launching while a node is not ready.
	m.Status = 1;
	m.Target = &t.Prey;
	t.Node.Status = SpawnControl::Returning;
	t.Jet.Ammo = 0;
	Place(t.Jet, Centre(2, 2, 300));
	Tick(m, 100);
	Check("launching: a node still out, wait", m.Status == 1);
}

void TestMissiles()
{
	Things t;
	SpawnManagerClass & m = t.Manager;
	RulesClass & rules = *RulesClass::Instance;
	rules.V3Rocket.Type = &t.Kind;
	rules.V3Rocket.PauseFrames = 7;
	rules.V3Rocket.TiltFrames = 5;
	t.Kind.MissileSpawn = true;
	t.CarrierType.MissileSpawn = true;
	t.CarrierType.SecondSpawnOffset = CoordStruct{3, 4, 5};
	t.Launcher.Spawner = false;
	t.Launcher.Burst = 2;
	m.SpawnedNodes.Count = 2;
	t.Node.IsSpawnMissile = 1;
	t.Second.IsSpawnMissile = 1;
	t.Second.Unit = &t.Other;
	t.Second.Status = SpawnControl::Idle;
	m.Target = &t.Prey;
	Tick(m, 400);
	// Node 0 launches (burst index 0, no offset); node 1 waits for the
	// launch timer, 9 frames for a missile carrier.
	Check("missile: the first launched", t.Node.Status == SpawnControl::Preparing && t.Second.Status == SpawnControl::Idle);
	Check("missile: 9 frames to the next", m.SpawnTimer.StartTime == 400 && m.SpawnTimer.TimeLeft == 9);
	Check("missile: weapon 1's FLH (weapon 0 is no Spawner), no offset", t.Ship.LastFlhWeapon == 1
		&& t.Ship.LastFlhBase.X == 0 && t.Ship.CurrentBurstIndex == 0);
	Check("missile: straight at the target", t.Jet.LastDestinationSet == &t.Prey && t.Jet.QueuedMission == Mission::Move);
	// Node 1, odd: the second offset, the burst index back to 0 after.
	m.Status = 0;
	m.SpawnTimer.StartTime = -1;
	m.SpawnTimer.TimeLeft = 0;
	t.Node.Status = SpawnControl::Dead;
	t.Node.SpawnTimer.StartTime = 400;
	t.Node.SpawnTimer.TimeLeft = 1000;
	Tick(m, 410);
	Check("missile: the second, from the second offset", t.Second.Status == SpawnControl::Preparing
		&& t.Ship.LastFlhBase.X == 3 && t.Ship.LastFlhBase.Y == 4 && t.Ship.LastFlhBase.Z == 5
		&& t.Other.LastUnlimboCoords.Z == t.Ship.Flh.Z + 5 + 10 && t.Ship.CurrentBurstIndex == 0);
	Check("missile: the manager launching", m.Status == 1);

	// Launching: both nodes preparing or dead; the missile is handed to the
	// kamikaze list and waits the V3's pause and tilt.
	int const kamikazes = Kamikaze::Instance.Nodes.Count;
	Tick(m, 420);
	Check("launch: the missile to the kamikaze list", Kamikaze::Instance.Nodes.Count == kamikazes + 1
		&& t.Other.IsKamikaze);
	Check("launch: the list's timer, 2 frames", Kamikaze::Instance.UpdateTimer.StartTime == 420
		&& Kamikaze::Instance.UpdateTimer.TimeLeft == 2);
	Check("launch: the node taking off for 12 frames", t.Second.Status == SpawnControl::TakeOff
		&& t.Second.SpawnTimer.StartTime == 420 && t.Second.SpawnTimer.TimeLeft == 12);
	Check("launch: the target given up, attacking", m.Target == nullptr && m.Status == 2);
	// Taking off: given up when the time is out.
	Tick(m, 431);
	Check("take-off: not yet", t.Second.Status == SpawnControl::TakeOff);
	Tick(m, 432);
	Check("take-off: given up, respawning", t.Second.Status == SpawnControl::Dead && t.Second.Unit == nullptr
		&& t.Second.SpawnTimer.StartTime == 432 && t.Second.SpawnTimer.TimeLeft == 300);
	Kamikaze::Instance.Remove(&t.Other);
	t.Other.IsKamikaze = false;

	// A missile node of the DMisl type takes the other rocket's frames.
	rules.V3Rocket.Type = nullptr;
	rules.DMisl.Type = &t.Kind;
	rules.DMisl.PauseFrames = 2;
	rules.DMisl.TiltFrames = 1;
	m.Status = 1;
	m.Target = &t.Prey;
	t.Second.Status = SpawnControl::Preparing;
	t.Second.Unit = &t.Other;
	Tick(m, 500);
	Check("launch: the other rocket's frames", t.Second.Status == SpawnControl::TakeOff && t.Second.SpawnTimer.TimeLeft == 3);
	Kamikaze::Instance.Remove(&t.Other);
	t.Other.IsKamikaze = false;
	// A MissileSpawn node not flagged as a missile: given up at once.
	m.Status = 1;
	m.Target = &t.Prey;
	t.Second.Status = SpawnControl::Preparing;
	t.Second.Unit = &t.Other;
	t.Second.IsSpawnMissile = 0;
	t.Other.Health = 0;
	Tick(m, 600);
	Check("launch: a missile of no rocket node, unlinked", t.Second.Status == SpawnControl::Dead && t.Second.Unit == nullptr);
	Kamikaze::Instance.Remove(&t.Other);
	t.Other.IsKamikaze = false;
	rules.DMisl.Type = nullptr;

	// The cruise missile leaves 0x28 leptons back on X and Y.
	rules.CMisl.Type = &t.Kind;
	m.Status = 0;
	m.Target = &t.Prey;
	m.SpawnTimer.StartTime = -1;
	m.SpawnTimer.TimeLeft = 0;
	m.SpawnedNodes.Count = 1;
	t.Node.Status = SpawnControl::Idle;
	t.Node.Unit = &t.Jet;
	t.Jet.Unlimbos = 0;
	Tick(m, 700);
	Check("cruise missile: 0x28 back", t.Jet.Unlimbos == 1 && t.Jet.LastUnlimboCoords.X == t.Ship.Flh.X - 0x28
		&& t.Jet.LastUnlimboCoords.Y == t.Ship.Flh.Y - 0x28);
	rules.CMisl.Type = nullptr;
}

void TestRespawn()
{
	Things t;
	SpawnManagerClass & m = t.Manager;
	t.Node.Status = SpawnControl::Dead;
	t.Node.Unit = nullptr;
	t.Node.SpawnTimer.StartTime = 100;
	t.Node.SpawnTimer.TimeLeft = 50;
	Tick(m, 149);
	Check("dead: not yet", t.Node.Status == SpawnControl::Dead && t.Kind.Made == 0);
	// No object made: the executable goes on through the null spawn (FIX
	// SpawnCreateFailed, which leaves the node dead): only under Fixes.
	int made = 0;
	if constexpr (Fixes::Enabled) {
		Tick(m, 150);
		Check("dead: nothing made, still dead", t.Node.Status == SpawnControl::Dead && t.Kind.Made == 1
			&& t.Node.Unit == nullptr);
		made = 1;
	}
	t.Kind.Next = &t.Other;
	Tick(m, 151);
	Check("dead: a new spawn for the carrier's house", t.Kind.Made == made + 1 && t.Kind.LastHouse == &t.House
		&& t.Node.Unit == &t.Other && t.Node.Status == SpawnControl::Idle && t.Node.IsSpawnMissile == 0
		&& t.Other.Limbos == 1 && t.Other.SpawnOwner == &t.Ship);
	// A rocket type: the missile flag.
	RulesClass::Instance->DMisl.Type = &t.Kind;
	t.Node.Status = SpawnControl::Dead;
	Tick(m, 152);
	Check("dead: a rocket's node is a missile", t.Node.IsSpawnMissile == 1);
	RulesClass::Instance->DMisl.Type = nullptr;
	t.Other.SpawnOwner = nullptr;
}

void TestFactory()
{
	int const before = SpawnManagerClass::Array.Count;
	Unsorted::CurrentFrame = 77;
	bool const active = Game::IsActive;
	Game::IsActive = false;
	SpawnManagerClass * const made = new SpawnManagerClass(SpawnManagerClass::Registered{});
	Check("factory: listed", SpawnManagerClass::Array.Count == before + 1
		&& SpawnManagerClass::Array.Items[before] == made);
	Check("factory: empty", made->Owner == nullptr && made->SpawnType == nullptr && made->SpawnCount == 0
		&& made->Target == nullptr && made->NewTarget == nullptr && made->Status == 0 && made->SpawnedNodes.Count == 0);
	Check("factory: both timers started now, no time", made->UpdateTimer.StartTime == 77 && made->UpdateTimer.TimeLeft == 0
		&& made->SpawnTimer.StartTime == 77 && made->SpawnTimer.TimeLeft == 0);
	delete made;
	CheckIs("factory: gone again", SpawnManagerClass::Array.Count, before);
	Game::IsActive = active;
}

// A stream whose reads and writes fail after a count.
struct Stream : ByteStream
{
	long OPENYR_SYSTEM_CALL Read(void * buffer, unsigned long count, unsigned long * read) override
	{
		if (FailRead-- == 0) {
			return static_cast<long>(0x80004005u);
		}
		return ByteStream::Read(buffer, count, read);
	}
	long OPENYR_SYSTEM_CALL Write(void const * buffer, unsigned long count, unsigned long * written) override
	{
		if (FailWrite-- == 0) {
			return static_cast<long>(0x80004005u);
		}
		++Writes;
		return ByteStream::Write(buffer, count, written);
	}
	int FailRead = 1000;
	int FailWrite = 1000;
	int Writes = 0;
};

template<class T>
T * Fake(std::uintptr_t id)
{
	return reinterpret_cast<T *>(id);
}

void TestSaveLoad()
{
	SpawnManagerClass saved{};
	saved.UniqueID = 0x66;
	saved.Owner = Fake<TechnoClass>(0x2000);
	saved.SpawnType = Fake<AircraftTypeClass>(0x3000);
	saved.Target = Fake<AbstractClass>(0x4000);
	saved.NewTarget = Fake<AbstractClass>(0x5000);
	saved.SpawnCount = 2;
	saved.RegenRate = 7;
	saved.ReloadRate = 8;
	saved.Status = 2;
	saved.UpdateTimer.StartTime = 1;
	saved.UpdateTimer.Clock = 2;
	saved.UpdateTimer.TimeLeft = 3;
	saved.SpawnTimer.StartTime = 4;
	saved.SpawnTimer.Clock = 5;
	saved.SpawnTimer.TimeLeft = 6;
	SpawnControl first{Fake<AircraftClass>(0x1000), SpawnControl::Attacking, {11, 12, 13}, 1};
	SpawnControl second{Fake<AircraftClass>(0x1100), SpawnControl::Dead, {21, 22, 23}, 0};
	SpawnControl * items[2] = {&first, &second};
	LentNodes<SpawnControl *> lent(saved.SpawnedNodes);
	saved.SpawnedNodes.Items = items;
	saved.SpawnedNodes.Count = 2;

	Stream stream;
	CheckIs("save: 0", saved.Save(&stream, 1), 0);
	// The base's image (0x74 bytes, the manager's own), the count, two
	// nodes of 0x18 bytes.
	std::size_t const image = stream.Bytes.size() - 4 - 2 * 0x18;
	CheckIs("save: the count after the image", stream.Word(image), 2);
	Check("save: the nodes as they are", stream.Word(image + 4) == 0x1000 && stream.Word(image + 8) == 3
		&& stream.Word(image + 12) == 11 && stream.Word(image + 16) == 12 && stream.Word(image + 20) == 13
		&& stream.Word(image + 24) == 1 && stream.Word(image + 28) == 0x1100 && stream.Word(image + 32) == 7
		&& stream.Word(image + 48) == 0);
	Stream failing;
	failing.FailWrite = 3; // the id, the image, the count, then the first node fails
	Check("save: a failed node write answered", static_cast<int>(saved.Save(&failing, 0)) < 0);
	Stream noCount;
	noCount.FailWrite = 2; // the id and the image
	Check("save: a failed count write answered", static_cast<int>(saved.Save(&noCount, 0)) < 0 && noCount.Writes == 2);

	SwizzleManagerClass & swizzle = SwizzleManagerClass::Instance;
	swizzle.Swizzles_New.Clear();
	swizzle.Swizzles_Old.Clear();
	Unsorted::CurrentFrame = 300;
	Stream in;
	in.Bytes = stream.Bytes;
	SpawnManagerClass loaded{};
	CheckIs("load: 0", loaded.Load(&in), 0);
	CheckIs("load: everything read", static_cast<long long>(in.Position), static_cast<long long>(stream.Bytes.size()));
	Check("load: the image's fields", loaded.UniqueID == 0x66 && loaded.SpawnCount == 2 && loaded.RegenRate == 7
		&& loaded.ReloadRate == 8 && loaded.Status == 2);
	Check("load: both timers restarted now with no time, the clocks kept", loaded.UpdateTimer.StartTime == 300
		&& loaded.UpdateTimer.TimeLeft == 0 && loaded.UpdateTimer.Clock == 2 && loaded.SpawnTimer.StartTime == 300
		&& loaded.SpawnTimer.TimeLeft == 0 && loaded.SpawnTimer.Clock == 5);
	Check("load: two nodes, increment 10", loaded.SpawnedNodes.Count == 2 && loaded.SpawnedNodes.CapacityIncrement == 10);
	if (loaded.SpawnedNodes.Count == 2) {
		SpawnControl const * const a = loaded.SpawnedNodes.Items[0];
		SpawnControl const * const b = loaded.SpawnedNodes.Items[1];
		Check("load: the nodes' saved state, timers and flags", a->Status == 3 && a->SpawnTimer.StartTime == 11
			&& a->SpawnTimer.Clock == 12 && a->SpawnTimer.TimeLeft == 13 && a->IsSpawnMissile == 1 && b->Status == 7
			&& b->SpawnTimer.TimeLeft == 23 && b->IsSpawnMissile == 0);
		CheckIs("load: six requests", swizzle.Swizzles_Old.Count, 6);
		if (swizzle.Swizzles_Old.Count == 6) {
			SwizzlePointerClass const * const r = swizzle.Swizzles_Old.Items;
			Check("load: the spawns, then the owner, the type and both targets", r[0].ID == 0x1000
				&& r[0].Pointer == &a->Unit && r[1].ID == 0x1100 && r[2].ID == 0x2000 && r[2].Pointer == &loaded.Owner
				&& r[3].ID == 0x3000 && r[3].Pointer == &loaded.SpawnType && r[4].ID == 0x4000
				&& r[4].Pointer == &loaded.Target && r[5].ID == 0x5000 && r[5].Pointer == &loaded.NewTarget);
		}
	}
	swizzle.Swizzles_New.Clear();
	swizzle.Swizzles_Old.Clear();
	// A failed node read: the read node is dropped, nothing swizzled.
	Stream partial;
	partial.Bytes = stream.Bytes;
	partial.FailRead = 4; // the id, the image, the count, the first node; the second fails
	SpawnManagerClass broken{};
	Check("load: a failed node read answered", static_cast<int>(broken.Load(&partial)) < 0
		&& broken.SpawnedNodes.Count == 1 && swizzle.Swizzles_Old.Count == 0);
	swizzle.Swizzles_New.Clear();
	swizzle.Swizzles_Old.Clear();
	// Nodes freed by the managers' destructors (not during a game).
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	static World w;
	world = &w;
	bool const active = Game::IsActive;
	Game::IsActive = false;
	TestGate();
	TestAircraftCycle();
	TestLaunchRefusals();
	TestBuildingHome();
	TestMissiles();
	TestRespawn();
	TestFactory();
	TestSaveLoad();
	Game::IsActive = active;
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
