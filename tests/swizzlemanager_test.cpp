// VERIFIES 0x6CF180 (SwizzleManagerClass::SwizzleManagerClass)
// VERIFIES 0x6CF430 (QueryInterface)
// VERIFIES 0x6CF4B0 (AddRef), VERIFIES 0x6CF4C0
// (Release), VERIFIES 0x6CF230 (Reset), VERIFIES 0x6CF240 (Swizzle),
// VERIFIES 0x6CF490 (Fetch_Swizzle_ID), VERIFIES 0x6CF2C0 (Here_I_Am),
// VERIFIES 0x6CF4D0 (Save_Interface), VERIFIES 0x6CF4E0 (Load_Interface),
// VERIFIES 0x6CF410 (Get_Save_Size) and VERIFIES 0x6CF350 (ResolvePointers).
// Expected values worked out by hand from the pseudocode.
#include "runtime/fixes.h"
#include "swizzle/swizzlemanagerclass.h"

#include <cstdio>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

} // namespace

int main()
{
	SwizzleManagerClass manager;
	Check("constructor: empty, increment 1000", manager.Swizzles_Old.Count == 0 && manager.Swizzles_New.Count == 0
		&& manager.Swizzles_Old.CapacityIncrement == 1000 && manager.Swizzles_New.CapacityIncrement == 1000);

	int objectA = 1;
	int objectB = 2;
	void * pointerA = reinterpret_cast<void *>(0x1000);
	void * pointerB = reinterpret_cast<void *>(0x2000);
	void * pointerB2 = reinterpret_cast<void *>(0x2000);
	void * orphan = reinterpret_cast<void *>(0x3000);
	void * none = nullptr;
	Check("null pointer: E_POINTER", manager.Swizzle(nullptr) == SwizzleManagerClass::E_POINTER_);
	Check("null saved value: nothing", manager.Swizzle(&none) == SwizzleManagerClass::S_OK_ && manager.Swizzles_Old.Count == 0);
	Check("Swizzle records and clears", manager.Swizzle(&pointerB) == SwizzleManagerClass::S_OK_ && pointerB == nullptr
		&& manager.Swizzles_Old.Count == 1 && manager.Swizzles_Old.Items[0].ID == 0x2000
		&& manager.Swizzles_Old.Items[0].Pointer == &pointerB);
	manager.Swizzle(&pointerA);
	// An id no object announces: the executable faults on it (a divide by
	// zero, past the announced list); only the FIX SwizzleUnannounced build
	// asks for one.
	bool const withOrphan = Fixes::Enabled;
	if (withOrphan) {
		manager.Swizzle(&orphan);
	}
	manager.Swizzle(&pointerB2);
	Check("the requests", manager.Swizzles_Old.Count == (withOrphan ? 4 : 3));
	Check("Here_I_Am records", manager.Here_I_Am(0x2000, &objectB) == SwizzleManagerClass::S_OK_
		&& manager.Here_I_Am(0x1000, &objectA) == SwizzleManagerClass::S_OK_ && manager.Swizzles_New.Count == 2);
	Check("Reset", manager.Reset() == SwizzleManagerClass::S_OK_);
	Check("pointers resolved", pointerA == &objectA && pointerB == &objectB && pointerB2 == &objectB);
	if (withOrphan) {
		Check("an unannounced id stays null (FIX SwizzleUnannounced)", orphan == nullptr);
	}
	Check("both lists emptied", manager.Swizzles_Old.Count == 0 && manager.Swizzles_New.Count == 0);
	// Nothing to do when no request was made, even with announcements.
	manager.Here_I_Am(0x1000, &objectA);
	manager.Reset();
	Check("no requests: announcements kept", manager.Swizzles_New.Count == 1);
	manager.Swizzles_New.Clear();

	long id = 0;
	Check("Fetch_Swizzle_ID", manager.Fetch_Swizzle_ID(&objectA, &id) == SwizzleManagerClass::S_OK_
		&& id == static_cast<long>(reinterpret_cast<std::uintptr_t>(&objectA)));
	Check("Fetch_Swizzle_ID of null", manager.Fetch_Swizzle_ID(nullptr, &id) == SwizzleManagerClass::E_POINTER_
		&& manager.Fetch_Swizzle_ID(&objectA, nullptr) == SwizzleManagerClass::E_POINTER_);

	void * result = nullptr;
	Check("QueryInterface IUnknown", manager.QueryInterface(SwizzleManagerClass::IID_IUnknown, &result) == SwizzleManagerClass::S_OK_
		&& result == &manager);
	result = nullptr;
	Check("QueryInterface ISwizzle", manager.QueryInterface(SwizzleManagerClass::IID_ISwizzle, &result) == SwizzleManagerClass::S_OK_
		&& result == &manager);
	unsigned char other[16] = {1};
	Check("QueryInterface other", manager.QueryInterface(other, &result) == SwizzleManagerClass::E_NOINTERFACE_);
	Check("QueryInterface null", manager.QueryInterface(other, nullptr) == SwizzleManagerClass::E_POINTER_);
	Check("AddRef/Release", manager.AddRef() == 1 && manager.Release() == 1);
	Check("not implemented", manager.Save_Interface(nullptr, nullptr) == SwizzleManagerClass::E_NOTIMPL_
		&& manager.Load_Interface(nullptr, nullptr, nullptr) == SwizzleManagerClass::E_NOTIMPL_);
	int size = 0;
	Check("Get_Save_Size", manager.Get_Save_Size(&size) == SwizzleManagerClass::S_OK_ && size == 4
		&& manager.Get_Save_Size(nullptr) == SwizzleManagerClass::E_POINTER_);

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
