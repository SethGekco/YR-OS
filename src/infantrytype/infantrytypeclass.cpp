#include "infantrytype/infantrytypeclass.h"

#include "platform/stricmp.h"

DynamicVectorClass<InfantryTypeClass *> InfantryTypeClass::Array;

// gamemd 0x523C90 InfantryTypeClass::FindIndex(char const *)
int InfantryTypeClass::FindIndex(char const * name)
{
	if (name == nullptr) {
		return -1;
	}
	// The strings at 0x817474 and 0x817694.
	if (Platform_Stricmp(name, "<none>") == 0 || Platform_Stricmp(name, "none") == 0) { // 0x7C8D20
		return -1;
	}
	for (int i = 0; i < Array.Count; ++i) { // 0xA8E358
		if (Platform_Stricmp(Array.Items[i]->ID, name) == 0) { // +0x24
			return i;
		}
	}
	return -1;
}

// gamemd 0x523C20 InfantryTypeClass::GetFoundationData(bool) const
CellStruct * InfantryTypeClass::GetFoundationData(bool includeBib) const
{
	(void)includeBib;
	static CellStruct data[2] = {{0, 0}, {0x7FFF, 0x7FFF}};
	return data;
}

#include "runtime/vectorclass.h"

// The vector functions the executable holds for InfantryTypeClass *: each is a
// template body of runtime/vectorclass.h again (tools/vectors.py compared its
// normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x4F09D0 VectorClass<InfantryTypeClass *>::~VectorClass() (deleting)
// gamemd 0x4F0A20 DynamicVectorClass<InfantryTypeClass *>::~DynamicVectorClass() (deleting)
template VectorClass<InfantryTypeClass *>::~VectorClass();
// gamemd 0x4EE1E0 VectorClass<InfantryTypeClass *>::operator==(VectorClass<InfantryTypeClass *> const &) const
template bool VectorClass<InfantryTypeClass *>::operator==(VectorClass<InfantryTypeClass *> const &) const;
// gamemd 0x4EE220 VectorClass<InfantryTypeClass *>::SetCapacity(int, InfantryTypeClass * *)
template bool VectorClass<InfantryTypeClass *>::SetCapacity(int, InfantryTypeClass * *);
// gamemd 0x4EE360 DynamicVectorClass<InfantryTypeClass *>::SetCapacity(int, InfantryTypeClass * *)
template bool DynamicVectorClass<InfantryTypeClass *>::SetCapacity(int, InfantryTypeClass * *);
// gamemd 0x4EE2D0 VectorClass<InfantryTypeClass *>::Clear()
template void VectorClass<InfantryTypeClass *>::Clear();
// gamemd 0x4E8F00 DynamicVectorClass<InfantryTypeClass *>::Clear()
template void DynamicVectorClass<InfantryTypeClass *>::Clear();
// gamemd 0x4EE300 VectorClass<InfantryTypeClass *>::FindItemIndex(InfantryTypeClass * const &) const
template int VectorClass<InfantryTypeClass *>::FindItemIndex(InfantryTypeClass * const &) const;
// gamemd 0x4EE410 DynamicVectorClass<InfantryTypeClass *>::FindItemIndex(InfantryTypeClass * const &) const
template int DynamicVectorClass<InfantryTypeClass *>::FindItemIndex(InfantryTypeClass * const &) const;
// gamemd 0x4EE340 VectorClass<InfantryTypeClass *>::GetItemIndex(InfantryTypeClass * const *) const
// gamemd 0x4E8F30 VectorClass<InfantryTypeClass *>::GetItemIndex(InfantryTypeClass * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<InfantryTypeClass *>::GetItemIndex(InfantryTypeClass * const *) const;
// gamemd 0x4E8F50 VectorClass<InfantryTypeClass *>::GetItem(int) const
template InfantryTypeClass * VectorClass<InfantryTypeClass *>::GetItem(int) const;

// The vector functions the executable holds for InfantryTypeClass const *:
// each is a template body of runtime/vectorclass.h again (tools/vectors.py
// compared its normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x512AE0 VectorClass<InfantryTypeClass const *>::~VectorClass() (deleting)
// gamemd 0x512E20 DynamicVectorClass<InfantryTypeClass const *>::~DynamicVectorClass() (deleting)
// gamemd 0x5129F0 TypeList<InfantryTypeClass const *>::~TypeList() (deleting)
template VectorClass<InfantryTypeClass const *>::~VectorClass();
// gamemd 0x512C40 VectorClass<InfantryTypeClass const *>::operator==(VectorClass<InfantryTypeClass const *> const &) const
template bool VectorClass<InfantryTypeClass const *>::operator==(VectorClass<InfantryTypeClass const *> const &) const;
// gamemd 0x512D60 VectorClass<InfantryTypeClass const *>::FindItemIndex(InfantryTypeClass const * const &) const
template int VectorClass<InfantryTypeClass const *>::FindItemIndex(InfantryTypeClass const * const &) const;
// gamemd 0x512DA0 VectorClass<InfantryTypeClass const *>::GetItemIndex(InfantryTypeClass const * const *) const
// gamemd 0x5128D0 VectorClass<InfantryTypeClass const *>::GetItemIndex(InfantryTypeClass const * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<InfantryTypeClass const *>::GetItemIndex(InfantryTypeClass const * const *) const;
// gamemd 0x5128F0 VectorClass<InfantryTypeClass const *>::GetItem(int) const
template InfantryTypeClass const * VectorClass<InfantryTypeClass const *>::GetItem(int) const;

#include "game/initialvalues.h"
#include "map/mapclass.h"
#include "rules/rulesclass.h"

// gamemd 0x524790 InfantryTypeClass::GetRepairStep() const
int InfantryTypeClass::GetRepairStep() const
{
	return RulesClass::Instance->IRepairStep; // 0x8871E0; +0x16D8
}

// gamemd 0x524C70 InfantryTypeClass::GetClassID(ClassID *) const
long InfantryTypeClass::GetClassID(ClassID * id) const
{
	if (id == nullptr) {
		return static_cast<long>(0x80004003u); // E_POINTER
	}
	// The four dwords 0xAE8B33D8, 0x11D2061C, 0x6000A4AC, 0xB55B0508.
	*id = ClassID{0xAE8B33D8u, 0x061C, 0x11D2, {0xAC, 0xA4, 0x00, 0x60, 0x08, 0x05, 0x5B, 0xB5}};
	return 0;
}

// gamemd 0x5247D0 InfantryTypeClass::vt_entry_6C(CoordStruct *, CoordStruct *) const
CoordStruct * InfantryTypeClass::vt_entry_6C(CoordStruct * dest, CoordStruct * source) const
{
	CoordStruct where = *source;
	if (where.Z < MapClass::Instance.GetZPos(where)) { // 0x87F7E8; 0x578080
		where.Z = MapClass::Instance.GetZPos(where);
	}
	*dest = where;
	return dest;
}

// gamemd 0x524760 InfantryTypeClass::Dimension2(CoordStruct *) const
CoordStruct * InfantryTypeClass::Dimension2(CoordStruct * result) const
{
	*result = CoordStruct{0x55, 0x55, InitialValues::g_a8f2cc * 2}; // 0xA8F2CC
	return result;
}

// gamemd 0x5247B0 InfantryTypeClass::CanUseWaypoint() const
bool InfantryTypeClass::CanUseWaypoint() const
{
	return TechnoTypeClass::CanUseWaypoint(); // a jump to 0x711E80
}

// gamemd 0x5247C0 InfantryTypeClass::CanAttackMove() const
bool InfantryTypeClass::CanAttackMove() const
{
	return TechnoTypeClass::CanAttackMove(); // a jump to 0x711E90
}

#include "cell/cellclass.h"
#include "infantry/infantryclass.h"
#include "runtime/crc.h"
#include "runtime/gamenew.h"

// gamemd 0x523B10 InfantryTypeClass::CreateObject(HouseClass *)
ObjectClass * InfantryTypeClass::CreateObject(HouseClass * owner)
{
	return GameNew<InfantryClass>(this, owner); // operator new(0x6F0), 0x517A50
}

// gamemd 0x523B40 InfantryTypeClass::SpawnAtMapCoords(CellStruct *, HouseClass *)
bool InfantryTypeClass::SpawnAtMapCoords(CellStruct * mapCoords, HouseClass * owner)
{
	InfantryClass * const soldier = GameNew<InfantryClass>(this, owner); // operator new(0x6F0), 0x517A50
	if (soldier == nullptr) {
		return false;
	}
	CoordStruct const centre{mapCoords->X * 0x100 + 0x80, mapCoords->Y * 0x100 + 0x80, 0};
	CoordStruct spot;
	MapClass::Instance.GetTargetCell(Point2D{centre.X, centre.Y}) // 0x565730
		->FindInfantrySubposition(&spot, centre, false, false, false); // 0x481180
	// The "no spot" answer: the CoordStruct at 0xA8F280.
	if (spot.X != InitialValues::g_a8f280 || spot.Y != InitialValues::g_a8f284 || spot.Z != InitialValues::g_a8f288) {
		return soldier->Unlimbo(spot, static_cast<DirType>(0x40)); // slot 54
	}
	delete soldier; // slot 8 with 1
	return false;
}

// gamemd 0x524840 InfantryTypeClass::ComputeCRC(CRCEngine &) const
void InfantryTypeClass::ComputeCRC(CRCEngine & crc) const
{
	TechnoTypeClass::ComputeCRC(crc); // 0x7171A0
	crc(Pip); // +0xDFC
	// The sequences' bytes (0x4A1DE0); the original reads them through
	// the pointer unchecked, a type without art has none to read here.
	if (Sequence != nullptr) { // +0xE3C
		crc(Sequence, static_cast<int>(sizeof(SequenceStruct))); // 0x5E8
	}
	crc(FireUp);             // +0xE40
	crc(FireProne);          // +0xE44
	crc(VoiceComment.Count); // +0xE98
	crc(DeadBodies.Count);   // +0xE60
	crc(DeathAnims.Count);   // +0xE7C
	crc(Fearless);           // +0xEBC
	crc(Crawls);             // +0xEBD
	crc(Infiltrate);         // +0xEBE
	crc(Fraidycat);          // +0xEBF
	crc(TiberiumProof);      // +0xEC0
	crc(Civilian);           // +0xEC1
	crc(C4);                 // +0xEC2
	crc(Engineer);           // +0xEC3
	crc(Agent);              // +0xEC4
	crc(Thief);              // +0xEC5
	crc(VehicleThief);       // +0xEC6
}
