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

// gamemd 0x6CEE60 SuperWeaponTypeClass::FindIndex(char const *) (?)
int SuperWeaponTypeClass::FindIndex(char const * name)
{
	if (name != nullptr) {
		for (int i = 0; i < ArrayCount; ++i) { // 0xA8E340
			if (Platform_Stricmp(ArrayItems[i]->ID, name) == 0) { // 0xA8E334; +0x24; 0x7C8D20
				return i;
			}
		}
	}
	return -1;
}

#include "mix/mixfileclass.h"
#include "platform/com.h"
#include "swizzle/swizzlemanagerclass.h"
#include "trigger/triggerimage.h"

// gamemd 0x6CE800 SuperWeaponTypeClass::Load(IStream *)
long SuperWeaponTypeClass::Load(IStream * stream)
{
	long const result = Internal_Load(stream); // 0x410380
	if (static_cast<int>(result) < 0) {
		return result;
	}
	// The no-init constructor in place: AbstractTypeClass's (0x410960),
	// the sidebar image forgotten, then the four vtable words.
	ConstructNoInit();
	SidebarImage = nullptr; // +0xB8
	SwizzleManagerClass & swizzle = SwizzleManagerClass::Instance; // 0xB0C110; 0x6CF240
	swizzle.Swizzle(reinterpret_cast<void **>(&WeaponType));  // +0x9C
	swizzle.Swizzle(reinterpret_cast<void **>(&AuxBuilding)); // +0xC8
	// _makepath(name, null, null, SidebarImageFile, ".SHP") (0x7C9FF0,
	// 0x81834C): the file name (its 24 bytes end at zero_E4) and the
	// extension.
	char name[0x204] = {};
	std::size_t length = 0;
	while (length < sizeof SidebarImageFile && SidebarImageFile[length] != '\0') { // +0xCC
		++length;
	}
	std::memcpy(name, SidebarImageFile, length);
	std::strcpy(name + length, ".SHP");
	SidebarImage = static_cast<SHPStruct *>(MixFileClass::Retrieve(name, false)); // 0x5B40B0
	if (SidebarImage == nullptr) {
		SidebarImage = static_cast<SHPStruct *>(MixFileClass::Retrieve("XXICON.SHP", false)); // 0x8204FC
	}
	return 0;
}

void SuperWeaponTypeClass::Pack_Image(unsigned char * image) const
{
	using namespace TriggerImage;
	AbstractTypeClass::Pack_Image(image);
	Put32(image, 0x98, static_cast<unsigned>(ArrayIndex));
	Put32(image, 0x9C, IdOf(WeaponType));
	Put32(image, 0xA0, static_cast<unsigned>(RechargeVoice));
	Put32(image, 0xA4, static_cast<unsigned>(ChargingVoice));
	Put32(image, 0xA8, static_cast<unsigned>(ImpatientVoice));
	Put32(image, 0xAC, static_cast<unsigned>(SuspendVoice));
	Put32(image, 0xB0, static_cast<unsigned>(RechargeTime));
	Put32(image, 0xB4, static_cast<unsigned>(Type));
	Put32(image, 0xB8, IdOf(SidebarImage));
	Put32(image, 0xBC, static_cast<unsigned>(Action));
	Put32(image, 0xC0, static_cast<unsigned>(SpecialSound));
	Put32(image, 0xC4, static_cast<unsigned>(StartSound));
	Put32(image, 0xC8, IdOf(AuxBuilding));
	std::memcpy(image + 0xCC, SidebarImageFile, sizeof SidebarImageFile);
	image[0xE4] = zero_E4;
	image[0xE5] = UseChargeDrain ? 1 : 0;
	image[0xE6] = IsPowered ? 1 : 0;
	image[0xE7] = DisableableFromShell ? 1 : 0;
	Put32(image, 0xE8, static_cast<unsigned>(FlashSidebarTabFrames));
	image[0xEC] = AIDefendAgainst ? 1 : 0;
	image[0xED] = PreClick ? 1 : 0;
	image[0xEE] = PostClick ? 1 : 0;
	Put32(image, 0xF0, static_cast<unsigned>(PreDependent));
	image[0xF4] = ShowTimer ? 1 : 0;
	image[0xF5] = ManualControl ? 1 : 0;
	std::memcpy(image + 0xF8, &Range, 4);
	Put32(image, 0xFC, static_cast<unsigned>(LineMultiplier));
}

void SuperWeaponTypeClass::Unpack_Image(unsigned char const * image)
{
	using namespace TriggerImage;
	AbstractTypeClass::Unpack_Image(image);
	ArrayIndex = static_cast<int>(Get32(image, 0x98));
	WeaponType = FromId<WeaponTypeClass>(Get32(image, 0x9C));
	RechargeVoice = static_cast<int>(Get32(image, 0xA0));
	ChargingVoice = static_cast<int>(Get32(image, 0xA4));
	ImpatientVoice = static_cast<int>(Get32(image, 0xA8));
	SuspendVoice = static_cast<int>(Get32(image, 0xAC));
	RechargeTime = static_cast<int>(Get32(image, 0xB0));
	Type = static_cast<int>(Get32(image, 0xB4));
	SidebarImage = FromId<SHPStruct>(Get32(image, 0xB8)); // the saving process's; Load replaces it
	Action = static_cast<int>(Get32(image, 0xBC));
	SpecialSound = static_cast<int>(Get32(image, 0xC0));
	StartSound = static_cast<int>(Get32(image, 0xC4));
	AuxBuilding = FromId<BuildingTypeClass>(Get32(image, 0xC8));
	std::memcpy(SidebarImageFile, image + 0xCC, sizeof SidebarImageFile);
	zero_E4 = image[0xE4];
	UseChargeDrain = image[0xE5] != 0;
	IsPowered = image[0xE6] != 0;
	DisableableFromShell = image[0xE7] != 0;
	FlashSidebarTabFrames = static_cast<int>(Get32(image, 0xE8));
	AIDefendAgainst = image[0xEC] != 0;
	PreClick = image[0xED] != 0;
	PostClick = image[0xEE] != 0;
	PreDependent = static_cast<int>(Get32(image, 0xF0));
	ShowTimer = image[0xF4] != 0;
	ManualControl = image[0xF5] != 0;
	std::memcpy(&Range, image + 0xF8, 4);
	LineMultiplier = static_cast<int>(Get32(image, 0xFC));
}
