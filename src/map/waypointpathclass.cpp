#include "map/waypointpathclass.h"

#include "runtime/fixes.h"

#include <cstddef>
#include <cstring>
#include <new>

// gamemd 0x763590 WaypointPathClass::Array initializer (?)
// gamemd 0x7635D0 WaypointPathClass::Array exit routine (?)
DynamicVectorClass<WaypointPathClass *> WaypointPathClass::Array;

namespace {

// The array new of both SetCapacity bodies: `capacity` waypoints built
// all zero (0x437090 and 0x41C230 with three zeros) in a new block (the
// allocator 0x7C8E17), or in the caller's buffer, the count in its first
// word and the elements from four bytes in (the last one four bytes past
// its end; see FIX WaypointBufferCookie in VectorClass's SetCapacity);
// null when no block could be had.
WaypointClass * New_Waypoints(int capacity, WaypointClass * items)
{
	WaypointClass * block = items;
	if (items != nullptr && !Fixes::Enabled) {
		unsigned char * const bytes = reinterpret_cast<unsigned char *>(items);
		std::memcpy(bytes, &capacity, 4); // the array new's count
		block = reinterpret_cast<WaypointClass *>(bytes + 4);
	}
	if (items == nullptr) {
		block = static_cast<WaypointClass *>(
			::operator new(static_cast<std::size_t>(capacity) * sizeof(WaypointClass), std::nothrow));
		if (block == nullptr) {
			return nullptr;
		}
	}
	for (int i = 0; i < capacity; ++i) {
		block[i] = WaypointClass{0, 0, 0};
	}
	return block;
}

} // namespace

// (Ghidra's FUN_00764760; its one caller is WaypointPathClass::Load.)
// gamemd 0x764760 VectorClass<WaypointClass>::VectorClass(int, WaypointClass *)
template<>
VectorClass<WaypointClass>::VectorClass(int capacity, WaypointClass * items)
	: Items(nullptr)       // +0x04
	, Capacity(capacity)   // +0x08
	, IsInitialized(true)  // +0x0C
	, IsAllocated(false)   // +0x0D
{
	if (capacity == 0) {
		return;
	}
	if (items != nullptr) {
		Items = New_Waypoints(capacity, items);
		return;
	}
	Items = New_Waypoints(capacity, nullptr); // the allocator 0x7C8E17
	// Recorded as owned even when the block was not had.
	IsAllocated = true;
}

// gamemd 0x764110 VectorClass<WaypointClass>::SetCapacity(int, WaypointClass *)
template<>
bool VectorClass<WaypointClass>::SetCapacity(int capacity, WaypointClass * items)
{
	// FIX WaypointBufferCookie: the executable builds the waypoints in a
	// caller's buffer with an array new, which puts the count in the
	// buffer's first word and the elements from four bytes in (the last
	// one four bytes past the buffer's end; the same in DynamicVectorClass's
	// SetCapacity and the constructor); this fills the buffer from its
	// start.
	if (capacity == 0) {
		Clear(); // slot 3, through the vtable (0x764220)
		return true;
	}
	IsInitialized = false; // +0x0C
	WaypointClass * const block = New_Waypoints(capacity, items);
	IsInitialized = true;
	if (block == nullptr) {
		return false;
	}
	if (Items != nullptr) { // +0x04
		int const kept = (capacity < Capacity) ? capacity : Capacity; // +0x08
		for (int i = 0; i < kept; ++i) {
			block[i] = Items[i];
		}
		if (IsAllocated) { // +0x0D; the array delete (0x7C8B3D)
			::operator delete(Items);
			Items = nullptr;
		}
	}
	Items = block;
	Capacity = capacity;
	IsAllocated = (items == nullptr);
	return true;
}

// The same with the count cut to the new capacity (also after Clear).
// gamemd 0x7642E0 DynamicVectorClass<WaypointClass>::SetCapacity(int, WaypointClass *)
template<>
bool DynamicVectorClass<WaypointClass>::SetCapacity(int capacity, WaypointClass * items)
{
	if (capacity == 0) {
		Clear(); // slot 3, through the vtable
	} else {
		IsInitialized = false;
		WaypointClass * const block = New_Waypoints(capacity, items);
		IsInitialized = true;
		if (block == nullptr) {
			return false;
		}
		if (Items != nullptr) {
			int const kept = (capacity < Capacity) ? capacity : Capacity;
			for (int i = 0; i < kept; ++i) {
				block[i] = Items[i];
			}
			if (IsAllocated) { // the array delete (0x41C490 with 3)
				::operator delete(Items);
				Items = nullptr;
			}
		}
		Items = block;
		Capacity = capacity;
		IsAllocated = (items == nullptr);
	}
	if (Capacity < Count) { // +0x10
		Count = Capacity;
	}
	return true;
}

// gamemd 0x763730 WaypointPathClass::WaypointPathClass()
WaypointPathClass::WaypointPathClass()
	: AbstractClass()
	, CurrentWaypointIndex(-1)
	, Waypoints()  // empty, increment 10
{
	// The inlined DynamicVectorClass::AddItem, as in the constructor below.
	Array.AddItem(this);
}

// gamemd 0x763810 WaypointPathClass::WaypointPathClass(int index)
WaypointPathClass::WaypointPathClass(int index)
	: AbstractClass()
	, CurrentWaypointIndex(-1)
	, Waypoints()  // empty, increment 10, as the inlined vector constructor leaves it
{
	if (index < 0 || index > 11) {
		return;
	}
	// The inlined DynamicVectorClass::AddItem: the path is dropped when the
	// vector is full and may not grow.
	Array.AddItem(this);
}

// gamemd 0x763980 WaypointPathClass::GetWaypoint(int index) const
WaypointClass * WaypointPathClass::GetWaypoint(int index) const
{
	if (index >= 0 && index < Waypoints.Count) {
		return Waypoints.Items + index;
	}
	return nullptr;
}

// gamemd 0x7639A0 WaypointPathClass::Add_Waypoint(WaypointClass const &) (?)
bool WaypointPathClass::Add_Waypoint(WaypointClass const & waypoint)
{
	// The cell's centre is made first (cdq, and 0xFF, add, sar 8: toward
	// zero; movsx of the low word).
	WaypointClass const centre{static_cast<short>(waypoint.X / 256) * 256 + 0x80,
		static_cast<short>(waypoint.Y / 256) * 256 + 0x80, waypoint.Unknown_08};
	if (CurrentWaypointIndex != -1) { // +0x24
		return true;
	}
	Waypoints.AddItem(centre); // inlined, the growth through slot 2
	return true;
}

// gamemd 0x763AF0 WaypointPathClass::Set_Waypoint(int, WaypointClass const &) (?)
void WaypointPathClass::Set_Waypoint(int index, WaypointClass const & waypoint)
{
	// The element's address is also tested for null (never null here).
	if (index >= 0 && index < Waypoints.Count) { // +0x38
		Waypoints.Items[index] = waypoint; // +0x2C
	}
}

// gamemd 0x763B30 WaypointPathClass::Remove_Waypoint(int) (?)
void WaypointPathClass::Remove_Waypoint(int index)
{
	if (index < 0 || index >= Waypoints.Count) {
		return;
	}
	if (index == CurrentWaypointIndex || index == Waypoints.Count - 1) {
		CurrentWaypointIndex = -1;
	}
	Waypoints.RemoveItem(index); // inlined: the later ones moved down
}

// gamemd 0x763BA0 WaypointPathClass::GetWaypointAfter(WaypointClass const * waypoint) const
WaypointClass * WaypointPathClass::GetWaypointAfter(WaypointClass const * waypoint) const
{
	// DynamicVectorClass<WaypointClass>::ID(WaypointClass const *) (vtable
	// slot 5, 0x763F30, no pseudocode): the byte distance from Items
	// divided by 12, unsigned; 0 while the vector is not initialized.
	unsigned index = 0;
	if (Waypoints.IsInitialized) {
		index = static_cast<unsigned>(
			reinterpret_cast<char const *>(waypoint) - reinterpret_cast<char const *>(Waypoints.Items)) / sizeof(WaypointClass);
	}
	int next = static_cast<int>(index) + 1;
	if (CurrentWaypointIndex != -1 && next == Waypoints.Count) {
		next = CurrentWaypointIndex;
	}
	if (next >= 0 && next < Waypoints.Count) {
		return Waypoints.Items + next;
	}
	return nullptr;
}

// gamemd 0x763A50 WaypointPathClass::WaypointExistsAt(WaypointClass const * waypoint)
bool WaypointPathClass::WaypointExistsAt(WaypointClass const * waypoint)
{
	// The count first: an empty path answers false without reading the
	// waypoint (which may then be null).
	int const count = Waypoints.Count;
	if (count <= 0) {
		return false;
	}
	// Leptons to cells: divided by 256 toward zero, compared as shorts.
	short const x = static_cast<short>(waypoint->X / 256);
	short const y = static_cast<short>(waypoint->Y / 256);
	for (int i = 0; i < count; ++i) {
		WaypointClass const & candidate = Waypoints.Items[i];
		if (static_cast<short>(candidate.X / 256) == x && static_cast<short>(candidate.Y / 256) == y) {
			CurrentWaypointIndex = i;
			return true;
		}
	}
	return false;
}

#include "platform/com.h"
#include "runtime/crc.h"
#include "trigger/triggerimage.h"

// gamemd 0x763BE0 WaypointPathClass::Clear() (?)
void WaypointPathClass::Clear()
{
	Waypoints.Clear(); // slot 3 (+0x0C) on +0x28
	CurrentWaypointIndex = -1; // +0x24
}

// gamemd 0x7637D0 WaypointPathClass::WaypointPathClass(noinit_t)
void WaypointPathClass::ConstructNoInit()
{
	// AbstractClass's no-init part (0x4101C0) and the vtables: the
	// language's. The vector's no-init part stores its vtable (0x7F6ED4).
	Waypoints.ConstructNoInit();
}

// gamemd 0x763E20 WaypointPathClass::~WaypointPathClass() (deleting)
// gamemd 0x7638C0 WaypointPathClass::~WaypointPathClass()
// (0x7638C0 is the plain body the deleting one holds in line.)
WaypointPathClass::~WaypointPathClass()
{
	AbstractClass::AnnounceExpiredPointer(this, true); // 0x7258D0
	// Array's FindItemIndex (slot 4), then DynamicVectorClass::RemoveItem
	// inlined: only an index inside the count is taken out.
	WaypointPathClass * const self = this;
	int const index = Array.FindItemIndex(self);
	if (index != -1 && index < Array.Count) {
		Array.RemoveItem(index);
	}
	// The waypoints' vector destructor inline (an allocated block freed,
	// Items nulled, IsAllocated and Capacity cleared), then
	// AbstractClass::~AbstractClass (0x4101F0): the member's own
	// destructor here.
}

// gamemd 0x763C30 WaypointPathClass::GetClassID(CLSID *) const
long OPENYR_SYSTEM_CALL WaypointPathClass::GetClassID(ClassID * id) const
{
	if (id == nullptr) {
		return static_cast<long>(0x80004003u); // E_POINTER
	}
	// The four dwords at 0x7E9850: F73125BA, 11D21054, 60007281, B55B0508.
	*id = ClassID{0xF73125BAu, 0x1054, 0x11D2, {0x81, 0x72, 0x00, 0x60, 0x08, 0x05, 0x5B, 0xB5}};
	return 0;
}

// gamemd 0x763C70 WaypointPathClass::Load(IStream *)
long OPENYR_SYSTEM_CALL WaypointPathClass::Load(IStream * stream)
{
	long result = Internal_Load(stream); // 0x410380
	if (static_cast<int>(result) < 0) {
		return result;
	}
	// The no-init constructor (0x7637D0's body, in line here: 0x4101C0
	// and the vtables, +0x00 .. +0x0C, the vector's at +0x28).
	ConstructNoInit();
	// The count goes through the this argument's stack slot.
	int count = 0;
	result = stream->Read(&count, 4, nullptr); // slot +0x0C
	if (static_cast<int>(result) < 0) {
		// Modelling: the executable's vector keeps the image's words (a
		// stale block pointer of the saving process) after the image was
		// laid over the object; the image is not laid over the 64-bit
		// object (AbstractClass::Internal_Load), so it keeps what it held.
		return result;
	}
	// The vector is constructed again over the image (VectorClass's
	// constructor 0x764760 with no items; increment 10, count 0), which
	// drops the image's stale pointer without freeing it. Modelling: the
	// vector holds no image here; a block it held is freed (one the class
	// factory's object never has).
	Waypoints.Clear();
	Waypoints.IsInitialized = true;  // +0x34
	Waypoints.CapacityIncrement = 10; // +0x3C
	for (int i = 0; i < count; ++i) {
		WaypointClass waypoint{0, 0, 0}; // zeroed before each read
		result = stream->Read(&waypoint, sizeof(waypoint), nullptr);
		if (static_cast<int>(result) < 0) {
			return result;
		}
		// DynamicVectorClass::AddItem inlined: a full vector that may not
		// grow drops the waypoint.
		Waypoints.AddItem(waypoint);
	}
	return 0;
}

// gamemd 0x763D90 WaypointPathClass::Save(IStream *, BOOL)
long OPENYR_SYSTEM_CALL WaypointPathClass::Save(IStream * stream, int clearDirty)
{
	long result = Internal_Save(stream, clearDirty); // 0x410320
	if (static_cast<int>(result) < 0) {
		return result;
	}
	// The count goes through the clearDirty argument's stack slot, and the
	// loop runs to what that slot holds.
	int const count = Waypoints.Count; // +0x38
	result = stream->Write(&count, 4, nullptr); // slot +0x10
	if (static_cast<int>(result) < 0) {
		return result;
	}
	for (int i = 0; i < count; ++i) {
		result = stream->Write(&Waypoints.Items[i], sizeof(WaypointClass), nullptr); // +0x2C
		if (static_cast<int>(result) < 0) {
			return result;
		}
	}
	return 0;
}

// gamemd 0x763C00 WaypointPathClass::ComputeCRC(CRCEngine &) const
void WaypointPathClass::ComputeCRC(CRCEngine & crc) const
{
	AbstractClass::ComputeCRC(crc); // 0x410410
	crc(CurrentWaypointIndex);      // +0x24; 0x4A1D50
	crc(Waypoints.Count);           // +0x38
}

void WaypointPathClass::Pack_Image(unsigned char * image) const
{
	using namespace TriggerImage;
	AbstractClass::Pack_Image(image);
	if (Size() < 0x40) {
		return;
	}
	Put32(image, 0x24, static_cast<unsigned>(CurrentWaypointIndex));
	// The vector's words (its vtable at +0x28 stays zero).
	Put32(image, 0x2C, IdOf(Waypoints.Items));
	Put32(image, 0x30, static_cast<unsigned>(Waypoints.Capacity));
	image[0x34] = Waypoints.IsInitialized ? 1 : 0;
	image[0x35] = Waypoints.IsAllocated ? 1 : 0;
	Put32(image, 0x38, static_cast<unsigned>(Waypoints.Count));
	Put32(image, 0x3C, static_cast<unsigned>(Waypoints.CapacityIncrement));
}

void WaypointPathClass::Unpack_Image(unsigned char const * image)
{
	using namespace TriggerImage;
	AbstractClass::Unpack_Image(image);
	if (Size() < 0x40) {
		return;
	}
	CurrentWaypointIndex = static_cast<int>(Get32(image, 0x24));
	// The vector (+0x28 .. +0x3F) is made anew by Load.
}

#include "runtime/vectorclass.h"

// The vector functions the executable holds for WaypointClass: each is a
// template body of runtime/vectorclass.h again (tools/vectors.py compared its
// normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x7642B0 VectorClass<WaypointClass>::GetItemIndex(WaypointClass const *) const
// gamemd 0x763F30 VectorClass<WaypointClass>::GetItemIndex(WaypointClass const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<WaypointClass>::GetItemIndex(WaypointClass const *) const;
// gamemd 0x7640B0 VectorClass<WaypointClass>::operator==(VectorClass<WaypointClass> const &) const
template bool VectorClass<WaypointClass>::operator==(VectorClass<WaypointClass> const &) const;
// gamemd 0x764260 VectorClass<WaypointClass>::FindItemIndex(WaypointClass const &) const
template int VectorClass<WaypointClass>::FindItemIndex(WaypointClass const &) const;
// gamemd 0x763F60 VectorClass<WaypointClass>::GetItem(int) const
template WaypointClass VectorClass<WaypointClass>::GetItem(int) const;

// The vector functions the executable holds for WaypointPathClass *: each is a
// template body of runtime/vectorclass.h again (tools/vectors.py compared its
// normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x7646C0 VectorClass<WaypointPathClass *>::~VectorClass() (deleting)
// gamemd 0x764710 DynamicVectorClass<WaypointPathClass *>::~DynamicVectorClass() (deleting)
template VectorClass<WaypointPathClass *>::~VectorClass();
// gamemd 0x764460 VectorClass<WaypointPathClass *>::operator==(VectorClass<WaypointPathClass *> const &) const
template bool VectorClass<WaypointPathClass *>::operator==(VectorClass<WaypointPathClass *> const &) const;
// gamemd 0x7644A0 VectorClass<WaypointPathClass *>::SetCapacity(int, WaypointPathClass * *)
template bool VectorClass<WaypointPathClass *>::SetCapacity(int, WaypointPathClass * *);
// gamemd 0x7645E0 DynamicVectorClass<WaypointPathClass *>::SetCapacity(int, WaypointPathClass * *)
template bool DynamicVectorClass<WaypointPathClass *>::SetCapacity(int, WaypointPathClass * *);
// gamemd 0x764550 VectorClass<WaypointPathClass *>::Clear()
template void VectorClass<WaypointPathClass *>::Clear();
// gamemd 0x763F90 DynamicVectorClass<WaypointPathClass *>::Clear()
template void DynamicVectorClass<WaypointPathClass *>::Clear();
// gamemd 0x764580 VectorClass<WaypointPathClass *>::FindItemIndex(WaypointPathClass * const &) const
template int VectorClass<WaypointPathClass *>::FindItemIndex(WaypointPathClass * const &) const;
// gamemd 0x764690 DynamicVectorClass<WaypointPathClass *>::FindItemIndex(WaypointPathClass * const &) const
template int DynamicVectorClass<WaypointPathClass *>::FindItemIndex(WaypointPathClass * const &) const;
// gamemd 0x7645C0 VectorClass<WaypointPathClass *>::GetItemIndex(WaypointPathClass * const *) const
// gamemd 0x763FC0 VectorClass<WaypointPathClass *>::GetItemIndex(WaypointPathClass * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<WaypointPathClass *>::GetItemIndex(WaypointPathClass * const *) const;
// gamemd 0x763FE0 VectorClass<WaypointPathClass *>::GetItem(int) const
template WaypointPathClass * VectorClass<WaypointPathClass *>::GetItem(int) const;
