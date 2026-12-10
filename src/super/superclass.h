#pragma once

#include "abstract/abstractclass.h"
#include "core/basicstructures.h"
#include "runtime/timer.h"
#include "runtime/vectorclass.h"
#include "super/superweapontypeclass.h"

struct IStream;

class AnimClass;
class HouseClass;

// One house's instance of a superweapon. Names from YRpp's SuperClass.h;
// only the fields the converted methods touch are declared. Converted from
// gamemd 0x6CB820 / 0x6CC1E0 / 0x6CC260 / 0x6CC280 / 0x6CC290 / 0x6CC360 /
// 0x6CDE90 / 0x6CE1A0 / 0x6CB4D0 / 0x6CB7B0 / 0x6CC2B0 / 0x6CBEE0 /
// 0x6CE0B0 / 0x6CB830 / 0x6CE020.
// An AbstractClass (0x24 bytes): the vtable at 0x7F3FE8 has AbstractClass's
// 24 slots and shares its bodies at slots 0, 1, 2, 4, 7 and 9. The slots it
// overrides with unconverted code are not declared and answer
// AbstractClass's bodies meanwhile (MERGE). The default
// constructor runs AbstractClass's and leaves this class's fields alone
// but for Animation and AnimationGotInvalid (cleared, for the destructor;
// a test value-initializes the object); the game's constructor (0x6CAF90)
// is the one with a type and an owner.
class SuperClass : public AbstractClass
{
public:
	SuperClass() = default;

	// 0x6CAEC0, the class factory's constructor (CreateInstance 0x6BF690),
	// the one a saved game's weapons are made with, run over an object the
	// C++ default constructor made (AbstractClass's part, 0x410170, ran
	// there): what the constructor below sets, but no type or owner, the
	// UIName the empty string, and ReadyFrame and CameoChargeState not
	// written; the weapon joins Array (a full array that cannot grow
	// leaves it out), not the notification lists. No id is made.
	void ConstructNoInit();

	// A new instance of `type` for `owner`: no custom charge time, the
	// recharge timer started now with nothing on it, no blink, no special
	// sound pending (-1), able to be held, the chronosphere cell the zero
	// cell, no animation, not present, one-time, ready or suspended, ready
	// 100 frames before frame 0 (-100), no cameo charge state or charge
	// drain state (-1). It gets an id and joins Array and the type and
	// house notification lists.
	SuperClass(SuperWeaponTypeClass * type, HouseClass * owner);

	// Slot 8. The animation is dropped as Reset drops it (its loops run
	// out, the weapon off the animation notification list, once more when
	// an earlier animation had died); then the weapon leaves ShowTimers,
	// Array and the type and house notification lists (each removal
	// inlined: FindItemIndex through the vector's vtable, slot 4, then the
	// items after it moved down), and AbstractClass's part runs
	// (0x4101F0).
	~SuperClass() override;

	// YRpp HasChargeProgressed, a frame of the weapon's charge: a pending
	// special sound counts down and plays at SpecialSoundLocation when it
	// gets to 0; unless the player is aiming the superweapon type of index
	// 4 (Unsorted::CurrentSWType) an animation is hidden and its start
	// sound ended. False for a weapon that is not present, ready (not
	// charge-drain), or suspended. A stopped timer answers whether the
	// cameo charge state was set (it is then cleared). A running timer
	// with time left answers whether the clock overlay picture (AnimStage)
	// changed, keeping the new one. Time up: a charge-drain weapon that
	// was draining starts charging again (state 0, the timer restarted
	// with the full time), otherwise it is charging and ready (state 1);
	// any other weapon becomes ready at this frame, with the announcer's
	// line of its kind for the player (`isPlayer`). True in those cases.
	bool HasChargeProgressed(bool isPlayer);

	// (?) YRpp CreateChronoAnim: the weapon's animation is dropped (its
	// loops run out, the notification entry goes) and [General]
	// ChronoPlacement is played 5 leptons above `coords` instead, the
	// weapon listed for the animation's death.
	void CreateChronoAnim(CoordStruct coords);
	// Slot 5 (+0x14): AbstractClass's part (Internal_Load), a failure
	// answered as it is; then the vtables again (the no-init
	// constructor), a weapon saved with an animation joins the animation
	// notification list again, the type, owner and animation are
	// swizzled and the blink timer is cleared. 0 (S_OK).
	long OPENYR_SYSTEM_CALL Load(IStream * stream) override;

	// Slot 6 (+0x18): AbstractClass's part (Internal_Save); any answer
	// that is not a failure becomes 0 (S_OK).
	long OPENYR_SYSTEM_CALL Save(IStream * stream, int clearDirty) override;

	// Not game functions: the weapon's fields in the saved image (see
	// AbstractClass::Pack_Image), pointers as their saved ids. UIName
	// (+0x3C) is a raw string address in the executable's image that its
	// Load leaves as it is, valid only while the string table stays
	// where it was: here it is not carried (a loaded weapon has none
	// until Grant gives it one).
	void Pack_Image(unsigned char * image) const override;
	void Unpack_Image(unsigned char const * image) override;

	// Slot 11 (+0x2C): 57, YRpp AbstractType::Super.
	// gamemd 0x6CE200 SuperClass::WhatAmI() const
	AbstractType WhatAmI() const override { return AbstractType::Super; }

	// Slot 3 (+0x0C) of the interface vtable at +0x04 (YRpp What_Am_I),
	// the class's own copy: 0x39 directly, not through WhatAmI (0x6CE1F0:
	// mov eax, 0x39; ret 4).
	// gamemd 0x6CE1F0 SuperClass::What_Am_I() const
	AbstractType OPENYR_SYSTEM_CALL What_Am_I() const override { return AbstractType::Super; }

	// Slot 10 (+0x28): `object` has died. A dead owner or type is forgotten;
	// a dead Animation is forgotten and AnimationGotInvalid set. `removed`
	// is not read.
	void PointerExpired(AbstractClass * object, bool removed) override;

	// Slot 12 (+0x30): the object's size in bytes.
	// gamemd 0x6CE210 SuperClass::Size() const
	int Size() const override { return 0x80; }

	// Slot 3 (+0x0C), IPersist: the class id a saved game names the kind
	// by, written into `id`; 0 (S_OK), or 0x80004003 (E_POINTER) for null.
	long OPENYR_SYSTEM_CALL GetClassID(ClassID * id) const override;

	// Slot 13 (+0x34): the base's words, then IsPresent, IsOneTime,
	// IsReady, CameoChargeState, ChargeDrainState, CanHold and
	// AnimationGotInvalid; with an animation also its loops left (the
	// byte as an int) and its id.
	void ComputeCRC(CRCEngine & crc) const override;

	// YRpp Reset: the weapon starts charging from nothing. Its animation
	// is told to stop after the current loop and forgotten, the weapon is
	// taken off the animation notification list, it is no longer ready,
	// the cameo charge state is forgotten (-1) and the recharge timer
	// restarts with the full recharge time; a timer that was stopped
	// stays stopped (with the full time on it).
	void Reset();

	// (?) The animation dropped (0x6CB2E0, the block Reset and the others
	// hold in line): with an animation, it is told to stop after its
	// current loop (RemainingIterations 0) and forgotten, and the weapon
	// leaves the animation notification list; when an earlier animation had
	// died (AnimationGotInvalid), the weapon leaves the list once more and
	// the flag is cleared. No caller in the executable. Named by behavior.
	void Drop_Animation();

	// YRpp StopPreclickAnim: drops the animation like Reset, then, for a
	// weapon that is present, not ready and not suspended (a suspended
	// one still counts when its type has PreClick), restarts the recharge
	// timer with the full time (running, even if it was stopped) and puts
	// a charge-drain weapon back to state 0. True when the timer was
	// restarted. `isPlayer` is not read.
	bool StopPreclickAnim(bool isPlayer);

	// Frames a full recharge takes: the custom time when one is set (not -1),
	// else the type's.
	int GetRechargeTime() const;

	// Sets, or clears (-1), the custom recharge time.
	void SetRechargeTime(int frames);
	void ResetRechargeTime();

	void SetReadiness(bool ready);

	// Restarts the recharge timer at `percent` (0..100) of the recharge time
	// already elapsed, when the weapon is present; 100 percent also marks
	// it ready. The percentage is applied as percent * 0.01f * time,
	// truncated.
	void SetCharge(int percent);

	// Whether the sidebar should draw a charge bar: always for charge-drain
	// weapons, otherwise while not ready.
	bool ShouldDrawProgress() const;

	// Ready and not suspended; a charge-drain weapon counts as ready while
	// it is charging or draining.
	bool CanFire() const;

	// Whether the weapon needs power: its type's IsPowered.
	bool IsPowered() const;

	// Whether the sidebar tab should flash: the weapon can fire and the
	// type's FlashSidebarTabFrames have not passed since it became ready
	// (-1 flashes forever, 0 never).
	bool ShouldFlashTab() const;

	// Suspends (or resumes) a weapon that is present, not one-time, not
	// already in that state and may be held. Resuming a weapon without
	// ManualControl whose timer is stopped restarts the timer; suspending
	// (or resuming a ManualControl one) freezes the frames left. True when
	// something changed.
	bool SetOnHold(bool hold);

	// The weapon is gone: no longer present or ready, and off ShowTimers.
	// False when it was not present.
	bool Lose();

	// The sidebar text of the weapon's state: TXT_HOLD while suspended;
	// for a charge-drain weapon TXT_CHARGING, TXT_READY or TXT_FIRESTORM_ON
	// by ChargeDrainState; else TXT_READY when ready; else null.
	WideChar const * NameReadiness() const;

	// The frame of the sidebar's clock overlay for this weapon: 0 when not
	// present, 54 when ready (not charge-drain), else the charged share of
	// the recharge time times 54, truncated and capped at 53. A charge-drain
	// weapon that is draining (state 2) counts down instead: 1 - (time *
	// ChargeToDrainRatio - left) / (time * ChargeToDrainRatio).
	int AnimStage() const;

	// The house gets the weapon; nothing (false) for one it already has.
	// IsPresent is set, IsOneTime is `oneTime`, the blink state cleared and
	// the type's UIName taken. A lasting weapon that was suspended and can
	// be held leaves the hold (its timer runs again; a ManualControl
	// type's is stopped with what it had left). A ShowTimer type of a
	// house whose country is not MultiplayPassive joins ShowTimers. Then
	// the recharge starts: for an ordinary type as StopPreclickAnim does
	// it (and its answer is this function's); a ManualControl type's
	// timer is set to the full time and stopped, the answer false.
	// With `onHold` a lasting weapon that can be held is put on hold (its
	// timer stopped). A one-time weapon is charged at once
	// (SetCharged(announce)). YRpp says the answer tells whether the
	// weapon was granted; it is whether the recharge was restarted.
	bool Grant(bool oneTime, bool announce, bool onHold);

	// YRpp ClickFire: the weapon is fired at `cell`, by the player when
	// `isPlayer`. A charge-drain weapon of a human house is switched: a
	// draining one (state 2) goes back to charging (1) with the time it
	// had left turned back into charge (the recharge time less the frames
	// left divided by [General] ChargeToDrainRatio), not launched; a
	// charging one (1) starts draining for the charge it holds times the
	// ratio and is launched; in any other state nothing happens. A
	// computer house's charge-drain weapon is launched while its firestorm
	// is off. Any other weapon fires when its timer runs and it is present
	// and ready, or always when its type has PostClick; a lightning storm
	// while one is deferred, or a psychic dominator while one is active,
	// is refused (the player is told why). After the launch it is no
	// longer ready (unless PostClick); a one-time weapon is then taken
	// away (off ShowTimers; the only true answer); a ManualControl
	// weapon's timer is set to the full time and stopped; one without
	// PreClick or PostClick starts recharging as StopPreclickAnim does.
	// False in every other case.
	bool ClickFire(bool isPlayer, CellStruct const & cell);

	// The weapon's effect at `cell`, by its type's kind (Type; any other
	// does nothing). Every kind but the warp (4) wants the weapon ready.
	// Where a kind says an announcement, it is made unless launches are
	// muted (HouseClass::MuteSWLaunches); for the player each kind but the
	// chronosphere's first click then forgets the aimed weapon
	// (Unsorted::CurrentSWType -1) and silences its ready line. Centres
	// are cells' centres, "raised" ones lifted by the bridge height over a
	// bridge head; animations go 5 leptons above them.
	//  - 0, nuclear missile: a one-time weapon (IsOneTime, present) fires
	//    the NukePayload weapon's projectile from 20,000 leptons above
	//    the cell's raised ground, the target its cell (warned with
	//    PSIWARN; launch line, DigSound there). Otherwise the house's
	//    building of the first type that is a silo for this weapon
	//    (NukeSilo, SuperWeapon or SuperWeapon2) is given Mission Missile
	//    and FiringSWType, the house's NukeTarget becomes `cell` (DigSound
	//    at the cell's ground, launch line). The house rechecks its tech
	//    tree either way.
	//  - 1, iron curtain: IronCurtainInvokeAnim at the raised centre, a
	//    radar event (13), and everything in the cell and its eight
	//    neighbours but an immobilized foot is curtained for
	//    IronCurtainDuration.
	//  - 2, lightning storm: LightningStorm::Start with the rules'
	//    duration and deferment.
	//  - 3, chronosphere: ChronoMapCoords becomes `cell` and the
	//    chronosphere's animation is made 10 leptons above the raised
	//    centre; the player aims the warp next (CurrentSWType 4), for
	//    anyone else the animation is hidden and its sound stopped.
	//  - 4, warp: radar events at both cells, the chronosphere's animation
	//    dropped, ChronoBlastDest and ChronoBlast at the two raised
	//    centres; then every foot on the ground in the nine cells around
	//    ChronoMapCoords: the living (Organic, not Teleporter) die by the
	//    C4 warhead; the curtained, immobilized, warping, or a vehicle in
	//    its weapons factory stay; the rest leave a bunker and ride a
	//    Teleport locomotor to the same place around `cell` (a vehicle the
	//    cell's centre, anything else its own offset), immobilized, with
	//    ChronoWarpedByHouse set. A squid lets go of its victim first.
	//  - 5 and 6, paradrops: a PDPLANE per entry of the side's (6: the
	//    American) paradrop lists, at the cell, or the nearest dry place
	//    for water.
	//  - 7, psychic dominator: a radar event, PsyDom::Start, the activate
	//    sound at the centre.
	//  - 8, spy plane: a SPYP plane for each entry of the Allied paradrop
	//    list (quirk kept).
	//  - 9, genetic mutator: IonBlast at the raised centre, a radar event,
	//    then MutateExplosion's damage, or every infantry in the nine
	//    cells killed by MutateWarhead.
	//  - 10, force shield: the invoke animation, the special sound's time
	//    and place, StartSound, a power outage for the house, and the
	//    allied buildings within ForceShieldRadius cells shielded.
	//  - 11, psychic reveal: the area revealed for the house twice (the
	//    second with the increase flag) and the activate sound.
	void Launch(CellStruct const & cell, bool isPlayer);

	// (?) A weapon the house has becomes ready now: IsReady is set, the
	// recharge timer restarted with nothing left (the original takes the
	// recharge time, converted to a double and back, off itself),
	// ReadyFrame is this frame and a charge-drain weapon goes to state 1.
	// With `announce` the announcer says the line of the weapon's kind:
	// EVA_NuclearMissileReady (0), EVA_IronCurtainReady (1),
	// EVA_LightningStormReady (2), EVA_ChronosphereReady (3),
	// EVA_ReinforcementsReady (5, 6), EVA_PsychicDominatorReady (7),
	// EVA_SpyPlaneReady (8), EVA_GeneticMutatorReady (9),
	// EVA_ForceShieldReady (10), EVA_PsychicRevealReady (11); nothing for
	// kind 4 or any other. Named by behavior.
	void SetCharged(bool announce);

	// The superweapons whose timers the sidebar shows: the
	// DynamicVectorClass<SuperClass*> at 0xA83D50.
	// (?) The three small functions SuperClass's code keeps out of line,
	// members of the timer and of the vector in the executable; statics
	// here because those headers belong to the shared runtime. Named by
	// behavior.
	//
	// Stops a running timer, keeping the frames it had left (none when it
	// had run out). A stopped timer is left alone.
	static void PauseTimer(CDTimerClass & timer);
	// Starts a stopped timer from this frame with what it has left. A
	// running timer is left alone.
	static void ResumeTimer(CDTimerClass & timer);
	// Takes the first entry equal to `item` out of `vector` (found through
	// the vector's FindItemIndex slot), closing the gap; false when there
	// is none.
	static bool RemoveItem(DynamicVectorClass<SuperClass *> & vector, SuperClass * const & item);

	static DynamicVectorClass<SuperClass *> ShowTimers;

	// Every superweapon instance: the DynamicVectorClass<SuperClass*> at
	// 0xA83CB8 (the Items word a reader loads is 0xA83CBC), bound to the
	// generated initial value.
	static DynamicVectorClass<SuperClass *> & Array; // 0xA83CB8

	int CustomChargeTime;          // +0x24 -1 for the type's
	SuperWeaponTypeClass * Type;   // +0x28
	HouseClass * Owner;            // +0x2C
	CDTimerClass RechargeTimer;    // +0x30
	WideChar const * UIName = nullptr; // +0x3C (?) the type's UIName, taken by Grant (YRpp: unused_3C)
	bool BlinkState = false;       // +0x40
	long long BlinkTimer = 0;      // +0x48 YRpp LARGE_INTEGER
	int SpecialSoundDuration = 0;  // +0x50 frames until the type's SpecialSound plays, -1 for none
	CoordStruct SpecialSoundLocation{}; // +0x54
	bool CanHold;                  // +0x60
	CellStruct ChronoMapCoords{};  // +0x62
	// Modelling: the C++ default constructor (not a game function) leaves
	// the animation empty, so a weapon made by it alone can be destroyed;
	// both game constructors set the two fields anyway.
	AnimClass * Animation = nullptr; // +0x68
	bool AnimationGotInvalid = false; // +0x6C
	bool IsPresent;                // +0x6D
	bool IsOneTime;                // +0x6E removed once fired
	bool IsReady;                  // +0x6F
	bool IsSuspended;              // +0x70
	int ReadyFrame;                // +0x74 frame it became ready
	int CameoChargeState;          // +0x78 the sidebar's last charge picture, -1 for none
	int ChargeDrainState;          // +0x7C YRpp ChargeDrainState: 0 none, 1 charging, 2 draining
};
