#include "game/applicationclass.h"

#include "locomotion/locomotionclass.h"
#include "map/gamemapface.h"
#include "platform/com.h"
#include "platform/ime.h"
#include "runtime/systemtimer.h"
#include "scenario/scenarioclass.h"
#include "swizzle/swizzlemanagerclass.h"

// gamemd 0x429360 ApplicationClass::QueryInterface(ClassID const &, void **)
long OPENYR_SYSTEM_CALL ApplicationClass::QueryInterface(ClassID const & interfaceId, void ** out)
{
	if (out == nullptr) {
		return static_cast<long>(0x80004003u); // E_POINTER
	}
	if (Platform_SameId(interfaceId, IID_IApplication) || Platform_SameId(interfaceId, LocomotionClass::IID_IUnknown)) {
		*out = this;
		AddRef(); // slot 1
		return 0;
	}
	if (Platform_SameId(interfaceId, IID_IGameMap)) {
		// 0x87F7E8, no reference added. Modelling: the map object's binary
		// face stands in for it (map/gamemapface.h).
		*out = &GameMapFace::Instance;
		return 0;
	}
	return static_cast<long>(0x80004002u); // E_NOINTERFACE
}

// gamemd 0x4293E0 ApplicationClass::AddRef()
unsigned long OPENYR_SYSTEM_CALL ApplicationClass::AddRef()
{
	return 1;
}

// gamemd 0x4293F0 ApplicationClass::Release()
unsigned long OPENYR_SYSTEM_CALL ApplicationClass::Release()
{
	return 1;
}

// gamemd 0x429420 ApplicationClass::Get_Name(WideChar **) (?)
long ApplicationClass::Get_Name(WideChar ** out)
{
	if (out == nullptr) {
		return static_cast<long>(0x80004003u);
	}
	*out = Platform_SysAllocString(u"Tiberian Sun"); // 0x8186E8
	return 0;
}

// gamemd 0x429450 ApplicationClass::Get_Short_Name(WideChar **) (?)
long ApplicationClass::Get_Short_Name(WideChar ** out)
{
	if (out == nullptr) {
		return static_cast<long>(0x80004003u);
	}
	*out = Platform_SysAllocString(u"Sun"); // 0x818704
	return 0;
}

// gamemd 0x4294A0 ApplicationClass::Unknown_5() (?)
long ApplicationClass::Unknown_5()
{
	return 0;
}

// gamemd 0x4294B0 ApplicationClass::Get_Scenario_Name(WideChar **) (?)
long ApplicationClass::Get_Scenario_Name(WideChar ** out)
{
	if (out == nullptr) {
		return static_cast<long>(0x80004003u);
	}
	// 32 units on the original's stack, not cleared; one more here that
	// stays 0 so a name that fills them ends there.
	WideChar name[33] = {};
	// MultiByteToWideChar(CP_ACP, MB_PRECOMPOSED, ..., -1, name, 32).
	Platform::Multi_Byte_To_Wide(ScenarioClass::Instance->FileName, -1, name, 32); // +0x125C
	*out = Platform_SysAllocString(name);
	return 0;
}

// gamemd 0x429500 ApplicationClass::Get_Elapsed_Time(int *) (?)
long ApplicationClass::Get_Elapsed_Time(int * out)
{
	if (out == nullptr) {
		return static_cast<long>(0x80004003u);
	}
	CDTimerClass const & timer = ScenarioClass::Instance->ElapsedTimer; // +0x614
	int time = timer.TimeLeft; // +0x61C
	if (timer.StartTime != -1) {
		time += static_cast<int>(SystemTimer::GetTime()) - timer.StartTime;
	}
	*out = time;
	return 0;
}

// gamemd 0x429550 ApplicationClass::Get_Swizzle_Manager(void **) (?)
long ApplicationClass::Get_Swizzle_Manager(void ** out)
{
	// 0x6CF430 called directly on 0xB0C110 with ISwizzle (0x7E9B20).
	return SwizzleManagerClass::Instance.SwizzleManagerClass::QueryInterface(SwizzleManagerClass::IID_ISwizzle, out);
}

// gamemd 0x429400 ApplicationClass::Get_Application(void **) (?)
long ApplicationClass::Get_Application(void ** out)
{
	return QueryInterface(IID_IApplication, out); // slot 0
}

// gamemd 0x429480 ApplicationClass::Get_Parent(void **) (?)
long ApplicationClass::Get_Parent(void ** out)
{
	return QueryInterface(IID_IApplication, out); // slot 0
}
