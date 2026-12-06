// AbstractClass's own entries of its vtable (0x7E1F50) that every class
// without an override shares, called by their qualified names. Expected
// values by hand from the disassembly:
// - IsDead (slot 17): `mov al, 1; ret`, true.
// - Init (slot 9) and Update (slot 23): a lone `ret`, nothing written.
// - PointerExpired (slot 10): `ret 8`, nothing written.
// - GetOwningHouseIndex (slot 14): `or eax, -1; ret`, -1.
// - GetDestination (slot 19, `ret 8`) and GetCenterCoords (slot 22,
//   `ret 4`): slot 18 (GetCoords, +0x48) asked once into a local of their
//   own, its three words copied into the caller's result, which is
//   answered; GetDestination does not look at its second argument.
#include "abstract/abstractclass.h"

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

// An object with AbstractClass's slots, slot 18 recorded: it answers
// `Where`, writing it into the pointer it was given (when not the
// result, so the copy shows) and answering that pointer.
class Thing : public AbstractClass
{
public:
	AbstractType WhatAmI() const override { return AbstractType::Abstract; }
	CoordStruct * GetCoords(CoordStruct * coords) const override
	{
		++Asked;
		LastAsked = coords;
		*coords = Where;
		return coords;
	}
	CoordStruct Where{0, 0, 0};
	mutable int Asked = 0;
	mutable CoordStruct * LastAsked = nullptr;
};

// The object's bytes before and after a call: nothing written.
struct Snapshot
{
	explicit Snapshot(Thing const & thing) : Of(thing) { std::memcpy(Bytes, &thing, sizeof(Thing)); }
	bool Unchanged() const { return std::memcmp(Bytes, &Of, sizeof(Thing)) == 0; }
	Thing const & Of;
	unsigned char Bytes[sizeof(Thing)];
};

void Prepare(Thing & thing)
{
	thing.UniqueID = 0x1234;
	thing.AbstractFlags = 0x5A;
	thing.RefCount = 3;
	thing.Dirty = true;
}

bool Same(CoordStruct const & a, int x, int y, int z)
{
	return a.X == x && a.Y == y && a.Z == z;
}

} // namespace

int main()
{
	Thing thing;
	Prepare(thing);
	Thing other;

	// VERIFIES 0x410440
	{
		Snapshot const before(thing);
		Check("IsDead: true", thing.AbstractClass::IsDead());
		Check("IsDead: nothing written", before.Unchanged());
	}
	// VERIFIES 0x410470
	{
		Snapshot const before(thing);
		thing.AbstractClass::Init();
		Check("Init: nothing written", before.Unchanged() && thing.Asked == 0);
	}
	// VERIFIES 0x410480
	{
		Snapshot const before(thing);
		Snapshot const otherBefore(other);
		thing.AbstractClass::PointerExpired(&other, true);
		thing.AbstractClass::PointerExpired(&thing, false);
		thing.AbstractClass::PointerExpired(nullptr, true);
		Check("PointerExpired: nothing written", before.Unchanged() && otherBefore.Unchanged());
	}
	// VERIFIES 0x410490
	{
		Snapshot const before(thing);
		Check("GetOwningHouseIndex: -1", thing.AbstractClass::GetOwningHouseIndex() == -1);
		Check("GetOwningHouseIndex: nothing written", before.Unchanged());
	}
	// VERIFIES 0x410570
	{
		Snapshot const before(thing);
		thing.AbstractClass::Update();
		Check("Update: nothing written", before.Unchanged() && thing.Asked == 0);
	}
	// VERIFIES 0x4104F0
	{
		thing.Where = CoordStruct{1000, -2000, 345};
		thing.Asked = 0;
		CoordStruct result{-1, -1, -1};
		CoordStruct * const answer = thing.AbstractClass::GetDestination(&result, nullptr);
		Check("GetDestination: answers the result", answer == &result);
		Check("GetDestination: the coordinates of slot 18", Same(result, 1000, -2000, 345));
		Check("GetDestination: slot 18 asked once, into a local", thing.Asked == 1 && thing.LastAsked != &result
			&& thing.LastAsked != nullptr);
		// The second argument is not looked at (a bogus pointer stands
		// for any techno).
		thing.Where = CoordStruct{7, 8, 9};
		CoordStruct again{0, 0, 0};
		thing.AbstractClass::GetDestination(&again, reinterpret_cast<TechnoClass *>(&other));
		Check("GetDestination: the asker does not matter", Same(again, 7, 8, 9) && thing.Asked == 2);
		// Through the vtable: the object's own slot 18.
		AbstractClass const & base = thing;
		CoordStruct third{0, 0, 0};
		Check("GetDestination: through the vtable", base.GetDestination(&third, nullptr) == &third
			&& Same(third, 7, 8, 9));
	}
	// VERIFIES 0x410540
	{
		thing.Where = CoordStruct{-50, 60, -70};
		thing.Asked = 0;
		CoordStruct result{1, 1, 1};
		CoordStruct * const answer = thing.AbstractClass::GetCenterCoords(&result);
		Check("GetCenterCoords: answers the result", answer == &result);
		Check("GetCenterCoords: the coordinates of slot 18", Same(result, -50, 60, -70));
		Check("GetCenterCoords: slot 18 asked once, into a local", thing.Asked == 1 && thing.LastAsked != &result
			&& thing.LastAsked != nullptr);
		// AbstractClass's own slot 18 answers (0, 0, 0).
		struct Bare : AbstractClass
		{
			AbstractType WhatAmI() const override { return AbstractType::Abstract; }
		} bare;
		CoordStruct zero{5, 5, 5};
		Check("GetCenterCoords: AbstractClass's own GetCoords", bare.AbstractClass::GetCenterCoords(&zero) == &zero
			&& Same(zero, 0, 0, 0));
	}

	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
