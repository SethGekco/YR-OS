#pragma once

#include "abstract/abstractclass.h"
#include "runtime/vectorclass.h"
#include "stage/stageclass.h"

class CRCEngine;
class HouseClass;
struct IStream;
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

	// A production line with nothing in it: the stage at 0 with its timer
	// started this frame and no rate, an empty queue that grows by 10, no
	// object, no special item (-1), no owner, not suspended, IsManual
	// set. It takes an id and joins FactoryClass::Array and the object
	// listeners (PointerExpiredNotification::NotifyInvalidObject).
	FactoryClass();

	// Slot 8 (+0x20): announces the pointer (removed), leaves
	// FactoryClass::Array, gives up what is in production while a game is
	// in progress (AbandonProduction), leaves the object listeners and
	// frees the queue.
	~FactoryClass() override;

	// gamemd 0x4CA750 FactoryClass::WhatAmI() const
	AbstractType WhatAmI() const override { return AbstractType::Factory; }

	// Slot 12 (+0x30): the object's size in the executable, which the save
	// code writes that many bytes of (0x74).
	// gamemd 0x4CA760 FactoryClass::Size() const
	int Size() const override { return 0x74; }

	// Slot 3 (+0x0C), IPersist: the class id a saved game names the kind by.
	long OPENYR_SYSTEM_CALL GetClassID(ClassID * id) const override;

	// Slot 10 (+0x28): the object in production is forgotten when it goes.
	void PointerExpired(AbstractClass * object, bool removed) override;

	// Whether the progress changed since the last ask; clears the flag.
	bool HasProgressChanged();

	// (?) Whether the line is on hold (OnHold, +0x5C). Named by behavior;
	// StripClass::AI asks it of a cameo's factory.
	bool IsOnHold() const;

	// Halts production (the stage's rate is set to 0 and its timer
	// restarted); `manual` records who asked. False when already halted.
	bool Suspend(bool manual);

	// A line at rest takes an order (YRpp's name). A building type first
	// makes the line give up what it is making. The order is begun at
	// once - the stage reset and halted, the line suspended and flagged
	// as changed, a new object of the type made for `owner` (slot 35), a
	// building made for a house no human controls flagged BeingProduced,
	// and Owner and Balance (the type's cost for the object's owner, also
	// stored in the object's Value, +0x300) set from it -
	// when the type is a building type, when the line is idle (no rate or
	// suspended; nothing queued; no object, or one not on hold), or with
	// `now`; the answer is then whether an object was made. Otherwise the
	// order is queued: refused, with the rules' ScoldSound for the player
	// at this computer (asked of `owner`), when the queue holds
	// MaximumQueuedObjects or the line's Owner is at the type's build
	// limit; else appended (true even when the queue could not grow).
	bool DemandProduction(TechnoTypeClass * type, HouseClass * owner, bool now);

	// Resumes a suspended line that has something to make and is not
	// finished (YRpp's name): the stage runs at one step per
	// TimeToBuild / 54 frames (1 .. 255; 1 without an object). Answers
	// false - although the line now runs - when the owner cannot pay the
	// next step (IHouse::Available_Money below GetCostPerStep); else
	// IsManual is set, with `hold` the line is put on hold again at once
	// (Suspend's steps), and the answer is true. False, with nothing
	// changed, for a line that is not suspended, has neither object nor
	// special item, or is finished.
	bool Unsuspend(bool hold);

	// Starts the first queued order when the line is free (YRpp's name):
	// with orders waiting, no object and the stage at rest or the line
	// suspended, the first order leaves the queue and, when its type has
	// an array index, the owner begins its production
	// (HouseClass::Begin_Production with the type's kind, index and
	// Naval, as a queued order).
	void StartProduction();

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

	// (?) The special item in production (SpecialItem, -1 for none). Named
	// by behavior after GetObject.
	int GetSpecialItem() const;

	// Wave 14b (src/factory/factoryclass.cpp).

	// Slot 5 (+0x14), IPersistStream: AbstractClass's part (Internal_Load,
	// the image of Pack_Image), then the queue made afresh (empty, growing
	// by 10) and filled from the stream: the count, then each order's
	// saved type id, appended as the vector's AddItem does (an item that
	// cannot be appended is left out). The ids, the owner and the object
	// in production go to the swizzle manager. A failed read is answered
	// at once.
	long OPENYR_SYSTEM_CALL Load(IStream * stream) override;

	// Slot 6 (+0x18): AbstractClass's part (Internal_Save), then the queue:
	// its count and each order's type id (the pointer's four bytes); a
	// failed item write ends the list. 0 after the count was written.
	long OPENYR_SYSTEM_CALL Save(IStream * stream, int clearDirty) override;

	// Slot 13 (+0x34): AbstractClass's part, IsSuspended, IsDifferent,
	// Balance, OriginalBalance, the object's id when there is one,
	// SpecialItem and the owner's id.
	void ComputeCRC(CRCEngine & crc) const override;

	// Slot 23 (+0x5C), one logic frame (YRpp FactoryClass::AI): a line that
	// is not suspended and has a product (or a special item) short of the
	// full count steps on when its stage's timer has run out and it has a
	// rate (StageClass::Update, inlined: the step added, the timer
	// restarted with the rate, HasChanged set; else HasChanged cleared and
	// nothing more). The step is paid for: the balance over the steps now
	// left (the whole balance at the last one; nothing without an object),
	// at most the balance. An owner that has not that much
	// (IHouse::Available_Money) puts the line on hold and the step is taken
	// back; otherwise the owner pays (TakeMoney) and the balance drops. At
	// the full count the line is suspended, the stage stopped (rate 0, its
	// timer restarted with nothing left) and the rest of the balance paid.
	// IsDifferent is set whenever a step was taken.
	void Update() override;

	// The stage's rate for the object in production: TimeToBuild / 54
	// frames, 1 .. 255 (1 without an object). Unsuspend inlines it.
	int GetBuildTimeFrames() const;

	// Not game functions: the saved-game image (see
	// AbstractClass::Pack_Image) with the stage, the queue's vector words
	// (its storage pointer's low 32 bits), the object's and the owner's
	// ids and the flags at their offsets. Unpack_Image takes back all but
	// the queue, which Load makes afresh.
	void Pack_Image(unsigned char * image) const override;
	void Unpack_Image(unsigned char const * image) override;

	// Every factory (YRpp FactoryClass::Array, 0xA83E30): the generated
	// FactoryClass_Array of game/initialvalues.h.
	static DynamicVectorClass<FactoryClass *> & Array; // 0xA83E30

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
