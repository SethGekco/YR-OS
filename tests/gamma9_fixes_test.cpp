// Library Gamma 9 (Ares 0.D): the bug fixes. Tunnel_Nowhere,
// Promote_Occupant, Dock_Distance, Skips_Ambient, Drop_Facing,
// Restore_Cargo and Sort_Layer. Bars_Enemy and the hooks (the tunnel's
// Move_To, the occupant's score, FindCloserDockBuilding, UnitClass's
// IsCellOccupied, the railgun, Drop_Off_Cargo, LayerClass::Sort) are
// checked by the code review.

#include "w10a_world.h"
#include "fakes.h"

#include "facing/facingclass.h"
#include "library/gamma9.h"
#include "library/library.h"
#include "unittype/unittypeclass.h"

#include <climits>
#include <cstdio>

using namespace W10a;

namespace {

class Sorted : public FakeObject
{
public:
	int Key = 0;
	int GetYSort() const override { return Key; }
};

void TestFixes()
{
	Library::Clear();
	Library::Select(Library::Id::Gamma8);
	Check("gamma8: a zero destination dug toward", !Library::Gamma9::Tunnel_Nowhere(CoordStruct{0, 0, 0}));
	Check("gamma8: AmbientDamage=0 hits", !Library::Gamma9::Skips_Ambient(0));
	Check("gamma8: the stock distance", Library::Gamma9::Dock_Distance(nullptr, nullptr, -5) == -5);
	Check("gamma8: dropped facing north", Library::Gamma9::Drop_Facing(nullptr, 0) == 0);
	Sorted a;
	Check("gamma8: the bubble pass", !Library::Gamma9::Sort_Layer(nullptr, 0));

	Library::Clear();
	Library::Select(Library::Id::Gamma9);
	Check("gamma9: a zero destination ignored", Library::Gamma9::Tunnel_Nowhere(CoordStruct{0, 0, 0}));
	Check("gamma9: a real one taken", !Library::Gamma9::Tunnel_Nowhere(CoordStruct{256, 0, 0}));
	Check("gamma9: AmbientDamage=0 skipped", Library::Gamma9::Skips_Ambient(0) && !Library::Gamma9::Skips_Ambient(5));

	// The occupant's rank taken at once.
	FakeInfantry occupant;
	occupant.CurrentRanking = 2;
	occupant.Veterancy.SetElite(true);
	Library::Gamma9::Promote_Occupant(&occupant);
	Check("gamma9: an elite occupant ranked at once", occupant.CurrentRanking == 0);

	// Far docks: saturated, not wrapped.
	FakeUnit near;
	FakeUnit far;
	near.Location = CoordStruct{0, 0, 0};
	far.Location = CoordStruct{60000, 0, 0};
	Check("gamma9: a far dock saturates", Library::Gamma9::Dock_Distance(&near, &far, -5) == INT_MAX);
	far.Location = CoordStruct{300, 400, 0};
	Check("gamma9: a near dock exact", Library::Gamma9::Dock_Distance(&near, &far, -5) == 250000);

	// The cargo faces the carryall's way, with its own rate of turn.
	FakeAircraft carryall;
	DirStruct east;
	east.Raw = 0x4000;
	carryall.PrimaryFacing.SetCurrent(east);
	Check("gamma9: dropped facing the carryall's way", Library::Gamma9::Drop_Facing(&carryall, 0) == 64);
	UnitTypeClass & tankType = *new UnitTypeClass("G9FTANK"); // kept
	tankType.ROT = 7;
	FakeUnit cargo;
	cargo.Type = &tankType;
	cargo.PrimaryFacing.SetROT(20);
	cargo.SecondaryFacing.SetROT(20);
	Library::Gamma9::Restore_Cargo(&cargo);
	FacingClass own(7);
	own.SetROT(7);
	Check("gamma9: its own rate of turn again", cargo.PrimaryFacing.ROT.Raw == own.ROT.Raw
		&& cargo.SecondaryFacing.ROT.Raw == own.ROT.Raw);
	cargo.Type = nullptr;

	// A full sort, equal keys in their order.
	Sorted b;
	Sorted c;
	Sorted d;
	a.Key = 30;
	b.Key = 10;
	c.Key = 20;
	d.Key = 10;
	ObjectClass * items[] = {&a, &b, &c, &d};
	Check("gamma9: sorted in one go", Library::Gamma9::Sort_Layer(items, 4));
	Check("gamma9: by key, stable", items[0] == &b && items[1] == &d && items[2] == &c && items[3] == &a);
	Library::Clear();
}

} // namespace

int main()
{
	static World world;
	world.Reset();
	TestFixes();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
