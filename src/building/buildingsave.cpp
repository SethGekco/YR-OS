// BuildingClass's slots of the AbstractClass interface (wave 16b, lower
// range): the saved game, the sync CRC and an expiring pointer, the
// loading constructor, and what follows an animation that ended.

#include "building/buildingclass.h"

#include "anim/animclass.h"
#include "buildinglight/buildinglightclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "factory/factoryclass.h"
#include "game/globals.h"
#include "infantry/infantryclass.h"
#include "library/delta4.h"
#include "library/library.h"
#include "lighting/lightsourceclass.h"
#include "mission/missioncontrolclass.h"
#include "platform/com.h"
#include "rules/rulesclass.h"
#include "runtime/crc.h"
#include "runtime/fixes.h"
#include "swizzle/swizzlemanagerclass.h"
#include "target/targetindex.h"
#include "trigger/triggerimage.h"
#include "types/technotypeclass.h"

#include <new>

namespace {

unsigned Word(unsigned char const (&bytes)[4])
{
	return static_cast<unsigned>(bytes[0]) | static_cast<unsigned>(bytes[1]) << 8
		| static_cast<unsigned>(bytes[2]) << 16 | static_cast<unsigned>(bytes[3]) << 24;
}

void PutWord(unsigned char (&bytes)[4], unsigned value)
{
	for (int i = 0; i < 4; ++i) {
		bytes[i] = static_cast<unsigned char>(value >> (8 * i));
	}
}

// An infantry list as Save writes it: the count, then each entry's four
// bytes (the saving process's address).
long Write_List(IStream * stream, DynamicVectorClass<InfantryClass *> const & list)
{
	unsigned char bytes[4];
	int const count = list.Count;
	PutWord(bytes, static_cast<unsigned>(count));
	long result = stream->Write(bytes, 4, nullptr); // slot 4 (+0x10)
	if (static_cast<int>(result) < 0) {
		return result;
	}
	for (int i = 0; i < count; ++i) {
		PutWord(bytes, TriggerImage::IdOf(list.Items[i]));
		result = stream->Write(bytes, 4, nullptr);
		if (static_cast<int>(result) < 0) {
			return result;
		}
	}
	return 0;
}

// An infantry list as Load reads it back into the list the loading
// constructor left empty: the count into `count`, each word into `item`
// (neither is cleared first: a short read leaves the word before) and
// appended (DynamicVectorClass::AddItem inlined; a word that does not fit
// is dropped); then the first `count` entries are swizzled, also when some
// were dropped (past the list's end). (Defined after Load, the function
// its fix is listed under.)
long Read_List(IStream * stream, DynamicVectorClass<InfantryClass *> & list, unsigned char (&count)[4],
	unsigned char (&item)[4]);

// DynamicVectorClass::Remove inlined: the first entry equal to `object`
// (FindItemIndex, slot 4) goes, the entries after it moving down.
void Remove_First(DynamicVectorClass<InfantryClass *> & list, AbstractClass const * object)
{
	for (int i = 0; i < list.Count; ++i) {
		if (list.Items[i] == object) {
			list.RemoveItem(i);
			return;
		}
	}
}

// CDTimerClass::GetTimeLeft inlined: the frames left, 0 once used up;
// TimeLeft as it is for a stopped timer.
int FramesLeft(CDTimerClass const & timer)
{
	int const remain = timer.TimeLeft;
	if (timer.StartTime != -1) {
		int const passed = Unsorted::CurrentFrame - timer.StartTime; // 0xA8ED84
		if (passed < remain) {
			return remain - passed;
		} else {
			return 0;
		}
	}
	return remain;
}

// At or below the rules' ConditionYellow (fcomp and test 0x41: a NaN
// counts as at or below).
bool Yellow(BuildingClass const & building)
{
	return !(building.GetHealthPercentage() > RulesClass::Instance->ConditionYellow); // 0x5F5C60; 0x8871E0, +0x1700
}

// The slot's name for the health: Damaged at or below yellow, else Anim;
// played when it is not empty.
void Play_By_Health(BuildingClass & building, BuildingAnimSlot slot)
{
	bool const damaged = Yellow(building);
	BuildingTypeClass::BuildingAnimData const & data = building.Type->BuildingAnim[static_cast<int>(slot)]; // +0xF4C
	char const * const name = damaged ? data.Damaged : data.Anim;
	if (name[0] != '\0') {
		building.PlayAnim(name, slot, damaged, false, 0); // 0x451890
	}
}

} // namespace

// gamemd 0x43B680 BuildingClass::BuildingClass(NoInit)
void BuildingClass::ConstructNoInit()
{
	TechnoClass::ConstructNoInit(); // 0x6F4300
	// RepairProgress (StageClass) constructed again.
	// LIBRARY Delta4 (Phobos 0.4): the saved one kept.
	if constexpr (Library::Points) {
		if (!Library::Delta4::Repair_Progress_Kept()) {
			RepairProgress.Value = 0;
			RepairProgress.HasChanged = false;
			RepairProgress.Timer.StartTime = Unsorted::CurrentFrame;
			RepairProgress.Timer.TimeLeft = 0;
			RepairProgress.Rate = 0;
			RepairProgress.Step = 1;
		}
	} else {
		RepairProgress.Value = 0;                                  // +0x620
		RepairProgress.HasChanged = false;                         // +0x624
		RepairProgress.Timer.StartTime = Unsorted::CurrentFrame;   // +0x628; 0xA8ED84
		RepairProgress.Timer.TimeLeft = 0;                         // +0x630 (the clock word kept)
		RepairProgress.Rate = 0;                                   // +0x634
		RepairProgress.Step = 1;                                   // +0x638
	}
	// Both lists constructed anew (vtable 0x7E43C8): what the image held
	// is forgotten, nothing freed.
	DynamicVectorClass<InfantryClass *> * const lists[2] = {&Overpowerers, &Occupants}; // +0x66C, +0x684
	for (DynamicVectorClass<InfantryClass *> * const list : lists) {
		list->Items = nullptr;
		list->Capacity = 0;
		list->IsInitialized = true;
		list->IsAllocated = false;
		list->CapacityIncrement = 10;
		list->Count = 0;
	}
	// The object's four vtables (0x7E3EBC, 0x7E3EA0, 0x7E3E98, 0x7E3E90)
	// are the language's part.
}

// gamemd 0x453E20 BuildingClass::Load(IStream *)
long OPENYR_SYSTEM_CALL BuildingClass::Load(IStream * stream)
{
	// IndexClass::Remove_Index inlined on TargetIndex (0xB0E840; the
	// search 0x41C590) under the id the object has before the load. The
	// id's stack word is later the buffer each list entry is read into.
	int const before = Fetch_ID(); // the IRTTITypeInfo interface's slot 4
	TargetIndex.Remove_Index(before);
	long const result = TechnoClass::Load(stream); // 0x70BF50
	if (static_cast<int>(result) < 0) {
		return result;
	}
	ConstructNoInit(); // 0x43B680
	// IndexClass::Add_Index inlined (the growth 0x41C500).
	TargetIndex.Add_Index(Fetch_ID(), this);
	SwizzleManagerClass & swizzle = SwizzleManagerClass::Instance; // 0xB0C110
	auto here = [&swizzle](auto *& pointer) {
		swizzle.Swizzle(reinterpret_cast<void **>(&pointer)); // 0x6CF240
	};
	here(Type);          // +0x520
	here(Factory);       // +0x524
	here(C4AppliedBy);   // +0x540
	here(FirestormAnim); // +0x548
	here(PsiWarnAnim);   // +0x54C
	here(Spotlight);     // +0x600
	// The constructor 0x405BE0 over each sound handle, nothing stopped or
	// freed first; it does not write the last word, which is kept (as
	// ObjectClass::Load does).
	AudioController * const handles[2] = {&Audio7, &Audio8}; // +0x6A0, +0x6B4
	for (AudioController * const handle : handles) {
		unsigned const unused = handle->Unused;
		new (handle) AudioController();
		handle->Unused = unused;
	}
	here(SecretProduction); // +0x6F4
	// The count's word is the stream argument's stack slot in the
	// original (0 here before the first read); the entries' is the id's.
	unsigned char count[4] = {};
	unsigned char item[4];
	PutWord(item, static_cast<unsigned>(before));
	long read = Read_List(stream, Overpowerers, count, item); // +0x66C
	if (static_cast<int>(read) < 0) {
		return read;
	}
	read = Read_List(stream, Occupants, count, item); // +0x684
	if (static_cast<int>(read) < 0) {
		return read;
	}
	for (AnimClass *& anim : Anims) { // +0x55C, 21
		here(anim);
	}
	for (BuildingTypeClass *& upgrade : Upgrades) { // +0x5EC, 3
		here(upgrade);
	}
	for (AnimClass *& fire : DamageFireAnims) { // +0x5C8, 8
		here(fire);
	}
	if constexpr (Library::Points) {
		// LIBRARY Delta4 (Phobos 0.4): the light source found again.
		if (Library::Delta4::Light_Kept()) {
			here(LightSource); // +0x614
		} else {
			LightSource = nullptr;
		}
	} else {
		LightSource = nullptr; // +0x614
	}
	return result;
}

namespace {

long Read_List(IStream * stream, DynamicVectorClass<InfantryClass *> & list, unsigned char (&count)[4],
	unsigned char (&item)[4])
{
	long result = stream->Read(count, 4, nullptr); // slot 3 (+0x0C)
	if (static_cast<int>(result) < 0) {
		return result;
	}
	int const total = static_cast<int>(Word(count));
	for (int i = 0; i < total; ++i) {
		result = stream->Read(item, 4, nullptr);
		if (static_cast<int>(result) < 0) {
			return result;
		}
		list.AddItem(TriggerImage::FromId<InfantryClass>(Word(item)));
	}
	int swizzled = total;
	if constexpr (Fixes::Enabled) {
		// FIX LoadListSwizzlePastEnd: the executable swizzles `count`
		// entries also when some were dropped, registering words past the
		// list's end (heap the swizzle manager later writes); this swizzles
		// only those in the list.
		swizzled = total < list.Count ? total : list.Count;
	}
	for (int i = 0; i < swizzled; ++i) {
		SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&list.Items[i])); // 0xB0C110; 0x6CF240
	}
	return 0;
}

} // namespace

// gamemd 0x454190 BuildingClass::Save(IStream *, BOOL)
long OPENYR_SYSTEM_CALL BuildingClass::Save(IStream * stream, int clearDirty)
{
	long const result = TechnoClass::Save(stream, clearDirty); // 0x70C250
	if (static_cast<int>(result) < 0) {
		return result;
	}
	long written = Write_List(stream, Overpowerers); // +0x67C, +0x670
	if (static_cast<int>(written) < 0) {
		return written;
	}
	written = Write_List(stream, Occupants); // +0x694, +0x688
	if (static_cast<int>(written) < 0) {
		return written;
	}
	return result;
}

// gamemd 0x44E8F0 BuildingClass::PointerExpired(AbstractClass *, bool)
void BuildingClass::PointerExpired(AbstractClass * object, bool removed)
{
	TechnoClass::PointerExpired(object, removed); // 0x7077C0
	if (C4AppliedBy == object) { // +0x540
		C4AppliedBy = nullptr;
	}
	if (FirestormAnim == object) { // +0x548
		FirestormAnim = nullptr;
	}
	if (Factory == object) { // +0x524
		Factory = nullptr;
	}
	if (Spotlight == object) { // +0x600
		Spotlight = nullptr;
	}
	if (LightSource == object) { // +0x614
		LightSource = nullptr;
	}
	// The next two read the type's names and its Grinding flag as it is.
	bool typed = true;
	if constexpr (Fixes::Enabled) {
		// FIX PointerExpiredNoType: the executable reads the type's names
		// and Grinding flag (+0x16AD, asked of every pointer announced)
		// through a null type (a read near address 0, a fault); this skips
		// the two for a building without one.
		typed = Type != nullptr;
	}
	if (Anims[static_cast<int>(BuildingAnimSlot::Production)] == object && typed) { // +0x57C
		Play_By_Health(*this, BuildingAnimSlot::Idle); // +0x1414, +0x1424
	}
	if (typed && Type->Grinding // +0x16AD
		&& Anims[static_cast<int>(BuildingAnimSlot::Special)] == object) { // +0x584
		Play_By_Health(*this, BuildingAnimSlot::Active); // +0x1018, +0x1028
	}
	if (object != nullptr && object->WhatAmI() == AbstractType::Anim) { // the IRTTITypeInfo interface's slot 3
		for (AnimClass *& fire : DamageFireAnims) { // +0x5C8, 8
			if (fire == object) {
				fire = nullptr;
				return;
			}
		}
		AnimClass * const anim = static_cast<AnimClass *>(object);
		if (anim->IsBuildingAnim) { // +0x118
			AnimationExpired(anim); // 0x451B40
			return;
		}
	}
	if (Type == object) { // +0x520
		Type = nullptr;
	}
	for (BuildingTypeClass *& upgrade : Upgrades) { // +0x5EC, 3
		if (upgrade == object) {
			upgrade = nullptr;
		}
	}
	Remove_First(Overpowerers, object); // +0x66C
	if (Unsorted::ScenarioInit != 0) {  // 0xA8E7AC
		Remove_First(Occupants, object); // +0x684
	}
}

// gamemd 0x454260 BuildingClass::ComputeCRC(CRCEngine &) const
void BuildingClass::ComputeCRC(CRCEngine & crc) const
{
	TechnoClass::ComputeCRC(crc); // 0x70C270
	crc(FramesLeft(C4Timer));             // +0x528; 0x4A1D50
	crc(FramesLeft(CashProductionTimer)); // +0x6D0
	crc(BState);                          // +0x534
	crc(QueueBState);                     // +0x538
	crc(OwnerCountryIndex);               // +0x53C
	if (C4AppliedBy != nullptr) {         // +0x540
		crc(C4AppliedBy->Fetch_ID());     // the IRTTITypeInfo interface's slot 4
	}
	crc(static_cast<int>(unknown_544));   // +0x544
	if (FirestormAnim != nullptr) {       // +0x548
		crc(FirestormAnim->Fetch_ID());
	}
	crc(FramesLeft(FactoryRetryTimer));   // +0x550
	crc(WallTowerTurret);                 // +0x5FC
	crc(static_cast<int>(LaserFenceFrame));    // +0x618
	crc(static_cast<int>(FirestormWallFrame)); // +0x61C
	crc(HasPower);              // +0x660; 0x4A1CA0
	crc(StuffEnabled);          // +0x6EA
	crc(BeingProduced);         // +0x6CA
	crc(ShouldRebuild);         // +0x6CB
	crc(AI_Sellable);           // +0x6DC
	crc(IsReadyToCommence);     // +0x6DD
	crc(IsBeingRepaired);       // +0x6E8
	crc(NeedsRepairs);          // +0x6DE
	crc(C4Applied);             // +0x6DF
	crc(NoCrew);                // +0x6E0
	crc(unknown_bool_6E1);      // +0x6E1
	crc(unknown_bool_6E2);      // +0x6E2
	crc(HasBeenCaptured);       // +0x6E3
	crc(ActuallyPlacedOnMap);   // +0x6E4
	crc(HasEngineer);           // +0x6CC
	crc(unknown_bool_6E5);      // +0x6E5
	crc(IsDamaged);             // +0x6E6
	crc(static_cast<int>(static_cast<unsigned short>(LightDrawn))); // +0x700, zero-extended
	crc(static_cast<char>(UpgradeLevel)); // +0x702; 0x4A1C10
}

// gamemd 0x451B40 BuildingClass::AnimationExpired(AnimClass *) (?)
void BuildingClass::AnimationExpired(AnimClass * anim)
{
	if (!IsAlive) { // +0x90
		return;
	}
	int slot = 0;
	while (Anims[slot] != anim) { // +0x55C
		++slot;
		if (slot >= static_cast<int>(BuildingAnimSlot::Count)) {
			return;
		}
	}
	Anims[slot] = nullptr;
	if constexpr (Fixes::Enabled) {
		// FIX AnimationExpiredNoType: the executable reads the type's flags
		// and names through a null type for the cases below (a read near
		// address 0, a fault); this plays nothing for a building without
		// one.
		if (Type == nullptr) {
			return;
		}
	}
	switch (static_cast<BuildingAnimSlot>(slot)) {
	case BuildingAnimSlot::Special:
		if (Type->UnitRepair) { // +0x16A9
			if (HasAnyLink() && GetCurrentMission() == Mission::Repair) { // 0x65AE30; slot 97
				Play_By_Health(*this, BuildingAnimSlot::SpecialTwo); // +0x1238, +0x1248
				return;
			}
			Play_By_Health(*this, BuildingAnimSlot::Idle); // +0x1414, +0x1424
			return;
		}
		if (!Type->IsAnimDelayedFire || !anim->TimeToDie) { // +0x16A7; +0x179
			return;
		}
		{
			bool const damaged = Yellow(*this);
			bool const occupied = GetOccupantCount() > 0; // slot 258
			BuildingTypeClass::BuildingAnimData const & data =
				Type->BuildingAnim[static_cast<int>(BuildingAnimSlot::Active)]; // +0x1018
			char const * const name = damaged ? data.Damaged : occupied ? data.Garrisoned : data.Anim;
			if (name[0] != '\0') {
				PlayAnim(name, BuildingAnimSlot::Active, damaged, occupied, 0); // 0x451890
			}
		}
		return;
	case BuildingAnimSlot::SpecialThree:
		if (Type->UnitRepair && anim->TimeToDie) {
			Play_By_Health(*this, BuildingAnimSlot::Idle);
		}
		return;
	case BuildingAnimSlot::SuperTwo:
		if (anim->TimeToDie) {
			Play_By_Health(*this, BuildingAnimSlot::SuperThree); // +0x138C, +0x139C
		}
		return;
	case BuildingAnimSlot::SuperFour:
		if (anim->TimeToDie) {
			Play_By_Health(*this, BuildingAnimSlot::Super); // +0x1304, +0x1314
		}
		return;
	default:
		return;
	}
}

void BuildingClass::Pack_Image(unsigned char * image) const
{
	using namespace TriggerImage;
	TechnoClass::Pack_Image(image);
	if (Size() < 0x720) {
		return;
	}
	auto const putTimer = [image](int offset, CDTimerClass const & timer) {
		Put32(image, offset, static_cast<unsigned>(timer.StartTime));
		Put32(image, offset + 4, static_cast<unsigned>(timer.Clock));
		Put32(image, offset + 8, static_cast<unsigned>(timer.TimeLeft));
	};
	Put32(image, 0x520, IdOf(Type));
	Put32(image, 0x524, IdOf(Factory));
	putTimer(0x528, C4Timer);
	Put32(image, 0x534, static_cast<unsigned>(BState));
	Put32(image, 0x538, static_cast<unsigned>(QueueBState));
	Put32(image, 0x53C, static_cast<unsigned>(OwnerCountryIndex));
	Put32(image, 0x540, IdOf(C4AppliedBy));
	Put32(image, 0x544, unknown_544);
	Put32(image, 0x548, IdOf(FirestormAnim));
	Put32(image, 0x54C, IdOf(PsiWarnAnim));
	putTimer(0x550, FactoryRetryTimer);
	for (int i = 0; i < 21; ++i) {
		Put32(image, 0x55C + 4 * i, IdOf(Anims[i]));
		image[0x5B0 + i] = AnimStates[i] ? 1 : 0;
	}
	for (int i = 0; i < 8; ++i) {
		Put32(image, 0x5C8 + 4 * i, IdOf(DamageFireAnims[i]));
	}
	image[0x5E8] = RequiresDamageFires ? 1 : 0;
	for (int i = 0; i < 3; ++i) {
		Put32(image, 0x5EC + 4 * i, IdOf(Upgrades[i]));
	}
	Put32(image, 0x5F8, static_cast<unsigned>(FiringSWType));
	Put32(image, 0x5FC, static_cast<unsigned>(WallTowerTurret));
	Put32(image, 0x600, IdOf(Spotlight));
	putTimer(0x604, GateTimer);
	Put32(image, 0x610, static_cast<unsigned>(GateTimerRate));
	Put32(image, 0x614, IdOf(LightSource));
	Put32(image, 0x618, LaserFenceFrame);
	Put32(image, 0x61C, FirestormWallFrame);
	Put32(image, 0x620, static_cast<unsigned>(RepairProgress.Value));
	image[0x624] = RepairProgress.HasChanged ? 1 : 0;
	putTimer(0x628, RepairProgress.Timer);
	Put32(image, 0x634, static_cast<unsigned>(RepairProgress.Rate));
	Put32(image, 0x638, static_cast<unsigned>(RepairProgress.Step));
	Put32(image, 0x63C, static_cast<unsigned>(RenderDimensionsDrawn.X));
	Put32(image, 0x640, static_cast<unsigned>(RenderDimensionsDrawn.Y));
	Put32(image, 0x644, static_cast<unsigned>(RenderDimensionsDrawn.Width));
	Put32(image, 0x648, static_cast<unsigned>(RenderDimensionsDrawn.Height));
	Put32(image, 0x64C, static_cast<unsigned>(RenderCoordsDrawn.X));
	Put32(image, 0x650, static_cast<unsigned>(RenderCoordsDrawn.Y));
	Put32(image, 0x654, static_cast<unsigned>(RenderCoordsDrawn.Z));
	Put32(image, 0x658, static_cast<unsigned>(TacticalPosDrawn.X));
	Put32(image, 0x65C, static_cast<unsigned>(TacticalPosDrawn.Y));
	image[0x660] = HasPower ? 1 : 0;
	image[0x661] = IsOverpowered ? 1 : 0;
	image[0x662] = RegisteredAsPoweredUnitSource ? 1 : 0;
	Put32(image, 0x664, static_cast<unsigned>(SupportingPrisms));
	image[0x668] = HasExtraPowerBonus ? 1 : 0;
	image[0x669] = HasExtraPowerDrain ? 1 : 0;
	Put32(image, 0x69C, static_cast<unsigned>(FiringOccupantIndex));
	bool const flags6C8[5] = {WasOnline, ShowRealName, BeingProduced, ShouldRebuild, HasEngineer}; // +0x6C8 .. +0x6CC
	for (int i = 0; i < 5; ++i) {
		image[0x6C8 + i] = flags6C8[i] ? 1 : 0;
	}
	putTimer(0x6D0, CashProductionTimer);
	bool const flags6DC[15] = {AI_Sellable, IsReadyToCommence, NeedsRepairs, C4Applied, NoCrew, unknown_bool_6E1,
		unknown_bool_6E2, HasBeenCaptured, ActuallyPlacedOnMap, unknown_bool_6E5, IsDamaged, IsFogged, IsBeingRepaired,
		HasBuildUp, StuffEnabled}; // +0x6DC .. +0x6EA
	for (int i = 0; i < 15; ++i) {
		image[0x6DC + i] = flags6DC[i] ? 1 : 0;
	}
	image[0x6EB] = static_cast<unsigned char>(HasCloakingData);
	image[0x6EC] = CloakRadius;
	image[0x6ED] = static_cast<unsigned char>(Translucency);
	Put32(image, 0x6F0, static_cast<unsigned>(StorageFilledSlots));
	Put32(image, 0x6F4, IdOf(SecretProduction));
	image[0x6F8] = ColorAdd.R;
	image[0x6F9] = ColorAdd.G;
	image[0x6FA] = ColorAdd.B;
	Put32(image, 0x6FC, static_cast<unsigned>(unknown_int_6FC));
	Put16(image, 0x700, static_cast<unsigned short>(LightDrawn));
	image[0x702] = UpgradeLevel;
	image[0x703] = static_cast<unsigned char>(GateStage);
	Put32(image, 0x704, static_cast<unsigned>(PrismStage));
	Put32(image, 0x708, static_cast<unsigned>(PrismTargetCoords.X));
	Put32(image, 0x70C, static_cast<unsigned>(PrismTargetCoords.Y));
	Put32(image, 0x710, static_cast<unsigned>(PrismTargetCoords.Z));
	Put32(image, 0x714, static_cast<unsigned>(DelayBeforeFiring));
	Put32(image, 0x718, static_cast<unsigned>(TankBunkerState));
}

void BuildingClass::Unpack_Image(unsigned char const * image)
{
	using namespace TriggerImage;
	TechnoClass::Unpack_Image(image);
	if (Size() < 0x720) {
		return;
	}
	auto const getTimer = [image](int offset, CDTimerClass & timer) {
		timer.StartTime = static_cast<int>(Get32(image, offset));
		timer.Clock = static_cast<int>(Get32(image, offset + 4));
		timer.TimeLeft = static_cast<int>(Get32(image, offset + 8));
	};
	auto const getInt = [image](int offset) { return static_cast<int>(Get32(image, offset)); };
	Type = FromId<BuildingTypeClass>(Get32(image, 0x520));
	Factory = FromId<FactoryClass>(Get32(image, 0x524));
	getTimer(0x528, C4Timer);
	BState = getInt(0x534);
	QueueBState = getInt(0x538);
	OwnerCountryIndex = getInt(0x53C);
	C4AppliedBy = FromId<InfantryClass>(Get32(image, 0x540));
	unknown_544 = Get32(image, 0x544);
	FirestormAnim = FromId<AnimClass>(Get32(image, 0x548));
	PsiWarnAnim = FromId<AnimClass>(Get32(image, 0x54C));
	getTimer(0x550, FactoryRetryTimer);
	for (int i = 0; i < 21; ++i) {
		Anims[i] = FromId<AnimClass>(Get32(image, 0x55C + 4 * i));
		AnimStates[i] = image[0x5B0 + i] != 0;
	}
	for (int i = 0; i < 8; ++i) {
		DamageFireAnims[i] = FromId<AnimClass>(Get32(image, 0x5C8 + 4 * i));
	}
	RequiresDamageFires = image[0x5E8] != 0;
	for (int i = 0; i < 3; ++i) {
		Upgrades[i] = FromId<BuildingTypeClass>(Get32(image, 0x5EC + 4 * i));
	}
	FiringSWType = getInt(0x5F8);
	WallTowerTurret = getInt(0x5FC);
	Spotlight = FromId<BuildingLightClass>(Get32(image, 0x600));
	getTimer(0x604, GateTimer);
	GateTimerRate = getInt(0x610);
	LightSource = FromId<LightSourceClass>(Get32(image, 0x614));
	LaserFenceFrame = Get32(image, 0x618);
	FirestormWallFrame = Get32(image, 0x61C);
	RepairProgress.Value = getInt(0x620);
	RepairProgress.HasChanged = image[0x624] != 0;
	getTimer(0x628, RepairProgress.Timer);
	RepairProgress.Rate = getInt(0x634);
	RepairProgress.Step = getInt(0x638);
	RenderDimensionsDrawn.X = getInt(0x63C);
	RenderDimensionsDrawn.Y = getInt(0x640);
	RenderDimensionsDrawn.Width = getInt(0x644);
	RenderDimensionsDrawn.Height = getInt(0x648);
	RenderCoordsDrawn = CoordStruct{getInt(0x64C), getInt(0x650), getInt(0x654)};
	TacticalPosDrawn = Point2D{getInt(0x658), getInt(0x65C)};
	HasPower = image[0x660] != 0;
	IsOverpowered = image[0x661] != 0;
	RegisteredAsPoweredUnitSource = image[0x662] != 0;
	SupportingPrisms = getInt(0x664);
	HasExtraPowerBonus = image[0x668] != 0;
	HasExtraPowerDrain = image[0x669] != 0;
	FiringOccupantIndex = getInt(0x69C);
	bool * const flags6C8[5] = {&WasOnline, &ShowRealName, &BeingProduced, &ShouldRebuild, &HasEngineer};
	for (int i = 0; i < 5; ++i) {
		*flags6C8[i] = image[0x6C8 + i] != 0;
	}
	getTimer(0x6D0, CashProductionTimer);
	bool * const flags6DC[15] = {&AI_Sellable, &IsReadyToCommence, &NeedsRepairs, &C4Applied, &NoCrew,
		&unknown_bool_6E1, &unknown_bool_6E2, &HasBeenCaptured, &ActuallyPlacedOnMap, &unknown_bool_6E5, &IsDamaged,
		&IsFogged, &IsBeingRepaired, &HasBuildUp, &StuffEnabled};
	for (int i = 0; i < 15; ++i) {
		*flags6DC[i] = image[0x6DC + i] != 0;
	}
	HasCloakingData = static_cast<char>(image[0x6EB]);
	CloakRadius = image[0x6EC];
	Translucency = static_cast<char>(image[0x6ED]);
	StorageFilledSlots = getInt(0x6F0);
	SecretProduction = FromId<TechnoTypeClass>(Get32(image, 0x6F4));
	ColorAdd.R = image[0x6F8];
	ColorAdd.G = image[0x6F9];
	ColorAdd.B = image[0x6FA];
	unknown_int_6FC = getInt(0x6FC);
	LightDrawn = static_cast<short>(Get16(image, 0x700));
	UpgradeLevel = image[0x702];
	GateStage = static_cast<signed char>(image[0x703]);
	PrismStage = getInt(0x704);
	PrismTargetCoords = CoordStruct{getInt(0x708), getInt(0x70C), getInt(0x710)};
	DelayBeforeFiring = getInt(0x714);
	TankBunkerState = getInt(0x718);
}
