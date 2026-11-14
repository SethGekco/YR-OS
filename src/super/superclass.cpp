#include "super/superclass.h"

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

DynamicVectorClass<SuperClass *> SuperClass::ShowTimers;
DynamicVectorClass<SuperClass *> & SuperClass::Array = InitialValues::SuperClass_Array;

// gamemd 0x6CB4D0 SuperClass::SetOnHold(bool)
bool SuperClass::SetOnHold(bool hold)
{
	if (!IsPresent || IsOneTime || hold == IsSuspended || !CanHold) {
		return false;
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
long SuperClass::GetClassID(ClassID * id) const
{
	if (id == nullptr) {
		return static_cast<long>(0x80004003u);  // E_POINTER
	}
	// The four dwords 0xD7F754C6, 0x11D2391C, 0x1000649B, 0xE82F974B.
	*id = ClassID{0xD7F754C6, 0x391C, 0x11D2, {0x9B, 0x64, 0x00, 0x10, 0x4B, 0x97, 0x2F, 0xE8}};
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
	int const total = CustomChargeTime != -1 ? CustomChargeTime : Type->RechargeTime;
	// The timer's frames left, inlined.
	int left = RechargeTimer.TimeLeft;
	if (RechargeTimer.StartTime != -1) {
		int const elapsed = Unsorted::CurrentFrame - RechargeTimer.StartTime;
		left = elapsed < left ? left - elapsed : 0;
	}
	double share;
	if (Type->UseChargeDrain && ChargeDrainState == 2) {
		double const ratio = RulesClass::Instance->ChargeToDrainRatio;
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
#include "object/pointerexpirednotification.h"
#include "runtime/crc.h"

namespace
{

// The block Reset and StopPreclickAnim share: the animation is told to
// stop after its current loop and forgotten, and the weapon leaves the
// animation notification list (0xB0F5B8) - once for the animation and once
// more when an earlier animation had already died.
void DropAnimation(SuperClass * super)
{
	DynamicVectorClass<AbstractClass *> & watchers = PointerExpiredNotification::NotifyInvalidAnim.Array;
	if (super->Animation != nullptr) {
		super->Animation->RemainingIterations = 0;
		super->Animation = nullptr;
		int const index = watchers.FindItemIndex(super); // slot 4
		if (index != -1) {
			watchers.RemoveItem(index);
		}
	}
	if (super->AnimationGotInvalid) {
		int const index = watchers.FindItemIndex(super);
		if (index != -1) {
			watchers.RemoveItem(index);
		}
		super->AnimationGotInvalid = false;
	}
}

} // namespace

// gamemd 0x6CE0B0 SuperClass::Reset()
void SuperClass::Reset()
{
	DropAnimation(this);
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
	DropAnimation(this);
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
	}
	if (!Type->ManualControl) {
		// StopPreclickAnim (0x6CB830), inlined.
		DropAnimation(this);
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
		char const * const line = Ready_Line(Type->Type); // type +0xB4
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
long SuperClass::Save(IStream * stream, int clearDirty)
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
long SuperClass::Load(IStream * stream)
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
		char const * const line = Ready_Line(Type->Type); // type +0xB4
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
	DropAnimation(this);
	CoordStruct const where{coords.X, coords.Y, coords.Z + 5};
	AnimClass * const anim = new AnimClass(RulesClass::Instance->ChronoPlacement, where, 0, 1, 0x600, 0, false); // +0x330; 0x421EA0
	Animation = anim; // +0x68
	PointerExpiredNotification::NotifyInvalidAnim.Array.AddItem(this); // 0xB0F5B8, inlined
}

#include "runtime/pending.h"
#include "super/lightningstorm.h"
#include "super/psydom.h"

// pending 0x6CC390 SuperClass::Launch(CellStruct const &, bool)
void SuperClass::Launch(CellStruct const & cell, bool isPlayer)
{
	Pending::Call<void>(0x6CC390, this, &cell, isPlayer);
}

// gamemd 0x6CB920 SuperClass::ClickFire(bool, CellStruct const &)
// From the disassembly. Where the executable restarts the recharge timer,
// its clock word (+0x34) takes an uninitialized stack word; left alone
// here. The charge-drain paths reuse the argument slots as locals.
bool SuperClass::ClickFire(bool isPlayer, CellStruct const & cell)
{
	if (Type->UseChargeDrain) { // type +0xE5
		if (!Owner->IsControlledByHuman()) { // +0x2C; 0x50B730
			if (!Owner->FirestormActive) { // house +0x1FA
				Launch(cell, isPlayer); // 0x6CC390
			}
			return false;
		}
		double const ratio = RulesClass::Instance->ChargeToDrainRatio; // +0x760
		if (ChargeDrainState == 2) { // +0x7C: draining, switched off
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
			LightningStorm::PrintMessage(); // 0x53AE00
		}
		return false;
	}
	if (Type->Type == 7 && PsyDom::Active()) { // 0x53B400
		if (isPlayer) {
			PsyDom::PrintMessage(); // 0x53B410
		}
		return false;
	}
	Launch(cell, isPlayer); // 0x6CC390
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
