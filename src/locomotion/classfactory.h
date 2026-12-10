#pragma once

#include "core/basicstructures.h"
#include "locomotion/locomotionclass.h"
#include "platform/com.h"
#include "platform/interlocked.h"
#include "platform/systemcall.h"
#include "runtime/gamenew.h"

// The COM class object of a class the game makes by class id (its RTTI
// name TClassFactory<T>; 8 bytes: the vtable and a count), an
// IClassFactory. The executable has one instantiation per class; the
// eleven locomotors' lie at 0x6C3F40-0x6C4F90, 0x180 bytes apart, each
// constructor just before its QueryInterface, their vtables 0x7F3C78-
// 0x7F3D68, 0x18 apart:
//
//   Drive    0x7F3C78  ctor 0x6C3F40  QI 0x6C3F50  size 0x70
//   Jumpjet  0x7F3C90  ctor 0x6C40C0  QI 0x6C40D0  size 0x98
//   Hover    0x7F3CA8  ctor 0x6C4240  QI 0x6C4250  size 0x78
//   Rocket   0x7F3CC0  ctor 0x6C43C0  QI 0x6C43D0  size 0x60
//   Tunnel   0x7F3CD8  ctor 0x6C4540  QI 0x6C4550  size 0x3C
//   Walk     0x7F3CF0  ctor 0x6C46C0  QI 0x6C46D0  size 0x3C
//   DropPod  0x7F3D08  ctor 0x6C4840  QI 0x6C4850  size 0x30
//   Fly      0x7F3D20  ctor 0x6C49C0  QI 0x6C49D0  size 0x60
//   Teleport 0x7F3D38  ctor 0x6C4B40  QI 0x6C4B50  size 0x4C
//   Mech     0x7F3D50  ctor 0x6C4CC0  QI 0x6C4CD0  size 0x34
//   Ship     0x7F3D68  ctor 0x6C4E40  QI 0x6C4E50  size 0x70
//
// and three of the flight classes' (wave 13a), their members at the same
// distances from the constructor:
//
//   SpawnManager  0x7F3918  ctor 0x6C0940  QI 0x6C0950  size 0x74
//   AircraftType  0x7F3B28  ctor 0x6C2A40  QI 0x6C2A50  size 0xE10
//   Aircraft      0x7F3BE8  ctor 0x6C3640  QI 0x6C3650  size 0x6D8
//
// The bodies are the same instruction for instruction but for the size
// and the constructor CreateInstance calls with its arguments (the
// AircraftType constructor is given a null name, the Aircraft one a null
// type and owner; and the encoding of a size over 0x7F, which makes
// Jumpjet's CreateInstance three bytes longer), so they are this one
// template (the constructor through TClassFactory_Make); every
// instantiation's address is marked on its body. The other classes'
// factories are instantiated in runtime/classfactories.cpp.
//
// T's QueryInterface (slot 0 of the object's first vtable: IPersistStream
// for a locomotor, AbstractClass's for the others) and deleting
// destructor (slot 8 there) are the ones CreateInstance calls. While T
// is still abstract (pure slots, see runtime/gamenew.h) the allocation
// answers null, which CreateInstance reports as out of memory.
class AircraftClass;
class AircraftTypeClass;
class SpawnManagerClass;

// Not a game function: the operator new and constructor CreateInstance
// calls for T, through GameNew. The locomotors' constructors take
// nothing; the three flight classes' are below (defined in
// classfactory.cpp).
template<class T>
struct TClassFactory_Make
{
	static T * Make() { return GameNew<T>(); }
};

// SpawnManagerClass::SpawnManagerClass() 0x6B6EA0 (the Registered one
// here).
template<>
struct TClassFactory_Make<SpawnManagerClass>
{
	static SpawnManagerClass * Make();
};

// AircraftTypeClass::AircraftTypeClass(char const *) 0x41C8B0 with null.
template<>
struct TClassFactory_Make<AircraftTypeClass>
{
	static AircraftTypeClass * Make();
};

// AircraftClass::AircraftClass(AircraftTypeClass *, HouseClass *) 0x413D20
// with two nulls.
template<>
struct TClassFactory_Make<AircraftClass>
{
	static AircraftClass * Make();
};

template<class T>
class TClassFactory final
{
public:
	// The count starts at 0 (and the vtable is set).
	TClassFactory();

	// Slot 0: 0x80004003 (E_POINTER) without `out`; `*out` is cleared,
	// then set to this object for IUnknown (0x7F7C90) or IClassFactory
	// (0x7F7CA0), with one more reference through the AddRef slot,
	// answering 0; any other id answers 0x80004002 (E_NOINTERFACE).
	virtual long OPENYR_SYSTEM_CALL QueryInterface(ClassID const & interfaceId, void ** out);
	// Slot 1: one more reference (InterlockedIncrement), the new count.
	virtual unsigned long OPENYR_SYSTEM_CALL AddRef();
	// Slot 2: one reference less (InterlockedDecrement); at none the
	// memory is freed (operator delete, no destructor). The new count.
	virtual unsigned long OPENYR_SYSTEM_CALL Release();
	// Slot 3: 0x80070057 (E_INVALIDARG) without `out`; `*out` is cleared;
	// an outer object answers 0x80040110 (CLASS_E_NOAGGREGATION). A new T
	// (operator new and its constructor) is asked for `interfaceId`; no
	// memory answers 0x8007000E (E_OUTOFMEMORY). An object that does not
	// have the interface is deleted (its slot 8 with 1) and the failure
	// answered; otherwise its answer.
	virtual long OPENYR_SYSTEM_CALL CreateInstance(void * outer, ClassID const & interfaceId, void ** out);
	// Slot 4: the count goes up for a lock, down otherwise (not
	// interlocked); 0.
	virtual long OPENYR_SYSTEM_CALL LockServer(int lock);

	// IID_IClassFactory (0x7F7CA0, one constant for every instantiation),
	// under the factory's name as well.
	static constexpr ClassID const & IID_IClassFactory = LocomotionClass::IID_IClassFactory;

	// Not a game function: what the platform's class registry runs for T
	// (a Platform_ComCreator): CoCreateInstance asks the class object of a
	// registered class for a new instance, so this makes a factory, has it
	// make the object (CreateInstance with no outer object) and drops the
	// factory.
	static long Create_Instance(ClassID const & interfaceId, void ** out)
	{
		TClassFactory factory;
		return factory.CreateInstance(nullptr, interfaceId, out);
	}

	long RefCount; // +0x04
};

// gamemd 0x6C3F50 TClassFactory<DriveLocomotionClass>::QueryInterface(REFIID, void **)
// gamemd 0x6C40D0 TClassFactory<JumpjetLocomotionClass>::QueryInterface(REFIID, void **)
// gamemd 0x6C4250 TClassFactory<HoverLocomotionClass>::QueryInterface(REFIID, void **)
// gamemd 0x6C43D0 TClassFactory<RocketLocomotionClass>::QueryInterface(REFIID, void **)
// gamemd 0x6C4550 TClassFactory<TunnelLocomotionClass>::QueryInterface(REFIID, void **)
// gamemd 0x6C46D0 TClassFactory<WalkLocomotionClass>::QueryInterface(REFIID, void **)
// gamemd 0x6C4850 TClassFactory<DropPodLocomotionClass>::QueryInterface(REFIID, void **)
// gamemd 0x6C49D0 TClassFactory<FlyLocomotionClass>::QueryInterface(REFIID, void **)
// gamemd 0x6C4B50 TClassFactory<TeleportLocomotionClass>::QueryInterface(REFIID, void **)
// gamemd 0x6C4CD0 TClassFactory<MechLocomotionClass>::QueryInterface(REFIID, void **)
// gamemd 0x6C4E50 TClassFactory<ShipLocomotionClass>::QueryInterface(REFIID, void **)
// gamemd 0x6C0950 TClassFactory<SpawnManagerClass>::QueryInterface(REFIID, void **)
// gamemd 0x6C2A50 TClassFactory<AircraftTypeClass>::QueryInterface(REFIID, void **)
// gamemd 0x6C3650 TClassFactory<AircraftClass>::QueryInterface(REFIID, void **)
template<class T>
long OPENYR_SYSTEM_CALL TClassFactory<T>::QueryInterface(ClassID const & interfaceId, void ** out)
{
	if (out == nullptr) {
		return static_cast<long>(0x80004003u); // E_POINTER
	}
	*out = nullptr;
	if (Platform_SameId(interfaceId, LocomotionClass::IID_IUnknown) // 0x7F7C90
		|| Platform_SameId(interfaceId, LocomotionClass::IID_IClassFactory)) { // 0x7F7CA0
		*out = this;
	}
	if (*out == nullptr) {
		return static_cast<long>(0x80004002u); // E_NOINTERFACE
	}
	AddRef(); // slot 1
	return 0;
}

// gamemd 0x6C3FC0 TClassFactory<DriveLocomotionClass>::AddRef()
// gamemd 0x6C4140 TClassFactory<JumpjetLocomotionClass>::AddRef()
// gamemd 0x6C42C0 TClassFactory<HoverLocomotionClass>::AddRef()
// gamemd 0x6C4440 TClassFactory<RocketLocomotionClass>::AddRef()
// gamemd 0x6C45C0 TClassFactory<TunnelLocomotionClass>::AddRef()
// gamemd 0x6C4740 TClassFactory<WalkLocomotionClass>::AddRef()
// gamemd 0x6C48C0 TClassFactory<DropPodLocomotionClass>::AddRef()
// gamemd 0x6C4A40 TClassFactory<FlyLocomotionClass>::AddRef()
// gamemd 0x6C4BC0 TClassFactory<TeleportLocomotionClass>::AddRef()
// gamemd 0x6C4D40 TClassFactory<MechLocomotionClass>::AddRef()
// gamemd 0x6C4EC0 TClassFactory<ShipLocomotionClass>::AddRef()
// gamemd 0x6C09C0 TClassFactory<SpawnManagerClass>::AddRef()
// gamemd 0x6C2AC0 TClassFactory<AircraftTypeClass>::AddRef()
// gamemd 0x6C36C0 TClassFactory<AircraftClass>::AddRef()
template<class T>
unsigned long OPENYR_SYSTEM_CALL TClassFactory<T>::AddRef()
{
	return static_cast<unsigned long>(Platform_InterlockedIncrement(&RefCount)); // 0x7E11C8
}

// gamemd 0x6C3FE0 TClassFactory<DriveLocomotionClass>::Release()
// gamemd 0x6C4160 TClassFactory<JumpjetLocomotionClass>::Release()
// gamemd 0x6C42E0 TClassFactory<HoverLocomotionClass>::Release()
// gamemd 0x6C4460 TClassFactory<RocketLocomotionClass>::Release()
// gamemd 0x6C45E0 TClassFactory<TunnelLocomotionClass>::Release()
// gamemd 0x6C4760 TClassFactory<WalkLocomotionClass>::Release()
// gamemd 0x6C48E0 TClassFactory<DropPodLocomotionClass>::Release()
// gamemd 0x6C4A60 TClassFactory<FlyLocomotionClass>::Release()
// gamemd 0x6C4BE0 TClassFactory<TeleportLocomotionClass>::Release()
// gamemd 0x6C4D60 TClassFactory<MechLocomotionClass>::Release()
// gamemd 0x6C4EE0 TClassFactory<ShipLocomotionClass>::Release()
// gamemd 0x6C09E0 TClassFactory<SpawnManagerClass>::Release()
// gamemd 0x6C2AE0 TClassFactory<AircraftTypeClass>::Release()
// gamemd 0x6C36E0 TClassFactory<AircraftClass>::Release()
template<class T>
unsigned long OPENYR_SYSTEM_CALL TClassFactory<T>::Release()
{
	// The object has no destructor of its own, so its memory goes
	// straight back (operator delete, 0x7C8B3D).
	long const count = Platform_InterlockedDecrement(&RefCount); // 0x7E11CC
	if (count == 0) {
		delete this;
	}
	return static_cast<unsigned long>(count);
}

// gamemd 0x6C4010 TClassFactory<DriveLocomotionClass>::CreateInstance(IUnknown *, REFIID, void **)
// gamemd 0x6C4190 TClassFactory<JumpjetLocomotionClass>::CreateInstance(IUnknown *, REFIID, void **)
// gamemd 0x6C4310 TClassFactory<HoverLocomotionClass>::CreateInstance(IUnknown *, REFIID, void **)
// gamemd 0x6C4490 TClassFactory<RocketLocomotionClass>::CreateInstance(IUnknown *, REFIID, void **)
// gamemd 0x6C4610 TClassFactory<TunnelLocomotionClass>::CreateInstance(IUnknown *, REFIID, void **)
// gamemd 0x6C4790 TClassFactory<WalkLocomotionClass>::CreateInstance(IUnknown *, REFIID, void **)
// gamemd 0x6C4910 TClassFactory<DropPodLocomotionClass>::CreateInstance(IUnknown *, REFIID, void **)
// gamemd 0x6C4A90 TClassFactory<FlyLocomotionClass>::CreateInstance(IUnknown *, REFIID, void **)
// gamemd 0x6C4C10 TClassFactory<TeleportLocomotionClass>::CreateInstance(IUnknown *, REFIID, void **)
// gamemd 0x6C4D90 TClassFactory<MechLocomotionClass>::CreateInstance(IUnknown *, REFIID, void **)
// gamemd 0x6C4F10 TClassFactory<ShipLocomotionClass>::CreateInstance(IUnknown *, REFIID, void **)
// gamemd 0x6C0A10 TClassFactory<SpawnManagerClass>::CreateInstance(IUnknown *, REFIID, void **)
// gamemd 0x6C2B10 TClassFactory<AircraftTypeClass>::CreateInstance(IUnknown *, REFIID, void **)
// gamemd 0x6C3710 TClassFactory<AircraftClass>::CreateInstance(IUnknown *, REFIID, void **)
template<class T>
long OPENYR_SYSTEM_CALL TClassFactory<T>::CreateInstance(void * outer, ClassID const & interfaceId, void ** out)
{
	if (out == nullptr) {
		return static_cast<long>(0x80070057u); // E_INVALIDARG
	}
	*out = nullptr;
	if (outer != nullptr) {
		return static_cast<long>(0x80040110u); // CLASS_E_NOAGGREGATION
	}
	T * const object = TClassFactory_Make<T>::Make(); // operator new (0x7C8E17) and T's constructor
	if (object == nullptr) {
		return static_cast<long>(0x8007000Eu); // E_OUTOFMEMORY
	}
	long const result = object->QueryInterface(interfaceId, out); // slot 0
	if (static_cast<int>(result) < 0) {
		delete object; // slot 8 with 1
	}
	return result;
}

// gamemd 0x6C4090 TClassFactory<DriveLocomotionClass>::LockServer(BOOL)
// gamemd 0x6C4210 TClassFactory<JumpjetLocomotionClass>::LockServer(BOOL)
// gamemd 0x6C4390 TClassFactory<HoverLocomotionClass>::LockServer(BOOL)
// gamemd 0x6C4510 TClassFactory<RocketLocomotionClass>::LockServer(BOOL)
// gamemd 0x6C4690 TClassFactory<TunnelLocomotionClass>::LockServer(BOOL)
// gamemd 0x6C4810 TClassFactory<WalkLocomotionClass>::LockServer(BOOL)
// gamemd 0x6C4990 TClassFactory<DropPodLocomotionClass>::LockServer(BOOL)
// gamemd 0x6C4B10 TClassFactory<FlyLocomotionClass>::LockServer(BOOL)
// gamemd 0x6C4C90 TClassFactory<TeleportLocomotionClass>::LockServer(BOOL)
// gamemd 0x6C4E10 TClassFactory<MechLocomotionClass>::LockServer(BOOL)
// gamemd 0x6C4F90 TClassFactory<ShipLocomotionClass>::LockServer(BOOL)
// gamemd 0x6C0A90 TClassFactory<SpawnManagerClass>::LockServer(BOOL)
// gamemd 0x6C2B90 TClassFactory<AircraftTypeClass>::LockServer(BOOL)
// gamemd 0x6C3790 TClassFactory<AircraftClass>::LockServer(BOOL)
template<class T>
long OPENYR_SYSTEM_CALL TClassFactory<T>::LockServer(int lock)
{
	if (lock != 0) {
		++RefCount;
	} else {
		--RefCount;
	}
	return 0;
}

// gamemd 0x6C3F40 TClassFactory<DriveLocomotionClass>::TClassFactory()
// gamemd 0x6C40C0 TClassFactory<JumpjetLocomotionClass>::TClassFactory()
// gamemd 0x6C4240 TClassFactory<HoverLocomotionClass>::TClassFactory()
// gamemd 0x6C43C0 TClassFactory<RocketLocomotionClass>::TClassFactory()
// gamemd 0x6C4540 TClassFactory<TunnelLocomotionClass>::TClassFactory()
// gamemd 0x6C46C0 TClassFactory<WalkLocomotionClass>::TClassFactory()
// gamemd 0x6C4840 TClassFactory<DropPodLocomotionClass>::TClassFactory()
// gamemd 0x6C49C0 TClassFactory<FlyLocomotionClass>::TClassFactory()
// gamemd 0x6C4B40 TClassFactory<TeleportLocomotionClass>::TClassFactory()
// gamemd 0x6C4CC0 TClassFactory<MechLocomotionClass>::TClassFactory()
// gamemd 0x6C4E40 TClassFactory<ShipLocomotionClass>::TClassFactory()
// gamemd 0x6C0940 TClassFactory<SpawnManagerClass>::TClassFactory()
// gamemd 0x6C2A40 TClassFactory<AircraftTypeClass>::TClassFactory()
// gamemd 0x6C3640 TClassFactory<AircraftClass>::TClassFactory()
template<class T>
TClassFactory<T>::TClassFactory()
	: RefCount(0)
{
}
