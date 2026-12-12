// VERIFIES 0x426390 (ObjectClass::IsSelectable), VERIFIES 0x4263A0
// (VisualCharacter), VERIFIES 0x5F3E30 (GetImage), VERIFIES 0x41BDD0
// (GetTargetCoords), VERIFIES 0x41BE30 (GetExitCoords), VERIFIES 0x5F6A70
// (IsOnBridge), VERIFIES 0x426420 (IsDisguised), VERIFIES 0x41BE60
// (GetDisguise), VERIFIES 0x5F60A0 (MarkAllOccupationBits), VERIFIES
// 0x426440 (DrawBehind), VERIFIES 0x426450 (DrawExtras), VERIFIES 0x41BE80
// (DrawRadialIndicator), VERIFIES 0x426460 (IronCurtain), VERIFIES 0x426470
// (StopAirstrikeTimer), VERIFIES 0x426480 (StartAirstrikeTimer), VERIFIES
// 0x4264A0 (Destroy), VERIFIES 0x41BE90 (RestoreMission), VERIFIES 0x4264B0
// (UpdatePosition), VERIFIES 0x4264D0 (vt_entry_1B0), VERIFIES 0x5F5FA0
// (SetHeight), VERIFIES 0x4264F0 (IsWarpingIn), VERIFIES 0x426500
// (IsWarpingSomethingOut), VERIFIES 0x426510 (IsNotWarping), VERIFIES
// 0x426520 (GetRemapColour). Expected values worked out by hand from the
// pseudocode and the disassembly: the map is eight rows of flat cells, the
// level height 104, so a cell at level n has its ground at 104 * n and the
// bridge height is 416.
#include "fakes.h"

#include "cell/cellclass.h"
#include "game/globals.h"
#include "graphics/shpstruct.h"
#include "map/mapclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <vector>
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

// An object going somewhere else than where it stands, which notes when it
// was marked and how high it stood then.
class Walker : public FakeObject
{
public:
	Walker() : FakeObject(AbstractType::Terrain) {}
	CoordStruct * GetDestination(CoordStruct * result, TechnoClass * docker) const override
	{
		Docker = docker;
		*result = Where;
		if (FlipOnAsk) {
			// The flag is read again after this call.
			const_cast<Walker *>(this)->OnBridge = !OnBridge;
		}
		return result;
	}
	bool Mark(MarkType mark) override
	{
		if (Count < 4) {
			Seen[Count] = mark;
			HeightThen[Count] = Location.Z;
		}
		++Count;
		return true;
	}
	CoordStruct Where{};
	bool FlipOnAsk = false;
	mutable TechnoClass * Docker = nullptr;
	int Count = 0;
	MarkType Seen[4]{};
	int HeightThen[4]{};
};

} // namespace

int main()
{
	RulesToTheEnd(); // unit types die announcing themselves to the rules (0x748190)
	// The map: eight rows of 512 flat cells at level 0.
	std::vector<CellClass> storage(512 * 8);
	std::vector<CellClass *> cells(storage.size());
	for (std::size_t i = 0; i < storage.size(); ++i) {
		storage[i].MapCoords = CellStruct{static_cast<short>(i % 512), static_cast<short>(i / 512)};
		cells[i] = &storage[i];
	}
	MapClass::Instance.Cells.Items = cells.data();
	MapClass::Instance.Cells.Capacity = static_cast<int>(cells.size());
	auto at = [&](int x, int y) -> CellClass & { return storage[static_cast<std::size_t>(y * 512 + x)]; };
	auto middle = [](int x, int y, int z) { return CoordStruct{x * 256 + 128, y * 256 + 128, z}; };

	// The entries that answer a constant or do nothing.
	{
		FakeObject o(AbstractType::Terrain);
		Check("IsSelectable: no", !o.ObjectClass::IsSelectable());
		Check("VisualCharacter: normal", o.ObjectClass::VisualCharacter(1, nullptr) == 0);
		Check("IsDisguised: no", !o.ObjectClass::IsDisguised());
		Check("GetDisguise: none", o.ObjectClass::GetDisguise(true) == nullptr);
		Check("vt_entry_1B0: 0", o.ObjectClass::vt_entry_1B0(nullptr, FacingType::North, nullptr, nullptr, nullptr) == 0);
		Check("IsWarpingIn: no", !o.ObjectClass::IsWarpingIn());
		Check("IsWarpingSomethingOut: no", !o.ObjectClass::IsWarpingSomethingOut());
		Check("IsNotWarping: yes", o.ObjectClass::IsNotWarping());
		Check("GetRemapColour: none", o.ObjectClass::GetRemapColour() == nullptr);
		o.Health = 77;
		o.Location = CoordStruct{1, 2, 3};
		Point2D const point{4, 5};
		RectangleStruct const bounds{0, 0, 10, 10};
		o.ObjectClass::DrawBehind(&point, &bounds);
		o.ObjectClass::DrawExtras(&point, &bounds);
		o.ObjectClass::DrawRadialIndicator(1);
		o.ObjectClass::IronCurtain(100, nullptr, true);
		o.ObjectClass::StopAirstrikeTimer();
		o.ObjectClass::StartAirstrikeTimer(50);
		o.ObjectClass::Destroy();
		o.ObjectClass::RestoreMission(Mission::Guard);
		o.ObjectClass::UpdatePosition(2);
		Check("the empty entries leave the object alone", o.Health == 77 && o.Location == CoordStruct{1, 2, 3});
	}

	// GetImage asks the type; GetTargetCoords and GetExitCoords copy GetCoords.
	{
		UnitTypeClass type;
		SHPStruct shape{};
		type.Image = &shape;
		FakeObject o(AbstractType::Terrain);
		o.TypePtr = &type;
		Check("GetImage is the type's", o.GetImage() == &shape);
		o.Location = CoordStruct{1000, 2000, 30};
		CoordStruct result{};
		Check("GetTargetCoords returns its buffer", o.GetTargetCoords(&result) == &result);
		Check("GetTargetCoords is GetCoords", result == CoordStruct{1000, 2000, 30});
		result = CoordStruct{};
		Check("GetExitCoords returns its buffer", o.GetExitCoords(&result, 9) == &result);
		Check("GetExitCoords is GetCoords", result == CoordStruct{1000, 2000, 30});
	}

	// MarkAllOccupationBits: the ground's bits unless the position is a
	// bridge height above the ground of a bridge head.
	{
		FakeObject o(AbstractType::Terrain);
		o.ObjectClass::MarkAllOccupationBits(middle(3, 1, 0));
		Check("on the ground", at(3, 1).OccupationFlags == 0x40 && at(3, 1).AltOccupationFlags == 0);
		at(4, 1).Flags = static_cast<unsigned>(CellFlag::BridgeHead);
		at(4, 1).OccupationFlags = 0x01;
		at(4, 1).AltOccupationFlags = 0x02;
		o.ObjectClass::MarkAllOccupationBits(middle(4, 1, 416));
		Check("on the bridge", at(4, 1).OccupationFlags == 0x01 && at(4, 1).AltOccupationFlags == 0x42);
		o.ObjectClass::MarkAllOccupationBits(middle(4, 1, 415));
		Check("one lepton under the bridge", at(4, 1).OccupationFlags == 0x41 && at(4, 1).AltOccupationFlags == 0x42);
		o.ObjectClass::MarkAllOccupationBits(middle(5, 1, 1000));
		Check("high over a cell without a bridge", at(5, 1).OccupationFlags == 0x40 && at(5, 1).AltOccupationFlags == 0);
		at(6, 1).Level = 2;
		at(6, 1).Flags = static_cast<unsigned>(CellFlag::BridgeHead);
		o.ObjectClass::MarkAllOccupationBits(middle(6, 1, 623));
		Check("raised ground: 208 + 416 not reached", at(6, 1).OccupationFlags == 0x40 && at(6, 1).AltOccupationFlags == 0);
		o.ObjectClass::MarkAllOccupationBits(middle(6, 1, 624));
		Check("raised ground: 208 + 416 reached", at(6, 1).OccupationFlags == 0x40 && at(6, 1).AltOccupationFlags == 0x40);
	}

	// SetHeight.
	{
		at(1, 2).Level = 2;
		Walker o;
		o.Location = middle(1, 2, 999);
		o.SetHeight(50);
		Check("off the map: ground 208 + 50, no marking", o.Location.Z == 258 && o.Count == 0);
		o.OnBridge = true;
		o.SetHeight(50);
		Check("on a bridge: the bridge height on top", o.Location.Z == 674 && o.Count == 0);
		o.OnBridge = false;
		o.IsOnMap = true;
		o.Location.Z = 999;
		o.SetHeight(-8);
		Check("on the map: marked up, then down", o.Count == 2 && o.Seen[0] == MarkType::Up && o.Seen[1] == MarkType::Down);
		Check("on the map: moved between the two", o.HeightThen[0] == 999 && o.HeightThen[1] == 200 && o.Location.Z == 200);
	}

	// IsOnBridge. Row 3: x 1 at level 4 (ground 416), x 2 at level 3 (312),
	// x 3 and x 4 at level 0, x 3 a bridge head.
	{
		at(1, 3).Level = 4;
		at(2, 3).Level = 3;
		at(3, 3).Flags = static_cast<unsigned>(CellFlag::BridgeHead);
		Walker o;
		FakeTechno docker;
		o.Location = middle(1, 3, 416);
		o.Where = middle(3, 3, 0);
		Check("416 above a bridge head: on it", o.IsOnBridge(&docker));
		Check("the docker is passed on", o.Docker == &docker);
		o.Where = middle(4, 3, 0);
		Check("416 above a plain cell: not", !o.IsOnBridge(nullptr));
		o.Location = middle(2, 3, 312);
		o.Where = middle(3, 3, 0);
		Check("exactly three levels above: not", !o.IsOnBridge(nullptr));

		o.OnBridge = true;
		o.Location = middle(3, 3, 416);
		o.Where = middle(1, 3, 416);
		Check("on a bridge, going 416 up: off it", !o.IsOnBridge(nullptr));
		o.Where = middle(2, 3, 312);
		Check("on a bridge, going exactly three levels up: stays", o.IsOnBridge(nullptr));
		o.Where = middle(4, 3, 0);
		Check("on a bridge, going level: stays", o.IsOnBridge(nullptr));

		// The flag as it was on entry is the answer of last resort, the
		// flag as it is after the destination was asked decides the tests.
		o.FlipOnAsk = true;
		o.OnBridge = true;
		o.Location = middle(1, 3, 416);
		o.Where = middle(4, 3, 0);
		Check("flag dropped while asking, no bridge head there: the old flag", o.IsOnBridge(nullptr));
		o.OnBridge = true;
		o.Where = middle(3, 3, 0);
		Check("flag dropped while asking, bridge head there: on it", o.IsOnBridge(nullptr));
		o.OnBridge = false;
		o.Location = middle(3, 3, 0);
		o.Where = middle(1, 3, 416);
		Check("flag raised while asking, going 416 up: off it", !o.IsOnBridge(nullptr));
		o.OnBridge = false;
		o.Where = middle(2, 3, 312);
		Check("flag raised while asking, going three levels up: the old flag", !o.IsOnBridge(nullptr));
	}

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
