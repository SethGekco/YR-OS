#pragma once

#include "abstracttype/abstracttypeclass.h"
#include "runtime/vectorclass.h"

class AircraftTypeClass;
class InfantryTypeClass;
class UnitTypeClass;

// A country (YRpp HouseTypeClass): an AbstractTypeClass followed by the
// side, colour and multiplayer keys. Only the fields the converted
// functions touch are declared. YRpp lists ArrayIndex and ArrayIndex2
// next to each other here; +0xB8 is the one the executable reads
// (HouseClass::FindByCountryIndex, FindIndexOfName). The default
// constructor is the loading path (see AbstractTypeClass()); the INI
// constructor is the executable's.
class HouseTypeClass : public AbstractTypeClass
{
public:
	HouseTypeClass() = default;

	// A country named `id`: AbstractTypeClass's part, then every
	// multiplier 1, no parent country, side -1, colour scheme 0 (not the
	// -1 of a default-built one), prefix 'A', an owner of walls; it gets
	// an id, joins Array (DynamicVectorClass::AddItem, inlined: it stays
	// out when the list cannot grow) and takes its place there as both
	// indices (-1 when it is not in the list).
	explicit HouseTypeClass(char const * id);

	// Slot 8 (+0x20): the country announces itself gone
	// (AbstractClass::AnnounceExpiredPointer, which tells
	// RulesClass::Instance for a type: a country outliving no rules
	// faults) and leaves Array (when it is there); the three veteran
	// lists go next, then AbstractTypeClass's part.
	~HouseTypeClass() override;

	// Slot 13 (+0x34): AbstractTypeClass's part, then ArrayIndex,
	// SideIndex, ColorSchemeIndex, the seven double multipliers, Suffix's
	// characters, Prefix and Multiplay.
	void ComputeCRC(CRCEngine & crc) const override;
	// Slot 25 (+0x64): the country's section (its ID): false when
	// AbstractTypeClass's part finds none. Then Suffix (when not empty),
	// ParentCountry (the ID by default, 24 characters at most), Color,
	// Prefix (its first character), the seven double multipliers
	// (Firepower, Groundspeed, Airspeed, Armor, ROF, Cost, BuildTime), the
	// four flags (Multiplay, MultiplayPassive, WallOwner, SmartAI), the
	// nineteen float multipliers, and the three veteran lists (each,
	// with a value, the types named, FindOrAllocate, the unknown ones
	// passed over, an empty name ending it; else kept). Last Side: a new
	// side index takes the country out of the old side's list and adds it
	// to the new one's. Quirk kept: the old side's list loses the entry
	// at the position of the country's ArrayIndex, not the entry holding
	// it. True.
	bool LoadFromINI(INIClass * ini) override;
	// Slot 0 (+0x00), IUnknown: answers the object for IUnknown, IPersist,
	// IPersistStream and IRTTITypeInfo (the interface at +0x04; one object
	// stands for both pointers here) and counts it (AddRef through the
	// vtable); E_POINTER without `out`, E_NOINTERFACE for any other id.
	long OPENYR_SYSTEM_CALL QueryInterface(ClassID const & interfaceId, void ** out) override;

	// Slots 1 and 2 (+0x04, +0x08), IUnknown: a country is never counted.
	// The second address of each is the entry of the interface at +0x04
	// (`this` moved back four bytes, then a jump).
	// gamemd 0x512740 HouseTypeClass::AddRef()
	// gamemd 0x5139F0 HouseTypeClass::AddRef()
	unsigned long OPENYR_SYSTEM_CALL AddRef() override { return 1; }
	// gamemd 0x512750 HouseTypeClass::Release()
	// gamemd 0x513A00 HouseTypeClass::Release()
	unsigned long OPENYR_SYSTEM_CALL Release() override { return 1; }

	// Slot 3 (+0x0C), IPersist: the class id
	// {1DD43928-046B-11D2-ACA4-006008055BB5}; E_POINTER without `id`.
	long OPENYR_SYSTEM_CALL GetClassID(ClassID * id) const override;

	// Slot 4 (+0x10), IPersistStream: always 0 (S_OK, "changed").
	// gamemd 0x512280 HouseTypeClass::IsDirty() const
	long OPENYR_SYSTEM_CALL IsDirty() const override { return 0; }

	// Slot 6 (+0x18), IPersistStream: AbstractClass's part
	// (Internal_Save; its failure answered as it is), then the three
	// veteran lists, each as its count and its entries (four bytes each,
	// the pointers: TriggerImage ids here). The results of those writes are
	// not looked at; the answer is 0.
	long OPENYR_SYSTEM_CALL Save(IStream * stream, int clearDirty) override;

	// Slot 5 (+0x14), IPersistStream: the three veteran lists emptied,
	// then AbstractClass::Internal_Load (whose failure is the answer); the
	// UI name resolved again (the no-init constructor); the lists made
	// again and read back, each its count and its entries (no read's
	// answer is looked at: a failed read leaves the stack word it reads
	// into as it was), then every entry handed to the swizzle manager. 0.
	long OPENYR_SYSTEM_CALL Load(IStream * stream) override;

	// The loading constructor (YRpp's noinit_t; 0x511650), run in place by
	// Load: AbstractTypeClass's (0x410960: the UI name resolved again from
	// its label), then the vtables of the three veteran lists (+0x14C,
	// +0x168, +0x184: 0x7EAC08, 0x7EABE8, 0x7EABC8) and the type's own four
	// (0x7EAB58, 0x7EAB3C, 0x7EAB34, 0x7EAB2C), the compiler's part here:
	// the lists keep what they hold. Nothing else changes.
	void ConstructNoInit();

	// The saved image of the fields from +0x98 (see
	// AbstractClass::Pack_Image): the lists and gaps zero.
	void Pack_Image(unsigned char * image) const override;
	void Unpack_Image(unsigned char const * image) override;

	// Slot 7 (+0x1C), IPersistStream: 0x1B4 bytes (the object and the
	// stream's four-byte prefix); E_POINTER without `size`.
	long OPENYR_SYSTEM_CALL GetSizeMax(unsigned long long * size) const override;

	// Slot 11 (+0x2C): mov eax, 0xE.
	// gamemd 0x512710 HouseTypeClass::WhatAmI() const
	AbstractType WhatAmI() const override { return AbstractType::HouseType; }

	// Slot 12 (+0x30): the object's size, 0x1B0 bytes.
	// gamemd 0x512720 HouseTypeClass::Size() const
	int Size() const override { return 0x1B0; }

	// Slot 16 (+0x40): the index at +0xB4, not the one at +0xB8 the
	// lookups read.
	// gamemd 0x512730 HouseTypeClass::GetArrayIndex() const
	int GetArrayIndex() const override { return TypeIndex; }

	// Every country (0xA83C98). ArrayItems and ArrayCount, the names the
	// earlier code used, are references to its Items and Count.
	static DynamicVectorClass<HouseTypeClass *> Array;
	static HouseTypeClass ** & ArrayItems;  // 0xA83C9C
	static int & ArrayCount;                // 0xA83CA8

	// The ArrayIndex of the country whose Name or ID matches (ASCII case
	// ignored); -2 for "<random>", -1 for no match or a null name.
	static int FindIndexOfName(char const * name);

	// The country whose ID is `name` (the executable's case-insensitive
	// compare, the ID first), made when there is none (a new
	// HouseTypeClass, which adds itself to Array); null for "<none>" and
	// "none", or when the allocation fails. The executable takes `name` in
	// ECX.
	static HouseTypeClass * FindOrAllocate(char const * name);

	char ParentCountry[25] = {};  // +0x98  ParentCountry=: the country whose owner bit this one uses
	int TypeIndex = -1;           // +0xB4  YRpp ArrayIndex (the name is taken by +0xB8 here): what slot 16 answers
	int ArrayIndex = -1;          // +0xB8
	int SideIndex = -1;           // +0xBC  index in SideClass::Array
	int ColorSchemeIndex = -1;    // +0xC0
	double FirepowerMult = 1.0;   // +0xC8
	double GroundspeedMult = 1.0; // +0xD0
	double AirspeedMult = 1.0;    // +0xD8
	double ArmorMult = 1.0;       // +0xE0
	double ROFMult = 1.0;         // +0xE8
	double CostMult = 1.0;        // +0xF0
	double BuildtimeMult = 1.0;   // +0xF8
	float ArmorInfantryMult = 1.0f;  // +0x100
	float ArmorUnitsMult = 1.0f;     // +0x104
	float ArmorAircraftMult = 1.0f;  // +0x108
	float ArmorBuildingsMult = 1.0f; // +0x10C
	float ArmorDefensesMult = 1.0f;  // +0x110
	float CostInfantryMult = 1.0f;   // +0x114
	float CostUnitsMult = 1.0f;      // +0x118
	float CostAircraftMult = 1.0f;   // +0x11C
	float CostBuildingsMult = 1.0f;  // +0x120
	float CostDefensesMult = 1.0f;   // +0x124
	float SpeedInfantryMult = 1.0f;  // +0x128
	float SpeedUnitsMult = 1.0f;     // +0x12C
	float SpeedAircraftMult = 1.0f;  // +0x130
	float BuildtimeInfantryMult = 1.0f;  // +0x134
	float BuildtimeUnitsMult = 1.0f;     // +0x138
	float BuildtimeAircraftMult = 1.0f;  // +0x13C
	float BuildtimeBuildingsMult = 1.0f; // +0x140
	float BuildtimeDefensesMult = 1.0f;  // +0x144
	float IncomeMult = 1.0f;      // +0x148
	// The types whose objects this country builds as veterans (each a
	// TypeList, 0x1C bytes; the constructors of UnitClass and
	// AircraftClass's Init walk theirs).
	DynamicVectorClass<InfantryTypeClass *> VeteranInfantry; // +0x14C
	DynamicVectorClass<UnitTypeClass *> VeteranUnits;        // +0x168  (Items at +0x16C, Count at +0x178)
	DynamicVectorClass<AircraftTypeClass *> VeteranAircraft; // +0x184  (Items at +0x188, Count at +0x194)
	char Suffix[4] = {};            // +0x1A0  YRpp's name; the constructor clears the first byte
	char Prefix = 0;                // +0x1A4  YRpp's name; 'A' from the constructor
	bool Multiplay = false;         // +0x1A5  YRpp's name
	bool MultiplayPassive = false;  // +0x1A6  MultiplayPassive=: a country that takes no part in a multiplayer game
	bool WallOwner = true;          // +0x1A7  WallOwner=: the country walls without an owner are given to (on in the constructor, 0x5113F0)
	bool SmartAI = false;           // +0x1A8  YRpp's name
};
