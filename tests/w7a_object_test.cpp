// VERIFIES 0x5F4D30 (ObjectClass::Limbo)
// VERIFIES 0x5F5280 (ObjectClass::Disappear)
// VERIFIES 0x5F65F0 (ObjectClass::UnInit)
// VERIFIES 0x5F44A0 (ObjectClass::Deselect)
// VERIFIES 0x6F7970 (TechnoClass::IsCloseEnough3D)
// Expected values by hand, from the pseudocode. The alpha picture's dirty
// rectangle: an object at (1024, 512, 0) is at screen ((1024 * 60) / 2 -
// (512 * 60) / 2) / 256 = 60, ((1024 * 30) / 2 + (512 * 30) / 2) / 256 =
// 90; with the view at (10, 5) that is client (50, 85); a picture of 21 x 9
// pixels centered there starts at 50 - 10 = 40, 85 - 4 = 81 (the halves
// round toward zero). Leptons to cells: 778 / 256 = 3, 1224 / 256 = 4;
// -200 / 256 and -1 / 256 are 0 toward zero.
#include "fakes.h"
#include "rules/rulesclass.h"

#include "abstract/abstractclass.h"
#include "animtype/animtypeclass.h"
#include "bomb/bombclass.h"
#include "cell/cellclass.h"
#include "display/displayclass.h"
#include "drawing/drawing.h"
#include "game/globals.h"
#include "graphics/shpstruct.h"
#include "house/houseclass.h"
#include "layer/logicclass.h"
#include "linetrail/linetrail.h"
#include "map/mapclass.h"
#include "object/pointerexpirednotification.h"
#include "runtime/fixes.h"
#include "session/sessionclass.h"
#include "tactical/tacticalclass.h"
#include "techno/technoclass.h"
#include "trigger/destroyedobjects.h"
#include "types/technotypeclass.h"

#include <cstdio>
#include <memory>
#include <vector>

namespace
{

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

// The TechnoClass constructor appends to TechnoClass::Array and nothing
// takes a techno out again: each test drops its own.
struct TechnoArrayGuard
{
	int Count = TechnoClass::Array.Count;
	~TechnoArrayGuard()
	{
		while (TechnoClass::Array.Count > Count) {
			TechnoClass::Array.RemoveItem(TechnoClass::Array.Count - 1);
		}
	}
};

// A 0x40000-entry map with cells only where the test puts them.
struct Board
{
	Board() : Cells(0x40000, nullptr), Storage(4)
	{
		OldItems = MapClass::Instance.Cells.Items;
		OldCapacity = MapClass::Instance.Cells.Capacity;
		MapClass::Instance.Cells.Items = Cells.data();
		MapClass::Instance.Cells.Capacity = static_cast<int>(Cells.size());
	}
	~Board()
	{
		MapClass::Instance.Cells.Items = OldItems;
		MapClass::Instance.Cells.Capacity = OldCapacity;
	}
	CellClass & Put(short x, short y)
	{
		CellClass & cell = Storage[Used++]; // never more than the four made
		cell.MapCoords = CellStruct{x, y};
		Cells[y * 0x200 + x] = &cell;
		return cell;
	}
	std::vector<CellClass *> Cells;
	std::vector<CellClass> Storage;
	int Used = 0;
	CellClass ** OldItems;
	int OldCapacity;
};

// Someone who holds object pointers: hears every object that goes away.
class Listener : public AbstractClass
{
public:
	Listener() { PointerExpiredNotification::NotifyInvalidObject.Array.AddItem(this); }
	~Listener() override
	{
		DynamicVectorClass<AbstractClass *> & list = PointerExpiredNotification::NotifyInvalidObject.Array;
		int const index = list.FindItemIndex(this);
		if (index != -1) {
			list.RemoveItem(index);
		}
	}
	AbstractType WhatAmI() const override { return AbstractType::Abstract; }
	void PointerExpired(AbstractClass * object, bool removed) override
	{
		++Heard;
		LastObject = object;
		LastRemoved = removed;
	}
	bool HeardOnce(AbstractClass * object, bool removed)
	{
		bool const ok = Heard == 1 && LastObject == object && LastRemoved == removed;
		Heard = 0;
		LastObject = nullptr;
		return ok;
	}
	int Heard = 0;
	AbstractClass * LastObject = nullptr;
	bool LastRemoved = false;
};

// What the tests change of the display and the session, put back at the end.
struct Globals
{
	bool OldActive = Game::IsActive;
	int OldMode = SessionClass::Instance.GameMode;
	HouseClass * OldPlayer = HouseClass::CurrentPlayer;
	TacticalClass * OldTactical = TacticalClass::Instance;
	ObjectClass * OldFollowed = DisplayClass::Instance.ObjectToFollow;
	bool OldFollow = DisplayClass::Instance.FollowObject;
	int OldSelected = ObjectClass::CurrentObjects.Count;
	int OldDestroyed = DestroyedObjects.Count;
	int OldDirty = Drawing::DirtyAreas.Count;
	int OldTrails = LineTrail::Array.Count;
	int OldLogic = LogicClass::Instance.Count;
	~Globals()
	{
		Game::IsActive = OldActive;
		SessionClass::Instance.GameMode = OldMode;
		HouseClass::CurrentPlayer = OldPlayer;
		TacticalClass::Instance = OldTactical;
		DisplayClass::Instance.ObjectToFollow = OldFollowed;
		DisplayClass::Instance.FollowObject = OldFollow;
		ObjectClass::CurrentObjects.Count = OldSelected;
		DestroyedObjects.Count = OldDestroyed;
		Drawing::DirtyAreas.Count = OldDirty;
		LineTrail::Array.Count = OldTrails;
		LogicClass::Instance.Count = OldLogic;
	}
};

void Select(ObjectClass & object)
{
	ObjectClass::CurrentObjects.AddItem(&object);
	object.IsSelected = true;
}

bool Listed(ObjectClass & object)
{
	return ObjectClass::CurrentObjects.FindItemIndex(&object) != -1;
}

void TestDeselect()
{
	Globals globals;
	DisplayClass & display = DisplayClass::Instance;
	DynamicVectorClass<ObjectClass *> & selected = ObjectClass::CurrentObjects;
	int const before = selected.Count;

	FakeObject object;
	FakeObject other;
	ObjectClass & slot = object;

	// Not selected: nothing happens, not even to a stale entry in the list
	// or to the view that follows it.
	selected.AddItem(&object);
	display.SetObjectToFollow(&object);
	slot.Deselect();
	Check("deselect: not selected, the list stays", selected.Count == before + 1 && Listed(object));
	Check("deselect: not selected, still followed", display.GetObjectToFollow() == &object);
	selected.Count = before;

	// Selected: out of the list, the flag down, the view lets go.
	Select(other);
	Select(object);
	slot.Deselect();
	Check("deselect: out of the list", selected.Count == before + 1 && !Listed(object) && Listed(other));
	Check("deselect: the flag", !object.IsSelected && other.IsSelected);
	Check("deselect: the view lets go", display.GetObjectToFollow() == nullptr && !display.FollowObject);

	// The view following something else keeps following it.
	Select(object);
	display.SetObjectToFollow(&other);
	slot.Deselect();
	Check("deselect: another followed object stays", display.GetObjectToFollow() == &other);
	Check("deselect: and the other stays selected", Listed(other) && other.IsSelected && !Listed(object));

	// Followed but the following switched off: the pointer is left alone
	// (GetObjectToFollow answers null then).
	Select(object);
	display.SetObjectToFollow(&object);
	display.FollowObject = false;
	slot.Deselect();
	Check("deselect: following switched off leaves the pointer", display.ObjectToFollow == &object);
	display.SetObjectToFollow(nullptr);

	// Listed twice: one entry leaves (the first equal one), the flag is
	// down all the same.
	selected.Count = before;
	selected.AddItem(&object);
	selected.AddItem(&other);
	selected.AddItem(&object);
	object.IsSelected = true;
	slot.Deselect();
	Check("deselect: listed twice, the first entry leaves", selected.Count == before + 2
		&& selected.Items[before] == &other && selected.Items[before + 1] == &object && !object.IsSelected);

	// The flag set without an entry: only the flag changes.
	selected.Count = before;
	selected.AddItem(&other);
	object.IsSelected = true;
	slot.Deselect();
	Check("deselect: the flag without an entry", selected.Count == before + 1 && !object.IsSelected);
	selected.Count = before;
	other.IsSelected = false;
}

void TestDisappear()
{
	Globals globals;
	TechnoArrayGuard technos;
	DisplayClass & display = DisplayClass::Instance;
	DynamicVectorClass<ObjectClass *> & selected = ObjectClass::CurrentObjects;
	int const before = selected.Count;
	SessionClass::Instance.GameMode = 0; // a campaign
	HouseClass::CurrentPlayer = nullptr;
	TacticalClass::Instance = nullptr;

	auto house = std::make_unique<HouseClass>();
	auto enemy = std::make_unique<HouseClass>();
	auto player = std::make_unique<HouseClass>();
	Listener listener;

	{
		// For good: deselected whoever owns it, the view lets go, every
		// holder of object pointers is told with `removed`.
		FakeObject object(AbstractType::Unit, house.get());
		ObjectClass & slot = object;
		house->IsHumanPlayer = true;
		Select(object);
		display.SetObjectToFollow(&object);
		slot.Disappear(true);
		Check("disappear: through the slot", object.Disappears == 1 && object.LastDisappearPermanent);
		Check("disappear for good: deselected", !object.IsSelected && selected.Count == before);
		Check("disappear for good: the view lets go", display.ObjectToFollow == nullptr && !display.FollowObject);
		Check("disappear for good: announced as removed", listener.HeardOnce(&object, true));

		// Not for good, the player's own: stays selected; the view lets go
		// all the same; announced as not removed.
		Select(object);
		display.SetObjectToFollow(&object);
		slot.Disappear(false);
		Check("disappear: the player's own stays selected", object.IsSelected && Listed(object));
		Check("disappear: the view lets go anyway", display.GetObjectToFollow() == nullptr);
		Check("disappear: announced as not removed", listener.HeardOnce(&object, false));

		// In the player's control counts as well (a campaign).
		house->IsHumanPlayer = false;
		house->IsInPlayerControl = true;
		slot.Disappear(false);
		Check("disappear: in the player's control stays selected", object.IsSelected && Listed(object));
		listener.Heard = 0;

		// Someone else's: deselected.
		house->IsInPlayerControl = false;
		slot.Disappear(false);
		Check("disappear: someone else's is deselected", !object.IsSelected && !Listed(object));
		Check("disappear: and announced", listener.HeardOnce(&object, false));

		// Outside a campaign only the player's house counts.
		SessionClass::Instance.GameMode = 5;
		house->IsHumanPlayer = true;
		Select(object);
		slot.Disappear(false);
		Check("disappear: skirmish, a human but not this player", !object.IsSelected);
		HouseClass::CurrentPlayer = house.get();
		Select(object);
		slot.Disappear(false);
		Check("disappear: skirmish, this player's", object.IsSelected && Listed(object));
		HouseClass::CurrentPlayer = nullptr;
		SessionClass::Instance.GameMode = 0;
		listener.Heard = 0;

		// No owner: deselected.
		object.Owner = nullptr;
		slot.Disappear(false);
		Check("disappear: no owner is deselected", !object.IsSelected && !Listed(object));
		listener.Heard = 0;

		// The view following something else keeps it.
		FakeObject other;
		display.SetObjectToFollow(&other);
		slot.Disappear(true);
		Check("disappear: another followed object stays", display.GetObjectToFollow() == &other);
		display.SetObjectToFollow(nullptr);
		// The other object, registered like every object, was told too;
		// the announced one itself as well.
		Check("disappear: one announcement", listener.HeardOnce(&object, true));

		// The line trail and the object forget each other; the trail is
		// not freed.
		LineTrail trail;
		trail.Owner = &object;
		object.LineTrailer = &trail;
		slot.Disappear(false);
		Check("disappear: the trail is unlinked", object.LineTrailer == nullptr && trail.Owner == nullptr);
		// A trail that names no owner is only dropped.
		object.LineTrailer = &trail;
		slot.Disappear(false);
		Check("disappear: an ownerless trail is dropped", object.LineTrailer == nullptr && trail.Owner == nullptr);
		// A trail that names another owner: that one loses its trail as
		// well (the unlink goes through the trail's owner).
		trail.Owner = &other;
		other.LineTrailer = &trail;
		object.LineTrailer = &trail;
		slot.Disappear(false);
		Check("disappear: a trail of another owner", object.LineTrailer == nullptr && other.LineTrailer == nullptr
			&& trail.Owner == nullptr);
		listener.Heard = 0;
	}

	{
		// A techno of another house that the player's sensors see keeps
		// its selection when it is not gone for good.
		Board board;
		CellClass & cell = board.Put(3, 4);
		player->ArrayIndex = 3;
		HouseClass::CurrentPlayer = player.get();
		enemy->IsHumanPlayer = false;
		enemy->IsInPlayerControl = false;

		FakeTechno techno(AbstractType::Unit);
		ObjectClass & slot = techno;
		techno.Owner = enemy.get();
		techno.Location = CoordStruct{3 * 256 + 5, 4 * 256 + 5, 0};

		cell.SensorsOfHouses[3] = 1;
		Select(techno);
		slot.Disappear(false);
		Check("disappear: a sensed techno stays selected", techno.IsSelected && Listed(techno));
		Check("disappear: the techno is announced", listener.HeardOnce(&techno, false));

		// Sensed by another house only: deselected.
		cell.SensorsOfHouses[3] = 0;
		cell.SensorsOfHouses[2] = 7;
		slot.Disappear(false);
		Check("disappear: not sensed by the player", !techno.IsSelected && !Listed(techno));

		// Sensed, but for good: deselected.
		cell.SensorsOfHouses[3] = 1;
		Select(techno);
		slot.Disappear(true);
		Check("disappear: sensed but for good", !techno.IsSelected && !Listed(techno));

		// Sensed, but without an owner: the answer does not count. The
		// announcement then reaches the techno itself, which reads its own
		// owner's index through null (FIX ExpiredNoOwner), so this runs
		// only under Fixes.
		if constexpr (Fixes::Enabled) {
			techno.Owner = nullptr;
			Select(techno);
			slot.Disappear(false);
			Check("disappear: sensed without an owner", !techno.IsSelected && !Listed(techno));
		}

		// No player at all: not sensed.
		techno.Owner = enemy.get();
		HouseClass::CurrentPlayer = nullptr;
		Select(techno);
		slot.Disappear(false);
		Check("disappear: no player, not sensed", !techno.IsSelected);
		HouseClass::CurrentPlayer = player.get();

		// Something that is not a techno is never asked about sensors.
		FakeObject plain(AbstractType::Unit, enemy.get());
		ObjectClass & plainSlot = plain;
		plain.Location = techno.Location;
		Select(plain);
		plainSlot.Disappear(false);
		Check("disappear: only technos are sensed", !plain.IsSelected && !Listed(plain));
		listener.Heard = 0;
		HouseClass::CurrentPlayer = nullptr;
	}
	Check("disappear: the selection is as before", selected.Count == before);
}

// TechnoTypeClass is abstract (WhatAmI); a concrete kind for the riders.
// Its kind is none of the four, so the cost multipliers answer 1.0 without
// asking the owner's country.
class RiderType : public TechnoTypeClass
{
public:
	RiderType() = default;
	AbstractType WhatAmI() const override { return AbstractType::Abstract; }
};

// A passenger: FakeFoot with the Foot flag the passenger chain asks for.
class Rider : public FakeFoot
{
public:
	Rider() : FakeFoot(AbstractType::Infantry)
	{
		AbstractFlags |= static_cast<unsigned char>(AbstractFlag::Foot);
	}
};

void TestUnInit()
{
	Globals globals;
	TechnoArrayGuard technos;
	TacticalClass::Instance = nullptr;
	Listener listener;
	int const before = DestroyedObjects.Count;

	{
		// A bomb on it is disarmed, the object announced as removed, put in
		// limbo through its slot, marked dead and listed as destroyed.
		FakeObject object;
		ObjectClass & slot = object;
		// The bomb constructor (0x4385D0) reads the rules' BombTickingSound.
		static RulesClass bombRules;
		RulesClass * const savedRules = RulesClass::Instance;
		RulesClass::Instance = &bombRules;
		BombClass bomb;
		RulesClass::Instance = savedRules;
		bomb.Target = &object;
		object.AttachedBomb = &bomb;
		object.BombVisible = true;
		object.IsAlive = true;
		slot.UnInit();
		Check("uninit: through the slot", object.UnInits == 1);
		Check("uninit: the bomb is disarmed", bomb.Harmless && bomb.Target == nullptr
			&& object.AttachedBomb == nullptr && !object.BombVisible);
		Check("uninit: announced as removed", listener.HeardOnce(&object, true));
		Check("uninit: limbo through the slot", object.Limbos == 1);
		Check("uninit: dead", !object.IsAlive);
		Check("uninit: listed as destroyed", DestroyedObjects.Count == before + 1
			&& DestroyedObjects.Items[before] == &object);

		// Nothing guards a second call: announced and listed again.
		slot.UnInit();
		Check("uninit: a second call lists it twice", DestroyedObjects.Count == before + 2
			&& DestroyedObjects.Items[before + 1] == &object && object.Limbos == 2);
		Check("uninit: and announces it again", listener.HeardOnce(&object, true));
	}
	// The destructor took the first entry out; the second is dropped here.
	Check("uninit: the destructor unlists one entry", DestroyedObjects.Count == before + 1);
	DestroyedObjects.Count = before;

	{
		// A techno's passengers die first, each through its own slots.
		FakeTechno carrier;
		ObjectClass & slot = carrier;
		// Each passenger's death is registered (0x702D40): its type is
		// asked for the cost and the loss counted on its owner, both
		// unchecked (see FIX RegisterDestructionNoType and FIX
		// VictimNoOwner), so the riders have both.
		static RiderType riderType;
		auto riders = std::make_unique<HouseClass>();
		Rider first;
		Rider second;
		first.TypePtr = &riderType;
		second.TypePtr = &riderType;
		first.Owner = riders.get();
		second.Owner = riders.get();
		first.NextObject = &second;
		carrier.Passengers.FirstPassenger = &first;
		carrier.Passengers.NumPassengers = 2;
		carrier.IsAlive = true;
		slot.UnInit();
		Check("uninit: the passengers leave", carrier.Passengers.FirstPassenger == nullptr
			&& carrier.Passengers.NumPassengers == 0);
		Check("uninit: each passenger is uninitialized once", first.UnInits == 1 && second.UnInits == 1);
		Check("uninit: the chain is cut", first.NextObject == nullptr && second.NextObject == nullptr);
		Check("uninit: each passenger's loss is counted on its owner", riders->TotalKilledUnits == 2);
		Check("uninit: the carrier goes to limbo and dies", carrier.Limbos == 1 && !carrier.IsAlive);
		// The fake passengers' UnInit stops at the fake (FootClass's body
		// is not converted): only the carrier is announced and listed.
		Check("uninit: the carrier is announced", listener.HeardOnce(&carrier, true));
		Check("uninit: the carrier is listed", DestroyedObjects.Count == before + 1
			&& DestroyedObjects.Items[before] == &carrier);
	}
	Check("uninit: unlisted by the destructor", DestroyedObjects.Count == before);
}

void TestLimbo(TacticalClass & tactical)
{
	// The objects here are of a non-techno kind (Bullet): ObjectClass::Mark
	// calls TechnoClass slot 176 on the four techno kinds, which a
	// FakeObject is not.
	Globals globals;
	Listener listener;
	DisplayClass & display = DisplayClass::Instance;
	LayerClass & ground = LayerArray[static_cast<int>(Layer::Ground)];
	int const oldGround = ground.Count;
	int const logicBefore = LogicClass::Instance.Count;
	SessionClass::Instance.GameMode = 0;
	TacticalClass::Instance = nullptr;
	Drawing::DirtyAreas.Count = 0;

	{
		FakeObject object(AbstractType::Bullet);
		object.InLimbo = false;
		object.IsOnMap = true;
		object.NeedsRedraw = true;
		Select(object);

		// The game is not running: nothing at all.
		Game::IsActive = false;
		Check("limbo: not while the game is inactive", !object.ObjectClass::Limbo());
		Check("limbo: and nothing is touched", object.IsSelected && object.Disappears == 0 && object.Marks == 0
			&& !object.InLimbo && object.NeedsRedraw && object.IsOnMap && listener.Heard == 0);

		// Already in limbo: nothing either.
		Game::IsActive = true;
		object.InLimbo = true;
		Check("limbo: not twice", !object.ObjectClass::Limbo());
		Check("limbo: and nothing is touched then", object.IsSelected && object.Disappears == 0 && object.Marks == 0
			&& object.NeedsRedraw && listener.Heard == 0);

		// Placed: deselected, gone for good, lifted off the map, out of
		// its layer, in limbo.
		object.InLimbo = false;
		object.LastLayer = Layer::Ground;
		ground.AddObject(&object, false);
		display.SetObjectToFollow(&object);
		Check("limbo: a placed object", object.ObjectClass::Limbo());
		Check("limbo: deselected", !object.IsSelected && !Listed(object));
		Check("limbo: disappears for good", object.Disappears == 1 && object.LastDisappearPermanent);
		Check("limbo: announced as removed", listener.HeardOnce(&object, true));
		Check("limbo: lifted off the map", object.Marks == 1 && object.LastMark == MarkType::Up && !object.IsOnMap);
		Check("limbo: out of its layer", ground.Count == oldGround && object.LastLayer == Layer::None);
		Check("limbo: the view lets go", display.GetObjectToFollow() == nullptr);
		Check("limbo: in limbo, no redraw owed", object.InLimbo && !object.NeedsRedraw);
		Check("limbo: no type, no dirty area", Drawing::DirtyAreas.Count == 0);
	}

	{
		// An object of a logic type leaves the logic list: always in a
		// campaign or a skirmish, in the other modes unless its id is -2.
		static AnimTypeClass type;
		type.IsLogic = true;
		struct Case
		{
			int Mode;
			int Id;
			bool Leaves;
		};
		Case const cases[] = {
			{0, -2, true}, {5, -2, true}, {3, -2, false}, {4, -2, false}, {1, -2, false},
			{3, -1, true}, {4, 77, true}, {0, 5, true},
		};
		bool allRight = true;
		for (Case const & each : cases) {
			FakeObject object(AbstractType::Bullet);
			object.TypePtr = &type;
			object.InLimbo = false;
			object.UniqueID = each.Id;
			LogicClass::Instance.AddObject(&object, false);
			SessionClass::Instance.GameMode = each.Mode;
			bool const done = object.ObjectClass::Limbo();
			bool const left = !object.IsInLogic && LogicClass::Instance.Count == logicBefore;
			if (!done || left != each.Leaves || !object.InLimbo) {
				std::printf("FAIL limbo: logic list, mode %d id %d\n", each.Mode, each.Id);
				allRight = false;
			}
			// The destructor takes a still-listed object out.
		}
		Check("limbo: the logic list", allRight);
		Check("limbo: the logic list is as before", LogicClass::Instance.Count == logicBefore);
		SessionClass::Instance.GameMode = 0;

		// A type that is not a logic type: the object stays listed.
		type.IsLogic = false;
		{
			FakeObject object(AbstractType::Bullet);
			object.TypePtr = &type;
			object.InLimbo = false;
			LogicClass::Instance.AddObject(&object, false);
			Check("limbo: not a logic type", object.ObjectClass::Limbo() && object.IsInLogic
				&& LogicClass::Instance.Count == logicBefore + 1);
		}
		Check("limbo: the destructor unlists it", LogicClass::Instance.Count == logicBefore);
		listener.Heard = 0;

		// A type with an alpha picture: the picture's rectangle around the
		// object becomes a dirty area with alpha.
		SHPStruct image;
		image.Type = 0;
		image.Width = 21;
		image.Height = 9;
		image.Frames = 1;
		type.AlphaImage = &image;
		TacticalClass::Instance = &tactical;
		Point2D const oldPos = tactical.TacticalPos;
		tactical.TacticalPos = Point2D{10, 5};
		{
			FakeObject object(AbstractType::Bullet);
			object.TypePtr = &type;
			object.InLimbo = false;
			object.Location = CoordStruct{1024, 512, 0};
			Check("limbo: with an alpha picture", object.ObjectClass::Limbo());
			Check("limbo: the picture's area is dirty", Drawing::DirtyAreas.Count == 1
				&& Drawing::DirtyAreas.Items[0] == DirtyAreaStruct{RectangleStruct{40, 81, 21, 9}, true});
		}
		Drawing::DirtyAreas.Count = 0;
		{
			// Even sizes halve exactly: 20 x 8 around client (50, 85).
			image.Width = 20;
			image.Height = 8;
			FakeObject object(AbstractType::Bullet);
			object.TypePtr = &type;
			object.InLimbo = false;
			object.Location = CoordStruct{1024, 512, 0};
			Check("limbo: an even picture", object.ObjectClass::Limbo() && Drawing::DirtyAreas.Count == 1
				&& Drawing::DirtyAreas.Items[0] == DirtyAreaStruct{RectangleStruct{40, 81, 20, 8}, true});
		}
		Drawing::DirtyAreas.Count = 0;
		tactical.TacticalPos = oldPos;
		type.AlphaImage = nullptr;
		TacticalClass::Instance = nullptr;
	}
}

void TestCloseEnough3D()
{
	Globals globals;
	TechnoArrayGuard technos;
	Board board;
	CellClass & cell = board.Put(3, 4);
	CellClass & origin = board.Put(0, 0);

	FakeTechno techno;
	ObjectClass & slot = techno;

	// The cell under the coordinates is asked through slot 234, with the
	// weapon given; the height does not count.
	techno.CloseEnough = true;
	CoordStruct coords{3 * 256 + 10, 4 * 256 + 200, 999};
	Check("close enough: the answer of slot 234", slot.IsCloseEnough3D(&coords, 2));
	Check("close enough: asked once about the cell", techno.CloseEnoughAsked == 1
		&& techno.LastCloseEnoughTarget == &cell && techno.LastCloseEnoughWeapon == 2);
	techno.CloseEnough = false;
	Check("close enough: a no is a no", !slot.IsCloseEnough3D(&coords, 0)
		&& techno.CloseEnoughAsked == 2 && techno.LastCloseEnoughWeapon == 0);

	// Negative leptons round toward zero: the cell at (0, 0).
	CoordStruct negative{-200, -1, 0};
	techno.CloseEnough = true;
	Check("close enough: negative leptons", slot.IsCloseEnough3D(&negative, 1)
		&& techno.LastCloseEnoughTarget == &origin);

	// A position the map has no cell for: the invalid cell, renamed to
	// that position.
	CoordStruct off{9 * 256, 7 * 256, 0};
	techno.CloseEnough = false;
	Check("close enough: off the map", !slot.IsCloseEnough3D(&off, -1)
		&& techno.LastCloseEnoughTarget == &MapClass::InvalidCell && techno.LastCloseEnoughWeapon == -1);
	Check("close enough: the invalid cell takes the position", MapClass::InvalidCell.MapCoords.X == 9
		&& MapClass::InvalidCell.MapCoords.Y == 7);
	Check("close enough: four questions", techno.CloseEnoughAsked == 4);

	// ObjectClass's own slot never is.
	FakeObject plain;
	ObjectClass & plainSlot = plain;
	Check("close enough: a plain object never is", !plainSlot.IsCloseEnough3D(&coords, 0));
}

} // namespace

int main()
{
	// A static: zeroed before its constructor runs.
	static TacticalClass tactical;
	CellStruct const oldInvalid = MapClass::InvalidCell.MapCoords;

	TestDeselect();
	TestDisappear();
	TestUnInit();
	TestLimbo(tactical);
	TestCloseEnough3D();

	MapClass::InvalidCell.MapCoords = oldInvalid;
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
