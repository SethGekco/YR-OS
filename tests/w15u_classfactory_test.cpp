// The class objects of the upper range's classes (TClassFactory<T>, wave
// 15b), run through the script of w13f_factory_test. Expected values by
// hand from the disassembly: the bodies are the locomotors' but for the
// size, the vtable and the constructor CreateInstance calls (a null name
// for the types, null arguments for the others, no arguments for the
// wave, the tactical view, the radiation site, the event and the
// action). Objects are made for the classes whose made object can be
// deleted again without a scenario; the others' class objects are run
// without CreateInstance.
// VERIFIES 0x6C3340
// VERIFIES 0x6C3350
// VERIFIES 0x6C33C0
// VERIFIES 0x6C33E0
// VERIFIES 0x6C3490
// VERIFIES 0x6C25C0
// VERIFIES 0x6C25D0
// VERIFIES 0x6C2640
// VERIFIES 0x6C2660
// VERIFIES 0x6C2690
// VERIFIES 0x6C2710
// VERIFIES 0x6C2140
// VERIFIES 0x6C2150
// VERIFIES 0x6C21C0
// VERIFIES 0x6C21E0
// VERIFIES 0x6C2210
// VERIFIES 0x6C2290
// VERIFIES 0x6C52C0
// VERIFIES 0x6C52D0
// VERIFIES 0x6C5340
// VERIFIES 0x6C5360
// VERIFIES 0x6C5390
// VERIFIES 0x6C5410
// VERIFIES 0x6C13C0
// VERIFIES 0x6C13D0
// VERIFIES 0x6C1440
// VERIFIES 0x6C1460
// VERIFIES 0x6C1490
// VERIFIES 0x6C1510
// VERIFIES 0x6C1840
// VERIFIES 0x6C1850
// VERIFIES 0x6C18C0
// VERIFIES 0x6C18E0
// VERIFIES 0x6C1910
// VERIFIES 0x6C1990
// VERIFIES 0x6C0F50
// VERIFIES 0x6C0FC0
// VERIFIES 0x6C0FE0
// VERIFIES 0x6C1090
#include "fakes.h"
#include "w12a_typerules.h"

#include "runtime/classfactories.h"

#include "parasite/parasiteclass.h"
#include "rules/rulesclass.h"
#include "team/taskforceclass.h"
#include "trigger/tactionclass.h"
#include "trigger/tagtypeclass.h"
#include "trigger/teventclass.h"
#include "types/warheadtypeclass.h"
#include "unit/unitclass.h"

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

// The class object's own part: references, interfaces, locks.
template<class T>
void Own(char const * name, TClassFactory<T> * factory)
{
	using Factory = TClassFactory<T>;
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
}

template<class T>
void Finish(char const * name, TClassFactory<T> * factory)
{
	Check(name, "Release: one left", factory->Release() == 1);
	Check(name, "Release: the last (freed)", factory->Release() == 0);
}

// The constructor, the class object's part, the refusals of
// CreateInstance and one object made through IUnknown (handed to `check`,
// which deletes it), then one refused for an interface it lacks.
template<class T, class Checker>
void Full(char const * name, Checker check)
{
	TClassFactory<T> * const factory = new TClassFactory<T>();
	Check(name, "ctor: no references", factory->RefCount == 0);
	Own(name, factory);
	void * out = &out;
	Check(name, "create: no buffer", factory->CreateInstance(nullptr, LocomotionClass::IID_IUnknown, nullptr)
		== InvalidArg);
	int outer = 0;
	Check(name, "create: no aggregation", factory->CreateInstance(&outer, LocomotionClass::IID_IUnknown, &out)
		== NoAggregation && out == nullptr);
	out = &out;
	long const made = factory->CreateInstance(nullptr, LocomotionClass::IID_IUnknown, &out);
	if constexpr (GameNewWorks<T>) {
		Check(name, "create: made", made == Ok && out != nullptr);
		if (out != nullptr) {
			check(static_cast<T *>(static_cast<AbstractClass *>(out)));
		}
		out = &out;
		Check(name, "create: unknown interface", factory->CreateInstance(nullptr, TClassFactory<T>::IID_IClassFactory,
			&out) == NoInterface && out == nullptr);
	} else {
		Check(name, "create: abstract, out of memory", made == OutOfMemory && out == nullptr);
	}
	Finish(name, factory);
}

} // namespace

int main()
{
	RulesToTheEnd();

	int const forces = TaskForceClass::Array.Count;
	Full<TaskForceClass>("TaskForce", [&](TaskForceClass * made) {
		Check("TaskForce", "listed, named by its address", TaskForceClass::Array.Count == forces + 1
			&& TaskForceClass::Array.Items[forces] == made && std::strlen(made->ID) == 8);
		delete made;
		Check("TaskForce", "gone again", TaskForceClass::Array.Count == forces);
	});
	Check("TaskForce", "the refused one deleted", TaskForceClass::Array.Count == forces);

	int const tags = TagTypeClass::Array.Count;
	Full<TagTypeClass>("TagType", [&](TagTypeClass * made) {
		Check("TagType", "listed, named by its address", TagTypeClass::Array.Count == tags + 1
			&& TagTypeClass::Array.Items[tags] == made && std::strlen(made->ID) == 8);
		delete made;
	});
	Check("TagType", "the refused one deleted", TagTypeClass::Array.Count == tags);

	int const warheads = WarheadTypeClass::Array.Count;
	Full<WarheadTypeClass>("WarheadType", [&](WarheadTypeClass * made) {
		Check("WarheadType", "listed, named by its address", WarheadTypeClass::Array.Count == warheads + 1
			&& WarheadTypeClass::Array.Items[warheads] == made && std::strlen(made->ID) == 8);
		delete made;
	});
	Check("WarheadType", "the refused one deleted", WarheadTypeClass::Array.Count == warheads);

	int const events = TEventClass::Array.Count;
	Full<TEventClass>("TEvent", [&](TEventClass * made) {
		Check("TEvent", "listed", TEventClass::Array.Count == events + 1 && TEventClass::Array.Items[events] == made);
		delete made;
	});
	Check("TEvent", "the refused one deleted", TEventClass::Array.Count == events);

	int const actions = TActionClass::Array.Count;
	Full<TActionClass>("TAction", [&](TActionClass * made) {
		Check("TAction", "listed", TActionClass::Array.Count == actions + 1 && TActionClass::Array.Items[actions] == made);
		delete made;
	});
	Check("TAction", "the refused one deleted", TActionClass::Array.Count == actions);

	// The unit: its class object, CreateInstance not run (a unit without
	// a type needs a map to leave again).
	{
		auto * const factory = new TClassFactory<UnitClass>();
		Check("Unit", "ctor: no references", factory->RefCount == 0);
		Own("Unit", factory);
		Finish("Unit", factory);
	}
	// A class whose constructor is not converted: the four members.
	{
		auto * const factory = new TClassFactory<ParasiteClass>(); // the test's own constructor call
		Own("Parasite", factory);
		Finish("Parasite", factory);
	}

	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w15u_classfactory: all passed\n");
	return 0;
}
