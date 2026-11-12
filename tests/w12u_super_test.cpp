// SuperClass: the game's constructor, a frame of the charge and the
// chronosphere's animation (wave 12b, upper range).
// VERIFIES 0x6CAF90
// VERIFIES 0x6CBCA0
// VERIFIES 0x6CB3A0
//
// Expected values by hand from the disassembly. The clock overlay picture
// is AnimStage's (0x6CBEE0, tested in w6u_radsite_test): the charged
// share of the recharge time times 54, truncated. The announcer's line is
// seen as w12a_buildingowner_test does: with a stream and empty queues a
// requested VoxClass waits.
#include "w10a_world.h"

#include "anim/animclass.h"
#include "animtype/animtypeclass.h"
#include "audio/audiostream.h"
#include "audio/voxclass.h"
#include "housetype/housetypeclass.h"
#include "object/pointerexpirednotification.h"
#include "super/superclass.h"
#include "super/superweapontypeclass.h"

using namespace W10a;

namespace {

World * theWorld = nullptr;

int Listed(DynamicVectorClass<AbstractClass *> const & list, AbstractClass * object)
{
	int count = 0;
	for (int i = 0; i < list.Count; ++i) {
		count += list.Items[i] == object ? 1 : 0;
	}
	return count;
}

template<class T>
void Unlist(DynamicVectorClass<T *> & list, T * object)
{
	int index = list.FindItemIndex(object);
	while (index != -1) {
		list.RemoveItem(index);
		index = list.FindItemIndex(object);
	}
}

void TestConstructor()
{
	Unsorted::CurrentFrame = 1000;
	SuperWeaponTypeClass type;
	HouseClass house;
	int const supers = SuperClass::Array.Count;
	SuperClass * const super = new SuperClass(&type, &house);
	Check("made: the type, the owner, no custom time", super->Type == &type && super->Owner == &house
		&& super->CustomChargeTime == -1);
	Check("made: the timer started now with nothing on it", super->RechargeTimer.StartTime == 1000
		&& super->RechargeTimer.TimeLeft == 0);
	Check("made: no blink, no special sound, may be held", !super->BlinkState && super->BlinkTimer == 0
		&& super->SpecialSoundDuration == -1 && super->CanHold);
	Check("made: the zero chrono cell, no animation", super->ChronoMapCoords.X == 0 && super->ChronoMapCoords.Y == 0
		&& super->Animation == nullptr && !super->AnimationGotInvalid);
	Check("made: not present, one-time, ready or suspended", !super->IsPresent && !super->IsOneTime && !super->IsReady
		&& !super->IsSuspended);
	Check("made: ready at -100, no cameo or drain state", super->ReadyFrame == -100 && super->CameoChargeState == -1
		&& super->ChargeDrainState == -1);
	Check("made: listed once in Array", SuperClass::Array.Count == supers + 1
		&& SuperClass::Array.Items[supers] == super);
	Check("made: on the type and house notification lists",
		Listed(PointerExpiredNotification::NotifyInvalidType.Array, super) == 1
		&& Listed(PointerExpiredNotification::NotifyInvalidHouse.Array, super) == 1);
	SuperClass * const second = new SuperClass(&type, &house);
	Check("made: each gets its own id", second->UniqueID != super->UniqueID);
	for (SuperClass * made : {super, second}) {
		Unlist(SuperClass::Array, made);
		Unlist(PointerExpiredNotification::NotifyInvalidType.Array, static_cast<AbstractClass *>(made));
		Unlist(PointerExpiredNotification::NotifyInvalidHouse.Array, static_cast<AbstractClass *>(made));
		delete made;
	}
}

// The announcer ready to queue, with the twelve lines of the weapons.
struct Speech
{
	Speech()
	{
		VoxClass::QueuedInterrupts.InitHead();
		VoxClass::Criticals.InitHead();
		for (AudioListNode & queue : VoxClass::PriorityQueues) {
			queue.InitHead();
		}
		VoxClass::Reserved = nullptr;
		VoxClass::Current = nullptr;
		VoxClass::DisableCount = 0;
		VoxClass::QueuesReady = 1;
		VoxClass::Stream = &stream;
		nuclear = new VoxClass("EVA_NuclearMissileReady");
		reveal = new VoxClass("EVA_PsychicRevealReady");
	}
	void Quiet()
	{
		VoxClass::ClearQueues();
		VoxClass::Current = nullptr;
	}
	static bool Waiting(VoxClass const * vox) { return vox->State == VoxClass::Waiting; }
	AudioStream stream;
	VoxClass * nuclear = nullptr;
	VoxClass * reveal = nullptr;
};

void TestCharge()
{
	Unsorted::CurrentFrame = 1000;
	Unsorted::CurrentSWType = -1;
	static Speech speech;
	static SuperWeaponTypeClass type;
	type.RechargeTime = 300;
	type.Type = 0;
	HouseClass house;
	SuperClass super{};
	super.Type = &type;
	super.Owner = &house;
	super.IsPresent = true;
	super.CustomChargeTime = -1;
	super.CameoChargeState = -1;
	super.SpecialSoundDuration = -1;
	super.RechargeTimer = CDTimerClass{1000, 0, 300};

	// Charging: the clock picture is kept when it changes.
	Check("charging: picture 0 is new", super.HasChargeProgressed(false) && super.CameoChargeState == 0);
	Check("charging: the same picture", !super.HasChargeProgressed(false));
	Unsorted::CurrentFrame = 1150;
	Check("charging: half way, picture 27", super.HasChargeProgressed(false) && super.CameoChargeState == 27);
	Check("charging: not ready yet", !super.IsReady);

	// Time up: ready now, the line for the player.
	speech.Quiet();
	Unsorted::CurrentFrame = 1300;
	Check("ready: true", super.HasChargeProgressed(true));
	Check("ready: ready at this frame", super.IsReady && super.ReadyFrame == 1300);
	Check("ready: the nuclear line", Speech::Waiting(speech.nuclear) && !Speech::Waiting(speech.reveal));
	Check("ready: nothing more", !super.HasChargeProgressed(true));

	// Not for the player: no line. Kind 11 has its own line, kind 4 none.
	speech.Quiet();
	super.IsReady = false;
	type.Type = 11;
	super.HasChargeProgressed(false);
	Check("ready, not the player: no line", !Speech::Waiting(speech.reveal) && super.IsReady);
	speech.Quiet();
	super.IsReady = false;
	super.HasChargeProgressed(true);
	Check("ready, kind 11: its line", Speech::Waiting(speech.reveal) && !Speech::Waiting(speech.nuclear));
	speech.Quiet();
	super.IsReady = false;
	type.Type = 4;
	Unsorted::CurrentFrame = 1400;
	Check("ready, kind 4: no line, still ready now", super.HasChargeProgressed(true) && super.ReadyFrame == 1400
		&& !Speech::Waiting(speech.reveal) && !Speech::Waiting(speech.nuclear));
	type.Type = 0;

	// Not present, suspended: nothing.
	super.IsReady = false;
	super.IsPresent = false;
	Check("not present: false", !super.HasChargeProgressed(false) && !super.IsReady);
	super.IsPresent = true;
	super.IsSuspended = true;
	Check("suspended: false", !super.HasChargeProgressed(false) && !super.IsReady);
	super.IsSuspended = false;

	// A stopped timer: only a cameo state to clear.
	super.RechargeTimer = CDTimerClass{-1, 0, 100};
	super.CameoChargeState = 27;
	Check("stopped: the cameo state cleared", super.HasChargeProgressed(false) && super.CameoChargeState == -1);
	Check("stopped: then nothing", !super.HasChargeProgressed(false));

	// Charge drain: a ready weapon still counts; time up while charging
	// keeps it charging and ready; draining starts the charge again.
	type.UseChargeDrain = true;
	super.IsReady = true;
	super.RechargeTimer = CDTimerClass{1000, 0, 100};
	super.ChargeDrainState = 0;
	Check("drain, time up: charging and ready", super.HasChargeProgressed(false) && super.ChargeDrainState == 1
		&& super.IsReady);
	super.ChargeDrainState = 2;
	super.CustomChargeTime = 40;
	Check("drain, drained: charging again with the custom time", super.HasChargeProgressed(false)
		&& super.ChargeDrainState == 0 && super.RechargeTimer.StartTime == 1400 && super.RechargeTimer.TimeLeft == 40);
	type.UseChargeDrain = false;
	super.CustomChargeTime = -1;

	// The special sound counts down and plays at 0 (then -1), even for a
	// weapon that is not present.
	super.IsPresent = false;
	super.SpecialSoundDuration = 2;
	super.HasChargeProgressed(false);
	Check("special sound: counted down", super.SpecialSoundDuration == 1);
	super.HasChargeProgressed(false);
	Check("special sound: played, then none", super.SpecialSoundDuration == -1);
	super.SpecialSoundDuration = 0;
	super.HasChargeProgressed(false);
	Check("special sound: 0 plays at once", super.SpecialSoundDuration == -1);

	// The animation is hidden unless type 4 is being aimed.
	FakeAnim anim;
	super.Animation = &anim;
	Unsorted::CurrentSWType = 4;
	super.HasChargeProgressed(false);
	Check("aiming type 4: the animation stays visible", !anim.Invisible);
	Unsorted::CurrentSWType = 0;
	super.HasChargeProgressed(false);
	Check("otherwise: the animation hidden", anim.Invisible);
	super.Animation = nullptr;
	Unsorted::CurrentSWType = -1;
	speech.Quiet();
}

void TestChronoAnim()
{
	theWorld->Reset();
	Unsorted::CurrentFrame = 500;
	static AnimTypeClass placement;
	placement.End = 10;
	placement.LoopEnd = 8;
	placement.LoopCount = 1;
	placement.Rate = 3;
	theWorld->Rules.ChronoPlacement = &placement;
	SuperClass super{};
	FakeAnim old;
	old.RemainingIterations = 5;
	DynamicVectorClass<AbstractClass *> & watchers = PointerExpiredNotification::NotifyInvalidAnim.Array;
	super.Animation = &old;
	super.AnimationGotInvalid = true;
	watchers.AddItem(&super);
	watchers.AddItem(&super);
	int const anims = AnimClass::Array.Count;
	super.CreateChronoAnim(CoordStruct{1408, 1408, 30});
	Check("the old animation runs out and is dropped", old.RemainingIterations == 0 && !super.AnimationGotInvalid);
	AnimClass * const made = AnimClass::Array.Count == anims + 1 ? AnimClass::Array.Items[anims] : nullptr;
	Check("a ChronoPlacement animation is the weapon's", made != nullptr && super.Animation == made
		&& made->Type == &placement);
	Check("its arguments: no delay, one loop, flags 0x600", made != nullptr && made->LoopDelay == 0
		&& made->AnimFlags == 0x600u && !made->Reverse);
	Check("the weapon watches it once", Listed(watchers, &super) == 1);
	Unlist(watchers, static_cast<AbstractClass *>(&super));
	Unlist(AnimClass::Array, made);
	delete made;
	super.Animation = nullptr;
	theWorld->Rules.ChronoPlacement = nullptr;
}

} // namespace

int main()
{
	static World world;
	theWorld = &world;
	TestConstructor();
	TestCharge();
	TestChronoAnim();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
