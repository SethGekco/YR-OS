#include "temporal/temporalclass.h"

#include "game/globals.h"
#include "library/delta2.h"
#include "library/delta3.h"
#include "library/delta4.h"
#include "library/delta6.h"
#include "library/gamma1.h"
#include "library/gamma10.h"
#include "library/gamma12.h"
#include "library/gamma2.h"
#include "library/gamma9.h"
#include "library/library.h"
#include "runtime/fixes.h"
#include "saveload/classids.h"
#include "swizzle/swizzlemanagerclass.h"
#include "techno/technoclass.h"
#include "trigger/triggerimage.h"
#include "types/technotypeclass.h"
#include "types/weapontypeclass.h"

// gamemd 0x71A3D0 TemporalClass::Array initializer (?)
// gamemd 0x71A410 TemporalClass::Array exit routine (?)
DynamicVectorClass<TemporalClass *> TemporalClass::Array;

// gamemd 0x71A4E0 TemporalClass::TemporalClass(TechnoClass*)
TemporalClass::TemporalClass(TechnoClass * owner)
	: AbstractClass()
	, Owner(owner)
{
	// The original stores the four vtable pointers, starts the life timer
	// twice (StartTime = the current frame, TimeLeft = 0; its clock word
	// receives an uninitialized stack word, left alone here) and appends
	// the object to Array with DynamicVectorClass::AddItem inlined; the
	// other fields are zeroed, which the member initializers do.
	LifeTimer.StartTime = Unsorted::CurrentFrame;
	LifeTimer.TimeLeft = 0;
	Array.AddItem(this);
}

// gamemd 0x71A5A0 TemporalClass::TemporalClass(NoInitClass const &) (?)
TemporalClass::TemporalClass(NoInit tag)
	: AbstractClass(tag) // 0x4101C0
{
}

// gamemd 0x71A450 TemporalClass::TemporalClass()
void TemporalClass::ConstructNoInit()
{
	// AbstractClass's constructor (0x410170) ran when the C++ object was
	// made. The life timer, in the executable's order (its clock word is
	// not written):
	LifeTimer.TimeLeft = 0;                       // +0x34
	LifeTimer.StartTime = Unsorted::CurrentFrame; // +0x2C; 0xA8ED84
	// The four vtable words (0x7F5180, 0x7F5164, 0x7F515C, 0x7F5154) are
	// the language's part. The other fields are not written (a loaded
	// weapon's come from the image); they are zero here.
	Array.AddItem(this); // 0xB0EC60, inlined
}

// gamemd 0x71ACB0 TemporalClass::ClearTarget() (?)
void TemporalClass::ClearTarget()
{
	if (Target != nullptr) { // +0x28
		Target->TemporalTargetingMe = nullptr; // +0x278
		Target->BeingWarpedOut = false; // +0x270
		Target = nullptr;
	}
}

// gamemd 0x71ADB0 TemporalClass::Reset() (?)
void TemporalClass::Reset()
{
	Target = nullptr; // +0x28
	PrevTemporal = nullptr; // +0x44
	NextTemporal = nullptr; // +0x40
	SourceSW = nullptr; // +0x3C
	unknown_pointer_38 = nullptr; // +0x38
	if (Owner != nullptr) { // +0x24
		Owner->EnterIdleMode(false, true); // slot 289
	}
}

// gamemd 0x71ADE0 TemporalClass::Detach()
void TemporalClass::Detach()
{
	// The target is written through without a check in the original; a
	// weapon that has none skips the two stores here.
	if (Target != nullptr) {
		Target->BeingWarpedOut = false;
		Target->TemporalTargetingMe = nullptr;
	}
	TemporalClass * const previous = PrevTemporal;
	Target = nullptr;
	if (previous != nullptr) {
		if (previous->NextTemporal == this) {
			previous->NextTemporal = nullptr;
		}
		previous->Detach();
	}
	TemporalClass * const next = NextTemporal;
	if (next != nullptr) {
		if (next->PrevTemporal == this) {
			next->PrevTemporal = nullptr;
		}
		next->Detach();
	}
	PrevTemporal = nullptr;
	NextTemporal = nullptr;
	SourceSW = nullptr;
	unknown_pointer_38 = nullptr;
	if (Owner != nullptr) {
		Owner->EnterIdleMode(false, true); // slot 289
	}
}

// gamemd 0x71AB10 TemporalClass::GetWarpPerStep(int)
int TemporalClass::GetWarpPerStep(int helperCount)
{
	int helpers = 0;
	if (PrevTemporal != nullptr && helperCount < 0x33) {
		helpers = PrevTemporal->GetWarpPerStep(helperCount + 1);
	}
	// The owner's weapon against no target (slot 185), then that slot's
	// WeaponStruct (slot 254) and its type's Damage, all unchecked.
	WeaponStruct const * weapon = Owner->GetWeapon(Owner->SelectWeapon(nullptr));
	WarpPerStep = weapon->WeaponType->Damage;
	if constexpr (Library::Points) {
		// LIBRARY Delta6 Temporal.ApplyVersus=, .ApplyMultiplier= (Phobos 0.5).
		WarpPerStep = Library::Delta6::Temporal_Step(Owner, Target, weapon->WeaponType, WarpPerStep);
	}
	return WarpPerStep + helpers;
}

#include "building/buildingclass.h"
#include "house/houseclass.h"

// gamemd 0x71ABC0 TemporalClass::LetGo()
void TemporalClass::LetGo()
{
	TemporalClass * const next = NextTemporal;
	TemporalClass * const previous = PrevTemporal;
	if (next == nullptr) {
		TechnoClass * const target = Target;
		if (previous != nullptr) {
			if (target != nullptr) {
				target->TemporalTargetingMe = previous;
			}
			previous->NextTemporal = nullptr;
			previous->WarpRemaining = WarpRemaining;
		} else if (target != nullptr) {
			target->TemporalTargetingMe = nullptr;
			target->BeingWarpedOut = false;
			if (target->WhatAmI() == AbstractType::Building) {
				BuildingClass * const building = static_cast<BuildingClass *>(target);
				building->Owner->RecheckPower = true;
				building->EnableTemporal();
				building->Owner->RecheckTechTree = true;
			}
			target->Mark(MarkType::Change); // slot 73
		}
	} else if (previous == nullptr) {
		next->PrevTemporal = nullptr;
	} else {
		previous->NextTemporal = next;
		next->PrevTemporal = previous;
	}
	Target = nullptr;
	PrevTemporal = nullptr;
	NextTemporal = nullptr;
	SourceSW = nullptr;
	unknown_pointer_38 = nullptr;
}

// gamemd 0x71ACD0 TemporalClass::ReleaseTarget() (?)
// (?) no caller in the executable.
void TemporalClass::ReleaseTarget()
{
	if (Target == nullptr) { // +0x28
		return;
	}
	Target->TemporalTargetingMe = nullptr; // +0x278
	Target->BeingWarpedOut = false;        // +0x270
	if (Target->WhatAmI() == AbstractType::Building) { // slot 11
		BuildingClass * const building = static_cast<BuildingClass *>(Target);
		building->Owner->RecheckPower = true; // +0x21C; +0x5778
		building->EnableTemporal();           // 0x452210
		building->Owner->RecheckTechTree = true; // +0x1FC
	}
	Target->Mark(MarkType::Change); // slot 73
}

// gamemd 0x71A720 TemporalClass::GetClassID(ClassID *) const
long OPENYR_SYSTEM_CALL TemporalClass::GetClassID(ClassID * id) const
{
	if (id == nullptr) {
		return static_cast<long>(0x80004003u);  // E_POINTER
	}
	// The four dwords 0x94112424, 0x11D3E403, 0x50006E8E, 0xFBB2AA04.
	*id = ClassIds::Temporal;
	return 0;
}

// gamemd 0x71A650 TemporalClass::ComputeCRC(CRCEngine &) const
void TemporalClass::ComputeCRC(CRCEngine & crc) const
{
	AbstractClass::ComputeCRC(crc);
}

// gamemd 0x71AD40 TemporalClass::JustLetGo()
void TemporalClass::JustLetGo()
{
	if (Target != nullptr) {
		Target->BeingWarpedOut = false;
		Target->TemporalTargetingMe = nullptr;
		Target = nullptr;
	}
	if (PrevTemporal != nullptr) {
		if (PrevTemporal->NextTemporal == this) {
			PrevTemporal->NextTemporal = nullptr;
		}
		PrevTemporal->Detach();
		PrevTemporal = nullptr;
	}
	if (NextTemporal != nullptr) {
		if (NextTemporal->PrevTemporal == this) {
			NextTemporal->PrevTemporal = nullptr;
		}
		NextTemporal->Detach();
		NextTemporal = nullptr;
	}
	PrevTemporal = nullptr;
	NextTemporal = nullptr;
	SourceSW = nullptr;
	unknown_pointer_38 = nullptr;
}

#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "map/mapclass.h"

// gamemd 0x71AE50 TemporalClass::CanWarpTarget(TechnoClass*)
bool TemporalClass::CanWarpTarget(TechnoClass * target)
{
	if (target == nullptr) {
		return false;
	}
	// LIBRARY Gamma10 UNWARPABLE (Ares 0.E).
	if (Library::Points ? Library::Gamma10::Immune(target, Library::Gamma10::Unwarpable, !target->GetTechnoType()->Warpable)
						: !target->GetTechnoType()->Warpable) {
		return false;
	}
	if (target->IsIronCurtained()) {
		return false;
	}
	if (target->WhatAmI() == AbstractType::Unit) {
		TechnoClass * const contact = target->GetNthLink(0);
		if (contact != nullptr && contact->WhatAmI() == AbstractType::Building
			&& static_cast<BuildingClass *>(contact)->Type->WeaponsFactory) {
			CellClass * const cell = MapClass::Instance.GetTargetCell(Point2D{target->Location.X, target->Location.Y});
			if (cell->GetBuilding() == contact) {
				return false;
			}
		}
	}
	return true;
}

#include "audio/voxclass.h"
#include "capture/capturemanagerclass.h"
#include "radar/radareventclass.h"
#include "spawn/spawnmanagerclass.h"
#include "unit/unitclass.h"
#include "unittype/unittypeclass.h"

// gamemd 0x71AF20 TemporalClass::Fire(TechnoClass*)
void TemporalClass::Fire(TechnoClass * target)
{
	if constexpr (Library::Points) {
		// LIBRARY Gamma1 (Ares 0.1): an unwarpable target keeps them.
		if (target != nullptr && !Library::Gamma1::Spares_Unwarpable(target)) {
			if (target->SpawnManager != nullptr) {
				// LIBRARY Gamma12 "NoSpawnAlt and Temporal Warheads" (Ares
				// 3.0): the docked count before the warp kills them.
				Library::Gamma12::Warp_Begins(target);
				target->SpawnManager->KillNodes();
			}
			if (target->CaptureManager != nullptr) {
				target->CaptureManager->FreeAll();
			}
		}
	} else {
		if (target != nullptr) {
			if (target->SpawnManager != nullptr) { // +0x2D0
				target->SpawnManager->KillNodes(); // 0x6B7100
			}
			if (target->CaptureManager != nullptr) { // +0x2BC
				target->CaptureManager->FreeAll(); // 0x472140
			}
		}
	}
	TemporalClass * const own = Owner->TemporalImUsing; // +0x274
	if (own != nullptr && own->Target != nullptr) {
		own->LetGo();
	}
	if (!CanWarpTarget(target) || Owner->TemporalTargetingMe != nullptr) { // +0x278
		return;
	}
	Target = target;
	TemporalClass * const atWork = target->TemporalTargetingMe;
	if (atWork == nullptr) {
		target->TemporalTargetingMe = this;
		WarpRemaining = Target->GetTechnoType()->Strength * 10; // slot 33; +0xA0
		if constexpr (Library::Points) {
			// LIBRARY Gamma9 Temporal.HealthFactor= (Ares 0.D).
			WarpRemaining = Library::Gamma9::Warp_Remaining(Owner, Target, WarpRemaining);
		}
		// The checks of Target against null and of its kind repeat what is
		// known here; kept as the original makes them.
		if (Target != nullptr && Target->WhatAmI() == AbstractType::Unit) {
			UnitClass * const unit = static_cast<UnitClass *>(Target);
			if (unit->Type->Harvester && Target->Owner == HouseClass::CurrentPlayer) { // +0x6C4, +0xE0E; 0xA83D4C
				CoordStruct where;
				Target->GetDestination(&where, nullptr); // slot 19
				// Leptons to cells, rounded toward zero.
				CellStruct const cell{static_cast<short>(where.X / 256), static_cast<short>(where.Y / 256)};
				if (RadarEventClass::Create(4, cell)) {
					VoxClass::Play("EVA_OreMinerUnderAttack", -1, -1); // 0x824784
				}
			}
		}
		if (Target->WhatAmI() == AbstractType::Building && !Target->GetTechnoType()->Insignificant // +0x232
			&& !Target->IsStrange()) { // slot 32
			Target->Owner->BuildingUnderAttack(static_cast<BuildingClass *>(Target)); // 0x4F93E0
		}
	} else {
		// In front of the weapon at work.
		NextTemporal = atWork;                // +0x40
		PrevTemporal = atWork->PrevTemporal;  // +0x44
		atWork->PrevTemporal = this;
		if (PrevTemporal != nullptr) {
			PrevTemporal->NextTemporal = this;
		}
	}
	Target->BeingWarpedOut = true; // +0x270
	if (Target->GetTechnoType()->IsGattling) { // +0xCD5
		Target->GattlingRateDown(1); // 0x70E000
	}
	if (Target->WhatAmI() == AbstractType::Building) {
		BuildingClass * const building = static_cast<BuildingClass *>(Target);
		building->Owner->RecheckPower = true; // +0x5778
		building->DisableTemporal(); // 0x4521C0
		building->Owner->RecheckTechTree = true; // +0x1FC
	}
	Target->Mark(MarkType::Change); // slot 73
	TemporalClass * const targets = Target->TemporalImUsing;
	if (targets != nullptr && targets->Target != nullptr) {
		targets->LetGo();
	}
	if constexpr (Library::Points) {
		// LIBRARY Delta4 (Phobos 0.4): an open-topped target's passengers'
		// too, and what its locomotor warhead holds.
		Library::Delta4::Passengers_Let_Go(Target);
		Library::Delta4::Warped_Lets_Go(Target);
	}
	if (HouseClass::CurrentPlayer != nullptr) {
		Target->Deselect(); // slot 84
	}
}

// gamemd 0x71A5D0 TemporalClass::~TemporalClass()
// gamemd 0x71B1B0 TemporalClass::~TemporalClass() (deleting)
TemporalClass::~TemporalClass()
{
	// DynamicVectorClass::Remove inlined: the first entry that is this
	// object goes, the later ones move down. AbstractClass's destructor
	// (0x4101F0) and the delete under the flag are the compiler's.
	int const index = Array.FindItemIndex(this);
	if (index != -1) {
		Array.RemoveItem(index);
	}
}

// The vector functions the executable holds for TemporalClass *: byte for byte the
// template bodies of runtime/vectorclass.h (each compared with the
// instantiation the template was converted from).
// gamemd 0x71B500 VectorClass<TemporalClass *>::~VectorClass() (deleting)
// gamemd 0x71B550 DynamicVectorClass<TemporalClass *>::~DynamicVectorClass() (deleting)
template VectorClass<TemporalClass *>::~VectorClass();
// gamemd 0x71B2A0 VectorClass<TemporalClass *>::operator==(VectorClass<TemporalClass *> const &) const
template bool VectorClass<TemporalClass *>::operator==(VectorClass<TemporalClass *> const &) const;
// gamemd 0x71B2E0 VectorClass<TemporalClass *>::SetCapacity(int, TemporalClass * *)
template bool VectorClass<TemporalClass *>::SetCapacity(int, TemporalClass * *);
// gamemd 0x71B420 DynamicVectorClass<TemporalClass *>::SetCapacity(int, TemporalClass * *)
template bool DynamicVectorClass<TemporalClass *>::SetCapacity(int, TemporalClass * *);
// gamemd 0x71B390 VectorClass<TemporalClass *>::Clear()
template void VectorClass<TemporalClass *>::Clear();
// gamemd 0x71B240 DynamicVectorClass<TemporalClass *>::Clear()
template void DynamicVectorClass<TemporalClass *>::Clear();
// gamemd 0x71B3C0 VectorClass<TemporalClass *>::FindItemIndex(TemporalClass * const &) const
template int VectorClass<TemporalClass *>::FindItemIndex(TemporalClass * const &) const;
// gamemd 0x71B4D0 DynamicVectorClass<TemporalClass *>::FindItemIndex(TemporalClass * const &) const
template int DynamicVectorClass<TemporalClass *>::FindItemIndex(TemporalClass * const &) const;
// gamemd 0x71B400 VectorClass<TemporalClass *>::GetItemIndex(TemporalClass * const *) const
// gamemd 0x71B270 VectorClass<TemporalClass *>::GetItemIndex(TemporalClass * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<TemporalClass *>::GetItemIndex(TemporalClass * const *) const;
// gamemd 0x71B290 VectorClass<TemporalClass *>::GetItem(int) const
template TemporalClass * VectorClass<TemporalClass *>::GetItem(int) const;

// gamemd 0x71A660 TemporalClass::Load(IStream *)
long OPENYR_SYSTEM_CALL TemporalClass::Load(IStream * stream)
{
	long const result = Internal_Load(stream); // 0x410380
	if (static_cast<int>(result) < 0) {
		return result;
	}
	// The no-init constructor (0x4101C0, then the four vtable words) sets
	// nothing the object does not have; LifeTimer keeps the image's words.
	SwizzleManagerClass & swizzle = SwizzleManagerClass::Instance; // 0xB0C110; 0x6CF240
	swizzle.Swizzle(reinterpret_cast<void **>(&Owner));        // +0x24
	swizzle.Swizzle(reinterpret_cast<void **>(&Target));       // +0x28
	swizzle.Swizzle(reinterpret_cast<void **>(&NextTemporal)); // +0x40
	swizzle.Swizzle(reinterpret_cast<void **>(&PrevTemporal)); // +0x44
	swizzle.Swizzle(&unknown_pointer_38);                      // +0x38
	swizzle.Swizzle(reinterpret_cast<void **>(&SourceSW));     // +0x3C
	return result;
}

void TemporalClass::Pack_Image(unsigned char * image) const
{
	using namespace TriggerImage;
	AbstractClass::Pack_Image(image);
	Put32(image, 0x24, IdOf(Owner));
	Put32(image, 0x28, IdOf(Target));
	Put32(image, 0x2C, static_cast<unsigned>(LifeTimer.StartTime));
	Put32(image, 0x30, static_cast<unsigned>(LifeTimer.Clock));
	Put32(image, 0x34, static_cast<unsigned>(LifeTimer.TimeLeft));
	Put32(image, 0x38, IdOf(unknown_pointer_38));
	Put32(image, 0x3C, IdOf(SourceSW));
	Put32(image, 0x40, IdOf(NextTemporal));
	Put32(image, 0x44, IdOf(PrevTemporal));
	Put32(image, 0x48, static_cast<unsigned>(WarpRemaining));
	Put32(image, 0x4C, static_cast<unsigned>(WarpPerStep));
}

void TemporalClass::Unpack_Image(unsigned char const * image)
{
	using namespace TriggerImage;
	AbstractClass::Unpack_Image(image);
	// The saved game's ids; Load hands them to the swizzle manager.
	Owner = FromId<TechnoClass>(Get32(image, 0x24));
	Target = FromId<TechnoClass>(Get32(image, 0x28));
	LifeTimer.StartTime = static_cast<int>(Get32(image, 0x2C));
	LifeTimer.Clock = static_cast<int>(Get32(image, 0x30));
	LifeTimer.TimeLeft = static_cast<int>(Get32(image, 0x34));
	unknown_pointer_38 = FromId<void>(Get32(image, 0x38));
	SourceSW = FromId<SuperClass>(Get32(image, 0x3C));
	NextTemporal = FromId<TemporalClass>(Get32(image, 0x40));
	PrevTemporal = FromId<TemporalClass>(Get32(image, 0x44));
	WarpRemaining = static_cast<int>(Get32(image, 0x48));
	WarpPerStep = static_cast<int>(Get32(image, 0x4C));
}

// gamemd 0x71A700 TemporalClass::Save(IStream *, BOOL)
long OPENYR_SYSTEM_CALL TemporalClass::Save(IStream * stream, int clearDirty)
{
	return Internal_Save(stream, clearDirty); // 0x410320
}

#include "anim/animclass.h"
#include "foot/footclass.h"
#include "rules/rulesclass.h"
#include "runtime/fpu.h"
#include "runtime/math.h"
#include "spawn/slavemanagerclass.h"
#include "super/superclass.h"

// gamemd 0x71A760 TemporalClass::Update()
void TemporalClass::Update()
{
	// A helper whose target names it as the weapon at work while others
	// follow it in the chain hands over: the target is no longer warped
	// out or targeted, and this weapon detaches.
	if (Target != nullptr && Target->TemporalTargetingMe == this && NextTemporal != nullptr) { // +0x28; +0x278; +0x40
		Target->TemporalTargetingMe = nullptr;
		Target->BeingWarpedOut = false; // +0x270
		Detach(); // 0x71ADE0
		return;
	}
	// Fired from an open-topped transport: the weapon lets go once the
	// target is more than OpenToppedWarpDistance cells away.
	if (Owner != nullptr && Owner->InOpenToppedTransport && Target != nullptr) { // +0x24; +0x82
		CoordStruct targetAt;
		Target->GetCoords(&targetAt); // slot 18
		CoordStruct ownerAt;
		Owner->GetCoords(&ownerAt);
		double const dx = ownerAt.X - targetAt.X;
		double const dy = ownerAt.Y - targetAt.Y;
		double const dz = ownerAt.Z - targetAt.Z;
		// X and Z squared and summed first, then Y; the square root
		// (0x4CAC40) truncated (0x7C5F00).
		double const squares = FPU::Chop_Add(FPU::Chop_Add(FPU::Chop_Multiply(dx, dx), FPU::Chop_Multiply(dz, dz)),
			FPU::Chop_Multiply(dy, dy));
		int const distance = FPU::Ftol(Math::sqrt(squares));
		// LIBRARY Delta3 OpenTopped.WarpDistance= (Phobos 0.3): the transport's.
		// LIBRARY Delta4 (Phobos 0.4): a building's foundation as for range.
		if (distance > (Library::Points ? Library::Delta4::Warp_Reach(Target, Library::Delta3::Open_Warp_Distance(Owner) * 256)
				: RulesClass::Instance->OpenToppedWarpDistance * 256)) { // 0x8871E0; +0xF60
			LetGo(); // 0x71ABC0
			return;
		}
	}
	// The warp of this step: the owner's weapon against nothing (slot 185
	// with null; slot 254) plus that of the helpers before it in the chain.
	// The owner is read unchecked here.
	int helpers = 0;
	if (PrevTemporal != nullptr) { // +0x44
		helpers = PrevTemporal->GetWarpPerStep(1); // 0x71AB10
	}
	int const index = Owner->SelectWeapon(nullptr);
	WarpPerStep = Owner->GetWeapon(index)->WeaponType->Damage; // +0x4C; +0xA4
	if constexpr (Library::Points) {
		// LIBRARY Delta6 Temporal.ApplyVersus=, .ApplyMultiplier= (Phobos 0.5).
		WarpPerStep = Library::Delta6::Temporal_Step(Owner, Target, Owner->GetWeapon(index)->WeaponType, WarpPerStep);
	}
	WarpRemaining -= WarpPerStep + helpers;                     // +0x48
	if (WarpRemaining > 0) {
		return;
	}
	if constexpr (Library::Points) {
		// LIBRARY Gamma9 Abductor.Temporal= (Ares 0.D): taken in, not
		// erased.
		if (Library::Gamma2::Temporal_Abduct(this)) {
			return;
		}
	}

	// The target is erased.
	if (Target == nullptr) {
		Target = nullptr;
		PrevTemporal = nullptr;
		NextTemporal = nullptr;
		SourceSW = nullptr;
		unknown_pointer_38 = nullptr;
		if (Owner != nullptr) {
			Owner->EnterIdleMode(false, true); // slot 289
		}
	} else {
		// The executable allocates 0x1C8 bytes (0x7C8E17) and constructs
		// the animation in them unless the allocation failed; the
		// animation lists itself.
		CoordStruct const where = Target->Location; // +0x9C
		if constexpr (Library::Points) {
			// LIBRARY Gamma1 Temporal.WarpAway= (Ares 0.1): the temporal
			// warhead's own animation.
			// LIBRARY Delta6 WarpAway= per type (Phobos 0.5), over Ares' warhead key.
			new AnimClass(Library::Delta2::Warp_Away(Target->GetTechnoType(),
				Library::Gamma1::Warp_Away(Owner, RulesClass::Instance->WarpAway)), where, 0, 1, 0x600, 0,
				false);
		} else {
			new AnimClass(RulesClass::Instance->WarpAway, where, 0, 1, 0x600, 0, false); // +0x340; 0x421EA0
		}
	}
	if (Target != nullptr) {
		// A Trainable owner gains experience: the target's cost for its
		// house over the owner's for its own (type slot 33).
		if (Owner->GetTechnoType()->Trainable) { // slot 33; +0xC8E
			TechnoTypeClass * const victimType = Target->GetTechnoType();
			TechnoTypeClass * const ownerType = Owner->GetTechnoType();
			int const victimCost = victimType->GetActualCost(Target->Owner); // +0x21C
			int const ownerCost = ownerType->GetActualCost(Owner->Owner);
			if constexpr (Library::Points) {
				// LIBRARY Gamma1 (Ares 0.1): no experience for erasing one of
				// the house's own or an ally's.
				if (Library::Gamma1::Temporal_Gains(Owner, Target)) {
					Owner->Veterancy.Add(ownerCost, victimCost);
				}
			} else {
				Owner->Veterancy.Add(ownerCost, victimCost); // +0x150; 0x74FF50
			}
		}
		if (Target->WhatAmI() == AbstractType::Building) { // slot 11
			BuildingClass * const building = static_cast<BuildingClass *>(Target);
			if (building != nullptr) {
				// The occupants die with it, and outside scenario set-up so
				// do its passengers (each deleted: slot 8).
				if (building->GetOccupantCount() > 0) { // slot 258
					building->KillOccupants(nullptr); // 0x4585C0
				}
				if (Unsorted::ScenarioInit == 0) { // 0xA8E7AC
					while (building->Passengers.FirstPassenger != nullptr) { // +0x118
						FootClass * const passenger = building->Passengers.RemoveFirstPassenger(); // +0x114; 0x473430
						if (passenger != nullptr) {
							delete passenger;
						}
					}
				}
			}
			if (SourceSW != nullptr) { // +0x3C
				SourceSW->SetOnHold(false); // 0x6CB4D0
				SourceSW = nullptr;
			}
			if (Target->BunkerLinkedItem != nullptr) { // +0x2E4
				// The target as a building (slot 11 asked again): it is one.
				static_cast<BuildingClass *>(Target)->UnloadBunker(); // 0x4593A0
			}
			if (Target->SlaveManager != nullptr) { // +0x2D8
				Target->SlaveManager->Killed(Owner, nullptr); // 0x6B0AE0
			}
			Target->Destroyed(Owner);           // slot 238
			Target->RegisterDestruction(Owner); // slot 56
			Target->UnInit();                   // slot 62
			// Read through the building after UnInit (which only lists it
			// for deletion).
			building->Owner->RecheckTechTree = true; // +0x21C; +0x1FC
		} else {
			// A unit in a bunker: the bunker (when it is a building) lets
			// it go.
			TechnoClass * const bunker = Target->BunkerLinkedItem; // +0x2E4
			if (bunker != nullptr) {
				BuildingClass * const asBuilding = bunker->WhatAmI() == AbstractType::Building
					? static_cast<BuildingClass *>(bunker)
					: nullptr;
				// FIX TemporalBunkerNotBuilding: the executable calls
				// ClearBunker on null when the linked object is not a
				// building (a crash); this passes it over.
				if (!Fixes::Enabled || asBuilding != nullptr) {
					asBuilding->ClearBunker(); // 0x459470
				}
			}
			if (Target->SlaveManager != nullptr) {
				Target->SlaveManager->Killed(Owner, nullptr);
			}
			if constexpr (Library::Points) {
				// LIBRARY Delta4 (Phobos 0.4): a slave leaves its master.
				Library::Delta4::Erased_Slave(Target);
			}
			// Every kind but a building is a FootClass.
			Target->Destroyed(Owner);           // slot 238
			Target->RegisterDestruction(Owner);
			Target->UnInit();
		}
		if (Owner != nullptr) {
			Owner->EnterIdleMode(false, true); // slot 289
		}
	}
	// Everything let go; the owner is sent idle again (a second time).
	Target = nullptr;
	PrevTemporal = nullptr;
	NextTemporal = nullptr;
	SourceSW = nullptr;
	unknown_pointer_38 = nullptr;
	if (Owner != nullptr) {
		Owner->EnterIdleMode(false, true);
	}
}
