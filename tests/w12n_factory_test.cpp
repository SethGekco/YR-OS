// VERIFIES 0x6C3F40
// VERIFIES 0x6C3F50
// VERIFIES 0x6C3FC0
// VERIFIES 0x6C3FE0
// VERIFIES 0x6C4010
// VERIFIES 0x6C4090
// VERIFIES 0x6C40C0
// VERIFIES 0x6C40D0
// VERIFIES 0x6C4140
// VERIFIES 0x6C4160
// VERIFIES 0x6C4190
// VERIFIES 0x6C4210
// VERIFIES 0x6C4240
// VERIFIES 0x6C4250
// VERIFIES 0x6C42C0
// VERIFIES 0x6C42E0
// VERIFIES 0x6C4310
// VERIFIES 0x6C4390
// VERIFIES 0x6C43C0
// VERIFIES 0x6C43D0
// VERIFIES 0x6C4440
// VERIFIES 0x6C4460
// VERIFIES 0x6C4490
// VERIFIES 0x6C4510
// VERIFIES 0x6C4540
// VERIFIES 0x6C4550
// VERIFIES 0x6C45C0
// VERIFIES 0x6C45E0
// VERIFIES 0x6C4610
// VERIFIES 0x6C4690
// VERIFIES 0x6C46C0
// VERIFIES 0x6C46D0
// VERIFIES 0x6C4740
// VERIFIES 0x6C4760
// VERIFIES 0x6C4790
// VERIFIES 0x6C4810
// VERIFIES 0x6C4840
// VERIFIES 0x6C4850
// VERIFIES 0x6C48C0
// VERIFIES 0x6C48E0
// VERIFIES 0x6C4910
// VERIFIES 0x6C4990
// VERIFIES 0x6C49C0
// VERIFIES 0x6C49D0
// VERIFIES 0x6C4A40
// VERIFIES 0x6C4A60
// VERIFIES 0x6C4A90
// VERIFIES 0x6C4B10
// VERIFIES 0x6C4B40
// VERIFIES 0x6C4B50
// VERIFIES 0x6C4BC0
// VERIFIES 0x6C4BE0
// VERIFIES 0x6C4C10
// VERIFIES 0x6C4C90
// VERIFIES 0x6C4CC0
// VERIFIES 0x6C4CD0
// VERIFIES 0x6C4D40
// VERIFIES 0x6C4D60
// VERIFIES 0x6C4D90
// VERIFIES 0x6C4E10
// VERIFIES 0x6C4E40
// VERIFIES 0x6C4E50
// VERIFIES 0x6C4EC0
// VERIFIES 0x6C4EE0
// VERIFIES 0x6C4F10
// VERIFIES 0x6C4F90
// The eleven locomotor class objects (TClassFactory<T>), each run through
// the same script. Expected values by hand from the disassembly. A
// locomotor that is still abstract here (unconverted pure slots) cannot be
// made, which the factory reports as out of memory (runtime/gamenew.h);
// the script expects that answer for exactly those.
#include "fakes.h"

#include "game/globals.h"
#include "locomotion/classfactory.h"
#include "locomotion/drivelocomotionclass.h"
#include "locomotion/droppodlocomotionclass.h"
#include "locomotion/flylocomotionclass.h"
#include "locomotion/hoverlocomotionclass.h"
#include "locomotion/jumpjetlocomotionclass.h"
#include "locomotion/mechlocomotionclass.h"
#include "locomotion/rocketlocomotionclass.h"
#include "locomotion/shiplocomotionclass.h"
#include "locomotion/teleportlocomotionclass.h"
#include "locomotion/tunnellocomotionclass.h"
#include "locomotion/walklocomotionclass.h"
#include "rules/rulesclass.h"

#include <cstdio>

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

template<class T>
void Script(char const * name)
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
	Check(name, "QI: anything else", factory->QueryInterface(LocomotionClass::IID_ILocomotion, &out) == NoInterface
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

	out = &out;
	long const made = factory->CreateInstance(nullptr, LocomotionClass::IID_ILocomotion, &out);
	if constexpr (GameNewWorks<T>) {
		Check(name, "create: a new locomotor", made == Ok && out != nullptr);
		if (out != nullptr) {
			LocomotionClass * const loco = LocomotionClass::Of(static_cast<ILocomotion *>(out));
			Check(name, "create: of the class, one reference", dynamic_cast<T *>(loco) != nullptr && loco->RefCount == 1);
			Check(name, "create: released again", loco->Release() == 0);
		}
		// An interface the locomotor does not have: its answer (the object
		// is deleted).
		out = &out;
		Check(name, "create: unknown interface", factory->CreateInstance(nullptr, Factory::IID_IClassFactory, &out)
			== NoInterface && out == nullptr);
	} else {
		Check(name, "create: abstract, out of memory", made == OutOfMemory && out == nullptr);
		out = &out;
		Check(name, "create: abstract, any interface", factory->CreateInstance(nullptr, Factory::IID_IClassFactory, &out)
			== OutOfMemory && out == nullptr);
	}

	// The platform's creator: a factory on the stack, which makes one.
	out = &out;
	long const created = Factory::Create_Instance(LocomotionClass::IID_IUnknown, &out);
	if constexpr (GameNewWorks<T>) {
		Check(name, "creator: made", created == Ok && out != nullptr);
		if (out != nullptr) {
			static_cast<COM::IUnknown *>(out)->Release();
		}
	} else {
		Check(name, "creator: abstract", created == OutOfMemory && out == nullptr);
	}

	Check(name, "Release: one left", factory->Release() == 1);
	Check(name, "Release: the last (freed)", factory->Release() == 0);
}

} // namespace

int main()
{
	static RulesClass rules;
	RulesClass::Instance = &rules;
	Unsorted::CurrentFrame = 100;
	Script<DriveLocomotionClass>("Drive");
	Script<JumpjetLocomotionClass>("Jumpjet");
	Script<HoverLocomotionClass>("Hover");
	Script<RocketLocomotionClass>("Rocket");
	Script<TunnelLocomotionClass>("Tunnel");
	Script<WalkLocomotionClass>("Walk");
	Script<DropPodLocomotionClass>("DropPod");
	Script<FlyLocomotionClass>("Fly");
	Script<TeleportLocomotionClass>("Teleport");
	Script<MechLocomotionClass>("Mech");
	Script<ShipLocomotionClass>("Ship");
	// The ones this wave made concrete.
	static_assert(GameNewWorks<TunnelLocomotionClass>);
	static_assert(GameNewWorks<FlyLocomotionClass>);
	static_assert(GameNewWorks<RocketLocomotionClass>);
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
