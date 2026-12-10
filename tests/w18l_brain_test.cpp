// BrainClass's list handling and save (wave 18, lower range). Expected
// values by hand from the disassembly: Clear deletes every neuron listed
// and empties the list, Reset does the same and sets the two words after
// it, Save writes the count and then each neuron's 0x38-byte image (with
// its address first, as NeuronClass::Save writes it).
// VERIFIES 0x43A670
// VERIFIES 0x43A6B0
// VERIFIES 0x43A770
#include "w12n_common.h"

#include "neuron/neuronclass.h"
#include "runtime/fixes.h"
#include "object/pointerexpirednotification.h"

#include <cstdio>

using namespace W12n;

namespace {

int deleted = 0;

struct Counted : NeuronClass
{
	~Counted() override { ++deleted; }
};

// A stream whose n-th write (from 1) fails with E_FAIL.
struct FailingWrite : ByteStream
{
	long OPENYR_SYSTEM_CALL Write(void const * buffer, unsigned long count, unsigned long * written) override
	{
		++Writes;
		if (Writes == FailAt) {
			return static_cast<long>(static_cast<int>(0x80004005u));
		}
		return ByteStream::Write(buffer, count, written);
	}
	int Writes = 0;
	int FailAt = 0;
};

void TestClear()
{
	int const types = PointerExpiredNotification::NotifyInvalidType.Array.Count;
	deleted = 0;
	BrainClass brain;
	brain.Neurons.AddItem(new Counted);
	brain.Neurons.AddItem(nullptr);
	brain.Neurons.AddItem(new Counted);
	brain.Clear();
	Check("clear: both deleted, out of the lists", deleted == 2
		&& PointerExpiredNotification::NotifyInvalidType.Array.Count == types);
	Check("clear: the list empty", brain.Neurons.Count == 0);
	// Cleared again: nothing to delete.
	brain.Clear();
	Check("clear again: nothing", deleted == 2 && brain.Neurons.Count == 0);

	// Reset: the same, then the two words.
	brain.Neurons.AddItem(new Counted);
	brain.Reset(3, 12);
	Check("reset: deleted, empty, the words", deleted == 3 && brain.Neurons.Count == 0 && brain.unknown_1C == 3
		&& brain.MaxNeurons == 12);
	brain.Reset(-1, 0);
	Check("reset, empty: only the words", deleted == 3 && brain.unknown_1C == -1 && brain.MaxNeurons == 0);
}

void TestSave()
{
	BrainClass brain;
	Counted * const a = new Counted;
	Counted * const b = new Counted;
	a->unknown_timer_30.StartTime = 11;
	b->unknown_timer_30.StartTime = 22;
	brain.Neurons.AddItem(a);
	brain.Neurons.AddItem(b);

	ByteStream stream;
	CheckIs("save: 0", brain.Save(&stream, 1), 0);
	Check("save: the count, then two images", stream.Bytes.size() == 4 + 2 * (4 + 0x38) && stream.Word(0) == 2);
	if (stream.Bytes.size() == 4 + 2 * (4 + 0x38)) {
		Check("save: the neurons in order", stream.Word(4 + 4 + 0x30) == 11 && stream.Word(4 + 4 + 0x38 + 4 + 0x30) == 22);
	}
	Check("save: null stream", static_cast<unsigned>(brain.Save(nullptr, 0)) == 0x80004003u);

	// The count's write fails: its answer, nothing more.
	FailingWrite first;
	first.FailAt = 1;
	Check("save: the count fails", static_cast<unsigned>(brain.Save(&first, 0)) == 0x80004005u && first.Writes == 1
		&& first.Bytes.empty());
	// The first neuron's save fails (its first write is the second): the
	// second neuron is not saved.
	FailingWrite second;
	second.FailAt = 2;
	Check("save: a neuron fails", static_cast<unsigned>(brain.Save(&second, 0)) == 0x80004005u && second.Writes == 2
		&& second.Bytes.size() == 4);

	// An empty brain: the count 0 only.
	BrainClass empty;
	ByteStream alone;
	CheckIs("save, empty: 0", empty.Save(&alone, 0), 0);
	Check("save, empty: the count 0", alone.Bytes.size() == 4 && alone.Word(0) == 0);
	if constexpr (Fixes::Enabled) {
		// FIX BrainSaveNullNeuron: a null entry is skipped (the executable
		// calls through it).
		brain.Neurons.AddItem(nullptr);
		ByteStream holes;
		CheckIs("save, a hole: 0", brain.Save(&holes, 0), 0);
		Check("save, a hole: three counted, two saved", holes.Word(0) == 3 && holes.Bytes.size() == 4 + 2 * (4 + 0x38));
	}
	brain.Clear();
}

} // namespace

int main()
{
	static World theWorld;
	RulesClass::Instance = &theWorld.Rules;
	TestClear();
	TestSave();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w18l_brain: all passed\n");
	return 0;
}
