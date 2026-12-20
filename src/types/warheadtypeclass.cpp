#include "types/warheadtypeclass.h"

#include "runtime/fixes.h"
#include "saveload/classids.h"
#include "types/technotypeclass.h"

#include "runtime/crc.h"

// gamemd 0x40F490 WarheadTypeClass::Array initializer (?)
// gamemd 0x40F4D0 WarheadTypeClass::Array exit routine (?)
DynamicVectorClass<WarheadTypeClass *> WarheadTypeClass::Array; // 0x8874C0

#include "object/pointerexpirednotification.h"

// gamemd 0x75CEC0 WarheadTypeClass::WarheadTypeClass(char const *)
// The stores in the executable's order; the three member lists are built
// in place (AnimList through VectorClass's constructor 0x525680 with no
// items, the debris lists inline, then emptied through their slot 3).
WarheadTypeClass::WarheadTypeClass(char const * id)
	: AbstractTypeClass(id) // 0x410800
{
	Deform = 0.0;            // +0x98
	ProneDamage = 1.0;       // +0xF8
	DeformTreshold = 0;      // +0x100
	InfDeath = 0;            // +0x120
	CellSpread = 0.0f;       // +0x124
	CellInset = 0.0f;        // +0x128
	PercentAtMax = 1.0f;     // +0x12C
	CausesDelayKill = false; // +0x130
	DelayKillFrames = 5;     // +0x134
	DelayKillAtMax = 1.0f;   // +0x138
	CombatLightSize = 0.0f;  // +0x13C
	Particle = nullptr;      // +0x140
	// The 24 flags from Wall (+0x144) to IsLocomotor (+0x15B).
	Wall = false;
	WallAbsoluteDestroyer = false;
	PenetratesBunker = false;
	Wood = false;
	Tiberium = false;
	unknown_bool_149 = false;
	Sparky = false;
	Sonic = false;
	Fire = false;
	Conventional = false;
	Rocker = false;
	DirectRocker = false;
	Bright = false;
	CLDisableRed = false;
	CLDisableGreen = false;
	CLDisableBlue = false;
	EMEffect = false;
	MindControl = false;
	Poison = false;
	IvanBomb = false;
	ElectricAssault = false;
	Parasite = false;
	Temporal = false;
	IsLocomotor = false;
	// The four dwords 0x4A582747, 0x11D19839, 0xA00009B7, 0xD1AFDD24.
	Locomotor = ClassIds::TeleportLocomotion; // +0x15C
	Airstrike = false;       // +0x16C
	Psychedelic = false;     // +0x16D
	BombDisarm = false;      // +0x16E
	Paralyzes = 0;           // +0x170
	Culling = false;         // +0x174
	MakesDisguise = false;   // +0x175
	NukeMaker = false;       // +0x176
	Radiation = false;       // +0x177
	PsychicDamage = false;   // +0x178
	AffectsAllies = true;    // +0x179
	Bullets = false;         // +0x17A
	Veinhole = false;        // +0x17B
	ShakeXlo = 0;            // +0x17C
	ShakeXhi = 0;            // +0x180
	ShakeYlo = 0;            // +0x184
	ShakeYhi = 0;            // +0x188
	MaxDebris = 0;           // +0x1C4
	MinDebris = 0;           // +0x1C8
	Create_ID(); // 0x410230, through the interface at +0x04
	DebrisTypes.Clear();     // +0x18C, slot 3
	DebrisMaximums.Clear();  // +0x1A8, slot 3
	// DynamicVectorClass::AddItem inlined twice (growth through slot 2):
	// Array, then the invalid-type notification list (0xB0F670).
	WarheadTypeClass * const self = this;
	Array.AddItem(self);
	AbstractClass * const listener = this;
	PointerExpiredNotification::NotifyInvalidType.Array.AddItem(listener);
	// Verses[0] = 1.0, then an overlapping forward copy of 20 dwords from
	// Verses[0] to Verses[1]: the 1.0 reaches all eleven.
	Verses[0] = 1.0; // +0xA0
	for (int i = 1; i < 11; ++i) {
		Verses[i] = Verses[i - 1];
	}
}

// gamemd 0x75DEC0 WarheadTypeClass::ComputeCRC(CRCEngine &) const
void WarheadTypeClass::ComputeCRC(CRCEngine & crc) const
{
	AbstractTypeClass::ComputeCRC(crc); // 0x410BE0
	crc(Wall);             // +0x144
	crc(Wood);             // +0x147
	crc(Tiberium);         // +0x148
	crc(unknown_bool_149); // +0x149
	crc(Sparky);           // +0x14A
	crc(Sonic);            // +0x14B
	crc(Fire);             // +0x14C
	crc(Conventional);     // +0x14D
	crc(Rocker);           // +0x14E
	crc(DirectRocker);     // +0x14F
	crc(Bright);           // +0x150
	crc(CLDisableRed);     // +0x151
	crc(CLDisableGreen);   // +0x152
	crc(CLDisableBlue);    // +0x153
	crc(Deform);           // +0x98  the double overload
	crc(DeformTreshold);   // +0x100
	crc(ProneDamage);      // +0xF8
	crc(Veinhole);         // +0x17B
	crc(ShakeXlo);         // +0x17C
	crc(ShakeXhi);         // +0x180
	crc(ShakeYlo);         // +0x184
	crc(ShakeYhi);         // +0x188
	crc(&Locomotor, 0x10); // +0x15C  the bytes (0x4A1DE0)
	for (double const verses : Verses) { // +0xA0, 11
		crc(verses);
	}
	crc(AnimList.Count);   // +0x114
	crc(InfDeath);         // +0x120
}

#include "library/alpha8.h"
#include "library/beta4.h"
#include "library/gamma1.h"
#include "library/library.h"
#include "platform/stricmp.h"
#include "runtime/gamenew.h"

// gamemd 0x75E3B0 WarheadTypeClass::FindOrAllocate(char const *)
WarheadTypeClass * WarheadTypeClass::FindOrAllocate(char const * name)
{
	// The two names that mean no type: the strings at 0x817474 and
	// 0x817694.
	if (Platform_Stricmp("<none>", name) == 0 || Platform_Stricmp("none", name) == 0) {
		return nullptr;
	}
	for (int i = 0; i < Array.Count; ++i) { // 0x8874C0
		if (Platform_Stricmp(Array.Items[i]->ID, name) == 0) { // +0x24
			return Array.Items[i];
		}
	}
	return GameNew<WarheadTypeClass>(name); // 0x1D0 bytes; 0x75CEC0
}

// gamemd 0x40F510 WarheadTypeClass::FindOrAllocateIndex(char const *) (?)
int WarheadTypeClass::FindOrAllocateIndex(char const * name)
{
	// The strings at 0x817474 and 0x817694.
	if (Platform_Stricmp(name, "<none>") == 0 || Platform_Stricmp(name, "none") == 0) { // 0x7C8D20
		return -1;
	}
	for (int i = 0; i < Array.Count; ++i) { // 0x8874D0, read anew each time
		if (Platform_Stricmp(name, Array.Items[i]->ID) == 0) { // 0x8874C4; +0x24
			return i;
		}
	}
	// The new type is looked for in Array (the count and the items read
	// once); a type that could not be made is looked for as null.
	WarheadTypeClass * const made = GameNew<WarheadTypeClass>(name); // 0x1D0 bytes; 0x75CEC0
	int const count = Array.Count;
	WarheadTypeClass * const * const items = Array.Items;
	for (int i = 0; i < count; ++i) {
		if (items[i] == made) {
			return i;
		}
	}
	return -1;
}

// gamemd 0x75E4A0 WarheadTypeClass::Find(char const *)
WarheadTypeClass * WarheadTypeClass::Find(char const * name)
{
	for (int i = 0; i < Array.Count; ++i) { // 0x8874D0, read anew each time
		if (Platform_Stricmp(Array.Items[i]->ID, name) == 0) { // 0x8874C4; +0x24; 0x7C8D20
			return Array.Items[i];
		}
	}
	return nullptr;
}

namespace {

// The armor names by armor type: the pointer table at 0x7E5210 (MERGE: the
// INI readers keep the same table in ini/initypes.cpp).
char const * const ArmorNames[11] = {
	"none", "flak", "plate", "light", "medium", "heavy", "wood", "steel", "concrete", "special_1", "special_2",
};

} // namespace

// gamemd 0x772A50 ArmorType_FindIndex(char const *) (?)
int ArmorType_FindIndex(char const * name)
{
	if (name == nullptr) {
		return 0;
	}
	for (int i = 0; i < 11; ++i) { // 0x7E5210 .. 0x7E523C
		if (Platform_Stricmp(ArmorNames[i], name) == 0) { // 0x7C8D20
			return i;
		}
	}
	if constexpr (Library::Points) {
		// LIBRARY Alpha8 [ArmorTypes] (1.10): the names past the eleven.
		int const custom = Library::Alpha8::Armor_Index(name);
		if (custom != -1) {
			return custom;
		}
	}
	return 0;
}

// gamemd 0x75E080 WarheadTypeClass::GetClassID(ClassID *) const
long OPENYR_SYSTEM_CALL WarheadTypeClass::GetClassID(ClassID * id) const
{
	if (id == nullptr) {
		return static_cast<long>(0x80004003u);  // E_POINTER
	}
	// The four dwords 0xA8C54DA4, 0x11D20F7B, 0x60007281, 0xB55B0508.
	*id = ClassIds::WarheadType;
	return 0;
}

// gamemd 0x75D230 WarheadTypeClass::~WarheadTypeClass()
// gamemd 0x75E510 WarheadTypeClass::~WarheadTypeClass() (deleting)
WarheadTypeClass::~WarheadTypeClass()
{
	AbstractClass::AnnounceExpiredPointer(this, true); // 0x7258D0
	// Array's search (its slot 4, an equality scan from the first) and
	// DynamicVectorClass::RemoveItem inlined (0x8874C0).
	WarheadTypeClass * const self = this;
	int index = Array.FindItemIndex(self);
	if (index != -1 && index < Array.Count) {
		Array.RemoveItem(index);
	}
	// The invalid-type notification list (0xB0F670) likewise.
	DynamicVectorClass<AbstractClass *> & listeners = PointerExpiredNotification::NotifyInvalidType.Array;
	AbstractClass * const listener = this;
	index = listeners.FindItemIndex(listener);
	if (index != -1 && index < listeners.Count) {
		listeners.RemoveItem(index);
	}
	// DebrisMaximums, DebrisTypes and AnimList go next (their vector
	// destructors inlined), then AbstractTypeClass::~AbstractTypeClass
	// (0x4109C0).
}

#include "runtime/vectorclass.h"

// The vector functions the executable holds for WarheadTypeClass *: each is a
// template body of runtime/vectorclass.h again (tools/vectors.py compared its
// normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x40F8A0 VectorClass<WarheadTypeClass *>::~VectorClass() (deleting)
// gamemd 0x40F8F0 DynamicVectorClass<WarheadTypeClass *>::~DynamicVectorClass() (deleting)
template VectorClass<WarheadTypeClass *>::~VectorClass();
// gamemd 0x40F640 VectorClass<WarheadTypeClass *>::operator==(VectorClass<WarheadTypeClass *> const &) const
template bool VectorClass<WarheadTypeClass *>::operator==(VectorClass<WarheadTypeClass *> const &) const;
// gamemd 0x40F680 VectorClass<WarheadTypeClass *>::SetCapacity(int, WarheadTypeClass * *)
template bool VectorClass<WarheadTypeClass *>::SetCapacity(int, WarheadTypeClass * *);
// gamemd 0x40F7C0 DynamicVectorClass<WarheadTypeClass *>::SetCapacity(int, WarheadTypeClass * *)
template bool DynamicVectorClass<WarheadTypeClass *>::SetCapacity(int, WarheadTypeClass * *);
// gamemd 0x40F730 VectorClass<WarheadTypeClass *>::Clear()
template void VectorClass<WarheadTypeClass *>::Clear();
// gamemd 0x40F5C0 WarheadTypeClass::NameOf(int) (?)
char const * WarheadTypeClass::NameOf(int index)
{
	// The -1 test is the executable's own, before the unsigned one.
	if (index == -1 || static_cast<unsigned>(index) >= static_cast<unsigned>(Array.Count)) { // 0x8874D0
		return nullptr;
	}
	return Array.Items[index]->ID; // 0x8874C4; +0x24
}

// gamemd 0x40F5E0 DynamicVectorClass<WarheadTypeClass *>::Clear()
template void DynamicVectorClass<WarheadTypeClass *>::Clear();
// gamemd 0x40F760 VectorClass<WarheadTypeClass *>::FindItemIndex(WarheadTypeClass * const &) const
template int VectorClass<WarheadTypeClass *>::FindItemIndex(WarheadTypeClass * const &) const;
// gamemd 0x40F870 DynamicVectorClass<WarheadTypeClass *>::FindItemIndex(WarheadTypeClass * const &) const
template int DynamicVectorClass<WarheadTypeClass *>::FindItemIndex(WarheadTypeClass * const &) const;
// gamemd 0x40F7A0 VectorClass<WarheadTypeClass *>::GetItemIndex(WarheadTypeClass * const *) const
// gamemd 0x40F610 VectorClass<WarheadTypeClass *>::GetItemIndex(WarheadTypeClass * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<WarheadTypeClass *>::GetItemIndex(WarheadTypeClass * const *) const;
// gamemd 0x40F630 VectorClass<WarheadTypeClass *>::GetItem(int) const
template WarheadTypeClass * VectorClass<WarheadTypeClass *>::GetItem(int) const;

#include "animtype/animtypeclass.h"
#include "ini/iniclass.h"
#include "library/library.h"
#include "particle/particlesystemtypeclass.h"
#include "runtime/fpu.h"
#include "voxelanim/voxelanimtypeclass.h"

#include <cstdlib>
#include <cstring>

namespace {

// gamemd 0x524EC0 TypeList<int>::CopyTail(TypeList<int> const &) (?)
// The copies of a TypeList<int> call it after copying the
// DynamicVectorClass part, with the new list in ECX: the TypeList's own
// word at +0x18 is not copied. Its whole body is `mov eax, ecx; ret`, so it
// answers the object it is called on (unused here; TechnoTypeClass::
// LoadFromINI and ParticleTypeClass::LoadFromINI reach the section name
// through the same identity function). Named by behavior.
DynamicVectorClass<int> & TypeListIntCopyTail(DynamicVectorClass<int> & list)
{
	return list;
}

} // namespace

// gamemd 0x75D3A0 WarheadTypeClass::LoadFromINI(CCINIClass *)
bool WarheadTypeClass::LoadFromINI(INIClass * ini)
{
	// Not AbstractTypeClass's: the INI's section cache is reset
	// (0x526B00) and the section must exist (0x526810).
	ini->Reset();
	char const * const section = ID; // +0x24
	if (ini->GetSection(section) == nullptr) {
		return false;
	}
	// Each key reads with the field as its default. Floats go through
	// ReadDouble and are stored with fstp DWORD under the game's chopping.
	auto const readFloat = [&](char const * key, float & field) {
		field = FPU::Chop_To_Float(ini->ReadDouble(section, key, static_cast<double>(field))); // 0x5283D0
	};
	auto const readBool = [&](char const * key, bool & field) {
		field = ini->ReadBool(section, key, field); // 0x5295F0
	};
	auto const readInt = [&](char const * key, int & field) {
		field = ini->ReadInteger(section, key, field); // 0x5276D0
	};
	readFloat("CellSpread", CellSpread);           // +0x124
	readFloat("CellInset", CellInset);             // +0x128
	readFloat("PercentAtMax", PercentAtMax);       // +0x12C
	readBool("CausesDelayKill", CausesDelayKill);  // +0x130
	readInt("DelayKillFrames", DelayKillFrames);   // +0x134
	readFloat("DelayKillAtMax", DelayKillAtMax);   // +0x138
	readFloat("CombatLightSize", CombatLightSize); // +0x13C

	// The buffer (0x80 bytes) is shared by the keys read as text below.
	// LIBRARY Gamma1 list lengths (0.1): the lists read up to 2,047
	// characters; a single name stays at 127.
	char name[Library::Points ? 0x800 : 0x80];
	int const nameSize = 0x80;
	int listSize = 0x80;
	if constexpr (Library::Points) {
		listSize = Library::Gamma1::List_Size(listSize);
	}
	// An empty or missing value keeps the particle system.
	if (ini->ReadString(section, "Particle", "", name, nameSize) != 0) { // 0x889F64
		Particle = ParticleSystemTypeClass::FindOrAllocate(name); // 0x644890
	}
	readBool("Conventional", Conventional);        // +0x14D
	readBool("Wall", Wall);                        // +0x144
	readBool("WallAbsoluteDestroyer", WallAbsoluteDestroyer);
	readBool("PenetratesBunker", PenetratesBunker);
	readBool("Wood", Wood);
	readBool("Tiberium", Tiberium);                // +0x148
	readBool("Sparky", Sparky);                    // +0x14A
	readBool("Sonic", Sonic);
	readBool("Rocker", Rocker);                    // +0x14E
	readBool("DirectRocker", DirectRocker);
	readBool("Fire", Fire);                        // +0x14C
	readBool("Bright", Bright);                    // +0x150
	readBool("CLDisableRed", CLDisableRed);
	readBool("CLDisableGreen", CLDisableGreen);
	readBool("CLDisableBlue", CLDisableBlue);      // +0x153

	// AnimList (+0x104): with a value, a new list of the animations named
	// (strtok over ",", AnimTypeClass::FindOrAllocate, the unknown ones
	// passed over, an empty name ends it) copied in (0x5255F0); without
	// one, a copy of the list itself assigned back (0x5255F0, then
	// VectorClass's assignment 0x525060 and the counts). The TypeList's
	// word at +0x18, copied from the temporary's (never set), stays zero.
	if (ini->ReadString(section, "AnimList", "", name, listSize) != 0) {
		DynamicVectorClass<AnimTypeClass *> list(0, nullptr); // 0x525250
		for (char * token = std::strtok(name, ","); token != nullptr && *token != '\0';
			token = std::strtok(nullptr, ",")) {
			AnimTypeClass * const type = AnimTypeClass::FindOrAllocate(token); // 0x428B80
			if (type != nullptr) {
				list.AddItem(type); // 0x5253B0
			}
		}
		AnimList = DynamicVectorClass<AnimTypeClass *>(list);
	} else {
		AnimList = DynamicVectorClass<AnimTypeClass *>(AnimList);
	}

	readInt("InfDeath", InfDeath);                 // +0x120
	Deform = ini->ReadDouble(section, "Deform", Deform); // +0x98, stored as a double
	readInt("DeformThreshhold", DeformTreshold);   // +0x100 (the key's spelling)
	readBool("EMEffect", EMEffect);                // +0x154
	readBool("MindControl", MindControl);
	readBool("Poison", Poison);
	readBool("IvanBomb", IvanBomb);
	readBool("ElectricAssault", ElectricAssault);
	readBool("Parasite", Parasite);
	readBool("Temporal", Temporal);
	readBool("IsLocomotor", IsLocomotor);          // +0x15B
	Locomotor = ini->ReadClassID(section, "Locomotor", Locomotor); // +0x15C; 0x527920
	readBool("Airstrike", Airstrike);              // +0x16C
	readBool("Psychedelic", Psychedelic);
	readBool("BombDisarm", BombDisarm);
	readInt("Paralyzes", Paralyzes);               // +0x170
	readBool("Culling", Culling);                  // +0x174
	readBool("MakesDisguise", MakesDisguise);
	readBool("NukeMaker", NukeMaker);
	ProneDamage = ini->ReadDouble(section, "ProneDamage", ProneDamage); // +0xF8
	readBool("Radiation", Radiation);              // +0x177
	readBool("PsychicDamage", PsychicDamage);
	readBool("AffectsAllies", AffectsAllies);
	readBool("Bullets", Bullets);
	// LIBRARY Beta4 (NPatch Extended): no longer read (slots it reuses).
	if (!(Library::Points && Library::Beta4::Withdrawn())) {
		readBool("Veinhole", Veinhole); // +0x17B
	}
	readInt("ShakeXlo", ShakeXlo);                 // +0x17C
	readInt("ShakeXhi", ShakeXhi);
	readInt("ShakeYlo", ShakeYlo);
	readInt("ShakeYhi", ShakeYhi);                 // +0x188
	readInt("MaxDebris", MaxDebris);               // +0x1C4
	readInt("MinDebris", MinDebris);               // +0x1C8
	if (MinDebris < 0) {
		MinDebris = 0;
	}
	if (MaxDebris < MinDebris) {
		MaxDebris = MinDebris;
	}

	// DebrisTypes (+0x18C): as AnimList, with VoxelAnimTypeClass's
	// look-up (0x74B960) and the vector functions of its own instantiation
	// (0x67AC70, 0x75E6B0, the temporary emptied by Clear 0x67ABE0).
	if (ini->ReadString(section, "DebrisTypes", "", name, listSize) != 0) {
		DynamicVectorClass<VoxelAnimTypeClass *> list(0, nullptr);
		for (char * token = std::strtok(name, ","); token != nullptr && *token != '\0';
			token = std::strtok(nullptr, ",")) {
			VoxelAnimTypeClass * const type = VoxelAnimTypeClass::FindOrAllocate(token);
			if (type != nullptr) {
				list.AddItem(type);
			}
		}
		DebrisTypes = DynamicVectorClass<VoxelAnimTypeClass *>(list);
	} else {
		DebrisTypes = DynamicVectorClass<VoxelAnimTypeClass *>(DebrisTypes);
	}

	// DebrisMaximums (+0x1A8): the integer-list reader (0x475D70) with a
	// copy of the field as its default (made in line, the empty 0x524EC0
	// for the TypeList's word), assigned back.
	{
		TypeList<int> defaults(DebrisMaximums);
		TypeListIntCopyTail(defaults); // 0x524EC0
		TypeList<int> list;
		DebrisMaximums = *ini->ReadIntegerList(&list, section, "DebrisMaximums", defaults);
	}

	// Verses (+0xA0): eleven pieces split at commas, the default string at
	// 0x847C40 ("100%%" eleven times: the doubled sign is text here). A
	// piece with a '%' is its atoi times 0.01 (0x7E3808, on the x87:
	// chopped), any other its atof (the host's; see ledger/library.tsv).
	if (ini->ReadString(section, "Verses",
			"100%%,100%%,100%%,100%%,100%%,100%%,100%%,100%%,100%%,100%%,100%%", name, listSize) != 0) {
		char * piece = std::strtok(name, ",");
		for (int i = 0; i < 11; ++i) {
			if constexpr (Fixes::Enabled) {
				// FIX WarheadVersesMissingPiece: the executable hands strchr
				// the null token when there are fewer than eleven pieces (a
				// fault); this keeps the rest of Verses as it was.
				if (piece == nullptr) {
					break;
				}
			}
			if constexpr (Library::Points) {
				// LIBRARY Gamma1 (Ares 0.1): fewer than eleven pieces read,
				// the rest kept.
				if (piece == nullptr && Library::Gamma1::In_Series()) {
					break;
				}
			}
			Verses[i] = ReadVerse(piece); // inlined: 0x75CE80
			piece = std::strtok(nullptr, ",");
		}
	}
	// YRpp's unknown_bool_149: set when the fifth and seventh armors
	// (+0xC0, +0xD0) take no damage at all (fcomp with 0.0, 0x7E2800).
	unknown_bool_149 = Verses[4] == 0.0 && Verses[6] == 0.0;
	if constexpr (Library::Points) {
		// LIBRARY: the chosen libraries' own keys of this warhead.
		Library::Read_Warhead_Type(this, ini);
	}
	return true;
}

#include "swizzle/swizzlemanagerclass.h"
#include "types/savedlists.h"

#include <cstring>

// gamemd 0x75D1B0 WarheadTypeClass::WarheadTypeClass(noinit_t) (?)
void WarheadTypeClass::ConstructNoInit()
{
	AbstractTypeClass::ConstructNoInit(); // 0x410960
	SavedLists::Reset(AnimList);      // +0x104: Items 0, Capacity 0, IsInitialized, Count 0, increment 10
	SavedLists::Keep(DebrisTypes);    // +0x18C: the vtable word only
	SavedLists::Keep(DebrisMaximums); // +0x1A8
}

// gamemd 0x75E0C0 WarheadTypeClass::Load(IStream *)
long OPENYR_SYSTEM_CALL WarheadTypeClass::Load(IStream * stream)
{
	DebrisTypes.Clear();    // +0x18C, through the vtable (+0x0C)
	DebrisMaximums.Clear(); // +0x1A8
	long const result = Internal_Load(stream); // 0x410380
	if (static_cast<int>(result) < 0) {
		return result;
	}
	// The no-init constructor in place (0x75D1B0's body; the executable
	// calls the lists' constructors here: AnimList's 0x525250 with 0 and
	// null, the debris lists' 0x75E690 and 0x75E6A0, which keep the image).
	ConstructNoInit();
	// AnimList is made again unconditionally (the same constructor once
	// more), then read back.
	SavedLists::Reader reader(stream);
	SavedLists::Reset(AnimList);       // +0x104
	reader.Read(AnimList);             // AddItem 0x5253B0
	SavedLists::Reset(DebrisTypes);    // 0x67A390, TypeList<VoxelAnimTypeClass const *>()
	reader.Read(DebrisTypes);          // AddItem 0x67AD80
	SavedLists::Reset(DebrisMaximums); // 0x67A4F0, TypeList<int>()
	reader.Read(DebrisMaximums);       // AddItem 0x477EC0
	SwizzleManagerClass & swizzle = SwizzleManagerClass::Instance; // 0xB0C110; 0x6CF240
	for (int i = 0; i < AnimList.Count; ++i) { // +0x114
		swizzle.Swizzle(reinterpret_cast<void **>(&AnimList.Items[i])); // +0x108
	}
	for (int i = 0; i < DebrisTypes.Count; ++i) { // +0x19C
		swizzle.Swizzle(reinterpret_cast<void **>(&DebrisTypes.Items[i])); // +0x190
	}
	swizzle.Swizzle(reinterpret_cast<void **>(&Particle)); // +0x140
	return 0;
}

// gamemd 0x75E440 WarheadTypeClass::PointerExpired(AbstractClass *, bool)
void WarheadTypeClass::PointerExpired(AbstractClass * object, bool removed)
{
	(void)removed;
	if (object == static_cast<AbstractClass *>(static_cast<void *>(Particle))) { // +0x140, a plain compare of the words
		Particle = nullptr;
	}
	// The pointer itself is looked for (the list's FindItemIndex, slot 4,
	// compares the words); RemoveItem's steps in line.
	int index = AnimList.FindItemIndex(static_cast<AnimTypeClass *>(static_cast<void *>(object))); // +0x104
	if (index != -1 && index < AnimList.Count) { // +0x114
		--AnimList.Count;
		while (index < AnimList.Count) {
			AnimList.Items[index] = AnimList.Items[index + 1]; // +0x108
			++index;
		}
	}
}

// gamemd 0x75E2C0 WarheadTypeClass::Save(IStream *, BOOL)
long OPENYR_SYSTEM_CALL WarheadTypeClass::Save(IStream * stream, int clearDirty)
{
	long const result = Internal_Save(stream, clearDirty); // 0x410320
	if (static_cast<int>(result) < 0) {
		return result;
	}
	SavedLists::Write(stream, AnimList);       // +0x104
	SavedLists::Write(stream, DebrisTypes);    // +0x18C
	SavedLists::Write(stream, DebrisMaximums); // +0x1A8
	return 0;
}

namespace {

// The flag bytes of the image, by offset.
struct WarheadFlag
{
	int Offset;
	bool WarheadTypeClass::* Field;
};

WarheadFlag const WarheadFlags[] = {
	{0x130, &WarheadTypeClass::CausesDelayKill},
	{0x144, &WarheadTypeClass::Wall},
	{0x145, &WarheadTypeClass::WallAbsoluteDestroyer},
	{0x146, &WarheadTypeClass::PenetratesBunker},
	{0x147, &WarheadTypeClass::Wood},
	{0x148, &WarheadTypeClass::Tiberium},
	{0x149, &WarheadTypeClass::unknown_bool_149},
	{0x14A, &WarheadTypeClass::Sparky},
	{0x14B, &WarheadTypeClass::Sonic},
	{0x14C, &WarheadTypeClass::Fire},
	{0x14D, &WarheadTypeClass::Conventional},
	{0x14E, &WarheadTypeClass::Rocker},
	{0x14F, &WarheadTypeClass::DirectRocker},
	{0x150, &WarheadTypeClass::Bright},
	{0x151, &WarheadTypeClass::CLDisableRed},
	{0x152, &WarheadTypeClass::CLDisableGreen},
	{0x153, &WarheadTypeClass::CLDisableBlue},
	{0x154, &WarheadTypeClass::EMEffect},
	{0x155, &WarheadTypeClass::MindControl},
	{0x156, &WarheadTypeClass::Poison},
	{0x157, &WarheadTypeClass::IvanBomb},
	{0x158, &WarheadTypeClass::ElectricAssault},
	{0x159, &WarheadTypeClass::Parasite},
	{0x15A, &WarheadTypeClass::Temporal},
	{0x15B, &WarheadTypeClass::IsLocomotor},
	{0x16C, &WarheadTypeClass::Airstrike},
	{0x16D, &WarheadTypeClass::Psychedelic},
	{0x16E, &WarheadTypeClass::BombDisarm},
	{0x174, &WarheadTypeClass::Culling},
	{0x175, &WarheadTypeClass::MakesDisguise},
	{0x176, &WarheadTypeClass::NukeMaker},
	{0x177, &WarheadTypeClass::Radiation},
	{0x178, &WarheadTypeClass::PsychicDamage},
	{0x179, &WarheadTypeClass::AffectsAllies},
	{0x17A, &WarheadTypeClass::Bullets},
	{0x17B, &WarheadTypeClass::Veinhole},
};

} // namespace

void WarheadTypeClass::Pack_Image(unsigned char * image) const
{
	using namespace TriggerImage;
	static_assert(sizeof(ClassID) == 16);
	AbstractTypeClass::Pack_Image(image);
	std::memcpy(image + 0x98, &Deform, 8);
	std::memcpy(image + 0xA0, Verses, sizeof Verses);
	std::memcpy(image + 0xF8, &ProneDamage, 8);
	Put32(image, 0x100, static_cast<unsigned>(DeformTreshold));
	Put32(image, 0x120, static_cast<unsigned>(InfDeath));
	std::memcpy(image + 0x124, &CellSpread, 4);
	std::memcpy(image + 0x128, &CellInset, 4);
	std::memcpy(image + 0x12C, &PercentAtMax, 4);
	Put32(image, 0x134, static_cast<unsigned>(DelayKillFrames));
	std::memcpy(image + 0x138, &DelayKillAtMax, 4);
	std::memcpy(image + 0x13C, &CombatLightSize, 4);
	Put32(image, 0x140, IdOf(Particle));
	std::memcpy(image + 0x15C, &Locomotor, 16);
	Put32(image, 0x170, static_cast<unsigned>(Paralyzes));
	Put32(image, 0x17C, static_cast<unsigned>(ShakeXlo));
	Put32(image, 0x180, static_cast<unsigned>(ShakeXhi));
	Put32(image, 0x184, static_cast<unsigned>(ShakeYlo));
	Put32(image, 0x188, static_cast<unsigned>(ShakeYhi));
	Put32(image, 0x1C4, static_cast<unsigned>(MaxDebris));
	Put32(image, 0x1C8, static_cast<unsigned>(MinDebris));
	for (WarheadFlag const & flag : WarheadFlags) {
		image[flag.Offset] = this->*flag.Field ? 1 : 0;
	}
}

void WarheadTypeClass::Unpack_Image(unsigned char const * image)
{
	using namespace TriggerImage;
	AbstractTypeClass::Unpack_Image(image);
	std::memcpy(&Deform, image + 0x98, 8);
	std::memcpy(Verses, image + 0xA0, sizeof Verses);
	std::memcpy(&ProneDamage, image + 0xF8, 8);
	DeformTreshold = static_cast<int>(Get32(image, 0x100));
	InfDeath = static_cast<int>(Get32(image, 0x120));
	std::memcpy(&CellSpread, image + 0x124, 4);
	std::memcpy(&CellInset, image + 0x128, 4);
	std::memcpy(&PercentAtMax, image + 0x12C, 4);
	DelayKillFrames = static_cast<int>(Get32(image, 0x134));
	std::memcpy(&DelayKillAtMax, image + 0x138, 4);
	std::memcpy(&CombatLightSize, image + 0x13C, 4);
	Particle = FromId<ParticleSystemTypeClass>(Get32(image, 0x140));
	std::memcpy(&Locomotor, image + 0x15C, 16);
	Paralyzes = static_cast<int>(Get32(image, 0x170));
	ShakeXlo = static_cast<int>(Get32(image, 0x17C));
	ShakeXhi = static_cast<int>(Get32(image, 0x180));
	ShakeYlo = static_cast<int>(Get32(image, 0x184));
	ShakeYhi = static_cast<int>(Get32(image, 0x188));
	MaxDebris = static_cast<int>(Get32(image, 0x1C4));
	MinDebris = static_cast<int>(Get32(image, 0x1C8));
	for (WarheadFlag const & flag : WarheadFlags) {
		this->*flag.Field = image[flag.Offset] != 0;
	}
}

// gamemd 0x75CE80 WarheadTypeClass::ReadVerse(char const *) (?)
double WarheadTypeClass::ReadVerse(char const * piece)
{
	if (std::strchr(piece, '%') != nullptr) { // 0x7CAF30
		return FPU::Chop_Multiply(static_cast<double>(std::atoi(piece)), 0.01); // 0x7C9BFD; 0x7E3808
	}
	return FPU::Atof(piece); // 0x7C9D66
}
