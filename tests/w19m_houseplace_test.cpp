// The finished object put out (HouseClass::Place_Object 0x4FB0E0) and a
// human house handed to the computer (HouseClass::Become_Computer
// 0x50A5C0), wave 19b, middle range, on the wave 10a world. Expected values
// by hand from the disassembly. Not observable here: the EVA lines, the
// BuildingSlam and CreateUnitSound sounds (no VoxClass entries, voices off,
// no tracked-sound pool), a firestorm or wall type turned into its overlay
// (MapClass 0x588570 / 0x588750, pinned by their own tests) and the
// cursor's cell after a failed placement (ProcessClickCoords and
// SetCursorPos, pinned by theirs; only their inputs are checked).
#include "w10a_world.h"
#include "w12a_typerules.h"

#include "aircraft/aircraftclass.h"
#include "aircrafttype/aircrafttypeclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "display/displayclass.h"
#include "factory/factoryclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "ini/cciniclass.h"
#include "library/library.h"
#include "overlaytype/overlaytypeclass.h"
#include "radar/radareventclass.h"
#include "runtime/fixes.h"
#include "runtime/randomizer.h"
#include "scenario/scenarioclass.h"
#include "session/sessionclass.h"
#include "text/stringtable.h"
#include "ui/wwmouseclass.h"
#include "unit/unitclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <string>
#include <utility>
#include <vector>

using namespace W10a;

namespace {

World * worldPointer = nullptr;
#define world (*worldPointer)

// A production line that counts its deletions.
class Line : public FactoryClass
{
public:
	~Line() override { ++Deleted; }
	static inline int Deleted = 0;
};

// A line holding `object`, done (the stage at 54), owned by `house`.
Line * Done_Line(TechnoClass * object, HouseClass * house)
{
	Line * const line = new Line;
	line->Object = object;
	line->Production.Value = FactoryClass::StepCount;
	line->Owner = house;
	return line;
}

// What a radio was told.
struct Told
{
	RadioCommand Command;
	TechnoClass * Target;
};

bool Same_Told(std::vector<Told> const & told, std::initializer_list<Told> expected)
{
	if (told.size() != expected.size()) {
		return false;
	}
	std::size_t i = 0;
	for (Told const & one : expected) {
		if (told[i].Command != one.Command || told[i].Target != one.Target) {
			return false;
		}
		++i;
	}
	return true;
}

// The factory building: KickOutUnit answers Answer (the techno and the
// cell kept), GetCoords answers Centre, its radio sends are kept.
class Maker : public FakeBuilding
{
public:
	int KickOutUnit(TechnoClass * techno, CellStruct cell) override
	{
		++Kicks;
		Kicked = techno;
		KickCell = cell;
		return Answer;
	}
	CoordStruct * GetCoords(CoordStruct * result) const override
	{
		*result = Centre;
		return result;
	}
	RadioCommand SendCommand(RadioCommand command, TechnoClass * target) override
	{
		Sent.push_back(Told{command, target});
		return RadioCommand::AnswerPositive;
	}
	RadioCommand SendToFirstLink(RadioCommand command) override
	{
		Sent.push_back(Told{command, nullptr});
		return RadioCommand::AnswerPositive;
	}
	int Answer = 2;
	int Kicks = 0;
	TechnoClass * Kicked = nullptr;
	CellStruct KickCell{-5, -5};
	CoordStruct Centre{0, 0, 0};
	std::vector<Told> Sent;
};

// The product: FindFactory (slot 100) answers Occupied when occupied
// factories are allowed, else Free, keeping what was asked; its radio sends
// and its discoverer are kept.
template<class Base>
class Product : public Base
{
public:
	using Base::Base;
	BuildingClass * FindFactory(bool allowOccupied, bool requirePower) const override
	{
		Asked.emplace_back(allowOccupied, requirePower);
		return allowOccupied ? Occupied : Free;
	}
	RadioCommand SendCommand(RadioCommand command, TechnoClass * target) override
	{
		Sent.push_back(Told{command, target});
		return RadioCommand::AnswerPositive;
	}
	bool DiscoveredBy(HouseClass * house) override
	{
		Discoverer = house;
		return true;
	}
	mutable std::vector<std::pair<bool, bool>> Asked;
	BuildingClass * Free = nullptr;
	BuildingClass * Occupied = nullptr;
	std::vector<Told> Sent;
	HouseClass * Discoverer = nullptr;
};

using UnitProduct = Product<FakeUnit>;
using BuildingProduct = Product<FakeBuilding>;
using AircraftProduct = Product<FakeAircraft>;

bool Asked_Is(std::vector<std::pair<bool, bool>> const & asked, std::initializer_list<std::pair<bool, bool>> expected)
{
	return asked == std::vector<std::pair<bool, bool>>(expected);
}

// A building type whose foundation is asked for (the answer: an L of three
// cells), the asks counted.
class Shaped : public BuildingTypeClass
{
public:
	CellStruct * GetFoundationData(bool includeBib) const override
	{
		++Asked;
		LastBib = includeBib;
		return Foundation;
	}
	mutable int Asked = 0;
	mutable bool LastBib = false;
	static inline CellStruct Foundation[120] = {{0, 0}, {1, 0}, {0, 1}, {0x7FFF, 0x7FFF}}; // the 120 cells the copy reads
};

void ResetDisplay()
{
	DisplayClass & display = DisplayClass::Instance;
	display.SetActiveFoundation(nullptr);
	display.SetActiveFoundationCopy(nullptr);
	display.CurrentFoundation_CenterCell = CellStruct{0, 0};
	display.CurrentFoundationCopy_CenterCell = CellStruct{0, 0};
	display.CurrentBuilding = nullptr;
	display.CurrentBuildingType = nullptr;
	display.CurrentBuildingOwnerArrayIndex = -1;
	display.CurrentBuildingCopy = nullptr;
	display.CurrentBuildingTypeCopy = nullptr;
	display.CurrentBuildingOwnerArrayIndexCopy = -1;
}

CellStruct const Zero{0, 0};

// --- 0x4FB0E0: the lines ---------------------------------------------------

void TestLines()
{
	static HouseTypeClass country;
	HouseClass house;
	house.Type = &country;
	house.ArrayIndex = 2;
	SessionClass::Instance.GameMode = 0;
	Check("lines: another kind, false", !house.Place_Object(AbstractType::Anim, -1, false, &Zero));
	Check("lines: no vehicle line, false", !house.Place_Object(AbstractType::UnitType, -1, false, &Zero));

	// The ships' line, not done: false, the product not asked.
	auto * const boat = new UnitProduct;
	Line * const ships = Done_Line(boat, &house);
	ships->Production.Value = FactoryClass::StepCount - 1;
	house.Primary_ForShips = ships;
	Check("lines: not done, false", !house.Place_Object(AbstractType::UnitType, -1, true, &Zero) && boat->Asked.empty());
	ships->Production.Value = FactoryClass::StepCount;
	// Without `naval` the vehicles' line (none): false, not asked.
	Check("lines: not naval, the vehicles' line", !house.Place_Object(AbstractType::Unit, -1, false, &Zero)
		&& boat->Asked.empty());
	// With it the ships' line: the product asked for its factory (none).
	Check("lines: naval, the ships' line asked", !house.Place_Object(AbstractType::Unit, -1, true, &Zero)
		&& Asked_Is(boat->Asked, {{false, true}}));
	house.Primary_ForShips = nullptr;

	// A building type of BuildCat 5 (by its index) uses the defenses' line,
	// another the buildings' line; index -1 counts as BuildCat 0.
	static BuildingTypeClass wall;
	wall.BuildCat = 5;
	static BuildingTypeClass hut;
	BuildingTypeClass * types[2] = {&wall, &hut};
	LentArray<BuildingTypeClass *> lent(BuildingTypeClass::Array, types, 2);
	auto * const tower = new BuildingProduct;
	Line * const defenses = Done_Line(tower, &house);
	house.Primary_ForDefenses = defenses;
	Check("lines: BuildCat 0, the buildings' line (none)", !house.Place_Object(AbstractType::BuildingType, 1, false, &Zero)
		&& !house.Place_Object(AbstractType::Building, -1, false, &Zero) && tower->Asked.empty());
	Check("lines: BuildCat 5, the defenses' line", !house.Place_Object(AbstractType::BuildingType, 0, false, &Zero)
		&& Asked_Is(tower->Asked, {{false, true}}));
	house.Primary_ForDefenses = nullptr;

	// Infantry and aircraft, each from its own line.
	auto * const man = new UnitProduct;
	Line * const barracks = Done_Line(man, &house);
	house.Primary_ForInfantry = barracks;
	Check("lines: infantry", !house.Place_Object(AbstractType::Infantry, -1, false, &Zero)
		&& !house.Place_Object(AbstractType::InfantryType, -1, false, &Zero) && man->Asked.size() == 2);
	house.Primary_ForInfantry = nullptr;
	auto * const plane = new AircraftProduct;
	Line * const pad = Done_Line(plane, &house);
	house.Primary_ForAircraft = pad;
	// An aircraft without a factory asks again with occupied ones allowed.
	Check("lines: aircraft, asked twice", !house.Place_Object(AbstractType::AircraftType, -1, false, &Zero)
		&& Asked_Is(plane->Asked, {{false, true}, {true, true}}));
	house.Primary_ForAircraft = nullptr;

	// Lines without an object (no special item) are not done.
	Line * const empty = Done_Line(nullptr, &house);
	house.Primary_ForVehicles = empty;
	Check("lines: no object, false", !house.Place_Object(AbstractType::UnitType, -1, false, &Zero));
	house.Primary_ForVehicles = nullptr;

	for (Line * line : {ships, defenses, barracks, pad, empty}) {
		line->Object = nullptr;
		delete line;
	}
	Retire(*tower); // left alive
}

// --- 0x4FB0E0: out of the factory --------------------------------------------

void TestKickOut()
{
	static HouseTypeClass country;
	static HouseClass house;
	house.Type = &country;
	house.ArrayIndex = 2;
	house.IsHumanPlayer = true;
	HouseClass::CurrentPlayer = nullptr;
	SessionClass::Instance.GameMode = 0;
	static UnitTypeClass tank;
	tank.ArrayIndex = 0;
	tank.Cost = 300;
	static BuildingTypeClass makerType; // CreateUnitSound -1
	static Maker maker;
	maker.Type = &makerType;
	// The factory's centre: the cell (3, 4).
	maker.Centre = CoordStruct{3 * 256 + 0x40, 4 * 256 + 0xC0, 0};
	int const events = RadarEventClass::Array.Count;

	// Kicked out (2): a human house in a campaign hears of it (a radar
	// event of type 6 at the factory's cell); the line completes and the
	// production is given up (index -1, no orders: the house forgets the
	// line, deleted); the unit is registered as built.
	auto * const unit = new UnitProduct;
	unit->Type = &tank;
	unit->Free = &maker;
	house.Primary_ForVehicles = Done_Line(unit, &house);
	Line::Deleted = 0;
	maker.Answer = 2;
	bool const out = house.Place_Object(AbstractType::UnitType, -1, false, &Zero);
	Check("kick: true", out);
	Check("kick: the unit, the zero cell", maker.Kicks == 1 && maker.Kicked == unit && maker.KickCell.X == 0
		&& maker.KickCell.Y == 0);
	Check("kick: the factory asked (no occupied, power), again for the sound",
		Asked_Is(unit->Asked, {{false, true}, {false, true}}));
	Check("kick: no link, no unlimbo", maker.Sent.empty() && unit->Unlimbos == 0);
	Check("kick: a radar event 6 at (3, 4)", RadarEventClass::Array.Count == events + 1
		&& RadarEventClass::Array.Items[events]->Type == 6 && RadarEventClass::Array.Items[events]->MapCoords.X == 3
		&& RadarEventClass::Array.Items[events]->MapCoords.Y == 4);
	Check("kick: the line done and deleted", Line::Deleted == 1 && house.Primary_ForVehicles == nullptr);
	Check("kick: registered as built", house.IsBuiltSomething && house.LastBuiltAircraftType == 0
		&& house.FactoryProducedUnitTypes.GetItemCount(0) == 1);
	RadarEventClass::Array.Count = events; // the event left alive

	// Refused (1 from a building without a line in production): a unit is
	// refunded, the production given up (the unit deleted, then the line);
	// false.
	auto * const second = new UnitProduct;
	second->Type = &tank;
	second->Free = &maker;
	house.Primary_ForVehicles = Done_Line(second, &house);
	Line::Deleted = 0;
	maker.Answer = 1;
	maker.Factory = nullptr;
	int const balance = house.Balance;
	Check("refused: false", !house.Place_Object(AbstractType::UnitType, -1, false, &Zero));
	Check("refused: refunded", house.Balance == balance + 300);
	Check("refused: the line given up and deleted", Line::Deleted == 1 && house.Primary_ForVehicles == nullptr);
	Check("refused: no event, nothing registered", RadarEventClass::Array.Count == events
		&& house.FactoryProducedUnitTypes.GetItemCount(0) == 1);

	// Refused (0) for a building: no refund, the line keeps it.
	static BuildingTypeClass hut;
	auto * const shed = new BuildingProduct;
	shed->Type = &hut;
	shed->Free = &maker;
	Line * const yard = Done_Line(shed, &house);
	house.Primary_ForBuildings = yard;
	Line::Deleted = 0;
	maker.Answer = 0;
	Check("refused building: false, kept", !house.Place_Object(AbstractType::BuildingType, -1, false, &Zero)
		&& house.Balance == balance + 300 && yard->Object == shed && house.Primary_ForBuildings == yard
		&& Line::Deleted == 0);
	house.Primary_ForBuildings = nullptr;
	yard->Object = nullptr;
	delete yard;
	Retire(*shed);

	// A unit without a factory building: false, asked once.
	auto * const lost = new UnitProduct;
	Line * const lostLine = Done_Line(lost, &house);
	house.Primary_ForVehicles = lostLine;
	Check("no factory: false", !house.Place_Object(AbstractType::Unit, -1, false, &Zero)
		&& Asked_Is(lost->Asked, {{false, true}}));
	house.Primary_ForVehicles = nullptr;
	lostLine->Object = nullptr;
	delete lostLine;

	// An aircraft from an occupied factory, 1 from a building with a line:
	// out. A network game and not the player: no event.
	SessionClass::Instance.GameMode = 3;
	static AircraftTypeClass jetType;
	jetType.ArrayIndex = 1;
	auto * const jet = new AircraftProduct;
	jet->Type = &jetType;
	jet->Occupied = &maker;
	Line * const busy = new Line; // the factory building's own line
	maker.Factory = busy;
	maker.Answer = 1;
	house.Primary_ForAircraft = Done_Line(jet, &house);
	Line::Deleted = 0;
	Check("aircraft: true", house.Place_Object(AbstractType::AircraftType, -1, false, &Zero));
	Check("aircraft: asked free, then occupied, then for the sound",
		Asked_Is(jet->Asked, {{false, true}, {true, true}, {false, true}}));
	Check("aircraft: not the player's, no event", RadarEventClass::Array.Count == events);
	Check("aircraft: done, registered", Line::Deleted == 1 && house.Primary_ForAircraft == nullptr
		&& house.LastBuiltVehicleType == 1);
	maker.Factory = nullptr;
	delete busy;
	SessionClass::Instance.GameMode = 0;
	house.IsHumanPlayer = false;
}

// --- 0x4FB0E0: placed at a cell ----------------------------------------------

void TestPlace()
{
	DisplayClass & display = DisplayClass::Instance;
	static HouseTypeClass country;
	static HouseClass house;
	house.Type = &country;
	house.ArrayIndex = 2;
	HouseClass * const savedPlayer = HouseClass::CurrentPlayer;
	HouseClass::CurrentPlayer = &house;
	Unsorted::ArmageddonMode = false;
	static BuildingTypeClass hq;
	hq.ArrayIndex = 0;
	BuildingTypeClass * types[1] = {&hq};
	LentArray<BuildingTypeClass *> lent(BuildingTypeClass::Array, types, 1);
	static Maker maker;
	maker.Answer = 2;
	static BuildingTypeClass makerType;
	maker.Type = &makerType;
	ResetDisplay();

	// Placed at (6, 4): linked, unlimboed at the cell's centre facing
	// north, told it is finished; the line done (index 0 with no object
	// left: kept); the player's building discovered and the placement
	// forgotten (the copies too); unlinked; registered.
	auto * const building = new BuildingProduct;
	building->Type = &hq;
	building->Free = &maker;
	building->IsAlive = true;
	Line * const line = Done_Line(building, &house);
	house.Primary_ForBuildings = line;
	display.CurrentBuilding = building;
	display.CurrentBuildingType = &hq;
	display.CurrentBuildingOwnerArrayIndex = 2;
	display.CurrentBuildingCopy = building;
	display.CurrentBuildingTypeCopy = &hq;
	Line::Deleted = 0;
	CellStruct const at{6, 4};
	bool const placed = house.Place_Object(AbstractType::BuildingType, 0, false, &at);
	Check("place: true", placed);
	Check("place: linked, then unlinked", Same_Told(maker.Sent, {{RadioCommand::RequestLink, building},
		{RadioCommand::NotifyUnlink, nullptr}}));
	Check("place: unlimboed at the centre, facing north", building->Unlimbos == 1
		&& building->LastUnlimboCoords.X == 6 * 256 + 0x80 && building->LastUnlimboCoords.Y == 4 * 256 + 0x80
		&& building->LastUnlimboCoords.Z == 0 && building->LastUnlimboFacing == DirType::North);
	Check("place: told the factory it is done", Same_Told(building->Sent, {{RadioCommand::RequestEndProduction, &maker}}));
	Check("place: the factory asked (nothing occupied or powered), then for the sound",
		Asked_Is(building->Asked, {{false, false}, {false, true}}));
	Check("place: discovered by the player", building->Discoverer == &house);
	Check("place: the line done, kept", line->Object == nullptr && house.Primary_ForBuildings == line && Line::Deleted == 0);
	Check("place: the placement forgotten", display.CurrentBuilding == nullptr && display.CurrentBuildingType == nullptr
		&& display.CurrentBuildingOwnerArrayIndex == -1 && display.CurrentBuildingCopy == nullptr
		&& display.CurrentBuildingTypeCopy == nullptr && display.CurrentFoundation_Data == nullptr);
	Check("place: registered", house.LastBuiltBuildingType == 0 && house.FactoryProducedBuildingTypes.GetItemCount(0) == 1);

	// Another house's building that will not unlimbo: false, unlinked,
	// nothing taken back; the line keeps it.
	static HouseClass other;
	other.Type = &country;
	other.ArrayIndex = 3;
	auto * const stuck = new BuildingProduct;
	stuck->Type = &hq;
	stuck->Free = &maker;
	stuck->UnlimboResult = false;
	Line * const otherLine = Done_Line(stuck, &other);
	other.Primary_ForBuildings = otherLine;
	maker.Sent.clear();
	display.CurrentBuildingCopy = stuck;
	Check("stuck, not the player: false", !other.Place_Object(AbstractType::BuildingType, 0, false, &at));
	Check("stuck: linked, unlinked; not told; kept", Same_Told(maker.Sent, {{RadioCommand::RequestLink, stuck},
		{RadioCommand::NotifyUnlink, nullptr}}) && stuck->Sent.empty() && otherLine->Object == stuck
		&& Asked_Is(stuck->Asked, {{false, false}}));
	Check("stuck: nothing taken back", display.CurrentBuilding == nullptr && display.CurrentBuildingCopy == stuck);

	// The player's: the kept placement taken back field by field (no type
	// kept: the mouse is not read), the copies cleared.
	house.Primary_ForBuildings = otherLine;
	otherLine->Owner = &house;
	display.SetActiveFoundationCopy(Shaped::Foundation);
	CellStruct * const copied = display.CurrentFoundationCopy_Data;
	CellStruct const copiedOffset = display.CurrentFoundationCopy_TopLeftOffset;
	display.CurrentFoundationCopy_CenterCell = CellStruct{6, 4};
	display.CurrentBuildingOwnerArrayIndexCopy = 2;
	Check("stuck, the player's: false", !house.Place_Object(AbstractType::BuildingType, 0, false, &at));
	Check("stuck: taken back", display.CurrentBuilding == stuck && display.CurrentBuildingOwnerArrayIndex == 2
		&& display.CurrentBuildingType == nullptr && display.CurrentFoundation_CenterCell.X == 6
		&& display.CurrentFoundation_CenterCell.Y == 4 && display.CurrentFoundation_Data == copied && copied != nullptr
		&& display.CurrentFoundation_TopLeftOffset.X == copiedOffset.X
		&& display.CurrentFoundation_TopLeftOffset.Y == copiedOffset.Y);
	Check("stuck: the copies cleared", display.CurrentBuildingCopy == nullptr && display.CurrentBuildingTypeCopy == nullptr
		&& display.CurrentFoundationCopy_Data == nullptr);
	ResetDisplay();

	// With a kept type: its foundation (with the bib) made active and the
	// cursor set from the mouse.
	static Shaped shaped;
	WWMouseClass mouse;
	mouse.XY1 = Point2D{100, 60};
	WWMouseClass * const savedMouse = WWMouseClass::Instance;
	WWMouseClass::Instance = &mouse;
	display.CurrentBuildingCopy = stuck;
	display.CurrentBuildingTypeCopy = &shaped;
	Check("stuck, a type kept: false", !house.Place_Object(AbstractType::BuildingType, 0, false, &at));
	Check("stuck: the kept type's foundation, with the bib", shaped.Asked == 1 && shaped.LastBib
		&& display.CurrentBuildingType == &shaped && display.CurrentFoundation_Data != nullptr
		&& display.CurrentBuildingTypeCopy == nullptr && display.CurrentBuildingCopy == nullptr);
	ResetDisplay();

	// ArmageddonMode: nothing taken back.
	Unsorted::ArmageddonMode = true;
	display.CurrentBuildingCopy = stuck;
	display.CurrentBuildingTypeCopy = &shaped;
	Check("stuck, Armageddon: false", !house.Place_Object(AbstractType::BuildingType, 0, false, &at));
	Check("stuck, Armageddon: nothing taken back", display.CurrentBuilding == nullptr && shaped.Asked == 1
		&& display.CurrentBuildingCopy == stuck && display.CurrentBuildingTypeCopy == &shaped);
	Unsorted::ArmageddonMode = false;
	ResetDisplay();

	// LIBRARY Delta6 BuildingStartFacing=, StartFacing= (Phobos 0.5): the
	// facing the placed building takes.
	{
		std::strcpy(hq.ID, "W19MHQ");
		CCINIClass ini;
		ini.WriteString("General", "BuildingStartFacing", "64");
		auto facing = [&](Library::Id id) {
			Library::Clear();
			Library::Select(id);
			Library::Read_General(&ini);
			Library::Read_Techno_Type(&hq, &ini);
			auto * const placedOne = new BuildingProduct;
			placedOne->Type = &hq;
			placedOne->Free = &maker;
			placedOne->IsAlive = true;
			Line * const placedLine = Done_Line(placedOne, &house);
			house.Primary_ForBuildings = placedLine;
			display.CurrentBuilding = placedOne;
			display.CurrentBuildingType = &hq;
			display.CurrentBuildingOwnerArrayIndex = 2;
			maker.Sent.clear();
			house.Place_Object(AbstractType::BuildingType, 0, false, &at);
			int const result = placedOne->Unlimbos == 1 ? static_cast<int>(placedOne->LastUnlimboFacing) : -1;
			house.Primary_ForBuildings = nullptr;
			placedLine->Object = nullptr;
			delete placedLine;
			ResetDisplay();
			return result;
		};
		Check("delta5 BuildingStartFacing=64: north", facing(Library::Id::Delta5) == 0);
		Check("delta6 BuildingStartFacing=64", facing(Library::Id::Delta6) == 64);
		ini.WriteString("W19MHQ", "StartFacing", "416"); // 160 modulo 256
		Check("delta6 the type's StartFacing=416 over it: 160", facing(Library::Id::Delta6) == 160);
		ini.WriteString("W19MHQ", "StartFacing.Random", "yes");
		Library::Clear();
		Library::Select(Library::Id::Delta6);
		Randomizer expected = Randomizer::Global;
		int const drawn = expected.RandomRanged(0, 255);
		Check("delta6 StartFacing.Random=yes: drawn from the global generator", facing(Library::Id::Delta6) == drawn);
		Library::Clear();
		hq.ID[0] = '\0';
	}

	WWMouseClass::Instance = savedMouse;
	house.Primary_ForBuildings = nullptr;
	other.Primary_ForBuildings = nullptr;
	for (Line * l : {line, otherLine}) {
		l->Object = nullptr;
		delete l;
	}
	Retire(*stuck);
	HouseClass::CurrentPlayer = savedPlayer;
}

// --- 0x50A5C0 ------------------------------------------------------------------

// A building type the house can build (FindFactory, slot 37, answers a
// building for Can).
class Able : public BuildingTypeClass
{
public:
	BuildingClass * FindFactory(bool allowOccupied, bool requirePower, bool requireCanBuild,
		HouseClass const * house) const override
	{
		LastAllowOccupied = allowOccupied;
		LastRequirePower = requirePower;
		LastRequireCanBuild = requireCanBuild;
		LastHouse = house;
		return Can ? reinterpret_cast<BuildingClass *>(0x1000) : nullptr;
	}
	bool Can = true;
	mutable bool LastAllowOccupied = false;
	mutable bool LastRequirePower = true;
	mutable bool LastRequireCanBuild = false;
	mutable HouseClass const * LastHouse = nullptr;
};

BuildingClass * Standing(BuildingTypeClass * type, HouseClass * owner, short x, short y)
{
	auto * const building = new FakeBuilding; // left alive
	building->Type = type;
	building->Owner = owner;
	building->Location = CoordStruct{x * 256 + 0x80, y * 256 + 0x80, 0};
	building->InLimbo = false;
	return building;
}

struct Node
{
	int Index;
	short X;
	short Y;
	int Attempts;
};

bool Nodes_Are(HouseClass const & house, std::initializer_list<Node> expected)
{
	DynamicVectorClass<BaseNodeClass> const & nodes = house.Base.BaseNodes;
	if (nodes.Count != static_cast<int>(expected.size())) {
		return false;
	}
	int i = 0;
	for (Node const & node : expected) {
		BaseNodeClass const & got = nodes.Items[i++];
		if (got.BuildingTypeIndex != node.Index || got.MapCoords.X != node.X || got.MapCoords.Y != node.Y || got.Placed
			|| got.Attempts != node.Attempts) {
			return false;
		}
	}
	return true;
}

void Load_Strings()
{
	StringTable::Labels = new CSFLabel[1]{};
	StringTable::Values = new WideChar *[1];
	StringTable::ExtraValues = new char *[1];
	std::strcpy(StringTable::Labels[0].Name, "TXT_COMPUTER");
	StringTable::Labels[0].NumValues = 1;
	StringTable::Labels[0].FirstValueIndex = 0;
	// 26 characters with the fix (cut at 20); the executable copies any
	// text unbounded (past UIName, FIX HouseComputerNameUnbounded), so
	// without the fix one of 20 that fits.
	char16_t const text[] = u"Computer player number one";
	char16_t const fits[] = u"Computer player numb";
	char16_t const * const given = Fixes::Enabled ? text : fits;
	std::size_t const length = std::char_traits<char16_t>::length(given) + 1;
	StringTable::Values[0] = new WideChar[length];
	for (std::size_t c = 0; c < length; ++c) {
		StringTable::Values[0][c] = given[c];
	}
	StringTable::ExtraValues[0] = nullptr;
	StringTable::LabelCount = 1;
	StringTable::ValueCount = 1;
	StringTable::IsLoaded = true;
}

bool Named_Computer(HouseClass const & house)
{
	char16_t const cut[] = u"Computer player numb"; // 20 characters
	for (int i = 0; i < 21; ++i) {
		if (house.UIName[i] != cut[i]) {
			return false;
		}
	}
	return std::strcmp(house.PlainName, "Computer") == 0;
}

void TestBecomeComputer()
{
	world.Reset();
	RulesClass & rules = world.Rules;
	rules.MaxIQLevels = 4;
	static HouseTypeClass country;
	static HouseClass dead; // defeated: AllyAIHouses passes it
	dead.Type = &country;
	dead.ArrayIndex = 0;
	dead.Defeated = true;
	static HouseClass house;
	house.Type = &country;
	house.ArrayIndex = 1;
	house.IsHumanPlayer = true;
	house.PowerSurplus = 15;
	HouseClass * houses[2] = {&dead, &house};
	HouseClass ** const savedItems = HouseClass::ArrayItems;
	int const savedCount = HouseClass::ArrayCount;
	HouseClass::ArrayItems = houses;
	HouseClass::ArrayCount = 2;
	SessionClass::Instance.GameMode = 0;

	// The types: Power and Drain chosen for the plants' search.
	static Able yard, defense, plant, tower, upgrade, barracks;
	Able * const all[6] = {&yard, &defense, &plant, &tower, &upgrade, &barracks};
	int const drains[6] = {20, 100, -10, 0, 5, 10};
	BuildingTypeClass * items[6];
	for (int i = 0; i < 6; ++i) {
		all[i]->ArrayIndex = i;
		all[i]->Drain = drains[i];
		items[i] = all[i];
	}
	plant.Power = 100;
	defense.IsBaseDefense = true;
	LentArray<BuildingTypeClass *> lentTypes(BuildingTypeClass::Array, items, 6);
	BuildingTypeClass * buildConst[1] = {&yard};
	LentArray<BuildingTypeClass *> lentConst(rules.BuildConst, buildConst, 1);
	rules.WallTower = &tower;

	// The house's buildings, in its list's order.
	BuildingClass * const yardB = Standing(&yard, &house, 5, 6);
	BuildingClass * const defenseB = Standing(&defense, &house, 8, 8);
	BuildingClass * const towerB = Standing(&tower, &house, 2, 2);
	towerB->UpgradeLevel = 1;
	towerB->Upgrades[0] = &upgrade;
	BuildingClass * const plantB = Standing(&plant, &house, 10, 3);
	BuildingClass * const plantB2 = Standing(&plant, &house, 12, 12);
	BuildingClass * const plantB3 = Standing(&plant, &house, 10, 3); // at the second node's cell by then
	BuildingClass * const limbo = Standing(&defense, &house, 9, 9);
	limbo->InLimbo = true;
	for (BuildingClass * building : {yardB, defenseB, towerB, plantB, plantB2, plantB3, limbo}) {
		house.Buildings.AddItem(building);
	}
	house.ActiveBuildingTypes.Increment(0); // a yard
	house.ActiveBuildingTypes.Increment(2); // a plant
	house.ActiveBuildingTypes.Increment(4); // the tower's upgrade

	// The plan: the yard, barracks (none built), two free nodes (the first
	// with 7 attempts), a plant, the upgrade.
	house.Base.BaseNodes.AddItem(BaseNodeClass{0, CellStruct{0, 0}, false, 0});
	house.Base.BaseNodes.AddItem(BaseNodeClass{5, CellStruct{1, 1}, false, 3});
	house.Base.BaseNodes.AddItem(BaseNodeClass{-1, CellStruct{0, 0}, false, 7});
	house.Base.BaseNodes.AddItem(BaseNodeClass{-1, CellStruct{0, 0}, false, 0});
	house.Base.BaseNodes.AddItem(BaseNodeClass{2, CellStruct{7, 7}, false, 0});
	house.Base.BaseNodes.AddItem(BaseNodeClass{4, CellStruct{0, 0}, false, 0});

	// A wall of the house at (3, 3).
	static OverlayTypeClass wallType;
	wallType.Wall = true;
	OverlayTypeClass * overlays[1] = {&wallType};
	LentArray<OverlayTypeClass *> lentOverlays(OverlayTypeClass::Array, overlays, 1);
	world.At(3, 3).OverlayTypeIndex = 0;
	world.At(3, 3).WallOwnerIndex = 1;

	// Its production line and another house's.
	Line * const own = Done_Line(nullptr, &house);
	Line * const others = Done_Line(nullptr, &dead);
	Line::Deleted = 0;
	for (int delay : {10, 20, 30}) {
		rules.TeamDelays.AddItem(delay);
	}
	Unsorted::ScenarioInit = 0;

	house.Become_Computer();
	Check("computer: not human, the top IQ", !house.IsHumanPlayer && !house.IsInPlayerControl && house.IQLevel2 == 4);
	Check(Fixes::Enabled ? "computer: named Computer, the UI name cut at 20 (fix)" : "computer: named Computer, the UI name of 20",
		Named_Computer(house));
	Check("computer: its line deleted, not the other's", Line::Deleted == 1 && FactoryClass::Array.FindItemIndex(others) != -1
		&& FactoryClass::Array.FindItemIndex(own) == -1);
	Check("computer: difficulty 2 (30 plus 175 per index)", house.AIDifficulty == 2
		&& house.TeamDelayTimer.TimeLeft == 30 + 175);
	Check("computer: the base at the yard", house.BaseSpawnCell.X == 5 && house.BaseSpawnCell.Y == 6
		&& house.Base.Center.X == 5 && house.Base.Center.Y == 6);
	Check("computer: production, triggers and base building on", house.Production && house.AITriggersActive
		&& house.AutoBaseBuilding);
	Check("computer: a campaign, no allies made", !house.IsParanoid);
	Check("computer: the wall not sold (the house is no longer human)", world.At(3, 3).OverlayTypeIndex == 0
		&& world.At(3, 3).WallOwnerIndex == 1);
	// The nodes by hand: the yard's moved to (5, 6); the plant's to (10, 3)
	// (the first plant in the list wins), the upgrade's to the tower; the
	// defense takes the first free node (keeping its 7 attempts); the tower
	// the second, with a node for its upgrade after it. Plants (power,
	// drain, surplus 15): the first finds the barracks at node 1 (0 < 15 +
	// 30) and goes in before it (sums 100, 20, cursor 2); the second finds
	// the defense at node 3 (100 < 15 + 130) and goes in before it (sums
	// 200, 30, cursor 4); the third stands at node 1's cell: passed.
	Check("computer: the plan", Nodes_Are(house, {{0, 5, 6, 0}, {2, 10, 3, 0}, {5, 1, 1, 3}, {2, 12, 12, 0},
		{1, 8, 8, 7}, {3, 2, 2, 0}, {4, 2, 2, 0}, {2, 10, 3, 0}, {4, 2, 2, 0}}));
	Check("computer: the types asked as for building (occupied allowed, no power, CanBuild)", defense.LastAllowOccupied
		&& !defense.LastRequirePower && defense.LastRequireCanBuild && defense.LastHouse == &house
		&& plant.LastHouse == &house);

	// Already a computer house: nothing.
	house.IQLevel2 = 0;
	house.Become_Computer();
	Check("again: nothing", house.IQLevel2 == 0);

	// A network game: only IsHumanPlayer counts (IsInPlayerControl alone:
	// nothing); with it the computer houses are allied (this one made
	// paranoid). An empty plan is generated (here: nothing to plan) with
	// ScenarioInit 0 and put back.
	SessionClass::Instance.GameMode = 3;
	house.IsInPlayerControl = true;
	house.Become_Computer();
	Check("network, in control only: nothing", house.IsInPlayerControl && house.IQLevel2 == 0);
	house.IsHumanPlayer = true;
	house.Base.BaseNodes.Clear();
	if constexpr (!Fixes::Enabled) {
		// (An empty order: the executable copies three words through its
		// null storage and writes the first node through null; the empty
		// plan only with the fixes HouseBaseOrderFirstThree and
		// HouseComputerFirstNode, a plan put there first without them.)
		house.Base.BaseNodes.AddItem(BaseNodeClass{0, CellStruct{0, 0}, false, 0});
	}
	house.Buildings.Count = 0;
	house.Buildings.AddItem(yardB);
	rules.AlliesAllowed = true;
	Unsorted::ScenarioInit = 3;
	house.Become_Computer();
	Check("network: handed over, paranoid", !house.IsHumanPlayer && !house.IsInPlayerControl && house.IsParanoid
		&& house.IQLevel2 == 4);
	if constexpr (Fixes::Enabled) {
		Check("network: ScenarioInit put back, no plan (fix)", Unsorted::ScenarioInit == 3
			&& house.Base.BaseNodes.Count == 0 && house.Base.Center.X == 5 && house.Base.Center.Y == 6);
	} else {
		Check("network: the base at the yard", house.Base.Center.X == 5 && house.Base.Center.Y == 6);
	}
	Unsorted::ScenarioInit = 0;
	rules.AlliesAllowed = false;

	// LIBRARY Delta6 [AI] AIBiasSpawnCell=yes (Phobos 0.5): handed to the
	// computer in a network game with two yards, the base centres on the
	// one nearest its start position (start 0, waypoint 0 at (1, 1)): a
	// second yard at (2, 3), not gamemd's at (5, 6).
	{
		BuildingClass * const second = Standing(&yard, &house, 2, 3);
		BuildingClass * yards[2] = {yardB, second};
		LentArray<BuildingClass *> lentYards(house.ConYards, yards, 2);
		ScenarioClass & scenario = *ScenarioClass::Instance;
		int indices[16];
		for (int k = 0; k < 16; ++k) {
			indices[k] = scenario.HouseIndices[k];
			scenario.HouseIndices[k] = -1;
		}
		scenario.HouseIndices[0] = house.ArrayIndex;
		CellStruct const waypoint = scenario.Waypoints[0];
		scenario.Waypoints[0] = CellStruct{1, 1};
		CCINIClass ini;
		ini.WriteString("AI", "AIBiasSpawnCell", "yes");
		auto handOver = [&](Library::Id id) {
			Library::Clear();
			Library::Select(id);
			Library::Read_General(&ini);
			SessionClass::Instance.GameMode = 3;
			house.IsHumanPlayer = true;
			house.Base.BaseNodes.Clear();
			house.Base.BaseNodes.AddItem(BaseNodeClass{0, CellStruct{0, 0}, false, 0});
			house.Become_Computer();
			Library::Clear();
			return house.Base.Center;
		};
		CellStruct at = handOver(Library::Id::Delta6);
		// (The yard's node then goes to the house's building of its type,
		// gamemd's later step: yardB's cell.)
		Check("delta6 AIBiasSpawnCell=yes, network: the yard nearest the start", at.X == 2 && at.Y == 3
			&& house.BaseSpawnCell.X == 2 && house.BaseSpawnCell.Y == 3);
		at = handOver(Library::Id::Delta5);
		Check("delta5 AIBiasSpawnCell=yes: not read, gamemd's yard", at.X == 5 && at.Y == 6);
		SessionClass::Instance.GameMode = 0;
		scenario.Waypoints[0] = waypoint;
		for (int k = 0; k < 16; ++k) {
			scenario.HouseIndices[k] = indices[k];
		}
		house.Base.BaseNodes.Clear();
		Retire(*second);
	}

	// A campaign, in control only, the yard in limbo: handed over, the base
	// left alone.
	SessionClass::Instance.GameMode = 0;
	house.IsInPlayerControl = true;
	house.IQLevel2 = 0;
	house.BaseSpawnCell = CellStruct{1, 2};
	yardB->InLimbo = true;
	house.Become_Computer();
	Check("no yard: handed over, the base left alone", !house.IsInPlayerControl && house.IQLevel2 == 4
		&& house.BaseSpawnCell.X == 1 && house.BaseSpawnCell.Y == 2);

	// Back as found.
	others->Owner = nullptr;
	delete others;
	house.Buildings.Clear();
	house.Base.BaseNodes.Clear();
	for (BuildingClass * building : {yardB, defenseB, towerB, plantB, plantB2, plantB3, limbo}) {
		Retire(*building);
	}
	rules.WallTower = nullptr;
	rules.TeamDelays.Clear();
	HouseClass::ArrayItems = savedItems;
	HouseClass::ArrayCount = savedCount;
	world.Reset();
}

} // namespace

int main()
{
	static World theWorld;
	worldPointer = &theWorld;
	RulesToTheEnd();
	Load_Strings();
	// VERIFIES 0x4FB0E0
	TestLines();
	TestKickOut();
	TestPlace();
	// VERIFIES 0x50A5C0
	TestBecomeComputer();
	SessionClass::Instance.GameMode = 0;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
