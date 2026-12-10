// VERIFIES 0x4A0450
// VERIFIES 0x4A08D0
// VERIFIES 0x4A0DB0
// VERIFIES 0x4A31F0
// VERIFIES 0x4A69F0
// VERIFIES 0x4B6AB0
// VERIFIES 0x4B6B80
// VERIFIES 0x4C4FC0
// VERIFIES 0x74BF90
// VERIFIES 0x74BFF0
// VERIFIES 0x74C030
// VERIFIES 0x74C110
// VERIFIES 0x74C150
//
// Wave 24a, fork A, the rest of 0x4A0000 to 0x4CFFFF: the stand-alone
// destructors of the three COM connection classes (seen through their
// last Release, which runs the same steps), the holder's compare with
// null, the DIB section's destructor, the drop ship's removals and the
// task force entry's CRC; the rest of VectorClass<unsigned char>'s slots. Expected values by hand from the disassembly;
// the CRC's by Python (zlib.crc32 of the little-endian words: 3, 40, 0x1234
// gives 0x46337594, 3 alone 0x33F170F2).
#include "abstract/abstractclass.h"
#include "drawing/dibsection.h"
#include "graphics/surface.h"
#include "house/connectionpointclass.h"
#include "house/dropshipstruct.h"
#include "house/enumconnectionpointsclass.h"
#include "platform/com.h"
#include "platform/gdi.h"
#include "runtime/comerror.h"
#include "runtime/comholder.h"
#include "runtime/crc.h"
#include "runtime/fixes.h"
#include "scenario/scenarioclass.h"
#include "team/taskforceclass.h"
#include "runtime/vectorclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <memory>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

ClassID const EventsId{0x56272740u, 0x89BB, 0x11D1, {0xB7, 0x07, 0x00, 0xA0, 0x24, 0xDD, 0xAF, 0xD1}};

// A COM object of the model that answers EventsId with itself, counting
// references and releases.
struct Fake : AbstractClass
{
	AbstractType WhatAmI() const override { return AbstractType::None; }
	int GetArrayIndex() const override { return 0; }
	long OPENYR_SYSTEM_CALL QueryInterface(ClassID const & interfaceId, void ** out) override
	{
		if (Platform_SameId(interfaceId, EventsId)) {
			*out = this;
			AddRef();
			return 0;
		}
		*out = nullptr;
		return static_cast<long>(0x80004002u);
	}
	unsigned long OPENYR_SYSTEM_CALL AddRef() override { return static_cast<unsigned long>(++References); }
	unsigned long OPENYR_SYSTEM_CALL Release() override
	{
		++Releases;
		return static_cast<unsigned long>(--References);
	}
	int References = 0;
	int Releases = 0;
};

void TestConnections()
{
	// ConnectionPointClass: the container released, the sinks not.
	Fake container;
	Fake sink;
	auto * const point = new ConnectionPointClass(EventsId, &container);
	point->AddRef();
	unsigned long cookie = 0;
	Check("point: advised", point->Advise(&sink, &cookie) == 0 && point->Sinks.Count == 1 && sink.References == 1);

	// EnumConnectionsClass: every sink released.
	IEnumConnections * sinks = nullptr;
	Check("enum: made", point->EnumConnections(&sinks) == 0 && sink.References == 2);
	int const sinkReleases = sink.Releases;
	Check("enum: the last release", sinks->Release() == 0 && sink.Releases == sinkReleases + 1 && sink.References == 1);

	int const containerReleases = container.Releases;
	Check("point: the last release", point->Release() == 0 && container.Releases == containerReleases + 1
		&& sink.Releases == sinkReleases + 1 && sink.References == 1);

	// EnumConnectionPointsClass: every point released (here their last
	// reference, so each releases the container in turn).
	auto * const first = new ConnectionPointClass(EventsId, &container);
	auto * const second = new ConnectionPointClass(EventsId, &container);
	{
		DynamicVectorClass<IConnectionPoint *> points;
		points.AddItem(first);
		points.AddItem(second);
		auto * const enumerator = new EnumConnectionPointsClass(points);
		Check("points enum: each point a reference", first->RefCount == 1 && second->RefCount == 1);
		enumerator->AddRef();
		int const before = container.Releases;
		Check("points enum: the last release", enumerator->Release() == 0 && container.Releases == before + 2);
	}
	Check("container: every reference given back", container.References == 0);
}

void TestHolder()
{
	int value = 0;
	void * held = nullptr;
	Check("holder: empty", ComHolder::Is_Null(&held, 0));
	held = &value;
	Check("holder: holding", !ComHolder::Is_Null(&held, 0));
	// A nonzero `null` raises E_POINTER (0x7DC720) before the compare: the
	// throw is caught here.
	long raised = 0;
	try {
		(void)ComHolder::Is_Null(&held, 1);
	} catch (ComSupport::ComError const & error) {
		raised = error.Result;
	}
	Check("holder: a nonzero null raises E_POINTER", raised == ComSupport::PointerError);
}

int deletedObjects = 0;
void * deletedObject = nullptr;

int Count_Delete(void * object)
{
	++deletedObjects;
	deletedObject = object;
	return 1;
}

int surfacesGone = 0;

struct CountedSurface : BSurface
{
	CountedSurface() : BSurface(4, 2) {}
	~CountedSurface() override { ++surfacesGone; }
};

void TestDIBSection()
{
	auto const oldDelete = Platform::DeleteObjectHandler;
	Platform::DeleteObjectHandler = &Count_Delete;
	{
		DIBSectionClass empty;
	}
	Check("DIB: nothing to let go", deletedObjects == 0 && surfacesGone == 0);
	{
		DIBSectionClass dib;
		dib.Info = ::operator new(0x42C);
		dib.Bitmap = reinterpret_cast<void *>(0x5150);
		dib.View = new CountedSurface;
	}
	Check("DIB: the section deleted", deletedObjects == 1 && deletedObject == reinterpret_cast<void *>(0x5150));
	Check("DIB: the surface deleted", surfacesGone == 1);
	Platform::DeleteObjectHandler = oldDelete;
}

UnitTypeClass * Unit(int cost)
{
	auto * const type = new UnitTypeClass; // kept: types announce their end to the rules
	type->Cost = cost;
	return type;
}

void TestDropship()
{
	std::unique_ptr<ScenarioClass> const scenario(new ScenarioClass());
	ScenarioClass * const savedScenario = ScenarioClass::Instance;
	ScenarioClass::Instance = scenario.get();
	UnitTypeClass * const a = Unit(100);
	UnitTypeClass * const b = Unit(200);
	UnitTypeClass * const c = Unit(5000);

	// An empty allowance: the search is skipped.
	DropshipStruct lone;
	lone.Count = 1;
	lone.Types[0] = a;
	lone.TotalCost = 100;
	Check("remove: no allowance", lone.Remove_Type(0) && lone.Count == 0 && lone.TotalCost == 0 && lone.Types[0] == nullptr);
	Check("remove: none left", !lone.Remove_Type(0));

	// The allowance: B unlimited, A unlimited, A at most 3, C at most 2.
	scenario->AllowableUnits.AddItem(b);
	scenario->AllowableUnits.AddItem(a);
	scenario->AllowableUnits.AddItem(a);
	scenario->AllowableUnits.AddItem(c);
	int const maximums[4] = {-1, -1, 3, 2};
	int const counts[4] = {0, 0, 5, 7};
	for (int i = 0; i < 4; ++i) {
		scenario->AllowableUnitMaximums.AddItem(maximums[i]);
		scenario->DropshipUnitCounts.AddItem(counts[i]);
	}
	auto const countsAre = [&](int c0, int c1, int c2, int c3) {
		DynamicVectorClass<int> const & n = scenario->DropshipUnitCounts;
		return n.Items[0] == c0 && n.Items[1] == c1 && n.Items[2] == c2 && n.Items[3] == c3;
	};

	DropshipStruct ship;
	ship.unknown_C = 1;
	ship.Count = 4;
	ship.Types[0] = a;
	ship.Types[1] = b;
	ship.Types[2] = c;
	ship.Types[3] = a;
	ship.Types[4] = nullptr;
	ship.TotalCost = 5400;
	Check("remove: a negative index", !ship.Remove_Type(-1) && ship.Count == 4);
	Check("remove: past the count", !ship.Remove_Type(4) && ship.Count == 4 && ship.TotalCost == 5400);
	Check("remove: B, unlimited, nothing given back", ship.Remove_Type(1) && ship.Count == 3 && ship.TotalCost == 5200
		&& ship.Types[0] == a && ship.Types[1] == c && ship.Types[2] == a && ship.Types[3] == nullptr
		&& countsAre(0, 0, 5, 7));
	Check("remove: A, the limited entry given back", ship.Remove_Type(0) && ship.Count == 2 && ship.TotalCost == 5100
		&& ship.Types[0] == c && ship.Types[1] == a && ship.Types[2] == nullptr && countsAre(0, 0, 4, 7));
	ship.TotalCost = 9999;
	ship.Clear();
	Check("clear: every type given back", countsAre(0, 0, 3, 6));
	Check("clear: emptied", ship.Count == 0 && ship.TotalCost == 0 && ship.unknown_C == 0 && ship.Types[0] == nullptr
		&& ship.Types[1] == nullptr);

	// A full ship: the last slot cleared.
	DropshipStruct full;
	full.Count = 5;
	UnitTypeClass * const five[5] = {b, b, b, b, b};
	for (int i = 0; i < 5; ++i) {
		full.Types[i] = five[i];
	}
	full.TotalCost = 1000;
	Check("remove: from a full ship", full.Remove_Type(2) && full.Count == 4 && full.TotalCost == 800
		&& full.Types[3] == b && full.Types[4] == nullptr);
	// An index past the fifth slot: the executable reads past Types; FIX
	// DropshipRemoveBound refuses it.
	if constexpr (Fixes::Enabled) {
		full.Count = 7;
		Check("remove: past the fifth slot (fix)", !full.Remove_Type(5) && full.Count == 7 && full.TotalCost == 800);
	}

	ScenarioClass::Instance = savedScenario;
}

void TestEntryCRC()
{
	UnitTypeClass * const type = Unit(1);
	type->UniqueID = 0x1234;
	TaskForceEntryStruct entry{3, type};
	CRCEngine crc;
	entry.ComputeCRC(crc);
	Check("entry CRC: amount, kind, id", crc() == 0x46337594u);
	TaskForceEntryStruct none{3, nullptr};
	CRCEngine alone;
	none.ComputeCRC(alone);
	Check("entry CRC: no type, the amount alone", alone() == 0x33F170F2u);
}

void TestByteVector()
{
	VectorClass<unsigned char> one(4);
	VectorClass<unsigned char> two(4);
	unsigned char const bytes[4] = {7, 2, 9, 2};
	for (int i = 0; i < 4; ++i) {
		one.Items[i] = bytes[i];
		two.Items[i] = bytes[i];
	}
	Check("bytes: equal", one == two);
	two.Items[3] = 3;
	Check("bytes: one differs", !(one == two));
	VectorClass<unsigned char> shorter(3);
	for (int i = 0; i < 3; ++i) {
		shorter.Items[i] = bytes[i];
	}
	Check("bytes: another capacity", !(one == shorter));
	Check("bytes: the first 2", one.FindItemIndex(2) == 1);
	Check("bytes: none", one.FindItemIndex(5) == -1);
	Check("bytes: the index of an item", one.GetItemIndex(&one.Items[2]) == 2);
	Check("bytes: an item", one.GetItem(2) == 9);
	unsigned char * const old = one.Items;
	Check("bytes: grown", one.SetCapacity(6) && one.Capacity == 6 && one.Items != old && one.IsAllocated
		&& one.Items[0] == 7 && one.Items[3] == 2);
	unsigned char external[2] = {0, 0};
	Check("bytes: onto the caller's", one.SetCapacity(2, external) && one.Items == external && !one.IsAllocated
		&& external[0] == 7 && external[1] == 2);
}

} // namespace

int main()
{
	TestConnections();
	TestHolder();
	TestDIBSection();
	TestDropship();
	TestEntryCRC();
	TestByteVector();
	if (failures != 0) {
		std::printf("%d failures\n", failures);
		return 1;
	}
	std::printf("w24a_a_lower: all passed\n");
	return 0;
}
