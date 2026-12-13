#include "library/library.h"
#include "super/superweapontypeclass.h"

#include "platform/stricmp.h"
#include "runtime/gamenew.h"
#include "saveload/classids.h"
#include "types/technotypeclass.h"

// gamemd 0x4E7860 SuperWeaponTypeClass::Array initializer (?)
// gamemd 0x4E78A0 SuperWeaponTypeClass::Array exit routine (?)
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
long OPENYR_SYSTEM_CALL SuperWeaponTypeClass::GetClassID(ClassID * id) const
{
	if (id == nullptr) {
		return static_cast<long>(0x80004003u);  // E_POINTER
	}
	// The four dwords 0x0CF2BCE7, 0x11D236E4, 0x6000D8B8, 0xED09C808.
	*id = ClassIds::SuperWeaponType;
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
long OPENYR_SYSTEM_CALL SuperWeaponTypeClass::Save(IStream * stream, int clearDirty)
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

// gamemd 0x6CE700 SuperWeaponTypeClass::SuperWeaponTypeClass(NoInit)
// (?) no caller in the executable: Load holds the same code in line.
void SuperWeaponTypeClass::ConstructNoInit()
{
	AbstractTypeClass::ConstructNoInit(); // 0x410960
	SidebarImage = nullptr;               // +0xB8
	// The four vtable words (0x7F4090, 0x7F4074, 0x7F406C, 0x7F4064) are
	// the language's part.
}

// gamemd 0x6CEFE0 SuperWeaponTypeClass::~SuperWeaponTypeClass() (deleting)
// gamemd 0x6CE740 SuperWeaponTypeClass::~SuperWeaponTypeClass()
// gamemd 0x6CE7B0 SuperWeaponTypeClass::~SuperWeaponTypeClass() (no function starts there: part of 0x6CE740)
// (0x6CE740 is the plain body the deleting one holds in line. Its last
// two bytes, 0x6CE7B0, are a ledger row of their own: a split, not a
// function.)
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

namespace {

// The sidebar shape the file name names, as Load and LoadFromINI find it:
// _makepath(name, null, null, file, ".SHP") (0x7C9FF0, 0x81834C), the
// file name (its 24 bytes end at zero_E4) and the extension; the shape
// (MixFileClass::Retrieve), or XXICON.SHP when there is none.
SHPStruct * Sidebar_Shape(char const (&file)[0x18])
{
	char name[0x204] = {};
	std::size_t length = 0;
	while (length < sizeof file && file[length] != '\0') {
		++length;
	}
	std::memcpy(name, file, length);
	std::strcpy(name + length, ".SHP");
	SHPStruct * shape = static_cast<SHPStruct *>(MixFileClass::Retrieve(name, false)); // 0x5B40B0
	if (shape == nullptr) {
		shape = static_cast<SHPStruct *>(MixFileClass::Retrieve("XXICON.SHP", false)); // 0x8204FC
	}
	return shape;
}

} // namespace

// gamemd 0x6CE800 SuperWeaponTypeClass::Load(IStream *)
long OPENYR_SYSTEM_CALL SuperWeaponTypeClass::Load(IStream * stream)
{
	long const result = Internal_Load(stream); // 0x410380
	if (static_cast<int>(result) < 0) {
		return result;
	}
	// The no-init constructor in place (0x6CE700's body, in line here):
	// AbstractTypeClass's (0x410960), the sidebar image forgotten, then
	// the four vtable words.
	ConstructNoInit();
	SwizzleManagerClass & swizzle = SwizzleManagerClass::Instance; // 0xB0C110; 0x6CF240
	swizzle.Swizzle(reinterpret_cast<void **>(&WeaponType));  // +0x9C
	swizzle.Swizzle(reinterpret_cast<void **>(&AuxBuilding)); // +0xC8
	SidebarImage = Sidebar_Shape(SidebarImageFile); // +0xB8 from +0xCC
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

#include "audio/vocclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "ini/cciniclass.h"
#include "runtime/fpu.h"
#include "types/weapontypeclass.h"
#include "super/superweaponkind.h"

namespace {

// The superweapon kinds by name (0x8425C0, twelve pointers up to
// 0x8425F0), which Type and PreDependent are read as.
char const * const SuperWeaponKindNames[12] = {
	"MultiMissile", "IronCurtain", "LightningStorm", "ChronoSphere", "ChronoWarp", "ParaDrop",
	"AmerParaDrop", "PsychicDominator", "SpyPlane", "GeneticConverter", "ForceShield", "PsychicReveal",
};

// The kind `key` names, or `value` for an empty or unknown name (the
// loop's index is never -1, so a match always lands).
int Read_Kind(INIClass * ini, char const * section, char const * key, int value)
{
	char name[0x28];
	ini->ReadString(section, key, "", name, sizeof name); // 0x528A10; 0x889F64
	if (name[0] == '\0') {
		return value;
	}
	for (int i = 0; i < 12; ++i) {
		if (Platform_Stricmp(SuperWeaponKindNames[i], name) == 0) { // 0x7C8D20
			return i;
		}
	}
	return value;
}

} // namespace

// gamemd 0x6CE570 SuperWeapon_Kind_From_Name(char const *) (?)
int SuperWeapon_Kind_From_Name(char const * name)
{
	for (int i = 0; i < 12; ++i) { // to 0x8425F0
		if (Platform_Stricmp(SuperWeaponKindNames[i], name) == 0) { // 0x7C8D20
			return i;
		}
	}
	return -1;
}

namespace {

// A sound by name: the VocClass index, or `value` for an empty or
// unknown name.
int Read_Sound(INIClass * ini, char const * section, char const * key, int value)
{
	char name[0x80];
	if (ini->ReadString(section, key, "", name, sizeof name) != 0) { // 0x889F64
		int const index = VocClass::FindIndex(name); // 0x7514D0
		if (index != -1) {
			return index;
		}
	}
	return value;
}

} // namespace

// gamemd 0x6CEA20 SuperWeaponTypeClass::LoadFromINI(CCINIClass *)
bool SuperWeaponTypeClass::LoadFromINI(INIClass * ini)
{
	ini->Reset(); // 0x526B00
	if (!AbstractTypeClass::LoadFromINI(ini)) { // 0x410A60
		return false;
	}
	char const * const section = ID; // +0x24
	char name[0x80];
	if (ini->ReadString(section, "WeaponType", "", name, sizeof name) != 0) { // 0x889F64
		WeaponType = WeaponTypeClass::FindOrAllocate(name); // 0x772FA0; +0x9C
	}
	Action = static_cast<CCINIClass *>(ini)->ReadSWAction(section, "Action", Action); // 0x474EE0; +0xBC
	IsPowered = ini->ReadBool(section, "IsPowered", IsPowered);                                   // +0xE6
	DisableableFromShell = ini->ReadBool(section, "DisableableFromShell", DisableableFromShell);  // +0xE7
	FlashSidebarTabFrames = ini->ReadInteger(section, "FlashSidebarTabFrames", FlashSidebarTabFrames); // +0xE8
	AIDefendAgainst = ini->ReadBool(section, "AIDefendAgainst", AIDefendAgainst);                 // +0xEC
	PreClick = ini->ReadBool(section, "PreClick", PreClick);                                      // +0xED
	PostClick = ini->ReadBool(section, "PostClick", PostClick);                                   // +0xEE
	ShowTimer = ini->ReadBool(section, "ShowTimer", ShowTimer);                                   // +0xF4
	SpecialSound = Read_Sound(ini, section, "SpecialSound", SpecialSound);                        // +0xC0
	StartSound = Read_Sound(ini, section, "StartSound", StartSound);                              // +0xC4
	// fstp DWORD of the double read: rounded toward zero.
	Range = FPU::Chop_To_Float(ini->ReadDouble(section, "Range", Range));                         // +0xF8; 0x5283D0
	LineMultiplier = ini->ReadInteger(section, "LineMultiplier", LineMultiplier);                 // +0xFC
	Type = Read_Kind(ini, section, "Type", Type);                                                 // +0xB4
	PreDependent = Read_Kind(ini, section, "PreDependent", PreDependent);                         // +0xF0
	if (ini->ReadString(section, "AuxBuilding", "", name, sizeof name) != 0) {
		AuxBuilding = BuildingTypeClass::FindOrAllocate(name); // 0x4653C0; +0xC8
	}
	UseChargeDrain = ini->ReadBool(section, "UseChargeDrain", UseChargeDrain);                    // +0xE5
	ManualControl = ini->ReadBool(section, "ManualControl", ManualControl);                       // +0xF5
	// Minutes (0 by default; 0 keeps the value) times 900.0f (0x7F4100),
	// then _ftol.
	double const minutes = ini->ReadDouble(section, "RechargeTime", 0.0);
	if (minutes != 0.0) { // 0x7E2800
		RechargeTime = FPU::Ftol(FPU::Chop_Multiply(minutes, 900.0)); // +0xB0; 0x7C5F00
	}
	// The file name read with itself as the default, then strncpy of 24
	// bytes into a 25-byte local (the last 0) copied over SidebarImageFile
	// and zero_E4.
	char image[0x100];
	ini->ReadString(section, "SidebarImage", SidebarImageFile, image, sizeof image);
	char file[0x19];
	std::strncpy(file, image, 0x18); // 0x7C91D0
	file[0x18] = '\0';
	std::memcpy(SidebarImageFile, file, sizeof SidebarImageFile); // +0xCC
	zero_E4 = static_cast<unsigned char>(file[0x18]);             // +0xE4
	SidebarImage = Sidebar_Shape(SidebarImageFile); // +0xB8
	if constexpr (Library::Points) {
		// LIBRARY: the chosen libraries' own keys of this superweapon.
		Library::Read_Super_Weapon_Type(this, ini);
	}
	return true;
}

#include "building/buildingclass.h"
#include "house/houseclass.h"
#include "library/alpha8.h"

// gamemd 0x6CEF80 SuperWeaponTypeClass::MouseOverObject(CellStruct const&, ObjectClass*) const
int SuperWeaponTypeClass::MouseOverObject(CellStruct const & cell, ObjectClass * object) const
{
	(void)cell;
	if constexpr (Library::Points) {
		// LIBRARY Alpha8 NoAction= (1.10): an EMPulse clone's cursor
		// where no pulse cannon of the player reaches.
		if (Library::Alpha8::Is_EMPulse_Clone(this)) {
			return Library::Alpha8::EMPulse_Action(this, cell, Action);
		}
	}
	if (Type == 10) { // +0xB4
		if (object == nullptr || object->WhatAmI() != AbstractType::Building) { // slot 11
			return 0x46;
		}
		// WhatAmI asked again for the cast (a building or null; a building
		// here).
		BuildingClass const * const building = static_cast<BuildingClass const *>(object);
		if (!building->Owner->IsAlliedWith(HouseClass::CurrentPlayer)) { // +0x21C; 0x4F9A50, 0xA83D4C
			return 0x46;
		}
	}
	return Action; // +0xBC
}
