#include "types/warheadtypeclass.h"

#include "types/technotypeclass.h"

#include "runtime/crc.h"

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
	Locomotor = ClassID{0x4A582747, 0x9839, 0x11D1, {0xB7, 0x09, 0x00, 0xA0, 0x24, 0xDD, 0xAF, 0xD1}}; // +0x15C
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
	return 0;
}

// gamemd 0x75E080 WarheadTypeClass::GetClassID(ClassID *) const
long WarheadTypeClass::GetClassID(ClassID * id) const
{
	if (id == nullptr) {
		return static_cast<long>(0x80004003u);  // E_POINTER
	}
	// The four dwords 0xA8C54DA4, 0x11D20F7B, 0x60007281, 0xB55B0508.
	*id = ClassID{0xA8C54DA4, 0x0F7B, 0x11D2, {0x81, 0x72, 0x00, 0x60, 0x08, 0x05, 0x5B, 0xB5}};
	return 0;
}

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

#include "runtime/pending.h"

// pending 0x75D3A0 WarheadTypeClass::LoadFromINI(INIClass *)
bool WarheadTypeClass::LoadFromINI(INIClass * ini)
{
	return Pending::Call<bool>(0x75D3A0, this, ini);
}
