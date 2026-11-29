// VERIFIES 0x5F6B60 (ObjectClass::IsOnFloor), VERIFIES 0x5F6B90 (IsInAir),
// VERIFIES 0x5F6C10 (IsSurfaced), VERIFIES 0x41BEA0 (GetMapCoords),
// VERIFIES 0x5F5B50 (AttachTrigger), VERIFIES 0x5F5B4C (ReplaceTag) and
// VERIFIES 0x5F6CD0 (IsCrushable). Expected values worked out by hand from
// the pseudocode (LevelHeight is 104, so two levels are 208).
#include "fakes.h"

#include "game/globals.h"
#include "trigger/tagclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include "w12a_typerules.h"

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

} // namespace

int main()
{
	RulesToTheEnd(); // unit types die announcing themselves to the rules (0x748190)
	// Heights.
	FakeObject thing(AbstractType::Unit);
	thing.Height = 100;
	Check("off the map: neither", !thing.IsOnFloor() && !thing.IsInAir());
	thing.IsOnMap = true;
	Check("low: on the floor", thing.IsOnFloor() && !thing.IsInAir());
	thing.Height = 207;
	Check("just under two levels: still on the floor", thing.IsOnFloor() && !thing.IsInAir());
	thing.Height = 208;
	Check("two levels: in the air", !thing.IsOnFloor() && thing.IsInAir());
	thing.Height = -20;
	Check("twenty leptons under: not surfaced", !thing.IsSurfaced());
	thing.Height = -19;
	Check("nineteen under: surfaced", thing.IsSurfaced());
	thing.IsOnMap = false;
	thing.Height = 500;
	Check("off the map: not in the air either", !thing.IsInAir());
	// AbstractClass's own answers.
	Check("AbstractClass: never", !thing.AbstractClass::IsOnFloor() && !thing.AbstractClass::IsInAir());

	// GetMapCoords: leptons over 256, toward zero.
	CellStruct cell;
	thing.Location = CoordStruct{7 * 256 + 255, 9 * 256 + 1, 500};
	Check("GetMapCoords", thing.GetMapCoords(&cell) == &cell && cell.X == 7 && cell.Y == 9);
	thing.Location = CoordStruct{-1, -257, 0};
	thing.GetMapCoords(&cell);
	Check("GetMapCoords of negatives rounds toward zero", cell.X == 0 && cell.Y == -1);
	thing.Location = CoordStruct{-256, 0x7FFF00, 0};
	thing.GetMapCoords(&cell);
	Check("GetMapCoords at the edges", cell.X == -1 && cell.Y == static_cast<short>(0x7FFF));

	// Tags.
	TagClass a;
	TagClass b;
	Check("attach: true", thing.AttachTrigger(&a) && thing.AttachedTag == &a && a.InstanceCount == 1);
	Check("attach another: the old one loses an instance", thing.AttachTrigger(&b) && thing.AttachedTag == &b
		&& a.InstanceCount == 0 && b.InstanceCount == 1);
	Check("attach null: false, detached", !thing.AttachTrigger(nullptr) && thing.AttachedTag == nullptr && b.InstanceCount == 0);
	Check("ReplaceTag is the same body", thing.ReplaceTag(&a) && thing.AttachedTag == &a && a.InstanceCount == 1);
	Check("detach again", !thing.ReplaceTag(nullptr) && a.InstanceCount == 0);

	// IsCrushable.
	HouseClass crusherHouse;
	HouseClass victimHouse;
	crusherHouse.ArrayIndex = 0;
	victimHouse.ArrayIndex = 1;
	UnitTypeClass crusherType;
	UnitTypeClass victimType;
	FakeTechno crusher(AbstractType::Unit);
	crusher.Owner = &crusherHouse;
	crusher.TypePtr = &crusherType;
	FakeTechno victim(AbstractType::Infantry);
	victim.Owner = &victimHouse;
	victim.TypePtr = &victimType;
	victim.AbstractFlags = static_cast<unsigned char>(AbstractFlag::Techno) | static_cast<unsigned char>(AbstractFlag::Object);

	Check("nothing crushes a plain infantry", !victim.IsCrushable(&crusher));
	crusherType.OmniCrusher = true;
	Check("an omni crusher does", victim.IsCrushable(&crusher));
	victimType.OmniCrushResistant = true;
	Check("unless the victim resists", !victim.IsCrushable(&crusher));
	victimType.Crushable = true;
	Check("a Crushable type is crushed by anything", victim.IsCrushable(&crusher));
	crusherType.OmniCrusher = false;
	Check("by a plain crusher too", victim.IsCrushable(&crusher));
	victim.Uncrushable = true;
	Check("not while Uncrushable", !victim.IsCrushable(&crusher));
	victim.Uncrushable = false;
	crusherHouse.Allies = 1u << 1;
	Check("not an ally's", !victim.IsCrushable(&crusher));
	crusherType.OmniCrusher = true;
	victimType.OmniCrushResistant = false;
	Check("not an ally's, omni or not", !victim.IsCrushable(&crusher));
	crusherHouse.Allies = 0;
	victim.IronCurtainTimer.StartTime = -1;
	victim.IronCurtainTimer.TimeLeft = 10;
	Check("not under the iron curtain", !victim.IsCrushable(&crusher));
	victim.IronCurtainTimer.TimeLeft = 0;
	Check("crushable again", victim.IsCrushable(&crusher));
	victimType.Crushable = false;
	victim.Kind = AbstractType::Building;
	Check("an omni crusher spares buildings", !victim.IsCrushable(&crusher));
	victimType.Crushable = true;
	Check("a Crushable building is crushed", victim.IsCrushable(&crusher));
	victim.Kind = AbstractType::Infantry;
	victim.AbstractFlags = static_cast<unsigned char>(AbstractFlag::Object);
	Check("a non-techno is never crushed", !victim.IsCrushable(&crusher));
	victim.AbstractFlags |= static_cast<unsigned char>(AbstractFlag::Techno);
	if constexpr (Fixes::Enabled) {
		// The executable reads the null crusher's owner here (a fault);
		// only the fix answers (FIX CrushableNoCrusher).
		Check("no crusher: the Crushable test alone", victim.IsCrushable(nullptr));
	}
	victimType.Crushable = false;
	Check("no crusher, not Crushable", !victim.IsCrushable(nullptr));

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
