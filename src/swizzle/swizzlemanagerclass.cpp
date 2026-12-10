#include "swizzle/swizzlemanagerclass.h"

#include "runtime/fixes.h"
#include "runtime/qsort.h"

#include <csignal>
#include <cstring>
#include <new>

unsigned char const SwizzleManagerClass::IID_IUnknown[16] = {
	0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xC0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x46};
unsigned char const SwizzleManagerClass::IID_ISwizzle[16] = {
	0x70, 0xCA, 0xF0, 0x5F, 0x12, 0x8B, 0xD1, 0x11, 0xB7, 0x08, 0x00, 0xA0, 0x24, 0xDD, 0xAF, 0xD1};

// gamemd 0x6CF070 SwizzleManagerClass::Instance initializer (?)
// gamemd 0x6CF0F0 SwizzleManagerClass::Instance exit routine (?)
// The constructor in line (both vectors empty, their increment raised to
// 1000); the exit routine 0x6CF0F0 is the destructor's body in line.
SwizzleManagerClass SwizzleManagerClass::Instance; // 0xB0C110

namespace {

// gamemd 0x6CF320 SwizzleManagerClass::CompareByID(void const *, void const *) (?)
// ResolvePointers' qsort comparator (a cdecl function pushed as an
// immediate): orders by the saved id, -1 / 0 / 1.
int CompareByID(void const * left, void const * right)
{
	std::uintptr_t const a = static_cast<SwizzlePointerClass const *>(left)->ID;
	std::uintptr_t const b = static_cast<SwizzlePointerClass const *>(right)->ID;
	if (a == b) {
		return 0;
	}
	// The original compares the ids as signed 32-bit words.
	return static_cast<long>(a) >= static_cast<long>(b) ? 1 : -1;
}

} // namespace

// gamemd 0x6CF180 SwizzleManagerClass::SwizzleManagerClass()
SwizzleManagerClass::SwizzleManagerClass()
{
	// Both vectors start empty with the default increment of 10, which the
	// constructor then raises to 1000.
	Swizzles_Old.CapacityIncrement = 1000;
	Swizzles_New.CapacityIncrement = 1000;
}

// gamemd 0x6CF1D0 SwizzleManagerClass::~SwizzleManagerClass()
SwizzleManagerClass::~SwizzleManagerClass()
{
	ResolvePointers(); // 0x6CF350
	// Swizzles_New's, then Swizzles_Old's VectorClass part: the language's.
}

// gamemd 0x6CF430 SwizzleManagerClass::QueryInterface(REFIID, void**)
int OPENYR_SYSTEM_CALL SwizzleManagerClass::QueryInterface(unsigned char const iid[16], void ** result)
{
	if (result == nullptr) {
		return E_POINTER_;
	}
	if (std::memcmp(iid, IID_ISwizzle, 16) != 0 && std::memcmp(iid, IID_IUnknown, 16) != 0) {
		return E_NOINTERFACE_;
	}
	*result = this;
	AddRef(); // slot 1
	return S_OK_;
}

// gamemd 0x6CF4B0 SwizzleManagerClass::AddRef()
unsigned long OPENYR_SYSTEM_CALL SwizzleManagerClass::AddRef()
{
	return 1;
}

// gamemd 0x6CF4C0 SwizzleManagerClass::Release()
unsigned long OPENYR_SYSTEM_CALL SwizzleManagerClass::Release()
{
	return 1;
}

// gamemd 0x6CF230 SwizzleManagerClass::Reset()
int OPENYR_SYSTEM_CALL SwizzleManagerClass::Reset()
{
	ResolvePointers();
	return S_OK_;
}

// gamemd 0x6CF240 SwizzleManagerClass::Swizzle(void**)
int OPENYR_SYSTEM_CALL SwizzleManagerClass::Swizzle(void ** pointer)
{
	if (pointer == nullptr) {
		return E_POINTER_;
	}
	std::uintptr_t const id = reinterpret_cast<std::uintptr_t>(*pointer);
	if (id == 0) {
		return S_OK_;
	}
	// DynamicVectorClass::AddItem, inlined in the original; a full list
	// that cannot grow drops the request.
	Swizzles_Old.AddItem(SwizzlePointerClass{id, pointer});
	*pointer = nullptr;
	return S_OK_;
}

// gamemd 0x6CF490 SwizzleManagerClass::Fetch_Swizzle_ID(void*, long*) const
int OPENYR_SYSTEM_CALL SwizzleManagerClass::Fetch_Swizzle_ID(void * pointer, long * id) const
{
	if (pointer == nullptr || id == nullptr) {
		return E_POINTER_;
	}
	*id = static_cast<long>(reinterpret_cast<std::uintptr_t>(pointer));
	return S_OK_;
}

// gamemd 0x6CF2C0 SwizzleManagerClass::Here_I_Am(long, void*)
int OPENYR_SYSTEM_CALL SwizzleManagerClass::Here_I_Am(long id, void * pointer)
{
	// AddItem inlined, as in Swizzle. A null id or pointer is recorded like
	// any other.
	Swizzles_New.AddItem(SwizzlePointerClass{static_cast<std::uintptr_t>(id), pointer});
	return S_OK_;
}

// gamemd 0x6CF4D0 SwizzleManagerClass::Save_Interface(IStream*, IUnknown*)
int OPENYR_SYSTEM_CALL SwizzleManagerClass::Save_Interface(void *, void *)
{
	return E_NOTIMPL_;
}

// gamemd 0x6CF4E0 SwizzleManagerClass::Load_Interface(IStream*, GUID*, void**)
int OPENYR_SYSTEM_CALL SwizzleManagerClass::Load_Interface(void *, void *, void **)
{
	return E_NOTIMPL_;
}

// gamemd 0x6CF410 SwizzleManagerClass::Get_Save_Size(int*) const
int OPENYR_SYSTEM_CALL SwizzleManagerClass::Get_Save_Size(int * size) const
{
	if (size == nullptr) {
		return E_POINTER_;
	}
	*size = 4;
	return S_OK_;
}

// gamemd 0x6CF350 SwizzleManagerClass::ResolvePointers()
// (?) Ghidra's FUN_006CF350; named by behavior
void SwizzleManagerClass::ResolvePointers()
{
	if (Swizzles_Old.Count == 0) {
		return;
	}
	if (Swizzles_New.Count > 0) {
		CRT_qsort(Swizzles_New.Items, static_cast<std::size_t>(Swizzles_New.Count), sizeof(SwizzlePointerClass), CompareByID);
	}
	if (Swizzles_Old.Count > 0) {
		CRT_qsort(Swizzles_Old.Items, static_cast<std::size_t>(Swizzles_Old.Count), sizeof(SwizzlePointerClass), CompareByID);
	}
	// The announced list is walked with no bound (its count, EBX, is
	// counted down and never tested), as the requests are.
	SwizzlePointerClass const * announced = Swizzles_New.Items;
	int announcedLeft = Swizzles_New.Count;
	SwizzlePointerClass const * request = Swizzles_Old.Items;
	int left = Swizzles_Old.Count;
	while (left > 0) {
		if constexpr (Fixes::Enabled) {
			if (announcedLeft <= 0) {
				// FIX SwizzleUnannounced (see below): past the announced
				// list, the request is left null.
				++request;
				--left;
				continue;
			}
		}
		long const wanted = static_cast<long>(request->ID); // compared as CompareByID does
		long have = static_cast<long>(announced->ID);
		if (wanted == have) {
			*static_cast<void **>(request->Pointer) = announced->Pointer;
			++request;
			--left;
			continue;
		}
		if (wanted > have) {
			// The announced ids below the wanted one passed over.
			do {
				++announced;
				--announcedLeft;
				if constexpr (Fixes::Enabled) {
					if (announcedLeft <= 0) {
						break;
					}
				}
				have = static_cast<long>(announced->ID);
			} while (wanted > have);
		}
		bool found = false;
		if constexpr (Fixes::Enabled) {
			found = announcedLeft > 0 && static_cast<long>(announced->ID) == wanted;
		} else {
			found = static_cast<long>(announced->ID) == wanted;
		}
		if (!found) {
			if constexpr (Fixes::Enabled) {
				// FIX SwizzleUnannounced: no object announced this id. The
				// executable divides 1 by a zero on its stack there
				// (0x6CF3CF-0x6CF3DD, an integer divide fault) and reads past
				// the announced list without a bound; this leaves the
				// pointer null, as Swizzle cleared it, and goes on.
				++request;
				--left;
			} else {
				// The executable's fault: 1 / 0 (idiv, 0x6CF3DD), an
				// integer divide exception. Modelling: raised as SIGFPE
				// here (the compiler turns a division of 1 into compares,
				// which would not fault and would loop on this request).
				std::raise(SIGFPE);
			}
		}
		// Found: the next round assigns it.
	}
	Swizzles_Old.Clear(); // through the vectors' vtables (slot 3)
	Swizzles_New.Clear();
}

#include "runtime/vectorclass.h"

// The vector functions the executable holds for SwizzlePointerClass: each is a
// template body of runtime/vectorclass.h again (tools/vectors.py compared its
// normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x6CF850 VectorClass<SwizzlePointerClass>::~VectorClass() (deleting)
// gamemd 0x6CF8A0 DynamicVectorClass<SwizzlePointerClass>::~DynamicVectorClass() (deleting)
template VectorClass<SwizzlePointerClass>::~VectorClass();
// gamemd 0x6CF690 VectorClass<SwizzlePointerClass>::Clear()
template void VectorClass<SwizzlePointerClass>::Clear();
// gamemd 0x6CF4F0 DynamicVectorClass<SwizzlePointerClass>::Clear()
template void DynamicVectorClass<SwizzlePointerClass>::Clear();
// gamemd 0x6CF700 VectorClass<SwizzlePointerClass>::GetItemIndex(SwizzlePointerClass const *) const
// gamemd 0x6CF520 VectorClass<SwizzlePointerClass>::GetItemIndex(SwizzlePointerClass const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<SwizzlePointerClass>::GetItemIndex(SwizzlePointerClass const *) const;
// The element compare is the saved id alone (see the header's operator==).
// gamemd 0x6CF560 VectorClass<SwizzlePointerClass>::operator==(VectorClass<SwizzlePointerClass> const &) const
template bool VectorClass<SwizzlePointerClass>::operator==(VectorClass<SwizzlePointerClass> const &) const;
// gamemd 0x6CF5A0 VectorClass<SwizzlePointerClass>::SetCapacity(int, SwizzlePointerClass *)
template bool VectorClass<SwizzlePointerClass>::SetCapacity(int, SwizzlePointerClass *);
// gamemd 0x6CF720 DynamicVectorClass<SwizzlePointerClass>::SetCapacity(int, SwizzlePointerClass *)
template bool DynamicVectorClass<SwizzlePointerClass>::SetCapacity(int, SwizzlePointerClass *);
// gamemd 0x6CF6C0 VectorClass<SwizzlePointerClass>::FindItemIndex(SwizzlePointerClass const &) const
template int VectorClass<SwizzlePointerClass>::FindItemIndex(SwizzlePointerClass const &) const;
// gamemd 0x6CF820 DynamicVectorClass<SwizzlePointerClass>::FindItemIndex(SwizzlePointerClass const &) const
template int DynamicVectorClass<SwizzlePointerClass>::FindItemIndex(SwizzlePointerClass const &) const;
// gamemd 0x6CF540 VectorClass<SwizzlePointerClass>::GetItem(int) const
template SwizzlePointerClass VectorClass<SwizzlePointerClass>::GetItem(int) const;

// gamemd 0x6CF8F0 VectorClass<SwizzlePointerClass>::VectorClass(int, SwizzlePointerClass *)
template<>
VectorClass<SwizzlePointerClass>::VectorClass(int capacity, SwizzlePointerClass * items)
	: Items(nullptr)
	, Capacity(capacity)
	, IsInitialized(true)
	, IsAllocated(false)
{
	if (capacity == 0) {
		return;
	}
	SwizzlePointerClass * block = items;
	if (block == nullptr) {
		// operator new(capacity * 8), 0x7C8E17; a negative capacity asks
		// for more than can be had (null).
		block = capacity > 0 ? static_cast<SwizzlePointerClass *>(::operator new(static_cast<std::size_t>(capacity) * sizeof(SwizzlePointerClass), std::nothrow)) : nullptr;
		IsAllocated = true;
	}
	if (block != nullptr) {
		for (int i = 0; i < capacity; ++i) {
			block[i].ID = 0;        // +0x00
			block[i].Pointer = nullptr; // +0x04
		}
	}
	Items = block;
}
