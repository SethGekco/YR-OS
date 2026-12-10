#include "game/tiberiansunclassfactory.h"

#include "game/applicationclass.h"
#include "game/globals.h"
#include "locomotion/locomotionclass.h"
#include "map/gamemapface.h"
#include "platform/com.h"

// gamemd 0x4E7CE0 TiberianSunClassFactory::Instance initializer (?)
TiberianSunClassFactory TiberianSunClassFactory::Instance; // 0xA8E8C8

// gamemd 0x429210 TiberianSunClassFactory::QueryInterface(ClassID const &, void **)
long OPENYR_SYSTEM_CALL TiberianSunClassFactory::QueryInterface(ClassID const & interfaceId, void ** out)
{
	if (out == nullptr) {
		return static_cast<long>(0x80004003u); // E_POINTER
	}
	if (!Platform_SameId(interfaceId, IID_IClassFactory) && !Platform_SameId(interfaceId, LocomotionClass::IID_IUnknown)) {
		return static_cast<long>(0x80004002u); // E_NOINTERFACE
	}
	*out = this;
	AddRef(); // slot 1
	return 0;
}

// gamemd 0x4E8240 TiberianSunClassFactory::AddRef()
unsigned long OPENYR_SYSTEM_CALL TiberianSunClassFactory::AddRef()
{
	return 1;
}

// gamemd 0x4E8250 TiberianSunClassFactory::Release()
unsigned long OPENYR_SYSTEM_CALL TiberianSunClassFactory::Release()
{
	return 1;
}

// gamemd 0x429270 TiberianSunClassFactory::CreateInstance(void *, ClassID const &, void **)
long TiberianSunClassFactory::CreateInstance(void * outer, ClassID const & interfaceId, void ** out)
{
	if (out == nullptr) {
		return static_cast<long>(0x80070057u); // E_INVALIDARG
	}
	*out = nullptr;
	if (outer != nullptr) {
		return static_cast<long>(0x80040110u); // CLASS_E_NOAGGREGATION
	}
	long result = static_cast<long>(0x80004002u); // E_NOINTERFACE
	if (Platform_SameId(interfaceId, ApplicationClass::IID_IApplication)
		|| Platform_SameId(interfaceId, LocomotionClass::IID_IUnknown)) {
		result = Game::Application.QueryInterface(interfaceId, out); // 0x89A29C, slot 0
		// (On a failure the original frees 0x89A29C: not done.)
	}
	if (Platform_SameId(interfaceId, ApplicationClass::IID_IGameMap)) {
		// 0x87F7E8, slot 0. Modelling: through the map object's binary face
		// (map/gamemapface.h), whose QueryInterface is the map's.
		result = GameMapFace::Instance.QueryInterface(interfaceId, out);
		// (On a failure the original frees 0x87F7E8: not done.)
	}
	return result;
}

// gamemd 0x4E8260 TiberianSunClassFactory::LockServer(int)
long TiberianSunClassFactory::LockServer(int lock)
{
	(void)lock;
	return 0;
}
