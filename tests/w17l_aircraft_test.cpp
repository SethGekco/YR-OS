// VERIFIES 0x41AA80
// VERIFIES 0x4176F0
// VERIFIES 0x4190B0
// AircraftClass's SetDestination (slot 288), EnterIdleMode (slot 289) and
// ReceiveCommand (slot 101)
// of wave 17b (lower range), run by their qualified names on the wave 10a
// ground. Expected values by hand from the disassembly. The dock search
// (slot 330) and the radio sends (slots 157, 158) are scripted and
// recorded; the destinations the bodies give through slot 288 are
// recorded, while the qualified SetDestination ends in FootClass's body,
// which sets Destination.
#include "w13f_common.h"
#include "w12a_typerules.h"
#include "w24l_standinlocomotor.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "game/globals.h"
#include "housetype/housetypeclass.h"
#include "infantry/infantryclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "runtime/fixes.h"
#include "session/sessionclass.h"
#include "team/teamclass.h"
#include "types/weapontypeclass.h"

#include <cstdio>
#include <vector>

using namespace W13f;

namespace {

// The flight tests' aircraft with the dock search scripted (Dock answers,
// the types asked recorded), the first-link sends answered by
// FirstLinkAnswer, and every destination given through slot 288 kept.
struct Jet : Plane
{
	BuildingClass * TryNearestDockBuilding(DynamicVectorClass<BuildingTypeClass *> const * types, int unknown2,
		int unknown3) override
	{
		(void)unknown2;
		(void)unknown3;
		++DocksAsked;
		LastDockTypes = types;
		return Dock;
	}
	RadioCommand SendToFirstLink(RadioCommand command) override
	{
		FirstLinkSends.push_back(command);
		return FirstLinkAnswer;
	}
	void SetDestination(AbstractClass * destination, bool unknown) override
	{
		Destinations.push_back(destination);
		FakeAircraft::SetDestination(destination, unknown);
	}
	BuildingClass * Dock = nullptr;
	int DocksAsked = 0;
	DynamicVectorClass<BuildingTypeClass *> const * LastDockTypes = nullptr;
	RadioCommand FirstLinkAnswer = RadioCommand::AnswerPositive;
	std::vector<AbstractClass *> Destinations;
};

// A locomotor with the one reference its holder (the aircraft) has.
struct HeldLocomotion : FakeLocomotion
{
	HeldLocomotion() { RefCount = 1; }
};

struct Scene
{
	HouseTypeClass Country;
	HouseClass House;
	AircraftTypeClass Type;
	BuildingTypeClass DockType;
	WeaponTypeClass Gun;
	Jet Air;
	HeldLocomotion Engine;
	TechnoClass * Links[1] = {nullptr};
	TechnoClass ** SavedItems = nullptr;
	int SavedCapacity = 0;
	TeamClass Team;
	Scene()
	{
		House.Type = &Country;
		House.ArrayIndex = 0;
		Air.Type = &Type;
		Air.Owner = &House;
		SavedItems = Air.RadioLinks.Items;
		SavedCapacity = Air.RadioLinks.Capacity;
		Air.RadioLinks.Items = Links;
		Air.RadioLinks.Capacity = 1;
	}
	~Scene()
	{
		Air.RadioLinks.Items = SavedItems;
		Air.RadioLinks.Capacity = SavedCapacity;
		Air.Locomotor = nullptr;
		Air.Airstrike = nullptr;
		Air.Target = nullptr;
		Air.LastTarget = nullptr;
		Air.Destination = nullptr;
		Air.LastDestination = nullptr;
		Air.ArchiveTarget = nullptr;
		Air.QueueUpToEnter = nullptr;
		Air.Passengers.FirstPassenger = nullptr;
		Air.Team = nullptr;
		Air.NextObject = nullptr;
		Air.Type = nullptr;
		Air.Owner = nullptr;
		Team.FirstUnit = nullptr;
	}
	// A clean aircraft at (5, 5) on the ground, sleeping, nothing scripted
	// or recorded, not ready for its next mission.
	void Ready()
	{
		Jet & jet = Air;
		Place(jet, Centre(5, 5));
		jet.Height = 0;
		jet.Locomotor = nullptr;
		Engine.Powered = true;
		jet.Destination = nullptr;
		jet.LastDestination = nullptr;
		jet.ArchiveTarget = nullptr;
		jet.QueueUpToEnter = nullptr;
		jet.Target = nullptr;
		jet.LastTarget = nullptr;
		jet.Airstrike = nullptr;
		jet.Team = nullptr;
		jet.Spawned = false;
		jet.IsInPlayfield = true;
		jet.Ammo = 1;
		jet.Passengers.FirstPassenger = nullptr;
		Links[0] = nullptr;
		jet.CurrentMission = Mission::Sleep;
		jet.QueuedMission = Mission::None;
		jet.SuspendedMission = Mission::None;
		jet.MissionStatus = 0;
		jet.IsLocked = false;
		jet.Sends.clear();
		jet.FirstLinkSends.clear();
		jet.LastSendTarget = nullptr;
		jet.SendAnswer = RadioCommand::AnswerPositive;
		jet.FirstLinkAnswer = RadioCommand::AnswerPositive;
		jet.Destinations.clear();
		jet.TargetsSet = 0;
		jet.Dock = nullptr;
		jet.DocksAsked = 0;
		jet.LastDockTypes = nullptr;
		jet.Crashes = 0;
		jet.EnterIdles = 0;
		jet.Ready = false;
		jet.unknown_bool_6AC = true; // FootClass's SetDestination asks the destination no coordinates
		jet.unknown_bool_6B3 = true; // FootClass's EnterIdleMode answers false at once
		jet.NextObject = nullptr;
		Type.MissileSpawn = false;
		Type.AirportBound = false;
		Type.Ammo = 1;
		Type.Weapon[0].WeaponType = &Gun;
		Type.Dock.Clear();
		House.IsHumanPlayer = false;
		House.IsInPlayerControl = false;
		Team.FirstUnit = nullptr;
	}
	// Into the team, its only member.
	void Join()
	{
		Air.Team = &Team;
		Team.FirstUnit = &Air;
		Air.NextTeamMember = nullptr;
	}
};

CellClass * CellAt(int x, int y)
{
	return MapClass::Instance.GetCellAt(CellStruct{static_cast<short>(x), static_cast<short>(y)});
}

bool Sent(std::vector<RadioCommand> const & sends, std::initializer_list<RadioCommand> expected)
{
	return sends == std::vector<RadioCommand>(expected);
}

bool Gave(std::vector<AbstractClass *> const & given, std::initializer_list<AbstractClass *> expected)
{
	return given == std::vector<AbstractClass *>(expected);
}

// A building with a link vector of one slot of the test's.
struct Pad
{
	BuildingTypeClass Type;
	FakeBuilding Building;
	TechnoClass * Links[1] = {nullptr};
	TechnoClass ** SavedItems = nullptr;
	int SavedCapacity = 0;
	Pad()
	{
		Building.Type = &Type;
		SavedItems = Building.RadioLinks.Items;
		SavedCapacity = Building.RadioLinks.Capacity;
		Building.RadioLinks.Items = Links;
		Building.RadioLinks.Capacity = 1;
	}
	void Restore()
	{
		Building.RadioLinks.Items = SavedItems;
		Building.RadioLinks.Capacity = SavedCapacity;
		Building.NextObject = nullptr;
	}
	void Plain()
	{
		Type.UnitRepair = false;
		Type.UnitReload = false;
		Type.Helipad = false;
		Links[0] = nullptr;
		Building.NextObject = nullptr;
	}
};

void TestSetDestination()
{
	Scene s;
	Jet & jet = s.Air;
	static Pad pad;
	static Pad dock;
	BuildingClass * const padBuilding = &pad.Building;
	BuildingClass * const dockBuilding = &dock.Building;
	CellClass * const here = CellAt(5, 5);
	CellClass * const there = CellAt(3, 3);
	FakeUnit bird;
	FakeUnit other;
	auto set = [&](AbstractClass * destination, bool unknown) { jet.AircraftClass::SetDestination(destination, unknown); };
	auto ready = [&] {
		s.Ready();
		jet.Locomotor = &s.Engine; // FootClass's body asks it (a COM error without one)
		pad.Plain();
		dock.Plain();
		here->FirstObject = nullptr;
		here->Flags = 0;
	};

	// No destination: none, and the pad under the aircraft is not looked at.
	ready();
	jet.Destination = there;
	jet.Locomotor = &s.Engine;
	s.Engine.Powered = false;
	pad.Type.UnitRepair = true;
	here->FirstObject = padBuilding;
	s.Links[0] = padBuilding;
	set(nullptr, false);
	Check("none: no destination", jet.Destination == nullptr);
	Check("none: the pad not looked at", !s.Engine.Powered && jet.FirstLinkSends.empty());

	// A destination in the air: none either, the pad not looked at.
	ready();
	Place(bird, Centre(7, 7));
	bird.Height = Unsorted::LevelHeight * 2;
	jet.Destination = there;
	jet.Locomotor = &s.Engine;
	s.Engine.Powered = false;
	pad.Type.UnitRepair = true;
	here->FirstObject = padBuilding;
	s.Links[0] = padBuilding;
	set(&bird, true);
	Check("in the air: no destination", jet.Destination == nullptr);
	Check("in the air: the pad not looked at", !s.Engine.Powered && jet.FirstLinkSends.empty());

	// A cell, nothing under the aircraft: FootClass's body takes it.
	ready();
	set(there, true);
	Check("cell: the destination", jet.Destination == there && jet.Sends.empty() && jet.FirstLinkSends.empty()
		&& jet.ArchiveTarget == nullptr);

	// A repair pad under the aircraft: the locomotor powered, the first link
	// (the pad) unlinked as it is not the destination.
	ready();
	jet.Locomotor = &s.Engine;
	s.Engine.Powered = false;
	pad.Type.UnitRepair = true;
	here->FirstObject = padBuilding;
	s.Links[0] = padBuilding;
	set(there, true);
	Check("pad: powered", s.Engine.Powered);
	Check("pad: the pad unlinked", Sent(jet.FirstLinkSends, {RadioCommand::NotifyUnlink}));
	Check("pad: the destination", jet.Destination == there);
	// A reload pad likewise; the pad itself as the destination stays linked
	// (not entering, so the building checks are skipped).
	ready();
	jet.Locomotor = &s.Engine;
	s.Engine.Powered = false;
	pad.Type.UnitReload = true;
	here->FirstObject = padBuilding;
	s.Links[0] = padBuilding;
	set(padBuilding, true);
	Check("reload pad, its own destination: powered, still linked", s.Engine.Powered && jet.FirstLinkSends.empty()
		&& jet.Destination == padBuilding && jet.ArchiveTarget == nullptr);
	// Another first link: nothing sent.
	ready();
	jet.Locomotor = &s.Engine;
	pad.Type.UnitRepair = true;
	here->FirstObject = padBuilding;
	s.Links[0] = &other;
	set(there, true);
	Check("pad, another link: nothing sent", jet.FirstLinkSends.empty() && jet.Destination == there);
	// FIX AircraftPadNoLocomotor: no locomotor: nothing powered (the
	// executable raises a COM error).
	if constexpr (Fixes::Enabled) {
		ready();
		jet.Locomotor = nullptr;
		pad.Type.UnitRepair = true;
		here->FirstObject = padBuilding;
		s.Links[0] = padBuilding;
		set(there, true);
		Check("pad, no locomotor: still unlinked", Sent(jet.FirstLinkSends, {RadioCommand::NotifyUnlink})
			&& jet.Destination == there);
	}
	// The aircraft itself first in the cell, the pad after it.
	ready();
	jet.Locomotor = &s.Engine;
	s.Engine.Powered = false;
	pad.Type.UnitRepair = true;
	here->FirstObject = &jet;
	jet.NextObject = padBuilding;
	set(there, true);
	Check("pad after the aircraft: found", s.Engine.Powered);
	// A plain building: nothing.
	ready();
	jet.Locomotor = &s.Engine;
	s.Engine.Powered = false;
	here->FirstObject = padBuilding;
	s.Links[0] = padBuilding;
	set(there, true);
	Check("plain building: nothing", !s.Engine.Powered && jet.FirstLinkSends.empty() && jet.Destination == there);
	// Only a unit: FootClass's body at once.
	ready();
	jet.Locomotor = &s.Engine;
	s.Engine.Powered = false;
	here->FirstObject = &other;
	set(there, true);
	Check("a unit only: nothing", !s.Engine.Powered && jet.Destination == there);
	here->FirstObject = nullptr;
	// A bridge head: not looked at.
	ready();
	jet.Locomotor = &s.Engine;
	s.Engine.Powered = false;
	pad.Type.UnitRepair = true;
	here->FirstObject = padBuilding;
	here->Flags = static_cast<unsigned>(CellFlag::BridgeHead);
	s.Links[0] = padBuilding;
	set(there, true);
	Check("bridge head: not looked at", !s.Engine.Powered && jet.FirstLinkSends.empty());
	here->Flags = 0;
	here->FirstObject = nullptr;

	// Entering a full Helipad without contact: the archive target; a dock
	// that answers QueryCanEnter is linked and entered (started when ready).
	ready();
	pad.Type.Helipad = true;
	pad.Links[0] = &other;
	jet.QueuedMission = Mission::Enter;
	jet.Ready = true;
	jet.Dock = dockBuilding;
	set(padBuilding, true);
	Check("helipad: archived", jet.ArchiveTarget == padBuilding);
	Check("helipad: the dock asked for", jet.DocksAsked == 1 && jet.LastDockTypes == &s.Type.Dock);
	Check("helipad: no destination given first", Gave(jet.Destinations, {nullptr}));
	Check("helipad: asked and linked", Sent(jet.Sends, {RadioCommand::QueryCanEnter, RadioCommand::RequestLink})
		&& jet.LastSendTarget == dockBuilding);
	Check("helipad: Enter started", jet.CurrentMission == Mission::Enter && jet.QueuedMission == Mission::None);
	Check("helipad: heading for the dock", jet.Destination == dockBuilding && jet.QueueUpToEnter == nullptr);
	// The dock refuses: a spot near a dock (the cell under the aircraft), Move.
	ready();
	pad.Type.Helipad = true;
	pad.Links[0] = &other;
	jet.CurrentMission = Mission::Enter;
	jet.Dock = dockBuilding;
	jet.SendAnswer = RadioCommand::AnswerNegative;
	set(padBuilding, true);
	Check("helipad refused: asked only", Sent(jet.Sends, {RadioCommand::QueryCanEnter}));
	Check("helipad refused: Move queued", jet.QueuedMission == Mission::Move && jet.CurrentMission == Mission::Enter);
	Check("helipad refused: the spot", jet.Destination == here);
	// No dock: likewise.
	ready();
	pad.Type.Helipad = true;
	pad.Links[0] = &other;
	jet.CurrentMission = Mission::Enter;
	set(padBuilding, true);
	Check("helipad, no dock: nothing sent, the spot", jet.Sends.empty() && jet.QueuedMission == Mission::Move
		&& jet.Destination == here);
	// A repair helipad: queued up to enter instead, no destination.
	ready();
	pad.Type.Helipad = true;
	pad.Type.UnitRepair = true;
	pad.Links[0] = &other;
	jet.CurrentMission = Mission::Enter;
	jet.Dock = dockBuilding;
	set(padBuilding, true);
	Check("repair helipad: queued up, no destination", jet.QueueUpToEnter == padBuilding && jet.Destination == nullptr
		&& jet.ArchiveTarget == padBuilding);
	Check("repair helipad: the dock still asked and linked", Sent(jet.Sends,
		{RadioCommand::QueryCanEnter, RadioCommand::RequestLink}));
	// A repair building only: no dock asked for.
	ready();
	pad.Type.UnitRepair = true;
	pad.Links[0] = &other;
	jet.CurrentMission = Mission::Enter;
	set(padBuilding, true);
	Check("full repair building: queued up", jet.QueueUpToEnter == padBuilding && jet.Destination == nullptr
		&& jet.DocksAsked == 0 && jet.Sends.empty());
	// A plain full building: archived, still the destination.
	ready();
	pad.Links[0] = &other;
	jet.CurrentMission = Mission::Enter;
	set(padBuilding, true);
	Check("full plain building: archived, the destination", jet.ArchiveTarget == padBuilding
		&& jet.Destination == padBuilding && jet.Sends.empty());
	// Not entering: none of this.
	ready();
	pad.Type.UnitRepair = true;
	pad.Links[0] = &other;
	jet.CurrentMission = Mission::Move;
	set(padBuilding, true);
	Check("not entering: just the destination", jet.ArchiveTarget == nullptr && jet.QueueUpToEnter == nullptr
		&& jet.Destination == padBuilding);

	// A free link, no contact: asked to load.
	ready();
	jet.CurrentMission = Mission::Enter;
	set(padBuilding, true);
	Check("free, accepted: asked to load", Sent(jet.Sends, {RadioCommand::RequestLoading})
		&& jet.LastSendTarget == padBuilding && jet.FirstLinkSends.empty());
	Check("free, accepted: archived, the destination", jet.ArchiveTarget == padBuilding
		&& jet.Destination == padBuilding);
	ready();
	jet.CurrentMission = Mission::Enter;
	jet.SendAnswer = RadioCommand::AnswerNegative;
	set(padBuilding, true);
	Check("free, refused: unlinked, archived, the destination", Sent(jet.FirstLinkSends, {RadioCommand::NotifyUnlink})
		&& jet.ArchiveTarget == padBuilding && jet.Destination == padBuilding);
	// Refused by a reload building: no destination; the old destination is
	// the archive target.
	ready();
	pad.Type.UnitReload = true;
	jet.CurrentMission = Mission::Enter;
	jet.SendAnswer = RadioCommand::AnswerNegative;
	jet.Destination = there;
	set(padBuilding, true);
	Check("free reload, refused: the old destination archived", jet.ArchiveTarget == there
		&& jet.Destination == nullptr);
	// Accepted by a repair building with no destination before: nothing
	// archived, the destination.
	ready();
	pad.Type.UnitRepair = true;
	jet.CurrentMission = Mission::Enter;
	set(padBuilding, true);
	Check("free repair, accepted: nothing archived", jet.ArchiveTarget == nullptr && jet.Destination == padBuilding);

	// In contact (with someone): a building with no free link is archived.
	ready();
	s.Links[0] = &other;
	pad.Links[0] = &bird;
	jet.CurrentMission = Mission::Enter;
	set(padBuilding, true);
	Check("contact, full: archived", jet.ArchiveTarget == padBuilding && jet.Destination == padBuilding
		&& jet.FirstLinkSends.empty());
	// One with room that does not hold the aircraft: asked through the
	// first link; answered, nothing more (the destination stays).
	ready();
	s.Links[0] = &other;
	jet.CurrentMission = Mission::Enter;
	jet.Destination = there;
	set(padBuilding, true);
	Check("contact, answered: nothing more", Sent(jet.FirstLinkSends, {RadioCommand::RequestLoading})
		&& jet.Destination == there && jet.ArchiveTarget == nullptr);
	// Not answered, a repair building: unlinked, archived, no destination.
	ready();
	s.Links[0] = &other;
	pad.Type.UnitRepair = true;
	jet.CurrentMission = Mission::Enter;
	jet.FirstLinkAnswer = RadioCommand::AnswerNegative;
	set(padBuilding, true);
	Check("contact, not answered: unlinked", Sent(jet.FirstLinkSends,
		{RadioCommand::RequestLoading, RadioCommand::NotifyUnlink}));
	Check("contact, not answered, repair: archived, no destination", jet.ArchiveTarget == padBuilding
		&& jet.Destination == nullptr);
	// Already holding the aircraft: nothing.
	ready();
	s.Links[0] = &other;
	pad.Links[0] = &jet;
	jet.CurrentMission = Mission::Enter;
	set(padBuilding, true);
	Check("contact, held: nothing", jet.FirstLinkSends.empty() && jet.Destination == padBuilding
		&& jet.ArchiveTarget == nullptr);

	pad.Restore();
	dock.Restore();
	here->FirstObject = nullptr;
}

void TestEnterIdleMode()
{
	StandInLocomotor legs; // on the ground: its layer is asked (a COM error without one)
	Scene s;
	Jet & jet = s.Air;
	static Pad dock;
	BuildingClass * const dockBuilding = &dock.Building;
	CellClass * const here = CellAt(5, 5);
	CellClass * const there = CellAt(3, 3);
	FakeUnit cargo;
	int strike = 0;
	auto idle = [&] { return jet.AircraftClass::EnterIdleMode(false, true); };
	auto ready = [&] {
		s.Ready();
		jet.Locomotor = &legs;
		dock.Plain();
	};
	auto aloft = [&] {
		jet.Locomotor = &s.Engine; // its layer is not the ground
		jet.Height = 1000;
	};

	// An overridden mission is reverted; a reverted Patrol starts over,
	// unlocked. FootClass's body is not reached.
	ready();
	jet.unknown_bool_6B3 = false;
	jet.SuspendedMission = Mission::Patrol;
	jet.CurrentMission = Mission::Attack;
	jet.MissionStatus = 3;
	jet.IsLocked = true;
	Check("overridden: false", !idle());
	Check("overridden: Patrol again, from the start, unlocked", jet.CurrentMission == Mission::Patrol
		&& jet.MissionStatus == 0 && !jet.IsLocked && jet.SuspendedMission == Mission::None);
	Check("overridden: nothing more", !jet.unknown_bool_6B3 && jet.QueuedMission == Mission::None);
	ready();
	jet.SuspendedMission = Mission::Guard;
	jet.MissionStatus = 3;
	jet.IsLocked = true;
	Check("overridden Guard: false", !idle());
	Check("overridden Guard: status and lock kept", jet.CurrentMission == Mission::Guard && jet.MissionStatus == 3
		&& jet.IsLocked);

	// A run without an airstrike: false, nothing done.
	for (Mission const run : {Mission::Retreat, Mission::ParadropApproach, Mission::ParadropOverfly,
		Mission::SpyplaneApproach, Mission::SpyplaneOverfly}) {
		ready();
		jet.unknown_bool_6B3 = false;
		jet.CurrentMission = run;
		Check("run: false", !idle());
		Check("run: nothing done", !jet.unknown_bool_6B3 && jet.QueuedMission == Mission::None
			&& jet.Destinations.empty());
	}
	// With an airstrike it goes on.
	ready();
	jet.CurrentMission = Mission::Retreat;
	jet.Airstrike = reinterpret_cast<AirstrikeClass *>(&strike);
	idle();
	Check("run with an airstrike: a mission queued", jet.QueuedMission == Mission::Area_Guard);

	// A queued approach starts instead.
	for (Mission const approach : {Mission::ParadropApproach, Mission::SpyplaneApproach}) {
		ready();
		jet.unknown_bool_6B3 = false;
		jet.QueuedMission = approach;
		Check("approach queued: false", !idle());
		Check("approach queued: started", jet.CurrentMission == approach && jet.QueuedMission == Mission::None
			&& !jet.unknown_bool_6B3);
	}

	// FootClass's answer is the answer: with a queued destination it is
	// true (the destination given first).
	ready();
	jet.unknown_bool_6B3 = false;
	jet.unknown_abstract_array_588.AddItem(there);
	Check("foot: true", idle());
	Check("foot: its destination first", jet.unknown_bool_6B3 && Gave(jet.Destinations, {there, nullptr})
		&& jet.unknown_abstract_array_588.Count == 0);

	// On the ground: stops and guards; a computer's armed aircraft out of a
	// team guards the area.
	ready();
	Check("ground: false (FootClass's)", !idle());
	Check("ground: destination and target dropped", Gave(jet.Destinations, {nullptr}) && jet.TargetsSet == 1);
	Check("ground: Area_Guard", jet.QueuedMission == Mission::Area_Guard);
	ready();
	s.House.IsHumanPlayer = true;
	idle();
	Check("ground, human: Guard", jet.QueuedMission == Mission::Guard);
	ready();
	s.Type.Weapon[0].WeaponType = nullptr;
	jet.Ammo = 0;
	idle();
	Check("ground, unarmed: Guard", jet.QueuedMission == Mission::Guard);
	ready();
	s.Join();
	idle();
	Check("ground, in a team: Guard", jet.QueuedMission == Mission::Guard && jet.Team == &s.Team);
	// Below the landing altitude, or a MissileSpawn type: the ground too.
	ready();
	jet.Locomotor = &s.Engine;
	jet.Height = 0;
	idle();
	Check("at the landing altitude: ground", jet.QueuedMission == Mission::Area_Guard
		&& Gave(jet.Destinations, {nullptr}));
	ready();
	aloft();
	s.Type.MissileSpawn = true;
	idle();
	Check("missile spawn: ground", jet.QueuedMission == Mission::Area_Guard && Gave(jet.Destinations, {nullptr}));

	// Spawned on the ground: unloads its passengers (guards in a team),
	// retreats when empty out of a team.
	ready();
	jet.Spawned = true;
	jet.Passengers.FirstPassenger = &cargo;
	idle();
	Check("spawned, loaded: Unload", jet.QueuedMission == Mission::Unload && jet.Destinations.empty());
	ready();
	jet.Spawned = true;
	jet.Passengers.FirstPassenger = &cargo;
	s.Join();
	idle();
	Check("spawned, loaded, in a team: Guard", jet.QueuedMission == Mission::Guard);
	ready();
	jet.Spawned = true;
	idle();
	Check("spawned, empty: Retreat, target and destination dropped", jet.QueuedMission == Mission::Retreat
		&& Gave(jet.Destinations, {nullptr}) && jet.TargetsSet == 1);
	ready();
	jet.Spawned = true;
	s.Join();
	idle();
	Check("spawned, empty, in a team: Guard, nothing dropped", jet.QueuedMission == Mission::Guard
		&& jet.Destinations.empty() && jet.TargetsSet == 0);

	// In the air with passengers: to a spot near a dock (the cell under the
	// aircraft here), or unloads when Spawned.
	ready();
	aloft();
	jet.Passengers.FirstPassenger = &cargo;
	idle();
	Check("air, loaded: Move to the spot", jet.QueuedMission == Mission::Move && Gave(jet.Destinations, {here}));
	ready();
	aloft();
	jet.Passengers.FirstPassenger = &cargo;
	jet.Spawned = true;
	idle();
	Check("air, spawned, loaded: Unload at the spot", jet.QueuedMission == Mission::Unload
		&& Gave(jet.Destinations, {here}));
	ready();
	aloft();
	jet.Passengers.FirstPassenger = &cargo;
	jet.Spawned = true;
	s.Join();
	idle();
	Check("air, spawned, loaded, in a team: Guard", jet.QueuedMission == Mission::Guard && jet.Destinations.empty());

	// Unarmed in a team: false, nothing queued.
	ready();
	aloft();
	s.Type.Weapon[0].WeaponType = nullptr;
	s.Join();
	Check("air, unarmed, in a team: false", !idle());
	Check("air, unarmed, in a team: nothing queued", jet.QueuedMission == Mission::None && jet.Team == &s.Team);
	// A computer's type without ammunition leaves its team (all members in
	// the playfield) first, and then heads for the spot.
	ready();
	aloft();
	s.Type.Weapon[0].WeaponType = nullptr;
	s.Type.Ammo = 0;
	jet.Ammo = 0;
	s.Join();
	idle();
	Check("air, unarmed, liberated: out of the team", jet.Team == nullptr && s.Team.FirstUnit == nullptr);
	Check("air, unarmed, liberated: Move to the spot", jet.QueuedMission == Mission::Move
		&& Gave(jet.Destinations, {here}));
	// Not all members in the playfield: kept.
	ready();
	aloft();
	s.Type.Weapon[0].WeaponType = nullptr;
	s.Type.Ammo = 0;
	s.Join();
	jet.IsInPlayfield = false;
	Check("air, unarmed, not in the playfield: false", !idle() && jet.Team == &s.Team);
	// A human's Spawned aircraft leaves too.
	ready();
	aloft();
	s.House.IsHumanPlayer = true;
	jet.Spawned = true;
	s.Join();
	idle();
	Check("air, human spawned: out of the team, Hunt", jet.Team == nullptr && jet.QueuedMission == Mission::Hunt);

	// Spawned and armed: out of ammunition it retreats (leaving its team).
	ready();
	aloft();
	jet.Spawned = true;
	jet.Ammo = 0;
	idle();
	Check("spawned, no ammunition: Retreat", jet.QueuedMission == Mission::Retreat
		&& Gave(jet.Destinations, {nullptr}) && jet.TargetsSet == 1);
	ready();
	aloft();
	jet.Spawned = true;
	jet.Ammo = 0;
	s.Join();
	idle();
	Check("spawned, no ammunition, in a team: out of it, Retreat", jet.Team == nullptr
		&& jet.QueuedMission == Mission::Retreat);
	ready();
	aloft();
	jet.Spawned = true;
	idle();
	Check("spawned, armed: Hunt", jet.QueuedMission == Mission::Hunt && jet.Destinations.empty());
	ready();
	aloft();
	jet.Spawned = true;
	s.Join();
	idle();
	Check("spawned, armed, in a team: Guard", jet.QueuedMission == Mission::Guard);

	// Attacking with ammunition and a target, or Attack queued: Attack.
	ready();
	aloft();
	FakeUnit enemy;
	jet.Target = &enemy;
	jet.CurrentMission = Mission::Attack;
	jet.Ready = true;
	idle();
	Check("attacking: Attack kept", jet.CurrentMission == Mission::Attack && jet.DocksAsked == 0);
	ready();
	aloft();
	jet.Target = &enemy;
	jet.QueuedMission = Mission::Attack;
	idle();
	Check("Attack queued: Attack", jet.QueuedMission == Mission::Attack && jet.DocksAsked == 0);

	// Otherwise in the air with a Dock list: the nearest dock, linked and
	// entered.
	ready();
	aloft();
	s.Type.Dock.AddItem(&s.DockType);
	jet.Dock = dockBuilding;
	idle();
	Check("dock: asked for", jet.DocksAsked == 1 && jet.LastDockTypes == &s.Type.Dock);
	Check("dock: linked", Sent(jet.Sends, {RadioCommand::RequestLink}) && jet.LastSendTarget == dockBuilding);
	Check("dock: Enter", jet.QueuedMission == Mission::Enter && Gave(jet.Destinations, {nullptr, dockBuilding}));
	// Refused: the spot near a dock.
	ready();
	aloft();
	s.Type.Dock.AddItem(&s.DockType);
	jet.Dock = dockBuilding;
	jet.SendAnswer = RadioCommand::AnswerNegative;
	idle();
	Check("dock refused: Move to the spot", jet.QueuedMission == Mission::Move
		&& Gave(jet.Destinations, {nullptr, here}));
	// None, AirportBound: crashes, false.
	ready();
	aloft();
	s.Type.Dock.AddItem(&s.DockType);
	s.Type.AirportBound = true;
	Check("no dock, airport bound: false", !idle());
	Check("no dock, airport bound: crashed", jet.Crashes == 1 && jet.LastCrashKiller == nullptr
		&& jet.QueuedMission == Mission::None);
	// LIBRARY Delta4 (Phobos 0.4.0.1): the same while the map's objects
	// are placed (its docks not yet): gamemd crashes it, from Delta 4 the
	// guard mission.
	++Unsorted::ScenarioInit;
	ready();
	aloft();
	s.Type.Dock.AddItem(&s.DockType);
	s.Type.AirportBound = true;
	Check("placing, no dock, airport bound: gamemd, crashed", !idle() && jet.Crashes == 1);
	Library::Select(Library::Id::Delta4);
	ready();
	aloft();
	s.Type.Dock.AddItem(&s.DockType);
	s.Type.AirportBound = true;
	idle();
	Check("placing, no dock, airport bound: Delta4, Area_Guard", jet.Crashes == 0
		&& jet.QueuedMission == Mission::Area_Guard && jet.DocksAsked == 1);
	--Unsorted::ScenarioInit;
	ready();
	aloft();
	s.Type.Dock.AddItem(&s.DockType);
	s.Type.AirportBound = true;
	Check("in the game, no dock, airport bound: Delta4, crashed", !idle() && jet.Crashes == 1);
	Library::Clear();
	// No Dock list, or already entering somewhere, or out of the playfield
	// in a team: the guard mission.
	ready();
	aloft();
	idle();
	Check("no dock list: Area_Guard", jet.QueuedMission == Mission::Area_Guard && jet.DocksAsked == 0);
	ready();
	aloft();
	s.Type.Dock.AddItem(&s.DockType);
	jet.Destination = there;
	jet.CurrentMission = Mission::Enter;
	idle();
	Check("entering already: Area_Guard", jet.QueuedMission == Mission::Area_Guard && jet.DocksAsked == 0);
	ready();
	aloft();
	s.Type.Dock.AddItem(&s.DockType);
	s.Join();
	jet.IsInPlayfield = false;
	idle();
	Check("out of the playfield in a team: Guard", jet.QueuedMission == Mission::Guard && jet.DocksAsked == 0);

	// Armed, out of ammunition and without a link: to a dock, Enter.
	ready();
	jet.Ammo = 0;
	jet.Dock = dockBuilding;
	idle();
	Check("no ammunition: to the dock", jet.QueuedMission == Mission::Enter
		&& Gave(jet.Destinations, {nullptr, dockBuilding}) && jet.TargetsSet == 2);
	ready();
	jet.Ammo = 0;
	s.Type.AirportBound = true;
	Check("no ammunition, no dock, airport bound: false", !idle());
	Check("no ammunition, no dock, airport bound: crashed", jet.Crashes == 1 && jet.QueuedMission == Mission::None);
	// LIBRARY Delta4: while placing, from Delta 4 not crashed.
	++Unsorted::ScenarioInit;
	Library::Select(Library::Id::Delta4);
	ready();
	jet.Ammo = 0;
	s.Type.AirportBound = true;
	idle();
	Check("placing, no ammunition, no dock, airport bound: Delta4, Area_Guard", jet.Crashes == 0
		&& jet.QueuedMission == Mission::Area_Guard);
	Library::Clear();
	--Unsorted::ScenarioInit;
	ready();
	jet.Ammo = 0;
	idle();
	Check("no ammunition, no dock: Area_Guard", jet.QueuedMission == Mission::Area_Guard && jet.DocksAsked == 1);
	// Any link: Enter.
	ready();
	s.Links[0] = dockBuilding;
	idle();
	Check("a link: Enter", jet.QueuedMission == Mission::Enter);
	ready();
	s.Links[0] = dockBuilding;
	jet.Ammo = 0;
	idle();
	Check("a link, no ammunition: no dock asked, Enter", jet.DocksAsked == 0 && jet.QueuedMission == Mission::Enter);

	// Ready: the mission starts.
	ready();
	jet.Ready = true;
	idle();
	Check("ready: started", jet.CurrentMission == Mission::Area_Guard && jet.QueuedMission == Mission::None);

	dock.Restore();
}

// A unit whose radio answers are scripted: every message recorded, with
// the data it came with, and answered Answer.
struct Rider : FakeUnit
{
	RadioCommand ReceiveCommand(TechnoClass * from, RadioCommand command, AbstractClass *& data) override
	{
		(void)from;
		Got.push_back(command);
		LastData = data;
		return Answer;
	}
	std::vector<RadioCommand> Got;
	AbstractClass * LastData = nullptr;
	RadioCommand Answer = RadioCommand::AnswerPositive;
};

void TestReceiveCommand()
{
	Scene s;
	Jet & jet = s.Air;
	static Pad dock;
	BuildingClass * const dockBuilding = &dock.Building;
	CellClass * const here = CellAt(5, 5);
	CellClass * const there = CellAt(3, 3);
	Motor wheels;
	Rider rider;
	rider.Owner = &s.House;
	HouseTypeClass otherCountry;
	HouseClass enemy;
	enemy.Type = &otherCountry;
	enemy.ArrayIndex = 1;
	FakeUnit cargo;
	cargo.Owner = &s.House;
	FakeUnit stranger;
	stranger.Owner = &enemy;
	FakeUnit link;
	AbstractClass * data = nullptr;
	auto receive = [&](TechnoClass * from, RadioCommand command) {
		return jet.AircraftClass::ReceiveCommand(from, command, data);
	};
	auto ready = [&] {
		s.Ready();
		dock.Plain();
		data = nullptr;
		s.Type.Carryall = false;
		s.Type.Passengers = 0;
		s.Type.DeployTime = 0.5; // 450 frames
		s.Type.Ammo = 4;
		jet.Passengers.NumPassengers = 0;
		jet.IsTether = false;
		jet.unknown_bool_6AF = true; // FootClass's NotifyLeave does not scatter
		jet.UnloadTimer = TransitionTimer();
		rider.Got.clear();
		rider.LastData = nullptr;
		rider.Answer = RadioCommand::AnswerPositive;
		// A standing locomotor: the executable raises E_POINTER where the
		// body asks a missing one (FIX AircraftRadioNoLocomotor).
		jet.Locomotor = &wheels;
		wheels.Moving = false;
		link.IsSelected = false;
	};

	// On a run without an airstrike: AnswerInvalid for everything.
	ready();
	jet.CurrentMission = Mission::Retreat;
	jet.Ammo = 4;
	Check("run: invalid", receive(&cargo, RadioCommand::QueryDone) == RadioCommand::AnswerInvalid);
	int strike = 0;
	jet.Airstrike = reinterpret_cast<AirstrikeClass *>(&strike);
	Check("run with an airstrike: answered", receive(&cargo, RadioCommand::QueryDone) == RadioCommand::AnswerPositive);

	// NotifyUnloaded to a Carryall moving tethered: refused from its first
	// passenger or its destination; otherwise TechnoClass's (untether and
	// unlink, answered by the unlink).
	ready();
	s.Type.Carryall = true;
	jet.CurrentMission = Mission::Move;
	jet.IsTether = true;
	jet.Passengers.FirstPassenger = &cargo;
	Check("unloaded from the cargo: refused", receive(&cargo, RadioCommand::NotifyUnloaded) == RadioCommand::AnswerNegative
		&& jet.Sends.empty());
	jet.Passengers.FirstPassenger = nullptr;
	jet.Destination = &cargo;
	Check("unloaded from the destination: refused", receive(&cargo, RadioCommand::NotifyUnloaded)
		== RadioCommand::AnswerNegative && jet.Sends.empty());
	jet.IsTether = false;
	jet.SendAnswer = RadioCommand::AnswerNegative;
	Check("unloaded, not tethered: TechnoClass's answer", receive(&cargo, RadioCommand::NotifyUnloaded)
		== RadioCommand::AnswerNegative);
	Check("unloaded, not tethered: untethered and unlinked", Sent(jet.Sends,
		{RadioCommand::RequestUntether, RadioCommand::NotifyUnlink}));
	jet.Destination = nullptr;

	// RequestLoading with room: the unload timer starts toward 11, the
	// rider is asked whether it moves and told to move to the aircraft.
	ready();
	s.Type.Passengers = 2;
	s.Links[0] = &link;
	link.IsSelected = true;
	Check("loading: positive", receive(&rider, RadioCommand::RequestLoading) == RadioCommand::AnswerPositive);
	Check("loading: the timer started toward 11", jet.UnloadTimer.State1 && jet.UnloadTimer.State2
		&& jet.UnloadTimer.Rate2 == 450);
	Check("loading: asked whether it moves", Sent(jet.Sends, {RadioCommand::QueryMoving}) && jet.LastSendTarget == &rider);
	Check("loading: told to move here", rider.Got.size() == 1 && rider.Got[0] == RadioCommand::RequestMoveTo
		&& rider.LastData == &jet && data == &jet);
	Check("loading: the first link deselected", !link.IsSelected);
	// The move refused: unlinked.
	ready();
	s.Type.Passengers = 2;
	rider.Answer = RadioCommand::AnswerNegative;
	Check("loading, move refused: positive", receive(&rider, RadioCommand::RequestLoading) == RadioCommand::AnswerPositive);
	Check("loading, move refused: unlinked", Sent(jet.Sends, {RadioCommand::QueryMoving, RadioCommand::NotifyUnlink}));
	// Not answered whether it moves: nothing more.
	ready();
	s.Type.Passengers = 2;
	jet.SendAnswer = RadioCommand::AnswerNegative;
	Check("loading, no answer: positive", receive(&rider, RadioCommand::RequestLoading) == RadioCommand::AnswerPositive
		&& rider.Got.empty() && data == nullptr);
	// Moving: nothing but the answer.
	ready();
	s.Type.Passengers = 2;
	jet.Locomotor = &wheels;
	wheels.Moving = true;
	Check("loading, moving: positive, nothing done", receive(&rider, RadioCommand::RequestLoading)
		== RadioCommand::AnswerPositive && jet.Sends.empty() && !jet.UnloadTimer.State1);
	// Full, or no room at all: FootClass's answer (invalid here).
	ready();
	s.Type.Passengers = 2;
	jet.Passengers.NumPassengers = 2;
	Check("loading, full: FootClass's", receive(&rider, RadioCommand::RequestLoading) == RadioCommand::AnswerInvalid
		&& jet.Sends.empty() && !jet.UnloadTimer.State1);

	// QueryCanEnter.
	ready();
	Check("can enter, no room at all: invalid", receive(&cargo, RadioCommand::QueryCanEnter) == RadioCommand::AnswerInvalid);
	s.Type.Passengers = 2;
	Check("can enter, nobody: invalid", receive(nullptr, RadioCommand::QueryCanEnter) == RadioCommand::AnswerInvalid);
	Check("can enter, an enemy: invalid", receive(&stranger, RadioCommand::QueryCanEnter) == RadioCommand::AnswerInvalid);
	Check("can enter, room: positive", receive(&cargo, RadioCommand::QueryCanEnter) == RadioCommand::AnswerPositive);
	jet.Passengers.NumPassengers = 2;
	Check("can enter, full: negative", receive(&cargo, RadioCommand::QueryCanEnter) == RadioCommand::AnswerNegative);

	// RequestMoveTo: Move to a cell, the mission started; FootClass's body
	// gives the destination first.
	ready();
	data = there;
	Check("move to a cell: positive", receive(&cargo, RadioCommand::RequestMoveTo) == RadioCommand::AnswerPositive);
	Check("move to a cell: Move started", jet.CurrentMission == Mission::Move && jet.QueuedMission == Mission::None);
	Check("move to a cell: the destination twice", Gave(jet.Destinations, {there, there}));
	// Enter a building that answers.
	ready();
	data = dockBuilding;
	Check("move to a building: positive", receive(&cargo, RadioCommand::RequestMoveTo) == RadioCommand::AnswerPositive);
	Check("move to a building: asked, Enter started", Sent(jet.Sends, {RadioCommand::QueryCanEnter})
		&& jet.LastSendTarget == dockBuilding && jet.CurrentMission == Mission::Enter);
	ready();
	data = dockBuilding;
	jet.SendAnswer = RadioCommand::AnswerNegative;
	Check("move to a building, refused: negative", receive(&cargo, RadioCommand::RequestMoveTo)
		== RadioCommand::AnswerNegative);
	Check("move to a building, refused: no mission", jet.CurrentMission == Mission::Sleep
		&& jet.QueuedMission == Mission::None && Gave(jet.Destinations, {dockBuilding}));
	ready();
	Check("move to nothing: positive, Move", receive(&cargo, RadioCommand::RequestMoveTo) == RadioCommand::AnswerPositive
		&& jet.CurrentMission == Mission::Move && Gave(jet.Destinations, {nullptr, nullptr}));

	// QueryMoving: stopped or without a destination, positive (the data is
	// the destination, FootClass's doing).
	ready();
	jet.Destination = there;
	Check("moving? stopped: positive", receive(&cargo, RadioCommand::QueryMoving) == RadioCommand::AnswerPositive
		&& data == there);
	jet.Locomotor = &wheels;
	wheels.Moving = true;
	Check("moving? moving: negative", receive(&cargo, RadioCommand::QueryMoving) == RadioCommand::AnswerNegative);
	jet.Destination = nullptr;
	Check("moving? no destination: positive", receive(&cargo, RadioCommand::QueryMoving) == RadioCommand::AnswerPositive);
	s.Type.AirportBound = true;
	jet.Destination = here;
	Check("moving? airport bound over its cell: positive", receive(&cargo, RadioCommand::QueryMoving)
		== RadioCommand::AnswerPositive);
	jet.Destination = there;
	Check("moving? airport bound, another cell: negative", receive(&cargo, RadioCommand::QueryMoving)
		== RadioCommand::AnswerNegative);
	jet.Destination = dockBuilding;
	Check("moving? airport bound, a building: negative", receive(&cargo, RadioCommand::QueryMoving)
		== RadioCommand::AnswerNegative);
	jet.Destination = nullptr;

	// RequestCompleteEnter: 5; full, the timer starts toward 10; a civilian
	// sends the aircraft away.
	ready();
	static InfantryTypeClass civilianType("W17LCIV");
	civilianType.Civilian = true;
	FakeInfantry civilian;
	civilian.Type = &civilianType;
	s.Type.Passengers = 1;
	jet.Passengers.NumPassengers = 1;
	jet.UnloadTimer.State1 = true;
	Check("complete enter: 5", receive(&civilian, RadioCommand::RequestCompleteEnter) == RadioCommand::unknown_5);
	Check("complete enter, full: the timer toward 10", jet.UnloadTimer.State1 && !jet.UnloadTimer.State2
		&& jet.UnloadTimer.Rate2 == 450);
	Check("complete enter, a civilian: away", jet.TargetsSet == 1 && Gave(jet.Destinations, {nullptr})
		&& jet.QueuedMission == Mission::Retreat);
	ready();
	civilian.Technician = true;
	s.Type.Passengers = 1;
	jet.UnloadTimer.State1 = true;
	Check("complete enter, a technician: 5, stays", receive(&civilian, RadioCommand::RequestCompleteEnter)
		== RadioCommand::unknown_5 && jet.TargetsSet == 0 && jet.QueuedMission == Mission::None);
	Check("complete enter, room left: no timer", jet.UnloadTimer.Rate2 == 0);
	ready();
	Check("complete enter, a unit: 5, stays", receive(&cargo, RadioCommand::RequestCompleteEnter)
		== RadioCommand::unknown_5 && jet.TargetsSet == 0);
	civilian.Type = nullptr;

	// NotifyLeave: Move to the spot near a dock, unlinked; then FootClass's
	// answer (invalid here).
	ready();
	jet.CurrentMission = Mission::Guard;
	Check("leave: FootClass's answer", receive(&cargo, RadioCommand::NotifyLeave) == RadioCommand::AnswerInvalid);
	Check("leave: Move to the spot, unlinked", jet.QueuedMission == Mission::Move && Gave(jet.Destinations, {here})
		&& Sent(jet.FirstLinkSends, {RadioCommand::NotifyUnlink}));

	// QueryReadiness and QueryDone.
	ready();
	jet.Ammo = 4;
	Check("readiness, full: positive", receive(&cargo, RadioCommand::QueryReadiness) == RadioCommand::AnswerPositive);
	Check("done, full: positive", receive(&cargo, RadioCommand::QueryDone) == RadioCommand::AnswerPositive);
	jet.Ammo = 3;
	Check("readiness, short: negative", receive(&cargo, RadioCommand::QueryReadiness) == RadioCommand::AnswerNegative);
	Check("done, short: negative", receive(&cargo, RadioCommand::QueryDone) == RadioCommand::AnswerNegative);
	FakeUnit enemyUnit;
	jet.Target = &enemyUnit;
	jet.Ammo = 4;
	Check("readiness, a target: negative", receive(&cargo, RadioCommand::QueryReadiness) == RadioCommand::AnswerNegative);
	Check("done, a target: positive", receive(&cargo, RadioCommand::QueryDone) == RadioCommand::AnswerPositive);

	// RequestReload: with a target and half the ammunition, positive at
	// once; otherwise TechnoClass's (one round more).
	ready();
	s.Type.Ammo = 5; // half: 2
	jet.Ammo = 2;
	jet.Target = &enemyUnit;
	Check("reload, half and a target: positive, no round", receive(&cargo, RadioCommand::RequestReload)
		== RadioCommand::AnswerPositive && jet.Ammo == 2);
	jet.Ammo = 1;
	Check("reload, short of half: a round more", receive(&cargo, RadioCommand::RequestReload)
		== RadioCommand::AnswerPositive && jet.Ammo == 2);
	jet.Target = nullptr;
	jet.Ammo = 4;
	Check("reload, no target: a round more", receive(&cargo, RadioCommand::RequestReload)
		== RadioCommand::AnswerPositive && jet.Ammo == 5);
	Check("reload, full: negative", receive(&cargo, RadioCommand::RequestReload) == RadioCommand::AnswerNegative);

	// Anything else: FootClass's answer (a redraw: positive).
	ready();
	Check("redraw: FootClass's", receive(&cargo, RadioCommand::RequestRedraw) == RadioCommand::AnswerPositive);

	jet.Target = nullptr;
	jet.Airstrike = nullptr;
	dock.Restore();
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft and building types die announcing themselves to the rules
	static World w;
	int const savedMode = SessionClass::Instance.GameMode;
	SessionClass::Instance.GameMode = 0;
	TestSetDestination();
	TestEnterIdleMode();
	TestReceiveCommand();
	SessionClass::Instance.GameMode = savedMode;
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
