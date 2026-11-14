#include "terraintype/terraintypeclass.h"

#include "game/initialvalues.h"

DynamicVectorClass<TerrainTypeClass *> & TerrainTypeClass::Array = InitialValues::g_a8e318; // 0xA8E318

// gamemd 0x71DA80 TerrainTypeClass::TerrainTypeClass(char const *)
TerrainTypeClass::TerrainTypeClass(char const * id)
	: ObjectTypeClass(id) // 0x5F7090
{
	ArrayIndex = -1;                  // +0x294
	Foundation = 0;                   // +0x298
	RadarColor = ColorStruct{0, 0, 0}; // +0x29C
	TemperateOccupationBits = 7;      // +0x2A8
	SnowOccupationBits = 7;           // +0x2AC
	AnimationRate = 0;                // +0x2A0
	AnimationProbability = 0.0f;      // +0x2A4 (a zero dword)
	WaterBound = false;               // +0x2B0
	SpawnsTiberium = false;
	IsFlammable = false;
	IsAnimated = false;
	IsVeinhole = false;               // +0x2B4
	FoundationData = nullptr;         // +0x2B8
	Create_ID(); // 0x410230
	Selectable = false;     // +0x230
	IsLogic = true;         // +0x234
	RadarInvisible = true;  // +0x22F
	LegalTarget = false;    // +0x231
	Insignificant = true;   // +0x232
	Array.AddItem(this); // 0xA8E318, inline AddItem
	// The search is inlined: the first entry that is this type.
	ArrayIndex = -1;
	for (int i = 0; i < Array.Count; ++i) {
		if (Array.Items[i] == this) {
			ArrayIndex = i;
			break;
		}
	}
	Strength = -1; // +0xA0
	Armor = 6;     // +0x9C
}

// gamemd 0x71DE40 TerrainTypeClass::GetFoundationData(bool) const
CellStruct * TerrainTypeClass::GetFoundationData(bool includeBib) const
{
	(void)includeBib; // not read
	CellStruct * const data = FoundationData;
	if (data == nullptr) {
		// The fallback is a function-local static of the executable at
		// 0xB0ED78, initialized on the first call to the terminator alone.
		static CellStruct terminator[1] = {{0x7FFF, 0x7FFF}};
		return terminator;
	}
	return data;
}

#include "runtime/vectorclass.h"

// The vector functions the executable holds for TerrainTypeClass *: each is a
// template body of runtime/vectorclass.h again (tools/vectors.py compared its
// normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x4F06B0 VectorClass<TerrainTypeClass *>::~VectorClass() (deleting)
// gamemd 0x4F0700 DynamicVectorClass<TerrainTypeClass *>::~DynamicVectorClass() (deleting)
template VectorClass<TerrainTypeClass *>::~VectorClass();
// gamemd 0x4ED600 VectorClass<TerrainTypeClass *>::operator==(VectorClass<TerrainTypeClass *> const &) const
template bool VectorClass<TerrainTypeClass *>::operator==(VectorClass<TerrainTypeClass *> const &) const;
// gamemd 0x4ED640 VectorClass<TerrainTypeClass *>::SetCapacity(int, TerrainTypeClass * *)
template bool VectorClass<TerrainTypeClass *>::SetCapacity(int, TerrainTypeClass * *);
// gamemd 0x4ED780 DynamicVectorClass<TerrainTypeClass *>::SetCapacity(int, TerrainTypeClass * *)
template bool DynamicVectorClass<TerrainTypeClass *>::SetCapacity(int, TerrainTypeClass * *);
// gamemd 0x4ED6F0 VectorClass<TerrainTypeClass *>::Clear()
template void VectorClass<TerrainTypeClass *>::Clear();
// gamemd 0x4E8D20 DynamicVectorClass<TerrainTypeClass *>::Clear()
template void DynamicVectorClass<TerrainTypeClass *>::Clear();
// gamemd 0x4ED720 VectorClass<TerrainTypeClass *>::FindItemIndex(TerrainTypeClass * const &) const
template int VectorClass<TerrainTypeClass *>::FindItemIndex(TerrainTypeClass * const &) const;
// gamemd 0x4ED830 DynamicVectorClass<TerrainTypeClass *>::FindItemIndex(TerrainTypeClass * const &) const
template int DynamicVectorClass<TerrainTypeClass *>::FindItemIndex(TerrainTypeClass * const &) const;
// gamemd 0x4ED760 VectorClass<TerrainTypeClass *>::GetItemIndex(TerrainTypeClass * const *) const
// gamemd 0x4E8D50 VectorClass<TerrainTypeClass *>::GetItemIndex(TerrainTypeClass * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<TerrainTypeClass *>::GetItemIndex(TerrainTypeClass * const *) const;
// gamemd 0x4E8D70 VectorClass<TerrainTypeClass *>::GetItem(int) const
template TerrainTypeClass * VectorClass<TerrainTypeClass *>::GetItem(int) const;

// The vector functions the executable holds for TerrainTypeClass const *: each
// is a template body of runtime/vectorclass.h again (tools/vectors.py compared
// its normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x67C150 VectorClass<TerrainTypeClass const *>::~VectorClass() (deleting)
// gamemd 0x67C1A0 DynamicVectorClass<TerrainTypeClass const *>::~DynamicVectorClass() (deleting)
// gamemd 0x67AA30 TypeList<TerrainTypeClass const *>::~TypeList() (deleting)
template VectorClass<TerrainTypeClass const *>::~VectorClass();
// gamemd 0x67B1F0 VectorClass<TerrainTypeClass const *>::operator==(VectorClass<TerrainTypeClass const *> const &) const
template bool VectorClass<TerrainTypeClass const *>::operator==(VectorClass<TerrainTypeClass const *> const &) const;
// gamemd 0x67B230 VectorClass<TerrainTypeClass const *>::SetCapacity(int, TerrainTypeClass const * *)
template bool VectorClass<TerrainTypeClass const *>::SetCapacity(int, TerrainTypeClass const * *);
// gamemd 0x67B3D0 DynamicVectorClass<TerrainTypeClass const *>::SetCapacity(int, TerrainTypeClass const * *)
template bool DynamicVectorClass<TerrainTypeClass const *>::SetCapacity(int, TerrainTypeClass const * *);
// gamemd 0x67B2E0 VectorClass<TerrainTypeClass const *>::Clear()
template void VectorClass<TerrainTypeClass const *>::Clear();
// gamemd 0x67A930 DynamicVectorClass<TerrainTypeClass const *>::Clear()
template void DynamicVectorClass<TerrainTypeClass const *>::Clear();
// gamemd 0x67B310 VectorClass<TerrainTypeClass const *>::FindItemIndex(TerrainTypeClass const * const &) const
template int VectorClass<TerrainTypeClass const *>::FindItemIndex(TerrainTypeClass const * const &) const;
// gamemd 0x67B4D0 DynamicVectorClass<TerrainTypeClass const *>::FindItemIndex(TerrainTypeClass const * const &) const
template int DynamicVectorClass<TerrainTypeClass const *>::FindItemIndex(TerrainTypeClass const * const &) const;
// gamemd 0x67B350 VectorClass<TerrainTypeClass const *>::GetItemIndex(TerrainTypeClass const * const *) const
// gamemd 0x67A960 VectorClass<TerrainTypeClass const *>::GetItemIndex(TerrainTypeClass const * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<TerrainTypeClass const *>::GetItemIndex(TerrainTypeClass const * const *) const;
// gamemd 0x67A980 VectorClass<TerrainTypeClass const *>::GetItem(int) const
template TerrainTypeClass const * VectorClass<TerrainTypeClass const *>::GetItem(int) const;
// The constructor RulesClass's terrain list is built with (wave 14a; the
// body of 0x477BE0 again, its vtable 0x7F0D9C).
// gamemd 0x67C430 VectorClass<TerrainTypeClass const *>::VectorClass(int, TerrainTypeClass const * *)
template VectorClass<TerrainTypeClass const *>::VectorClass(int, TerrainTypeClass const * *);
