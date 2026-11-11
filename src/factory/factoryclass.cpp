#include "factory/factoryclass.h"

#include "building/buildingclass.h"
#include "game/globals.h"
#include "techno/technoclass.h"

namespace {

// Production.Timer.Start(0) with Production.Rate = 0, as the three
// functions inline it: the stage stops stepping. The original also
// stores an uninitialised stack word into the timer's clock (+0x30),
// which nothing reads.
void Stop_Stage(StageClass & stage)
{
	stage.Rate = 0;
	stage.Timer.StartTime = Unsorted::CurrentFrame;
	stage.Timer.TimeLeft = 0;
}

} // namespace

// gamemd 0x4C9C60 FactoryClass::HasProgressChanged()
bool FactoryClass::HasProgressChanged()
{
	bool const changed = IsDifferent;
	IsDifferent = false;
	return changed;
}

// gamemd 0x4C9E60 FactoryClass::Suspend(bool)
bool FactoryClass::Suspend(bool manual)
{
	if (IsSuspended) {
		return false;
	}
	IsManual = manual;
	IsSuspended = true;
	Stop_Stage(Production);
	return true;
}

// gamemd 0x4CA120 FactoryClass::GetProgress() const
int FactoryClass::GetProgress() const
{
	return Production.Value;
}

// gamemd 0x4CA130 FactoryClass::IsDone() const
bool FactoryClass::IsDone() const
{
	if (Object != nullptr && Production.Value == StepCount) {
		return true;
	}
	return SpecialItem != -1 && Production.Value == StepCount;
}

// gamemd 0x4CA1A0 FactoryClass::CompletedProduction()
bool FactoryClass::CompletedProduction()
{
	if (Object != nullptr && Production.Value == StepCount) {
		Object = nullptr;
		IsSuspended = true;
		IsDifferent = true;
		Production.Value = 0;
		Stop_Stage(Production);
		return true;
	}
	// Quirk: the special item is tested against 0 here but against -1 (its
	// "none" value) in IsDone, so a special item of 0 completes too.
	if (SpecialItem != 0 && Production.Value == StepCount) {
		SpecialItem = -1;
		IsSuspended = true;
		IsDifferent = true;
		Production.Value = 0;
		Stop_Stage(Production);
		return true;
	}
	return false;
}

// gamemd 0x4CA620 FactoryClass::RemoveOneFromQueue(TechnoTypeClass const *)
bool FactoryClass::RemoveOneFromQueue(TechnoTypeClass const * type)
{
	// FindItemIndex through the vtable, then RemoveItem inlined.
	int const index = QueuedObjects.FindItemIndex(const_cast<TechnoTypeClass *>(type));
	if (index != -1 && index < QueuedObjects.Count) {
		QueuedObjects.RemoveItem(index);
		return true;
	}
	return false;
}

// gamemd 0x4CA6B0 FactoryClass::IsQueued(TechnoTypeClass const *) const
bool FactoryClass::IsQueued(TechnoTypeClass const * type) const
{
	for (int i = 0; i < QueuedObjects.Count; ++i) {
		if (QueuedObjects.Items[i] == type) {
			return true;
		}
	}
	return false;
}

// gamemd 0x4CA670 FactoryClass::CountTotal(TechnoTypeClass const *) const
int FactoryClass::CountTotal(TechnoTypeClass const * type) const
{
	int total = 0;
	// The object in production is asked for its type through the vtable
	// (GetTechnoType, slot 33).
	if (Object != nullptr && Object->GetTechnoType() == type) {
		total = 1;
	}
	for (int i = 0; i < QueuedObjects.Count; ++i) {
		if (QueuedObjects.Items[i] == type) {
			++total;
		}
	}
	return total;
}

// gamemd 0x4CA180 FactoryClass::GetCostPerStep() const
int FactoryClass::GetCostPerStep() const
{
	if (Object == nullptr) {
		return 0;
	}
	int const stepsLeft = StepCount - Production.Value;
	if (stepsLeft != 0) {
		return Balance / stepsLeft;
	}
	return Balance;
}

// gamemd 0x4CA580 FactoryClass::PointerExpired(AbstractClass *, bool)
void FactoryClass::PointerExpired(AbstractClass * object, bool removed)
{
	(void)removed;
	if (object == Object) {
		Object = nullptr;
	}
}

#include "game/globals.h"
#include "house/houseclass.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"

// gamemd 0x4C9FF0 FactoryClass::AbandonProduction()
bool FactoryClass::AbandonProduction()
{
	if (Object == nullptr) {
		return false;
	}
	// The debug log "Abandoning production of %s" (the type's ID) goes
	// through the logging thunk at 0x4068E0; nothing to keep.
	TechnoTypeClass const * const type = static_cast<TechnoTypeClass const *>(Object->GetType()); // slot 34
	Owner->GiveMoney(type->GetActualCost(Object->Owner) - Balance); // slot 33
	Balance = 0;
	if (SpecialItem != 0) {
		SpecialItem = -1;
	}
	// The stage: rate 0, timer started now with nothing left (its clock
	// word takes an uninitialized stack word in the original, left alone
	// here), value 0.
	Production.Rate = 0;
	Production.Timer.StartTime = Unsorted::CurrentFrame;
	Production.Timer.TimeLeft = 0;
	Production.Value = 0;
	IsSuspended = true;
	IsDifferent = true;
	if (!Owner->IsControlledByHuman()) {
		// Four kind tests, each through the vtable (slot 11).
		if (Object->WhatAmI() == AbstractType::Infantry) {
			Owner->ProducingInfantryTypeIndex = -1;
		}
		if (Object->WhatAmI() == AbstractType::Unit) {
			Owner->ProducingUnitTypeIndex = -1;
		}
		if (Object->WhatAmI() == AbstractType::Aircraft) {
			Owner->ProducingAircraftTypeIndex = -1;
		}
		if (Object->WhatAmI() == AbstractType::Building) {
			Owner->ProducingBuildingTypeIndex = -1;
		}
	}
	// The deleting destructor (AbstractClass slot 8, flag 1) under a raised
	// ScenarioInit, so the object's death has no game effects.
	++Unsorted::ScenarioInit;
	if (Object != nullptr) {
		delete Object;
	}
	Object = nullptr;
	--Unsorted::ScenarioInit;
	return true;
}

// gamemd 0x4CA230 FactoryClass::GetClassID(ClassID *) const
long FactoryClass::GetClassID(ClassID * id) const
{
	if (id == nullptr) {
		return static_cast<long>(0x80004003u);  // E_POINTER
	}
	// The four dwords 0x34ECD9A8, 0x11D20AB0, 0x6000A7AC, 0xB55B0508.
	*id = ClassID{0x34ECD9A8, 0x0AB0, 0x11D2, {0xAC, 0xA7, 0x00, 0x60, 0x08, 0x05, 0x5B, 0xB5}};
	return 0;
}

// gamemd 0x4C9E10 FactoryClass::SetObject(TechnoClass*)
void FactoryClass::SetObject(TechnoClass * object)
{
	AbandonProduction();
	Object = object;
	Balance = 0;
	Owner = object->Owner;
	// The stage's timer: started now with nothing left; its clock word
	// (+0x30) takes an uninitialized stack word in the executable, left
	// alone here as in AbandonProduction.
	Production.Timer.StartTime = Unsorted::CurrentFrame;
	Production.Rate = 0;
	Production.Timer.TimeLeft = 0;
	Production.Value = 54; // the last production step
	IsDifferent = true;
	IsSuspended = true;
}

#include "game/initialvalues.h"

DynamicVectorClass<FactoryClass *> & FactoryClass::Array = InitialValues::FactoryClass_Array;

// gamemd 0x4CA160 FactoryClass::GetObject() const (?)
TechnoClass * FactoryClass::GetObject() const
{
	return Object;
}

#include "runtime/vectorclass.h"

// The vector functions the executable holds for FactoryClass *: each is a
// template body of runtime/vectorclass.h again (tools/vectors.py compared its
// normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x4F0110 VectorClass<FactoryClass *>::~VectorClass() (deleting)
// gamemd 0x4F0160 DynamicVectorClass<FactoryClass *>::~DynamicVectorClass() (deleting)
template VectorClass<FactoryClass *>::~VectorClass();
// gamemd 0x4EC0A0 VectorClass<FactoryClass *>::operator==(VectorClass<FactoryClass *> const &) const
template bool VectorClass<FactoryClass *>::operator==(VectorClass<FactoryClass *> const &) const;
// gamemd 0x4EC0E0 VectorClass<FactoryClass *>::SetCapacity(int, FactoryClass * *)
template bool VectorClass<FactoryClass *>::SetCapacity(int, FactoryClass * *);
// gamemd 0x4EC220 DynamicVectorClass<FactoryClass *>::SetCapacity(int, FactoryClass * *)
template bool DynamicVectorClass<FactoryClass *>::SetCapacity(int, FactoryClass * *);
// gamemd 0x4EC190 VectorClass<FactoryClass *>::Clear()
template void VectorClass<FactoryClass *>::Clear();
// gamemd 0x4E89C0 DynamicVectorClass<FactoryClass *>::Clear()
template void DynamicVectorClass<FactoryClass *>::Clear();
// gamemd 0x4EC1C0 VectorClass<FactoryClass *>::FindItemIndex(FactoryClass * const &) const
template int VectorClass<FactoryClass *>::FindItemIndex(FactoryClass * const &) const;
// gamemd 0x4EC2D0 DynamicVectorClass<FactoryClass *>::FindItemIndex(FactoryClass * const &) const
template int DynamicVectorClass<FactoryClass *>::FindItemIndex(FactoryClass * const &) const;
// gamemd 0x4EC200 VectorClass<FactoryClass *>::GetItemIndex(FactoryClass * const *) const
// gamemd 0x4E89F0 VectorClass<FactoryClass *>::GetItemIndex(FactoryClass * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<FactoryClass *>::GetItemIndex(FactoryClass * const *) const;
// gamemd 0x4E8A10 VectorClass<FactoryClass *>::GetItem(int) const
template FactoryClass * VectorClass<FactoryClass *>::GetItem(int) const;

#include "audio/vocclass.h"
#include "object/pointerexpirednotification.h"
#include "rules/rulesclass.h"

// gamemd 0x4C98B0 FactoryClass::FactoryClass()
FactoryClass::FactoryClass()
{
	// The members' own construction: the stage (value 0, unchanged, timer
	// started now with nothing left, rate 0, step 1), the queue (empty,
	// growing by 10) and the plain fields.
	Production.Value = 0;                              // +0x24
	Production.HasChanged = false;                     // +0x28
	Production.Timer.StartTime = Unsorted::CurrentFrame; // +0x2C; 0xA8ED84
	Production.Timer.TimeLeft = 0;                     // +0x34
	Production.Rate = 0;                               // +0x38
	Production.Step = 1;                               // +0x3C
	IsManual = true;                                   // +0x71
	Object = nullptr;                                  // +0x58
	OnHold = false;                                    // +0x5C
	IsDifferent = false;                               // +0x5D
	Balance = 0;                                       // +0x60
	OriginalBalance = 0;                               // +0x64
	SpecialItem = -1;                                  // +0x68
	Owner = nullptr;                                   // +0x6C
	IsSuspended = false;                               // +0x70
	Create_ID(); // 0x410230 through the interface at +0x04
	FactoryClass * const self = this;
	Array.AddItem(self); // 0xA83E30
	// The stage is stopped once more (the timer's clock word takes an
	// uninitialized stack word in the original, left alone here).
	Production.Value = 0;
	Stop_Stage(Production);
	PointerExpiredNotification::NotifyInvalidObject.Array.AddItem(this); // 0xB0F720
}

// gamemd 0x4CA770 FactoryClass::~FactoryClass() (deleting)
FactoryClass::~FactoryClass()
{
	AbstractClass::AnnounceExpiredPointer(this, true); // 0x7258D0
	// DynamicVectorClass::RemoveItem inlined after the search (slot 4).
	FactoryClass * const self = this;
	int index = Array.FindItemIndex(self); // 0xA83E30
	if (index != -1 && index < Array.Count) {
		Array.RemoveItem(index);
	}
	if (Game::IsActive) { // 0xA8E9A0
		AbandonProduction();
	}
	DynamicVectorClass<AbstractClass *> & listeners = PointerExpiredNotification::NotifyInvalidObject.Array; // 0xB0F720
	index = listeners.FindItemIndex(this);
	if (index != -1 && index < listeners.Count) {
		listeners.RemoveItem(index);
	}
	// The queue's destructor and AbstractClass's (0x4101F0) follow.
}

// gamemd 0x4C9C70 FactoryClass::DemandProduction(TechnoTypeClass const*, HouseClass*, bool)
bool FactoryClass::DemandProduction(TechnoTypeClass * type, HouseClass * owner, bool now)
{
	if (type->WhatAmI() == AbstractType::BuildingType) { // slot 11
		AbandonProduction();
	}
	// The kind is asked a second time.
	bool begin = type->WhatAmI() == AbstractType::BuildingType;
	if (!begin && (Production.Rate == 0 || IsSuspended) && QueuedObjects.Count <= 0) { // +0x38, +0x70, +0x50
		begin = Object == nullptr || !IsSuspended; // +0x58
	}
	if (!begin && !now) {
		if (QueuedObjects.Count >= RulesClass::Instance->MaximumQueuedObjects // +0xF0
			|| Owner->IsAtBuildLimit(type)) { // +0x6C, not checked for null
			if (owner->IsControlledByCurrentPlayer()) {
				VocClass::PlayGlobal(RulesClass::Instance->ScoldSound, 0x2000, 1.0f, nullptr); // +0x700
			}
			return false;
		}
		// AddItem in line; a queue that cannot grow drops the order and
		// the answer is true all the same.
		QueuedObjects.AddItem(type);
		return true;
	}

	IsDifferent = true;  // +0x5D
	IsSuspended = true;
	Stop_Stage(Production);
	Production.Value = 0; // +0x24
	Object = static_cast<TechnoClass *>(type->CreateObject(owner)); // type slot 35
	if (!owner->IsControlledByHuman() && Object != nullptr && Object->WhatAmI() == AbstractType::Building) {
		static_cast<BuildingClass *>(Object)->BeingProduced = true; // +0x6CA
	}
	if (Object != nullptr) {
		Owner = Object->Owner; // +0x6C; +0x21C
		Balance = type->GetActualCost(Object->Owner); // +0x60; type slot 33
		Object->Value = Balance; // +0x300
	}
	return Object != nullptr;
}

// gamemd 0x4C9EA0 FactoryClass::Unsuspend(bool)
bool FactoryClass::Unsuspend(bool hold)
{
	if ((Object == nullptr && SpecialItem == 0) || !IsSuspended) { // +0x58, +0x68, +0x70
		return false;
	}
	if (Object != nullptr && Production.Value == StepCount) { // +0x24
		return false;
	}
	if (SpecialItem != -1 && Production.Value == StepCount) {
		return false;
	}
	IsSuspended = false;
	int const time = Object != nullptr ? Object->TimeToBuild() : 0;
	int rate = time / StepCount;
	if (rate < 1) {
		rate = 1;
	} else if (rate > 255) {
		rate = 255;
	}
	// The stage runs: its timer started now with one step left (the
	// clock word takes an uninitialized stack word in the original, left
	// alone here).
	Production.Rate = rate;                              // +0x38
	Production.Timer.StartTime = Unsorted::CurrentFrame; // +0x2C
	Production.Timer.TimeLeft = rate;                    // +0x34
	// GetCostPerStep, inlined.
	int perStep = 0;
	if (Object != nullptr) {
		int const stepsLeft = StepCount - Production.Value;
		perStep = stepsLeft == 0 ? Balance : Balance / stepsLeft; // +0x60
	}
	// Quirk kept: a house that cannot pay the step is answered false with
	// the line already running.
	if (Owner->Available_Money() < perStep) { // IHouse slot 6 on house +0x24
		return false;
	}
	IsManual = true; // +0x71
	if (hold && !IsSuspended) {
		IsManual = true;
		IsSuspended = true;
		Stop_Stage(Production);
	}
	return true;
}

// gamemd 0x4CA5A0 FactoryClass::StartProduction()
void FactoryClass::StartProduction()
{
	if (QueuedObjects.Count == 0 || Object != nullptr) { // +0x50, +0x58
		return;
	}
	if (Production.Rate != 0 && !IsSuspended) { // +0x38, +0x70
		return;
	}
	TechnoTypeClass * const type = QueuedObjects.Items[0]; // +0x44
	QueuedObjects.RemoveItem(0); // in line
	int const index = type->GetArrayIndex(); // slot 16
	if (index >= 0) {
		Owner->Begin_Production(type->WhatAmI(), index, type->Naval, true); // +0x6C; type +0xCCE
	}
}
