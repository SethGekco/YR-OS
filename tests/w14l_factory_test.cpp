// VERIFIES 0x4C9FB0
// VERIFIES 0x4C9B20
// VERIFIES 0x4CA430
// VERIFIES 0x4CA3C0
// VERIFIES 0x4CA270
// FactoryClass (wave 14b, lower range): the stage's rate for the product,
// one logic frame (the step and its payment), the checksum, Save and Load.
//
// Expected values by hand from the disassembly. The build time is
// TechnoClass::TimeToBuild (converted, verified by
// tests/w11a_factory_test.cpp), asked again as the twin; the money the
// owner has is HouseClass::Available_Money (converted), likewise.
#include "w10a_world.h"
#include "w12n_common.h"

#include "factory/factoryclass.h"
#include "housetype/housetypeclass.h"
#include "runtime/crc.h"
#include "runtime/fixes.h"
#include "swizzle/swizzlemanagerclass.h"
#include "unittype/unittypeclass.h"

#include <cstdint>
#include <cstdio>

using namespace W12n;

namespace {

struct FailingStream : ByteStream
{
	long OPENYR_SYSTEM_CALL Read(void *, unsigned long, unsigned long *) override
	{
		return static_cast<long>(static_cast<int>(0x80004005u));
	}
};

template<class T>
T * Fake(unsigned id)
{
	return reinterpret_cast<T *>(static_cast<std::uintptr_t>(id));
}

// Made in main (function-local statics), as tests/w11a_factory_test.cpp
// does.
HouseClass * ownerPointer = nullptr;
UnitTypeClass * unitTypePointer = nullptr;
#define owner (*ownerPointer)
#define unitType (*unitTypePointer)

void TestBuildTimeFrames()
{
	FactoryClass factory;
	CheckIs("no object: 1", factory.GetBuildTimeFrames(), 1);
	FakeUnit unit;
	unit.Type = &unitType;
	unit.Owner = &owner;
	factory.Object = &unit;
	unitType.Cost = 1000;
	int const time = unit.TimeToBuild();
	Check("a time of a few hundred frames", time > 54 && time / 54 < 255);
	CheckIs("the time over 54", factory.GetBuildTimeFrames(), time / 54);
	unitType.Cost = 1;
	CheckIs("a time under 54: 1", factory.GetBuildTimeFrames(), unit.TimeToBuild() / 54 < 1 ? 1 : -1);
	unitType.Cost = 100000;
	int const long_ = unit.TimeToBuild();
	Check("a long time", long_ / 54 > 255);
	CheckIs("over 255 steps a frame: 255", factory.GetBuildTimeFrames(), 255);
	unitType.Cost = 1000;
	factory.Object = nullptr;
}

// A line making `unit`, at `value`, rate 10, its timer run out now.
void Running(FactoryClass & factory, TechnoClass * unit, int value)
{
	factory.Object = unit;
	factory.Owner = &owner;
	factory.IsSuspended = false;
	factory.SpecialItem = -1;
	factory.Production.Value = value;
	factory.Production.Step = 1;
	factory.Production.Rate = 10;
	factory.Production.HasChanged = false;
	factory.Production.Timer.StartTime = Unsorted::CurrentFrame - 10;
	factory.Production.Timer.TimeLeft = 10;
	factory.IsDifferent = false;
	factory.OnHold = false;
}

void TestUpdate()
{
	Unsorted::CurrentFrame = 500;
	FactoryClass factory;
	FakeUnit unit;
	unit.Type = &unitType;
	unit.Owner = &owner;

	// A step: 20 of 54 to 21; 330 over the 33 steps left: 10 paid.
	Running(factory, &unit, 20);
	factory.Balance = 330;
	owner.Balance = 1000;
	factory.Update();
	Check("step: on to 21, changed, timer restarted with the rate", factory.Production.Value == 21
		&& factory.Production.HasChanged && factory.Production.Timer.StartTime == 500
		&& factory.Production.Timer.TimeLeft == 10 && factory.IsDifferent);
	Check("step: 10 paid", factory.Balance == 320 && owner.Balance == 990 && !factory.OnHold);

	// The timer still running: HasChanged cleared, nothing more.
	factory.Production.HasChanged = true;
	factory.IsDifferent = false;
	Unsorted::CurrentFrame = 505;
	factory.Update();
	Check("timer running: HasChanged cleared, no step", factory.Production.Value == 21
		&& !factory.Production.HasChanged && !factory.IsDifferent && factory.Balance == 320);
	// No rate: likewise.
	Running(factory, &unit, 21);
	factory.Production.Rate = 0;
	factory.Production.Timer.TimeLeft = 0;
	factory.Production.HasChanged = true;
	factory.Update();
	Check("no rate: HasChanged cleared, no step", factory.Production.Value == 21 && !factory.Production.HasChanged);

	// The owner short of money: on hold, the step taken back, nothing paid;
	// the change is still flagged.
	Running(factory, &unit, 20);
	factory.Balance = 330;
	owner.Balance = 9;
	CheckIs("short: the owner has 9", owner.Available_Money(), 9);
	factory.Update();
	Check("short: on hold, back to 20, nothing paid", factory.OnHold && factory.Production.Value == 20
		&& factory.Balance == 330 && owner.Balance == 9 && factory.Production.HasChanged && factory.IsDifferent);
	// Step 3, still short: one step back only.
	Running(factory, &unit, 20);
	factory.Production.Step = 3;
	factory.Update();
	CheckIs("short with step 3: 20 + 3 - 1", factory.Production.Value, 22);
	// Exactly enough: paid. 30 steps left after 24: 300 / 30 = 10.
	Running(factory, &unit, 23);
	factory.Balance = 300;
	owner.Balance = 10;
	factory.Update();
	Check("exactly enough: paid", !factory.OnHold && factory.Balance == 290 && owner.Balance == 0);

	// The last step: the whole balance, then suspended, the stage stopped
	// and the rest (none) paid.
	Running(factory, &unit, 53);
	factory.Balance = 25;
	owner.Balance = 100;
	factory.Update();
	Check("last step: 54, suspended, stopped", factory.Production.Value == 54 && factory.IsSuspended
		&& factory.Production.Rate == 0 && factory.Production.Timer.StartTime == 505
		&& factory.Production.Timer.TimeLeft == 0);
	Check("last step: the balance paid", factory.Balance == 0 && owner.Balance == 75);
	// A larger step reaching 54 with money owed past the step's share: the
	// step pays its share capped at the balance, the rest at the end.
	Running(factory, &unit, 51);
	factory.Production.Step = 3;
	factory.Balance = 40;
	owner.Balance = 100;
	factory.Update();
	Check("to 54 in one step: all 40 paid, suspended", factory.Production.Value == 54 && factory.IsSuspended
		&& factory.Balance == 0 && owner.Balance == 60);

	// Nothing to do: suspended; finished; no object and special item 0.
	Running(factory, &unit, 20);
	factory.IsSuspended = true;
	factory.Update();
	Check("suspended: nothing", factory.Production.Value == 20 && !factory.IsDifferent);
	Running(factory, &unit, 54);
	factory.Update();
	Check("finished: nothing", factory.Production.Value == 54 && !factory.IsDifferent && !factory.IsSuspended);
	Running(factory, nullptr, 20);
	factory.SpecialItem = 0;
	factory.Update();
	Check("no object, special item 0: nothing", factory.Production.Value == 20 && !factory.IsDifferent);
	// A special item (no object) steps without paying.
	Running(factory, nullptr, 20);
	factory.SpecialItem = 2;
	factory.Balance = 100;
	owner.Balance = 50;
	factory.Update();
	Check("special item: steps, pays nothing", factory.Production.Value == 21 && factory.Balance == 100
		&& owner.Balance == 50 && !factory.OnHold);
	// A special item at the full count: nothing.
	Running(factory, nullptr, 54);
	factory.SpecialItem = 2;
	factory.Update();
	Check("special item finished: nothing", !factory.IsDifferent && !factory.IsSuspended);
	// No object and the special item -1 (none): still steps (only 0 stops
	// it), paying nothing.
	Running(factory, nullptr, 20);
	factory.SpecialItem = -1;
	factory.Update();
	Check("no object, no special item: steps", factory.Production.Value == 21 && factory.IsDifferent);
	factory.Object = nullptr;
	factory.Owner = nullptr;
}

void TestCRC()
{
	FactoryClass factory;
	FakeUnit unit;
	unit.UniqueID = 0x123;
	owner.UniqueID = 0x456;
	factory.Object = &unit;
	factory.Owner = &owner;
	factory.IsSuspended = true;
	factory.IsDifferent = false;
	factory.Balance = 700;
	factory.OriginalBalance = 900;
	factory.SpecialItem = 3;
	CRCEngine got;
	factory.FactoryClass::ComputeCRC(got);
	CRCEngine expected;
	factory.AbstractClass::ComputeCRC(expected);
	expected(true);
	expected(false);
	expected(700);
	expected(900);
	expected(unit.Fetch_ID());
	expected(3);
	expected(owner.Fetch_ID());
	Check("crc: the base, the flags, the balances, the ids", got() == expected());
	factory.Production.Value = 9;
	factory.IsManual = !factory.IsManual;
	CRCEngine same;
	factory.FactoryClass::ComputeCRC(same);
	Check("crc: the stage and IsManual do not count", same() == got());
	if constexpr (Fixes::Enabled) {
		// FIX FactoryCRCNoObject: the executable reads a missing object's
		// kind and index (for its dropped log) before testing it, a fault;
		// here nothing of it is read and no id is added.
		factory.Object = nullptr;
		CRCEngine none;
		factory.FactoryClass::ComputeCRC(none);
		CRCEngine noObject;
		factory.AbstractClass::ComputeCRC(noObject);
		noObject(true);
		noObject(false);
		noObject(700);
		noObject(900);
		noObject(3);
		noObject(owner.Fetch_ID());
		Check("crc: no object, no id", none() == noObject());
	}
	factory.Object = nullptr;
	factory.Owner = nullptr;
}

void TestSaveLoad()
{
	FactoryClass factory;
	factory.Production.Value = 30;
	factory.Production.Rate = 7;
	factory.Production.Timer.StartTime = 400;
	factory.Production.Timer.TimeLeft = 5;
	factory.Object = Fake<TechnoClass>(0x1000);
	factory.Owner = Fake<HouseClass>(0x2000);
	factory.Balance = 600;
	factory.OriginalBalance = 1200;
	factory.SpecialItem = -1;
	factory.IsSuspended = true;
	factory.OnHold = true;
	factory.IsDifferent = true;
	factory.IsManual = false;
	factory.QueuedObjects.AddItem(Fake<TechnoTypeClass>(0x3000));
	factory.QueuedObjects.AddItem(Fake<TechnoTypeClass>(0x4000));
	ByteStream stream;
	long const saved = factory.FactoryClass::Save(&stream, 1);
	std::size_t const base = 4 + 0x74;
	Check("save: 0, the address, the 0x74-byte image, the count and two ids", saved == 0
		&& stream.Bytes.size() == base + 12);
	if (stream.Bytes.size() == base + 12) {
		Check("save: the image's fields", stream.Word(4 + 0x24) == 30 && stream.Word(4 + 0x38) == 7
			&& stream.Word(4 + 0x58) == 0x1000 && stream.Word(4 + 0x6C) == 0x2000 && stream.Word(4 + 0x60) == 600
			&& stream.Word(4 + 0x64) == 1200 && stream.Bytes[4 + 0x70] == 1 && stream.Bytes[4 + 0x5C] == 1
			&& stream.Word(4 + 0x50) == 2);
		Check("save: the count, then the ids", stream.Word(base) == 2 && stream.Word(base + 4) == 0x3000
			&& stream.Word(base + 8) == 0x4000);
	}

	FactoryClass back;
	back.QueuedObjects.AddItem(Fake<TechnoTypeClass>(0x9999));
	long const loaded = back.FactoryClass::Load(&stream);
	Check("load: 0", loaded == 0);
	Check("load: the fields back", back.Production.Value == 30 && back.Production.Rate == 7
		&& back.Production.Timer.StartTime == 400 && back.Production.Timer.TimeLeft == 5 && back.Balance == 600
		&& back.OriginalBalance == 1200 && back.SpecialItem == -1 && back.IsSuspended && back.OnHold
		&& back.IsDifferent && !back.IsManual);
	Check("load: the queue made afresh from the stream", back.QueuedObjects.Count == 2
		&& back.QueuedObjects.CapacityIncrement == 10);
	// The swizzle manager resolves the ids.
	FakeUnit product;
	FakeUnit order1;
	FakeUnit order2;
	HouseClass house;
	static UnitTypeClass typeA;
	static UnitTypeClass typeB;
	SwizzleManagerClass::Instance.Here_I_Am(0x1000, static_cast<TechnoClass *>(&product));
	SwizzleManagerClass::Instance.Here_I_Am(0x2000, &house);
	SwizzleManagerClass::Instance.Here_I_Am(0x3000, static_cast<TechnoTypeClass *>(&typeA));
	SwizzleManagerClass::Instance.Here_I_Am(0x4000, static_cast<TechnoTypeClass *>(&typeB));
	SwizzleManagerClass::Instance.Reset();
	Check("load: the pointers resolved", back.Object == &product && back.Owner == &house
		&& back.QueuedObjects.Count == 2 && back.QueuedObjects.Items[0] == &typeA
		&& back.QueuedObjects.Items[1] == &typeB);
	(void)order1;
	(void)order2;

	// A failed read: its answer, the fields kept.
	FactoryClass failing;
	failing.Balance = 77;
	FailingStream nothing;
	long const failed = failing.FactoryClass::Load(&nothing);
	Check("load: a failed read, its answer, nothing changed", static_cast<unsigned>(failed) == 0x80004005u
		&& failing.Balance == 77);
	// A stream that ends after the image: the count's read gives 0 bytes
	// (no failure): an empty queue.
	ByteStream shortStream;
	shortStream.Bytes.assign(stream.Bytes.begin(), stream.Bytes.begin() + static_cast<long>(base));
	FactoryClass cut;
	CheckIs("load: a stream ending after the image: 0", cut.FactoryClass::Load(&shortStream), 0);
	CheckIs("load: an empty queue", cut.QueuedObjects.Count, 0);
	ClearSwizzles();
	cut.Object = nullptr;
	cut.Owner = nullptr;

	factory.Object = nullptr;
	factory.Owner = nullptr;
	back.Object = nullptr;
	back.Owner = nullptr;
}

} // namespace

int main()
{
	static World theWorld;
	static HouseTypeClass country;
	static HouseClass house;
	static UnitTypeClass type;
	ownerPointer = &house;
	unitTypePointer = &type;
	owner.Type = &country;
	country.BuildtimeUnitsMult = 1.0f;
	unitType.BuildTimeMultiplier = 1.0f;
	RulesClass::Instance->BuildSpeed = 0.5;
	owner.PowerOutput = 100;
	owner.PowerDrain = 100;
	owner.NumWarFactories = 1;
	TestBuildTimeFrames();
	TestUpdate();
	TestCRC();
	TestSaveLoad();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
