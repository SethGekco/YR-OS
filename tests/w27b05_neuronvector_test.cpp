// The seven slot bodies the executable holds for VectorClass<NeuronClass *>
// (vtable 0x7E3E54; wave 27, batch b05), called by their qualified names
// (each sits in the vtable only). Expected values by hand from the
// disassembly:
// - 0x43AB20, GetItem (slot 6): the word at Items + index * 4, unchecked.
// - 0x43AB30, operator== (slot 1): false for different Capacity; else
//   every one of the Capacity items compared as words, false at the first
//   difference, true after the last (true at once for a Capacity of 0 or
//   less). Nothing else is read.
// - 0x43AB70, SetCapacity (slot 2): a capacity of 0 calls slot 3 (+0x0C)
//   and answers true, nothing else touched. Otherwise IsInitialized
//   (+0x0C) 0; the caller's block, or operator new of capacity * 4 bytes
//   when none is given; IsInitialized 1 (also when the block is null);
//   false for a null block, nothing else changed. Else, when Items is
//   not null, the first min(capacity, Capacity) items copied into the
//   block and the old storage freed (operator delete) when IsAllocated
//   (+0x0D); then Items the block, Capacity the capacity, IsAllocated
//   whether no block was given; true.
// - 0x43AC20, Clear (slot 3): Items freed and nulled when it is not null
//   and IsAllocated; then IsAllocated 0 and Capacity 0. IsInitialized is
//   not touched; a caller's block stays in Items.
// - 0x43AC50, FindItemIndex (slot 4): 0 when IsInitialized is 0; else the
//   index of the first of the Capacity items equal to the given word, or
//   -1.
// - 0x43AC90, GetItemIndex (slot 5): 0 when IsInitialized is 0; else the
//   byte distance from Items shifted right by 2 (for a pointer in the
//   storage, the element index).
// - 0x43ACB0, the deleting destructor (slot 0): the storage freed when
//   Items is not null and IsAllocated, then the object when the flag's
//   bit 0 is set.
// The element size is 8 here (a 64-bit build): blocks are asked for
// capacity * sizeof(NeuronClass *). The neurons are made-up addresses that
// are never followed. The allocator is replaced to record what is asked,
// refused and freed.
#include "neuron/neuronclass.h"
#include "runtime/vectorclass.h"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <new>

namespace {

bool recording = false;
bool refuse = false;
std::size_t asked[8];
int askedCount = 0;
void * freed[8];
int freedCount = 0;

} // namespace

void * operator new(std::size_t size)
{
	void * const block = std::malloc(size != 0 ? size : 1);
	if (block == nullptr) {
		std::abort();
	}
	return block;
}

void * operator new(std::size_t size, std::nothrow_t const &) noexcept
{
	if (recording && askedCount < 8) {
		asked[askedCount++] = size;
	}
	if (refuse) {
		return nullptr;
	}
	return std::malloc(size != 0 ? size : 1);
}

void operator delete(void * block) noexcept
{
	if (recording && freedCount < 8) {
		freed[freedCount++] = block; // a null call is recorded too
	}
	std::free(block);
}

void operator delete(void * block, std::size_t) noexcept
{
	operator delete(block);
}

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

using Neurons = VectorClass<NeuronClass *>;
constexpr std::size_t Word = sizeof(NeuronClass *);

NeuronClass * Neuron(int n)
{
	return reinterpret_cast<NeuronClass *>(static_cast<std::uintptr_t>(0x1000 + n * 0x10));
}

void Record()
{
	askedCount = 0;
	freedCount = 0;
	recording = true;
}

void StopRecording()
{
	recording = false;
}

// Slot 3 as SetCapacity sees it: VectorClass's own Clear, counted.
struct CountingNeurons : Neurons
{
	using Neurons::Neurons;
	void Clear() override
	{
		++Clears;
		Neurons::Clear();
	}
	int Clears = 0;
};

// VERIFIES 0x43AB20
void TestGetItem()
{
	NeuronClass * buffer[5] = {Neuron(0), Neuron(1), Neuron(2), Neuron(3), Neuron(4)};
	Neurons neurons(2, buffer + 1);
	Check("GetItem: item 0", neurons.Neurons::GetItem(0) == Neuron(1));
	Check("GetItem: item 1", neurons.Neurons::GetItem(1) == Neuron(2));
	// Unchecked both ways: past the capacity and before the storage.
	Check("GetItem: past the capacity", neurons.Neurons::GetItem(3) == Neuron(4));
	Check("GetItem: index -1", neurons.Neurons::GetItem(-1) == Neuron(0));
	neurons.IsInitialized = false;
	Check("GetItem: the flag not looked at", neurons.Neurons::GetItem(1) == Neuron(2));
	neurons.Items = nullptr;
}

// VERIFIES 0x43AB30
void TestEquality()
{
	NeuronClass * left[4] = {Neuron(0), Neuron(1), Neuron(2), Neuron(7)};
	NeuronClass * right[4] = {Neuron(0), Neuron(1), Neuron(2), Neuron(8)};
	Neurons a(3, left);
	Neurons b(3, right);
	Check("==: three equal items, the fourth past the capacity", a.Neurons::operator==(b) && b.Neurons::operator==(a));
	Check("==: with itself", a.Neurons::operator==(a));
	right[2] = Neuron(9);
	Check("==: the last item differs", !a.Neurons::operator==(b));
	right[2] = Neuron(2);
	right[0] = nullptr;
	Check("==: the first item differs", !a.Neurons::operator==(b));
	right[0] = Neuron(0);
	b.Capacity = 4;
	Check("==: different capacities", !a.Neurons::operator==(b) && !b.Neurons::operator==(a));
	b.Capacity = 2;
	Check("==: a shorter equal prefix is still a different capacity", !a.Neurons::operator==(b));
	b.Capacity = 3;
	b.IsInitialized = false;
	b.IsAllocated = true;
	Check("==: the flags not looked at", a.Neurons::operator==(b));
	b.IsAllocated = false;
	a.Capacity = 0;
	b.Capacity = 0;
	right[0] = Neuron(5);
	Check("==: capacity 0, different storage", a.Neurons::operator==(b));
	a.Capacity = -2;
	b.Capacity = -2;
	Check("==: a negative capacity compares nothing", a.Neurons::operator==(b));
	a.Items = nullptr;
	b.Items = nullptr;
	a.Capacity = 0;
	b.Capacity = 0;
}

// VERIFIES 0x43AB70
void TestSetCapacity()
{
	{
		// 0: slot 3, true, nothing else.
		CountingNeurons neurons(3, nullptr);
		NeuronClass ** const items = neurons.Items;
		neurons.IsInitialized = false;
		Record();
		bool const ok = neurons.Neurons::SetCapacity(0, nullptr);
		StopRecording();
		Check("0: true", ok);
		Check("0: slot 3 once", neurons.Clears == 1);
		Check("0: Clear's work (the block freed)", freedCount == 1 && freed[0] == items && neurons.Items == nullptr
			&& neurons.Capacity == 0 && !neurons.IsAllocated);
		Check("0: nothing asked, IsInitialized left off", askedCount == 0 && !neurons.IsInitialized);
	}
	{
		// A fresh vector: one block of its own.
		CountingNeurons neurons;
		neurons.IsInitialized = false;
		Record();
		bool const ok = neurons.Neurons::SetCapacity(4, nullptr);
		StopRecording();
		Check("4, empty: true, one block of 4 words", ok && askedCount == 1 && asked[0] == 4 * Word);
		Check("4, empty: the block owned", neurons.Items != nullptr && neurons.Capacity == 4 && neurons.IsAllocated);
		Check("4, empty: IsInitialized on", neurons.IsInitialized);
		Check("4, empty: nothing freed, slot 3 not called", freedCount == 0 && neurons.Clears == 0);
	}
	{
		// Growing owned storage: the items move, the old block goes.
		Neurons neurons(3, nullptr);
		for (int i = 0; i < 3; ++i) {
			neurons.Items[i] = Neuron(i);
		}
		NeuronClass ** const old = neurons.Items;
		Record();
		bool const ok = neurons.Neurons::SetCapacity(5, nullptr);
		StopRecording();
		Check("3 to 5: true, 5 words asked", ok && askedCount == 1 && asked[0] == 5 * Word);
		Check("3 to 5: the three items copied", neurons.Items != old && neurons.Items[0] == Neuron(0)
			&& neurons.Items[1] == Neuron(1) && neurons.Items[2] == Neuron(2));
		Check("3 to 5: the old block freed once", freedCount == 1 && freed[0] == old);
		Check("3 to 5: the new block owned", neurons.Capacity == 5 && neurons.IsAllocated && neurons.IsInitialized);
	}
	{
		// Shrinking into a caller's block: min(new, old) items, the rest of
		// the block untouched.
		Neurons neurons(5, nullptr);
		for (int i = 0; i < 5; ++i) {
			neurons.Items[i] = Neuron(i);
		}
		NeuronClass ** const old = neurons.Items;
		NeuronClass * block[3] = {Neuron(20), Neuron(21), Neuron(22)};
		Record();
		bool const ok = neurons.Neurons::SetCapacity(2, block);
		StopRecording();
		Check("5 to 2 in a block: true, nothing asked", ok && askedCount == 0);
		Check("5 to 2 in a block: two items copied", block[0] == Neuron(0) && block[1] == Neuron(1));
		Check("5 to 2 in a block: the block's third word untouched", block[2] == Neuron(22));
		Check("5 to 2 in a block: the old storage freed", freedCount == 1 && freed[0] == old);
		Check("5 to 2 in a block: the block taken, not owned", neurons.Items == block && neurons.Capacity == 2
			&& !neurons.IsAllocated);
		neurons.Items = nullptr;
	}
	{
		// Growing from a caller's block into a caller's block: the old
		// capacity bounds the copy; the old block is not freed.
		NeuronClass * first[2] = {Neuron(1), Neuron(2)};
		NeuronClass * second[4] = {Neuron(30), Neuron(31), Neuron(32), Neuron(33)};
		Neurons neurons(2, first);
		Record();
		bool const ok = neurons.Neurons::SetCapacity(4, second);
		StopRecording();
		Check("2 to 4, lent to lent: true", ok && askedCount == 0);
		Check("2 to 4, lent to lent: two items copied, the rest untouched", second[0] == Neuron(1)
			&& second[1] == Neuron(2) && second[2] == Neuron(32) && second[3] == Neuron(33));
		Check("2 to 4, lent to lent: nothing freed", freedCount == 0);
		Check("2 to 4, lent to lent: the new block, not owned", neurons.Items == second && neurons.Capacity == 4
			&& !neurons.IsAllocated);
		// From the caller's block to one of its own.
		Record();
		bool const grown = neurons.Neurons::SetCapacity(6, nullptr);
		StopRecording();
		Check("4 to 6, lent to owned: four items copied", grown && neurons.Items != second
			&& neurons.Items[0] == Neuron(1) && neurons.Items[3] == Neuron(33));
		Check("4 to 6, lent to owned: the lent block not freed", freedCount == 0 && neurons.IsAllocated
			&& neurons.Capacity == 6);
	}
	{
		// A caller's block left in Items by Clear, with Capacity 0: nothing
		// is read from it nor freed.
		NeuronClass * lent[2] = {Neuron(1), Neuron(2)};
		Neurons neurons(2, lent);
		neurons.Neurons::Clear();
		NeuronClass * block[2] = {Neuron(40), Neuron(41)};
		Record();
		bool const ok = neurons.Neurons::SetCapacity(2, block);
		StopRecording();
		Check("after Clear: nothing copied from the stale block", ok && block[0] == Neuron(40)
			&& block[1] == Neuron(41));
		Check("after Clear: nothing freed", freedCount == 0 && neurons.Items == block && neurons.Capacity == 2);
		neurons.Items = nullptr;
	}
	{
		// Null Items with a capacity (a refused constructor): no copy.
		NeuronClass * block[2] = {Neuron(50), Neuron(51)};
		Neurons neurons;
		neurons.Capacity = 3;
		Record();
		bool const ok = neurons.Neurons::SetCapacity(2, block);
		StopRecording();
		Check("null Items: the block untouched and taken", ok && block[0] == Neuron(50) && neurons.Items == block
			&& neurons.Capacity == 2 && freedCount == 0);
		neurons.Items = nullptr;
	}
	{
		// A negative capacity with a block: no copy, the old storage freed.
		Neurons neurons(2, nullptr);
		neurons.Items[0] = Neuron(1);
		NeuronClass ** const old = neurons.Items;
		NeuronClass * block[1] = {Neuron(60)};
		Record();
		bool const ok = neurons.Neurons::SetCapacity(-1, block);
		StopRecording();
		Check("-1 with a block: nothing copied", ok && block[0] == Neuron(60));
		Check("-1 with a block: old freed, block taken with capacity -1", freedCount == 1 && freed[0] == old
			&& neurons.Items == block && neurons.Capacity == -1 && !neurons.IsAllocated);
		neurons.Items = nullptr;
		neurons.Capacity = 0;
	}
	{
		// No memory: false, IsInitialized on (quirk), nothing else.
		Neurons neurons(3, nullptr);
		neurons.Items[0] = Neuron(1);
		NeuronClass ** const old = neurons.Items;
		neurons.IsInitialized = false;
		Record();
		refuse = true;
		bool const ok = neurons.Neurons::SetCapacity(6, nullptr);
		refuse = false;
		StopRecording();
		Check("refused: false, 6 words asked", !ok && askedCount == 1 && asked[0] == 6 * Word);
		Check("refused: IsInitialized turned on", neurons.IsInitialized);
		Check("refused: the storage kept", neurons.Items == old && neurons.Capacity == 3 && neurons.IsAllocated
			&& neurons.Items[0] == Neuron(1) && freedCount == 0);
	}
}

// VERIFIES 0x43AC20
void TestClear()
{
	{
		Neurons neurons(3, nullptr);
		NeuronClass ** const items = neurons.Items;
		neurons.IsInitialized = false;
		Record();
		neurons.Neurons::Clear();
		StopRecording();
		Check("Clear, owned: the block freed once", freedCount == 1 && freed[0] == items);
		Check("Clear, owned: Items null, no capacity, not owned", neurons.Items == nullptr && neurons.Capacity == 0
			&& !neurons.IsAllocated);
		Check("Clear, owned: IsInitialized not touched (off)", !neurons.IsInitialized);
	}
	{
		NeuronClass * lent[2] = {Neuron(1), Neuron(2)};
		Neurons neurons(2, lent);
		Record();
		neurons.Neurons::Clear();
		StopRecording();
		Check("Clear, lent: nothing freed", freedCount == 0 && lent[0] == Neuron(1));
		Check("Clear, lent: the block stays in Items", neurons.Items == lent && neurons.Capacity == 0
			&& !neurons.IsAllocated);
		Check("Clear, lent: IsInitialized not touched (on)", neurons.IsInitialized);
		neurons.Items = nullptr;
	}
	{
		Neurons neurons;
		neurons.Capacity = 7;
		neurons.IsAllocated = true;
		Record();
		neurons.Neurons::Clear();
		StopRecording();
		Check("Clear, null Items owned: no call", freedCount == 0);
		Check("Clear, null Items owned: flags and capacity cleared", !neurons.IsAllocated && neurons.Capacity == 0);
	}
}

// VERIFIES 0x43AC50
void TestFindItemIndex()
{
	NeuronClass * buffer[5] = {Neuron(3), Neuron(1), nullptr, Neuron(1), Neuron(9)};
	Neurons neurons(4, buffer);
	Check("Find: the first", neurons.Neurons::FindItemIndex(Neuron(3)) == 0);
	Check("Find: the first of two equal", neurons.Neurons::FindItemIndex(Neuron(1)) == 1);
	Check("Find: a null item", neurons.Neurons::FindItemIndex(nullptr) == 2);
	Check("Find: past the capacity not looked at", neurons.Neurons::FindItemIndex(Neuron(9)) == -1);
	Check("Find: a stranger", neurons.Neurons::FindItemIndex(Neuron(7)) == -1);
	neurons.Capacity = 0;
	Check("Find: capacity 0", neurons.Neurons::FindItemIndex(Neuron(3)) == -1);
	neurons.Capacity = 4;
	neurons.IsInitialized = false;
	Check("Find: not initialized answers 0 for a stranger", neurons.Neurons::FindItemIndex(Neuron(7)) == 0);
	Check("Find: not initialized answers 0 for a null item", neurons.Neurons::FindItemIndex(nullptr) == 0);
	neurons.Items = nullptr;
}

// VERIFIES 0x43AC90
void TestGetItemIndex()
{
	NeuronClass * buffer[6] = {};
	Neurons neurons(4, buffer + 1);
	Check("Index: the first", neurons.Neurons::GetItemIndex(&buffer[1]) == 0);
	Check("Index: the third", neurons.Neurons::GetItemIndex(&buffer[3]) == 2);
	Check("Index: one past the end", neurons.Neurons::GetItemIndex(&buffer[5]) == 4);
	neurons.IsInitialized = false;
	Check("Index: 0 when not initialized", neurons.Neurons::GetItemIndex(&buffer[4]) == 0);
	neurons.Items = nullptr;
}

// VERIFIES 0x43ACB0
void TestDeletingDestructor()
{
	{
		Neurons * const neurons = new Neurons(3, nullptr);
		NeuronClass ** const items = neurons->Items;
		void * const self = neurons;
		Record();
		delete neurons;
		StopRecording();
		Check("delete: the storage, then the object", freedCount == 2 && freed[0] == items && freed[1] == self);
	}
	{
		NeuronClass * lent[2] = {Neuron(1), Neuron(2)};
		Neurons * const neurons = new Neurons(2, lent);
		void * const self = neurons;
		Record();
		delete neurons;
		StopRecording();
		Check("delete: a lent block is not freed", freedCount == 1 && freed[0] == self && lent[1] == Neuron(2));
	}
	{
		Neurons * const neurons = new Neurons;
		neurons->IsAllocated = true;
		void * const self = neurons;
		Record();
		delete neurons;
		StopRecording();
		Check("delete: null Items, the object alone", freedCount == 1 && freed[0] == self);
	}
	{
		// The flag's bit 0 clear: the storage only.
		alignas(Neurons) unsigned char storage[sizeof(Neurons)];
		Neurons * const neurons = new (storage) Neurons(2, nullptr);
		NeuronClass ** const items = neurons->Items;
		Record();
		neurons->~Neurons();
		StopRecording();
		Check("destroy in place: the storage alone", freedCount == 1 && freed[0] == items);
	}
}

} // namespace

int main()
{
	TestGetItem();
	TestEquality();
	TestSetCapacity();
	TestClear();
	TestFindItemIndex();
	TestGetItemIndex();
	TestDeletingDestructor();
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
