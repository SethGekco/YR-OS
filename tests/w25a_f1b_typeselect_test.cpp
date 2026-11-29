// The type test without a caller (wave 25a, fork 1 second batch):
// Game::IsSelectableNamed, whether an object's type has an ID (strcmp, case
// counts) while the object may be selected now. Expected values by hand
// from the disassembly: the type is asked (slot 34) before the test of the
// ID, and CanBeSelectedNow (slot 79) only for a match.
// VERIFIES 0x733C60
#include "fakes.h"
#include "w12a_typerules.h"

#include "game/typeselecting.h"
#include "runtime/fixes.h"
#include "types/technotypeclass.h"

#include <cstdio>
#include <cstring>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

class PlainTechnoType : public TechnoTypeClass
{
public:
	AbstractType WhatAmI() const override { return AbstractType::Abstract; }
};

// An object whose type answers (slot 34) and selectability (slot 79) the
// test sets, each ask counted.
class Probe : public FakeObject
{
public:
	ObjectTypeClass * GetType() const override
	{
		++TypeAsks;
		return TypePtr;
	}
	bool CanBeSelectedNow() const override
	{
		++SelectAsks;
		return Selectable;
	}
	mutable int TypeAsks = 0;
	mutable int SelectAsks = 0;
	bool Selectable = true;
};

void TestNamed()
{
	PlainTechnoType type;
	std::strcpy(type.ID, "HTNK");
	Probe probe;
	probe.TypePtr = &type;

	Check("named: its ID, selectable", Game::IsSelectableNamed(&probe, "HTNK"));
	Check("named: the type asked, then selectability", probe.TypeAsks == 1 && probe.SelectAsks == 1);
	probe.Selectable = false;
	Check("named: its ID, not selectable now", !Game::IsSelectableNamed(&probe, "HTNK") && probe.SelectAsks == 2);
	probe.Selectable = true;
	// strcmp: case counts, a prefix or a longer name is another.
	Check("named: another case", !Game::IsSelectableNamed(&probe, "htnk"));
	Check("named: a prefix", !Game::IsSelectableNamed(&probe, "HTN"));
	Check("named: longer", !Game::IsSelectableNamed(&probe, "HTNKX"));
	Check("named: another", !Game::IsSelectableNamed(&probe, "MTNK"));
	Check("named: the empty name", !Game::IsSelectableNamed(&probe, ""));
	Check("named: no match, selectability not asked", probe.SelectAsks == 2 && probe.TypeAsks == 7);
	// No ID: false, the type asked all the same.
	Check("named: no ID", !Game::IsSelectableNamed(&probe, nullptr));
	Check("named: no ID, the type asked first", probe.TypeAsks == 8 && probe.SelectAsks == 2);
	// An empty type ID matches the empty name.
	type.ID[0] = 0;
	Check("named: empty ID, empty name", Game::IsSelectableNamed(&probe, "") && probe.SelectAsks == 3);
	// No type: no ID gives false without reading it.
	probe.TypePtr = nullptr;
	Check("named: no type, no ID", !Game::IsSelectableNamed(&probe, nullptr) && probe.SelectAsks == 3);
	if constexpr (Fixes::Enabled) {
		// The executable reads the ID through the null type; the fix
		// answers false.
		Check("named: no type (fix)", !Game::IsSelectableNamed(&probe, "HTNK") && probe.SelectAsks == 3);
	}
}

} // namespace

int main()
{
	RulesToTheEnd();
	TestNamed();
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
