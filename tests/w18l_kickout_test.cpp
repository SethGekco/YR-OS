// BuildingClass::KickOutUnit (slot 64, wave 18, lower range): a building
// lets out an aircraft, a vehicle, a soldier or a building of the AI's
// base plan.
//
// Expected values by hand from the disassembly, on the wave 10a world (the
// building at cell (5, 5), a 1x1 foundation; MapRect {0, 0, 4, 11},
// VisibleRect {-10, -2, 30, 30}). The building's radio commands, its
// queued missions and its exit cell (slot 309) are recorded and scripted;
// other buildings that are lent the factory or are cloning vats record
// what they were asked to let out. The objects let out are the fakes.h
// recorders for Unlimbo, SetDestination, Mark and Scatter; their missions,
// facings, locations and archive targets are the real ones. The edge
// cell of an aircraft without a dock is replayed from a captured
// Randomizer twin; facings by hand (atan2 of the cell offsets, 16,383 for
// due east, 27,931 for (1, 2) cells away). Converted callees run for real
// (GetDockCoords, GetExitCoords, FlushForPlacement, the base nodes).
// Not exercised: the ion storm roads (IonSensitivesShouldBeOffline always
// answers false), an aircraft without a target or dock and the computer's
// WhereToGo orders (they reach the map's zones), a shipyard's walk off its
// own foundation and NearByLocation, the base planner's FindBuildLocation,
// and firestorm walls and walls made from a placed building.
// VERIFIES 0x443C60
#include "w12n_common.h"
#include "w12a_typerules.h"

#include "aircraft/aircraftclass.h"
#include "aircrafttype/aircrafttypeclass.h"
#include "base/baseclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "convert/colorscheme.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "map/mapclass.h"
#include "overlaytype/overlaytypeclass.h"
#include "housetype/housetypeclass.h"
#include "infantry/infantryclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "ini/cciniclass.h"
#include "library/delta4.h"
#include "library/delta6.h"
#include "library/library.h"
#include "rules/rulesclass.h"
#include "runtime/fixes.h"
#include "scenario/scenarioclass.h"
#include "session/sessionclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <cstring>
#include <utility>
#include <vector>

using namespace W12n;

namespace {

World * world = nullptr;

unsigned char const TechnoFlags = static_cast<unsigned char>(AbstractFlag::Techno)
	| static_cast<unsigned char>(AbstractFlag::Object);
unsigned char const FootFlags = TechnoFlags | static_cast<unsigned char>(AbstractFlag::Foot);

struct Site : FakeBuilding
{
	RadioCommand SendCommand(RadioCommand command, TechnoClass * target) override
	{
		Commands.emplace_back(command, target);
		return Answer;
	}
	void QueueMission(Mission mission, bool start) override
	{
		Queued.push_back(mission);
		LastQueueStart = start;
	}
	CellStruct * FindExitCell(CellStruct * result, TechnoClass * techno, CellStruct preferred) const override
	{
		++ExitsAsked;
		LastExitTechno = techno;
		LastPreferred = preferred;
		*result = Exit;
		return result;
	}
	// Recording (a lent factory, a cloning vat): what it was asked to let
	// out; otherwise the converted body.
	int KickOutUnit(TechnoClass * techno, CellStruct cell) override
	{
		if (!Recording) {
			return BuildingClass::KickOutUnit(techno, cell);
		}
		++Kicks;
		LastKicked = techno;
		LastKickCell = cell;
		FactoryAtKick = Factory;
		return KickResult;
	}
	std::vector<std::pair<RadioCommand, TechnoClass *>> Commands;
	RadioCommand Answer = RadioCommand::AnswerNegative;
	std::vector<Mission> Queued;
	bool LastQueueStart = true;
	CellStruct Exit{0, 0};
	mutable int ExitsAsked = 0;
	mutable TechnoClass * LastExitTechno = nullptr;
	mutable CellStruct LastPreferred{-1, -1};
	bool Recording = false;
	int Kicks = 0;
	TechnoClass * LastKicked = nullptr;
	CellStruct LastKickCell{-1, -1};
	FactoryClass * FactoryAtKick = nullptr;
	int KickResult = 0;
};

// Unlimbo also notes ScenarioInit at the call.
template<class Base>
struct Noting : Base
{
	bool Unlimbo(CoordStruct const & coords, DirType facing) override
	{
		InitAtUnlimbo = Unsorted::ScenarioInit;
		return Base::Unlimbo(coords, facing);
	}
	void Scatter(CoordStruct const & coords, bool ignoreMission, bool ignoreDestination) override
	{
		++Scatters;
		LastScatter = coords;
		LastScatterIgnoreMission = ignoreMission;
		LastScatterIgnoreDestination = ignoreDestination;
	}
	int InitAtUnlimbo = -1;
	int Scatters = 0;
	CoordStruct LastScatter{-1, -1, -1};
	bool LastScatterIgnoreMission = false;
	bool LastScatterIgnoreDestination = true;
};

using Plane = Noting<FakeAircraft>;
using Car = Noting<Vehicle>;
using Rider = Noting<FakeInfantry>;
using Plan = Noting<FakeBuilding>;

// A soldier type whose CreateObject hands out the test's object.
struct Cloner : InfantryTypeClass
{
	ObjectClass * CreateObject(HouseClass * owner) override
	{
		++Made;
		LastOwner = owner;
		return Product;
	}
	ObjectClass * Product = nullptr;
	int Made = 0;
	HouseClass * LastOwner = nullptr;
};

struct Things
{
	HouseTypeClass Country;
	HouseClass House;
	BuildingTypeClass Type;
	BuildingTypeClass Planned;
	BuildingTypeClass Defence;
	UnitTypeClass CarType;
	Cloner RiderType;
	AircraftTypeClass PlaneType;
	Site * Building = nullptr;
	Site * Other = nullptr;
	Plane * Aircraft = nullptr;
	Car * Unit = nullptr;
	Rider * Soldier = nullptr;
	Rider * Copy = nullptr;
	Plan * New = nullptr;
	Vehicle * Target = nullptr;
	Car * Squatter = nullptr;
};

Things * things = nullptr;
TechnoClass * links[2] = {};
CellStruct footprint[2] = {{0, 0}, {0x7FFF, 0x7FFF}};

CellStruct const Zero{0, 0};

void FreshTechno(TechnoClass & techno, TechnoTypeClass * type)
{
	techno.Owner = &things->House;
	techno.IsInPlayfield = false;
	techno.IsOnMap = false;
	techno.InLimbo = true;
	techno.IsAlive = true;
	techno.Health = 100;
	techno.Location = CoordStruct{0, 0, 0};
	techno.CurrentMission = Mission::None;
	techno.QueuedMission = Mission::None;
	techno.ArchiveTarget = nullptr;
	(void)type;
}

// The building at cell (5, 5) of the computer house, nothing special;
// both radio links taken by someone else; every object fresh.
Site & Fresh()
{
	world->Reset();
	Things & t = *things;
	Site & b = *t.Building;
	b.Type = &t.Type;
	b.Owner = &t.House;
	b.AbstractFlags = TechnoFlags;
	Place(b, Centre(5, 5));
	b.CurrentMission = Mission::Guard;
	b.ArchiveTarget = nullptr;
	b.Factory = nullptr;
	b.Commands.clear();
	b.Answer = RadioCommand::AnswerNegative;
	b.Queued.clear();
	b.Exit = Zero;
	b.ExitsAsked = 0;
	b.Recording = false;
	links[0] = t.Target;
	links[1] = t.Target;
	b.RadioLinks.Items = links;
	b.RadioLinks.Capacity = 2;
	BuildingTypeClass & type = t.Type;
	type.Strength = 100;
	type.FoundationData = footprint;
	type.Refinery = false;
	type.Weeder = false;
	type.WeaponsFactory = false;
	type.Naval = false;
	type.Hospital = false;
	type.Armory = false;
	type.Cloning = false;
	type.GDIBarracks = false;
	type.NODBarracks = false;
	type.YuriBarracks = false;
	type.Factory = AbstractType::None;
	type.ExitCoord = CoordStruct{0, 0, 0};
	t.House.IsHumanPlayer = false;
	t.House.IsInPlayerControl = false;
	t.House.ProducingAircraftTypeIndex = 3;
	t.House.ProducingUnitTypeIndex = 3;
	t.House.ProducingInfantryTypeIndex = 3;
	t.House.ProducingBuildingTypeIndex = 3;
	t.House.Base.BaseNodes.Clear();
	t.House.Base.Owner = &t.House;
	SessionClass::Instance.GameMode = 0;
	Unsorted::CurrentFrame = 100;
	Unsorted::ScenarioInit = 0;

	Plane & p = *t.Aircraft;
	FreshTechno(p, &t.PlaneType);
	p.Type = &t.PlaneType;
	p.Unlimbos = 0;
	p.UnlimboResult = true;
	p.DestinationsSet = 0;
	p.LastDestinationSet = nullptr;
	p.DockNowHeadingTo = nullptr;
	t.PlaneType.AirportBound = false;
	Car & c = *t.Unit;
	FreshTechno(c, &t.CarType);
	c.Type = &t.CarType;
	c.AbstractFlags = FootFlags;
	c.Unlimbos = 0;
	c.UnlimboResult = true;
	c.DestinationsSet = 0;
	c.LastDestinationSet = nullptr;
	c.Marks = 0;
	c.Scatters = 0;
	Rider & r = *t.Soldier;
	FreshTechno(r, &t.RiderType);
	r.Type = &t.RiderType;
	r.AbstractFlags = FootFlags;
	r.Unlimbos = 0;
	r.UnlimboResult = true;
	r.DestinationsSet = 0;
	r.LastDestinationSet = nullptr;
	r.Destination = nullptr;
	r.Scatters = 0;
	return b;
}

void TestBasics()
{
	Site & b = Fresh();
	CheckIs("no object: failed", b.BuildingClass::KickOutUnit(nullptr, Zero), 0);
	static FakeTechno bullet(AbstractType::Bullet);
	bullet.IsInPlayfield = false;
	CheckIs("a bullet: failed", b.BuildingClass::KickOutUnit(&bullet, Zero), 0);
	Check("a bullet: marked in the playfield", bullet.IsInPlayfield);
}

void TestAircraftEdge()
{
	Site & b = Fresh();
	Plane & p = *things->Aircraft;
	// No free dock and AirportBound: failed (the house's aircraft choice
	// reset first).
	things->PlaneType.AirportBound = true;
	CheckIs("airport bound without a dock: failed", b.BuildingClass::KickOutUnit(&p, Zero), 0);
	Check("airport bound: choice reset, not out", things->House.ProducingAircraftTypeIndex == -1 && p.Unlimbos == 0
		&& p.IsInPlayfield);
	things->PlaneType.AirportBound = false;

	// From the left edge: corner (-11, 12), the building 23 across (not
	// above 30): (-12 + r, 12 + r), r in 0 .. 30; facing north.
	static FakeObject target(AbstractType::Building);
	b.ArchiveTarget = &target;
	Randomizer twin = ScenarioClass::Instance->Random;
	int const r = twin.RandomRanged(0, 30);
	int const result = b.BuildingClass::KickOutUnit(&p, CellStruct{1, 1});
	CheckIs("edge: out", result, 2);
	Check("edge: at the left edge cell", p.Unlimbos == 1 && p.LastUnlimboCoords.X == (-12 + r) * 256 + 128
		&& p.LastUnlimboCoords.Y == (12 + r) * 256 + 128 && p.LastUnlimboCoords.Z == 0
		&& p.LastUnlimboFacing == DirType::North);
	Check("edge: put out in scenario-init mode, restored", p.InitAtUnlimbo == 1 && Unsorted::ScenarioInit == 0);
	Check("edge: flies to the target", p.DestinationsSet == 1 && p.LastDestinationSet == &target
		&& p.CurrentMission == Mission::Move);

	// From the right edge: the building at (15, 0) is 38 across: (18 + r,
	// -18 + r).
	Fresh();
	b.ArchiveTarget = &target;
	Place(b, Centre(15, 0));
	twin = ScenarioClass::Instance->Random;
	int const s = twin.RandomRanged(0, 30);
	CheckIs("right edge: out", b.BuildingClass::KickOutUnit(&p, Zero), 2);
	Check("right edge: at the right edge cell", p.LastUnlimboCoords.X == (18 + s) * 256 + 128
		&& p.LastUnlimboCoords.Y == (-18 + s) * 256 + 128);

	// Refused by Unlimbo: failed, ScenarioInit restored.
	Fresh();
	b.ArchiveTarget = &target;
	p.UnlimboResult = false;
	CheckIs("edge refused: failed", b.BuildingClass::KickOutUnit(&p, Zero), 0);
	Check("edge refused: nothing else", Unsorted::ScenarioInit == 0 && p.DestinationsSet == 0);
}

void TestAircraftDock()
{
	Site & b = Fresh();
	Plane & p = *things->Aircraft;
	RulesClass::Instance->PoseDir = 0x60;
	links[1] = nullptr; // a free dock
	static FakeObject target(AbstractType::Building);
	b.ArchiveTarget = &target;
	p.Location.Z = 300;
	CoordStruct dock;
	b.GetDockCoords(&dock, &p);
	CheckIs("dock: out", b.BuildingClass::KickOutUnit(&p, Zero), 2);
	Check("dock: on the dock with PoseDir", p.Unlimbos == 1 && p.LastUnlimboCoords.X == dock.X
		&& p.LastUnlimboCoords.Y == dock.Y && p.LastUnlimboCoords.Z == dock.Z
		&& p.LastUnlimboFacing == static_cast<DirType>(AircraftClass::GetPoseDir()) && p.InitAtUnlimbo == 1);
	Check("dock: linked, then tethered", b.Commands.size() == 2 && b.Commands[0].first == RadioCommand::RequestLink
		&& b.Commands[0].second == &p && b.Commands[1].first == RadioCommand::RequestTether && b.Commands[1].second == &p);
	Check("dock: moved onto the dock, heading there", p.Location.X == dock.X && p.Location.Y == dock.Y
		&& p.Location.Z == dock.Z && p.DockNowHeadingTo == &b);
	Check("dock: sent on to the target", p.DestinationsSet == 1 && p.LastDestinationSet == &target
		&& p.QueuedMission == Mission::Move && Unsorted::ScenarioInit == 0);

	// AirportBound: stays on the pad.
	Fresh();
	links[1] = nullptr;
	b.ArchiveTarget = &target;
	things->PlaneType.AirportBound = true;
	CheckIs("dock, airport bound: out", b.BuildingClass::KickOutUnit(&p, Zero), 2);
	Check("dock, airport bound: stays", p.DestinationsSet == 0 && p.QueuedMission == Mission::None);
	// Its own link counts as free.
	Fresh();
	links[0] = &p;
	CheckIs("dock already linked to it: out", b.BuildingClass::KickOutUnit(&p, Zero), 2);
	CheckIs("dock already linked: on the dock", p.Unlimbos, 1);
	// Refused: failed.
	Fresh();
	links[1] = nullptr;
	p.UnlimboResult = false;
	CheckIs("dock refused: failed", b.BuildingClass::KickOutUnit(&p, Zero), 0);
	Check("dock refused: no links", b.Commands.empty() && Unsorted::ScenarioInit == 0);
}

void TestFootBusyAndRefinery()
{
	Site & b = Fresh();
	Car & c = *things->Unit;
	// No free link at a plain building: busy, nothing reset.
	CheckIs("no free link: busy", b.BuildingClass::KickOutUnit(&c, Zero), 1);
	CheckIs("busy: the choice kept", things->House.ProducingUnitTypeIndex, 3);

	// A refinery with a free link: the vehicle out at (4, 7) (two steps:
	// (-1, 1), (0, 1)), facing 0xA0, turned south, harvesting; answers 0.
	things->Type.Refinery = true;
	links[1] = nullptr;
	CheckIs("refinery: answers 0", b.BuildingClass::KickOutUnit(&c, Zero), 0);
	Check("refinery: out at (4, 7)", c.Unlimbos == 1 && c.LastUnlimboCoords.X == 4 * 256 + 128
		&& c.LastUnlimboCoords.Y == 7 * 256 + 128 && c.LastUnlimboFacing == static_cast<DirType>(0xA0)
		&& c.InitAtUnlimbo == 1 && Unsorted::ScenarioInit == 0);
	Check("refinery: turned south, harvesting", c.PrimaryFacing.Current().Raw == 0x8000
		&& c.QueuedMission == Mission::Harvest);
	CheckIs("refinery: the unit choice reset", things->House.ProducingUnitTypeIndex, -1);
	// A soldier is scattered.
	Rider & r = *things->Soldier;
	CheckIs("refinery, soldier: failed", b.BuildingClass::KickOutUnit(&r, Zero), 0);
	Check("refinery, soldier: scattered", r.Scatters == 1 && r.LastScatter.X == 0 && r.LastScatter.Y == 0
		&& r.LastScatter.Z == 0 && r.LastScatterIgnoreMission && !r.LastScatterIgnoreDestination && r.Unlimbos == 0);
	CheckIs("refinery, soldier: the infantry choice reset", things->House.ProducingInfantryTypeIndex, -1);
	// Refused: still 0, ScenarioInit back.
	Fresh();
	things->Type.Weeder = true;
	links[1] = nullptr;
	c.UnlimboResult = false;
	CheckIs("weeder refused: 0", b.BuildingClass::KickOutUnit(&c, Zero), 0);
	Check("weeder refused: not harvesting", c.QueuedMission == Mission::None && Unsorted::ScenarioInit == 0);

	// Library Delta 4 (Phobos 0.4): a naval vehicle out clears the naval
	// choice and keeps the other; one the other choice names clears it.
	Fresh();
	things->Type.Refinery = true;
	links[1] = nullptr;
	things->CarType.Naval = true;
	things->CarType.ArrayIndex = 7;
	Library::Clear();
	Library::Select(Library::Id::Delta4);
	Library::Delta4::Set_Naval_Pick(&things->House, 7);
	b.BuildingClass::KickOutUnit(&c, Zero);
	Check("delta4 naval out: the naval choice cleared, the other kept",
		Library::Delta4::Naval_Pick(&things->House) == -1 && things->House.ProducingUnitTypeIndex == 3);
	Fresh();
	things->Type.Refinery = true;
	links[1] = nullptr;
	things->House.ProducingUnitTypeIndex = 7;
	Library::Delta4::Set_Naval_Pick(&things->House, 7);
	b.BuildingClass::KickOutUnit(&c, Zero);
	Check("delta4 naval out, named by the other choice: that one cleared",
		Library::Delta4::Naval_Pick(&things->House) == 7 && things->House.ProducingUnitTypeIndex == -1);
	Library::Delta4::Set_Naval_Pick(&things->House, -1);
	Library::Clear();
	things->CarType.Naval = false;
	things->CarType.ArrayIndex = 0;
}

void TestWarFactory()
{
	Site & b = Fresh();
	Car & c = *things->Unit;
	things->Type.WeaponsFactory = true;
	things->Type.ExitCoord = CoordStruct{100, 50, 7};
	static FakeObject target(AbstractType::Building);
	b.ArchiveTarget = &target;
	CheckIs("war factory: out", b.BuildingClass::KickOutUnit(&c, Zero), 2);
	CoordStruct const exit{b.Location.X + 100, b.Location.Y + 50, b.Location.Z + 7};
	Check("war factory: at the exit, facing east", c.Unlimbos == 1 && c.LastUnlimboCoords.X == exit.X
		&& c.LastUnlimboCoords.Y == exit.Y && c.LastUnlimboCoords.Z == exit.Z
		&& c.LastUnlimboFacing == static_cast<DirType>(0x40) && c.InitAtUnlimbo == 1);
	Check("war factory: marked up and down, moved there", c.Marks == 2 && c.LastMark == MarkType::Down
		&& c.Location.X == exit.X && c.Location.Y == exit.Y && c.Location.Z == exit.Z);
	Check("war factory: linked, tethered, unloading", b.Commands.size() == 2
		&& b.Commands[0].first == RadioCommand::RequestLink && b.Commands[1].first == RadioCommand::RequestTether
		&& b.Commands[1].second == &c && b.Queued == std::vector<Mission>{Mission::Unload} && !b.LastQueueStart);
	Check("war factory: the target handed on", c.ArchiveTarget == &target && Unsorted::ScenarioInit == 0);

	// Unloading: an idle factory of the same type lets it out with this
	// one's factory lent.
	Fresh();
	things->Type.WeaponsFactory = true;
	b.CurrentMission = Mission::Unload;
	Site & o = *things->Other;
	o.Type = &things->Type;
	o.Owner = &things->House;
	o.CurrentMission = Mission::Guard;
	o.Factory = nullptr;
	o.Recording = true;
	o.Kicks = 0;
	o.KickResult = 2;
	FactoryClass * const lent = reinterpret_cast<FactoryClass *>(0x40); // only passed around
	b.Factory = lent;
	BuildingClass * buildings[2] = {&b, &o};
	LentArray<BuildingClass *> lentBuildings(things->House.Buildings, buildings, 2);
	CheckIs("unloading: the other factory's answer", b.BuildingClass::KickOutUnit(&c, CellStruct{3, 4}), 2);
	Check("unloading: the other was asked with the zero cell and the lent factory", o.Kicks == 1
		&& o.LastKicked == &c && o.LastKickCell.X == 0 && o.LastKickCell.Y == 0 && o.FactoryAtKick == lent);
	Check("unloading: the factories back", b.Factory == lent && o.Factory == nullptr && c.Unlimbos == 0);
	// The other one busy: busy.
	o.CurrentMission = Mission::Unload;
	CheckIs("unloading, no idle factory: busy", b.BuildingClass::KickOutUnit(&c, Zero), 1);
	CheckIs("unloading, no idle factory: not asked", o.Kicks, 1);
	o.CurrentMission = Mission::Guard;
	o.Factory = lent;
	CheckIs("unloading, the other one producing: busy", b.BuildingClass::KickOutUnit(&c, Zero), 1);
	o.Factory = nullptr;
	o.Type = &things->Planned;
	CheckIs("unloading, another type: busy", b.BuildingClass::KickOutUnit(&c, Zero), 1);
	b.Factory = nullptr;

	// Library Delta 4 (Phobos 0.4): a factory still being built lets
	// nothing out (gamemd: out inside it); Delta 3 keeps gamemd's way.
	Library::Clear();
	Library::Select(Library::Id::Delta4);
	Fresh();
	things->Type.WeaponsFactory = true;
	things->Type.Factory = AbstractType::UnitType;
	b.CurrentMission = Mission::Construction;
	CheckIs("delta4: being built: busy", b.BuildingClass::KickOutUnit(&c, Zero), 1);
	Check("delta4: being built: nothing done", c.Unlimbos == 0 && b.Commands.empty() && b.Queued.empty()
		&& things->House.ProducingUnitTypeIndex == 3);
	b.CurrentMission = Mission::Guard;
	CheckIs("delta4: built: out", b.BuildingClass::KickOutUnit(&c, Zero), 2);
	Fresh();
	things->Type.WeaponsFactory = true;
	things->Type.Factory = AbstractType::None;
	b.CurrentMission = Mission::Construction;
	CheckIs("delta4: no Factory=: out", b.BuildingClass::KickOutUnit(&c, Zero), 2);
	Library::Clear();
	Library::Select(Library::Id::Delta3);
	Fresh();
	things->Type.WeaponsFactory = true;
	things->Type.Factory = AbstractType::UnitType;
	b.CurrentMission = Mission::Construction;
	CheckIs("delta3: being built: out", b.BuildingClass::KickOutUnit(&c, Zero), 2);
	Library::Clear();
	things->Type.Factory = AbstractType::None;
}

void TestShipyard()
{
	Site & b = Fresh();
	Car & c = *things->Unit;
	things->Type.WeaponsFactory = true;
	things->Type.Naval = true;
	static FakeObject target(AbstractType::Building);
	target.Location = Centre(9, 5);
	b.ArchiveTarget = &target;
	CellClass * const cell = MapClass::Instance.GetCellAt(CellStruct{5, 5});
	cell->Land = LandType::Water;
	links[0] = nullptr;
	links[1] = nullptr;
	CoordStruct expected;
	cell->GetCoords(&expected);
	CoordStruct cellCoords;
	cell->GetCellCoords(&cellCoords);
	CheckIs("shipyard: out", b.BuildingClass::KickOutUnit(&c, Zero), 2);
	Check("shipyard: no link, so it unloads", b.Queued == std::vector<Mission>{Mission::Unload});
	Check("shipyard: on the water cell, facing east", c.Unlimbos == 1 && c.LastUnlimboCoords.X == expected.X
		&& c.LastUnlimboCoords.Y == expected.Y && c.LastUnlimboCoords.Z == expected.Z
		&& c.LastUnlimboFacing == static_cast<DirType>(0x40) && c.InitAtUnlimbo == 0);
	Check("shipyard: sent to the target", c.DestinationsSet == 1 && c.LastDestinationSet == &target
		&& c.QueuedMission == Mission::Move);
	Check("shipyard: moved onto the cell", c.Marks == 2 && c.LastMark == MarkType::Down
		&& c.Location.X == cellCoords.X && c.Location.Y == cellCoords.Y && c.Location.Z == cellCoords.Z);
	// Linked already: no unloading; refused: failed.
	Fresh();
	things->Type.WeaponsFactory = true;
	things->Type.Naval = true;
	b.ArchiveTarget = &target;
	cell->Land = LandType::Water;
	links[1] = nullptr;
	c.UnlimboResult = false;
	CheckIs("shipyard refused: failed", b.BuildingClass::KickOutUnit(&c, Zero), 0);
	Check("shipyard linked: no unloading", b.Queued.empty() && c.DestinationsSet == 0);
}

void TestExitCell()
{
	Site & b = Fresh();
	Car & c = *things->Unit;
	things->Type.Factory = AbstractType::UnitType;
	links[1] = nullptr;
	things->House.IsHumanPlayer = true;
	// No exit: failed.
	CheckIs("no exit cell: failed", b.BuildingClass::KickOutUnit(&c, CellStruct{8, 9}), 0);
	Check("no exit cell: asked toward the cell", b.ExitsAsked == 1 && b.LastExitTechno == &c && b.LastPreferred.X == 8
		&& b.LastPreferred.Y == 9 && c.Unlimbos == 0);
	// East at (7, 5): out on (6, 5) facing east (64), moving to (7, 5).
	b.Exit = CellStruct{7, 5};
	CheckIs("exit: out", b.BuildingClass::KickOutUnit(&c, CellStruct{8, 9}), 2);
	Check("exit: on the building's edge cell, facing east", c.Unlimbos == 1 && c.LastUnlimboCoords.X == 6 * 256 + 128
		&& c.LastUnlimboCoords.Y == 5 * 256 + 128 && c.LastUnlimboCoords.Z == 0
		&& c.LastUnlimboFacing == static_cast<DirType>(64) && c.InitAtUnlimbo == 1 && Unsorted::ScenarioInit == 0);
	Check("exit: moving to the exit cell", c.QueuedMission == Mission::Move && c.DestinationsSet == 1
		&& c.LastDestinationSet == MapClass::Instance.GetCellAt(CellStruct{7, 5}));
	Check("exit, human: no orders after", c.ArchiveTarget == nullptr && b.Commands.empty());
	// Before the near side: one step in.
	b.Exit = CellStruct{4, 4};
	b.BuildingClass::KickOutUnit(&c, Zero);
	Check("exit (4, 4): on (5, 5)", c.LastUnlimboCoords.X == 5 * 256 + 128 && c.LastUnlimboCoords.Y == 5 * 256 + 128);
	// Refused: failed.
	c.UnlimboResult = false;
	CheckIs("exit refused: failed", b.BuildingClass::KickOutUnit(&c, Zero), 0);
	CheckIs("exit refused: ScenarioInit back", Unsorted::ScenarioInit, 0);
}

void TestBarracks()
{
	Site & b = Fresh();
	Rider & r = *things->Soldier;
	BuildingTypeClass & type = things->Type;
	type.Factory = AbstractType::InfantryType;
	type.GDIBarracks = true;
	type.ExitCoord = CoordStruct{10, 20, 3};
	links[1] = nullptr;
	things->House.IsHumanPlayer = true;
	static FakeObject target(AbstractType::Building);
	b.ArchiveTarget = &target;
	// A cloning vat gets a copy.
	Site & vat = *things->Other;
	vat.Type = &things->Planned;
	vat.Owner = &things->House;
	vat.Recording = true;
	vat.Kicks = 0;
	Rider & copy = *things->Copy;
	things->RiderType.Product = &copy;
	things->RiderType.Made = 0;
	BuildingClass * vats[1] = {&vat};
	LentArray<BuildingClass *> lentVats(things->House.CloningVats, vats, 1);
	// Heading somewhere already.
	static FakeObject away(AbstractType::Building);
	r.Destination = &away;
	b.Exit = CellStruct{6, 7}; // (1, 2) from the corner: the GDI exit
	b.Answer = RadioCommand::AnswerPositive;
	CheckIs("barracks: out", b.BuildingClass::KickOutUnit(&r, CellStruct{9, 9}), 2);
	Check("barracks: the exit asked with the zero cell", b.ExitsAsked == 1 && b.LastPreferred.X == 0
		&& b.LastPreferred.Y == 0);
	Check("barracks: a copy for the vat", things->RiderType.Made == 1 && things->RiderType.LastOwner == &things->House
		&& vat.Kicks == 1 && vat.LastKicked == &copy && vat.LastKickCell.X == 0 && vat.LastKickCell.Y == 0);
	Check("barracks: on (5, 6) moved by ExitCoord, facing 109", r.Unlimbos == 1
		&& r.LastUnlimboCoords.X == 5 * 256 + 128 + 10 && r.LastUnlimboCoords.Y == 6 * 256 + 128 + 20
		&& r.LastUnlimboCoords.Z == 3 && r.LastUnlimboFacing == static_cast<DirType>(109) && r.InitAtUnlimbo == 1);
	Check("barracks: its old destination kept, moving out first", r.ArchiveTarget == &away
		&& r.QueuedMission == Mission::Move && r.DestinationsSet == 1
		&& r.LastDestinationSet == MapClass::Instance.GetCellAt(CellStruct{6, 7}));
	Check("barracks: linked, told to unload", b.Commands.size() == 2 && b.Commands[0].first == RadioCommand::RequestLink
		&& b.Commands[1].first == RadioCommand::RequestUnload && b.Commands[1].second == &r
		&& Unsorted::ScenarioInit == 0);

	// Without a destination: the building's target kept, not sent; the
	// link refused: no unload. A cloning vat itself makes no copies; the
	// NOD exit (2, 2) is not the GDI barracks'.
	Fresh();
	type.Factory = AbstractType::InfantryType;
	type.Cloning = true;
	type.GDIBarracks = true;
	type.ExitCoord = CoordStruct{10, 20, 3};
	links[1] = nullptr;
	things->House.IsHumanPlayer = true;
	b.ArchiveTarget = &target;
	vat.Kicks = 0;
	things->RiderType.Made = 0;
	b.Exit = CellStruct{7, 7};
	CheckIs("vat: out", b.BuildingClass::KickOutUnit(&r, Zero), 2);
	Check("vat: no copies", things->RiderType.Made == 0 && vat.Kicks == 0);
	Check("vat: on (6, 6), not moved by ExitCoord", r.LastUnlimboCoords.X == 6 * 256 + 128
		&& r.LastUnlimboCoords.Y == 6 * 256 + 128 && r.LastUnlimboCoords.Z == 0);
	Check("vat: the building's target, not sent", r.ArchiveTarget == &target && r.DestinationsSet == 0
		&& r.QueuedMission == Mission::None);
	Check("vat: only linked", b.Commands.size() == 1 && b.Commands[0].first == RadioCommand::RequestLink);
	// No exit: failed (after the target was handed on).
	b.Exit = Zero;
	r.ArchiveTarget = nullptr;
	CheckIs("barracks, no exit: failed", b.BuildingClass::KickOutUnit(&r, Zero), 0);
	Check("barracks, no exit: the target handed on", r.ArchiveTarget == &target);

	// LIBRARY Delta6 BarracksExitCell=2,2 (Phobos 0.5): ExitCoord= at that
	// cell, not at the GDI door.
	CCINIClass ini;
	std::strcpy(type.ID, "D6KICKBAR");
	ini.WriteString("D6KICKBAR", "BarracksExitCell", "2,2");
	for (int pass = 0; pass < 2; ++pass) {
		Fresh();
		Library::Clear();
		Library::Select(Library::Id::Delta6);
		Library::Read_Techno_Type(&type, &ini);
		type.Factory = AbstractType::InfantryType;
		type.Cloning = true;
		type.GDIBarracks = true;
		type.ExitCoord = CoordStruct{10, 20, 3};
		links[1] = nullptr;
		things->House.IsHumanPlayer = true;
		b.ArchiveTarget = &target;
		b.Exit = pass == 0 ? CellStruct{7, 7} : CellStruct{6, 7};
		CheckIs("delta6 BarracksExitCell=: out", b.BuildingClass::KickOutUnit(&r, Zero), 2);
		if (pass == 0) {
			Check("delta6 BarracksExitCell=2,2: (2, 2) moved by ExitCoord", r.LastUnlimboCoords.X == 6 * 256 + 128 + 10
				&& r.LastUnlimboCoords.Y == 6 * 256 + 128 + 20 && r.LastUnlimboCoords.Z == 3);
		} else {
			Check("delta6 BarracksExitCell=2,2: the GDI door not moved", r.LastUnlimboCoords.X == 5 * 256 + 128
				&& r.LastUnlimboCoords.Y == 6 * 256 + 128 && r.LastUnlimboCoords.Z == 0);
		}
	}
	// LIBRARY Delta6 Cloning.Powered= (Phobos 0.5; yes): an offline vat
	// makes no copy of the barracks' soldier; =no a copy all the same.
	char savedVat[sizeof things->Planned.ID];
	std::memcpy(savedVat, things->Planned.ID, sizeof savedVat);
	std::strcpy(things->Planned.ID, "D6KICKVAT");
	bool const vatPower = vat.HasPower;
	CCINIClass vatIni;
	vatIni.WriteString("D6KICKVAT", "Cloning.Powered", "no");
	for (int pass = 0; pass < 2; ++pass) {
		Fresh();
		Library::Clear();
		Library::Select(Library::Id::Delta6);
		if (pass == 1) {
			Library::Read_Techno_Type(&things->Planned, &vatIni);
		}
		type.Factory = AbstractType::InfantryType;
		type.Cloning = false;
		type.GDIBarracks = true;
		type.ExitCoord = CoordStruct{10, 20, 3};
		links[1] = nullptr;
		things->House.IsHumanPlayer = true;
		b.ArchiveTarget = &target;
		vat.Type = &things->Planned;
		vat.Owner = &things->House;
		vat.Recording = true;
		vat.Kicks = 0;
		vat.HasPower = false;
		things->RiderType.Product = &copy;
		things->RiderType.Made = 0;
		b.Exit = CellStruct{6, 7};
		b.Answer = RadioCommand::AnswerPositive;
		CheckIs("delta6 offline vat: out", b.BuildingClass::KickOutUnit(&r, CellStruct{9, 9}), 2);
		if (pass == 0) {
			Check("delta6 offline vat: no copy", things->RiderType.Made == 0 && vat.Kicks == 0);
		} else {
			Check("delta6 Cloning.Powered=no: a copy", things->RiderType.Made == 1 && vat.Kicks == 1);
		}
	}
	vat.HasPower = vatPower;
	std::memcpy(things->Planned.ID, savedVat, sizeof savedVat);
	Library::Clear();
	things->RiderType.Product = nullptr;
}

void TestBasePlan()
{
	Site & b = Fresh();
	Plan & n = *things->New;
	BuildingTypeClass & planned = things->Planned;
	n.Type = &planned;
	n.Owner = &things->House;
	n.AbstractFlags = TechnoFlags;
	n.Unlimbos = 0;
	n.UnlimboResult = true;
	n.CurrentMission = Mission::Guard;
	n.QueuedMission = Mission::None;
	n.Location = Centre(3, 3);
	planned.FoundationData = footprint;
	std::strcpy(planned.PowersUpBuilding, "GAPOWR"); // an upgrade: its node's cell is used
	things->Defence.IsBaseDefense = true;
	BuildingTypeClass * types[2] = {&planned, &things->Defence};
	LentArray<BuildingTypeClass *> lentTypes(BuildingTypeClass::Array, types, 2);
	planned.ArrayIndex = 0;
	things->Defence.ArrayIndex = 1;
	things->House.ProducingBuildingTypeIndex = 0;

	// A human's building: failed.
	things->House.IsHumanPlayer = true;
	CheckIs("human: failed", b.BuildingClass::KickOutUnit(&n, Zero), 0);
	CheckIs("human: the choice kept", things->House.ProducingBuildingTypeIndex, 0);
	things->House.IsHumanPlayer = false;

	// At its node's cell (7, 7): placed.
	DynamicVectorClass<BaseNodeClass> & nodes = things->House.Base.BaseNodes;
	auto plan = [&](std::initializer_list<BaseNodeClass> list) {
		nodes.Clear();
		for (BaseNodeClass const & node : list) {
			nodes.AddItem(node);
		}
	};
	plan({BaseNodeClass{0, CellStruct{7, 7}, false, 0}, BaseNodeClass{1, CellStruct{9, 9}, false, 0}});
	CheckIs("node: placed", b.BuildingClass::KickOutUnit(&n, Zero), 2);
	Check("node: at its cell, facing north", n.Unlimbos == 1 && n.LastUnlimboCoords.X == 7 * 256 + 128
		&& n.LastUnlimboCoords.Y == 7 * 256 + 128 && n.LastUnlimboCoords.Z == 0
		&& n.LastUnlimboFacing == DirType::North && n.InitAtUnlimbo == 0);
	Check("node: the choice reset, nodes kept", things->House.ProducingBuildingTypeIndex == -1 && nodes.Count == 2
		&& nodes.Items[1].MapCoords.X == 9);
	Check("node: the factory not told (gamemd)", b.RadioCommandsReceived == 0);
	// LIBRARY Delta6 (Phobos 0.5's fix): told the production is over, as a
	// human's placement tells it (BuildingClass::ReceiveCommand, tested on
	// its own: Guard queued, a construction yard's ProductionAnim).
	plan({BaseNodeClass{0, CellStruct{7, 7}, false, 0}, BaseNodeClass{1, CellStruct{9, 9}, false, 0}});
	things->House.ProducingBuildingTypeIndex = 0;
	Library::Select(Library::Id::Delta6);
	CheckIs("node, delta6: placed", b.BuildingClass::KickOutUnit(&n, Zero), 2);
	Library::Clear();
	Check("node, delta6: the factory told", b.RadioCommandsReceived == 1
		&& b.LastRadioCommandReceived == RadioCommand::RequestEndProduction);
	b.RadioCommandsReceived = 0;

	// LIBRARY Delta6 [AI] AIForbidConYard= (Phobos 0.5): a construction
	// yard is not put down and its node goes; without the key it is.
	{
		CCINIClass ini;
		ini.WriteString("AI", "AIForbidConYard", "yes");
		planned.ConstructionYard = true;
		plan({BaseNodeClass{0, CellStruct{7, 7}, false, 0}, BaseNodeClass{1, CellStruct{9, 9}, false, 0}});
		n.Unlimbos = 0;
		Library::Select(Library::Id::Delta6);
		CheckIs("delta6, yard without the key: placed", b.BuildingClass::KickOutUnit(&n, Zero), 2);
		Library::Read_General(&ini);
		plan({BaseNodeClass{0, CellStruct{7, 7}, false, 0}, BaseNodeClass{1, CellStruct{9, 9}, false, 0}});
		n.Unlimbos = 0;
		things->House.ProducingBuildingTypeIndex = 0;
		CheckIs("delta6 AIForbidConYard=yes: refused", b.BuildingClass::KickOutUnit(&n, Zero), 0);
		Check("delta6 AIForbidConYard=yes: not made, its node gone, the choice reset", n.Unlimbos == 0
			&& nodes.Count == 1 && nodes.Items[0].BuildingTypeIndex == 1
			&& things->House.ProducingBuildingTypeIndex == -1);
		Library::Clear();
		Library::Select(Library::Id::Delta5);
		Library::Read_General(&ini);
		plan({BaseNodeClass{0, CellStruct{7, 7}, false, 0}, BaseNodeClass{1, CellStruct{9, 9}, false, 0}});
		CheckIs("delta5 AIForbidConYard=yes: not read, placed", b.BuildingClass::KickOutUnit(&n, Zero), 2);
		Library::Clear();
		planned.ConstructionYard = false;
		b.RadioCommandsReceived = 0;
	}

	// LIBRARY Delta6 [AI] AICleanWallNode= (Phobos 0.5): a wall with no
	// ProtectWithWall building of the house within two cells is not put
	// down and its node goes; the factory building, made ProtectWithWall
	// and standing in (6, 6), lets the wall at (7, 7) go down.
	{
		CCINIClass ini;
		ini.WriteString("AI", "AICleanWallNode", "yes");
		planned.Wall = true;
		// Its overlay (a wall node is built when its cell holds it; not a
		// Wall= overlay, so the placed wall is not made one here).
		static OverlayTypeClass overlay;
		overlay.ArrayIndex = 7;
		overlay.Wall = false;
		planned.ToOverlay = &overlay;
		bool const active = Game::IsActive;
		Game::IsActive = true;
		Library::Select(Library::Id::Delta6);
		Library::Read_General(&ini);
		plan({BaseNodeClass{0, CellStruct{7, 7}, false, 0}, BaseNodeClass{1, CellStruct{9, 9}, false, 0}});
		n.Unlimbos = 0;
		CheckIs("delta6 AICleanWallNode=yes, nothing around: refused", b.BuildingClass::KickOutUnit(&n, Zero), 0);
		Check("delta6 AICleanWallNode=yes, nothing around: not made, its node gone", n.Unlimbos == 0
			&& nodes.Count == 1 && nodes.Items[0].BuildingTypeIndex == 1);
		CellClass * const near = MapClass::Instance.GetCellAt(CellStruct{6, 6});
		near->FirstObject = &b;
		b.NextObject = nullptr;
		plan({BaseNodeClass{0, CellStruct{7, 7}, false, 0}, BaseNodeClass{1, CellStruct{9, 9}, false, 0}});
		CheckIs("delta6, a building around that is not ProtectWithWall: refused", b.BuildingClass::KickOutUnit(&n, Zero), 0);
		things->Type.ProtectWithWall = true;
		plan({BaseNodeClass{0, CellStruct{7, 7}, false, 0}, BaseNodeClass{1, CellStruct{9, 9}, false, 0}});
		CheckIs("delta6, a ProtectWithWall building two cells off: placed", b.BuildingClass::KickOutUnit(&n, Zero), 2);
		Check("delta6, ProtectWithWall around: made, nodes kept", n.Unlimbos == 1 && nodes.Count == 2);
		near->FirstObject = nullptr;
		CellClass * const far = MapClass::Instance.GetCellAt(CellStruct{4, 4});
		far->FirstObject = &b;
		plan({BaseNodeClass{0, CellStruct{7, 7}, false, 0}, BaseNodeClass{1, CellStruct{9, 9}, false, 0}});
		CheckIs("delta6, the building three cells off: refused", b.BuildingClass::KickOutUnit(&n, Zero), 0);
		far->FirstObject = nullptr;
		things->Type.ProtectWithWall = false;
		Library::Clear();
		Game::IsActive = active;
		planned.Wall = false;
		planned.ToOverlay = nullptr;
		b.RadioCommandsReceived = 0;
	}

	// A wall tower takes the next defence node's place (the tower's
	// cell, from its Location).
	RulesClass::Instance->WallTower = &planned;
	plan({BaseNodeClass{0, CellStruct{7, 7}, false, 0}, BaseNodeClass{1, CellStruct{9, 9}, false, 0}});
	CheckIs("wall tower: placed", b.BuildingClass::KickOutUnit(&n, Zero), 2);
	Check("wall tower: the defence node moved to it", nodes.Items[1].MapCoords.X == 3
		&& nodes.Items[1].MapCoords.Y == 3 && nodes.Items[0].MapCoords.X == 7);
	RulesClass::Instance->WallTower = nullptr;

	// The building waiting to be built: the next mission taken.
	plan({BaseNodeClass{0, CellStruct{7, 7}, false, 0}});
	n.CurrentMission = Mission::None;
	n.QueuedMission = Mission::Construction;
	b.BuildingClass::KickOutUnit(&n, Zero);
	Check("waiting for construction: started", n.CurrentMission == Mission::Construction);

	// Something on the cell (an overlay): refused; the nodes at that cell
	// forgotten.
	plan({BaseNodeClass{0, CellStruct{7, 7}, false, 0}, BaseNodeClass{1, CellStruct{7, 7}, false, 0},
		BaseNodeClass{1, CellStruct{9, 9}, false, 0}});
	CellClass * const cell = MapClass::Instance.GetCellAt(CellStruct{7, 7});
	cell->OverlayTypeIndex = 5;
	n.Unlimbos = 0;
	CheckIs("overlay: refused", b.BuildingClass::KickOutUnit(&n, Zero), 0);
	Check("overlay: the nodes at (7, 7) forgotten", n.Unlimbos == 0 && nodes.Count == 3
		&& nodes.Items[0].MapCoords.X == 0 && nodes.Items[0].MapCoords.Y == 0 && nodes.Items[1].MapCoords.X == 0
		&& nodes.Items[2].MapCoords.X == 9);
	cell->OverlayTypeIndex = -1;
	// A gate's node goes instead.
	planned.Gate = true;
	plan({BaseNodeClass{1, CellStruct{9, 9}, false, 0}, BaseNodeClass{0, CellStruct{7, 7}, false, 0}});
	n.UnlimboResult = false;
	CheckIs("gate refused by Unlimbo: refused", b.BuildingClass::KickOutUnit(&n, Zero), 0);
	Check("gate refused: its node gone", nodes.Count == 1 && nodes.Items[0].BuildingTypeIndex == 1);
	planned.Gate = false;
	n.UnlimboResult = true;

	// A friendly vehicle in the way is moved along: busy; in a
	// multiplayer game a node that failed more than
	// MaximumBuildingPlacementFailures times goes.
	Car & squatter = *things->Squatter;
	FreshTechno(squatter, &things->CarType);
	squatter.Type = &things->CarType;
	squatter.AbstractFlags = FootFlags;
	squatter.Scatters = 0;
	squatter.Destination = nullptr;
	squatter.NextObject = nullptr;
	Place(squatter, Centre(7, 7));
	cell->FirstObject = &squatter;
	RulesClass::Instance->MaximumBuildingPlacementFailures = 5;
	plan({BaseNodeClass{0, CellStruct{7, 7}, false, 4}});
	CheckIs("in the way: busy", b.BuildingClass::KickOutUnit(&n, Zero), 1);
	Check("in the way: moved along, one more failure", squatter.Scatters == 1 && nodes.Count == 1
		&& nodes.Items[0].Attempts == 5);
	SessionClass::Instance.GameMode = 1;
	plan({BaseNodeClass{0, CellStruct{7, 7}, false, 5}});
	CheckIs("in the way, multiplayer: busy", b.BuildingClass::KickOutUnit(&n, Zero), 1);
	CheckIs("in the way, failed too often: node gone", nodes.Count, 0);
	SessionClass::Instance.GameMode = 0;
	cell->FirstObject = nullptr;

	// An upgrade without a node and nothing to upgrade: failed; the
	// executable drops node -1 from the empty list (RemoveItem checks the
	// upper bound only), leaving the count at -1 (by hand from 0x443C60;
	// under FIX DropNodeBelowList the list is left alone).
	nodes.Clear();
	n.Unlimbos = 0;
	CheckIs("upgrade, nowhere: failed", b.BuildingClass::KickOutUnit(&n, Zero), 0);
	Check("upgrade, nowhere: nothing made, the count -1", n.Unlimbos == 0 && nodes.Count == (Fixes::Enabled ? 0 : -1));
	nodes.Count = 0;
	nodes.Clear();
}

} // namespace

int main()
{
	RulesToTheEnd(); // types die announcing themselves to the rules
	world = new World;
	things = new Things; // never deleted
	things->Country.IncomeMult = 1.0f;
	things->House.Type = &things->Country;
	things->House.ArrayIndex = 0;
	static ColorScheme scheme;
	things->House.ColorSchemeIndex = scheme.ArrayIndex - 1;
	things->CarType.Strength = 100;
	things->RiderType.Strength = 100;
	things->PlaneType.Strength = 100;
	things->Planned.Strength = 100;
	things->Building = new Site;
	things->Other = new Site;
	things->Aircraft = new Plane;
	things->Unit = new Car;
	things->Soldier = new Rider;
	things->Copy = new Rider;
	things->New = new Plan;
	things->Target = new Vehicle;
	things->Squatter = new Car;
	TestBasics();
	TestAircraftEdge();
	TestAircraftDock();
	TestFootBusyAndRefinery();
	TestWarFactory();
	TestShipyard();
	TestExitCell();
	TestBarracks();
	TestBasePlan();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w18l_kickout: all passed\n");
	return 0;
}
