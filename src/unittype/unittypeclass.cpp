#include "unittype/unittypeclass.h"

#include "cell/cellclass.h"
#include "platform/stricmp.h"

DynamicVectorClass<UnitTypeClass *> UnitTypeClass::Array;

// gamemd 0x7470D0 UnitTypeClass::UnitTypeClass(char const *)
UnitTypeClass::UnitTypeClass(char const * id)
	: TechnoTypeClass(id, -1) // 0x710AF0, no speed type
{
	ArrayIndex = -1;                                       // +0xDF8
	MovementRestrictedTo = static_cast<LandType>(-1);      // +0xDFC
	HalfDamageSmokeLocation = CoordStruct{0, 0, 0};        // +0xE00
	Passive = false;                                       // +0xE0C
	CrateGoodie = false;
	Harvester = false;
	Weeder = false;
	unknown_E10 = false;                                   // +0xE10
	HasTurret = false;
	DeployToFire = false;
	IsSimpleDeployer = false;
	IsTilter = true;                                       // +0xE14
	UseTurretShadow = false;
	TooBigToFitUnderBridge = false;
	CanBeach = false;
	SmallVisceroid = false;                                // +0xE18
	LargeVisceroid = false;
	CarriesCrate = false;
	NonVehicle = false;
	StandingFrames = 0;                                    // +0xE1C
	DeathFrames = 0;
	DeathFrameRate = 1;                                    // +0xE24
	StartStandFrame = -1;                                  // +0xE28
	StartWalkFrame = -1;
	StartFiringFrame = -1;
	StartDeathFrame = -1;
	MaxDeathCounter = -1;                                  // +0xE38
	Facings = 8;                                           // +0xE3C
	AltImage = nullptr;                                    // +0xE58
	WalkFrames = 12;                                       // +0xE5C
	FiringFrames = 0;
	AltImageFile[0] = '\0';                                // +0xE5E
	Create_ID(); // 0x410230
	RotCount = 0x20; // +0x718
	Array.AddItem(this); // 0xA83CE0, inline AddItem
	// The search is inlined: the first entry that is this type.
	ArrayIndex = -1;
	for (int i = 0; i < Array.Count; ++i) {
		if (Array.Items[i] == this) {
			ArrayIndex = i;
			break;
		}
	}
	FiringSyncFrame[0] = -1; // +0xE40
	FiringSyncFrame[1] = -1;
	BurstDelay[0] = -1;      // +0xE48
	BurstDelay[1] = -1;
	BurstDelay[2] = -1;
	BurstDelay[3] = -1;
	ImmuneToPsionics = false;       // +0xD35
	ImmuneToPsionicWeapons = false; // +0xD36
	ImmuneToPoison = false;         // +0xD3B
	Parasiteable = true;            // +0xD38
	Organic = false;                // +0xD97
	ConsideredAircraft = false;     // +0xD96
	Bunkerable = true;              // +0xD2E
}

// gamemd 0x747370 UnitTypeClass::FindIndex(char const *)
int UnitTypeClass::FindIndex(char const * name)
{
	if (name != nullptr) {
		for (int i = 0; i < Array.Count; ++i) {
			if (Platform_Stricmp(Array.Items[i]->ID, name) == 0) { // +0x24
				return i;
			}
		}
	}
	return -1;
}

// gamemd 0x747F30 UnitTypeClass::GetClassID(CLSID *) const
long UnitTypeClass::GetClassID(ClassID * id) const
{
	if (id == nullptr) {
		return static_cast<long>(0x80004003u); // E_POINTER
	}
	// The four dwords: DCBD42EA, 11D20546, 6000A4AC, B55B0508.
	*id = ClassID{0xDCBD42EAu, 0x0546, 0x11D2, {0xAC, 0xA4, 0x00, 0x60, 0x08, 0x05, 0x5B, 0xB5}};
	return 0;
}

#include "map/mapclass.h"

// gamemd 0x747EB0 UnitTypeClass::vt_entry_6C(CoordStruct *, CoordStruct *) const
CoordStruct * UnitTypeClass::vt_entry_6C(CoordStruct * dest, CoordStruct * source) const
{
	CoordStruct coords = *source;
	// The ground height is asked twice (once to compare, once to store).
	if (coords.Z < MapClass::Instance.GetZPos(coords)) { // 0x578080
		coords.Z = MapClass::Instance.GetZPos(coords);
	}
	*dest = coords;
	return dest;
}

// gamemd 0x748190 UnitTypeClass::~UnitTypeClass() (deleting)
UnitTypeClass::~UnitTypeClass()
{
	AbstractClass::AnnounceExpiredPointer(this, true); // 0x7258D0
	// Array's search (its slot 4) and DynamicVectorClass::RemoveItem
	// inlined (0xA83CE0).
	UnitTypeClass * const self = this;
	int const index = Array.FindItemIndex(self);
	if (index != -1 && index < Array.Count) {
		Array.RemoveItem(index);
	}
	// TechnoTypeClass::~TechnoTypeClass (0x711AE0) follows; the block is
	// freed when bit 0 of the argument is set.
}

#include "runtime/gamenew.h"

// gamemd 0x7480D0 UnitTypeClass::FindOrAllocate(char const *)
UnitTypeClass * UnitTypeClass::FindOrAllocate(char const * name)
{
	// The two names that mean no type: the strings at 0x817474 and
	// 0x817694.
	if (Platform_Stricmp("<none>", name) == 0 || Platform_Stricmp("none", name) == 0) {
		return nullptr;
	}
	for (int i = 0; i < Array.Count; ++i) { // 0xA83CF0
		if (Platform_Stricmp(Array.Items[i]->ID, name) == 0) { // +0x24
			return Array.Items[i];
		}
	}
	return GameNew<UnitTypeClass>(name); // 0xE78 bytes; 0x7470D0
}

#include "game/initialvalues.h"
#include "rules/rulesclass.h"

// gamemd 0x747590 UnitTypeClass::vt_entry_78(CoordStruct *) const
CoordStruct * UnitTypeClass::vt_entry_78(CoordStruct * result) const
{
	// MaxDimension minus a quarter of it, the quarter rounded toward zero
	// (the sign-biased sar of a signed division by 4), capped at 60.
	int size = MaxDimension;
	size -= size / 4;
	if (size > 59) {
		size = 60;
	}
	*result = CoordStruct{size, size, size};
	return result;
}

// gamemd 0x7475D0 UnitTypeClass::Dimension2(CoordStruct *) const
CoordStruct * UnitTypeClass::Dimension2(CoordStruct * result) const
{
	*result = CoordStruct{0x100, 0x100, InitialValues::g_b1d138 * 2};
	return result;
}

// gamemd 0x747F20 UnitTypeClass::GetRepairStep() const
int UnitTypeClass::GetRepairStep() const
{
	return RulesClass::Instance->RepairStep;
}

#include "runtime/crc.h"

// gamemd 0x747F70 UnitTypeClass::ComputeCRC(CRCEngine &) const
void UnitTypeClass::ComputeCRC(CRCEngine & crc) const
{
	TechnoTypeClass::ComputeCRC(crc); // 0x7171A0
	crc(static_cast<int>(MovementRestrictedTo)); // +0xDFC
	crc(Passive);          // +0xE0C
	crc(CrateGoodie);      // +0xE0D
	crc(Harvester);        // +0xE0E
	crc(Weeder);           // +0xE0F
	crc(unknown_E10);      // +0xE10
	crc(HasTurret);        // +0xE11
	crc(IsTilter);         // +0xE14 (before +0xE13)
	crc(IsSimpleDeployer); // +0xE13
	crc(UseTurretShadow);  // +0xE15
}

#include "runtime/vectorclass.h"

// The vector functions the executable holds for UnitTypeClass *: each is a
// template body of runtime/vectorclass.h again (tools/vectors.py compared its
// normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x4F0890 VectorClass<UnitTypeClass *>::~VectorClass() (deleting)
// gamemd 0x4F08E0 DynamicVectorClass<UnitTypeClass *>::~DynamicVectorClass() (deleting)
template VectorClass<UnitTypeClass *>::~VectorClass();
// gamemd 0x4EDD20 VectorClass<UnitTypeClass *>::operator==(VectorClass<UnitTypeClass *> const &) const
template bool VectorClass<UnitTypeClass *>::operator==(VectorClass<UnitTypeClass *> const &) const;
// gamemd 0x4EDD60 VectorClass<UnitTypeClass *>::SetCapacity(int, UnitTypeClass * *)
template bool VectorClass<UnitTypeClass *>::SetCapacity(int, UnitTypeClass * *);
// gamemd 0x4EDEA0 DynamicVectorClass<UnitTypeClass *>::SetCapacity(int, UnitTypeClass * *)
template bool DynamicVectorClass<UnitTypeClass *>::SetCapacity(int, UnitTypeClass * *);
// gamemd 0x4EDE10 VectorClass<UnitTypeClass *>::Clear()
template void VectorClass<UnitTypeClass *>::Clear();
// gamemd 0x4E8E40 DynamicVectorClass<UnitTypeClass *>::Clear()
template void DynamicVectorClass<UnitTypeClass *>::Clear();
// gamemd 0x4EDE40 VectorClass<UnitTypeClass *>::FindItemIndex(UnitTypeClass * const &) const
template int VectorClass<UnitTypeClass *>::FindItemIndex(UnitTypeClass * const &) const;
// gamemd 0x4EDF50 DynamicVectorClass<UnitTypeClass *>::FindItemIndex(UnitTypeClass * const &) const
template int DynamicVectorClass<UnitTypeClass *>::FindItemIndex(UnitTypeClass * const &) const;
// gamemd 0x4EDE80 VectorClass<UnitTypeClass *>::GetItemIndex(UnitTypeClass * const *) const
// gamemd 0x4E8E70 VectorClass<UnitTypeClass *>::GetItemIndex(UnitTypeClass * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<UnitTypeClass *>::GetItemIndex(UnitTypeClass * const *) const;
// gamemd 0x4E8E90 VectorClass<UnitTypeClass *>::GetItem(int) const
template UnitTypeClass * VectorClass<UnitTypeClass *>::GetItem(int) const;

// The vector functions the executable holds for UnitTypeClass const *: each is
// a template body of runtime/vectorclass.h again (tools/vectors.py compared
// its normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x512B30 VectorClass<UnitTypeClass const *>::~VectorClass() (deleting)
// gamemd 0x5131F0 DynamicVectorClass<UnitTypeClass const *>::~DynamicVectorClass() (deleting)
// gamemd 0x512A40 TypeList<UnitTypeClass const *>::~TypeList() (deleting)
template VectorClass<UnitTypeClass const *>::~VectorClass();
// gamemd 0x513010 VectorClass<UnitTypeClass const *>::operator==(VectorClass<UnitTypeClass const *> const &) const
template bool VectorClass<UnitTypeClass const *>::operator==(VectorClass<UnitTypeClass const *> const &) const;
// gamemd 0x513130 VectorClass<UnitTypeClass const *>::FindItemIndex(UnitTypeClass const * const &) const
template int VectorClass<UnitTypeClass const *>::FindItemIndex(UnitTypeClass const * const &) const;
// gamemd 0x513170 VectorClass<UnitTypeClass const *>::GetItemIndex(UnitTypeClass const * const *) const
// gamemd 0x512930 VectorClass<UnitTypeClass const *>::GetItemIndex(UnitTypeClass const * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<UnitTypeClass const *>::GetItemIndex(UnitTypeClass const * const *) const;
// gamemd 0x512950 VectorClass<UnitTypeClass const *>::GetItem(int) const
template UnitTypeClass const * VectorClass<UnitTypeClass const *>::GetItem(int) const;

#include "unit/unitclass.h"
#include "scenario/scenarioclass.h"

// gamemd 0x747560 UnitTypeClass::CreateObject(HouseClass *)
ObjectClass * UnitTypeClass::CreateObject(HouseClass * owner)
{
	return GameNew<UnitClass>(this, owner); // operator new(0x8E8), 0x7353C0
}

// gamemd 0x7474B0 UnitTypeClass::SpawnAtMapCoords(CellStruct *, HouseClass *)
bool UnitTypeClass::SpawnAtMapCoords(CellStruct * cell, HouseClass * owner)
{
	UnitClass * const unit = GameNew<UnitClass>(this, owner); // operator new(0x8E8), 0x7353C0
	if (unit == nullptr) {
		return false;
	}
	// A random byte of the scenario's generator becomes the high byte of a
	// direction and is rounded back to one of 256, which is that byte
	// again. The padding word of the direction is the high word of the
	// owner argument's stack slot; the mask drops it.
	DirStruct facing;
	facing.Raw = static_cast<unsigned short>((ScenarioClass::Instance->Random.Random() & 0xFF) << 8); // +0x218, 0x65C780
	facing.Padding = 0;
	unsigned const dir = (((static_cast<unsigned>(facing.Raw) >> 7) + 1) >> 1) & 0xFF;
	CoordStruct const coords{cell->X * 0x100 + 0x80, cell->Y * 0x100 + 0x80, 0};
	return unit->Unlimbo(coords, static_cast<DirType>(dir)); // slot 54
}
