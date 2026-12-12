// VERIFIES 0x5F3900 (ObjectClass::ObjectClass), VERIFIES 0x5F5F40
// (GetHeight), VERIFIES 0x5F5230
// (PointerExpired), VERIFIES 0x5F6690 (IsDead), VERIFIES 0x5F6DA0
// (AnimPointerExpired), VERIFIES 0x5F4260 (InWhichLayer), VERIFIES 0x5F6940
// (SetLocation), VERIFIES 0x5F6C30 (CanBeSelected), VERIFIES 0x5F6C70
// (CanBeSelectedNow), VERIFIES 0x5F5930 (DiscoveredBy), VERIFIES 0x5F6C80
// (GetDockCoords), VERIFIES 0x5F65D0 (DrawAgain), VERIFIES 0x5B3A50 (DrawIt),
// VERIFIES 0x5F61F0 (SortsBefore), VERIFIES 0x5F6220 (SortsAfter), VERIFIES
// 0x5F6790 (AverageLocation), VERIFIES 0x5F6960 (GetCell), VERIFIES 0x5F6BC0
// (GetTechnoType), VERIFIES 0x5F42B0 (CanBeRepaired), VERIFIES 0x5F4310
// (Reveal), VERIFIES 0x5F43E0 (GetCurrentMission), VERIFIES 0x5F5F30 (GetZ),
// VERIFIES 0x426430 (IsDisguisedAs), VERIFIES 0x41BE70 (GetDisguiseHouse) and
// the constant slots VERIFIES 0x5F4240, VERIFIES 0x5F4250, VERIFIES 0x5F42A0,
// VERIFIES 0x5F42C0, VERIFIES 0x5F42D0, VERIFIES 0x5F42E0, VERIFIES 0x5F42F0,
// VERIFIES 0x5F4300, VERIFIES 0x5F4320, VERIFIES 0x5F4330, VERIFIES 0x5F4340,
// VERIFIES 0x5F4350, VERIFIES 0x5F4360, VERIFIES 0x5F4370, VERIFIES 0x5F4380,
// VERIFIES 0x5F4390, VERIFIES 0x5F43A0, VERIFIES 0x5F43B0, VERIFIES 0x5F43C0,
// VERIFIES 0x5F43D0, VERIFIES 0x5F43F0, VERIFIES 0x5F4400, VERIFIES 0x5F6B50.
// Expected values worked out by hand from the pseudocode.
#include "fakes.h"

#include "game/globals.h"
#include "map/mapclass.h"
#include "object/pointerexpirednotification.h"
#include "rules/rulesclass.h"
#include "runtime/fixes.h"
#include "trigger/tagclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <vector>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

class SortedObject : public FakeObject
{
public:
	int GetYSort() const override { return Key; }
	int Key = 0;
};

} // namespace

int main()
{
	// The constructor.
	int const before = PointerExpiredNotification::NotifyInvalidObject.Array.Count;
	int const beforeType = PointerExpiredNotification::NotifyInvalidType.Array.Count;
	int const beforeTag = PointerExpiredNotification::NotifyInvalidTag.Array.Count;
	int const beforeOther = PointerExpiredNotification::NotifyInvalid_A8E360.Array.Count;
	FakeObject o;
	Check("ctor: full health, estimated too", o.Health == 255 && o.EstimatedHealth == 255);
	Check("ctor: in limbo, alive, visible, not on the map", o.InLimbo && o.IsAlive && o.IsVisible && !o.IsOnMap);
	Check("ctor: unknown_78 is 1, the rest zero", o.unknown_78 == 1 && o.unknown_7C == 0 && o.unknown_24 == 0 && o.unknown_28 == 0 && o.FallRate == 0);
	Check("ctor: no custom sound (-1), no bomb, no tag, no parachute",
		o.CustomSound == -1 && o.AttachedBomb == nullptr && o.AttachedTag == nullptr && o.Parachute == nullptr && !o.HasParachute);
	Check("ctor: at the origin, no layer, not in logic", o.Location == CoordStruct{0, 0, 0} && o.LastLayer == Layer::None && !o.IsInLogic);
	Check("ctor: flagged as an object", (o.AbstractFlags & static_cast<unsigned char>(AbstractFlag::Object)) != 0);
	Check("ctor: the AbstractClass part", o.UniqueID == -1 && o.RefCount == 0);
	Check("ctor: registered in the four expiry lists",
		PointerExpiredNotification::NotifyInvalidObject.Array.Count == before + 1
		&& PointerExpiredNotification::NotifyInvalidType.Array.Count == beforeType + 1
		&& PointerExpiredNotification::NotifyInvalidTag.Array.Count == beforeTag + 1
		&& PointerExpiredNotification::NotifyInvalid_A8E360.Array.Count == beforeOther + 1);
	Check("ctor: the last entry of each list is the object",
		PointerExpiredNotification::NotifyInvalidObject.Array.Items[before] == &o
		&& PointerExpiredNotification::NotifyInvalidTag.Array.Items[beforeTag] == &o);
	Check("IsDead is the complement of IsAlive", !o.IsDead());
	o.IsAlive = false;
	Check("IsDead when not alive", o.IsDead());

	// PointerExpired.
	TagClass tag;
	tag.InstanceCount = 3;
	FakeObject next;
	FakeObject afterNext;
	FakeAnim parachute;
	o.AttachedTag = &tag;
	o.NextObject = &next;
	next.NextObject = &afterNext;
	o.Parachute = &parachute;
	o.PointerExpired(&afterNext, true);
	Check("an unrelated object changes nothing", o.AttachedTag == &tag && o.NextObject == &next && o.Parachute == &parachute && tag.InstanceCount == 3);
	o.PointerExpired(&next, false);
	Check("the next object is only unlinked when removed", o.NextObject == &next);
	o.PointerExpired(&next, true);
	Check("the next object is unlinked", o.NextObject == &afterNext);
	o.PointerExpired(&tag, false);
	Check("the tag is dropped and loses an instance", o.AttachedTag == nullptr && tag.InstanceCount == 2);
	o.PointerExpired(&parachute, true);
	Check("the parachute is forgotten", o.Parachute == nullptr);
	o.Parachute = &parachute;
	FakeAnim otherAnim;
	o.AnimPointerExpired(&otherAnim);
	Check("AnimPointerExpired of another anim", o.Parachute == &parachute);
	o.AnimPointerExpired(&parachute);
	Check("AnimPointerExpired of the parachute", o.Parachute == nullptr);

	// InWhichLayer.
	RulesClass rules;
	RulesClass::Instance = &rules;
	rules.JumpjetCruiseHeight = 250;
	Unsorted::LevelHeight = 104;
	FakeObject flyer;
	flyer.Height = 300;
	Check("InWhichLayer: off the map is Ground", flyer.InWhichLayer() == Layer::Ground);
	flyer.IsOnMap = true;
	Check("InWhichLayer: high up is Top", flyer.InWhichLayer() == Layer::Top);
	flyer.Height = 249;
	Check("InWhichLayer: below the cruise height is Air", flyer.InWhichLayer() == Layer::Air);
	flyer.Height = 250;
	Check("InWhichLayer: the cruise height itself is Top", flyer.InWhichLayer() == Layer::Top);
	flyer.Height = 207;
	Check("InWhichLayer: under two levels is Ground", flyer.InWhichLayer() == Layer::Ground);

	// SetLocation, GetZ, GetDockCoords, GetCell.
	flyer.SetLocation(CoordStruct{1000, 2000, 30});
	Check("SetLocation", flyer.Location == CoordStruct{1000, 2000, 30} && flyer.GetZ() == 30);
	CoordStruct dock;
	Check("GetDockCoords is the position", flyer.GetDockCoords(&dock, nullptr) == &dock && dock == CoordStruct{1000, 2000, 30});
	std::vector<CellClass *> cells(0x40000, nullptr);
	MapClass::Instance.Cells.Items = cells.data();
	MapClass::Instance.Cells.Capacity = static_cast<int>(cells.size());
	CellClass cell;
	cells[7 * 512 + 3] = &cell;
	Check("GetCell finds the cell under the position", flyer.GetCell() == &cell);
	flyer.SetLocation(CoordStruct{9 * 256, 9 * 256, 0});
	Check("GetCell off the allocated cells is InvalidCell", flyer.GetCell() == &MapClass::InvalidCell
		&& MapClass::InvalidCell.MapCoords == CellStruct{9, 9});

	// GetHeight through the ObjectClass body (the fake's own override is
	// bypassed): the position over the cell's floor, less the bridge.
	Unsorted::BridgeHeight = 4 * 104;
	cell.Level = 1;
	flyer.SetLocation(CoordStruct{3 * 256 + 5, 7 * 256 + 9, 300});
	Check("GetHeight over a level-1 cell", flyer.ObjectClass::GetHeight() == 300 - 104);
	flyer.OnBridge = true;
	Check("GetHeight on a bridge takes the bridge height off", flyer.ObjectClass::GetHeight() == 300 - 104 - 416);
	flyer.OnBridge = false;
	flyer.SetLocation(CoordStruct{9 * 256, 9 * 256, 50});
	MapClass::InvalidCell.Level = 0;
	Check("GetHeight off the map is over InvalidCell's floor", flyer.ObjectClass::GetHeight() == 50);
	cell.Level = 0;

	// CanBeSelected.
	UnitTypeClass type;
	type.Selectable = true;
	FakeObject selectable;
	selectable.TypePtr = &type;
	HouseClass::CurrentPlayer = nullptr;
	Check("CanBeSelected follows the type", selectable.CanBeSelected() && selectable.CanBeSelectedNow());
	type.Selectable = false;
	Check("CanBeSelected: not selectable type", !selectable.CanBeSelected() && !selectable.CanBeSelectedNow());
	Check("IsDisguisedAs is false, GetDisguiseHouse null", !selectable.IsDisguisedAs(nullptr) && selectable.GetDisguiseHouse(true) == nullptr);

	// DiscoveredBy.
	HouseClass house;
	Check("DiscoveredBy a house", o.DiscoveredBy(&house));
	Check("DiscoveredBy nothing", !o.DiscoveredBy(nullptr));

	// Draw slots do nothing (and do not crash).
	Point2D const point{1, 2};
	RectangleStruct const rect{0, 0, 10, 10};
	o.DrawIt(&point, &rect);
	o.DrawAgain(point, rect);

	// Sorting.
	SortedObject a;
	SortedObject b;
	a.Key = 10;
	b.Key = 20;
	Check("SortsBefore", a.SortsBefore(&b) && !b.SortsBefore(&a) && !a.SortsBefore(&a));
	Check("SortsAfter", b.SortsAfter(&a) && !a.SortsAfter(&b) && !a.SortsAfter(&a));

	// AverageLocation.
	FakeObject p1;
	FakeObject p2;
	FakeObject p3;
	p1.Location = CoordStruct{100, 200, 300};
	p2.Location = CoordStruct{101, 201, 301};
	p3.Location = CoordStruct{105, -10, 2};
	DynamicVectorClass<ObjectClass *> group;
	group.AddItem(&p1);
	group.AddItem(&p2);
	group.AddItem(&p3);
	CoordStruct average;
	Check("AverageLocation truncates", ObjectClass::AverageLocation(&average, group) == &average
		&& average == CoordStruct{102, 130, 201});
	if constexpr (Fixes::Enabled) {
		// (The executable divides by the count of 0.)
		DynamicVectorClass<ObjectClass *> none;
		ObjectClass::AverageLocation(&average, none);
		Check("AverageLocation of nothing (fix)", average == CoordStruct{0, 0, 0});
	}

	// The constant slots.
	Check("GetTechnoType null, CanBeRepaired false, GetCurrentMission none",
		o.GetTechnoType() == nullptr && !o.CanBeRepaired() && o.GetCurrentMission() == Mission::None);
	Check("MouseOver* answer no action", o.MouseOverCell(nullptr, false, false) == 0 && o.MouseOverObject(nullptr, false) == 0);
	Check("GetTypeOwners is every bit", o.GetTypeOwners() == 0x7FFFFFFFu);
	Check("CanBeSold, IsActive, IsControllable false", !o.CanBeSold() && !o.IsActive() && !o.IsControllable());
	Check("KickOutUnit fails", o.KickOutUnit(nullptr, CellStruct{0, 0}) == 0);
	Check("clicks do nothing", !o.CellClickedAction(0, nullptr, nullptr, false) && !o.ObjectClickedAction(0, nullptr, false));
	Check("IsCloseEnough3D false, GetWeaponRange 0", !o.IsCloseEnough3D(nullptr, 0) && o.GetWeaponRange(0) == 0);
	Check("Ignite false, GetPointsValue 0", !o.Ignite() && o.GetPointsValue() == 0);
	o.Reveal();
	o.RegisterDestruction(nullptr);
	o.RegisterKill(nullptr);
	o.Undiscover();
	o.See(0, 0);
	o.Flash(5);
	o.Scatter(CoordStruct{0, 0, 0}, false, false);
	o.Extinguish();
	o.SetRepairState(1);
	o.Sell(-1);
	o.AssignPlanningPath(0, 0);

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
