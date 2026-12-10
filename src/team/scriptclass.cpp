#include "team/scriptclass.h"

#include "runtime/crc.h"
#include "types/technotypeclass.h"

// gamemd 0x691500 ScriptClass::GetCurrentAction(ScriptActionNode * buffer) const
void ScriptClass::GetCurrentAction(ScriptActionNode * buffer) const
{
	int mission = CurrentMission;
	if (mission == -1) {
		buffer->Action = -1;
		buffer->Argument = 0;
		return;
	}
	// Unchecked index, as in the original.
	*buffer = Type->ScriptActions[mission];
}

// gamemd 0x691540 ScriptClass::GetNextAction(ScriptActionNode * buffer) const
void ScriptClass::GetNextAction(ScriptActionNode * buffer) const
{
	int next = CurrentMission + 1;
	if (Type->ActionsCount <= next) {
		buffer->Action = -1;
		buffer->Argument = 0;
		return;
	}
	// A negative CurrentMission below -1 indexes before the table in the
	// original; nothing checks it.
	*buffer = Type->ScriptActions[next];
}

// gamemd 0x691590 ScriptClass::ClearMission()
bool ScriptClass::ClearMission()
{
	CurrentMission = -1;
	return true;
}

// gamemd 0x6915A0 ScriptClass::SetMission(int mission)
bool ScriptClass::SetMission(int mission)
{
	CurrentMission = mission;
	return true;
}

// gamemd 0x6915B0 ScriptClass::HasNextMission()
bool ScriptClass::HasNextMission()
{
	// Quirk: advances the mission as a side effect, and compares unsigned.
	unsigned next = static_cast<unsigned>(CurrentMission) + 1;
	CurrentMission = static_cast<int>(next);
	return next < static_cast<unsigned>(Type->ActionsCount);
}

// gamemd 0x6915D0 ScriptClass::IsOnAction() const (?)
bool ScriptClass::IsOnAction() const
{
	return static_cast<unsigned>(CurrentMission) < static_cast<unsigned>(Type->ActionsCount);
}

// gamemd 0x40E770 ScriptClass::Array initializer (?)
// gamemd 0x40E7B0 ScriptClass::Array exit routine (?)
DynamicVectorClass<ScriptClass *> ScriptClass::Array;

// gamemd 0x6913C0 ScriptClass::ScriptClass(ScriptTypeClass*)
ScriptClass::ScriptClass(ScriptTypeClass * type)
	: AbstractClass()
	, Type(type)
{
	unknown_28 = 0;
	CurrentMission = -1;
	// The original stores the four vtable pointers and appends to Array
	// with DynamicVectorClass::AddItem inlined.
	Array.AddItem(this);
}

// gamemd 0x6915F0 ScriptClass::GetClassID(ClassID *) const
long OPENYR_SYSTEM_CALL ScriptClass::GetClassID(ClassID * id) const
{
	if (id == nullptr) {
		return static_cast<long>(0x80004003u);  // E_POINTER
	}
	// The four dwords 0x42F3A646, 0x11D20789, 0x6000A5AC, 0xB55B0508.
	*id = ClassID{0x42F3A646, 0x0789, 0x11D2, {0xAC, 0xA5, 0x00, 0x60, 0x08, 0x05, 0x5B, 0xB5}};
	return 0;
}

// gamemd 0x6914E0 ScriptClass::ComputeCRC(CRCEngine &) const
void ScriptClass::ComputeCRC(CRCEngine & crc) const
{
	AbstractClass::ComputeCRC(crc);
	crc(CurrentMission);
}

#include "runtime/vectorclass.h"

// The vector functions the executable holds for ScriptClass *: each is a
// template body of runtime/vectorclass.h again (tools/vectors.py compared its
// normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x40EAB0 VectorClass<ScriptClass *>::~VectorClass() (deleting)
// gamemd 0x40EB00 DynamicVectorClass<ScriptClass *>::~DynamicVectorClass() (deleting)
template VectorClass<ScriptClass *>::~VectorClass();
// gamemd 0x40E850 VectorClass<ScriptClass *>::operator==(VectorClass<ScriptClass *> const &) const
template bool VectorClass<ScriptClass *>::operator==(VectorClass<ScriptClass *> const &) const;
// gamemd 0x40E890 VectorClass<ScriptClass *>::SetCapacity(int, ScriptClass * *)
template bool VectorClass<ScriptClass *>::SetCapacity(int, ScriptClass * *);
// gamemd 0x40E9D0 DynamicVectorClass<ScriptClass *>::SetCapacity(int, ScriptClass * *)
template bool DynamicVectorClass<ScriptClass *>::SetCapacity(int, ScriptClass * *);
// gamemd 0x40E940 VectorClass<ScriptClass *>::Clear()
template void VectorClass<ScriptClass *>::Clear();
// gamemd 0x40E7F0 DynamicVectorClass<ScriptClass *>::Clear()
template void DynamicVectorClass<ScriptClass *>::Clear();
// gamemd 0x40E970 VectorClass<ScriptClass *>::FindItemIndex(ScriptClass * const &) const
template int VectorClass<ScriptClass *>::FindItemIndex(ScriptClass * const &) const;
// gamemd 0x40EA80 DynamicVectorClass<ScriptClass *>::FindItemIndex(ScriptClass * const &) const
template int DynamicVectorClass<ScriptClass *>::FindItemIndex(ScriptClass * const &) const;
// gamemd 0x40E9B0 VectorClass<ScriptClass *>::GetItemIndex(ScriptClass * const *) const
// gamemd 0x40E820 VectorClass<ScriptClass *>::GetItemIndex(ScriptClass * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<ScriptClass *>::GetItemIndex(ScriptClass * const *) const;
// gamemd 0x40E840 VectorClass<ScriptClass *>::GetItem(int) const
template ScriptClass * VectorClass<ScriptClass *>::GetItem(int) const;

// gamemd 0x691690 ScriptClass::Save(IStream *, BOOL)
long OPENYR_SYSTEM_CALL ScriptClass::Save(IStream * stream, int clearDirty)
{
	long result = Internal_Save(stream, clearDirty); // 0x410320
	if (static_cast<int>(result) >= 0) {
		result = 0;
	}
	return result;
}

#include "swizzle/swizzlemanagerclass.h"
#include "trigger/triggerimage.h"

// gamemd 0x691630 ScriptClass::Load(IStream *)
long OPENYR_SYSTEM_CALL ScriptClass::Load(IStream * stream)
{
	long const result = Internal_Load(stream); // 0x410380
	if (static_cast<int>(result) < 0) {
		return result;
	}
	// The no-init constructor (0x4101C0) runs in place here and the
	// vtables are stored again: the language's part.
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&Type)); // +0x24; 0x6CF240 on 0xB0C110
	return 0;
}

// gamemd 0x691460 ScriptClass::~ScriptClass()
// gamemd 0x691EE0 ScriptClass::~ScriptClass() (deleting)
ScriptClass::~ScriptClass()
{
	AbstractClass::AnnounceExpiredPointer(this, true); // 0x7258D0
	// DynamicVectorClass::RemoveItem inlined after the search (slot 4).
	ScriptClass * const self = this;
	int const index = Array.FindItemIndex(self); // 0x8872B0
	if (index != -1 && index < Array.Count) {
		Array.RemoveItem(index);
	}
	// AbstractClass's destructor (0x4101F0) follows.
}

void ScriptClass::Pack_Image(unsigned char * image) const
{
	using namespace TriggerImage;
	AbstractClass::Pack_Image(image);
	Put32(image, 0x24, IdOf(Type));
	Put32(image, 0x28, static_cast<unsigned>(unknown_28));
	Put32(image, 0x2C, static_cast<unsigned>(CurrentMission));
}

void ScriptClass::Unpack_Image(unsigned char const * image)
{
	using namespace TriggerImage;
	AbstractClass::Unpack_Image(image);
	Type = FromId<ScriptTypeClass>(Get32(image, 0x24));
	unknown_28 = static_cast<int>(Get32(image, 0x28));
	CurrentMission = static_cast<int>(Get32(image, 0x2C));
}
