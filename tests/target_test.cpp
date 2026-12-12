// VERIFIES 0x6E6AB0
// VERIFIES 0x410220
// VERIFIES 0x6E6B20
// VERIFIES 0x6E6B70
// VERIFIES 0x6E6E20
// VERIFIES 0x6E6F20
// VERIFIES 0x6E6FF0
// VERIFIES 0x6E6BB0
// VERIFIES 0x6E7330
// VERIFIES 0x6E7190
// VERIFIES 0x6E7400
// VERIFIES 0x6E6C80
// VERIFIES 0x6E6D50
// VERIFIES 0x6E7810
// VERIFIES 0x6E74D0
// VERIFIES 0x6E75A0
// VERIFIES 0x6E7C20
// VERIFIES 0x6E6AB0 / 0x6E6B20 / 0x6E6B70 (the TargetClass constructors),
// 0x410220 (AbstractClass::Fetch_ID) and the As_* lookups 0x6E6E20,
// 0x6E6F20, 0x6E6FF0, 0x6E6BB0, 0x6E7330, 0x6E7190, 0x6E7400, 0x6E6C80,
// 0x6E6D50, 0x6E7810, 0x6E74D0, 0x6E75A0, 0x6E7C20 against objects
// registered in TargetIndex. Expected values worked out by hand from the
// pseudocode.
#include "target/targetclass.h"
#include "w12a_typerules.h"
#include "fakes.h"

#include "buildingtype/buildingtypeclass.h"
#include "map/mapclass.h"
#include "object/objectclass.h"
#include "target/targetindex.h"
#include "team/teamclass.h"
#include "team/teamtypeclass.h"
#include "terrain/terrainclass.h"
#include "trigger/tagclass.h"
#include "trigger/tagtypeclass.h"
#include "trigger/triggerclass.h"
#include "trigger/triggertypeclass.h"
#include "rules/rulesclass.h"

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
	int OPENYR_SYSTEM_CALL Fetch_ID() const override { return -999; }
};

class IdObject : public AbstractClass
{
public:
	explicit IdObject(int id) : ID(id) {}
	AbstractType WhatAmI() const override { return static_cast<AbstractType>(15); }  // Infantry
	int OPENYR_SYSTEM_CALL Fetch_ID() const override { return ID; }
	int ID;
};

// An object that keeps AbstractClass's own Fetch_ID (0x410220): UniqueID.
class PlainObject : public AbstractClass
{
public:
	explicit PlainObject(int id) { UniqueID = id; }
	AbstractType WhatAmI() const override { return AbstractType::Unit; }
};

// Concrete objects of each kind for the casts (tests/fakes.h).
using TestTerrain = FakeTerrain;
using TestUnit = FakeUnit;

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	// The type destructors announce the death (wave 12t), and
	// RulesClass::PointerGotInvalid hears it: rules that outlive every
	// type, never deleted.
	RulesClass::Instance = new RulesClass;
	// The map's cell table: empty, so every cell lookup answers InvalidCell
	// with the coordinates asked for.
	static CellClass * cellTable[0x40000] = {};
	MapClass::Instance.Cells.Items = cellTable;
	MapClass::Instance.Cells.Capacity = 0x40000;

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

	IdObject object(777);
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

	// From a cell position.
	TargetClass fromCell(CellStruct{7, 9});
	Check("from cell", fromCell.m_RTTI == 11 && fromCell.m_ID == 7 + 9000);
	TargetClass fromNullCell(TargetClass::NullCell);
	Check("from the null cell", fromNullCell.m_RTTI == 0 && fromNullCell.m_ID == 0);
	TargetClass::NullCell = CellStruct{-1, -1};
	TargetClass fromOrigin(CellStruct{0, 0});
	Check("origin is a cell once NullCell moved", fromOrigin.m_RTTI == 11 && fromOrigin.m_ID == 0);
	TargetClass fromMovedNull(CellStruct{-1, -1});
	Check("moved null cell", fromMovedNull.m_RTTI == 0);
	TargetClass::NullCell = CellStruct{0, 0};

	// From leptons: divided by 256 toward zero.
	TargetClass fromCoords(CoordStruct{7 * 256 + 255, 9 * 256 + 1, 500});
	Check("from coords", fromCoords.m_RTTI == 11 && fromCoords.m_ID == 7 + 9000);
	TargetClass fromNegativeCoords(CoordStruct{-1, -257, 0});
	Check("from negative coords rounds toward zero", fromNegativeCoords.m_ID == 0 + (-1) * 1000);

	// As_Cell / As_Abstract of a cell target ask the map.
	Check("As_Cell", fromCell.As_Cell() == &MapClass::InvalidCell
		&& MapClass::InvalidCell.MapCoords.X == 7 && MapClass::InvalidCell.MapCoords.Y == 9);
	// A negative id does not round-trip: 200 - 1000 = -800 decodes as
	// X = -800 % 1000 = -800, Y = -800 / 1000 = 0 (C division), quirk kept.
	Check("As_Cell of a negative id", f.As_Cell() == &MapClass::InvalidCell
		&& MapClass::InvalidCell.MapCoords.X == -800 && MapClass::InvalidCell.MapCoords.Y == 0);
	Check("As_Cell of an object target", o.As_Cell() == nullptr && none.As_Cell() == nullptr);
	Check("As_Abstract of a cell target", fromCell.As_Abstract() == MapClass::Instance.GetCellAt(CellStruct{7, 9}));
	Check("As_Abstract of the null target", none.As_Abstract() == nullptr);

	// The registry is empty: every object lookup is null.
	Check("empty registry", o.As_Abstract() == nullptr && o.As_Object() == nullptr && o.As_Techno() == nullptr
		&& o.As_Trigger() == nullptr && o.As_TagType() == nullptr);

	// Register objects of several kinds under ids and look them up.
	TestUnit unit;
	TriggerClass trigger;
	TriggerTypeClass triggerType;
	TagClass tag;
	TagTypeClass tagType;
	TeamClass team;
	TeamTypeClass teamType;
	TestTerrain terrain;
	BuildingTypeClass buildingType;
	TargetIndex.Add_Index(100, &unit);
	TargetIndex.Add_Index(200, &trigger);
	TargetIndex.Add_Index(300, &triggerType);
	TargetIndex.Add_Index(50, &tag);        // out of order: the index sorts lazily
	TargetIndex.Add_Index(400, &tagType);
	TargetIndex.Add_Index(500, &team);
	TargetIndex.Add_Index(600, &teamType);
	TargetIndex.Add_Index(700, &terrain);
	TargetIndex.Add_Index(800, &buildingType);
	TargetIndex.Add_Index(900, &object);

	auto target = [](int id) {
		TargetClass t(nullptr);
		t.m_ID = id;
		t.m_RTTI = 52;
		return t;
	};

	Check("As_Abstract", target(100).As_Abstract() == &unit && target(50).As_Abstract() == &tag);
	Check("As_Object", target(100).As_Object() == &unit && target(700).As_Object() == &terrain);
	Check("As_Object of a type", target(300).As_Object() == nullptr);
	Check("As_Trigger", target(200).As_Trigger() == &trigger && target(300).As_Trigger() == nullptr);
	Check("As_TriggerType", target(300).As_TriggerType() == &triggerType && target(200).As_TriggerType() == nullptr);
	Check("As_Tag", target(50).As_Tag() == &tag && target(400).As_Tag() == nullptr);
	Check("As_TagType", target(400).As_TagType() == &tagType && target(50).As_TagType() == nullptr);
	Check("As_Team", target(500).As_Team() == &team && target(600).As_Team() == nullptr);
	Check("As_TeamType", target(600).As_TeamType() == &teamType && target(500).As_TeamType() == nullptr);
	Check("As_Terrain", target(700).As_Terrain() == &terrain && target(100).As_Terrain() == nullptr);
	Check("As_AbstractType", target(300).As_AbstractType() == &triggerType && target(800).As_AbstractType() == &buildingType
		&& target(100).As_AbstractType() == nullptr);
	Check("As_TechnoType", target(800).As_TechnoType() == &buildingType && target(600).As_TechnoType() == nullptr);
	// As_Techno keeps the four techno kinds only: the fake infantry (kind 15)
	// passes, a plain unit-kind AbstractClass without the techno base does too
	// (AsTechno asks WhatAmI), a type does not.
	Check("As_Techno", static_cast<AbstractClass *>(target(900).As_Techno()) == &object && target(300).As_Techno() == nullptr);
	Check("unknown id", target(999).As_Abstract() == nullptr && target(999).As_Object() == nullptr);
	// The kind must be Abstract.
	TargetClass wrongKind(nullptr);
	wrongKind.m_ID = 100;
	wrongKind.m_RTTI = 11;
	Check("cell kind is not looked up", wrongKind.As_Object() == nullptr && wrongKind.As_Abstract() == &MapClass::InvalidCell
		&& MapClass::InvalidCell.MapCoords.X == 100 && MapClass::InvalidCell.MapCoords.Y == 0);
	wrongKind.m_RTTI = 0;
	Check("null kind", wrongKind.As_Abstract() == nullptr && wrongKind.As_Trigger() == nullptr);

	TargetIndex.Clear();
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
