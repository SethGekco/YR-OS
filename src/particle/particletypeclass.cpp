#include "particle/particletypeclass.h"

#include "library/library.h"
#include "object/pointerexpirednotification.h"
#include "platform/stricmp.h"
#include "saveload/classids.h"
#include "types/savedlists.h"
#include "types/warheadtypeclass.h"
#include "runtime/crc.h"

// gamemd 0x4E7760 ParticleTypeClass::Array initializer (?)
// gamemd 0x4E77A0 ParticleTypeClass::Array exit routine (?)
DynamicVectorClass<ParticleTypeClass *> ParticleTypeClass::Array; // 0xA83D98

#include "runtime/gamenew.h"

// gamemd 0x644BE0 ParticleTypeClass::ParticleTypeClass(char const *)
ParticleTypeClass::ParticleTypeClass(char const * id)
	: ObjectTypeClass(id) // 0x5F7090
{
	NextParticleOffset = CoordStruct{0, 0, 0}; // +0x294
	XVelocity = 1;          // +0x2A0
	YVelocity = 1;          // +0x2A4
	MinZVelocity = 0;       // +0x2A8
	ZVelocityRange = 1;     // +0x2AC
	ColorSpeed = 0.0;       // +0x2B0
	// ColorList (+0x2B8): VectorClass<ColorStruct>(0, nullptr) (0x478850),
	// Count 0, CapacityIncrement 10 - the member's own construction.
	StartColor1 = ColorStruct{0, 0, 0}; // +0x2D4
	StartColor2 = ColorStruct{0, 0, 0}; // +0x2D7
	Translucent25State = 0xFF;  // +0x30D
	Translucent50State = 0xFF;  // +0x30E
	MaxDC = 0;              // +0x2DC
	MaxEC = 1;              // +0x2E0
	Warhead = nullptr;      // +0x2E4
	Damage = 0;             // +0x2E8
	StartFrame = 0;         // +0x2EC
	NumLoopFrames = 1;      // +0x2F0
	Translucency = 0;       // +0x2F4
	WindEffect = 0;         // +0x2F8
	Velocity = 0.0f;        // +0x2FC
	Deacc = 0.0f;           // +0x300
	Radius = 0;             // +0x304
	DeleteOnStateLimit = false; // +0x308
	EndStateAI = 0;         // +0x309
	StartStateAI = 0;       // +0x30A
	StateAIAdvance = 4;     // +0x30B
	FinalDamageState = 0;   // +0x30C
	Normalized = false;     // +0x30F
	NextParticle = -1;      // +0x310
	BehavesLike = -1;       // +0x314
	// DynamicVectorClass::AddItem inlined twice: the type array, then the
	// invalid-type notification list.
	Array.AddItem(this); // 0xA83D98
	PointerExpiredNotification::NotifyInvalidType.Array.AddItem(this); // 0xB0F670
	IsLogic = false; // +0x234
}

// gamemd 0x645430 ParticleTypeClass::FindOrAllocate(char const *)
int ParticleTypeClass::FindOrAllocate(char const * name)
{
	if (Platform_Stricmp(name, "<none>") == 0) { // 0x817474
		return -1;
	}
	for (int i = 0; i < Array.Count; ++i) { // 0xA83DA8
		if (Platform_Stricmp(name, Array.Items[i]->ID) == 0) { // 0xA83D9C; +0x24
			return i;
		}
	}
	ParticleTypeClass * const made = GameNew<ParticleTypeClass>(name); // 0x318 bytes
	// FindItemIndex inlined: a type that did not make it into Array is not
	// found. (Without memory the search is for null, which only a null
	// entry would match.)
	for (int i = 0; i < Array.Count; ++i) {
		if (Array.Items[i] == made) {
			return i;
		}
	}
	return -1;
}

// gamemd 0x644E40 ParticleTypeClass::~ParticleTypeClass()
// gamemd 0x645950 ParticleTypeClass::~ParticleTypeClass() (deleting)
ParticleTypeClass::~ParticleTypeClass()
{
	AbstractClass::AnnounceExpiredPointer(this, true);
	// Two DynamicVectorClass::RemoveItem bodies inlined after their
	// searches (slot 4): the type listeners, then the type array.
	AbstractClass * const listener = this;
	DynamicVectorClass<AbstractClass *> & listeners = PointerExpiredNotification::NotifyInvalidType.Array; // 0xB0F670
	int index = listeners.FindItemIndex(listener);
	if (index != -1 && index < listeners.Count) {
		listeners.RemoveItem(index);
	}
	ParticleTypeClass * const self = this;
	index = Array.FindItemIndex(self);
	if (index != -1 && index < Array.Count) {
		Array.RemoveItem(index);
	}
	// ColorList's destructor (inlined in the original), then
	// ObjectTypeClass::~ObjectTypeClass (0x5F7400).
}

// gamemd 0x645620 ParticleTypeClass::GetClassID(CLSID *) const
long OPENYR_SYSTEM_CALL ParticleTypeClass::GetClassID(ClassID * id) const
{
	if (id == nullptr) {
		return static_cast<long>(0x80004003u); // E_POINTER
	}
	// The four dwords: 703E044B, 11D20FB1, 60007281, B55B0508.
	*id = ClassIds::ParticleType;
	return 0;
}

// gamemd 0x6458B0 ParticleTypeClass::PointerExpired(AbstractClass *, bool)
void ParticleTypeClass::PointerExpired(AbstractClass * object, bool removed)
{
	(void)removed;
	if (static_cast<AbstractClass *>(Warhead) == object) { // +0x2E4, compared as addresses
		Warhead = nullptr;
	}
}

// gamemd 0x6454E0 ParticleTypeClass::ComputeCRC(CRCEngine &) const
void ParticleTypeClass::ComputeCRC(CRCEngine & crc) const
{
	AbstractTypeClass::ComputeCRC(crc); // 0x410BE0
	crc(MaxDC);                                       // +0x2DC
	crc(MaxEC);                                       // +0x2E0
	crc(Damage);                                      // +0x2E8
	crc(StartFrame);                                  // +0x2EC
	crc(NumLoopFrames);                               // +0x2F0
	crc(Translucency);                                // +0x2F4
	crc(WindEffect);                                  // +0x2F8
	crc(Velocity);                                    // +0x2FC  the float overload
	crc(Deacc);                                       // +0x300
	crc(Radius);                                      // +0x304
	crc(DeleteOnStateLimit);                          // +0x308
	crc(static_cast<char>(EndStateAI));               // +0x309  the byte overload (0x4A1C10)
	crc(static_cast<char>(StartStateAI));             // +0x30A
	crc(static_cast<char>(StateAIAdvance));           // +0x30B
	crc(static_cast<int>(Translucent25State));        // +0x30D  zero-extended to an int
	crc(static_cast<int>(Translucent50State));        // +0x30E
	crc(Normalized);                                  // +0x30F
	crc(NextParticle);                                // +0x310
	crc(BehavesLike);                                 // +0x314
	crc(ColorSpeed);                                  // +0x2B0  the double overload
}

// gamemd 0x6458D0 ParticleTypeClass::FindBehavesLike(char const *) (?)
int ParticleTypeClass::FindBehavesLike(char const * name)
{
	// The five names at 0x8370BC, in this order.
	static char const * const Names[5] = {"Gas", "Smoke", "Fire", "Spark", "Railgun"};
	for (int i = 0; i < 5; ++i) {
		if (Platform_Stricmp(name, Names[i]) == 0) {
			return i;
		}
	}
	return -1;
}

#include "runtime/vectorclass.h"

// The vector functions the executable holds for ParticleTypeClass *: each is a
// template body of runtime/vectorclass.h again (tools/vectors.py compared its
// normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x4F0C50 VectorClass<ParticleTypeClass *>::~VectorClass() (deleting)
// gamemd 0x4F0CA0 DynamicVectorClass<ParticleTypeClass *>::~DynamicVectorClass() (deleting)
template VectorClass<ParticleTypeClass *>::~VectorClass();
// gamemd 0x4EEB60 VectorClass<ParticleTypeClass *>::operator==(VectorClass<ParticleTypeClass *> const &) const
template bool VectorClass<ParticleTypeClass *>::operator==(VectorClass<ParticleTypeClass *> const &) const;
// gamemd 0x4EEBA0 VectorClass<ParticleTypeClass *>::SetCapacity(int, ParticleTypeClass * *)
template bool VectorClass<ParticleTypeClass *>::SetCapacity(int, ParticleTypeClass * *);
// gamemd 0x4EECE0 DynamicVectorClass<ParticleTypeClass *>::SetCapacity(int, ParticleTypeClass * *)
template bool DynamicVectorClass<ParticleTypeClass *>::SetCapacity(int, ParticleTypeClass * *);
// gamemd 0x4EEC50 VectorClass<ParticleTypeClass *>::Clear()
template void VectorClass<ParticleTypeClass *>::Clear();
// gamemd 0x4E9080 DynamicVectorClass<ParticleTypeClass *>::Clear()
template void DynamicVectorClass<ParticleTypeClass *>::Clear();
// gamemd 0x4EEC80 VectorClass<ParticleTypeClass *>::FindItemIndex(ParticleTypeClass * const &) const
template int VectorClass<ParticleTypeClass *>::FindItemIndex(ParticleTypeClass * const &) const;
// gamemd 0x4EED90 DynamicVectorClass<ParticleTypeClass *>::FindItemIndex(ParticleTypeClass * const &) const
template int DynamicVectorClass<ParticleTypeClass *>::FindItemIndex(ParticleTypeClass * const &) const;
// gamemd 0x4EECC0 VectorClass<ParticleTypeClass *>::GetItemIndex(ParticleTypeClass * const *) const
// gamemd 0x4E90B0 VectorClass<ParticleTypeClass *>::GetItemIndex(ParticleTypeClass * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<ParticleTypeClass *>::GetItemIndex(ParticleTypeClass * const *) const;
// gamemd 0x4E90D0 VectorClass<ParticleTypeClass *>::GetItem(int) const
template ParticleTypeClass * VectorClass<ParticleTypeClass *>::GetItem(int) const;

// gamemd 0x645820 ParticleTypeClass::FindOrMake(char const *) (?)
ParticleTypeClass * ParticleTypeClass::FindOrMake(char const * name)
{
	// The two names that mean no type: the strings at 0x817474 and
	// 0x817694.
	if (Platform_Stricmp("<none>", name) == 0 || Platform_Stricmp("none", name) == 0) {
		return nullptr;
	}
	for (int i = 0; i < Array.Count; ++i) { // 0xA83DA8, read anew each time
		if (Platform_Stricmp(Array.Items[i]->ID, name) == 0) { // 0xA83D9C; +0x24
			return Array.Items[i];
		}
	}
	return GameNew<ParticleTypeClass>(name); // 0x318 bytes; 0x644BE0
}

#include <new>

namespace {

// RGBClass's constructor over `count` colours: all three bytes zero.
void ZeroColors(ColorStruct * colors, int count)
{
	for (int i = 0; i < count; ++i) {
		colors[i] = ColorStruct{0, 0, 0};
	}
}

} // namespace

// The colour vectors' constructor (see particletypeclass.h): the template's
// work, but every colour of the block is constructed (zeroed), the caller's
// storage too. A new block is recorded as owned even when none was had.
// gamemd 0x478850 VectorClass<ColorStruct>::VectorClass(int, ColorStruct *)
template<>
VectorClass<ColorStruct>::VectorClass(int capacity, ColorStruct * items)
	: Items(nullptr)
	, Capacity(capacity)
	, IsInitialized(true)
	, IsAllocated(false)
{
	if (capacity != 0) {
		if (items != nullptr) {
			ZeroColors(items, capacity);
			Items = items;
		} else {
			ColorStruct * const block = static_cast<ColorStruct *>(
				::operator new(static_cast<std::size_t>(capacity) * sizeof(ColorStruct), std::nothrow)); // 0x7C8E17
			if (block != nullptr) {
				ZeroColors(block, capacity);
			}
			Items = block;
			IsAllocated = true;
		}
	}
}

// The template's SetCapacity, with the new block (or the caller's storage)
// zeroed before the kept colours are copied in.
// gamemd 0x478340 VectorClass<ColorStruct>::SetCapacity(int, ColorStruct *)
template<>
bool VectorClass<ColorStruct>::SetCapacity(int capacity, ColorStruct * items)
{
	if (capacity == 0) {
		Clear(); // through the vtable
		return true;
	}
	IsInitialized = false;
	ColorStruct * block = items;
	if (items == nullptr) {
		block = static_cast<ColorStruct *>(::operator new(static_cast<std::size_t>(capacity) * sizeof(ColorStruct), std::nothrow));
	}
	if (block != nullptr) {
		ZeroColors(block, capacity);
	}
	IsInitialized = true;
	if (block == nullptr) {
		return false;
	}
	if (Items != nullptr) {
		int const kept = (capacity < Capacity) ? capacity : Capacity;
		for (int i = 0; i < kept; ++i) {
			block[i] = Items[i];
		}
		if (IsAllocated) {
			::operator delete(Items);
			Items = nullptr;
		}
	}
	Items = block;
	Capacity = capacity;
	IsAllocated = (items == nullptr);
	return true;
}

// The same for the DynamicVectorClass (the slot every colour list's
// AddItem grows through), Count held to the capacity afterwards.
// gamemd 0x4784F0 DynamicVectorClass<ColorStruct>::SetCapacity(int, ColorStruct *)
template<>
bool DynamicVectorClass<ColorStruct>::SetCapacity(int capacity, ColorStruct * items)
{
	if (capacity == 0) {
		Clear(); // through the vtable
	} else {
		IsInitialized = false;
		ColorStruct * block = items;
		if (items == nullptr) {
			block = static_cast<ColorStruct *>(::operator new(static_cast<std::size_t>(capacity) * sizeof(ColorStruct), std::nothrow));
		}
		if (block != nullptr) {
			ZeroColors(block, capacity);
		}
		IsInitialized = true;
		if (block == nullptr) {
			return false;
		}
		if (Items != nullptr) {
			int const kept = (capacity < Capacity) ? capacity : Capacity;
			for (int i = 0; i < kept; ++i) {
				block[i] = Items[i];
			}
			if (IsAllocated) {
				::operator delete(Items);
				Items = nullptr;
			}
		}
		Items = block;
		Capacity = capacity;
		IsAllocated = (items == nullptr);
	}
	if (Capacity < Count) {
		Count = Capacity;
	}
	return true;
}

// The other functions the executable holds for the colour vectors (vtables
// 0x7E4E38 VectorClass, 0x7F022C DynamicVectorClass, 0x7E4E58 TypeList):
// each the template body of runtime/vectorclass.h again, compared by hand
// with the pseudocode (ledger/vectors.tsv marks the byte-wise compares as
// differing from the pointer instantiations: the three bytes are compared
// one by one, which ColorStruct's operator== of color/colorstruct.h does).
// The copy constructor and the assignment zero their new block before
// copying every colour of the other's capacity over it, which leaves
// nothing of the zeroing to see. GetItemIndex divides the unsigned byte
// distance by three: the element index for a colour of the storage.
// gamemd 0x645A70 DynamicVectorClass<ColorStruct>::DynamicVectorClass(int, ColorStruct *)
template DynamicVectorClass<ColorStruct>::DynamicVectorClass(int, ColorStruct *);
// gamemd 0x478220 VectorClass<ColorStruct>::VectorClass(VectorClass<ColorStruct> const &)
template VectorClass<ColorStruct>::VectorClass(VectorClass<ColorStruct> const &);
// gamemd 0x4788E0 VectorClass<ColorStruct>::operator=(VectorClass<ColorStruct> const &)
template VectorClass<ColorStruct> & VectorClass<ColorStruct>::operator=(VectorClass<ColorStruct> const &);
// gamemd 0x4786D0 VectorClass<ColorStruct>::~VectorClass() (deleting)
// gamemd 0x645B10 DynamicVectorClass<ColorStruct>::~DynamicVectorClass() (deleting)
// gamemd 0x477AC0 TypeList<ColorStruct>::~TypeList() (deleting)
template VectorClass<ColorStruct>::~VectorClass();
// gamemd 0x4782E0 VectorClass<ColorStruct>::operator==(VectorClass<ColorStruct> const &) const
template bool VectorClass<ColorStruct>::operator==(VectorClass<ColorStruct> const &) const;
// gamemd 0x478440 VectorClass<ColorStruct>::Clear()
template void VectorClass<ColorStruct>::Clear();
// gamemd 0x477900 DynamicVectorClass<ColorStruct>::Clear()
template void DynamicVectorClass<ColorStruct>::Clear();
// gamemd 0x478470 VectorClass<ColorStruct>::FindItemIndex(ColorStruct const &) const
template int VectorClass<ColorStruct>::FindItemIndex(ColorStruct const &) const;
// gamemd 0x4785F0 DynamicVectorClass<ColorStruct>::FindItemIndex(ColorStruct const &) const
template int DynamicVectorClass<ColorStruct>::FindItemIndex(ColorStruct const &) const;
// gamemd 0x4784C0 VectorClass<ColorStruct>::GetItemIndex(ColorStruct const *) const
// gamemd 0x477930 VectorClass<ColorStruct>::GetItemIndex(ColorStruct const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<ColorStruct>::GetItemIndex(ColorStruct const *) const;
// gamemd 0x477960 VectorClass<ColorStruct>::GetItem(int) const
template ColorStruct VectorClass<ColorStruct>::GetItem(int) const;

#include "ini/cciniclass.h"
#include "platform/com.h"
#include "runtime/fpu.h"
#include "swizzle/swizzlemanagerclass.h"
#include "trigger/triggerimage.h"

#include <cstring>

// gamemd 0x645660 ParticleTypeClass::Load(IStream *)
long OPENYR_SYSTEM_CALL ParticleTypeClass::Load(IStream * stream)
{
	long result = ObjectTypeClass::Load(stream); // 0x5F9720
	if (static_cast<int>(result) < 0) {
		return result;
	}
	// The no-init constructor in place (0x5F7320; then the four vtable
	// words, which the object has): the UI name is resolved again from
	// its label, the rest it resets is already reset.
	ObjectTypeClass::ConstructNoInit();
	// The colour list is constructed again over the loaded image
	// (0x645A70 with 0 and null, then the TypeList's vtable), which drops
	// the image's stale pointer; here the list held nothing loaded, and
	// one it held is freed instead.
	ColorList.Clear();
	ColorList.IsInitialized = true;
	ColorList.CapacityIncrement = 10;
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&Warhead)); // 0xB0C110, 0x6CF240; +0x2E4
	int count = 0;
	result = stream->Read(&count, 4, nullptr); // slot +0x0C; the count goes through the first argument's slot
	if (static_cast<int>(result) < 0) {
		return result;
	}
	for (int i = 0; i < count; ++i) {
		ColorStruct color{0, 0, 0};
		result = stream->Read(&color, 3, nullptr);
		if (static_cast<int>(result) < 0) {
			return result;
		}
		ColorList.AddItem(color); // inlined, through the vtable's SetCapacity
	}
	LoadTheaterImage(); // 0x5F9070
	return 0;
}

// gamemd 0x6457A0 ParticleTypeClass::Save(IStream *, BOOL)
long OPENYR_SYSTEM_CALL ParticleTypeClass::Save(IStream * stream, int clearDirty)
{
	long result = ObjectTypeClass::Save(stream, clearDirty); // 0x5F9950
	if (static_cast<int>(result) < 0) {
		return result;
	}
	// The count goes through the clearDirty argument's slot, and the loop
	// runs to what that slot holds (the count written).
	int const count = ColorList.Count; // +0x2C8
	result = stream->Write(&count, 4, nullptr); // slot +0x10
	if (static_cast<int>(result) < 0) {
		return result;
	}
	for (int i = 0; i < count; ++i) {
		if (static_cast<int>(stream->Write(&ColorList.Items[i], 3, nullptr)) < 0) { // +0x2BC
			break;
		}
	}
	return 0;
}

// gamemd 0x644F50 ParticleTypeClass::LoadFromINI(CCINIClass *)
bool ParticleTypeClass::LoadFromINI(INIClass * ini)
{
	ini->Reset(); // 0x526B00
	if (!ObjectTypeClass::LoadFromINI(ini)) { // 0x5F92D0
		return false;
	}
	char const * const section = ID; // +0x24 (through 0x524EC0, which answers it)
	{
		// The default is a new empty list (0x645A70 with 0 and null, the
		// TypeList's vtable), passed by value: a section without the key
		// empties the colour list. The answer is assigned (0x4788E0, then
		// Count, CapacityIncrement and the TypeList's word) and freed
		// (0x478440).
		TypeList<ColorStruct> const defaults;
		TypeList<ColorStruct> colors;
		ini->ReadColorList(&colors, section, "ColorList", defaults); // 0x476B20
		ColorList = colors; // +0x2B8
	}
	MaxDC = ini->ReadInteger(section, "MaxDC", MaxDC);    // +0x2DC; 0x5276D0
	MaxEC = ini->ReadInteger(section, "MaxEC", MaxEC);    // +0x2E0
	Damage = ini->ReadInteger(section, "Damage", Damage); // +0x2E8
	char buffer[0x80];
	if (ini->ReadString(section, "Warhead", "", buffer, sizeof buffer) != 0) { // 0x528A10
		Warhead = WarheadTypeClass::FindOrAllocate(buffer); // 0x75E3B0; +0x2E4
	}
	StartFrame = ini->ReadInteger(section, "StartFrame", StartFrame);          // +0x2EC
	NumLoopFrames = ini->ReadInteger(section, "NumLoopFrames", NumLoopFrames); // +0x2F0
	Translucency = ini->ReadInteger(section, "Translucency", Translucency);    // +0x2F4
	WindEffect = ini->ReadInteger(section, "WindEffect", WindEffect);          // +0x2F8
	Velocity = FPU::Chop_To_Float(ini->ReadDouble(section, "Velocity", Velocity)); // +0x2FC; 0x5283D0, fstps
	Deacc = FPU::Chop_To_Float(ini->ReadDouble(section, "Deacc", Deacc));          // +0x300
	Radius = ini->ReadInteger(section, "Radius", Radius);                      // +0x304
	DeleteOnStateLimit = ini->ReadBool(section, "DeleteOnStateLimit", DeleteOnStateLimit); // +0x308; 0x5295F0
	// The three state bytes' defaults sign-extended (movsx), the two
	// translucency states' zero-extended; the answers' low bytes kept.
	EndStateAI = static_cast<unsigned char>(ini->ReadInteger(section, "EndStateAI", static_cast<signed char>(EndStateAI)));       // +0x309
	StartStateAI = static_cast<unsigned char>(ini->ReadInteger(section, "StartStateAI", static_cast<signed char>(StartStateAI))); // +0x30A
	StateAIAdvance = static_cast<unsigned char>(ini->ReadInteger(section, "StateAIAdvance", static_cast<signed char>(StateAIAdvance))); // +0x30B
	Translucent50State = static_cast<unsigned char>(ini->ReadInteger(section, "Translucent50State", Translucent50State)); // +0x30E
	Translucent25State = static_cast<unsigned char>(ini->ReadInteger(section, "Translucent25State", Translucent25State)); // +0x30D
	Normalized = ini->ReadBool(section, "Normalized", Normalized);         // +0x30F
	ColorSpeed = ini->ReadDouble(section, "ColorSpeed", ColorSpeed);       // +0x2B0
	XVelocity = ini->ReadInteger(section, "XVelocity", XVelocity);         // +0x2A0
	YVelocity = ini->ReadInteger(section, "YVelocity", YVelocity);         // +0x2A4
	MinZVelocity = ini->ReadInteger(section, "MinZVelocity", MinZVelocity); // +0x2A8
	ZVelocityRange = ini->ReadInteger(section, "ZVelocityRange", ZVelocityRange); // +0x2AC
	CoordStruct offset;
	NextParticleOffset = *ini->ReadCoordinates(&offset, section, "NextParticleOffset", &NextParticleOffset); // 0x476420; +0x294
	CCINIClass * const cc = static_cast<CCINIClass *>(ini);
	unsigned char bytes[3];
	unsigned char const start1[3] = {StartColor1.R, StartColor1.G, StartColor1.B};
	cc->Read3Bytes(bytes, section, "StartColor1", start1); // 0x474B50; +0x2D4
	StartColor1 = ColorStruct{bytes[0], bytes[1], bytes[2]};
	unsigned char const start2[3] = {StartColor2.R, StartColor2.G, StartColor2.B};
	cc->Read3Bytes(bytes, section, "StartColor2", start2); // +0x2D7
	StartColor2 = ColorStruct{bytes[0], bytes[1], bytes[2]};
	// Quirk kept: the default is EndStateAI (+0x309), sign-extended.
	FinalDamageState = static_cast<unsigned char>(ini->ReadInteger(section, "FinalDamageState", static_cast<signed char>(EndStateAI))); // +0x30C
	char name[0x20];
	if (ini->ReadString(section, "NextParticle", nullptr, name, sizeof name) != 0) {
		NextParticle = FindOrAllocate(name); // 0x645430 inlined; +0x310
	}
	// BehavesLike: the buffer starts empty, and a section without the key
	// gives -1 (FindBehavesLike, 0x6458D0, inlined over the table at
	// 0x8370BC).
	name[0] = '\0';
	ini->ReadString(section, "BehavesLike", nullptr, name, sizeof name);
	BehavesLike = FindBehavesLike(name); // +0x314
	if constexpr (Library::Points) {
		// LIBRARY Gamma8 DamageRange=, Palette= (Ares 0.C).
		Library::Read_Particle_Type(this, ini);
	}
	return true;
}

void ParticleTypeClass::Pack_Image(unsigned char * image) const
{
	using namespace TriggerImage;
	ObjectTypeClass::Pack_Image(image);
	Put32(image, 0x294, static_cast<unsigned>(NextParticleOffset.X));
	Put32(image, 0x298, static_cast<unsigned>(NextParticleOffset.Y));
	Put32(image, 0x29C, static_cast<unsigned>(NextParticleOffset.Z));
	Put32(image, 0x2A0, static_cast<unsigned>(XVelocity));
	Put32(image, 0x2A4, static_cast<unsigned>(YVelocity));
	Put32(image, 0x2A8, static_cast<unsigned>(MinZVelocity));
	Put32(image, 0x2AC, static_cast<unsigned>(ZVelocityRange));
	std::memcpy(image + 0x2B0, &ColorSpeed, 8);
	image[0x2D4] = StartColor1.R;
	image[0x2D5] = StartColor1.G;
	image[0x2D6] = StartColor1.B;
	image[0x2D7] = StartColor2.R;
	image[0x2D8] = StartColor2.G;
	image[0x2D9] = StartColor2.B;
	Put32(image, 0x2DC, static_cast<unsigned>(MaxDC));
	Put32(image, 0x2E0, static_cast<unsigned>(MaxEC));
	Put32(image, 0x2E4, IdOf(Warhead));
	Put32(image, 0x2E8, static_cast<unsigned>(Damage));
	Put32(image, 0x2EC, static_cast<unsigned>(StartFrame));
	Put32(image, 0x2F0, static_cast<unsigned>(NumLoopFrames));
	Put32(image, 0x2F4, static_cast<unsigned>(Translucency));
	Put32(image, 0x2F8, static_cast<unsigned>(WindEffect));
	std::memcpy(image + 0x2FC, &Velocity, 4);
	std::memcpy(image + 0x300, &Deacc, 4);
	Put32(image, 0x304, static_cast<unsigned>(Radius));
	image[0x308] = DeleteOnStateLimit ? 1 : 0;
	image[0x309] = EndStateAI;
	image[0x30A] = StartStateAI;
	image[0x30B] = StateAIAdvance;
	image[0x30C] = FinalDamageState;
	image[0x30D] = Translucent25State;
	image[0x30E] = Translucent50State;
	image[0x30F] = Normalized ? 1 : 0;
	Put32(image, 0x310, static_cast<unsigned>(NextParticle));
	Put32(image, 0x314, static_cast<unsigned>(BehavesLike));
}

void ParticleTypeClass::Unpack_Image(unsigned char const * image)
{
	using namespace TriggerImage;
	ObjectTypeClass::Unpack_Image(image);
	NextParticleOffset.X = static_cast<int>(Get32(image, 0x294));
	NextParticleOffset.Y = static_cast<int>(Get32(image, 0x298));
	NextParticleOffset.Z = static_cast<int>(Get32(image, 0x29C));
	XVelocity = static_cast<int>(Get32(image, 0x2A0));
	YVelocity = static_cast<int>(Get32(image, 0x2A4));
	MinZVelocity = static_cast<int>(Get32(image, 0x2A8));
	ZVelocityRange = static_cast<int>(Get32(image, 0x2AC));
	std::memcpy(&ColorSpeed, image + 0x2B0, 8);
	StartColor1 = ColorStruct{image[0x2D4], image[0x2D5], image[0x2D6]};
	StartColor2 = ColorStruct{image[0x2D7], image[0x2D8], image[0x2D9]};
	MaxDC = static_cast<int>(Get32(image, 0x2DC));
	MaxEC = static_cast<int>(Get32(image, 0x2E0));
	Warhead = FromId<WarheadTypeClass>(Get32(image, 0x2E4));
	Damage = static_cast<int>(Get32(image, 0x2E8));
	StartFrame = static_cast<int>(Get32(image, 0x2EC));
	NumLoopFrames = static_cast<int>(Get32(image, 0x2F0));
	Translucency = static_cast<int>(Get32(image, 0x2F4));
	WindEffect = static_cast<int>(Get32(image, 0x2F8));
	std::memcpy(&Velocity, image + 0x2FC, 4);
	std::memcpy(&Deacc, image + 0x300, 4);
	Radius = static_cast<int>(Get32(image, 0x304));
	DeleteOnStateLimit = image[0x308] != 0;
	EndStateAI = image[0x309];
	StartStateAI = image[0x30A];
	StateAIAdvance = image[0x30B];
	FinalDamageState = image[0x30C];
	Translucent25State = image[0x30D];
	Translucent50State = image[0x30E];
	Normalized = image[0x30F] != 0;
	NextParticle = static_cast<int>(Get32(image, 0x310));
	BehavesLike = static_cast<int>(Get32(image, 0x314));
}

// gamemd 0x644DD0 ParticleTypeClass::ParticleTypeClass(noinit_t) (?)
void ParticleTypeClass::ConstructNoInit()
{
	ObjectTypeClass::ConstructNoInit(); // 0x5F7320
	SavedLists::Reset(ColorList); // +0x2B8
}

// gamemd 0x6454C0 ParticleTypeClass::IDOf(int) (?)
char const * ParticleTypeClass::IDOf(int index)
{
	if (static_cast<unsigned>(index) < static_cast<unsigned>(Array.Count)) { // 0xA83DA8
		return Array.Items[index]->ID; // 0xA83D9C; +0x24
	}
	return nullptr;
}
