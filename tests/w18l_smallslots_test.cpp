// Small entries of the lower range (wave 18): AbstractClass's entries
// through the IRTTITypeInfo interface at +0x04 (AddRef, Release, What_Am_I)
// and CellClass's own What_Am_I; the deleting destructors of CDFileClass,
// CCFileClass and BufferIOFileClass; Buffer's assignment and reset.
//
// Expected values by hand from the disassembly. The interface entries are
// plain methods here (one object stands for both pointers). A deleting
// destructor is the destructor's body and operator delete: a subclass
// counts the destructors run when the file is deleted through its
// RawFileClass pointer.
// VERIFIES 0x4105F0
// VERIFIES 0x410600
// VERIFIES 0x410210
// VERIFIES 0x487E50
// VERIFIES 0x401950
// VERIFIES 0x4019A0
// VERIFIES 0x432610
// VERIFIES 0x43AE10
// VERIFIES 0x43AE80
#include "w12n_common.h"

#include "cell/cellclass.h"
#include "file/bufferiofileclass.h"
#include "file/ccfileclass.h"
#include "file/cdfileclass.h"
#include "map/mapclass.h"
#include "runtime/buffer.h"

#include <cstdio>
#include <new>

using namespace W12n;

namespace {

int destroyed = 0;

struct CountedCD : CDFileClass
{
	CountedCD() : CDFileClass("COUNTED.CD") {}
	~CountedCD() override { ++destroyed; }
};

struct CountedCC : CCFileClass
{
	CountedCC() : CCFileClass("COUNTED.CC") {}
	~CountedCC() override { ++destroyed; }
};

struct CountedIO : BufferIOFileClass
{
	~CountedIO() override { ++destroyed; }
};

void TestInterface()
{
	FakeObject building(AbstractType::Building);
	CheckIs("AddRef through the interface: 1", static_cast<long long>(building.AddRef()), 1);
	CheckIs("Release through the interface: 1", static_cast<long long>(building.Release()), 1);
	Check("What_Am_I: the kind through WhatAmI", building.What_Am_I() == AbstractType::Building);
	FakeObject anim(AbstractType::Anim);
	Check("What_Am_I: another kind", anim.What_Am_I() == AbstractType::Anim);
	CellClass * const cell = MapClass::Instance.GetCellAt(CellStruct{5, 5});
	Check("a cell's What_Am_I: Cell (11)", cell->What_Am_I() == AbstractType::Cell
		&& static_cast<int>(cell->What_Am_I()) == 11);
}

void TestDeleting()
{
	destroyed = 0;
	RawFileClass * file = new CountedCD;
	delete file;
	CheckIs("CDFileClass deleted through its base: destructor run", destroyed, 1);
	file = new CountedCC;
	delete file;
	CheckIs("CCFileClass deleted through its base: destructor run", destroyed, 2);
	CountedIO * io = new CountedIO;
	// A buffer of its own goes with it.
	io->Buffer = ::operator new(64);
	io->BufferAllocated = true;
	file = io;
	delete file;
	CheckIs("BufferIOFileClass deleted through its base: destructor run", destroyed, 3);
}

void TestBuffer()
{
	char block[16];
	Buffer own(32);
	Check("own: allocated", own.IsAllocated && own.Block != nullptr && own.Size == 32);
	Buffer lent(block, 16);
	Buffer & result = (own = lent);
	Check("assignment: answers itself", &result == &own);
	Check("assignment: the other's block and size, not owned", own.Block == block && own.Size == 16 && !own.IsAllocated);
	Check("assignment: the other untouched", lent.Block == block && lent.Size == 16 && !lent.IsAllocated);
	Buffer self(8);
	void * const selfBlock = self.Block;
	self = self;
	Check("self-assignment: nothing", self.Block == selfBlock && self.Size == 8 && self.IsAllocated);
	self.Reset();
	Check("reset: freed, emptied", self.Block == nullptr && self.Size == 0 && !self.IsAllocated);
	lent.Reset();
	Check("reset of a lent block: emptied", lent.Block == nullptr && lent.Size == 0 && !lent.IsAllocated);
}

} // namespace

int main()
{
	World world;
	TestInterface();
	TestDeleting();
	TestBuffer();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w18l_smallslots: all passed\n");
	return 0;
}
