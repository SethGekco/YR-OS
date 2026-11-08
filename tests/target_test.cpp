// VERIFIES 0x6E6AB0 (TargetClass::TargetClass) and VERIFIES 0x410220
// (AbstractClass::Fetch_ID). Expected values worked out by hand from the
// pseudocode.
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

// A cell: CellClass's own WhatAmI answers Cell; its id must not be used.
class FakeCell : public CellClass
{
public:
	explicit FakeCell(short x, short y) { MapCoords = CellStruct{x, y}; }
	int Fetch_ID() const override { return -999; }
};

class FakeObject : public AbstractClass
{
public:
	explicit FakeObject(int id) : ID(id) {}
	AbstractType WhatAmI() const override { return static_cast<AbstractType>(15); }  // Infantry
	int Fetch_ID() const override { return ID; }
	int ID;
};

// An object that keeps AbstractClass's own Fetch_ID (0x410220): UniqueID.
class PlainObject : public AbstractClass
{
public:
	explicit PlainObject(int id) { UniqueID = id; }
	AbstractType WhatAmI() const override { return AbstractType::Unit; }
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

	// AbstractClass::Fetch_ID reads UniqueID (+0x10).
	PlainObject plain(4242);
	Check("Fetch_ID is UniqueID", plain.Fetch_ID() == 4242);
	TargetClass p(&plain);
	Check("object id through UniqueID", p.m_RTTI == 52 && p.m_ID == 4242);
	plain.UniqueID = -1;
	Check("Fetch_ID of an object without an id", plain.Fetch_ID() == -1);

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
