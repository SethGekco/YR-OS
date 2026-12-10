#pragma once

#include "runtime/vectorclass.h"
#include "types/technotypeclass.h"

// One sequence of an infantry type's art (YRpp SubSequenceStruct), 0x24
// bytes: where its frames start in the shape, how many there are per
// facing, and its sounds.
struct SubSequenceStruct
{
	int StartFrame = 0;       // +0x00
	int CountFrames = 0;      // +0x04
	int FacingMultiplier = 0; // +0x08
	int Facing = 0;           // +0x0C  YRpp SequenceFacing
	int SoundCount = 0;       // +0x10
	int Sound1StartFrame = 0; // +0x14
	int Sound1Index = 0;      // +0x18
	int Sound2StartFrame = 0; // +0x1C
	int Sound2Index = 0;      // +0x20
};
static_assert(sizeof(SubSequenceStruct) == 0x24);

// The 42 sequences of an infantry type, indexed by Sequence (YRpp
// SequenceStruct).
struct SequenceStruct
{
	SubSequenceStruct Sequences[42];
};

// An infantry type ([InfantryTypes] in rulesmd.ini, YRpp
// InfantryTypeClass.h): a TechnoTypeClass followed by the infantry keys.
// The default constructor is the loading path (see AbstractTypeClass()).
class InfantryTypeClass : public TechnoTypeClass
{
public:
	InfantryTypeClass() = default;

	// The INI constructor: TechnoTypeClass's with speed type 0, the
	// infantry fields set (the values the field comments name), a new id
	// (Create_ID), the type appended to Array and ArrayIndex its place
	// there; then the occupy weapons cleared, RotCount 8, of
	// TechnoTypeClass's fields RadarVisible, Repairable, Crewed,
	// ImmuneToPsionics, ImmuneToPsionicWeapons, ImmuneToPoison,
	// ConsideredAircraft and Bunkerable cleared, Crushable, Parasiteable
	// and Organic set, and a new SequenceStruct whose 42 sequences have
	// no frames and Facing -1.
	explicit InfantryTypeClass(char const * id);

	// The destructor (slot 8, the deleting variant): the expired pointer is
	// announced (AbstractClass::AnnounceExpiredPointer, removed), the type
	// leaves Array, Sequence is freed, the three lists go, then
	// TechnoTypeClass's part. A test that lets an infantry type die installs
	// rules first (tests/w12a_typerules.h): the announcement tells
	// RulesClass::Instance, read unchecked.
	~InfantryTypeClass() override;

	// The type named `name` (case-insensitive) from Array, made with the
	// INI constructor when there is none; null for "<none>" or "none"
	// (either case) and a failed allocation. YRpp's FindOrAllocate. The
	// name is not checked for null (the original hands it to _stricmp).
	static InfantryTypeClass * FindOrAllocate(char const * name);

	// gamemd 0x524D40 InfantryTypeClass::WhatAmI() const
	AbstractType WhatAmI() const override { return AbstractType::InfantryType; }

	// Slot 12 (+0x30): the object's size in the executable, which the save
	// code writes that many bytes of (0xED0).
	// gamemd 0x524D50 InfantryTypeClass::Size() const
	int Size() const override { return 0xED0; }

	// Slot 3 (+0x0C), IPersist: the class id a saved game names the kind by.
	long OPENYR_SYSTEM_CALL GetClassID(ClassID * id) const override;

	// Slot 6 (+0x18): TechnoTypeClass's part (a failure is the answer),
	// then VoiceComment, DeadBodies and DeathAnims, each its count and 4
	// bytes per entry (a pointer as its 32-bit id), and the 0x5E8 bytes of
	// the sequences; those writes' answers are not looked at. The
	// TechnoTypeClass part's answer.
	long OPENYR_SYSTEM_CALL Save(IStream * stream, int clearDirty) override;

	// Slot 5 (+0x14): the sequences freed; TechnoTypeClass's part (whose
	// failure is the answer); its no-init constructor; the voxel and the
	// image loaded; VoiceComment, DeadBodies and DeathAnims made again and
	// read back (see SavedLists::Reader), the animations to the swizzle
	// manager; new sequences read whole (0x5E8 bytes, the answer not looked
	// at); the two occupy weapons' types to the swizzle manager. The
	// TechnoTypeClass part's answer.
	long OPENYR_SYSTEM_CALL Load(IStream * stream) override;

	// Not game functions: TechnoTypeClass's image and the infantry's own
	// fields at their offsets (see AbstractClass::Pack_Image). Unpack_Image
	// takes the values back and the two occupy weapons' types as ids (Load
	// swizzles them); Sequence, which Load reads anew, is left as it is,
	// and of the three lists only the vectors' words are written (their
	// entries travel after the image).
	void Pack_Image(unsigned char * image) const override;
	void Unpack_Image(unsigned char const * image) override;

	// The no-init constructor run in place on a loaded type (wave 22a):
	// TechnoTypeClass's (0x711840), then the three lists' and the type's
	// four vtable words, which C++ keeps itself: nothing more.
	void ConstructNoInit();

	// Slot 25 (+0x64): DamageSparks cleared, TechnoTypeClass's part (false
	// when it fails; the reader's current section forgotten first), then
	// the infantry keys of the type's section: Pip and OccupyPip (pip
	// names), the two occupy weapons by name, VoiceComment (a sound list),
	// DeadBodies and DeathAnims (animation lists), Cyborg (which sets
	// DamageSparks), NotHuman, the water sounds by name (kept when
	// unknown), the flags and numbers in the original's order; C4, Engineer
	// or Agent set Infiltrate. From the art INI's image section Crawls,
	// FireUp, FireProne, SecondaryFire and SecondaryProne; last the
	// sequences (ReadSequences). True.
	bool LoadFromINI(INIClass * ini) override;

	// (?) The art's sequences: the art INI's Sequence key of the image's
	// section names a section, which holds per sequence name "start,count,
	// facing multiplier[,facing]" (the facing one of N, NE, E, SE, S, SW, W,
	// NW, 0 to 7; another name leaves the facing) and "<name>Sounds":
	// pairs of a frame and a sound name, the first two whose sound is known
	// added to the sequence's. Nothing without the key. The executable
	// writes through a missing Sequence (FIX InfantryTypeNoSequence:
	// nothing then) and lets a facing name of 10 or more characters run
	// over the stack (FIX InfantryTypeFacingNameBound: cut to 9). Named by
	// behavior.
	void ReadSequences();

	// The names of the 42 sequences in Sequence order ("Ready" ..
	// "SecondaryProne"), the pointers at 0x8255C8. Named by behavior.
	static char const * const SequenceNames[42];

	// Slot 27 (+0x6C), YRpp vt_entry_6C: `source` with its height raised to
	// the ground's (MapClass::GetZPos, asked again for the raise) when it
	// lies below it.
	CoordStruct * vt_entry_6C(CoordStruct * dest, CoordStruct * source) const override;

	// Slot 31 (+0x7C): the type's extent in leptons: 0x55 wide and long,
	// two levels high by the infantry code's own copy of the level height
	// (0xA8F2CC).
	CoordStruct * Dimension2(CoordStruct * result) const override;

	// Slots 40 and 41 (+0xA0, +0xA4): InfantryTypeClass's vtable holds jump
	// thunks (0x5247B0, 0x5247C0) to TechnoTypeClass's bodies.
	bool CanUseWaypoint() const override;
	bool CanAttackMove() const override;

	// Slot 44 (+0xB0): a repair step of a soldier costs nothing.
	// gamemd 0x5247A0 InfantryTypeClass::GetRepairStepCost() const
	int GetRepairStepCost() const override { return 0; }

	// Slot 45 (+0xB4): a soldier heals by the rules' IRepairStep.
	int GetRepairStep() const override;

	// Slot 16 (+0x40): mov eax, [ecx+0xDF8].
	// gamemd 0x524D60 InfantryTypeClass::GetArrayIndex() const
	int GetArrayIndex() const override { return ArrayIndex; }

	// All infantry types: the DynamicVectorClass<InfantryTypeClass*> at
	// 0xA8E348.
	static DynamicVectorClass<InfantryTypeClass *> Array; // 0xA8E348

	// The index in Array of the type whose ID is `name` (compared without
	// case), or -1. The names "<none>" and "none" (any case) answer -1
	// before the search. The executable compares a null name unchecked
	// (FIX InfantryTypeFindNullName: -1).
	static int FindIndex(char const * name);

	// Slot 36 (+0x90): one cell and the terminator, a static of this class's
	// own (0xA8F28C in the executable, made on the first call).
	CellStruct * GetFoundationData(bool includeBib) const override;

	// Slot 35 (+0x8C): a new soldier of this type for `owner` (out of
	// memory: null).
	ObjectClass * CreateObject(HouseClass * owner) override;

	// Slot 32 (+0x80), YRpp SpawnAtMapCoords: a new soldier of this type
	// for `owner`, placed (Unlimbo, facing 0x40) at the free spot of the
	// cell `mapCoords` that CellClass::FindInfantrySubposition picks from
	// the cell's centre; with no free spot the soldier is deleted again.
	// False when nothing was placed.
	bool SpawnAtMapCoords(CellStruct * mapCoords, HouseClass * owner) override;

	// Slot 13 (+0x34): TechnoTypeClass's values, Pip, the 0x5E8 bytes of
	// the sequences, FireUp, FireProne, the counts of VoiceComment,
	// DeadBodies and DeathAnims, then the flags Fearless .. VehicleThief.
	void ComputeCRC(CRCEngine & crc) const override;

	int ArrayIndex = -1;       // +0xDF8  index in InfantryTypeClass::Array
	int Pip = 0;               // +0xDFC  YRpp PipIndex
	int OccupyPip = 0;         // +0xE00  YRpp's name (PipIndex): the pip frame of a soldier garrisoned in a building (TechnoClass::DrawPipScalePips); the INI constructor sets 7
	WeaponStruct OccupyWeapon{};      // +0xE04  what the soldier fires out of a garrisoned building
	WeaponStruct EliteOccupyWeapon{}; // +0xE20  and when elite
	SequenceStruct * Sequence = nullptr; // +0xE3C  the art's sequences (InfantryClass::PlayAnim)
	int FireUp = 0;            // +0xE40
	int FireProne = 0;         // +0xE44
	int SecondaryFire = 0;     // +0xE48  YRpp's name; the sequence of firing the secondary weapon
	int SecondaryProne = 0;    // +0xE4C  YRpp's name; and of firing it prone
	// YRpp TypeList (a DynamicVectorClass and one more int, 0x1C bytes):
	// only the vectors are kept here.
	DynamicVectorClass<AnimTypeClass *> DeadBodies;  // +0xE50  (Count +0xE60)
	DynamicVectorClass<AnimTypeClass *> DeathAnims;  // +0xE6C  (Count +0xE7C)
	DynamicVectorClass<int> VoiceComment;            // +0xE88  (Count +0xE98)
	int EnterWaterSound = 0;   // +0xEA4  VocClass index, played when an amphibious infantry starts to swim
	int LeaveWaterSound = 0;   // +0xEA8  and when it is back on land
	bool Cyborg = false;       // +0xEAC  survives a killing hit once, legless (ObjectClass::ReceiveDamage)
	bool NotHuman = false;     // +0xEAD  YRpp's name
	bool Ivan = false;         // +0xEAE  YRpp's name (YRpp: used for the bomb attack cursor)
	int DirectionDistance = 0; // +0xEB0  YRpp's name
	bool Occupier = false;     // +0xEB4  may garrison a building (BuildingClass::CanBeOccupiedBy)
	bool Assaulter = false;    // +0xEB5  may storm a garrisoned building
	int HarvestRate = 0;       // +0xEB8  YRpp's name; the INI constructor sets 1
	bool Fearless = false;     // +0xEBC  never panics
	bool Crawls = false;       // +0xEBD  may go prone (the Down sequence)
	bool Infiltrate = false;   // +0xEBE  walks into the buildings it is sent at
	bool Fraidycat = false;    // +0xEBF  panics after firing (InfantryClass::Fire)
	bool TiberiumProof = false; // +0xEC0
	bool Civilian = false;     // +0xEC1  YRpp's name; [type] Civilian= (read after C4 by 0x5240A0): a civilian, flown out by an evacuating aircraft
	bool C4 = false;           // +0xEC2  YRpp's name; plants C4 on the buildings it is sent at
	bool Engineer = false;     // +0xEC3  InfantryClass::IsEngineer reads it
	bool Agent = false;        // +0xEC4  a spy: infiltrates Spyable buildings rather than Capturable ones
	bool Thief = false;        // +0xEC5  YRpp's name; steals money (InfantryClass::GreatestThreat adds threat bits 0x240)
	bool VehicleThief = false; // +0xEC6  hijacks vehicles; one inside a vehicle still counts toward the BuildLimit (HouseClass::CanBuild)
	bool Doggie = false;       // +0xEC7  YRpp's name
	bool Deployer = false;     // +0xEC8  may deploy (InfantryClass::IsDeployed)
	bool DeployedCrushable = false; // +0xEC9  YRpp's name; the INI constructor sets it
	bool UseOwnName = false;   // +0xECA  YRpp's name; a unit with it as its driver is named after the infantry (UnitClass::GetUIName)
	bool JumpJetTurn = false;  // +0xECB  YRpp's name; a jumpjet soldier that turns to fire cannot fire while its locomotor moves (InfantryClass::GetFireError)
};
