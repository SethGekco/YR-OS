// VERIFIES 0x7014A0 (TechnoClass::SetOwningHouse, slot 245)
// Expected values by hand from the disassembly. The fakes keep their
// recorder for slot 245; the body is run by its qualified name on objects
// that record the slots it calls, in order.
#include "w10a_world.h"
#include "runtime/fixes.h"
#include "w12a_typerules.h"

#include "buildingtype/buildingtypeclass.h"
#include "housetype/housetypeclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "ini/cciniclass.h"
#include "library/delta6.h"
#include "library/library.h"
#include "session/sessionclass.h"
#include "sidebar/sidebarclass.h"
#include "unittype/unittypeclass.h"

#include <cstring>
#include <string>

using namespace W10a;

namespace {

World * worldPointer = nullptr;
#define world (*worldPointer)

// What the body called, in order.
std::string events;

// Records the slots SetOwningHouse calls; the kind-specific bases keep
// their own layout (the body casts a unit and a building).
template<class Base>
struct Recorder : Base
{
	using Base::Base;
	void Deselect() override { events += "deselect "; }
	void SetTarget(AbstractClass * target) override { events += target == nullptr ? "target0 " : "target "; }
	void SetDestination(AbstractClass * destination, bool unknown) override
	{
		events += destination == nullptr && unknown ? "dest0 " : "dest ";
	}
	void QueueMission(Mission mission, bool start) override
	{
		events += "queue" + std::to_string(static_cast<int>(mission)) + (start ? "+ " : " ");
	}
	void ForceMission(Mission mission) override { events += "force" + std::to_string(static_cast<int>(mission)) + " "; }
	void RegisterDestruction(TechnoClass * destroyer) override { events += destroyer == nullptr ? "destroyed0 " : "destroyed "; }
	bool Mark(MarkType mark) override
	{
		events += "mark" + std::to_string(static_cast<int>(mark)) + " ";
		return true;
	}
	void vt_entry_48C(bool outerRingsOnly, bool unused, bool forHouse, HouseClass * house) override
	{
		events += !outerRingsOnly && !unused && !forHouse && house == nullptr ? "unsight " : "unsight? ";
		OwnerAtUnsight = this->Owner;
	}
	void UpdateSight(bool outerRingsOnly, bool unused, bool forHouse, HouseClass * house, int range) override
	{
		events += !outerRingsOnly && !unused && !forHouse && house == nullptr && range == 0 ? "sight " : "sight? ";
	}
	bool EnterIdleMode(bool initial, bool unused) override
	{
		events += !initial && unused ? "idle " : "idle? ";
		return false;
	}
	void RadarTrackingStart() override { events += "track "; }
	void RadarTrackingStop() override { events += "untrack "; }
	int GetThreatValue() const override { return Threat; }
	int Threat = 0;
	HouseClass * OwnerAtUnsight = nullptr;
};

struct Fixture
{
	HouseTypeClass CountryA;
	HouseTypeClass CountryB;
	HouseTypeClass CountryC;
	HouseClass From;
	HouseClass To;
	HouseClass Third;
	UnitTypeClass UnitType;
	InfantryTypeClass InfantryType;
	BuildingTypeClass BuildingType;
	BuildingTypeClass FactoryType;
};

Fixture * fixturePointer = nullptr;
#define fx (*fixturePointer)

void TestInLimbo()
{
	HouseClass::CurrentPlayer = nullptr;

	// The owner already: nothing.
	{
		Recorder<FakeTechno> soldier(AbstractType::Infantry);
		soldier.TypePtr = &fx.InfantryType;
		soldier.Owner = &fx.From;
		events.clear();
		Check("same house: false, nothing called", !soldier.TechnoClass::SetOwningHouse(&fx.From, true) && events.empty());
	}

	// An infantry in limbo.
	{
		Recorder<FakeTechno> soldier(AbstractType::Infantry);
		soldier.TypePtr = &fx.InfantryType;
		soldier.Owner = &fx.From;
		soldier.CurrentMission = Mission::Move;
		soldier.ArchiveTarget = &soldier;
		soldier.OriginallyOwnedByHouse = &fx.Third;
		soldier.IsSelected = true; // but the owner is not the player
		fx.From.AddTracking(&soldier);
		FakeTechno shooter(AbstractType::Infantry);
		shooter.TypePtr = &fx.InfantryType;
		shooter.Owner = &fx.Third;
		shooter.Target = &soldier;
		int const cost = fx.InfantryType.GetActualCost(&fx.From);
		fx.To.PointTotal = 5;
		fx.From.WhoLastHurtMe = -1;
		events.clear();
		Check("limbo: changes hands", soldier.TechnoClass::SetOwningHouse(&fx.To, false));
		Check("limbo: target and destination go, Guard is queued, the destruction registered, nothing more",
			events == "target0 dest0 queue5+ destroyed0 ");
		Check("limbo: the owner, and not the player's", soldier.Owner == &fx.To && !soldier.IsOwnedByCurrentPlayer);
		Check("limbo: ArchiveTarget and OriginallyOwnedByHouse cleared", soldier.ArchiveTarget == nullptr
			&& soldier.OriginallyOwnedByHouse == nullptr);
		Check("limbo: the new owner gains the cost in points", cost == 250 && fx.To.PointTotal == 5 + cost);
		Check("limbo: tracking moves", fx.From.OwnedInfantryTypes.GetItemCount(2) == 0
			&& fx.To.OwnedInfantryTypes.GetItemCount(2) == 1 && soldier.CountedAsOwned);
		Check("limbo: one more unit of the old owner's index destroyed", fx.To.KilledUnitsOfHouses[3] == 1
			&& fx.To.KilledBuildingsOfHouses[3] == 0 && fx.To.TotalKilledUnits == 0);
		Check("limbo: the old owner remembers who by the country's index", fx.From.WhoLastHurtMe == 7);
		Check("limbo: who aimed at it lets go", shooter.TargetsSet == 1 && shooter.LastTargetSet == nullptr);
		shooter.Target = nullptr;
		soldier.IsSelected = false;
		fx.To.RemoveTracking(&soldier);
		fx.To.KilledUnitsOfHouses[3] = 0;

		// The player's selected object is deselected first; a Selling
		// object is not told to guard; a Rescue mission becomes Guard at
		// once; DontScore is not counted; the new owner being the player.
		soldier.Owner = &fx.From;
		fx.From.AddTracking(&soldier);
		HouseClass::CurrentPlayer = &fx.From;
		soldier.IsSelected = true;
		soldier.CurrentMission = Mission::Selling;
		soldier.QueuedMission = Mission::Rescue;
		fx.InfantryType.DontScore = true;
		events.clear();
		soldier.TechnoClass::SetOwningHouse(&fx.To, false);
		Check("limbo: deselected; Selling keeps its mission; Rescue is replaced",
			events == "deselect target0 dest0 destroyed0 force5 ");
		Check("limbo: DontScore is not counted", fx.To.KilledUnitsOfHouses[3] == 0);
		fx.InfantryType.DontScore = false;
		soldier.CurrentMission = Mission::Rescue;
		soldier.QueuedMission = Mission::None;
		soldier.IsSelected = false;
		HouseClass::CurrentPlayer = &fx.From;
		events.clear();
		soldier.TechnoClass::SetOwningHouse(&fx.From, false);
		Check("limbo: back to the player: his, and Rescue current is replaced too", soldier.IsOwnedByCurrentPlayer
			&& events == "target0 dest0 queue5+ destroyed0 force5 ");
		Check("limbo: counted for the other house's index now", fx.From.KilledUnitsOfHouses[4] == 1);
		fx.From.KilledUnitsOfHouses[4] = 0;
		fx.From.RemoveTracking(&soldier);
		HouseClass::CurrentPlayer = nullptr;

		// FIX OwnerChangeScoreIndex: an owner index outside the twenty
		// counted houses is not counted (the executable writes past the
		// array).
		if constexpr (Fixes::Enabled) {
			soldier.Owner = &fx.Third;
			fx.Third.ArrayIndex = 20;
			int const totalBefore = fx.To.TotalKilledUnits;
			soldier.TechnoClass::SetOwningHouse(&fx.To, false);
			Check("limbo: index 20 is not counted (FIX)", fx.To.TotalKilledUnits == totalBefore);
			fx.Third.ArrayIndex = 5;
			fx.To.RemoveTracking(&soldier);
		}
	}

	// A unit: ArchiveTarget survives while it deploys or undeploys; a
	// simple deployer that is Unloading keeps its mission.
	{
		Recorder<FakeUnit> unit;
		unit.Type = &fx.UnitType;
		unit.Owner = &fx.From;
		fx.From.AddTracking(&unit);
		unit.ArchiveTarget = &unit;
		unit.Deploying = true;
		unit.CurrentMission = Mission::Unload;
		events.clear();
		unit.TechnoClass::SetOwningHouse(&fx.To, false);
		Check("unit: a deploying unit keeps ArchiveTarget", unit.ArchiveTarget == &unit);
		Check("unit: not a simple deployer: told to guard", events == "target0 dest0 queue5+ destroyed0 ");
		Check("unit: counted as a unit", fx.To.KilledUnitsOfHouses[3] == 1);
		fx.To.KilledUnitsOfHouses[3] = 0;
		unit.Deploying = false;
		unit.Undeploying = true;
		fx.UnitType.IsSimpleDeployer = true;
		events.clear();
		unit.TechnoClass::SetOwningHouse(&fx.From, false);
		Check("unit: an undeploying unit keeps it too; an unloading simple deployer keeps its mission",
			unit.ArchiveTarget == &unit && events == "target0 dest0 destroyed0 ");
		unit.Undeploying = false;
		unit.CurrentMission = Mission::Move;
		events.clear();
		unit.TechnoClass::SetOwningHouse(&fx.To, false);
		Check("unit: otherwise ArchiveTarget goes and Guard is queued", unit.ArchiveTarget == nullptr
			&& events == "target0 dest0 queue5+ destroyed0 ");
		fx.UnitType.IsSimpleDeployer = false;
		fx.To.RemoveTracking(&unit);
		fx.To.KilledUnitsOfHouses[3] = 0;
		fx.From.KilledUnitsOfHouses[4] = 0;
	}

	// A building counts in the buildings' list.
	{
		Recorder<FakeBuilding> building;
		building.Type = &fx.BuildingType;
		building.Owner = &fx.From;
		fx.From.AddTracking(&building);
		events.clear();
		building.TechnoClass::SetOwningHouse(&fx.To, false);
		Check("building: counted as a building", fx.To.KilledBuildingsOfHouses[3] == 1 && fx.To.KilledUnitsOfHouses[3] == 0);
		fx.To.KilledBuildingsOfHouses[3] = 0;
		fx.To.RemoveTracking(&building);
	}
}

void TestOnMap()
{
	world.Reset();
	HouseClass * houses[3] = {&fx.From, &fx.To, &fx.Third};
	HouseClass ** const savedItems = HouseClass::ArrayItems;
	int const savedCount = HouseClass::ArrayCount;
	HouseClass::ArrayItems = houses;
	HouseClass::ArrayCount = 3;
	HouseClass::CurrentPlayer = &fx.To;
	int const block = MapClass::GetThreatPosedIndex(CellStruct{5, 5});
	auto const estimate = [block](HouseClass const & house) {
		return static_cast<int>(reinterpret_cast<unsigned const *>(&house.ThreatPosedEstimates[0][0])[block]);
	};
	// The estimates have a floor at 0: start them well above it.
	for (HouseClass * each : houses) {
		reinterpret_cast<unsigned *>(&each->ThreatPosedEstimates[0][0])[block] = 500;
	}

	// An infantry (not a foot here: the cell under its position) on the
	// map: the loss and the gain are registered, the marks made, the
	// threat moved from the old owner's enemies to the new owner's.
	{
		Recorder<FakeTechno> soldier(AbstractType::Infantry);
		soldier.TypePtr = &fx.InfantryType;
		soldier.Owner = &fx.From;
		soldier.InLimbo = false;
		soldier.Location = CoordStruct{5 * 256 + 128, 5 * 256 + 128, 0};
		soldier.ThreatPosed = 40;
		soldier.Threat = 100;
		soldier.IsRadarTracked = true;
		fx.From.AddTracking(&soldier);
		int const toBefore = estimate(fx.To);
		int const thirdBefore = estimate(fx.Third);
		int const fromBefore = estimate(fx.From);
		events.clear();
		Check("map: changes hands", soldier.TechnoClass::SetOwningHouse(&fx.To, false));
		Check("map: the calls in order", events == "target0 dest0 queue5+ destroyed0 mark0 mark3 unsight "
			"dest0 target0 idle untrack track sight ");
		Check("map: the sight is taken back for the old owner", soldier.OwnerAtUnsight == &fx.From);
		Check("map: the player's now", soldier.Owner == &fx.To && soldier.IsOwnedByCurrentPlayer);
		Check("map: the new threat value is on record", soldier.ThreatPosed == 100);
		// The old owner's index (3): taken off To and Third; the new
		// owner's (4): put on From and Third.
		Check("map: the threat moves", estimate(fx.To) == toBefore - 40 && estimate(fx.Third) == thirdBefore - 40 + 100
			&& estimate(fx.From) == fromBefore + 100);
		fx.To.KilledUnitsOfHouses[3] = 0;

		// A radio link to a war factory keeps the orders.
		FakeBuilding factory;
		factory.Type = &fx.FactoryType;
		soldier.RadioLinks.Items[0] = &factory;
		soldier.IsRadarTracked = false;
		events.clear();
		soldier.TechnoClass::SetOwningHouse(&fx.From, false);
		Check("map: linked to a war factory: no second clearing, no idle mode",
			events == "target0 dest0 queue5+ destroyed0 mark0 mark3 unsight sight ");
		// A link to another building does not.
		factory.Type = &fx.BuildingType;
		events.clear();
		soldier.TechnoClass::SetOwningHouse(&fx.To, false);
		Check("map: linked to another building", events == "target0 dest0 queue5+ destroyed0 mark0 mark3 unsight "
			"dest0 target0 idle sight ");
		soldier.RadioLinks.Items[0] = nullptr;
		fx.To.RemoveTracking(&soldier);
		soldier.InLimbo = true;
	}

	// A war factory that is Unloading keeps its orders itself.
	{
		Recorder<FakeBuilding> building;
		building.Type = &fx.FactoryType;
		building.Owner = &fx.From;
		building.InLimbo = false;
		building.Location = CoordStruct{5 * 256 + 128, 5 * 256 + 128, 0};
		building.CurrentMission = Mission::Unload;
		fx.From.AddTracking(&building);
		events.clear();
		building.TechnoClass::SetOwningHouse(&fx.To, false);
		Check("map: an unloading war factory keeps its orders",
			events == "target0 dest0 queue5+ destroyed0 mark0 mark3 unsight sight ");
		building.CurrentMission = Mission::Guard;
		events.clear();
		building.TechnoClass::SetOwningHouse(&fx.From, false);
		Check("map: one that is not unloading does not", events == "target0 dest0 queue5+ destroyed0 mark0 mark3 unsight "
			"dest0 target0 idle sight ");
		fx.From.RemoveTracking(&building);
		building.InLimbo = true;
	}

	// A foot's threat comes off the cell it last occupied.
	{
		Recorder<FakeFoot> foot(AbstractType::Infantry);
		foot.TypePtr = &fx.InfantryType;
		foot.Owner = &fx.From;
		foot.InLimbo = false;
		foot.Location = CoordStruct{12 * 256, 12 * 256, 0}; // elsewhere
		foot.LastMapCoords = CellStruct{5, 5};
		foot.ThreatPosed = 16;
		foot.Threat = 0;
		fx.From.AddTracking(&foot);
		int const thirdBefore = estimate(fx.Third);
		foot.TechnoClass::SetOwningHouse(&fx.To, false);
		Check("map: a foot's threat leaves its last cell", estimate(fx.Third) == thirdBefore - 16 && foot.ThreatPosed == 0);
		fx.To.RemoveTracking(&foot);
		foot.InLimbo = true;
	}

	fx.To.KilledUnitsOfHouses[3] = 0;
	fx.To.KilledBuildingsOfHouses[3] = 0;
	fx.From.KilledUnitsOfHouses[4] = 0;
	fx.From.KilledBuildingsOfHouses[4] = 0;
	HouseClass::ArrayItems = savedItems;
	HouseClass::ArrayCount = savedCount;
	HouseClass::CurrentPlayer = nullptr;
}

} // namespace

// LIBRARY Delta6 AutoDeath.OnOwnerChange= (Phobos 0.5): the body marks the
// change (Delta 3's AutoDeath update carries it out; delta3transports_test).
void TestOwnerDeath()
{
	HouseClass::CurrentPlayer = nullptr;
	char saved[sizeof fx.InfantryType.ID];
	std::memcpy(saved, fx.InfantryType.ID, sizeof saved);
	std::strcpy(fx.InfantryType.ID, "W11ATURN");
	CCINIClass ini;
	ini.WriteString("W11ATURN", "AutoDeath.Behavior", "kill");
	ini.WriteString("W11ATURN", "AutoDeath.OnOwnerChange", "yes");
	for (Library::Id id : {Library::Id::Delta5, Library::Id::Delta6}) {
		Library::Clear();
		Library::Select(id);
		Library::Read_General(&ini);
		Library::Read_Techno_Type(&fx.InfantryType, &ini);
		Recorder<FakeTechno> soldier(AbstractType::Infantry);
		soldier.TypePtr = &fx.InfantryType;
		soldier.Owner = &fx.From;
		fx.From.AddTracking(&soldier);
		Check("owner death: same house, no mark", !soldier.TechnoClass::SetOwningHouse(&fx.From, false)
			&& !Library::Delta6::Owner_Change_Due(&soldier));
		soldier.TechnoClass::SetOwningHouse(&fx.To, false);
		bool const due = Library::Delta6::Owner_Change_Due(&soldier);
		Check(id == Library::Id::Delta6 ? "owner death: delta6 marked" : "owner death: delta5 not marked",
			soldier.Owner == &fx.To && due == (id == Library::Id::Delta6));
		fx.To.RemoveTracking(&soldier);
		Library::Delta6::Forget_Owner_Change(&soldier);
	}
	Library::Clear();
	std::memcpy(fx.InfantryType.ID, saved, sizeof saved);
}

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	World theWorld;
	worldPointer = &theWorld;
	static Fixture fixture;
	fixturePointer = &fixture;
	fx.CountryA.ArrayIndex = 6;
	fx.CountryB.ArrayIndex = 7;
	fx.CountryC.ArrayIndex = 8;
	fx.From.Type = &fx.CountryA;
	fx.To.Type = &fx.CountryB;
	fx.Third.Type = &fx.CountryC;
	fx.From.ArrayIndex = 3;
	fx.To.ArrayIndex = 4;
	fx.Third.ArrayIndex = 5;
	fx.UnitType.ArrayIndex = 1;
	fx.InfantryType.ArrayIndex = 2;
	fx.BuildingType.ArrayIndex = 0;
	fx.FactoryType.ArrayIndex = 1;
	fx.FactoryType.WeaponsFactory = true;
	fx.InfantryType.Cost = 250;
	BuildingTypeClass * buildingTypes[2] = {&fx.BuildingType, &fx.FactoryType};
	LentArray<BuildingTypeClass *> lent(BuildingTypeClass::Array, buildingTypes, 2);
	SessionClass::Instance.GameMode = 3;

	TestInLimbo();
	TestOnMap();
	TestOwnerDeath();

	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
