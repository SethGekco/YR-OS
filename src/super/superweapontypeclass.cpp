#include "super/superweapontypeclass.h"

#include "platform/stricmp.h"
#include "runtime/gamenew.h"
#include "types/technotypeclass.h"

DynamicVectorClass<SuperWeaponTypeClass *> SuperWeaponTypeClass::Array;      // 0xA8E330
SuperWeaponTypeClass **& SuperWeaponTypeClass::ArrayItems = Array.Items; // 0xA8E334
int & SuperWeaponTypeClass::ArrayCount = Array.Count;                    // 0xA8E340

#include <cstring>

// gamemd 0x6CE5B0 SuperWeaponTypeClass::SuperWeaponTypeClass(const char*)
SuperWeaponTypeClass::SuperWeaponTypeClass(char const * id)
	: AbstractTypeClass(id) // 0x410800
{
	WeaponType = nullptr;       // +0x9C
	RechargeVoice = -1;         // +0xA0
	ChargingVoice = -1;         // +0xA4
	ImpatientVoice = -1;        // +0xA8
	SuspendVoice = -1;          // +0xAC
	RechargeTime = 4500;        // +0xB0
	Type = -1;                  // +0xB4
	SidebarImage = nullptr;     // +0xB8
	Action = 0;                 // +0xBC
	SpecialSound = -1;          // +0xC0
	StartSound = -1;            // +0xC4
	AuxBuilding = nullptr;      // +0xC8
	SidebarImageFile[0] = '\0'; // +0xCC
	FlashSidebarTabFrames = -1; // +0xE8
	PreDependent = -1;          // +0xF0
	UseChargeDrain = false;     // +0xE5
	IsPowered = true;           // +0xE6
	DisableableFromShell = false; // +0xE7
	AIDefendAgainst = false;    // +0xEC
	PreClick = false;           // +0xED
	PostClick = false;          // +0xEE
	ShowTimer = false;          // +0xF4
	ManualControl = false;      // +0xF5
	Range = 0.0f;               // +0xF8
	LineMultiplier = 0;         // +0xFC
	Create_ID(); // 0x410230
	ArrayIndex = Array.Count; // +0x98, before the append
	// DynamicVectorClass::AddItem inlined (growth through slot 2).
	SuperWeaponTypeClass * const self = this;
	Array.AddItem(self);
	// Six dwords and a byte: ID's 25 bytes over SidebarImageFile and the
	// byte after it.
	std::memcpy(SidebarImageFile, ID, sizeof SidebarImageFile); // +0x24 -> +0xCC
	zero_E4 = static_cast<unsigned char>(ID[sizeof SidebarImageFile]);
}

// gamemd 0x6CEEB0 SuperWeaponTypeClass::FindFirstOfAction(int action)
// __fastcall static: the action arrives in ECX.
SuperWeaponTypeClass * SuperWeaponTypeClass::FindFirstOfAction(int action)
{
	for (int i = 0; i < ArrayCount; ++i) {
		if (ArrayItems[i]->Action == action) {
			return ArrayItems[i];
		}
	}
	return nullptr;
}

// gamemd 0x6CE7C0 SuperWeaponTypeClass::GetClassID(ClassID *) const
long SuperWeaponTypeClass::GetClassID(ClassID * id) const
{
	if (id == nullptr) {
		return static_cast<long>(0x80004003u);  // E_POINTER
	}
	// The four dwords 0x0CF2BCE7, 0x11D236E4, 0x6000D8B8, 0xED09C808.
	*id = ClassID{0x0CF2BCE7, 0x36E4, 0x11D2, {0xB8, 0xD8, 0x00, 0x60, 0x08, 0xC8, 0x09, 0xED}};
	return 0;
}

#include "runtime/vectorclass.h"

// The vector functions the executable holds for SuperWeaponTypeClass *: each
// is a template body of runtime/vectorclass.h again (tools/vectors.py compared
// its normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x4F0D90 VectorClass<SuperWeaponTypeClass *>::~VectorClass() (deleting)
// gamemd 0x4F0DE0 DynamicVectorClass<SuperWeaponTypeClass *>::~DynamicVectorClass() (deleting)
template VectorClass<SuperWeaponTypeClass *>::~VectorClass();
// gamemd 0x4EF020 VectorClass<SuperWeaponTypeClass *>::operator==(VectorClass<SuperWeaponTypeClass *> const &) const
template bool VectorClass<SuperWeaponTypeClass *>::operator==(VectorClass<SuperWeaponTypeClass *> const &) const;
// gamemd 0x4EF060 VectorClass<SuperWeaponTypeClass *>::SetCapacity(int, SuperWeaponTypeClass * *)
template bool VectorClass<SuperWeaponTypeClass *>::SetCapacity(int, SuperWeaponTypeClass * *);
// gamemd 0x4EF1A0 DynamicVectorClass<SuperWeaponTypeClass *>::SetCapacity(int, SuperWeaponTypeClass * *)
template bool DynamicVectorClass<SuperWeaponTypeClass *>::SetCapacity(int, SuperWeaponTypeClass * *);
// gamemd 0x4EF110 VectorClass<SuperWeaponTypeClass *>::Clear()
template void VectorClass<SuperWeaponTypeClass *>::Clear();
// gamemd 0x4E9140 DynamicVectorClass<SuperWeaponTypeClass *>::Clear()
template void DynamicVectorClass<SuperWeaponTypeClass *>::Clear();
// gamemd 0x4EF140 VectorClass<SuperWeaponTypeClass *>::FindItemIndex(SuperWeaponTypeClass * const &) const
template int VectorClass<SuperWeaponTypeClass *>::FindItemIndex(SuperWeaponTypeClass * const &) const;
// gamemd 0x4EF250 DynamicVectorClass<SuperWeaponTypeClass *>::FindItemIndex(SuperWeaponTypeClass * const &) const
template int DynamicVectorClass<SuperWeaponTypeClass *>::FindItemIndex(SuperWeaponTypeClass * const &) const;
// gamemd 0x4EF180 VectorClass<SuperWeaponTypeClass *>::GetItemIndex(SuperWeaponTypeClass * const *) const
// gamemd 0x4E9170 VectorClass<SuperWeaponTypeClass *>::GetItemIndex(SuperWeaponTypeClass * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<SuperWeaponTypeClass *>::GetItemIndex(SuperWeaponTypeClass * const *) const;
// gamemd 0x4E9190 VectorClass<SuperWeaponTypeClass *>::GetItem(int) const
template SuperWeaponTypeClass * VectorClass<SuperWeaponTypeClass *>::GetItem(int) const;

// gamemd 0x6CE8D0 SuperWeaponTypeClass::Save(IStream *, BOOL)
long SuperWeaponTypeClass::Save(IStream * stream, int clearDirty)
{
	long result = Internal_Save(stream, clearDirty); // 0x410320
	if (static_cast<int>(result) >= 0) {
		result = 0;
	}
	return result;
}

#include "runtime/crc.h"

// gamemd 0x6CE910 SuperWeaponTypeClass::ComputeCRC(CRCEngine &) const
void SuperWeaponTypeClass::ComputeCRC(CRCEngine & crc) const
{
	AbstractTypeClass::ComputeCRC(crc); // 0x410BE0
	crc(ArrayIndex);           // +0x98
	crc(Action);               // +0xBC
	crc(RechargeVoice);        // +0xA0
	crc(ChargingVoice);        // +0xA4
	crc(ImpatientVoice);       // +0xA8
	crc(SuspendVoice);         // +0xAC
	crc(IsPowered);            // +0xE6
	crc(DisableableFromShell); // +0xE7
	crc(PreClick);             // +0xED
	crc(PostClick);            // +0xEE
	crc(PreDependent);         // +0xF0
	crc(ShowTimer);            // +0xF4
	crc(RechargeTime);         // +0xB0
	crc(Type);                 // +0xB4
	crc(UseChargeDrain);       // +0xE5
	crc(ManualControl);        // +0xF5
}

// gamemd 0x6CEFE0 SuperWeaponTypeClass::~SuperWeaponTypeClass() (deleting)
SuperWeaponTypeClass::~SuperWeaponTypeClass()
{
	// The vtables first, then Array's slot 4 (FindItemIndex, an equality
	// scan from the first) and DynamicVectorClass::RemoveItem inlined: an
	// index past the count changes nothing.
	SuperWeaponTypeClass * const self = this;
	int index = Array.FindItemIndex(self); // 0xA8E330
	if (index != -1 && index < Array.Count) {
		--Array.Count;
		for (; index < Array.Count; ++index) {
			Array.Items[index] = Array.Items[index + 1];
		}
	}
	// Then AbstractTypeClass::~AbstractTypeClass (0x4109C0).
}

// gamemd 0x6CEEF0 SuperWeaponTypeClass::FindOrAllocate(char const *)
SuperWeaponTypeClass * SuperWeaponTypeClass::FindOrAllocate(char const * name)
{
	// The two names that mean no type: the strings at 0x817474 and
	// 0x817694.
	if (Platform_Stricmp("<none>", name) == 0 || Platform_Stricmp("none", name) == 0) {
		return nullptr;
	}
	for (int i = 0; i < Array.Count; ++i) { // 0xA8E340, read anew each time
		if (Platform_Stricmp(Array.Items[i]->ID, name) == 0) { // 0xA8E334; +0x24
			return Array.Items[i];
		}
	}
	return GameNew<SuperWeaponTypeClass>(name); // 0x100 bytes; 0x6CE5B0
}
