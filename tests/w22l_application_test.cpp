// The game's automation object and its class factory (wave 22b, lower
// range): ApplicationClass's eleven slots and its static initializer,
// TiberianSunClassFactory's five and its static initializer. Expected
// values by hand from the disassembly (the GUIDs read from 0x7E36C0,
// 0x7EA6E8, 0x7F7C90 and 0x7F7CA0).
// VERIFIES 0x429200
// VERIFIES 0x429360
// VERIFIES 0x4293E0
// VERIFIES 0x4293F0
// VERIFIES 0x429420
// VERIFIES 0x429450
// VERIFIES 0x4294A0
// VERIFIES 0x4294B0
// VERIFIES 0x429500
// VERIFIES 0x429550
// VERIFIES 0x429400
// VERIFIES 0x429480
// VERIFIES 0x4E7CE0
// VERIFIES 0x429210
// VERIFIES 0x4E8240
// VERIFIES 0x4E8250
// VERIFIES 0x429270
// VERIFIES 0x4E8260
#include "game/applicationclass.h"
#include "game/globals.h"
#include "game/tiberiansunclassfactory.h"
#include "locomotion/locomotionclass.h"
#include "map/gamemapface.h"
#include "platform/com.h"
#include "runtime/systemtimer.h"
#include "scenario/scenarioclass.h"
#include "swizzle/swizzlemanagerclass.h"

#include <cstdio>
#include <cstring>
#include <string>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

long const E_POINTER_ = static_cast<long>(0x80004003u);
long const E_NOINTERFACE_ = static_cast<long>(0x80004002u);

ClassID const IID_Other{0x12345678u, 1, 2, {3, 4, 5, 6, 7, 8, 9, 10}};

bool Text(WideChar const * text, char const * expected)
{
	if (text == nullptr) {
		return false;
	}
	std::size_t i = 0;
	for (; expected[i] != '\0'; ++i) {
		if (text[i] != static_cast<WideChar>(expected[i])) {
			return false;
		}
	}
	return text[i] == 0 && Platform_SysStringLen(text) == i;
}

void TestApplication()
{
	ApplicationClass & application = Game::Application;
	void * out = &out;
	Check("query: no out", application.QueryInterface(ApplicationClass::IID_IApplication, nullptr) == E_POINTER_);
	Check("query: IApplication", application.QueryInterface(ApplicationClass::IID_IApplication, &out) == 0
		&& out == &application);
	out = nullptr;
	Check("query: IUnknown", application.QueryInterface(LocomotionClass::IID_IUnknown, &out) == 0 && out == &application);
	out = nullptr;
	Check("query: IGameMap is the map's face", application.QueryInterface(ApplicationClass::IID_IGameMap, &out) == 0
		&& out == &GameMapFace::Instance);
	out = nullptr;
	Check("face: IGameMap is itself", GameMapFace::Instance.QueryInterface(ApplicationClass::IID_IGameMap, &out) == 0
		&& out == &GameMapFace::Instance);
	out = nullptr;
	Check("face: IUnknown is itself", GameMapFace::Instance.QueryInterface(LocomotionClass::IID_IUnknown, &out) == 0
		&& out == &GameMapFace::Instance);
	out = &out;
	Check("face: another id, out kept", GameMapFace::Instance.QueryInterface(IID_Other, &out) == E_NOINTERFACE_
		&& out == &out);
	Check("face: no out", GameMapFace::Instance.QueryInterface(IID_Other, nullptr) == E_POINTER_);
	Check("face: counts always 1", GameMapFace::Instance.AddRef() == 1 && GameMapFace::Instance.Release() == 1);
	out = &out;
	Check("query: another id, out kept", application.QueryInterface(IID_Other, &out) == E_NOINTERFACE_ && out == &out);
	Check("counts: always 1", application.AddRef() == 1 && application.Release() == 1);

	WideChar * name = nullptr;
	Check("name: no out", application.Get_Name(nullptr) == E_POINTER_);
	Check("name: Tiberian Sun", application.Get_Name(&name) == 0 && Text(name, "Tiberian Sun"));
	Platform_SysFreeString(name);
	Check("short name: no out", application.Get_Short_Name(nullptr) == E_POINTER_);
	Check("short name: Sun", application.Get_Short_Name(&name) == 0 && Text(name, "Sun"));
	Platform_SysFreeString(name);
	Check("slot 5: 0", application.Unknown_5() == 0);

	ScenarioClass scenario;
	ScenarioClass * const saved = ScenarioClass::Instance;
	ScenarioClass::Instance = &scenario;
	std::strcpy(scenario.FileName, "W22LMAP.MAP");
	Check("scenario name: no out", application.Get_Scenario_Name(nullptr) == E_POINTER_);
	Check("scenario name: widened", application.Get_Scenario_Name(&name) == 0 && Text(name, "W22LMAP.MAP"));
	Platform_SysFreeString(name);
	std::memset(scenario.FileName, 'x', 40);
	scenario.FileName[40] = '\0';
	Check("scenario name: 32 units of a longer one", application.Get_Scenario_Name(&name) == 0
		&& Text(name, "xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx"));
	Platform_SysFreeString(name);

	int time = 0;
	scenario.ElapsedTimer.StartTime = -1;
	scenario.ElapsedTimer.TimeLeft = 1234;
	Check("elapsed: no out", application.Get_Elapsed_Time(nullptr) == E_POINTER_);
	Check("elapsed: stopped, the ticks gathered", application.Get_Elapsed_Time(&time) == 0 && time == 1234);
	scenario.ElapsedTimer.StartTime = static_cast<int>(SystemTimer::GetTime()) - 10;
	scenario.ElapsedTimer.TimeLeft = 5;
	Check("elapsed: running, plus the time since the start", application.Get_Elapsed_Time(&time) == 0 && time >= 15
		&& time < 15 + 100);
	ScenarioClass::Instance = saved;

	out = nullptr;
	Check("swizzle manager", application.Get_Swizzle_Manager(&out) == 0 && out == &SwizzleManagerClass::Instance);
	// The swizzle manager answers an int HRESULT; compared as 32 bits.
	Check("swizzle manager: no out", static_cast<int>(application.Get_Swizzle_Manager(nullptr))
		== static_cast<int>(0x80004003u));
	out = nullptr;
	Check("slot 9: itself", application.Get_Application(&out) == 0 && out == &application);
	out = nullptr;
	Check("slot 10: itself", application.Get_Parent(&out) == 0 && out == &application);
	Check("slot 10: no out", application.Get_Parent(nullptr) == E_POINTER_);
}

void TestFactory()
{
	TiberianSunClassFactory & factory = TiberianSunClassFactory::Instance;
	void * out = nullptr;
	Check("factory query: no out", factory.QueryInterface(LocomotionClass::IID_IUnknown, nullptr) == E_POINTER_);
	Check("factory query: IClassFactory", factory.QueryInterface(TiberianSunClassFactory::IID_IClassFactory, &out) == 0
		&& out == &factory);
	out = nullptr;
	Check("factory query: IUnknown", factory.QueryInterface(LocomotionClass::IID_IUnknown, &out) == 0 && out == &factory);
	out = &out;
	Check("factory query: another id", factory.QueryInterface(ApplicationClass::IID_IApplication, &out) == E_NOINTERFACE_
		&& out == &out);
	Check("factory counts: always 1", factory.AddRef() == 1 && factory.Release() == 1);
	Check("factory lock: 0", factory.LockServer(1) == 0 && factory.LockServer(0) == 0);

	Check("create: no out", factory.CreateInstance(nullptr, LocomotionClass::IID_IUnknown, nullptr)
		== static_cast<long>(0x80070057u));
	out = &out;
	int outer = 0;
	Check("create: aggregation refused, out cleared", factory.CreateInstance(&outer, LocomotionClass::IID_IUnknown, &out)
		== static_cast<long>(0x80040110u) && out == nullptr);
	Check("create: the application", factory.CreateInstance(nullptr, ApplicationClass::IID_IApplication, &out) == 0
		&& out == &Game::Application);
	out = nullptr;
	Check("create: IUnknown is the application", factory.CreateInstance(nullptr, LocomotionClass::IID_IUnknown, &out) == 0
		&& out == &Game::Application);
	out = nullptr;
	Check("create: the map's face", factory.CreateInstance(nullptr, ApplicationClass::IID_IGameMap, &out) == 0
		&& out == &GameMapFace::Instance);
	out = &out;
	Check("create: another id, out cleared", factory.CreateInstance(nullptr, IID_Other, &out) == E_NOINTERFACE_
		&& out == nullptr);
}

} // namespace

int main()
{
	TestApplication();
	TestFactory();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
