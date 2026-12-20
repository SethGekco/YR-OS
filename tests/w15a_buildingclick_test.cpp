// VERIFIES 0x4436F0 (BuildingClass::CellClickedAction)
// VERIFIES 0x443410 (BuildingClass::ObjectClickedAction)
// VERIFIES 0x459C20 (BuildingClass::VoiceDeploy)
// A building's answer to the player's click on a cell or an object (slots
// 80 and 81) and its deploy voice (slot 219), wave 15a, on the wave 10a
// ground. Expected values by hand from the disassembly. ClickedMission
// (slot 222) is a recorder here (its body is tested in
// w15a_clickedmission_test); the rally point is the real SetRallypoint
// (0x443860), seen as the Archive event it queues.
#include "w10a_world.h"
#include "w12a_typerules.h"

#include "bomb/bombclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "event/eventclass.h"
#include "ground/groundtype.h"
#include "housetype/housetypeclass.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "runtime/fixes.h"
#include "session/sessionclass.h"
#include "unittype/unittypeclass.h"

#include <cstring>

using namespace W10a;

namespace {

unsigned char const KindCell = 11;     // TargetClass's kind for a cell
unsigned char const KindAbstract = 52; // and for an object
int const ActionMove = 1;
int const ActionSelf = 4;
int const ActionAttack = 5;
int const ActionHarvest = 6;
int const ActionDetonate = 0x37;

EventQueue<128> & Out()
{
	return EventClass::OutList;
}

void ClearOut()
{
	Out().Count = 0;
	Out().Head = 0;
	Out().Tail = 0;
}

bool Is(EventTarget const & target, int id, unsigned char kind)
{
	return target.ID == id && target.RTTI == kind;
}

// The cost of moving as `speedType` over clear ground (0 forbids it).
float & ClearCost(int speedType)
{
	return GroundType::Array[static_cast<int>(LandType::Clear)].Cost[speedType];
}

// A building whose ClickedMission (slot 222) and occupant count (slot 258)
// the test sees and sets.
class Clicked : public FakeBuilding
{
public:
	bool ClickedMission(Mission mission, AbstractClass * target, AbstractClass * cell, AbstractClass * nearest) override
	{
		++Clicks;
		LastMission = mission;
		LastTarget = target;
		LastCell = cell;
		LastNearest = nearest;
		return true;
	}
	int GetOccupantCount() const override { return OccupantAnswer; }
	~Clicked() override { Retire(*this); }
	void Forget()
	{
		Clicks = 0;
		LastMission = Mission::None;
		LastTarget = nullptr;
		LastCell = nullptr;
		LastNearest = nullptr;
	}
	int Clicks = 0;
	Mission LastMission = Mission::None;
	AbstractClass * LastTarget = nullptr;
	AbstractClass * LastCell = nullptr;
	AbstractClass * LastNearest = nullptr;
	int OccupantAnswer = 0;
};

struct Owner
{
	Owner()
	{
		House.Type = &Country;
		House.ArrayIndex = 3;
	}
	HouseTypeClass Country;
	HouseClass House;
};

// The building's cell is (6, 6): its Location is that cell's corner.
void Stand(Clicked & building, BuildingTypeClass & type, HouseClass & house)
{
	building.Type = &type;
	building.Owner = &house;
	building.Location = CoordStruct{6 * 256, 6 * 256, 0};
	building.Health = 100;
}

bool Archive(EventClass const & event, BuildingClass const & from, int id, unsigned char kind)
{
	return event.Type == EventType::Archive && event.HouseIndex == 3
		&& Is(event.Archive.Whom1, from.Fetch_ID(), KindAbstract) && Is(event.Archive.Whom2, id, kind);
}

bool OneTarget(EventClass const & event, EventType type, int house, BuildingClass const & whom)
{
	return event.Type == type && event.HouseIndex == house && Is(event.Target.Whom, whom.Fetch_ID(), KindAbstract);
}

void TestCellClicked(World & world)
{
	world.Reset();
	ClearOut();
	float const oldFoot = ClearCost(0);
	ClearCost(0) = 1.0f;
	Owner owner;
	BuildingTypeClass type;
	type.Strength = 100;
	type.Shape = Foundation::_2x2;
	UnitTypeClass mcv;
	Clicked building;
	Stand(building, type, owner.House);
	CellStruct target{8, 8};
	CellStruct other{1, 1};
	auto click = [&](int action) {
		ClearOut();
		building.Forget();
		return building.BuildingClass::CellClickedAction(action, &target, &other, false);
	};

	Check("cell: attack", click(ActionAttack) && building.Clicks == 1 && building.LastMission == Mission::Attack
		&& building.LastTarget == &world.At(8, 8) && building.LastCell == nullptr && building.LastNearest == nullptr
		&& Out().Count == 0);
	Check("cell: another action does nothing", click(3) && building.Clicks == 0 && Out().Count == 0);
	Check("cell: move, a plain building does nothing", click(ActionMove) && building.Clicks == 0 && Out().Count == 0);

	// A unit factory (slot 161: here a repair bay) moves its rally point.
	type.UnitRepair = true;
	Check("cell: move, a unit factory's rally point", click(ActionMove) && Out().Count == 1
		&& Archive(Out()[0], building, 8008, KindCell));
	Check("cell: harvest likewise", click(ActionHarvest) && Out().Count == 1
		&& Archive(Out()[0], building, 8008, KindCell));
	type.UnitRepair = false;

	// A building that undeploys: the rally point, then a Sell event.
	type.UndeploysInto = &mcv;
	Check("cell: undeploys, the rally point then a Sell", click(ActionMove) && Out().Count == 2
		&& Archive(Out()[0], building, 8008, KindCell) && OneTarget(Out()[1], EventType::Sell, 3, building));
	Check("cell: undeploys, nothing for another action", click(2) && Out().Count == 0);

	// A construction yard is held unless a human's in a multiplayer game
	// with MCVRedeploy that nobody mind-controls.
	type.ConstructionYard = true;
	owner.House.IsHumanPlayer = true;
	SessionClass::Instance.GameMode = 1;
	Unsorted::MCVRedeploy = true;
	Check("cell: a redeployable yard undeploys", click(ActionMove) && Out().Count == 2
		&& Archive(Out()[0], building, 8008, KindCell) && OneTarget(Out()[1], EventType::Sell, 3, building));
	building.MindControlledBy = &building; // only compared with null
	Check("cell: not while mind-controlled", click(ActionMove) && Out().Count == 0);
	building.MindControlledBy = nullptr;
	Unsorted::MCVRedeploy = false;
	Check("cell: not without MCVRedeploy", click(ActionMove) && Out().Count == 0);
	Unsorted::MCVRedeploy = true;
	SessionClass::Instance.GameMode = 0;
	Check("cell: not in a campaign", click(ActionMove) && Out().Count == 0);
	SessionClass::Instance.GameMode = 1;
	owner.House.IsHumanPlayer = false;
	Check("cell: not for a computer", click(ActionMove) && Out().Count == 0);

	SessionClass::Instance.GameMode = 0;
	Unsorted::MCVRedeploy = false;
	type.ConstructionYard = false;

	// Library Delta 4 (Phobos 0.4): a WaterBound building (SpeedType
	// Float) undeploying into a ship looks for the rally cell as the ship
	// moves (Float on water here, Foot not): the water cell clicked; Delta
	// 3 looks for it as Foot, so not that cell.
	UnitTypeClass ship;
	ship.SpeedType = 5;
	ship.MovementZone = static_cast<int>(MovementZone::Water);
	type.UndeploysInto = &ship;
	type.SpeedType = 5;
	world.At(8, 8).Land = LandType::Water;
	float & floats = GroundType::Array[static_cast<int>(LandType::Water)].Cost[5];
	float const oldFloat = floats;
	floats = 1.0f;
	Library::Clear();
	Library::Select(Library::Id::Delta3);
	Check("delta3 water-bound: not the water cell", click(ActionMove)
		&& !(Out().Count >= 1 && Archive(Out()[0], building, 8008, KindCell)));
	Library::Clear();
	Library::Select(Library::Id::Delta4);
	Check("delta4 water-bound: the water cell", click(ActionMove) && Out().Count == 2
		&& Archive(Out()[0], building, 8008, KindCell) && OneTarget(Out()[1], EventType::Sell, 3, building));
	type.SpeedType = -1;
	Check("delta4 not water-bound: as before", click(ActionMove)
		&& !(Out().Count >= 1 && Archive(Out()[0], building, 8008, KindCell)));
	Library::Clear();
	floats = oldFloat;
	world.At(8, 8).Land = LandType::Clear;
	type.UndeploysInto = nullptr;
	ClearCost(0) = oldFoot;
	ClearOut();
}

void TestObjectClicked(World & world)
{
	world.Reset();
	ClearOut();
	float const oldFoot = ClearCost(0);
	ClearCost(0) = 1.0f;
	Owner owner;
	HouseClass bomber;
	bomber.ArrayIndex = 5;
	BuildingTypeClass type;
	type.Strength = 100;
	type.Shape = Foundation::_2x2;
	Clicked building;
	Stand(building, type, owner.House);
	FakeObject thing(AbstractType::Terrain);
	thing.Location = CoordStruct{8 * 256 + 128, 9 * 256 + 200, 0};
	auto click = [&](int action, ObjectClass * target) {
		ClearOut();
		building.Forget();
		return building.BuildingClass::ObjectClickedAction(action, target, false);
	};

	Check("object: attack", click(ActionAttack, &thing) && building.Clicks == 1
		&& building.LastMission == Mission::Attack && building.LastTarget == &thing && building.LastCell == nullptr
		&& Out().Count == 0);
	Check("object: attack on nothing", click(ActionAttack, nullptr) && building.Clicks == 0);
	Check("object: another action does nothing", click(2, &thing) && building.Clicks == 0 && Out().Count == 0);

	// Self: a factory's Primary event, then one Unload per kind.
	Check("object: self, a plain building", click(ActionSelf, &thing) && building.Clicks == 0 && Out().Count == 0);
	type.Factory = AbstractType::BuildingType;
	Check("object: self, a factory's Primary", click(ActionSelf, &thing) && building.Clicks == 0 && Out().Count == 1
		&& OneTarget(Out()[0], EventType::Primary, 3, building));
	type.GapGenerator = true;
	type.InfantryAbsorb = true;
	building.OccupantAnswer = 2;
	Check("object: self, three unloads", click(ActionSelf, &thing) && building.Clicks == 3
		&& building.LastMission == Mission::Unload && building.LastTarget == &thing && Out().Count == 1);
	// LIBRARY Delta6 (Phobos 0.5's fix): a factory made primary, no unload.
	Library::Select(Library::Id::Delta6);
	Check("object, delta6: self, a factory only made primary", click(ActionSelf, &thing) && building.Clicks == 0
		&& Out().Count == 1 && OneTarget(Out()[0], EventType::Primary, 3, building));
	Library::Clear();
	type.Factory = AbstractType::None;
	type.GapGenerator = false;
	type.InfantryAbsorb = false;
	type.UnitAbsorb = true;
	building.OccupantAnswer = 0;
	Check("object: self, a bio reactor", click(ActionSelf, nullptr) && building.Clicks == 1
		&& building.LastMission == Mission::Unload && building.LastTarget == nullptr && Out().Count == 0);
	type.UnitAbsorb = false;
	building.OccupantAnswer = 1;
	Check("object: self, a garrison", click(ActionSelf, nullptr) && building.Clicks == 1 && Out().Count == 0);
	building.OccupantAnswer = 0;

	// Detonate: in the name of the bomb's house.
	BombClass bomb;
	bomb.OwnerHouse = &bomber;
	building.AttachedBomb = &bomb;
	Check("object: detonate", click(ActionDetonate, nullptr) && Out().Count == 1
		&& OneTarget(Out()[0], EventType::Detonate, 5, building));
	building.AttachedBomb = nullptr;
	bomb.OwnerHouse = nullptr;

	// Move: a factory of infantry, vehicles or aircraft moves its rally
	// point to the object's cell ((8, 9)); anything else archives the
	// object.
	type.Factory = AbstractType::UnitType;
	Check("object: move, a vehicle factory's rally point", click(ActionMove, &thing) && Out().Count == 1
		&& Archive(Out()[0], building, 9008, KindCell));
	type.Factory = AbstractType::InfantryType;
	Check("object: move, a barracks' rally point", click(ActionMove, &thing) && Out().Count == 1
		&& Archive(Out()[0], building, 9008, KindCell));
	type.Factory = AbstractType::AircraftType;
	Check("object: move, an airfield's rally point", click(ActionMove, &thing) && Out().Count == 1
		&& Archive(Out()[0], building, 9008, KindCell));
	// No object: the executable reads through it; nothing only under FIX
	// RallypointNullObject.
	if constexpr (Fixes::Enabled) {
		Check("object: move, a factory and no object", click(ActionMove, nullptr) && Out().Count == 0);
	}
	type.Factory = AbstractType::BuildingType;
	Check("object: move, a building factory archives the object", click(ActionMove, &thing) && Out().Count == 1
		&& Archive(Out()[0], building, thing.Fetch_ID(), KindAbstract));
	type.Factory = AbstractType::None;
	Check("object: move, no object archived as none", click(ActionMove, nullptr) && Out().Count == 1
		&& Archive(Out()[0], building, 0, 0));

	ClearCost(0) = oldFoot;
	ClearOut();
}

void TestVoiceDeploy(World & world)
{
	world.Reset();
	Owner owner;
	BuildingTypeClass type;
	type.Strength = 100;
	type.Shape = Foundation::_2x2;
	type.ResourceDestination = true;
	type.ResourceGatherer = true;
	type.VoiceHarvest = 55;
	type.VoiceDeploy = 56;
	Clicked building;
	Stand(building, type, owner.House);
	HouseClass::CurrentPlayer = &owner.House;
	SessionClass::Instance.GameMode = 1;
	bool const savedFeedback = TechnoClass::MoveFeedback;
	TechnoClass::MoveFeedback = true;
	CellClass & ore = world.At(8, 8);
	ore.Land = LandType::Tiberium;
	FakeObject thing(AbstractType::Terrain);
	auto say = [&]() {
		building.QueuedVoiceIndex = 0;
		building.BuildingClass::VoiceDeploy();
		return static_cast<int>(building.QueuedVoiceIndex);
	};

	building.ArchiveTarget = &ore;
	CheckIs("voice: a slave miner's base on ore", say(), 55);
	ore.Land = LandType::Clear;
	CheckIs("voice: not ore, the deploy voice", say(), 56);
	ore.Land = LandType::Tiberium;
	type.ResourceGatherer = false;
	CheckIs("voice: not a gatherer", say(), 56);
	type.ResourceGatherer = true;
	type.ResourceDestination = false;
	CheckIs("voice: not a destination", say(), 56);
	type.ResourceDestination = true;
	type.VoiceHarvest = -1;
	CheckIs("voice: no harvest voice", say(), 56);
	type.VoiceHarvest = 55;
	building.ArchiveTarget = &thing;
	CheckIs("voice: an object, not a cell", say(), 56);
	building.ArchiveTarget = nullptr;
	CheckIs("voice: no archive target", say(), 56);

	TechnoClass::MoveFeedback = savedFeedback;
	SessionClass::Instance.GameMode = 0;
	HouseClass::CurrentPlayer = nullptr;
	ore.Land = LandType::Clear;
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	static World world;
	TestCellClicked(world);
	TestObjectClicked(world);
	TestVoiceDeploy(world);
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
