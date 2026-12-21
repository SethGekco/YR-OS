// Library Delta 4 (Phobos 0.4): some of 0.4's fixes of the game's own
// behaviour and the campaign's MCV redeploying (docs/LIBRARIES.md
// "Delta 4"); delta4.h. Each holds from Delta_Series() 4 on.
//
// - [Basic] MCVRedeploys= (the map) and trigger action 510
//   (510,0,0,<yes/no>,0,0,0,A): in a campaign mission a construction
//   yard may pack up when yes (gamemd: never in a campaign). The action
//   sets [MultiplayerDialogSettings]'s MCVRedeploys outside a campaign.
//   Neither is kept in a saved game (the library has no save block yet).
// - [BuildingType] UndeploysInto.Sellable= (no): a building that is no
//   construction yard is sold (refund, crew) when told to sell with no
//   place given; told where to go (an undeploy order) it still packs up
//   (modelled: the page names no other way to tell the two apart).
// - EVA_StructureSold for a building with UndeploysInto that is sold
//   rather than packed up (gamemd says nothing).
// - No rally point line for a factory packing up.
// - A soldier in water plays WetAttack for SecondaryFire and
//   SecondaryProne too (gamemd: only for FireUp and FireProne).
// - Sensors do not show an ally's building on the radar (gamemd shows
//   a sensed building under fog or shroud whoever owns it).
// - A foot changing hands (mind control, abduction, capture) keeps none
//   of the old owner's orders: its attack-move, waypoint queue and
//   overriding mission go, and Attack, Move, QMove, Enter (grinding,
//   garrisoning, boarding), Capture, Sabotage or AttackMove gives way to
//   Guard at once (gamemd queues Guard, which waits while the foot is
//   not ready for a new mission; modelled on the page's list).
// - Objects outside the map's diamond (CoordinatesLegal) count for
//   neither the starting view nor the AI's base centre.
// - A slave erased by a temporal weapon leaves its master's slave
//   manager (LostSlave) as a slave killed does; gamemd leaves the node
//   pointing at the deleted soldier.
// - A unit or building whose weapon (the one its target draws, else the
//   primary) has DecloakToFire=no may cloak while it targets and reloads
//   (gamemd: no cloaking with a target in reach or the rearm timer on).
// - A parasite that missed and whose last cell is taken comes out on a
//   free cell nearby (its SpeedType and MovementZone; gamemd deletes it).
// - [Basic] RepairBaseNodes= (rules, no) and the map's [<house>]
//   RepairBaseNodes= (three booleans: easy, normal, hard; over the
//   rules'): in a campaign a computer player's building placed after the
//   map (a base node, trigger action 125, a superweapon's delivery) is
//   repaired (gamemd: only a map building marked AI repairable).
// - A grinder's or bio reactor's own EnterGrinderSound=,
//   EnterBioReactorSound= and LeaveBioReactorSound= (read by gamemd for
//   every TechnoType and never played) over [AudioVisual]'s; Delta 3's
//   Grinding.Sound= stays first (modelled: the page does not say whose
//   type, the building's is taken).
// - The deploy hotkey and command bar: the first unit whose deploy order
//   went out says its VoiceDeploy (gamemd plays only the DeploySound;
//   the mouse's deploy speaks).
// - DamageSelf= and AllowDamageOnSelf= hold for an aircraft's own blast
//   in the air too (gamemd's aircraft pass hits the flying source
//   always).
// - A reloading unit shows the attack cursor only over what it may fire
//   at: GetFireError's REARM, which it answers before the warhead's
//   tests, is asked again as if the rearm timer had run out.
// - A captured Powered= or PoweredSpecial= building's animations follow
//   the new owner's power at once (Captured_Power).
// - The layers besides the ground are sorted each frame too, on every
//   computer (Sort_Layers).
// - An InfDeath=9 warhead hurts a soldier above the ground (Air_Mutations).
// - A building's repair countdown comes back from a saved game
//   (Repair_Progress_Kept).
// - A foot's sensors come off around the cell they went on around
//   (Sensors_On, Sensors_Off).
// - A factory still being built lets no vehicle or soldier out
//   (Held_In_Buildup).
// - A building's free unit is put near it by its own SpeedType
//   (Free_Unit_Speed).
// - A healer that may fire at aircraft looks for wounded allied ones
//   (Healer_Air, Allied_Air).
// - Every electric bolt a vehicle fires follows its firing position, the
//   vehicle letting go of them all when it goes (Own_Bolt, Bolt_Gone,
//   Drop_Bolts).
// - A [Units] line's follower index names a line of the section
//   (Follow_Start, Follow_Index, Follow_Made, Link_Followers).
// - A starting ship is put on water only (Wrong_Ground).
// - A Suicide=yes weapon deals the firer at least its health
//   (Suicide_Damage).
// - A soldier whose SpeedType moves on water or rock lives standing there
//   (May_Stand).
// - An airburst's bomblets keep AirburstWeapon (Airburst_Weapon).
// - A heavy Naval= vehicle (a hover one too) destroyed on a bridge over
//   water explodes, not sinks (Bridge_Wreck).
// - On a skirmish or multiplayer map a pre-placed object's owner may be
//   <Player @ A> to <Player @ H>: the house of that starting slot, when
//   one plays it (Placed_Owner; the [Units], [Infantry], [Aircraft] and
//   [Structures] lines; gamemd finds no house so named and skips the
//   line).
// - The disarm cursor only with a BombDisarm= weapon (No_Disarm).
// - A frozen open-topped transport's passengers stop warping
//   (Passengers_Let_Go).
// - A full infantry absorber turns soldiers away (Absorber_Full).
// - A spawn deleted alive frees its node (Spawn_Removed).
// - A computer player's vehicle does not scatter as it cloaks
//   (Cloak_Stays).
// - A locomotor warhead's hold ends when a non-vehicle firer stops firing
//   or the holder is warped (Firer_Lets_Go, Warped_Lets_Go).
// - An engineer enters an allied building that needs no repair, or with
//   Force Move one that does (Engineer_Enters).
// - A computer's AttackFriendlies= object keeps an allied target
//   (Friendly_Kept).
// - A building captured during its buildup finishes it (Mid_Buildup).
// - Aircraft take the Dominator's and the nuke's lighting (Aircraft_Level).
// - An airfield repairs a damaged craft parked on it (Docked_Damaged).
// - AA fires from a bridge at a flier over it (AA_Over_Bridge).
// - A harvester lifted by a locomotor warhead stops unloading
//   (Lifted_Unload).
// - Grinders, bio reactors and bunkers out of reach are passed over
//   (Unreachable).
// - An upgrade takes the PowerUpN animation of its PowersUpToLevel=
//   (Upgrade_Anim_Slot).
// - SubterraneanSpeed= and SubterraneanHeight=, and the speed multipliers
//   underground (Tunnel_Speed, Tunnel_Arrival, Tunnel_Depth).
// - The Iron Curtain's and the force shield's own tints on everything
//   (Curtain_Tinted, Curtain_Color).
// - SHP vehicles and aircraft tinted as voxel vehicles are, and a
//   building's animations by their own building (Effect_Tint,
//   Effect_Light, Anim_Building).
// - The lunar theater's shore, water, cliff and bridge sets kept with
//   ApplyLunarFixes= (Lunar_Fixes).
// - A MakeInfantry= animation in its house's palette lit by its cell
//   (Infantry_Anim_Light).
// - No invisible wall where a chrono-warped object killed as it landed
//   stood (Warp_Died).
// - The aircraft tracker's whole square for large ranges (Tracker_Square).
// - A jumpjet on the ground tipped whatever its TiltCrashJumpjet=
//   (Jumpjet_Ground_Tilt).
// - A VoxelAnim's trailer at the piece's height (Trailer_Height).
// - A long sonic wave's ripple inside its tables (Sonic_Size).
// - Speed= with decimals (Speed_Read).
// - Nobody heads into a building taken off the map (Removed_Building,
//   Drop_Removed).
// - A garrison with nowhere to unload keeps its occupants
//   (Keeps_Occupants), and is redrawn once they are out (Occupants_Out).
// - An open-topped temporal holds a building as far as its range reaches
//   (Warp_Reach).
// - No bib under the build-up shape (Bib_Hidden).
// - The observer sees cloaked and disguised objects, and a mission's
//   player its allies' cloaked ones (Observer_Watching, Observer_House,
//   Campaign_Allies).
// - A trigger team's transport made loaded is set up as if boarded
//   (Team_Boarded).
// - A WaterBound building's rally point is found for the vehicle it
//   undeploys into (Undeploy_Speed, Undeploy_Zone).
// - The computer picks and builds its naval vehicles apart from the others
//   (Naval_Apart, Naval_Pick, Set_Naval_Pick, Pick_Mode, Pick_Skips,
//   Naval_Producing, Naval_Done, Naval_Stuck).
// - Trigger action 41's third parameter makes the animation live
//   (Live_Trigger_Anim). A voxel unit tipped past a quarter turn either
//   way is destroyed (Flipped_Over), not only past a half turn.
// - Planning mode (waypoints): an order to go in (Enter, Capture, Eaten,
//   Sabotage: an engineer's, a spy's, an occupier's) is given only to the
//   one it is for; the others of a group on the same path join the node
//   with a move to the same target, where gamemd gives them the order
//   (Join_Members, Planning::JoinMembers). A member joined with another's
//   order takes its own order to go in when it comes (Own_Entering_Order,
//   Planning::AddOrder; gamemd keeps the first).
// - An object that only leaves the map for a while (it cloaks, boards a
//   transport, goes into a building: AnnounceExpiredPointer without
//   `removed`) stays the firer of its projectiles in flight (BulletClass::
//   PointerExpired's Owner), the carrier of its spawns (TechnoClass::
//   PointerExpired's SpawnOwner) and the planter of its C4 (BombListClass::
//   PointerGotInvalid), so their kills still count for it (Keeps_Firer).
//   The page names these three as its examples. Its deletion (`removed`)
//   still clears them.
// - A subterranean vehicle (MovementZone=Subterrannean) below the ground
//   or on its way down or up (its height under 0, or its Tunnel
//   locomotor's digging under way: Is_Moving) waits to come up before it
//   deploys: a DeployFire type fires at its cell, an IsSimpleDeployer
//   deploys or undeploys (UnitClass::Mission_Unload; Emerges_First). A
//   transport already waits so (gamemd's unloading waits while the
//   locomotor moves, answer 10); these wait the same way. gamemd fired or
//   deployed below the ground.
// - A MovementZone=Fly harvester may be sent into an allied refinery that
//   takes it (the mouse's Enter, UnitClass::MouseOverObject; Fly_Docks):
//   gamemd shows NoEnter at every building for a Fly vehicle, so such a
//   harvester docked only of its own accord. Other buildings keep NoEnter.
// - A blast reaches both levels of every cell in its spread
//   (MapClass::DamageArea; Both_Levels): what is on a bridge and what is
//   on the ground, under the bridge or beside it, each at its own
//   distance from the blast. gamemd lists one level for the whole blast:
//   a bridge's objects when the blast is on a bridge cell more than half
//   a bridge height up, else the ground's, so a blast on a bridge spared
//   the ground beside it and one on the ground spared a bridge over it.
// - An amphibious harvester (MovementZone AmphibiousDestroyer,
//   AmphibiousCrusher or Amphibious) that waits for a WaterBound
//   refinery looks for its waiting place near the refinery's queueing
//   cell as it moves itself, its SpeedType and MovementZone
//   (UnitClass::Mission_Harvest; Waits_As_Itself). gamemd looks for the
//   place of a wheeled unit in the Normal zone, a land cell for a
//   refinery on water, which can be out of the refinery's reach
//   (HarvesterTooFarDistance): the harvester went there and waited for
//   good instead of coming back to unload.
// - A jumpjet harvester (or weeder) climbing out of its war factory goes
//   mining (UnitClass::Receive_Notice; Mines_On_Leaving). The jumpjet
//   locomotor tells the vehicle it is out while it climbs (notice
//   0x117B), not on landing; gamemd's answer tells the factory and then
//   heads for the ArchiveTarget or scatters, where a driving harvester
//   leaving its factory (UnitClass::UpdatePosition) is given Harvest. Its
//   idle mission afterwards (UnitClass::EnterIdleMode) is Harvest only for
//   a computer's harvester or one standing on its ore: a player's waited
//   on guard beside the factory.
// - A walking soldier or a mech never steps past the place it heads for
//   (WalkLocomotionClass and MechLocomotionClass::Movement_AI;
//   Step_Within). gamemd steps its whole current speed toward the next
//   cell's centre or spot and arrives within 16 leptons (the mech's 15),
//   so a step longer than about 33 leptons (Speed= 14 or more, or a
//   veteran's or a country's bonus) can pass over the place: turned back,
//   the next step passes it again and the unit swings around it for good.
//   The Tunnel locomotor underground steps 19 leptons with a 20-lepton
//   arrival in gamemd; a faster SubterraneanSpeed= arrives within one step
//   (Tunnel_Arrival, built with that key).
// - A hover a locomotor warhead lifts off a bridge's deck leaves the
//   bridge level (JumpjetLocomotionClass::Movement_AI; Lifted_Off_Bridge).
//   gamemd's climb takes an object off the deck only at height 0; a hover
//   floats HoverHeight= (120) over it, so it kept OnBridge while carried,
//   was put in each cell's bridge-level list, and set down off the bridge
//   stayed there, out of reach of clicks and blasts until it moved.
// - The shadow of a vehicle a locomotor warhead holds or drops is not
//   cached in the air when its key carries the height bits (UnitClass::
//   DrawAsVXL; Lifted_Shadow). A hover on the ground is drawn against the
//   canvas (its body cut out of the shadow), in the air whole, under keys
//   that differ only in the height's low five bits; the two pictures were
//   taken for each other.
// - An aircraft's landing spot, for a move or a landing, is clear as its
//   type moves (FootClass::IsLandZoneClear; Land_Asks): its SpeedType
//   and MovementZone, where gamemd asked a tracked unit in the Normal
//   zone. A move onto water (no track cost) was turned by the landing
//   spot search (AircraftClass::Good_Landing_Spot) into the nearest
//   shore; a Winged aircraft now keeps the water cell.
// - A spawn going home to a carrier on a bridge's deck lands on it
//   (FootClass::IsLandZoneClear and AircraftClass::Is_Landing_Spot_Free:
//   Deck_Occupant; FlyLocomotionClass::Fly_Toward: Deck_Under). gamemd
//   looked for the carrier in the cell's ground list only, so the spot
//   counted as taken (the carrier's own occupation of the deck) and the
//   spawn was sent beside it; and aimed straight at it, the climb's level
//   was the deck's height over the ground, counted again from the deck,
//   416 leptons too high to dock (SpawnManagerClass::Update docks within
//   20). So the carrier never took its aircraft back.
// - A carrier (a Spawner= weapon) in the air launches near a bridge
//   (TechnoClass::GetFireError; Launches_In_Air), and one under or beside
//   a bridge head moves out to launch (FootClass::ApproachTarget;
//   Spawner_Under_Bridge, Bridge_Spot). gamemd answers CANT for a carrier
//   at a bridge head off the deck, flying ones too, and its approach
//   leaves a carrier in range where it is: it never attacked.
// - An AirportBound aircraft placed by the map outside the usable area
//   (in the air) is not crashed for want of a dock while the map's
//   objects are placed (AircraftClass::EnterIdleMode; Docks_Not_Placed):
//   the docks are read after the aircraft, and the crash left a living
//   aircraft flagged as crashing.
// - A passenger whose transport answers loading (it sets out for the
//   passenger) waits for it, linked (FootClass::Mission_Enter;
//   Transport_Coming). gamemd unlinked the first vehicle to call a ship.
// - A foot on a bridge entering a transport is taken off the deck's cell
//   list before OnBridge is cleared (InfantryClass and UnitClass
//   UpdatePosition; Leave_Deck). gamemd left a teleporter that arrived on
//   the deck listed there, in limbo: a barrier, then a dangling pointer.
// - The deploy cursor's lift of a vehicle leaves the occupation bits of
//   its cell and of its locomotor's head-to cell as they were
//   (UnitClass::MouseOverObject; Cursor_Marks). The Teleport locomotor
//   clears the bits it reserved at its destination on the lift's Up and
//   sets nothing on Down, so a moving teleport MCV under one player's
//   mouse lost them on that computer only: a desync.
// - A refinery or weeder not linked to a jumpjet harvester does not send
//   it onto the dock cell (BuildingClass::ReceiveCommand; Dock_Holds); it
//   goes back to its Harvest mission, which waits for a free dock. gamemd
//   landed it on the harvester unloading there.
// - An elite techno on a cell no longer makes everyone there scatter
//   (CellClass::ScatterContent; Elite_Asks): each object goes on its own
//   reasons. gamemd moved an elite and its cellmates off on every
//   aircraft attack pass and crusher's warning. Delta 4 keeps the rule for
//   an infantryman's warning of a slow shot (Fire_Warning); Delta 5 ends
//   it there too.
// - The buildings' info tips and revealed production cameos are drawn
//   last, from the building's centre (TacticalClass::DrawObjects;
//   Tips_Last): gamemd drew them under the air and top layers and the
//   extras, at the foundation's north corner.

#include "library/delta4.h"

#include "aircraft/aircraftclass.h"
#include "aircraft/aircrafttrackerclass.h"
#include "building/buildingclass.h"
#include "bullet/bulletclass.h"
#include "cell/cellclass.h"
#include "foot/footclass.h"
#include "target/targetclass.h"
#include "planning/planningtokenclass.h"
#include "platform/com.h"
#include "saveload/classids.h"
#include "event/eventclass.h"
#include "locomotion/jumpjetlocomotionclass.h"
#include "locomotion/locomotionclass.h"
#include "unit/unitclass.h"
#include "unittype/unittypeclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "bullettype/bullettypeclass.h"
#include "convert/colorscheme.h"
#include "ebolt/ebolt.h"
#include "display/displayclass.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "infantry/infantryclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "library/alpha2.h"
#include "library/delta3.h"
#include "library/delta5.h"
#include "library/delta6.h"
#include "library/gamma2.h"
#include "library/gamma4.h"
#include "anim/animclass.h"
#include "animtype/animtypeclass.h"
#include "drawing/drawing.h"
#include "rules/rulesclass.h"
#include "runtime/fpu.h"
#include "runtime/math.h"
#include "ini/cciniclass.h"
#include "ini/iniclass.h"
#include "map/mapclass.h"
#include "game/gameoptionsclass.h"
#include "game/globals.h"
#include "ground/groundtype.h"
#include "mission/missioncontrolclass.h"
#include "spawn/slavemanagerclass.h"
#include "spawn/spawnmanagerclass.h"
#include "scenario/scenarioclass.h"
#include "session/sessionclass.h"
#include "super/lightningstorm.h"
#include "super/nukeflash.h"
#include "super/psydom.h"
#include "temporal/temporalclass.h"
#include "trigger/tactionclass.h"
#include "types/technotypeclass.h"
#include "types/warheadtypeclass.h"
#include "types/weapontypeclass.h"
#include "ui/inputmanagerclass.h"
#include "wave/waveclass.h"

#include <algorithm>
#include <cstddef>
#include <cstdlib>
#include <unordered_map>
#include <vector>

namespace Library {
namespace Delta4 {

namespace {

int campaignRedeploy = -1; // [Basic] MCVRedeploys= or action 510; -1 unset
bool repairBaseNodes = false; // the rules' [Basic] RepairBaseNodes=
std::unordered_map<HouseTypeClass const *, int> houseRepairs; // the map's, a bit per difficulty
std::unordered_map<TechnoTypeClass const *, bool> sellable; // UndeploysInto.Sellable=
std::unordered_map<FootClass const *, CellStruct> sensorsOn; // where each foot's sensors went on
std::unordered_map<EBolt *, UnitClass const *> moreBolts; // bolts owned besides each vehicle's ElectricBolt
std::unordered_map<HouseClass const *, int> navalPicks; // each computer house's naval vehicle choice
double tunnelSpeed = 19.0; // [General] SubterraneanSpeed=
int tunnelDepth = -256;    // [General] SubterraneanHeight=
std::unordered_map<TechnoTypeClass const *, double> tunnelSpeeds; // SubterraneanSpeed= of 0 or more
std::unordered_map<TechnoTypeClass const *, int> tunnelDepths; // SubterraneanHeight=
int pickMode = -1;                                      // -1 every type, 0 not naval, 1 naval only
std::vector<int> followIndex;        // each [Units] line's follower index (-1 none)
std::vector<UnitClass *> followMade; // the vehicle each line put on the map

bool Selling(BuildingClass const * building)
{
	return building->GetCurrentMission() == Mission::Selling || building->QueuedMission == Mission::Selling;
}

} // namespace

bool Campaign_Redeploys()
{
	return In_Series() && SessionClass::Instance.GameMode == 0 && campaignRedeploy == 1;
}

int Undeploy_Answer(BuildingClass const * building)
{
	if (!In_Series() || building == nullptr || building->Type == nullptr || building->Type->UndeploysInto == nullptr) {
		return -1;
	}
	if (!building->Type->ConstructionYard) {
		auto const found = sellable.find(building->Type);
		if (found != sellable.end() && found->second && building->ArchiveTarget == nullptr) {
			return 0;
		}
		return -1;
	}
	if (!Campaign_Redeploys()) {
		return -1;
	}
	return building->ArchiveTarget != nullptr && building->Owner->IsControlledByHuman()
		&& building->MindControlledBy == nullptr;
}

bool Sale_Eva(BuildingClass const * building)
{
	return In_Series() && building != nullptr && building->Type->UndeploysInto != nullptr && !building->CanUndeploy();
}

bool Hide_Rally_Line(BuildingClass const * building)
{
	return In_Series() && building != nullptr && building->Type->UndeploysInto != nullptr && Selling(building);
}

int Wet_Sequence(int sequence)
{
	// Delta 6 [General] SecondaryFireSequenceLandOnly=no: gamemd's.
	if (In_Series() && Delta6::Secondary_Land_Only()
		&& (sequence == static_cast<int>(Sequence::SecondaryFire) || sequence == static_cast<int>(Sequence::SecondaryProne))) {
		return static_cast<int>(Sequence::WetAttack);
	}
	return sequence;
}

bool Sensors_Skip(BuildingClass const * building)
{
	HouseClass * const player = HouseClass::CurrentPlayer;
	return In_Series() && building != nullptr && player != nullptr && building->Owner != nullptr
		&& building->Owner != player && player->IsAlliedWith(building->Owner);
}

bool Live_Trigger_Anim(TActionClass const * action)
{
	return In_Series() && action != nullptr && action->Param3 != 0; // +0x34
}

// A voxel unit's tilt (TechnoClass::vt_entry_41C) past a quarter turn
// either way: flipped over (gamemd: destroyed past a half turn, and a hit
// that rocks it back can stand it up again).
int Placed_Owner(char const * name)
{
	int const index = HouseClass::FindIndexByName(name); // 0x50C170
	if (index != -1 || !In_Series() || SessionClass::Instance.GameMode == 0 || name == nullptr) {
		return index;
	}
	HouseClass const * const house = HouseClass::FindByPlayerAt(HouseClass::GetPlayerAtFromString(name)); // 0x510FB0
	return house != nullptr ? house->ArrayIndex : -1; // +0x30
}

bool Flipped_Over(TechnoClass const * techno)
{
	if (!In_Series() || techno == nullptr) {
		return false;
	}
	constexpr float HalfPi = 1.57079637050628662109375f; // 0x7E897C
	float const sideways = techno->AngleRotatedSideways; // +0x328
	float const forwards = techno->AngleRotatedForwards; // +0x32C
	return sideways > HalfPi || sideways < -HalfPi || forwards > HalfPi || forwards < -HalfPi;
}

namespace {

// The orders that take a foot into its target: Enter (an occupier, a spy,
// a passenger), Capture (an engineer), Eaten (a repair) and Sabotage.
bool Goes_In(EventClass const * event)
{
	Mission const mission = static_cast<Mission>(static_cast<signed char>(event->MegaMission.Mission)); // +0x0C
	return mission == Mission::Enter || mission == Mission::Capture || mission == Mission::Eaten
		|| mission == Mission::Sabotage;
}

} // namespace

bool Join_Members(PlanningNodeClass * node, PlanningNodeClass const * from, EventClass const * event)
{
	if (!In_Series() || node == nullptr || from == nullptr || event == nullptr || event->Type != EventType::MegaMission
		|| !Goes_In(event)) {
		return false;
	}
	// The one the order was given to takes it; the others a move to the
	// same target (the node's place), as gamemd joins them with the order.
	EventTarget const ordered = event->MegaMission.Whom; // +0x07
	EventClass own = *event;
	EventClass move = *event;
	move.MegaMission.Mission = static_cast<unsigned char>(Mission::Move);
	move.MegaMission.Destination = event->MegaMission.Target.RTTI != 0 ? event->MegaMission.Target
		: event->MegaMission.Follow.RTTI != 0 ? event->MegaMission.Follow : event->MegaMission.Destination;
	move.MegaMission.Target = EventTarget{0, 0};
	move.MegaMission.Follow = EventTarget{0, 0};
	int const count = from->PlanningMembers.Count;
	for (int i = 0; i < count; ++i) {
		TechnoClass * const owner = from->PlanningMembers.Items[i]->Owner;
		TargetClass const whom(owner);
		EventTarget const target{whom.m_ID, whom.m_RTTI};
		bool const itself = target.ID == ordered.ID && target.RTTI == ordered.RTTI;
		EventClass & given = itself ? own : move;
		given.MegaMission.Whom = target;
		node->AddMember(owner, &given);
	}
	return true;
}

void Own_Entering_Order(PlanningNodeClass * node, TechnoClass const * techno, EventClass const * event)
{
	if (!In_Series() || node == nullptr || event == nullptr || event->Type != EventType::MegaMission || !Goes_In(event)) {
		return;
	}
	PlanningMemberClass * const member = node->FindMember(techno);
	if (member != nullptr && member->Packet != nullptr) {
		*member->Packet = *event;
	}
}

int Trigger_Action(TActionClass const * action)
{
	if (!In_Series() || action == nullptr || action->ActionKind != 510) {
		return -1;
	}
	bool const value = action->Param3 != 0;
	campaignRedeploy = value ? 1 : 0;
	if (SessionClass::Instance.GameMode != 0) {
		SessionClass::Instance.Config.MCVRedeploy = value;
	}
	return 1;
}

void Read_Map_Basic(INIClass * map)
{
	Read_Briefing_Map(map); // delta4briefing.cpp
	campaignRedeploy = -1;
	houseRepairs.clear();
	if (!In_Series() || map == nullptr) {
		return;
	}
	if (map->Exists("Basic", "MCVRedeploys")) {
		campaignRedeploy = map->ReadBool("Basic", "MCVRedeploys", false) ? 1 : 0;
	}
	for (int i = 0; i < HouseTypeClass::Array.Count; ++i) {
		HouseTypeClass const * const type = HouseTypeClass::Array.Items[i];
		char value[0x40];
		if (type == nullptr || map->ReadString(type->ID, "RepairBaseNodes", "", value, sizeof(value)) <= 0) {
			continue;
		}
		// Three booleans, easy to hard; one not given reads as no.
		int bits = 0;
		char const * at = value;
		for (int difficulty = 0; difficulty < 3 && *at != '\0'; ++difficulty) {
			while (*at == ' ' || *at == '\t') {
				++at;
			}
			char const first = *at;
			if (first == 'y' || first == 'Y' || first == 't' || first == 'T' || first == '1') {
				bits |= 1 << difficulty;
			}
			while (*at != '\0' && *at != ',') {
				++at;
			}
			if (*at == ',') {
				++at;
			}
		}
		houseRepairs[type] = bits;
	}
}

void Read_Base_Node_Rules(CCINIClass * ini)
{
	if (In_Series() && ini != nullptr && ini->Exists("Basic", "RepairBaseNodes")) {
		repairBaseNodes = ini->ReadBool("Basic", "RepairBaseNodes", false);
	}
}

void Base_Node_Repair(BuildingClass * building)
{
	if (!In_Series() || building == nullptr || building->Owner == nullptr || SessionClass::Instance.GameMode != 0
		|| Unsorted::ScenarioInit != 0 || building->Owner->IsControlledByHuman()) {
		return;
	}
	bool repairs = repairBaseNodes;
	auto const found = houseRepairs.find(building->Owner->Type);
	if (found != houseRepairs.end()) {
		int difficulty = ScenarioClass::Instance != nullptr ? ScenarioClass::Instance->Difficulty1 : 1;
		difficulty = difficulty < 0 ? 0 : (difficulty > 2 ? 2 : difficulty);
		repairs = (found->second & (1 << difficulty)) != 0;
	}
	if (repairs) {
		building->ShouldRebuild = true;
	}
}

void Read_Fix_Keys(TechnoTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr || type->WhatAmI() != AbstractType::BuildingType
		|| !ini->Exists(type->ID, "UndeploysInto.Sellable")) {
		return;
	}
	sellable[type] = ini->ReadBool(type->ID, "UndeploysInto.Sellable", false);
}

void Drop_Orders(FootClass * foot)
{
	if (!In_Series() || foot == nullptr) {
		return;
	}
	foot->ClearMegaMissionData();
	foot->NavQueue.Clear();
	foot->SuspendedMission = Mission::None;
	switch (foot->CurrentMission) {
	case Mission::Attack:
	case Mission::Move:
	case Mission::QMove:
	case Mission::Enter:
	case Mission::Capture:
	case Mission::Sabotage:
	case Mission::AttackMove:
		foot->ForceMission(Mission::Guard);
		break;
	default:
		break;
	}
}

bool Off_Map(ObjectClass const * object)
{
	if (!In_Series() || object == nullptr) {
		return false;
	}
	CellStruct const cell{static_cast<short>(object->Location.X / 256), static_cast<short>(object->Location.Y / 256)};
	return !MapClass::Instance.CoordinatesLegal(cell);
}

int Header_Points(int count)
{
	return In_Series() && SessionClass::Instance.GameMode == static_cast<int>(GameMode::Campaign) ? 0 : count;
}

void Erased_Slave(TechnoClass * techno)
{
	if (!In_Series() || techno == nullptr || techno->WhatAmI() != AbstractType::Infantry) {
		return;
	}
	TechnoClass * const master = techno->SlaveOwner;
	if (master != nullptr && master->SlaveManager != nullptr) {
		master->SlaveManager->LostSlave(static_cast<InfantryClass *>(techno));
	}
}

bool Parasite_Lands_Nearby(FootClass * parasite)
{
	if (!In_Series() || parasite == nullptr) {
		return false;
	}
	TechnoTypeClass const * const type = parasite->GetTechnoType();
	CellStruct const noPreference{0, 0};
	CellStruct found{0, 0};
	MapClass::Instance.NearByLocation(found, parasite->LastMapCoords, type->SpeedType, -1,
		static_cast<MovementZone>(type->MovementZone), false, 1, 1, false, false, false, true, noPreference, false, false);
	if (found.X == 0 && found.Y == 0) {
		return false;
	}
	CoordStruct where;
	MapClass::Instance.GetCellAt(found)->GetCoords(&where);
	return parasite->Unlimbo(where, static_cast<DirType>(0));
}

bool Cloaked_Fire(TechnoClass const * techno)
{
	if (!In_Series() || techno == nullptr) {
		return false;
	}
	int const index = techno->Target != nullptr ? techno->SelectWeapon(techno->Target) : 0;
	WeaponStruct const * const weapon = const_cast<TechnoClass *>(techno)->GetWeapon(index);
	return weapon != nullptr && weapon->WeaponType != nullptr && !weapon->WeaponType->DecloakToFire;
}

int const & Own_Sound(int const & own, int const & stock)
{
	return In_Series() && own != -1 ? own : stock;
}

void Deploy_Voice(TechnoClass * techno, bool spoken)
{
	if (In_Series() && techno != nullptr && !spoken) {
		techno->VoiceDeploy();
	}
}

bool Spares_Flying_Self(TechnoClass const * flyer, TechnoClass const * source, WarheadTypeClass const * warhead,
	bool crush)
{
	if (!In_Series() || flyer == nullptr || flyer != source || crush) {
		return false;
	}
	return !flyer->GetTechnoType()->DamageSelf && !Delta3::Damages_Self(warhead);
}

int Mouse_Fire_Error(TechnoClass * techno, ObjectClass * target, int weaponIndex)
{
	int const error = techno->GetFireError(target, weaponIndex, true);
	if (!In_Series() || error != 3 || techno->RearmTimer.GetTimeLeft() == 0) {
		return error;
	}
	CDTimerClass const saved = techno->RearmTimer;
	techno->RearmTimer.StartTime = Unsorted::CurrentFrame;
	techno->RearmTimer.TimeLeft = 0;
	int const unrearmed = techno->GetFireError(target, weaponIndex, true);
	techno->RearmTimer = saved;
	return unrearmed == 5 ? unrearmed : error;
}

LightConvertClass * Disguise_Remap(TechnoClass const * techno)
{
	if (!In_Series() || techno == nullptr || techno->Owner == nullptr || !techno->IsDisguised()
		|| techno->IsClearlyVisibleTo(HouseClass::CurrentPlayer)) {
		return nullptr;
	}
	ObjectTypeClass const * const disguise = techno->GetDisguise(true);
	if (disguise == nullptr || (disguise->WhatAmI() != AbstractType::InfantryType
		&& disguise->WhatAmI() != AbstractType::UnitType && disguise->WhatAmI() != AbstractType::AircraftType
		&& disguise->WhatAmI() != AbstractType::BuildingType)) {
		return nullptr;
	}
	DynamicVectorClass<ColorScheme *> const * const palette = static_cast<TechnoTypeClass const *>(disguise)->Palette;
	if (palette == nullptr && techno->GetTechnoType()->Palette == nullptr) {
		return nullptr;
	}
	HouseClass const * house = techno->GetDisguiseHouse(true);
	if (house == nullptr) {
		house = techno->Owner;
	}
	int const colour = house->ColorSchemeIndex;
	if (palette != nullptr) {
		return colour >= 0 && colour < palette->Count ? palette->Items[colour]->LightConvert : nullptr;
	}
	return colour >= 0 && colour < ColorScheme::Array.Count ? ColorScheme::Array.Items[colour]->LightConvert : nullptr;
}

int Palette_Count(int colours, int listed)
{
	return In_Series() ? listed : colours;
}

bool Emerges_First(UnitClass * unit)
{
	if (!In_Series() || unit->Type == nullptr || !unit->Type->IsSubterranean) { // +0xD2C
		return false;
	}
	if (unit->GetHeight() < 0) { // slot 114
		return true;
	}
	// On the ground: digging in or out only on the Tunnel locomotor itself
	// (a Drive locomotor carrying it drives on the surface).
	ILocomotion * const locomotor = unit->Locomotor; // +0x674
	if (locomotor == nullptr) {
		return false;
	}
	COM::IPersist * persist = nullptr;
	LocomotionClass::AssignPersist(&persist, &locomotor); // 0x45AEA0
	if (persist == nullptr) {
		return false;
	}
	ClassID id{};
	persist->GetClassID(&id); // IPersist slot 3
	persist->Release();
	return Platform_SameId(id, ClassIds::TunnelLocomotion) && locomotor->Is_Moving(); // ILocomotion slot 4
}

bool Fly_Docks(UnitClass const * unit, ObjectClass const * object)
{
	if (!In_Series() || unit->Type == nullptr || !unit->Type->Harvester || object == nullptr // +0xE0E
		|| object->WhatAmI() != AbstractType::Building) {
		return false;
	}
	BuildingTypeClass const * const type = static_cast<BuildingClass const *>(object)->Type;
	return type != nullptr && type->Refinery; // +0x16BB
}

bool Both_Levels()
{
	return In_Series();
}

bool Waits_As_Itself(UnitClass const * unit, BuildingClass const * dock)
{
	if (!In_Series() || unit == nullptr || dock == nullptr) {
		return false;
	}
	int const zone = unit->Type->MovementZone;
	bool const amphibious = zone == 3 || zone == 4 || zone == 5; // AmphibiousDestroyer, AmphibiousCrusher, Amphibious
	// WaterBound= is kept as the building type's SpeedType 5 (Float).
	return amphibious && dock->Type->SpeedType == 5;
}

bool Mines_On_Leaving(UnitClass const * unit)
{
	return In_Series() && unit != nullptr && unit->Type != nullptr && (unit->Type->Harvester || unit->Type->Weeder);
}

int Step_Within(int speed, int distance)
{
	if (In_Series() && speed > distance && distance >= 0) {
		return distance;
	}
	return speed;
}

bool Lifted_Off_Bridge(FootClass const * foot)
{
	return In_Series() && foot != nullptr && foot->IsAttackedByLocomotor && foot->OnBridge;
}

bool Lifted_Shadow(FootClass const * foot)
{
	return In_Series() && foot != nullptr && (foot->IsAttackedByLocomotor || foot->IsLetGoByLocomotor);
}

void Land_Asks(FootClass const * foot, int & speedType, int & zone)
{
	if (!In_Series() || foot == nullptr) {
		return;
	}
	TechnoTypeClass const * const type = foot->GetTechnoType();
	if (type == nullptr) {
		return;
	}
	speedType = type->SpeedType;
	zone = type->MovementZone;
}

ObjectClass * Deck_Occupant(CellClass const * cell, ObjectClass * ground)
{
	if (!In_Series() || ground != nullptr || cell == nullptr || (cell->Flags & 0x100u) == 0) {
		return ground;
	}
	return cell->FindTechnoNearestTo(Point2D{0, 0}, true, nullptr);
}

int Deck_Under(CoordStruct const & destination)
{
	if (!In_Series()) {
		return 0;
	}
	CellClass const * const cell = MapClass::Instance.GetTargetCell(Point2D{destination.X, destination.Y});
	if (cell == nullptr || (cell->Flags & 0x100u) == 0) {
		return 0;
	}
	return destination.Z >= MapClass::Instance.GetZPos(destination) + Unsorted::BridgeHeight ? Unsorted::BridgeHeight : 0;
}

bool Launches_In_Air(TechnoClass const * techno)
{
	return In_Series() && techno != nullptr && techno->IsInAir();
}

bool Spawner_Under_Bridge(FootClass * foot, int weaponIndex)
{
	if (!In_Series() || foot == nullptr || weaponIndex < 0 || foot->IsInAir()) {
		return false;
	}
	WeaponStruct const * const slot = foot->GetWeapon(weaponIndex);
	if (slot == nullptr || slot->WeaponType == nullptr || !slot->WeaponType->Spawner) {
		return false;
	}
	return foot->IsAtBridgeHead();
}

bool Tips_Last()
{
	return In_Series();
}

namespace {
bool fireWarning = false; // Fire_Warning: an infantryman's incoming shot
} // namespace

void Fire_Warning(bool on)
{
	fireWarning = on;
}

bool Elite_Asks(bool elite)
{
	if (!In_Series()) {
		return elite;
	}
	// LIBRARY Delta5 (Phobos 0.4.0.2): 0.4's fix named the aircraft's
	// attack and the crusher's warning; the infantry's warning of a slow
	// shot kept the elite rule until 0.4.0.2 ended it for every scatter.
	if (fireWarning && !Delta5::In_Series()) {
		return elite;
	}
	return false;
}

bool Dock_Holds(BuildingClass * dock, TechnoClass * from)
{
	if (!In_Series() || dock == nullptr || dock->Type == nullptr || from == nullptr
		|| (from->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Foot)) == 0) {
		return false;
	}
	if (!(dock->Type->DockUnload || dock->Type->Weeder) || dock->ContainsLink(from)) { // +0x16B3; +0x16BC
		return false;
	}
	TechnoTypeClass const * const type = from->GetTechnoType(); // slot 33
	if (type == nullptr || !(type->JumpJet || Platform_SameId(type->Locomotor, ClassIds::JumpjetLocomotion))) {
		return false;
	}
	if (from->WhatAmI() == AbstractType::Unit) {
		UnitTypeClass const * const unitType = static_cast<UnitClass *>(from)->Type; // +0x6C4
		if (unitType != nullptr && (unitType->Harvester || unitType->Weeder)) { // +0xE0E, +0xE0F
			from->SetDestination(nullptr, true); // slot 288
			from->QueueMission(Mission::Harvest, false); // slot 122
		}
	}
	return true;
}

void Leave_Deck(FootClass * foot)
{
	if (In_Series() && foot != nullptr && foot->OnBridge && foot->IsOnMap) {
		foot->Mark(MarkType::Up); // slot 73
	}
}

bool Transport_Coming(RadioCommand answer)
{
	return In_Series() && answer == RadioCommand::AnswerLoading;
}

bool Docks_Not_Placed()
{
	return In_Series() && Unsorted::ScenarioInit != 0;
}

bool Bridge_Spot(CoordStruct const & spot)
{
	if (!In_Series()) {
		return false;
	}
	unsigned const head = static_cast<unsigned>(CellFlag::BridgeHead);
	unsigned const along = 0x800u; // BridgeDir
	CellStruct const cell{static_cast<short>(spot.X / 256), static_cast<short>(spot.Y / 256)};
	auto flags = [&](int dx, int dy) {
		CellStruct const next{static_cast<short>(cell.X + dx), static_cast<short>(cell.Y + dy)};
		return MapClass::Instance.GetCellAt(next)->Flags;
	};
	if ((flags(0, 0) & head) != 0) {
		return true;
	}
	unsigned const south = flags(0, 1);
	unsigned const north = flags(0, -1);
	unsigned const east = flags(1, 0);
	unsigned const west = flags(-1, 0);
	return ((south & head) != 0 && (south & along) != 0) || ((north & head) != 0 && (north & along) != 0)
		|| ((west & head) != 0 && (west & along) == 0) || ((east & head) != 0 && (east & along) == 0);
}

bool Deploy_Here(UnitClass * unit, CoordStruct const & at)
{
	CellClass * const cell = MapClass::Instance.GetTargetCell(Point2D{at.X, at.Y});
	BuildingTypeClass * const into = unit->Type->DeploysInto;
	if (!In_Series() || into == nullptr) {
		return cell->IsGroundBuildable();
	}
	CellStruct corner{static_cast<short>(at.X / 256), static_cast<short>(at.Y / 256)};
	if (into->GetFoundationWidth() > 2 || into->GetFoundationHeight(false) > 2) {
		corner = corner + Unsorted::AdjacentCell[7];
	}
	bool const lift = unit->IsOnMap && unit->Locomotor != nullptr;
	if (lift) {
		unit->Mark(MarkType::Up);
		unit->Locomotor->Mark_All_Occupation_Bits(MarkType::Up);
	}
	bool const fits = into->CanPlaceHere(&corner, nullptr);
	if (lift) {
		unit->Locomotor->Mark_All_Occupation_Bits(MarkType::Down);
		unit->Mark(MarkType::Down);
	}
	return fits;
}

void Hover_Off(TechnoClass * techno)
{
	if (In_Series()) {
		techno->IsMouseHovering = false;
	}
}

bool Light_Kept()
{
	return In_Series();
}

bool Teleport_Timer_Kept()
{
	return In_Series();
}

bool Repair_Progress_Kept()
{
	return In_Series();
}

bool Air_Mutations()
{
	return In_Series();
}

void Sensors_On(FootClass * foot, CellStruct * cell)
{
	if (!In_Series() || foot == nullptr || cell == nullptr) {
		return;
	}
	if (cell->X == 0 && cell->Y == 0) {
		// The zero cell: the foot's own, as FootClass's loop rounds it.
		CoordStruct where;
		foot->GetCoords(&where);
		cell->X = static_cast<short>((where.X + ((where.X >> 31) & 0xFF)) >> 8);
		cell->Y = static_cast<short>((where.Y + ((where.Y >> 31) & 0xFF)) >> 8);
	}
	auto const found = sensorsOn.find(foot);
	if (found != sensorsOn.end()) {
		// A set still on: off first (Sensors_Off finds it and forgets it).
		foot->RemoveSensorsAt(found->second);
	}
	sensorsOn[foot] = *cell;
}

namespace {

// A WaterBound building (its SpeedType Float) that undeploys: the vehicle.
UnitTypeClass const * Undeployed_Vessel(BuildingClass const * building)
{
	if (!In_Series() || building == nullptr || building->Type == nullptr || building->Type->SpeedType != 5) {
		return nullptr;
	}
	return building->Type->UndeploysInto;
}

} // namespace

void Airburst_Weapon(BulletClass * bomblet, WeaponTypeClass * weapon)
{
	if (In_Series() && bomblet != nullptr) {
		bomblet->WeaponType = weapon;
	}
}

int Warp_Reach(TechnoClass const * target, int limit)
{
	if (!In_Series() || target == nullptr || target->WhatAmI() != AbstractType::Building) {
		return limit;
	}
	BuildingTypeClass const * const type = static_cast<BuildingClass const *>(target)->Type;
	return limit + (type->GetFoundationHeight(false) + type->GetFoundationWidth()) * 64;
}

bool No_Disarm(TechnoClass const * engineer)
{
	if (!In_Series() || engineer == nullptr) {
		return false;
	}
	TechnoClass * const self = const_cast<TechnoClass *>(engineer);
	for (int i = 0; i < 2; ++i) {
		WeaponStruct const * const weapon = self->GetWeapon(i);
		if (weapon != nullptr && weapon->WeaponType != nullptr && weapon->WeaponType->Warhead != nullptr
			&& weapon->WeaponType->Warhead->BombDisarm) {
			return false;
		}
	}
	return true;
}

void Passengers_Let_Go(TechnoClass * target)
{
	if (!In_Series() || target == nullptr || !target->GetTechnoType()->OpenTopped) {
		return;
	}
	int count = target->Passengers.NumPassengers;
	for (ObjectClass * object = target->Passengers.FirstPassenger; object != nullptr && count > 0;
		 object = object->NextObject, --count) {
		if ((object->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Techno)) == 0) {
			continue;
		}
		TemporalClass * const temporal = static_cast<TechnoClass *>(object)->TemporalImUsing;
		if (temporal != nullptr && temporal->Target != nullptr) {
			temporal->LetGo();
		}
	}
}

bool Keeps_Occupants(BuildingClass const * building)
{
	return In_Series() && building != nullptr && building->Health > 0;
}

void Occupants_Out(BuildingClass * building)
{
	if (In_Series() && building != nullptr) {
		building->Mark(MarkType::Change);
	}
}

bool Absorber_Full(BuildingClass const * building, TechnoClass const * visitor)
{
	if (!In_Series() || building == nullptr || visitor == nullptr || !building->Type->InfantryAbsorb
		|| visitor->WhatAmI() != AbstractType::Infantry) {
		return false;
	}
	BuildingTypeClass const * const type = building->Type;
	return building->Passengers.NumPassengers + 1 > type->Passengers
		|| visitor->GetTechnoType()->Size > type->SizeLimit;
}

bool Removed_Building(BuildingClass const * building)
{
	return In_Series() && building != nullptr && building->InLimbo;
}

namespace {

bool Removed_Target(AbstractClass const * target)
{
	return target != nullptr && target->WhatAmI() == AbstractType::Building
		&& static_cast<BuildingClass const *>(target)->InLimbo;
}

} // namespace

void Drop_Removed(FootClass * foot)
{
	if (!In_Series() || foot == nullptr) {
		return;
	}
	if (Removed_Target(foot->Destination)) {
		foot->SetDestination(nullptr, true);
	}
	if (Removed_Target(foot->Target)) {
		foot->SetTarget(nullptr);
	}
}

bool Keeps_Firer(AbstractClass const * object, bool removed)
{
	return !removed && object != nullptr && In_Series();
}

void Spawn_Removed(SpawnManagerClass * manager, AbstractClass * object, bool removed)
{
	if (!In_Series() || manager == nullptr || object == nullptr || !removed) {
		return;
	}
	for (int i = manager->SpawnedNodes.Count - 1; i >= 0; --i) {
		SpawnControl * const node = manager->SpawnedNodes.Items[i];
		if (node == nullptr || node->Unit == nullptr || static_cast<AbstractClass *>(node->Unit) != object) {
			continue;
		}
		node->Unit = nullptr;
		node->Status = SpawnControl::Dead;
		node->SpawnTimer.StartTime = Unsorted::CurrentFrame;
		node->SpawnTimer.TimeLeft = manager->RegenRate;
		return;
	}
}

bool Cloak_Stays()
{
	return In_Series();
}

void Firer_Lets_Go(TechnoClass * firer, AbstractClass const * target)
{
	if (!In_Series() || firer == nullptr || firer->LocomotorTarget == nullptr
		|| firer->WhatAmI() == AbstractType::Unit
		|| target == static_cast<AbstractClass const *>(firer->LocomotorTarget)) {
		return;
	}
	firer->ReleaseLocomotor(false);
}

void Warped_Lets_Go(TechnoClass * warped)
{
	if (In_Series() && warped != nullptr && warped->LocomotorTarget != nullptr) {
		warped->ReleaseLocomotor(true);
	}
}

bool Engineer_Enters(TechnoClass const * engineer, BuildingClass const * building, bool repairs, bool ignoreForce)
{
	if (!In_Series() || engineer == nullptr || building == nullptr || engineer->Owner == nullptr
		|| !engineer->Owner->IsAlliedWith(building) || !engineer->IsControllable()) {
		return false;
	}
	if (repairs) {
		GameOptionsClass const & options = GameOptionsClass::Instance;
		if (ignoreForce
			|| !(InputManagerClass::IsKeyPressed(options.KeyForceMove1)
				|| InputManagerClass::IsKeyPressed(options.KeyForceMove2))) {
			return false;
		}
	}
	return const_cast<TechnoClass *>(engineer)->SendCommand(RadioCommand::QueryCanEnter,
			   const_cast<BuildingClass *>(building))
		== RadioCommand::AnswerPositive;
}

bool Friendly_Kept(TechnoClass * techno)
{
	// Delta 6 (Phobos 0.5): the weapon's AttackFriendlies= against it.
	return In_Series() && techno != nullptr && techno->GetTechnoType() != nullptr
		&& Delta6::Attack_Friendlies(techno, techno->Target, techno->GetTechnoType()->AttackFriendlies);
}

bool Bridge_Wreck(FootClass const * foot)
{
	return In_Series() && foot != nullptr && foot->OnBridge; // +0x8C
}

bool Mid_Buildup(BuildingClass * building)
{
	return In_Series() && building != nullptr && !building->ActuallyPlacedOnMap
		&& (building->GetCurrentMission() == Mission::Construction || building->QueuedMission == Mission::Construction);
}

int Aircraft_Level(int level)
{
	if (!In_Series() || LightningStorm::IsActive()) {
		return level;
	}
	ScenarioClass const * const scenario = ScenarioClass::Instance;
	if (PsyDom::Active()) {
		LightingStruct const * const clone = Library::Alpha2::Dominator_Lighting();
		return clone != nullptr ? clone->Level : scenario->DominatorLighting.Level;
	}
	if (NukeFlash::IsFadingIn()) {
		LightingStruct const * const own = Library::Gamma2::Super_Lighting(0);
		return own != nullptr ? own->Level : scenario->NukeLighting.Level;
	}
	return level;
}

bool Docked_Damaged(BuildingClass * dock)
{
	if (!In_Series() || dock == nullptr) {
		return false;
	}
	for (int i = 0; i < dock->RadioLinks.Capacity; ++i) {
		TechnoClass * const craft = dock->GetNthLink(i);
		if (craft != nullptr && craft->GetTechnoType() != nullptr && craft->Health < craft->GetTechnoType()->Strength
			&& dock->SendCommand(RadioCommand::QueryMoving, craft) == RadioCommand::AnswerPositive) {
			return true;
		}
	}
	return false;
}

bool AA_Over_Bridge(BulletTypeClass const * projectile, ObjectClass const * target)
{
	return In_Series() && projectile != nullptr && projectile->AA && target != nullptr && target->IsInAir();
}

void Lifted_Unload(FootClass * target)
{
	if (!In_Series() || target == nullptr || target->WhatAmI() != AbstractType::Unit) {
		return;
	}
	static_cast<UnitClass *>(target)->Unloading = false;
}

bool Unreachable(FootClass const * foot, BuildingClass * building)
{
	if (!In_Series() || foot == nullptr || building == nullptr || foot->WhatAmI() == AbstractType::Aircraft) {
		return false;
	}
	CoordStruct there;
	building->GetCoords(&there);
	CellStruct const to{static_cast<short>(there.X / 256), static_cast<short>(there.Y / 256)};
	CoordStruct here;
	foot->GetDestination(&here, nullptr);
	CellStruct const from{static_cast<short>(here.X / 256), static_cast<short>(here.Y / 256)};
	bool const onBridge = foot->IsOnBridge(nullptr);
	return !MapClass::Instance.AreCellsInSameZone(&from, &to, foot->GetTechnoType()->MovementZone, onBridge, false, false);
}

int Upgrade_Anim_Slot(BuildingTypeClass const * upgrade, BuildingTypeClass const * target, int level)
{
	if (!In_Series() || upgrade == nullptr || target == nullptr) {
		return level;
	}
	int const wanted = upgrade->PowersUpToLevel;
	if (wanted >= 1 && wanted <= 3 && wanted <= target->Upgrades) {
		return wanted - 1;
	}
	return level;
}

double Tunnel_Speed(FootClass const * foot)
{
	if (!In_Series() || foot == nullptr) {
		return 19.0;
	}
	TechnoTypeClass const * const type = foot->GetTechnoType();
	double speed = tunnelSpeed;
	auto const own = tunnelSpeeds.find(type);
	if (own != tunnelSpeeds.end()) {
		speed = own->second;
	}
	double multiplier = foot->Owner != nullptr && foot->Owner->Type != nullptr && type != nullptr
		? foot->Owner->GetCountrySpeedMultiplier(type) : 1.0;
	multiplier *= foot->SpeedMultiplier;
	multiplier *= Gamma4::Effect_Speed(foot);
	if (foot->HasAbility(0)) { // FASTER
		multiplier *= RulesClass::Instance->VeteranSpeed;
	}
	if (foot->WhatAmI() == AbstractType::Unit && static_cast<UnitClass const *>(foot)->FlagHouseIndex != -1) {
		multiplier *= 0.5;
	}
	return speed * multiplier;
}

int Tunnel_Arrival(FootClass const * foot)
{
	int const step = static_cast<int>(Tunnel_Speed(foot)) + 1;
	return step > 20 ? step : 20;
}

int Tunnel_Depth(FootClass const * foot)
{
	if (!In_Series() || foot == nullptr) {
		return -256;
	}
	auto const own = tunnelDepths.find(foot->GetTechnoType());
	return own != tunnelDepths.end() ? own->second : tunnelDepth;
}

void Read_Tunnel_Rules(CCINIClass * ini)
{
	if (!In_Series() || ini == nullptr) {
		return;
	}
	tunnelSpeed = ini->ReadDouble("General", "SubterraneanSpeed", tunnelSpeed);
	tunnelDepth = ini->ReadInteger("General", "SubterraneanHeight", tunnelDepth);
}

void Read_Tunnel_Keys(TechnoTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr) {
		return;
	}
	if (ini->Exists(type->ID, "SubterraneanSpeed")) {
		double const speed = ini->ReadDouble(type->ID, "SubterraneanSpeed", -1.0);
		if (speed >= 0.0) {
			tunnelSpeeds[type] = speed;
		} else {
			tunnelSpeeds.erase(type);
		}
	}
	if (ini->Exists(type->ID, "SubterraneanHeight")) {
		tunnelDepths[type] = ini->ReadInteger(type->ID, "SubterraneanHeight", tunnelDepth);
	}
}

bool Curtain_Tinted(TechnoClass const * techno)
{
	return In_Series() && techno != nullptr && techno->IsIronCurtained();
}

int Curtain_Color(TechnoClass const * techno, int color)
{
	if (!In_Series() || techno == nullptr) {
		return color;
	}
	return techno->ForceShielded == 1 ? RulesClass::Instance->ForceShieldColor : RulesClass::Instance->IronCurtainColor;
}

// A [ColorAdd] entry packed for the screen's colour mode, as the drawing
// code packs it (the modes' packings or'd, the bits above the word
// dropped).
unsigned Tint_Word(int index)
{
	ColorStruct const & colour = RulesClass::Instance->ColorAdd[index];
	return Pack_Tint(colour.R, colour.G, colour.B);
}

unsigned Pack_Tint(unsigned red, unsigned green, unsigned blue)
{
	int const mode = Drawing::GetColorMode();
	unsigned word = 0;
	if (mode == 2) {
		word |= (((red << 6) | green) << 5) | blue;
	}
	if (mode == 1 || mode == 2) {
		word |= (((green >> 1) | (red << 5)) << 6) | blue;
	}
	word |= (((green >> 1) | (red << 5)) << 5) | blue;
	return word & 0xFFFFu;
}

int Effect_Tint(TechnoClass const * techno, int tint)
{
	if (!In_Series() || techno == nullptr) {
		return tint;
	}
	unsigned word = static_cast<unsigned>(tint);
	if (techno->IsIronCurtained()) {
		word |= Tint_Word(Curtain_Color(techno, RulesClass::Instance->IronCurtainColor));
	}
	if (techno->Berzerk) {
		word |= Tint_Word(RulesClass::Instance->BerserkColor);
	}
	// Tint.Color= (delta4tint.cpp).
	return Type_Tint(techno, static_cast<int>(word));
}

int Effect_Light(TechnoClass const * techno, int light)
{
	if (!In_Series() || techno == nullptr) {
		return light;
	}
	// Tint.Intensity= (delta4tint.cpp).
	return Type_Light(techno, techno->IsIronCurtained() ? techno->GetEffectTintIntensity(light) : light);
}

ObjectClass * Anim_Building(AnimClass const * anim, ObjectClass * found)
{
	if (!In_Series() || anim == nullptr) {
		return found;
	}
	auto const owns = [anim](BuildingClass const * building) {
		for (AnimClass const * const own : building->Anims) {
			if (own == anim) {
				return true;
			}
		}
		return false;
	};
	// Most stand on their own building.
	if (found != nullptr && found->WhatAmI() == AbstractType::Building && owns(static_cast<BuildingClass const *>(found))) {
		return found;
	}
	for (int i = 0; i < BuildingClass::Array.Count; ++i) {
		BuildingClass * const building = BuildingClass::Array.Items[i];
		if (building != nullptr && owns(building)) {
			return building;
		}
	}
	return found;
}

bool Lunar_Fixes(CCINIClass * ini)
{
	return In_Series() && ini != nullptr && ini->ReadBool("General", "ApplyLunarFixes", false);
}

int Infantry_Anim_Light(AnimClass const * anim, int light)
{
	if (!In_Series() || anim == nullptr || anim->Type == nullptr || anim->Type->MakeInfantry == -1) {
		return light;
	}
	CoordStruct render{};
	anim->GetRenderCoords(&render);
	CellStruct const cell{static_cast<short>((render.X + ((render.X >> 31) & 0xFF)) >> 8),
		static_cast<short>((render.Y + ((render.Y >> 31) & 0xFF)) >> 8)};
	return static_cast<short>(MapClass::Instance.GetCellAt(cell)->Intensity_Normal);
}

bool Warp_Died(FootClass const * foot)
{
	return In_Series() && foot != nullptr && (!foot->IsAlive || foot->InLimbo);
}

bool Tracker_Square(AircraftTrackerClass * tracker, CellStruct centre, int range)
{
	if (!In_Series() || tracker == nullptr) {
		return false;
	}
	auto const clamp = [](int value) {
		return static_cast<short>(value < -32768 ? -32768 : value > 32767 ? 32767 : value);
	};
	int const low = tracker->GetVectorIndex(CellStruct{clamp(centre.X - range), clamp(centre.Y - range)});
	int const high = tracker->GetVectorIndex(CellStruct{clamp(centre.X + range), clamp(centre.Y + range)});
	for (int row = low / 20; row <= high / 20; ++row) {
		for (int column = low % 20; column <= high % 20; ++column) {
			tracker->AppendList(column + row * 20);
		}
	}
	return true;
}

bool Jumpjet_Ground_Tilt(JumpjetLocomotionClass const * locomotor)
{
	return In_Series() && locomotor != nullptr && locomotor->State == JumpjetLocomotionClass::Grounded;
}

int Trailer_Height(float z, int stock)
{
	return In_Series() ? FPU::Ftol(static_cast<double>(z)) : stock;
}

bool Sonic_Checked()
{
	return In_Series();
}

int Sonic_Size(WaveClass const * wave, int x, int y, int row)
{
	long long const offset = static_cast<long long>(x) - wave->WaveStartMiddle.X - y;
	long long const across = offset < 0 ? -offset : offset;
	long long const down = row < 0 ? -static_cast<long long>(row) : row;
	long long distance;
	if (across < 300 && down < 300) {
		distance = static_cast<unsigned short>(WaveClass::DistanceTable[down][across]);
	} else {
		// The table's way: the root of x * x + y * y, truncated.
		distance = FPU::Ftol(Math::sqrt(static_cast<double>(across * across + down * down)));
	}
	long long const index = distance + static_cast<unsigned>(wave->WaveEC);
	int size;
	if (index >= 0 && index < 500) {
		size = WaveClass::SineTable[index];
	} else {
		// The table's way: sin(i / 8) * 12 + 0.49, truncated.
		double const angle = FPU::Chop_Multiply(static_cast<double>(index), 0.125);
		size = FPU::Ftol(FPU::Chop_Add(FPU::Chop_Multiply(Math::sin(angle), 12.0), 0.49));
	}
	size = size < 0 ? -size : size;
	return size > 12 ? 12 : size;
}

int Speed_Read(INIClass * ini, char const * section, int speed)
{
	if (!In_Series()) {
		// gamemd's: a whole percentage.
		int percent = ini->ReadInteger(section, "Speed", -1);
		if (percent == -1) {
			return speed;
		}
		if (percent >= 100) {
			percent = 100;
		}
		if (percent <= 0) {
			percent = 0;
		}
		int const whole = percent * 256 / 100;
		return whole < 0xFF ? whole : 0xFF;
	}
	char text[64];
	if (ini->ReadString(section, "Speed", "", text, sizeof(text)) <= 0) {
		return speed;
	}
	// The number the text starts with (none: 0, as gamemd's whole number).
	double percent = std::strtod(text, nullptr);
	if (percent == -1.0) {
		return speed;
	}
	if (percent >= 100.0) {
		percent = 100.0;
	}
	if (!(percent > 0.0)) {
		percent = 0.0;
	}
	int const internal = FPU::Ftol(FPU::Chop_Divide(FPU::Chop_Multiply(percent, 256.0), 100.0));
	return internal < 0xFF ? internal : 0xFF;
}

bool Observer_Watching()
{
	return In_Series() && HouseClass::Observer != nullptr && HouseClass::CurrentPlayer == HouseClass::Observer;
}

bool Observer_House(HouseClass const * house)
{
	return In_Series() && house != nullptr && house == HouseClass::Observer;
}

bool Campaign_Allies()
{
	return In_Series();
}

bool Bib_Hidden(BuildingClass const * building)
{
	return In_Series() && building != nullptr && !building->ActuallyPlacedOnMap;
}

void Team_Boarded(FootClass * transport)
{
	if (!In_Series() || transport == nullptr) {
		return;
	}
	TechnoTypeClass const * const type = transport->GetTechnoType();
	if (type == nullptr) {
		return;
	}
	FootClass * aboardLongest = nullptr;
	for (ObjectClass * node = transport->Passengers.FirstPassenger; node != nullptr; node = node->NextObject) {
		if ((node->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Foot)) == 0) {
			break;
		}
		FootClass * const passenger = static_cast<FootClass *>(node);
		if (type->OpenTopped) {
			transport->EnteredOpenTopped(passenger);
		}
		passenger->Transporter = transport;
		aboardLongest = passenger;
	}
	if (type->Gunner && aboardLongest != nullptr) {
		transport->ReceiveGunner(aboardLongest);
	}
}

int Undeploy_Speed(BuildingClass const * building, int speedType)
{
	UnitTypeClass const * const vessel = Undeployed_Vessel(building);
	return vessel != nullptr ? vessel->SpeedType : speedType;
}

int Undeploy_Zone(BuildingClass const * building, int zone)
{
	UnitTypeClass const * const vessel = Undeployed_Vessel(building);
	return vessel != nullptr ? vessel->MovementZone : zone;
}

bool Naval_Apart(HouseClass const * house)
{
	return In_Series() && house != nullptr;
}

int Naval_Pick(HouseClass const * house)
{
	auto const found = navalPicks.find(house);
	return found != navalPicks.end() ? found->second : -1;
}

void Set_Naval_Pick(HouseClass const * house, int index)
{
	if (index < 0) {
		navalPicks.erase(house);
		return;
	}
	navalPicks[house] = index;
}

void Pick_Mode(int mode)
{
	pickMode = mode;
}

bool Pick_Skips(TechnoTypeClass const * type)
{
	if (pickMode < 0 || type == nullptr || type->WhatAmI() != AbstractType::UnitType) {
		return false;
	}
	return pickMode == 0 ? type->Naval : !type->Naval;
}

TechnoTypeClass * Naval_Producing(HouseClass const * house, BuildingClass const * factory, TechnoTypeClass * type)
{
	if (!Naval_Apart(house) || factory == nullptr || factory->Type == nullptr
		|| factory->Type->Factory != AbstractType::UnitType || !factory->Type->Naval) {
		return type;
	}
	int const naval = Naval_Pick(house);
	if (naval < 0 || naval >= UnitTypeClass::Array.Count) {
		return type;
	}
	return UnitTypeClass::Array.Items[naval];
}

bool Naval_Done(HouseClass const * house, ObjectClass const * object)
{
	if (!Naval_Apart(house) || object == nullptr || object->WhatAmI() != AbstractType::Unit) {
		return false;
	}
	UnitTypeClass const * const type = static_cast<UnitClass const *>(object)->Type;
	if (type == nullptr || !type->Naval || house->ProducingUnitTypeIndex == type->ArrayIndex) {
		return false;
	}
	navalPicks.erase(house);
	return true;
}

bool Naval_Stuck(HouseClass * house)
{
	if (!Naval_Apart(house)) {
		return false;
	}
	int const naval = Naval_Pick(house);
	if (naval < 0 || naval >= UnitTypeClass::Array.Count) {
		return false;
	}
	return UnitTypeClass::Array.Items[naval]->FindFactory(true, true, true, house) == nullptr;
}

bool May_Stand(InfantryClass const * infantry, int land)
{
	if (!In_Series() || infantry == nullptr || infantry->Type == nullptr) {
		return false;
	}
	int const speedType = infantry->Type->SpeedType;
	if (speedType == 4) { // Winged
		return true;
	}
	if (speedType < 0 || speedType >= 8) {
		return false;
	}
	return GroundType::Array[land].Cost[speedType] != 0.0f;
}

int Suicide_Damage(TechnoClass const * techno, int strength)
{
	if (!In_Series() || techno == nullptr || techno->Health <= strength) {
		return strength;
	}
	return techno->Health;
}

bool Wrong_Ground(ObjectClass const * object, CellStruct const & cell)
{
	if (!In_Series() || object == nullptr || object->WhatAmI() != AbstractType::Unit) {
		return false;
	}
	UnitTypeClass const * const type = static_cast<UnitClass const *>(object)->Type;
	if (type == nullptr || !type->Naval) {
		return false;
	}
	CellClass const * const there = MapClass::Instance.GetCellAt(cell);
	return !there->IsClearToMove(type->SpeedType, true, true, -1, static_cast<MovementZone>(type->MovementZone), -1, false);
}

void Follow_Start()
{
	followIndex.clear();
	followMade.clear();
}

void Follow_Index(int line, int index)
{
	if (line < 0) {
		return;
	}
	if (followIndex.size() <= static_cast<std::size_t>(line)) {
		followIndex.resize(static_cast<std::size_t>(line) + 1, -1);
	}
	followIndex[static_cast<std::size_t>(line)] = index;
}

void Follow_Made(int line, UnitClass * unit)
{
	if (line < 0) {
		return;
	}
	if (followMade.size() <= static_cast<std::size_t>(line)) {
		followMade.resize(static_cast<std::size_t>(line) + 1, nullptr);
	}
	followMade[static_cast<std::size_t>(line)] = unit;
}

bool Link_Followers()
{
	if (!In_Series()) {
		Follow_Start();
		return false;
	}
	for (std::size_t line = 0; line < followMade.size(); ++line) {
		UnitClass * const unit = followMade[line];
		if (unit == nullptr) {
			continue;
		}
		int const index = line < followIndex.size() ? followIndex[line] : -1;
		UnitClass * const follower = index >= 0 && static_cast<std::size_t>(index) < followMade.size()
			? followMade[static_cast<std::size_t>(index)]
			: nullptr;
		unit->FollowerCar = follower;
		if (follower != nullptr) {
			follower->IsFollowerCar = true;
		}
	}
	Follow_Start();
	return true;
}

void Own_Bolt(TechnoClass * techno, EBolt * bolt, int weaponIndex)
{
	if (!In_Series() || techno == nullptr || bolt == nullptr || techno->WhatAmI() != AbstractType::Unit
		|| !techno->IsAlive) {
		return;
	}
	UnitClass * const unit = static_cast<UnitClass *>(techno);
	if (unit->ElectricBolt == bolt || bolt->Owner != nullptr) {
		return; // gamemd's own
	}
	bolt->SetOwner(unit, weaponIndex);
	if (bolt->Owner == unit) {
		moreBolts[bolt] = unit;
	}
}

void Bolt_Gone(EBolt * bolt)
{
	if (moreBolts.empty()) {
		return;
	}
	auto const found = moreBolts.find(bolt);
	if (found != moreBolts.end()) {
		moreBolts.erase(found);
		bolt->Owner = nullptr;
	}
}

void Drop_Bolts(UnitClass const * unit)
{
	for (auto at = moreBolts.begin(); at != moreBolts.end();) {
		if (at->second == unit) {
			at->first->Owner = nullptr;
			at = moreBolts.erase(at);
		} else {
			++at;
		}
	}
}

unsigned Healer_Air(TechnoClass * techno, unsigned threat)
{
	if (!In_Series() || techno == nullptr || (threat & 0x4000u) == 0) {
		return threat;
	}
	for (int i = 0; i < 2; ++i) {
		WeaponStruct const * const slot = techno->GetWeapon(i);
		WeaponTypeClass const * const weapon = slot != nullptr ? slot->WeaponType : nullptr;
		if (weapon != nullptr && weapon->Damage < 0 && weapon->Projectile != nullptr && weapon->Projectile->AA) {
			return threat | 4u;
		}
	}
	return threat;
}

bool Allied_Air(unsigned threat)
{
	return In_Series() && (threat & 0x4004u) == 0x4004u;
}

int Free_Unit_Speed(UnitClass const * unit)
{
	if (!In_Series() || unit == nullptr || unit->Type == nullptr) {
		return 2; // Wheel
	}
	return unit->Type->SpeedType;
}

bool Held_In_Buildup(BuildingClass const * building)
{
	return In_Series() && building != nullptr && building->Type != nullptr
		&& building->Type->Factory != AbstractType::None && building->GetCurrentMission() == Mission::Construction;
}

void Sensors_Off(FootClass const * foot, CellStruct * cell)
{
	if (!In_Series() || foot == nullptr || cell == nullptr) {
		return;
	}
	auto const found = sensorsOn.find(foot);
	if (found != sensorsOn.end()) {
		*cell = found->second;
		sensorsOn.erase(found);
	}
}

namespace {

CellClass * cursorCell = nullptr;
std::vector<ObjectClass *> cursorFirst;
std::vector<ObjectClass *> cursorAlt;
// Cursor_Marks: the vehicle's cell and its locomotor's head-to cell, with
// their occupation bits (ground, bridge) as they were before the lift.
struct MarkedCell
{
	CellClass * Cell = nullptr;
	unsigned Ground = 0;
	unsigned Deck = 0;
};
MarkedCell cursorMarks[2];

void Note_Order(ObjectClass * head, std::vector<ObjectClass *> & order)
{
	order.clear();
	for (ObjectClass * object = head; object != nullptr && order.size() < 1024; object = object->NextObject) {
		order.push_back(object);
	}
}

// The list again in the noted order, when it holds the same objects.
void Put_Order(ObjectClass *& head, std::vector<ObjectClass *> const & order)
{
	std::vector<ObjectClass *> now;
	Note_Order(head, now);
	if (now.size() != order.size() || !std::is_permutation(now.begin(), now.end(), order.begin()) || now == order) {
		return;
	}
	head = order.empty() ? nullptr : order.front();
	for (std::size_t i = 0; i < order.size(); ++i) {
		order[i]->NextObject = i + 1 < order.size() ? order[i + 1] : nullptr;
	}
}

} // namespace

void Unpiggybacked(ObjectClass * object, ILocomotion * restored)
{
	if (!In_Series() || object == nullptr || restored == nullptr) {
		return;
	}
	TechnoClass * const techno = AbstractClass::AsTechno(object);
	if (techno == nullptr || techno->Deactivated) {
		return;
	}
	if (techno->Owner != nullptr && techno->Owner->IonSensitivesShouldBeOffline() && restored->Is_Ion_Sensitive()) {
		return;
	}
	restored->Power_On();
}

void Cursor_Marks(UnitClass * unit, bool before)
{
	if (!In_Series() || unit == nullptr) {
		return;
	}
	if (before) {
		CoordStruct const head = unit->Locomotor != nullptr ? unit->Locomotor->Head_To_Coord() : unit->Location; // ILocomotion slot 6
		CoordStruct const at[2] = {unit->Location, head};
		for (int i = 0; i < 2; ++i) {
			CellClass * const cell = MapClass::Instance.GetTargetCell(Point2D{at[i].X, at[i].Y});
			cursorMarks[i] = MarkedCell{cell, cell != nullptr ? cell->OccupationFlags : 0u,
				cell != nullptr ? cell->AltOccupationFlags : 0u};
		}
		return;
	}
	// The head-to cell first, then the vehicle's (the same cell twice holds
	// the same bits).
	for (int i = 1; i >= 0; --i) {
		if (cursorMarks[i].Cell != nullptr) {
			cursorMarks[i].Cell->OccupationFlags = cursorMarks[i].Ground;
			cursorMarks[i].Cell->AltOccupationFlags = cursorMarks[i].Deck;
		}
		cursorMarks[i] = MarkedCell{};
	}
}

void Cursor_Lift(UnitClass * unit, bool before)
{
	if (!In_Series() || unit == nullptr) {
		return;
	}
	if (before) {
		cursorCell = MapClass::Instance.GetTargetCell(Point2D{unit->Location.X, unit->Location.Y});
		Note_Order(cursorCell->FirstObject, cursorFirst);
		Note_Order(cursorCell->AltObject, cursorAlt);
		return;
	}
	if (cursorCell != nullptr) {
		Put_Order(cursorCell->FirstObject, cursorFirst);
		Put_Order(cursorCell->AltObject, cursorAlt);
		cursorCell = nullptr;
	}
}

void Sort_Layers()
{
	if (!In_Series()) {
		return;
	}
	for (int layer = 0; layer < 5; ++layer) {
		if (layer != static_cast<int>(Layer::Ground)) {
			LayerArray[layer].Sort();
		}
	}
}

bool Text_Hidden(AbstractClass const * object)
{
	if (!In_Series() || object == nullptr
		|| (object->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Techno)) == 0) {
		return false;
	}
	return static_cast<TechnoClass const *>(object)->VisualCharacter(0, nullptr) == 5;
}

bool Shield_Spared(TechnoClass const * techno, ObjectClass const * attacker, int damage, bool ignoreDefenses)
{
	if (!In_Series() || techno == nullptr || ignoreDefenses || damage <= 0) {
		return false;
	}
	TechnoTypeClass const * const type = techno->GetTechnoType();
	if (type == nullptr) {
		return false;
	}
	if (type->Immune) {
		return true;
	}
	if (!type->TypeImmune || attacker == nullptr
		|| (attacker->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Techno)) == 0) {
		return false;
	}
	TechnoClass const * const source = static_cast<TechnoClass const *>(attacker);
	return source->GetTechnoType() == type && source->Owner == techno->Owner;
}

void Captured_Power(BuildingClass * building)
{
	if (!In_Series() || building == nullptr || building->Type == nullptr || !building->IsAlive || building->InLimbo
		|| (!building->Type->Powered && !building->Type->PoweredSpecial)) {
		return;
	}
	Mission const mission = building->GetCurrentMission();
	bool const online = building->IsPowerOnline() && mission != Mission::Construction && mission != Mission::Selling;
	building->UpdatePowerState();
	building->WasOnline = online;
}

void Reset_Fixes()
{
	campaignRedeploy = -1;
	repairBaseNodes = false;
	houseRepairs.clear();
	sellable.clear();
	sensorsOn.clear();
	for (auto const & bolt : moreBolts) {
		bolt.first->Owner = nullptr;
	}
	moreBolts.clear();
	Follow_Start();
	navalPicks.clear();
	pickMode = -1;
	tunnelSpeed = 19.0;
	tunnelDepth = -256;
	tunnelSpeeds.clear();
	tunnelDepths.clear();
}

} // namespace Delta4
} // namespace Library
