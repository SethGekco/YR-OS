#pragma once

#include "audio/audiocontroller.h"
#include "runtime/timer.h"
#include "runtime/vectorclass.h"
#include "techno/technoclass.h"

enum class FacingType : char;
class AbstractClass;
class BuildingClass;
class BuildingTypeClass;
template<class T> class IndexClass;
class LocomotionClass;
struct ILocomotion;
struct Matrix3D;
struct SHPStruct;
struct VoxelCacheStruct;
struct VoxelStruct;
class ParasiteClass;
struct PathFinderData;
class TeamClass;
struct WaypointClass;

// A game object that moves: units, infantry, aircraft (YRpp FootClass.h),
// a TechnoClass (0x520 bytes) followed by the movement state, 0x6C0 bytes
// in all. Only the fields the converted functions touch are declared, with
// their original offsets. The vtable (0x7E8C94, 341 slots) adds 32 to
// TechnoClass's 309; the slots declared are those converted or frontier
// code calls. A slot whose body is not converted is pure here (docs/PLAN.md,
// wave 4a).
class FootClass : public TechnoClass
{
public:
	// A foot of `owner`: TechnoClass's constructor, then the movement state
	// cleared (no planning path, tunnel or mega mission, full speed
	// multiplier, frozen still, the path and sight timers started at the
	// current frame with nothing left, ten path waits), the move sound's
	// handle constructed; the object joins FootClass::Array and the list of
	// those told when a team goes away, and carries AbstractFlag::Foot.
	explicit FootClass(HouseClass * owner = nullptr);

	// Slot 8 (+0x20): during a game a foot in a team is taken out of it
	// (TeamClass::LiberateMember); it leaves FootClass::Array and the list
	// of those told about teams; its own parasite half is deleted; the
	// cell a jumpjet occupied forgets it (when it still names this
	// object); the move sound stops looping and its handle is destroyed;
	// the locomotor is released; then TechnoClass's destructor.
	~FootClass() override;

	// Slot 54 (+0xD8): TechnoClass's Unlimbo, then the locomotor is told
	// (ILocomotion slot 20) and switched off when the owner's ion-storm
	// rule says so and the locomotor is ion sensitive, else switched on;
	// the owner discovers the object (slot 102); the path is forgotten;
	// each of the eight cells around counts one more occupied neighbour;
	// on the ground LastMapCoords takes the cell, while in the air a type
	// ConsideredAircraft joins the aircraft tracker; the type's
	// ThreatAvoidanceCoefficient is copied; and a type with SensorsSight
	// lays its sensors out (slot 314). Without a locomotor the executable
	// raises E_POINTER; FIX FootUnlimboNoLocomotor in the body skips those
	// calls (the locomotor counting as not ion sensitive).
	bool Unlimbo(CoordStruct const & coords, DirType facing) override;

	// Slot 28 (+0x70): TechnoClass's answer, unless the middle of `cell`
	// (on the floor there, raised by the bridge height over a bridge head)
	// is shrouded and that answer is something: then Move for a
	// MoveToShroud type inside the usable map (PatrolWaypoint stays), else
	// NoMove.
	int MouseOverCell(CellStruct const * cell, bool checkFog, bool ignoreForce) const override;

	// Slot 29 (+0x74): TechnoClass's answer, unless the object's position
	// (on the floor there, raised over a bridge head) is shrouded, that
	// answer is something and the game is a campaign: then Move for a
	// MoveToShroud type, else NoMove.
	int MouseOverObject(ObjectClass const * object, bool ignoreForce) const override;

	// Slot 81 (+0x144): the player clicked `target` with the foot
	// selected, `action` its MouseOverObject answer (foot/footclick.cpp).
	// Nothing (false) while Berzerk, or while a DirectRockerLinkedUnit
	// holds a type that is not Pushy. Then by action (YRpp's names), each
	// order a ClickedMission (slot 222) and the answer true:
	//   GuardArea      (needs IsActive and IsControllable) Sabotage of an
	//                  enemy building for a C4 infantry or a techno with
	//                  the C4 ability, else Area_Guard of the object;
	//   Self_Deploy, AreaAttack, DetonateAll  Unload;
	//   Detonate       a Detonate event of the attached bomb's owner;
	//   Attack, IvanBomb, AttackMoveTar, Demolish, Airstrike  (needs
	//                  IsActive) Attack of the object;
	//   Enter          (needs IsControllable and a techno) Enter;
	//   Capture, Repair, Sabotage  (needs IsControllable) Capture, Eaten,
	//                  Sabotage;
	//   AttackSupport  Area_Guard of itself when weapon 0 heals, else
	//                  Guard;
	//   PatrolWaypoint, NoIvanBomb  false;
	//   NoMove, Move, AttackMoveNav  (NoMove: not at a shrouded object
	//                  for a type that may not MoveToShroud; then needs
	//                  IsControllable) a Move: a subterranean type
	//                  (unless the rules allow shrouded subterranean
	//                  moves) or an aircraft clicking into the shroud
	//                  orders nothing; a lifted foot (in the air,
	//                  subterranean, a JumpJet infantry, an aircraft)
	//                  given NoMove goes to the nearest place around the
	//                  object in any zone (NearByLocation; burrowable for
	//                  a subterranean type below the ground); otherwise
	//                  the object is the destination when its cell is in
	//                  the usable area and the foot is lifted, or the cell
	//                  is in sight, the action not NoMove, no force-move
	//                  key held by an infantry and the cell in the foot's
	//                  zone; else the nearest place around it in the
	//                  foot's zone. A destination other than the object
	//                  passes the object's cell as the nearest cell;
	//   any other      true, nothing ordered.
	// The Enter, Capture, Repair, Sabotage and Move orders carry their
	// destination in the cell parameter. As in the executable, a null
	// object is read through (its position, its kind); FIX
	// FootClickNoObject in the body orders no Move for it (false) and
	// takes it as no building for the GuardArea sabotage.
	bool ObjectClickedAction(int action, ObjectClass * target, bool unknown) override;

	// Slot 80 (+0x140): the player clicked `cell` with the foot selected
	// (foot/footclick.cpp). `action` is not read: the foot asks its own
	// MouseOverCell (slot 28, no fog check, `unknown` as ignoreForce).
	// Nothing (false) while Berzerk, while a DirectRockerLinkedUnit holds
	// a type that is not Pushy, or outside the usable map unless the
	// answer is NoMove. Then by action (YRpp's names), each order a
	// ClickedMission (slot 222) and the answer true:
	//   PatrolWaypoint  (needs IsControllable) Patrol to the cell
	//                   FindMoveCell gives (used as it is);
	//   GuardArea       (needs IsActive or IsEngineer, and
	//                   IsControllable) Area_Guard of the cell;
	//   Harvest         Harvest at the cell;
	//   Move, AttackMoveNav  the MoveFlash animation at the cell when
	//                   MoveFeedback is on (in a network game this
	//                   computer's alone, its type's YSortAdjust left at
	//                   -5000), then as NoMove;
	//   NoMove          Move to the cell FindMoveCell gives, `cell2`'s
	//                   cell as the nearest cell; false when it gives
	//                   none;
	//   Attack, AttackMoveTar  Attack of a live veinhole monster on the
	//                   cell, else of the cell;
	//   Capture, Enter  (needs IsControllable) Capture, Enter;
	//   Sabotage        Sabotage;
	//   EnterTunnel     Move to the cell beyond the far end of the cell's
	//                   tube (the far end's ExitFace turned around);
	//   any other       true, nothing ordered.
	// The Move, Harvest, Capture, Enter, Sabotage and Patrol orders carry
	// the cell in the cell parameter. As in the executable, a cell or exit
	// without a tube is read through; FIX FootClickNoTube in the body
	// orders no EnterTunnel move then, and FIX FootClickNoFlash makes no
	// flash without a MoveFlash type.
	bool CellClickedAction(int action, CellStruct * cell, CellStruct * cell2, bool unknown) override;

	// (?) The cell a click on `cell` sends the foot to, into `result`
	// (Ghidra's FUN_004DE1D0, named by behavior). Jumpjet_NoCell when the
	// cell is shrouded (on the floor there) for a type that may not
	// MoveToShroud. Otherwise, with the foot's MovementZone (Subterrannean
	// as Normal, Fly as Infantry while HouseClass::
	// IonSensitivesShouldBeOffline): a lifted foot (in the air,
	// subterranean, a JumpJet infantry outside an ion storm, an aircraft)
	// whose MouseOverCell (`checkFog`) answers NoMove gets the nearest
	// place in any zone (burrowable for a subterranean type below the
	// ground); the cell itself when it is in the usable area and in sight
	// and the foot is lifted, a Teleporter not answering NoMove, or the
	// cell in the foot's zone; else the nearest place in the foot's zone
	// (NearByLocation, Jumpjet_NoCell when there is none). Returns
	// `result`.
	CellStruct * FindMoveCell(CellStruct * result, CellStruct const * cell, bool checkFog) const;

	// Slot 53 (+0xD4): a foot on the map with a type counts one occupied
	// neighbour less on each of the eight cells around LastMapCoords (a
	// byte that wraps); outside scenario setup it stops moving (slot
	// 320); the locomotor takes the object off the cells' occupation
	// (ILocomotion slot 39, MarkType::Up) and goes into limbo (slot 44);
	// the move sound ends; a type with SensorsSight takes its sensors off
	// (slot 315 with Jumpjet_NoCell); a foot whose last flight cell (slot
	// 189) is not Jumpjet_NoCell leaves the aircraft tracker. Then
	// TechnoClass's body. Pure with a definition: UnitClass's own body
	// (0x7440B0) is not converted; InfantryClass's (0x51DF10) calls this
	// one and AircraftClass's vtable names it directly.
	bool Limbo() override = 0;

	// Slot 91 (+0x16C). A Sonic warhead makes a parasite inside the foot
	// leave (ParasiteClass::ExitUnit), the attacker dropping its target; a
	// hit above the parasite type's SuppressionThreshold (not by the
	// parasite) suppresses it for twice the damage less the threshold;
	// healing (negative damage) suppresses it for 50 frames and makes it
	// leave. Then TechnoClass's body; PostMortem is answered at once. A
	// team member that was affected tells its team (TeamClass::TookDamage).
	// Otherwise, damaged but alive, a foot on a mission that takes no
	// threat (MissionControl NoThreat, not Zombie) hit by someone goes
	// idle (slot 289). The answer is TechnoClass's.
	DamageState ReceiveDamage(int * damage, int distance, WarheadTypeClass * warhead, ObjectClass * attacker,
		bool ignoreDefenses, bool preventPassengerEscape, HouseClass * attackingHouse) override;

	// Slot 27 (+0x6C), also Unit's and Aircraft's entry: the shape drawn.
	// A disguised foot of a house not allied to the current player, on a
	// cell whose disguise sensors do not count the player, shows its
	// disguise's image (GetDisguise false); one the player does not see
	// clearly (slot 272) its disguise against allies (GetDisguise true);
	// otherwise ObjectClass's (its type's image).
	SHPStruct * GetImage() const override;

	// Slot 21 (+0x54), also Infantry's and Unit's entry: a jump thunk to
	// ObjectClass's body (0x5F6B90).
	bool IsInAir() const override;

	// Slot 23 (+0x5C), YRpp Update (AI): one logic frame of a foot
	// (foot/footupdate.cpp); the Unit, Infantry and Aircraft bodies call
	// it first. TechnoClass's frame (a death ends this one too); every
	// RadApplicationDelay frames a foot on the ground and the map that is
	// not ImmuneToRadiation takes its cell's level times RadLevelFactor as
	// RadSiteWarhead damage (a death ends the frame); a BalloonHover type
	// joins the playfield once its cell is in the usable area; a moving
	// foot in the air of a house allied with the player renews its sight
	// every 15 frames (slots 291 and 290, then RevealArea3); every 16th
	// frame in the air its cell's tag hears EnteredOrOverflownBy (0x3B);
	// the locomotor runs (not while sinking, falling, held by a rocker
	// that is not Pushy, or in limbo; a death ends the frame) and
	// WalkedFramesSoFar counts walk frames (WalkRate) and idle ones
	// (IdleRate, or every frame for a lifted DeployToLand type); the move
	// sound starts, lingers 3 frames and ends; the falling, sinking and
	// crashing sounds play as those states start; every 64th frame a foot
	// without a destination on flat ground under another cell's picture
	// scatters; a piggy-back locomotor whose ride may end hands back the
	// one beneath; EnterQueued unless phasing in; and the parasite inside
	// runs its frame. As in the executable, a missing locomotor raises
	// E_POINTER where it is asked whether it moves, a RadApplicationDelay
	// or WalkRate of 0 divides by zero, a failed piggyback query other
	// than E_NOINTERFACE raises, and a parasite without its own half is
	// called through; FIX FootUpdateNoLocomotor, FootUpdateZeroRate,
	// FootUpdatePiggyQuery and FootUpdateParasiteHalf in the body count it
	// as not moving, never due, go on without it and skip the call.
	void Update() override;

	// Slot 245 (+0x3D4), also Aircraft's and Infantry's entry: the
	// sensors (a type with SensorsSight) come off the foot's cell, then
	// TechnoClass's body, always told to announce (`announce` is not read).
	// When the owner changed, a human player's new foot leaves its team and
	// one not in the air remembers its cell (LastMapCoords). The sensors go
	// back on either way. The answer is TechnoClass's.
	bool SetOwningHouse(HouseClass * house, bool announce) override;

	// Slot 309 (+0x4D4): a gunner boarded. Nothing here.
	// gamemd 0x4DE750 FootClass::ReceiveGunner(FootClass *)
	virtual void ReceiveGunner(FootClass * gunner) { (void)gunner; }

	// Slot 105 (+0x1A4): follows planning path `pathIndex` of the player's
	// house from its waypoint `waypointIndex` on: both are stored and the
	// waypoint's cell becomes WaypointCell; -1 for the path forgets all
	// three. The nearby-cell delta is cleared either way. The path and the
	// waypoint are not checked (a missing one is read through a null
	// pointer; FIX PlanningPathMissing gives the cell (0, 0)).
	void AssignPlanningPath(int pathIndex, signed char waypointIndex) override;

	// (?) Carries the foot's order out at a waypoint of the player's
	// planning paths, as if the player had clicked there: the path and
	// index of `waypoint` are stored (HouseClass::GetPlanningWaypointProperties)
	// and its cell becomes WaypointCell. With a techno first in the
	// waypoint's cell the foot clicks it (ObjectClickedAction with its
	// MouseOverObject action, the nearby-cell delta cleared) when it is an
	// enemy and the action is not 1, 2, 7 or 8, or when it is a friendly
	// building that repairs a damaged non-infantry foot or reloads a foot
	// short of ammunition and the action is not 7 or 8. Otherwise the cell
	// is clicked: the nearest free cell around the waypoint (NearByLocation,
	// a 1x1 block on the same level, bridges allowed) gives a new delta
	// when there is a techno there; the cell at the waypoint plus the delta
	// is clicked (CellClickedAction with the waypoint's MouseOverCell
	// action; WaypointCell becomes that cell) when its action is the
	// waypoint's (or the delta is fresh), nothing occupies it, the zones of
	// the waypoint, that cell and the foot's destination are one and, for
	// an old delta, the path from it to the waypoint is no longer than the
	// delta's larger axis plus 3 (5 at most); else the waypoint's own cell
	// is clicked and the delta cleared. MoveFeedback is off during the
	// clicks (and back on after when it was on). A null waypoint, or a
	// click that answers false, forgets the path, the index, the delta and
	// WaypointCell. The answer is the click's. unknown_bool_43A is set
	// meanwhile when unknown_bool_430 is. Named by behavior.
	bool ClickWaypoint(WaypointClass const * waypoint);

	// Slot 205 (+0x334), YRpp ProceedToNextPlanningWaypoint (TechnoClass's
	// entry, 0x459DE0, is `ret`): on a planning path (PlanningPathIdx not
	// -1) the current player's path clicks the waypoint after
	// WaypointIndex (ClickWaypoint). As in the executable, a missing path
	// is called into; FIX FootNextNoPath in the body does nothing then.
	void ProceedToNextPlanningWaypoint() override;

	// Slot 162 (+0x288): TechnoClass's answer, but a CloakStop type is not
	// cloakable while its locomotor says it is moving now.
	bool IsCloakable() const override;

	// Slots 177 and 179 (+0x2C4, +0x2CC), YRpp's names. Whether `target`
	// can be reached: the cell centre (height 0) of where a unit heading
	// for it should go (its slot 19) is asked of slot 179.
	bool IsInSameZoneAs(AbstractClass * target) override;
	// FootClass's body (also the Unit, Infantry and Aircraft entry):
	// whether the type's MovementZone lets the object get from the cell
	// it is heading for (its own slot 19) to the cell of `coords`
	// (MapClass::AreCellsInSameZone, with the object's bridge state, the
	// destination's bridge-head flag and slot 200). A type without a
	// zone (-1) always can; the "no cell" cell (Jumpjet_NoCell) never.
	bool IsInSameZoneAsCoords(CoordStruct const & coords) override;

	// Slot 200 (+0x320), YRpp vt_entry_320: whether the object may leave
	// the map: never one that is not on the playfield (IsInPlayfield);
	// otherwise a train (the type's IsTrain), a spawned object, one on
	// the Retreat mission, or a member of a team that is moving off the
	// map (TeamClass::IsMovingOffMap).
	bool vt_entry_320() const override;

	// Slot 310 (+0x4D8): a gunner left. Nothing here.
	// gamemd 0x4DE760 FootClass::RemoveGunner(FootClass *)
	virtual void RemoveGunner(FootClass * gunner) { (void)gunner; }

	// Slot 311 (+0x4DC), YRpp's name: whether the object is on its way off
	// the map. Not one outside the playfield (IsInPlayfield), nor one whose
	// team is not moving off the map (TeamClass::IsMovingOffMap); a train
	// (the type's IsTrain) with a destination inside the usable area
	// (MapClass::IsWithinUsableArea of its position) is not either. Unit
	// and Infantry share this body; AircraftClass has its own.
	virtual bool IsLeavingMap() const;

	// Slot 312 (+0x4E0), YRpp's name. True for an object without a first
	// weapon slot, a type with TechLevel -1, one that DeploysInto a
	// building, or one no faster than Speed 13.
	virtual bool vt_entry_4E0() const;

	// Slot 313 (+0x4E4). YRpp: CanDeployNow.
	// gamemd 0x41C060 FootClass::CanDeployNow() const
	virtual bool CanDeployNow() const { return false; }

	// Slots 314 and 315 (+0x4E8, +0x4EC), YRpp's names: count the
	// object's sensors, for its owner, on (and off) every cell less than
	// the type's SensorsSight cells from `cell` (the cell of its own
	// position, slot 18, when `cell` is the zero cell): a square of
	// offsets -range .. range - 1 in X and Y, of which those inside the
	// circle are taken. Every unit, infantry and aircraft standing on
	// such a cell is told (TechnoClass::Sensed, slot 264), and a building
	// there that is not the player's and is not drawn the normal way
	// (slot 26) is flagged for redrawing. RemoveSensorsAt leaves a cell
	// alone that the owner does not sense. tests/fakes.h keeps recording
	// fakes; the bodies are tested by their qualified names.
	virtual void AddSensorsAt(CellStruct cell);
	virtual void RemoveSensorsAt(CellStruct cell);

	// Slot 26 (+0x68): the locomotor's visual character (ILocomotion slot
	// 13, handed `specificOwner`) when there is a locomotor and it answers
	// something other than normal (0); otherwise TechnoClass's.
	int VisualCharacter(short specificOwner, HouseClass * whoIsAsking) const override;

	// Slot 238 (+0x3B8), YRpp's name: a foot of the player at this computer
	// that was not Spawned (its type's flag) shows a UnitLost radar event
	// (7) on its cell (slot 110) and, when the event was made, EVA says
	// "EVA_UnitLost". `killer` is not read.
	void Destroyed(ObjectClass * killer) override;

	// Slot 19 (+0x4C): where something heading for this foot should go. A
	// foot in a tunnel (TubeIndex 0 or more): the centre of its tube's
	// exit cell at height 0. Otherwise where the locomotor heads
	// (ILocomotion slot 6, Head_To_Coord), or the foot's own position
	// (slot 18) when that is the zero coordinate (0x8B3DA8). `docker` is
	// not read. Without a locomotor the executable raises E_POINTER; FIX
	// FootHeadNoLocomotor in the body answers the foot's own position. The
	// Unit, Infantry and Aircraft vtables hold this body.
	CoordStruct * GetDestination(CoordStruct * result, TechnoClass * docker) const override;

	// YRpp sub_4DA020: copies `*cell` into `*result` and answers `result`;
	// `this` is not read.
	CellStruct * sub_4DA020(CellStruct * result, CellStruct const * cell) const;

	// (?) Named by behavior: a cell this foot could enter (its slot 107
	// answering 0) on a ring `nearest` up to (not including) `farthest`
	// cells around `to`. The facing from `from` toward `to` (the x87 atan2
	// of the cell differences) rounded to eight directions, turned three
	// eighths clockwise, says where on each ring the search starts: that
	// many steps out from `to` that way. From there a diagonal start walks
	// twice the ring's size three eighths further round; a straight one
	// walks the ring's size a quarter round, then the ring's size back the
	// way it came out, each step tested. The first cell that answers is
	// put in `result`; when none does, the zero cell (0x8B3B48). Answers
	// `result`.
	CellStruct * FindCellPast(CellStruct * result, CellStruct const * from, CellStruct const * to, int nearest,
		int farthest) const;

	// (?) Named by behavior: what sending this foot against `attacker`
	// is worth to a base under attack (TechnoClass::BaseIsAttacked). 0
	// for no attacker; minus its threat (slot 176) when it targets the
	// attacker already (that much of the attacker's threat is met); 0 when
	// it targets an armed techno (slot 171), belongs to a team that is not
	// a base defense, harvests, or poses no threat. Otherwise its threat
	// times 1,024, divided (when the attacker is out of its weapon 0's
	// range, slot 90) by the frames it needs to close the gap at its
	// type's Speed (slot 227; a Speed of 0 or 1, or a negative one,
	// counts as 1), the time and the answer each at least 1.
	int ValueAgainst(TechnoClass * attacker) const;

	// YRpp sub_4E0080: whether the foot has been ordered into the nearest
	// bio reactor, battle bunker or neutral building (ShouldEnterAbsorber,
	// ShouldEnterOccupiable or ShouldGarrisonStructure).
	bool sub_4E0080() const;

	// Slot 47 (+0xBC): a foot in a tunnel (TubeIndex 0 or more) is on no
	// bridge; otherwise ObjectClass's answer.
	bool IsOnBridge(TechnoClass * docker) const override;

	// Slot 48 (+0xC0).
	// gamemd 0x41C070 FootClass::IsStandingStill() const
	bool IsStandingStill() const override { return FrozenStill; }

	// Slot 126 (+0x1F8): when TechnoClass brings the suspended mission (and
	// the last target) back, LastDestination is the destination again
	// (SetDestination, slot 288, with true).
	bool Mission_Revert() override;

	// Slot 125 (+0x1F4): the destination is kept as LastDestination, then
	// TechnoClass's body (which keeps the target the same way) and the new
	// destination set (SetDestination, slot 288, with true).
	void Override_Mission(Mission mission, AbstractClass * target, AbstractClass * destination) override;

	// Slots 189 and 190 (+0x2F4, +0x2F8): the field at +0x560.
	// gamemd 0x41C150 FootClass::GetLastFlightMapCoords(CellStruct *) const
	CellStruct * GetLastFlightMapCoords(CellStruct * result) const override
	{
		*result = LastFlightMapCoords;
		return result;
	}
	// gamemd 0x41C160 FootClass::SetLastFlightMapCoords(CellStruct)
	void SetLastFlightMapCoords(CellStruct cell) override { LastFlightMapCoords = cell; }

	// Slot 30 (+0x78), also the Unit and Infantry vtables' entry: the
	// layer the locomotor says the object is in (ILocomotion slot 29).
	// Without a locomotor the executable raises a COM error (E_POINTER);
	// FIX FootLayerNoLocomotor in the body answers Ground then.
	Layer InWhichLayer() const override;

	// Slot 69 (+0x114): draws nothing (`ret 8`). AircraftClass's and
	// InfantryClass's bodies (0x4144B0, 0x518F90) call it directly.
	// gamemd 0x4DB250 FootClass::DrawIt(Point2D const *, RectangleStruct const *) const
	void DrawIt(Point2D const * location, RectangleStruct const * bounds) const override
	{
		(void)location;
		(void)bounds;
	}

	// (?) The voxel shadow at `location` moved by the locomotor's shadow
	// point (ILocomotion slot 12): TechnoClass::DrawVoxelShadow with the
	// other arguments as given, when there is a locomotor and it says the
	// object has a shadow (Is_To_Have_Shadow, slot 8); else nothing. Named
	// by behavior (foot/footshadow.cpp); AircraftClass::DrawIt calls it.
	void DrawLocomotorShadow(VoxelStruct const * voxel, int section, int key, IndexClass<VoxelCacheStruct *> * cache,
		RectangleStruct const * bounds, Point2D const * location, Matrix3D const * matrix, bool draw,
		Surface * surface, Point2D point);

	// Slot 73 (+0x124), shared with the Unit, Infantry and Aircraft
	// vtables: Change does nothing and answers true; otherwise TechnoClass's
	// Mark decides, and an object in the ground layer is then taken out of
	// its cell's object chain (Up) or put into it (Down, ChangeRedraw)
	// through MapClass::RemoveContentAt / AddContentAt.
	bool Mark(MarkType mark) override;

	// Slot 78 (+0x138): never while a magnetron holds it; otherwise
	// ObjectClass's answer.
	bool CanBeSelected() const override;

	// Slot 287 (+0x47C), YRpp TechnoClass::vt_entry_47C: stores the word
	// AbortMotion clears (YRpp unknown_5A0). MERGE: TechnoClass does not
	// declare the slot yet, so this is a plain method.
	// gamemd 0x4D94A0 FootClass::vt_entry_47C(AbstractClass *) (?)
	void vt_entry_47C(AbstractClass * value) override { unknown_5A0 = value; }

	// Slot 316 (+0x4F0), YRpp vt_entry_4F0: the position to aim at, a copy
	// of GetTargetCoords (slot 41).
	virtual CoordStruct * vt_entry_4F0(CoordStruct * result);

	// Slot 85 (+0x154); also Unit and Aircraft's entry: an Organic type
	// takes damage of its type's Strength from the rules' C4Warhead (slot
	// 91, no attacker, defences counted) and is not shielded. Otherwise a
	// parasite inside is suppressed for 50 frames and ejected
	// (ParasiteClass::ExitUnit), the paralysis timer is started with 0,
	// and TechnoClass's body shields the object.
	void IronCurtain(int duration, HouseClass * source, bool forceShield) override;

	// Slot 38 (+0x98): a vehicle or aircraft whose first radio link is a
	// UnitRepair building less than 0x80 leptons away (3D, Math::sqrt,
	// chopped) may be sold; otherwise ObjectClass's answer (no).
	// As in the executable, an empty first link is asked its kind when
	// another link is held; FIX FootSoldNoLink in the body takes it as no
	// building.
	bool CanBeSold() const override;

	// Slot 104 (+0x1A0): with `control` set: for an owner the player
	// controls the "EVA_UnitSold" voice and the rules' SellSound (panning
	// 0x2000, full volume); the owner is paid the refund (slot 175); the
	// object is stunned (slot 232), taken off the map (slot 53) and gone
	// (slot 62). Nothing without `control`.
	void Sell(int control) override;

	// Slot 109 (+0x1B4): ObjectClass's body, between Mark Up and Mark
	// Down (slot 73) for an object on the map; when the position changed
	// an OpenTopped type moves its passengers along
	// (UpdatePassengerCoords).
	void SetLocation(CoordStruct const & coords) override;

	// Slot 140 (+0x230): by MissionStatus: 0 heads for an edge cell
	// unless there is a destination already (then 1): the cell on the
	// owner's starting edge nearest the team's waypoint (when the foot is
	// in a team whose type has one), else the one with no place to start
	// from, for the type's SpeedType with the reachability check, the
	// foot's own cell as the fallback (MapClass::PickCellOnEdge); the
	// destination is set to it (slot 288) and MissionStatus becomes 1. At
	// 1 without a destination it falls back to 0. The delay is the
	// mission's rate in frames plus 0-2. Quirk kept: without a team the
	// zero cell is compared with Jumpjet_NoCell.
	int Mission_Retreat() override;

	// Slot 267 (+0x42C): out of the Attack mission, the centre (slot 22)
	// of unknown_5A0 or else of the destination; while attacking, or with
	// neither, TechnoClass's answer.
	CoordStruct * GetAttackCoordinates(CoordStruct * result) const override;

	// Slot 297 (+0x4A4): the mission byte of the event, signed; anything
	// but AttackMove clears the mega mission (slot 298) and is answered
	// as it is. An AttackMove for a foot that cannot attack on the move
	// (slot 304) is Attack with a target in the event, else Move. For one
	// that can: the mega mission becomes AttackMove with no held target,
	// and the event's destination (MegaDestination, answer Move) or else
	// its target (MegaTarget, answer Attack) is stored; with neither the
	// mega mission is cleared again and AttackMove answered.
	Mission RespondMegaEventMission(EventClass * respondTo) override;

	// Slot 307 (+0x4CC): an attack-move looks for a fight on the way. A
	// held target still within reach (slot 237) or, without a mega
	// destination, a mega target within reach ends it. Otherwise the held
	// target is dropped (written, not slot 242) and a target is looked
	// for around the foot (slot 231, threat 1): when one is found the
	// Attack mission is queued at once (slot 122) and held; without a
	// mega destination and nothing found the mega target becomes the
	// target again.
	void UpdateAttackMove() override;

	// (?) Takes the next destination from the queue when the foot has
	// none: it becomes the destination (slot 288), leaves the front of
	// the queue and, when the queue loops (NavQueueLoops), goes to its
	// back. Named by behavior.
	void NextNavigation();

	// (?) The foot rides a drop pod: a DropPod locomotor
	// ({4A582745-9839-11D1-B709-00A024DDAFD1}, 0x7E9A70) is made (context
	// 7), linked to the foot, carries the foot's locomotor piggyback
	// (IPiggyback slot 3) and becomes its locomotor. A failed creation
	// other than E_NOINTERFACE, and then a missing locomotor or IPiggyback,
	// raise a COM error (0x7DC720, ComSupport::Issue_Error) as in the
	// executable. No caller in the executable reaches it. Named by
	// behavior.
	void RideDropPod();

	// Slot 101 (+0x194); also InfantryClass's entry. QueryOnBuilding (35)
	// answers AnswerPositive when the building on the foot's cell
	// (MapClass::GetTargetCell of its position, CellClass::GetBuilding) is
	// `from`, AnswerNegative otherwise. RequestRepair: AnswerNegative while
	// the foot has a destination. NotifyLeave: a destination that is the
	// first radio contact is dropped (slot 288, with true); a sleeping foot
	// queues Guard and starts it when ready (slot 128), one entering
	// queues Guard; without unknown_bool_6AF and a destination it scatters
	// (slot 93, the zero coordinate, both flags). QueryMoving: `data` gets
	// the destination; AnswerNegative while it has one and the locomotor
	// moves, else AnswerPositive. RequestMoveTo (18): AnswerAwaiting (20)
	// when `data` stands on the foot's cell (slot 110); otherwise a
	// guarding foot with nothing queued queues Move, a queued Enter starts
	// when ready, the destination becomes `data` (slot 288, with true) and
	// UpdateTimer restarts at 0 frames (its Clock word takes a stack word,
	// left here); AnswerPositive. QueryWantEnter (17): while entering
	// (current or queued) TechnoClass's answer is asked and dropped and
	// the answer is AnswerPositive. Everything else, and the cases that
	// fall through, answer what TechnoClass's body answers.
	RadioCommand ReceiveCommand(TechnoClass * from, RadioCommand command, AbstractClass *& data) override;

	// Slot 232 (+0x3A0); also Unit, Infantry and Aircraft's entry: drops
	// the destination (slot 288, with true) and the next step of the path,
	// stops the locomotor (slot 320), then TechnoClass's body.
	void Stun() override;

	// Slot 247 (+0x3DC); also Unit, Infantry and Aircraft's entry. False,
	// with nothing done, for an object on the ground (GetHeight, slot 114,
	// not above 0). A living one first raises its tag's events 0x26 (with
	// a killer) and 0x29 (twice with a killer, the second naming it),
	// registers its destruction by the killer (slot 56) and, unless a
	// magnetron holds it, loses all its health; it answers true at once
	// when one of those killed it. Then it is crashing (IsCrashing),
	// unlinks its radio contact (slot 157 with NotifyUnlink), is stunned
	// (slot 232) and kills its passengers; a non-infantry object (outside
	// the scenario's start) rocks: sideways 0.1 + 0.15 x a random
	// fraction, to a random side, forwards 0.1 x another; and pointers to
	// it are announced expired. True.
	bool Crash(ObjectClass * killer) override;

	// Slot 55 (+0xDC); also Unit, Infantry and Aircraft's entry. Going
	// for good (`permanently`), the foot leaves its team (outside scenario
	// setup) and unlinks its radio contact (slot 157, NotifyUnlink);
	// otherwise it unlinks only a first link that is not allied to its
	// owner. Then ObjectClass's body (not TechnoClass's).
	void Disappear(bool permanently) override;

	// Slot 62 (+0xF8); also Unit, Infantry and Aircraft's entry: a mind
	// controller frees what it controls, a magnetron lets its victim go
	// (setting no target), the foot leaves its team; then ObjectClass's
	// body.
	void UnInit() override;

	// Slot 241 (+0x3C4), also Aircraft's entry: TechnoClass's search, but
	// a foot whose scan is limited (IsScanLimited) asks for ground threats
	// (bit 0) instead of air ones (bit 1), and loses the limit when nothing
	// was found. (UnitClass's own entry is 0x743190; InfantryClass's
	// 0x51E140 calls this one.)
	AbstractClass * GreatestThreat(unsigned threat, CoordStruct * coords, bool onlyTargetHouseEnemy) override;

	// Slots 207 and 208 (+0x33C, +0x340). Also Unit, Infantry and
	// Aircraft's entries.
	bool EnterGrinder() override;
	bool EnterBioReactor() override;

	// Slots 209 to 211 (+0x344 to +0x34C). Also Unit, Infantry and
	// Aircraft's entries. EnterTankBunker: an object that may enter a
	// bunker (TechnoClass::CanEnterBunker) heads for the owner's nearest
	// tank bunker (House +0xC8, walked from the last) with no radio
	// contact and nobody inside: the destination (slot 288), a RequestLink
	// to it (slot 158) and Enter queued (slot 122). EnterBattleBunker: the
	// owner's nearest occupiable building (House +0xE0) that takes this
	// object (BuildingClass::CanBeOccupiedBy, with it as infantry, else
	// with null; asked only for one nearer than the best so far) raises
	// ShouldEnterOccupiable and, unless it is the destination already on
	// the Capture mission, becomes the destination with Capture queued;
	// none clears the flag. GarrisonStructure: the same over every
	// building (BuildingClass::Array, each asked first) with
	// ShouldGarrisonStructure. False when nothing was found. The nearest
	// counts as in EnterGrinder (EnterBattleBunker adds the squares in the
	// order x, y, z; the others x, z, y).
	bool EnterTankBunker() override;
	bool EnterBattleBunker() override;
	bool GarrisonStructure() override;

	// Slot 288 (+0x480): the foot heads for `destination` (null: stops).
	// unknown_5A0 is cleared first. A foot held by a magnetron, riding
	// open-topped or in a bunker takes no destination (null it does).
	// Holding a magnetron's victim, the victim is let go first; a
	// magnetron's victim told to stop is dropped by it (falling, landing).
	// With a destination its fire particles end, a hover locomotor's
	// path-delay timer that has run out is set to one frame, and the
	// locomotor moves to the destination's coordinates for this foot
	// (slot 19), unless the flag at +0x6AC was set, which is cleared
	// instead. Without one the locomotor stops, except for an aircraft
	// attacking (or about to) with a target. Then IsWaitingBlockagePath is
	// cleared, the blockage timer runs the rules' BlockagePathDelay and
	// the path-delay timer is restarted at 0. `unknown` is not read.
	// Without a locomotor the executable raises a COM error (E_POINTER);
	// FIX FootDestinationNoLocomotor in the body skips the locomotor.
	void SetDestination(AbstractClass * destination, bool unknown) override;

	// Slot 289 (+0x484), wave 16b. Once only: false at once while
	// unknown_bool_6B3 is set, and the call sets it. TechnoClass's body
	// (0x709A40), then a scatter asked for (ShouldScatterInNextIdle) is
	// made (slot 93, from the zero coordinate 0x8B3DA8, ignoring the
	// mission). A locomotor riding piggyback that may stop does (the one on
	// top is released, the one underneath comes back: IPiggyback slots 5
	// and 4). Then, in order: with entries in unknown_abstract_array_588
	// the foot heads for the first (slot 288) and it leaves the list: true.
	// Unless patrolling with a MissionStatus, a foot on the current
	// player's planning path PlanningPathIdx takes the waypoint after its
	// WaypointIndex (ClickWaypoint) when the second argument is set
	// (TechnoClass's body does not read it). When the piggyback stopped:
	// true. A soldier with an ArchiveTarget and no SlaveOwner that does not
	// stand in the archive's cell heads for it (slot 288 with true), first
	// queueing Move and dropping the archive unless area-guarding. Last
	// the speed is set to 0 (slot 337): false.
	// As in the executable, a COM failure of the piggyback query other
	// than E_NOINTERFACE is raised (0x7DC720), and a planning path that was
	// never made is called through; FIX FootIdlePiggyQuery in the body
	// does not use the piggyback then, FIX FootIdleNoPath skips the path.
	bool EnterIdleMode(bool initial, bool unused) override;

	// Slot 292 (+0x490), also Unit, Infantry and Aircraft's entry: puts
	// the foot at `coord` (facing `facing`) whatever stands on its cell.
	// The technos there are taken off (Limbo) one by one; something that
	// is no techno, or a building, ends it: those taken off go back where
	// they stood and the answer is false. When the foot cannot be put
	// down it is removed (UnInit) and the others go back; otherwise each
	// taken off looks for a free cell near its own (as its type moves)
	// and stands on its centre, the last taken off first. One that cannot
	// be put down anywhere is removed.
	bool ForceCreate(CoordStruct & coord, unsigned facing) override;

	// Slot 317 (+0x4F4), YRpp's name: a hunting foot forgets its target and
	// destination (named by behavior: it ends a hunt).
	virtual void vt_entry_4F4();

	// Slot 318 (+0x4F8), YRpp's name (not const: InfantryClass's body
	// changes the locomotor).
	// gamemd 0x41C080 FootClass::vt_entry_4F8()
	virtual bool vt_entry_4F8() { return false; }

	// Slot 229 (+0x394; YRpp: EnterAsPassenger): `passenger` boards
	// (TechnoClass::AddPassenger: the passengers list and the boarding
	// sound); a Gunner type with exactly one passenger after it calls
	// ReceiveGunner (slot 309) with it. Every foot class keeps this entry.
	void AddPassenger(FootClass * passenger) override;

	// `passenger` leaves the passengers list (PassengersClass::
	// RemovePassenger); a non-null one plays the type's
	// LeaveTransportSound at the transport's Location when it has one (not
	// -1); a Gunner type left with no passenger calls RemoveGunner (slot
	// 310) with it, null included. (YRpp declares a FootClass * answer: the
	// executable leaves whatever the last call returned.)
	void RemovePassenger(FootClass * passenger);

	// Three wake animations (Rules Wake) around `coords`: each a random
	// offset of -180..180 leptons along the object's facing and -64..64
	// across it (PrimaryFacing turned into an angle and rotated through
	// the x87), at the coordinates' height, looping once with flags 0x600.
	void CreateWakes(CoordStruct coords);

	// Slot 319 (+0x4FC): tells the locomotor to head for `coords`; whether
	// it is then moving.
	virtual bool MoveTo(CoordStruct const * coords);

	// Slot 320 (+0x500): tells the locomotor to stop.
	virtual void StopMoving();

	// Slot 321 (+0x504): with neither destination nor target, enters idle
	// mode (slot 289, not `initial`) and answers what that says; false
	// otherwise. The second argument is false only for a foot on the Enter
	// mission whose first radio contact is a UnitRepair building.
	virtual bool TryEnterIdle();

	// Slot 322 (+0x508), YRpp's name: warps the object to `coords` the
	// way the chronosphere does: a teleport locomotor piggy-backs the one
	// it has, the object is immobilized and heads for the cell. Refused
	// (false) for an object in the air, iron-curtained, already
	// immobilized, or warping out or in. A unit stops its old locomotor
	// on a track first. A bridge head's cell raises the coordinates by a
	// bridge's height. AircraftClass and UnitClass share this body;
	// InfantryClass has its own.
	virtual bool ChronoWarpTo(CoordStruct coords);

	// Slot 323 (+0x50C), YRpp Draw_A_SHP: TechnoClass::DrawObject
	// (0x705E00) with the same sixteen arguments.
	virtual void Draw_A_SHP(SHPStruct * shape, int frame, Point2D const * location, RectangleStruct const * bounds,
		int unknown5, int unknown6, int zAdjust, int zGradient, bool zWrite, int brightness, int tint,
		SHPStruct * zShape, int zFrame, int zOffsetX, int zOffsetY, unsigned removeFlags);

	// Slot 324 (+0x510), YRpp Draw_A_VXL: TechnoClass::DrawVoxel (0x706640)
	// at `location` moved by the locomotor's draw point (ILocomotion slot
	// 11) when there is a locomotor, with copies of the location and the
	// matrix; the last two arguments are handed on swapped.
	virtual void Draw_A_VXL(VoxelStruct const * voxel, int frame, int key, IndexClass<VoxelCacheStruct *> * cache,
		RectangleStruct const * bounds, Point2D const * location, Matrix3D const * matrix, int intensity, int tint,
		int unknown10);

	// Slots 325..328 (+0x514..+0x520). Nothing here; InfantryClass
	// overrides them.
	// gamemd 0x41C0F0 FootClass::GoBerzerk()
	virtual void GoBerzerk() {}
	// gamemd 0x41C100 FootClass::Panic()
	virtual void Panic() {}
	// gamemd 0x41C110 FootClass::UnPanic()
	virtual void UnPanic() {}
	// gamemd 0x41C120 FootClass::PlayIdleAnim(int)
	virtual void PlayIdleAnim(int animNumber) { (void)animNumber; }

	// Slot 136 (+0x220), shared with no other foot class (Unit, Infantry
	// and Aircraft have their own; AircraftClass's calls this one). A foot
	// in a bunker queues Guard at once (1). One ordered into a bio reactor,
	// a battle bunker or a neutral building goes (slots 208, 210, 211) and
	// answers the mission's Rate x 900 frames. Otherwise: a computer
	// player's foot without a destination whose archive target is the
	// first of its navigation queue heads there (slot 288) and drops it
	// from the queue (back on its end when the queue loops). A computer
	// player's foot guarding a cell that holds an allied building (not a
	// harvester) archives instead the free cell near it that NearByLocation
	// finds (track speed, the zone of the foot's own cell, 1 x 1, bridges
	// allowed). A harvester queues Harvest, moves on (slot 123) and answers
	// 2 to 11 frames. A slave miner calls its slaves in (0x6B0CC0). With no
	// archive target and nothing queued the foot archives its own cell.
	// A computer player's infantry that plants C4 (type or veterancy)
	// queues Sabotage (1) against a building target. Then, with an archive
	// target: a foot more than its guard range x 1.1 (slot 199; Rules
	// GuardModeStray when it guards a foot) from it, not firing and going
	// nowhere, drops its target and heads back; without a target it looks
	// for one around the archive target (slot 231 with threat 2) when it
	// may, answering 1 when it found one, else asks for an idle action
	// (slot 286); with a target it closes in (slot 335). Without a target,
	// a foot whose secondary weapon's warhead is ElectricAssault attacks
	// the first Overpowerable building of its own house beside it. The
	// answer: Rate x 900 (twice that for an aircraft) plus 1 to 5, a sixth
	// of it when the foot has a target, is CloseRange infantry or has a
	// primary weapon of at most two cells' Range, and stands 282 to 768
	// leptons from the target (the game's square root, truncated).
	int Mission_AreaGuard() override;

	// Slot 133 (+0x214), MissionClass::Mission_Capture: a foot whose target
	// is a building and that goes nowhere is sent there when it is a
	// soldier that plants C4 (type or veterancy), is an Engineer, Occupier,
	// Assaulter or Infiltrate type. Still going nowhere, it enters idle
	// mode (slot 289 with false, true) and scatters off a building it
	// stands in. A computer player's foot (not an Occupier soldier)
	// without a target drops its target and destination and queues Hunt.
	// The answer: Rate x 900 plus 0 to 2. (Infantry and aircraft use this
	// body too; MERGE: so does UnitClass's vtable.)
	int Mission_Capture() override;

	// Slot 134 (+0x218), Mission_Eaten; also Unit, Infantry and Aircraft's
	// entry. Capture's first half: a foot with a building target and no
	// destination heads for it (slot 288) when it is a soldier that plants
	// C4 (the type or ability 14) or an Engineer; still going nowhere, it
	// enters idle mode (slot 289 with false, true) and scatters off a
	// building it stands in. The answer: Rate x 900 plus 0 to 2.
	int Mission_Eaten() override;

	// Slot 132 (+0x210), Mission_Attack; UnitClass's entry (0x7447A0) is a
	// jump to it. A HoverAttack type on the ground heads for a place near
	// itself (TechnoClass::NearbyLocation). A foot told to look (+0x68E)
	// takes the greatest threat (slot 241, threat 1) around its Location
	// as its target (slot 242) and stops looking. With a target it
	// approaches it (slot 335, false), else it enters idle mode (slot
	// 289, false, true). The answer: Rate x 900 plus 0 to 2, halved when
	// the foot has a target, is CloseRange infantry or has a primary
	// weapon of at most two cells' Range, and stands 281.6 to 768 leptons
	// from the target across the ground (the game's square root,
	// truncated). (MERGE: AircraftClass's own is 0x417FE0.)
	int Mission_Attack() override;

	// Slot 139 (+0x22C), Mission_Move: a foot with no destination whose
	// locomotor has stopped and that has nothing queued enters idle mode
	// (slot 289 with false, true) and answers 1; otherwise Rate x 900 plus
	// 0 to 2. Without a locomotor the executable raises a COM error
	// (E_POINTER); FIX FootMissionMoveNoLocomotor in the body counts it as
	// stopped. (UnitClass's own is 0x740A90,
	// AircraftClass's 0x4166C0.)
	int Mission_Move() override;

	// Slot 144 (+0x240), Mission_Enter, also the Unit and Infantry
	// vtables' entry: the partner is the first radio contact, else the
	// ArchiveTarget when it is a techno. Without one: unless someone is
	// queued to enter this foot (TechnoClass::ApproachQueued), a foot whose
	// Destination is not a unit or an aircraft enters idle mode (slot 289
	// with false, true); the queued mission is started (slot 123) either
	// way. With one it is asked for loading (RequestLoading, slot 158):
	// granted, or the foot tethered (IsTether), a foot with no Destination
	// and entries at +0x588 lets a piggy-back locomotor that may end do so
	// (IPiggyback slots 5 and 4) and heads for the first entry (slot 288
	// with false), which leaves the list; with a Destination (or nothing
	// queued) a Teleporter type heads for its Destination afresh (cleared,
	// with unknown_5A0, then slot 288 with true). Refused: NotifyUnlink to
	// the first link (slot 157) and idle mode. The answer: Rate x 900 plus
	// 0 to 2. (AircraftClass's own is 0x419C80.)
	int Mission_Enter() override;

	// Slot 143 (+0x23C), Mission_Unload: the vtable holds a jump thunk to
	// MissionClass's body (450).
	int Mission_Unload() override;

	// Slot 138 (+0x228), Mission_Hunt. A type that is not StupidHunt
	// looks for a target around its Location (slot 231, threat 0); with
	// one, a soldier that is an Engineer (and plants no C4) heads for it
	// (slot 288) and queues Capture; one that plants C4 (the type or
	// ability 14) heads for a building target and queues Sabotage; a
	// VehicleThief heads for it and queues Capture; each of those three
	// moves on to the queued mission when ready (slots 128, 123). Any
	// other soldier drops its destination and approaches the target (slot
	// 335, false), as does a foot that is no soldier. Without a target (or
	// for a StupidHunt type) a computer player's foot in a campaign heads
	// for the base centre of the player at this computer
	// (HouseClass::GetBaseCenter; nothing for the "no cell"), its slaves
	// told to guard first, and queues Move at once; otherwise it updates
	// its idle action (slot 286). The answer: Rate x 900 plus 0 to 2.
	// (MERGE: UnitClass's own is 0x73EFC0.)
	int Mission_Hunt() override;

	// Slot 135 (+0x21C), MissionClass::Mission_Guard: an ordered-in foot
	// enters (bio reactor, battle bunker, garrison) and answers Rate x 900.
	// Otherwise without a target an ElectricAssault foot charges an
	// Overpowerable building of its own house beside it, any other asks
	// for an idle action (slot 286); with one, a HoverAttack type on the
	// ground heads for a place near itself (TechnoClass::NearbyLocation).
	// A computer player's soldier that plants C4 queues Sabotage against a
	// building target. The answer: the rearm frames left while rearming,
	// 0 for a DistributedFire type with current targets, else Rate x 900
	// plus 0 to 2. (InfantryClass's own, 0x51F620, falls back on this
	// body; AircraftClass's is 0x41A5C0, UnitClass's 0x740810.)
	int Mission_Guard() override;

	// Slot 150 (+0x258), MissionClass::Mission_Rescue: in step 0 a foot
	// with a target closes in (slot 335). Otherwise the archive target
	// (the foot's own cell when there is none) is the place: the greatest
	// threat around it (slot 241) is taken on when it is nearer to it than
	// 1.5 guard ranges (slot 199), which answers 1; else step 1 begins:
	// the destination is where the owner sends the foot
	// (HouseClass::WhereToGo; none for the "no cell") and the archive
	// target is cleared. In step 1, arrived, the foot drops the archive
	// target and goes back to area guard. The answer: Rate x 900 plus 0
	// to 2. (Unit, infantry and aircraft use this body.)
	int Mission_Rescue() override;

	// Slot 151 (+0x25C), MissionClass::Mission_Patrol (also InfantryClass's
	// entry; UnitClass's is 0x740B10). unknown_bool_430 is set first. The
	// reach is the guard range (slot 199 with 2) in cells plus 6; a threat
	// (slot 241 with 2, an object) counts when the foot is close enough
	// to fire at it (slot 234) or a path to its cell is shorter than the
	// reach (AStarClass::AttemptPath, from the patrol point: unknown_5DC,
	// a cell). Step 0, a threat near the foot's own place: the patrol
	// point is the foot's cell (GetCellAgain), or for a foot off a bridge
	// on a bridge-head cell the nearest cell around it (NearByLocation: no
	// cell answers 60); the archive target becomes the last queued entry
	// of unknown_abstract_array_588, else the destination, else the patrol
	// point; the destination is cleared, the threat targeted and step 1
	// begins. No threat: a foot still on its way waits, else it idles
	// (slot 289) in step 3. Step 1: an engineer drops an allied
	// building that is above ConditionRed; a target within reach is
	// approached (slot 335), and a foot left without one goes back to
	// the archive target (step 0, 45 answered). With no target a new
	// threat near the patrol point is taken on (1 answered); otherwise,
	// in step 2, the target is dropped and the foot heads for the patrol
	// point or the archive target, whichever its path reaches sooner (1;
	// with no archive target it idles in step 3). Step 2: a threat near
	// the patrol point is taken on (step 1); with none, once arrived, the
	// foot returns to the archive target (step 0) or idles (step 3). Step
	// 3: a new destination restarts at step 0 (1). Otherwise Rate x 900
	// plus 0 to 2.
	int Mission_Patrol() override;

	// Slot 99 (+0x18C), the body AircraftClass's vtable names (UnitClass
	// and InfantryClass call it from their own). For `how` 2 (come into a
	// cell): the flags at +0x6B0 and +0x6B2 drop; a type with SensorsSight
	// takes its sensors off the last cell and puts them around the empty
	// cell (quirk kept, see the definition); a foot that has a last cell
	// moves its threat when the threat index changes, and its count in the
	// eight neighbours' BlockedNeighbours, to the new cell, which becomes
	// LastMapCoords. A cloaked foot next to an unallied techno with
	// Sensors (or veteran ability 12) is revealed. A foot hunting,
	// guarding an area, attacking or rescuing that has its target (a
	// foot) in range, with nothing queued at +0x588, drops its
	// destination and path. The cell's tag hears events 1 and 0x3B (and a
	// spy's 0x35 and 0x36) unless the cell is a bridge part the foot is
	// not on; tags on the row and column lines through the cell hear 0x19
	// and 0x1A; every map tag with a zone entry event whose cell shares a
	// zone with the destination hears 0x18. A laser fence (frame below 8)
	// on the cell kills a unit, aircraft or infantry with a C4Warhead hit
	// of all its health; a foot on a bridge whose cell is no bridge head
	// falls (slot 59). A dead one stops there; one outside the usable
	// area leaving the map is removed (slot 62); a selected one of another
	// player standing in shroud is deselected. Then, for any `how`, a foot
	// following a planning path clicks its waypoint again when it moved
	// (or forgets the path when the waypoint is gone), and TechnoClass's
	// body (0x6F5090) follows.
	void UpdatePosition(int how) override;

	// Slot 329 (+0x524), YRpp's name.
	// gamemd 0x4D9C00 FootClass::vt_entry_524() const
	virtual int vt_entry_524() const { return 0; }

	// Slot 330 (+0x528), YRpp's name: the building of `types` to dock at.
	// Each type is asked of FindCloserDockBuilding (slot 331, with
	// `unknown2` and `unknown3` and a distance of -1 to beat); a building
	// it answers replaces the one so far when there is none yet, when it
	// is nearer, when the best distance is still -1, or when it is a
	// primary factory (IsPrimaryFactory). Null when no type gave one. YRpp
	// makes the slot const; AircraftClass's override writes
	// DockNowHeadingTo, so it is not const here. Unit and Infantry share
	// this body.
	virtual BuildingClass * TryNearestDockBuilding(DynamicVectorClass<BuildingTypeClass *> const * types, int unknown2,
		int unknown3);

	// Slot 331 (+0x52C); also Unit, Infantry and Aircraft's entry. Null
	// when the owner has no building of `type` (OwnedBuildingTypes);
	// otherwise the owner's buildings (in order) of that type, not in
	// limbo, with a free radio link for this object (not asked when
	// `unknown3` is 1), reachable (the cell this object heads for and the
	// building's in one zone for its MovementZone; not asked for an
	// aircraft) and answering QueryCanEnter with AnswerPositive (slot
	// 158): one becomes the answer, its squared distance stored in
	// `*distance`, when `*distance` is -1, when it is nearer than
	// `*distance`, or when it is a primary factory. `unknown2` is not read.
	virtual BuildingClass * FindCloserDockBuilding(BuildingTypeClass * type, int unknown2, int unknown3, int * distance) const;

	// Slot 332 (+0x530): FindCloserDockBuilding with no distance to beat.
	virtual BuildingClass * FindNearestDockBuilding(BuildingTypeClass * type, int unknown2, int unknown3) const;

	// Slot 333 (+0x534). FootClass's body is `ret 8`: nothing crushed. The
	// register that carries the answer is left as it was; false here.
	// gamemd 0x41C130 FootClass::TryCrushCell(CellStruct const &, bool)
	virtual bool TryCrushCell(CellStruct const & cell, bool warn) { (void)cell; (void)warn; return false; }

	// Slot 334 (+0x538): the type's Speed (slot 227) times the owner
	// country's speed multiplier for the type times SpeedMultiplier,
	// truncated; times [General] VeteranSpeed for a FASTER veteran,
	// truncated; times SpeedPercentage, truncated; halved (toward zero)
	// for a vehicle carrying a flag. Converted from the disassembly: the
	// pseudocode drops the x87 arithmetic.
	virtual int GetCurrentSpeed() const;

	// Slot 335 (+0x53C), YRpp ApproachTarget; also AircraftClass's entry
	// (foot/footapproach.cpp). With `unknown` the body only answers:
	// nothing is ordered. Null when the locomotor already follows the
	// target or there is none. Out of reach on a Sticky mission, or out of
	// reach for a type that may not approach (CanApproachTarget off,
	// draining, bunkered, in an open-topped transport) unless attacking,
	// area-guarding for a human or hunting for the computer: the target
	// and destination are dropped, null. A DeployToFire vehicle off
	// buildable ground keeps within its distance plus 2 cells. A
	// destination stands unless CanRecalcApproachTarget finds the target
	// moved more than ApproachTargetResetMultiplier ranges from it; a foot
	// on the ground with a destination, or one close enough in the
	// playfield, gets null. A queued destination (+0x588) is taken first
	// and answered. A destroyable cliff is approached through its tile's
	// nearest cell; a building's foundation widens the range. Then spots
	// on rings around the target (from the range less 281.6 for a soldier
	// or 179.2, down by cells while wider than 204.8) at 25 turns from the
	// foot's side: in range, inside the usable area, clear to stand in
	// (vehicles walk the 8 neighbours), with a path of at most 8 cells
	// more than the distance (not asked for an aircraft or jumpjet); the
	// spot's cell is the destination and the answer. A CloseRange type
	// next to its target moves to a soldier spot of its own cell and takes
	// the target's cell. No spot: a HunterSeeker or VehicleThief heads for
	// the target (the answer), anything else drops the target for a cell
	// nearby (null).
	virtual AbstractClass * ApproachTarget(bool unknown);

	// Slot 336 (+0x540), YRpp's name: ret 4. Every foot class has this
	// body. UpdatePathfinding passes a copy of the path it found (YRpp
	// types the parameter as an int).
	// gamemd 0x41C140 FootClass::vt_entry_540(PathFinderData *)
	virtual void vt_entry_540(PathFinderData const * path) { (void)path; }

	// Slot 337 (+0x544): SpeedPercentage clamped to [0, 1] (a NaN gives 0).
	virtual void SetSpeedPercentage(double percentage);

	// Slots 338 and 339 (+0x548, +0x54C), YRpp's names: bare returns.
	// gamemd 0x4DBA30 FootClass::vt_entry_548()
	virtual void vt_entry_548() {}
	// gamemd 0x4DBA40 FootClass::vt_entry_54C()
	virtual void vt_entry_54C() {}

	// Slot 340 (+0x550), YRpp's name; every foot class's entry: whether
	// the object may land on `destination`. False for none, or when the
	// destination's cell is outside the usable area (with the level
	// check). A techno on that cell (CellClass::FindTechnoNearestTo, from
	// the cell's corner): fine when it is this object or its first radio
	// contact; otherwise only when this object's type is Spawned and the
	// other has a spawn manager or a Spawned type. An empty cell must be
	// clear to move into (track speed, nothing ignored, any zone, Normal
	// movement zone, any level, bridges taken), and no other living
	// aircraft on the map may head for the same destination.
	virtual bool IsLandZoneClear(AbstractClass * destination);

	// Slot 270 (+0x438); TechnoClass's own entry (0x459E60) is a bare
	// `ret 8`. With a target or a
	// destination, and `force` or the action line timer
	// (TechnoClass::Timer_B0EA80) still running: a line to the target
	// (from the turret, slot 192 with weapon 0, to the lead aim point,
	// TechnoClass::GetLeadAimCoords) in the mouse palette's colour 8, or
	// else one from Location to the last queued destination (the
	// destination without one; slot 18), raised to the bridge height over
	// a legal bridge-head cell, in colour 3 and dashed as `dashed` says
	// (TechnoClass::DrawActionLine, without a shadow).
	void DrawActionLines(bool force, bool dashed) override;

	// (?) The pulsing line TacticalClass::Render draws for a selected foot
	// the player does not control: from the turret to the lead aim point
	// for a target, else from Location to the destination as
	// DrawActionLines finds it; a 3 x 3 box at each end in the owner's
	// colour, then (when the line crosses DSurface::ViewBounds) a dashed
	// line in that colour moved toward white by a ratio that rises and
	// falls over the first 512 ms of every 1,024 (timeGetTime), the dash
	// phase from the clock too. Named by behavior.
	void DrawPulsingActionLine();

	// Slots of ObjectClass's and TechnoClass's vtables that
	// src/object/objectclass.h and src/techno/technoclass.h do not declare
	// yet; plain methods here (MERGE).
	//
	// Slots 49 and 50 (+0xC4, +0xC8) are TechnoClass's (0x41C010,
	// 0x41C020), kept.
	// Slot 107 (+0x1AC): what the locomotor says of entering `destination`
	// (its Can_Enter_Cell), but only when `alt` is set; 0 otherwise.
	int IsCellOccupied(CellClass * destination, FacingType facing, int level, CellClass * source, bool alt) const override;
	// Slot 108 (+0x1B0), every foot class's entry (`this` is not read):
	// the level step from `source` (null: the cell behind `destination`
	// against `facing`, AdjacentCell[(facing - 4) & 7], looked up even for
	// facing -1) onto `destination`. With facing -1 only a `level` of -1 is
	// filled in, with the destination's Level + 4 when it is a bridge head,
	// and the answer is 0. Otherwise, with both cells: a `level` of -1 is
	// filled in from a bridge-head source (its Level + 4), which answers 7
	// unless the destination has flag 0x200. Then the step (the source's
	// Level for a bridge-head source, else `level`, less the destination's
	// Level): 0 is free unless `level` is known and not the destination's
	// Level (a bridge-head destination with 0x200 and a bridge-head source
	// pass anyway); 1 needs a slope on the lower cell; 4 up (the source
	// four below) needs `level` at the destination's Level and a
	// bridge-head source; 4 down needs a bridge-head destination with
	// 0x200 and sets `flag`; any other step answers 7.
	int vt_entry_1B0(CellClass * destination, FacingType facing, int * level, bool * flag, CellClass * source) const override;
	// Slot 164 (+0x290): in a team.
	// gamemd 0x41C050 FootClass::BelongsToATeam() const
	bool BelongsToATeam() const { return Team != nullptr; }

	// (?) How strongly the path finder steers this one around threats
	// (AStarClass's zone-level search multiplies a zone's threat by it):
	// 1.0 in a team whose type has AvoidThreats, else
	// ThreatAvoidanceCoefficient. Named by behavior.
	double GetThreatAvoidance() const;

	// A path to `destination` (YRpp's name): AStarClass::Instance's
	// FindPath with no step limit and the type's MovementZone, from the
	// cell `pathIndex` facings along PathDirections from the cell of the
	// object's destination (slot 19, cut to cells toward zero), the
	// facings written to `directions` (YRpp types it CellStruct *); null
	// without a buffer. `mode` is the path finder's FindMode. The third
	// and fourth parameters are not read.
	PathFinderData * FindPath(CellStruct * destination, int * directions, int unused3, int unused4, int pathIndex, int mode);
	// A new path to the cell `destination` (YRpp's name). Nothing when the
	// object cannot reach it (slot 179): PathDirections cleared, false.
	// A destination the object would find occupied (slot 107) is first
	// moved to a free cell near it (MapClass::NearByLocation; the object
	// told to go there, slot 288): for an answer of 6 (?) when the object
	// is farther than the team's stray distance ([General] CloseEnough
	// outside a team) and the cell nearer, and a short way leads there
	// (AStarClass::AttemptPath at most the cell distance plus 6); for an
	// answer of 7 when a building stands there; never for a train. The
	// path is then found (FindPath, the object lifted off its cells
	// meanwhile, slot 73) from the first step of PathDirections on when
	// `restart` is 1 (that step kept) or from the object's destination
	// (0, PathDirections cleared), and its facings copied into
	// PathDirections after the kept one, as many as fit. PathDelayTimer
	// starts with no time. A vehicle with follower cars sends each car to
	// the cell one more step behind the destination (against the path's
	// last facing) unless its destination is there already. With a path:
	// CurrentMapCoords is the object's cell, true. Without: the timer runs
	// [General] PathDelay minutes, the object stops (slot 320) and, more
	// than a cell from the destination (or within one when that is a
	// bridge-head cell and the object is not on a bridge), leaves its team, drops destination and target and
	// guards (a human player's) or area-guards, a computer player's in a
	// multiplayer game heading where its house sends it
	// (HouseClass::WhereToGo); false.
	bool UpdatePathfinding(CellStruct destination, int restart, int mode);
	// Slot 187 (+0x2EC): TechnoClass's answer plus the locomotor's
	// Z_Adjust and the largest of the type's fudges that apply here:
	// ZFudgeColumn per bridge tile behind, ZFudgeTunnel at a tunnel mouth,
	// ZFudgeCliff times GetCliffBehind, ZFudgeBridge at a bridge head (0
	// when none applies and the others are negative).
	int GetZAdjustment() const override;
	// Slot 188 (+0x2F0): the locomotor's Z gradient, Ground (2) without one.
	int GetZGradient() const;
	// Slot 224 (+0x380): the paralysis timer still runs.
	bool IsParalyzed() const override;

	// (?) Whether the current mission (slot 97) is Enter. Named by
	// behavior.
	bool IsEntering() const;
	// Slot 298 (+0x4A8): no mega mission, no destination or target for it.
	void ClearMegaMissionData() override;
	// Slots 299..302 (+0x4AC..+0x4B8).
	bool HaveMegaMission() const override;
	bool HaveAttackMoveTarget() const override;
	Mission GetMegaMission() const override;
	// The mega destination's position, else the mega target's, else
	// (-1, -1, -1).
	CoordStruct * GetAttackMoveCoords(CoordStruct * result) const override;
	// (?) The attack-move's object traded for its cell: with a MegaTarget
	// (+0x5CC) MegaDestination becomes the cell under the target's
	// coordinates (slot 18; each over 256 toward zero), else none; the
	// target is dropped either way. Named by behavior; nothing in the
	// executable calls it.
	void Mega_Target_To_Cell();
	// Slot 305 (+0x4C4).
	bool MegaMissionIsAttackMove() const override;
	// Slot 306 (+0x4C8): resumes the mega mission: Move to the mega
	// destination, or Attack on the mega target; with neither, clears it.
	bool ContinueMegaMission() override;
	// Slot 308 (+0x4D0): an attack-move that lost its fight target (or
	// whose foot fell back to Guard) continues; otherwise it is cleared.
	bool RefreshMegaMission() override;

	// Slot 206 (+0x338), YRpp's name: the cell with the most ore value
	// (CellClass::GetContainedTiberiumValue) on the nearest ring around
	// the cell of this foot's position (slot 18) that has an ore cell it
	// may harvest (IsHarvestableCell); rings 1 .. `range` - 1 are walked,
	// each as the top and bottom rows then the left and right columns, X
	// or Y from -ring to ring (corners asked twice; the first of equal
	// values wins). The foot's own cell is the answer when its land is
	// Tiberium (asked of nothing else). Nothing found (or `range` at most
	// 1): Jumpjet_NoCell. `unknown` is not read.
	CellStruct * ScanForTiberium(CellStruct * result, int range, int unknown) const override;

	// (?) A weighted pick of an ore cell (foot/foottiberiumpick.cpp;
	// nothing in the executable calls it): the foot's own cell (slot 18)
	// when its land is Tiberium; otherwise rings 1 .. `range` - 1 around
	// it, each walked as ScanForTiberium walks them (top and bottom rows,
	// left and right columns, i from -ring to ring), every harvestable cell
	// (IsHarvestableCell) that starts a run on its side (the cell before it
	// on the same side was not harvestable) going into a distribution with
	// the weight of its ore value (CellClass::GetContainedTiberiumValue)
	// times 1 / max(1, 3 * ring / the owner's CountResourceGatherers (at
	// least 1)), chopped, at least 1. Then a number from 1 to the total
	// weight (the scenario's Random) picks the item where the running sum
	// of weights first reaches it: its cell's MapCoords. No total, no
	// item, or no cell there: Jumpjet_NoCell. Named by behavior.
	CellStruct * PickTiberiumCell(CellStruct * result, int range) const;

	// (?) Whether this foot may harvest `cell`: it lies in the map's
	// usable area; in a campaign a player's foot does not see it shrouded
	// (its centre at the ground's height); its zone is reached from the
	// cell of where the foot is heading (slot 19, no docker) in the type's
	// MovementZone (MapClass::AreCellsInSameZone, the foot's bridge state
	// from slot 47 as the start's); its land is Tiberium; and slot 107
	// answers 0 for it (no facing, level -1, no source, alt). Named by
	// behavior; ScanForTiberium's test.
	bool IsHarvestableCell(CellStruct const * cell) const;

	// Whether `house` may take this object into a new team: it is the
	// owner's, the object is on the map, in no team, on a mission teams may
	// recruit from (MissionClass::IsRecruitableMission) and marked
	// recruitable (RecruitableA).
	bool CanBeRecruited(HouseClass const * house) const;

	// Drops the destination and the word before it (?); the locomotor is
	// not told.
	void AbortMotion();

	// Empties the queue of destinations.
	void ClearNavigationList();

	// Whether another jumpjet occupies this object's cell. (The name is
	// YRpp's; the answer is true when the cell is taken, quirk kept.)
	bool Jumpjet_LocationClear() const;

	// Records `cell` as the cell this jumpjet occupies, first releasing the
	// old cell's Jumpjet slot when it points here (unless the new cell is
	// the no-cell value).
	void Jumpjet_OccupyCell(CellStruct cell);

	// Takes the first passenger out; when the type has a Gunner and no
	// passenger is left, the gunner is removed (through the vtable).
	FootClass * RemoveFirstPassenger();

	// Appends `target` to the destinations to visit (itself as the target
	// with a queue already started marks the queue as looping instead);
	// then an idle guard that is not inside a weapons factory enters idle
	// mode.
	void QueueNavigationList(AbstractClass * target);

	// With no destination, looks for ore within `range` cells: true when
	// the foot already stands on the cell found; otherwise the cell (when
	// one was found) becomes the destination and the answer is false.
	bool MoveToTiberium(int range, bool unknown);

	// The weeds counterpart of MoveToTiberium: with no destination, looks
	// for weeds below `radius` rings away (SearchForWeeds): false with
	// none; true when the foot already stands on the cell found (the
	// position divided by 256 toward zero); otherwise that cell becomes
	// the destination (slot 288, with true) and the answer is false.
	bool MoveToWeed(int radius);

	// (?) The foot's own cell when IsWeedCell takes it; else rings 1, 2,
	// ... below `radius` around it, each walked from -ring to ring along
	// its top, bottom, left and right sides in turn, until a ring holds
	// one. Quirk kept: the last cell of that ring that qualifies is the
	// answer, not the nearest. None: the zero cell (0x8B3D88).
	CellStruct * SearchForWeeds(CellStruct * result, int radius) const;

	// (?) Whether the cell (`dx`, `dy`) away from `*cell` (16-bit sums) is
	// weeds the foot can go and take: inside the usable area (with its
	// level), which then replaces `*cell` (also when a later test fails);
	// in a campaign not shrouded for a foot of the player's (its centre at
	// the ground's height); in the destination's zone for the type's
	// MovementZone (the destination's bridge flag the foot's own,
	// IsOnBridge); not occupied for the foot (slot 107: facing none, level
	// -1, no source, alt); Weeds land with OverlayData of 0x30 or more.
	bool IsWeedCell(CellStruct * cell, int dx, int dy) const;

	// Slot 5 (+0x14): the locomotor held is released first; TechnoClass's
	// Load; then the two destination lists (a count and that many words,
	// each list constructed anew over what the image held and appended
	// to), the locomotor (OleLoadFromStream for ILocomotion, its answer
	// dropped), unknown_5A0 cleared, nine pointers handed to the swizzle
	// manager (Team, NextTeamMember, Destination, LastDestination,
	// MegaDestination, MegaTarget, unknown_5DC, ParasiteEatingMe,
	// ParasiteImUsing), the move sound's handle made again and its flag
	// and delay cleared, and every list entry swizzled (NavQueue first).
	// A failed read answers its HRESULT at once.
	long OPENYR_SYSTEM_CALL Load(IStream * stream) override;

	// Slot 6 (+0x18): TechnoClass's Save; unknown_abstract_array_588 and
	// NavQueue as a count and their words; then the locomotor asked for
	// IPersistStream and saved with OleSaveToStream (whose answer is
	// dropped; nothing is written without a locomotor). A failed write
	// answers its HRESULT; otherwise 0.
	long OPENYR_SYSTEM_CALL Save(IStream * stream, int clearDirty) override;

	// Slot 10 (+0x28): TechnoClass's body; then the foot forgets `object`
	// wherever it holds it: the team; the parasite inside it (when that
	// one has no health left, or outside a started scenario), whose own
	// parasite half is told about `object` while it lives; the next team
	// member (replaced by the removed one's next); the archive target;
	// LastDestination; Destination (kept for a living object that is not
	// removed when its cell is sensed by the owner, and for an Occupier
	// soldier capturing a living object that is not selling);
	// MegaTarget (MegaDestination becomes its cell) and MegaDestination;
	// and every entry of both lists.
	void PointerExpired(AbstractClass * object, bool removed) override;

	// Slot 13 (+0x34): TechnoClass's sum, then the movement state (see
	// the definition for the order).
	void ComputeCRC(CRCEngine & crc) const override;

	// 0x4D3540, the loading constructor run over a loaded foot by the
	// derived classes' Load: TechnoClass's (0x6F4300), the two lists'
	// vtables, the locomotor holder cleared.
	void ConstructNoInit();

	// The save image (AbstractClass::Pack_Image): FootClass's declared
	// fields at their offsets; the two lists and the move sound's handle
	// travel apart (zero in the image), the locomotor as its 32-bit id.
	void Pack_Image(unsigned char * image) const override;
	void Unpack_Image(unsigned char const * image) override;

	// Every unit, infantry and aircraft that exists (YRpp: FootClass::Array).
	// The constructor appends, the destructor takes the foot out.
	static DynamicVectorClass<FootClass *> Array;  // 0x8B3DC0

	// The list at 0xB0F5D8 (YRpp: PointerExpiredNotification::
	// NotifyInvalidTeam) every foot joins and its destructor leaves: the
	// objects told when a team goes away. The list of
	// object/pointerexpirednotification.h itself, which
	// AbstractClass::AnnounceExpiredPointer walks for a team.
	static DynamicVectorClass<AbstractClass *> & NotifyInvalidTeam;

	int PlanningPathIdx = -1;               // +0x520  the planning path being followed
	CellStruct WaypointNearbyAccessibleCellDelta{}; // +0x524
	CellStruct WaypointCell{};              // +0x528  the current waypoint's cell
	unsigned unknown_52C = 0;               // +0x52C  YRpp's name; the constructor leaves it as allocated
	double ThreatAvoidanceCoefficient = 0.0; // +0x530 (?) YRpp: unknown_530 and unknown_534; Unlimbo copies the type's value here
	int WalkedFramesSoFar = 0;              // +0x538
	bool IsMoveSoundPlaying = false;        // +0x53C
	int MoveSoundDelay = 0;                 // +0x540
	AudioController MoveSoundAudioController; // +0x544
	CellStruct CurrentMapCoords{};          // +0x558
	CellStruct LastMapCoords{};             // +0x55C  the cell the foot last occupied (its threat is taken off that cell)
	CellStruct LastFlightMapCoords{};       // +0x560  the cell the aircraft tracker last saw
	CellStruct CurrentJumpjetMapCoords{};   // +0x564  the cell this jumpjet occupies
	CoordStruct CurrentTunnelCoords{};      // +0x568
	unsigned unused_574 = 0;                // +0x574  YRpp's name; the constructor leaves it as allocated
	double SpeedPercentage = 0.0;           // +0x578
	double SpeedMultiplier = 1.0;           // +0x580
	DynamicVectorClass<AbstractClass *> unknown_abstract_array_588; // +0x588  YRpp's name
	AbstractClass * unknown_5A0 = nullptr;      // +0x5A0  YRpp: unknown_5A0
	AbstractClass * Destination = nullptr;      // +0x5A4
	AbstractClass * LastDestination = nullptr;  // +0x5A8
	DynamicVectorClass<AbstractClass *> NavQueue; // +0x5AC  the destinations to visit in turn
	Mission MegaMission = Mission::None;    // +0x5C4  AttackMove or None
	AbstractClass * MegaDestination = nullptr; // +0x5C8  the attack-move's cell
	AbstractClass * MegaTarget = nullptr;   // +0x5CC  the attack-move's object
	unsigned char unknown_5D0 = 0;          // +0x5D0  YRpp's name; the constructor leaves it as allocated
	bool AttackMoveTargetHeld = false;      // +0x5D1  YRpp: HaveAttackMoveTarget (renamed for the slot of that name): fighting on the way
	TeamClass * Team = nullptr;             // +0x5D4
	FootClass * NextTeamMember = nullptr;   // +0x5D8  the team's members are a list threaded through them
	void * unknown_5DC = nullptr;           // +0x5DC  YRpp's name (a DWORD there); a pointer: Load hands it to the swizzle manager; Mission_Patrol's patrol point (a CellClass)
	int PathDirections[24] = {-1};          // +0x5E0  the directions to move in next; the constructor writes only the first (-1: none)
	CDTimerClass PathDelayTimer;            // +0x640
	int PathWaitTimes = 10;                 // +0x64C
	CDTimerClass unknown_timer_650;         // +0x650  YRpp's name
	CDTimerClass SightTimer;                // +0x65C
	CDTimerClass BlockagePathTimer;         // +0x668
	ILocomotion * Locomotor = nullptr;      // +0x674  YRpp: ILocomotionPtr
	CoordStruct unknown_point3d_678{};      // +0x678  YRpp's name
	signed char TubeIndex = -1;             // +0x684  the tunnel the foot is in; -1 (the constructor's value, 0x4D338F) for none
	signed char TubeFaceIndex = 0;          // +0x685
	signed char WaypointIndex = 0;          // +0x686  the waypoint of the planning path being followed
	bool ShouldScatterInNextIdle = false;   // +0x687
	bool IsScanLimited = false;             // +0x688
	bool IsInitiated = false;               // +0x689  a fully joined member of its team
	bool ShouldScanForTarget = false;       // +0x68A
	bool unknown_bool_68B = false;          // +0x68B  YRpp's name
	bool IsDeploying = false;               // +0x68C
	bool IsFiring = false;                  // +0x68D
	bool unknown_bool_68E = false;          // +0x68E  YRpp's name
	bool ShouldEnterAbsorber = false;       // +0x68F  ordered into the nearest bio reactor
	bool ShouldEnterOccupiable = false;     // +0x690  ordered into the nearest battle bunker
	bool ShouldGarrisonStructure = false;   // +0x691  ordered into the nearest neutral building
	FootClass * ParasiteEatingMe = nullptr; // +0x694  the terror drone or squid inside this object
	int LastBeParasitedStartFrame = 0;      // +0x698
	ParasiteClass * ParasiteImUsing = nullptr; // +0x69C  this object's own parasite half
	CDTimerClass ParalysisTimer;            // +0x6A0  for a squid's victim
	bool unknown_bool_6AC = false;          // +0x6AC  YRpp's name
	bool IsAttackedByLocomotor = false;     // +0x6AD  held by a magnetron
	bool IsLetGoByLocomotor = false;        // +0x6AE  dropped by a magnetron: falling, landing or on the ground
	bool unknown_bool_6AF = false;          // +0x6AF  YRpp's name
	bool unknown_bool_6B0 = false;          // +0x6B0  YRpp's name
	bool NavQueueLoops = false;             // +0x6B1  YRpp: unknown_bool_6B1; set when the queue is told to end at the foot itself
	bool unknown_bool_6B2 = false;          // +0x6B2  YRpp's name
	bool unknown_bool_6B3 = false;          // +0x6B3  YRpp's name
	// +0x6B4 (YRpp's unknown_bool_6B4): the pixels an ion blast's ripple
	// raises the unit by this frame (twice the ring point's Y, its low
	// byte); the drawing reads it as a signed byte, Update clears it.
	signed char IonRippleBump = 0;
	bool IsCrushingSomething = false;       // +0x6B5
	bool FrozenStill = true;                // +0x6B6  frozen in place (magnetron, warping); the constructor's value is true
	bool IsWaitingBlockagePath = false;     // +0x6B7
	bool unknown_bool_6B8 = false;          // +0x6B8  YRpp's name; TeamClass::LiberateMember sets it

	// (?) 0x4D4FC0: the first building next to the foot, in the order of
	// the eight directions from north (GetMapCoords, slot 110, asked again
	// each time, plus Unsorted::AdjacentCell; the cell's GetBuilding),
	// whose type is Overpowerable (+0x1575) and whose house (slot 15) is
	// the foot's; null when there is none. Nothing calls it. Named by
	// behavior.
	BuildingClass * Adjacent_Overpowerable_Building() const;
};

// (?) The cell value Jumpjet_OccupyCell treats as "no cell", and the one
// ScanForTiberium answers when it finds nothing (MoveToTiberium): a
// CellStruct global at 0x8B3D88 in uninitialized storage, so (0, 0) until
// the function at 0x4DD890 (not converted) writes it. Named by behavior.
extern CellStruct Jumpjet_NoCell;
