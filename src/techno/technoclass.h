#pragma once

#include "audio/audiocontroller.h"
#include "facing/facingclass.h"
#include "runtime/storageclass.h"
#include "runtime/structures.h"
#include "runtime/timer.h"
#include "runtime/vectorclass.h"
#include "stage/stageclass.h"
#include "techno/flashdata.h"
#include "techno/passengersclass.h"
#include "techno/radioclass.h"
#include "techno/veterancystruct.h"
#include "timer/transitiontimer.h"

class AbstractClass;
class AirstrikeClass;
class AnimClass;
class BulletClass;
class CaptureManagerClass;
class EBolt;
class EventClass;
enum class EventType : unsigned char; // event/eventclass.h
class FootClass;
class HouseClass;
class InfantryTypeClass;
class ObjectTypeClass;
class ParticleSystemClass;
class PlanningTokenClass;
class RadBeam;
class SlaveManagerClass;
class SpawnManagerClass;
class TeamClass;
class TechnoTypeClass;
class TemporalClass;
class WaveClass;
struct WeaponStruct;
class LaserDrawClass;
class WeaponTypeClass;
struct Matrix3D;
class Surface;
struct VoxelCacheStruct;
struct VoxelStruct;
template<class T>
class IndexClass;
namespace VoxelDraw {
struct DrawnArea;
}

// The recoil of a turret or barrel when its weapon fires: compress, hold,
// recover. Names from YRpp's TechnoClass.h (RecoilData); converted from
// gamemd 0x70ECE0 / 0x70ED10.
struct RecoilData
{
	enum : int
	{
		Inactive = 0,
		Compressing = 1,
		Holding = 2,
		Recovering = 3,
	};

	// Starts a recoil when Travel is set: TravelPerFrame = Travel over the
	// compress frames (at least one).
	void Fire();

	// One frame: moves by TravelPerFrame, counts the frames down and steps
	// through the states; recovering moves back at the same rate over the
	// recover frames.
	void Update();

	int Travel;           // +0x00 YRpp: Turret.Travel, pixels
	int CompressFrames;   // +0x04
	int RecoverFrames;    // +0x08
	int HoldFrames;       // +0x0C
	float TravelPerFrame; // +0x10
	float TravelSoFar;    // +0x14
	int State;            // +0x18 YRpp RecoilState
	int TravelFramesLeft; // +0x1C
};
static_assert(sizeof(RecoilData) == 0x20);

// A unit, building, aircraft or infantry: a RadioClass (0xF0 bytes) followed
// by the combat state, 0x520 bytes in all. Names and offsets from YRpp's
// TechnoClass.h; every field is declared. The constructor leaves five of
// them alone (AirstrikeTintStage +0x1C0, unknown_34C, the TravelPerFrame and
// TravelFramesLeft of the two recoils, ThreatPosed +0x508 and
// ShouldLoseTargetNow +0x50C): heap memory in the executable, zero here.
// The vtable (0x7F4960, 309 slots) adds 148 to RadioClass's 161; the slots
// declared are those converted or frontier code calls, in vtable order with
// their offsets. Destroyed (+0x3B8) and ForceCreate (+0x490) hold the
// return-zero stub 0x4C9150 in TechnoClass's vtable (pure in the
// executable): both are declared pure. A slot whose body is not converted
// is pure here (docs/PLAN.md, wave 4a).
class TechnoClass : public RadioClass
{
public:
	// The fresh object of the executable, owned by `owner`: flagged as a
	// techno, appended to TechnoClass::Array and to the house-expiry list.
	// The executable has no default constructor; the null owner is for the
	// classes built on this one whose own constructors are not converted,
	// and for tests.
	explicit TechnoClass(HouseClass * owner = nullptr);

	// Slot 8 (+0x20). The planned path is destroyed
	// (PlanningTokenClass::Destroy); the capture manager, the spawn
	// manager, the slave manager (after SlaveManagerClass::Killed with no
	// killer), this object's temporal weapon and the air strike it owns
	// are deleted; the turret, gattling and unused-gattling sounds are
	// ended and the queued voice stopped; the owner is forgotten; the
	// object leaves TechnoClass::Array and the house-expiry list; the
	// behind and deploy animations are told to go (slot 62). The three
	// target vectors, the veterancy, the radio links and the ObjectClass
	// part follow (the members' and bases' own destructors here).
	~TechnoClass() override;

	// Slot 5 (+0x14): RadioClass's part (its failure is the answer); the
	// planning token forgotten; the object's pointers handed to the
	// swizzle manager (the owner, the eight particle systems, the
	// targets, the managers, the teams, the passengers' first, the
	// animations ...); the four sound handles made again and their flags
	// reset, the queued voice none (-1); 0.
	long OPENYR_SYSTEM_CALL Load(IStream * stream) override;

	// Slot 6 (+0x18): RadioClass's Save; its answer is dropped, 0.
	long OPENYR_SYSTEM_CALL Save(IStream * stream, int clearDirty) override;

	// 0x6F4300, the loading (no-init) constructor run over a loaded object
	// by FootClass's (0x4D3540) and BuildingClass's (0x43B680): the radio
	// part's (0x65A7E0: ObjectClass's and the vtables, the language's
	// part), the two air strike timers and the cloak stage started at the
	// current frame with nothing left, both recoils reset (their per-frame
	// travel and frames left kept), the three target lists constructed
	// anew (what the image held forgotten, nothing freed), the four sound
	// handles made again, the queued voice words -1, and the object
	// appended to Array when it is not there yet.
	void ConstructNoInit();

	// The save image (AbstractClass::Pack_Image): RadioClass's part, then
	// TechnoClass's declared fields at their offsets, pointers as their
	// 32-bit ids. The three target lists' words go in as the object has
	// them (the vtable words zero) and are not taken back: the loading
	// constructor makes the lists anew. The four sound handles stay zero
	// in the image and are not taken back (Load makes them again).
	// FiringRadBeam (+0x510), which Load does not hand to the swizzle
	// manager, is written; the executable takes back the saving game's
	// stale pointer, which C++ cannot reproduce: the body takes the
	// image's word back as the pointer (see FIX LoadStaleRadBeam, which
	// takes it back as null).
	void Pack_Image(unsigned char * image) const override;
	void Unpack_Image(unsigned char const * image) override;

	// Slot 10 (+0x28): RadioClass's part, then every reference to
	// `object` is dropped: passengers (when removed), the spawn owner, the
	// houses, the temporal weapon at work on it, the air strike, the
	// drain links (both sides cut, the drained house's power rechecked),
	// the transport (only one dead or during scenario set-up), the
	// animations, the target (unless it is a techno that left the map
	// where the house still senses its cell, or one of this house that
	// was not removed: the targeting timer may restart for 4 to 8 frames,
	// the target is dropped and an overridden mission reverts, an
	// aircraft on patrol unlocked), the owner, the disguise's house, the
	// particle systems and the wave, the capture manager (when removed),
	// the spawn manager, the temporal weapon, the air strike it owns, the
	// locomotor links, the old team, and the target lists.
	void PointerExpired(AbstractClass * object, bool removed) override;

	// Slot 13 (+0x34): RadioClass's part, then the techno's state: group,
	// multipliers, the frames left on its timers, cloak, flags (three of
	// them only in a campaign or game mode 5), the EMP lock, and every
	// current target's id with its threat value and every attacked
	// target's id, each list after its count.
	void ComputeCRC(CRCEngine & crc) const override;

	// Slot 15 (+0x3C): mov eax, [ecx+0x21C].
	// gamemd 0x6F9DC0 TechnoClass::GetOwningHouse() const
	HouseClass * GetOwningHouse() const override { return Owner; }

	// Slot 23 (+0x5C), YRpp TechnoClass::Update (AI): one logic frame of a
	// techno (techno/technoupdate.cpp; the steps in their order there):
	// sounds, tints and the queued voice; berzerk running out; the
	// estimated health; promotions; money drained and draining stopped
	// between allies; the voxel tilt (an object it kills ends the frame);
	// the behind-a-building mark; targets given up; recoils, the charge
	// turret, the unload timer; MissionClass::Update; target scans;
	// bombs, slaves and captives (a death ends the frame); self-healing,
	// cloaking, spawns and sensing; the frame's animation stage, flashing
	// and damage sparks; radar tracking; EMP running out. FootClass and
	// BuildingClass run it as part of their own.
	void Update() override;

	// Slot 33 (+0x84): a jump through slot 34, so the type the concrete
	// class answers.
	TechnoTypeClass * GetTechnoType() const override;

	// Slot 37 (+0x94): a building whose type is Repairable and whose health
	// is not full.
	bool CanBeRepaired() const override;

	// Slot 44 (+0xB0): where a weapon's muzzle is in the world. The type's
	// offset (the weapon's FLH; for a negative index the type's
	// AlternativeFLH[-index - 1], nothing past the fifth) plus `base`, turned
	// by the turret facing on the body's draw matrix (a foot with a
	// locomotor) or on the identity (anything else), and added to the
	// render coordinates. Every second shot of a burst mirrors the lateral
	// offset.
	CoordStruct * GetFLH(CoordStruct * result, int weaponIndex, CoordStruct base) const override;

	// Slot 63 (+0xFC): Uncloak(false).
	void Reveal() override;

	// Slot 28 (+0x70): the action (an Action value) the cursor offers over
	// `cell`. None for a berserk object, one a rocker holds (unless its
	// type is Pushy), or one warping out or in. The modifier keys are read
	// unless `ignoreForce` (force select with force fire cancels both).
	// Under fog with `checkFog` the cell's fogged objects stand in for it:
	// the last fogged overlay, and a fogged building of a house the player
	// is not allied with whose picture may be targeted. For the player's
	// objects: force fire with force move (or the planning flag +0x43A) on
	// a controllable object that is active or an engineer gives GuardArea,
	// or PatrolWaypoint where the player planned a waypoint (or with the
	// flag). With a turret weapon: Attack when forced, at a targetable
	// overlay, a destroyable cliff (not for a fire warhead) or a fogged
	// building, provided the attack is forced, there is no overlay, a live
	// veinhole monster stands there or the overlay is an enemy wall the
	// warhead breaks (Wall, or Wood against armor 6), and the object is
	// controllable or in range of the cell's middle (slot 89); likewise
	// Attack where it can take the cell's look (slot 230). Otherwise, for
	// a controllable object or a unit factory: NoMove outside the usable
	// map, Move with force select, a factory's Move with force move,
	// NoMove for a factory that is not controllable, Move under fog, Move
	// where the cell takes it (slot 107 at most 1), Move for a building
	// that unpacks into a ResourceGatherer, NoMove unless the type is
	// IsSubterranean, then the cell asked again without the alternative
	// check. BuildingClass (0x447540) and AircraftClass (0x417F80)
	// override it with converted bodies; InfantryClass's (0x51F800) is not
	// converted and answers FootClass's or this body meanwhile.
	int MouseOverCell(CellStruct const * cell, bool checkFog, bool ignoreForce) const override;

	// Slot 29 (+0x74): the action the cursor offers over `object`. None
	// as for MouseOverCell and for no object. While being warped out only
	// Select is left (not for an armed object of the player's over another
	// house's object, a spawned object of the player's, an object that
	// cannot be selected or is selected already). The only selected
	// object, over itself with a bomb of the player's: Detonate when the
	// rules allow that bomb's kind. Force select cancels force fire, or
	// gives ToggleSelect for the player's own (not spawned) objects. Over
	// itself alone: Self_Deploy for the player's, and in a campaign for a
	// transport carrying someone of the house in player control. Force
	// fire on an ally (not from an aircraft) with force move: GuardArea;
	// force move: Move. Then, at a surfaced object: Attack when the
	// player's object may attack it (forced, or a target that is hostile
	// - not allied, or the type attacks friends, or a sonic warhead at a
	// foot carrying a parasite - and not fooled by its disguise, and
	// legal or a look to take), it is armed or an infiltrator, it is
	// controllable or in range, and the fire error is not ILLEGAL (or the
	// infiltrator's building suits it, or the attack is forced). Last
	// Select, as above but asking whether the object is being warped out.
	// BuildingClass (0x447210) and AircraftClass (0x417CC0) override it
	// with converted bodies; InfantryClass's (0x51E3B0) is not converted
	// and answers FootClass's or this body meanwhile.
	int MouseOverObject(ObjectClass const * object, bool ignoreForce) const override;

	// Slot 73 (+0x124): ObjectClass's Mark; when it did something and the
	// object is tethered, the first radio link is asked to redraw.
	bool Mark(MarkType mark) override;

	// Slot 56 (+0xE0), YRpp RegisterDestruction: the bookkeeping of the
	// object's death at `destroyer`'s hands (every concrete class uses
	// this body). The tag hears, while the object is alive: event 6 and 4
	// (with a destroyer), and for anything but a vehicle 7 (with a
	// destroyer), 0x30 and 0x1D; each one asked again whether the object
	// is still alive and tagged. Nothing more for a DontScore type. With
	// a destroyer, the object is worth its type's cost to its owner
	// (slot 33): nothing when the destroyer's house is allied with it,
	// twice that for a veteran, three times for an elite one; the
	// veterancy goes (VeterancyStruct::Add, the earner's type's cost to
	// this owner against the worth) to the open-topped transport of a
	// passenger firing from it when that transport's type is Trainable,
	// else to the destroyer when its type is, else to the spawner of a
	// MissileSpawn destroyer when the spawner's type is, else to the
	// firing occupant (its Type) of a building garrison that may fire;
	// the owner remembers the destroyer's house (WhoLastHurtMe) and that
	// house scores the worth (PointTotal). Then by kind: a building (not
	// an Insignificant type) counts against its house when it was placed
	// for a country (OwnerCountryIndex not -1) and in the destroyer's
	// house's killed buildings (by type and by this owner); an aircraft,
	// a soldier or a vehicle in that house's killed aircraft, infantry or
	// vehicle types (the first that applies) and, by this owner, in its
	// killed units, the owner's TotalKilledUnits counting it either way.
	// The radar redraws when it shows mode 2. The executable reads through
	// a missing type or owner (see FIX RegisterDestructionNoType,
	// DestroyerNoType, DestroyerNoOwner and VictimNoOwner in
	// technoscore.cpp).
	void RegisterDestruction(TechnoClass * destroyer) override;

	// Slot 57 (+0xE4), YRpp RegisterKill: RegisterDestruction by a house
	// (`destroyer`, which may be null) without a destroying object: the
	// same tag events, the same worth (scored even for a DontScore type),
	// no veterancy; WhoLastHurtMe is the house's ArrayIndex; the counts
	// are kept in that house. A missing type is read through as for slot
	// 56 (see FIX RegisterKillNoType in technoscore.cpp).
	void RegisterKill(HouseClass * destroyer) override;

	// Slot 54 (+0xD8): ObjectClass's Unlimbo, then the techno's own part.
	// False when ObjectClass refuses. IsInPlayfield is set from the cell
	// (usable map area, level check on); a dead object stops there (true).
	// Otherwise the sight is updated (slot 290 with zeros) and the shroud
	// picture around it redrawn (RevealArea3, LastSightRange + 3); a type
	// with BombSight joins the bomb detectors; the owner registers the
	// gain; the body faces `facing`, the barrel 0x4000 turning to 0x4000
	// less the low byte of the type's FireAngle times 256; the turret
	// sound flags are set to "playing" and "not rotating"; the object
	// enters idle mode (slot 289 with true, true; UnlimboingInfantry set
	// around the call for an infantry) and takes its queued mission when
	// ready (slots 128, 123); SightIncrease is the height in
	// LeptonsPerSightIncrease units times 10; outside the usable area it
	// is no longer discovered by the player; its threat is entered in its
	// cell; RadarPosition is where it is on the radar (clamped). The
	// bodies of FootClass (0x4D7170), BuildingClass (0x440580),
	// InfantryClass (0x51DFF0), UnitClass (0x737BA0) and AircraftClass
	// (0x414310) build on this one.
	bool Unlimbo(CoordStruct const & coords, DirType facing) override;

	// Slot 101 (+0x194): the techno's own answers. NotifyUnlink unties
	// a tethered sender that is tethered too (RequestUntether to it);
	// NotifyBeginLoad, RequestUnload and RequestDockRefinery ask the sender
	// to tether; both then go on to RadioClass and answer AnswerPositive.
	// NotifyUnloaded sends RequestUntether and NotifyUnlink to the sender
	// and answers what the latter answers. RequestTether / RequestUntether
	// and the alternative pair switch IsTether / IsAlternativeTether and
	// echo the command to the sender (a unit of a CrateGoodie type leaves
	// RequestTether to RadioClass). RequestRepair buys one repair step:
	// AnswerNegative at full health, AnswerBlocked without the money,
	// AnswerDone when the step completes it, AnswerPositive otherwise; a
	// parasite inside is shaken out. RequestAttack takes `data` as the
	// target and queues Attack when the turret has a weapon.
	// RequestReload adds a round up to the type's Ammo (AnswerNegative
	// when full). Everything else is RadioClass's. The concrete classes'
	// own bodies (Aircraft 0x4190B0, Foot 0x4D8FB0, Unit 0x737430) are not
	// converted; BuildingClass's (0x43C2D0) is.
	RadioCommand ReceiveCommand(TechnoClass * from, RadioCommand command, AbstractClass *& data) override;

	// Slot 99 (+0x18C): only `how` 2 (the object has come into a cell):
	// the temporal weapon it uses lets its target go; it senses again
	// (slot 264); its tag hears event 0x22; it is in the playfield once its
	// cell is in the usable area; a cell without fog makes the player
	// discover it (slot 102); the cell's veins wake up. BuildingClass uses
	// this body; UnitClass (0x739EC0), InfantryClass (0x519630) and
	// AircraftClass (0x4D85D0) have their own.
	void UpdatePosition(int how) override;

	// Slot 102 (+0x198): false when the house (the player, or any other
	// house) has discovered it before or ObjectClass's answer is no; any
	// other house's flag is set first. A computer's object found in ambush
	// queues Hunt. Found by the player: the player's flag, the owner's power
	// and radar rechecked, and when it is not the player's own its tag
	// hears event 4 (not during scenario set-up) and the owner counts as
	// discovered. BuildingClass has its own (0x44D5D0).
	bool DiscoveredBy(HouseClass * house) override;

	// Empties the transport for good: every passenger leaves its team, is
	// taken out of the chain, has its own passengers killed (with itself
	// as their source: what the executable passes), registers its
	// destruction by `source` (slot 56) and goes away (UnInit, slot 62).
	void KillPassengers(TechnoClass * source);

	// Slot 85 (+0x154), ObjectClass's slot: puts the object under the iron
	// curtain (or the force shield) for `duration` frames and restarts the
	// tint. `source` is not read. YRpp declares a DamageState result the
	// pseudocode does not show. BuildingClass's override drops a planted
	// C4 first; FootClass's (0x4DEAE0) and InfantryClass's (0x522600) are
	// not converted (they need ReceiveDamage, slot 91) and are pure there.
	void IronCurtain(int duration, HouseClass * source, bool forceShield) override;

	// Slot 88 (+0x160): frames left on the iron curtain timer.
	bool IsIronCurtained() const override;

	// Slot 89 (+0x164): whether weapon `weaponIndex` reaches the cell at
	// the coordinates: slot 234 asked about that cell.
	bool IsCloseEnough3D(CoordStruct const * coords, int weaponIndex) const override;

	// Slot 117 (+0x1D4): mov al, [ecx+0x270].
	// gamemd 0x70C5B0 TechnoClass::IsBeingWarpedOut() const
	bool IsBeingWarpedOut() const override { return BeingWarpedOut; }

	// Slots 118 and 119 (+0x1D8, +0x1DC), ObjectClass's slots: phasing
	// back in after a chrono jump; warping something out with a temporal
	// weapon that has a target.
	bool IsWarpingIn() const override;
	bool IsWarpingSomethingOut() const override;

	// Slot 121 (+0x1E4): the light convert the object is drawn with. A
	// type with its own palette (+0xDF0) gives the scheme of the owner's
	// colour from it; otherwise the owner's colour scheme, or the disguise
	// house's when the player cannot see through the disguise and there is
	// one. The executable reads a missing owner unchecked (see FIX
	// RemapColourNoOwner in technodraw.cpp).
	LightConvertClass * GetRemapColour() const override;

	// Slot 161 (+0x284): xor al, al (YRpp's name).
	// gamemd 0x41BEE0 TechnoClass::IsUnitFactory() const
	virtual bool IsUnitFactory() const { return false; }

	// Slot 162 (+0x288): the Cloakable flag.
	// gamemd 0x70C5A0 TechnoClass::IsCloakable() const
	virtual bool IsCloakable() const { return Cloakable; }

	// Slot 163 (+0x28C): may be told to scatter: not while sleeping, sticky
	// or unloading, and never a train.
	virtual bool CanScatter() const;

	// Slots 49 and 50 (+0xC4, +0xC8): the Disguised flag, whoever asks.
	// TechnoClass's entries, which BuildingClass, AircraftClass and
	// FootClass keep (InfantryClass and UnitClass have their own slot 50).
	// gamemd 0x41C010 TechnoClass::IsDisguised() const
	bool IsDisguised() const override { return Disguised; }
	// gamemd 0x41C020 TechnoClass::IsDisguisedAs(HouseClass *) const
	bool IsDisguisedAs(HouseClass * target) const override { (void)target; return Disguised; }

	// Slot 53 (+0xD4): an object on the map with a type takes its sight
	// back (slot 291: for the player at this computer as well when its
	// type has RevealToAll), the shroud pictures around it are worked out
	// anew (RevealArea3 with LastSightRange - 3 and + 3), a GapGenerator
	// closes its gap (slot 262), a BombSight type stops detecting bombs,
	// an OpenTopped type's passengers drop their targets (slot 242), the
	// owner registers the loss (RegisterLoss, no cash), an object posing a
	// threat takes its ThreatPosed off its cell (a foot's LastMapCoords,
	// else slot 111; the threat is then 0), the radar stops tracking it,
	// and its three looping sounds end (the turret's: playing, not
	// rotating; the gattling ones: off). Then RadioClass's body.
	bool Limbo() override;

	// Slot 164 (+0x290): whether the object belongs to a team. Never for a
	// techno (xor al, al); FootClass's answer (BelongsToATeam, whether it
	// has a Team) overrides it.
	// gamemd 0x459D80 TechnoClass::BelongsToATeam() const
	virtual bool BelongsToATeam() const { return false; }

	// Slot 165 (+0x294): whether a self-healing object (the type's
	// SelfHealing, or the veteran/elite SELF_HEAL ability) gains a point
	// this frame: every RepairRate minutes' worth of frames, while damaged
	// and alive.
	virtual bool ShouldSelfHealOneStep() const;

	// Slot 166 (+0x298): the type has a main voxel and that voxel loaded
	// (the first byte of the VoxLib is clear).
	virtual bool IsVoxel() const;

	// (?) Slot 167 (+0x29C; YRpp: vt_entry_29C): true for every techno but
	// a UnitClass, whose body (0x744180) answers whether its door
	// transition is in none of its states; named after that body.
	// gamemd 0x41BEF0 TechnoClass::IsDoorClosed() const (?)
	virtual bool IsDoorClosed() const { return true; }

	// Slot 168 (+0x2A0): whether the object may start to cloak now. It
	// must be able to cloak at all: IsCloakable (slot 162), or a veteran
	// of a type with the veteran CLOAK ability, or an elite of a type
	// with the veteran or the elite one, or stand on a cell under its
	// owner's cloak generator (CellClass::CloakGen_InclHouse; the
	// Cloakable flag is asked once more there). Then: not cloaked
	// already; RearmTimer run out; no target in reach (slot 235); for
	// anything but a building CloakProgress at stage 0; CloakDelayTimer
	// run out; not a foot held by a locomotor warhead (LocomotorSource
	// with IsAttackedByLocomotor); and not above the ground (slot 114).
	// BuildingClass overrides it (0x457770).
	virtual bool IsReadyToCloak() const;

	static int ZAdjustBehindRock; // 0x843124 (?)
	static int ZAdjustNearSlope;  // 0x843120 (?)
	static int ZAdjustOnSlope;    // 0x84311C (?)

	// Slot 169 (+0x2A4), YRpp's name: whether the object should not be
	// cloaked. False when it can cloak (IsCloakable, slot 162, or the
	// Cloakable flag) and nothing keeps it from it: not under EMP (slot
	// 223), not paralyzed (slot 224), not being warped out (slot 117), not
	// warping in (slot 118). Otherwise false still for a veteran of a type
	// with the veteran CLOAK ability, an elite of a type with the veteran
	// or the elite one, and an object whose cell (under its coordinates,
	// slot 18) is under a cloak generator of its owner; true for the rest.
	// BuildingClass overrides it (0x4578C0).
	virtual bool ShouldNotBeCloaked() const;

	// Slot 170 (+0x2A8), YRpp's name: where the body points:
	// PrimaryFacing's current direction. UnitClass and BuildingClass
	// answer the turret's.
	virtual DirStruct * TurretFacing(DirStruct * buffer) const;

	// Slot 171 (+0x2AC): the turret weapon exists and has a type.
	// BuildingClass also counts a firing garrison.
	virtual bool IsArmed() const;

	// Slot 172 (+0x2B0), YRpp's name: whether the ground of another cell
	// is drawn over the object: the cell TacticalClass::GetCoveringCell
	// finds for its position is not the cell it stands in (slot 110).
	// Without a tactical view the answer is no (the original hands the
	// null view on; the callee reads nothing of it). No class overrides
	// it; tests/fakes.h still answers false.
	virtual bool vt_entry_2B0() const;

	// Slot 173 (+0x2B4): the stored tiberium as a fraction of the type's
	// Storage; 0.0 for a type that stores none.
	virtual double GetStoragePercentage() const;

	// Slot 174 (+0x2B8), YRpp's name: how many of the type's pips (type
	// slot 29) are filled: by Ammo, the stored tiberium against the type's
	// Storage, the passengers, or the minds controlled (none without a
	// capture manager), per the type's PipScale; 0 for any other scale.
	// Rounded to the nearest pip, at least one while anything is held.
	virtual int GetPipFillLevel() const;

	// Slot 175 (+0x2BC): what selling the object pays, the type's GetRefund
	// for the owner.
	virtual int GetRefund() const;

	// Slot 176 (+0x2C0): the threat this object poses: the type's
	// ThreatPosed; a garrisoned building's occupants times [General]
	// ThreatPerOccupant, or the ThreatPosed of the unit in a bunker; 0
	// without a type. No class overrides it.
	virtual int GetThreatValue() const;

	// Slot 177 (+0x2C4), YRpp's name: whether `target` can be reached. A
	// techno that does not move always can; FootClass asks slot 179.
	// gamemd 0x459D90 TechnoClass::IsInSameZoneAs(AbstractClass *)
	virtual bool IsInSameZoneAs(AbstractClass * /*target*/) { return true; }

	// Slot 178 (+0x2C8), YRpp vt_entry_2C8: the pitch to fire at `target`
	// with. Without a target, the type's FireAngle as the high byte.
	// Otherwise the ballistic direction (Ballistics::FindDirection) from
	// the muzzle (slot 192) of the current weapon (a type with multiple
	// turrets) or the first, to the target's lead-aim coordinates: the
	// weapon's speed for the level distance, under the rules' gravity (the
	// floater gravity for a Floater projectile); 0xE000 when no arc
	// reaches. Its one caller is BuildingClass::Mission_Missile.
	virtual DirStruct * vt_entry_2C8(DirStruct * result, AbstractClass * target);

	// Slot 179 (+0x2CC), YRpp's name: whether the type's MovementZone lets
	// the object get from the cell it is heading for (slot 19) to the cell
	// of `coords` (MapClass::AreCellsInSameZone, with the object's bridge
	// state, the destination's bridge-head flag and slot 200). A type
	// without a zone (-1) always can, and so can the zero coordinates
	// (FootClass's body answers no for the "no cell" cell instead).
	virtual bool IsInSameZoneAsCoords(CoordStruct const & coords);

	// (?) Whether `weapon`, fired from `from`, reaches `target`: the
	// weapon's Range (a Range of -512 reaches everything), more against
	// a flying target (the type's AirRangeBonus), replaced for a garrison
	// that may fire ((slot 257 + OccupyWeaponRange) cells), more for a
	// vehicle in a bunker and for a passenger of an open-topped
	// transport, and more from higher ground for a projectile
	// SubjectToElevation; not nearer than MinimumRange; and nothing
	// impenetrable in the way (TrajectoryHelper). A target on the ground
	// is aimed at the ground under it (the bridge on a bridge head). A
	// building target adds a quarter cell for each cell of its width and
	// height. An Arcing projectile is measured flat and must be able to
	// fly the arc (Ballistics::CanReach). False without target or weapon.
	// Named by behavior.
	bool InRange(CoordStruct const * from, AbstractClass * target, WeaponTypeClass * weapon) const;

	// (?) The range, in leptons, that standing higher than `target`
	// adds: the level difference of the two cells (0 when lower) divided
	// by ElevationIncrement, times ElevationIncrementBonus, capped at
	// ElevationBonusCap, in whole cells times 256; 0 unless both stand on
	// the ground. Named by behavior.
	int GetElevationRangeBonus(AbstractClass * target) const;

	// (?) 0x7011A0: 0 in the air (slot 21) or without [General]
	// ElevationIncrement; else the range bonus of the object's cell above
	// the map's lowest level (the levels over ElevationIncrement, times
	// ElevationIncrementBonus, held to ElevationBonusCap, truncated, in
	// leptons: times 256) and the cell's height (its Level times the level
	// height) as the sides of a right angle: the square root (Math::sqrt)
	// of the sum of their squares (32-bit, wrapping), truncated. Nothing
	// calls it. Named by behavior.
	int GetElevationBonusDistance() const;

	// (?) The same bonus as a slant distance: the square root of the
	// squares of that bonus and of the height difference (levels times
	// the level height). Named by behavior.
	int GetElevationReachBonus(AbstractClass * target) const;

	// The small members between the functions no caller reaches (wave
	// 25b, techno/technogaps.cpp), mostly the out-of-line copies of tests
	// the bigger members inline. Named by behavior.
	// (?) 0x6F6F40: the sight bonus of a height, ten per
	// LeptonsPerSightIncrease leptons of `coords`' Z (the division toward
	// zero first). ECX is not read.
	static int GetHeightSightBonus(CoordStruct const & coords);
	// (?) 0x705D30: whether a planning token with nodes is attached.
	bool HasPlanningNodes() const;
	// (?) 0x707750: the line a sinking object is clipped at: the view's
	// top (TacticalClass's TacticalPos.Y) plus `y` plus `offset`, less 10,
	// as a short; facings 0 and 6 of eight (north, west) raise it by 8,
	// facing 7 by 12.
	void SetSinkClipLine(int offset, short y);
	// (?) 0x709460 and 0x709800: whether `mission` lets the object look
	// for a target: neither Guard, Sticky nor Capture, and neither Guard
	// nor Sticky. ECX is not read.
	static bool IsScanMission(Mission mission);
	static bool IsScanMission2(Mission mission);
	// (?) 0x7094E0: whether the mission is Move, Harvest or Guard (those
	// that scan when the targeting timer runs out, Update's test).
	bool IsInScanningMission() const;
	// (?) 0x709500: whether the mission is one that does not fight
	// (Update's test: Sleep, Enter, Stop, Ambush, Unload, Construction,
	// Selling, Repair, Missile, Harmless, Wait, Open).
	bool IsInPeacefulMission() const;
	// (?) 0x70DD00: whether CurrentTurretNumber changed since the last
	// call (the word at +0x128 keeps it).
	bool TurretNumberChanged();
	// (?) 0x70DE20: GattlingValue grows by `amount`.
	void IncreaseGattlingValue(int amount);
	// (?) 0x70E260: whether the turret's weapon (slot 253) has a type.
	bool HasTurretWeapon();
	// (?) 0x70F740: the targeting timer runs `frames` from now.
	void StartTargetingTimer(int frames);
	// (?) 0x70F890: berserk for `frames`: the duration set; one not yet
	// berserk becomes so, leaves its team, drops its target and hunts
	// (ReceiveDamage's psionic branch, inlined there).
	void GoBerzerk(int frames);
	// (?) 0x70FE40: DrainingMe set.
	void SetDrainer(TechnoClass * drainer);
	// (?) 0x70FED0: whether the type is Drainable.
	bool IsDrainable() const;
	// (?) 0x710590: the shortest range of the passengers' turret weapons
	// (0x7FFFFFFF without one), walking the passengers while they are foot
	// objects.
	int GetPassengersMinRange();

	// A free place for this techno near `near` (near itself when null):
	// MapClass::NearByLocation from the cell under the object's
	// coordinates (each lepton coordinate divided by 256 toward zero), for
	// the type's speed type (a Winged type, 4, is searched as Track, 1),
	// the zone of that cell for the type's movement zone (-1 when the type
	// has none) with OnBridge as the bridge flag, OnBridge again as the
	// search's `alt`, one cell, bridges allowed and no cell to be close to
	// (so the frame number picks among the places in sight). Returns
	// `result`; the zero cell when nothing was found.
	CellStruct * NearbyLocation(CellStruct * result, AbstractClass * near) const;

	// (?) The techno waiting to enter QueueUpToEnter (+0x500) tries to get
	// in. Without one: false. A dead one (IsAlive, +0x90) is forgotten:
	// false. Not a techno (AbstractFlags): false. The object asks it for a
	// link (slot 158, RequestLink); linked (AnswerPositive), it asks
	// whether it may enter (QueryCanEnter): yes, the Enter mission is
	// queued and started (slot 122), the queued techno becomes the
	// destination (slot 288, second argument true) and is forgotten:
	// true; no, no mission is queued (None, not started), the destination
	// is cleared (slot 288 with null, true), the techno is forgotten and
	// told NotifyUnlink: true. Not linked: an aircraft (slot 11, 2) waiting
	// for a building (6) whose type has UnitReload and not UnitRepair
	// (+0x16AA, +0x16A9) asks it for RequestLoading; false either way.
	// Named by behavior; FootClass's per-frame update (0x4DA530) calls it
	// when slot 118 says no.
	bool EnterQueued();

	// (?) The techno waiting to enter QueueUpToEnter (+0x500) heads for a
	// free cell near it. Without one: false. One that is not a techno or
	// is dead is forgotten: false. The place is NearbyLocation's; the zero
	// cell (0xB0EA50) answers false with the techno kept. Otherwise that
	// cell (MapClass::GetCellAt) becomes the destination (slot 288, second
	// argument true) and the Move mission is queued, not started (slot
	// 122): true. Named by behavior; AircraftClass (0x419C80) and
	// FootClass (0x4D9290) call it.
	bool ApproachQueued();

	// Slot 180 (+0x2D0): 1 for a Crewed type, else 0.
	virtual int GetCrewCount() const;

	// Slots 181 to 183 (+0x2D4, +0x2D8, +0x2DC): the threat values a
	// building's weapons give; 0 for a TechnoClass. BuildingClass overrides
	// them.
	virtual int GetAntiAirValue() const;
	virtual int GetAntiArmorValue() const;
	virtual int GetAntiInfantryValue() const;

	// Slot 184 (+0x2E0): nothing for a TechnoClass.
	// gamemd 0x70D980 TechnoClass::GotHijacked()
	virtual void GotHijacked() {}

	// Slot 185 (+0x2E4): the weapon slot to use against `target`. A
	// multi-turret type that is no gattling answers the current weapon
	// number (0 for -1). A garrison that may fire (slot 256), a missing
	// secondary or primary weapon, a secondary marked NeverUse or no
	// target answer 0. A passenger of an open-topped transport answers
	// the type's OpenTransportWeapon when it has one. A gattling answers
	// twice its stage, plus one against a flying techno when the
	// secondary's projectile is AA. Otherwise the secondary (1) is
	// chosen: by a locomotor primary against a building; by a drain
	// weapon against a Drainable techno that is not an ally while nothing
	// is drained; by an AreaFire secondary while unloading; by an
	// overpowered building; by an ElectricAssault secondary against a
	// building the owner may overpower and whose type is Overpowerable;
	// by a kamikaze aircraft; against a cell on land (or a bridge head,
	// for a Naval type) when the type's LandTargeting is 2; against a
	// techno the secondary can hurt and the primary cannot; against a
	// techno on water (off any bridge, not flying) as slot 186 says;
	// against one on land when LandTargeting is 2; against a flying one
	// with an AA projectile. With an Airstrike secondary only a CanC4
	// building that is not both a ResourceGatherer and a
	// ResourceDestination gets the secondary. Every class uses this body
	// (the fakes still answer 0).
	virtual int SelectWeapon(AbstractClass * target) const;

	// Slot 186 (+0x2E8): which weapon the type's NavalTargeting picks
	// against `target` (0 primary, 1 secondary, -1 none), from whether the
	// target is Underwater, Organic, Unnatural, its SpeedType and (for
	// Underwater_Never) whether it is cloaked; -1 for a non-techno.
	virtual int SelectNavalTargeting(AbstractClass * target) const;

	// Slot 187 (+0x2EC): how far the object's image is moved along the
	// depth axis when drawn: the height's share (TacticalClass::AdjustForZ,
	// negated) plus a fudge of -1 on plain ground, -3 for a vehicle
	// tethered to an unloading building, -14 for a harvester on a
	// refinery's cell, ZAdjustBehindRock - 1 on a slope in front of a rock
	// overlay, ZAdjustNearSlope beside a slope, ZAdjustOnSlope on one, -2
	// in front of a tall tile picture. FootClass (0x4DAFC0) adds the
	// type's ZFudge values and the locomotor's; BuildingClass (0x43E900)
	// has its own.
	virtual int GetZAdjustment() const;
	static int GreatestThreatCalls; // 0xA8EC34 (?)

	// YRpp CanAutoTargetObject, GreatestThreat's test of one object: whether
	// `target` may be picked by a scan for the kinds `threat` names (YRpp
	// ThreatType bits) and the classes `canTargetWhatAmI` names (bit
	// 1 << WhatAmI; bit 1, the vehicles, also lets a strange object
	// through), and, when it may, its threat in `*threatPosed`. In the
	// executable's order: an ILLEGAL fire error (unless Capture,
	// OccupiableBuildings or TechBuildings is asked), a dead estimate
	// against a Strong VHPScan, a warhead doing no more than 0.02 against
	// the target's armor, LandTargeting 2 against a target on the ground
	// off the water, limbo, no health, a cloaked target the owner does not
	// sense (unless it is the owner's), out of the playfield, a NoThreat
	// mission, under -20 leptons, another movement zone than `zone` (-1:
	// any); allies (a mind-controlled passenger of an open-topped
	// transport checks the controller's allies instead; an infantry gone
	// berserk for good, AttackFriendlies or Berzerk check only that): only
	// a healer (negative CombatDamage) or an engineer, never at the full
	// health [General] unknown_double_16F8 names, and a vehicle takes an
	// allied aircraft only when it is landed off a building, otherwise only
	// a strange object; itself; an immune harvester; beyond
	// `wantedDistance` (2D for a flying target; 0: within the weapon's
	// reach when armed, else GuardRange; negative: anywhere); the current
	// player's unseen objects in a campaign; InvisibleInGame buildings;
	// the class bits; a type that is not a LegalTarget; a passive
	// country's and an Insignificant object (not mind-controlled) only for
	// a computer infantry in a multiplayer game that is no base defense
	// team's and would engineer or occupy the building; trains against a
	// VehicleThief; a disguise (unless DetectDisguise) while it blinks, for
	// a human, and past the difficulty's DisabledDisguiseDetectionPercent;
	// Civilians (never); Capture without a Capturable building; a human's
	// unarmed buildings (but for engineers, which take only buildings, and
	// allied ones in the red that cost something); Tiberium without
	// Storage; the other end of a bridge. The threat is ThreatCoeffients,
	// halved for a dead estimate and doubled at half strength under a
	// Normal VHPScan, 1 for another house than an all-to-hunt owner's
	// enemy, plus 1000 per Power unit (none: 0) and per occupant, plus 1000
	// for a TechBuilding, 0 for a building that builds nothing (Factories),
	// BaseDefense only with occupants or a weapon on a building, and scaled
	// by ShouldSuppress. A threat of 0 is false; less than 1 becomes 1.
	bool CanAutoTargetObject(unsigned threat, int canTargetWhatAmI, int wantedDistance, TechnoClass * target,
		int * threatPosed, int zone, CoordStruct const * coords);

	// YRpp TryAutoTargetObject: the candidate of `cell` for GreatestThreat:
	// clears `*target` and `*threatPosed`; nothing when the cell is in
	// another movement zone than `zone` (-1: any; the bridge's zone). The
	// cell's objects (the bridge's first when there are any) are walked to
	// the first other techno that is an enemy, or (for a healer) a hurt
	// ally, or (AttackFriendlies, Berzerk, an infantry berserk for good, a
	// passenger whose controller is allied with it) any, or (an engineer
	// guarding an area) an ally's damaged building that costs something;
	// none found leaves the last techno walked as the candidate (a quirk:
	// it passed none of the tests). An ally is passed on only for a healer,
	// a computer's engineer, AttackFriendlies, Berzerk or a controlled
	// passenger. The answer is CanAutoTargetObject's (no zone, empty
	// coordinates) with `wantedDistance`.
	bool TryAutoTargetObject(unsigned threat, int canTargetWhatAmI, CellStruct * cell, int wantedDistance,
		TechnoClass ** target, int * threatPosed, int zone);

	// (?) A wall worth shooting at for a computer house whose difficulty
	// has DestroyWalls: how far inside the weapon's reach (GetWeaponRange
	// of weapon 0, less the distance from the middle of `cell`) a wall of
	// another, unallied house stands, when the weapon for it (SelectWeapon)
	// reaches the cell's middle at height 0 and the turret weapon has a
	// wall-breaking warhead and a ground-firing projectile (or none); 0
	// otherwise.
	int WallTargetMargin(CellStruct const * cell);

	// Slot 188 (+0x2F0): the depth gradient the object is drawn with:
	// Ground (2). FootClass answers its locomotor's (0x4DB0A0).
	// gamemd 0x459DA0 TechnoClass::GetZGradient() const
	virtual int GetZGradient() const { return 2; }

	// Slot 189 (+0x2F4): copies the CellStruct at 0x89C818, the zero cell
	// nothing writes, so (0, 0). FootClass keeps a real one.
	virtual CellStruct * GetLastFlightMapCoords(CellStruct * result) const;

	// Slot 190 (+0x2F8): ret 4 (nothing kept).
	// gamemd 0x459DC0 TechnoClass::SetLastFlightMapCoords(CellStruct)
	virtual void SetLastFlightMapCoords(CellStruct cell) { (void)cell; }

	// Slot 191 (+0x2FC): the cell of the dock coordinates for `docker`
	// (slot 42). The third argument is not read.
	virtual CellStruct * vt_entry_2FC(CellStruct * result, TechnoClass * docker, unsigned unused) const;

	// Slot 192 (+0x300), YRpp vt_entry_300: where the turret sits: the
	// type's TurretOffset ahead, turned by the turret facing (-pi/16 per
	// direction from east) on the body's draw matrix less the body's turn
	// (a foot with a locomotor) or on the identity (anything else), added
	// to the render coordinates (slot 43). `weaponIndex` is not read here;
	// InfantryClass answers its weapon's FLH, BuildingClass a fire point.
	virtual CoordStruct * vt_entry_300(CoordStruct * result, int weaponIndex) const;

	// Slot 193 (+0x304): writes the empty cell (0, 0) and answers 0; the
	// object is not read here. The overrides (UnitClass 0x740B60,
	// AircraftClass 0x4195A0) look for a free cell next to the techno for
	// `object` (its slot 18 coordinates, slots 107 and 110), or for itself
	// when it is null; the one caller (UnitClass 0x73D630) passes null.
	virtual int vt_entry_304(ObjectClass * object, CellStruct * cell);

	// Slot 194 (+0x308): the direction the turret points (slot 170).
	virtual DirStruct * GetRealFacing(DirStruct * buffer) const;

	// Slot 90 (+0x168): the Range (leptons) of weapon slot `weaponIndex`
	// (slot 254), 0 without a weapon there. An OpenTopped type answers
	// the shorter of it and the shortest Range among its passengers'
	// turret weapons (slot 253; the passengers walked while they are foot
	// objects, the walk made a second time when theirs is the shorter).
	// No class overrides it.
	int GetWeaponRange(int weaponIndex) const override;

	// Slot 92 (+0x170): the capture manager lets go of everything it
	// controls (CaptureManagerClass::FreeAll). UnitClass overrides it.
	void Destroy() override;

	// Slot 96 (+0x180): the points the object is worth: the type's Points,
	// its threat value (slot 176) and - when the owner's difficulty has
	// ContentScan or its IQLevel2 reaches [IQ] ContentScan - its
	// passengers' points. No class overrides it.
	unsigned GetPointsValue() const override;

	// Slot 195 (+0x30C), YRpp GetCrew: the infantry type that leaves the
	// wreck. Null for a type that is not Crewed. Otherwise the crew of
	// the owner's side ([General] AlliedCrew for side 0, SovietCrew for
	// side 1, ThirdCrew for side 2, Technician for any other); a house
	// whose type has no side (-1) always gets the Technician; an armed
	// object of any other house gets the Technician 15 times in 100 (one
	// number 0..99 from the scenario's generator, drawn only when armed).
	// AircraftClass, FootClass and InfantryClass share the body;
	// UnitClass's entry jumps here; BuildingClass has its own (0x44EB10).
	virtual InfantryTypeClass * GetCrew() const;

	// Slot 196 (+0x310), YRpp's name: true for everything but a vehicle.
	// A vehicle answers false while it is in a tunnel (TubeIndex 0 or
	// more) and its CanDeployNow (slot 313) holds, or while its EMP lock
	// counts down (slot 223).
	virtual bool vt_entry_310() const;

	// Slot 197 (+0x314), YRpp's name: whether the object may deploy or
	// unload now. Never at a tunnel's mouth (the cell of GetMapCoords,
	// CellClass::IsAtTunnelMouth). A vehicle: not under EMP, not in a
	// tunnel, of a type that deploys into something, carries passengers,
	// is a simple deployer, is in a bunker or deploy-fires; not with a
	// parasite inside when it deploys into a building, nor mind-controlled
	// when that is a ConstructionYard; then yes without Passengers; a
	// transport not on a bridge, with no bridge head at its cell or the
	// four cells beside it, not on water for a human player's house, and
	// with no building at its cell other than a Bunker. A building: its
	// type's answer (never). A soldier: not while an UndeployDelay type is
	// in its deploy sequence or plays sequence 31 (Undeploy), nor while
	// such a type's RearmTimer runs; then the type's Deployer flag.
	// Anything else: not under EMP, and a type with Passengers. No class
	// overrides it.
	virtual bool CanDeploySlashUnload() const;

	// Slot 198 (+0x318), YRpp GetROF: the frames until weapon slot
	// `weaponIndex` may fire again. 1 for a building with more than one
	// round and without a weapon; a sonic weapon, or one whose spark,
	// fire or railgun particle system is still running, waits its ROF.
	// Within a burst a vehicle waits its type's BurstDelay for that shot
	// (bursts 1 to 4, -1 for none), anything else 3 to 5 frames
	// (scenario random). After the burst: ROF times the owner's
	// ROFMultiplier plus 0 to 2 frames, times [General] VeteranROF for a
	// veteran or elite with the ROF ability, divided among a garrison's
	// occupants and by [CombatDamage] OccupyROFMultiplier (when above 0),
	// and by BunkerROFMultiplier (when not 0) for a bunkered non-building.
	// No class overrides it.
	virtual int GetROF(int weaponIndex);

	// Slot 199 (+0x31C), YRpp GetGuardRange: how far (leptons) the object
	// guards. `mode` -1 answers -1; mode 0 answers the type's GuardRange
	// unless it is an engineer (slot 204), else 0. Any other mode: twice
	// the GuardRange, or twice the longer of weapon ranges 1 and 0 (slot
	// 90) without one, kept within 0x700 ... 0x1000 for mode 2 and within
	// 0 ... 0x1000 otherwise. No class overrides it.
	virtual int GetGuardRange(int mode) const;

	// Slot 200 (+0x320), YRpp vt_entry_320: no for a techno. FootClass
	// has its own answer (an object on the playfield that is a train,
	// was spawned, is entering something or whose team says so), which
	// its zone test hands to MapClass::AreCellsInSameZone as `mayLeave`.
	// gamemd 0x459DD0 TechnoClass::vt_entry_320() const
	virtual bool vt_entry_320() const { return false; }

	// Slot 201 (+0x324), YRpp IsRadarVisible: whether the radar shows the
	// object to the player at this computer. Never for an Invisible type,
	// a sinking, dead or limbo object. The player's own objects show once
	// discovered (DiscoveredByCurrentPlayer). Anything else must stand in
	// the usable area (with the level check); it shows outright unless it
	// is cloaked, more than 20 leptons underground, has the
	// RADAR_INVISIBLE ability at its rank (an elite also through the
	// veteran list), lies under the shroud (only counted with a game
	// window) or, with fog of war on, in the fog. Otherwise it shows only
	// when the player's sensors see its cell (slot 202), and then, unless
	// it is an ally's, radar-invisible, fogged or shrouded, `*detection`
	// becomes 2 (underground) or 1 (cloaked). BuildingClass has its own
	// body (0x457020, not declared: a building runs this one meanwhile).
	virtual bool IsRadarVisible(int * detection) const;

	// Slots 202 and 203 (+0x328, +0x32C): whether the cell the object is in
	// is sensed by the player's house, or by `house`. False without a house.
	virtual bool IsSensorVisibleToPlayer() const;
	virtual bool IsSensorVisibleToHouse(HouseClass * house) const;

	// Slot 204 (+0x330). 0x41BF30 answers false; InfantryClass answers its
	// type's Engineer.
	virtual bool IsEngineer() const;

	// Slot 205 (+0x334), YRpp ProceedToNextPlanningWaypoint: ret. FootClass
	// follows its planning path (0x4DE580).
	// gamemd 0x459DE0 TechnoClass::ProceedToNextPlanningWaypoint()
	virtual void ProceedToNextPlanningWaypoint() {}

	// Slot 206 (+0x338), 0x70F8F0: the object's own cell when it is ore
	// land; otherwise, ring by ring out to range-1, the cell of the ring
	// with the most ore (IsTiberiumLand, then GetContainedTiberiumValue),
	// the zero cell when there is none. `unknown` is not read. FootClass
	// overrides it (0x4DD0A0, harvestable cells only).
	virtual CellStruct * ScanForTiberium(CellStruct * result, int range, int unknown) const;

	// Slot 207 (+0x33C), YRpp EnterGrinder: heads for the owner's nearest
	// grinder; false when it did not. TechnoClass's and BuildingClass's
	// entry answers false; FootClass overrides it (0x4DFA70).
	// gamemd 0x459DF0 TechnoClass::EnterGrinder()
	virtual bool EnterGrinder() { return false; }

	// Slot 208 (+0x340), YRpp EnterBioReactor: heads for the owner's
	// nearest bio reactor that takes it; false when it did not.
	// TechnoClass's and BuildingClass's entry answers false; FootClass
	// overrides it (0x4DFB70).
	// gamemd 0x459E00 TechnoClass::EnterBioReactor()
	virtual bool EnterBioReactor() { return false; }

	// Slots 209 to 211 (+0x344 to +0x34C), YRpp EnterTankBunker,
	// EnterBattleBunker and GarrisonStructure: heads for a tank bunker, a
	// battle bunker or a structure to garrison; false when it did not.
	// TechnoClass's entries answer false; FootClass overrides them (its
	// bodies are every foot class's).
	// gamemd 0x459E10 TechnoClass::EnterTankBunker()
	virtual bool EnterTankBunker() { return false; }
	// gamemd 0x459E20 TechnoClass::EnterBattleBunker()
	virtual bool EnterBattleBunker() { return false; }
	// gamemd 0x459E30 TechnoClass::GarrisonStructure()
	virtual bool GarrisonStructure() { return false; }

	// Slot 212 (+0x350): false for a TechnoClass; BuildingClass answers
	// for its power.
	// gamemd 0x701190 TechnoClass::IsPowerOnline() const
	virtual bool IsPowerOnline() const { return false; }

	// Slot 9 (+0x24): what an object gets once its type and owner are
	// known. IsOwnedByCurrentPlayer is set from the owner (left alone
	// without one). Nothing more without a type (slot 33). Otherwise: a
	// planning token unless it has one (CreatePlanningToken); a
	// SpawnManager for a type with Spawns and a SlaveManager for one with
	// Enslaves; from weapon 0's warhead a CaptureManager (MindControl; the
	// weapon's Damage is the number of victims, InfiniteMindControl is
	// handed on), for anything but a building a ParasiteClass (Parasite)
	// and a TemporalClass (Temporal; its WarpPerStep is the weapon's
	// Damage); an AirstrikeClass for a type with an AirstrikeTeam above
	// 0; a CanDisguise + PermaDisguise type is disguised as its owner's
	// side's disguise infantry of the rules (side 0 Allied, 1 Soviet,
	// else Third); the turret and barrel recoil settings are the type's;
	// IsTurretRotateSoundPlaying becomes 1 and TurretIsRotating 0.
	// AircraftClass (0x413F80), BuildingClass (0x442C40), InfantryClass
	// (0x517CC0) and UnitClass (0x746810) override it; the constructors
	// call this body directly.
	void Init() override;

	// (?) Picks weapon `index` of a multi-weapon type as the current one:
	// CurrentWeaponNumber and the type's TurretWeapon for it as
	// CurrentTurretNumber; an index outside 0 .. 17 picks weapon 0.
	// Nothing for an IsChargeTurret type. Named by behavior.
	void SetCurrentWeaponNumber(int index);

	// (?) Makes the object's planning token: a new PlanningTokenClass for
	// it, listed in PlanningTokenClass::Array (when the vector takes it)
	// and stored through SetPlanningToken. Named by behavior.
	void CreatePlanningToken();

	// YRpp's name: the object's death weapon goes off where it stands. The
	// weapon is the type's DeathWeapon, else the turret weapon (slot 253),
	// else [CombatDamage] DeathWeapon; the damage is that weapon's Damage
	// times the type's DeathWeaponDamageModifier, or half the type's
	// Strength for the rules' weapon, truncated, plus `additionalDamage`.
	// The projectile, made at the object by the weapon's Projectile with
	// its Warhead and Bright, takes the weapon, is taken off the map,
	// detonates at the object's coordinates and is released. Answers the
	// damage, 0 when there is no weapon at all.
	int FireDeathWeapon(int additionalDamage);

	// YRpp's name: an AI house's answer to `enemy` attacking this object.
	// Nothing for a null enemy, an ally, a human owner, an enemy in limbo,
	// an armed object in a campaign, an enemy other than infantry or a
	// vehicle, an Insignificant type, or an enemy foot whose 0x650 timer
	// is still running. Otherwise teams below [AI] SuspendPriority let
	// their members go, then the owner's infantry and vehicles (alive, of
	// no team or a base-defense one, recruitable both ways, armed,
	// recruitable by their mission outside a campaign, able to fire at
	// the enemy, in the same zone as this object; vehicles also no
	// harvester and in no bunker) are valued (0x4D97A0) while the enemy's
	// threat times ComputerBaseDefenseResponse is left: a negative value
	// counts against it, the six best are kept. Those, the best first,
	// rescue (66 rolls in 100, never for a team) or area-guard,
	// remember this object and target the enemy until their threats pass
	// what is wanted; then an enemy foot's 0x650 timer starts for
	// BaseDefenseDelay minutes.
	void BaseIsAttacked(TechnoClass * enemy);

	// (?) What a shot of `weapon` is expected to take off `target`: 0 for
	// no target, a sonic weapon or one firing through the fire particles;
	// a Damage of 0 or less as it is. Otherwise Damage times the owner's
	// and this object's FirepowerMultiplier (and [General] VeteranCombat
	// with the FIREPOWER ability), divided by the target owner's armor
	// multiplier for this object's type (quirk kept: not the target's)
	// times this object's ArmorMultiplier (likewise), divided by
	// VeteranArmor when the target has STRONGER, at least 1, through
	// MapClass::GetTotalDamage against the target's armor at distance 0.
	// Named by behavior; the targeting code takes it off the target's
	// EstimatedHealth.
	int EstimateDamage(TechnoClass * target, WeaponTypeClass * weapon);

	// (?) A DistributedFire object's choice among the targets of its last
	// threat scan (CurrentTargets, their values in
	// CurrentTargetThreatValues): AttackedTargets forgets the targets no
	// longer listed; the highest value (above 0) among the listed targets
	// it has not attacked is targeted (slot 242); when there is none of
	// those, or nothing was attacked, AttackedTargets is emptied and the
	// highest of all is targeted (null when no value is above 0). With
	// nothing listed AttackedTargets is emptied and the target left alone.
	// Named by behavior.
	void PickDistributedFireTarget();

	// Slot 91 (+0x16C): the techno part of taking `*damage`. Unless the
	// defenses are ignored or the damage heals, it is divided by the
	// owner's armor multiplier times ArmorMultiplier and, with STRONGER,
	// by [General] VeteranArmor (at least 1), and nothing happens to a
	// TypeImmune object hit by its own kind of its own house. An iron
	// curtain flashes and takes nothing, nor does an object being warped
	// out; DamageReducesReadiness takes ammunition. A bunkered object is
	// spared what does not penetrate the bunker; the warhead's Radiation,
	// PsychicDamage and Poison spare the immune, an ally's weapon spares
	// without AffectsAllies, and a Psychedelic one drives berserk instead.
	// Then ObjectClass's body deals the damage; the owner's anger rises at
	// the attacker's house; a building with EligibleForDelayKill killed by
	// a CausesDelayKill warhead lives on at 1 with its C4 timer (PostMortem).
	// The radar flash and a disguise's blink follow; the dead free their
	// slaves, drains and captives, sound, unlink, stun, leave debris,
	// throw out (and kill) passengers, fire their death weapon and set off
	// an attached bomb; the damaged sound and call the base's defenders,
	// or the yellow ones complain; the attacked remember it, smoke, and
	// retaliate or scatter.
	DamageState ReceiveDamage(int * damage, int distance, WarheadTypeClass * warhead, ObjectClass * attacker,
		bool ignoreDefenses, bool preventPassengerEscape, HouseClass * attackingHouse) override;

	// Slot 26 (+0x68): how the object is drawn (YRpp VisualType: 0 normal,
	// 1 indistinct, 2 darken, 3 shadowy, 4 ripple, 5 hidden). An Invisible
	// type is normal to the player at this computer when it is theirs and
	// hidden otherwise (outside Armageddon). Normal when not cloaking, in
	// Armageddon, or for a building. Cloaked: with `specificOwner` (its
	// low byte), shadowy when `whoIsAsking` senses the cell (hidden without
	// one); otherwise shadowy without a game window, for the player's own,
	// on a cell the player senses, or outside a campaign when the owner
	// and the player are allied both ways, else hidden. Cloaking or
	// uncloaking: by the share of [General] CloakingStages done (in 256ths):
	// below 64 indistinct, 128 darken, 192 shadowy; then shadowy for the
	// player's own (without `specificOwner`), ripple below 255, else
	// hidden; normal at stage 0.
	int VisualCharacter(short specificOwner, HouseClass * whoIsAsking) const override;

	// Slot 213 (+0x354): remembers voice `index` as the one to play next,
	// when move feedback is on, the index is one and the owner is the
	// house at this computer.
	virtual void QueueVoice(int index);

	// Slots 214 to 218 (+0x358 ... +0x368): the voice responses. Each plays
	// (QueueVoice) the type's sound for the event; VoiceEnter and
	// VoiceHarvest fall back on VoiceMove, VoiceCapture on VoiceEnter.
	// VoiceSelect and VoiceMove pick one of the type's list at random
	// (nothing for an empty list); VoiceSelect uses the enslaved list for a
	// slave and the deactivated list for a deactivated object.
	virtual void VoiceEnter();
	virtual void VoiceHarvest();
	virtual void VoiceSelect();
	virtual void VoiceCapture();
	virtual void VoiceMove();

	// Slot 219 (+0x36C): the deploy voice (YRpp's name). Unless
	// unknown_bool_4F8 holds it back, an infantry in its deploy sequence
	// plays the type's VoiceUndeploy (nothing when it has none) and
	// anything else the type's VoiceDeploy (when it has one); the byte is
	// cleared either way. BuildingClass overrides it (0x459C20).
	virtual void VoiceDeploy();

	// Slot 220 (+0x370): the attack voice for `target` (YRpp's name;
	// YRpp answers int, the callers drop it). The weapon SelectWeapon
	// (slot 185) picks for the target: a healing weapon (Damage below 0) of
	// a type named "FV" (the IFV) says the rules' VoiceIFVRepair;
	// otherwise the type's primary or secondary weapon voice, the elite
	// ones for an elite techno. A voice of -1 falls back on one of the
	// type's VoiceAttack list at random (nothing for an empty list).
	virtual void VoiceAttack(AbstractClass * target);

	// Slot 221 (+0x374, YRpp's name): the player asked this techno for an
	// event of `type` (Idle, Scatter, Deploy ...) by a command. An event of
	// that type for this techno (TargetClass of it) from the current
	// player's house; while planning mode is on (Planning::IsActive) it is
	// refused with a warning (Planning::WarnEventKind) and the answer is
	// false; otherwise it is queued on EventClass::OutList (nothing when
	// the queue is full) and the answer is true.
	virtual bool ClickedEvent(EventType type);

	// Slot 222 (+0x378): the player gave this techno `mission` with a
	// click (YRpp's name; YRpp types `target` ObjectClass * and the two
	// cells CellClass *, but the callers pass cells and objects in all
	// three: each only reaches TargetClass or the planned event, which
	// take any AbstractClass). Attack or Move becomes mission 0x1D when an
	// attack-move is asked for (Game::AttackMoveRequested) and the techno
	// can attack on the move (slot 304). While planning mode is on
	// (Planning::IsActive) the order goes into the plan as a MegaMission
	// event with `nearestCell` as its follow target
	// (Planning::QueueMegaMission) and the answer is false. Otherwise the
	// techno says the voice of the mission (MoveFeedback): Harvest
	// VoiceHarvest, Attack VoiceAttack(target), Move and 0x1D VoiceMove,
	// Enter VoiceEnter, Capture VoiceCapture, Unload VoiceDeploy, any
	// other one of the type's VoiceSpecialAttack list at random; then the
	// MegaMission event goes out (EventClass::QueueMegaMission) and the
	// answer is true. AircraftClass's entry (0x417CA0) only calls this.
	virtual bool ClickedMission(Mission mission, AbstractClass * target, AbstractClass * targetCell, AbstractClass * nearestCell);

	// Slot 223 (+0x37C): the EMP lock is still counting down.
	// gamemd 0x70EFD0 TechnoClass::IsUnderEMP() const
	virtual bool IsUnderEMP() const { return static_cast<int>(EMPLockRemaining) > 0; }

	// Slots 224 and 225 (+0x380, +0x384): false for a TechnoClass (the
	// shared stubs 0x459E40 and 0x41BF80). FootClass overrides 224.
	virtual bool IsParalyzed() const;
	virtual bool CanCheer() const;

	// Slot 226 (+0x388), YRpp Cheer: nothing for a TechnoClass (one word
	// is taken). InfantryClass overrides it (0x522C00, not declared yet).
	// gamemd 0x41BF90 TechnoClass::Cheer(bool)
	virtual void Cheer(bool force) { (void)force; }

	// Slot 227 (+0x38C): the type's Speed, 0 without a type. No class
	// overrides it.
	virtual int GetDefaultSpeed() const;

	// Slot 228 (+0x390): one round less, never below zero (an Ammo of -1,
	// unlimited, stays).
	// gamemd 0x70D670 TechnoClass::DecreaseAmmo()
	virtual void DecreaseAmmo() { if (Ammo > 0) { --Ammo; } }

	// (?) Slot 229 (+0x394), YRpp's name: `passenger` joins the passengers
	// (PassengersClass::AddPassenger), and for a passenger that is not
	// null the type's EnterTransportSound plays at the object's position.
	// FootClass overrides it (YRpp calls that entry EnterAsPassenger); a
	// building keeps this one.
	virtual void AddPassenger(FootClass * passenger);

	// Slot 230 (+0x398), YRpp CanDisguiseAs: whether the weapon this
	// object would use against `target` (slot 185, slot 254) can take its
	// look. No weapon: no. A tree (Terrain): with [General] (?) +0x17E9
	// set or a disguising weapon (WeaponTypeClass +0x138). Anything else
	// needs the disguising weapon and either a cell whose overlay IsARock
	// or a disguised techno whose disguise house (slot 52) is none.
	virtual bool CanDisguiseAs(AbstractClass * target) const;

	// Slot 231 (+0x39C), YRpp TargetAndEstimateDamage: a look for a
	// target. Notes the frame (+0x4FC) and restarts TargetingTimer
	// ([General] GuardAreaTargetingDelay on the Area_Guard mission, else
	// NormalTargetingDelay, plus 0-2 frames of the scenario's generator).
	// A target kept while ShouldLoseTargetNow is set is dropped when the
	// weapon for it is ILLEGAL or RANGE, or CANT without a spawn manager
	// (with one, the spawn manager's target is reset instead). Without a
	// target, slot 241 is asked for the best of the Range and Area kinds
	// of `threat` around `coords`: a DistributedFire type picks among the
	// scanned targets instead (0x709550, the answer unused); otherwise
	// the answer is taken (slot 242) and, when it is a techno and the
	// weapon for the target is not Inaccurate, its EstimatedHealth goes
	// down by EstimateDamage. Whether the object has a target now. Every
	// techno's entry.
	virtual bool TargetAndEstimateDamage(CoordStruct * coords, unsigned threat);

	// Slot 232 (+0x3A0), YRpp Stun: drops target (slot 242) and
	// destination (slot 288, with `true`), tells every radio contact
	// NotifyUnlink (slot 160), and, unless it is a FootClass a locomotor
	// weapon holds (IsAttackedByLocomotor), has its spawn manager kill
	// its nodes and reset its target and takes itself off the map
	// (Disappear(true), slot 55); deselects itself last (slot 84). Also
	// BuildingClass's entry; FootClass overrides it (0x4D5660: destination
	// and locomotor first).
	virtual void Stun();

	// Slot 233 (+0x3A4), YRpp TriggersCellInset: whether an area-fire
	// object (slot 248) stands near enough `target` for its deploy weapon's
	// warhead (slot 252) to reach: the cell distance between the two
	// (whole cells, truncated) at most the warhead's CellSpread less its
	// CellInset. False without that weapon. No class overrides it.
	virtual bool TriggersCellInset(AbstractClass * target);

	// Slot 234 (+0x3A8): whether weapon `weaponIndex` reaches `target`
	// from where the object is (InRange below); true without a target,
	// false without a weapon in the slot. A weapon with CellRangefinding
	// measures from the middle of the object's cell (a bridge higher when
	// the object is on one); an object in the air measures from the
	// target's height. Every class of the chain uses this body.
	virtual bool IsCloseEnough(AbstractClass * target, int weaponIndex) const;

	// Slot 235 (+0x3AC), YRpp IsCloseEnoughToAttack: whether the weapon
	// this object would pick against `target` (slot 185) reaches it (slot
	// 234). No class overrides it.
	virtual bool IsCloseEnoughToAttack(AbstractClass * target) const;

	// (?) Slot 236 (+0x3B0): whether the weapon the object would pick
	// against the cell under `coords` (slot 185) reaches that cell (slot
	// 234). No class overrides it. Named by behavior.
	virtual bool IsCloseEnoughToAttackCoords(CoordStruct const * coords) const;

	// (?) Slot 237 (+0x3B4): whether the object is close enough to
	// `target` for an attack it starts by itself: with a NeverUse weapon
	// in the slot GetSecondaryWeaponIndex names (slot 250) that weapon
	// must reach (slot 234); otherwise the weapon it would pick must (slot
	// 235). No class overrides it. Named by behavior.
	virtual bool IsCloseEnoughAuto(AbstractClass * target) const;

	// Slot 238 (+0x3B8), YRpp's name: the object was destroyed by
	// `killer` (the player hears of a loss). TechnoClass's entry is the
	// return-zero stub 0x4C9150; FootClass and BuildingClass have bodies.
	virtual void Destroyed(ObjectClass * killer) = 0;

	// Slot 64 (+0x100): a TechnoClass lets nothing out (0, YRpp
	// KickOutResult::Failed); BuildingClass overrides it.
	// gamemd 0x7099D0 TechnoClass::KickOutUnit(TechnoClass *, CellStruct)
	int KickOutUnit(TechnoClass * techno, CellStruct cell) override { (void)techno; (void)cell; return 0; }

	// Slot 125 (+0x1F4): keeps the target in LastTarget, lets MissionClass
	// suspend the running mission and takes `target` as the target.
	void Override_Mission(Mission mission, AbstractClass * target, AbstractClass * destination) override;

	// Slot 126 (+0x1F8): when MissionClass brings the suspended mission
	// back, LastTarget is the target again.
	bool Mission_Revert() override;

	// Slot 239 (+0x3BC), YRpp GetFireErrorWithoutRange: GetFireError
	// (slot 240) with no range check.
	virtual int GetFireErrorWithoutRange(AbstractClass * target, int weaponIndex);

	// Slot 240 (+0x3C0), YRpp GetFireError: why weapon `weaponIndex`
	// cannot fire at `target` now, as YRpp's FireError: 0 OK, 1 AMMO, 3
	// REARM, 5 ILLEGAL, 6 CANT, 8 RANGE, 9 CLOAKED. ILLEGAL for no
	// target, a slave, an object warping out, deactivated or sinking, a
	// target it drains or that carries it, a foot held by a magnetron; for
	// a techno target in limbo, berserk-friendly to a berserk object,
	// Unnatural to a Natural type, immobilized, iron-curtained (to a
	// computer house), tethered and BalloonHover on the ground. A target
	// hidden from the owner (VisualCharacter 5 and no sensor on its cell)
	// is CANT unless the object deals no combat damage (CombatDamage) and
	// the target's owner is allied. Then the weapon (slot 254): CANT without one, for an Ion
	// Sensitive weapon while ion storms keep it offline, under EMP (but a
	// visceroid). The weapon's own rules (drain, bunker range, deploying
	// vehicles, psionics, magnetrons, open-topped transports, temporal,
	// spawners, the other weapon's particle systems and waves, AA and AG,
	// naval and land targeting, magnetic beams, firing sync frames, the
	// rearm timer, the weapon's own particle systems, ammunition,
	// DecloakToFire, HunterSeeker, parasites, mind control, armor verses,
	// Ivan bombs, bridges) follow in the executable's order; with
	// `checkRange` an unreachable target is RANGE (slot 234).
	virtual int GetFireError(AbstractClass * target, int weaponIndex, bool checkRange);

	// Slot 241 (+0x3C4), YRpp GreatestThreat: the best target of the kinds
	// `threat` names (YRpp ThreatType bits) around `coords`, only of the
	// owner's chosen enemy with `onlyTargetHouseEnemy`; null for none.
	// With neither bit 0 nor bit 1 every techno on the ground (and, with
	// bit 2, every aircraft) is weighed (CanAutoTargetObject); else the
	// cells ring by ring out to the guard range (bit 0: GetGuardRange(0),
	// bit 1: 1, 2 on patrol) or the weapons' reach (TryAutoTargetObject),
	// the aircraft near them from AircraftTrackerClass with bit 2; with no
	// target a wall worth shooting (WallTargetMargin) comes back as its
	// cell. Counts its calls in GreatestThreatCalls.
	virtual AbstractClass * GreatestThreat(unsigned threat, CoordStruct * coords, bool onlyTargetHouseEnemy);

	// Slot 242 (+0x3C8): takes `target` as the thing to shoot at; null
	// drops the target. The low byte of ShouldLoseTargetNow is cleared
	// first, and nothing more happens when `target` is the target already.
	// Otherwise the air strike this object owns is called off, then:
	// - an aircraft that is a spawn (not a missile) with ammunition left,
	//   in the middle of its attack (Mission::Attack, status 5 to 9),
	//   loses its ammunition and gets no target, so it flies home;
	// - a techno in a bunker (not the bunker building itself) is swapped
	//   for the bunker when this object's temporal weapon is at work, its
	//   weapon 0 has a locomotor warhead or it owns an air strike;
	// - this object itself becomes the cell it stands in;
	// - a dead object, a sinking FootClass and a dying infantry give no
	//   target; anything else is the target.
	// Without a target the spawn manager is told to drop its own and the
	// burst starts over; the fire particle system is told to die when the
	// new target is not close enough to attack (slot 235). Also
	// FootClass's, UnitClass's and AircraftClass's entry; BuildingClass
	// (0x443B90) and InfantryClass (0x51B1F0) override it (converted).
	virtual void SetTarget(AbstractClass * target);

	// Slot 243 (+0x3CC), YRpp Fire: fires weapon slot `weaponIndex` at
	// `target` (nothing in Armageddon mode, without a target or a weapon,
	// at a target in limbo). The bullet made, or null. In order:
	// - a Suicide weapon kills the firer (its type's Strength as damage
	//   with [CombatDamage] C4Warhead, defenses ignored) and makes nothing;
	// - a weapon firing through a particle system or wave this object
	//   still has running makes nothing;
	// - a Spawner weapon hands the target to the spawn manager and, for a
	//   firer the player cannot see (or does not own), reveals as below;
	// - a DrainWeapon starts draining a Drainable techno target (slot 242
	//   drops the target afterwards);
	// - otherwise the aim is the target's (a SprayAttack type walks eight
	//   offsets around itself burst by burst; an AreaFire weapon aims at
	//   its own cell and the target becomes that cell), the damage is
	//   scaled by the house's and the object's firepower, veterancy and the
	//   garrison, bunker and open-topped multipliers; a DiskLaser weapon
	//   fires a floating disc's laser instead; else the projectile makes a
	//   bullet with a speed for the distance, aimed at the target's lead
	//   position, scattered when Inaccurate, launched by the arc ballistics
	//   or a fan of RadialFireSegments, and the muzzle effects follow:
	//   recoil, particle systems, the burst and rearm timer (GetROF, halved
	//   when berzerk), the muzzle animation, the report sound, sonic or
	//   magnetron wave, target laser, laser, tesla bolt, radiation beam or
	//   eruption; one round less (slot 228), the firing frame is noted.
	// - LimboLaunch puts the firer into the bullet; DistributedFire and
	//   FireOnce let the target go.
	// UnitClass (0x741340), InfantryClass (0x51DF60) and AircraftClass
	// (0x415EE0) override it.
	virtual BulletClass * Fire(AbstractClass * target, int weaponIndex);

	// Slot 244 (+0x3D0): drops destination, target and archive target and
	// forces the Guard mission.
	virtual void Guard();

	// Slot 245 (+0x3D4): the object changes hands to `house`; false, with
	// nothing done, when it is the owner already (`announce` is not read
	// by this body). The player's selected object is deselected (slot
	// 84); target and destination go (slots 242, 288), and ArchiveTarget
	// unless a unit is in the middle of deploying; the object is told to
	// Guard (slot 122) unless it is Selling, or a deploying simple
	// deployer unit that is Unloading; a spawn manager loses its spawns
	// and the planned path is forgotten. The old owner registers the loss
	// (on the map only) and stops tracking it; the new one gains the
	// type's cost for the old owner in PointTotal, tracks it, and counts
	// one more unit (unit, aircraft, infantry) or building of the old
	// owner's ArrayIndex destroyed unless the type is DontScore; the old
	// owner's WhoLastHurtMe becomes the new owner's country index. On the
	// map the object is marked Up, made untargetable
	// (BecomeUntargetable), marked ChangeRedraw, its threat taken off its
	// cell (a foot's LastMapCoords, else the cell under it) and its sight
	// taken back (slot 291). Then Owner changes (IsOwnedByCurrentPlayer
	// with it); on the map the threat is put back for the new owner and
	// the gain registered; OriginallyOwnedByHouse is cleared; a Rescue
	// mission, current or queued, is replaced by Guard at once (slot
	// 124). On the map, unless it is a WeaponsFactory building that is
	// Unloading or its first radio link is a WeaponsFactory building,
	// destination and target go once more and it enters idle mode (slot
	// 289); a radar-tracked object is tracked afresh; the sight is
	// updated (slot 290). FootClass (0x4DBED0), BuildingClass (0x448260)
	// and UnitClass (0x7463A0) override it. tests/fakes.h records the
	// call; the body is tested by its qualified name.
	virtual bool SetOwningHouse(HouseClass * house, bool announce);

	// Slot 246 (+0x3D8), YRpp's name: a blast rocks the object (a voxel
	// vehicle tilts away from `from`; `force` is the blast's damage / 100,
	// at most 4). The one body every techno class has: only for a voxel
	// type (IsVoxel's test, inlined). The strength is (0.04 - 0.000025 *
	// distance) * force / the type's Weight, nothing when the distance is
	// under 0.00002 or the strength under 0.01, and at most 0.05. The flat
	// direction from `from` (X from the blast, Y toward it, as written) is
	// turned into the body's frame (PrimaryFacing): its forward part times
	// the strength (half of it without `unknown`) becomes
	// RockingForwardsPerFrame, the length of its sideways part, signed so
	// that the two parts rebuild the direction, times minus the strength
	// RockingSidewaysPerFrame. tests/fakes.h records the call.
	virtual void vt_entry_3D8(CoordStruct const * from, float force, bool unknown);

	// Slot 247 (+0x3DC), YRpp Crash: starts the object's crash to the
	// ground, false when it does not crash. 0x459E50 (xor al, al; ret 4)
	// is TechnoClass's and BuildingClass's entry; FootClass overrides it.
	// gamemd 0x459E50 TechnoClass::Crash(ObjectClass *)
	virtual bool Crash(ObjectClass * killer) { (void)killer; return false; }

	// Slot 248 (+0x3E0): the deploy weapon (slot 252) has a type with
	// AreaFire.
	virtual bool IsAreaFire() const;

	// Slot 249 (+0x3E4), YRpp's name: 1 unless the type has SprayAttack.
	// Slot 251 has the same body.
	virtual int IsNotSprayAttack() const;

	// Slot 250 (+0x3E8): weapon slot 1.
	// gamemd 0x70DD90 TechnoClass::GetSecondaryWeaponIndex() const
	virtual int GetSecondaryWeaponIndex() const { return 1; }

	// Slot 251 (+0x3EC), YRpp's name: slot 249 again, its body copied.
	virtual int IsNotSprayAttack2() const;

	// Slot 252 (+0x3F0): the weapon a deployed object fires: weapon slot
	// IsNotSprayAttack() (the secondary, or the primary of a SprayAttack
	// type).
	virtual WeaponStruct * GetDeployWeapon() const;

	// Slot 253 (+0x3F4): the weapon the turret shows: the current weapon on
	// a multi-turret type, otherwise weapon 0. No class overrides it.
	virtual WeaponStruct * GetTurretWeapon();

	// Slot 254 (+0x3F8): weapon slot `index` of this object: the elite
	// weapon of an elite when the type has one there, else the normal one;
	// -1 gives null.
	virtual WeaponStruct * GetWeapon(int index);

	// Slot 255 (+0x3FC): the type's Turret. BuildingClass overrides it.
	virtual bool HasTurret() const;

	// Slot 256 (+0x400). 0x41BFB0 answers false; BuildingClass overrides it.
	virtual bool CanOccupyFire() const;

	// Slot 257 (+0x404): cells a garrison's weapons reach beyond
	// [CombatDamage] OccupyWeaponRange: none. BuildingClass overrides it.
	// gamemd 0x41BFC0 TechnoClass::GetOccupyRangeBonus() const
	virtual int GetOccupyRangeBonus() const { return 0; }

	// Slot 258 (+0x408): xor eax, eax.
	// gamemd 0x41BFD0 TechnoClass::GetOccupantCount() const
	virtual int GetOccupantCount() const { return 0; }

	// Slot 259 (+0x40C), YRpp OnFinishRepair: back to full health (Health
	// and EstimatedHealth at the type's Strength), marked changed (slot
	// 73). A building also leaves the repair state (slot 103), its damaged
	// animations follow the health (ToggleDamagedAnims: health at or below
	// [AudioVisual] ConditionYellow) and BuildingRepairedSound plays at
	// it. No class overrides it.
	virtual void OnFinishRepair();

	// Slot 260 (+0x410), YRpp UpdateCloak: the frame's step of the
	// cloak (`force` is not read). BuildingClass has its own (0x454DB0);
	// tests/fakes.h counts the calls, the body is tested by its qualified
	// name.
	//
	// Uncloaked: an object that cannot cloak by itself (not IsCloakable,
	// or under EMP, paralyzed, being warped out or warping in) goes on only
	// as a veteran or elite with the CLOAK ability. One whose first radio
	// link is a WeaponsFactory building stops there. The cloak stage steps
	// (its timer run out and a rate set: Value up by Step, the timer
	// started again with the rate; HasChanged says whether it stepped).
	// When it is ready to cloak (slot 168) it cloaks (slot 280, with the
	// sound) - while its health is at or below [AudioVisual] ConditionRed
	// only on a random 0..99 below 4.
	//
	// Otherwise the stage steps the same way and is kept at 0 or above;
	// then by CloakState: cloaking (1) - marked changed (slot 73), a stage
	// without a rate gets rate 1 (its timer started at 1); by how it looks
	// (slot 26, asked for its own owner): darkened, a badly hurt object
	// (health at or below ConditionRed) uncloaks silently (slot 279) on a
	// random 0..99 below 10; shadowy or hidden, it is cloaked: CloakState
	// 2, the stage at 0 without a rate (its timer started at 0), marked
	// changed; a unit carrying a flag (FlagHouseIndex) is revealed (slot
	// 63) instead of disappearing, otherwise the technos aiming at it
	// whose house senses its cell, or of its own house, are collected
	// (TechnoClass::Array from the end), it disappears for the moment
	// (slot 55) and they aim at it again (slot 242), last collected
	// first; a computer's unit then scatters (slot 93, the zero
	// coordinates, the mission ignored). Cloaked (2): it uncloaks (with the
	// sound) when it should not be cloaked (slot 169). Uncloaking (3):
	// marked changed; looking normal, it is uncloaked: the stage at 0
	// without a rate, CloakState 0, CloakDelayTimer started at [General]
	// CloakDelay minutes (x 900, truncated), marked changed again; looking
	// indistinct, it cloaks again (silently) when ready to.
	virtual void UpdateCloak(bool force);

	// Slots 261 and 262 (+0x414, +0x418), YRpp CreateGap / DestroyGap: a
	// gap generator starts and stops covering the cells around it for
	// the player at this computer.
	//
	// CreateGap: only with a current player, for an object that is not
	// generating yet and has power (slot 212). GapRadius is taken from
	// the type's GapRadiusInCells on first use; the centre is the
	// object's cell, moved down the screen by its height as
	// MapClass::RevealArea2 does. Every cell within radius + 1 of it (a
	// squared distance below (radius + 1) squared) of a generator that is
	// not the player's, not an ally's and while the player is not
	// defeated is covered once more (ShroudCounter up unless it is 1 or
	// negative, GapsCoveringThisCell up, and a covered cell loses
	// AltCellFlag::Mapped and NoFog); for the player's own, an ally's or
	// a defeated player the cell's +0x13C count goes up instead. The
	// player's Visionary flag is cleared, the radar is redrawn
	// (RadarClass::sub_657CE0) and the sidebar flagged for a redraw.
	//
	// DestroyGap: the reverse for an object that is generating:
	// GapsCoveringThisCell down, and - only while the player has a spy
	// satellite (SpySatActive) - a cell no gap covers any more gets
	// ShroudCounter down and, at 0 or below, Mapped and NoFog back.
	virtual void CreateGap();
	virtual void DestroyGap();

	// Slot 263 (+0x41C), YRpp vt_entry_41C: the frame's step of the body's
	// tilt (AngleRotatedSideways / AngleRotatedForwards, radians, rocked
	// by RockingSidewaysPerFrame / RockingForwardsPerFrame). No class
	// overrides it.
	//
	// Sinking: only while the forward tilt is under pi/4 either way, it
	// tips 0.01 further: forward when the body faces eighth 1 to 5 of the
	// circle (((facing >> 12) + 1) >> 1), back otherwise; nothing else.
	//
	// Crashing: both tilts take their rocking; a BalloonHover type's tilts
	// are then kept above -pi/4, and the sideways one below pi/4 too (the
	// forward one is not capped above).
	//
	// Otherwise, sideways and then forward alike: a tilt beyond pi/2
	// either way counts as tipped over. Without rocking the tilt goes to
	// 0. With it, the tilt takes its rocking; a body that is not tipped
	// and has no DirectRockerLinkedUnit is stopped at pi/4 (0.31415927
	// forward for a foot that IsCrushingSomething) when the step crosses
	// it, its rocking then 0. The rocking then turns the tilt back toward
	// level: by 0.002 the wrong way for a tipped body; by FallBackCoefficient
	// x 0.002 for a linked one; otherwise by 0.005 (sideways, 0.002 while
	// still swinging away from level). A tilt that started more than
	// 0.00002 from level and comes within it is levelled, its rocking 0.
	// The forward limit is compared with the new tilt as stored (a float),
	// the sideways one with the unrounded sum. A tilt past pi either way
	// destroys the object: its full Strength as damage of the C4Warhead
	// (slot 91), defenses ignored.
	virtual void vt_entry_41C();

	// Slot 264 (+0x420): something that senses came or went on the
	// object's cell. A cloaked object of another house than the player's
	// whose cell the player does not sense is deselected (slot 84). An
	// object under its owner's cloak generator that is ready to cloak
	// (slot 168) cloaks at once (slot 280, with the sound): the technos
	// aiming at it whose house senses its cell, or that belong to its own
	// house, are collected from TechnoClass::Array (walked from the end)
	// before and are given it as target again (slot 242) afterwards, last
	// collected first. No class overrides it.
	virtual void Sensed();

	// Slot 265 (+0x424): one round of ammunition back when the reload timer
	// has run out and the magazine is not full, then the next reload.
	virtual void Reload();

	// Slot 266 (+0x428), YRpp vt_entry_428: nothing for a TechnoClass.
	// InfantryClass looks for something to shoot.
	// gamemd 0x41BFE0 TechnoClass::vt_entry_428()
	virtual void vt_entry_428() {}

	// Slot 267 (+0x42C): the target's center while attacking, else the
	// object's own location.
	virtual CoordStruct * GetAttackCoordinates(CoordStruct * result) const;

	// Slot 268 (+0x430): not phasing in (slot 118 negated). No class
	// overrides it.
	virtual bool IsNotWarpingIn() const;

	// Slot 269 (+0x434), YRpp vt_entry_434: false (its one argument not
	// read). No class overrides it.
	// gamemd 0x41BFF0 TechnoClass::vt_entry_434(DWORD) const
	virtual bool vt_entry_434(unsigned unknown) const { (void)unknown; return false; }

	// Slot 270 (+0x438): the action lines of a selected techno (YRpp
	// leaves the slot unnamed; the name is FootClass's override's,
	// 0x4DC060): ret 8, nothing drawn.
	// gamemd 0x459E60 TechnoClass::DrawActionLines(bool, bool)
	virtual void DrawActionLines(bool force, bool dashed) { (void)force; (void)dashed; }

	// Slot 271 (+0x43C): the draw flags of a disguise that blinks: while
	// the blink timer runs for an object the player does not control the
	// flags pass unchanged, otherwise bits 2 or 4 are added by the phase of
	// a 256-frame cycle since the disguise was made.
	virtual unsigned GetDisguiseFlags(unsigned existingFlags) const;

	// Slot 272 (+0x440), YRpp IsClearlyVisibleTo: whether `house` sees the
	// object as it is. Yes while the disguise blink timer runs for an
	// object the player does not control. A disguised object of the
	// player's is not, in the part of each 256-frame cycle (since 64
	// frames before the disguise was made) from 0x48 to 0x77. Otherwise a
	// disguised object on a cell is seen through only where the cell's
	// disguise sensors count `house` (DisguiseSensors_InclHouse with its
	// ArrayIndex); anything else is.
	virtual bool IsClearlyVisibleTo(HouseClass * house) const;

	// Slot 273 (+0x444), YRpp DrawVoxel: draws `voxel` (frame `frame` of
	// its motion data, by `matrix`) at `location`, cut to `bounds`, on
	// DSurface::Temp. The flags as DrawObject's (slot 26's darkening, here
	// with Flat and Warp for a Ripple; nothing for Hidden; `removeFlags`
	// set skips them), warping (not for a TerrainPalette unit) and the
	// disguise blink (slot 271, not for a TerrainPalette unit), then Alpha,
	// less `removeFlags`. Brightness: slot 281 on `intensity`, then the
	// Iron Curtain and airstrike tints as DrawObject's. With a key (not
	// -1), a cache and a type whose DisableVoxelCache is off, the
	// picture cached under the key is drawn when there is one; otherwise,
	// with a body and motion data, the voxels are drawn and blitted
	// (RenderVoxel) and, with a key, the picture is stored in
	// VoxelCachePool::Instance under it; when the pool is full every
	// type's caches are dropped (ObjectTypeClass::DestroyVoxelCaches) and
	// the picture stored again (null kept when that fails too). A unit's
	// picture grows UnitClass::TerrainPaletteArea.
	virtual void DrawVoxel(VoxelStruct const & voxel, int frame, int key, IndexClass<VoxelCacheStruct *> * cache,
		RectangleStruct const * bounds, Point2D const * location, Matrix3D const * matrix, int intensity, int tint,
		unsigned removeFlags);

	// Slot 274 (+0x448), YRpp's name: nothing for a TechnoClass (two
	// words are taken: DrawExtras, 0x6F5190, passes its location and
	// bounds).
	// gamemd 0x6F60C0 TechnoClass::vt_entry_448(DWORD, DWORD)
	virtual void vt_entry_448(Point2D const * location, RectangleStruct const * bounds) const
	{
		(void)location;
		(void)bounds;
	}

	// Slot 275 (+0x44C), YRpp DrawHealthBar: the health pips over the
	// object at `location` (its screen point), cut to `bounds`, drawn on
	// DSurface::Temp through PALETTE_PAL from PIPS.SHP; every class keeps
	// TechnoClass's entry. A building (its height asked and not used): a
	// diagonal bar along its extent (type slot 31) - the screen points of
	// the extent's far corner, its near-side corner and that corner at
	// ground level, the bar (half the corners' height difference) pips long;
	// the health fraction of them (at least 1, at most the bar) in frame 2
	// for yellow health, 4 for red, else 1, the rest in frame 0, each pip
	// 4 pixels left and 2 down of the one before. Others: the selection
	// bracket (PIPBRD.SHP, frame 1 for infantry, 0 otherwise) when it is
	// selected, then the health fraction of 8 pips (infantry) or 17, 2
	// pixels apart, in frame 16, 17 at ConditionYellow or below, 18 at
	// ConditionRed or below, the empty part not drawn; both raised by the
	// type's PixelSelectionBracketDelta. The pip-scale pips (slot 276)
	// follow for an object allied with the player or whose production the
	// player is shown (DisplayProductionTo); a building also when its type
	// draws pips for all or can be occupied. `infoPanel` is not read.
	virtual void DrawHealthBar(Point2D const * location, RectangleStruct const * bounds, bool infoPanel) const;

	// (?) Two short lines on the tactical view (a __fastcall, `from` in
	// ECX, `to` in EDX, `color` on the stack): from each end a quarter of
	// the way toward the other ((3 * end + other) / 4 per axis, toward
	// zero), each drawn from its higher end (the end first when its Z is
	// above the quarter point's, else the quarter point first) through
	// TacticalClass::DrawLineAZ without writing depth. The two callers
	// (0x6F5190, 0x6F60D0) draw brackets with it. Named by behavior.
	static void Draw_Quarter_Lines(CoordStruct const & from, CoordStruct const & to, unsigned color);

	// (?) One of those lines: from `from` a quarter of the way toward `to`
	// ((3 * from + to) / 4 per axis, toward zero), drawn from its higher
	// end the same way (a __fastcall: `from` in ECX, `to` in EDX). Named
	// by behavior.
	static void Draw_Quarter_Line(CoordStruct const & from, CoordStruct const & to, unsigned color);

	// Slot 276 (+0x450), YRpp DrawPipScalePips: the pips of the type's
	// PipScale (ammo, cargo, tiberium, power...) at `location`; `original`
	// is the health bar's location. Every class keeps TechnoClass's entry.
	virtual void DrawPipScalePips(Point2D const * location, Point2D const * original, RectangleStruct const * bounds) const;

	// Slot 277 (+0x454), YRpp DrawVeterancyPips: the veterancy chevron from
	// PIPS.SHP - frame 14 for a veteran, 15 for an elite, 19 for negative
	// veterancy, nothing otherwise - at `location` moved 5 right and 2 down
	// (5 and 4 more for anything but infantry), cut to `bounds`, through
	// PALETTE_PAL on DSurface::Temp, its depth 2 nearer. The type (slot 34)
	// is asked and not used. Every class keeps TechnoClass's entry.
	virtual void DrawVeterancyPips(Point2D const * location, RectangleStruct const * bounds) const;

	// The frames the object takes to build (YRpp's name): the type's
	// build speed (type slot 34) times the owner's country multiplier
	// (HouseClass::GetCountryBuildTimeMultiplier), truncated, times the
	// type's BuildTimeMultiplier, truncated, divided by the power factor,
	// truncated. The power factor is 1 - (1 - power) x
	// LowPowerPenaltyModifier with the owner's power fraction as a float;
	// not above MinLowPowerProductionSpeed it is that value, and with the
	// power below 1 it is at most MaxLowPowerProductionSpeed; a factor of
	// exactly 0 becomes 0.01. With MultipleFactory above 0 the time is
	// multiplied by it, truncating each time, once for every factory of
	// the object's kind the owner has after the first
	// (HouseClass::GetFactoryCount; a unit's type decides naval). A
	// building of a Wall type takes WallBuildSpeedCoefficient times that.
	int TimeToBuild() const;

	// Slot 278 (+0x458), YRpp's name: the text over a selected techno,
	// drawn on DSurface::Temp at `original` (centred, style 0x149, the
	// owner's colour) in a black box with an outline of that colour, both
	// 4 x 2 pixels larger than the text and cut to `bounds`: a building
	// with power output shows the owner's power output and drain
	// (TXT_POWER_DRAIN2) unless it is a primary factory; a primary factory
	// shows TXT_PRIMARY, TXT_PRI for a building one cell wide. `location`
	// is not read.
	virtual void DrawExtraInfo(Point2D const * location, Point2D const * original, RectangleStruct const * bounds) const;

	// Slot 279 (+0x45C): a cloaked or cloaking object starts to uncloak:
	// CloakState 3, CloakProgress at stage [General] CloakingStages - 1
	// stepping down by one every CloakingSpeed frames of its type. The
	// cloak sound plays at its position unless `silent` (YRpp calls the
	// argument bPlaySound; the sound plays when it is false). No class
	// overrides it.
	virtual void Uncloak(bool silent);

	// Slot 280 (+0x460): an uncloaked or uncloaking object starts to
	// cloak: it disappears for the moment (slot 55, not for good),
	// CloakState 1, CloakProgress at stage 0 stepping up by one every
	// CloakingSpeed frames; the sound as in Uncloak; an object that is
	// selected and not the player's is deselected (slot 84). No class
	// overrides it.
	virtual void Cloak(bool silent);

	// Slot 281 (+0x464): the brightness to draw with: while the flash
	// count has bit 1 set, 2000 for a brightness up to 1500 and 500 above
	// it; otherwise the brightness given.
	virtual int GetFlashingIntensity(int currentIntensity) const;

	// Slot 282 (+0x468), YRpp's name: nothing for a TechnoClass (a bare
	// ret, the entry of TechnoClass, FootClass, UnitClass, InfantryClass
	// and AircraftClass); BuildingClass's makes the refinery's smoke.
	// gamemd 0x41C000 TechnoClass::UpdateRefinerySmokeSystems()
	virtual void UpdateRefinerySmokeSystems() {}

	// Slot 283 (+0x46C), YRpp's name: puts on a disguise (the target is
	// only tested for null here; YRpp declares a DWORD result the
	// pseudocode does not show) and flashes the radar tracking. UnitClass
	// and InfantryClass first take the disguise's look from `target`.
	virtual void DisguiseAs(AbstractClass * target);

	// Slot 284 (+0x470; YRpp lists it under FootClass): the disguise goes:
	// Disguised is cleared. The one body of TechnoClass, FootClass,
	// AircraftClass and BuildingClass; UnitClass (0x746720) and
	// InfantryClass (0x522780) have their own.
	// gamemd 0x41C030 TechnoClass::ClearDisguise()
	virtual void ClearDisguise() { Disguised = false; }

	// Slot 285 (+0x474): IdleActionTimer has run out (or was never set).
	virtual bool IsItTimeForIdleActionYet() const;

	// Slot 14 (+0x38): the owner's index in HouseClass::Array. The owner is
	// not checked for null.
	int GetOwningHouseIndex() const override;

	// Slot 24 (+0x60): forgets `anim` where it is this object's BehindAnim,
	// DrainAnim, MindControlRingAnim or DeployAnim, then ObjectClass's.
	void AnimPointerExpired(AnimClass * anim) override;

	// Slot 25 (+0x64): alive, placed, in the playfield, not a building,
	// discovered by the player, of a Selectable type and owned by a house
	// the player controls.
	bool IsSelectable() const override;

	// Slot 35 (+0x8C): the type's GetOwners.
	unsigned GetTypeOwners() const override;

	// Slot 39 (+0x9C): not deactivated, owned by a house the player
	// controls, with a turret weapon that has a type, and not under EMP.
	bool IsActive() const override;

	// Slot 40 (+0xA0): whether the player may give this object orders.
	bool IsControllable() const override;

	// Slot 71 (+0x11C): an object the player discovered is forgotten again
	// unless a human controls its owner.
	void Undiscover() override;

	// Slot 72 (+0x120), YRpp's name: the object reveals the map around
	// it for its owner (MapClass::RevealArea1). Not off the playfield,
	// nor for a MultiplayPassive country outside a campaign. The sight
	// grows by 1 % per height step (Location.Z over [General]
	// LeptonsPerSightIncrease, times 10, kept in SightIncrease); a
	// veteran with the SIGHT veteran ability, or an elite one with
	// either, multiplies it by [General] VeteranSight (unless 0). The
	// first argument's low byte goes to RevealArea1 as outerRingsOnly,
	// cleared when the object has climbed since the last time; the second
	// as its next flag.
	void See(unsigned unknown1, unsigned unknown2) override;

	// Slot 79 (+0x13C): never for a slave, a deactivated object, one in a
	// bunker, or a tethered one standing on a building; else ObjectClass's.
	bool CanBeSelectedNow() const override;

	// Slot 82 (+0x148): starts the flash, unless the object is disguised
	// for the player without a disguise house.
	void Flash(int duration) override;

	// Slots 86 and 87 (+0x158, +0x15C): the airstrike tint timer.
	void StopAirstrikeTimer() override;
	void StartAirstrikeTimer(int duration) override;

	// Slot 120 (+0x1E0): neither being warped out nor warping out itself.
	bool IsNotWarping() const override;

	// Slot 286 (+0x478), YRpp UpdateIdleAction: false for a TechnoClass
	// (every class's entry but InfantryClass's, which looks for an idle
	// action).
	// gamemd 0x41C040 TechnoClass::UpdateIdleAction()
	virtual bool UpdateIdleAction() { return false; }

	// Slot 287 (+0x47C), YRpp's name: nothing for a TechnoClass; FootClass
	// keeps the value.
	// gamemd 0x709A20 TechnoClass::vt_entry_47C(DWORD)
	virtual void vt_entry_47C(AbstractClass * value) { (void)value; }

	// Slot 288 (+0x480). TechnoClass's own body (0x709A30) does nothing;
	// FootClass and BuildingClass override it.
	virtual void SetDestination(AbstractClass * destination, bool unknown);

	// Slot 289 (+0x484): lets the temporal weapon's target go and, unless
	// the mega mission resumes (slot 308), takes the next order of the
	// planned path when the object is not phasing in. Answers false always;
	// neither argument is read. FootClass and BuildingClass override it.
	virtual bool EnterIdleMode(bool initial, bool unused);

	// Slot 290 (+0x488), YRpp UpdateSight: reveals the map around the
	// object. Nothing outside the playfield, for a house whose country is
	// MultiplayPassive, or with a type Sight of 0 and no `range`. The
	// sight is the type's Sight times (1 + SightIncrease / 100), where
	// SightIncrease is first set to the height in LeptonsPerSightIncrease
	// units times 10 (`outerRingsOnly` is dropped when that grew), times
	// [General] VeteranSight for a veteran or elite with the SIGHT ability
	// (a factor of 0 is ignored), truncated; `range`, when not 0, replaces
	// it. When no sight is on record (unknown_bool_250 clear) the place
	// and the sight are recorded and the area revealed (RevealArea2,
	// height check on) for `house` when `forHouse` and it is not null,
	// else for the owner; with a sight on record only a `forHouse` reveal
	// for `house` is made. No class overrides it.
	virtual void UpdateSight(bool outerRingsOnly, bool unused, bool forHouse, HouseClass * house, int range);

	// Slot 291 (+0x48C), YRpp vt_entry_48C: takes the recorded sight back
	// (RevealArea2 at LastSightCoords with LastSightRange and the last
	// flag set). Nothing outside the playfield, for a MultiplayPassive
	// country or with a recorded range of 0. With a sight on record the
	// record is cleared and the call made for `house` (when `forHouse` and
	// it is not null) or for the owner; without one only a `forHouse` call
	// for a non-null `house` is made. No class overrides it.
	virtual void vt_entry_48C(bool outerRingsOnly, bool unused, bool forHouse, HouseClass * house);

	// Slot 292 (+0x490), YRpp ForceCreate: puts the object on the map at
	// `coord` whatever stands there. Pure as in the executable:
	// TechnoClass's entry is the shared return-zero stub 0x4C9150, and
	// FootClass and BuildingClass each hold an unconverted body.
	virtual bool ForceCreate(CoordStruct & coord, unsigned unknown) = 0;

	// Slots 293 and 294 (+0x494, +0x498), YRpp RadarTrackingStart /
	// RadarTrackingStop: the radar starts (RadarClass::TrackObject) or
	// stops (UntrackObject) showing the object at its RadarPosition, and
	// IsRadarTracked says which. AircraftClass, FootClass, InfantryClass
	// and UnitClass share the bodies; BuildingClass has its own
	// (0x456580, 0x4565E0, not declared: a building runs these
	// meanwhile).
	virtual void RadarTrackingStart();
	virtual void RadarTrackingStop();

	// Slot 295 (+0x49C): asks the radar to redraw the pixel this object
	// was last drawn at (RadarPosition). BuildingClass overrides it.
	virtual void RadarTrackingFlash();

	// Slot 296 (+0x4A0), one body for every class (YRpp vt_entry_4A0):
	// the object's place on the radar is brought up to date. In the
	// campaign an object not yet discovered becomes discovered when its
	// GetCoords position is not shrouded. Its radar pixel is where it was
	// (RadarPosition) for a building unless `recompute`, otherwise
	// RadarClass::GetCrdOnRadar of Location (unclamped). IsRadarVisible
	// (slot 201) says whether it shows; when it reports a detection
	// (cloaked or underground) a radar event of kind 5 is raised on the
	// object's cell, except for a foot inside a tunnel. A visible object
	// whose pixel lies outside the radar surface's rectangle and whose
	// cell is in the usable area (with the level check) takes the clamped
	// pixel instead, else it does not show; an object in limbo never
	// shows. Tracking stops (slot 294) when the pixel moved or it no
	// longer shows, RadarPosition takes the new pixel, tracking starts
	// (slot 293) when it shows and is not tracked. Last, for the player's
	// own object with the RadarFlashTimer running, slot 295 is called
	// whenever the time left is a multiple of the rules' FlashFrameTime.
	// The executable returns whatever EAX holds; nothing reads it. Named
	// by behavior (?).
	virtual void RadarTrackingUpdate(bool recompute);

	// Slot 297 (+0x4A4): the mission a mega mission event asks for (the
	// signed byte at +0x0C of the event).
	virtual Mission RespondMegaEventMission(EventClass * respondTo);

	// Slots 298 to 302 (+0x4A8 .. +0x4B8), and 305 to 307 below: a
	// TechnoClass has no mega mission: nothing to clear, none held, no
	// attack-move target, Mission::None, coordinates of (-1, -1, -1),
	// nothing to go on with. FootClass overrides them (its
	// GetAttackMoveCoords is const, which YRpp's is not).
	// gamemd 0x70F010 TechnoClass::ClearMegaMissionData()
	virtual void ClearMegaMissionData() {}
	// gamemd 0x70F020 TechnoClass::HaveMegaMission() const
	virtual bool HaveMegaMission() const { return false; }
	// gamemd 0x70F030 TechnoClass::HaveAttackMoveTarget() const
	virtual bool HaveAttackMoveTarget() const { return false; }
	// gamemd 0x70F040 TechnoClass::GetMegaMission() const
	virtual Mission GetMegaMission() const { return Mission::None; }
	virtual CoordStruct * GetAttackMoveCoords(CoordStruct * result) const;

	// Slots 303 and 304 (+0x4BC, +0x4C0): the type's CanUseWaypoint and
	// CanAttackMove (TechnoTypeClass slots 40 and 41); the type is not
	// checked for null.
	virtual bool CanUseWaypoint() const;
	virtual bool CanAttackOnTheMove() const;

	// Slots 305 to 307 (+0x4C4 .. +0x4CC): no mega mission, as slots 298
	// to 302.
	// gamemd 0x70F0E0 TechnoClass::MegaMissionIsAttackMove() const
	virtual bool MegaMissionIsAttackMove() const { return false; }
	// gamemd 0x70F0F0 TechnoClass::ContinueMegaMission()
	virtual bool ContinueMegaMission() { return false; }
	// gamemd 0x70F100 TechnoClass::UpdateAttackMove()
	virtual void UpdateAttackMove() {}

	// (?) DrawVoxel's drawing: lit by Unsorted::VoxelLightSource (with
	// highlights, through `matrix`), every section of the body queued by
	// its motion transform of `frame` (modulo the frame count; `matrix`
	// alone without motion data) under `matrix` and
	// Drawing::VoxelTransformMatrix, drawn into the voxel buffer (depth
	// tested for a UseBuffer type) and blitted onto DSurface::Temp at
	// `location` moved by the buffer's offset, through the plain blitter
	// for `flags` (warping and the disguise blink added, ZRemap taken off;
	// the warp phase as the blit's last word with Warp) of the
	// TerrainPalette palette for such a unit, else GetRemapColour (slot
	// 121), at slots 187 and 188's depth. A sinking object is cut at the
	// line its first such picture ended on. Answers the area drawn.
	// Named by behavior.
	VoxelDraw::DrawnArea RenderVoxel(VoxelStruct const & voxel, Matrix3D const * matrix, Point2D const * location,
		RectangleStruct const * bounds, unsigned frame, unsigned flags, int brightness, int tint);

	// (?) Draws a cached voxel picture at `location` (moved by its
	// offset), cut to `bounds`, through the run-length blitter for `flags`
	// (ZRemap taken off) of RenderVoxel's palette; a unit's picture grows
	// UnitClass::TerrainPaletteArea. Named by behavior.
	void DrawCachedVoxel(VoxelCacheStruct const * entry, Point2D const * location, RectangleStruct const * bounds,
		unsigned flags, int brightness, int tint) const;

	// YRpp's name (wave 20b): the shadow of section `section` of `voxel`.
	// Nothing while not uncloaked (CloakState, +0x220), for a NoShadow
	// type or a body not read (VoxLib::Initialized). With a key (not -1),
	// a cache and a type without DisableShadowCache, the picture cached
	// under the key (the cache's operator[] inlined) is drawn
	// (DrawCachedVoxel, flags 0x2001, brightness 1000, tint 0) and that is
	// all; without one nothing more unless `draw`. Otherwise the shadow is
	// rendered (RenderVoxelShadow; blitted only without a key) and, with a
	// key, stored in VoxelCachePool::Instance and added to the cache under
	// the key (when the pool is full every type's caches go first, as in
	// DrawVoxel), then drawn by asking again (`draw` false, no ground
	// surface, a zero point). `surface` and `point` are the ground the
	// shadow falls on (VoxelDraw::AddShadow).
	void DrawVoxelShadow(VoxelStruct const * voxel, int section, int key, IndexClass<VoxelCacheStruct *> * cache,
		RectangleStruct const * bounds, Point2D const * location, Matrix3D const * matrix, bool draw,
		Surface * surface, Point2D point);

	// (?) DrawVoxelShadow's drawing: `section`'s motion transform of frame
	// 0 under `matrix` (no motion check), the view
	// Drawing::VoxelTransformMatrix scaled by a half for a
	// ConsideredAircraft type, one shadow queued (VoxelDraw::AddShadow,
	// shifted by VoxelDraw::ShadowShift, onto `ground` at `x`, `y`) and
	// drawn into the voxel buffer (UseBuffer set for a UseBuffer type).
	// Unless `keyed` the buffer is blitted onto DSurface::Temp at
	// `location` moved by the buffer's offset, cut to `bounds`, through
	// PALETTE_PAL's plain blitter for `flags`, at slots 187 and 188's
	// depth, brightness 1000. Answers the area drawn. Named by behavior.
	VoxelDraw::DrawnArea RenderVoxelShadow(VoxelStruct const * voxel, Matrix3D const * matrix,
		Point2D const * location, RectangleStruct const * bounds, int section, unsigned flags, bool keyed,
		Surface * ground, int x, int y);

	// (?) Whether `index` names a weapon slot of this object: -1, 0 and 1
	// always; a higher one below the type's WeaponCount when the type has
	// multiple turrets. Named by behavior.
	bool IsValidWeaponIndex(int index) const;

	// (?) A targeting timer with more than 10 frames left is restarted
	// with 4 to 8 frames (one draw of the scenario's generator); nothing
	// while a scenario is being set up. Named by behavior.
	void HurryTargetingTimer();

	// (?) Whether the object may drive into a tank bunker: a Bunkerable
	// type with a Turret, a weapon in the turret's slot (slot 253), a
	// SpeedType other than 3, and no parasite inside a foot. Named by
	// behavior.
	bool CanEnterBunker() const;

	// (?) Stops draining: the drain animation is told to go (slot 62) and
	// forgotten; the drained object no longer names this one, its owner is
	// flagged to recheck its power, and it is forgotten. Named by
	// behavior.
	void StopDraining();

	// Whether a mind control would hold for good: not a building, not
	// ImmuneToPsionics, not iron-curtained (slot 88), not BalloonHover and
	// not in the air (slot 21). (The executable answers false for a null
	// object first; a member cannot be called on one here.)
	bool CanBePermaMindControlled() const;

	// (?) A number from 0 to 399 that differs from object to object: the
	// object's id plus WarpFactor (truncated), modulo 400 (the remainder
	// keeps the sum's sign). UnitClass's drawing reads it. Named by
	// behavior.
	int GetWarpPhase() const;

	// (?) Two statics that set globals nothing converted reads yet, named
	// by address: the timer at 0xB0EA80 is started with 25 frames; the
	// byte at 0x843108 takes `value` (a __fastcall with the byte in CL).
	static void StartTimer_B0EA80();
	static void Set_843108(bool value);
	static CDTimerClass Timer_B0EA80;   // 0xB0EA80
	static bool Flag_843108;            // 0x843108

	// Switches the object off (an EMP, a power outage for robot tanks):
	// it is sent to guard (slot 244) and deselected (slot 84), a foot's
	// locomotor loses its power (ILocomotion slot 23), the type's
	// DeactivateSound plays at its position when it was active and the
	// type has one, and Deactivated is set. Nothing at all for an object
	// that is tethered to a radio contact which is the building on the
	// cell it stands on (a unit docked on its building).
	void Deactivate();

	// Switches it on again: sent to guard, a foot's locomotor gets its
	// power back (slot 22), the type's ActivateSound plays when it was
	// deactivated and the type has one, and Deactivated is cleared.
	void Reactivate();

	// YRpp's Unsorted::MoveFeedback (the [Options] MoveFeedback switch;
	// the executable's data starts it at 1). MERGE: lives here until the
	// options globals have a home.
	static bool MoveFeedback; // 0x822CF2

	// YRpp's Unsorted::bDrawShadow: whether DrawObject draws the shadow
	// frame under a Normal or Indistinct object (the executable's data
	// starts it at 1). MERGE: lives here until the options globals have a
	// home.
	static bool DrawShadows; // 0x822CF1

	// (?) Puts talk bubble `bubble` over `techno`: the bubble globals take
	// both and the bubble timer (on the SystemTimer clock) starts with
	// [General] TalkBubbleTime, and the cells within 2 of the object are
	// revealed for the player (MapClass::RevealArea1). A null object or a
	// bubble 0 clears both globals and starts the timer with nothing
	// left. A __fastcall in the executable. Named by behavior.
	static void SetTalkBubble(TechnoClass * techno, int bubble);

	// The talk bubble SetTalkBubble put up (none: null and 0), and its
	// timer. Its Clock word gets an uninitialized stack word in the
	// executable; it carries no data and is left as it is.
	static TechnoClass * TalkBubbleObject; // 0xB0EB38
	static int TalkBubbleKind;             // 0xB0EB3C
	static CDTimerClass TalkBubbleTimer;   // 0xB0EA70

	// (YRpp's name and parameter list) Draws frame `frame` of `shape` for
	// the object at `location` (screen pixels), cut to `bounds`, through
	// CC_Draw_Shape on DSurface::Temp. Parameters 5 and 6 are not read.
	// The look: the object's VisualCharacter (slot 26, asked with no
	// house) picks the blitter's darkening bits (none for Normal, 2 for
	// Indistinct and for a Ripple without cloak progress, 4 otherwise;
	// nothing is drawn for Hidden) unless `removeFlags` is set; warping
	// adds 4 (6 for a DoubleThick building). The palette: the cell's
	// light convert and terrain intensity for a TerrainPalette building
	// (nothing drawn when the cell has none even after InitLightConvert),
	// UnitClass::TerrainPaletteConvert for a TerrainPalette unit, else
	// GetRemapColour (slot 121); an object the player cannot see through
	// (slot 272) is drawn as its disguise (the cell's palette for an
	// overlay or terrain disguise, else the disguise house's colour
	// scheme, the player's when that has none). Depth: `zAdjust`, for
	// infantry and units on the ground plus GetZAdjustment (slot 187),
	// in the air or for aircraft less AdjustForZ of the height (an
	// aircraft's picture moves up by as much). Flags: 0x800, 0x2000 with a
	// depth gradient (not -1), 0x4000 with `zWrite`, 0x20 for a
	// TerrainPalette unit (whose picture area also grows
	// UnitClass::TerrainPaletteArea), less `removeFlags`; a disguised
	// object of the player's blinks (slot 271). Brightness: slot 281,
	// then the Iron Curtain and airstrike tints for an iron-curtained
	// object or a building an airstrike targets. No tint over a shrouded
	// cell. A Normal or Indistinct object then gets its shadow (frame
	// `frame` + Frames / 2, flags without 2 and 4 plus 0x601, brightness
	// 1000) when DrawShadows is set and the object is not airborne
	// infantry or a unit, a TerrainPalette unit, a visceroid or of a
	// NoShadow type; a unit on a carryall has it 14 pixels higher.
	void DrawObject(SHPStruct * shape, int frame, Point2D const * location, RectangleStruct const * bounds,
		int unknown5, int unknown6, int zAdjust, int zGradient, bool zWrite, int brightness, int tint,
		SHPStruct * zShape, int zFrame, int zOffsetX, int zOffsetY, unsigned removeFlags) const;

	void SetArchiveTarget(AbstractClass * target);

	// How much this object should want `target` (YRpp's name and
	// spelling): 0 for a target without a type. Otherwise 100000 plus, with
	// the owner's coefficients (the type's when the house HasThreatNode,
	// else [General] Dumb*): for a techno target, the target's weapon
	// against this one's armor times TargetEffectiveness (negated when the
	// target is after this one), its type's SpecialThreatValue times
	// TargetSpecialThreat and, for the owner's chosen enemy,
	// EnemyHouseThreatBonus; this one's weapon against the target's armor
	// times MyEffectiveness; the target's health ratio times
	// TargetStrength; and how far the target is beyond the weapon's range
	// (GuardRange without a weapon) times TargetDistance. Distances are in
	// cells from this object, or, quirk kept, in leptons from `coords`
	// when they are not zero (the range stays in cells).
	double ThreatCoeffients(ObjectClass const * target, CoordStruct const * coords) const;

	// Whether this object may shoot back at `attacker` (YRpp's name; the
	// warhead is not read). Never without an attacker or for a type that
	// may not retaliate, for a slave or a slave master, a drainer of a
	// computer house, a mind controller that cannot take more, a spawner,
	// a human's object that has a target, a mission that does not
	// retaliate, an ally's or disguised attacker, an object without combat
	// damage or arms, or one whose weapon is ILLEGAL or CANT against it.
	// For a human house also never: infantry with C4 (or a veteran or
	// elite with the C4 ability) against a building, a vehicle that
	// unpacks into an Artillary building, and (unless [General]
	// PlayerReturnFire) anything but a building off Guard, Area_Guard or
	// Patrol. Never for a member of a Suicide team, against the parasite
	// inside it, when a computer's current object target is worth more
	// (ThreatCoeffients) than the attacker, or when the weapon's warhead
	// does 1% or less against the attacker's armor.
	bool CanRetaliateToAttacker(ObjectClass * attacker, WarheadTypeClass * warhead);

	// YRpp's name (YRpp types the answer bool; the function leaves a
	// double on the x87 stack): 1.0 unless the turret's weapon (slot 253)
	// Supresses; then 1.0 halved for each square ring around `cell`, from
	// one cell out to under [CombatDamage] FireSupress cells, whose cell
	// within the map's coordinate bounds (taken as left, top, width,
	// height) holds a building allied with the owner.
	double ShouldSuppress(CellStruct * cell) const;

	// The laser beam weapon `weapon` (slot `weaponIndex`) draws at `target`
	// (YRpp's name), or null when none could be made: from `coords`, or
	// from the weapon's FLH (slot 44) when they are zero; to where to aim
	// at an object (slot 41), else the target's centre (slot 22). An
	// IsHouseColor weapon draws in the owner's LaserColor with half of it
	// outside and is marked so; otherwise in its LaserInnerColor and
	// LaserOuterColor. The spread is LaserOuterSpread, the duration
	// LaserDuration; it fades from full intensity. A building's beam from
	// its FLH is drawn as far above as the FLH shows above the building's
	// drawn position (never below). The target is read unchecked. YRpp
	// types it ObjectClass *; the function tests its Object flag, so any
	// AbstractClass is taken here.
	LaserDrawClass * CreateLaser(AbstractClass * target, int weaponIndex, WeaponTypeClass * weapon, CoordStruct const & coords);

	// (?) A new tesla bolt (EBolt) from `from` to `target` (its target
	// coordinates when it is an ObjectClass, else its centre): null when
	// none could be made. A building's bolt is drawn as far above as its
	// muzzle shows above the building's drawn position on the screen
	// (never below); the weapon's IsAlternateColor picks the other colours.
	// The target is read unchecked. Named by behavior.
	EBolt * CreateEBolt(AbstractClass * target, WeaponTypeClass * weapon, CoordStruct const & from);

	// (?) Fires the weapon this object would use against `target` (slot
	// 185) as a tesla bolt from its FLH; a living vehicle that has no bolt
	// of its own yet keeps this one (ElectricBolt) and owns it. The bolt,
	// or null. Named by behavior.
	EBolt * FireEBolt(AbstractClass * target);

	// (?) A radiation beam (RadBeam::Allocate, the RadBeam kind) from the
	// FLH of weapon 0 to `target` (its target coordinates for an
	// ObjectClass, else its centre), period 15, amplitude 40, in
	// [AudioVisual] ChronoBeamColor (`kind` 1), MagnaBeamColor (2) or
	// RadColor (anything else). Its Z adjustment is the screen height
	// between the FLH and the drawn position when their Y (not Z) differ.
	// Kind 2 also sets the beam's +0x54 and +0x58 and ties a techno target
	// to it (the beam's Owner, the target's FiringRadBeam). The target is
	// read unchecked. Named by behavior.
	RadBeam * FireRadBeam(AbstractClass * target, int kind);

	// (?) The rad eruption: eight beams (the Eruption kind) in RadColor
	// from this object's coordinates to the cells `spread` cells away in
	// the eight directions, each end moved by -128 to 128 leptons in X and
	// Y, with period 5 to 20, amplitude 100 to 500 and +0x50 0 to 20 (the
	// game-wide random). Named by behavior.
	void FireRadEruption(int spread);

	// (?) A railgun shot from `source` toward `target`'s coordinates: the
	// line is walked in 50 steps (each a fiftieth (1/49 as a float) of the
	// way); in every new cell each techno other than this one closer to
	// the line than [CombatDamage] RailgunDamageRadius (a building counts
	// as on it) is listed once, the target always. A step under the
	// ground ends the shot there with nothing hit (a destroyable cliff may
	// collapse, [General] CollapseChance in 100); otherwise every listed
	// object takes the weapon's AmbientDamage with its warhead, a cell
	// target's cliff may collapse, and the answer is the target's
	// coordinates. Written into `result`. Named by behavior.
	CoordStruct * FireRailgun(CoordStruct * result, CoordStruct const & source, AbstractClass * target,
		WeaponTypeClass * weapon);

	// (?) Where to aim at the current target: its centre, led ahead along
	// its body's facing when it is a moving vehicle by its speed times the
	// time the turret weapon's shot takes (the distance over 0.9 of the
	// weapon's speed for that distance). The zero coordinates without a
	// target. Written into `result`. Named by behavior.
	CoordStruct * GetLeadAimCoords(CoordStruct * result);

	// (?) Whether weapon slot `weaponIndex` should lob its shot (the high
	// arc): without a weapon yes; a Lobber weapon yes; otherwise when the
	// current target stands higher than this object by more than their
	// flat distance. Named by behavior.
	bool UseHighArc(int weaponIndex);

	// (?) Starts draining `target` when it is the building in this
	// object's cell: the two are linked (DrainTarget, DrainingMe), the
	// target's owner rechecks its power, a captured target's mind control
	// ends, the [AudioVisual] DrainAnimationType plays on this object, and
	// a foot leaves its team (LiberateMember). Named by behavior.
	void StartDraining(TechnoClass * target);

	// Starts the reload timer when ammunition is missing: EmptyReload when
	// the magazine is empty and the type has one, otherwise Reload plus
	// ReloadIncrement times the square of the ammo count in PipWrap units
	// (one unit when PipWrap is 0).
	void StartReloading();

	// Lets go of the object this one's locomotor weapon holds
	// (LocomotorTarget; nothing without one). A foot still in the air
	// starts to crash: marked as crashing and as manipulated by this
	// object for its owner, stunned and without destination. One on the
	// ground loses its destination and is marked IsLetGoByLocomotor.
	// `setTarget` also clears this object's own target afterwards.
	void ReleaseLocomotor(bool setTarget);

	// The locomotor weapon of this object takes `target` over (YRpp's
	// name): its spawns are killed, a naval parasite inside it lets go; a
	// harvester whose locomotor rides on another one (and that nobody
	// holds) is given that one back, or stopped when the ride cannot end
	// yet. Otherwise the target's locomotor lets go of its cells and stops
	// on no track, the target guards, and a new locomotor of `clsid` is
	// made for it; when that one rides piggyback, the target's locomotor
	// goes underneath it, this object lets go of what it held (and the
	// target of what it held), the two are linked (LocomotorTarget,
	// LocomotorSource), the target heads for this object, is deselected,
	// leaves its team, is marked IsAttackedByLocomotor, tells its links
	// it goes (a building's) and guards; a computer's target that is no
	// harvester and whose country is not MultiplayPassive hunts next.
	void ImbueLocomotor(FootClass * target, ClassID clsid);

	// (?) The type's HasMultipleTurrets; Ghidra's FUN_0070DC60, named by
	// behavior.
	bool HasMultipleTurrets() const;

	// (?) Accessors for PlanningToken, named by behavior; YRpp names only the
	// field. Used by the waypoint-planning code at 0x6385C0 / 0x6386E0.
	PlanningTokenClass * GetPlanningToken() const;
	void SetPlanningToken(PlanningTokenClass * token);

	// (?) Small accessors the game keeps out of line, named by behavior:
	// the turret number, whether there is one (not -1), the gattling
	// stage and value, the current weapon number of a multi-turret type
	// (0 for any other), whether the object drains something, and the
	// type's HasTurretTooltips.
	int GetCurrentTurretNumber() const;
	bool HasCurrentTurretNumber() const;
	int GetCurrentGattlingStage() const;
	int GetGattlingValue() const;
	int GetMultiTurretWeaponNumber() const;
	bool IsDraining() const;
	bool HasTurretTooltips() const;

	// (?) Takes `amount` off the gattling value; below zero, or with an
	// amount of 0, the value becomes 0. Named by behavior.
	void DecreaseGattlingValue(int amount);

	// (?) Whether `weapon` is a slot with a weapon type in it; false for
	// null. Reads nothing of `this`. Named by behavior.
	static bool IsWeaponSlotFilled(WeaponStruct const * weapon);

	// (?) Enters this object's current threat (slot 176) in `cell` for its
	// house and records it in ThreatPosed; and takes the recorded threat
	// out of `cell` again and forgets it. Nothing for a null cell. Named
	// by behavior.
	void AddThreatToCell(CellClass * cell);
	void RemoveThreatFromCell(CellClass * cell);

	// (?) Whether the object is a vehicle that is not Organic; and whether
	// it is an infantry or an Organic vehicle. Named by behavior.
	bool IsInorganicVehicle() const;
	bool IsOrganic() const;

	// (?) Tells the damage smoke (DamageParticleSystem) to go once the
	// object is above [AudioVisual] ConditionYellow or 11 or more below
	// the ground (slot 114). Named by behavior.
	void StopDamageSmokeWhenHealthy();

	// Every passenger (the chain of FootClass objects from the first)
	// takes `target` as its target (slot 242).
	void SetTargetForPassengers(AbstractClass * target);

	// A passenger entered an open-topped transport: it is marked as riding
	// one, sent to guard (slot 244) and joins the logic layer (unsorted).
	// Nothing for null. Reads nothing of `this`.
	void EnteredOpenTopped(TechnoClass * passenger) const;

	// Every passenger is no longer marked as riding an open-topped
	// transport.
	void MarkPassengersAsExited();

	// Every passenger is moved to this object's position (slot 109). YRpp
	// lists it as FootClass::UpdatePassengerCoords; it reads only
	// TechnoClass's fields.
	void UpdatePassengerCoords();

	// Slot 83 (+0x14C): refused (false) for an object the player has not
	// discovered and whose owner the player does not control - but only
	// while the game has a window (Game::hWnd; without one everything may
	// be selected) - and when ObjectClass's Select refuses. Otherwise the
	// attached tag hears event 0x21 ("selected by player"), the object
	// answers with its select voice (slot 216) when the player controls
	// its owner or the owner's country is MultiplayPassive and [Options]
	// MoveFeedback is on, and the objects sharing its last planning node
	// are selected too (SelectPlanningNodeMembers). True then.
	bool Select() override;

	// (?) In planning mode, selects (slot 83) every member of the last
	// node of this object's planned path that is not selected yet: the
	// objects that share its latest waypoint. Nothing while it is already
	// at work (the selections come back here), outside planning mode,
	// without a token or without a node. TechnoClass::Select calls it.
	// Named by behavior.
	void SelectPlanningNodeMembers();

	// The object stops being a target: every techno aiming at it brings
	// its suspended mission back (slot 126) and drops the target (slot
	// 242) when it still has it; an aircraft on Patrol also restarts its
	// mission status and unlocks. A techno whose air strike is aimed at
	// the object keeps its target while the object is a techno that is
	// still alive. Every team forgets it as its focus and queued focus.
	// YRpp lists it as AbstractClass::BecomeUntargetable; the executable
	// tests `this` for null, so it is a static here, declared on this
	// class because AbstractClass's header belongs to another range.
	static void BecomeUntargetable(AbstractClass * object);

	// Takes the next order off the planned path: the mission becomes Wait,
	// a copy of the order (a mega mission marked as a planning event, 2)
	// joins PlanningTokenClass::TakenPackets and the token waits for it
	// (field_1C). False without a token, without nodes, with field_8C used
	// up (0 or below, but not -1) or while an order is still waiting.
	bool TryNextPlanningTokenNode();

	// Forgets the planned path of `techno` (null: nothing): unless `event`
	// is a planning event itself the object leaves every node of its path,
	// the path is emptied and its house's planned count drops. The token
	// stops waiting for an order in every case. A __fastcall in the
	// executable (ECX the techno, EDX the event).
	static void ClearPlanningTokens(TechnoClass * techno, EventClass * event);

	// (?) Forgets this object's planned path, the block ClearPlanningTokens
	// carries inlined: the object leaves every node of its path (its
	// member is deselected, taken off its branch and freed with its order;
	// a branch that empties lists the node as pending; a node that
	// empties is destroyed), its house's planned count drops and it leaves
	// the planned technos when the path had nodes, and the path is
	// emptied. Nothing without a token. Named by behavior; SetOwningHouse
	// (0x7014A0) calls it.
	void ForgetPlannedPath();

	// (?) The five cell scans GetZAdjustment's callers (the drawing code)
	// use, named by behavior. Each reads the cell the object stands in
	// (slot 110) and its neighbours by FacingType offset.
	//
	// Whether the object is not on a bridge itself and stands at a bridge
	// head (CellFlag::BridgeHead, 0x100): its own cell, the cell south or
	// north with flag 0x800 set as well, or the cell west or east with
	// 0x800 clear. False for an object on a bridge.
	bool IsAtBridgeHead() const;

	// The same for the bridge body (CellFlag::BridgeBody, 0x400).
	bool IsAtBridgeBody() const;

	// 0 unless IsAtBridgeHead or IsAtBridgeBody. Otherwise 1 when the cell
	// south or east shows a tile BridgeSet+6..BridgeSet+15, plus 1 when the
	// cell south-east does: 0, 1 or 2.
	int CountBridgeTilesBehind() const;

	// Whether the object, not on a bridge, stands at a tunnel mouth: the
	// first tunnel tile among its own cell, the cell north and the cell
	// west names a cell; true when the cell two steps north or two steps
	// west of that one is a tunnel tile too.
	bool IsAtTunnelMouth() const;

	// 1 when the cell two steps south-east lies more than three levels
	// above the object's cell, else 2 when the cell one step south-east
	// does, else 0. 0 for an object on a bridge.
	int GetCliffBehind() const;

	// Whether a veteran or elite ability applies: veterans have the type's
	// VeteranAbilities, elites both lists. The ability index is not checked.
	bool HasAbility(int ability) const;

	// Takes this object's recorded ThreatPosed out of `cell`'s threat for
	// its house and puts the current GetThreatValue() in; nothing for a null
	// cell.
	void UpdateThreatInCell(CellClass * cell);

	// Damage plus AmbientDamage of weapon `which`; with -1, of the current
	// weapon on a multi-turret non-gattling type, otherwise the average of
	// weapons 0 and 1 that exist.
	int CombatDamage(int which);

	// The ArrayIndex of the house this object answers to: the player at this
	// computer's when the owner is under their control, else the owner's.
	int GetControllingHouse() const;

	// The house that made this object: while mind-controlled, what the
	// controller's capture manager recorded; else the house it was owned
	// by before a house-level mind control; else the owner.
	HouseClass * GetOriginalOwner() const;

	// Mind-controlled by an object, or marked as controlled by one.
	bool IsMindControlled() const;

	// Whether the targeting timer has run out (or never ran).
	bool TargetingTimerFinished() const;

	// Gattling stage and value; negative values are ignored.
	void SetCurrentWeaponStage(int stage);
	// (?) YRpp: sub_70DE00; sets GattlingValue, named by behavior.
	void SetGattlingValue(int value);

	// The gattling spins up by `count` steps: below the last stage's
	// threshold (the type's WeaponStage, EliteStage when elite) the value
	// grows by RateUp times `count`. The second sound
	// (UnusedGattlingSoundController) is stopped. When the value before
	// the step had reached the current stage's threshold (and the stage is
	// not the last), the next stage begins and the firing sound stops.
	// While no firing sound plays, one of the current weapon's Report
	// sounds (picked by the game-wide generator) starts at the object's
	// Location through GattlingSoundController. The weapon is that of
	// slot 2 x stage (slot 254).
	void GattlingRateUp(int count);

	// The gattling slows by `count` steps: the firing sound ends its loop
	// (EndLooping) and the value loses RateDown times `count` (0 when that
	// goes below 0, or when nothing is taken). At value and stage 0 both
	// sounds are stopped if either was marked playing. Otherwise, below
	// the threshold of the stage under the current one, the stage drops
	// by one and the second sound stops.
	void GattlingRateDown(int count);

	// Iron Curtain / force shield tint: `intensity` scaled by a per-stage
	// curve over the tint timer, capped at 2000; stages outside 1..9 return
	// it unchanged.
	int GetInvulnerabilityTintIntensity(int intensity) const;

	// The same for the airstrike (laser target) tint, stages 1..9.
	int GetAirstrikeTintIntensity(int intensity) const;

	// 0x70E5A0 (?): steps IronTintStage (+0x1A4) on IronTintTimer (+0x198)
	// while iron curtained (stage 0 otherwise): 1 (6 frames), 2 (4), 3
	// (20 +-5), then 4 (8) and 5 (16) pulsing until the curtain has under
	// 54 frames left, 6 until its last 30, 7 (6), 8 (4), 9 (20), 10.
	void UpdateIronCurtainTint();

	// 0x70E920 (?): the same for AirstrikeTintStage (+0x1C0) on
	// AirstrikeTintTimer (+0x1B4), for a building its airstrike (+0x294)
	// targets: pulses of 64 frames until AirstrikeTimer (+0x1A8) has under
	// 158 frames left.
	void UpdateAirstrikeTint();

	// Both tints: the airstrike curve applied to the invulnerability one.
	int GetEffectTintIntensity(int intensity) const;

	// Slot 308 (+0x4D0). 0x70F110 answers false; FootClass overrides it.
	virtual bool RefreshMegaMission();

	// A passenger left an open-topped transport: it is no longer marked as
	// riding one. Reads nothing of `this`.
	void ExitedOpenTopped(TechnoClass * passenger) const;

	// Whether something drains this object (YRpp lists this as
	// BuildingClass::IsBeingDrained; it reads only this field).
	bool IsBeingDrained() const;

	// Whether the object is switched off (YRpp lists this as
	// UnitClass::IsDeactivated; it reads only this field).
	bool IsDeactivated() const;

	// (?) Whether the current player's psychic detectors sense what this
	// object is after: never for an owner the player is allied with;
	// otherwise each of the player's PsychicDetectionBuildings that works
	// (IsPowerOnline, slot 212) is asked, in order, whether its type's
	// PsychicDetectionRadius (cells, x 256) reaches from its coordinates
	// to the Target (a techno's coordinates, a cell's centre; any other
	// target is skipped) or, for a foot, to where it is going (the last of
	// the array at +0x588, Destination when that is empty; a cell or a
	// techno). TacticalClass::Render asks it of the objects the player
	// does not control. Named by behavior.
	bool IsPsychicSensed() const;

	// Whether the object may pick targets on its own: not while its
	// temporal weapon holds something, not a slave, only with the type's
	// CanPassiveAquire, not an empty garrisonable building, not an
	// engineer of a human-controlled house, not a mind controller with no
	// free slot, and only when armed.
	bool CanPassiveAcquireTargets() const;

	// (?) Whether the object should look for a target now. Yes for a foot
	// of a computer house without a target, in an Aggressive, not Suicide
	// team, on the Move mission. Otherwise no unless it may pick targets
	// on its own (CanPassiveAcquireTargets); then, on Move, yes for a
	// BalloonHover foot at its destination cell and for a SimpleDeployer
	// unit at its destination cell, each with no planning token or one
	// with no nodes; and yes for an OpportunityFire type. Else only on
	// Guard, and not when the weapon of slot 249 is AreaFire and is the
	// weapon for the target. Named by behavior (0x709290, YRpp has no
	// name for it); a foot test that fails reads as no.
	bool ShouldLookForTarget() const;

	// (?) A look for a target (slot 231 with threat 1 at the object's own
	// coordinates) when ShouldLookForTarget says so, the frame noted at
	// +0x4FC first; a new target found sets ShouldLoseTargetNow (+0x50C).
	// Whether the look found one. Named by behavior (0x709480; the
	// teleport locomotor's Warp_Timer_AI calls it).
	bool Look_For_Target();

	// Forgets `techno` in the two sidebar tab object slots; null forgets
	// both. A member function called on a null `this` in the executable,
	// so a static here.
	static void ClearSidebarTabObject(TechnoClass * techno);

	// (?) A flickering line from `from` to `to` on DSurface::Temp, when
	// that is a DSurface: both ends as the view shows them
	// (TacticalClass::CoordsToClient, the answers dropped), their depths
	// -32 less AdjustForZ of their heights. Its colour is drawn once from
	// the game's generator (RandomRanged(0xBE, 0x10E)): that red up to 255,
	// past it red 255 with green (11 r - 0xB00) * 10 / 14 and blue
	// (3 r - 0x300) * 10 / 14. When `to` is higher on the screen than
	// `from` a small red plus is drawn at `to` (DrawLine: rows y and y + 1
	// from x - 2 to x + 1, columns x - 1 and x from y - 1 to y + 2). Then
	// four segments to the quarter points of the line (each sum divided by
	// 4 toward zero) through DSurface::ViewBounds (DSurface::
	// DrawBlendedLine_AZ) at intensities 255, 192, 128 and 64, each
	// flanked one pixel off on either side (above and below for a line
	// wider than tall, else left and right) at 100, 75, 50 and 25. Quirk
	// kept: each segment's far depth is the near one plus (k * the depth
	// span) / 4 for the k-th segment, so the depths run past the far end.
	// A thiscall member in the executable whose body does not read `this`;
	// static here. Named by behavior; TacticalClass::Render calls it.
	static void DrawFlickerLine(CoordStruct from, CoordStruct to);

	// (?) A line from `from` to `to` on DSurface::Composite with a 3 x 3
	// box at either end (at the point less 2), in `color` (packed with the
	// Drawing shifts): both ends as the view shows them (TacticalClass::
	// CoordsToClient, the answers dropped), moved down by DSurface::
	// ViewBounds' Y (not across by its X). With `shadow` the same is drawn
	// first one pixel lower in PALETTE_PAL's colour 0. The boxes are cut
	// to ViewBounds (Drawing::Intersect, FillRect); each line is clipped
	// to it (Line_In_Bounds) and drawn only when some of it is left:
	// `dashed` draws the main line with Surface::PatternLong from
	// (0x7FFFFFFF - the frame) % 15 (DrawDashedLine_), else plainly
	// (DrawLine). The shadow line is always plain. A thiscall member in
	// the executable whose body does not read `this`; static here. Named
	// by behavior.
	static void DrawActionLine(CoordStruct from, CoordStruct to, ColorStruct color, bool dashed, bool shadow);

	// (?) With a target (+0x2B4): a dotted line from where the turret sits
	// (slot 192, weapon 0) to where it aims (GetLeadAimCoords) on
	// DSurface::Temp. Both ends as the view shows them (TacticalClass::
	// CoordsToClient) moved down by DSurface::ViewBounds' Y; a 3 x 3 box
	// at each (at the point less 2, cut to ViewBounds) in PALETTE_PAL's
	// colour 8; then the line, clipped to ViewBounds (Line_In_Bounds) and
	// drawn only when some of it is left, through the alternating pattern
	// at 0x84310C from (frame * 7) % 16 (DrawDashedLine, slot 18). Named
	// by behavior; UnitClass's drawing code (0x73CEC0) calls it.
	void DrawTargetLine();

	// Slot 67 (+0x10C): a building that is selected (+0x83) gets a box of
	// bracket corners: from the corner at its coordinates (slot 18) less
	// half the type's extent across and along (Dimension2, type slot 31;
	// halves toward zero), on the ground of those coordinates, five edges
	// drawn as Draw_Quarter_Lines: up the extent's height, along X, along
	// Y, and from the top corner along Y and along X; in PALETTE_PAL's
	// colour 15, or 12 below the ground by more than 4 (slot 114).
	// `location` and `bounds` are not read. Every techno class keeps this
	// entry.
	void DrawBehind(Point2D const * location, RectangleStruct const * bounds) const override;

	// Slot 68 (+0x110): what is drawn over a techno at `location` (its
	// screen point), cut to `bounds`; nothing while sinking (+0x3CD). The
	// Ivan bomb's cursor (BOMBCURS.SHP, the bomb's flicker frame) while
	// the bomb is in sight, and the wrench (WRENCH.SHP; frame (frame
	// count % rate) * 6 / (rate - 1), rate a quarter of the game speed's
	// for 14, at least 2) over a building being repaired: each at the
	// screen point of its drawing place (slot 43) unless its cell is
	// shrouded, through the mouse's palette, the bomb's cut to the view.
	// The veterancy chevron (slot 277) unless disguised to the player
	// (slot 50) or hidden (VisualCharacter(0, null) 5). A selected
	// object: a building gets the front of its bracket box (DrawBehind
	// draws the back) - Draw_Quarter_Lines from the near ground corner
	// along X and along Y and up the two side corners, slot 274 while
	// alive and allied to the player (or with EnemyHealth), then three
	// quarter lines toward the near top corner from below and from its
	// two neighbours - and then the health bar (slot 275 with false). An
	// unselected object under the mouse (+0x431): the health bar with
	// true unless disguised to the player without a house to show (slot
	// 52 with true). Last the talk bubble (TALKBUBL.SHP, frame kind - 1)
	// over the object SetTalkBubble chose while its timer runs. Every
	// techno class keeps this entry.
	void DrawExtras(Point2D const * location, RectangleStruct const * bounds) const override;

	// (?) The mark of a techno behind something, at `location` (`bounds`
	// is not read): nothing for an object not drawn plainly
	// (VisualCharacter(0, null) not 0) or already marked (BehindAnim).
	// With [AudioVisual] Behind= (RulesClass::Behind) an animation of it is
	// made at GetCoords (layer flags 0x600, no delay or damage) and kept
	// in BehindAnim, owned by this techno (SetOwnerObject) and hidden
	// (Invisible) unless the game option ShowHidden is set; nothing when
	// the memory runs out. Without it ten lines on DSurface::Temp: the
	// four corners of a square `size` from the point each way, every arm
	// `size - inner` long, and a cross 4 each way, where size and inner
	// are 12 and 8 while bit 3 of the frame is set, else 10 and 6; first
	// in PALETTE_PAL's colour 12, then one pixel right and down in the
	// player's colour scheme's base colour (HSV to RGB, packed with the
	// Drawing shifts). Named by behavior.
	void DrawBehindMark(Point2D const * location, RectangleStruct const * bounds);

	// (?) What the selection hotkeys go by, named by behavior: when a team
	// was last selected by its number and which (0x7311C0: the same
	// number again within 800 ms centres the view on it), when the view
	// last jumped to a radar event (0x734120: again within 1,600 ms it
	// goes one event further back), and the frame of the last cheer
	// (0x730F30: one at most every MaximumCheerRate frames). The times are
	// timeGetTime milliseconds. Start values (.data): -100, -1, -100, -100.
	static unsigned TeamSelectTime; // 0x845550
	static int TeamSelectNumber;    // 0x845554
	static unsigned EventJumpTime;  // 0x845558
	static int CheerFrame;          // 0x84555C

	// (?) Resets them (a static): each time 1,601 ms before now (a
	// timeGetTime of its own), no team (-1), the cheer frame -100. Named
	// by behavior; a loaded game and a cleared scenario call it.
	static void Reset_Hotkey_Timers();

	// (?) The two objects the sidebar's tabs follow, globals at 0xB0FE5C and
	// 0xB0FE60; named by behavior after YRpp's ClearSidebarTabObject.
	static TechnoClass * SidebarTabObjects[2];
	// (?) SidebarTabObjects[0] (0x7342A0) and SidebarTabObjects[1]
	// (0x7342B0), their whole bodies: the objects the structure and the
	// defense tab keys follow. Named by behavior.
	static TechnoClass * GetStructureTabObject();
	static TechnoClass * GetDefenseTabObject();

	// Every techno alive, in construction order (YRpp TechnoClass::Array,
	// 0xA8EC78): the generated TechnoClass_Array of game/initialvalues.h.
	static DynamicVectorClass<TechnoClass *> & Array; // 0xA8EC78

	// The list at 0xB0F6C8 (YRpp: PointerExpiredNotification::
	// NotifyInvalidHouse) every techno joins and its destructor leaves:
	// the objects told when a house goes away. The vector of the list in
	// object/pointerexpirednotification.h, which
	// AbstractClass::AnnounceExpiredPointer 0x7258D0 walks for a house.
	static DynamicVectorClass<AbstractClass *> & NotifyInvalidHouse;

	FlashData Flashing;                                    // +0xF0
	StageClass Animation;                                  // +0xF8
	PassengersClass Passengers;                            // +0x114
	TechnoClass * Transporter = nullptr;                   // +0x11C  the transport carrying this object
	int LastFireBulletFrame = 0;                           // +0x120
	int CurrentTurretNumber = 0;                           // +0x124
	int unknown_int_128 = 0;                               // +0x128
	AnimClass * BehindAnim = nullptr;                      // +0x12C
	AnimClass * DeployAnim = nullptr;                      // +0x130
	bool InAir = false;                                    // +0x134
	int CurrentWeaponNumber = 0;                           // +0x138
	int CurrentRanking = 0;                                // +0x13C  YRpp Rank
	int CurrentGattlingStage = 0;                          // +0x140
	int GattlingValue = 0;                                 // +0x144
	int TurretAnimFrame = 0;                               // +0x148
	HouseClass * InitialOwner = nullptr;                   // +0x14C
	VeterancyStruct Veterancy{};                           // +0x150
	double ArmorMultiplier = 0.0;                          // +0x158
	double FirepowerMultiplier = 0.0;                      // +0x160
	CDTimerClass IdleActionTimer;                          // +0x168
	CDTimerClass RadarFlashTimer;                          // +0x174
	CDTimerClass TargetingTimer;                           // +0x180
	CDTimerClass IronCurtainTimer;                         // +0x18C
	CDTimerClass IronTintTimer;                            // +0x198
	int IronTintStage = 0;                                 // +0x1A4
	CDTimerClass AirstrikeTimer;                           // +0x1A8
	CDTimerClass AirstrikeTintTimer;                       // +0x1B4
	int AirstrikeTintStage = 0;                            // +0x1C0
	int ForceShielded = 0;                                 // +0x1C4  0 or 1 (an int in the executable): under a force shield, not the iron curtain
	bool Deactivated = false;                              // +0x1C8
	TechnoClass * DrainTarget = nullptr;                   // +0x1CC
	TechnoClass * DrainingMe = nullptr;                    // +0x1D0
	AnimClass * DrainAnim = nullptr;                       // +0x1D4
	bool Disguised = false;                                // +0x1D8
	int DisguiseCreationFrame = 0;                         // +0x1DC
	CDTimerClass InfantryBlinkTimer;                       // +0x1E0
	CDTimerClass DisguiseBlinkTimer;                       // +0x1EC
	bool UnlimboingInfantry = false;                       // +0x1F8
	CDTimerClass ReloadTimer;                              // +0x1FC
	Point2D RadarPosition{};                               // +0x208
	unsigned DisplayProductionTo = 0;                      // +0x210  YRpp IndexBitfield<HouseClass *>: one bit per house
	int Group = 0;                                         // +0x214
	AbstractClass * ArchiveTarget = nullptr;               // +0x218
	HouseClass * Owner = nullptr;                          // +0x21C
	int CloakState = 0;                                    // +0x220  YRpp CloakState: 0 uncloaked, 1 cloaking, 2 cloaked, 3 uncloaking
	StageClass CloakProgress;                              // +0x224
	CDTimerClass CloakDelayTimer;                          // +0x240
	float WarpFactor = 0.0f;                               // +0x24C
	bool unknown_bool_250 = false;                         // +0x250
	CoordStruct LastSightCoords{};                         // +0x254
	int LastSightRange = 0;                                // +0x260
	int LastSightHeight = 0;                               // +0x264
	bool GapSuperCharged = false;                          // +0x268
	bool GeneratingGap = false;                            // +0x269
	int GapRadius = 0;                                     // +0x26C
	bool BeingWarpedOut = false;                           // +0x270  being warped out by a chrono legionnaire
	bool WarpingOut = false;                               // +0x271  phasing in after a chrono jump
	bool unknown_bool_272 = false;                         // +0x272
	TemporalClass * TemporalImUsing = nullptr;             // +0x274  this object's temporal weapon at work
	TemporalClass * TemporalTargetingMe = nullptr;         // +0x278  the temporal weapon warping this object
	bool IsImmobilized = false;                            // +0x27C
	unsigned unknown_280 = 0;                              // +0x280
	int ChronoLockRemaining = 0;                           // +0x284
	CoordStruct ChronoDestCoords{};                        // +0x288
	AirstrikeClass * Airstrike = nullptr;                  // +0x294
	bool Berzerk = false;                                  // +0x298
	int BerzerkDurationLeft = 0;                           // +0x29C
	unsigned SprayOffsetIndex = 0;                         // +0x2A0
	bool Uncrushable = false;                              // +0x2A4  DeployedCrushable logic sets it
	FootClass * DirectRockerLinkedUnit = nullptr;          // +0x2A8
	FootClass * LocomotorTarget = nullptr;                 // +0x2AC
	// YRpp declares a FootClass; ImbueLocomotor stores the techno that
	// holds this one, whatever it is.
	TechnoClass * LocomotorSource = nullptr;               // +0x2B0
	AbstractClass * Target = nullptr;                      // +0x2B4
	AbstractClass * LastTarget = nullptr;                  // +0x2B8
	CaptureManagerClass * CaptureManager = nullptr;        // +0x2BC
	TechnoClass * MindControlledBy = nullptr;              // +0x2C0
	bool MindControlledByAUnit = false;                    // +0x2C4
	AnimClass * MindControlRingAnim = nullptr;             // +0x2C8
	HouseClass * MindControlledByHouse = nullptr;          // +0x2CC
	SpawnManagerClass * SpawnManager = nullptr;            // +0x2D0
	TechnoClass * SpawnOwner = nullptr;                    // +0x2D4
	SlaveManagerClass * SlaveManager = nullptr;            // +0x2D8
	TechnoClass * SlaveOwner = nullptr;                    // +0x2DC
	HouseClass * OriginallyOwnedByHouse = nullptr;         // +0x2E0
	TechnoClass * BunkerLinkedItem = nullptr;              // +0x2E4  the bunker this unit is in, or the unit in this bunker
	float PitchAngle = 0.0f;                               // +0x2E8
	CDTimerClass RearmTimer;                               // +0x2EC
	int ChargeTurretDelay = 0;                             // +0x2F8
	int Ammo = 0;                                          // +0x2FC
	int Value = 0;                                         // +0x300
	ParticleSystemClass * FireParticleSystem = nullptr;    // +0x304
	ParticleSystemClass * SparkParticleSystem = nullptr;   // +0x308
	ParticleSystemClass * NaturalParticleSystem = nullptr; // +0x30C
	ParticleSystemClass * DamageParticleSystem = nullptr;  // +0x310
	ParticleSystemClass * RailgunParticleSystem = nullptr; // +0x314
	ParticleSystemClass * unk1ParticleSystem = nullptr;    // +0x318
	ParticleSystemClass * unk2ParticleSystem = nullptr;    // +0x31C
	ParticleSystemClass * FiringParticleSystem = nullptr;  // +0x320
	WaveClass * Wave = nullptr;                            // +0x324
	float AngleRotatedSideways = 0.0f;                     // +0x328
	float AngleRotatedForwards = 0.0f;                     // +0x32C
	float RockingSidewaysPerFrame = 0.0f;                  // +0x330
	float RockingForwardsPerFrame = 0.0f;                  // +0x334
	int HijackerInfantryType = 0;                          // +0x338
	StorageClass Tiberium{};                               // +0x33C
	unsigned unknown_34C = 0;                              // +0x34C
	TransitionTimer UnloadTimer;                           // +0x350
	FacingClass BarrelFacing;                              // +0x370
	FacingClass PrimaryFacing;                             // +0x388
	FacingClass SecondaryFacing;                           // +0x3A0
	int CurrentBurstIndex = 0;                             // +0x3B8
	CDTimerClass TargetLaserTimer;                         // +0x3BC
	short unknown_short_3C8 = 0;                           // +0x3C8
	// (?) The map pixel row a sinking object's voxel pictures are cut at
	// (RenderVoxel sets it from the first one drawn while sinking; 0 for
	// none). Named by behavior.
	short SinkClipLine = 0;                                // +0x3CA
	bool CountedAsOwned = false;                           // +0x3CC
	bool IsSinking = false;                                // +0x3CD
	bool WasSinkingAlready = false;                        // +0x3CE
	bool unknown_bool_3CF = false;                         // +0x3CF
	bool IsUseless = false;                                // +0x3D0
	bool HasBeenAttacked = false;                          // +0x3D1
	bool Cloakable = false;                                // +0x3D2
	bool IsPrimaryFactory = false;                         // +0x3D3
	bool Spawned = false;                                  // +0x3D4
	bool IsInPlayfield = false;                            // +0x3D5
	RecoilData TurretRecoil{};                             // +0x3D8
	RecoilData BarrelRecoil{};                             // +0x3F8
	bool IsTether = false;                                 // +0x418  tethered to a radio link (docking, loading)
	bool IsAlternativeTether = false;                      // +0x419
	bool IsOwnedByCurrentPlayer = false;                   // +0x41A
	bool DiscoveredByCurrentPlayer = false;                // +0x41B
	bool DiscoveredByComputer = false;                     // +0x41C
	bool unknown_bool_41D = false;                         // +0x41D
	unsigned char unknown_bool_41E = 0;                    // +0x41E  a frame count Update takes down to 0 (YRpp: a bool)
	bool unknown_bool_41F = false;                         // +0x41F
	signed char SightIncrease = 0;                         // +0x420
	bool RecruitableA = false;                             // +0x421
	bool RecruitableB = false;                             // +0x422
	bool IsRadarTracked = false;                           // +0x423
	bool IsOnCarryall = false;                             // +0x424
	bool IsCrashing = false;                               // +0x425
	bool WasCrashingAlready = false;                       // +0x426
	bool IsBeingManipulated = false;                       // +0x427  by a locomotor (magnetron)
	TechnoClass * BeingManipulatedBy = nullptr;            // +0x428
	HouseClass * ChronoWarpedByHouse = nullptr;            // +0x42C
	bool unknown_bool_430 = false;                         // +0x430
	bool IsMouseHovering = false;                          // +0x431
	bool ShouldBeReselectOnUnlimbo = false;                // +0x432
	TeamClass * OldTeam = nullptr;                         // +0x434
	bool CountedAsOwnedSpecial = false;                    // +0x438
	bool Absorbed = false;                                 // +0x439
	bool unknown_bool_43A = false;                         // +0x43A
	unsigned unknown_43C = 0;                              // +0x43C
	DynamicVectorClass<int> CurrentTargetThreatValues;     // +0x440
	DynamicVectorClass<AbstractClass *> CurrentTargets;    // +0x458
	DynamicVectorClass<AbstractClass *> AttackedTargets;   // +0x470
	AudioController TurretRotateSoundController;           // +0x488
	int IsTurretRotateSoundPlaying = 0;                    // +0x49C  a BOOL (int) in the executable
	int TurretIsRotating = 0;                              // +0x4A0  a BOOL (int) in the executable
	AudioController GattlingSoundController;               // +0x4A4
	bool IsGattlingSoundPlaying = false;                   // +0x4B8
	unsigned unknown_4BC = 0;                              // +0x4BC
	AudioController UnusedGattlingSoundController;         // +0x4C0
	bool IsUnusedGattlingSoundPlaying = false;             // +0x4D4
	unsigned unknown_4D8 = 0;                              // +0x4D8
	AudioController QueuedVoiceSoundController;            // +0x4DC
	unsigned QueuedVoiceIndex = 0;                         // +0x4F0
	unsigned unknown_4F4 = 0;                              // +0x4F4
	bool unknown_bool_4F8 = false;                         // +0x4F8
	unsigned unknown_4FC = 0;                              // +0x4FC
	TechnoClass * QueueUpToEnter = nullptr;                // +0x500
	unsigned EMPLockRemaining = 0;                         // +0x504
	unsigned ThreatPosed = 0;                              // +0x508
	unsigned ShouldLoseTargetNow = 0;                      // +0x50C
	RadBeam * FiringRadBeam = nullptr;                     // +0x510
	PlanningTokenClass * PlanningToken = nullptr;          // +0x514
	ObjectTypeClass * Disguise = nullptr;                  // +0x518
	HouseClass * DisguisedAsHouse = nullptr;               // +0x51C
};
