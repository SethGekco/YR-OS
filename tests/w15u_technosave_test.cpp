// RadioClass's and TechnoClass's slots of the AbstractClass interface (the
// saved game, the sync CRC, an expiring pointer), TechnoClass's arrival in
// a cell and discovery, and the temporal weapon forgetting a techno (wave
// 15b, upper range), on the wave 10a ground. Expected values by hand from
// the disassembly; the CRCs from the CRCEngine fed the same values in the
// order the disassembly sums them; the targeting timer's frames replayed
// from a twin of the scenario's random generator.
// VERIFIES 0x65AC40
// VERIFIES 0x65AB80
// VERIFIES 0x65AB10
// VERIFIES 0x65AAC0
// VERIFIES 0x70C250
// VERIFIES 0x70BF50
// VERIFIES 0x70C270
// VERIFIES 0x7077C0
// VERIFIES 0x6F4960
// VERIFIES 0x6F5090
// VERIFIES 0x71AB60
#include "w10a_world.h"

#include "anim/animclass.h"
#include "audio/audioidxdata.h"
#include "foot/footclass.h"
#include "library/library.h"
#include "particle/particlesystemclass.h"
#include "platform/com.h"
#include "runtime/crc.h"
#include "session/sessionclass.h"
#include "spawn/spawnmanagerclass.h"
#include "swizzle/swizzlemanagerclass.h"
#include "temporal/temporalclass.h"
#include "runtime/fixes.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>

namespace {

using W10a::Check;

W10a::World * world = nullptr;

struct Tape : IStream
{
	long OPENYR_SYSTEM_CALL Read(void * buffer, unsigned long count, unsigned long * read) override
	{
		std::size_t const left = Bytes.size() - Position;
		std::size_t const take = count < left ? count : left;
		if (take != 0) {
			std::memcpy(buffer, Bytes.data() + Position, take);
		}
		Position += take;
		if (read != nullptr) {
			*read = static_cast<unsigned long>(take);
		}
		return 0;
	}
	long OPENYR_SYSTEM_CALL Write(void const * buffer, unsigned long count, unsigned long * written) override
	{
		if (FailWrites) {
			return static_cast<long>(0x80004005u);
		}
		unsigned char const * const bytes = static_cast<unsigned char const *>(buffer);
		Bytes.insert(Bytes.end(), bytes, bytes + count);
		if (written != nullptr) {
			*written = count;
		}
		return 0;
	}
	unsigned Word(std::size_t at) const
	{
		return Bytes[at] | Bytes[at + 1] << 8 | Bytes[at + 2] << 16 | static_cast<unsigned>(Bytes[at + 3]) << 24;
	}
	std::vector<unsigned char> Bytes;
	std::size_t Position = 0;
	bool FailWrites = false;
};

template<class T>
T * Fake(unsigned address)
{
	return reinterpret_cast<T *>(static_cast<std::uintptr_t>(address));
}

std::vector<unsigned> Requests(int from)
{
	std::vector<unsigned> ids;
	auto const & old = SwizzleManagerClass::Instance.Swizzles_Old;
	for (int i = from; i < old.Count; ++i) {
		ids.push_back(static_cast<unsigned>(old.Items[i].ID));
	}
	return ids;
}

CoordStruct Centre(int x, int y)
{
	return CoordStruct{x * 256 + 128, y * 256 + 128, 0};
}

HouseClass & Player()
{
	static HouseClass house;
	return house;
}

HouseClass & Computer()
{
	static HouseClass house;
	return house;
}

void TestRadioSaveLoad()
{
	FakeTechno source;
	source.RadioLinks.SetCapacity(2, nullptr);
	source.RadioLinks.Items[0] = Fake<TechnoClass>(0x1234);
	source.RadioLinks.Items[1] = nullptr;
	Tape tape;
	Check("radio save: 0", source.RadioClass::Save(&tape, 0) == 0);
	// The id, no image (the fake's size is 0), the count, the two links.
	Check("radio save: the count and the links", tape.Bytes.size() == 16 && tape.Word(0)
		== static_cast<unsigned>(reinterpret_cast<std::uintptr_t>(&source)) && tape.Word(4) == 2
		&& tape.Word(8) == 0x1234 && tape.Word(12) == 0);
	Tape same;
	Check("techno save: RadioClass's", source.TechnoClass::Save(&same, 0) == 0 && same.Bytes == tape.Bytes);
	Tape failing;
	failing.FailWrites = true;
	Check("radio save: a failing stream fails", source.RadioClass::Save(&failing, 0) != 0);
	Check("techno save: the answer dropped", source.TechnoClass::Save(&failing, 0) == 0);

	FakeTechno loaded;
	loaded.RadioLinks.SetCapacity(3, nullptr);
	TechnoClass ** const old = loaded.RadioLinks.Items;
	int const from = SwizzleManagerClass::Instance.Swizzles_Old.Count;
	Check("radio load: 0", loaded.RadioClass::Load(&tape) == 0);
	Check("radio load: two links, the saved one swizzled", loaded.RadioLinks.Capacity == 2
		&& loaded.RadioLinks.Items != nullptr && loaded.RadioLinks.Items != old && loaded.RadioLinks.Items[0] == nullptr
		&& loaded.RadioLinks.Items[1] == nullptr && Requests(from) == std::vector<unsigned>{0x1234});
	::operator delete[](old); // forgotten, not freed, by the load
	SwizzleManagerClass::Instance.Swizzles_Old.Clear();

	// TechnoClass's load: the pointers to the swizzle manager in order,
	// the planning token forgotten, the sound handles made again.
	tape.Position = 0;
	FakeTechno techno;
	techno.Owner = Fake<HouseClass>(0x10);
	techno.FireParticleSystem = Fake<ParticleSystemClass>(0x20);
	techno.FiringParticleSystem = Fake<ParticleSystemClass>(0x27);
	techno.InitialOwner = Fake<HouseClass>(0x30);
	techno.Target = Fake<AbstractClass>(0x40);
	techno.Passengers.FirstPassenger = Fake<FootClass>(0x60);
	techno.DrainAnim = Fake<AnimClass>(0x50);
	techno.PlanningToken = Fake<PlanningTokenClass>(0x70);
	techno.GattlingSoundController.Stamp = 9;
	techno.GattlingSoundController.AudioIndex = nullptr;
	techno.GattlingSoundController.Unused = 77;
	techno.IsTurretRotateSoundPlaying = 0;
	techno.TurretIsRotating = 1;
	techno.IsGattlingSoundPlaying = true;
	techno.unknown_4BC = 3;
	techno.IsUnusedGattlingSoundPlaying = true;
	techno.unknown_4D8 = 4;
	techno.QueuedVoiceIndex = 5;
	techno.unknown_4F4 = 6;
	int const before = SwizzleManagerClass::Instance.Swizzles_Old.Count;
	Check("techno load: 0", techno.TechnoClass::Load(&tape) == 0);
	Check("techno load: swizzles in order", Requests(before) == std::vector<unsigned>{0x1234, 0x10, 0x20, 0x27, 0x30,
		0x40, 0x60, 0x50});
	Check("techno load: the pointers taken", techno.Owner == nullptr && techno.FiringParticleSystem == nullptr
		&& techno.Target == nullptr && techno.Passengers.FirstPassenger == nullptr && techno.DrainAnim == nullptr
		&& techno.PlanningToken == nullptr);
	Check("techno load: a sound handle made again", techno.GattlingSoundController.Stamp == 0
		&& techno.GattlingSoundController.AudioIndex == &AudioIDXData::Instance
		&& techno.GattlingSoundController.Unused == 77);
	Check("techno load: the sound flags", techno.IsTurretRotateSoundPlaying == 1 && techno.TurretIsRotating == 0
		&& !techno.IsGattlingSoundPlaying && techno.unknown_4BC == 0 && !techno.IsUnusedGattlingSoundPlaying
		&& techno.unknown_4D8 == 0 && techno.QueuedVoiceIndex == 0xFFFFFFFFu && techno.unknown_4F4 == 0xFFFFFFFFu);
	SwizzleManagerClass::Instance.Swizzles_Old.Clear();
	source.RadioLinks.Items[0] = nullptr;
}

void TestRadioCrcAndExpiry()
{
	FakeTechno radio;
	FakeTechno linked(AbstractType::Infantry);
	FakeTechno other;
	radio.RadioLinks.SetCapacity(3, nullptr);
	radio.RadioLinks.Items[0] = &linked;
	radio.RadioLinks.Items[1] = nullptr;
	radio.RadioLinks.Items[2] = &other;
	CRCEngine got;
	radio.RadioClass::ComputeCRC(got);
	CRCEngine expected;
	radio.MissionClass::ComputeCRC(expected);
	expected(3);
	expected(static_cast<int>(linked.Fetch_ID()));
	expected(static_cast<int>(AbstractType::Infantry));
	expected(static_cast<int>(other.Fetch_ID()));
	expected(static_cast<int>(AbstractType::Unit));
	Check("radio CRC: the capacity, then each link's id and kind", got() == expected());

	// Expiry: a link is dropped only when the object is removed, every
	// slot that holds it.
	radio.RadioLinks.Items[1] = &linked;
	radio.RadioClass::PointerExpired(&linked, false);
	Check("radio expiry: kept unless removed", radio.RadioLinks.Items[0] == &linked && radio.RadioLinks.Items[1] == &linked);
	radio.RadioClass::PointerExpired(&linked, true);
	Check("radio expiry: removed from every slot", radio.RadioLinks.Items[0] == nullptr
		&& radio.RadioLinks.Items[1] == nullptr && radio.RadioLinks.Items[2] == &other);
	radio.RadioLinks.Items[2] = nullptr;
}

// The techno's sum fed the same values in the disassembly's order.
unsigned TechnoModel(FakeTechno const & t, bool playerFlags)
{
	CRCEngine crc;
	t.RadioClass::ComputeCRC(crc);
	crc(t.Group);
	crc(t.ArmorMultiplier);
	crc(t.FirepowerMultiplier);
	crc(0); // IdleActionTimer: stopped, 0 left
	crc(static_cast<int>(t.DisplayProductionTo));
	crc(t.CloakState);
	crc(0); // CloakDelayTimer
	crc(t.WarpFactor);
	crc(t.unknown_bool_250);
	crc(t.LastSightRange);
	crc(t.PitchAngle);
	crc(12); // RearmTimer: 20 frames from frame 92, 12 left at frame 100
	crc(t.Ammo);
	crc(0); // ReloadTimer: run out
	crc(t.Value);
	crc(t.AngleRotatedSideways);
	crc(t.AngleRotatedForwards);
	crc(t.RockingSidewaysPerFrame);
	crc(t.RockingForwardsPerFrame);
	crc(t.IsSinking);
	crc(t.unknown_bool_3CF);
	crc(t.IsUseless);
	crc(t.HasBeenAttacked);
	crc(t.Cloakable);
	crc(t.IsPrimaryFactory);
	crc(t.Spawned);
	crc(t.IsInPlayfield);
	crc(t.IsTether);
	crc(t.IsAlternativeTether);
	if (playerFlags) {
		crc(t.IsOwnedByCurrentPlayer);
		crc(t.DiscoveredByCurrentPlayer);
		crc(t.DiscoveredByComputer);
	}
	crc(t.unknown_bool_41D);
	crc(static_cast<int>(t.EMPLockRemaining));
	crc(static_cast<int>(t.unknown_bool_41E));
	crc(static_cast<int>(t.unknown_bool_41F));
	crc(static_cast<char>(t.SightIncrease));
	crc(2);
	crc(static_cast<int>(t.CurrentTargets.Items[0]->Fetch_ID()));
	crc(70);
	crc(static_cast<int>(t.CurrentTargets.Items[1]->Fetch_ID()));
	crc(80);
	crc(1);
	crc(static_cast<int>(t.AttackedTargets.Items[0]->Fetch_ID()));
	return crc();
}

void TestTechnoCrc()
{
	int const savedMode = SessionClass::Instance.GameMode;
	Unsorted::CurrentFrame = 100;
	FakeTechno t;
	FakeTechno a, b;
	t.Group = 3;
	t.ArmorMultiplier = 1.5;
	t.FirepowerMultiplier = 0.25;
	t.DisplayProductionTo = 0x81;
	t.CloakState = 2;
	t.WarpFactor = 0.75f;
	t.unknown_bool_250 = true;
	t.LastSightRange = 6;
	t.PitchAngle = -0.5f;
	t.IdleActionTimer.StartTime = -1;
	t.IdleActionTimer.TimeLeft = 0;
	t.CloakDelayTimer.StartTime = -1;
	t.CloakDelayTimer.TimeLeft = 0;
	t.RearmTimer.StartTime = 92;
	t.RearmTimer.TimeLeft = 20;
	t.ReloadTimer.StartTime = 50;
	t.ReloadTimer.TimeLeft = 20;
	t.Ammo = 4;
	t.Value = 900;
	t.AngleRotatedSideways = 0.125f;
	t.RockingForwardsPerFrame = 0.0625f;
	t.IsSinking = true;
	t.IsUseless = true;
	t.Spawned = true;
	t.IsAlternativeTether = true;
	t.IsOwnedByCurrentPlayer = true;
	t.DiscoveredByComputer = true;
	t.unknown_bool_41D = true;
	t.EMPLockRemaining = 33;
	t.unknown_bool_41F = true;
	t.SightIncrease = -2;
	t.CurrentTargets.AddItem(&a);
	t.CurrentTargets.AddItem(&b);
	t.CurrentTargetThreatValues.AddItem(70);
	t.CurrentTargetThreatValues.AddItem(80);
	t.AttackedTargets.AddItem(&b);

	SessionClass::Instance.GameMode = 0;
	CRCEngine campaign;
	t.TechnoClass::ComputeCRC(campaign);
	Check("techno CRC: a campaign sums the player's flags", campaign() == TechnoModel(t, true));
	SessionClass::Instance.GameMode = 5;
	CRCEngine five;
	t.TechnoClass::ComputeCRC(five);
	Check("techno CRC: so does game mode 5", five() == TechnoModel(t, true));
	SessionClass::Instance.GameMode = 1;
	CRCEngine skirmish;
	t.TechnoClass::ComputeCRC(skirmish);
	Check("techno CRC: other modes leave them out", skirmish() == TechnoModel(t, false) && skirmish() != campaign());
	// +0x3CE (WasSinkingAlready) is not summed.
	t.WasSinkingAlready = true;
	CRCEngine again;
	t.TechnoClass::ComputeCRC(again);
	Check("techno CRC: +0x3CE not summed", again() == skirmish());
	t.CurrentTargets.Clear();
	t.AttackedTargets.Clear();
	SessionClass::Instance.GameMode = savedMode;
}

void TestPointerExpired()
{
	HouseClass & player = Player();
	HouseClass & computer = Computer();
	Unsorted::ScenarioInit = 0;
	Unsorted::CurrentFrame = 100;
	FakeTechno t, x, y, z;
	t.Owner = &player;
	x.Owner = &computer;
	y.Owner = &computer;
	z.Owner = &player;
	x.Location = Centre(5, 5);
	x.Location.Y += 7;
	z.Location = Centre(6, 5);
	x.IsAlive = true;
	x.Health = 100;

	// An enemy techno leaves the map (not removed) where the player senses
	// nothing: lost as a target.
	t.SpawnOwner = &x;
	t.Transporter = &x;
	t.BunkerLinkedItem = &x;
	t.Target = &x;
	t.LastTarget = &x;
	t.TargetingTimer.StartTime = -1;
	t.TargetingTimer.TimeLeft = 20;
	t.TargetingTimer.Clock = 1;
	t.CurrentTargets.AddItem(&x);
	t.CurrentTargets.AddItem(&y);
	t.CurrentTargetThreatValues.AddItem(5);
	t.CurrentTargetThreatValues.AddItem(7);
	t.AttackedTargets.AddItem(&x);
	Randomizer twin = ScenarioClass::Instance->Random;
	int const frames = twin.RandomRanged(4, 8);
	int const targets = t.TargetsSet;
	t.TechnoClass::PointerExpired(&x, false);
	Check("expiry: the spawn owner", t.SpawnOwner == nullptr);
	Check("expiry: a living transport stays, the bunker outside set-up", t.Transporter == &x && t.BunkerLinkedItem == &x);
	Check("expiry: the timer restarts for 4 to 8 frames, its clock the coordinates' Y",
		t.TargetingTimer.StartTime == 100 && t.TargetingTimer.TimeLeft == frames
		&& t.TargetingTimer.Clock == Centre(5, 5).Y + 7);
	Check("expiry: the target dropped", t.TargetsSet == targets + 1 && t.LastTargetSet == nullptr
		&& t.LastTarget == nullptr);
	Check("expiry: the current targets with their threat", t.CurrentTargets.Count == 1 && t.CurrentTargets.Items[0] == &y
		&& t.CurrentTargetThreatValues.Count == 1 && t.CurrentTargetThreatValues.Items[0] == 7);
	Check("expiry: the attacked targets", t.AttackedTargets.Count == 0);

	// A techno of the same house, not removed: kept as target; the last
	// target goes (not sensed).
	t.Target = &z;
	t.LastTarget = &z;
	t.TargetingTimer.TimeLeft = 20;
	t.TechnoClass::PointerExpired(&z, false);
	Check("expiry: an own techno stays the target", t.TargetsSet == targets + 1 && t.TargetingTimer.TimeLeft == 20
		&& t.LastTarget == nullptr);
	// Sensed by the player where it stands: not lost at all.
	world->At(6, 5).SensorsOfHouses[player.ArrayIndex] = 1;
	t.LastTarget = &z;
	t.TechnoClass::PointerExpired(&z, false);
	Check("expiry: sensed, the last target stays", t.LastTarget == &z);
	world->At(6, 5).SensorsOfHouses[player.ArrayIndex] = 0;
	t.LastTarget = nullptr;
	t.Target = nullptr;

	// Removed: a dead transport goes; during scenario set-up the bunker too.
	x.Health = 0;
	Unsorted::ScenarioInit = 1;
	t.TechnoClass::PointerExpired(&x, true);
	Check("expiry: a dead transport, the bunker during set-up", t.Transporter == nullptr && t.BunkerLinkedItem == nullptr);
	Unsorted::ScenarioInit = 0;

	// The drain links, both ways.
	t.DrainTarget = &x;
	x.DrainingMe = &t;
	computer.RecheckPower = false;
	t.TechnoClass::PointerExpired(&x, false);
	Check("expiry: the drained one", t.DrainTarget == nullptr && x.DrainingMe == nullptr && computer.RecheckPower);
	t.DrainingMe = &y;
	y.DrainTarget = &t;
	player.RecheckPower = false;
	t.TechnoClass::PointerExpired(&y, false);
	Check("expiry: the drainer", t.DrainingMe == nullptr && y.DrainTarget == nullptr && player.RecheckPower);

	// The owner.
	t.IsOwnedByCurrentPlayer = true;
	t.TechnoClass::PointerExpired(&player, true);
	Check("expiry: the owner", t.Owner == nullptr && !t.IsOwnedByCurrentPlayer);
	// Without an owner nothing is sensed (FIX ExpiredNoOwner; the
	// executable reads the missing owner's index).
	if constexpr (Fixes::Enabled) {
		t.LastTarget = &z;
		t.TechnoClass::PointerExpired(&z, false);
		Check("expiry: no owner, nothing sensed", t.LastTarget == nullptr);
	}
	t.CurrentTargets.Clear();
	t.CurrentTargetThreatValues.Clear();
}

// Library Delta 4 (Phobos 0.4): a carrier's spawn deleted with health left
// frees its node to respawn; gamemd keeps the pointer, and a spawn going
// into limbo (not removed) stays either way.
void TestSpawnRemoved()
{
	FakeTechno carrier(AbstractType::Unit);
	// An owner: a spawn going into limbo has its cell looked at for the
	// owner's sensors (read unchecked in gamemd, see FIX ExpiredNoOwner).
	carrier.Owner = &Player();
	FakeAircraft spawn;
	spawn.Health = 50;
	SpawnControl node{};
	node.Status = SpawnControl::Attacking;
	node.Unit = &spawn;
	SpawnControl * items[1] = {&node};
	SpawnManagerClass manager{};
	LentNodes lentManager(manager.SpawnedNodes);
	manager.Owner = &carrier;
	manager.RegenRate = 400;
	manager.SpawnedNodes.Items = items;
	manager.SpawnedNodes.Count = 1;
	carrier.SpawnManager = &manager;
	carrier.TechnoClass::PointerExpired(&spawn, true);
	Check("spawn deleted alive: gamemd keeps it", node.Unit == &spawn && node.Status == SpawnControl::Attacking);
	Library::Clear();
	Library::Select(Library::Id::Delta4);
	carrier.TechnoClass::PointerExpired(&spawn, false);
	Check("delta4 spawn into limbo: kept", node.Unit == &spawn && node.Status == SpawnControl::Attacking);
	carrier.TechnoClass::PointerExpired(&spawn, true);
	Check("delta4 spawn deleted alive: lost, respawning", node.Unit == nullptr && node.Status == SpawnControl::Dead
		&& node.SpawnTimer.StartTime == Unsorted::CurrentFrame && node.SpawnTimer.TimeLeft == 400);
	Library::Clear();
	carrier.SpawnManager = nullptr;
}

void TestDiscovery()
{
	HouseClass & player = Player();
	HouseClass & computer = Computer();
	int const savedMode = SessionClass::Instance.GameMode;
	SessionClass::Instance.GameMode = 0;
	HouseClass::CurrentPlayer = &player;
	player.IsHumanPlayer = true;
	computer.IsHumanPlayer = false;
	computer.IsInPlayerControl = false;

	FakeTechno t;
	t.Owner = &computer;
	computer.RecheckPower = computer.RecheckRadar = computer.DiscoveredByPlayer = false;
	Check("discovered by the player: true", t.TechnoClass::DiscoveredBy(&player));
	Check("discovered by the player: flags", t.DiscoveredByCurrentPlayer && !t.DiscoveredByComputer
		&& computer.RecheckPower && computer.RecheckRadar && computer.DiscoveredByPlayer);
	Check("discovered by the player again: false", !t.TechnoClass::DiscoveredBy(&player));
	Check("discovered by a computer: true, once", t.TechnoClass::DiscoveredBy(&computer) && t.DiscoveredByComputer
		&& !t.TechnoClass::DiscoveredBy(&computer));

	// No house: the computer's flag is set before ObjectClass says no.
	FakeTechno nobody;
	nobody.Owner = &computer;
	Check("discovered by nobody: false, the flag set", !nobody.TechnoClass::DiscoveredBy(nullptr)
		&& nobody.DiscoveredByComputer && !nobody.DiscoveredByCurrentPlayer);

	// The player's own object: its house is not marked discovered.
	FakeTechno own;
	own.Owner = &player;
	own.IsOwnedByCurrentPlayer = true;
	player.DiscoveredByPlayer = false;
	Check("the player's own: true, the house not marked", own.TechnoClass::DiscoveredBy(&player)
		&& !player.DiscoveredByPlayer && player.RecheckPower);

	// A computer's object in ambush found by a computer goes hunting; by a
	// human, not.
	FakeTechno ambush;
	ambush.Owner = &computer;
	ambush.CurrentMission = Mission::Ambush;
	ambush.QueuedMission = Mission::None;
	ambush.TechnoClass::DiscoveredBy(&player);
	Check("ambush found by a human: no hunt", ambush.QueuedMission == Mission::None);
	ambush.TechnoClass::DiscoveredBy(&computer);
	Check("ambush found by a computer: hunt", ambush.QueuedMission == Mission::Hunt);

	SessionClass::Instance.GameMode = savedMode;
	HouseClass::CurrentPlayer = nullptr;
}

void TestUpdatePosition()
{
	world->Reset();
	HouseClass & player = Player();
	HouseClass & computer = Computer();
	HouseClass::CurrentPlayer = &player;
	FakeTechno t;
	t.Owner = &computer;
	t.Location = Centre(5, 5);
	world->At(5, 5).AltFlags = static_cast<unsigned>(AltCellFlag::NoFog);
	computer.DiscoveredByPlayer = false;

	t.TechnoClass::UpdatePosition(1);
	Check("position 1: nothing", !t.IsInPlayfield && !t.DiscoveredByCurrentPlayer);
	t.TechnoClass::UpdatePosition(2);
	Check("position 2: in the playfield", t.IsInPlayfield);
	Check("position 2: a cell without fog, discovered by the player", t.DiscoveredByCurrentPlayer
		&& computer.DiscoveredByPlayer);

	// Under fog: not discovered.
	FakeTechno fogged;
	fogged.Owner = &computer;
	fogged.Location = Centre(6, 6);
	world->At(6, 6).AltFlags = 0;
	fogged.TechnoClass::UpdatePosition(2);
	Check("position 2 under fog: not discovered", fogged.IsInPlayfield && !fogged.DiscoveredByCurrentPlayer);

	// The temporal weapon in use lets its target go.
	FakeTechno victim;
	TemporalClass weapon;
	weapon.Owner = &t;
	weapon.Target = &victim;
	victim.TemporalTargetingMe = &weapon;
	victim.BeingWarpedOut = true;
	t.TemporalImUsing = &weapon;
	t.TechnoClass::UpdatePosition(2);
	Check("position 2: the temporal target let go", weapon.Target == nullptr && victim.TemporalTargetingMe == nullptr
		&& !victim.BeingWarpedOut);
	t.TemporalImUsing = nullptr;
	world->At(5, 5).AltFlags = 0;
	HouseClass::CurrentPlayer = nullptr;
}

void TestForgetTechno()
{
	FakeTechno owner, victim, other;
	TemporalClass weapon;
	weapon.Owner = &owner;
	weapon.Target = &victim;
	weapon.NextTemporal = Fake<TemporalClass>(0x10);
	weapon.PrevTemporal = Fake<TemporalClass>(0x20);
	weapon.SourceSW = Fake<SuperClass>(0x30);
	weapon.unknown_pointer_38 = Fake<void>(0x40);
	victim.TemporalTargetingMe = &weapon;
	weapon.ForgetTechno(&other);
	Check("forget another: nothing", weapon.Target == &victim && owner.EnterIdles == 0);
	weapon.ForgetTechno(&victim);
	Check("forget the target: the links dropped", weapon.Target == nullptr && weapon.NextTemporal == nullptr
		&& weapon.PrevTemporal == nullptr && weapon.SourceSW == nullptr && weapon.unknown_pointer_38 == nullptr);
	Check("forget the target: the owner idles", owner.EnterIdles == 1 && !owner.LastEnterIdleInitial
		&& owner.LastEnterIdleUnused);
	Check("forget the target: the target keeps its link", victim.TemporalTargetingMe == &weapon);

	// The owner itself: the target is let go.
	weapon.Target = &victim;
	victim.BeingWarpedOut = true;
	weapon.ForgetTechno(&owner);
	Check("forget the owner: the target let go", weapon.Target == nullptr && victim.TemporalTargetingMe == nullptr
		&& !victim.BeingWarpedOut && owner.EnterIdles == 1);
	weapon.ForgetTechno(&owner);
	Check("forget the owner without a target: nothing", owner.EnterIdles == 1);
}

} // namespace

int main()
{
	world = new W10a::World();
	Player().ArrayIndex = 0;
	Computer().ArrayIndex = 1;
	TestRadioSaveLoad();
	TestRadioCrcAndExpiry();
	TestTechnoCrc();
	TestPointerExpired();
	TestSpawnRemoved();
	TestDiscovery();
	TestUpdatePosition();
	TestForgetTechno();
	if (W10a::failures != 0) {
		std::printf("%d failure(s)\n", W10a::failures);
		return 1;
	}
	std::printf("w15u_technosave: all passed\n");
	return 0;
}
