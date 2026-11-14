// UnitClass::ObjectClickedAction and CellClickedAction (slots 81 and 80,
// wave 16b, upper range), run by their qualified names on the small world
// of w10a_world.h; FootClass's bodies (0x4D74E0, 0x4D7D50, the lower
// range's) are the real ones. Expected values worked out by hand from the
// disassembly of 0x738890 and 0x738910. The vehicle's ClickedMission,
// IsActive, IsControllable, GetDestination, IsOnBridge, MouseOverObject and
// MouseOverCell are recorders.
// VERIFIES 0x738890
// VERIFIES 0x738910
#include "w10a_world.h"
#include "w12a_typerules.h"

#include "house/houseclass.h"
#include "unit/unitclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <initializer_list>

using namespace W10a;

namespace {

// A vehicle whose order and answers the test sees and sets.
class Clicker : public FakeUnit
{
public:
	bool ClickedMission(Mission mission, AbstractClass * target, AbstractClass * cell, AbstractClass * nearest) override
	{
		++Orders;
		LastMission = mission;
		LastTarget = target;
		LastCell = cell;
		LastNearest = nearest;
		return true;
	}
	bool IsActive() const override { return true; }
	bool IsControllable() const override { return true; }
	CoordStruct * GetDestination(CoordStruct * result, TechnoClass *) const override
	{
		*result = Location;
		return result;
	}
	bool IsOnBridge(TechnoClass *) const override { return false; }
	int MouseOverObject(ObjectClass const * object, bool ignoreForce) const override
	{
		++MouseAsked;
		LastMouseObject = object;
		LastMouseIgnoreForce = ignoreForce;
		return MouseAction;
	}
	int MouseOverCell(CellStruct const * cell, bool checkFog, bool ignoreForce) const override
	{
		++CellAsked;
		LastCellAsked = *cell;
		LastCellCheckFog = checkFog;
		LastCellIgnoreForce = ignoreForce;
		return CellAction;
	}

	void Forget()
	{
		Orders = 0;
		LastMission = Mission::None;
		LastTarget = nullptr;
		LastCell = nullptr;
		LastNearest = nullptr;
		MouseAsked = 0;
		LastMouseObject = nullptr;
		LastMouseIgnoreForce = false;
		CellAsked = 0;
		LastCellAsked = CellStruct{-9, -9};
		LastCellCheckFog = true;
		LastCellIgnoreForce = false;
	}
	bool Ordered(Mission mission, AbstractClass const * target, AbstractClass const * cell, AbstractClass const * nearest) const
	{
		return Orders == 1 && LastMission == mission && LastTarget == target && LastCell == cell && LastNearest == nearest;
	}

	int Orders = 0;
	Mission LastMission = Mission::None;
	AbstractClass * LastTarget = nullptr;
	AbstractClass * LastCell = nullptr;
	AbstractClass * LastNearest = nullptr;
	mutable int MouseAsked = 0;
	mutable ObjectClass const * LastMouseObject = nullptr;
	mutable bool LastMouseIgnoreForce = false;
	mutable int CellAsked = 0;
	mutable CellStruct LastCellAsked{-9, -9};
	mutable bool LastCellCheckFog = true;
	mutable bool LastCellIgnoreForce = false;
	int MouseAction = 0;
	int CellAction = 0;
};

// An object on the map whose destination is where it stands.
class Spot : public FakeObject
{
public:
	using FakeObject::FakeObject;
	CoordStruct * GetDestination(CoordStruct * result, TechnoClass *) const override
	{
		*result = Location;
		return result;
	}
};

CoordStruct Centre(int x, int y)
{
	return CoordStruct{x * 256 + 128, y * 256 + 128, 0};
}

void MapAll(World & world)
{
	for (int y = 0; y < World::Side; ++y) {
		for (int x = 0; x < World::Side; ++x) {
			world.At(x, y).AltFlags |= static_cast<unsigned>(AltCellFlag::Mapped);
		}
	}
}

} // namespace

int main()
{
	RulesToTheEnd(); // the types die announcing themselves to the rules
	World * const world = new World; // never deleted
	world->Reset();
	MapAll(*world);
	HouseClass * const me = new HouseClass; // never deleted
	me->ArrayIndex = 0;
	HouseClass * const enemy = new HouseClass; // never deleted
	enemy->ArrayIndex = 1;
	UnitTypeClass * const type = new UnitTypeClass; // never deleted
	type->SpeedType = 2; // walks the world's clear ground
	type->MovementZone = 0;
	Clicker * const unit = new Clicker; // never deleted
	unit->Type = type;
	unit->Owner = me;
	unit->IsOnMap = true;
	unit->Location = Centre(5, 8);
	Clicker * const other = new Clicker; // never deleted
	other->Type = type;
	other->Owner = me;
	other->Location = Centre(6, 6);
	Spot thing(AbstractType::Terrain, enemy);
	thing.Location = Centre(6, 6);

	// The answer differs from the action passed: Enter is a Move (sent to
	// the object's cell), Capture and Sabotage are Attacks.
	unit->Forget();
	unit->MouseAction = 3;
	Check("object: Enter answered, not passed: a Move", unit->UnitClass::ObjectClickedAction(0, &thing, true)
		&& unit->Orders == 1 && unit->LastMission == Mission::Move && unit->MouseAsked == 1
		&& unit->LastMouseObject == &thing && unit->LastMouseIgnoreForce);
	for (int answer : {9, 16}) {
		unit->Forget();
		unit->MouseAction = answer;
		Check("object: Capture or Sabotage answered, not passed: an Attack",
			unit->UnitClass::ObjectClickedAction(0, &thing, false)
			&& unit->Ordered(Mission::Attack, &thing, nullptr, nullptr) && !unit->LastMouseIgnoreForce);
	}
	// The answer is the action passed: the three turns skipped.
	unit->Forget();
	unit->MouseAction = 3;
	Check("object: Enter passed and answered: an Enter", unit->UnitClass::ObjectClickedAction(3, other, false)
		&& unit->Ordered(Mission::Enter, nullptr, other, nullptr));
	unit->Forget();
	unit->MouseAction = 9;
	Check("object: Capture passed and answered: a Capture", unit->UnitClass::ObjectClickedAction(9, &thing, false)
		&& unit->Ordered(Mission::Capture, nullptr, &thing, nullptr));
	unit->Forget();
	unit->MouseAction = 16;
	Check("object: Sabotage passed and answered: a Sabotage", unit->UnitClass::ObjectClickedAction(16, &thing, false)
		&& unit->Ordered(Mission::Sabotage, nullptr, &thing, nullptr));
	// Heal and GRepair are Attacks either way.
	for (int passed : {0, 27, 29}) {
		for (int answer : {27, 29}) {
			unit->Forget();
			unit->MouseAction = answer;
			Check("object: Heal or GRepair: an Attack", unit->UnitClass::ObjectClickedAction(passed, &thing, false)
				&& unit->Ordered(Mission::Attack, &thing, nullptr, nullptr));
		}
	}
	// NoMove or Attack at itself: nothing.
	for (int answer : {2, 5, 27}) {
		unit->Forget();
		unit->MouseAction = answer;
		Check("object: NoMove or Attack at itself: nothing", !unit->UnitClass::ObjectClickedAction(0, unit, false)
			&& unit->Orders == 0 && unit->MouseAsked == 1);
	}
	unit->Forget();
	unit->MouseAction = 5;
	Check("object: Attack at another", unit->UnitClass::ObjectClickedAction(5, other, false)
		&& unit->Ordered(Mission::Attack, other, nullptr, nullptr));
	// Berzerk: asked, nothing ordered.
	unit->Forget();
	unit->Berzerk = true;
	unit->MouseAction = 5;
	Check("object: berzerk, nothing", !unit->UnitClass::ObjectClickedAction(5, &thing, false) && unit->Orders == 0
		&& unit->MouseAsked == 1);
	unit->Berzerk = false;

	// The cell click.
	CellStruct here{6, 6};
	CellStruct beyond{7, 7};
	CellClass * const there = &world->At(6, 6);
	unit->Deployed = true;
	unit->Forget();
	unit->CellAction = 2;
	Check("cell: deployed, no move: nothing", !unit->UnitClass::CellClickedAction(1, &here, &beyond, true)
		&& unit->Orders == 0 && unit->CellAsked == 1 && unit->LastCellAsked.X == 6 && unit->LastCellAsked.Y == 6
		&& !unit->LastCellCheckFog && unit->LastCellIgnoreForce);
	unit->Forget();
	unit->CellAction = 6;
	Check("cell: deployed, another answer: FootClass's", unit->UnitClass::CellClickedAction(1, &here, &beyond, false)
		&& unit->Ordered(Mission::Harvest, nullptr, there, nullptr) && unit->CellAsked == 2 && !unit->LastCellIgnoreForce);
	unit->Deployed = false;
	unit->Forget();
	unit->CellAction = 2;
	// Not asked here; FootClass's body asks twice for a NoMove (as in the
	// lower range's infantry case).
	Check("cell: not deployed, not asked here: FootClass's", unit->UnitClass::CellClickedAction(2, &here, &beyond, false)
		&& unit->Ordered(Mission::Move, nullptr, there, &world->At(7, 7)) && unit->CellAsked == 2);
	unit->Forget();
	unit->Berzerk = true;
	unit->CellAction = 6;
	Check("cell: berzerk, nothing", !unit->UnitClass::CellClickedAction(6, &here, &beyond, false) && unit->Orders == 0
		&& unit->CellAsked == 0);
	unit->Berzerk = false;

	if (failures == 0) {
		std::printf("w16u_unitclick_test: all passed\n");
	}
	return failures == 0 ? 0 : 1;
}
