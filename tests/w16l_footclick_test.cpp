// FootClass, InfantryClass and AircraftClass::ObjectClickedAction and
// CellClickedAction (slots 81 and 80), and FootClass::FindMoveCell (wave
// 16b, lower range).
// VERIFIES 0x4D74E0
// VERIFIES 0x51F190
// VERIFIES 0x417BD0
// VERIFIES 0x4D7D50
// VERIFIES 0x4DE1D0
// VERIFIES 0x51F250
// VERIFIES 0x417C80
// Expected values worked out by hand from the disassembly. The clicked
// techno's ClickedMission, IsActive, IsControllable, IsEngineer,
// GetDestination, IsOnBridge, GetWeapon, MouseOverObject and MouseOverCell
// are recorders; the map (the
// shroud bits, the usable area, the zones and NearByLocation) is the real
// one on the small world of w10a_world.h, every cell mapped unless a case
// says otherwise. NearByLocation around a free clear cell answers that
// cell (the search's first ring is the cell itself).
#include "w10a_world.h"
#include "w12a_typerules.h"

#include "aircraft/aircraftclass.h"
#include "aircrafttype/aircrafttypeclass.h"
#include "anim/animclass.h"
#include "animtype/animtypeclass.h"
#include "bomb/bombclass.h"
#include "event/eventclass.h"
#include "game/gameoptionsclass.h"
#include "game/initialvalues.h"
#include "infantry/infantryclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "mission/missioncontrolclass.h"
#include "platform/keyboard.h"
#include "runtime/fixes.h"
#include "session/sessionclass.h"
#include "tube/tubeclass.h"
#include "types/weapontypeclass.h"
#include "ui/inputmanagerclass.h"
#include "unittype/unittypeclass.h"

using namespace W10a;

namespace {

int const MoveKey = 0x10;

// A techno whose order and answers the test sees and sets.
template<class Base>
class Clicker : public Base
{
public:
	using Base::Base;

	bool ClickedMission(Mission mission, AbstractClass * target, AbstractClass * cell, AbstractClass * nearest) override
	{
		++Orders;
		LastMission = mission;
		LastTarget = target;
		LastCell = cell;
		LastNearest = nearest;
		return Answer;
	}
	bool IsActive() const override { return Active; }
	bool IsControllable() const override { return Controllable; }
	CoordStruct * GetDestination(CoordStruct * result, TechnoClass *) const override
	{
		*result = this->Location;
		return result;
	}
	bool IsOnBridge(TechnoClass *) const override { return false; }
	WeaponStruct * GetWeapon(int index) override
	{
		LastWeaponIndex = index;
		return WeaponAnswer;
	}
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
	bool IsEngineer() const override { return Engineer; }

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
		LastWeaponIndex = -9;
		CellAsked = 0;
		LastCellAsked = CellStruct{-9, -9};
		LastCellCheckFog = true;
		LastCellIgnoreForce = false;
	}
	bool Ordered(Mission mission, AbstractClass const * target, AbstractClass const * cell, CellClass const * nearest) const
	{
		return Orders == 1 && LastMission == mission && LastTarget == target && LastCell == cell && LastNearest == nearest;
	}

	bool Active = true;
	bool Controllable = true;
	bool Answer = true;
	WeaponStruct * WeaponAnswer = nullptr;
	int MouseAction = 0;
	int CellAction = 0;
	bool Engineer = false;

	int Orders = 0;
	Mission LastMission = Mission::None;
	AbstractClass * LastTarget = nullptr;
	AbstractClass * LastCell = nullptr;
	AbstractClass * LastNearest = nullptr;
	mutable int MouseAsked = 0;
	mutable ObjectClass const * LastMouseObject = nullptr;
	mutable bool LastMouseIgnoreForce = false;
	int LastWeaponIndex = -9;
	mutable int CellAsked = 0;
	mutable CellStruct LastCellAsked{-9, -9};
	mutable bool LastCellCheckFog = true;
	mutable bool LastCellIgnoreForce = false;
};

using Foot = Clicker<FakeFoot>;
using Soldier = Clicker<FakeInfantry>;
using Jet = Clicker<FakeAircraft>;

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

void MapAll(World & world, bool mapped)
{
	for (int y = 0; y < World::Side; ++y) {
		for (int x = 0; x < World::Side; ++x) {
			unsigned & flags = world.At(x, y).AltFlags;
			flags = mapped ? (flags | static_cast<unsigned>(AltCellFlag::Mapped))
						   : (flags & ~static_cast<unsigned>(AltCellFlag::Mapped));
		}
	}
}

void ClearOut()
{
	EventClass::OutList.Count = 0;
	EventClass::OutList.Head = 0;
	EventClass::OutList.Tail = 0;
}

struct Scene
{
	explicit Scene(World & world) : World_(world)
	{
		me = new HouseClass; // never deleted
		me->ArrayIndex = 0;
		enemy = new HouseClass; // never deleted
		enemy->ArrayIndex = 1;
		type = new UnitTypeClass; // never deleted
		type->SpeedType = 2; // walks the world's clear ground
		type->MovementZone = 0;
		foot = new Foot; // never deleted
		foot->TypePtr = type;
		foot->Owner = me;
		foot->IsOnMap = true;
		foot->Location = Centre(5, 8);
	}

	void Start()
	{
		World_.Reset();
		MapAll(World_, true);
		ClearOut();
		foot->Forget();
		foot->Kind = AbstractType::Unit;
		foot->Active = true;
		foot->Controllable = true;
		foot->Answer = true;
		foot->WeaponAnswer = nullptr;
		foot->Berzerk = false;
		foot->DirectRockerLinkedUnit = nullptr;
		foot->Height = 0;
		foot->CellAction = 0;
		foot->Engineer = false;
		type->Pushy = false;
		type->Teleporter = false;
		type->MoveToShroud = false;
		type->IsSubterranean = false;
		type->MovementZone = 0;
		Platform::Keyboard_AsyncStates[MoveKey] = 0;
		TechnoClass::MoveFeedback = false;
		SessionClass::Instance.GameMode = 0;
	}

	World & World_;
	HouseClass * me = nullptr;
	HouseClass * enemy = nullptr;
	UnitTypeClass * type = nullptr;
	Foot * foot = nullptr;
};

void TestGates(Scene & scene)
{
	Foot & foot = *scene.foot;
	scene.Start();
	foot.Berzerk = true;
	Check("berzerk: nothing", !foot.FootClass::ObjectClickedAction(4, nullptr, false) && foot.Orders == 0);

	scene.Start();
	Foot rocker;
	foot.DirectRockerLinkedUnit = &rocker;
	Check("rocker link, not pushy: nothing", !foot.FootClass::ObjectClickedAction(4, nullptr, false) && foot.Orders == 0);
	scene.type->Pushy = true;
	Check("rocker link, pushy: on", foot.FootClass::ObjectClickedAction(4, nullptr, false)
		&& foot.Ordered(Mission::Unload, nullptr, nullptr, nullptr));
	foot.DirectRockerLinkedUnit = nullptr;
}

void TestSimpleActions(Scene & scene)
{
	Foot & foot = *scene.foot;
	Spot thing(AbstractType::Terrain, scene.enemy);
	Spot techno(AbstractType::Unit, scene.enemy);

	// Self_Deploy, AreaAttack, DetonateAll: Unload.
	for (int action : {4, 52, 56}) {
		scene.Start();
		Check("unload", foot.FootClass::ObjectClickedAction(action, &thing, false)
			&& foot.Ordered(Mission::Unload, nullptr, nullptr, nullptr));
	}

	// Attack and its kin need IsActive.
	for (int action : {5, 53, 63, 64, 71}) {
		scene.Start();
		Check("attack", foot.FootClass::ObjectClickedAction(action, &thing, false)
			&& foot.Ordered(Mission::Attack, &thing, nullptr, nullptr));
		scene.Start();
		foot.Active = false;
		Check("attack: not active", !foot.FootClass::ObjectClickedAction(action, &thing, false) && foot.Orders == 0);
	}

	// Enter: a techno only, controllable.
	scene.Start();
	Check("enter a techno", foot.FootClass::ObjectClickedAction(3, &techno, false)
		&& foot.Ordered(Mission::Enter, nullptr, &techno, nullptr));
	scene.Start();
	Check("enter: not a techno", !foot.FootClass::ObjectClickedAction(3, &thing, false) && foot.Orders == 0);
	Check("enter: no object", !foot.FootClass::ObjectClickedAction(3, nullptr, false) && foot.Orders == 0);
	foot.Controllable = false;
	Check("enter: not controllable", !foot.FootClass::ObjectClickedAction(3, &techno, false) && foot.Orders == 0);

	// Capture, Repair, Sabotage: Capture, Eaten, Sabotage at the object.
	struct Case
	{
		int Action;
		Mission Order;
	};
	for (Case const & one : {Case{9, Mission::Capture}, Case{11, Mission::Eaten}, Case{16, Mission::Sabotage}}) {
		scene.Start();
		Check("capture / repair / sabotage", foot.FootClass::ObjectClickedAction(one.Action, &thing, false)
			&& foot.Ordered(one.Order, nullptr, &thing, nullptr));
		scene.Start();
		foot.Controllable = false;
		Check("capture / repair / sabotage: not controllable",
			!foot.FootClass::ObjectClickedAction(one.Action, &thing, false) && foot.Orders == 0);
	}

	// PatrolWaypoint and NoIvanBomb: false; anything else: true, nothing.
	scene.Start();
	Check("patrol waypoint: false", !foot.FootClass::ObjectClickedAction(51, &thing, false) && foot.Orders == 0);
	Check("no ivan bomb: false", !foot.FootClass::ObjectClickedAction(54, &thing, false) && foot.Orders == 0);
	for (int action : {0, 6, 7, 12, 50, 57, 72, 99, -1}) {
		Check("other actions: true, nothing", foot.FootClass::ObjectClickedAction(action, &thing, false) && foot.Orders == 0);
	}

	// AttackSupport: Area_Guard of itself with a healing weapon 0, else
	// Guard.
	scene.Start();
	Check("attack support: no weapon, guard", foot.FootClass::ObjectClickedAction(59, &thing, false)
		&& foot.Ordered(Mission::Guard, &foot, nullptr, nullptr) && foot.LastWeaponIndex == 0);
	WeaponTypeClass * const medic = new WeaponTypeClass; // never deleted
	medic->Damage = -10;
	WeaponStruct weapon{};
	foot.WeaponAnswer = &weapon;
	foot.Forget();
	Check("attack support: no weapon type, guard", foot.FootClass::ObjectClickedAction(59, &thing, false)
		&& foot.Ordered(Mission::Guard, &foot, nullptr, nullptr));
	weapon.WeaponType = medic;
	foot.Forget();
	Check("attack support: healer, area guard", foot.FootClass::ObjectClickedAction(59, &thing, false)
		&& foot.Ordered(Mission::Area_Guard, &foot, nullptr, nullptr));
	medic->Damage = 0;
	foot.Forget();
	Check("attack support: damage 0, guard", foot.FootClass::ObjectClickedAction(59, &thing, false)
		&& foot.Ordered(Mission::Guard, &foot, nullptr, nullptr));
	foot.WeaponAnswer = nullptr;

	// Detonate: the bomb's owner's event naming the foot.
	scene.Start();
	HouseClass bomber;
	bomber.ArrayIndex = 5;
	BombClass bomb;
	bomb.OwnerHouse = &bomber;
	foot.AttachedBomb = &bomb;
	EventClass const & first = EventClass::OutList[0];
	Check("detonate", foot.FootClass::ObjectClickedAction(55, nullptr, false) && foot.Orders == 0
		&& EventClass::OutList.Count == 1 && first.Type == EventType::Detonate && first.HouseIndex == 5
		&& first.Target.Whom.ID == foot.Fetch_ID());
	foot.AttachedBomb = nullptr;
	bomb.OwnerHouse = nullptr;
	ClearOut();
}

void TestGuardArea(Scene & scene)
{
	Foot & foot = *scene.foot;
	Spot enemyBuilding(AbstractType::Building, scene.enemy);
	Spot ownBuilding(AbstractType::Building, scene.me);
	Spot enemyUnit(AbstractType::Unit, scene.enemy);

	scene.Start();
	foot.Active = false;
	Check("guard area: not active", !foot.FootClass::ObjectClickedAction(26, &enemyBuilding, false) && foot.Orders == 0);
	foot.Active = true;
	foot.Controllable = false;
	Check("guard area: not controllable", !foot.FootClass::ObjectClickedAction(26, &enemyBuilding, false) && foot.Orders == 0);
	foot.Controllable = true;
	Check("guard area: no C4, area guard", foot.FootClass::ObjectClickedAction(26, &enemyBuilding, false)
		&& foot.Ordered(Mission::Area_Guard, &enemyBuilding, nullptr, nullptr));

	// The C4 ability of a veteran.
	scene.type->VeteranAbilities.Flags[14] = true;
	foot.Veterancy.SetVeteran(true);
	foot.Forget();
	Check("guard area: C4 ability, an enemy building is sabotaged", foot.FootClass::ObjectClickedAction(26, &enemyBuilding, false)
		&& foot.Ordered(Mission::Sabotage, nullptr, &enemyBuilding, nullptr));
	foot.Forget();
	Check("guard area: C4 ability, an own building is guarded", foot.FootClass::ObjectClickedAction(26, &ownBuilding, false)
		&& foot.Ordered(Mission::Area_Guard, &ownBuilding, nullptr, nullptr));
	foot.Forget();
	Check("guard area: C4 ability, an enemy unit is guarded", foot.FootClass::ObjectClickedAction(26, &enemyUnit, false)
		&& foot.Ordered(Mission::Area_Guard, &enemyUnit, nullptr, nullptr));
	foot.Forget();
	if constexpr (Fixes::Enabled) {
		// FIX FootClickNoObject: the executable asks the null object its kind.
		Check("guard area: C4 ability, no object (fix)", foot.FootClass::ObjectClickedAction(26, nullptr, false)
			&& foot.Ordered(Mission::Area_Guard, nullptr, nullptr, nullptr));
	}
	scene.type->VeteranAbilities.Flags[14] = false;
	foot.Veterancy.SetVeteran(false);

	// A C4 infantry.
	Soldier * const soldier = new Soldier; // never deleted
	InfantryTypeClass * const engineer = new InfantryTypeClass; // never deleted
	soldier->Type = engineer;
	soldier->Owner = scene.me;
	engineer->C4 = true;
	Check("guard area: a C4 infantry sabotages", soldier->FootClass::ObjectClickedAction(26, &enemyBuilding, false)
		&& soldier->Ordered(Mission::Sabotage, nullptr, &enemyBuilding, nullptr));
	engineer->C4 = false;
	soldier->Forget();
	Check("guard area: an infantry without C4 guards", soldier->FootClass::ObjectClickedAction(26, &enemyBuilding, false)
		&& soldier->Ordered(Mission::Area_Guard, &enemyBuilding, nullptr, nullptr));
}

void TestMove(Scene & scene)
{
	World & world = scene.World_;
	Foot & foot = *scene.foot;
	Spot target(AbstractType::Unit, scene.enemy);
	target.Location = Centre(6, 6);
	CellClass * const there = &world.At(6, 6);

	// In sight, in the foot's zone: the object is the destination.
	for (int action : {1, 62}) {
		scene.Start();
		Check("move: to the object", foot.FootClass::ObjectClickedAction(action, &target, false)
			&& foot.Ordered(Mission::Move, nullptr, &target, nullptr));
	}
	scene.Start();
	foot.Controllable = false;
	Check("move: not controllable", !foot.FootClass::ObjectClickedAction(1, &target, false) && foot.Orders == 0);
	foot.Controllable = true;
	if constexpr (Fixes::Enabled) {
		// FIX FootClickNoObject: the executable reads the null object's
		// position.
		Check("move: no object (fix)", !foot.FootClass::ObjectClickedAction(1, nullptr, false) && foot.Orders == 0);
		Check("no move: no object (fix)", !foot.FootClass::ObjectClickedAction(2, nullptr, false) && foot.Orders == 0);
	}

	// NoMove: never the object itself on the ground; the nearest place
	// in the foot's zone, the object's cell as the nearest cell.
	scene.Start();
	Check("no move: the cell near the object", foot.FootClass::ObjectClickedAction(2, &target, false)
		&& foot.Ordered(Mission::Move, nullptr, there, there));

	// The object's cell shrouded: NoMove refused unless MoveToShroud; a
	// Move goes to a cell.
	scene.Start();
	there->AltFlags &= ~static_cast<unsigned>(AltCellFlag::Mapped);
	Check("no move: shrouded, refused", !foot.FootClass::ObjectClickedAction(2, &target, false) && foot.Orders == 0);
	scene.type->MoveToShroud = true;
	Check("no move: shrouded, MoveToShroud", foot.FootClass::ObjectClickedAction(2, &target, false)
		&& foot.Ordered(Mission::Move, nullptr, there, there));
	foot.Forget();
	Check("move: shrouded, to the cell", foot.FootClass::ObjectClickedAction(1, &target, false)
		&& foot.Ordered(Mission::Move, nullptr, there, there));
	// An aircraft or a subterranean type does not go into the shroud.
	foot.Forget();
	foot.Kind = AbstractType::Aircraft;
	Check("move: shrouded, an aircraft orders nothing", foot.FootClass::ObjectClickedAction(1, &target, false) && foot.Orders == 0);
	foot.Kind = AbstractType::Unit;
	scene.type->IsSubterranean = true;
	Check("move: shrouded, subterranean orders nothing", foot.FootClass::ObjectClickedAction(1, &target, false) && foot.Orders == 0);
	world.Rules.AllowShroudedSubteranneanMoves = true;
	Check("move: shrouded, subterranean allowed: lifted, to the object",
		foot.FootClass::ObjectClickedAction(1, &target, false) && foot.Ordered(Mission::Move, nullptr, &target, nullptr));
	world.Rules.AllowShroudedSubteranneanMoves = false;
	scene.type->IsSubterranean = false;

	// Lifted (in the air): Move goes to the object without a zone test;
	// NoMove to the nearest place in any zone.
	scene.Start();
	foot.Height = 1000;
	Check("move: in the air, to the object", foot.FootClass::ObjectClickedAction(1, &target, false)
		&& foot.Ordered(Mission::Move, nullptr, &target, nullptr));
	foot.Forget();
	Check("no move: in the air, the cell near the object", foot.FootClass::ObjectClickedAction(2, &target, false)
		&& foot.Ordered(Mission::Move, nullptr, there, there));

	// The force-move key held by an infantry: a cell.
	scene.Start();
	GameOptionsClass::Instance.KeyForceMove1 = MoveKey;
	Platform::Keyboard_AsyncStates[MoveKey] = static_cast<short>(0x8000);
	Check("move: force-move key, a unit: the object", foot.FootClass::ObjectClickedAction(1, &target, false)
		&& foot.Ordered(Mission::Move, nullptr, &target, nullptr));
	// An infantry (FootClass's body reads InfantryClass::Type of it).
	Soldier * const soldier = new Soldier; // never deleted
	InfantryTypeClass * const rifle = new InfantryTypeClass; // never deleted
	rifle->SpeedType = 2;
	rifle->MovementZone = 0;
	soldier->Type = rifle;
	soldier->Owner = scene.me;
	soldier->IsOnMap = true;
	soldier->Location = Centre(5, 8);
	Check("move: force-move key, an infantry: the cell", soldier->FootClass::ObjectClickedAction(1, &target, false)
		&& soldier->Ordered(Mission::Move, nullptr, there, there));
	soldier->Forget();
	Check("move: force-move key ignored when `unknown`", soldier->FootClass::ObjectClickedAction(1, &target, true)
		&& soldier->Ordered(Mission::Move, nullptr, &target, nullptr));
	Platform::Keyboard_AsyncStates[MoveKey] = 0;
	soldier->Forget();
	Check("move: an infantry without the key: the object", soldier->FootClass::ObjectClickedAction(1, &target, false)
		&& soldier->Ordered(Mission::Move, nullptr, &target, nullptr));
	// A JumpJet infantry is lifted: NoMove finds a place in any zone.
	rifle->JumpJet = true;
	soldier->Forget();
	Check("no move: a jumpjet infantry, the cell", soldier->FootClass::ObjectClickedAction(2, &target, false)
		&& soldier->Ordered(Mission::Move, nullptr, there, there));
	rifle->JumpJet = false;
}

void TestInfantry(Scene & scene)
{
	scene.Start();
	Soldier * const soldier = new Soldier; // never deleted
	InfantryTypeClass * const type = new InfantryTypeClass; // never deleted
	soldier->Type = type;
	soldier->Owner = scene.me;
	Spot thing(AbstractType::Terrain, scene.enemy);

	// The action passed is not read: the soldier's own answer is.
	struct Case
	{
		int Asked;
		Mission Order;
		bool AtObject; // Attack names the object as its target
	};
	for (Case const & one : {Case{9, Mission::Capture, false}, Case{28, Mission::Capture, false},
			 Case{29, Mission::Capture, false}, Case{27, Mission::Attack, true}, Case{57, Mission::Attack, true}}) {
		soldier->Forget();
		soldier->MouseAction = one.Asked;
		bool const ok = soldier->InfantryClass::ObjectClickedAction(4, &thing, true);
		Check("infantry: the action mapped", ok && soldier->MouseAsked == 1 && soldier->LastMouseObject == &thing
			&& soldier->LastMouseIgnoreForce
			&& (one.AtObject ? soldier->Ordered(one.Order, &thing, nullptr, nullptr)
							 : soldier->Ordered(one.Order, nullptr, &thing, nullptr)));
	}
	soldier->Forget();
	soldier->MouseAction = 4;
	Check("infantry: other actions as they are", soldier->InfantryClass::ObjectClickedAction(5, &thing, false)
		&& soldier->Ordered(Mission::Unload, nullptr, nullptr, nullptr));
	soldier->Forget();
	soldier->MouseAction = 27; // Heal at itself is an Attack at itself
	Check("infantry: attack at itself, nothing", !soldier->InfantryClass::ObjectClickedAction(5, soldier, false)
		&& soldier->Orders == 0);
	soldier->MouseAction = 5;
	Check("infantry: attack at another", soldier->InfantryClass::ObjectClickedAction(5, &thing, false)
		&& soldier->Ordered(Mission::Attack, &thing, nullptr, nullptr));
	soldier->Forget();
	soldier->Berzerk = true;
	soldier->MouseAction = 4;
	Check("infantry: berzerk, nothing", !soldier->InfantryClass::ObjectClickedAction(4, &thing, false) && soldier->Orders == 0);
	soldier->Berzerk = false;
}

void TestAircraft(Scene & scene)
{
	scene.Start();
	Jet * const jet = new Jet; // never deleted
	AircraftTypeClass * const type = new AircraftTypeClass; // never deleted
	jet->Type = type;
	jet->Owner = scene.me;
	Spot thing(AbstractType::Unit, scene.enemy);

	jet->MouseAction = 17; // Tote
	Check("aircraft: tote, a move to the object", jet->AircraftClass::ObjectClickedAction(5, &thing, true)
		&& jet->MouseAsked == 1 && jet->LastMouseObject == &thing && jet->LastMouseIgnoreForce
		&& jet->Ordered(Mission::Move, nullptr, &thing, nullptr));
	jet->Forget();
	jet->Answer = false;
	Check("aircraft: ClickedMission's answer is returned", !jet->AircraftClass::ObjectClickedAction(5, &thing, false)
		&& jet->Orders == 1);
	jet->Answer = true;
	jet->Forget();
	jet->MouseAction = 2;
	Check("aircraft: no move, nothing", !jet->AircraftClass::ObjectClickedAction(1, &thing, false) && jet->Orders == 0);
	jet->MouseAction = 3;
	Check("aircraft: enter", jet->AircraftClass::ObjectClickedAction(1, &thing, false)
		&& jet->Ordered(Mission::Enter, nullptr, &thing, nullptr));
	jet->Forget();
	jet->MouseAction = 4;
	Check("aircraft: self deploy, unload", jet->AircraftClass::ObjectClickedAction(1, &thing, false)
		&& jet->Ordered(Mission::Unload, nullptr, nullptr, nullptr));
	jet->Forget();
	jet->MouseAction = 5;
	Check("aircraft: anything else, FootClass's", jet->AircraftClass::ObjectClickedAction(1, &thing, false)
		&& jet->Ordered(Mission::Attack, &thing, nullptr, nullptr));
}

// A plain animation type: frames 0 to 9, no sounds (as w10a_anim_test).
AnimTypeClass * FlashType()
{
	static AnimTypeClass * type = nullptr;
	if (type == nullptr) {
		type = new AnimTypeClass; // never deleted
		type->End = 10;
		type->LoopEnd = 8;
		type->LoopCount = 1;
		type->Rate = 3;
		type->YSortAdjust = 5;
	}
	return type;
}

void TestCellClick(Scene & scene)
{
	World & world = scene.World_;
	Foot & foot = *scene.foot;
	CellStruct here{6, 6};
	CellStruct other{7, 7};
	CellClass * const there = &world.At(6, 6);
	CellClass * const otherCell = &world.At(7, 7);

	scene.Start();
	foot.Berzerk = true;
	foot.CellAction = 1;
	Check("cell: berzerk, nothing", !foot.FootClass::CellClickedAction(1, &here, &other, false) && foot.Orders == 0
		&& foot.CellAsked == 0);
	scene.Start();
	Foot rocker;
	foot.DirectRockerLinkedUnit = &rocker;
	foot.CellAction = 6;
	Check("cell: rocker link, not pushy", !foot.FootClass::CellClickedAction(6, &here, &other, false) && foot.Orders == 0);
	scene.type->Pushy = true;
	Check("cell: rocker link, pushy", foot.FootClass::CellClickedAction(6, &here, &other, false)
		&& foot.Ordered(Mission::Harvest, nullptr, there, nullptr));
	foot.DirectRockerLinkedUnit = nullptr;

	// The action passed is not read; MouseOverCell is asked without the
	// fog check, `unknown` as ignoreForce.
	scene.Start();
	foot.CellAction = 6;
	Check("cell: the foot's own action", foot.FootClass::CellClickedAction(1, &here, &other, true)
		&& foot.Ordered(Mission::Harvest, nullptr, there, nullptr) && foot.CellAsked == 1
		&& foot.LastCellAsked.X == 6 && foot.LastCellAsked.Y == 6 && !foot.LastCellCheckFog && foot.LastCellIgnoreForce);

	// Outside the usable area ((0, 0): x + y is not above 0) only NoMove
	// goes on.
	scene.Start();
	CellStruct corner{0, 0};
	foot.CellAction = 6;
	Check("cell: outside the usable area, nothing", !foot.FootClass::CellClickedAction(6, &corner, &other, false)
		&& foot.Orders == 0);

	// Move: to the cell (in sight, in the foot's zone), `cell2`'s cell
	// the nearest; FindMoveCell asks MouseOverCell again.
	for (int action : {1, 62, 2}) {
		scene.Start();
		foot.CellAction = action;
		Check("cell: move to the cell", foot.FootClass::CellClickedAction(9, &here, &other, false)
			&& foot.Ordered(Mission::Move, nullptr, there, otherCell) && foot.CellAsked == 2);
	}
	// A shrouded cell for a type that may not MoveToShroud: no cell, no
	// order, false.
	scene.Start();
	there->AltFlags &= ~static_cast<unsigned>(AltCellFlag::Mapped);
	foot.CellAction = 1;
	Check("cell: move into the shroud, nothing", !foot.FootClass::CellClickedAction(1, &here, &other, false)
		&& foot.Orders == 0);
	scene.type->MoveToShroud = true;
	Check("cell: move into the shroud, MoveToShroud: the cell near it", foot.FootClass::CellClickedAction(1, &here, &other, false)
		&& foot.Ordered(Mission::Move, nullptr, there, otherCell));
	// In the air, NoMove: the nearest place in any zone.
	scene.Start();
	foot.Height = 1000;
	foot.CellAction = 2;
	Check("cell: in the air, no move", foot.FootClass::CellClickedAction(2, &here, &other, false)
		&& foot.Ordered(Mission::Move, nullptr, there, otherCell));
	foot.Height = 0;

	// PatrolWaypoint: controllable; FindMoveCell's cell used as it is.
	scene.Start();
	foot.CellAction = 51;
	Check("cell: patrol", foot.FootClass::CellClickedAction(51, &here, &other, false)
		&& foot.Ordered(Mission::Patrol, nullptr, there, nullptr));
	scene.Start();
	foot.CellAction = 51;
	there->AltFlags &= ~static_cast<unsigned>(AltCellFlag::Mapped);
	Check("cell: patrol into the shroud: the zero cell's", foot.FootClass::CellClickedAction(51, &here, &other, false)
		&& foot.Ordered(Mission::Patrol, nullptr, &world.At(0, 0), nullptr));
	scene.Start();
	foot.CellAction = 51;
	foot.Controllable = false;
	Check("cell: patrol, not controllable", !foot.FootClass::CellClickedAction(51, &here, &other, false) && foot.Orders == 0);

	// GuardArea: active or an engineer, and controllable.
	scene.Start();
	foot.CellAction = 26;
	foot.Active = false;
	Check("cell: guard area, neither active nor an engineer", !foot.FootClass::CellClickedAction(26, &here, &other, false)
		&& foot.Orders == 0);
	foot.Engineer = true;
	Check("cell: guard area, an engineer", foot.FootClass::CellClickedAction(26, &here, &other, false)
		&& foot.Ordered(Mission::Area_Guard, there, nullptr, nullptr));
	foot.Forget();
	foot.Controllable = false;
	Check("cell: guard area, not controllable", !foot.FootClass::CellClickedAction(26, &here, &other, false) && foot.Orders == 0);

	// Attack (no veinhole monster there): the cell.
	for (int action : {5, 63}) {
		scene.Start();
		foot.CellAction = action;
		Check("cell: attack the cell", foot.FootClass::CellClickedAction(5, &here, &other, false)
			&& foot.Ordered(Mission::Attack, there, nullptr, nullptr));
	}
	// Capture and Enter need IsControllable; Sabotage does not.
	struct Case
	{
		int Action;
		Mission Order;
		bool NeedsControl;
	};
	for (Case const & one : {Case{9, Mission::Capture, true}, Case{3, Mission::Enter, true}, Case{16, Mission::Sabotage, false}}) {
		scene.Start();
		foot.CellAction = one.Action;
		Check("cell: capture / enter / sabotage", foot.FootClass::CellClickedAction(0, &here, &other, false)
			&& foot.Ordered(one.Order, nullptr, there, nullptr));
		scene.Start();
		foot.CellAction = one.Action;
		foot.Controllable = false;
		bool const ok = foot.FootClass::CellClickedAction(0, &here, &other, false);
		Check("cell: capture / enter / sabotage, not controllable",
			one.NeedsControl ? (!ok && foot.Orders == 0) : (ok && foot.Ordered(one.Order, nullptr, there, nullptr)));
	}
	// Anything else: true, nothing.
	for (int action : {4, 7, 27, 52, 61, 64, 0, 99}) {
		scene.Start();
		foot.CellAction = action;
		Check("cell: other actions, true and nothing", foot.FootClass::CellClickedAction(1, &here, &other, false)
			&& foot.Orders == 0);
	}

	// EnterTunnel: the tube at (6, 6) leads to (9, 9), whose tube faces
	// 2: the step is AdjacentCell[(2 - 4) & 7] = AdjacentCell[6] = (-1, 0),
	// so the foot is sent to (8, 9).
	scene.Start();
	TubeClass * const entrance = new TubeClass(&here, 0); // never deleted
	CellStruct const far{9, 9};
	TubeClass * const exit = new TubeClass(&far, 2); // never deleted
	entrance->ExitCell = far;
	foot.CellAction = 35;
	Check("cell: enter tunnel", foot.FootClass::CellClickedAction(35, &here, &other, false)
		&& foot.Ordered(Mission::Move, nullptr, &world.At(8, 9), nullptr));
	(void)exit;
	scene.Start(); // the cells forget the tubes
	if constexpr (Fixes::Enabled) {
		// FIX FootClickNoTube: the executable reads through the missing tube.
		Check("cell: enter tunnel without a tube (fix)", foot.FootClass::CellClickedAction(35, &here, &other, false)
			&& foot.Orders == 0);
	}

	// The move flash: with MoveFeedback, at the cell (on the floor).
	AnimTypeClass * const flash = FlashType();
	world.Rules.MoveFlash = flash;
	scene.Start();
	TechnoClass::MoveFeedback = true;
	foot.CellAction = 1;
	int const anims = AnimClass::Array.Count;
	int const locals = InitialValues::g_a83e00.Count;
	Check("cell: move flash in a campaign", foot.FootClass::CellClickedAction(1, &here, &other, false)
		&& foot.Ordered(Mission::Move, nullptr, there, otherCell) && AnimClass::Array.Count == anims + 1
		&& InitialValues::g_a83e00.Count == locals
		&& AnimClass::Array.Items[anims]->Type == flash && AnimClass::Array.Items[anims]->Fetch_ID() != -2
		&& flash->YSortAdjust == 5);
	// A network game: the flash gets the id -2, goes to the list at
	// 0xA83E00, and the type's YSortAdjust stays -5000.
	scene.Start();
	TechnoClass::MoveFeedback = true;
	SessionClass::Instance.GameMode = 3;
	foot.CellAction = 2; // NoMove makes no flash
	Check("cell: no flash for no move", foot.FootClass::CellClickedAction(2, &here, &other, false)
		&& AnimClass::Array.Count == anims + 1 && InitialValues::g_a83e00.Count == locals);
	foot.Forget();
	foot.CellAction = 62;
	int const lastId = world.Scenario.UniqueID;
	Check("cell: move flash in a network game", foot.FootClass::CellClickedAction(62, &here, &other, false)
		&& foot.Ordered(Mission::Move, nullptr, there, otherCell) && AnimClass::Array.Count == anims + 1
		&& InitialValues::g_a83e00.Count == locals + 1
		&& InitialValues::g_a83e00.Items[locals]->Fetch_ID() == -2 && world.Scenario.UniqueID == lastId
		&& flash->YSortAdjust == -5000);
	world.Rules.MoveFlash = nullptr;
	if constexpr (Fixes::Enabled) {
		// FIX FootClickNoFlash: the executable writes through the null
		// type in a network game.
		foot.Forget();
		Check("cell: no MoveFlash type, no flash (fix)", foot.FootClass::CellClickedAction(1, &here, &other, false)
			&& foot.Orders == 1 && AnimClass::Array.Count == anims + 1 && InitialValues::g_a83e00.Count == locals + 1);
	}
	TechnoClass::MoveFeedback = false;
	SessionClass::Instance.GameMode = 0;
	flash->YSortAdjust = 5;
}

void TestFindMoveCell(Scene & scene)
{
	World & world = scene.World_;
	Foot & foot = *scene.foot;
	CellStruct here{6, 6};
	CellStruct found{-9, -9};

	scene.Start();
	foot.CellAction = 1;
	Check("find: the cell itself", foot.FindMoveCell(&found, &here, true) == &found && found.X == 6 && found.Y == 6
		&& foot.CellAsked == 1 && foot.LastCellCheckFog && !foot.LastCellIgnoreForce);
	world.At(6, 6).AltFlags &= ~static_cast<unsigned>(AltCellFlag::Mapped);
	found = CellStruct{-9, -9};
	Check("find: shrouded, no cell", foot.FindMoveCell(&found, &here, false) == &found && found.X == 0 && found.Y == 0);
	scene.type->MoveToShroud = true;
	found = CellStruct{-9, -9};
	Check("find: shrouded, MoveToShroud: the nearest place", foot.FindMoveCell(&found, &here, false) == &found
		&& found.X == 6 && found.Y == 6);
	// A Teleporter not answering NoMove skips the zone test; the answer
	// is the cell either way on this one-zone world.
	scene.Start();
	scene.type->Teleporter = true;
	foot.CellAction = 1;
	Check("find: a teleporter", foot.FindMoveCell(&found, &here, false) == &found && found.X == 6 && found.Y == 6);
}

void TestCellInfantryAircraft(Scene & scene)
{
	World & world = scene.World_;
	CellStruct here{6, 6};
	CellStruct other{7, 7};
	CellClass * const there = &world.At(6, 6);

	scene.Start();
	Soldier * const soldier = new Soldier; // never deleted
	InfantryTypeClass * const type = new InfantryTypeClass; // never deleted
	type->SpeedType = 2;
	type->MovementZone = 0;
	soldier->Type = type;
	soldier->Owner = scene.me;
	soldier->IsOnMap = true;
	soldier->Location = Centre(5, 8);
	for (Sequence deployed : {Sequence::Deploy, Sequence::Deployed, Sequence::DeployedFire, Sequence::DeployedIdle}) {
		soldier->Forget();
		soldier->SequenceAnim = deployed;
		soldier->CellAction = 2;
		Check("infantry cell: deployed, no move: nothing", !soldier->InfantryClass::CellClickedAction(2, &here, &other, true)
			&& soldier->Orders == 0 && soldier->CellAsked == 1 && !soldier->LastCellCheckFog && soldier->LastCellIgnoreForce);
		soldier->Forget();
		soldier->CellAction = 6;
		Check("infantry cell: deployed, another action: FootClass's", soldier->InfantryClass::CellClickedAction(2, &here, &other, false)
			&& soldier->Ordered(Mission::Harvest, nullptr, there, nullptr) && soldier->CellAsked == 2);
	}
	soldier->Forget();
	soldier->SequenceAnim = Sequence::Ready;
	soldier->CellAction = 2;
	Check("infantry cell: not deployed, no move: FootClass's", soldier->InfantryClass::CellClickedAction(2, &here, &other, false)
		&& soldier->Ordered(Mission::Move, nullptr, there, &world.At(7, 7)) && soldier->CellAsked == 2);
	soldier->Forget();
	soldier->Berzerk = true;
	soldier->CellAction = 6;
	Check("infantry cell: berzerk, nothing", !soldier->InfantryClass::CellClickedAction(6, &here, &other, false)
		&& soldier->Orders == 0);
	soldier->Berzerk = false;

	Jet * const jet = new Jet; // never deleted
	jet->Type = new AircraftTypeClass; // never deleted
	jet->Owner = scene.me;
	jet->CellAction = 6;
	Check("aircraft cell: FootClass's", jet->AircraftClass::CellClickedAction(1, &here, &other, true)
		&& jet->Ordered(Mission::Harvest, nullptr, there, nullptr) && jet->LastCellIgnoreForce);
}

} // namespace

int main()
{
	RulesToTheEnd(); // the types die announcing themselves to the rules
	World * const world = new World; // never deleted
	Scene scene(*world);
	TestGates(scene);
	TestSimpleActions(scene);
	TestGuardArea(scene);
	TestMove(scene);
	TestInfantry(scene);
	TestAircraft(scene);
	TestCellClick(scene);
	TestFindMoveCell(scene);
	TestCellInfantryAircraft(scene);
	if (failures == 0) {
		std::printf("w16l_footclick: all passed\n");
	}
	return failures == 0 ? 0 : 1;
}
