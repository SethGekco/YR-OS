#pragma once

#include "abstracttype/abstracttypeclass.h"
#include "runtime/vectorclass.h"

struct IStream;

class BuildingTypeClass;
class ObjectClass;
class WeaponTypeClass;
struct SHPStruct;

// A superweapon's rules ([SuperWeaponTypes] in rulesmd.ini): an
// AbstractTypeClass followed by the superweapon keys. Only the fields the
// converted methods read are declared; names from YRpp's
// SuperWeaponTypeClass.h. Converted methods: gamemd 0x6CEEB0 and the INI
// constructor 0x6CE5B0; the default constructor is the loading path (see
// AbstractTypeClass()).
class SuperWeaponTypeClass : public AbstractTypeClass
{
public:
	// Slot 6 (+0x18): AbstractClass's part (Internal_Save); any answer
	// that is not a failure becomes 0 (S_OK).
	long OPENYR_SYSTEM_CALL Save(IStream * stream, int clearDirty) override;

	// Slot 5 (+0x14): AbstractClass::Internal_Load (whose failure is the
	// answer); the UI name resolved again and SidebarImage cleared (the
	// no-init constructor); WeaponType and AuxBuilding handed to the
	// swizzle manager; SidebarImage the shape SidebarImageFile names with
	// ".SHP" (MixFileClass::Retrieve), or XXICON.SHP when there is none. 0.
	long OPENYR_SYSTEM_CALL Load(IStream * stream) override;

	// The saved image of the fields from +0x98 (see
	// AbstractClass::Pack_Image): the pointers as their 32-bit ids, the
	// gaps zero.
	void Pack_Image(unsigned char * image) const override;
	void Unpack_Image(unsigned char const * image) override;

	// Slot 12 (+0x30): the object's size in bytes.
	// gamemd 0x6CE900 SuperWeaponTypeClass::Size() const
	int Size() const override { return 0x100; }

	// Slot 3 (+0x0C), IPersist: the class id a saved game names the kind
	// by, written into `id`; 0 (S_OK), or 0x80004003 (E_POINTER) for null.
	long OPENYR_SYSTEM_CALL GetClassID(ClassID * id) const override;

	// gamemd 0x6CE8F0 SuperWeaponTypeClass::WhatAmI() const
	AbstractType WhatAmI() const override { return AbstractType::SuperWeaponType; }

	// Slot 27 (+0x6C), the class's own (YRpp MouseOverObject): the mouse
	// action aiming the weapon at `cell` holding `object` takes: Action,
	// except for a weapon of Type 10 (YRpp ForceShield) when `object` is
	// not a building whose owner is allied with the player at this
	// computer (HouseClass::IsAlliedWith): then 0x46. `cell` is not read.
	virtual int MouseOverObject(CellStruct const & cell, ObjectClass * object) const;

	// Slot 13 (+0x34): AbstractTypeClass's part, then in the executable's
	// order ArrayIndex, Action, the four voices, IsPowered,
	// DisableableFromShell, PreClick, PostClick, PreDependent, ShowTimer,
	// RechargeTime, Type, UseChargeDrain and ManualControl (ints as ints,
	// flags as bools). Range and LineMultiplier are not summed.
	void ComputeCRC(CRCEngine & crc) const override;

	// Slot 25 (+0x64): the type's section of `ini` (a CCINIClass) read
	// over the current values. The INI's reset, then AbstractTypeClass's
	// part (false here when it fails). Then, the current value the
	// default each time: WeaponType (FindOrAllocate, when the key has a
	// value), Action (ReadSWAction), IsPowered, DisableableFromShell,
	// FlashSidebarTabFrames, AIDefendAgainst, PreClick, PostClick,
	// ShowTimer, SpecialSound and StartSound (VocClass::FindIndex; an
	// empty or unknown name keeps the value), Range (a double stored as a
	// float), LineMultiplier; Type and PreDependent by name from the
	// twelve superweapon kinds (MultiMissile ... PsychicReveal, case
	// ignored; an empty or unknown name keeps the value); AuxBuilding
	// (BuildingTypeClass::FindOrAllocate), UseChargeDrain, ManualControl;
	// RechargeTime in minutes times 900 frames (truncated, the x87's
	// chopped product), kept when the key is missing or 0; SidebarImage
	// (its file name by default): its first 24 characters, zero-padded,
	// over SidebarImageFile and zero_E4 cleared; then the sidebar shape as
	// Load finds it. True.
	bool LoadFromINI(INIClass * ini) override;

	// Slot 16 (+0x40).
	// gamemd 0x6CEA10 SuperWeaponTypeClass::GetArrayIndex() const
	int GetArrayIndex() const override { return ArrayIndex; }

	// Every superweapon type (0xA8E330), and its Items and Count under
	// the names the earlier code reads them by.
	static DynamicVectorClass<SuperWeaponTypeClass *> Array;
	static SuperWeaponTypeClass **& ArrayItems;  // 0xA8E334
	static int & ArrayCount;                     // 0xA8E340

	// (?) The index in Array of the type whose ID is `name` (compared
	// without case); -1 for null or an unknown name. A __fastcall (the name
	// in ECX); the count is read anew on every step. Named by behavior.
	static int FindIndex(char const * name);

	// The loading path and the tests (see AbstractTypeClass()): not in
	// Array.
	SuperWeaponTypeClass() = default;

	// The destructor (slot 8, the deleting variant): the type leaves
	// Array (its slot 4 search, then the inlined RemoveItem), then
	// AbstractTypeClass's part goes. No expired pointer is announced.
	~SuperWeaponTypeClass() override;

	// A type named `id` (AbstractTypeClass's part): no weapon, the four
	// unread voices, Type, SpecialSound, StartSound,
	// FlashSidebarTabFrames and PreDependent -1, RechargeTime 4500
	// frames, IsPowered set and everything else zero; a new unique id;
	// ArrayIndex the count of Array, which it is appended to (left out
	// when the list cannot grow); and the sidebar image file named as the
	// type (the 25 bytes of ID, the last into zero_E4).
	explicit SuperWeaponTypeClass(char const * id);

	// 0x6CE700, the loading constructor run over a loaded type:
	// AbstractTypeClass's (0x410960), then the sidebar image forgotten
	// (it is made again from SidebarImageFile). Load holds the same code
	// in line and calls this; nothing else in the executable calls it.
	void ConstructNoInit();

	// The type named `name` (case ignored, the first in Array); one is
	// made when there is none. Null for "<none>" and "none" and when no
	// memory is had. A __fastcall static (the name in ECX).
	static SuperWeaponTypeClass * FindOrAllocate(char const * name);

	// The first type in the array whose Action is `action`, or null.
	static SuperWeaponTypeClass * FindFirstOfAction(int action);

	int ArrayIndex = -1;              // +0x98
	WeaponTypeClass * WeaponType = nullptr; // +0x9C
	int RechargeVoice = 0;            // +0xA0 YRpp: not read, unused
	int ChargingVoice = 0;            // +0xA4 YRpp: not read, unused
	int ImpatientVoice = 0;           // +0xA8 YRpp: not read, unused
	int SuspendVoice = 0;             // +0xAC YRpp: not read, unused
	int RechargeTime = 0;             // +0xB0 in frames
	int Type = 0;                     // +0xB4 YRpp SuperWeaponType: which effect the weapon has
	SHPStruct * SidebarImage = nullptr; // +0xB8
	int Action = 0;                   // +0xBC YRpp Action: the mouse action its targeting uses
	int SpecialSound = 0;             // +0xC0 a VocClass index ("SpecialSound", LoadFromINI)
	int StartSound = 0;               // +0xC4 a VocClass index
	BuildingTypeClass * AuxBuilding = nullptr; // +0xC8 the building the weapon needs besides its own
	char SidebarImageFile[0x18] = {}; // +0xCC
	unsigned char zero_E4 = 0;        // +0xE4 YRpp's name; the constructor's copy of ID ends here
	bool UseChargeDrain = false;      // +0xE5
	bool IsPowered = true;            // +0xE6 the weapon needs power (the constructor's 1)
	bool DisableableFromShell = false; // +0xE7 the "superweapons" game option may switch it off
	int FlashSidebarTabFrames = 0;    // +0xE8 -1 forever, 0 never
	bool AIDefendAgainst = false;     // +0xEC
	bool PreClick = false;            // +0xED the weapon is aimed in two clicks (chronosphere)
	bool PostClick = false;           // +0xEE
	int PreDependent = 0;             // +0xF0 YRpp's name
	bool ShowTimer = false;           // +0xF4 the weapon's countdown shows on screen
	bool ManualControl = false;       // +0xF5 a charge-drain weapon the player switches on and off
	float Range = 0.0f;               // +0xF8
	int LineMultiplier = 0;           // +0xFC
};
