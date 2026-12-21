// BuildingClass: the building's radio and its state animation (wave 11b,
// lower range).
// VERIFIES 0x43C2D0 (BuildingClass::ReceiveCommand)
// VERIFIES 0x447780 (BuildingClass::BeginMode)
//
// Expected values by hand from the disassembly. TechnoClass's own
// ReceiveCommand (0x6F4AB0) is converted (wave 12a): for the commands
// asked here it hands on to RadioClass's body, which records a new command
// in LastCommands; Site::Ask puts -1 there first, so a recorded command
// shows that TechnoClass was asked. NotifyUnloaded is the exception:
// TechnoClass sends RequestUntether (25) and NotifyUnlink (3) back to the
// sender instead, which the visitor hears. The visitors answer every command
// from a table (AnswerPositive unless a test sets another) and record what
// they heard; the radio itself (RadioClass) is the converted one. The
// distances go through the game's table square root (Math::sqrt 0x4CAC40,
// converted and tested), which is the model for the cases at a threshold
// (383 and 384 against 384, 128 against 128); the others are well clear.
#include "library/delta6.h"
#include "w11y_common.h"
#include "w12a_typerules.h"

#include "aircraft/aircraftclass.h"
#include "aircrafttype/aircrafttypeclass.h"
#include "anim/animclass.h"
#include "animtype/animtypeclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "game/gameoptionsclass.h"
#include "game/globals.h"
#include "housetype/housetypeclass.h"
#include "infantry/infantryclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "library/library.h"
#include "mission/missioncontrolclass.h"
#include "object/pointerexpirednotification.h"
#include "saveload/classids.h"
#include "trigger/destroyedobjects.h"
#include "types/weapontypeclass.h"
#include "unit/unitclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <cstring>
#include <vector>

using namespace W11y;

namespace {

RadioCommand const Positive = RadioCommand::AnswerPositive;
RadioCommand const Negative = RadioCommand::AnswerNegative;
RadioCommand const Invalid = RadioCommand::AnswerInvalid;

RadioCommand Command(int value)
{
	return static_cast<RadioCommand>(value);
}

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

// Frees the animations made since it was built.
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

AnimTypeClass * typeItems[3];

AnimTypeClass & Named(int index, char const * id)
{
	static AnimTypeClass types[3];
	AnimTypeClass & type = types[index];
	std::strcpy(type.ID, id);
	type.End = 10;
	type.LoopEnd = 8;
	type.LoopCount = 2;
	type.Rate = 3;
	typeItems[index] = &type;
	return type;
}

struct Types
{
	Types()
		: Alpha(Named(0, "ALPHA")), Beta(Named(1, "BETA")), Gamma(Named(2, "GAMMA")),
		  OldItems(AnimTypeClass::ArrayItems), OldCount(AnimTypeClass::ArrayCount)
	{
		AnimTypeClass::ArrayItems = typeItems;
		AnimTypeClass::ArrayCount = 3;
	}
	~Types()
	{
		AnimTypeClass::ArrayItems = OldItems;
		AnimTypeClass::ArrayCount = OldCount;
	}
	AnimTypeClass & Alpha;
	AnimTypeClass & Beta;
	AnimTypeClass & Gamma;
	AnimTypeClass ** OldItems;
	int OldCount;
};

void Name(BuildingTypeClass & type, BuildingAnimSlot slot, char const * anim, char const * damaged, char const * garrisoned)
{
	BuildingTypeClass::BuildingAnimData & data = type.BuildingAnim[static_cast<int>(slot)];
	std::strcpy(data.Anim, anim);
	std::strcpy(data.Damaged, damaged);
	std::strcpy(data.Garrisoned, garrisoned);
}

AnimTypeClass const * TypeIn(BuildingClass const & building, BuildingAnimSlot slot)
{
	AnimClass const * const anim = building.Anims[static_cast<int>(slot)];
	return anim != nullptr ? anim->Type : nullptr;
}

int destroyed = 0;

// An animation that counts its deletion (DestroyNthAnim).
class Anim : public FakeAnim
{
public:
	~Anim() override { ++destroyed; }
	HouseClass * GetOwningHouse() const override { return nullptr; }
	ObjectTypeClass * GetType() const override { return nullptr; }
};

// A techno that answers the building from a table and records what it
// heard.
template<class Base>
class Visitor : public Base
{
public:
	Visitor()
	{
		for (RadioCommand & answer : Answers) {
			answer = Positive;
		}
	}
	RadioCommand ReceiveCommand(TechnoClass *, RadioCommand command, AbstractClass *& data) override
	{
		Heard.push_back(static_cast<int>(command));
		HeardData.push_back(data);
		return Answers[static_cast<int>(command)];
	}
	void Scatter(CoordStruct const & coords, bool ignoreMission, bool ignoreDestination) override
	{
		++Scatters;
		ScatterAt = coords;
		ScatterBoth = ignoreMission && ignoreDestination;
	}
	int Count(int command) const
	{
		int count = 0;
		for (int heard : Heard) {
			count += heard == command ? 1 : 0;
		}
		return count;
	}
	bool Got(int command) const
	{
		for (int heard : Heard) {
			if (heard == command) {
				return true;
			}
		}
		return false;
	}
	// The data that came with the last `command`.
	AbstractClass * DataOf(int command) const
	{
		AbstractClass * found = nullptr;
		for (std::size_t i = 0; i < Heard.size(); ++i) {
			if (Heard[i] == command) {
				found = HeardData[i];
			}
		}
		return found;
	}
	RadioCommand Answers[40];
	std::vector<int> Heard;
	std::vector<AbstractClass *> HeardData;
	int Scatters = 0;
	CoordStruct ScatterAt{-1, -1, -1};
	bool ScatterBoth = false;
};

using UnitVisitor = Visitor<FakeUnit>;
using InfantryVisitor = Visitor<FakeInfantry>;
using AircraftVisitor = Visitor<FakeAircraft>;

CoordStruct const Here{6 * 256, 6 * 256, 0}; // the building's position: cell (6, 6)

// A placed, powered, idle building of house 1 with two link slots, a unit
// of the same house, and a count of the questions that reached
// TechnoClass's body (through RadioClass's record).
struct Site
{
	Site()
	{
		Ours.Type = &Country;
		Ours.ArrayIndex = 1;
		Theirs.Type = &Country;
		Theirs.ArrayIndex = 2;
		Type.Strength = 100;
		Building.Type = &Type;
		Building.Owner = &Ours;
		Building.Health = 100;
		Building.HasPower = true;
		Building.InLimbo = false;
		Building.BState = 1;
		Building.Location = Here;
		Building.RadioLinks.SetCapacity(2, nullptr);
		Building.RadioLinks.Items[0] = nullptr;
		Building.RadioLinks.Items[1] = nullptr;
		UnitType.Strength = 100;
		Unit.Type = &UnitType;
		Unit.Owner = &Ours;
		Unit.Health = 100;
		Unit.Location = Here;
	}
	~Site()
	{
		Building.RadioLinks.Items[0] = nullptr;
		Building.RadioLinks.Items[1] = nullptr;
		Building.Passengers.FirstPassenger = nullptr;
		Building.Passengers.NumPassengers = 0;
		DestroyedObjects.Count = Destroyed;
	}
	RadioCommand Ask(TechnoClass * from, RadioCommand command)
	{
		Data = nullptr;
		Building.LastCommands[0] = -1;
		RadioCommand const answer = Building.BuildingClass::ReceiveCommand(from, command, Data);
		if (Building.LastCommands[0] == static_cast<int>(command)) {
			++BaseCalls;
			BaseCommand = command;
		}
		return answer;
	}
	int Destroyed = DestroyedObjects.Count;
	int BaseCalls = 0;
	RadioCommand BaseCommand = Invalid;
	AbstractClass * Data = nullptr;
	HouseTypeClass Country;
	HouseClass Ours;
	HouseClass Theirs;
	BuildingTypeClass Type;
	UnitTypeClass UnitType;
	UnitVisitor Unit;
	FakeBuilding Building;
};

void Test_BeginMode(World &)
{
	Types types;
	Cleanup cleanup;
	BuildingTypeClass type;
	type.Strength = 100;
	type.BuildingAnimFrame[0] = {1, 2, 9};
	type.BuildingAnimFrame[1] = {7, 4, 3};
	type.BuildingAnimFrame[2] = {5, 4, 3};
	type.BuildingAnimFrame[3] = {11, 2, 9};
	HouseTypeClass country;
	HouseClass house;
	house.Type = &country;
	FakeBuilding building;
	building.Type = &type;
	building.Owner = &house;
	building.Health = 100;
	building.InLimbo = false;
	building.Location = Here;
	Unsorted::CurrentFrame = 1000;

	// From no state (-1, the constructor's): played at once.
	building.BState = -1;
	building.QueueBState = -1;
	building.Animation.Timer.Clock = 77;
	building.BeginMode(2);
	Check("mode: the state set, nothing queued", building.BState == 2 && building.QueueBState == -1);
	Check("mode: the state's first frame and frame time", building.Animation.Value == 5 && building.Animation.Rate == 3
		&& building.Animation.Timer.StartTime == 1000 && building.Animation.Timer.TimeLeft == 3);
	Check("mode: the timer's clock left alone", building.Animation.Timer.Clock == 77);
	Check("mode: no animations outside setup", AnimClass::Array.Count == cleanup.Anims);

	// While one plays, another waits in the queue.
	Unsorted::CurrentFrame = 1010;
	building.BeginMode(3);
	Check("mode: queued while one plays", building.BState == 2 && building.QueueBState == 3
		&& building.Animation.Value == 5 && building.Animation.Timer.StartTime == 1000);

	// Construction (0) never waits.
	building.BeginMode(0);
	Check("mode: construction at once", building.BState == 0 && building.QueueBState == -1
		&& building.Animation.Value == 1 && building.Animation.Rate == 9 && building.Animation.Timer.StartTime == 1010);

	// A Normalized type's frame time follows the game speed (speed 2: rate
	// 3 gives 4, rate 9 gives 72 / 3 = 24), construction excepted.
	type.Normalized = true;
	int const speed = GameOptionsClass::Instance.GameSpeed;
	GameOptionsClass::Instance.GameSpeed = 2;
	building.BState = -1;
	building.BeginMode(1);
	Check("mode, normalized: the speed's frame time", building.Animation.Rate == 4 && building.Animation.Timer.TimeLeft == 4
		&& building.Animation.Value == 7);
	building.BState = -1;
	building.BeginMode(3);
	Check("mode, normalized: a long frame time divided", building.Animation.Rate == 24);
	building.BeginMode(0);
	Check("mode, normalized: construction keeps its own", building.Animation.Rate == 9 && building.BState == 0);
	GameOptionsClass::Instance.GameSpeed = speed;
	type.Normalized = false;

	// During setup a state never waits, and the idle and active
	// animations start (an empty name starts nothing).
	Name(type, BuildingAnimSlot::Idle, "ALPHA", "GAMMA", "BETA");
	Name(type, BuildingAnimSlot::Active, "BETA", "GAMMA", "ALPHA");
	Name(type, BuildingAnimSlot::ActiveTwo, "", "", "");
	Name(type, BuildingAnimSlot::ActiveFour, "GAMMA", "ALPHA", "ALPHA");
	Name(type, BuildingAnimSlot::Upgrade1, "ALPHA", "ALPHA", "ALPHA");
	++Unsorted::ScenarioInit;
	building.BState = 2;
	building.BeginMode(3);
	Check("mode, setup: played at once", building.BState == 3 && building.QueueBState == -1 && building.Animation.Value == 11);
	Check("mode, setup: the idle and active animations", TypeIn(building, BuildingAnimSlot::Idle) == &types.Alpha
		&& TypeIn(building, BuildingAnimSlot::Active) == &types.Beta
		&& TypeIn(building, BuildingAnimSlot::ActiveTwo) == nullptr
		&& TypeIn(building, BuildingAnimSlot::ActiveThree) == nullptr
		&& TypeIn(building, BuildingAnimSlot::ActiveFour) == &types.Gamma);
	Check("mode, setup: no other slot", TypeIn(building, BuildingAnimSlot::Upgrade1) == nullptr);

	// Damaged (40 of 100, not above ConditionYellow 0.5): the damaged
	// names; garrisoned: the garrison's.
	building.Health = 40;
	building.BeginMode(1);
	Check("mode, setup, damaged: the damaged names", TypeIn(building, BuildingAnimSlot::Idle) == &types.Gamma
		&& TypeIn(building, BuildingAnimSlot::Active) == &types.Gamma
		&& TypeIn(building, BuildingAnimSlot::ActiveFour) == &types.Alpha);
	building.Health = 100;
	FakeInfantry tenant;
	building.Occupants.AddItem(&tenant);
	building.BeginMode(1);
	Check("mode, setup, garrisoned: the garrison's names", TypeIn(building, BuildingAnimSlot::Idle) == &types.Beta
		&& TypeIn(building, BuildingAnimSlot::Active) == &types.Alpha
		&& TypeIn(building, BuildingAnimSlot::ActiveFour) == &types.Alpha);
	building.Occupants.Clear();
	--Unsorted::ScenarioInit;
	building.DestroyNthAnim(BuildingAnimSlot::All);
}

void Test_Unlink(World &)
{
	Site site;
	site.Building.BState = 2;
	site.Building.RadioLinks.Items[1] = &site.Unit;
	Check("unlink: positive", site.Ask(&site.Unit, RadioCommand::NotifyUnlink) == Positive);
	Check("unlink: the idle state asked for (queued behind the one playing)", site.Building.QueueBState == 1
		&& site.Building.BState == 2);
	// RadioClass, through TechnoClass, forgets the sender's link.
	Check("unlink: TechnoClass told, the sender's link gone", site.BaseCalls == 1
		&& site.BaseCommand == RadioCommand::NotifyUnlink && site.Building.RadioLinks.Items[1] == nullptr);
	Check("unlink: nothing sent back untethered", site.Unit.Heard.empty());
}

void Test_Unloaded(World &)
{
	RadioCommand const Unloaded = RadioCommand::NotifyUnloaded;
	RadioCommand const RunAway = Command(23);
	Site site;
	site.Type.UnitRepair = true;
	// sqrt(300^2 + 200^2) = 360: close by.
	site.Unit.Location = CoordStruct{Here.X + 300, Here.Y + 200, 0};
	// TechnoClass's body answers by sending RequestUntether (25) and
	// NotifyUnlink (3) to the sender: one of each per question.
	int const Untether = static_cast<int>(RadioCommand::RequestUntether);
	int const Unlink = static_cast<int>(RadioCommand::NotifyUnlink);
	Check("unloaded, repair bay, close: positive", site.Ask(&site.Unit, Unloaded) == Positive
		&& site.Unit.Count(Untether) == 0);
	// sqrt(2 * 300^2) = 424: gone on.
	site.Unit.Location = CoordStruct{Here.X + 300, Here.Y - 300, 0};
	Check("unloaded, repair bay, away: run away", site.Ask(&site.Unit, Unloaded) == RunAway
		&& site.Unit.Heard.size() == 2 && site.Unit.Heard[0] == Untether && site.Unit.Heard[1] == Unlink);
	// Exactly 384 is not under it; the height counts too.
	site.Unit.Location = CoordStruct{Here.X, Here.Y, 384};
	Check("unloaded, repair bay, 384 up: run away", site.Ask(&site.Unit, Unloaded) == RunAway
		&& site.Unit.Count(Untether) == 2);
	site.Unit.Location = CoordStruct{Here.X - 383, Here.Y, 0};
	Check("unloaded, repair bay, 383: positive", site.Ask(&site.Unit, Unloaded) == Positive
		&& site.Unit.Count(Untether) == 2);
	site.Type.UnitRepair = false;
	site.Type.Bunker = true;
	site.Unit.Location = CoordStruct{Here.X + 100, Here.Y, 0};
	Check("unloaded, bunker, close: positive", site.Ask(&site.Unit, Unloaded) == Positive
		&& site.Unit.Count(Untether) == 2);
	site.Type.Bunker = false;
	Check("unloaded, other: positive after TechnoClass", site.Ask(&site.Unit, Unloaded) == Positive
		&& site.Unit.Count(Untether) == 3 && site.Unit.Count(Unlink) == 3);
	site.Type.WeaponsFactory = true;
	Check("unloaded, weapons factory: run away, even close by", site.Ask(&site.Unit, Unloaded) == RunAway
		&& site.Unit.Count(Untether) == 4);
	Check("unloaded: RadioClass not reached", site.BaseCalls == 0);
}

void Test_Construction(World &)
{
	Types types;
	Cleanup cleanup;
	{
		Site site;
		site.Building.CurrentMission = Mission::Guard;
		Check("building: positive", site.Ask(&site.Unit, Command(11)) == Positive);
		Check("building: Repair queued, TechnoClass told", site.Building.QueuedMission == Mission::Repair
			&& site.BaseCalls == 1 && site.BaseCommand == Command(11));
	}
	{
		// A construction yard done building: Guard, and the build
		// animations swapped for Production.
		Site site;
		site.Type.ConstructionYard = true;
		Name(site.Type, BuildingAnimSlot::Production, "ALPHA", "BETA", "GAMMA");
		site.Building.CurrentMission = Mission::Construction;
		site.Building.Anims[static_cast<int>(BuildingAnimSlot::PreProduction)] = new Anim;
		site.Building.Anims[static_cast<int>(BuildingAnimSlot::Idle)] = new Anim;
		destroyed = 0;
		Check("complete: positive", site.Ask(&site.Unit, Command(12)) == Positive && site.BaseCalls == 1);
		Check("complete: Guard queued", site.Building.QueuedMission == Mission::Guard);
		Check("complete: the pre-production and idle animations gone", destroyed == 2
			&& site.Building.Anims[static_cast<int>(BuildingAnimSlot::PreProduction)] == nullptr
			&& site.Building.Anims[static_cast<int>(BuildingAnimSlot::Idle)] == nullptr);
		Check("complete: the production animation", TypeIn(site.Building, BuildingAnimSlot::Production) == &types.Alpha);
		// Damaged: the damaged name.
		site.Building.Health = 50;
		site.Ask(&site.Unit, Command(12));
		Check("complete, damaged: the damaged production animation",
			TypeIn(site.Building, BuildingAnimSlot::Production) == &types.Beta);
		// Selling: nothing but TechnoClass.
		site.Building.DestroyNthAnim(BuildingAnimSlot::All);
		site.Building.CurrentMission = Mission::Selling;
		site.Building.QueuedMission = Mission::None;
		Check("complete, selling: positive", site.Ask(&site.Unit, Command(12)) == Positive && site.BaseCalls == 3);
		Check("complete, selling: nothing queued or played", site.Building.QueuedMission == Mission::None
			&& TypeIn(site.Building, BuildingAnimSlot::Production) == nullptr);
		// Not a yard: Guard only.
		site.Type.ConstructionYard = false;
		site.Building.CurrentMission = Mission::Construction;
		site.Ask(&site.Unit, Command(12));
		Check("complete, no yard: Guard, no animation", site.Building.QueuedMission == Mission::Guard
			&& TypeIn(site.Building, BuildingAnimSlot::Production) == nullptr);
		site.Building.DestroyNthAnim(BuildingAnimSlot::All);
		// LIBRARY Delta6 (Phobos 0.5): any Factory=BuildingType building
		// as a yard; a Factory=InfantryType one as a soldier walks out
		// (Infantry_Production_Anim, from BuildingClass::KickOutUnit).
		site.Type.Factory = AbstractType::BuildingType;
		site.Building.CurrentMission = Mission::Construction;
		site.Ask(&site.Unit, Command(12));
		Check("complete, a building factory, no library: no animation",
			TypeIn(site.Building, BuildingAnimSlot::Production) == nullptr);
		Library::Select(Library::Id::Delta6);
		site.Building.CurrentMission = Mission::Construction;
		site.Ask(&site.Unit, Command(12));
		Check("delta6 complete, a building factory: the production animation",
			TypeIn(site.Building, BuildingAnimSlot::Production) == &types.Beta);
		site.Building.DestroyNthAnim(BuildingAnimSlot::All);
		site.Type.Factory = AbstractType::InfantryType;
		site.Building.Anims[static_cast<int>(BuildingAnimSlot::Idle)] = new Anim;
		destroyed = 0;
		Library::Delta6::Infantry_Production_Anim(&site.Building);
		Check("delta6 barracks: the idle animation stopped, the production one played", destroyed == 1
			&& site.Building.Anims[static_cast<int>(BuildingAnimSlot::Idle)] == nullptr
			&& TypeIn(site.Building, BuildingAnimSlot::Production) == &types.Beta);
		site.Building.DestroyNthAnim(BuildingAnimSlot::All);
		Library::Clear();
		Library::Delta6::Infantry_Production_Anim(&site.Building);
		Check("barracks, no library: none", TypeIn(site.Building, BuildingAnimSlot::Production) == nullptr);
		site.Type.Factory = AbstractType::None;
		site.Building.DestroyNthAnim(BuildingAnimSlot::All);
	}
	{
		Site site;
		site.Type.WeaponsFactory = true;
		Check("redraw, weapons factory: positive itself", site.Ask(&site.Unit, RadioCommand::RequestRedraw) == Positive
			&& site.BaseCalls == 0);
		site.Type.WeaponsFactory = false;
		// TechnoClass hands both on to RadioClass and ObjectClass: a
		// redraw is positive, anything else invalid.
		Check("redraw, other: TechnoClass's answer", site.Ask(&site.Unit, RadioCommand::RequestRedraw) == Positive
			&& site.BaseCalls == 1);
		Check("an unknown command: TechnoClass's answer", site.Ask(&site.Unit, Command(4)) == Invalid
			&& site.Ask(&site.Unit, Command(40)) == Invalid && site.BaseCalls == 3 && site.BaseCommand == Command(40));
	}
}

void Test_CanLoad(World &)
{
	RadioCommand const CanLoad = Command(15);
	int const OnDepot = 35;
	{
		Site site;
		site.Type.Grinding = true;
		Check("can load, grinder: positive", site.Ask(&site.Unit, CanLoad) == Positive && site.BaseCalls == 1
			&& site.BaseCommand == CanLoad);
		site.Unit.Owner = &site.Theirs;
		Check("can load, not allied: invalid", site.Ask(&site.Unit, CanLoad) == Invalid && site.BaseCalls == 2);
		site.Unit.Owner = &site.Ours;
		site.Building.CurrentMission = Mission::Construction;
		Check("can load, being built: negative", site.Ask(&site.Unit, CanLoad) == Negative);
		site.Building.CurrentMission = Mission::Selling;
		Check("can load, being sold: negative", site.Ask(&site.Unit, CanLoad) == Negative);
		site.Building.CurrentMission = Mission::None;
		site.Building.BState = 0;
		Check("can load, construction state: negative", site.Ask(&site.Unit, CanLoad) == Negative);
		site.Building.BState = 1;
		// No free link (both slots taken by others): refused, but not
		// during setup.
		UnitVisitor a;
		UnitVisitor b;
		site.Building.RadioLinks.Items[0] = &a;
		site.Building.RadioLinks.Items[1] = &b;
		Check("can load, no free link: negative", site.Ask(&site.Unit, CanLoad) == Negative);
		++Unsorted::ScenarioInit;
		Check("can load, no free link during setup: positive", site.Ask(&site.Unit, CanLoad) == Positive);
		--Unsorted::ScenarioInit;
		site.Building.RadioLinks.Items[1] = &site.Unit;
		Check("can load, already linked: positive", site.Ask(&site.Unit, CanLoad) == Positive);
		site.Building.RadioLinks.Items[0] = nullptr;
		site.Building.RadioLinks.Items[1] = nullptr;
		// Water and land.
		site.Type.Naval = true;
		Check("can load, naval building, land unit: negative", site.Ask(&site.Unit, CanLoad) == Negative);
		site.UnitType.Naval = true;
		Check("can load, naval both: positive", site.Ask(&site.Unit, CanLoad) == Positive);
		site.Type.Naval = false;
		Check("can load, land building, ship: negative", site.Ask(&site.Unit, CanLoad) == Negative);
		site.UnitType.MovementZone = 5;
		Check("can load, amphibious ship into land: positive", site.Ask(&site.Unit, CanLoad) == Positive);
		site.UnitType.Naval = false;
		// A land amphibious crusher or destroyer into a naval building:
		// gamemd says no; LIBRARY Delta6 (Phobos 0.5's fix) as Amphibious.
		site.Type.Naval = true;
		for (int const zone : {3, 4}) {
			site.UnitType.MovementZone = zone;
			Check(zone == 3 ? "can load, amphibious destroyer into water: negative"
							: "can load, amphibious crusher into water: negative",
				site.Ask(&site.Unit, CanLoad) == Negative);
			Library::Select(Library::Id::Delta6);
			Check(zone == 3 ? "can load, amphibious destroyer into water, delta6: positive"
							: "can load, amphibious crusher into water, delta6: positive",
				site.Ask(&site.Unit, CanLoad) == Positive);
			Library::Clear();
		}
		site.UnitType.MovementZone = 1;
		Library::Select(Library::Id::Delta6);
		Check("can load, crusher into water, delta6: negative", site.Ask(&site.Unit, CanLoad) == Negative);
		Library::Clear();
		site.Type.Naval = false;
		site.UnitType.MovementZone = 0;
		site.UnitType.BalloonHover = true;
		Check("can load, balloon hover: negative", site.Ask(&site.Unit, CanLoad) == Negative);
		site.UnitType.BalloonHover = false;
		site.Building.HasPower = false;
		Check("can load, no power: negative", site.Ask(&site.Unit, CanLoad) == Negative);
		site.Building.HasPower = true;
		site.Type.Grinding = false;
		Check("can load, nothing it takes: invalid", site.Ask(&site.Unit, CanLoad) == Invalid);
	}
	{
		// Absorbers: by kind, room and size.
		Site site;
		InfantryTypeClass infantryType;
		infantryType.Strength = 100;
		InfantryVisitor soldier;
		soldier.Type = &infantryType;
		soldier.Owner = &site.Ours;
		soldier.Health = 100;
		site.Type.UnitAbsorb = true;
		site.Type.Passengers = 2;
		site.Type.SizeLimit = 3.0;
		site.UnitType.TechnoTypeClass::Size = 3.0;
		site.Building.Passengers.NumPassengers = 1;
		Check("absorb: a unit that fits", site.Ask(&site.Unit, CanLoad) == Positive);
		Check("absorb: an infantry into a unit absorber", site.Ask(&soldier, CanLoad) == Negative);
		site.UnitType.TechnoTypeClass::Size = 3.5;
		Check("absorb: too big (nothing else it takes)", site.Ask(&site.Unit, CanLoad) == Invalid);
		site.UnitType.TechnoTypeClass::Size = 1.0;
		site.Building.Passengers.NumPassengers = 2;
		Check("absorb: full", site.Ask(&site.Unit, CanLoad) == Invalid);
		site.Building.Passengers.NumPassengers = 0;
		site.Type.UnitAbsorb = false;
		site.Type.InfantryAbsorb = true;
		Check("absorb: a unit into an infantry absorber", site.Ask(&site.Unit, CanLoad) == Negative);
		infantryType.TechnoTypeClass::Size = 1.0; // the field (InfantryTypeClass::Size() is slot 12)
		Check("absorb: an infantry into one", site.Ask(&soldier, CanLoad) == Positive);
		// A free link is not needed by an absorber.
		UnitVisitor a;
		UnitVisitor b;
		site.Building.RadioLinks.Items[0] = &a;
		site.Building.RadioLinks.Items[1] = &b;
		Check("absorb: no free link needed", site.Ask(&soldier, CanLoad) == Positive);
		site.Building.RadioLinks.Items[0] = nullptr;
		site.Building.RadioLinks.Items[1] = nullptr;

		// Library Delta 4 (Phobos 0.4): asked again on the way in and at
		// the door; gamemd lets a soldier in past Passengers=.
		RadioCommand const Loading = Command(14);
		RadioCommand const Complete = Command(21);
		site.Building.Passengers.NumPassengers = 2;
		Check("absorb, full: complete enter, positive", site.Ask(&soldier, Complete) == Positive);
		Library::Clear();
		Library::Select(Library::Id::Delta4);
		Check("delta4 absorb, full: loading refused", site.Ask(&soldier, Loading) == Negative);
		Check("delta4 absorb, full: complete enter refused", site.Ask(&soldier, Complete) == Negative);
		site.Building.Passengers.NumPassengers = 1;
		Check("delta4 absorb, room: complete enter, positive", site.Ask(&soldier, Complete) == Positive);
		infantryType.TechnoTypeClass::Size = 3.5;
		Check("delta4 absorb, too big: complete enter refused", site.Ask(&soldier, Complete) == Negative);
		infantryType.TechnoTypeClass::Size = 1.0;
		Library::Clear();
		site.Building.Passengers.NumPassengers = 0;
	}
	{
		// Bunkers and repair bays ask whether the visitor is on the depot.
		Site site;
		site.Type.Bunker = true;
		Check("bunker: a unit that cannot enter one", site.Ask(&site.Unit, CanLoad) == Negative && !site.Unit.Got(OnDepot));
		static WeaponTypeClass gun;
		site.UnitType.Bunkerable = true;
		site.UnitType.Turret = true;
		site.UnitType.Weapon[0].WeaponType = &gun;
		site.Unit.Answers[OnDepot] = Negative;
		Check("bunker: one that can, not on the depot", site.Ask(&site.Unit, CanLoad) == Positive && site.Unit.Got(OnDepot));
		site.Unit.Answers[OnDepot] = Positive;
		Check("bunker: one on the depot", site.Ask(&site.Unit, CanLoad) == Negative);
		site.Type.Bunker = false;
		site.Type.UnitRepair = true;
		Check("repair bay: a unit on the depot", site.Ask(&site.Unit, CanLoad) == Negative);
		site.Unit.Answers[OnDepot] = Invalid;
		Check("repair bay: a unit not on it", site.Ask(&site.Unit, CanLoad) == Positive);
		InfantryTypeClass infantryType;
		infantryType.Strength = 100;
		InfantryVisitor soldier;
		soldier.Type = &infantryType;
		soldier.Owner = &site.Ours;
		Check("repair bay: no infantry", site.Ask(&soldier, CanLoad) == Negative && !soldier.Got(OnDepot));
		AircraftTypeClass planeType;
		planeType.Strength = 100;
		AircraftVisitor plane;
		plane.Type = &planeType;
		plane.Owner = &site.Ours;
		plane.Answers[OnDepot] = Invalid;
		Check("repair bay: an aircraft", site.Ask(&plane, CanLoad) == Positive && plane.Got(OnDepot));
		site.Type.UnitRepair = false;
		site.Type.Helipad = true;
		Check("helipad: an aircraft", site.Ask(&plane, CanLoad) == Positive);
		Check("helipad: a unit", site.Ask(&site.Unit, CanLoad) == Negative);
	}
	{
		// Hospitals and armories: infantry, decided by the building's Ammo.
		Site site;
		InfantryTypeClass infantryType;
		infantryType.Strength = 100;
		InfantryVisitor soldier;
		soldier.Type = &infantryType;
		soldier.Owner = &site.Ours;
		site.Type.Hospital = true;
		site.Building.Ammo = 0;
		Check("hospital: no ammo, negative", site.Ask(&soldier, CanLoad) == Negative);
		site.Building.Ammo = 1;
		Check("hospital: with ammo, positive", site.Ask(&soldier, CanLoad) == Positive);
		soldier.MindControlledByAUnit = true;
		Check("hospital: a mind-controlled soldier", site.Ask(&soldier, CanLoad) == Negative);
		soldier.MindControlledByAUnit = false;
		Check("hospital: a unit (nothing else it takes)", site.Ask(&site.Unit, CanLoad) == Invalid);
		site.Type.Hospital = false;
		site.Type.Armory = true;
		Check("armory: with ammo, positive", site.Ask(&soldier, CanLoad) == Positive);
	}
	{
		// Refineries take harvesters and weeders take weeders, when empty.
		Site site;
		site.Type.DockUnload = true;
		Check("refinery: no harvester", site.Ask(&site.Unit, CanLoad) == Invalid);
		site.UnitType.Harvester = true;
		Check("refinery: a harvester", site.Ask(&site.Unit, CanLoad) == Positive);
		UnitVisitor inside;
		site.Building.Passengers.FirstPassenger = &inside;
		Check("refinery: busy", site.Ask(&site.Unit, CanLoad) == Invalid);
		++Unsorted::ScenarioInit;
		Check("refinery: busy during setup", site.Ask(&site.Unit, CanLoad) == Positive);
		--Unsorted::ScenarioInit;
		site.Building.Passengers.FirstPassenger = nullptr;
		site.Type.DockUnload = false;
		site.Type.Weeder = true;
		Check("weeder: a harvester", site.Ask(&site.Unit, CanLoad) == Invalid);
		site.UnitType.Weeder = true;
		Check("weeder: a weeder", site.Ask(&site.Unit, CanLoad) == Positive);
	}
}

void Test_IsRefinery(World &)
{
	RadioCommand const IsRefinery = Command(16);
	Site site;
	site.Type.Refinery = true;
	Check("refinery?: an own empty refinery", site.Ask(&site.Unit, IsRefinery) == Positive && site.BaseCalls == 0);
	UnitVisitor inside;
	site.Building.Passengers.FirstPassenger = &inside;
	Check("refinery?: busy", site.Ask(&site.Unit, IsRefinery) == Negative);
	site.Building.Passengers.FirstPassenger = nullptr;
	site.Building.InLimbo = true;
	Check("refinery?: off the map", site.Ask(&site.Unit, IsRefinery) == Negative);
	site.Building.InLimbo = false;
	site.Unit.Owner = &site.Theirs;
	Check("refinery?: another house's unit", site.Ask(&site.Unit, IsRefinery) == Negative);
	site.Unit.Owner = &site.Ours;
	UnitVisitor a;
	UnitVisitor b;
	site.Building.RadioLinks.Items[0] = &a;
	site.Building.RadioLinks.Items[1] = &b;
	Check("refinery?: no free link", site.Ask(&site.Unit, IsRefinery) == Negative);
	site.Building.RadioLinks.Items[1] = &site.Unit;
	Check("refinery?: linked already", site.Ask(&site.Unit, IsRefinery) == Positive);
	site.Building.RadioLinks.Items[0] = nullptr;
	site.Building.RadioLinks.Items[1] = nullptr;
	site.Type.Refinery = false;
	Check("refinery?: no refinery", site.Ask(&site.Unit, IsRefinery) == Negative);
	site.Type.UnitRepair = true;
	Check("refinery?: a repair bay", site.Ask(&site.Unit, IsRefinery) == Positive);
	site.Type.UnitRepair = false;
	site.Type.Weeder = true;
	Check("refinery?: a weeder", site.Ask(&site.Unit, IsRefinery) == Positive);
}

void Test_Passenger(World &)
{
	RadioCommand const InNow = Command(21);
	Site site;
	site.Type.UnitAbsorb = true;
	Check("in: an absorber, positive", site.Ask(&site.Unit, InNow) == Positive && site.BaseCalls == 0);
	site.Type.UnitAbsorb = false;
	site.Type.UnitReload = true;
	Check("in: a reloader, positive", site.Ask(&site.Unit, InNow) == Positive);
	Check("in: a reloader starts Repair, the visitor sleeps", site.Building.IsReadyToCommence
		&& site.Building.QueuedMission == Mission::Repair && site.Unit.QueuedMission == Mission::Sleep);
	site.Type.UnitReload = false;
	site.Type.Bunker = true;
	site.Building.IsReadyToCommence = false;
	site.Building.QueuedMission = Mission::None;
	site.Unit.QueuedMission = Mission::None;
	Check("in: a bunker, positive", site.Ask(&site.Unit, InNow) == Positive);
	Check("in: a bunker starts Repair, the visitor left alone", site.Building.IsReadyToCommence
		&& site.Building.QueuedMission == Mission::Repair && site.Unit.QueuedMission == Mission::None);
	site.Type.Bunker = false;
	site.Type.DockUnload = true;
	site.Building.IsReadyToCommence = false;
	site.Building.QueuedMission = Mission::None;
	Check("in: a refinery, positive", site.Ask(&site.Unit, InNow) == Positive);
	Check("in: a refinery unloads the visitor", site.Unit.QueuedMission == Mission::Unload
		&& site.Building.QueuedMission == Mission::None && !site.Building.IsReadyToCommence);
	site.Type.DockUnload = false;
	Check("in: other, TechnoClass's answer", site.Ask(&site.Unit, InNow) == Invalid && site.BaseCalls == 1);
	site.Type.UnitAbsorb = true;
	site.Building.CurrentMission = Mission::Selling;
	Check("in: being sold, negative", site.Ask(&site.Unit, InNow) == Negative);
}

void Test_Docking(World & world)
{
	RadioCommand const Docking = Command(14);
	int const NeedRepair = 34;
	int const NeedToMove = 19;
	int const MoveTo = 18;
	int const RunAway = 23;
	int const Tether = 24;
	int const DockRefinery = 22;
	{
		Site site;
		site.Building.HasPower = false;
		Check("dock: no power, negative after TechnoClass", site.Ask(&site.Unit, Docking) == Negative && site.BaseCalls == 1
			&& site.BaseCommand == Docking);
	}
	{
		// A repair bay: a linked visitor that needs no repair is refused.
		Site site;
		site.Type.UnitRepair = true;
		site.Building.RadioLinks.Items[0] = &site.Unit;
		site.Unit.Answers[NeedRepair] = Negative;
		Check("dock, repair bay: no repair needed, negative", site.Ask(&site.Unit, Docking) == Negative);
		// One that needs it and does not need to move: positive, nothing
		// sent.
		site.Unit.Answers[NeedRepair] = Positive;
		site.Unit.Answers[NeedToMove] = Negative;
		site.Unit.Heard.clear();
		Check("dock, repair bay: on the spot, positive", site.Ask(&site.Unit, Docking) == Positive
			&& site.Unit.Got(NeedToMove) && !site.Unit.Got(MoveTo) && site.Data == nullptr);
		// The first link more than 128 away: the data names the building
		// (no helipad: nothing more sent).
		site.Unit.Location = CoordStruct{Here.X + 140, Here.Y, 0};
		Check("dock, repair bay: the link far off, positive", site.Ask(&site.Unit, Docking) == Positive
			&& site.Data == &site.Building && !site.Unit.Got(MoveTo));
		site.Unit.Location = CoordStruct{Here.X + 128, Here.Y, 0};
		Check("dock, repair bay: 128 is not far", site.Ask(&site.Unit, Docking) == Positive && site.Data == nullptr);
	}
	{
		// A bunker refuses a linked visitor that cannot enter one.
		Site site;
		site.Type.Bunker = true;
		site.Building.RadioLinks.Items[0] = &site.Unit;
		Check("dock, bunker: cannot enter, negative", site.Ask(&site.Unit, Docking) == Negative);
		site.Building.RadioLinks.Items[0] = nullptr;
		site.Unit.Answers[NeedToMove] = Negative;
		Check("dock, bunker: unlinked, positive", site.Ask(&site.Unit, Docking) == Positive);
		Check("dock, bunker: linked on the way", site.Building.RadioLinks.Items[0] == &site.Unit
			&& site.Unit.Got(static_cast<int>(RadioCommand::RequestLink)));
	}
	{
		// A hospital with a free link sends the visitor onto its cell.
		Site site;
		site.Type.Hospital = true;
		Check("dock, hospital: positive", site.Ask(&site.Unit, Docking) == Positive);
		Check("dock, hospital: sent onto the building's cell", site.Unit.Got(MoveTo) && site.Unit.DataOf(MoveTo) == &world.At(6, 6)
			&& site.Data == &world.At(6, 6));
		// Full: links that need no healing are sent off; still full, so
		// negative.
		UnitVisitor a;
		UnitVisitor b;
		a.Answers[NeedRepair] = Negative;
		b.Answers[NeedRepair] = Positive;
		site.Building.RadioLinks.Items[0] = &a;
		site.Building.RadioLinks.Items[1] = &b;
		site.Unit.Heard.clear();
		Check("dock, hospital full: negative", site.Ask(&site.Unit, Docking) == Negative && !site.Unit.Got(MoveTo));
		Check("dock, hospital full: the healthy link runs away", a.Got(NeedRepair) && a.Got(RunAway) && b.Got(NeedRepair)
			&& !b.Got(RunAway));
		site.Building.RadioLinks.Items[0] = nullptr;
		site.Building.RadioLinks.Items[1] = nullptr;
	}
	{
		// A helipad links the visitor, puts it on the pad and tethers the
		// first link.
		Site site;
		site.Type.Helipad = true;
		Check("dock, helipad: positive", site.Ask(&site.Unit, Docking) == Positive);
		Check("dock, helipad: linked, moved onto the pad", site.Building.RadioLinks.Items[0] == &site.Unit
			&& site.Unit.DataOf(MoveTo) == &site.Building && site.Data == &site.Building);
		Check("dock, helipad: tether only after a 'now what'", !site.Unit.Got(Tether));
		site.Unit.Answers[MoveTo] = Command(20);
		site.Ask(&site.Unit, Docking);
		Check("dock, helipad: tethered", site.Unit.Got(Tether));
		// No need to move: positive, nothing sent.
		site.Unit.Heard.clear();
		site.Unit.Answers[NeedToMove] = Negative;
		Check("dock, helipad: no move needed", site.Ask(&site.Unit, Docking) == Positive && !site.Unit.Got(MoveTo)
			&& site.Data == nullptr);
	}
	{
		// A refinery: the dock cell is 3 east and 1 south of the
		// building's cell.
		Site site;
		site.Type.DockUnload = true;
		site.Unit.Answers[MoveTo] = Command(20);
		site.Unit.Answers[DockRefinery] = Negative;
		Check("dock, refinery: positive", site.Ask(&site.Unit, Docking) == Positive);
		Check("dock, refinery: moved to the dock cell", site.Unit.DataOf(MoveTo) == &world.At(9, 7)
			&& site.Data == &world.At(9, 7));
		Check("dock, refinery: tethered, asked to back in", site.Unit.Got(Tether) && site.Unit.Got(DockRefinery));
		Check("dock, refinery: refused, scattered", site.Unit.Scatters == 1 && site.Unit.ScatterBoth
			&& site.Unit.ScatterAt.X == 0 && site.Unit.ScatterAt.Y == 0 && site.Unit.ScatterAt.Z == 0);
		site.Unit.Answers[DockRefinery] = Positive;
		site.Ask(&site.Unit, Docking);
		Check("dock, refinery: backed in, no scatter", site.Unit.Scatters == 1);
		site.Unit.Answers[MoveTo] = Positive;
		site.Unit.Heard.clear();
		site.Ask(&site.Unit, Docking);
		Check("dock, refinery: no 'now what', nothing more", site.Unit.Got(MoveTo) && !site.Unit.Got(Tether));
		// LIBRARY Delta4 (Phobos 0.4): both links taken by others, a
		// jumpjet harvester calling. gamemd sends it onto the dock cell all
		// the same; from Delta 4 it is refused, nothing sent, and goes back
		// to harvesting. A ground harvester: as gamemd.
		{
			FakeUnit first;
			FakeUnit second;
			site.Building.RadioLinks.Items[0] = &first;
			site.Building.RadioLinks.Items[1] = &second;
			site.UnitType.Harvester = true;
			site.UnitType.Locomotor = ClassIds::JumpjetLocomotion;
			site.Unit.Answers[NeedToMove] = Positive;
			site.Unit.Answers[MoveTo] = Command(20);
			site.Unit.Destination = &site.Building;
			Library::Clear();
			site.Unit.Heard.clear();
			site.Unit.HeardData.clear();
			Check("dock, refinery full, jumpjet harvester: gamemd, sent to the dock cell",
				site.Ask(&site.Unit, Docking) == Positive && site.Unit.DataOf(MoveTo) == &world.At(9, 7)
					&& site.Unit.Got(Tether));
			Library::Select(Library::Id::Delta4);
			site.Unit.Heard.clear();
			site.Unit.HeardData.clear();
			site.Unit.QueuedMission = Mission::None;
			int const destinations = site.Unit.DestinationsSet;
			Check("dock, refinery full, jumpjet harvester: Delta4, refused",
				site.Ask(&site.Unit, Docking) == Negative && !site.Unit.Got(MoveTo) && !site.Unit.Got(Tether)
					&& !site.Unit.Got(DockRefinery));
			Check("dock, refinery full, jumpjet harvester: Delta4, back to harvesting",
				site.Unit.DestinationsSet == destinations + 1 && site.Unit.LastDestinationSet == nullptr
					&& site.Unit.QueuedMission == Mission::Harvest);
			site.UnitType.Locomotor = ClassID{};
			site.Unit.Heard.clear();
			site.Unit.HeardData.clear();
			Check("dock, refinery full, ground harvester: Delta4, as gamemd",
				site.Ask(&site.Unit, Docking) == Positive && site.Unit.DataOf(MoveTo) == &world.At(9, 7));
			// Linked: as gamemd too.
			site.UnitType.Locomotor = ClassIds::JumpjetLocomotion;
			site.Building.RadioLinks.Items[1] = &site.Unit;
			site.Unit.Heard.clear();
			site.Unit.HeardData.clear();
			Check("dock, linked jumpjet harvester: Delta4, sent to the dock cell",
				site.Ask(&site.Unit, Docking) == Positive && site.Unit.DataOf(MoveTo) == &world.At(9, 7));
			Library::Clear();
			site.UnitType.Locomotor = ClassID{};
			site.UnitType.Harvester = false;
			site.Unit.Destination = nullptr;
			site.Unit.QueuedMission = Mission::None;
			site.Building.RadioLinks.Items[0] = nullptr;
			site.Building.RadioLinks.Items[1] = nullptr;
			site.Unit.Answers[MoveTo] = Positive;
		}
		// A docker heading elsewhere than the building's cell is sent even
		// when it says it need not move; one heading there is not.
		site.Unit.Answers[NeedToMove] = Negative;
		site.Unit.Destination = &world.At(3, 3);
		site.Unit.Heard.clear();
		site.Ask(&site.Unit, Docking);
		Check("dock, refinery: heading elsewhere, redirected", site.Unit.Got(MoveTo));
		site.Unit.Destination = &world.At(6, 6);
		site.Unit.Heard.clear();
		Check("dock, refinery: heading to its cell, left alone", site.Ask(&site.Unit, Docking) == Positive
			&& !site.Unit.Got(MoveTo));
		site.Unit.Destination = nullptr;
	}
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	static World world;
	world.Rules.ConditionYellow = 0.5;
	Test_BeginMode(world);
	Test_Unlink(world);
	Test_Unloaded(world);
	Test_Construction(world);
	Test_CanLoad(world);
	Test_IsRefinery(world);
	Test_Passenger(world);
	Test_Docking(world);
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
