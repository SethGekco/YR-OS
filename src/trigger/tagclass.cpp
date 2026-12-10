#include "trigger/tagclass.h"

#include "types/technotypeclass.h"

#include "trigger/triggerclass.h"
#include "trigger/triggertypeclass.h"

#include "object/pointerexpirednotification.h"
#include "runtime/crc.h"
#include "runtime/fixes.h"
#include "trigger/tagtypeclass.h"

#include <new>

// gamemd 0x6E4D60 TagClass::Array initializer (?)
// gamemd 0x6E4DA0 TagClass::Array exit routine (?)
DynamicVectorClass<TagClass *> TagClass::Array;
TagClass **& TagClass::ArrayItems = TagClass::Array.Items;
int & TagClass::ArrayCount = TagClass::Array.Count;

// gamemd 0x6E4DE0 TagClass::TagClass(TagTypeClass*)
TagClass::TagClass(TagTypeClass * type)
	: AbstractClass()
	, Type(type)
{
	FirstTrigger = nullptr;
	InstanceCount = 0;
	// The zero cell at 0xB0E700 (its initializer is 0x6E4CF0).
	DefaultCoords = CellStruct{0, 0};
	Destroyed = false;
	IsExecuting = false;
	// The three appends are DynamicVectorClass::AddItem inlined.
	Array.AddItem(this);
	PointerExpiredNotification::NotifyInvalidType.Array.AddItem(this);
	PointerExpiredNotification::NotifyInvalidTrigger.Array.AddItem(this);
	if (type != nullptr) {
		for (TriggerTypeClass * triggerType = type->FirstTrigger; triggerType != nullptr;
			triggerType = triggerType->NextTrigger) {
			// operator new(0x48); a failed allocation is written through in
			// the original.
			TriggerClass * const trigger = new TriggerClass(triggerType);
			trigger->NextTrigger = FirstTrigger;
			FirstTrigger = trigger;
		}
	}
}

// gamemd 0x6E5380 TagClass::ContainsTrigger(TriggerClass const * trigger) const
bool TagClass::ContainsTrigger(TriggerClass const * trigger) const
{
	for (TriggerClass const * link = FirstTrigger; link != nullptr; link = link->NextTrigger) {
		if (link == trigger) {
			return true;
		}
	}
	return false;
}

// gamemd 0x6E57C0 TagClass::ShouldReplace() const
bool TagClass::ShouldReplace() const
{
	for (TriggerClass const * link = FirstTrigger; link != nullptr; link = link->NextTrigger) {
		if (link->Type->MustTransfer) {
			return true;
		}
	}
	return false;
}

// gamemd 0x6E5850 TagClass::IsOnlyInstanceOfType() const
bool TagClass::IsOnlyInstanceOfType() const
{
	for (int i = 0; i < ArrayCount; ++i) {
		TagClass const * other = ArrayItems[i];
		if (other != this && other->Type == Type) {
			return false;
		}
	}
	return true;
}

#include "trigger/destroyedobjects.h"

// gamemd 0x6E55C0 TagClass::AddTrigger(TriggerClass *)
void TagClass::AddTrigger(TriggerClass * trigger)
{
	if (trigger == nullptr) {
		// Modelling: the executable writes the chain head into a null
		// trigger (a fault), but nothing in it calls 0x6E55C0, so no mod
		// reaches the null; here it is ignored.
		return;
	}
	trigger->NextTrigger = FirstTrigger;
	FirstTrigger = trigger;
}

// gamemd 0x6E55D0 TagClass::RemoveTrigger(TriggerClass *)
bool TagClass::RemoveTrigger(TriggerClass * trigger)
{
	if (trigger == nullptr) {
		return false;
	}
	if (FirstTrigger == trigger) {
		FirstTrigger = trigger->NextTrigger;
		return true;
	}
	for (TriggerClass * link = FirstTrigger; link != nullptr; link = link->NextTrigger) {
		if (link->NextTrigger == trigger) {
			link->NextTrigger = trigger->NextTrigger;
			return true;
		}
	}
	return false;
}

// gamemd 0x6E5230 TagClass::Destroy()
void TagClass::Destroy()
{
	Destroyed = true;
	// The inlined DynamicVectorClass::AddItem, as TriggerClass::Destroy.
	DestroyedObjects.AddItem(this);
}

// gamemd 0x6E5290 TagClass::IsDestroyed() const (?)
bool TagClass::IsDestroyed() const
{
	return Destroyed; // +0x34
}

// The four questions below ask the tag's TYPE (TagTypeClass 0x6E6280,
// 0x6E6250, 0x6E62B0, 0x6E6220: its chain of trigger types), never the
// tag's own triggers: FirstTrigger is not read.
// gamemd 0x6E5300 TagClass::HasCrossesVerticalLineEvent()
bool TagClass::HasCrossesVerticalLineEvent() const
{
	return Type != nullptr && Type->HasCrossesVerticalLineEvent(); // +0x24; 0x6E6280
}

// gamemd 0x6E5320 TagClass::HasCrossesHorizontalLineEvent()
bool TagClass::HasCrossesHorizontalLineEvent() const
{
	return Type != nullptr && Type->HasCrossesHorizontalLineEvent(); // +0x24; 0x6E6250
}

// gamemd 0x6E5340 TagClass::HasZoneEntryByEvent()
bool TagClass::HasZoneEntryByEvent() const
{
	return Type != nullptr && Type->HasZoneEntryByEvent(); // +0x24; 0x6E62B0
}

// gamemd 0x6E5360 TagClass::HasAllowWinAction()
bool TagClass::HasAllowWinAction() const
{
	return Type != nullptr && Type->HasAllowWinAction(); // +0x24; 0x6E6220
}

// gamemd 0x6E55A0 TagClass::GlobalChanged(int)
// From the disassembly: the call's `this` is FirstTrigger (Ghidra passes
// the tag through).
void TagClass::GlobalChanged(int variable)
{
	if (FirstTrigger != nullptr) {
		FirstTrigger->NotifyGlobalChanged(variable);
	}
}

// gamemd 0x6E55B0 TagClass::LocalChanged(int)
void TagClass::LocalChanged(int variable)
{
	if (FirstTrigger != nullptr) {
		FirstTrigger->NotifyLocalChanged(variable);
	}
}

// gamemd 0x6E57F0 TagClass::NotifyGlobalChanged(int)
// From the disassembly: every array entry's FirstTrigger gets the call.
void TagClass::NotifyGlobalChanged(int variable)
{
	for (int i = 0; i < ArrayCount; ++i) {
		ArrayItems[i]->GlobalChanged(variable);
	}
}

// gamemd 0x6E5820 TagClass::NotifyLocalChanged(int)
void TagClass::NotifyLocalChanged(int variable)
{
	for (int i = 0; i < ArrayCount; ++i) {
		ArrayItems[i]->LocalChanged(variable);
	}
}

// gamemd 0x6E56A0 TagClass::GetClassID(ClassID *) const
long OPENYR_SYSTEM_CALL TagClass::GetClassID(ClassID * id) const
{
	if (id == nullptr) {
		return static_cast<long>(0x80004003u);  // E_POINTER
	}
	// The four dwords 0x54F6E432, 0x11D209ED, 0x6000A5AC, 0xB55B0508.
	*id = ClassID{0x54F6E432, 0x09ED, 0x11D2, {0xAC, 0xA5, 0x00, 0x60, 0x08, 0x05, 0x5B, 0xB5}};
	return 0;
}

// gamemd 0x6E52A0 TagClass::GetInstance(TagTypeClass*)
// A null type is not refused here (TriggerClass::GetInstance refuses it): a
// tag whose Type is null answers, else a tag is built from the null type.
TagClass * TagClass::GetInstance(TagTypeClass * type)
{
	for (int i = 0; i < ArrayCount; ++i) {
		if (ArrayItems[i]->Type == type) {
			return ArrayItems[i];
		}
	}
	// operator new (0x7C8E17) of 0x38 bytes: null when it fails.
	return new (std::nothrow) TagClass(type);
}

// gamemd 0x6E5610 TagClass::PointerExpired(AbstractClass *, bool)
void TagClass::PointerExpired(AbstractClass * object, bool removed)
{
	(void)removed;
	if (static_cast<AbstractClass *>(Type) == object) {
		Type = nullptr;
	}
	// Also for a null object and no trigger: the comparison holds, and the
	// next link is read through the null trigger.
	bool expired = static_cast<AbstractClass *>(FirstTrigger) == object;
	if constexpr (Fixes::Enabled) {
		// FIX TagExpiredNoTrigger: the executable reads the next link
		// through a null first trigger when the object is null as well (a
		// fault); this leaves the empty chain alone.
		expired = expired && FirstTrigger != nullptr;
	}
	if (expired) {
		FirstTrigger = FirstTrigger->NextTrigger;
	}
	if (Type != nullptr) {
		return;
	}
	Destroyed = true;
	// The inlined DynamicVectorClass::AddItem, as Destroy.
	DestroyedObjects.AddItem(this);
}

// gamemd 0x6E56E0 TagClass::ComputeCRC(CRCEngine &) const
void TagClass::ComputeCRC(CRCEngine & crc) const
{
	AbstractClass::ComputeCRC(crc);
	// FIX TagCRCNoType: the executable reads the type's id unchecked, so a
	// tag without a type reads through null (a fault); this leaves its id
	// out.
	if (!Fixes::Enabled || Type != nullptr) {
		crc(Type->Fetch_ID());
	}
	if (FirstTrigger != nullptr) {
		crc(FirstTrigger->Fetch_ID());
	}
	crc(Destroyed);
}

#include "game/globals.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "layer/logicclass.h"
#include "map/mapclass.h"

namespace {

// The tag destructor's adjustment of a walk index over `tags`: when the
// tag's first position (-1 when it is not listed) is not past the index,
// the index steps back; an index that went below 0 over an empty list is
// put back to 0.
void PullWalkBack(int & walkIndex, DynamicVectorClass<TagClass *> const & tags, TagClass const * tag)
{
	int position = -1;
	for (int i = 0; i < tags.Count; ++i) {
		if (tags.Items[i] == tag) {
			position = i;
			break;
		}
	}
	if (position <= walkIndex) {
		--walkIndex;
		if (walkIndex < 0 && tags.Count == 0) {
			walkIndex = 0;
		}
	}
}

// DynamicVectorClass::Remove in place: the first equal entry leaves.
template<class T, class U>
void RemoveFrom(DynamicVectorClass<T *> & list, U * item)
{
	int const index = list.FindItemIndex(item);
	if (index != -1) {
		list.RemoveItem(index);
	}
}

} // namespace

// The destructor and its deleting form (vtable slot 8).
// gamemd 0x6E4F60 TagClass::~TagClass()
// gamemd 0x6E58B0 TagClass::~TagClass()
TagClass::~TagClass()
{
	AbstractClass::AnnounceExpiredPointer(this, true);
	if (Game::IsActive) {
		// Quirk: the announcement above already took the tag out of
		// LogicTags and MapTags, so its position is -1 here and the walk
		// index steps back whenever the type's flag is set, wherever the
		// tag stood.
		if (Game::ScenarioStarted && Type != nullptr && (Type->GetFlags() & 0x10) != 0) {
			PullWalkBack(LogicClass::LogicTagIndex, LogicClass::LogicTags, this);
		}
		if (Game::ScenarioStarted && Type != nullptr && (Type->GetFlags() & 4) != 0) {
			PullWalkBack(MapClass::MapTagIndex, MapClass::MapTags, this);
		}
		// FIX TagDestroyWinBlock: the executable asks the tag's type
		// without testing it (a tag without a type but with a housed
		// trigger reads through null) and writes through the house it
		// looks up without testing that either (a trigger house with no
		// house of that country in the game), both faults; this does
		// nothing without either.
		if (Game::ScenarioStarted && FirstTrigger != nullptr && FirstTrigger->Type != nullptr
			&& FirstTrigger->Type->House != nullptr && (!Fixes::Enabled || Type != nullptr)
			&& Type->HasAllowWinAction()) { // 0x6E6220
			HouseClass * const house = HouseClass::FindByCountryIndex(FirstTrigger->Type->House->ArrayIndex); // 0x502D30
			if (!Fixes::Enabled || house != nullptr) {
				if (house->AllowWinBlocks != 0) {
					--house->AllowWinBlocks;
				}
				// The timer's clock word gets an uninitialized stack word;
				// it is left alone (it carries no data).
				house->BorrowedTime.StartTime = Unsorted::CurrentFrame;
				house->BorrowedTime.TimeLeft = 60;
			}
		}
	}
	// The chain's triggers are queued for deletion (AddItem in place).
	for (TriggerClass * trigger = FirstTrigger; trigger != nullptr; trigger = trigger->NextTrigger) {
		DestroyedObjects.AddItem(trigger);
	}
	RemoveFrom(PointerExpiredNotification::NotifyInvalidType.Array, this);
	RemoveFrom(PointerExpiredNotification::NotifyInvalidTrigger.Array, this);
	RemoveFrom(Array, this);
	AbstractClass::AnnounceExpiredPointer(this, true);
}

// gamemd 0x6E5570 TagClass::DeleteAll()
void TagClass::DeleteAll()
{
	while (Array.Count > 0) {
		TagClass * const first = Array.Items[0];
		if constexpr (Fixes::Enabled) {
			// FIX TagDeleteAllNullEntry: the executable never gets past a
			// null first entry (it tests the same entry forever: a hang);
			// this ends the walk.
			if (first == nullptr) {
				return;
			}
		}
		if (first != nullptr) {
			delete first;
		}
	}
}

#include "runtime/vectorclass.h"

// The vector functions the executable holds for TagClass *: each is a template
// body of runtime/vectorclass.h again (tools/vectors.py compared its
// normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x4EF4E0 VectorClass<TagClass *>::~VectorClass() (deleting)
// gamemd 0x4EF530 DynamicVectorClass<TagClass *>::~DynamicVectorClass() (deleting)
template VectorClass<TagClass *>::~VectorClass();
// gamemd 0x4E9200 VectorClass<TagClass *>::operator==(VectorClass<TagClass *> const &) const
template bool VectorClass<TagClass *>::operator==(VectorClass<TagClass *> const &) const;
// gamemd 0x4E9240 VectorClass<TagClass *>::SetCapacity(int, TagClass * *)
template bool VectorClass<TagClass *>::SetCapacity(int, TagClass * *);
// gamemd 0x4E9380 DynamicVectorClass<TagClass *>::SetCapacity(int, TagClass * *)
template bool DynamicVectorClass<TagClass *>::SetCapacity(int, TagClass * *);
// gamemd 0x4E92F0 VectorClass<TagClass *>::Clear()
template void VectorClass<TagClass *>::Clear();
// gamemd 0x4E8290 DynamicVectorClass<TagClass *>::Clear()
template void DynamicVectorClass<TagClass *>::Clear();
// gamemd 0x4E9320 VectorClass<TagClass *>::FindItemIndex(TagClass * const &) const
template int VectorClass<TagClass *>::FindItemIndex(TagClass * const &) const;
// gamemd 0x4E9430 DynamicVectorClass<TagClass *>::FindItemIndex(TagClass * const &) const
template int DynamicVectorClass<TagClass *>::FindItemIndex(TagClass * const &) const;
// gamemd 0x4E9360 VectorClass<TagClass *>::GetItemIndex(TagClass * const *) const
// gamemd 0x4E82C0 VectorClass<TagClass *>::GetItemIndex(TagClass * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<TagClass *>::GetItemIndex(TagClass * const *) const;
// gamemd 0x4E82E0 VectorClass<TagClass *>::GetItem(int) const
template TagClass * VectorClass<TagClass *>::GetItem(int) const;

#include "cell/cellclass.h"
#include "game/initialvalues.h"
#include "object/objectclass.h"

// gamemd 0x6E53A0 TagClass::RaiseEvent(TriggerEvent, ObjectClass *, CellStruct, bool, TechnoClass *)
bool TagClass::RaiseEvent(int event, ObjectClass * object, CellStruct cell, bool forceFire, TechnoClass * source)
{
	if (Unsorted::ArmageddonMode || IsExecuting || Destroyed) { // 0xA8ED6B; +0x35, +0x34
		return false;
	}
	if (Type == nullptr) { // +0x24
		return false;
	}
	bool fired = false;
	bool destroyed = false;
	bool letGo = false;
	IsExecuting = true;
	// The next trigger is read after the current one was handled (a
	// destroyed trigger is only flagged, not freed, here).
	for (TriggerClass * trigger = FirstTrigger; trigger != nullptr; trigger = trigger->NextTrigger) { // +0x28
		if (!trigger->RegisterEvent(event, object, forceFire, Type->Persistence == 2, source)) { // +0x9C
			continue;
		}
		switch (Type->Persistence) {
		case 0: // volatile
			trigger->FireActions(object, cell);
			trigger->Destroy();
			fired = true;
			destroyed = true;
			letGo = true;
			break;
		case 1: // semi-persistent: only the last instance fires
			if (InstanceCount == 1) { // +0x2C
				trigger->FireActions(object, cell);
				trigger->Destroy();
				destroyed = true;
				fired = true;
			} else {
				letGo = true;
			}
			break;
		case 2: // persistent
			trigger->FireActions(object, cell);
			fired = true;
			break;
		default:
			break;
		}
	}
	IsExecuting = false;

	if (letGo) {
		if (object != nullptr && object->AttachedTag == this) { // +0x34
			object->AttachTrigger(nullptr);
		}
		// Any cell but the zero cell (the CellStruct at 0xB0E700).
		if (cell.X != InitialValues::g_b0e700 || cell.Y != InitialValues::g_b0e702) {
			MapClass::Instance.GetCellAt(cell)->ReplaceTag(nullptr);
		}
	}
	if (destroyed) {
		AbstractClass::AnnounceExpiredPointer(this, true);
		DestroyedObjects.AddItem(this); // 0xB0F698: the vector's own growth rule, inlined
	}
	return fired;
}

// gamemd 0x6E57A0 TagClass::Save(IStream *, BOOL)
long OPENYR_SYSTEM_CALL TagClass::Save(IStream * stream, int clearDirty)
{
	long result = Internal_Save(stream, clearDirty); // 0x410320
	if (static_cast<int>(result) >= 0) {
		result = 0;
	}
	return result;
}

#include "swizzle/swizzlemanagerclass.h"
#include "trigger/triggerimage.h"

void TagClass::Pack_Image(unsigned char * image) const
{
	using namespace TriggerImage;
	AbstractClass::Pack_Image(image);
	Put32(image, 0x24, IdOf(Type));
	Put32(image, 0x28, IdOf(FirstTrigger));
	Put32(image, 0x2C, static_cast<unsigned>(InstanceCount));
	Put16(image, 0x30, static_cast<unsigned short>(DefaultCoords.X));
	Put16(image, 0x32, static_cast<unsigned short>(DefaultCoords.Y));
	image[0x34] = Destroyed ? 1 : 0;
	image[0x35] = IsExecuting ? 1 : 0;
}

void TagClass::Unpack_Image(unsigned char const * image)
{
	using namespace TriggerImage;
	AbstractClass::Unpack_Image(image);
	Type = FromId<TagTypeClass>(Get32(image, 0x24));
	FirstTrigger = FromId<TriggerClass>(Get32(image, 0x28));
	InstanceCount = static_cast<int>(Get32(image, 0x2C));
	DefaultCoords.X = static_cast<short>(Get16(image, 0x30));
	DefaultCoords.Y = static_cast<short>(Get16(image, 0x32));
	Destroyed = image[0x34] != 0;
	IsExecuting = image[0x35] != 0;
}

// gamemd 0x6E5730 TagClass::Load(IStream *)
long OPENYR_SYSTEM_CALL TagClass::Load(IStream * stream)
{
	long const result = Internal_Load(stream); // 0x410380
	if (static_cast<int>(result) < 0) {
		return result;
	}
	// The no-init constructor (0x4101C0) and the vtables again: the
	// language's part.
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&Type));         // +0x24
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&FirstTrigger)); // +0x28
	return 0;
}

// gamemd 0x6E52F0 TagClass::GetDefaultCoords(CellStruct *) const (?)
CellStruct * TagClass::GetDefaultCoords(CellStruct * result) const
{
	*result = DefaultCoords; // +0x30
	return result;
}

// gamemd 0x6E5560 TagClass::SetDefaultCoords(CellStruct) (?)
void TagClass::SetDefaultCoords(CellStruct cell)
{
	DefaultCoords = cell; // +0x30
}
