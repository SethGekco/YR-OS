// VERIFIES 0x4509D0
// Expected values by hand from the disassembly: BuildingClass::UpdateAnimations
// on the wave 10a world with real animations (PlayAnim, DestroyNthAnim).
// The building's own answers that are not the subject (its palette, its
// flashing light, its mission, its turret, the iron curtain, Mark) are the
// test's, so each part can be set apart.
#include "w11y_common.h"
#include "w12a_typerules.h"

#include "anim/animclass.h"
#include "animtype/animtypeclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "game/gameoptionsclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "object/pointerexpirednotification.h"
#include "runtime/fixes.h"
#include "super/superclass.h"
#include "super/superweapontypeclass.h"
#include "trigger/destroyedobjects.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <cstring>
#include <vector>

using namespace W11y;

namespace {

// The member array hides the struct's name inside BuildingTypeClass.
using BuildingFrames = struct BuildingTypeClass::BuildingAnimFrame;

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
	type.MiddleFrameIndex = 5;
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

void Name(BuildingTypeClass & type, BuildingAnimSlot slot, char const * anim, char const * damaged, char const * garrisoned = "")
{
	BuildingTypeClass::BuildingAnimData & data = type.BuildingAnim[static_cast<int>(slot)];
	std::strcpy(data.Anim, anim);
	std::strcpy(data.Damaged, damaged);
	std::strcpy(data.Garrisoned, garrisoned);
}

// The building's answers the function asks for and the test sets.
class Animated : public FakeBuilding
{
public:
	LightConvertClass * GetRemapColour() const override { return Palette; }
	int GetFlashingIntensity(int intensity) const override
	{
		LightAsked = intensity;
		return Light;
	}
	Mission GetCurrentMission() const override
	{
		++MissionsAsked;
		return Now;
	}
	bool HasTurret() const override
	{
		++TurretsAsked;
		return Turreted;
	}
	bool IsIronCurtained() const override { return Curtained; }
	bool Mark(MarkType mark) override
	{
		Marks.push_back(mark);
		return false;
	}
	LightConvertClass * Palette = nullptr;
	int Light = 0;
	mutable int LightAsked = 0;
	Mission Now = Mission::Guard;
	mutable int MissionsAsked = 0;
	bool Turreted = false;
	mutable int TurretsAsked = 0;
	bool Curtained = false;
	std::vector<MarkType> Marks;
};

AnimClass * Slot(BuildingClass & building, BuildingAnimSlot slot)
{
	return building.Anims[static_cast<int>(slot)];
}

void Stand(Animated & building, BuildingTypeClass & type, HouseClass & house)
{
	building.Type = &type;
	building.Owner = &house;
	building.Location = CoordStruct{5 * 256 + 128, 5 * 256 + 128, 0};
	building.Health = 100;
	building.HasPower = true;
	building.StuffEnabled = true;
	building.BState = 2;
	building.Animation.Rate = 0;
	building.Animation.Timer.StartTime = -1;
	building.Animation.Timer.TimeLeft = 0;
}

void Clear(BuildingClass & building)
{
	building.DestroyNthAnim(BuildingAnimSlot::All);
}

void Test_Stage(World & world)
{
	Types types;
	Cleanup cleanup;
	HouseClass house;
	static BuildingTypeClass type;
	type.Strength = 100;
	Animated building;
	Stand(building, type, house);
	world.Rules.ConditionYellow = 0.5;
	GameOptionsClass::Instance.GameSpeed = 0;
	type.BuildingAnimFrame[1] = BuildingFrames{10, 4, 3};
	type.BuildingAnimFrame[2] = BuildingFrames{20, 4, 3};

	// Not due: nothing steps, HasChanged clears; state 2 with Rate 0 is
	// ready to commence.
	building.Animation.Rate = 0;
	building.Animation.HasChanged = true;
	building.Animation.Value = 21;
	building.UpdateAnimations();
	Check("stage: no rate: no step", building.Animation.Value == 21 && !building.Animation.HasChanged);
	Check("stage: no rate: ready", building.IsReadyToCommence);
	Check("stage: no rate: not redrawn", !building.NeedsRedraw && building.Marks.empty());

	// Due: steps by Step, the timer starts again at the rate.
	building.IsReadyToCommence = false;
	building.Animation.Rate = 4;
	building.Animation.Step = 1;
	building.Animation.Timer.StartTime = Unsorted::CurrentFrame - 10;
	building.Animation.Timer.TimeLeft = 6;
	building.Animation.Value = 21;
	building.UpdateAnimations();
	Check("stage: due: stepped", building.Animation.Value == 22 && building.Animation.HasChanged);
	Check("stage: due: timer restarted at the rate", building.Animation.Timer.StartTime == Unsorted::CurrentFrame
		&& building.Animation.Timer.TimeLeft == 4);
	Check("stage: due: redrawn, not ready", building.NeedsRedraw && !building.IsReadyToCommence);

	// Not yet due: no step; a running state is not ready.
	building.NeedsRedraw = false;
	building.UpdateAnimations();
	Check("stage: running: no step", building.Animation.Value == 22 && !building.Animation.HasChanged
		&& !building.IsReadyToCommence && !building.NeedsRedraw);

	// The last frame (20 + 4 - 1): ready.
	building.Animation.Timer.TimeLeft = 0;
	building.UpdateAnimations();
	Check("stage: last frame: ready", building.Animation.Value == 23 && building.IsReadyToCommence && building.Marks.empty());

	// One past: back to the first frame at the state's own delay (state 2:
	// not scaled), Mark(Change).
	building.IsReadyToCommence = false;
	building.Animation.Timer.TimeLeft = 0;
	building.UpdateAnimations();
	Check("stage: past the end: restarted", building.Animation.Value == 20 && building.Animation.Rate == 3
		&& building.Animation.Timer.TimeLeft == 3 && building.Animation.Timer.StartTime == Unsorted::CurrentFrame);
	Check("stage: past the end: Mark(Change) once", building.Marks.size() == 1 && building.Marks[0] == MarkType::Change);
	Check("stage: past the end: not ready", !building.IsReadyToCommence);

	// State 1: the delay goes through the game speed's animation setting
	// (rate 3 at speed 0: 5).
	building.Marks.clear();
	building.BState = 1;
	building.Animation.Value = 13;
	building.Animation.Timer.TimeLeft = 0;
	building.UpdateAnimations();
	Check("stage: state 1: restarted at the scaled rate", building.Animation.Value == 10 && building.Animation.Rate == 5
		&& building.Animation.Timer.TimeLeft == 5 && building.Marks.size() == 1);

	// A turret building in a normal mission: the state is not looked at.
	building.Marks.clear();
	building.Turreted = true;
	building.Animation.Value = 13;
	building.Animation.Timer.TimeLeft = 0;
	building.Animation.Timer.StartTime = Unsorted::CurrentFrame - 10;
	building.NeedsRedraw = false;
	building.UpdateAnimations();
	Check("stage: turret: steps, never restarts", building.Animation.Value == 14 && building.Marks.empty()
		&& !building.NeedsRedraw && !building.IsReadyToCommence);
	// While being built up it is.
	building.Now = Mission::Construction;
	building.Animation.Value = 12;
	building.Animation.Timer.StartTime = Unsorted::CurrentFrame - 10;
	building.Animation.Timer.TimeLeft = 0;
	building.UpdateAnimations();
	Check("stage: turret, built up: ready at the last frame", building.Animation.Value == 13 && building.IsReadyToCommence
		&& building.NeedsRedraw);
	building.Turreted = false;

	// An undeploying building (UndeploysInto, no ArchiveTarget) selling is
	// ready at frame 23 too (state 3: frames 0 to 29).
	static UnitTypeClass vehicle;
	type.UndeploysInto = &vehicle;
	type.BuildingAnimFrame[3] = BuildingFrames{0, 30, 3};
	building.BState = 3;
	building.Now = Mission::Selling;
	building.IsReadyToCommence = false;
	building.Animation.Value = 22;
	building.Animation.Timer.StartTime = Unsorted::CurrentFrame - 10;
	building.Animation.Timer.TimeLeft = 0;
	building.UpdateAnimations();
	Check("stage: undeploy: ready at frame 23", building.Animation.Value == 23 && building.IsReadyToCommence);
	building.IsReadyToCommence = false;
	building.ArchiveTarget = &house;
	building.Animation.Value = 22;
	building.Animation.Timer.TimeLeft = 0;
	building.Animation.Timer.StartTime = Unsorted::CurrentFrame - 10;
	building.UpdateAnimations();
	Check("stage: undeploy with an ArchiveTarget: not ready", !building.IsReadyToCommence);
	building.ArchiveTarget = nullptr;
	building.Now = Mission::Guard;
	building.Animation.Value = 22;
	building.Animation.Timer.TimeLeft = 0;
	building.Animation.Timer.StartTime = Unsorted::CurrentFrame - 10;
	building.UpdateAnimations();
	Check("stage: undeploy not selling: not ready", !building.IsReadyToCommence);
	building.Now = Mission::Selling;
	type.UndeploysInto = nullptr;
	building.Animation.Value = 22;
	building.Animation.Timer.TimeLeft = 0;
	building.Animation.Timer.StartTime = Unsorted::CurrentFrame - 10;
	building.UpdateAnimations();
	Check("stage: selling without UndeploysInto: not ready", !building.IsReadyToCommence && building.Marks.size() == 0);
	type.UndeploysInto = nullptr;
	building.Now = Mission::Guard;

	// State -1, not stepping: ready.
	building.BState = -1;
	building.Animation.Rate = 4;
	building.Animation.Timer.StartTime = Unsorted::CurrentFrame;
	building.Animation.Timer.TimeLeft = 10;
	building.UpdateAnimations();
	Check("stage: state -1: ready", building.IsReadyToCommence);

	// State -1 stepping reads the entry before the table: OccupyHeight,
	// MidPoint, DoorStages (start 5, 2 frames, delay 4).
	type.OccupyHeight = 5;
	type.MidPoint = 2;
	type.DoorStages = 4;
	building.IsReadyToCommence = false;
	building.Animation.Value = 5;
	building.Animation.Timer.TimeLeft = 0;
	building.UpdateAnimations();
	Check("stage: state -1 stepping: ready at 5 + 2 - 1", building.Animation.Value == 6 && building.IsReadyToCommence);
	building.Animation.Timer.TimeLeft = 0;
	building.UpdateAnimations();
	Check("stage: state -1 stepping: restarts at 5, delay 4 unscaled", building.Animation.Value == 5
		&& building.Animation.Rate == 4 && building.Marks.size() == 1);
	building.Marks.clear();
	type.OccupyHeight = 0;
	type.MidPoint = 0;
	type.DoorStages = 0;
	building.Animation.Rate = 4;
	building.Animation.Timer.StartTime = Unsorted::CurrentFrame;
	building.Animation.Timer.TimeLeft = 10;

	// The iron curtain asks for a redraw.
	building.NeedsRedraw = false;
	building.Curtained = true;
	building.UpdateAnimations();
	Check("curtain: redrawn", building.NeedsRedraw);
	building.Curtained = false;

	Clear(building);
	Retire(building);
}

void Test_Light(World & world)
{
	Types types;
	Cleanup cleanup;
	HouseClass house;
	static BuildingTypeClass type;
	type.Strength = 100;
	Animated building;
	Stand(building, type, house);
	world.Rules.ConditionYellow = 0.5;
	types.Alpha.ShouldUseCellDrawer = true;
	building.BuildingClass::PlayAnim("ALPHA", BuildingAnimSlot::Idle, false, false, 0);
	building.BuildingClass::PlayAnim("BETA", BuildingAnimSlot::Active, false, false, 0);
	AnimClass * const lit = Slot(building, BuildingAnimSlot::Idle);
	AnimClass * const plain = Slot(building, BuildingAnimSlot::Active);
	Check("light: the animations exist", lit != nullptr && plain != nullptr);

	// The cell's light is read sign-extended; the answer goes to
	// LightDrawn as a short and to the animations as its low word.
	world.At(5, 5).Intensity_Normal = 0xFFF0;
	building.Light = 0x12345;
	building.Palette = reinterpret_cast<LightConvertClass *>(0x1000);
	building.Translucency = 3;
	plain->TintColor = 77;
	building.UpdateAnimations();
	Check("light: the cell's light sign-extended", building.LightAsked == -16);
	Check("light: LightDrawn", building.LightDrawn == 0x2345);
	Check("light: the cell drawer's animation", lit->LightConvert == building.Palette && lit->TintColor == 0x2345);
	Check("light: the other keeps its own", plain->TintColor == 77 && plain->LightConvert != building.Palette);
	Check("light: translucency", lit->TranslucencyLevel == 3 && plain->TranslucencyLevel == 3);
	types.Alpha.ShouldUseCellDrawer = false;
	lit->LightConvert = nullptr;
	world.At(5, 5).Intensity_Normal = 0;
	building.Palette = nullptr;
	Clear(building);
	Retire(building);
}

void Test_Repair(World & world)
{
	Types types;
	Cleanup cleanup;
	HouseClass house;
	static BuildingTypeClass type;
	type.Strength = 100;
	Animated building;
	Stand(building, type, house);
	world.Rules.ConditionYellow = 0.5;
	type.UnitRepair = true;
	Name(type, BuildingAnimSlot::SpecialThree, "GAMMA", "BETA");

	// Repairing: the repair animation stays.
	building.BuildingClass::PlayAnim("ALPHA", BuildingAnimSlot::Production, false, false, 0);
	building.Now = Mission::Repair;
	building.UpdateAnimations();
	Check("repair: repairing: nothing changes", Slot(building, BuildingAnimSlot::Production) != nullptr
		&& Slot(building, BuildingAnimSlot::SpecialThree) == nullptr);

	// A naval yard: nothing either.
	building.Now = Mission::Guard;
	type.Naval = true;
	building.UpdateAnimations();
	Check("repair: naval: nothing changes", Slot(building, BuildingAnimSlot::Production) != nullptr
		&& Slot(building, BuildingAnimSlot::SpecialThree) == nullptr);
	type.Naval = false;

	// Otherwise back to the idle animation; both repair slots go.
	building.BuildingClass::PlayAnim("ALPHA", BuildingAnimSlot::SpecialTwo, false, false, 0);
	building.UpdateAnimations();
	Check("repair: done: the idle one plays", Slot(building, BuildingAnimSlot::SpecialThree) != nullptr
		&& Slot(building, BuildingAnimSlot::SpecialThree)->Type == &types.Gamma);
	Check("repair: done: the repair ones went", Slot(building, BuildingAnimSlot::Production) == nullptr
		&& Slot(building, BuildingAnimSlot::SpecialTwo) == nullptr);

	// With neither repair animation nothing is played; damaged, the
	// Damaged name.
	building.DestroyNthAnim(BuildingAnimSlot::SpecialThree);
	building.UpdateAnimations();
	Check("repair: idle: nothing played", Slot(building, BuildingAnimSlot::SpecialThree) == nullptr);
	building.BuildingClass::PlayAnim("ALPHA", BuildingAnimSlot::SpecialTwo, false, false, 0);
	building.Health = 50;
	building.UpdateAnimations();
	Check("repair: damaged: the Damaged name", Slot(building, BuildingAnimSlot::SpecialThree) != nullptr
		&& Slot(building, BuildingAnimSlot::SpecialThree)->Type == &types.Beta);
	type.UnitRepair = false;
	Clear(building);
	Retire(building);
}

void Test_Reactor(World & world)
{
	Types types;
	Cleanup cleanup;
	HouseClass house;
	static BuildingTypeClass type;
	type.Strength = 100;
	Animated building;
	Stand(building, type, house);
	world.Rules.ConditionYellow = 0.5;
	type.ExtraPowerBonus = 100;
	type.InfantryAbsorb = true;
	building.ActuallyPlacedOnMap = true;
	Name(type, BuildingAnimSlot::Active, "ALPHA", "BETA");
	Name(type, BuildingAnimSlot::ActiveTwo, "GAMMA", "BETA", "ALPHA");

	// Empty: Active.
	building.UpdateAnimations();
	Check("reactor: empty: Active", Slot(building, BuildingAnimSlot::Active) != nullptr
		&& Slot(building, BuildingAnimSlot::Active)->Type == &types.Alpha
		&& Slot(building, BuildingAnimSlot::ActiveTwo) == nullptr);

	// Someone inside: Active goes, ActiveTwo plays (the garrisoned name
	// while the building is garrisoned).
	static InfantryTypeClass soldierType;
	soldierType.TechnoTypeClass::Size = 1.0;
	FakeInfantry soldier;
	soldier.Type = &soldierType;
	building.Passengers.FirstPassenger = &soldier;
	building.Passengers.NumPassengers = 1;
	FakeInfantry tenant;
	building.Occupants.AddItem(&tenant);
	building.UpdateAnimations();
	Check("reactor: full: ActiveTwo, garrisoned", Slot(building, BuildingAnimSlot::ActiveTwo) != nullptr
		&& Slot(building, BuildingAnimSlot::ActiveTwo)->Type == &types.Alpha
		&& Slot(building, BuildingAnimSlot::Active) == nullptr);
	building.Occupants.Clear();

	// An ActiveTwo there is not replayed.
	AnimClass * const two = Slot(building, BuildingAnimSlot::ActiveTwo);
	building.UpdateAnimations();
	Check("reactor: full again: the same animation", Slot(building, BuildingAnimSlot::ActiveTwo) == two);

	// State 0 (built up): nothing.
	building.Passengers.FirstPassenger = nullptr;
	building.Passengers.NumPassengers = 0;
	building.BState = 0;
	building.UpdateAnimations();
	Check("reactor: state 0: nothing changes", Slot(building, BuildingAnimSlot::ActiveTwo) == two
		&& Slot(building, BuildingAnimSlot::Active) == nullptr);
	building.BState = 2;
	building.UpdateAnimations();
	Check("reactor: empty again: back to Active", Slot(building, BuildingAnimSlot::ActiveTwo) == nullptr
		&& Slot(building, BuildingAnimSlot::Active) != nullptr);

	type.ExtraPowerBonus = 0;
	type.InfantryAbsorb = false;
	Clear(building);
	Retire(building);
}

void Test_Silo(World & world)
{
	Types types;
	Cleanup cleanup;
	HouseClass house;
	static BuildingTypeClass type;
	type.Strength = 100;
	Animated building;
	Stand(building, type, house);
	world.Rules.ConditionYellow = 0.5;
	type.SiloDamage = true;
	type.Storage = 100;
	Name(type, BuildingAnimSlot::Special, "ALPHA", "BETA");

	// 50 of 100: 200 / 100 + 0.5 = 2.5 -> 2.
	building.Tiberium.AddAmount(50.0f, 0);
	building.UpdateAnimations();
	AnimClass * const special = Slot(building, BuildingAnimSlot::Special);
	Check("silo: half: the Special animation at frame 2", special != nullptr && special->Animation.Value == 2);

	// 12 of 100: 48 / 100 + 0.5 = 0.98 -> 0: the animation goes.
	building.Tiberium.RemoveAmount(38.0f, 0);
	building.UpdateAnimations();
	Check("silo: 12: rounds to 0, the animation goes", Slot(building, BuildingAnimSlot::Special) == nullptr);

	// 13 of 100: 52 / 100 + 0.5 = 1.02 -> 1.
	building.Tiberium.AddAmount(1.0f, 0);
	building.UpdateAnimations();
	Check("silo: 13: frame 1", Slot(building, BuildingAnimSlot::Special) != nullptr
		&& Slot(building, BuildingAnimSlot::Special)->Animation.Value == 1);

	// 100 of 100: 4.5 -> 3 at most; the animation is kept.
	AnimClass * const kept = Slot(building, BuildingAnimSlot::Special);
	building.Tiberium.AddAmount(87.0f, 0);
	building.UpdateAnimations();
	Check("silo: full: frame 3, same animation", Slot(building, BuildingAnimSlot::Special) == kept && kept->Animation.Value == 3);

	// No storage: stage 0.
	type.Storage = 0;
	building.UpdateAnimations();
	Check("silo: no storage: the animation goes", Slot(building, BuildingAnimSlot::Special) == nullptr);

	// An empty name: nothing plays, and the executable writes the stage
	// through the null slot (a fault); nothing is written only under FIX
	// BuildingSpecialAnimNull.
	if constexpr (Fixes::Enabled) {
		type.Storage = 100;
		Name(type, BuildingAnimSlot::Special, "", "");
		building.UpdateAnimations();
		Check("silo: no name: nothing", Slot(building, BuildingAnimSlot::Special) == nullptr);
	}

	type.SiloDamage = false;
	type.Storage = 0;
	Clear(building);
	Retire(building);
}

void Test_Refinery(World & world)
{
	Types types;
	Cleanup cleanup;
	HouseClass house;
	static BuildingTypeClass type;
	type.Strength = 100;
	Animated building;
	Stand(building, type, house);
	world.Rules.ConditionYellow = 0.5;
	type.Refinery = true;
	type.Storage = 100;
	Name(type, BuildingAnimSlot::Active, "ALPHA", "BETA");
	Name(type, BuildingAnimSlot::ActiveTwo, "ALPHA", "BETA");
	Name(type, BuildingAnimSlot::ActiveThree, "GAMMA", "BETA");
	Name(type, BuildingAnimSlot::ActiveFour, "ALPHA", "BETA");

	// Same stage: nothing happens.
	building.StorageFilledSlots = 0;
	building.UpdateAnimations();
	Check("refinery: unchanged: nothing played", Slot(building, BuildingAnimSlot::Active) == nullptr);

	// From 0 to 2 (60 of 100: 240 / 100 -> 2): Active goes, ActiveThree.
	building.BuildingClass::PlayAnim("ALPHA", BuildingAnimSlot::Active, false, false, 0);
	building.Tiberium.AddAmount(60.0f, 0);
	building.UpdateAnimations();
	Check("refinery: 0 -> 2: stored", building.StorageFilledSlots == 2);
	Check("refinery: 0 -> 2: Active went, ActiveThree plays", Slot(building, BuildingAnimSlot::Active) == nullptr
		&& Slot(building, BuildingAnimSlot::ActiveThree) != nullptr
		&& Slot(building, BuildingAnimSlot::ActiveThree)->Type == &types.Gamma);

	// From 2 to 4 (100 of 100): ActiveThree goes, ActiveFour (3 and above).
	building.Tiberium.AddAmount(40.0f, 0);
	building.Health = 50;
	building.UpdateAnimations();
	Check("refinery: 2 -> 4: stored", building.StorageFilledSlots == 4);
	Check("refinery: 2 -> 4: ActiveFour, damaged", Slot(building, BuildingAnimSlot::ActiveThree) == nullptr
		&& Slot(building, BuildingAnimSlot::ActiveFour) != nullptr
		&& Slot(building, BuildingAnimSlot::ActiveFour)->Type == &types.Beta);

	// A stage below 0 on record: nothing to take away.
	building.Health = 100;
	building.DestroyNthAnim(BuildingAnimSlot::ActiveFour);
	building.StorageFilledSlots = -1;
	building.Tiberium.RemoveAmount(100.0f, 0);
	building.UpdateAnimations();
	Check("refinery: -1 -> 0: Active plays", building.StorageFilledSlots == 0 && Slot(building, BuildingAnimSlot::Active) != nullptr);

	type.Refinery = false;
	type.Storage = 0;
	Clear(building);
	Retire(building);
}

void Test_Super(World & world)
{
	Types types;
	Cleanup cleanup;
	HouseClass house;
	static BuildingTypeClass type;
	type.Strength = 100;
	Animated building;
	Stand(building, type, house);
	world.Rules.ConditionYellow = 0.5;
	Name(type, BuildingAnimSlot::SuperTwo, "GAMMA", "BETA");
	Name(type, BuildingAnimSlot::SuperFour, "ALPHA", "BETA");
	type.SuperWeapon = 3;
	type.ChargedAnimTime = 1.0f;

	static SuperWeaponTypeClass wrongKind;
	static SuperWeaponTypeClass rightKind;
	wrongKind.Type = 2;
	rightKind.Type = 3;
	static SuperClass other;
	static SuperClass mine;
	other.Type = &wrongKind;
	mine.Type = &rightKind;
	other.RechargeTimer.StartTime = -1;
	other.RechargeTimer.TimeLeft = 0;
	mine.RechargeTimer.StartTime = Unsorted::CurrentFrame - 100;
	mine.RechargeTimer.TimeLeft = 1000;
	SuperClass * items[2] = {&other, &mine};
	SuperClass ** const oldItems = house.Supers.Items;
	int const oldCount = house.Supers.Count;
	house.Supers.Items = items;
	house.Supers.Count = 2;

	// 900 frames left are a hair above one minute (the float 1/900 is not
	// exact): SuperThree goes, SuperFour plays.
	building.BuildingClass::PlayAnim("ALPHA", BuildingAnimSlot::Super, false, false, 0);
	building.BuildingClass::PlayAnim("ALPHA", BuildingAnimSlot::SuperThree, false, false, 0);
	building.UpdateAnimations();
	Check("super: 900 frames vs 1 minute: SuperFour", Slot(building, BuildingAnimSlot::SuperThree) == nullptr
		&& Slot(building, BuildingAnimSlot::SuperFour) != nullptr && Slot(building, BuildingAnimSlot::Super) != nullptr
		&& Slot(building, BuildingAnimSlot::SuperTwo) == nullptr);

	// Two minutes: charged enough: Super goes, SuperTwo plays.
	type.ChargedAnimTime = 2.0f;
	building.UpdateAnimations();
	Check("super: charged: SuperTwo", Slot(building, BuildingAnimSlot::Super) == nullptr
		&& Slot(building, BuildingAnimSlot::SuperTwo) != nullptr && Slot(building, BuildingAnimSlot::SuperTwo)->Type == &types.Gamma);

	// The superweapon of another kind is not looked at: with only it, the
	// Super animation stays.
	building.BuildingClass::PlayAnim("ALPHA", BuildingAnimSlot::Super, false, false, 0);
	house.Supers.Count = 1;
	building.UpdateAnimations();
	Check("super: another kind: nothing", Slot(building, BuildingAnimSlot::Super) != nullptr);
	house.Supers.Count = 2;

	// Off above 990 minutes, while built up or sold, and without a
	// superweapon.
	type.ChargedAnimTime = 990.5f;
	building.UpdateAnimations();
	Check("super: above 990: nothing", Slot(building, BuildingAnimSlot::Super) != nullptr);
	type.ChargedAnimTime = 990.0f;
	building.Now = Mission::Selling;
	building.UpdateAnimations();
	Check("super: selling: nothing", Slot(building, BuildingAnimSlot::Super) != nullptr);
	building.Now = Mission::Construction;
	building.UpdateAnimations();
	Check("super: built up: nothing", Slot(building, BuildingAnimSlot::Super) != nullptr);
	building.Now = Mission::Guard;
	type.SuperWeapon = -1;
	building.UpdateAnimations();
	Check("super: no superweapon: nothing", Slot(building, BuildingAnimSlot::Super) != nullptr);
	type.SuperWeapon = 3;
	building.UpdateAnimations();
	Check("super: 990 itself: on", Slot(building, BuildingAnimSlot::Super) == nullptr);

	house.Supers.Items = oldItems;
	house.Supers.Count = oldCount;
	type.SuperWeapon = -1;
	type.ChargedAnimTime = 999.0f;
	Clear(building);
	Retire(building);
}

void Test_Turret(World & world)
{
	Types types;
	Cleanup cleanup;
	HouseClass house;
	static BuildingTypeClass type;
	type.Strength = 100;
	Animated building;
	Stand(building, type, house);
	world.Rules.ConditionYellow = 0.5;
	building.BuildingClass::PlayAnim("ALPHA", BuildingAnimSlot::Turret, false, false, 0);
	AnimClass * const turret = Slot(building, BuildingAnimSlot::Turret);
	Check("turret: the animation exists", turret != nullptr);
	turret->Animation.Step = 1;
	turret->Animation.Value = 99;

	// Without a turret it is left alone (HasTurret asked by the state part
	// and once here).
	building.TurretsAsked = 0;
	building.UpdateAnimations();
	Check("turret: none: untouched", turret->Animation.Value == 99 && turret->Animation.Step == 1 && building.TurretsAsked == 2);

	// East (0x4000): ((16 + 1) >> 1) = 8 -> frame 20, Step 0; HasTurret
	// asked twice here.
	building.Turreted = true;
	building.PrimaryFacing.SetCurrent(DirStruct{0x4000, 0});
	building.TurretsAsked = 0;
	building.UpdateAnimations();
	Check("turret: east: frame 20, frozen", turret->Animation.Value == 20 && turret->Animation.Step == 0);
	Check("turret: HasTurret three times", building.TurretsAsked == 3);

	// 0xFC00 rounds up to 32, which wraps to 0: frame 28.
	building.PrimaryFacing.SetCurrent(DirStruct{0xFC00, 0});
	building.UpdateAnimations();
	Check("turret: 0xFC00: wraps to frame 28", turret->Animation.Value == 28);
	// 0x0BFF: (2 + 1) >> 1 = 1 -> 27.
	building.PrimaryFacing.SetCurrent(DirStruct{0x0BFF, 0});
	building.UpdateAnimations();
	Check("turret: 0x0BFF: frame 27", turret->Animation.Value == 27);

	Clear(building);
	Retire(building);
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	static World world;
	Test_Stage(world);
	Test_Light(world);
	Test_Repair(world);
	Test_Reactor(world);
	Test_Silo(world);
	Test_Refinery(world);
	Test_Super(world);
	Test_Turret(world);
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
