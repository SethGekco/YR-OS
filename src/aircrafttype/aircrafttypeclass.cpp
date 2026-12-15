#include "aircrafttype/aircrafttypeclass.h"

#include "library/delta3.h"
#include "library/library.h"
#include "platform/stricmp.h"
#include "saveload/classids.h"
#include "types/technotypeclass.h"  // ClassID

#include <new>

// gamemd 0x4E73E0 AircraftTypeClass::Array initializer (?)
// gamemd 0x4E7420 AircraftTypeClass::Array exit routine (?)
DynamicVectorClass<AircraftTypeClass *> AircraftTypeClass::Array;

// gamemd 0x41CAA0 AircraftTypeClass::FindIndex(char const *)
int AircraftTypeClass::FindIndex(char const * name)
{
	if (name != nullptr) {
		for (int i = 0; i < Array.Count; ++i) { // 0xA8B228
			if (Platform_Stricmp(Array.Items[i]->ID, name) == 0) { // +0x24; 0x7C8D20
				return i;
			}
		}
	}
	return -1;
}

// gamemd 0x41CB70 AircraftTypeClass::GetFoundationData(bool) const
CellStruct * AircraftTypeClass::GetFoundationData(bool includeBib) const
{
	(void)includeBib;
	// gamemd 0x41CBD0 AircraftTypeClass::GetFoundationData data exit routine (?)
	// (the destructor the static registers with atexit is a lone `ret`)
	static CellStruct data[2] = {{0, 0}, {0x7FFF, 0x7FFF}};
	return data;
}

void * AircraftTypeClass::LeftRotor = nullptr;  // 0x889F5C
void * AircraftTypeClass::RightRotor = nullptr; // 0x889F60

// gamemd 0x41C8B0 AircraftTypeClass::AircraftTypeClass(char const *)
AircraftTypeClass::AircraftTypeClass(char const * id)
	: TechnoTypeClass(id, 4) // 0x710AF0, Winged
{
	ArrayIndex = -1;        // +0xDF8
	Carryall = false;       // +0xDFC
	Rotors = false;         // +0xE08
	CustomRotor = false;    // +0xE09
	Landable = false;       // +0xE0A
	FlyBy = false;          // +0xE0B
	FlyBack = false;        // +0xE0C
	AirportBound = false;   // +0xE0D
	Fighter = false;        // +0xE0E
	Create_ID(); // 0x410230
	Array.AddItem(this); // 0xA8B218, inline AddItem
	// The search is inlined: the first entry that is this type.
	ArrayIndex = -1;
	for (int i = 0; i < Array.Count; ++i) {
		if (Array.Items[i] == this) {
			ArrayIndex = i;
			break;
		}
	}
	Parasiteable = true;            // +0xD38
	ConsideredAircraft = true;      // +0xD96
	MoveToShroud = false;           // +0xC8D
	RotCount = 0x20;                // +0x718
	Trailer = nullptr;              // +0xE00
	SpawnDelay = 3;                 // +0xE04
	ImmuneToPsionics = false;       // +0xD35
	ImmuneToPsionicWeapons = false; // +0xD36
	ImmuneToPoison = false;         // +0xD3B
	Organic = false;                // +0xD97
	Bunkerable = false;             // +0xD2E
}

#include "mix/mixfileclass.h"

// gamemd 0x41CAF0 AircraftTypeClass::Load_Rotors() (?)
void AircraftTypeClass::Load_Rotors()
{
	LeftRotor = MixFileClass::Retrieve("LROTOR.SHP", false);  // 0x817FE4; 0x5B40B0
	RightRotor = MixFileClass::Retrieve("RROTOR.SHP", false); // 0x817FD8
}

#include "runtime/crc.h"

// gamemd 0x41CDB0 AircraftTypeClass::ComputeCRC(CRCEngine &) const
void AircraftTypeClass::ComputeCRC(CRCEngine & crc) const
{
	TechnoTypeClass::ComputeCRC(crc); // 0x7171A0
	crc(Rotors);        // +0xE08; 0x4A1CA0
	crc(CustomRotor);   // +0xE09
	crc(Landable);      // +0xE0A
	crc(AirportBound);  // +0xE0D
	crc(Fighter);       // +0xE0E
	crc(ArrayIndex);    // +0xDF8; 0x4A1D50
}

#include "game/initialvalues.h"

// gamemd 0x41CBF0 AircraftTypeClass::Dimension2(CoordStruct *) const
CoordStruct * AircraftTypeClass::Dimension2(CoordStruct * result) const
{
	*result = CoordStruct{0x100, 0x100, InitialValues::g_889f58 * 2};
	return result;
}

#include "aircraft/aircraftclass.h"
#include "runtime/gamenew.h"

// gamemd 0x41CB20 AircraftTypeClass::CreateObject(HouseClass *)
ObjectClass * AircraftTypeClass::CreateObject(HouseClass * owner)
{
	return GameNew<AircraftClass>(this, owner); // operator new(0x6D8), 0x413D20
}

// gamemd 0x41C9F0 AircraftTypeClass::AircraftTypeClass(noinit_t) (?)
void AircraftTypeClass::ConstructNoInit()
{
	TechnoTypeClass::ConstructNoInit(); // 0x711840
	// The four vtable words (0x7E2868 ..) have no counterpart here.
}

// gamemd 0x41CA20 AircraftTypeClass::~AircraftTypeClass()
// gamemd 0x41CFE0 AircraftTypeClass::~AircraftTypeClass() (deleting)
AircraftTypeClass::~AircraftTypeClass()
{
	AbstractClass::AnnounceExpiredPointer(this, true); // 0x7258D0
	// Array's search (its slot 4) and DynamicVectorClass::RemoveItem
	// inlined (0xA8B218).
	AircraftTypeClass * const self = this;
	int const index = Array.FindItemIndex(self);
	if (index != -1 && index < Array.Count) {
		Array.RemoveItem(index);
	}
	// TechnoTypeClass::~TechnoTypeClass (0x711AE0) follows; the block is
	// freed when bit 0 of the argument is set.
}

// gamemd 0x41CEF0 AircraftTypeClass::FindOrAllocate(char const *)
AircraftTypeClass * AircraftTypeClass::FindOrAllocate(char const * name)
{
	// The two names that mean no type: the strings at 0x817474 and
	// 0x817694.
	if (Platform_Stricmp("<none>", name) == 0 || Platform_Stricmp("none", name) == 0) {
		return nullptr;
	}
	for (int i = 0; i < Array.Count; ++i) { // 0xA8B228
		if (Platform_Stricmp(Array.Items[i]->ID, name) == 0) { // +0x24
			return Array.Items[i];
		}
	}
	return new (std::nothrow) AircraftTypeClass(name); // 0xE10 bytes; 0x41C8B0
}

// gamemd 0x41CEB0 AircraftTypeClass::GetClassID(ClassID *) const
long OPENYR_SYSTEM_CALL AircraftTypeClass::GetClassID(ClassID * id) const
{
	if (id == nullptr) {
		return static_cast<long>(0x80004003u);  // E_POINTER
	}
	// The four dwords 0xAE8B33D9, 0x11D2061C, 0x6000A4AC, 0xB55B0508.
	*id = ClassIds::AircraftType;
	return 0;
}

#include "runtime/vectorclass.h"

// The vector functions the executable holds for AircraftTypeClass *: each is a
// template body of runtime/vectorclass.h again (tools/vectors.py compared its
// normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x4F07F0 VectorClass<AircraftTypeClass *>::~VectorClass() (deleting)
// gamemd 0x4F0840 DynamicVectorClass<AircraftTypeClass *>::~DynamicVectorClass() (deleting)
template VectorClass<AircraftTypeClass *>::~VectorClass();
// gamemd 0x4EDAC0 VectorClass<AircraftTypeClass *>::operator==(VectorClass<AircraftTypeClass *> const &) const
template bool VectorClass<AircraftTypeClass *>::operator==(VectorClass<AircraftTypeClass *> const &) const;
// gamemd 0x4EDB00 VectorClass<AircraftTypeClass *>::SetCapacity(int, AircraftTypeClass * *)
template bool VectorClass<AircraftTypeClass *>::SetCapacity(int, AircraftTypeClass * *);
// gamemd 0x4EDC40 DynamicVectorClass<AircraftTypeClass *>::SetCapacity(int, AircraftTypeClass * *)
template bool DynamicVectorClass<AircraftTypeClass *>::SetCapacity(int, AircraftTypeClass * *);
// gamemd 0x4EDBB0 VectorClass<AircraftTypeClass *>::Clear()
template void VectorClass<AircraftTypeClass *>::Clear();
// gamemd 0x4E8DE0 DynamicVectorClass<AircraftTypeClass *>::Clear()
template void DynamicVectorClass<AircraftTypeClass *>::Clear();
// gamemd 0x4EDBE0 VectorClass<AircraftTypeClass *>::FindItemIndex(AircraftTypeClass * const &) const
template int VectorClass<AircraftTypeClass *>::FindItemIndex(AircraftTypeClass * const &) const;
// gamemd 0x4EDCF0 DynamicVectorClass<AircraftTypeClass *>::FindItemIndex(AircraftTypeClass * const &) const
template int DynamicVectorClass<AircraftTypeClass *>::FindItemIndex(AircraftTypeClass * const &) const;
// gamemd 0x4EDC20 VectorClass<AircraftTypeClass *>::GetItemIndex(AircraftTypeClass * const *) const
// gamemd 0x4E8E10 VectorClass<AircraftTypeClass *>::GetItemIndex(AircraftTypeClass * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<AircraftTypeClass *>::GetItemIndex(AircraftTypeClass * const *) const;
// gamemd 0x4E8E30 VectorClass<AircraftTypeClass *>::GetItem(int) const
template AircraftTypeClass * VectorClass<AircraftTypeClass *>::GetItem(int) const;

// The vector functions the executable holds for AircraftTypeClass const *:
// each is a template body of runtime/vectorclass.h again (tools/vectors.py
// compared its normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x512B80 VectorClass<AircraftTypeClass const *>::~VectorClass() (deleting)
// gamemd 0x5135C0 DynamicVectorClass<AircraftTypeClass const *>::~DynamicVectorClass() (deleting)
// gamemd 0x512A90 TypeList<AircraftTypeClass const *>::~TypeList() (deleting)
// gamemd 0x67A000 VectorClass<AircraftTypeClass const *>::~VectorClass() (complete object)
template VectorClass<AircraftTypeClass const *>::~VectorClass();
// gamemd 0x5133E0 VectorClass<AircraftTypeClass const *>::operator==(VectorClass<AircraftTypeClass const *> const &) const
template bool VectorClass<AircraftTypeClass const *>::operator==(VectorClass<AircraftTypeClass const *> const &) const;
// gamemd 0x513500 VectorClass<AircraftTypeClass const *>::FindItemIndex(AircraftTypeClass const * const &) const
template int VectorClass<AircraftTypeClass const *>::FindItemIndex(AircraftTypeClass const * const &) const;
// gamemd 0x513540 VectorClass<AircraftTypeClass const *>::GetItemIndex(AircraftTypeClass const * const *) const
// gamemd 0x5129C0 VectorClass<AircraftTypeClass const *>::GetItemIndex(AircraftTypeClass const * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<AircraftTypeClass const *>::GetItemIndex(AircraftTypeClass const * const *) const;
// gamemd 0x5129E0 VectorClass<AircraftTypeClass const *>::GetItem(int) const
template AircraftTypeClass const * VectorClass<AircraftTypeClass const *>::GetItem(int) const;

// The ones RulesClass::Read_General uses for its aircraft lists (wave 15a):
// each body equals the reference named in its line (objdump compared by
// hand, only jump targets and vtables differ). A TypeList is the
// DynamicVectorClass with one more word at +0x18, which is not modelled:
// its copy leaves that word unset, its assignment copies it.
// gamemd 0x513370 VectorClass<AircraftTypeClass const *>::operator=(VectorClass<AircraftTypeClass const *> const &) (as 0x478720)
template VectorClass<AircraftTypeClass const *> & VectorClass<AircraftTypeClass const *>::operator=(VectorClass<AircraftTypeClass const *> const &);
// gamemd 0x67A210 TypeList<AircraftTypeClass const *>::operator=(TypeList<AircraftTypeClass const *> const &) (as 0x67A110)
template DynamicVectorClass<AircraftTypeClass const *> & DynamicVectorClass<AircraftTypeClass const *>::operator=(DynamicVectorClass<AircraftTypeClass const *> const &);

#include "platform/com.h"

// gamemd 0x41CE90 AircraftTypeClass::Save(IStream *, BOOL)
long OPENYR_SYSTEM_CALL AircraftTypeClass::Save(IStream * stream, int clearDirty)
{
	long const result = TechnoTypeClass::Save(stream, clearDirty); // 0x716DC0
	return static_cast<int>(result) < 0 ? result : 0;
}

#include "swizzle/swizzlemanagerclass.h"

// gamemd 0x41CE20 AircraftTypeClass::Load(IStream *)
long OPENYR_SYSTEM_CALL AircraftTypeClass::Load(IStream * stream)
{
	long const result = TechnoTypeClass::Load(stream); // 0x7162F0
	if (static_cast<int>(result) < 0) {
		return result;
	}
	ConstructNoInit(); // 0x711840, then the four vtable words
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&Trailer)); // 0xB0C110, 0x6CF240; +0xE00
	if constexpr (Library::Points) {
		// LIBRARY Delta3 ArtImageSwap= (Phobos 0.3): the art Image='s files.
		Library::Delta3::Swap_Image(this);
		LoadVoxel();
		LoadTheaterImage();
		Library::Delta3::Restore_Image(this);
	} else {
		LoadVoxel();        // 0x5F8110
		LoadTheaterImage(); // 0x5F9070
	}
	return 0;
}

#include "trigger/triggerimage.h"

void AircraftTypeClass::Pack_Image(unsigned char * image) const
{
	using namespace TriggerImage;
	TechnoTypeClass::Pack_Image(image);
	Put32(image, 0xDF8, static_cast<unsigned>(ArrayIndex));
	image[0xDFC] = Carryall ? 1 : 0;
	Put32(image, 0xE00, IdOf(Trailer));
	Put32(image, 0xE04, static_cast<unsigned>(SpawnDelay));
	image[0xE08] = Rotors ? 1 : 0;
	image[0xE09] = CustomRotor ? 1 : 0;
	image[0xE0A] = Landable ? 1 : 0;
	image[0xE0B] = FlyBy ? 1 : 0;
	image[0xE0C] = FlyBack ? 1 : 0;
	image[0xE0D] = AirportBound ? 1 : 0;
	image[0xE0E] = Fighter ? 1 : 0;
}

void AircraftTypeClass::Unpack_Image(unsigned char const * image)
{
	using namespace TriggerImage;
	TechnoTypeClass::Unpack_Image(image);
	ArrayIndex = static_cast<int>(Get32(image, 0xDF8));
	Carryall = image[0xDFC] != 0;
	Trailer = FromId<AnimTypeClass>(Get32(image, 0xE00)); // swizzled by Load
	SpawnDelay = static_cast<int>(Get32(image, 0xE04));
	Rotors = image[0xE08] != 0;
	CustomRotor = image[0xE09] != 0;
	Landable = image[0xE0A] != 0;
	FlyBy = image[0xE0B] != 0;
	FlyBack = image[0xE0C] != 0;
	AirportBound = image[0xE0D] != 0;
	Fighter = image[0xE0E] != 0;
}
