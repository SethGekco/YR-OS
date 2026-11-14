// FootClass, TechnoClass, HouseClass and DisplayClass functions from the
// frontier list (wave 12a, item 4).
// VERIFIES 0x4DE630 (FootClass::EnterAsPassenger)
// VERIFIES 0x4DE670 (FootClass::RemovePassenger)
// VERIFIES 0x629E90 (FootClass::CreateWakes)
// VERIFIES 0x53C450 (TechnoClass::CanBePermaMindControlled)
// VERIFIES 0x4FC060 (HouseClass::PickedUpFlag)
// VERIFIES 0x50BD10 (HouseClass::ReshroudMap)
// VERIFIES 0x4AC820 (DisplayClass::SetTogglePowerMode)
// VERIFIES 0x4AC960 (DisplayClass::SetPlaceBeaconMode)
// VERIFIES 0x4AE290 (MapClass::CenterMap)
//
// Expected values by hand from the pseudocode and the disassembly. The
// transport's ReceiveGunner (slot 309) and RemoveGunner (slot 310) are
// recorders; the passenger list (PassengersClass, separately verified) is
// read back. The wakes are real animations read from AnimClass::Array; the
// random offsets are compared with a second generator on the same seed,
// and for a facing off the axes the offsets are worked out from Math::cos
// and Math::sin (separately verified) of the hand-computed angle
// (16383 * 2 pi / 65534). The flag, the shroud and the cursor modes run
// converted code (UnitClass::FlagAttach, MapClass::Reshroud's start, the
// cursor slots 18 and 20 and MapClass::UnselectAll) read through its
// effects. CenterMap's view position is compared with TacticalClass::
// SetTacticalPosition (separately verified) of the centre worked out by
// hand.
#include "w10a_world.h"
#include "w12a_typerules.h"

#include "anim/animclass.h"
#include "animtype/animtypeclass.h"
#include "beacon/beaconmanagerclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "display/displayclass.h"
#include "graphics/shpstruct.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "map/mapclass.h"
#include "object/pointerexpirednotification.h"
#include "runtime/fpu.h"
#include "runtime/math.h"
#include "tactical/tacticalclass.h"
#include "trigger/destroyedobjects.h"
#include "ui/wwmouseclass.h"
#include "unittype/unittypeclass.h"

#include <cstring>
#include <vector>

using namespace W10a;

namespace {

World * worldPointer = nullptr;
#define world (*worldPointer)

bool Alive(AbstractClass const * object)
{
	DynamicVectorClass<AbstractClass *> const & listeners = PointerExpiredNotification::NotifyInvalidObject.Array;
	for (int i = 0; i < listeners.Count; ++i) {
		if (listeners.Items[i] == object) {
			return true;
		}
	}
	return false;
}

struct Cleanup
{
	int Anims = AnimClass::Array.Count;
	int Destroyed = DestroyedObjects.Count;
	~Cleanup()
	{
		while (AnimClass::Array.Count > Anims) {
			AnimClass * const anim = AnimClass::Array.Items[AnimClass::Array.Count - 1];
			--AnimClass::Array.Count;
			if (Alive(anim)) {
				delete anim;
			}
		}
		DestroyedObjects.Count = Destroyed;
	}
};

// --- 0x4DE630, 0x4DE670 ------------------------------------------------------

class Transport : public FakeFoot
{
public:
	Transport() : FakeFoot(AbstractType::Unit) {}
	void ReceiveGunner(FootClass * gunner) override
	{
		Received.push_back(gunner);
	}
	std::vector<FootClass *> Received;
};

void TestPassengers()
{
	static UnitTypeClass type;
	type.Gunner = true;
	type.EnterTransportSound = -1;
	type.LeaveTransportSound = -1;
	Transport ifv;
	ifv.TypePtr = &type;
	FakeFoot first(AbstractType::Infantry);
	FakeFoot second(AbstractType::Infantry);

	// The first one aboard a Gunner type mans the weapon; the second does
	// not.
	ifv.FootClass::EnterAsPassenger(&first);
	Check("enter: aboard", ifv.Passengers.NumPassengers == 1 && ifv.Passengers.FirstPassenger == &first);
	Check("enter: the first is the gunner", ifv.Received.size() == 1 && ifv.Received[0] == &first);
	ifv.FootClass::EnterAsPassenger(&second);
	Check("enter: two aboard, no second gunner", ifv.Passengers.NumPassengers == 2 && ifv.Received.size() == 1);

	// Leaving: no gunner change while one is still aboard; the last one
	// out takes the gunner with it.
	ifv.FootClass::RemovePassenger(&second);
	Check("leave: one left, the gunner stays", ifv.Passengers.NumPassengers == 1 && ifv.GunnersRemoved == 0);
	ifv.FootClass::RemovePassenger(&first);
	Check("leave: empty, the gunner removed", ifv.Passengers.NumPassengers == 0 && ifv.GunnersRemoved == 1
		&& ifv.LastGunnerRemoved == &first);
	// An empty Gunner transport asked to let a null passenger go: the
	// gunner removed again, with null.
	ifv.FootClass::RemovePassenger(nullptr);
	Check("leave: null from an empty transport removes the gunner", ifv.GunnersRemoved == 2
		&& ifv.LastGunnerRemoved == nullptr);

	// Not a Gunner type: neither slot.
	type.Gunner = false;
	ifv.FootClass::EnterAsPassenger(&first);
	ifv.FootClass::RemovePassenger(&first);
	Check("not a gunner type: aboard and out, no gunner calls", ifv.Received.size() == 1 && ifv.GunnersRemoved == 2
		&& ifv.Passengers.NumPassengers == 0);
	type.Gunner = false;
}

// --- 0x629E90 ----------------------------------------------------------------

// The animations made since `count` taken off the map again.
void LimboSince(int count)
{
	for (int i = count; i < AnimClass::Array.Count; ++i) {
		AnimClass * const anim = AnimClass::Array.Items[i];
		if (!anim->InLimbo) {
			anim->Limbo();
		}
	}
}

bool Near(CoordStruct const & a, CoordStruct const & b)
{
	return a.X == b.X && a.Y == b.Y && a.Z == b.Z;
}

void TestWakes()
{
	Cleanup cleanup;
	static AnimTypeClass wake;
	std::strcpy(wake.ID, "WAKE");
	wake.End = 10;
	wake.LoopEnd = 8;
	wake.Rate = 3;
	world.Rules.Wake = &wake;
	FakeFoot boat(AbstractType::Unit);
	CoordStruct const where{1000, 2000, 50};

	// Facing 0x3FFF is angle 0: along is +X, across +Y. cos 1, sin 0 from
	// Math's table.
	Check("wakes: the table's cos 0 and sin 0", Math::cos(0.0) == 1.0 && Math::sin(0.0) == 0.0);
	boat.PrimaryFacing.DesiredFacing.Raw = 0x3FFF;
	Randomizer second = world.Scenario.Random;
	int const before = AnimClass::Array.Count;
	// (An animation is only put on the map in a running game; each is
	// taken off the layers again right after.)
	Game::IsActive = true;
	boat.FootClass::CreateWakes(where);
	Game::IsActive = false;
	LimboSince(before);
	Check("wakes: three animations", AnimClass::Array.Count == before + 3);
	for (int i = 0; i < 3 && AnimClass::Array.Count == before + 3; ++i) {
		int const along = second.RandomRanged(-180, 180);
		int const across = second.RandomRanged(-64, 64);
		AnimClass const * const anim = AnimClass::Array.Items[before + i];
		Check("wakes: the Wake type", anim->Type == &wake);
		Check("wakes: along X, across Y, at the height given",
			Near(anim->Location, CoordStruct{where.X + along, where.Y + across, where.Z}));
	}

	// Facing 0x7FFE: 16383 steps of 2 pi / 65534 past the axis.
	boat.PrimaryFacing.DesiredFacing.Raw = 0x7FFE;
	double const angle = -FPU::Chop_Multiply(16383.0, -9.587672516830327e-05);
	double const cosine = Math::cos(angle);
	double const sine = Math::sin(angle);
	second = world.Scenario.Random;
	int const turned = AnimClass::Array.Count;
	Game::IsActive = true;
	boat.FootClass::CreateWakes(where);
	Game::IsActive = false;
	LimboSince(turned);
	Check("wakes, turned: three more", AnimClass::Array.Count == turned + 3);
	for (int i = 0; i < 3 && AnimClass::Array.Count == turned + 3; ++i) {
		double const along = second.RandomRanged(-180, 180);
		double const across = second.RandomRanged(-64, 64);
		int const dx = FPU::Ftol(FPU::Chop_Subtract(FPU::Chop_Multiply(along, cosine), FPU::Chop_Multiply(across, sine)));
		int const dy = FPU::Ftol(FPU::Chop_Add(FPU::Chop_Multiply(along, sine), FPU::Chop_Multiply(across, cosine)));
		AnimClass const * const anim = AnimClass::Array.Items[turned + i];
		Check("wakes, turned: rotated offsets", Near(anim->Location, CoordStruct{where.X + dx, where.Y + dy, where.Z}));
	}
	world.Rules.Wake = nullptr;
}

// --- 0x53C450 ----------------------------------------------------------------

void TestPermaMindControl()
{
	static UnitTypeClass type;
	type.ImmuneToPsionics = false;
	type.BalloonHover = false;
	FakeTechno tank(AbstractType::Unit);
	tank.TypePtr = &type;
	tank.IsOnMap = true;
	Check("perma: an ordinary tank on the ground", tank.TechnoClass::CanBePermaMindControlled());
	FakeTechno building(AbstractType::Building);
	building.TypePtr = &type;
	Check("perma: never a building", !building.TechnoClass::CanBePermaMindControlled());
	type.ImmuneToPsionics = true;
	Check("perma: not ImmuneToPsionics", !tank.TechnoClass::CanBePermaMindControlled());
	type.ImmuneToPsionics = false;
	tank.IronCurtainTimer.StartTime = Unsorted::CurrentFrame;
	tank.IronCurtainTimer.TimeLeft = 10;
	Check("perma: not under the iron curtain", !tank.TechnoClass::CanBePermaMindControlled());
	tank.IronCurtainTimer = CDTimerClass{};
	type.BalloonHover = true;
	Check("perma: not BalloonHover", !tank.TechnoClass::CanBePermaMindControlled());
	type.BalloonHover = false;
	// In the air: two levels up or more.
	tank.Height = Unsorted::LevelHeight * 2;
	Check("perma: not in the air", !tank.TechnoClass::CanBePermaMindControlled());
	tank.Height = Unsorted::LevelHeight * 2 - 1;
	Check("perma: just below counts as the ground", tank.TechnoClass::CanBePermaMindControlled());
	tank.Height = 0;
}

// --- 0x4FC060, 0x50BD10 ------------------------------------------------------

void TestFlagAndShroud()
{
	world.Reset();
	static HouseTypeClass houseType;
	houseType.ArrayIndex = 5;
	HouseClass house;
	house.Type = &houseType;

	Check("flag: no unit", !house.PickedUpFlag(nullptr, true));
	FakeUnit * const unit = new FakeUnit;
	unit->InLimbo = true;
	unit->FlagHouseIndex = -1;
	Check("flag: a unit in limbo", !house.PickedUpFlag(unit, false) && unit->FlagHouseIndex == -1
		&& house.OurFlagCarrier == nullptr);

	// Picked up: the unit carries this house's flag (its type's index) and
	// is the house's carrier.
	unit->InLimbo = false;
	Check("flag: picked up", house.PickedUpFlag(unit, false) && unit->FlagHouseIndex == 5
		&& house.OurFlagCarrier == unit);

	// Another unit picks it up: the old carrier drops it first, and the
	// home cell is cleared when asked.
	FakeUnit * const next = new FakeUnit;
	next->InLimbo = false;
	next->FlagHouseIndex = -1;
	CellClass & home = world.At(7, 3);
	home.OverlayTypeIndex = 4;
	house.OurFlagCoords = CellStruct{7, 3};
	Check("flag: handed on", house.PickedUpFlag(next, true) && next->FlagHouseIndex == 5 && unit->FlagHouseIndex == -1
		&& house.OurFlagCarrier == next);
	Check("flag: the home cell cleared", home.OverlayTypeIndex == -1 && house.OurFlagCoords.X == 0
		&& house.OurFlagCoords.Y == 0);
	// A unit that already carries a flag keeps it, but becomes the
	// carrier all the same (FlagAttach's answer is not read).
	unit->FlagHouseIndex = 2;
	Check("flag: one already carried", house.PickedUpFlag(unit, false) && unit->FlagHouseIndex == 2
		&& house.OurFlagCarrier == unit && next->FlagHouseIndex == -1);

	// The shroud: a house that is not the player has its map marked
	// unclear (MapClass::Reshroud's first step), unless a spy satellite
	// keeps it open.
	static HouseClass player;
	HouseClass * houses[2] = {&player, &house};
	player.ArrayIndex = 0;
	house.ArrayIndex = 1;
	HouseClass ** const savedItems = HouseClass::ArrayItems;
	int const savedCount = HouseClass::ArrayCount;
	HouseClass * const savedPlayer = HouseClass::CurrentPlayer;
	HouseClass::ArrayItems = houses;
	HouseClass::ArrayCount = 2;
	HouseClass::CurrentPlayer = &player;
	house.MapIsClear = true;
	house.SpySatActive = true;
	house.ReshroudMap();
	Check("shroud: a spy satellite keeps the map clear", house.MapIsClear);
	house.SpySatActive = false;
	house.ReshroudMap();
	Check("shroud: reshrouded", !house.MapIsClear && player.MapIsClear == false);
	HouseClass::ArrayItems = savedItems;
	HouseClass::ArrayCount = savedCount;
	HouseClass::CurrentPlayer = savedPlayer;
}

// --- 0x4AC820, 0x4AC960 ------------------------------------------------------

struct Mouse : WWMouseClass
{
	void SetCursor(Point2D const *, SHPStruct *, int) override { ++Calls; }
	int Calls = 0;
};

void TestModes()
{
	DisplayClass & map = DisplayClass::Instance;
	static Mouse mouse;
	WWMouseClass * const savedMouse = WWMouseClass::Instance;
	WWMouseClass::Instance = &mouse;
	alignas(8) static unsigned char shapeBytes[8] = {};
	SHPStruct * const shape = reinterpret_cast<SHPStruct *>(shapeBytes);
	shape->Width = 41;
	shape->Height = 30;
	DisplayClass::MouseShape = shape;
	DisplayClass::CursorShown = false;
	HouseClass * const savedPlayer = HouseClass::CurrentPlayer;
	static HouseClass player;
	player.ArrayIndex = 0;
	player.OwnedBuildings = 1;
	HouseClass::CurrentPlayer = &player;
	static FakeObject selected;
	static BuildingTypeClass placing;
	auto const reset = [&](bool repair, bool power, bool beacon) {
		map.RepairMode = repair;
		map.SellMode = true;
		map.PowerToggleMode = power;
		map.PlanningMode = true;
		map.PlaceBeaconMode = beacon;
		map.CurrentBuildingType = nullptr;
		map.MouseCursorLastIndex = 7;
		map.UpdateCursor(85, true);
		selected.InLimbo = false;
		if (!selected.IsSelected) {
			selected.IsSelected = true;
			ObjectClass::CurrentObjects.AddItem(&selected);
		}
	};
	auto const othersOff = [&]() { return !map.SellMode && !map.PlanningMode; };

	// SetTogglePowerMode. Another value keeps the mode as it is: nothing.
	reset(true, false, true);
	map.SetTogglePowerMode(5);
	Check("power: another value, nothing", !map.PowerToggleMode && map.RepairMode && map.SellMode
		&& map.PlaceBeaconMode && map.MouseCursorLastIndex == 7);
	map.SetTogglePowerMode(1);
	Check("power: on, the other modes off", map.PowerToggleMode && !map.RepairMode && othersOff() && !map.PlaceBeaconMode);
	Check("power: the default cursor, everything deselected", map.MouseCursorLastIndex == 0 && map.MouseCursorIndex == 0
		&& !selected.IsSelected);
	reset(true, true, true);
	map.SetTogglePowerMode(1);
	Check("power: on when on, nothing", map.RepairMode && map.SellMode && map.MouseCursorLastIndex == 7);
	map.MouseCursorLastIndex = 2;
	map.SetTogglePowerMode(-1);
	Check("power: toggled off, the default cursor shown again", !map.PowerToggleMode && !map.RepairMode && othersOff()
		&& map.MouseCursorLastIndex == 0 && map.MouseCursorIndex == 0 && selected.IsSelected);
	reset(false, false, false);
	map.SetTogglePowerMode(-1);
	Check("power: toggled on", map.PowerToggleMode && !selected.IsSelected);
	reset(true, false, true);
	map.CurrentBuildingType = &placing;
	map.SetTogglePowerMode(1);
	Check("power: not while placing", !map.PowerToggleMode && map.RepairMode && map.PlaceBeaconMode && selected.IsSelected);
	// Without buildings the other modes still go off, and the mode stays
	// off.
	reset(true, false, true);
	player.OwnedBuildings = 0;
	map.SetTogglePowerMode(1);
	Check("power: no buildings, off, the others off too", !map.PowerToggleMode && !map.RepairMode && othersOff()
		&& !map.PlaceBeaconMode && selected.IsSelected && map.MouseCursorIndex == 0);
	player.OwnedBuildings = 1;

	// SetPlaceBeaconMode.
	BeaconManagerClass & beacons = BeaconManagerClass::Instance;
	reset(false, true, false);
	map.SetPlaceBeaconMode(1);
	Check("beacon: on, the other modes off", map.PlaceBeaconMode && !map.PowerToggleMode && !map.RepairMode && othersOff()
		&& map.MouseCursorLastIndex == 0 && !selected.IsSelected);
	reset(false, false, true);
	map.SetPlaceBeaconMode(0);
	Check("beacon: off", !map.PlaceBeaconMode && othersOff() && map.MouseCursorIndex == 0 && selected.IsSelected);
	// Quirk kept: the mode the value toggles or keeps is RepairMode's. With
	// repair on, another value turns the beacon mode on (and repair off);
	// -1 with the beacon mode on and repair off asks for "on" again and
	// changes nothing.
	reset(true, false, false);
	map.SetPlaceBeaconMode(5);
	Check("beacon: another value with repair on turns it on", map.PlaceBeaconMode && !map.RepairMode);
	reset(false, false, true);
	map.SetPlaceBeaconMode(-1);
	Check("beacon: -1 with repair off leaves it on", map.PlaceBeaconMode && map.SellMode && map.MouseCursorLastIndex == 7);
	reset(true, false, true);
	map.SetPlaceBeaconMode(-1);
	Check("beacon: -1 with repair on turns it off", !map.PlaceBeaconMode && !map.RepairMode && othersOff());
	// Not while placing.
	reset(false, false, false);
	map.CurrentBuildingType = &placing;
	map.SetPlaceBeaconMode(1);
	Check("beacon: not while placing", !map.PlaceBeaconMode && map.SellMode && map.MouseCursorLastIndex == 7);
	// The player's three beacons all placed: the others go off, the mode
	// stays off. One free slot is enough.
	static int dummy[3];
	for (int slot = 0; slot < 3; ++slot) {
		beacons.Beacons[0][slot] = reinterpret_cast<BeaconClass *>(&dummy[slot]);
	}
	reset(true, true, false);
	map.SetPlaceBeaconMode(1);
	Check("beacon: no slot left, off, the others off", !map.PlaceBeaconMode && !map.RepairMode && !map.PowerToggleMode
		&& othersOff() && map.MouseCursorIndex == 0 && selected.IsSelected);
	beacons.Beacons[0][1] = nullptr;
	reset(false, false, false);
	map.SetPlaceBeaconMode(1);
	Check("beacon: one slot free", map.PlaceBeaconMode);
	for (int slot = 0; slot < 3; ++slot) {
		beacons.Beacons[0][slot] = nullptr;
	}

	selected.Deselect();
	map.RepairMode = false;
	map.SellMode = false;
	map.PowerToggleMode = false;
	map.PlanningMode = false;
	map.PlaceBeaconMode = false;
	map.CurrentBuildingType = nullptr;
	HouseClass::CurrentPlayer = savedPlayer;
	DisplayClass::MouseShape = nullptr;
	DisplayClass::CursorShown = false;
	WWMouseClass::Instance = savedMouse;
}

// --- 0x4AE290 ----------------------------------------------------------------

// The view position SetTacticalPosition gives `coords`, the view put back
// as it was.
Point2D ViewFor(CoordStruct coords)
{
	TacticalClass & view = world.Tactical;
	Point2D const savedOne = view.TacticalCoord1;
	Point2D const savedTwo = view.TacticalCoord2;
	view.SetTacticalPosition(&coords);
	Point2D const result = view.TacticalCoord2;
	view.TacticalCoord1 = savedOne;
	view.TacticalCoord2 = savedTwo;
	return result;
}

bool Viewing(CoordStruct coords)
{
	Point2D const expected = ViewFor(coords);
	return world.Tactical.TacticalCoord2.X == expected.X && world.Tactical.TacticalCoord2.Y == expected.Y;
}

void TestCenterMap()
{
	DynamicVectorClass<ObjectClass *> & selected = ObjectClass::CurrentObjects;
	int const savedCount = selected.Count;
	static FakeObject objects[3];
	auto const select = [&](std::vector<CoordStruct> const & places) {
		selected.Count = 0;
		for (std::size_t i = 0; i < places.size(); ++i) {
			objects[i].Location = places[i];
			selected.AddItem(&objects[i]);
		}
		world.Tactical.TacticalCoord2 = Point2D{-12345, -6789};
	};
	// The centres compared are told apart by the view.
	Check("centre: the view tells the test's centres apart", !(ViewFor(CoordStruct{1700, 1000, 0}).X
		== ViewFor(CoordStruct{1050, 1000, 0}).X && ViewFor(CoordStruct{1700, 1000, 0}).Y
		== ViewFor(CoordStruct{1050, 1000, 0}).Y));

	select({});
	MapClass::Instance.CenterMap();
	Check("centre: nothing selected, the view left alone", world.Tactical.TacticalCoord2.X == -12345
		&& world.Tactical.TacticalCoord2.Y == -6789);
	select({CoordStruct{1000, 1200, 0}});
	MapClass::Instance.CenterMap();
	Check("centre: one object", Viewing(CoordStruct{1000, 1200, 0}));
	select({CoordStruct{1000, 1200, 0}, CoordStruct{1500, 1300, 100}});
	MapClass::Instance.CenterMap();
	Check("centre: two, their average", Viewing(CoordStruct{1250, 1250, 50}));
	// Three: the average (1700, 1000, 0); the third is farthest (1300
	// against 700 and 600) and left out: (1000 + 1100) / 2.
	select({CoordStruct{1000, 1000, 0}, CoordStruct{1100, 1000, 0}, CoordStruct{3000, 1000, 0}});
	MapClass::Instance.CenterMap();
	Check("centre: three, the farthest left out", Viewing(CoordStruct{1050, 1000, 0}));
	// Two equally far (100 from the average 1100): the first is left out,
	// (1200 + 1100) / 2.
	select({CoordStruct{1000, 1000, 0}, CoordStruct{1200, 1000, 0}, CoordStruct{1100, 1000, 0}});
	MapClass::Instance.CenterMap();
	Check("centre: of equals the first is left out", Viewing(CoordStruct{1150, 1000, 0}));
	// All three in one place: none is farther than 0, nothing is taken off
	// and the sum is divided by 2 (quirk kept): (1500, 1500, 0).
	select({CoordStruct{1000, 1000, 0}, CoordStruct{1000, 1000, 0}, CoordStruct{1000, 1000, 0}});
	MapClass::Instance.CenterMap();
	Check("centre: three in one place, the sum over 2", Viewing(CoordStruct{1500, 1500, 0}));

	selected.Count = savedCount;
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	static World theWorld;
	worldPointer = &theWorld;
	TestPassengers();
	TestWakes();
	TestPermaMindControl();
	TestFlagAndShroud();
	TestModes();
	TestCenterMap();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
