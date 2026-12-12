// The trigger actions that work on houses, teams and attached objects.
// VERIFIES 0x6E0440 (TActionClass::PlayerWin)
// VERIFIES 0x6E0460 (TActionClass::PlayerLose)
// VERIFIES 0x6E0480 (TActionClass::EndScenario)
// VERIFIES 0x6E1DC0 (TActionClass::WinnerIs)
// VERIFIES 0x6E1E00 (TActionClass::LoserIs)
// VERIFIES 0x6E0DF0 (TActionClass::MakeTwoHousesAlly)
// VERIFIES 0x6E0E60 (TActionClass::MakeTwoHousesEnemy)
// VERIFIES 0x6E0CA0 (TActionClass::MindControlBuildingsOfHouse)
// VERIFIES 0x6E0D00 (TActionClass::RelinquishMindControlOfBuildingsOfHouse)
// VERIFIES 0x6E3180 (TActionClass::DestroyAllObjectsOf)
// VERIFIES 0x6E0B60 (TActionClass::SwitchAllObjectsToHouse)
// VERIFIES 0x6E1A40 (TActionClass::TeleportAllHouseObjectTo)
// VERIFIES 0x6E1BD0 (TActionClass::Grant1ShotSW)
// VERIFIES 0x6E1C40 (TActionClass::GrantPermanentSW)
// VERIFIES 0x6E1FB0 (TActionClass::SpawnTeam)
// VERIFIES 0x6E1FD0 (TActionClass::SpawnTeamAtWP)
// VERIFIES 0x6E3890 (TActionClass::ChronoInTeam)
// VERIFIES 0x6E4040 (TActionClass::TalkBubble)
// VERIFIES 0x6E09A0 (TActionClass::SendAttachedBuildingsOffline)
// VERIFIES 0x6E0A20 (TActionClass::SendAttachedBuildingsOnline)
// VERIFIES 0x6E4090 (TActionClass::EjectOccupantsOfFirstAttachedBuilding)
// VERIFIES 0x6E2050 (TActionClass::DestroyAttached)
// VERIFIES 0x6E0D60 (TActionClass::PrintMessage)
// VERIFIES 0x6A6300 (SidebarClass::AddCameo)
// VERIFIES 0x6A8710 (StripClass::AddCameo)
// VERIFIES 0x70F120 (TechnoClass::SetTalkBubble)
// (Through Grant1ShotSW / GrantPermanentSW and TalkBubble: the player's
// strip gains the cameo, another house's grant adds none; the bubble's
// statics hold the object and kind, null and 0 clear them.)
// Expected values worked out by hand from the disassembly. The callees
// that are not converted are pending seams: the tests record what each was
// called with (w11x_world.h); the converted ones (HouseClass::Win, Lose,
// ForceEnd, MakeAlly, MakeEnemy, DestroyAll, ChronoWarpForcesTo, the
// buildings' GoOnline / GoOffline, UpdatePowerState, EjectOccupants,
// MapClass::DamageBridgeAt, TechnoClass::SetTalkBubble,
// SidebarClass::AddCameo) are seen by what they do.
#include "w11x_world.h"
#include "w12a_typerules.h"
#include "w14a_teamprobe.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "bitfont/bitfont.h"
#include "color/colorscheme.h"
#include "messagelist/messagelistclass.h"
#include "session/sessionclass.h"
#include "text/stringtable.h"
#include "ui/textlabelclass.h"
#include "super/superclass.h"
#include "super/superweapontypeclass.h"
#include "team/teamclass.h"
#include "team/teamtypeclass.h"
#include "types/warheadtypeclass.h"
#include "locomotion/teleportlocomotionclass.h"
#include "platform/com.h"
#include "radar/radareventclass.h"
#include "runtime/fixes.h"
#include "w15a_ownedfont.h"

using namespace W11x;
using W10a::LentArray;
using W10a::World;

namespace {

// The teleport locomotor's class id and a creator for the class registry
// (FootClass::ChronoWarpTo makes one).
ClassID const TeleportID{0x4A582747u, 0x9839, 0x11D1, {0xB7, 0x09, 0x00, 0xA0, 0x24, 0xDD, 0xAF, 0xD1}};

long MakeTeleport(ClassID const & interfaceId, void ** out)
{
	TeleportLocomotionClass * const made = new TeleportLocomotionClass;
	long const result = made->QueryInterface(interfaceId, out);
	if (static_cast<int>(result) < 0) {
		delete made;
	}
	return result;
}

World * worldPointer = nullptr;
Houses * housesPointer = nullptr;
#define world (*worldPointer)
#define houses (*housesPointer)

using Handler = bool (TActionClass::*)(HouseClass *, ObjectClass *, TriggerClass *, CellStruct const &);

// A handler that names a house by Value answers false, and calls nothing,
// without a trigger, for -1 and for a country nobody plays.
void CheckRefusals(char const * what, Handler handler)
{
	static TActionClass action;
	calls.clear();
	action.Value = 7;
	bool ok = !(action.*handler)(&houses.HouseA, nullptr, nullptr, NoCell);
	action.Value = -1;
	ok = ok && !(action.*handler)(&houses.HouseA, nullptr, &houses.Trigger, NoCell);
	action.Value = 44;
	ok = ok && !(action.*handler)(&houses.HouseA, nullptr, &houses.Trigger, NoCell);
	Check(what, ok && calls.empty());
}

void TestWinLose()
{
	static TActionClass action;
	// HouseClass::Win / Lose / ForceEnd are converted. The player here is
	// a computer's house in the campaign, so only the house's own state
	// shows: the won / lost flag and the grace period (BorrowedTime),
	// SavourDelay minutes: 0.5 x 900 = 450 frames from frame 100.
	HouseClass * const player = &houses.HouseA;
	int const savedMode = SessionClass::Instance.GameMode;
	SessionClass::Instance.GameMode = 0;
	world.Rules.SavourDelay = 0.5;
	Unsorted::CurrentFrame = 100;
	auto fresh = [&]() {
		player->IsHumanPlayer = false;
		player->IsInPlayerControl = false;
		player->IsWinner = false;
		player->IsLoser = false;
		player->IsGameOver = false;
		player->BorrowedTime = CDTimerClass{};
	};
	auto atOnce = [&]() { return player->BorrowedTime.StartTime == -1 && player->BorrowedTime.TimeLeft == 0; };
	auto withGrace = [&]() { return player->BorrowedTime.StartTime == 100 && player->BorrowedTime.TimeLeft == 450; };

	fresh();
	Check("PlayerWin answers true", action.PlayerWin(nullptr, nullptr, nullptr, NoCell));
	Check("PlayerWin: the player wins at once (no grace period)", player->IsWinner && !player->IsLoser && atOnce());
	fresh();
	Check("PlayerLose answers true", action.PlayerLose(nullptr, nullptr, nullptr, NoCell));
	Check("PlayerLose: the player loses at once", player->IsLoser && !player->IsWinner && atOnce());

	// EndScenario: a house that neither won nor lost wins with the grace
	// period; one that lost only has its timer stamped with the frame.
	fresh();
	Check("EndScenario answers true", action.EndScenario(nullptr, nullptr, nullptr, NoCell));
	Check("EndScenario: an undecided player wins with the grace period", player->IsWinner && !player->IsLoser && withGrace());
	fresh();
	player->IsLoser = true;
	action.EndScenario(nullptr, nullptr, nullptr, NoCell);
	Check("EndScenario: a loser stays one, its timer is stamped", player->IsLoser && !player->IsWinner
		&& player->BorrowedTime.StartTime == 100 && player->BorrowedTime.TimeLeft == 0);

	// Value is a country; the player's is 5.
	fresh();
	action.Value = 5;
	Check("WinnerIs answers true", action.WinnerIs(nullptr, nullptr, nullptr, NoCell));
	Check("WinnerIs the player's country: a win with the grace period", player->IsWinner && !player->IsLoser && withGrace());
	fresh();
	action.Value = 7;
	action.WinnerIs(nullptr, nullptr, nullptr, NoCell);
	Check("WinnerIs another country: a loss with the grace period", player->IsLoser && !player->IsWinner && withGrace());
	fresh();
	action.Value = 5;
	Check("LoserIs answers true", action.LoserIs(nullptr, nullptr, nullptr, NoCell));
	Check("LoserIs the player's country: a loss with the grace period", player->IsLoser && !player->IsWinner && withGrace());
	fresh();
	action.Value = 7;
	action.LoserIs(nullptr, nullptr, nullptr, NoCell);
	Check("LoserIs another country: a win with the grace period", player->IsWinner && !player->IsLoser && withGrace());
	// Only the player's house is touched.
	Check("the other houses are left alone", !houses.HouseB.IsWinner && !houses.HouseB.IsLoser && !houses.Owner.IsWinner
		&& !houses.Owner.IsLoser && houses.HouseB.BorrowedTime.StartTime == -1);
	fresh();
	SessionClass::Instance.GameMode = savedMode;
}

void TestTwoHouses()
{
	static TActionClass action;
	HouseClass * const a = &houses.HouseA;
	HouseClass * const b = &houses.HouseB;

	CheckRefusals("MakeTwoHousesAlly refuses without a house", &TActionClass::MakeTwoHousesAlly);
	CheckRefusals("MakeTwoHousesEnemy refuses without a house", &TActionClass::MakeTwoHousesEnemy);
	CheckRefusals("MindControlBuildingsOfHouse refuses without a house", &TActionClass::MindControlBuildingsOfHouse);
	CheckRefusals("RelinquishMindControl refuses without a house", &TActionClass::RelinquishMindControlOfBuildingsOfHouse);
	CheckRefusals("DestroyAllObjectsOf refuses without a house", &TActionClass::DestroyAllObjectsOf);
	CheckRefusals("SwitchAllObjectsToHouse refuses without a house", &TActionClass::SwitchAllObjectsToHouse);

	// HouseClass::MakeAlly and MakeEnemy are converted: each house's
	// Allies bit for the other (bit = the other's ArrayIndex) shows both
	// directions were done; the owner's bit stays as it was.
	action.Value = 7; // country 7 is HouseB
	a->Allies = 0;
	b->Allies = 0;
	calls.clear();
	Check("MakeTwoHousesAlly answers true", action.MakeTwoHousesAlly(a, nullptr, &houses.Trigger, NoCell));
	Check("MakeTwoHousesAlly: each allied with the other", a->Allies == 2u && b->Allies == 1u);
	calls.clear();
	Check("MakeTwoHousesEnemy answers true", action.MakeTwoHousesEnemy(a, nullptr, &houses.Trigger, NoCell));
	Check("MakeTwoHousesEnemy: neither allied with the other any more", a->Allies == 0u && b->Allies == 0u);

	// 0x2325 names the trigger's own house. HouseClass::DestroyAll is
	// converted: every techno that house owns takes its own health from
	// the C4 warhead; another house's is spared.
	{
		static WarheadTypeClass c4;
		world.Rules.C4Warhead = &c4;
		FakeTechno ours, theirs;
		ours.Owner = &houses.Owner;
		ours.Health = 60;
		theirs.Owner = a;
		theirs.Health = 70;
		TechnoClass * items[2] = {&ours, &theirs};
		LentArray<TechnoClass *> lent(TechnoClass::Array, items, 2);
		calls.clear();
		action.Value = 0x2325;
		Check("DestroyAllObjectsOf answers true", action.DestroyAllObjectsOf(a, nullptr, &houses.Trigger, NoCell));
		Check("DestroyAllObjectsOf: the named house's techno, once, its own health from C4", ours.DamagesReceived == 1
			&& ours.LastDamage == 60 && ours.LastDamageWarhead == &c4 && ours.LastDamageIgnoredDefenses);
		Check("DestroyAllObjectsOf: not the acting house's", theirs.DamagesReceived == 0);
		world.Rules.C4Warhead = nullptr;
	}

	// Mind control: the acting house takes the named house's buildings
	// (HouseClass::TakeControlOfBuildings, converted) and gives them back.
	action.Value = 7;
	{
		FakeBuilding building;
		BuildingClass * theirs[1] = {&building};
		LentArray<BuildingClass *> lentB(b->Buildings, theirs, 1);
		Check("MindControlBuildingsOfHouse answers true", action.MindControlBuildingsOfHouse(a, nullptr, &houses.Trigger, NoCell));
		Check("MindControl: the building is handed to the acting house", building.OwningHousesSet == 1
			&& building.LastOwningHouseSet == a && building.MindControlledByHouse == a
			&& building.OriginallyOwnedByHouse == b);
		BuildingClass * mine[1] = {&building};
		LentArray<BuildingClass *> lentA(a->Buildings, mine, 1);
		Check("RelinquishMindControl answers true",
			action.RelinquishMindControlOfBuildingsOfHouse(a, nullptr, &houses.Trigger, NoCell));
		Check("Relinquish: the building goes back", building.OwningHousesSet == 2 && building.LastOwningHouseSet == b
			&& building.MindControlledByHouse == nullptr && building.OriginallyOwnedByHouse == nullptr);
	}
}

void TestSwitchAll()
{
	static TActionClass action;
	HouseClass * const a = &houses.HouseA;
	HouseClass * const b = &houses.HouseB;
	static BuildingTypeClass plain, powered, special;
	powered.Powered = true;
	special.PoweredSpecial = true;
	// BuildingClass::UpdatePowerState is converted: a cloak generator
	// without power (HasPower clear) drops its cloaking data (-1) when its
	// radius is not 0; that marks the buildings it ran on.
	for (BuildingTypeClass * type : {&plain, &powered, &special}) {
		type->CloakGenerator = true;
	}

	action.Value = 7;
	calls.clear();
	Check("SwitchAll: false when the house has nothing", !action.SwitchAllObjectsToHouse(a, nullptr, &houses.Trigger, NoCell));
	{
		FakeTechno unit, foreign;
		FakeBuilding hut, plant, lab, typeless;
		unit.Owner = a;
		foreign.Owner = b;
		hut.Owner = plant.Owner = lab.Owner = typeless.Owner = a;
		hut.Type = &plain;
		plant.Type = &powered;
		lab.Type = &special;
		typeless.Type = nullptr;
		for (FakeBuilding * one : {&hut, &plant, &lab, &typeless}) {
			one->CloakRadius = 2;
			one->HasCloakingData = 0;
			one->HasPower = false;
		}
		Check("SwitchAll answers true", action.SwitchAllObjectsToHouse(a, nullptr, &houses.Trigger, NoCell));
		Check("SwitchAll: every techno of the house, unannounced", unit.OwningHousesSet == 1 && unit.LastOwningHouseSet == b
			&& !unit.LastOwningHouseAnnounce && hut.OwningHousesSet == 1 && typeless.OwningHousesSet == 1
			&& plant.OwningHousesSet == 1 && lab.OwningHousesSet == 1 && plant.LastOwningHouseSet == b);
		Check("SwitchAll: not another house's", foreign.OwningHousesSet == 0);
		// Only the buildings that need power get 0x4549B0.
		Check("SwitchAll: 0x4549B0 for the Powered and the PoweredSpecial building only", plant.HasCloakingData == -1
			&& lab.HasCloakingData == -1 && hut.HasCloakingData == 0 && typeless.HasCloakingData == 0);
	}
}

void TestTeleportAndTeams()
{
	static TActionClass action;
	world.Scenario.Waypoints[3] = CellStruct{6, 7};

	// HouseClass::ChronoWarpForcesTo is converted: the acting house's
	// vehicle is warped (FootClass::ChronoWarpTo 0x4DF7F0, converted and
	// verified in w12a_warp_test: a teleport locomotor made through the
	// class registry takes over, the vehicle is immobilized with the
	// middle of the waypoint's cell as its chrono destination); another
	// house's stays.
	{
		Platform_ClearComClasses();
		Platform_RegisterComClass(TeleportID, MakeTeleport);
		FakeFoot mine(AbstractType::Unit);
		FakeFoot other(AbstractType::Unit);
		mine.Owner = &houses.HouseB;
		other.Owner = &houses.HouseA;
		// Each with a locomotor of its own (one reference, the object's).
		for (FakeFoot * foot : {&mine, &other}) {
			FakeLocomotion * const locomotor = new FakeLocomotion;
			locomotor->RefCount = 1;
			foot->Locomotor = locomotor;
		}
		ILocomotion * const otherLocomotor = other.Locomotor;
		FootClass * feet[2] = {&mine, &other};
		LentArray<FootClass *> lent(FootClass::Array, feet, 2);
		calls.clear();
		action.Waypoint = 3;
		Check("TeleportAllHouseObjectTo answers true", action.TeleportAllHouseObjectTo(&houses.HouseB, nullptr, nullptr, NoCell));
		Check("Teleport: the acting house's vehicle to the waypoint's cell", mine.IsImmobilized
			&& mine.ChronoDestCoords.X == 6 * 256 + 128 && mine.ChronoDestCoords.Y == 7 * 256 + 128
			&& mine.Locomotor != nullptr && LocomotionClass::Of(mine.Locomotor)->LinkedTo == &mine);
		Check("Teleport: another house's vehicle stays", !other.IsImmobilized && other.Locomotor == otherLocomotor);
		Platform_ClearComClasses();
	}

	// The reinforcements (0x65D8E0, converted in wave 14a) seen through a
	// probe team type (w14a_teamprobe.h): asked for its vehicle, the
	// answer true when one is made.
	static TeamTypeClass teamType;
	static W14a::TeamProbe probe;
	probe.Wire(teamType);
	bool vehicleMade = true;
	probe.Type->Answer = [&vehicleMade](W14a::ProbeType *) { return vehicleMade; };
	action.TeamType = nullptr;
	action.Waypoint = 3;
	calls.clear();
	Check("SpawnTeam / SpawnTeamAtWP / ChronoInTeam: false without a team type",
		!action.SpawnTeam(nullptr, nullptr, nullptr, NoCell) && !action.SpawnTeamAtWP(nullptr, nullptr, nullptr, NoCell)
		&& !action.ChronoInTeam(nullptr, nullptr, nullptr, NoCell) && calls.empty() && probe.Type->Asked == 0);
	action.TeamType = &teamType;
	action.Waypoint = -1;
	Check("SpawnTeamAtWP / ChronoInTeam: false without a waypoint", !action.SpawnTeamAtWP(nullptr, nullptr, nullptr, NoCell)
		&& !action.ChronoInTeam(nullptr, nullptr, nullptr, NoCell) && calls.empty() && probe.Type->Asked == 0);
	teamType.Owner = &houses.HouseB;
	vehicleMade = true;
	Check("SpawnTeam: the reinforcements' answer (true)", action.SpawnTeam(nullptr, nullptr, nullptr, NoCell));
	Check("SpawnTeam: the team type's vehicle asked for, for its house", probe.Type->Asked == 1
		&& probe.Type->LastOwner == &houses.HouseB && calls.empty());
	// Without a vehicle made the executable faults in Send and ChronoIn
	// (ReinforceSendNoGroup, ReinforceChronoNoGroup), as with none put down
	// (ChronoInNoneArrived): those answers only with the fixes.
	if constexpr (Fixes::Enabled) {
		vehicleMade = false;
		Check("SpawnTeam: the reinforcements' answer (false)", !action.SpawnTeam(nullptr, nullptr, nullptr, NoCell)
			&& probe.Type->Asked == 2);
		action.Waypoint = 3;
		Check("SpawnTeamAtWP: the reinforcements' answer (false)", !action.SpawnTeamAtWP(nullptr, nullptr, nullptr, NoCell)
			&& probe.Type->Asked == 3 && calls.empty());
	}
	action.Waypoint = 3;
	W14a::DeleteTeams(teamType);
	// ChronoInTeam: the chronoshifted reinforcements (0x65EC30, converted
	// in wave 14a and verified in w14a_reinforce_test). Without a vehicle
	// made, false; with one that cannot be put down (deleted), true, and
	// the arrival at waypoint 3, (6, 7), is noted for the player's own
	// house (HouseA).
	teamType.Owner = &houses.HouseA;
	if constexpr (Fixes::Enabled) {
		vehicleMade = false;
		Check("ChronoInTeam: the reinforcements' answer (false)", !action.ChronoInTeam(nullptr, nullptr, nullptr, NoCell)
			&& probe.Type->Asked == 4 && probe.Type->LastOwner == &houses.HouseA && calls.empty());
		vehicleMade = true;
		probe.Type->PutDown = false;
		int const events = RadarEventClass::LastEventIndex;
		Check("ChronoInTeam: the reinforcements' answer (true)", action.ChronoInTeam(nullptr, nullptr, nullptr, NoCell)
			&& probe.Type->Asked == 5 && calls.empty());
		Check("ChronoInTeam: the waypoint's cell noted", RadarEventClass::LastEventIndex == (events + 1) % 8
			&& RadarEventClass::LastEventCells[RadarEventClass::LastEventIndex].X == 6
			&& RadarEventClass::LastEventCells[RadarEventClass::LastEventIndex].Y == 7);
	}
	vehicleMade = true;
	probe.Type->PutDown = true;
	teamType.Owner = nullptr;
	W14a::DeleteTeams(teamType);
	calls.clear();

	// TalkBubble: without a team type (null, 0); with one, over the first
	// member of its first team; nothing when the type has no team.
	// TechnoClass::SetTalkBubble is converted: its statics say what it
	// was given (the object and kind; null and 0 clear them).
	static FakeTechno earlier;
	TechnoClass::TalkBubbleKind = 9;
	TechnoClass::TalkBubbleObject = &earlier;
	calls.clear();
	action.TeamType = nullptr;
	action.Value = 2;
	Check("TalkBubble answers true without a team type", action.TalkBubble(nullptr, nullptr, nullptr, NoCell));
	Check("TalkBubble: null and 0 without a team type", TechnoClass::TalkBubbleKind == 0
		&& TechnoClass::TalkBubbleObject == nullptr);
	TechnoClass::TalkBubbleKind = 9;
	TechnoClass::TalkBubbleObject = &earlier;
	calls.clear();
	action.TeamType = &teamType;
	Check("TalkBubble answers true without a team", action.TalkBubble(nullptr, nullptr, nullptr, NoCell)
		&& TechnoClass::TalkBubbleKind == 9 && TechnoClass::TalkBubbleObject == &earlier);
	{
		static TeamClass team;
		FakeFoot member;
		member.Location = CoordStruct{5 * 256 + 128, 5 * 256 + 128, 0};
		team.Type = &teamType;
		team.FirstUnit = &member;
		TeamClass * teams[1] = {&team};
		LentArray<TeamClass *> lent(TeamClass::Array, teams, 1);
		Check("TalkBubble answers true", action.TalkBubble(nullptr, nullptr, nullptr, NoCell));
		Check("TalkBubble: the first member, bubble Value", TechnoClass::TalkBubbleKind == 2
			&& TechnoClass::TalkBubbleObject == static_cast<TechnoClass *>(&member));
		TechnoClass::SetTalkBubble(nullptr, 0);
		team.FirstUnit = nullptr;
		team.Type = nullptr;
	}
	action.TeamType = nullptr;
}

void TestSupers()
{
	static TActionClass action;
	HouseClass * const a = &houses.HouseA; // the player
	HouseClass * const b = &houses.HouseB;
	static SuperWeaponTypeClass type;
	type.RechargeTime = 300;
	type.UIName = u"Bolt"; // the cameo sort compares the names of equal recharge times
	static SuperClass first, second, bFirst, bSecond;
	SuperClass * mine[2] = {&first, &second};
	SuperClass * theirs[2] = {&bFirst, &bSecond};
	for (SuperClass * each : {&first, &second}) {
		each->Type = &type;
		each->Owner = a;
		each->IsPresent = false;
		each->CanHold = true;
		each->IsOneTime = false;
	}
	for (SuperClass * each : {&bFirst, &bSecond}) {
		each->Type = &type;
		each->Owner = b;
		each->IsPresent = false;
		each->CanHold = true;
		each->IsOneTime = false;
	}
	LentArray<SuperClass *> lentA(a->Supers, mine, 2);
	LentArray<SuperClass *> lentB(b->Supers, theirs, 2);
	// SidebarClass::AddCameo is converted: the cameo (kind 0x1F, the
	// superweapon's number) shows up on the tab of that kind; the map's
	// Activate it calls (TabClass's 0x6D04F0 and SidebarClass's 0x6A7D70,
	// converted in waves 13b and 14b) finds the fixture's sidebar shown and
	// lists nothing.
	SidebarClass & sidebar = TabClass::Instance;
	int const tab = SidebarClass::GetObjectTabIdx(AbstractType::Special, 1, 0);
	// The strip sorts superweapon cameos by their types (BuildType::
	// SortsBefore): both numbers are of the one type.
	SuperWeaponTypeClass * superTypes[2] = {&type, &type};
	SuperWeaponTypeClass ** const savedSuperTypes = SuperWeaponTypeClass::ArrayItems;
	int const savedSuperCount = SuperWeaponTypeClass::ArrayCount;
	SuperWeaponTypeClass::ArrayItems = superTypes;
	SuperWeaponTypeClass::ArrayCount = 2;
	StripClass & strip = sidebar.Tabs[tab];
	int const cameos = strip.CameoCount;
	GadgetClass * const buttons = DisplayClass::Buttons;
	auto unchanged = [buttons]() { return TabClass::Instance.IsSidebarActive && DisplayClass::Buttons == buttons; };
	auto hasCameo = [&strip](int index) {
		for (int i = 0; i < strip.CameoCount; ++i) {
			if (strip.Cameos[i].ItemType == AbstractType::Special && strip.Cameos[i].ItemIndex == index) {
				return true;
			}
		}
		return false;
	};

	// The player's superweapon number Value: granted one-time, its cameo
	// added (kind 0x1F).
	calls.clear();
	action.Value = 1;
	Check("Grant1ShotSW answers true", action.Grant1ShotSW(a, nullptr, nullptr, NoCell));
	Check("Grant1ShotSW: superweapon Value, one-time", second.IsPresent && second.IsOneTime && !first.IsPresent);
	Check("Grant1ShotSW leaves CanHold alone", second.CanHold);
	Check("Grant1ShotSW: the player's sidebar gets the cameo", strip.CameoCount == cameos + 1 && hasCameo(1)
		&& unchanged());

	// Another house's: granted, but no cameo.
	calls.clear();
	Check("Grant1ShotSW answers true for another house", action.Grant1ShotSW(b, nullptr, nullptr, NoCell));
	Check("Grant1ShotSW: no cameo for another house", bSecond.IsPresent && bSecond.IsOneTime
		&& strip.CameoCount == cameos + 1 && unchanged());

	calls.clear();
	action.Value = 0;
	Check("GrantPermanentSW answers true", action.GrantPermanentSW(a, nullptr, nullptr, NoCell));
	Check("GrantPermanentSW: granted for good and not holdable", first.IsPresent && !first.IsOneTime && !first.CanHold);
	Check("GrantPermanentSW: the player's sidebar gets the cameo", strip.CameoCount == cameos + 2 && hasCameo(0)
		&& unchanged());
	calls.clear();
	Check("GrantPermanentSW answers true for another house", action.GrantPermanentSW(b, nullptr, nullptr, NoCell));
	Check("GrantPermanentSW: no cameo for another house", bFirst.IsPresent && !bFirst.CanHold
		&& strip.CameoCount == cameos + 2);
	strip.CameoCount = cameos;
	SuperWeaponTypeClass::ArrayItems = savedSuperTypes;
	SuperWeaponTypeClass::ArrayCount = savedSuperCount;
	SuperClass::ShowTimers.Count = 0;
}

void TestAttachedBuildings()
{
	static TActionClass action;
	// BuildingClass::GoOffline / GoOnline are converted: a building that
	// needs power (Powered) loses it, one without power gets it.
	static BuildingTypeClass type;
	type.Powered = true;
	FakeBuilding on, off, otherTag, noTag, dead, offMap, limbo;
	FakeBuilding * const all7[7] = {&on, &off, &otherTag, &noTag, &dead, &offMap, &limbo};
	auto reset = [&]() {
		for (FakeBuilding * one : all7) {
			one->IsAlive = true;
			one->IsOnMap = true;
			one->InLimbo = false;
			one->AttachedTag = &houses.Tag;
			one->HasPower = true;
			one->Type = &type;
			one->Owner = &houses.HouseB;
		}
		off.HasPower = false;
		otherTag.AttachedTag = &houses.OtherTag;
		noTag.AttachedTag = nullptr;
		dead.IsAlive = false;
		offMap.IsOnMap = false;
		limbo.InLimbo = true;
	};
	// Which of the seven have power, as bits in array order.
	auto power = [&]() {
		int bits = 0;
		for (int i = 0; i < 7; ++i) {
			bits |= all7[i]->HasPower ? 1 << i : 0;
		}
		return bits;
	};
	BuildingClass * all[7] = {&noTag, &on, &off, &otherTag, &dead, &offMap, &limbo};
	LentArray<BuildingClass *> lent(BuildingClass::Array, all, 7);

	reset();
	int const before = power(); // everything but `off` (bit 1)
	Check("the buildings start with power, but for one", before == 0x7D);
	calls.clear();
	Check("Offline answers true", action.SendAttachedBuildingsOffline(nullptr, nullptr, &houses.Trigger, NoCell));
	Check("Offline: only the attached, placed building that has power loses it", power() == (before & ~1));
	reset();
	Check("Online answers true", action.SendAttachedBuildingsOnline(nullptr, nullptr, &houses.Trigger, NoCell));
	Check("Online: only the attached, placed building without power gets it", power() == (before | 2));
	reset();
	Check("Offline / Online: false for a trigger nothing is attached to",
		!action.SendAttachedBuildingsOffline(nullptr, nullptr, nullptr, NoCell)
		&& !action.SendAttachedBuildingsOnline(nullptr, nullptr, nullptr, NoCell) && power() == before);
	// The other tag's trigger: its building has power.
	Check("Online: false when the attached building has power",
		!action.SendAttachedBuildingsOnline(nullptr, nullptr, &houses.OtherTrigger, NoCell) && power() == before);
	Check("Offline: true for the other tag's building",
		action.SendAttachedBuildingsOffline(nullptr, nullptr, &houses.OtherTrigger, NoCell) && power() == (before & ~4));
	reset();

	// Eject: the first attached, placed building in array order, whatever
	// its power.
	// BuildingClass::EjectOccupants is converted: with nobody inside it
	// only resets the firing occupant's index, which marks the building it
	// ran on.
	for (FakeBuilding * one : all7) {
		one->FiringOccupantIndex = 3;
	}
	auto ejected = [&]() {
		int bits = 0;
		for (int i = 0; i < 7; ++i) {
			bits |= all7[i]->FiringOccupantIndex == 0 ? 1 << i : 0;
		}
		return bits;
	};
	calls.clear();
	Check("Eject answers true", action.EjectOccupantsOfFirstAttachedBuilding(nullptr, nullptr, &houses.Trigger, NoCell));
	Check("Eject: the first attached building only (`on`)", ejected() == 1);
	for (FakeBuilding * one : all7) {
		one->FiringOccupantIndex = 3;
	}
	Check("Eject: false without an attached building",
		!action.EjectOccupantsOfFirstAttachedBuilding(nullptr, nullptr, nullptr, NoCell) && ejected() == 0);
	for (FakeBuilding * one : all7) {
		one->AttachedTag = nullptr;
		one->Owner = nullptr;
		Retire(*one); // the destructor is real (tests/fakes.h)
	}
}

// A techno that dies of the damage it is dealt.
struct Mortal : FakeTechno
{
	DamageState ReceiveDamage(int * damage, int distance, WarheadTypeClass * warhead, ObjectClass * attacker,
		bool ignoreDefenses, bool preventPassengerEscape, HouseClass * attackingHouse) override
	{
		FakeTechno::ReceiveDamage(damage, distance, warhead, attacker, ignoreDefenses, preventPassengerEscape, attackingHouse);
		Health -= *damage;
		return DamageState::NowDead;
	}
};

void TestDestroyAttached()
{
	static TActionClass action;
	static WarheadTypeClass c4;
	world.Rules.C4Warhead = &c4;
	CellStruct const undefined{InitialValues::g_b0e680, InitialValues::g_b0e682};

	calls.clear();
	Drawing::DirtyAreas.Count = 0;
	Check("DestroyAttached: false with nothing attached",
		!action.DestroyAttached(nullptr, nullptr, &houses.Trigger, undefined) && calls.empty());
	{
		Mortal first, second, otherTag, noTag, dead, offMap, limbo, healthless;
		for (Mortal * one : {&first, &second, &otherTag, &noTag, &dead, &offMap, &limbo, &healthless}) {
			one->Health = 40;
			one->IsAlive = true;
			one->IsOnMap = true;
			one->InLimbo = false;
			one->AttachedTag = &houses.Tag;
		}
		second.Health = 75;
		otherTag.AttachedTag = &houses.OtherTag;
		noTag.AttachedTag = nullptr;
		dead.IsAlive = false;
		offMap.IsOnMap = false;
		limbo.InLimbo = true;
		healthless.Health = 0;
		Check("DestroyAttached answers true", action.DestroyAttached(nullptr, nullptr, &houses.Trigger, undefined));
		Check("DestroyAttached: each attached techno takes its own health once", first.DamagesReceived == 1
			&& first.LastDamage == 40 && second.DamagesReceived == 1 && second.LastDamage == 75);
		Check("DestroyAttached: from the C4 warhead, defenses ignored, by nobody", first.LastDamageWarhead == &c4
			&& first.LastDamageDistance == 0 && first.LastDamageAttacker == nullptr && first.LastDamageIgnoredDefenses
			&& !first.LastDamagePreventedEscape && first.LastDamageHouse == nullptr);
		Check("DestroyAttached: nobody else", otherTag.DamagesReceived == 0 && noTag.DamagesReceived == 0
			&& dead.DamagesReceived == 0 && offMap.DamagesReceived == 0 && limbo.DamagesReceived == 0
			&& healthless.DamagesReceived == 0);
		Check("DestroyAttached: the undefined cell asks for no redraw", Drawing::DirtyAreas.Count == 0);
		for (Mortal * one : {&first, &second, &otherTag, &noTag, &dead, &offMap, &limbo, &healthless}) {
			one->AttachedTag = nullptr;
		}
	}

	// A trigger cell: the bridge there is hit (MapClass::DamageBridgeAt,
	// converted; this plain cell has none, so nothing changes) and the
	// 256 x 256 pixels around the cell's middle at bridge height are
	// redrawn. (Not pinned: that the hits stop at the first one that
	// changes the bridge, after four at most.)
	CellStruct const cell{5, 5};
	RectangleStruct const expected = RedrawAround(cell);
	Check("the redraw around cell (5, 5) is on view", expected.Width > 0);
	Check("DestroyAttached: false with a cell but nothing attached",
		!action.DestroyAttached(nullptr, nullptr, &houses.Trigger, cell));
	Check("DestroyAttached: the trigger's cell is redrawn at bridge height", Drawing::DirtyAreas.Count == 1
		&& Same(World::Dirty(0), expected));
	Check("DestroyAttached: the caller's cell is left as it was", cell.X == 5 && cell.Y == 5);
	Drawing::DirtyAreas.Count = 0;
	CellStruct const other{7, 6};
	action.DestroyAttached(nullptr, nullptr, &houses.Trigger, other);
	Check("DestroyAttached: another cell, another place", Drawing::DirtyAreas.Count == 1
		&& Same(World::Dirty(0), RedrawAround(other)) && !Same(RedrawAround(other), expected));
	Drawing::DirtyAreas.Count = 0;
}

void TestPrintMessage()
{
	static TActionClass action;
	// A font whose every character is a glyph one pixel wide, and the
	// game's message list with room for three lines.
	static std::vector<unsigned short> symbols(0x10000, 1);
	static unsigned char bitmaps[4] = {1, 1, 1, 1};
	static BitFont::InternalData data{};
	data.SymbolDataSize = 1;
	data.SymbolTable = symbols.data();
	data.Bitmaps = bitmaps;
	static BitFont font;
	// Data of its own: the destructor frees it.
	W15aFont::Own(font, data, sizeof bitmaps);
	font.DefaultGlyph = nullptr;
	font.LineHeight = 10;
	font.TabWidth = 8;
	font.CharSpacing = 1;
	BitFont * const savedFont = BitFont::Instance;
	BitFont::Instance = &font;
	int const savedMode = SessionClass::Instance.GameMode;
	SessionClass::Instance.GameMode = 0;
	MessageListClass & list = MessageListClass::Instance;
	list.Init(10, 20, 3, 100, 0, 5, 5, 0, 0, 0, 2000);

	// No text: nothing is added.
	action.Text[0] = '\0';
	Check("PrintMessage answers true without a text", action.PrintMessage(nullptr, nullptr, nullptr, NoCell));
	Check("PrintMessage: no text, no line", list.MessageList == nullptr);

	// A text: its string-table value (here whatever the table answers for
	// the label) becomes a line of id 0 without a name, style 0x4046 (the
	// list adds 0x8000), in the colour scheme of the player's side: side 0
	// is player colour 2.
	std::strcpy(action.Text, "TXT_SOMETHING");
	WideChar const * const expected = StringTable::LoadString("TXT_SOMETHING", nullptr, "", 0);
	Check("PrintMessage answers true with a text", action.PrintMessage(nullptr, nullptr, nullptr, NoCell));
	TextLabelClass * const line = list.MessageList;
	Check("PrintMessage: one line", line != nullptr && line->GetNext() == nullptr);
	if (line != nullptr) {
		bool same = true;
		for (int i = 0; i < 20 && same; ++i) {
			same = line->Text[i] == expected[i];
			if (expected[i] == 0) {
				break;
			}
		}
		Check("PrintMessage: the label's string-table value", same);
		Check("PrintMessage: style 0x4046, id 0", line->Style == 0xC046u && line->UserData2 == nullptr);
		CheckIs("PrintMessage: the scheme of player colour 2", line->ColorSchemeIndex, PlayerColorToColorScheme(2));
	}
	list.Init(10, 20, 3, 100, 0, 5, 5, 0, 0, 0, 2000);
	action.Text[0] = '\0';
	BitFont::Instance = savedFont;
	SessionClass::Instance.GameMode = savedMode;
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	static World theWorld;
	worldPointer = &theWorld;
	static Houses theHouses;
	housesPointer = &theHouses;
	Seams seams;

	TestWinLose();
	TestTwoHouses();
	TestSwitchAll();
	TestTeleportAndTeams();
	TestSupers();
	TestAttachedBuildings();
	TestDestroyAttached();
	TestPrintMessage();

	if (W10a::failures != 0) {
		std::printf("%d failure(s)\n", W10a::failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
