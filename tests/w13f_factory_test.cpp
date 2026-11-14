// VERIFIES 0x6C0940
// VERIFIES 0x6C0950
// VERIFIES 0x6C09C0
// VERIFIES 0x6C09E0
// VERIFIES 0x6C0A10
// VERIFIES 0x6C0A90
// VERIFIES 0x6C2A40
// VERIFIES 0x6C2A50
// VERIFIES 0x6C2AC0
// VERIFIES 0x6C2AE0
// VERIFIES 0x6C2B10
// VERIFIES 0x6C2B90
// VERIFIES 0x6C3640
// VERIFIES 0x6C3650
// VERIFIES 0x6C36C0
// VERIFIES 0x6C36E0
// VERIFIES 0x6C3710
// VERIFIES 0x6C3790
// The class objects of the spawn manager, the aircraft type and the
// aircraft (TClassFactory<T>, wave 13a), run through the script of
// w12n_factory_test. Expected values by hand from the disassembly: the
// bodies are the locomotors' but for the size and the constructor (the
// spawn manager's own, the type's with a null name, the aircraft's with a
// null type and owner). AircraftClass is still abstract here, so its
// factory reports out of memory (runtime/gamenew.h).
#include "fakes.h"
#include "w12a_typerules.h"

#include "aircraft/aircraftclass.h"
#include "aircrafttype/aircrafttypeclass.h"
#include "game/globals.h"
#include "locomotion/classfactory.h"
#include "rules/rulesclass.h"
#include "spawn/spawnmanagerclass.h"

#include <cstdio>
#include <cstring>

namespace {

int failures = 0;

void Check(char const * name, char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s: %s\n", name, what);
		++failures;
	}
}

constexpr long Ok = 0;
constexpr long Pointer = static_cast<long>(0x80004003u);
constexpr long NoInterface = static_cast<long>(0x80004002u);
constexpr long InvalidArg = static_cast<long>(0x80070057u);
constexpr long NoAggregation = static_cast<long>(0x80040110u);
constexpr long OutOfMemory = static_cast<long>(0x8007000Eu);

// The class object's own part: references, interfaces, locks, the
// refusals of CreateInstance.
template<class T>
TClassFactory<T> * Common(char const * name)
{
	using Factory = TClassFactory<T>;
	Factory * const factory = new Factory();
	Check(name, "ctor: no references", factory->RefCount == 0);

	void * out = &out;
	Check(name, "QI: no buffer", factory->QueryInterface(LocomotionClass::IID_IUnknown, nullptr) == Pointer);
	Check(name, "QI: IUnknown", factory->QueryInterface(LocomotionClass::IID_IUnknown, &out) == Ok && out == factory
		&& factory->RefCount == 1);
	out = &out;
	Check(name, "QI: IClassFactory", factory->QueryInterface(Factory::IID_IClassFactory, &out) == Ok && out == factory
		&& factory->RefCount == 2);
	out = &out;
	Check(name, "QI: anything else", factory->QueryInterface(LocomotionClass::IID_IPersistStream, &out) == NoInterface
		&& out == nullptr && factory->RefCount == 2);

	Check(name, "AddRef", factory->AddRef() == 3 && factory->RefCount == 3);
	Check(name, "Release", factory->Release() == 2 && factory->RefCount == 2);
	Check(name, "LockServer: lock", factory->LockServer(1) == Ok && factory->RefCount == 3);
	Check(name, "LockServer: any non-zero locks", factory->LockServer(-5) == Ok && factory->RefCount == 4);
	Check(name, "LockServer: unlock", factory->LockServer(0) == Ok && factory->RefCount == 3);
	factory->LockServer(0);

	Check(name, "create: no buffer", factory->CreateInstance(nullptr, LocomotionClass::IID_IUnknown, nullptr)
		== InvalidArg);
	int outer = 0;
	out = &out;
	Check(name, "create: no aggregation", factory->CreateInstance(&outer, LocomotionClass::IID_IUnknown, &out)
		== NoAggregation && out == nullptr);
	return factory;
}

template<class T>
void Finish(char const * name, TClassFactory<T> * factory)
{
	Check(name, "Release: one left", factory->Release() == 1);
	Check(name, "Release: the last (freed)", factory->Release() == 0);
}

void TestSpawnManager()
{
	char const * const name = "SpawnManager";
	TClassFactory<SpawnManagerClass> * const factory = Common<SpawnManagerClass>(name);
	int const before = SpawnManagerClass::Array.Count;
	Unsorted::CurrentFrame = 77;
	void * out = &out;
	Check(name, "create: made", factory->CreateInstance(nullptr, LocomotionClass::IID_IPersistStream, &out) == Ok
		&& out != nullptr);
	SpawnManagerClass * const made = static_cast<SpawnManagerClass *>(static_cast<AbstractClass *>(out));
	Check(name, "create: listed, as the factory's constructor makes it", SpawnManagerClass::Array.Count == before + 1
		&& SpawnManagerClass::Array.Items[before] == made && made->Owner == nullptr && made->SpawnType == nullptr
		&& made->SpawnCount == 0 && made->UpdateTimer.StartTime == 77 && made->SpawnTimer.StartTime == 77);
	delete made;
	Check(name, "create: gone again", SpawnManagerClass::Array.Count == before);
	// An interface it does not have: deleted, the failure answered.
	out = &out;
	Check(name, "create: unknown interface", factory->CreateInstance(nullptr, TClassFactory<SpawnManagerClass>::IID_IClassFactory,
		&out) == NoInterface && out == nullptr && SpawnManagerClass::Array.Count == before);
	Finish(name, factory);
}

void TestAircraftType()
{
	char const * const name = "AircraftType";
	TClassFactory<AircraftTypeClass> * const factory = Common<AircraftTypeClass>(name);
	int const before = AircraftTypeClass::Array.Count;
	void * out = &out;
	Check(name, "create: made", factory->CreateInstance(nullptr, LocomotionClass::IID_IUnknown, &out) == Ok
		&& out != nullptr);
	AircraftTypeClass * const made = static_cast<AircraftTypeClass *>(static_cast<AbstractClass *>(out));
	// A null name: the ID is the object's address in eight hex digits.
	Check(name, "create: listed, named by its address", AircraftTypeClass::Array.Count == before + 1
		&& AircraftTypeClass::Array.Items[before] == made && std::strlen(made->ID) == 8 && made->SpeedType == 4);
	// (The type's destructor, 0x41CFE0, is not converted: the vector is cut
	// back by hand; the objects stay.)
	AircraftTypeClass::Array.Count = before;
	// An interface it does not have: deleted, the failure answered.
	out = &out;
	Check(name, "create: unknown interface", factory->CreateInstance(nullptr, TClassFactory<AircraftTypeClass>::IID_IClassFactory,
		&out) == NoInterface && out == nullptr);
	AircraftTypeClass::Array.Count = before;
	Finish(name, factory);
}

void TestAircraft()
{
	char const * const name = "Aircraft";
	TClassFactory<AircraftClass> * const factory = Common<AircraftClass>(name);
	void * out = &out;
	long const made = factory->CreateInstance(nullptr, LocomotionClass::IID_IUnknown, &out);
	if constexpr (GameNewWorks<AircraftClass>) {
		Check(name, "create: made", made == Ok && out != nullptr);
	} else {
		Check(name, "create: abstract, out of memory", made == OutOfMemory && out == nullptr);
	}
	Finish(name, factory);
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	static RulesClass rules;
	RulesClass::Instance = &rules;
	Unsorted::CurrentFrame = 100;
	TestSpawnManager();
	TestAircraftType();
	TestAircraft();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
