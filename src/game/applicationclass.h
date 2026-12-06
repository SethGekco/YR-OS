#pragma once

// The game's automation object (RTTI ApplicationClass, vtable 0x7E36D4, 11
// slots; YRpp does not declare it): an IApplication
// ({96F02EC3-6FE8-11D1-B6FD-00A024DDAFD1}, read at 0x7E36C0) with the game's
// name, the scenario's file name, the time played and the swizzle manager.
// Every slot is a COM method (`this` on the stack in the executable); the
// one object is Application (0x89A29C, game/globals.h). The slots after
// Release are named by behavior.

#include "core/basicstructures.h"
#include "platform/systemcall.h"

class ApplicationClass
{
public:
	// The vtable only (the static initializer 0x429200 stores it).
	ApplicationClass() = default;

	// Slot 0: 0x80004003 (E_POINTER) without `out`. For IApplication or
	// IUnknown `*out` is this object, with one more reference (slot 1);
	// for IGameMap (0x7EA6E8) it is the map object (MouseClass::Instance,
	// 0x87F7E8) with none; 0 (S_OK) either way. Any other id answers
	// 0x80004002 (E_NOINTERFACE) and leaves `*out` alone.
	virtual long OPENYR_SYSTEM_CALL QueryInterface(ClassID const & interfaceId, void ** out);
	// Slots 1 and 2: the object is never counted or freed; both answer 1.
	virtual unsigned long OPENYR_SYSTEM_CALL AddRef();
	virtual unsigned long OPENYR_SYSTEM_CALL Release();
	// Slot 3 (?): a new BSTR "Tiberian Sun" in `*out`; E_POINTER without
	// `out`.
	virtual long OPENYR_SYSTEM_CALL Get_Name(WideChar ** out);
	// Slot 4 (?): a new BSTR "Sun" in `*out`; E_POINTER without `out`.
	virtual long OPENYR_SYSTEM_CALL Get_Short_Name(WideChar ** out);
	// Slot 5 (?): 0, nothing else.
	virtual long OPENYR_SYSTEM_CALL Unknown_5();
	// Slot 6 (?): the scenario's FileName (ScenarioClass::Instance,
	// +0x125C) widened into at most 32 units (MultiByteToWideChar, the
	// terminator included) and a new BSTR of that in `*out`; E_POINTER
	// without `out`. A name that does not fit leaves the original's
	// buffer unterminated (SysAllocString reads on past it); here the BSTR
	// holds the 32 units written.
	virtual long OPENYR_SYSTEM_CALL Get_Scenario_Name(WideChar ** out);
	// Slot 7 (?): the scenario's ElapsedTimer (+0x614) as time played in
	// `*out`: its TimeLeft plus, while it runs (StartTime not -1), the
	// system time since StartTime; E_POINTER without `out`.
	virtual long OPENYR_SYSTEM_CALL Get_Elapsed_Time(int * out);
	// Slot 8 (?): SwizzleManagerClass::Instance's QueryInterface for
	// ISwizzle into `out`, its answer.
	virtual long OPENYR_SYSTEM_CALL Get_Swizzle_Manager(void ** out);
	// Slots 9 and 10 (?): this object's own QueryInterface (slot 0) for
	// IApplication into `out`, its answer.
	virtual long OPENYR_SYSTEM_CALL Get_Application(void ** out);
	virtual long OPENYR_SYSTEM_CALL Get_Parent(void ** out);

	// IApplication, {96F02EC3-6FE8-11D1-B6FD-00A024DDAFD1} (0x7E36C0).
	static constexpr ClassID IID_IApplication{0x96F02EC3u, 0x6FE8, 0x11D1,
		{0xB6, 0xFD, 0x00, 0xA0, 0x24, 0xDD, 0xAF, 0xD1}};
	// IGameMap, {96F02EC7-6FE8-11D1-B6FD-00A024DDAFD1} (0x7EA6E8).
	static constexpr ClassID IID_IGameMap{0x96F02EC7u, 0x6FE8, 0x11D1,
		{0xB6, 0xFD, 0x00, 0xA0, 0x24, 0xDD, 0xAF, 0xD1}};
};
