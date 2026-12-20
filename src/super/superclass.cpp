#include "super/superclass.h"

#include "library/alpha2.h"
#include "library/alpha5.h"
#include "library/alpha3.h"
#include "library/alpha4.h"
#include "library/alpha7.h"
#include "library/alpha8.h"
#include "library/beta1.h"
#include "library/beta3.h"
#include "library/beta4.h"
#include "library/delta3.h"
#include "library/delta4.h"
#include "library/gamma12.h"
#include "library/gamma2.h"
#include "library/gamma4.h"
#include "library/gamma6.h"
#include "library/library.h"
#include "runtime/comerror.h"
#include "runtime/fixes.h"
#include "saveload/classids.h"
#include "types/technotypeclass.h"

#include "game/globals.h"
#include "rules/rulesclass.h"
#include "runtime/fpu.h"

// gamemd 0x6CC260 SuperClass::GetRechargeTime() const
int SuperClass::GetRechargeTime() const
{
	if (CustomChargeTime != -1) {
		return CustomChargeTime;
	}
	return Type->RechargeTime;
}

// gamemd 0x6CC280 SuperClass::SetRechargeTime(int frames)
void SuperClass::SetRechargeTime(int frames)
{
	CustomChargeTime = frames;
}

// gamemd 0x6CC290 SuperClass::ResetRechargeTime()
void SuperClass::ResetRechargeTime()
{
	CustomChargeTime = -1;
}

// gamemd 0x6CB820 SuperClass::SetReadiness(bool ready)
void SuperClass::SetReadiness(bool ready)
{
	IsReady = ready;
}

// gamemd 0x6CC1E0 SuperClass::SetCharge(int percent)
void SuperClass::SetCharge(int percent)
{
	if (!IsPresent || percent < 0 || percent > 100) {
		return;
	}
	int total = CustomChargeTime;
	if (total == -1) {
		total = Type->RechargeTime;
	}
	// percent * 0.01f * total on the x87, truncated toward zero. 0.01f is a
	// little below 1/100, so the product never lands on a whole number and
	// the rounding mode cannot change the truncation.
	int elapsed = static_cast<int>(static_cast<double>(percent) * static_cast<double>(0.01f) * static_cast<double>(total));
	int left = total - elapsed;
	if (left == 0) {
		IsReady = true;
	}
	// The original stores CurrentFrame twice (once under a redundant test)
	// and an uninitialized stack word in the timer's clock slot (+0x04),
	// which carries no data; left alone here.
	RechargeTimer.StartTime = Unsorted::CurrentFrame;
	RechargeTimer.TimeLeft = left;
}

// gamemd 0x6CDE90 SuperClass::ShouldDrawProgress() const
bool SuperClass::ShouldDrawProgress() const
{
	if (Type->UseChargeDrain) {
		return true;
	}
	return !IsReady;
}

// gamemd 0x6CC360 SuperClass::CanFire() const
bool SuperClass::CanFire() const
{
	if (IsSuspended) {
		return false;
	}
	if (Type->UseChargeDrain) {
		return ChargeDrainState != 0;
	}
	return IsReady;
}

// gamemd 0x6CE1A0 SuperClass::ShouldFlashTab() const
bool SuperClass::ShouldFlashTab() const
{
	if (IsSuspended) {
		return false;
	}
	bool armed = Type->UseChargeDrain ? ChargeDrainState != 0 : IsReady;
	if (!armed) {
		return false;
	}
	int frames = Type->FlashSidebarTabFrames;
	if (frames == -1) {
		return true;
	}
	return frames != 0 && Unsorted::CurrentFrame < ReadyFrame + frames;
}

#include "game/initialvalues.h"
#include "text/stringtable.h"

// gamemd 0x4E7960 SuperClass::ShowTimers initializer (?)
// gamemd 0x4E79A0 SuperClass::ShowTimers exit routine (?)
DynamicVectorClass<SuperClass *> SuperClass::ShowTimers;
DynamicVectorClass<SuperClass *> & SuperClass::Array = InitialValues::SuperClass_Array;

// gamemd 0x6CB4D0 SuperClass::SetOnHold(bool)
bool SuperClass::SetOnHold(bool hold)
{
	if (!IsPresent || IsOneTime || hold == IsSuspended || !CanHold) {
		return false;
	}
	if constexpr (Library::Points) {
		// LIBRARY Beta4 fix 11 (NPatch Extended): a Chronosphere's warp
		// being aimed is dropped, its source's animation too.
		if (hold && Library::Beta4::Hold_Drops_Warp(this)) {
			Drop_Animation();
		}
	}
	if (!hold && !Type->ManualControl) {
		if (RechargeTimer.StartTime == -1) {
			RechargeTimer.StartTime = Unsorted::CurrentFrame;
			IsSuspended = false;
			return true;
		}
		// A running timer keeps running.
	} else if (RechargeTimer.StartTime != -1) {
		// The frames left are frozen into TimeLeft and the timer stopped.
		int left = RechargeTimer.TimeLeft;
		int const elapsed = Unsorted::CurrentFrame - RechargeTimer.StartTime;
		left = elapsed < left ? left - elapsed : 0;
		RechargeTimer.TimeLeft = left;
		RechargeTimer.StartTime = -1;
	}
	IsSuspended = hold;
	return true;
}

// gamemd 0x6CB7B0 SuperClass::Lose()
bool SuperClass::Lose()
{
	if (!IsPresent) {
		return false;
	}
	IsReady = false;
	IsPresent = false;
	// FindItemIndex through the vector's vtable, RemoveItem inlined.
	int const index = ShowTimers.FindItemIndex(this);
	if (index != -1) {
		ShowTimers.RemoveItem(index);
	}
	return true;
}

// gamemd 0x6CC2A0 SuperClass::IsPowered() const
bool SuperClass::IsPowered() const
{
	return Type->IsPowered; // +0x28; +0xE6
}

// gamemd 0x6CC2B0 SuperClass::NameReadiness()
WideChar const * SuperClass::NameReadiness() const
{
	// The labels are the strings at 0x83FB2C, 0x8424EC, 0x81B454 and
	// 0x8424FC; the file name and line only feed the compiled-out debug
	// print.
	char const * const file = "D:\\ra2mdpost\\Super.CPP";
	if constexpr (Library::Points) {
		// LIBRARY Gamma2 Text.Hold=, Text.Ready=, Text.Charging=,
		// Text.Active=, Text.Preparing= (Ares 0.2).
		if (WideChar const * const text = Library::Gamma2::Readiness_Text(this)) {
			return text;
		}
	}
	if (IsSuspended) {
		return StringTable::LoadString("TXT_HOLD", nullptr, file, 0x3B6);
	}
	if (Type->UseChargeDrain) {
		switch (ChargeDrainState) {
		case 0: // none: charging up
			return StringTable::LoadString("TXT_CHARGING", nullptr, file, 0x397);
		case 1: // charging: ready to turn on
			return StringTable::LoadString("TXT_READY", nullptr, file, 0x39A);
		case 2: // draining: on
			return StringTable::LoadString("TXT_FIRESTORM_ON", nullptr, file, 0x39D);
		default:
			return nullptr;
		}
	}
	if (IsReady) {
		return StringTable::LoadString("TXT_READY", nullptr, file, 0x3B0);
	}
	return nullptr;
}

// gamemd 0x6CDEB0 SuperClass::GetClassID(ClassID *) const
long OPENYR_SYSTEM_CALL SuperClass::GetClassID(ClassID * id) const
{
	if (id == nullptr) {
		return static_cast<long>(0x80004003u);  // E_POINTER
	}
	// The four dwords 0xD7F754C6, 0x11D2391C, 0x1000649B, 0xE82F974B.
	*id = ClassIds::Super;
	return 0;
}

// gamemd 0x6CDFF0 SuperClass::PointerExpired(AbstractClass *, bool)
void SuperClass::PointerExpired(AbstractClass * object, bool removed)
{
	(void)removed;
	// The executable compares the raw addresses; the kinds are not asked.
	void const * const address = object;
	if (address == static_cast<void const *>(Owner)) {
		Owner = nullptr;
	}
	if (address == static_cast<void const *>(Type)) {
		Type = nullptr;
	}
	if (address == static_cast<void const *>(Animation)) {
		// Quirk kept: a null `object` with no animation also sets the flag.
		Animation = nullptr;
		AnimationGotInvalid = true;
	}
}

// gamemd 0x6CBEE0 SuperClass::AnimStage()
// From the disassembly (the pseudocode lost the x87 work). The recharge
// time is not checked for zero: the division then yields an infinity or a
// NaN, which _ftol turns into 0 (the low half of the x87's 64-bit
// indefinite), so a weapon with no recharge time is at stage 0.
int SuperClass::AnimStage() const
{
	if (!IsPresent) {
		return 0;
	}
	if (!Type->UseChargeDrain && IsReady) {
		return 54;
	}
	if constexpr (Library::Points) {
		// LIBRARY Delta4 UseWeeds.StorageTimer= (Phobos 0.4).
		int const stage = Library::Delta4::Weeds_Stage(this);
		if (stage != -1) {
			return stage;
		}
	}
	int const total = CustomChargeTime != -1 ? CustomChargeTime : Type->RechargeTime;
	// The timer's frames left, inlined.
	int left = RechargeTimer.TimeLeft;
	if (RechargeTimer.StartTime != -1) {
		int const elapsed = Unsorted::CurrentFrame - RechargeTimer.StartTime;
		left = elapsed < left ? left - elapsed : 0;
	}
	double share;
	if (Type->UseChargeDrain && ChargeDrainState == 2) {
		double ratio = RulesClass::Instance->ChargeToDrainRatio;
		if constexpr (Library::Points) {
			// LIBRARY Gamma2 SW.ChargeToDrainRatio= (Ares 0.2).
			ratio = Library::Gamma2::Drain_Ratio(Type, ratio);
		}
		double const drained = FPU::Chop_Subtract(
			FPU::Chop_Multiply(static_cast<double>(total), ratio), static_cast<double>(left));
		share = FPU::Chop_Subtract(1.0,
			FPU::Chop_Divide(drained, FPU::Chop_Multiply(static_cast<double>(total), ratio)));
	} else {
		share = FPU::Chop_Divide(static_cast<double>(total - left), static_cast<double>(total));
	}
	int const stage = FPU::Ftol(FPU::Chop_Multiply(share, 54.0));
	return stage >= 53 ? 53 : stage;
}

#include "anim/animclass.h"
#include "ionblast/ionblastclass.h"
#include "object/pointerexpirednotification.h"
#include "runtime/crc.h"

namespace
{

// DynamicVectorClass::RemoveItem as the destructor inlines it: the item's
// index through the vector's vtable (slot 4), then, for an index below the
// count, the items after it moved down one.
template <typename T, typename U>
void RemoveInline(DynamicVectorClass<T> & vector, U * item)
{
	int const index = vector.FindItemIndex(item); // slot 4
	if (index != -1) {
		vector.RemoveItem(index);
	}
}

} // namespace

// gamemd 0x6CB2E0 SuperClass::Drop_Animation() (?)
// The block Reset and StopPreclickAnim share (and the others below hold in
// line): the animation is told to stop after its current loop and
// forgotten, and the weapon leaves the animation notification list
// (0xB0F5B8) - once for the animation and once more when an earlier
// animation had already died. No caller in the executable: every user has
// it in line.
void SuperClass::Drop_Animation()
{
	DynamicVectorClass<AbstractClass *> & watchers = PointerExpiredNotification::NotifyInvalidAnim.Array;
	if (Animation != nullptr) {
		Animation->RemainingIterations = 0;
		Animation = nullptr;
		int const index = watchers.FindItemIndex(this); // slot 4
		if (index != -1) {
			watchers.RemoveItem(index);
		}
	}
	if (AnimationGotInvalid) {
		int const index = watchers.FindItemIndex(this);
		if (index != -1) {
			watchers.RemoveItem(index);
		}
		AnimationGotInvalid = false;
	}
}

// gamemd 0x6CB120 SuperClass::~SuperClass()
// gamemd 0x6CE220 SuperClass::~SuperClass() (deleting)
SuperClass::~SuperClass()
{
	Drop_Animation();
	RemoveInline(ShowTimers, this);                                           // 0xA83D50
	RemoveInline(Array, this);                                                // 0xA83CB8
	RemoveInline(PointerExpiredNotification::NotifyInvalidType.Array, static_cast<AbstractClass *>(this));  // 0xB0F670
	RemoveInline(PointerExpiredNotification::NotifyInvalidHouse.Array, static_cast<AbstractClass *>(this)); // 0xB0F6C8
}

// gamemd 0x6CE0B0 SuperClass::Reset()
void SuperClass::Reset()
{
	Drop_Animation();
	IsReady = false;
	bool const wasStopped = RechargeTimer.StartTime == -1;
	CameoChargeState = -1;
	int const time = CustomChargeTime == -1 ? Type->RechargeTime : CustomChargeTime;
	// CDTimerClass::Start inlined; the clock slot (+0x34) gets an
	// uninitialized stack word in the executable: left alone.
	RechargeTimer.StartTime = Unsorted::CurrentFrame;
	RechargeTimer.TimeLeft = time;
	// A timer that was stopped is stopped again (CDTimerClass::Pause
	// inlined): the frames left are kept, a negative time becomes 0.
	if (wasStopped && RechargeTimer.StartTime != -1) {
		int const elapsed = Unsorted::CurrentFrame - RechargeTimer.StartTime;
		RechargeTimer.TimeLeft = elapsed < RechargeTimer.TimeLeft ? RechargeTimer.TimeLeft - elapsed : 0;
		RechargeTimer.StartTime = -1;
	}
}

// gamemd 0x6CB830 SuperClass::StopPreclickAnim(bool)
bool SuperClass::StopPreclickAnim(bool isPlayer)
{
	(void)isPlayer;
	Drop_Animation();
	if (IsPresent && !IsReady && (!IsSuspended || Type->PreClick)) {
		CameoChargeState = -1;
		// The executable first resumes a stopped timer (StartTime =
		// CurrentFrame) and then starts it anyway.
		int const time = CustomChargeTime == -1 ? Type->RechargeTime : CustomChargeTime;
		RechargeTimer.StartTime = Unsorted::CurrentFrame;
		RechargeTimer.TimeLeft = time;
		if (Type->UseChargeDrain) {
			ChargeDrainState = 0;
		}
		return true;
	}
	return false;
}

// gamemd 0x6CE020 SuperClass::ComputeCRC(CRCEngine &) const
void SuperClass::ComputeCRC(CRCEngine & crc) const
{
	AbstractClass::ComputeCRC(crc);
	crc(IsPresent);
	crc(IsOneTime);
	crc(IsReady);
	crc(CameoChargeState);
	crc(ChargeDrainState);
	crc(CanHold);
	crc(AnimationGotInvalid);
	if (Animation != nullptr) {
		crc(static_cast<int>(Animation->RemainingIterations)); // the byte zero-extended
		crc(Animation->Fetch_ID());
	}
}

// gamemd 0x6CE280 CDTimerClass::Pause() (?)
void SuperClass::PauseTimer(CDTimerClass & timer)
{
	if (timer.StartTime != -1) {
		int left = timer.TimeLeft;
		int const elapsed = Unsorted::CurrentFrame - timer.StartTime;
		if (elapsed < left) {
			timer.StartTime = -1;
			timer.TimeLeft = left - elapsed;
			return;
		}
		left = 0;
		timer.TimeLeft = left;
		timer.StartTime = -1;
	}
}

// gamemd 0x6CE2C0 CDTimerClass::Resume() (?)
void SuperClass::ResumeTimer(CDTimerClass & timer)
{
	if (timer.StartTime == -1) {
		timer.StartTime = Unsorted::CurrentFrame;
	}
}

// gamemd 0x6CE2D0 DynamicVectorClass<SuperClass *>::Remove(SuperClass * const &) (?)
bool SuperClass::RemoveItem(DynamicVectorClass<SuperClass *> & vector, SuperClass * const & item)
{
	int index = vector.FindItemIndex(item);
	if (index != -1 && index < vector.Count) {
		--vector.Count;
		for (; index < vector.Count; ++index) {
			vector.Items[index] = vector.Items[index + 1];
		}
		return true;
	}
	return false;
}

#include "runtime/vectorclass.h"

// The vector functions the executable holds for SuperClass *: each is a
// template body of runtime/vectorclass.h again (tools/vectors.py compared its
// normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x4EF620 VectorClass<SuperClass *>::~VectorClass() (deleting)
// gamemd 0x4EF670 DynamicVectorClass<SuperClass *>::~DynamicVectorClass() (deleting)
template VectorClass<SuperClass *>::~VectorClass();
// gamemd 0x4E96C0 VectorClass<SuperClass *>::operator==(VectorClass<SuperClass *> const &) const
template bool VectorClass<SuperClass *>::operator==(VectorClass<SuperClass *> const &) const;
// gamemd 0x4E9700 VectorClass<SuperClass *>::SetCapacity(int, SuperClass * *)
template bool VectorClass<SuperClass *>::SetCapacity(int, SuperClass * *);
// gamemd 0x4E9840 DynamicVectorClass<SuperClass *>::SetCapacity(int, SuperClass * *)
template bool DynamicVectorClass<SuperClass *>::SetCapacity(int, SuperClass * *);
// gamemd 0x4E97B0 VectorClass<SuperClass *>::Clear()
template void VectorClass<SuperClass *>::Clear();
// gamemd 0x4E8350 DynamicVectorClass<SuperClass *>::Clear()
template void DynamicVectorClass<SuperClass *>::Clear();
// gamemd 0x4E97E0 VectorClass<SuperClass *>::FindItemIndex(SuperClass * const &) const
template int VectorClass<SuperClass *>::FindItemIndex(SuperClass * const &) const;
// gamemd 0x4E98F0 DynamicVectorClass<SuperClass *>::FindItemIndex(SuperClass * const &) const
template int DynamicVectorClass<SuperClass *>::FindItemIndex(SuperClass * const &) const;
// gamemd 0x4E9820 VectorClass<SuperClass *>::GetItemIndex(SuperClass * const *) const
// gamemd 0x4E8380 VectorClass<SuperClass *>::GetItemIndex(SuperClass * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<SuperClass *>::GetItemIndex(SuperClass * const *) const;
// gamemd 0x4E83A0 VectorClass<SuperClass *>::GetItem(int) const
template SuperClass * VectorClass<SuperClass *>::GetItem(int) const;
// The template's loop (runtime/vectorclass.h, 0x45ADD0) again, read from
// the pseudocode by hand.
// gamemd 0x6CE320 DynamicVectorClass<SuperClass *>::RemoveItem(int)
template bool DynamicVectorClass<SuperClass *>::RemoveItem(int);

#include "audio/voxclass.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "library/alpha1.h"
#include "library/gamma1.h"
#include "library/gamma2.h"
#include "library/library.h"
#include "runtime/fpu.h"

// gamemd 0x6CB560 SuperClass::Grant(bool, bool, bool)
bool SuperClass::Grant(bool oneTime, bool announce, bool onHold)
{
	if (IsPresent) { // +0x6D
		return false;
	}
	IsPresent = true;
	IsOneTime = oneTime;      // +0x6E
	BlinkState = false;       // +0x40
	UIName = Type->UIName;    // +0x3C; type +0x60
	bool restarted = false;
	if (!oneTime && IsSuspended && CanHold) { // +0x70, +0x60
		if (!Type->ManualControl) { // type +0xF5
			if (RechargeTimer.StartTime == -1) { // +0x30
				RechargeTimer.StartTime = Unsorted::CurrentFrame;
			}
		} else if (RechargeTimer.StartTime != -1) {
			RechargeTimer.TimeLeft = RechargeTimer.GetTimeLeft(); // 0x426630
			RechargeTimer.StartTime = -1;
		}
		IsSuspended = false;
	}
	if (Type->ShowTimer && !Owner->Type->MultiplayPassive) { // type +0xF4; house +0x34, country +0x1A6
		// DynamicVectorClass::AddItem inlined on the vector at 0xA83D50.
		ShowTimers.AddItem(this);
		if constexpr (Library::Points) {
			// LIBRARY Delta4 ShowTimer.Priority= (Phobos 0.4).
			Library::Delta4::Sort_Timers();
		}
	}
	if (!Type->ManualControl) {
		// StopPreclickAnim (0x6CB830), inlined.
		Drop_Animation();
		if (IsPresent && !IsReady && (!IsSuspended || Type->PreClick)) { // +0x6F; type +0xED
			CameoChargeState = -1; // +0x78
			ResumeTimer(RechargeTimer);                // 0x6CE2C0
			RechargeTimer.Start(GetRechargeTime());    // 0x6CC260, 0x46B640
			if (Type->UseChargeDrain) { // type +0xE5
				ChargeDrainState = 0; // +0x7C
			}
			restarted = true;
		}
	} else {
		int time = CustomChargeTime; // +0x24
		CameoChargeState = -1;
		if (time == -1) {
			time = Type->RechargeTime; // type +0xB0
		}
		RechargeTimer.StartTime = Unsorted::CurrentFrame;
		// (+0x34, the timer's clock word, takes an uninitialized stack
		// word in the original; left alone here.)
		RechargeTimer.TimeLeft = time;
		// CDTimerClass::Pause, inlined: stopped with the frames it has
		// left (none for a negative time).
		if (RechargeTimer.StartTime != -1) {
			int const elapsed = Unsorted::CurrentFrame - RechargeTimer.StartTime;
			RechargeTimer.TimeLeft = elapsed < RechargeTimer.TimeLeft ? RechargeTimer.TimeLeft - elapsed : 0;
			RechargeTimer.StartTime = -1;
		}
	}
	if (onHold && IsPresent && !IsOneTime) {
		if (!IsSuspended && CanHold) {
			PauseTimer(RechargeTimer); // 0x6CE280
			IsSuspended = true;
		}
	}
	if (IsOneTime) {
		SetCharged(announce); // 0x6CC080
	}
	return restarted;
}

namespace {

// The announcer's line for a weapon of `kind` that has become ready
// (SetCharged and HasChargeProgressed each hold the same jump table):
// none for kind 4 or a kind above 11.
char const * Ready_Line(int kind)
{
	char const * line = nullptr;
	switch (kind) {
	case 0:
		line = "EVA_NuclearMissileReady";
		break;
	case 1:
		line = "EVA_IronCurtainReady";
		break;
	case 2:
		line = "EVA_LightningStormReady";
		break;
	case 3:
		line = "EVA_ChronosphereReady";
		break;
	case 5:
	case 6:
		line = "EVA_ReinforcementsReady";
		break;
	case 7:
		line = "EVA_PsychicDominatorReady";
		break;
	case 8:
		line = "EVA_SpyPlaneReady";
		break;
	case 9:
		line = "EVA_GeneticMutatorReady";
		break;
	case 10:
		line = "EVA_ForceShieldReady";
		break;
	case 11:
		line = "EVA_PsychicRevealReady";
		break;
	default:
		break;
	}
	return line;
}

} // namespace

// gamemd 0x6CC080 SuperClass::SetCharged(bool) (?)
void SuperClass::SetCharged(bool announce)
{
	if (!IsPresent) { // +0x6D
		return;
	}
	IsReady = true; // +0x6F
	int time = CustomChargeTime; // +0x24
	if (time == -1) {
		time = Type->RechargeTime; // type +0xB0
	}
	// fild / _ftol of the time, taken off the time itself: nothing left.
	// (A difference of 0 sets IsReady once more.)
	int const left = time - FPU::Ftol(static_cast<double>(time));
	if (left == 0) {
		IsReady = true;
	}
	RechargeTimer.StartTime = Unsorted::CurrentFrame; // +0x30
	// (+0x34, the timer's clock word, takes an uninitialized stack word
	// in the original; left alone here.)
	RechargeTimer.TimeLeft = left; // +0x38
	if (announce) {
		// The jump table at 0x6CC1A4.
		char const * line = Ready_Line(Type->Type); // type +0xB4
		if constexpr (Library::Points) {
			// LIBRARY Alpha1 NewParaDrop (1.04b): the American paradrop's;
			// Alpha2 EvaReady (1.05): a clone's own.
			if (Library::Alpha1::Para_Drop_Clone(Type) != nullptr) {
				line = "EVA_ReinforcementsReady";
			}
			// Alpha2 NewDominator (1.05): the Psychic Dominator's.
			if (Library::Alpha2::Is_Dominator_Clone(Type)) {
				line = "EVA_PsychicDominatorReady";
			}
			// Alpha2 NewNuke (1.05b): the nuclear missile's.
			if (Library::Alpha2::Is_Nuke_Clone(Type)) {
				line = "EVA_NuclearMissileReady";
			}
			// Alpha3 NewSpyPlane (1.06): the spy plane's.
			if (Library::Alpha3::Is_Spy_Plane_Clone(Type)) {
				line = "EVA_SpyPlaneReady";
			}
			// Alpha5 NewLightningStorm (1.08): the lightning storm's.
			if (Library::Alpha5::Is_Storm_Clone(Type)) {
				line = "EVA_LightningStormReady";
			}
			line = Library::Alpha2::Eva_Ready(Type, line);
			// LIBRARY Gamma2 Message.Ready= (Ares 0.2).
			Library::Gamma2::Ready_Message(this);
		}
		if (line != nullptr) {
			VoxClass::Play(line, -1, -1); // 0x752700
		}
	}
	ReadyFrame = Unsorted::CurrentFrame; // +0x74
	if (Type->UseChargeDrain) { // type +0xE5
		ChargeDrainState = 1; // +0x7C
	}
}

// gamemd 0x6CDFD0 SuperClass::Save(IStream *, BOOL)
long OPENYR_SYSTEM_CALL SuperClass::Save(IStream * stream, int clearDirty)
{
	long result = Internal_Save(stream, clearDirty); // 0x410320
	if (static_cast<int>(result) >= 0) {
		result = 0;
	}
	return result;
}

#include "swizzle/swizzlemanagerclass.h"
#include "trigger/triggerimage.h"

// gamemd 0x6CDEF0 SuperClass::Load(IStream *)
long OPENYR_SYSTEM_CALL SuperClass::Load(IStream * stream)
{
	long const result = Internal_Load(stream); // 0x410380
	if (static_cast<int>(result) < 0) {
		return result;
	}
	// The no-init constructor (0x410170) and the four vtables again: the
	// language's part. A weapon that was saved with an animation is
	// listed for the animation's death again (AddItem inlined).
	if (Animation != nullptr) { // +0x68
		PointerExpiredNotification::NotifyInvalidAnim.Array.AddItem(this); // 0xB0F5B8
	}
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&Type));      // +0x28; 0xB0C110, 0x6CF240
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&Owner));     // +0x2C
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&Animation)); // +0x68
	BlinkTimer = 0; // +0x48, +0x4C
	return 0;
}

void SuperClass::Pack_Image(unsigned char * image) const
{
	using namespace TriggerImage;
	AbstractClass::Pack_Image(image);
	Put32(image, 0x24, static_cast<unsigned>(CustomChargeTime));
	Put32(image, 0x28, IdOf(Type));
	Put32(image, 0x2C, IdOf(Owner));
	Put32(image, 0x30, static_cast<unsigned>(RechargeTimer.StartTime));
	Put32(image, 0x34, static_cast<unsigned>(RechargeTimer.Clock));
	Put32(image, 0x38, static_cast<unsigned>(RechargeTimer.TimeLeft));
	image[0x40] = BlinkState ? 1 : 0;
	unsigned long long const blink = static_cast<unsigned long long>(BlinkTimer);
	Put32(image, 0x48, static_cast<unsigned>(blink));
	Put32(image, 0x4C, static_cast<unsigned>(blink >> 32));
	Put32(image, 0x50, static_cast<unsigned>(SpecialSoundDuration));
	Put32(image, 0x54, static_cast<unsigned>(SpecialSoundLocation.X));
	Put32(image, 0x58, static_cast<unsigned>(SpecialSoundLocation.Y));
	Put32(image, 0x5C, static_cast<unsigned>(SpecialSoundLocation.Z));
	image[0x60] = CanHold ? 1 : 0;
	Put16(image, 0x62, static_cast<unsigned short>(ChronoMapCoords.X));
	Put16(image, 0x64, static_cast<unsigned short>(ChronoMapCoords.Y));
	Put32(image, 0x68, IdOf(Animation));
	image[0x6C] = AnimationGotInvalid ? 1 : 0;
	image[0x6D] = IsPresent ? 1 : 0;
	image[0x6E] = IsOneTime ? 1 : 0;
	image[0x6F] = IsReady ? 1 : 0;
	image[0x70] = IsSuspended ? 1 : 0;
	Put32(image, 0x74, static_cast<unsigned>(ReadyFrame));
	Put32(image, 0x78, static_cast<unsigned>(CameoChargeState));
	Put32(image, 0x7C, static_cast<unsigned>(ChargeDrainState));
}

void SuperClass::Unpack_Image(unsigned char const * image)
{
	using namespace TriggerImage;
	AbstractClass::Unpack_Image(image);
	CustomChargeTime = static_cast<int>(Get32(image, 0x24));
	Type = FromId<SuperWeaponTypeClass>(Get32(image, 0x28));
	Owner = FromId<HouseClass>(Get32(image, 0x2C));
	RechargeTimer.StartTime = static_cast<int>(Get32(image, 0x30));
	RechargeTimer.Clock = static_cast<int>(Get32(image, 0x34));
	RechargeTimer.TimeLeft = static_cast<int>(Get32(image, 0x38));
	BlinkState = image[0x40] != 0;
	BlinkTimer = static_cast<long long>(static_cast<unsigned long long>(Get32(image, 0x48))
		| static_cast<unsigned long long>(Get32(image, 0x4C)) << 32);
	SpecialSoundDuration = static_cast<int>(Get32(image, 0x50));
	SpecialSoundLocation = CoordStruct{static_cast<int>(Get32(image, 0x54)), static_cast<int>(Get32(image, 0x58)),
		static_cast<int>(Get32(image, 0x5C))};
	CanHold = image[0x60] != 0;
	ChronoMapCoords = CellStruct{static_cast<short>(Get16(image, 0x62)), static_cast<short>(Get16(image, 0x64))};
	Animation = FromId<AnimClass>(Get32(image, 0x68));
	AnimationGotInvalid = image[0x6C] != 0;
	IsPresent = image[0x6D] != 0;
	IsOneTime = image[0x6E] != 0;
	IsReady = image[0x6F] != 0;
	IsSuspended = image[0x70] != 0;
	ReadyFrame = static_cast<int>(Get32(image, 0x74));
	CameoChargeState = static_cast<int>(Get32(image, 0x78));
	ChargeDrainState = static_cast<int>(Get32(image, 0x7C));
}

#include "audio/audiocontroller.h"
#include "audio/vocclass.h"

namespace {

// The empty wide string at 0x887734.
WideChar const EmptyName[1] = {0};

} // namespace

// gamemd 0x6CAEC0 SuperClass::SuperClass()
void SuperClass::ConstructNoInit()
{
	// AbstractClass's constructor (0x410170) ran when the C++ object was
	// made. The members, in the executable's words (the recharge timer's
	// clock word +0x34, SpecialSoundLocation +0x54, ReadyFrame +0x74 and
	// CameoChargeState +0x78 are not written):
	CustomChargeTime = -1;                            // +0x24
	Type = nullptr;                                   // +0x28
	Owner = nullptr;                                  // +0x2C
	RechargeTimer.StartTime = Unsorted::CurrentFrame; // +0x30; 0xA8ED84
	RechargeTimer.TimeLeft = 0;                       // +0x38
	BlinkTimer = 0;                                   // +0x48
	BlinkState = false;                               // +0x40
	SpecialSoundDuration = -1;                        // +0x50
	CanHold = true;                                   // +0x60
	ChronoMapCoords = CellStruct{0, 0};               // +0x62; the zero cell at 0xB0C000
	Animation = nullptr;                              // +0x68
	AnimationGotInvalid = false;                      // +0x6C
	IsPresent = false;                                // +0x6D
	IsOneTime = false;                                // +0x6E
	IsReady = false;                                  // +0x6F
	IsSuspended = false;                              // +0x70
	ChargeDrainState = -1;                            // +0x7C
	// The four vtable words (0x7F3FE8, 0x7F3FCC, 0x7F3FC4, 0x7F3FBC) are
	// the language's part.
	UIName = EmptyName; // +0x3C
	// DynamicVectorClass::AddItem inlined; not the notification lists.
	Array.AddItem(this); // 0xA83CB8
}

// gamemd 0x6CAF90 SuperClass::SuperClass(SuperWeaponTypeClass*, HouseClass*)
// The recharge timer's clock word (+0x34), SpecialSoundLocation (+0x54) and
// the word at +0x3C are not written. The three appends are
// DynamicVectorClass::AddItem inlined.
SuperClass::SuperClass(SuperWeaponTypeClass * type, HouseClass * owner)
	: AbstractClass() // 0x410170
{
	Type = type;            // +0x28
	CustomChargeTime = -1;  // +0x24
	Owner = owner;          // +0x2C
	RechargeTimer.StartTime = Unsorted::CurrentFrame; // +0x30
	RechargeTimer.TimeLeft = 0; // +0x38
	BlinkTimer = 0;         // +0x48
	BlinkState = false;     // +0x40
	SpecialSoundDuration = -1; // +0x50
	CanHold = true;         // +0x60
	CameoChargeState = -1;  // +0x78
	ChargeDrainState = -1;  // +0x7C
	ChronoMapCoords = CellStruct{0, 0}; // +0x62; the zero cell at 0xB0C000
	Animation = nullptr;    // +0x68
	AnimationGotInvalid = false; // +0x6C
	IsPresent = false;      // +0x6D
	IsOneTime = false;      // +0x6E
	IsReady = false;        // +0x6F
	IsSuspended = false;    // +0x70
	ReadyFrame = -100;      // +0x74
	Create_ID(); // 0x410230
	Array.AddItem(this); // 0xA83CB8
	PointerExpiredNotification::NotifyInvalidType.Array.AddItem(this);  // 0xB0F670
	PointerExpiredNotification::NotifyInvalidHouse.Array.AddItem(this); // 0xB0F6C8
}

// gamemd 0x6CBCA0 SuperClass::HasChargeProgressed(bool)
// The recharge timer's clock word (+0x34) gets an uninitialized stack word
// in the original when a draining weapon restarts it; left alone here.
bool SuperClass::HasChargeProgressed(bool isPlayer)
{
	if (SpecialSoundDuration > 0) { // +0x50
		--SpecialSoundDuration;
	}
	if (SpecialSoundDuration == 0) {
		SpecialSoundDuration = -1;
		VocClass::PlayAt(Type->SpecialSound, SpecialSoundLocation, nullptr); // type +0xC0; +0x54; 0x7509E0
	}
	if (Unsorted::CurrentSWType != 4 && Animation != nullptr) { // 0x8809A0; +0x68
		Animation->Invisible = true; // +0x19D
		Animation->StartSoundAudioController.End(); // +0x1A0; 0x405FD0
	}
	if (!IsPresent) { // +0x6D
		return false;
	}
	if (IsReady && !Type->UseChargeDrain) { // +0x6F; type +0xE5
		return false;
	}
	if (IsSuspended) { // +0x70
		return false;
	}
	if constexpr (Library::Points) {
		// LIBRARY Delta4 UseWeeds= (Phobos 0.4): weeds, not time.
		int const weeds = Library::Delta4::Weeds_Charge(this);
		if (weeds != -1) {
			return weeds == 1;
		}
	}
	if (RechargeTimer.StartTime == -1) { // +0x30
		if (CameoChargeState == -1) { // +0x78
			return false;
		}
		CameoChargeState = -1;
		return true;
	}
	// CDTimerClass::GetTimeLeft inlined (the timer is running here).
	if (RechargeTimer.GetTimeLeft() != 0) {
		if (AnimStage() == CameoChargeState) { // 0x6CBEE0
			return false;
		}
		CameoChargeState = AnimStage();
		return true;
	}
	if (Type->UseChargeDrain) {
		if (ChargeDrainState != 2) { // +0x7C
			ChargeDrainState = 1;
			IsReady = true;
			return true;
		}
		ChargeDrainState = 0;
		int const time = CustomChargeTime != -1 ? CustomChargeTime : Type->RechargeTime; // +0x24; type +0xB0
		RechargeTimer.StartTime = Unsorted::CurrentFrame;
		RechargeTimer.TimeLeft = time; // +0x38
		return true;
	}
	IsReady = true;
	if (isPlayer) {
		// The jump table at 0x6CBEA8.
		char const * line = Ready_Line(Type->Type); // type +0xB4
		if constexpr (Library::Points) {
			// LIBRARY Alpha1 NewParaDrop (1.04b): the American paradrop's;
			// Alpha2 EvaReady (1.05): a clone's own.
			if (Library::Alpha1::Para_Drop_Clone(Type) != nullptr) {
				line = "EVA_ReinforcementsReady";
			}
			// Alpha2 NewDominator (1.05): the Psychic Dominator's.
			if (Library::Alpha2::Is_Dominator_Clone(Type)) {
				line = "EVA_PsychicDominatorReady";
			}
			// Alpha2 NewNuke (1.05b): the nuclear missile's.
			if (Library::Alpha2::Is_Nuke_Clone(Type)) {
				line = "EVA_NuclearMissileReady";
			}
			// Alpha3 NewSpyPlane (1.06): the spy plane's.
			if (Library::Alpha3::Is_Spy_Plane_Clone(Type)) {
				line = "EVA_SpyPlaneReady";
			}
			// Alpha5 NewLightningStorm (1.08): the lightning storm's.
			if (Library::Alpha5::Is_Storm_Clone(Type)) {
				line = "EVA_LightningStormReady";
			}
			line = Library::Alpha2::Eva_Ready(Type, line);
			// LIBRARY Gamma4 aborting the chronoshift (Ares 0.4): ready
			// again after its first click, nothing said.
			if (Library::Gamma4::Chrono_Ready_Quiet(this)) {
				line = nullptr;
			} else {
				// LIBRARY Gamma2 Message.Ready= (Ares 0.2).
				Library::Gamma2::Ready_Message(this);
			}
		}
		if (line != nullptr) {
			VoxClass::Play(line, -1, -1); // 0x752700
		}
	}
	ReadyFrame = Unsorted::CurrentFrame; // +0x74
	return true;
}

// gamemd 0x6CB3A0 SuperClass::CreateChronoAnim(CoordStruct)
// operator new(0x1C8); a failed allocation leaves the weapon without an
// animation, as does a constructor answering null.
void SuperClass::CreateChronoAnim(CoordStruct coords)
{
	Drop_Animation();
	CoordStruct const where{coords.X, coords.Y, coords.Z + 5};
	AnimTypeClass * placement = RulesClass::Instance->ChronoPlacement; // +0x330
	if constexpr (Library::Points) {
		// LIBRARY Gamma2 SW.Animation= (Ares 0.2): the chronosphere's own.
		placement = Library::Gamma2::Chrono_Anim(this, placement);
	}
	AnimClass * const anim = new AnimClass(placement, where, 0, 1, 0x600, 0, false); // 0x421EA0
	if constexpr (Library::Points) {
		// SW.AnimationVisibility=.
		if (anim != nullptr && !Library::Gamma2::Anim_Visible(this)) {
			anim->Invisible = true;
		}
	}
	Animation = anim; // +0x68
	PointerExpiredNotification::NotifyInvalidAnim.Array.AddItem(this); // 0xB0F5B8, inlined
}

#include "aircraft/aircraftclass.h"
#include "aircrafttype/aircrafttypeclass.h"
#include "audio/vocclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "bullet/bulletclass.h"
#include "bullettype/bullettypeclass.h"
#include "cell/cellclass.h"
#include "foot/footclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "locomotion/locomotionclass.h"
#include "map/mapclass.h"
#include "parasite/parasiteclass.h"
#include "radar/radareventclass.h"
#include "runtime/math.h"
#include "super/lightningstorm.h"
#include "super/psydom.h"
#include "team/reinforcements.h"
#include "types/weapontypeclass.h"

namespace {

// The cell and its eight neighbours, the cell first and then from the east
// round counter-clockwise: the table at 0xB0C038 (to 0xB0C05C) the
// curtain, the mutator and the chronosphere's warp walk.
CellStruct const Around[9] = {{0, 0}, {1, 0}, {1, -1}, {0, -1}, {-1, -1}, {-1, 0}, {-1, 1}, {0, 1}, {1, 1}};

CellStruct Offset(CellStruct const & cell, CellStruct const & by)
{
	return CellStruct{static_cast<short>(cell.X + by.X), static_cast<short>(cell.Y + by.Y)};
}

// The centre of `cell` (MapClass::GetCellAt, 0x5657A0; the cell's slot 18).
CoordStruct CellCentre(CellStruct const & cell)
{
	CoordStruct centre;
	MapClass::Instance.GetCellAt(cell)->GetCoords(&centre);
	return centre;
}

// Whether a cell is a bridge head (+0x140, bit 0x100).
bool OnBridge(CellClass const * cell)
{
	return (cell->Flags & static_cast<unsigned>(CellFlag::BridgeHead)) != 0;
}

// CellCentre raised by the bridge height over a bridge head (the cell is
// looked up again for its flags). The height is this file's copy at
// 0xB0C07C, worked out as Unsorted::BridgeHeight is: one variable here.
CoordStruct RaisedCentre(CellStruct const & cell)
{
	CoordStruct centre = CellCentre(cell);
	if (OnBridge(MapClass::Instance.GetCellAt(cell))) {
		centre.Z += Unsorted::BridgeHeight;
	}
	return centre;
}

// The objects in `cell`: the ones on the bridge (AltObject, +0xE8) over a
// bridge head, else FirstObject (+0xE4); NextObject (+0x30) links them.
ObjectClass * ObjectsAt(CellStruct const & cell)
{
	CellClass const * const where = MapClass::Instance.GetCellAt(cell);
	return OnBridge(where) ? where->AltObject : where->FirstObject;
}

// A weapon's animation, 5 leptons above `at` (operator new(0x1C8) and
// 0x421EA0; it lists itself). A failed allocation, or no type, leaves none.
void PlaceAnim(AnimTypeClass * type, CoordStruct const & at)
{
	CoordStruct const where{at.X, at.Y, at.Z + 5};
	new AnimClass(type, where, 0, 1, 0x600, 0, false);
}

// The launch line, unless superweapon launches are muted (0xA8B538).
void Announce(char const * line)
{
	if constexpr (Library::Points) {
		// LIBRARY Gamma1 EVA.Activated= (Ares 0.1): the weapon's own.
		line = Library::Gamma1::Announce_Line(line);
	}
	if (HouseClass::MuteSWLaunches == 0) {
		VoxClass::Play(line, -1, -1); // 0x752700
	}
}

// For the player: the weapon is no longer aimed (0x8809A0) and its ready
// line, if queued, is not said.
void Unready(char const * line)
{
	Unsorted::CurrentSWType = -1;
	VoxClass::SilenceIndex(VoxClass::FindIndex(line)); // 0x753250, 0x752A40
}

// The paradrop's cell: `cell`'s, or for water the nearest dry place.
// Null when the cell is not on the map. For water, the nearest place a
// 1 x 1 object of speed type 0 can stand (NearByLocation, 0x56DC20; any
// zone); when there is one (not the zero cell, 0xB0C000) that is on the
// map and dry, its cell, else the water cell.
CellClass * DropCell(CellStruct const & cell)
{
	MapClass & map = MapClass::Instance;
	CellClass * target = map.GetCellAt(cell);
	if (target == nullptr || target == &MapClass::InvalidCell) { // 0xABDC50
		return nullptr;
	}
	if (target->Tile_Is_Water()) { // 0x485060
		CellStruct found;
		CellStruct const anywhere{0, 0};
		CellStruct const place = *map.NearByLocation(found, cell, 0, -1, MovementZone::Normal, false, 1, 1, false,
			false, false, true, anywhere, false, false);
		if (place.X != 0 || place.Y != 0) {
			CellClass * const dry = map.GetCellAt(place);
			if (dry != nullptr && dry != &MapClass::InvalidCell && !dry->Tile_Is_Water()) {
				target = dry;
			}
		}
	}
	return target;
}

// One PDPLANE (`plane`; none for -1) for each entry of `kinds` that has
// an index, carrying `numbers`' count of them (Create_Paradrop, 0x65E660,
// mission ParadropApproach). The count is read again on every pass, the
// kind's index before the plane is looked at.
void DropFrom(HouseClass * house, int plane, CellClass * target, DynamicVectorClass<InfantryTypeClass *> const & kinds,
	DynamicVectorClass<int> const & numbers)
{
	for (int i = 0; i < kinds.Count; ++i) {
		int const kind = kinds.Items[i]->ArrayIndex; // +0xDF8
		if (plane == -1 || kind == -1) {
			continue;
		}
		// The lists are not checked to be of one length: past the end of
		// the counts their items are read beyond (see FIX
		// ParadropNumbersBound in Launch).
		int number = 0;
		if constexpr (Fixes::Enabled) {
			number = i < numbers.Count ? numbers.Items[i] : 0; // FIX ParadropNumbersBound
		} else {
			number = numbers.Items[i]; // unchecked
		}
		Reinforcements::Create_Paradrop(house, plane, 1, Mission::ParadropApproach, target, nullptr, kind, number);
	}
}

void LaunchNuke(SuperClass & super, CellStruct const & cell, bool isPlayer)
{
	MapClass & map = MapClass::Instance;
	RulesClass const * const rules = RulesClass::Instance;
	HouseClass * const owner = super.Owner; // +0x2C
	if (super.IsOneTime && super.IsPresent) { // +0x6E, +0x6D
		// A one-time missile (a crate's or a trigger's) falls from 20,000
		// leptons above the cell's ground (raised over a bridge head).
		CoordStruct target{cell.X * 256 + 128, cell.Y * 256 + 128, 0};
		target.Z = map.GetZPos(target); // 0x578080
		if (OnBridge(map.GetCellAt(cell))) {
			target.Z += Unsorted::BridgeHeight;
		}
		int const index = WeaponTypeClass::FindIndex("NukePayload"); // 0x773030
		// Without a NukePayload weapon (index -1) the word before the
		// weapon list is read, and the projectile and the bullet are called
		// on unchecked (see FIX NukePayloadMissing in Launch).
		WeaponTypeClass * weapon = nullptr;
		if constexpr (Fixes::Enabled) {
			weapon = index != -1 ? WeaponTypeClass::Array.Items[index] : nullptr; // FIX NukePayloadMissing
		} else {
			weapon = (&WeaponTypeClass::Array.Items[0])[index]; // 0x88756C, unchecked
		}
		CellClass * const targetCell = map.GetTargetCell(Point2D{target.X, target.Y}); // 0x565730
		CoordStruct const from{target.X, target.Y, target.Z + 20000};
		BulletClass * bullet = nullptr;
		if (!Fixes::Enabled || (weapon != nullptr && weapon->Projectile != nullptr)) { // FIX NukePayloadMissing
			bullet = weapon->Projectile->CreateBullet(targetCell, nullptr, weapon->Damage, weapon->Warhead, weapon->Speed,
				Library::Points ? Library::Delta3::Nuke_Bright(weapon, false) : false); // +0xA0, +0xA4, +0xAC, +0xA8; 0x46B050; LIBRARY Delta3 Bright= (Phobos 0.3)
		}
		if (!Fixes::Enabled || bullet != nullptr) { // FIX NukePayloadMissing
			bullet->SetWeaponType(weapon); // 0x46B260
			HouseClass::PsiWarn(owner, targetCell, bullet, "PSIWARN"); // 0x43B5E0
			// Straight down: the direction at an angle a little short of
			// pi / 2 (0x3FF921C90FE8FBDA) times -100.0 (0x7EDA88), each
			// product on the x87 (chopped to doubles).
			double const angle = 1.5707483884323126;
			Vector3D<double> const velocity{
				FPU::Chop_Multiply(FPU::Chop_Multiply(Math::cos(angle), Math::cos(angle)), -100.0),
				FPU::Chop_Multiply(FPU::Chop_Multiply(Math::cos(angle), Math::sin(angle)), -100.0),
				FPU::Chop_Multiply(Math::sin(angle), -100.0)}; // 0x4CAD00, 0x4CACB0
			bullet->MoveTo(from, velocity); // slot 124
			Announce("EVA_NuclearMissileLaunched");
			if constexpr (Library::Points) {
				// LIBRARY Gamma1 Nuke.Sound= (Ares 0.1): the weapon's siren.
				VocClass::PlayAtPos(Library::Gamma1::Nuke_Sound(super.Type, rules->DigSound), target, 0);
			} else {
				VocClass::PlayAtPos(rules->DigSound, target, 0); // +0x174; 0x750E20
			}
		}
	} else {
		// The first building type that is a silo for this weapon (NukeSilo,
		// SuperWeapon or SuperWeapon2 its index); the house's building of
		// that type (any zone) fires the missile.
		int const count = BuildingTypeClass::Array.Count; // 0xA83C78
		for (int i = 0; i < count; ++i) {
			BuildingTypeClass const * const type = BuildingTypeClass::Array.Items[i]; // 0xA83C6C
			int const weaponIndex = super.Type->ArrayIndex; // +0x98
			if (!type->NukeSilo || (type->SuperWeapon != weaponIndex && type->SuperWeapon2 != weaponIndex)) { // +0x16BA, +0x16F0, +0x16F4
				continue;
			}
			BuildingClass * const silo = owner->FindBuildingOfType(i, -1); // 0x4FD060
			if (silo != nullptr) {
				CoordStruct target{cell.X * 256 + 128, cell.Y * 256 + 128, 0};
				target.Z = map.GetZPos(target); // no bridge here
				silo->QueueMission(Mission::Missile, false); // slot 122
				silo->NextMission();                         // slot 123
				owner->NukeTarget = cell;                    // +0x5784
				silo->FiringSWType = super.Type->Type;       // +0x5F8; type +0xB4
				if constexpr (Library::Points) {
					// LIBRARY Gamma1 Nuke.Sound= (Ares 0.1): the weapon's siren.
					VocClass::PlayAtPos(Library::Gamma1::Nuke_Sound(super.Type, rules->DigSound), target, 0);
				} else {
					VocClass::PlayAtPos(rules->DigSound, target, 0);
				}
				Announce("EVA_NuclearMissileLaunched");
			}
			break;
		}
	}
	if (isPlayer) {
		Unready("EVA_NuclearMissileReady");
	}
	owner->RecheckTechTree = true; // +0x1FC
}

void LaunchIronCurtain(SuperClass & super, CellStruct const & cell, bool isPlayer)
{
	RulesClass const * const rules = RulesClass::Instance;
	bool own = false;
	if constexpr (Library::Points) {
		// LIBRARY Gamma2 SW.Animation=, SW.AnimationHeight=,
		// SW.AnimationVisibility= (Ares 0.2): the type's animation played
		// by Gamma 1's End_Fire.
		own = Library::Gamma2::Own_Anim(super.Type);
	}
	if (own) {
	} else {
		// LIBRARY Gamma6 (Ares 0.6): rulesmd.ini's in Ares 0.1 to 0.5.
		PlaceAnim((Library::Points ? Library::Gamma6::First_Anim(Library::Gamma6::FirstCurtainAnim, rules->IronCurtainInvokeAnim) : rules->IronCurtainInvokeAnim), RaisedCentre(cell)); // +0x348
	}
	Announce("EVA_IronCurtainActivated");
	RadarEventClass::Create(13, cell); // 0x65FA70; SuperweaponActivated
	bool chosen = false;
	if constexpr (Library::Points) {
		// LIBRARY Gamma2 Type=IronCurtain (Ares 0.2): Protect.*, SW.Range=,
		// SW.AffectsHouse=, SW.AffectsTarget=.
		chosen = Library::Gamma2::Protect(&super, cell, RaisedCentre(cell));
	}
	if (chosen) {
	} else {
		// Everything in the nine cells but a foot that is immobilized
		// (+0x27C) is curtained (slot 85).
		for (CellStruct const & by : Around) {
			for (ObjectClass * object = ObjectsAt(Offset(cell, by)); object != nullptr; object = object->NextObject) {
				bool const foot = (object->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Foot)) != 0;
				if (!foot || !static_cast<TechnoClass *>(object)->IsImmobilized) {
					object->IronCurtain(rules->IronCurtainDuration, super.Owner, false); // +0xFE8
				}
			}
		}
	}
	if (isPlayer) {
		Unready("EVA_IronCurtainReady");
	}
}

// Whether `unit` is still in the weapons factory it is linked to: its
// first link is a building whose type is a WeaponsFactory, and that
// building is what stands on the unit's cell.
bool InFactory(FootClass * unit)
{
	TechnoClass * const link = unit->GetNthLink(0); // 0x65AD30
	if (link == nullptr || link->WhatAmI() != AbstractType::Building) { // slot 11
		return false;
	}
	if (!static_cast<BuildingClass *>(link)->Type->WeaponsFactory) { // +0x520; +0x16BD
		return false;
	}
	CellClass const * const under = MapClass::Instance.GetTargetCell(Point2D{unit->Location.X, unit->Location.Y}); // +0x9C
	return under->GetBuilding() == link; // 0x47C520
}

// One object of the chronosphere's nine cells. `offset` is its cell's
// place in the nine; the object goes to the same place around `cell`.
void Warp(SuperClass & super, ObjectClass * object, CellStruct const & offset, CellStruct const & cell)
{
	MapClass & map = MapClass::Instance;
	RulesClass const * const rules = RulesClass::Instance;
	if ((object->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Foot)) == 0) {
		if constexpr (Library::Points) {
			// LIBRARY Gamma2 chronoshifted buildings (Ares 0.2): noted here,
			// moved after the walk.
			Library::Gamma2::Chrono_Collect(&super, object);
		}
		return;
	}
	FootClass * const foot = static_cast<FootClass *>(object);
	if constexpr (Library::Points) {
		// LIBRARY Gamma2 Chronoshift.Allow= (Ares 0.2): left alone.
		if (!Library::Gamma2::Chrono_Allowed(foot->GetTechnoType())) {
			return;
		}
		// Type=ChronoSphere's SW.AffectsHouse=, SW.AffectsTarget=,
		// Chronosphere.AffectsUnwarpable=.
		if (Library::Gamma2::Chrono_Leaves(&super, foot)) {
			return;
		}
	}
	if (foot->IsInAir()) { // slot 21
		return;
	}
	// A naval parasite (a squid) lets go, its suppression timer set to
	// 500 frames. (The timer's clock word takes an uninitialized stack
	// word in the original; it carries no data and is not written here.)
	FootClass * const eater = foot->ParasiteEatingMe; // +0x694
	if (eater != nullptr && eater->GetTechnoType()->Naval && eater->ParasiteImUsing != nullptr) { // slot 33; +0xCCE; +0x69C
		ParasiteClass * const parasite = eater->ParasiteImUsing;
		parasite->SuppressionTimer.StartTime = Unsorted::CurrentFrame; // +0x2C
		parasite->SuppressionTimer.TimeLeft = 500;
		parasite->ExitUnit(); // 0x62A4A0
	}
	bool const inFactory = foot->WhatAmI() == AbstractType::Unit && InFactory(foot);
	// The type is asked for again at each use in the original.
	TechnoTypeClass const * const type = foot->GetTechnoType();
	bool kill = type->Organic && !type->Teleporter && !foot->IsInAir(); // +0xD97, +0xCD4
	if constexpr (Library::Points) {
		// LIBRARY Gamma2 Chronosphere.KillOrganic=, .KillTeleporters= (Ares
		// 0.2).
		kill = Library::Gamma2::Chrono_Kills(&super, type, kill);
	}
	if (kill) {
		// The living do not survive the trip: their full strength as
		// damage from the C4 warhead, defences ignored.
		int damage = type->Strength; // +0xA0
		foot->ReceiveDamage(&damage, 0, rules->C4Warhead, nullptr, true, false, super.Owner); // +0xFA8; slot 91
		return;
	}
	bool curtained = foot->IsIronCurtained(); // slot 88
	if constexpr (Library::Points) {
		// LIBRARY Gamma2 Chronosphere.AffectsIronCurtain= (Ares 0.2).
		curtained = Library::Gamma2::Chrono_Curtained(&super, curtained);
	}
	// LIBRARY Beta6 (NPSE 2.0): not one a magnetron holds.
	if (curtained || foot->IsImmobilized || foot->IsBeingWarpedOut() || foot->IsWarpingIn() // +0x27C; slots 117, 118
		|| inFactory || (Library::Points && Library::Beta4::Chrono_Lifted(foot))) {
		return;
	}
	if constexpr (Library::Points) {
		// LIBRARY Gamma12 Chronosphere.KillCargo= (Ares 3.0).
		Library::Gamma12::Kill_Cargo(&super, foot);
	}
	TechnoClass * const bunker = foot->BunkerLinkedItem; // +0x2E4
	if (bunker != nullptr && bunker->WhatAmI() == AbstractType::Building) {
		static_cast<BuildingClass *>(bunker)->ClearBunker(); // 0x459470
	}
	// The object's own locomotor's IPiggyback and a Teleport locomotor
	// (CLSCTX 7).
	IPiggyback * piggy = nullptr;
	if (foot->Locomotor != nullptr) { // +0x674
		LocomotionClass::TryPiggyback(&piggy, &foot->Locomotor); // 0x45AF20
	}
	ILocomotion * teleport = nullptr;
	long const made = LocomotionClass::CreateInstance(&teleport, &ClassIds::TeleportLocomotion, nullptr, 7); // 0x41C250
	bool const isUnit = foot->WhatAmI() == AbstractType::Unit;
	// A failed creation (other than E_NOINTERFACE) raises a COM error
	// (0x7DC720), and E_POINTER is raised for a missing teleporter or (for
	// a vehicle) a missing locomotor, ending the launch there. The game
	// registers the teleporter and every vehicle has a locomotor, so this
	// does not happen there.
	if constexpr (Fixes::Enabled) {
		// FIX ChronoWarpNoTeleporter: the executable raises a COM error for
		// a failed teleporter creation and E_POINTER for a missing
		// teleporter or vehicle locomotor (the exception ends the launch);
		// this leaves such an object where it is, with what was done to it
		// above.
		if (teleport == nullptr || (isUnit && foot->Locomotor == nullptr)) {
			if (piggy != nullptr) {
				piggy->Release();
			}
			return;
		}
	} else {
		if (static_cast<int>(made) < 0 && made != static_cast<long>(0x80004002u)) { // E_NOINTERFACE passes
			ComSupport::Issue_Error(made);
		}
		if (isUnit && foot->Locomotor == nullptr) {
			ComSupport::Issue_Error(ComSupport::PointerError); // at Mark_All_Occupation_Bits
		}
	}
	// A vehicle goes to the same place in the nine around `cell` (its
	// centre, raised over a bridge head), leaving its cells now.
	CellStruct const to = Offset(cell, offset);
	CoordStruct destination = CellCentre(to);
	if (OnBridge(map.GetTargetCell(Point2D{destination.X, destination.Y}))) {
		destination.Z += Unsorted::BridgeHeight;
	}
	if (isUnit) {
		foot->Locomotor->Mark_All_Occupation_Bits(MarkType::Up); // ILocomotion slot 39 with 0
		foot->Locomotor->Force_Track(-1, destination);           // ILocomotion slot 28
		foot->UnmarkAllOccupationBits(destination);              // slot 61
		foot->FrozenStill = true;                                // +0x6B6
	}
	if (!Fixes::Enabled && teleport == nullptr) {
		ComSupport::Issue_Error(ComSupport::PointerError); // through the smart pointer
	}
	teleport->Link_To_Object(static_cast<ObjectClass *>(foot)); // ILocomotion slot 3
	// The holder of the own locomotor's IPiggyback takes the teleporter's
	// (0x45AF20 again and the _com_ptr_t assignment): the old one is let
	// go; only reference counts move.
	IPiggyback * carrier = nullptr;
	LocomotionClass::TryPiggyback(&carrier, &teleport);
	if (piggy != nullptr) {
		piggy->Release();
	}
	piggy = carrier;
	if (piggy != nullptr) {
		piggy->Begin_Piggyback(foot->Locomotor); // IPiggyback slot 3, the own locomotor
		ILocomotion * const old = foot->Locomotor;
		if (old != teleport) {
			foot->Locomotor = teleport;
			teleport->AddRef(); // 0x6CE270
			if (old != nullptr) {
				old->Release();
			}
		}
	}
	// Anything else keeps its place relative to the chronosphere's cell:
	// `cell`'s centre plus its offset from the centre of ChronoMapCoords
	// (raised over a bridge head).
	CoordStruct const home = CellCentre(super.ChronoMapCoords); // +0x62
	CoordStruct at;
	foot->GetCoords(&at); // slot 18
	if (!isUnit) {
		CoordStruct const centre = CellCentre(cell);
		destination = CoordStruct{centre.X + (at.X - home.X), centre.Y + (at.Y - home.Y), centre.Z + (at.Z - home.Z)};
		if (OnBridge(map.GetTargetCell(Point2D{destination.X, destination.Y}))) {
			destination.Z += Unsorted::BridgeHeight;
		}
	}
	foot->IsImmobilized = true;                          // +0x27C
	foot->ChronoDestCoords = destination;                // +0x288
	foot->SendToEachLink(RadioCommand::NotifyUnlink);    // slot 160
	foot->ChronoWarpedByHouse = super.Owner;             // +0x42C
	foot->SetDestination(map.GetCellAt(to), true);       // slot 288
	teleport->Release();
	if (piggy != nullptr) {
		piggy->Release();
	}
}

void LaunchChronoWarp(SuperClass & super, CellStruct const & cell, bool isPlayer)
{
	RulesClass const * const rules = RulesClass::Instance;
	RadarEventClass::Create(13, super.ChronoMapCoords); // +0x62
	RadarEventClass::Create(13, cell);
	CoordStruct const target = RaisedCentre(cell);
	CoordStruct const source = RaisedCentre(super.ChronoMapCoords);
	// The chronosphere's animation goes (Reset's block; the second removal
	// through 0x6CE2D0, the same search).
	super.Drop_Animation();
	AnimTypeClass * blastDest = rules->ChronoBlastDest; // +0x32C
	AnimTypeClass * blastSrc = rules->ChronoBlast;      // +0x328
	if constexpr (Library::Points) {
		// LIBRARY Gamma2 Chronosphere.BlastDest=, .BlastSrc= (Ares 0.2).
		blastDest = Library::Gamma2::Chrono_Blast(&super, true, blastDest);
		blastSrc = Library::Gamma2::Chrono_Blast(&super, false, blastSrc);
	}
	PlaceAnim(blastDest, target);
	PlaceAnim(blastSrc, source);
	bool walked = false;
	if constexpr (Library::Points) {
		// LIBRARY Gamma2 SW.Range= (Ares 0.2): the chronosphere's own area
		// round ChronoMapCoords, each object to its place round the cell.
		int const reach = Library::Gamma2::Chrono_Reach(&super);
		if (reach >= 0) {
			walked = true;
			for (int dy = -reach; dy <= reach; ++dy) {
				for (int dx = -reach; dx <= reach; ++dx) {
					CellStruct const by{static_cast<short>(dx), static_cast<short>(dy)};
					if (!Library::Gamma2::Chrono_Covers(&super, by)) {
						continue;
					}
					for (ObjectClass * object = ObjectsAt(Offset(super.ChronoMapCoords, by)); object != nullptr;
						object = object->NextObject) {
						Warp(super, object, by, cell);
					}
				}
			}
		}
	}
	if (walked) {
	} else {
		// The objects of the nine cells around ChronoMapCoords; the next one is
		// read after each (one that died there may end the walk).
		for (CellStruct const & by : Around) {
			for (ObjectClass * object = ObjectsAt(Offset(super.ChronoMapCoords, by)); object != nullptr;
				object = object->NextObject) {
				Warp(super, object, by, cell);
			}
		}
	}
	if constexpr (Library::Points) {
		// LIBRARY Gamma2 chronoshifted buildings (Ares 0.2): the buildings
		// the walk noted.
		Library::Gamma2::Chrono_Shift_Buildings(&super, cell);
	}
	Announce("EVA_ChronosphereActivated");
	if (isPlayer) {
		Unready("EVA_ChronosphereReady");
	}
}

void LaunchMutator(SuperClass & super, CellStruct const & cell, bool isPlayer)
{
	RulesClass const * const rules = RulesClass::Instance;
	CoordStruct const centre = RaisedCentre(cell);
	bool own = false;
	if constexpr (Library::Points) {
		// LIBRARY Gamma2 SW.Animation=, SW.AnimationHeight=,
		// SW.AnimationVisibility= (Ares 0.2): the type's animation played
		// by Gamma 1's End_Fire.
		own = Library::Gamma2::Own_Anim(super.Type);
	}
	if (own) {
	} else {
		// LIBRARY Gamma6 (Ares 0.6): rulesmd.ini's in Ares 0.1 to 0.5.
		PlaceAnim((Library::Points ? Library::Gamma6::First_Anim(Library::Gamma6::FirstIonBlast, rules->IonBlast) : rules->IonBlast), centre); // +0x298
	}
	Announce("EVA_GeneticMutatorActivated");
	bool quiet = false;
	if constexpr (Library::Points) {
		// LIBRARY Gamma2 SW.Sound= (Ares 0.2): played by Launched in place
		// of GeneticMutatorActivateSound.
		quiet = Library::Gamma2::Sound_Given(super.Type);
	}
	if (quiet) {
	} else {
		// LIBRARY Gamma6 (Ares 0.6): rulesmd.ini's in Ares 0.1 to 0.5.
		VocClass::PlayAtPos((Library::Points ? Library::Gamma6::First_Int(Library::Gamma6::FirstMutatorSound, rules->GeneticMutatorActivateSound) : rules->GeneticMutatorActivateSound), centre, 0); // +0x250
	}
	RadarEventClass::Create(13, cell);
	bool chosen = false;
	if constexpr (Library::Points) {
		// LIBRARY Gamma2 Type=GeneticConverter (Ares 0.2): Mutate.*,
		// SW.Damage=, SW.Warhead=, SW.Range=, SW.AffectsHouse=,
		// SW.AffectsTarget=.
		chosen = Library::Gamma2::Mutate(&super, cell, centre);
	}
	if (chosen) {
	} else if (rules->MutateExplosion) { // +0x17C8
		MapClass::DamageArea(centre, 10000, nullptr, rules->MutateExplosionWarhead, false, super.Owner); // +0xF9C; 0x489280
	} else {
		// Every infantry in the nine cells takes its full strength from
		// MutateWarhead, defences ignored; the next object is read first.
		for (CellStruct const & by : Around) {
			ObjectClass * object = ObjectsAt(Offset(cell, by));
			while (object != nullptr) {
				ObjectClass * const next = object->NextObject;
				if (object->WhatAmI() == AbstractType::Infantry) { // slot 11
					int damage = object->GetTechnoType()->Strength; // slot 33; +0xA0
					object->ReceiveDamage(&damage, 0, rules->MutateWarhead, nullptr, true, false, super.Owner); // +0xF98
				}
				object = next;
			}
		}
	}
	if (isPlayer) {
		Unready("EVA_GeneticMutatorReady");
	}
}

void LaunchForceShield(SuperClass & super, CellStruct const & cell, bool isPlayer)
{
	RulesClass const * const rules = RulesClass::Instance;
	CoordStruct const centre = RaisedCentre(cell);
	bool own = false;
	if constexpr (Library::Points) {
		// LIBRARY Gamma2 SW.Animation=, SW.AnimationHeight=,
		// SW.AnimationVisibility= (Ares 0.2): the type's animation played
		// by Gamma 1's End_Fire.
		own = Library::Gamma2::Own_Anim(super.Type);
	}
	if (own) {
	} else {
		// LIBRARY Gamma6 (Ares 0.6): rulesmd.ini's in Ares 0.1 to 0.5.
		PlaceAnim((Library::Points ? Library::Gamma6::First_Anim(Library::Gamma6::FirstShieldAnim, rules->ForceShieldInvokeAnim) : rules->ForceShieldInvokeAnim), centre); // +0x34C
	}
	bool chosen = false;
	if constexpr (Library::Points) {
		// LIBRARY Gamma2 Type=ForceShield (Ares 0.2): Protect.*, SW.Range=,
		// SW.AffectsHouse=, SW.AffectsTarget=.
		chosen = Library::Gamma2::Protect(&super, cell, centre);
	}
	if (chosen) {
	} else {
		// The fading sound plays ForceShieldPlayFadeSoundTime before the end.
		super.SpecialSoundDuration = rules->ForceShieldDuration - rules->ForceShieldPlayFadeSoundTime; // +0x50; +0x17BC, +0x17C4
		super.SpecialSoundLocation = centre; // +0x54
		if (super.Type->StartSound != -1) { // +0xC4
			VocClass::PlayAt(super.Type->StartSound, centre, nullptr); // 0x7509E0
		}
		super.Owner->CreatePowerOutage(rules->ForceShieldBlackoutDuration); // +0x17C0; 0x50BC90
		// The allied buildings within ForceShieldRadius cells of the cell's
		// centre (not raised; nothing for a centre that is the zero coordinate,
		// 0xB0C020, or (128, 128, 0), 0xB0C070), the last first, are shielded.
		CoordStruct const ground = CellCentre(cell);
		int const radius = rules->ForceShieldRadius * 256; // +0x17B8
		bool const none = (ground.X == 0 && ground.Y == 0 && ground.Z == 0)
			|| (ground.X == 128 && ground.Y == 128 && ground.Z == 0);
		if (!none) {
			for (int i = BuildingClass::Array.Count - 1; i >= 0; --i) { // 0xA8EB50
				BuildingClass * const building = BuildingClass::Array.Items[i]; // 0xA8EB44
				if (!building->Owner->IsAlliedWith(super.Owner)) { // +0x21C; 0x4F9A50
					continue;
				}
				CoordStruct at;
				building->GetCoords(&at); // slot 18
				if (Math::Length(Vector3D<int>(ground.X - at.X, ground.Y - at.Y, ground.Z - at.Z)) < radius) { // 0x41C230, 0x41C380
					building->IronCurtain(rules->ForceShieldDuration, super.Owner, true); // slot 85
				}
			}
		}
	}
	if (isPlayer) {
		Unready("EVA_ForceShieldReady");
	}
}

} // namespace

// gamemd 0x6CC390 SuperClass::Launch(CellStruct const &, bool)
void SuperClass::Launch(CellStruct const & cell, bool isPlayer)
{
	// FIX ParadropNumbersBound: the executable reads a paradrop's numbers
	// past their count when the kinds list is longer (garbage C++ cannot
	// reproduce; the default reads past them); this sends such a plane
	// with no one.
	// FIX NukePayloadMissing: without a NukePayload weapon the executable
	// reads the word before the weapon list and calls on a projectile and
	// a bullet it did not check; this fires nothing then (no warning, no
	// line, no sound).
	MapClass & map = MapClass::Instance; // 0x87F7E8
	RulesClass const * const rules = RulesClass::Instance; // 0x8871E0
	int const kind = Type->Type; // type +0xB4; the jump table at 0x6CDE44
	if constexpr (Library::Points) {
		// LIBRARY Gamma6 (Ares 0.8): the launch counted for the AI's
		// defence.
		Library::Gamma6::Note_Launch();
		// LIBRARY Gamma12 trigger events 75 and 77 (Ares 3.0).
		Library::Gamma12::Super_Launched(this, cell);
		// LIBRARY Delta3 LimboDelivery.*=, LimboKill.*= (Phobos 0.3).
		Library::Delta3::Super_Launched(this);
		// LIBRARY Delta4 Detonate.*=, SW.Next= (Phobos 0.4).
		Library::Delta4::Super_Launched(this, cell);
		// LIBRARY Gamma1 (Ares 0.1): Type=Firestorm switches the wall on.
		if (Library::Gamma1::Launch_Firestorm(this)) {
			return;
		}
		// LIBRARY Gamma12 Type=Battery (Ares 3.0): switched on.
		if (Library::Gamma12::Launch_Battery(this)) {
			return;
		}
		// Type=SonarPulse, GenericWarhead, UnitDelivery.
		if (Library::Gamma1::Is_New_Type(Type)) {
			Library::Gamma1::Launch_New_Type(this, cell);
			return;
		}
	}
	if constexpr (Library::Points) {
		// LIBRARY Alpha1 NewParaDrop (1.04b): the clone's own infantry and
		// plane, as the American paradrop drops (its kind is none, -1).
		if (Library::Alpha1::ParaDropClone const * const clone = Library::Alpha1::Para_Drop_Clone(Type)) {
			if (!IsReady) {
				return;
			}
			int const plane = AircraftTypeClass::FindIndex(clone->Plane);
			CellClass * const target = DropCell(cell);
			if (target != nullptr && clone->Infantry.Count == clone->Numbers.Count) {
				DropFrom(Owner, plane, target, clone->Infantry, clone->Numbers);
			}
			// LIBRARY Alpha4 ParaDropUnits (1.07): then its vehicles.
			Library::Alpha4::Drop_Units(Owner, plane, target, Type);
			if (isPlayer) {
				Unready(Library::Alpha2::Eva_Ready(Type, "EVA_ReinforcementsReady"));
			}
			return;
		}
		// LIBRARY Alpha2 NewDominator (1.05): the Psychic Dominator's
		// launch (case 7 below) with the clone's own keys (its kind is
		// none, -1).
		if (Library::Alpha2::Is_Dominator_Clone(Type)) {
			if (!IsReady) {
				return;
			}
			RadarEventClass::Create(13, cell);
			Library::Alpha2::Start_Dominator(Type);
			Library::Alpha2::Swap_Dominator_Rules(true);
			PsyDom::Start(Owner, cell);
			Library::Alpha2::Swap_Dominator_Rules(false);
			Announce(Library::Alpha2::Eva_Activated(Type, "EVA_PsychicDominatorActivated"));
			VocClass::PlayAtPos(Library::Alpha2::Dominator_Activate_Sound(Type, rules->PsychicDominatorActivateSound),
				CellCentre(cell), 0);
			if (isPlayer) {
				Unready(Library::Alpha2::Eva_Ready(Type, "EVA_PsychicDominatorReady"));
			}
			return;
		}
		// LIBRARY Alpha5 NewLightningStorm (1.08): the lightning storm's
		// launch (case 2 below) with the clone's own keys (its kind is
		// none, -1).
		if (Library::Alpha5::Is_Storm_Clone(Type)) {
			if (!IsReady) {
				return;
			}
			Library::Alpha5::Start_Storm(Type);
			Library::Alpha5::Swap_Storm_Rules(true);
			LightningStorm::Start(rules->LightningStormDuration, rules->LightningDeferment, cell, Owner);
			Library::Alpha5::Swap_Storm_Rules(false);
			Announce("EVA_LightningStormCreated");
			if (isPlayer) {
				Unready(Library::Alpha2::Eva_Ready(Type, "EVA_LightningStormReady"));
			}
			return;
		}
		// LIBRARY Alpha2 NewNuke (1.05b): the nuclear missile's launch
		// (case 0 below) with the clone's own keys; its silo is told the
		// clone's index (gamemd tells it the kind, none for a clone).
		if (Library::Alpha2::Is_Nuke_Clone(Type)) {
			if (!IsReady) {
				return;
			}
			int const self = Type->ArrayIndex;
			int const sound = Library::Alpha2::Nuke_Activate_Sound(Type, rules->DigSound);
			if ((IsOneTime && IsPresent) || !Library::Alpha2::Nuke_Silo_Launch(Type)) {
				// A one-time clone falls as the original's, its Payload
				// with its Warhead under its PsiWarning (Gamma 2: so does
				// one with Nuke.SiloLaunch=no, its SW.Damage= dealt).
				CoordStruct target{cell.X * 256 + 128, cell.Y * 256 + 128, 0};
				target.Z = map.GetZPos(target);
				if (OnBridge(map.GetCellAt(cell))) {
					target.Z += Unsorted::BridgeHeight;
				}
				WeaponTypeClass * const weapon = Library::Alpha2::Nuke_Payload(self);
				CellClass * const targetCell = map.GetTargetCell(Point2D{target.X, target.Y});
				CoordStruct const from{target.X, target.Y, target.Z + 20000};
				BulletClass * bullet = nullptr;
				if (weapon != nullptr && weapon->Projectile != nullptr) {
					bullet = weapon->Projectile->CreateBullet(targetCell, nullptr,
						Library::Alpha2::Nuke_Damage(self, weapon->Damage), Library::Alpha2::Nuke_Warhead(self, weapon->Warhead),
						weapon->Speed, Library::Delta3::Nuke_Bright(weapon, false)); // LIBRARY Delta3 Bright= (Phobos 0.3)
				}
				if (bullet != nullptr) {
					Library::Alpha2::Tag_Nuke(bullet, self, true);
					bullet->SetWeaponType(weapon);
					HouseClass::PsiWarn(Owner, targetCell, bullet, Library::Alpha2::Nuke_Psi_Warning_Name(self, "PSIWARN"));
					double const angle = 1.5707483884323126;
					Vector3D<double> const velocity{
						FPU::Chop_Multiply(FPU::Chop_Multiply(Math::cos(angle), Math::cos(angle)), -100.0),
						FPU::Chop_Multiply(FPU::Chop_Multiply(Math::cos(angle), Math::sin(angle)), -100.0),
						FPU::Chop_Multiply(Math::sin(angle), -100.0)};
					bullet->MoveTo(from, velocity);
					Announce("EVA_NuclearMissileLaunched");
					VocClass::PlayAtPos(sound, target, 0);
				}
			} else {
				// The first silo type for the clone; the house's building
				// of that type fires it.
				for (int i = 0; i < BuildingTypeClass::Array.Count; ++i) {
					BuildingTypeClass const * const type = BuildingTypeClass::Array.Items[i];
					if (!type->NukeSilo || (type->SuperWeapon != self && type->SuperWeapon2 != self)) {
						continue;
					}
					BuildingClass * const silo = Owner->FindBuildingOfType(i, -1);
					if (silo != nullptr) {
						CoordStruct target{cell.X * 256 + 128, cell.Y * 256 + 128, 0};
						target.Z = map.GetZPos(target);
						silo->QueueMission(Mission::Missile, false);
						silo->NextMission();
						Owner->NukeTarget = cell;
						silo->FiringSWType = self;
						VocClass::PlayAtPos(sound, target, 0);
						Announce("EVA_NuclearMissileLaunched");
					}
					// Gamma 2 (Ares 0.2): the next silo type when the house
					// has none of this one.
					if (silo != nullptr || !Library::Alpha2::Nuke_Any_Silo(Type)) {
						break;
					}
				}
			}
			if (isPlayer) {
				Unready(Library::Alpha2::Eva_Ready(Type, "EVA_NuclearMissileReady"));
			}
			Owner->RecheckTechTree = true;
			return;
		}
		// LIBRARY Alpha3 NewSpyPlane (1.06): the spy plane's launch (case 8
		// below) with the clone's plane and number; an airstrike's planes
		// are tagged (they fire once in the picture's place).
		if (Library::Alpha3::Is_Spy_Plane_Clone(Type)) {
			if (!IsReady) {
				return;
			}
			int const plane = Library::Alpha3::Spy_Plane_Type(Type);
			int const original = Library::Alpha1::General.SpyplanesNum >= 0 ? Library::Alpha1::General.SpyplanesNum
				: rules->AllyParaDropInf.Count;
			int const count = Library::Alpha3::Spy_Planes_Num(Type, original);
			bool const strike = Library::Alpha3::Is_Airstrike(Type);
			CellClass * const at = map.GetCellAt(cell);
			if (at != nullptr && at != &MapClass::InvalidCell
				&& rules->AllyParaDropInf.Count == rules->AllyParaDropNum.Count && plane != -1) {
				for (int i = 0; i < count; ++i) {
					int const slot = AircraftClass::Array.Count;
					if (Owner->SendSpyPlanes(plane, 1, Mission::SpyplaneApproach, at, nullptr) == 1 && strike
						&& AircraftClass::Array.Count > slot) {
						Library::Alpha3::Tag_Airstrike(AircraftClass::Array.Items[slot]);
					}
				}
			}
			if (isPlayer) {
				Unready(Library::Alpha2::Eva_Ready(Type, "EVA_SpyPlaneReady"));
			}
			return;
		}
		// LIBRARY Alpha3 Type=Fire (1.06): the house's pulse cannon for
		// the clone (the first building type with EMPulseCannon=yes and the
		// clone as its SuperWeapon or SuperWeapon2) fires at the cell, as
		// gamemd's pulse cannon does (Mission_Missile at EMPTarget).
		if (Library::Alpha3::Is_Fire_Clone(Type)) {
			if (!IsReady) {
				return;
			}
			int const self = Type->ArrayIndex;
			for (int i = 0; i < BuildingTypeClass::Array.Count; ++i) {
				BuildingTypeClass const * const type = BuildingTypeClass::Array.Items[i];
				if (!type->EMPulseCannon || (type->SuperWeapon != self && type->SuperWeapon2 != self)) {
					continue;
				}
				if (BuildingClass * const cannon = Owner->FindBuildingOfType(i, -1)) {
					Owner->EMPTarget = cell;
					cannon->QueueMission(Mission::Missile, false);
					cannon->NextMission();
				}
				break;
			}
			if (isPlayer) {
				Unready(Library::Alpha2::Eva_Ready(Type, ""));
			}
			return;
		}
		// LIBRARY Alpha3 Type=Animation (1.06): its Animation= at the cell,
		// on the ground (a bridge's top on a bridge).
		if (Library::Alpha3::Is_Animation_Clone(Type)) {
			if (!IsReady) {
				return;
			}
			if (AnimTypeClass * const anim = Library::Alpha3::Clone_Animation(Type)) {
				CoordStruct where{cell.X * 256 + 128, cell.Y * 256 + 128, 0};
				where.Z = map.GetZPos(where);
				if (OnBridge(map.GetCellAt(cell))) {
					where.Z += Unsorted::BridgeHeight;
				}
				new AnimClass(anim, where, 0, 1, 0x600, 0, false);
			}
			if (isPlayer) {
				Unready(Library::Alpha2::Eva_Ready(Type, ""));
			}
			return;
		}
		// LIBRARY Alpha4 Type=Money (1.07): the clone's Money= credits.
		if (Library::Alpha4::Is_Money_Clone(Type)) {
			if (!IsReady) {
				return;
			}
			Owner->GiveMoney(Library::Alpha4::Money(Type));
			if (isPlayer) {
				Unready(Library::Alpha2::Eva_Ready(Type, ""));
			}
			return;
		}
		// LIBRARY Alpha4 Type=SpySat (1.07): the whole map uncovered for
		// the owner, as the spy satellite uplink does.
		if (Library::Alpha4::Is_Spy_Sat_Clone(Type)) {
			if (!IsReady) {
				return;
			}
			map.Reveal(Owner);
			if (isPlayer) {
				Unready(Library::Alpha2::Eva_Ready(Type, ""));
			}
			return;
		}
		// LIBRARY Alpha7 Type=IonCannon (CE): the ion cannon's blast at
		// the cell, as the trigger action's (IonBlastAtWP: the cell's
		// centre on the ground).
		if (Library::Alpha7::Is_Ion_Cannon(Type)) {
			if (!IsReady) {
				return;
			}
			CoordStruct where{cell.X * 256 + 128, cell.Y * 256 + 128, 0};
			where.Z = map.GetZPos(where);
			new IonBlastClass(where);
			if (isPlayer) {
				Unready(Library::Alpha2::Eva_Ready(Type, ""));
			}
			return;
		}
		// LIBRARY Alpha8 Type=EMPulse (1.10): as Type=Fire, by a pulse
		// cannon whose Primary reaches the cell (none: nothing, still
		// ready).
		if (Library::Alpha8::Is_EMPulse_Clone(Type)) {
			if (!IsReady) {
				return;
			}
			BuildingClass * const cannon = Library::Alpha8::EMPulse_Cannon(Owner, Type, cell);
			if (cannon == nullptr) {
				return;
			}
			Owner->EMPTarget = cell;
			cannon->QueueMission(Mission::Missile, false);
			cannon->NextMission();
			if (isPlayer) {
				Unready(Library::Alpha2::Eva_Ready(Type, ""));
			}
			return;
		}
		// LIBRARY Alpha8 Type=Upgrade (1.10): the objects about the cell
		// upgraded, then its Animation= as Type=Animation's.
		if (Library::Alpha8::Is_Upgrade_Clone(Type)) {
			if (!IsReady) {
				return;
			}
			Library::Alpha8::Upgrade(Type, cell);
			if (AnimTypeClass * const anim = Library::Alpha8::Upgrade_Animation(Type)) {
				CoordStruct where{cell.X * 256 + 128, cell.Y * 256 + 128, 0};
				where.Z = map.GetZPos(where);
				if (OnBridge(map.GetCellAt(cell))) {
					where.Z += Unsorted::BridgeHeight;
				}
				new AnimClass(anim, where, 0, 1, 0x600, 0, false);
			}
			if (isPlayer) {
				Unready(Library::Alpha2::Eva_Ready(Type, ""));
			}
			return;
		}
		// LIBRARY Alpha8 Type=HunterSeeker (1.10): the side's hunter put
		// out by an HSBuildings= building, hunting.
		if (Library::Alpha8::Is_Hunter_Seeker_Clone(Type)) {
			if (!IsReady) {
				return;
			}
			Library::Alpha8::Release_Hunter_Seeker(Owner);
			if (isPlayer) {
				Unready(Library::Alpha2::Eva_Ready(Type, ""));
			}
			return;
		}
		// LIBRARY Beta1 Type=DropPod (NPatch 1.00): its infantry and
		// vehicles down about the cell by drop pod.
		if (Library::Beta1::Is_Drop_Pod_Clone(Type)) {
			if (!IsReady) {
				return;
			}
			Library::Beta1::Drop_Pods(Type, Owner, cell);
			if (isPlayer) {
				Unready(Library::Alpha2::Eva_Ready(Type, ""));
			}
			return;
		}
	}
	// Every kind but the chronosphere's warp wants a ready weapon.
	if (kind < 0 || kind > 11 || (kind != 4 && !IsReady)) { // +0x6F
		return;
	}
	switch (kind) {
	case 0: // nuclear missile
		LaunchNuke(*this, cell, isPlayer);
		return;
	case 1: // iron curtain
		LaunchIronCurtain(*this, cell, isPlayer);
		return;
	case 2: // lightning storm
		if constexpr (Library::Points) {
			// LIBRARY Gamma2 Type=LightningStorm (Ares 0.2): the weapon's
			// own values, run as an Alpha 5 clone's.
			Library::Alpha5::Start_Storm(Type);
			Library::Alpha5::Swap_Storm_Rules(true);
		}
		LightningStorm::Start(rules->LightningStormDuration, rules->LightningDeferment, cell, Owner); // +0x179C, +0x1794; 0x539EB0
		if constexpr (Library::Points) {
			Library::Alpha5::Swap_Storm_Rules(false);
		}
		Announce("EVA_LightningStormCreated");
		if (isPlayer) {
			Unready("EVA_LightningStormReady");
		}
		return;
	case 3: { // chronosphere: the first click
		ChronoMapCoords = cell; // +0x62
		// 5 above the raised centre (0x437090, the sum 0x6CE240), and
		// CreateChronoAnim adds 5 more.
		int lift = 5;
		if constexpr (Library::Points) {
			// LIBRARY Gamma2 SW.AnimationHeight= (Ares 0.2).
			lift = Library::Gamma2::Chrono_Anim_Height(Type, lift);
		}
		CreateChronoAnim(RaisedCentre(cell) + Vector3D<int>(0, 0, lift)); // 0x6CB3A0
		int warp = 4;
		if constexpr (Library::Points) {
			// LIBRARY Gamma2 SW.PostDependent= (Ares 0.2): the warp named,
			// else the first ChronoWarp; this chronosphere remembered.
			warp = Library::Gamma2::Post_Dependent(this, warp);
		}
		if (isPlayer) {
			if constexpr (Library::Points) {
				// LIBRARY Gamma4 aborting the chronoshift (Ares 0.4): not
				// announced when it is ready again.
				Library::Gamma4::Note_Chrono_Aimed(this);
			}
			// The player aims the warp next: the constant 4 (no ready line
			// is silenced).
			Unsorted::CurrentSWType = warp;
			return;
		}
		if (Animation != nullptr) { // +0x68
			Animation->Invisible = true;                 // +0x19D
			Animation->StartSoundAudioController.Stop(); // +0x1A0; 0x405D40
		}
		return;
	}
	case 4: // chronosphere: the warp (no readiness asked)
		LaunchChronoWarp(*this, cell, isPlayer);
		return;
	case 5:   // paradrop
	case 6: { // American paradrop
		int const plane = AircraftTypeClass::FindIndex("PDPLANE"); // 0x41CAA0
		CellClass * const target = DropCell(cell);
		if (target != nullptr) {
			if constexpr (Library::Points) {
				// LIBRARY Gamma2 [SuperWeapon] ParaDrop.* (Ares 0.2): the
				// weapon's own planes.
				if (Library::Gamma1::Super_Para_Drop(Type, Owner, plane, target)) {
					if (isPlayer) {
						Unready("EVA_ReinforcementsReady");
					}
					return;
				}
				// LIBRARY Beta3 side ParaDropInf=, ParaDropNum= (NPatch AE):
				// any side's own lists for its paradrop (the American one
				// stays the country's); the rest of the case as below.
				DynamicVectorClass<InfantryTypeClass *> kinds;
				DynamicVectorClass<int> numbers;
				if (kind == 5 && Library::Beta3::Para_Drop(Owner->SideIndex, kinds, numbers)) {
					DropFrom(Owner, plane, target, kinds, numbers);
					if (isPlayer) {
						Unready("EVA_ReinforcementsReady");
					}
					return;
				}
				// LIBRARY Gamma1 side ParaDrop.Types=, ParaDrop.Num= (Ares
				// 0.1): any side's own lists, vehicles too.
				if (kind == 5 && Library::Gamma1::Para_Drop(Owner, plane, target)) {
					if (isPlayer) {
						Unready("EVA_ReinforcementsReady");
					}
					return;
				}
			}
			if (kind == 6) {
				if (rules->AmerParaDropInf.Count == rules->AmerParaDropNum.Count) { // +0xC14, +0xC30
					DropFrom(Owner, plane, target, rules->AmerParaDropInf, rules->AmerParaDropNum);
				}
			} else if (Owner->SideIndex == 0) { // +0x1E8: the Allies
				if (rules->AllyParaDropInf.Count == rules->AllyParaDropNum.Count) { // +0xC4C, +0xC68
					DropFrom(Owner, plane, target, rules->AllyParaDropInf, rules->AllyParaDropNum);
				}
			} else if (Owner->SideIndex == 2) { // Yuri
				if (rules->YuriParaDropInf.Count == rules->YuriParaDropNum.Count) { // +0xCBC, +0xCD8
					DropFrom(Owner, plane, target, rules->YuriParaDropInf, rules->YuriParaDropNum);
				}
			} else { // the Soviets: the lengths are not compared
				if constexpr (Library::Points) {
					// LIBRARY Alpha7 FthParaDropInf, FthParaDropNum (CE): the
					// fourth side's.
					DynamicVectorClass<InfantryTypeClass *> kinds;
					DynamicVectorClass<int> numbers;
					if (Library::Alpha7::Fourth_Para_Drop(Owner->SideIndex, kinds, numbers)) {
						DropFrom(Owner, plane, target, kinds, numbers);
					} else {
						DropFrom(Owner, plane, target, rules->SovParaDropInf, rules->SovParaDropNum);
					}
				} else {
					DropFrom(Owner, plane, target, rules->SovParaDropInf, rules->SovParaDropNum);
				}
			}
		}
		if (isPlayer) {
			Unready("EVA_ReinforcementsReady");
		}
		return;
	}
	case 7: // psychic dominator
		RadarEventClass::Create(13, cell);
		if constexpr (Library::Points) {
			// LIBRARY Alpha2 NewDominator (1.05): the original's own values.
			Library::Alpha2::Start_Dominator(nullptr);
		}
		PsyDom::Start(Owner, cell); // 0x53AE50
		Announce("EVA_PsychicDominatorActivated");
		VocClass::PlayAtPos(rules->PsychicDominatorActivateSound, CellCentre(cell), 0); // +0x24C
		if (isPlayer) {
			Unready("EVA_PsychicDominatorReady");
		}
		return;
	case 8: { // spy plane
		if constexpr (Library::Points) {
			// LIBRARY Gamma1 SpyPlane.Count=, SpyPlane.Type=,
			// SpyPlane.Mission= (Ares 0.1): the weapon's own number of
			// planes, whatever the Allied paradrop lists, their type and
			// mission.
			int const planes = Library::Gamma1::Spy_Plane_Count(Type);
			if (planes != -1) {
				int const type = Library::Gamma1::Spy_Plane_Type(Type);
				Mission const mission = Library::Gamma1::Spy_Plane_Mission(Type);
				CellClass * const at = map.GetCellAt(cell);
				if (at != nullptr && at != &MapClass::InvalidCell && type != -1) {
					for (int i = 0; i < planes; ++i) {
						Owner->SendSpyPlanes(type, 1, mission, at, nullptr);
					}
				}
				if (isPlayer) {
					Unready("EVA_SpyPlaneReady");
				}
				return;
			}
			// LIBRARY Alpha1 Spyplane, SpyplanesNum (1.04): the plane's
			// type, and how many come; the executable's checks kept.
			if (Library::Alpha_Series() >= 1) {
				int const type = AircraftTypeClass::FindIndex(Library::Alpha1::General.Spyplane);
				int const count = Library::Alpha1::General.SpyplanesNum >= 0 ? Library::Alpha1::General.SpyplanesNum
					: rules->AllyParaDropInf.Count;
				CellClass * const at = map.GetCellAt(cell);
				if (at != nullptr && at != &MapClass::InvalidCell
					&& rules->AllyParaDropInf.Count == rules->AllyParaDropNum.Count && type != -1) {
					for (int i = 0; i < count; ++i) {
						Owner->SendSpyPlanes(type, 1, Mission::SpyplaneApproach, at, nullptr);
					}
				}
				if (isPlayer) {
					Unready("EVA_SpyPlaneReady");
				}
				return;
			}
		}
		int const plane = AircraftTypeClass::FindIndex("SPYP");
		CellClass * const target = map.GetCellAt(cell);
		if (target != nullptr && target != &MapClass::InvalidCell
			&& rules->AllyParaDropInf.Count == rules->AllyParaDropNum.Count) {
			// Quirk kept: one plane for each entry of the Allied paradrop
			// list (its count read again on every pass).
			for (int i = 0; i < rules->AllyParaDropInf.Count; ++i) {
				if (plane != -1) {
					Owner->SendSpyPlanes(plane, 1, Mission::SpyplaneApproach, target, nullptr); // 0x65EAB0
				}
			}
		}
		if (isPlayer) {
			Unready("EVA_SpyPlaneReady");
		}
		return;
	}
	case 9: // genetic mutator
		LaunchMutator(*this, cell, isPlayer);
		return;
	case 10: // force shield
		LaunchForceShield(*this, cell, isPlayer);
		return;
	default: { // 11, psychic reveal
		CellClass * const where = map.GetCellAt(cell);
		CoordStruct centre;
		where->GetCoords(&centre);
		// LIBRARY Gamma6 (Ares 0.6): rulesmd.ini's in Ares 0.1 to 0.5.
		int const radius = (Library::Points ? Library::Gamma6::First_Int(Library::Gamma6::FirstRevealRadius, rules->PsychicRevealRadius) : rules->PsychicRevealRadius); // +0xFEC
		bool revealed = false;
		if constexpr (Library::Points) {
			// LIBRARY Gamma2 SW.Range= (Ares 0.2): the weapon's own area,
			// past the cap of 10.
			revealed = Library::Gamma2::Psychic_Reveal(this, centre);
		}
		if (revealed) {
		} else {
			map.RevealArea2(&centre, radius, Owner, false, false, false, false, false); // 0x5678E0
			map.RevealArea2(&centre, radius, Owner, false, false, false, false, true);
		}
		bool quiet = false;
		if constexpr (Library::Points) {
			// LIBRARY Gamma2 SW.Sound= (Ares 0.2): played by Launched in
			// place of PsychicRevealActivateSound.
			quiet = Library::Gamma2::Sound_Given(Type);
		}
		if (quiet) {
		} else {
			CoordStruct again;
			where->GetCoords(&again);
			// LIBRARY Gamma6 (Ares 0.6): rulesmd.ini's in Ares 0.1 to 0.5.
			VocClass::PlayAtPos((Library::Points ? Library::Gamma6::First_Int(Library::Gamma6::FirstRevealSound, rules->PsychicRevealActivateSound) : rules->PsychicRevealActivateSound), again, 0); // +0x254
		}
		if (isPlayer) {
			Unready("EVA_PsychicRevealReady");
		}
		return;
	}
	}
}

// gamemd 0x6CB920 SuperClass::ClickFire(bool, CellStruct const &)
// From the disassembly. Where the executable restarts the recharge timer,
// its clock word (+0x34) takes an uninitialized stack word; left alone
// here. The charge-drain paths reuse the argument slots as locals.
bool SuperClass::ClickFire(bool isPlayer, CellStruct const & cell)
{
	if (Type->UseChargeDrain) { // type +0xE5
		if (!Owner->IsControlledByHuman()) { // +0x2C; 0x50B730
			// LIBRARY Gamma12 (Ares 3.0): a battery is no firestorm.
			if (!Owner->FirestormActive || (Library::Points && Library::Gamma12::Is_Battery(Type))) { // house +0x1FA
				Launch(cell, isPlayer); // 0x6CC390
			}
			return false;
		}
		double ratio = RulesClass::Instance->ChargeToDrainRatio; // +0x760
		if constexpr (Library::Points) {
			// LIBRARY Gamma2 SW.ChargeToDrainRatio= (Ares 0.2).
			ratio = Library::Gamma2::Drain_Ratio(Type, ratio);
		}
		if (ChargeDrainState == 2) { // +0x7C: draining, switched off
			if constexpr (Library::Points) {
				// LIBRARY Gamma2 SW.Unstoppable= (Ares 0.2): the click ignored.
				if (Library::Gamma2::Unstoppable(Type)) {
					return false;
				}
				// LIBRARY Gamma12 trigger event 76 (Ares 3.0).
				Library::Gamma12::Super_Deactivated(this);
			}
			ChargeDrainState = 1;
			int const time = CustomChargeTime != -1 ? CustomChargeTime : Type->RechargeTime; // +0x24; type +0xB0
			int const left = RechargeTimer.GetTimeLeft(); // inlined
			// fild time, fild left, fdiv ratio, fsubp: time - left / ratio.
			int const charge = FPU::Ftol(FPU::Chop_Subtract(static_cast<double>(time),
				FPU::Chop_Divide(static_cast<double>(left), ratio)));
			RechargeTimer.StartTime = Unsorted::CurrentFrame; // +0x30
			RechargeTimer.TimeLeft = charge;                  // +0x38
			return false;
		}
		if (ChargeDrainState == 1) { // charging: switched on
			ChargeDrainState = 2;
			int const time = CustomChargeTime != -1 ? CustomChargeTime : Type->RechargeTime;
			int const left = RechargeTimer.GetTimeLeft(); // inlined
			int const drain = FPU::Ftol(FPU::Chop_Multiply(static_cast<double>(time - left), ratio));
			RechargeTimer.StartTime = Unsorted::CurrentFrame;
			RechargeTimer.TimeLeft = drain;
			Launch(cell, isPlayer);
			return false;
		}
		return false;
	}

	bool const charged = RechargeTimer.StartTime != -1 && IsPresent && IsReady; // +0x30, +0x6D, +0x6F
	if (!charged && !Type->PostClick) { // type +0xEE
		return false;
	}
	if (Type->Type == 2 && LightningStorm::HasDeferment()) { // type +0xB4; 0x53A0E0
		if (isPlayer) {
			bool printed = false;
			if constexpr (Library::Points) {
				// LIBRARY Gamma2 Message.Abort= (Ares 0.2).
				printed = Library::Gamma2::Abort_Message(this);
			}
			if (printed) {
			} else {
				LightningStorm::PrintMessage(); // 0x53AE00
			}
		}
		return false;
	}
	if constexpr (Library::Points) {
		// LIBRARY Alpha5 NewLightningStorm (1.08): a clone waits out a
		// booked storm, as the original.
		if (Library::Alpha5::Is_Storm_Clone(Type) && LightningStorm::HasDeferment()) {
			if (isPlayer) {
				LightningStorm::PrintMessage();
			}
			return false;
		}
		// LIBRARY Alpha2 NewDominator (1.05): a clone waits out a
		// Dominator's run, as the original.
		if (Library::Alpha2::Is_Dominator_Clone(Type) && PsyDom::Active()) {
			if (isPlayer) {
				PsyDom::PrintMessage();
			}
			return false;
		}
	}
	if (Type->Type == 7 && PsyDom::Active()) { // 0x53B400
		if (isPlayer) {
			bool printed = false;
			if constexpr (Library::Points) {
				// LIBRARY Gamma2 Message.Abort= (Ares 0.2).
				printed = Library::Gamma2::Abort_Message(this);
			}
			if (printed) {
			} else {
				PsyDom::PrintMessage(); // 0x53B410
			}
		}
		return false;
	}
	if constexpr (Library::Points) {
		// LIBRARY Gamma2 Money.Amount= (Ares 0.2): no launch without the
		// funds, the weapon still ready.
		if (Library::Gamma2::Cannot_Afford(this)) {
			return false;
		}
		// Light.*: this weapon lights its effect from the launch on.
		Library::Gamma2::Light_Launched(this);
		// LIBRARY Gamma1 Money.Amount=, SW.Animation=, EVA.Activated=
		// (Ares 0.1): around the launch.
		Library::Gamma1::Begin_Fire(this);
	}
	Launch(cell, isPlayer); // 0x6CC390
	if constexpr (Library::Points) {
		Library::Gamma1::End_Fire(this, cell);
		// LIBRARY Gamma2 SW.CreateRadarEvent= (Ares 0.2).
		Library::Gamma2::Fired(this, cell);
		// Message.Launch=, SW.Sound=.
		Library::Gamma2::Launched(this, cell);
		// LIBRARY Gamma12 SW.Shots= (Ares 3.0): the shot counted.
		Library::Gamma12::Shot(this);
	}
	if (!Type->PostClick) {
		IsReady = false;
	}
	if (IsOneTime) { // +0x6E
		IsOneTime = false;
		if (!IsPresent) {
			return false;
		}
		IsReady = false;
		IsPresent = false;
		// FindItemIndex through the vector's vtable (slot 4), then the
		// out-of-line RemoveItem (0x6CE320).
		int const index = ShowTimers.FindItemIndex(this); // 0xA83D50
		if (index != -1) {
			ShowTimers.RemoveItem(index);
		}
		return true;
	}
	if (Type->ManualControl) { // type +0xF5
		int const time = CustomChargeTime != -1 ? CustomChargeTime : Type->RechargeTime;
		CameoChargeState = -1; // +0x78
		RechargeTimer.StartTime = Unsorted::CurrentFrame;
		RechargeTimer.TimeLeft = time;
		PauseTimer(RechargeTimer); // CDTimerClass::Pause inlined
		return false;
	}
	if (Type->PreClick || Type->PostClick) { // type +0xED, +0xEE
		return false;
	}
	// StopPreclickAnim (0x6CB830) inlined, its answer not used.
	StopPreclickAnim(isPlayer);
	return false;
}
