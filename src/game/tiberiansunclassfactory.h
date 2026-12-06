#pragma once

// The class object of the game's automation classes (RTTI
// TiberianSunClassFactory, vtable 0x7EA564, 5 slots): an IClassFactory that
// hands out the one Application object or the map object rather than new
// ones. The one factory is TiberianSunClassFactory::Instance (0xA8E8C8).

#include "core/basicstructures.h"
#include "platform/systemcall.h"

class TiberianSunClassFactory
{
public:
	// The vtable only (the static initializer 0x4E7CE0 stores it).
	TiberianSunClassFactory() = default;

	// Slot 0: 0x80004003 (E_POINTER) without `out`; for IClassFactory
	// (0x7F7CA0) or IUnknown `*out` is this object with one more reference
	// (slot 1) and 0; any other id 0x80004002 (E_NOINTERFACE), `*out` left
	// alone.
	virtual long OPENYR_SYSTEM_CALL QueryInterface(ClassID const & interfaceId, void ** out);
	// Slots 1 and 2: never counted or freed; both answer 1.
	virtual unsigned long OPENYR_SYSTEM_CALL AddRef();
	virtual unsigned long OPENYR_SYSTEM_CALL Release();
	// Slot 3: 0x80070057 (E_INVALIDARG) without `out`; `*out` cleared; an
	// outer object answers 0x80040110 (CLASS_E_NOAGGREGATION). For
	// IApplication or IUnknown, Application's QueryInterface (slot 0)
	// answers; for IGameMap, the map object's (MouseClass::Instance); any
	// other id 0x80004002 (E_NOINTERFACE). Quirk not kept: on a failure of
	// either QueryInterface the original frees the static object
	// (operator delete on 0x89A29C or 0x87F7E8); neither fails for the ids
	// that reach it.
	virtual long OPENYR_SYSTEM_CALL CreateInstance(void * outer, ClassID const & interfaceId, void ** out);
	// Slot 4: 0, nothing else.
	virtual long OPENYR_SYSTEM_CALL LockServer(int lock);

	// IClassFactory, {00000001-0000-0000-C000-000000000046} (0x7F7CA0).
	static constexpr ClassID IID_IClassFactory{0x00000001u, 0x0000, 0x0000,
		{0xC0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x46}};

	static TiberianSunClassFactory Instance; // 0xA8E8C8
};
