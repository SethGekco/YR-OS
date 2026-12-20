// VERIFIES 0x5F5850 (ObjectClass::Mark), VERIFIES 0x5F4D10 (MarkForRedraw),
// VERIFIES 0x4F42F0 (MapClass::RedrawSidebar), VERIFIES 0x5F6060 (SetZ),
// VERIFIES 0x5F4410 (MoveToDirection), VERIFIES 0x5F69C0 (GetMapCoordsAgain),
// VERIFIES 0x5F6A10 (GetCellAgain), VERIFIES 0x5F5320 (ReceiveCommand),
// VERIFIES 0x5F6120 (UnmarkAllOccupationBits), VERIFIES 0x6F4A70
// (TechnoClass::Mark), VERIFIES 0x65A820 (RadioClass::ReceiveCommand),
// VERIFIES 0x4238B0 (AnimClass::Mark), VERIFIES 0x4666C0 (BulletClass::Mark),
// VERIFIES 0x744210 (UnitClass::UnmarkAllOccupationBits), VERIFIES 0x521850
// (InfantryClass::UnmarkAllOccupationBits), VERIFIES 0x426300
// (AnimClass::UnmarkAllOccupationBits), VERIFIES 0x71C070
// (TerrainClass::UnmarkAllOccupationBits) and VERIFIES 0x4810A0
// (CellClass::OccupationBitOfPosition), plus the vtable-only
// ObjectClass::IsCellOccupied (0x4264C0) and TerrainClass::GetType
// (0x71D150). Expected values worked out by hand from the pseudocode and
// the disassembly; the map is eight rows of flat cells at level 0, so the
// ground is at Z 0 and the bridge height is 416.
#include "fakes.h"
#include "w12a_typerules.h"

#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "game/globals.h"
#include "library/library.h"
#include "isotiletype/isometrictiletypeclass.h"
#include "map/mapclass.h"
#include "rules/rulesclass.h"
#include "scenario/scenarioclass.h"
#include "tactical/tacticalclass.h"
#include "terraintype/terraintypeclass.h"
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

// A techno that counts how often its threat value is asked for.
class ThreatCounter : public FakeTechno
{
public:
	using FakeTechno::FakeTechno;
	int GetThreatValue() const override { ++Asked; return 5; }
	mutable int Asked = 0;
};

class ThreatBuilding : public FakeBuilding
{
public:
	int GetThreatValue() const override { ++Asked; return 0; }
	mutable int Asked = 0;
};

// An object whose cells are all taken, recording what it was asked.
class Blocker : public FakeObject
{
public:
	Blocker() : FakeObject(AbstractType::Terrain) {}
	int IsCellOccupied(CellClass * destination, FacingType facing, int level, CellClass * source, bool alt) const override
	{
		Dest = destination;
		Facing = facing;
		Level = level;
		Source = source;
		Alt = alt;
		return Answer;
	}
	int Answer = 1;
	mutable CellClass * Dest = nullptr;
	mutable FacingType Facing = FacingType::None;
	mutable int Level = 0;
	mutable CellClass * Source = nullptr;
	mutable bool Alt = false;
};

// An object whose destination is not where it stands.
class Bound : public FakeObject
{
public:
	Bound() : FakeObject(AbstractType::Terrain) {}
	CoordStruct * GetDestination(CoordStruct * result, TechnoClass *) const override
	{
		*result = Where;
		return result;
	}
	CoordStruct Where{};
};

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	// The map: eight rows of 512 flat cells.
	std::vector<CellClass> storage(512 * 8);
	std::vector<CellClass *> cells(storage.size());
	for (std::size_t i = 0; i < storage.size(); ++i) {
		storage[i].MapCoords = CellStruct{static_cast<short>(i % 512), static_cast<short>(i / 512)};
		cells[i] = &storage[i];
	}
	MapClass::Instance.Cells.Items = cells.data();
	MapClass::Instance.Cells.Capacity = static_cast<int>(cells.size());
	static RulesClass rules;
	RulesClass * const previousRules = RulesClass::Instance; // put back at the end, never null (w12a_typerules.h)
	RulesClass::Instance = &rules;
	TacticalClass tactical;
	TacticalClass::Instance = &tactical;

	// Mark. (A plain object must not claim a techno kind: Mark would then
	// ask it for a techno's threat value.)
	{
		FakeObject o(AbstractType::Terrain);
		Check("in limbo: nothing", !o.Mark(MarkType::Down) && !o.IsOnMap);
		o.InLimbo = false;
		o.Marks = 0;
		Check("Down puts it on the map", o.Mark(MarkType::Down) && o.IsOnMap && o.NeedsRedraw && o.Marks == 1
			&& o.LastMark == MarkType::Down);
		Check("Down again: nothing", !o.Mark(MarkType::Down));
		o.NeedsRedraw = false;
		Check("Change asks for a redraw", o.Mark(MarkType::Change) && o.NeedsRedraw);
		Check("Change when already flagged: nothing", !o.Mark(MarkType::Change));
		Check("Up takes it off", o.Mark(MarkType::Up) && !o.IsOnMap);
		Check("Up again: nothing", !o.Mark(MarkType::Up));
		Check("Change off the map: nothing", !o.Mark(MarkType::Change));
		Check("ChangeRedraw puts it on", o.Mark(MarkType::ChangeRedraw) && o.IsOnMap);
		Check("the overlap marks do nothing", !o.Mark(MarkType::OverlapDown) && !o.Mark(MarkType::OverlapUp));
	}

	// Mark: a techno is asked for its threat on the way (and the answer
	// dropped), except a ToTile building taken off the map.
	{
		UnitTypeClass unitType;
		ThreatCounter t(AbstractType::Unit);
		t.TypePtr = &unitType;
		t.InLimbo = false;
		t.Mark(MarkType::Down);
		Check("a techno marked down is asked for its threat", t.Asked == 1);
		t.Mark(MarkType::Up);
		Check("and marked up", t.Asked == 2);
		t.Mark(MarkType::Change);
		Check("not for a change", t.Asked == 2);
		t.Mark(MarkType::OverlapDown);
		Check("but for an overlap mark", t.Asked == 3);

		BuildingTypeClass buildingType;
		IsometricTileTypeClass tile;
		buildingType.ToTile = &tile;
		ThreatBuilding b;
		b.Type = &buildingType;
		b.InLimbo = false;
		b.Mark(MarkType::Down);
		Check("a ToTile building marked down is asked", b.Asked == 1);
		b.Mark(MarkType::Up);
		Check("marked up it is not", b.Asked == 1 && !b.IsOnMap);
		buildingType.ToTile = nullptr;
		b.Mark(MarkType::Down);
		b.Mark(MarkType::Up);
		Check("without ToTile both ask", b.Asked == 3);
		Retire(b); // the destructor is real (tests/fakes.h)
	}

	// MarkForRedraw and RedrawSidebar.
	{
		FakeObject o(AbstractType::Terrain);
		tactical.Redrawing = false;
		o.MarkForRedraw();
		Check("MarkForRedraw flags both", o.NeedsRedraw && tactical.Redrawing);
		tactical.Redrawing = false;
		o.MarkForRedraw();
		Check("once only", !tactical.Redrawing);

		MapClass::Instance.RedrawBitfield = 2;
		MapClass::Instance.Redraws = 0;
		MapClass::Instance.RedrawSidebar(3);
		Check("mode 2 is kept, the count stepped", MapClass::Instance.RedrawBitfield == 2 && MapClass::Instance.Redraws == 1);
		MapClass::Instance.RedrawBitfield = 0;
		MapClass::Instance.RedrawSidebar(5);
		Check("another mode is recorded", MapClass::Instance.RedrawBitfield == 5 && MapClass::Instance.Redraws == 2);
		tactical.Redrawing = false;
		MapClass::Instance.RedrawSidebar(0);
		Check("mode 0 only flags the view", MapClass::Instance.RedrawBitfield == 5 && MapClass::Instance.Redraws == 2
			&& tactical.Redrawing);
		TacticalClass::Instance = nullptr;
		MapClass::Instance.RedrawSidebar(0);
		Check("no view: no fault", MapClass::Instance.Redraws == 2);
		TacticalClass::Instance = &tactical;
	}

	// SetZ.
	{
		FakeObject o(AbstractType::Terrain);
		o.InLimbo = false;
		o.IsOnMap = true;
		o.SetZ(77);
		Check("on the map: up, moved, down", o.Location.Z == 77 && o.Marks == 2 && o.LastMark == MarkType::Down && o.IsOnMap);
		o.IsOnMap = false;
		o.SetZ(5);
		Check("off the map: just moved", o.Location.Z == 5 && o.Marks == 2);
	}

	// MoveToDirection.
	{
		FakeObject o(AbstractType::Terrain);
		o.InLimbo = false;
		o.IsOnMap = true;
		o.Location = CoordStruct{300, 300, 7};
		o.MoveToDirection(FacingType::East);
		Check("east: one cell right", o.Location == CoordStruct{556, 300, 7} && o.IsOnMap && o.Marks == 2);
		o.MoveToDirection(FacingType::NorthWest);
		Check("north-west: one cell up and left", o.Location == CoordStruct{300, 44, 7});
		o.MoveToDirection(static_cast<FacingType>(10));
		Check("only the low three bits pick the offset", o.Location == CoordStruct{556, 44, 7});

		Blocker b;
		b.InLimbo = false;
		b.IsOnMap = true;
		b.Location = CoordStruct{300, 300, 7};
		b.MoveToDirection(FacingType::South);
		Check("blocked: not moved, still on the map", b.Location == CoordStruct{300, 300, 7} && b.IsOnMap);
		Check("the cell asked about is the one south", b.Dest == cells[2 * 512 + 1] && b.Facing == FacingType::South
			&& b.Level == -1 && b.Source == nullptr && b.Alt);
		Check("ObjectClass's own answer is free", static_cast<FakeObject &>(b).ObjectClass::IsCellOccupied(nullptr, FacingType::North, 0, nullptr, false) == 0);
	}

	// GetMapCoordsAgain and GetCellAgain.
	{
		Bound o;
		o.Where = CoordStruct{-1, 700, 0};
		CellStruct cell;
		Check("GetMapCoordsAgain divides toward zero", o.GetMapCoordsAgain(&cell) == &cell && cell == CellStruct{0, 2});
		Check("GetCellAgain finds that cell", o.GetCellAgain() == cells[2 * 512]);
		o.Where = CoordStruct{600 * 256, 0, 0};
		Check("GetCellAgain uses the 512 x 512 layout", o.GetCellAgain() == cells[600]);
		o.Where = CoordStruct{-300 * 256, 0, 0};
		Check("off the layout: InvalidCell", o.GetCellAgain() == &MapClass::InvalidCell
			&& MapClass::InvalidCell.MapCoords == CellStruct{-300, 0});
		o.Location = CoordStruct{5 * 256, 5 * 256, 0};
		o.GetMapCoords(&cell);
		Check("GetMapCoords still works through Location", cell == CellStruct{5, 5});
	}

	// ObjectClass::ReceiveCommand.
	{
		UnitTypeClass type;
		type.Strength = 256;
		FakeObject o(AbstractType::Terrain);
		o.TypePtr = &type;
		o.Health = 255;
		o.InLimbo = false;
		o.IsOnMap = true;
		AbstractClass * data = nullptr;
		Check("RequestRedraw marks a change", o.ObjectClass::ReceiveCommand(nullptr, RadioCommand::RequestRedraw, data) == RadioCommand::AnswerPositive
			&& o.NeedsRedraw);
		rules.unknown_double_16F8 = 1.875;
		Check("QueryNeedRepair below the threshold: yes", o.ObjectClass::ReceiveCommand(nullptr, RadioCommand::QueryNeedRepair, data) == RadioCommand::AnswerPositive);
		rules.unknown_double_16F8 = 0.5;
		Check("at or above it: no", o.ObjectClass::ReceiveCommand(nullptr, RadioCommand::QueryNeedRepair, data) == RadioCommand::AnswerNegative);
		o.Health = 0;
		type.Strength = 0;
		Check("an unordered fraction: yes", o.ObjectClass::ReceiveCommand(nullptr, RadioCommand::QueryNeedRepair, data) == RadioCommand::AnswerPositive);
		Check("anything else is ignored", o.ObjectClass::ReceiveCommand(nullptr, RadioCommand::RequestLink, data) == RadioCommand::AnswerInvalid);
	}

	// RadioClass::ReceiveCommand.
	{
		HouseClass home;
		home.ArrayIndex = 0;
		HouseClass enemy;
		enemy.ArrayIndex = 1;
		FakeTechno receiver(AbstractType::Unit);
		receiver.Owner = &home;
		receiver.SetLinkCount(1);
		FakeTechno sender(AbstractType::Unit);
		sender.Owner = &home;
		FakeTechno second(AbstractType::Unit);
		second.Owner = &home;
		FakeTechno stranger(AbstractType::Unit);
		stranger.Owner = &enemy;
		AbstractClass * data = nullptr;

		Check("RequestLink is taken", receiver.ReceiveCommand(&sender, RadioCommand::RequestLink, data) == RadioCommand::AnswerPositive
			&& receiver.GetNthLink(0) == &sender && receiver.LastCommands[0] == 2 && receiver.LastCommands[1] == 0);
		Check("again: already linked", receiver.ReceiveCommand(&sender, RadioCommand::RequestLink, data) == RadioCommand::AnswerPositive
			&& receiver.LastCommands[1] == 0);
		Check("no slot left", receiver.ReceiveCommand(&second, RadioCommand::RequestLink, data) == RadioCommand::AnswerNegative);
		Check("an enemy's request", receiver.ReceiveCommand(&stranger, RadioCommand::RequestLink, data) == RadioCommand::AnswerNegative);
		Check("nobody's request", receiver.ReceiveCommand(nullptr, RadioCommand::RequestLink, data) == RadioCommand::AnswerNegative);
		receiver.Health = 0;
		Check("a dead receiver ignores it", receiver.ReceiveCommand(&second, RadioCommand::RequestLink, data) == RadioCommand::AnswerInvalid);
		receiver.Health = 255;
		Check("NotifyUnlink from a stranger is ignored", receiver.ReceiveCommand(&stranger, RadioCommand::NotifyUnlink, data) == RadioCommand::AnswerInvalid
			&& receiver.LastCommands[0] == 3 && receiver.LastCommands[1] == 2);
		Check("NotifyUnlink from the link drops it", receiver.ReceiveCommand(&sender, RadioCommand::NotifyUnlink, data) == RadioCommand::AnswerPositive
			&& receiver.GetNthLink(0) == nullptr);
		Check("the rest goes to ObjectClass", receiver.ReceiveCommand(&sender, RadioCommand::RequestRedraw, data) == RadioCommand::AnswerPositive
			&& receiver.LastCommands[0] == 13 && receiver.LastCommands[1] == 3 && receiver.LastCommands[2] == 2);

		// The second ally test is this techno's house against the sender; it
		// is made only for an object flagged as a techno (the TechnoClass
		// constructor's flag, which no test double sets by itself).
		receiver.AbstractFlags |= static_cast<unsigned char>(AbstractFlag::Techno);
		home.Allies = 1u << 1;
		receiver.Owner = &enemy;
		Check("the receiver's house must be allied too", receiver.ReceiveCommand(&sender, RadioCommand::RequestLink, data) == RadioCommand::AnswerNegative);
		enemy.Allies = 1u << 0;
		Check("both allied: taken", receiver.ReceiveCommand(&sender, RadioCommand::RequestLink, data) == RadioCommand::AnswerPositive);
		receiver.RadioLinks.Items = nullptr;
		receiver.RadioLinks.Capacity = 0;
	}

	// TechnoClass::Mark.
	{
		FakeTechno t(AbstractType::Unit);
		t.InLimbo = false;
		t.SetLinkCount(1);
		FakeTechno link(AbstractType::Unit);
		t.RadioLinks.Items[0] = &link;
		Check("not tethered: no message", t.Mark(MarkType::Down) && link.RadioCommandsReceived == 0);
		t.IsTether = true;
		Check("tethered: the link is told to redraw", t.Mark(MarkType::Up) && link.RadioCommandsReceived == 1
			&& link.LastRadioCommandReceived == RadioCommand::RequestRedraw);
		Check("nothing done: nothing sent", !t.Mark(MarkType::Up) && link.RadioCommandsReceived == 1);
		t.RadioLinks.Items = nullptr;
		t.RadioLinks.Capacity = 0;
	}

	// AnimClass::Mark and BulletClass::Mark.
	{
		FakeAnim anim;
		anim.InLimbo = false;
		Check("an anim marks like an object", anim.AnimClass::Mark(MarkType::Down) && anim.IsOnMap && !anim.AnimClass::Mark(MarkType::Down));
		TypedFakeBullet bullet;
		bullet.InLimbo = false;
		Check("so does a bullet", bullet.BulletClass::Mark(MarkType::Down) && bullet.IsOnMap && bullet.BulletClass::Mark(MarkType::Up)
			&& !bullet.IsOnMap);
	}

	// UnmarkAllOccupationBits.
	{
		CellClass & cell = storage[2 * 512 + 3];
		FakeObject o(AbstractType::Terrain);
		cell.OccupationFlags = 0xFF;
		cell.AltOccupationFlags = 0xFF;
		o.ObjectClass::UnmarkAllOccupationBits(CoordStruct{3 * 256 + 10, 2 * 256 + 10, 0});
		Check("on the ground: bit 0x40 of the cell", cell.OccupationFlags == 0xBF && cell.AltOccupationFlags == 0xFF);
		cell.OccupationFlags = 0xFF;
		o.ObjectClass::UnmarkAllOccupationBits(CoordStruct{3 * 256 + 10, 2 * 256 + 10, 416});
		Check("high up but no bridge head: the ground's", cell.OccupationFlags == 0xBF && cell.AltOccupationFlags == 0xFF);
		cell.OccupationFlags = 0xFF;
		cell.Flags = static_cast<unsigned>(CellFlag::BridgeHead);
		o.ObjectClass::UnmarkAllOccupationBits(CoordStruct{3 * 256 + 10, 2 * 256 + 10, 416});
		Check("on the bridge: the bridge's", cell.OccupationFlags == 0xFF && cell.AltOccupationFlags == 0xBF);
		cell.Flags = 0;

		FakeUnit unit;
		cell.OccupationFlags = 0xFF;
		cell.AltOccupationFlags = 0xFF;
		unit.UnitClass::UnmarkAllOccupationBits(CoordStruct{3 * 256 + 10, 2 * 256 + 10, 415});
		Check("a vehicle: bit 0x20", cell.OccupationFlags == 0xDF && cell.AltOccupationFlags == 0xFF);
		unit.UnitClass::UnmarkAllOccupationBits(CoordStruct{3 * 256 + 10, 2 * 256 + 10, 416});
		Check("a vehicle on the bridge", cell.OccupationFlags == 0xDF && cell.AltOccupationFlags == 0xDF);

		FakeInfantry soldier;
		cell.OccupationFlags = 0x13F;
		cell.InfantryOwnerIndex = 5;
		soldier.InfantryClass::UnmarkAllOccupationBits(CoordStruct{3 * 256 + 0xC0, 2 * 256 + 0xC0, 0});
		Check("infantry: its position's bit, the owner kept", cell.OccupationFlags == 0x12F && cell.InfantryOwnerIndex == 5);
		cell.OccupationFlags = 0x110;
		soldier.InfantryClass::UnmarkAllOccupationBits(CoordStruct{3 * 256 + 0xC0, 2 * 256 + 0xC0, 0});
		Check("the last outer position: the owner forgotten", cell.OccupationFlags == 0x100 && cell.InfantryOwnerIndex == -1);
		cell.AltOccupationFlags = 0x04;
		cell.AltInfantryOwnerIndex = 2;
		soldier.InfantryClass::UnmarkAllOccupationBits(CoordStruct{3 * 256 + 0xC0, 2 * 256 + 0x40, 416});
		Check("on the bridge: the bridge's position", cell.AltOccupationFlags == 0 && cell.AltInfantryOwnerIndex == -1);

		// A tree in the cell holding bit 0x4 (TemperateOccupationBits 1):
		// gamemd keeps the soldier's house as the cell's owner.
		ScenarioClass scenario;
		ScenarioClass::Instance = &scenario;
		scenario.Theater = 0;
		TerrainTypeClass treeType;
		treeType.TemperateOccupationBits = 1;
		FakeTerrain tree;
		tree.Type = &treeType;
		cell.FirstObject = &tree;
		cell.OccupationFlags = 0x14;
		cell.InfantryOwnerIndex = 5;
		soldier.InfantryClass::UnmarkAllOccupationBits(CoordStruct{3 * 256 + 0xC0, 2 * 256 + 0xC0, 0});
		Check("a tree's bit left: the owner kept (gamemd)", cell.OccupationFlags == 0x04 && cell.InfantryOwnerIndex == 5);
		// LIBRARY Delta6 (Phobos 0.5's fix): the tree's bit is no soldier's.
		Library::Select(Library::Id::Delta6);
		cell.OccupationFlags = 0x14;
		soldier.InfantryClass::UnmarkAllOccupationBits(CoordStruct{3 * 256 + 0xC0, 2 * 256 + 0xC0, 0});
		Check("delta6: a tree's bit left, the owner forgotten", cell.OccupationFlags == 0x04 && cell.InfantryOwnerIndex == -1);
		// A soldier still at another outer position keeps it.
		cell.OccupationFlags = 0x1C;
		cell.InfantryOwnerIndex = 5;
		soldier.InfantryClass::UnmarkAllOccupationBits(CoordStruct{3 * 256 + 0xC0, 2 * 256 + 0xC0, 0});
		Check("delta6: another soldier left, the owner kept", cell.OccupationFlags == 0x0C && cell.InfantryOwnerIndex == 5);
		Library::Clear();
		cell.FirstObject = nullptr;
		ScenarioClass::Instance = nullptr;

		FakeAnim anim;
		cell.OccupationFlags = 0x1D;
		cell.InfantryOwnerIndex = 3;
		anim.AnimClass::UnmarkAllOccupationBits(CoordStruct{3 * 256 + 0x40, 2 * 256 + 0xC0, 0});
		Check("an anim: the same", cell.OccupationFlags == 0x15 && cell.InfantryOwnerIndex == 3);
	}

	// OccupationBitOfPosition.
	{
		Check("the centre", CellClass::OccupationBitOfPosition(CoordStruct{0x80, 0x80, 0}) == 0);
		Check("near the centre", CellClass::OccupationBitOfPosition(CoordStruct{0x80 + 30, 0x80 - 40, 0}) == 0);
		Check("north-west", CellClass::OccupationBitOfPosition(CoordStruct{0x40, 0x40, 0}) == 0);
		Check("north-east", CellClass::OccupationBitOfPosition(CoordStruct{0xC0, 0x40, 0}) == 2);
		Check("south-west", CellClass::OccupationBitOfPosition(CoordStruct{0x40, 0xC0, 0}) == 3);
		Check("south-east", CellClass::OccupationBitOfPosition(CoordStruct{0xC0, 0xC0, 0}) == 4);
		Check("exactly 60 away counts", CellClass::OccupationBitOfPosition(CoordStruct{7 * 256 + 0x80 + 60, 0x80, 0}) == 2);
		Check("59 away does not", CellClass::OccupationBitOfPosition(CoordStruct{0x80 + 59, 0x80, 0}) == 0);
	}

	// TerrainClass::UnmarkAllOccupationBits and GetType.
	{
		ScenarioClass scenario;
		ScenarioClass::Instance = &scenario;
		TerrainTypeClass type;
		type.TemperateOccupationBits = 5;
		type.SnowOccupationBits = 2;
		FakeTerrain tree;
		tree.Type = &type;
		Check("GetType is the type", tree.GetType() == &type);
		CellClass & cell = storage[1 * 512 + 4];
		cell.OccupationFlags = 0xFF;
		scenario.Theater = 0;
		tree.TerrainClass::UnmarkAllOccupationBits(CoordStruct{4 * 256 + 200, 1 * 256 + 3, 0});
		Check("temperate bits 1 and 4", cell.OccupationFlags == 0xEB);
		cell.OccupationFlags = 0xFF;
		scenario.Theater = 1;
		tree.TerrainClass::UnmarkAllOccupationBits(CoordStruct{4 * 256 + 200, 1 * 256 + 3, 900});
		Check("snow bit 2, whatever the height", cell.OccupationFlags == 0xF7);
		ScenarioClass::Instance = nullptr;
	}

	MapClass::Instance.Cells.Items = nullptr;
	MapClass::Instance.Cells.Capacity = 0;
	TacticalClass::Instance = nullptr;
	RulesClass::Instance = previousRules;
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
