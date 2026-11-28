// The wave 24d (dialogs) conversions in 0x620000-0x63FFFF that are not
// dialogs: the color scheme table's vector slots (the paths that do not
// reach the entries' comparison, which is `jmp $` in the executable and
// hangs: capacities that differ, nothing initialized, no items), the
// table's vector constructor (each key emptied, the caller's block or a
// new one), ParasiteClass::Array as the static initializer leaves it, the
// key made from two DER INTEGERs, and the prime sieve's step. Expected
// values by hand from the disassembly.
// VERIFIES 0x6288A0
// VERIFIES 0x628A70
// VERIFIES 0x628B00
// VERIFIES 0x628D80
// VERIFIES 0x629190
// VERIFIES 0x631F60
// VERIFIES 0x632C40
#include "convert/colorscheme.h"
#include "parasite/parasiteclass.h"
#include "runtime/hashstring.h"
#include "runtime/hashtable.h"
#include "runtime/pkey.h"
#include "runtime/primes.h"
#include "runtime/vectorclass.h"

#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <new>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

using Entry = HashObject<HashString, SchemeNode *>;

void TestSchemeVectors()
{
	Entry block[2];
	std::memset(static_cast<void *>(block), 'X', sizeof(block));

	// The constructor on the caller's block: each key emptied (its first
	// byte only), the block not owned.
	DynamicVectorClass<Entry> given(2, block);
	Check("ctor: the caller's block", given.Items == block && given.Capacity == 2 && given.IsInitialized
		&& !given.IsAllocated && given.Count == 0 && given.CapacityIncrement == 10);
	Check("ctor: the keys emptied, the rest kept", block[0].Key.Text[0] == 0 && block[1].Key.Text[0] == 0
		&& block[0].Key.Text[1] == 'X' && block[1].Key.Text[1] == 'X');

	// A block of its own (0x104 bytes an item in the executable), each key
	// emptied.
	DynamicVectorClass<Entry> owned(3, nullptr);
	Check("ctor: a block of its own", owned.Items != nullptr && owned.Capacity == 3 && owned.IsInitialized
		&& owned.IsAllocated && owned.Count == 0 && owned.CapacityIncrement == 10);
	Check("ctor: its keys emptied", owned.Items != nullptr && owned.Items[0].Key.Text[0] == 0
		&& owned.Items[1].Key.Text[0] == 0 && owned.Items[2].Key.Text[0] == 0);

	// No capacity: no block, initialized, not owned.
	DynamicVectorClass<Entry> none(0, nullptr);
	Check("ctor: no capacity", none.Items == nullptr && none.Capacity == 0 && none.IsInitialized && !none.IsAllocated
		&& none.Count == 0 && none.CapacityIncrement == 10);

	// operator==: capacities that differ are not equal; two empty vectors
	// are (no item compared).
	VectorClass<Entry> const & a = given;
	VectorClass<Entry> const & b = owned;
	VectorClass<Entry> const & empty = none;
	DynamicVectorClass<Entry> other(0, nullptr);
	Check("==: capacities 2 and 3, false", !(a == b) && !(b == a));
	Check("==: capacity 0 and 2, false", !(empty == a));
	Check("==: two of capacity 0, true", empty == static_cast<VectorClass<Entry> const &>(other));
	Check("==: itself at capacity 0, true", empty == empty);

	// FindItemIndex: VectorClass's answers 0 when not initialized (quirk)
	// and -1 with no capacity; DynamicVectorClass's -1 with no items.
	Entry key;
	key.Key.Text[0] = 0;
	VectorClass<Entry> & plain = owned;
	plain.IsInitialized = false;
	Check("find: not initialized, 0", plain.VectorClass<Entry>::FindItemIndex(key) == 0);
	plain.IsInitialized = true;
	Check("find: no capacity, -1", empty.VectorClass<Entry>::FindItemIndex(key) == -1);
	Check("find: dynamic, no items, -1", owned.FindItemIndex(key) == -1 && given.FindItemIndex(key) == -1);
	owned.IsInitialized = false;
	Check("find: dynamic, not initialized, no items, -1", owned.FindItemIndex(key) == -1);
	owned.IsInitialized = true;
}

void TestParasiteArray()
{
	DynamicVectorClass<ParasiteClass *> const & array = ParasiteClass::Array;
	Check("parasites: empty, initialized, not owned", array.Items == nullptr && array.Capacity == 0
		&& array.IsInitialized && !array.IsAllocated);
	Check("parasites: no items, a growth of 10", array.Count == 0 && array.CapacityIncrement == 10);
}

bool Words(unsigned char const * number, std::initializer_list<unsigned int> low)
{
	unsigned int words[0x40];
	std::memcpy(words, number, sizeof(words));
	std::size_t i = 0;
	for (unsigned int const word : low) {
		if (words[i++] != word) {
			return false;
		}
	}
	for (; i < 0x40; ++i) {
		if (words[i] != 0) {
			return false;
		}
	}
	return true;
}

void TestKey()
{
	alignas(PKey) unsigned char raw[sizeof(PKey)];
	std::memset(raw, 0x5A, sizeof(raw));
	// 65,537 and 0x3B9C1AEBB (34 bits): the precision 33.
	unsigned char const exponent[] = {2, 3, 1, 0, 1};
	unsigned char const modulus[] = {2, 5, 3, 0xB9, 0xC1, 0xAE, 0xBB};
	PKey * const key = new (raw) PKey(exponent, modulus);
	Check("key: the modulus over a zeroed number", Words(key->Modulus, {0xB9C1AEBBu, 3}));
	Check("key: the exponent over a zeroed number", Words(key->Exponent, {0x10001}));
	Check("key: the precision the modulus's bits less one", key->BitPrecision == 33);
	key->~PKey();

	// Texts that are not INTEGERs leave both numbers zero; the precision
	// is then -1.
	std::memset(raw, 0x5A, sizeof(raw));
	unsigned char const bad[] = {3, 1, 1};
	PKey * const zero = new (raw) PKey(bad, bad);
	Check("key: not INTEGERs, both zero, precision -1", Words(zero->Modulus, {}) && Words(zero->Exponent, {})
		&& zero->BitPrecision == -1);
	zero->~PKey();

	// The exponent and the modulus from their own arguments (the exponent
	// first on the stack).
	unsigned char const small[] = {2, 1, 7};
	PKey swapped(modulus, small);
	Check("key: the arguments' order", Words(swapped.Modulus, {7}) && Words(swapped.Exponent, {0xB9C1AEBBu, 3})
		&& swapped.BitPrecision == 2);
}

void TestSieve()
{
	int const count = Primes::Count();
	unsigned short const * const primes = Primes::Table();
	auto * const sieve = new PrimeSieve;

	// Every residue one short of its prime: one step makes them all 0.
	for (int i = 0; i < count; ++i) {
		sieve->Residues[i] = static_cast<unsigned short>(primes[i] - 1);
	}
	sieve->Divisible = false;
	sieve->Advance(1);
	bool zeros = true;
	for (int i = 0; i < count; ++i) {
		zeros = zeros && sieve->Residues[i] == 0;
	}
	Check("sieve: all divisible", sieve->Divisible && zeros);

	// All 0, a step of 1: none 0, the flag cleared.
	sieve->Divisible = true;
	sieve->Advance(1);
	bool ones = true;
	for (int i = 0; i < count; ++i) {
		ones = ones && sieve->Residues[i] == 1;
	}
	Check("sieve: none divisible, the flag cleared", !sieve->Divisible && ones);

	// One residue 0 in the middle: the flag stays set past it.
	for (int i = 0; i < count; ++i) {
		sieve->Residues[i] = 0;
	}
	sieve->Residues[5] = static_cast<unsigned short>(primes[5] - 1);
	sieve->Advance(1);
	Check("sieve: one divisible, the flag kept to the end", sieve->Divisible && sieve->Residues[5] == 0
		&& sieve->Residues[4] == 1 && sieve->Residues[count - 1] == 1);

	// Several subtractions, and the 16-bit wrap: 5 by 2 is 1; 0xFFFF + 2
	// is 1.
	for (int i = 0; i < count; ++i) {
		sieve->Residues[i] = 1;
	}
	sieve->Residues[0] = 5;
	sieve->Residues[count - 1] = 0xFFFF;
	sieve->Advance(0);
	Check("sieve: step 0, 5 by 2 is 1", sieve->Residues[0] == 1 && !sieve->Divisible);
	Check("sieve: step 0, 0xFFFF by the last prime", sieve->Residues[count - 1] == 0xFFFF % primes[count - 1]);
	sieve->Residues[count - 1] = 0xFFFF;
	sieve->Residues[0] = 1;
	sieve->Advance(2);
	Check("sieve: the 16-bit wrap", sieve->Residues[count - 1] == 1 && sieve->Residues[0] == 1
		&& sieve->Residues[1] == 0 && sieve->Divisible);
	delete sieve;
}

} // namespace

int main()
{
	TestParasiteArray();
	TestSchemeVectors();
	TestKey();
	TestSieve();
	if (failures != 0) {
		std::printf("%d failures\n", failures);
		return 1;
	}
	std::printf("all passed\n");
	return 0;
}
