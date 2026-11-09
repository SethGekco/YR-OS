#pragma once

#include "abstract/abstractclass.h"
#include "runtime/vectorclass.h"
#include "stage/stageclass.h"

class HouseClass;
class TechnoClass;
class TechnoTypeClass;

// A production line of one house: the object being built, how far along
// it is, and the queue behind it (YRpp FactoryClass.h). Production counts
// 54 steps; a full count with an object (or a special item) waiting is
// "done". Only the members the converted functions touch are declared,
// with their original offsets.
class FactoryClass : public AbstractClass
{
public:
	static constexpr int StepCount = 54; // 0x36, the stage value of a finished product

	// gamemd 0x4CA750 FactoryClass::WhatAmI() const
	AbstractType WhatAmI() const override { return AbstractType::Factory; }

	// Slot 12 (+0x30): the object's size in the executable, which the save
	// code writes that many bytes of (0x74).
	// gamemd 0x4CA760 FactoryClass::Size() const
	int Size() const override { return 0x74; }

	// Slot 3 (+0x0C), IPersist: the class id a saved game names the kind by.
	long GetClassID(ClassID * id) const override;

	// Slot 10 (+0x28): the object in production is forgotten when it goes.
	void PointerExpired(AbstractClass * object, bool removed) override;

	// Whether the progress changed since the last ask; clears the flag.
	bool HasProgressChanged();

	// Halts production (the stage's rate is set to 0 and its timer
	// restarted); `manual` records who asked. False when already halted.
	bool Suspend(bool manual);

	// The stage value, 0 .. 54.
	int GetProgress() const;

	// A product (or special item) is waiting at the full count.
	bool IsDone() const;

	// If a product (or special item) is at the full count: lets it go,
	// halts, flags the change and resets the stage. True when it did.
	bool CompletedProduction();

	// Takes one queued order for `type` out of the queue; false when none.
	bool RemoveOneFromQueue(TechnoTypeClass const * type);

	// Whether an order for `type` waits in the queue (not counting the one
	// in production).
	bool IsQueued(TechnoTypeClass const * type) const;

	// Orders for `type` in the queue plus one for the object in production
	// if it is of that type.
	int CountTotal(TechnoTypeClass const * type) const;

	// What each remaining step costs: the balance over the steps left (the
	// whole balance when none is left); 0 without an object.
	int GetCostPerStep() const;

	// Gives up the object in production: the house gets back the type's
	// cost (to the object's owner) less what was paid so far, the balance
	// and the stage are reset (the stage timer restarted with nothing
	// left, its rate 0), a special item becomes -1, production is
	// suspended and flagged as changed, a computer house forgets the type
	// it was producing for that kind of object, and the object is deleted
	// while ScenarioInit is raised. False without an object.
	bool AbandonProduction();

	// Gives up what is in production (AbandonProduction), then takes
	// `object` as produced: the stage is the last one (54), its timer
	// restarted with nothing left and no rate, nothing is owed, the
	// object's owner becomes the factory's, and the factory is suspended
	// and flagged as changed. `object` must not be null.
	void SetObject(TechnoClass * object);

	// (?) The object in production, null for none. Named by behavior
	// after SetObject.
	TechnoClass * GetObject() const;

	// Every factory (YRpp FactoryClass::Array, 0xA83E30): the generated
	// FactoryClass_Array of game/initialvalues.h.
	static DynamicVectorClass<FactoryClass *> & Array;

	StageClass Production;                               // +0x24
	DynamicVectorClass<TechnoTypeClass *> QueuedObjects; // +0x40
	TechnoClass * Object = nullptr;                      // +0x58
	bool OnHold = false;                                 // +0x5C
	bool IsDifferent = false;                            // +0x5D  progress changed
	int Balance = 0;                                     // +0x60
	int OriginalBalance = 0;                             // +0x64
	int SpecialItem = -1;                                // +0x68  -1 when none
	HouseClass * Owner = nullptr;                        // +0x6C
	bool IsSuspended = false;                            // +0x70
	bool IsManual = false;                               // +0x71
};
