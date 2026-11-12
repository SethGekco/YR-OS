// RulesClass's destructor (wave 12b, upper range).
// VERIFIES 0x667A30
//
// Expected values by hand. The program's operator new and delete are
// replaced to count the blocks alive (as w8u_vectors_test does): the
// destructor must free the storage every list owns, and only that.
#include "rules/rulesclass.h"

#include <cstdio>
#include <cstdlib>
#include <new>

namespace {

long blocksAlive = 0;
int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

} // namespace

void * operator new(std::size_t size)
{
	void * const block = std::malloc(size != 0 ? size : 1);
	if (block == nullptr) {
		std::abort();
	}
	++blocksAlive;
	return block;
}

void * operator new(std::size_t size, std::nothrow_t const &) noexcept
{
	void * const block = std::malloc(size != 0 ? size : 1);
	if (block != nullptr) {
		++blocksAlive;
	}
	return block;
}

void operator delete(void * block) noexcept
{
	if (block != nullptr) {
		--blocksAlive;
		std::free(block);
	}
}

void operator delete(void * block, std::size_t) noexcept
{
	operator delete(block);
}

int main()
{
	long const before = blocksAlive;
	RulesClass * const rules = new RulesClass;
	Check("one block for the rules", blocksAlive == before + 1);

	// Lists at both ends of the object and in between, the ones declared
	// for the destructor among them: each owns its storage after a first
	// item.
	rules->BarrelDebris.AddItem(nullptr);                 // +0x58, the last one destroyed
	rules->RadarEventDurations.AddItem(30);               // +0x474
	rules->ExplosiveVoxelDebris.AddItem(nullptr);         // +0x600
	rules->SecretBuildings.AddItem(nullptr);              // +0xD38
	rules->AISuperDefenseProbability.AddItem(50);         // +0xEC4
	rules->DefaultMirageDisguises.AddItem(nullptr);       // +0xFF8
	rules->TeamDelays.AddItem(900);                       // +0x1158
	rules->AIIonCannonTempleValue.AddItem(7);             // +0x12E4
	rules->FillEarliestTeamProbability.AddItem(100);      // +0x13F0, the first one destroyed
	// The five per-difficulty lists declared by wave 13a.
	rules->AlliedBaseDefenseCounts.AddItem(1);            // +0xD80
	rules->SovietBaseDefenseCounts.AddItem(1);            // +0xD9C
	rules->ThirdBaseDefenseCounts.AddItem(1);             // +0xDB8
	rules->AISlaveMinerNumber.AddItem(2);                 // +0x133C
	rules->AIExtraRefineries.AddItem(1);                  // +0x1374
	Check("fourteen lists with storage of their own", blocksAlive == before + 15);

	// Storage the caller lends is not freed.
	int lent[4] = {};
	rules->CreditTicks.SetCapacity(4, lent);
	rules->CreditTicks.AddItem(1);
	Check("lent storage: no block", blocksAlive == before + 15);

	delete rules;
	Check("the destructor freed every list's storage and nothing else", blocksAlive == before);
	Check("lent storage untouched", lent[0] == 1);

	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
