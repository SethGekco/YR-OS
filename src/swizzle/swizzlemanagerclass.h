#pragma once

#include "platform/systemcall.h"
#include "runtime/vectorclass.h"

#include <cstdint>

// One pointer the save-game loader has to fix up (YRpp SwizzlePointerClass):
// the value the pointer had when the game was saved, and either where the
// new value must be stored (Swizzles_Old) or the object that now has that
// identity (Swizzles_New). YRpp names the fields unknown_0 and pAnything;
// the names here say what each list keeps (?).
struct SwizzlePointerClass
{
	std::uintptr_t ID;  // +0x00  the saved pointer value
	void * Pointer;     // +0x04  Swizzles_Old: a void ** to patch; Swizzles_New: the object
};

// Equality for the vector members (YRpp defines it as a member): the
// saved id alone, as the executable's instantiations compare it
// (operator== 0x6CF560, FindItemIndex 0x6CF6C0 and 0x6CF820 test the
// first dword of each element only).
inline bool operator==(SwizzlePointerClass const & left, SwizzlePointerClass const & right)
{
	return left.ID == right.ID;
}

inline bool operator!=(SwizzlePointerClass const & left, SwizzlePointerClass const & right)
{
	return !(left == right);
}

// The vector constructor for these pointers (0x6CF8F0; wave 22u): the
// template's (int, T *) one, with each element of the block it takes (the
// caller's, or a new one that counts as the vector's own even when it
// could not be had) made zero, both words. Declared before any use.
template<>
VectorClass<SwizzlePointerClass>::VectorClass(int capacity, SwizzlePointerClass * items);

// The pointer-remapping registry of the save-game loader (YRpp
// SwizzleManagerClass; the COM ISwizzle interface at 0xB0C110). While a game
// is loaded every object reads its old pointers and hands them to Swizzle,
// and announces its own old address through Here_I_Am; Reset then matches
// the two sorted lists and writes the new addresses. The COM calling
// convention (the interface pointer as first argument) is not reproduced;
// the HRESULT values are kept. Vtable 0x7F4108, 10 slots, all converted
// (0x6CF430 / 0x6CF4B0 / 0x6CF4C0 / 0x6CF230 / 0x6CF240 / 0x6CF490 /
// 0x6CF2C0 / 0x6CF4D0 / 0x6CF4E0 / 0x6CF410); the constructor is 0x6CF180.
class SwizzleManagerClass
{
public:
	enum : int
	{
		S_OK_ = 0,
		E_NOTIMPL_ = static_cast<int>(0x80004001u),
		E_NOINTERFACE_ = static_cast<int>(0x80004002u),
		E_POINTER_ = static_cast<int>(0x80004003u),
	};

	SwizzleManagerClass();
	// Every registered pointer resolved and both lists emptied
	// (ResolvePointers), then the lists' own destructors. Not a slot in the
	// executable (the COM vtable has none); Instance's atexit destructor
	// (0x6CF0F0, outside the ledger) has the same body in line.
	virtual ~SwizzleManagerClass();

	// Slot 0: answers this object for IID_IUnknown and the game's own
	// ISwizzle id (the GUIDs at 0x7F7C90 and 0x7E9B20), after an AddRef;
	// E_NOINTERFACE otherwise, E_POINTER for a null result pointer.
	virtual int OPENYR_SYSTEM_CALL QueryInterface(unsigned char const iid[16], void ** result);
	// Slots 1 and 2: the reference count is not kept; both answer 1.
	virtual unsigned long OPENYR_SYSTEM_CALL AddRef();
	virtual unsigned long OPENYR_SYSTEM_CALL Release();
	// Slot 3: resolves every registered pointer (see ResolvePointers) and
	// empties both lists.
	virtual int OPENYR_SYSTEM_CALL Reset();
	// Slot 4: records `*pointer` (the saved value) and where to write the
	// new one, then clears it; a null saved value is nothing to do.
	// E_POINTER for a null `pointer`.
	virtual int OPENYR_SYSTEM_CALL Swizzle(void ** pointer);
	// Slot 5: the id of an object is its address.
	virtual int OPENYR_SYSTEM_CALL Fetch_Swizzle_ID(void * pointer, long * id) const;
	// Slot 6: records that `pointer` is the object that was at `id`.
	virtual int OPENYR_SYSTEM_CALL Here_I_Am(long id, void * pointer);
	// Slots 7 and 8: not implemented in the executable either.
	virtual int OPENYR_SYSTEM_CALL Save_Interface(void * stream, void * pointer);
	virtual int OPENYR_SYSTEM_CALL Load_Interface(void * stream, void * riid, void ** pointer);
	// Slot 9: the saved size of a pointer is 4 bytes.
	virtual int OPENYR_SYSTEM_CALL Get_Save_Size(int * size) const;

	// The merge behind Reset (Ghidra's FUN_006CF350, named by behavior (?)):
	// both lists sorted by id with the C runtime's qsort, then each old
	// pointer is written the object announced under its id. An old id no
	// object announced faults in the executable (see FIX SwizzleUnannounced
	// in swizzlemanagerclass.cpp, which skips it).
	void ResolvePointers();

	// The GUIDs the executable compares against (IID_IUnknown and the
	// ISwizzle id).
	static unsigned char const IID_IUnknown[16];  // 0x7F7C90
	static unsigned char const IID_ISwizzle[16];  // 0x7E9B20

	// The one instance, at 0xB0C110 in the executable.
	static SwizzleManagerClass Instance;

	DynamicVectorClass<SwizzlePointerClass> Swizzles_Old;  // +0x04  pointers to fix
	DynamicVectorClass<SwizzlePointerClass> Swizzles_New;  // +0x1C  objects announced
};
