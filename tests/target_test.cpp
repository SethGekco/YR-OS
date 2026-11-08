// VERIFIES 0x6E6AB0 (TargetClass::TargetClass). Expected values worked out
// by hand from the pseudocode.
#include "target/targetclass.h"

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

class FakeCell : public CellClass
{
public:
	explicit FakeCell(short x, short y) { MapCoords = CellStruct{x, y}; }
	AbstractType WhatAmI() const override { return AbstractType::Cell; }
	int Fetch_ID() const override { return -999; }  // must not be used for cells
};

class FakeObject : public AbstractClass
{
public:
	explicit FakeObject(int id) : ID(id) {}
	AbstractType WhatAmI() const override { return static_cast<AbstractType>(15); }  // Infantry
	int Fetch_ID() const override { return ID; }
	int ID;
};

} // namespace

int main()
{
	Check("5 bytes", sizeof(TargetClass) == 5);

	TargetClass none(nullptr);
	Check("null target", none.m_ID == 0 && none.m_RTTI == 0);

	FakeCell cell(12, 34);
	TargetClass c(&cell);
	Check("cell kind", c.m_RTTI == 11);
	Check("cell id X + 1000 Y", c.m_ID == 12 + 34 * 1000);

	FakeCell negative(-3, 5);
	TargetClass n(&negative);
	Check("cell X is signed", n.m_ID == 4997);

	FakeCell farCell(200, -1);
	TargetClass f(&farCell);
	Check("cell Y is signed", f.m_ID == 200 - 1000);

	FakeObject object(777);
	TargetClass o(&object);
	Check("object kind", o.m_RTTI == 52);
	Check("object id", o.m_ID == 777);

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
