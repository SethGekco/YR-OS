#include "housetype/housetypeclass.h"

#include "abstract/abstractclass.h"
#include "library/gamma4.h"
#include "library/library.h"

#include "platform/com.h"
#include "runtime/fixes.h"
#include "runtime/crc.h"
#include "runtime/gamenew.h"
#include "saveload/classids.h"
#include "text/stricmp.h"
#include "trigger/triggerimage.h"
#include "types/technotypeclass.h"

#include <cstdint>
#include <cstring>

// Defined by value: the generator leaves 0xA83C98 (initializer 0x4E6FE0,
// an empty vector growing by 10) to this file.
// gamemd 0x4E6FE0 HouseTypeClass::Array initializer (?)
// gamemd 0x4E7020 HouseTypeClass::Array exit routine (?)
DynamicVectorClass<HouseTypeClass *> HouseTypeClass::Array;
HouseTypeClass ** & HouseTypeClass::ArrayItems = HouseTypeClass::Array.Items;
int & HouseTypeClass::ArrayCount = HouseTypeClass::Array.Count;

// gamemd 0x5113F0 HouseTypeClass::HouseTypeClass(char const *)
HouseTypeClass::HouseTypeClass(char const * id) : AbstractTypeClass(id)
{
	ParentCountry[0] = '\0';   // +0x98
	TypeIndex = -1;            // +0xB4
	ArrayIndex = -1;           // +0xB8
	SideIndex = -1;            // +0xBC
	ColorSchemeIndex = 0;      // +0xC0
	// The seven doubles (+0xC8 .. +0xF8) and the nineteen floats (+0x100 ..
	// +0x148) are 1; the three veteran lists (+0x14C, +0x168, +0x184)
	// start empty, growing by 10 (their VectorClass constructors 0x5138F0,
	// 0x513940, 0x513990 with no storage). The member initializers hold
	// those values.
	Prefix = 'A';              // +0x1A4
	Multiplay = false;         // +0x1A5
	MultiplayPassive = false;  // +0x1A6
	WallOwner = true;          // +0x1A7
	SmartAI = false;           // +0x1A8
	// The original stores the four vtable pointers here.
	Create_ID(); // 0x410230, through the interface at +0x04
	Suffix[0] = '\0';          // +0x1A0
	// DynamicVectorClass::AddItem, inlined.
	HouseTypeClass * const self = this;
	Array.AddItem(self);
	// The same search twice, inlined: +0xB8 first, then +0xB4.
	int index = -1;
	for (int i = 0; i < Array.Count; ++i) {
		if (Array.Items[i] == this) {
			index = i;
			break;
		}
	}
	ArrayIndex = index;
	TypeIndex = index;
}

// (0x5116A0 is the non-deleting copy of the same body.)
// gamemd 0x512760 HouseTypeClass::~HouseTypeClass() (deleting)
// gamemd 0x5116A0 HouseTypeClass::~HouseTypeClass()
HouseTypeClass::~HouseTypeClass()
{
	// The original stores the four vtable pointers first.
	AbstractClass::AnnounceExpiredPointer(this, true); // 0x7258D0
	// Array's search (its slot 4, 0xA83C98) and DynamicVectorClass::RemoveItem
	// inlined.
	HouseTypeClass * const self = this;
	int const index = Array.FindItemIndex(self);
	if (index != -1 && index < Array.Count) {
		Array.RemoveItem(index);
	}
	// VeteranAircraft, VeteranUnits and VeteranInfantry go next (their
	// vector destructors inlined: the storage freed when they own it), then
	// AbstractTypeClass::~AbstractTypeClass (0x4109C0).
}

// gamemd 0x512170 HouseTypeClass::ComputeCRC(CRCEngine &) const
void HouseTypeClass::ComputeCRC(CRCEngine & crc) const
{
	AbstractTypeClass::ComputeCRC(crc); // 0x410BE0
	crc(ArrayIndex);        // +0xB8
	crc(SideIndex);         // +0xBC
	crc(ColorSchemeIndex);  // +0xC0
	crc(FirepowerMult);     // +0xC8
	crc(GroundspeedMult);   // +0xD0
	crc(AirspeedMult);      // +0xD8
	crc(ArmorMult);         // +0xE0
	crc(ROFMult);           // +0xE8
	crc(CostMult);          // +0xF0
	crc(BuildtimeMult);     // +0xF8
	// Suffix's characters without the terminator, as one buffer (0x4A1DE0);
	// a suffix of all four characters runs on into Prefix in the original
	// (strlen); here the four are the most taken.
	crc(Suffix, static_cast<int>(strnlen(Suffix, sizeof(Suffix))));
	crc(Prefix);            // +0x1A4
	crc(Multiplay);         // +0x1A5
}

// gamemd 0x5117D0 HouseTypeClass::FindIndexOfName(const char*)
int HouseTypeClass::FindIndexOfName(char const * name)
{
	// "<random>" is tested first, before the null check (a null name would
	// fault there in the original).
	if (name != nullptr && Game_stricmp(name, "<random>") == 0) {
		return -2;
	}
	if (name != nullptr) {
		for (int index = 0; index < ArrayCount; ++index) {
			HouseTypeClass const * type = ArrayItems[index];
			if (Game_stricmp(type->Name, name) == 0 || Game_stricmp(type->ID, name) == 0) {
				return type->ArrayIndex;
			}
		}
	}
	return -1;
}

// gamemd 0x512680 HouseTypeClass::FindOrAllocate(char const *)
HouseTypeClass * HouseTypeClass::FindOrAllocate(char const * name)
{
	// The two names that mean no type: the strings at 0x817474 and
	// 0x817694.
	if (Game_stricmp("<none>", name) == 0 || Game_stricmp("none", name) == 0) {
		return nullptr;
	}
	for (int i = 0; i < ArrayCount; ++i) { // 0xA83CA8, read anew each time
		if (Game_stricmp(ArrayItems[i]->ID, name) == 0) { // 0xA83C9C; +0x24
			return ArrayItems[i];
		}
	}
	return GameNew<HouseTypeClass>(name); // 0x1B0 bytes; 0x5113F0
}

// The second address is the entry of the interface at +0x04 (`this` moved
// back four bytes, then a jump).
// gamemd 0x5125A0 HouseTypeClass::QueryInterface(REFIID, void **)
// gamemd 0x5139E0 HouseTypeClass::QueryInterface(REFIID, void **)
long OPENYR_SYSTEM_CALL HouseTypeClass::QueryInterface(ClassID const & interfaceId, void ** out)
{
	// The ids at 0x7F7C90, 0x7F7C70, 0x7F7C80 and 0x7E9AE0.
	static ClassID const IUnknownId{0x00000000u, 0x0000, 0x0000, {0xC0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x46}};
	static ClassID const IPersistId{0x0000010Cu, 0x0000, 0x0000, {0xC0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x46}};
	static ClassID const IPersistStreamId{0x00000109u, 0x0000, 0x0000, {0xC0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x46}};

	if (out == nullptr) {
		return static_cast<long>(0x80004003u); // E_POINTER
	}
	*out = nullptr;
	// All four are compared, in this order, each as four dwords; the first
	// three answer the object, the fourth the interface at +0x04.
	if (Platform_SameId(interfaceId, IUnknownId)) {
		*out = this;
	}
	if (Platform_SameId(interfaceId, IPersistId)) {
		*out = this;
	}
	if (Platform_SameId(interfaceId, IPersistStreamId)) {
		*out = this;
	}
	if (Platform_SameId(interfaceId, ClassIds::IRTTITypeInfo)) {
		*out = static_cast<IRTTITypeInfo *>(this);
	}
	if (*out == nullptr) {
		return static_cast<long>(0x80004002u); // E_NOINTERFACE
	}
	AddRef(); // through the vtable
	return 0; // S_OK
}

// gamemd 0x512640 HouseTypeClass::GetClassID(CLSID *) const
long OPENYR_SYSTEM_CALL HouseTypeClass::GetClassID(ClassID * id) const
{
	if (id == nullptr) {
		return static_cast<long>(0x80004003u); // E_POINTER
	}
	// The four dwords: 1DD43928, 11D2046B, 6000A4AC, B55B0508.
	*id = ClassIds::HouseType;
	return 0;
}

namespace {

// One veteran list as Save writes it: the count, then each entry's four
// bytes; the writes' results are dropped.
template<class T>
void Save_List(IStream * stream, DynamicVectorClass<T *> const & list)
{
	int const count = list.Count;
	stream->Write(&count, 4, nullptr); // slot +0x10
	for (int i = 0; i < count; ++i) {
		unsigned const id = TriggerImage::IdOf(list.Items[i]);
		stream->Write(&id, 4, nullptr);
	}
}

} // namespace

// gamemd 0x512480 HouseTypeClass::Save(IStream *, BOOL)
long OPENYR_SYSTEM_CALL HouseTypeClass::Save(IStream * stream, int clearDirty)
{
	long const result = Internal_Save(stream, clearDirty); // 0x410320
	if (static_cast<int>(result) < 0) {
		return result;
	}
	Save_List(stream, VeteranInfantry); // +0x15C count, +0x150 items
	Save_List(stream, VeteranUnits);    // +0x178, +0x16C
	Save_List(stream, VeteranAircraft); // +0x194, +0x188
	return 0;
}

// gamemd 0x512570 HouseTypeClass::GetSizeMax(ULARGE_INTEGER *) const
long OPENYR_SYSTEM_CALL HouseTypeClass::GetSizeMax(unsigned long long * size) const
{
	if (size == nullptr) {
		return static_cast<long>(0x80004003u); // E_POINTER
	}
	*size = 0x1B4; // the constant, not Size() + 4 worked out
	return 0;
}

// w7b vector instantiations. The executable holds these members of the
// vector templates as functions of their own next to HouseTypeClass; each
// is, instruction for instruction after renaming, the template body
// converted in runtime/vectorclass.h (SetCapacity 0x40B9A0 / 0x477E10,
// Clear 0x477D20 / 0x40B640, FindItemIndex 0x40BB90, the constructor
// 0x477BE0), compared mechanically on the pseudocode.
class AircraftTypeClass;
class InfantryTypeClass;
class UnitTypeClass;
// The three veteran lists' constructors (each the template's (int, T *)
// body with its own vtable).
// gamemd 0x5138F0 VectorClass<InfantryTypeClass const *>::VectorClass(int, InfantryTypeClass const * *)
template VectorClass<InfantryTypeClass const *>::VectorClass(int, InfantryTypeClass const * *);
// gamemd 0x513940 VectorClass<UnitTypeClass const *>::VectorClass(int, UnitTypeClass const * *)
template VectorClass<UnitTypeClass const *>::VectorClass(int, UnitTypeClass const * *);
// gamemd 0x513990 VectorClass<AircraftTypeClass const *>::VectorClass(int, AircraftTypeClass const * *)
template VectorClass<AircraftTypeClass const *>::VectorClass(int, AircraftTypeClass const * *);
// gamemd 0x513420 VectorClass<AircraftTypeClass const *>::SetCapacity(int, AircraftTypeClass const * *)
template bool VectorClass<AircraftTypeClass const *>::SetCapacity(int, AircraftTypeClass const * *);
// gamemd 0x5134D0 VectorClass<AircraftTypeClass const *>::Clear()
template void VectorClass<AircraftTypeClass const *>::Clear();
// gamemd 0x513610 DynamicVectorClass<AircraftTypeClass const *>::SetCapacity(int, AircraftTypeClass const * *)
template bool DynamicVectorClass<AircraftTypeClass const *>::SetCapacity(int, AircraftTypeClass const * *);
// gamemd 0x512990 DynamicVectorClass<AircraftTypeClass const *>::Clear()
template void DynamicVectorClass<AircraftTypeClass const *>::Clear();
// gamemd 0x513710 DynamicVectorClass<AircraftTypeClass const *>::FindItemIndex(AircraftTypeClass const * const &) const
template int DynamicVectorClass<AircraftTypeClass const *>::FindItemIndex(AircraftTypeClass const * const &) const;
// gamemd 0x512C80 VectorClass<InfantryTypeClass const *>::SetCapacity(int, InfantryTypeClass const * *)
template bool VectorClass<InfantryTypeClass const *>::SetCapacity(int, InfantryTypeClass const * *);
// gamemd 0x512D30 VectorClass<InfantryTypeClass const *>::Clear()
template void VectorClass<InfantryTypeClass const *>::Clear();
// gamemd 0x512E70 DynamicVectorClass<InfantryTypeClass const *>::SetCapacity(int, InfantryTypeClass const * *)
template bool DynamicVectorClass<InfantryTypeClass const *>::SetCapacity(int, InfantryTypeClass const * *);
// gamemd 0x5128A0 DynamicVectorClass<InfantryTypeClass const *>::Clear()
template void DynamicVectorClass<InfantryTypeClass const *>::Clear();
// gamemd 0x512F70 DynamicVectorClass<InfantryTypeClass const *>::FindItemIndex(InfantryTypeClass const * const &) const
template int DynamicVectorClass<InfantryTypeClass const *>::FindItemIndex(InfantryTypeClass const * const &) const;
// gamemd 0x513050 VectorClass<UnitTypeClass const *>::SetCapacity(int, UnitTypeClass const * *)
template bool VectorClass<UnitTypeClass const *>::SetCapacity(int, UnitTypeClass const * *);
// gamemd 0x513100 VectorClass<UnitTypeClass const *>::Clear()
template void VectorClass<UnitTypeClass const *>::Clear();
// gamemd 0x513240 DynamicVectorClass<UnitTypeClass const *>::SetCapacity(int, UnitTypeClass const * *)
template bool DynamicVectorClass<UnitTypeClass const *>::SetCapacity(int, UnitTypeClass const * *);
// gamemd 0x512900 DynamicVectorClass<UnitTypeClass const *>::Clear()
template void DynamicVectorClass<UnitTypeClass const *>::Clear();
// gamemd 0x513340 DynamicVectorClass<UnitTypeClass const *>::FindItemIndex(UnitTypeClass const * const &) const
template int DynamicVectorClass<UnitTypeClass const *>::FindItemIndex(UnitTypeClass const * const &) const;

#include "runtime/vectorclass.h"

// The vector functions the executable holds for HouseTypeClass *: each is a
// template body of runtime/vectorclass.h again (tools/vectors.py compared its
// normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x4F02F0 VectorClass<HouseTypeClass *>::~VectorClass() (deleting)
// gamemd 0x4F0340 DynamicVectorClass<HouseTypeClass *>::~DynamicVectorClass() (deleting)
template VectorClass<HouseTypeClass *>::~VectorClass();
// gamemd 0x4EC7C0 VectorClass<HouseTypeClass *>::operator==(VectorClass<HouseTypeClass *> const &) const
template bool VectorClass<HouseTypeClass *>::operator==(VectorClass<HouseTypeClass *> const &) const;
// gamemd 0x4EC800 VectorClass<HouseTypeClass *>::SetCapacity(int, HouseTypeClass * *)
template bool VectorClass<HouseTypeClass *>::SetCapacity(int, HouseTypeClass * *);
// gamemd 0x4EC940 DynamicVectorClass<HouseTypeClass *>::SetCapacity(int, HouseTypeClass * *)
template bool DynamicVectorClass<HouseTypeClass *>::SetCapacity(int, HouseTypeClass * *);
// gamemd 0x4EC8B0 VectorClass<HouseTypeClass *>::Clear()
template void VectorClass<HouseTypeClass *>::Clear();
// gamemd 0x4E8AE0 DynamicVectorClass<HouseTypeClass *>::Clear()
template void DynamicVectorClass<HouseTypeClass *>::Clear();
// gamemd 0x4EC8E0 VectorClass<HouseTypeClass *>::FindItemIndex(HouseTypeClass * const &) const
template int VectorClass<HouseTypeClass *>::FindItemIndex(HouseTypeClass * const &) const;
// gamemd 0x4EC9F0 DynamicVectorClass<HouseTypeClass *>::FindItemIndex(HouseTypeClass * const &) const
template int DynamicVectorClass<HouseTypeClass *>::FindItemIndex(HouseTypeClass * const &) const;
// gamemd 0x4EC920 VectorClass<HouseTypeClass *>::GetItemIndex(HouseTypeClass * const *) const
// gamemd 0x4E8B10 VectorClass<HouseTypeClass *>::GetItemIndex(HouseTypeClass * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<HouseTypeClass *>::GetItemIndex(HouseTypeClass * const *) const;
// gamemd 0x4E8B30 VectorClass<HouseTypeClass *>::GetItem(int) const
template HouseTypeClass * VectorClass<HouseTypeClass *>::GetItem(int) const;

#include "swizzle/swizzlemanagerclass.h"
#include "types/savedlists.h"

// The veteran lists' functions the loader calls (wave 15a): each body
// equals the reference named in its line (objdump compared by hand, only
// jump targets and vtables differ).
// gamemd 0x512DC0 DynamicVectorClass<InfantryTypeClass const *>::DynamicVectorClass(int, InfantryTypeClass const * *) (as 0x477DB0)
template DynamicVectorClass<InfantryTypeClass const *>::DynamicVectorClass(int, InfantryTypeClass const * *);
// gamemd 0x512F20 DynamicVectorClass<InfantryTypeClass const *>::AddItem(InfantryTypeClass const * const &) (as 0x477EC0)
template bool DynamicVectorClass<InfantryTypeClass const *>::AddItem(InfantryTypeClass const * const &);
// gamemd 0x5136C0 DynamicVectorClass<AircraftTypeClass const *>::AddItem(AircraftTypeClass const * const &) (as 0x477EC0)
template bool DynamicVectorClass<AircraftTypeClass const *>::AddItem(AircraftTypeClass const * const &);
// The copy constructors (wave 22a; the VectorClass vtable first, then the
// derived one: 0x7EABC8, which the vtable list calls TypeList's, and
// 0x7EAC88).
// gamemd 0x5137D0 TypeList<AircraftTypeClass const *>::TypeList(TypeList<AircraftTypeClass const *> const &) (as 0x4779E0)
template DynamicVectorClass<AircraftTypeClass const *>::DynamicVectorClass(DynamicVectorClass<AircraftTypeClass const *> const &);
// gamemd 0x513860 DynamicVectorClass<InfantryTypeClass const *>::DynamicVectorClass(DynamicVectorClass<InfantryTypeClass const *> const &) (as 0x4779E0)
template DynamicVectorClass<InfantryTypeClass const *>::DynamicVectorClass(DynamicVectorClass<InfantryTypeClass const *> const &);

// gamemd 0x511650 HouseTypeClass::HouseTypeClass(noinit_t)
void HouseTypeClass::ConstructNoInit()
{
	AbstractTypeClass::ConstructNoInit(); // 0x410960
	// The seven vtable stores are the compiler's (see the declaration).
}

// gamemd 0x512290 HouseTypeClass::Load(IStream *)
long OPENYR_SYSTEM_CALL HouseTypeClass::Load(IStream * stream)
{
	VeteranInfantry.Clear(); // +0x14C, through the vtable (+0x0C)
	VeteranUnits.Clear();    // +0x168
	VeteranAircraft.Clear(); // +0x184
	long const result = Internal_Load(stream); // 0x410380
	if (static_cast<int>(result) < 0) {
		return result;
	}
	// The no-init constructor in place.
	ConstructNoInit(); // 0x511650
	using TriggerImage::FromId;
	using TriggerImage::Get32;
	using TriggerImage::Put32;
	// The three stack words the reads go through: a local, then the slots
	// of the object and stream arguments, which hold the two addresses (the
	// local, whatever the stack held, is taken as 0).
	unsigned char local[4] = {};
	unsigned char objectSlot[4] = {};
	unsigned char streamSlot[4] = {};
	// FIX HouseTypeLoadStackSlots: where a read leaves a slot unwritten (a
	// short stream) the executable takes the argument slot's address, or
	// the local's stack garbage, as a count or an id; this starts the slots
	// at 0.
	if constexpr (!Fixes::Enabled) {
		Put32(objectSlot, 0, static_cast<unsigned>(reinterpret_cast<std::uintptr_t>(this)));
		Put32(streamSlot, 0, static_cast<unsigned>(reinterpret_cast<std::uintptr_t>(stream)));
	}
	// The infantry: the count into the stream slot, the entries into the
	// local, the loop counter in the object slot.
	SavedLists::Reset(VeteranInfantry); // 0x512DC0 with 0 and null, TypeList's vtable
	stream->Read(streamSlot, 4, nullptr); // slot +0x0C
	int const infantry = static_cast<int>(Get32(streamSlot, 0));
	Put32(objectSlot, 0, 0);
	for (int i = 0; i < infantry; ++i) {
		stream->Read(local, 4, nullptr);
		VeteranInfantry.AddItem(FromId<InfantryTypeClass>(Get32(local, 0))); // 0x512F20
		Put32(objectSlot, 0, static_cast<unsigned>(i + 1));
	}
	// The units and the aircraft: the count into the object slot, the
	// entries into the stream slot.
	SavedLists::Reset(VeteranUnits); // 0x513190 with 0 and null, TypeList's vtable
	stream->Read(objectSlot, 4, nullptr);
	int const units = static_cast<int>(Get32(objectSlot, 0));
	for (int i = 0; i < units; ++i) {
		stream->Read(streamSlot, 4, nullptr);
		VeteranUnits.AddItem(FromId<UnitTypeClass>(Get32(streamSlot, 0))); // 0x5132F0
	}
	SavedLists::Reset(VeteranAircraft); // 0x512960, TypeList<AircraftTypeClass const *>()
	stream->Read(objectSlot, 4, nullptr);
	int const aircraft = static_cast<int>(Get32(objectSlot, 0));
	for (int i = 0; i < aircraft; ++i) {
		stream->Read(streamSlot, 4, nullptr);
		VeteranAircraft.AddItem(FromId<AircraftTypeClass>(Get32(streamSlot, 0))); // 0x5136C0
	}
	SwizzleManagerClass & swizzle = SwizzleManagerClass::Instance; // 0xB0C110; 0x6CF240
	for (int i = 0; i < VeteranInfantry.Count; ++i) { // +0x15C
		swizzle.Swizzle(reinterpret_cast<void **>(&VeteranInfantry.Items[i])); // +0x150
	}
	for (int i = 0; i < VeteranUnits.Count; ++i) { // +0x178
		swizzle.Swizzle(reinterpret_cast<void **>(&VeteranUnits.Items[i])); // +0x16C
	}
	for (int i = 0; i < VeteranAircraft.Count; ++i) { // +0x194
		swizzle.Swizzle(reinterpret_cast<void **>(&VeteranAircraft.Items[i])); // +0x188
	}
	return 0;
}

void HouseTypeClass::Pack_Image(unsigned char * image) const
{
	using namespace TriggerImage;
	AbstractTypeClass::Pack_Image(image);
	std::memcpy(image + 0x98, ParentCountry, sizeof ParentCountry);
	Put32(image, 0xB4, static_cast<unsigned>(TypeIndex));
	Put32(image, 0xB8, static_cast<unsigned>(ArrayIndex));
	Put32(image, 0xBC, static_cast<unsigned>(SideIndex));
	Put32(image, 0xC0, static_cast<unsigned>(ColorSchemeIndex));
	// The seven doubles from +0xC8 and the nineteen floats from +0x100,
	// each block in declaration order.
	double const doubles[7] = {FirepowerMult, GroundspeedMult, AirspeedMult, ArmorMult, ROFMult, CostMult, BuildtimeMult};
	std::memcpy(image + 0xC8, doubles, sizeof doubles);
	float const floats[19] = {ArmorInfantryMult, ArmorUnitsMult, ArmorAircraftMult, ArmorBuildingsMult,
		ArmorDefensesMult, CostInfantryMult, CostUnitsMult, CostAircraftMult, CostBuildingsMult, CostDefensesMult,
		SpeedInfantryMult, SpeedUnitsMult, SpeedAircraftMult, BuildtimeInfantryMult, BuildtimeUnitsMult,
		BuildtimeAircraftMult, BuildtimeBuildingsMult, BuildtimeDefensesMult, IncomeMult};
	std::memcpy(image + 0x100, floats, sizeof floats);
	std::memcpy(image + 0x1A0, Suffix, sizeof Suffix);
	image[0x1A4] = static_cast<unsigned char>(Prefix);
	image[0x1A5] = Multiplay ? 1 : 0;
	image[0x1A6] = MultiplayPassive ? 1 : 0;
	image[0x1A7] = WallOwner ? 1 : 0;
	image[0x1A8] = SmartAI ? 1 : 0;
}

void HouseTypeClass::Unpack_Image(unsigned char const * image)
{
	using namespace TriggerImage;
	AbstractTypeClass::Unpack_Image(image);
	std::memcpy(ParentCountry, image + 0x98, sizeof ParentCountry);
	TypeIndex = static_cast<int>(Get32(image, 0xB4));
	ArrayIndex = static_cast<int>(Get32(image, 0xB8));
	SideIndex = static_cast<int>(Get32(image, 0xBC));
	ColorSchemeIndex = static_cast<int>(Get32(image, 0xC0));
	double doubles[7];
	std::memcpy(doubles, image + 0xC8, sizeof doubles);
	double * const doubleFields[7] = {&FirepowerMult, &GroundspeedMult, &AirspeedMult, &ArmorMult, &ROFMult,
		&CostMult, &BuildtimeMult};
	for (int i = 0; i < 7; ++i) {
		*doubleFields[i] = doubles[i];
	}
	float floats[19];
	std::memcpy(floats, image + 0x100, sizeof floats);
	float * const floatFields[19] = {&ArmorInfantryMult, &ArmorUnitsMult, &ArmorAircraftMult, &ArmorBuildingsMult,
		&ArmorDefensesMult, &CostInfantryMult, &CostUnitsMult, &CostAircraftMult, &CostBuildingsMult,
		&CostDefensesMult, &SpeedInfantryMult, &SpeedUnitsMult, &SpeedAircraftMult, &BuildtimeInfantryMult,
		&BuildtimeUnitsMult, &BuildtimeAircraftMult, &BuildtimeBuildingsMult, &BuildtimeDefensesMult, &IncomeMult};
	for (int i = 0; i < 19; ++i) {
		*floatFields[i] = floats[i];
	}
	std::memcpy(Suffix, image + 0x1A0, sizeof Suffix);
	Prefix = static_cast<char>(image[0x1A4]);
	Multiplay = image[0x1A5] != 0;
	MultiplayPassive = image[0x1A6] != 0;
	WallOwner = image[0x1A7] != 0;
	SmartAI = image[0x1A8] != 0;
}

#include "aircrafttype/aircrafttypeclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "ini/iniclass.h"
#include "runtime/fpu.h"
#include "side/sideclass.h"
#include "unittype/unittypeclass.h"

namespace {

// A veteran list (the pattern stands inline three times): with a value
// (127 characters at most), a new list (DynamicVectorClass(0, null)) of
// the types named (strtok over ",", T::FindOrAllocate, the unknown ones
// passed over, an empty name ends it) copied in; without one, a copy of
// the list itself assigned back. Either copy goes through the TypeList's
// copy constructor and VectorClass's operator=, then the counts. The
// TypeList's word at +0x18, copied from the temporary's (never set),
// stays zero here.
template<class T>
void ReadVeterans(INIClass * ini, char const * section, char const * key, DynamicVectorClass<T *> & list)
{
	char value[0x80];
	if (ini->ReadString(section, key, "", value, sizeof(value)) != 0) { // 0x889F64; 0x528A10
		DynamicVectorClass<T *> named(0, nullptr);
		for (char * token = std::strtok(value, ","); token != nullptr && *token != '\0';
			token = std::strtok(nullptr, ",")) {
			T * const type = T::FindOrAllocate(token);
			if (type != nullptr) {
				named.AddItem(type);
			}
		}
		list = DynamicVectorClass<T *>(named);
	} else {
		list = DynamicVectorClass<T *>(list);
	}
}

// A float multiplier: the field widened to the default, the double read
// stored back as a float (fstp, toward zero).
float ReadFloat(INIClass * ini, char const * section, char const * key, float current)
{
	return FPU::Chop_To_Float(ini->ReadDouble(section, key, static_cast<double>(current))); // 0x5283D0
}

} // namespace

// gamemd 0x511850 HouseTypeClass::LoadFromINI(CCINIClass *)
bool HouseTypeClass::LoadFromINI(INIClass * ini)
{
	ini->Reset(); // 0x526B00
	if (!AbstractTypeClass::LoadFromINI(ini)) { // 0x410A60
		return false;
	}
	char const * const section = ID; // +0x24
	char buffer[0x80];
	ini->ReadString(section, "Suffix", "", buffer, 4); // 0x8254AC
	if (std::strlen(buffer) != 0) {
		std::strcpy(Suffix, buffer); // +0x1A0
	}
	// A 25-byte name: the first 24 characters (strncpy, zero filled),
	// terminated.
	ini->ReadString(section, "ParentCountry", ID, buffer, 0x19); // 0x82549C
	char parent[25];
	std::strncpy(parent, buffer, 0x18);
	parent[24] = '\0';
	std::memcpy(ParentCountry, parent, sizeof(parent)); // +0x98
	ColorSchemeIndex = ini->ReadColorString(section, "Color", ColorSchemeIndex); // +0xC0; 0x474A90
	char const prefix[2] = {Prefix, '\0'}; // +0x1A4
	char read[2];
	ini->ReadString(section, "Prefix", prefix, read, sizeof(read)); // 0x825494
	Prefix = read[0];
	FirepowerMult = ini->ReadDouble(section, "Firepower", FirepowerMult);       // +0xC8; 0x5283D0
	GroundspeedMult = ini->ReadDouble(section, "Groundspeed", GroundspeedMult); // +0xD0
	AirspeedMult = ini->ReadDouble(section, "Airspeed", AirspeedMult);          // +0xD8
	ArmorMult = ini->ReadDouble(section, "Armor", ArmorMult);                   // +0xE0
	ROFMult = ini->ReadDouble(section, "ROF", ROFMult);                         // +0xE8
	CostMult = ini->ReadDouble(section, "Cost", CostMult);                      // +0xF0
	BuildtimeMult = ini->ReadDouble(section, "BuildTime", BuildtimeMult);       // +0xF8
	Multiplay = ini->ReadBool(section, "Multiplay", Multiplay);                       // +0x1A5; 0x5295F0
	MultiplayPassive = ini->ReadBool(section, "MultiplayPassive", MultiplayPassive);  // +0x1A6
	WallOwner = ini->ReadBool(section, "WallOwner", WallOwner);                       // +0x1A7
	SmartAI = ini->ReadBool(section, "SmartAI", SmartAI);                             // +0x1A8
	ArmorInfantryMult = ReadFloat(ini, section, "ArmorInfantryMult", ArmorInfantryMult);             // +0x100
	ArmorUnitsMult = ReadFloat(ini, section, "ArmorUnitsMult", ArmorUnitsMult);                      // +0x104
	ArmorAircraftMult = ReadFloat(ini, section, "ArmorAircraftMult", ArmorAircraftMult);             // +0x108
	ArmorBuildingsMult = ReadFloat(ini, section, "ArmorBuildingsMult", ArmorBuildingsMult);          // +0x10C
	ArmorDefensesMult = ReadFloat(ini, section, "ArmorDefensesMult", ArmorDefensesMult);             // +0x110
	CostInfantryMult = ReadFloat(ini, section, "CostInfantryMult", CostInfantryMult);                // +0x114
	CostUnitsMult = ReadFloat(ini, section, "CostUnitsMult", CostUnitsMult);                         // +0x118
	CostAircraftMult = ReadFloat(ini, section, "CostAircraftMult", CostAircraftMult);                // +0x11C
	CostBuildingsMult = ReadFloat(ini, section, "CostBuildingsMult", CostBuildingsMult);             // +0x120
	CostDefensesMult = ReadFloat(ini, section, "CostDefensesMult", CostDefensesMult);                // +0x124
	SpeedInfantryMult = ReadFloat(ini, section, "SpeedInfantryMult", SpeedInfantryMult);             // +0x128
	SpeedUnitsMult = ReadFloat(ini, section, "SpeedUnitsMult", SpeedUnitsMult);                      // +0x12C
	SpeedAircraftMult = ReadFloat(ini, section, "SpeedAircraftMult", SpeedAircraftMult);             // +0x130
	BuildtimeInfantryMult = ReadFloat(ini, section, "BuildTimeInfantryMult", BuildtimeInfantryMult);    // +0x134
	BuildtimeUnitsMult = ReadFloat(ini, section, "BuildTimeUnitsMult", BuildtimeUnitsMult);             // +0x138
	BuildtimeAircraftMult = ReadFloat(ini, section, "BuildTimeAircraftMult", BuildtimeAircraftMult);    // +0x13C
	BuildtimeBuildingsMult = ReadFloat(ini, section, "BuildTimeBuildingsMult", BuildtimeBuildingsMult); // +0x140
	BuildtimeDefensesMult = ReadFloat(ini, section, "BuildTimeDefensesMult", BuildtimeDefensesMult);    // +0x144
	IncomeMult = ReadFloat(ini, section, "IncomeMult", IncomeMult);                                     // +0x148
	ReadVeterans(ini, section, "VeteranInfantry", VeteranInfantry); // +0x14C; 0x524CB0
	ReadVeterans(ini, section, "VeteranUnits", VeteranUnits);       // +0x168; 0x7480D0
	ReadVeterans(ini, section, "VeteranAircraft", VeteranAircraft); // +0x184; 0x41CEF0

	int const old = SideIndex; // +0xBC
	SideIndex = ini->ReadSide(section, "Side", old); // 0x4756F0
	if (SideIndex != old) {
		if (old != -1) {
			// RemoveItem(int) inlined, at the country's ArrayIndex (+0xB8).
			// FIX HouseTypeSideRemoveBound: for a negative index (a country
			// out of Array) the executable shortens the list by one, moving
			// each entry down and writing one before it; this removes
			// nothing then.
			DynamicVectorClass<int> & houses = SideClass::Array.Items[old]->HouseTypes; // 0x8B4124; +0x98
			if (!Fixes::Enabled || ArrayIndex >= 0) {
				houses.RemoveItem(ArrayIndex);
			}
		}
		if (SideIndex != -1) {
			SideClass::Array.Items[SideIndex]->HouseTypes.AddItem(ArrayIndex); // AddItem inlined
		}
	}
	if constexpr (Library::Points) {
		// LIBRARY Gamma4 VeteranBuildings= (Ares 0.4).
		Library::Gamma4::Read_Country(this, ini);
	}
	return true;
}
