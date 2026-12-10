// The connection point a house makes and the enumerator of its sinks
// (wave 19a, foundation pass): ConnectionPointClass (0x4A0870 and its
// eight slots) and EnumConnectionsClass (its seven slots). Expected values
// by hand from the disassembly: the container and the sinks are fakes that
// count their references; the game's COM object count
// (LocomotionClass::LocomotorCount) and the scenario's id counter are
// looked at around each call.
//
// VERIFIES 0x4A0870
// VERIFIES 0x4A04B0
// VERIFIES 0x4A0520
// VERIFIES 0x4A0540
// VERIFIES 0x4A05D0
// VERIFIES 0x4A0610
// VERIFIES 0x4A0630
// VERIFIES 0x4A0700
// VERIFIES 0x4A0760
// VERIFIES 0x49FF80
// VERIFIES 0x49FFF0
// VERIFIES 0x4A0010
// VERIFIES 0x4A00B0
// VERIFIES 0x4A0160
// VERIFIES 0x4A0180
// VERIFIES 0x4A0190
#include "abstract/abstractclass.h"
#include "house/connectionpointclass.h"
#include "locomotion/locomotionclass.h"
#include "platform/com.h"
#include "platform/storage.h"
#include "scenario/scenarioclass.h"

#include <cstdio>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

constexpr long Ok = 0;
constexpr long Pointer = static_cast<long>(0x80004003u);
constexpr long NoInterface = static_cast<long>(0x80004002u);
constexpr long InvalidArg = static_cast<long>(0x80070057u);
constexpr long Fail = static_cast<long>(0x80004005u);
constexpr long NoConnection = static_cast<long>(0x80040200u);
constexpr long AdviseLimit = static_cast<long>(0x80040201u);
constexpr long CannotConnect = static_cast<long>(0x80040202u);

ClassID const EventsId{0x56272740u, 0x89BB, 0x11D1, {0xB7, 0x07, 0x00, 0xA0, 0x24, 0xDD, 0xAF, 0xD1}};
ClassID const PointId{0xB196B286u, 0xBAB4, 0x101A, {0xB6, 0x9C, 0x00, 0xAA, 0x00, 0x34, 0x1D, 0x07}};
ClassID const EnumId{0xB196B287u, 0xBAB4, 0x101A, {0xB6, 0x9C, 0x00, 0xAA, 0x00, 0x34, 0x1D, 0x07}};
ClassID const ContainerId{0xB196B284u, 0xBAB4, 0x101A, {0xB6, 0x9C, 0x00, 0xAA, 0x00, 0x34, 0x1D, 0x07}};
ClassID const OtherId{0x12345678u, 0x1111, 0x2222, {1, 2, 3, 4, 5, 6, 7, 8}};

// A COM object of the model: answers `Answers` (and nothing else) with
// `Interface`, counting references; notes the id it was last asked for.
struct Fake : AbstractClass
{
	AbstractType WhatAmI() const override { return AbstractType::None; }
	int GetArrayIndex() const override { return 0; }

	long OPENYR_SYSTEM_CALL QueryInterface(ClassID const & interfaceId, void ** out) override
	{
		Asked = interfaceId;
		++Questions;
		if (Platform_SameId(interfaceId, Answers)) {
			*out = Interface;
			AddRef();
			return 0;
		}
		*out = nullptr;
		return NoInterface;
	}
	unsigned long OPENYR_SYSTEM_CALL AddRef() override { return static_cast<unsigned long>(++References); }
	unsigned long OPENYR_SYSTEM_CALL Release() override
	{
		++Releases;
		return static_cast<unsigned long>(--References);
	}

	ClassID Answers{};
	void * Interface = nullptr;
	ClassID Asked{};
	int Questions = 0;
	int References = 0;
	int Releases = 0;
};

bool Same(ClassID const & left, ClassID const & right)
{
	return Platform_SameId(left, right);
}

void TestPoint()
{
	int const objects = LocomotionClass::LocomotorCount;
	Fake container;
	container.Answers = ContainerId;
	container.Interface = &container;
	auto * const point = new ConnectionPointClass(EventsId, &container);
	Check("ctor: the container gets a reference", container.References == 1);
	Check("ctor: the interface id copied", Same(point->InterfaceId, EventsId));
	Check("ctor: no reference of its own, the container kept", point->RefCount == 0 && point->Container == &container);
	Check("ctor: no sinks, a growth of 10", point->Sinks.Count == 0 && point->Sinks.Items == nullptr
		&& point->Sinks.Capacity == 0 && point->Sinks.CapacityIncrement == 10 && point->Sinks.IsInitialized
		&& !point->Sinks.IsAllocated);
	Check("ctor: the object count untouched", LocomotionClass::LocomotorCount == objects);

	// QueryInterface.
	Check("QI: no buffer", point->QueryInterface(PointId, nullptr) == Pointer);
	void * out = &out;
	Check("QI: IConnectionPoint", point->QueryInterface(PointId, &out) == Ok
		&& out == static_cast<IConnectionPoint *>(point) && point->RefCount == 1
		&& LocomotionClass::LocomotorCount == objects + 1);
	out = &out;
	Check("QI: IUnknown", point->QueryInterface(Platform::UnknownId, &out) == Ok
		&& out == static_cast<IConnectionPoint *>(point) && point->RefCount == 2);
	out = &out;
	Check("QI: anything else", point->QueryInterface(EnumId, &out) == NoInterface && out == nullptr
		&& point->RefCount == 2 && LocomotionClass::LocomotorCount == objects + 2);
	Check("AddRef", point->AddRef() == 3 && LocomotionClass::LocomotorCount == objects + 3);
	Check("Release: not the last", point->Release() == 2 && LocomotionClass::LocomotorCount == objects + 2);

	// GetConnectionInterface and GetConnectionPointContainer.
	Check("GetConnectionInterface: no buffer", point->GetConnectionInterface(nullptr) == Pointer);
	ClassID id{};
	Check("GetConnectionInterface", point->GetConnectionInterface(&id) == Ok && Same(id, EventsId));
	out = nullptr;
	Check("GetConnectionPointContainer: the container's own answer",
		point->GetConnectionPointContainer(&out) == Ok && out == &container && Same(container.Asked, ContainerId)
		&& container.References == 2);
	container.Release();
	container.Answers = OtherId;
	out = &out;
	Check("GetConnectionPointContainer: refused as the container refuses",
		point->GetConnectionPointContainer(&out) == NoInterface && out == nullptr);

	// Advise.
	ScenarioClass scenario;
	scenario.UniqueID = 500;
	ScenarioClass::Instance = &scenario;
	Fake first;
	first.Answers = EventsId;
	first.Interface = reinterpret_cast<void *>(&first);
	unsigned long cookie = 77;
	Check("Advise: no sink", point->Advise(nullptr, &cookie) == Pointer && cookie == 77 && scenario.UniqueID == 500);
	Check("Advise: no cookie", point->Advise(&first, nullptr) == Pointer && scenario.UniqueID == 500
		&& first.Questions == 0);
	Fake refusing;
	refusing.Answers = OtherId;
	Check("Advise: a sink without the interface", point->Advise(&refusing, &cookie) == CannotConnect && cookie == 77
		&& Same(refusing.Asked, EventsId) && point->Sinks.Count == 0);
	Check("Advise: the cookie was drawn first all the same", scenario.UniqueID == 501);
	Check("Advise: the first sink", point->Advise(&first, &cookie) == Ok && cookie == 502
		&& point->Sinks.Count == 1 && point->Sinks.Items[0].Sink == &first && point->Sinks.Items[0].Cookie == 502
		&& first.References == 1);
	Check("Advise: the list grew by its step", point->Sinks.Capacity == 10 && point->Sinks.IsAllocated);
	Fake second;
	second.Answers = EventsId;
	second.Interface = &second;
	Fake third;
	third.Answers = EventsId;
	third.Interface = &third;
	ScenarioClass::Instance = nullptr;
	Check("Advise: no scenario, cookie 0", point->Advise(&second, &cookie) == Ok && cookie == 0
		&& point->Sinks.Count == 2 && point->Sinks.Items[1].Sink == &second && point->Sinks.Items[1].Cookie == 0);
	ScenarioClass::Instance = &scenario;
	Check("Advise: a third", point->Advise(&third, &cookie) == Ok && cookie == 503 && point->Sinks.Count == 3);

	// A full list that may not grow.
	{
		Fake full;
		full.Answers = EventsId;
		full.Interface = &full;
		ConnectionData lent[1];
		auto * const tight = new ConnectionPointClass(EventsId, &container);
		tight->Sinks.SetCapacity(1, lent);
		unsigned long kept = 9;
		Check("Advise: room for one", tight->Advise(&full, &kept) == Ok && kept == 504 && tight->Sinks.Count == 1);
		Check("Advise: full, the limit", tight->Advise(&full, &kept) == AdviseLimit && kept == 504
			&& tight->Sinks.Count == 1);
		Check("Advise: the refused sink's reference is kept", full.References == 2);
		tight->AddRef();
		int const releases = container.Releases;
		Check("Release: the last", tight->Release() == 0 && container.Releases == releases + 1);
		Check("Release: the sinks are not released", full.Releases == 0);
	}

	// Unadvise.
	Check("Unadvise: an unknown cookie", point->Unadvise(999) == NoConnection && point->Sinks.Count == 3);
	Check("Unadvise: the middle one", point->Unadvise(0) == Ok && point->Sinks.Count == 2
		&& point->Sinks.Items[0].Sink == &first && point->Sinks.Items[1].Sink == &third
		&& point->Sinks.Items[1].Cookie == 503);
	Check("Unadvise: the sink is not released", second.Releases == 0 && second.References == 1);
	Check("Unadvise: again, gone", point->Unadvise(0) == NoConnection);

	// EnumConnections.
	Check("EnumConnections: no buffer", point->EnumConnections(nullptr) == Pointer);
	int const counted = LocomotionClass::LocomotorCount;
	IEnumConnections * enumerator = nullptr;
	Check("EnumConnections", point->EnumConnections(&enumerator) == Ok && enumerator != nullptr);
	auto * const sinks = static_cast<EnumConnectionsClass *>(enumerator);
	Check("EnumConnections: one reference, at the start", sinks->RefCount == 1 && sinks->Index == 0
		&& LocomotionClass::LocomotorCount == counted + 1);
	Check("EnumConnections: a copy of the list", sinks->Sinks.Count == 2 && sinks->Sinks.Items != point->Sinks.Items
		&& sinks->Sinks.Capacity == 10 && sinks->Sinks.IsAllocated && sinks->Sinks.Items[0].Sink == &first
		&& sinks->Sinks.Items[1].Cookie == 503);
	Check("EnumConnections: each sink a reference more", first.References == 2 && third.References == 2);

	// The enumerator's QueryInterface.
	out = &out;
	Check("enum QI: no buffer", enumerator->QueryInterface(EnumId, nullptr) == Pointer);
	Check("enum QI: IEnumConnections", enumerator->QueryInterface(EnumId, &out) == Ok
		&& out == static_cast<IEnumConnections *>(sinks) && sinks->RefCount == 2);
	out = &out;
	Check("enum QI: IUnknown", enumerator->QueryInterface(Platform::UnknownId, &out) == Ok && sinks->RefCount == 3);
	out = &out;
	Check("enum QI: anything else", enumerator->QueryInterface(PointId, &out) == NoInterface && out == nullptr
		&& sinks->RefCount == 3);
	Check("enum Release: not the last", enumerator->Release() == 2 && enumerator->Release() == 1);

	// Next.
	ConnectionData got[4] = {};
	unsigned long fetched = 99;
	Check("Next: no buffer", enumerator->Next(1, nullptr, &fetched) == Pointer && fetched == 99);
	Check("Next: two without a count", enumerator->Next(2, got, nullptr) == InvalidArg && sinks->Index == 0);
	Check("Next: one without a count", enumerator->Next(1, got, nullptr) == Ok && got[0].Sink == &first
		&& got[0].Cookie == 502 && sinks->Index == 1 && first.References == 3);
	Check("Next: fewer than asked is S_OK", enumerator->Next(3, got + 1, &fetched) == Ok && fetched == 1
		&& got[1].Sink == &third && sinks->Index == 2 && third.References == 3);
	fetched = 99;
	Check("Next: at the end, E_FAIL", enumerator->Next(1, got + 2, &fetched) == Fail && fetched == 0);
	Check("Next: zero asked, E_FAIL", enumerator->Next(0, got, nullptr) == Fail);

	// Skip, Reset, Clone.
	Check("Skip: unchecked", enumerator->Skip(5) == Ok && sinks->Index == 7);
	Check("Reset", enumerator->Reset() == Ok && sinks->Index == 0);
	enumerator->Skip(1);
	Check("Clone: no buffer", enumerator->Clone(nullptr) == Pointer);
	IEnumConnections * copy = nullptr;
	int const before = LocomotionClass::LocomotorCount;
	Check("Clone", enumerator->Clone(&copy) == Ok && copy != nullptr);
	auto * const cloned = static_cast<EnumConnectionsClass *>(copy);
	Check("Clone: the position, one reference", cloned->Index == 1 && cloned->RefCount == 1
		&& LocomotionClass::LocomotorCount == before + 1);
	Check("Clone: a copy of the list, each sink a reference more", cloned->Sinks.Count == 2
		&& cloned->Sinks.Items != sinks->Sinks.Items && first.References == 4 && third.References == 4);
	ConnectionData next{};
	Check("Clone: goes on from the position", copy->Next(1, &next, nullptr) == Ok && next.Sink == &third
		&& third.References == 5);

	// The enumerators' last releases let go of their sinks' references
	// (not those Next handed out).
	Check("enum Release: the clone's last", copy->Release() == 0 && first.References == 3 && third.References == 4);
	Check("enum Release: the last", enumerator->Release() == 0 && first.References == 2 && third.References == 3);
	Check("enum Release: the object count back", LocomotionClass::LocomotorCount == counted);

	// The point's last release.
	int const releases = container.Releases;
	int const firstReleases = first.Releases;
	int const thirdReleases = third.Releases;
	Check("Release: one left", point->Release() == 1);
	Check("Release: the last", point->Release() == 0 && container.Releases == releases + 1
		&& container.References == 0);
	Check("Release: the sinks are not released", first.Releases == firstReleases && third.Releases == thirdReleases
		&& first.References == 2 && third.References == 3);
	Check("Release: the object count back", LocomotionClass::LocomotorCount == objects);
	ScenarioClass::Instance = nullptr;
}

} // namespace

int main()
{
	TestPoint();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w19a_connectionpoint: all passed\n");
	return 0;
}
