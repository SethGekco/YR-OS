#pragma once

#include "abstract/abstractclass.h"
#include "runtime/timer.h"
#include "runtime/vectorclass.h"

struct IStream;

class AnimClass;
class FootClass;

// What a terror drone or a squid uses to get into, hold and eat its victim
// (YRpp ParasiteClass.h), 0x58 bytes: an AbstractClass (0x24 bytes) followed
// by the fields below. The vtable at 0x7EF890 has AbstractClass's 24 slots.
// Converted from gamemd 0x6292B0 / 0x6296D0 / 0x6294D0 / 0x62AF50 / 0x62AF60
// / 0x629720 / 0x62A8E0 / 0x62AB40 / 0x62AF70 / 0x62A4A0 / 0x62A980 /
// 0x6297F0 / 0x6295B0 / 0x6296B0, and since wave 23b PointerExpired
// 0x62A260 (slot 10), Update 0x629FD0 (slot 23) and ExitCoords 0x62AC30.
class ParasiteClass : public AbstractClass
{
public:
	// Slot 5 (+0x14): AbstractClass's part (Internal_Load), a failure
	// answered as it is; then the no-init constructor's stores in place
	// (both timers started at the current frame with no time left, their
	// Clock words kept), the object added to
	// PointerExpiredNotification::NotifyInvalidAnim when it holds a
	// grapple animation (AddItem inlined: left out when the list cannot
	// grow), and Owner, Victim and GrappleAnim handed to the swizzle
	// manager. Internal_Load's answer. The no-init constructor's own
	// AddItem to Array is not made here (the loading constructor of the
	// class factory adds the object).
	long OPENYR_SYSTEM_CALL Load(IStream * stream) override;

	// Slot 6 (+0x18): AbstractClass's part (Internal_Save) and its answer,
	// nothing else.
	long OPENYR_SYSTEM_CALL Save(IStream * stream, int clearDirty) override;

	// Not game functions: the fields at their offsets in the saved image
	// (see AbstractClass::Pack_Image), pointers as the saving process's
	// addresses.
	void Pack_Image(unsigned char * image) const override;
	void Unpack_Image(unsigned char const * image) override;

	// Every parasite: the DynamicVectorClass<ParasiteClass*> at 0xAC4910.
	static DynamicVectorClass<ParasiteClass *> Array;

	// A parasite of `owner` with no victim, both timers started now with
	// no time on them, appended to Array.
	explicit ParasiteClass(FootClass * owner = nullptr);

	// 0x629210, the class factory's argument-free constructor
	// (CreateInstance 0x6C1010), the one a saved game's parasites are made
	// with: AbstractClass's part (0x410170), both timers started now with
	// no time on them, appended to Array (a full array that cannot grow
	// leaves it out). The owner, the victim and the grapple fields are
	// not written in the executable (a loaded parasite's come from the
	// image); they are zero here. The tag keeps it apart from the
	// constructor above, which a missing owner also reaches.
	explicit ParasiteClass(NoInit tag);

	// (?) The tag of the bare loading constructor below.
	struct BareNoInit {};

	// (?) 0x629390, a loading constructor no caller in the executable
	// reaches: AbstractClass's no-init constructor (0x4101C0, the vtables
	// only), then both timers started now with no time on them; nothing
	// else is written (the other fields keep the memory's bytes) and the
	// parasite does not join Array. Named by behavior.
	explicit ParasiteClass(BareNoInit tag);

	// Slot 8 (+0x20): the grapple state is zeroed, a grapple animation is
	// destroyed (UnInit, slot 62), a parasite whose animation had died
	// leaves the animation notification list, and the parasite leaves
	// Array.
	~ParasiteClass() override;

	// Slot 3 (+0x0C), IPersist: the class id a saved game names the kind
	// by, written into `id`; 0 (S_OK), or 0x80004003 (E_POINTER) for null.
	long OPENYR_SYSTEM_CALL GetClassID(ClassID * id) const override;

	// (?) 0x629530: the grapple state, frame and delay zeroed, a grapple
	// animation destroyed (UnInit, slot 62) and cleared, and a parasite
	// whose animation had died taken off the animation notification list
	// (the destructor's first half, out of line). No caller in the
	// executable. Named by behavior.
	void Clear_Grapple();

	// (?) 0x629710: the grapple animation's frame and delay zeroed. No
	// caller in the executable. Named by behavior.
	void Reset_Grapple_Frame();

	// Slot 11 (+0x2C): 67, YRpp AbstractType::Parasite.
	// gamemd 0x62AF60 ParasiteClass::WhatAmI() const
	AbstractType WhatAmI() const override { return AbstractType::Parasite; }

	// Slot 12 (+0x30): the object's size in bytes.
	// gamemd 0x62AF50 ParasiteClass::Size() const
	int Size() const override { return 0x58; }

	// Slot 10 (+0x28): an object that goes away. The owner is forgotten.
	// The victim, outside a started scenario, is forgotten; in a game the
	// owner dies with it (its victim's ParasiteEatingMe cleared, UnInit)
	// while SuppressionTimer has time left and the owner is not
	// iron-curtained; otherwise the owner comes out where ExitCoords says
	// (ScenarioInit raised around the Unlimbo, facing the victim's way):
	// reselected when it should be and its house is the player's, back in
	// its old team, its target, archive target and destination dropped
	// without a mega mission, idle, its sight updated and the shroud
	// around it redrawn (RevealArea3, LastSightRange - 3 and + 3); with
	// no place, or when Unlimbo fails, it dies (health 0, UnInit). The
	// grapple animation is forgotten and marked gone (GrappleAnimGotInvalid).
	// `removed` is not read.
	void PointerExpired(AbstractClass * object, bool removed) override;

	// Slot 23 (+0x5C): one frame of a parasite in its victim. A Naval and
	// Organic owner (a squid) runs UpdateSquid. Any other waits for
	// DamageDeliveryTimer; when it is up the timer starts again with the
	// owner's first weapon's ROF and the victim is paralyzed for its
	// warhead's Paralyzes. An infantry victim takes its whole health in
	// damage, defenses ignored. Any other gets the [CombatDamage]
	// DefaultSparkSystem at its position, the weapon's muzzle animation for
	// its facing (one of eight) when the weapon has one, a rock (slot 246,
	// force 1.5) from 2 leptons to one side of it or the other (at random)
	// across its facing, and the weapon's Damage. Nothing without a victim.
	void Update() override;

	// (?) Where the owner comes out of its victim (0x62AC30), written
	// through `result`, which is answered. No victim: the zero
	// coordinates. Where the parasite may stay (CanExistOnVictimCell): the
	// victim's position (a vehicle owner, the centre of the victim's cell,
	// raised by the bridge height when the victim is on a bridge), the
	// owner taking the victim's OnBridge. Otherwise the cell beside the
	// victim the way it faces: a non-Naval owner gives up (the zero
	// coordinates) when that cell is water, beach or rock and the victim's
	// own cell is not a bridge (the bridge flag 0x100, or an overlay
	// 74..99; 205..230 pass either way, as CanExistOnVictimCell has it);
	// else the free infantry spot of that cell (a vehicle owner, the
	// centre of the spot's cell). On a bridge cell the owner is raised by
	// the bridge height and marked OnBridge when the victim is on a bridge,
	// or when the spot lies below the victim's cell; else OnBridge is
	// cleared. Named by behavior.
	CoordStruct * ExitCoords(CoordStruct * result) const;

	// Slot 13 (+0x34): the base's part, the grapple animation's id when
	// there is one, the grapple state, frame and delay, and
	// GrappleAnimGotInvalid.
	void ComputeCRC(CRCEngine & crc) const override;

	// One frame of the squid's grapple animation: every third frame (state
	// 0 or 1) or fourth frame (any other state) the animation moves on one
	// picture; true once ten pictures are through. The picture shown is
	// the counter plus ten per facing of the victim (8 facings) plus the
	// state's block (0 for states 0 and 1, 80 for state 2, 160 otherwise).
	// The victim is not checked for null.
	bool UpdateGrapple();

	// Whether `target` can be entered: on the map, alive, with health, not
	// already eaten, of a Parasiteable type and not in a tank bunker; a
	// Naval owner also needs the target's cell to be a water tile.
	bool CanInfect(FootClass * target) const;

	// Whether the parasite may stay in its victim where the victim stands:
	// never in the air or on a building's cell; an owner that is not Naval
	// also leaves on a cell with terrain (a UnitClass owner only) and on
	// water, beach or rock outside a bridge.
	bool CanExistOnVictimCell() const;

	// The owner leaves its victim. A Naval owner comes out on the cell
	// beside the victim a quarter turn from its facing; another owner, on
	// the victim's own cell, unless SuppressionTimer still runs: then the
	// owner dies (health 0, UnInit) and the victim is let go at once. A
	// cell where the owner cannot stand is swapped for one nearby
	// (NearbyLocation). The owner is placed there (Unlimbo) facing that
	// quarter turn when the cell is real and the parasite may exist there;
	// it is then reselected, rejoins its old team, drops its target and
	// destination (no mega mission), idles, looks around and is held for
	// three times its first weapon's ROF, and the grapple animation ends.
	// When it cannot be placed it dies. Either way the victim is released:
	// no sideways roll, its paralysis ended and nothing eating it.
	void ExitUnit();

	// The owner goes for `target`: the grapple (state, frame, delay, its
	// animation and the animation's notification entry) is reset and
	// DamageDeliveryTimer started with no time on it. A target that can
	// be entered (CanInfect) gets the owner's locomotor forced onto its
	// position (track -1) and the owner as what eats it, and becomes the
	// victim. Otherwise the owner comes back out on the cell it last stood
	// on (facing 0) or dies (UnInit) when it cannot; out, it takes back
	// its recorded sight, the shroud around it is redrawn, and without a
	// mega mission it drops its target and destination before going idle.
	void TryInfect(FootClass * target);

	// One frame of a squid holding its victim. Off the water the owner
	// lets go (ExitUnit) and is held no longer. On water the victim stays
	// paralyzed for the owner's first warhead's Paralyzes, and the grapple
	// moves on by state: 0, the grab (the SQDG animation on the victim,
	// state 1); 1, holding on until the pictures are through, then a shake
	// (state 2 or 3 at random, with wakes); 2 and 3, the victim rolled one
	// way or the other until the pictures are through (then state 4); 4,
	// three splashes across the victim and the bite: a Culling warhead
	// finishes a victim in the red (or the yellow, for an elite owner) -
	// the owner gaining the kill when Trainable, letting go, the victim
	// sinking, destroyed and stunned - and otherwise the weapon's Damage
	// is dealt and, when the victim lives, another shake. Any other state
	// lets go. A grapple animation then follows the victim, in the owner's
	// colours and the light of the victim's cell.
	void UpdateSquid();

	FootClass * Owner;                 // +0x24
	FootClass * Victim;                // +0x28
	CDTimerClass SuppressionTimer;     // +0x2C
	CDTimerClass DamageDeliveryTimer;  // +0x38
	AnimClass * GrappleAnim;           // +0x44
	int GrappleState;                  // +0x48  YRpp ParasiteState
	int GrappleAnimFrame;              // +0x4C
	int GrappleAnimDelay;              // +0x50
	bool GrappleAnimGotInvalid;        // +0x54
};
