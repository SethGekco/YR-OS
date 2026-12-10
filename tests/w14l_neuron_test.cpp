// VERIFIES 0x43A350
// VERIFIES 0x43A9C0
// VERIFIES 0x43A9A0
// VERIFIES 0x43A9B0
// VERIFIES 0x43A500
// VERIFIES 0x43A540
// VERIFIES 0x43A5B0
// VERIFIES 0x43A5D0
// VERIFIES 0x43A600
// NeuronClass and BrainClass (wave 14b, lower range). Expected values by
// hand from the disassembly: the constructor's fields and lists, the
// destructor's removals, the kind and size, the class id, the save image
// (0x38 bytes) and its load, the checksum (the base's values and the frames
// since the timer started; AbstractClass's part asked again as the twin),
// and the brain's destructor deleting every neuron it lists.
#include "w12n_common.h"

#include "neuron/neuronclass.h"
#include "object/pointerexpirednotification.h"
#include "runtime/crc.h"
#include "swizzle/swizzlemanagerclass.h"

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

struct FalseStream : ByteStream
{
	long OPENYR_SYSTEM_CALL Write(void const * buffer, unsigned long count, unsigned long * written) override
	{
		ByteStream::Write(buffer, count, written);
		return 1;
	}
};

bool In(PointerExpiredNotification & list, AbstractClass * object)
{
	return list.Array.FindItemIndex(object) != -1;
}

void * Fake(unsigned id)
{
	return reinterpret_cast<void *>(static_cast<std::uintptr_t>(id));
}

int deleted = 0;

struct Counted : NeuronClass
{
	~Counted() override { ++deleted; }
};

void TestNeuron()
{
	Unsorted::CurrentFrame = 120;
	int const teams = PointerExpiredNotification::NotifyInvalidTeam.Array.Count;
	int const types = PointerExpiredNotification::NotifyInvalidType.Array.Count;
	NeuronClass * const neuron = new NeuronClass;
	Check("made: three null pointers, the timer started now", neuron->unknown_ptr_24 == nullptr
		&& neuron->unknown_ptr_28 == nullptr && neuron->unknown_ptr_2C == nullptr
		&& neuron->unknown_timer_30.StartTime == 120);
	Check("made: in both lists", In(PointerExpiredNotification::NotifyInvalidTeam, neuron)
		&& In(PointerExpiredNotification::NotifyInvalidType, neuron)
		&& PointerExpiredNotification::NotifyInvalidTeam.Array.Count == teams + 1
		&& PointerExpiredNotification::NotifyInvalidType.Array.Count == types + 1);
	Check("kind 0x3C, size 0x38", neuron->NeuronClass::WhatAmI() == AbstractType::Neuron
		&& static_cast<int>(AbstractType::Neuron) == 0x3C && neuron->NeuronClass::Size() == 0x38);

	ClassID id{};
	Check("class id", neuron->NeuronClass::GetClassID(&id) == 0
		&& SameId(id, 0x241AB316, 0x4CF5, 0x11D2, {0xBC, 0x26, 0x00, 0x10, 0x4B, 0x8F, 0xB0, 0x4D}));
	Check("class id: null", static_cast<unsigned>(neuron->NeuronClass::GetClassID(nullptr)) == 0x80004003u);

	// The checksum: the base's, then 200 - 120 frames.
	Unsorted::CurrentFrame = 200;
	neuron->UniqueID = 31;
	CRCEngine got;
	neuron->NeuronClass::ComputeCRC(got);
	CRCEngine expected;
	neuron->AbstractClass::ComputeCRC(expected);
	expected(80);
	Check("crc: the base, then the frames since the start", got() == expected());
	CRCEngine other;
	neuron->unknown_timer_30.StartTime = 150;
	neuron->NeuronClass::ComputeCRC(other);
	Check("crc: the start counts", other() != got());

	// Save and load.
	neuron->unknown_ptr_24 = Fake(0x5100);
	neuron->unknown_ptr_28 = Fake(0x5200);
	neuron->unknown_ptr_2C = Fake(0x5300);
	neuron->unknown_timer_30.StartTime = 77;
	neuron->unknown_timer_30.Clock = 5;
	neuron->unknown_timer_30.TimeLeft = 9;
	ByteStream stream;
	long const saved = neuron->NeuronClass::Save(&stream, 1);
	Check("save: 0, the address and the 0x38-byte image", saved == 0 && stream.Bytes.size() == 4 + 0x38);
	if (stream.Bytes.size() == 4 + 0x38) {
		Check("save: the fields at their offsets", stream.Word(4 + 0x24) == 0x5100 && stream.Word(4 + 0x28) == 0x5200
			&& stream.Word(4 + 0x2C) == 0x5300 && stream.Word(4 + 0x30) == 77 && stream.Word(4 + 0x34) == 5);
	}
	FalseStream falsely;
	CheckIs("save: S_FALSE answered 0", neuron->NeuronClass::Save(&falsely, 0), 0);

	NeuronClass back;
	back.unknown_timer_30.TimeLeft = 3;
	long const loaded = back.NeuronClass::Load(&stream);
	Check("load: 0, the timer back (TimeLeft not in the image)", loaded == 0 && back.unknown_timer_30.StartTime == 77
		&& back.unknown_timer_30.Clock == 5 && back.unknown_timer_30.TimeLeft == 3);
	static int first;
	static int second;
	static int third;
	SwizzleManagerClass::Instance.Here_I_Am(0x5100, &first);
	SwizzleManagerClass::Instance.Here_I_Am(0x5200, &second);
	SwizzleManagerClass::Instance.Here_I_Am(0x5300, &third);
	SwizzleManagerClass::Instance.Reset();
	Check("load: the three pointers resolved", back.unknown_ptr_24 == &first && back.unknown_ptr_28 == &second
		&& back.unknown_ptr_2C == &third);
	NeuronClass empty;
	FailingStream nothing;
	long const failed = empty.NeuronClass::Load(&nothing);
	Check("load: a failed read, its answer", static_cast<unsigned>(failed) == 0x80004005u);
	ClearSwizzles();
	SwizzleManagerClass::Instance.Reset();

	delete neuron;
	Check("deleted: out of both lists, the others kept", !In(PointerExpiredNotification::NotifyInvalidTeam, neuron)
		&& !In(PointerExpiredNotification::NotifyInvalidType, neuron)
		&& In(PointerExpiredNotification::NotifyInvalidType, &back) && In(PointerExpiredNotification::NotifyInvalidTeam, &empty)
		&& PointerExpiredNotification::NotifyInvalidTeam.Array.Count == teams + 2);
	back.unknown_ptr_24 = back.unknown_ptr_28 = back.unknown_ptr_2C = nullptr;
}

void TestBrain()
{
	int const types = PointerExpiredNotification::NotifyInvalidType.Array.Count;
	deleted = 0;
	{
		BrainClass brain;
		Counted * const a = new Counted;
		Counted * const b = new Counted;
		brain.Neurons.AddItem(a);
		brain.Neurons.AddItem(nullptr);
		brain.Neurons.AddItem(b);
		Check("brain: two neurons listed", PointerExpiredNotification::NotifyInvalidType.Array.Count == types + 2);
	}
	Check("brain gone: both neurons deleted, out of the lists", deleted == 2
		&& PointerExpiredNotification::NotifyInvalidType.Array.Count == types);
	// An empty brain and one with only a null entry: nothing deleted.
	deleted = 0;
	{
		BrainClass empty;
		BrainClass holes;
		holes.Neurons.AddItem(nullptr);
	}
	Check("empty brains: nothing deleted", deleted == 0);
}

} // namespace

int main()
{
	static World theWorld;
	RulesClass::Instance = &theWorld.Rules;
	TestNeuron();
	TestBrain();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
