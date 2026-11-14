// BuildingClass animations (wave 11a, BuildingClass work).
// VERIFIES 0x451890 (BuildingClass::PlayAnim)
// VERIFIES 0x451750 (BuildingClass::PlayAnimOfSlot (?))
// VERIFIES 0x451400 (BuildingClass::AdvanceUpgrade (?))
// VERIFIES 0x4547C0 (BuildingClass::PowerDownAnims (?))
//
// Expected values by hand from the pseudocode and the disassembly. Where an
// animation is put is asked of TacticalClass::PixelToCoords (separately
// verified). The animations are real: AnimClass has no converted
// destructor, so an animation the code deletes stays in AnimClass::Array;
// the cleanup frees only those still on the object listeners.
#include "w11y_common.h"
#include "w12a_typerules.h"

#include "anim/animclass.h"
#include "animtype/animtypeclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "object/pointerexpirednotification.h"
#include "trigger/destroyedobjects.h"

using namespace W11y;

namespace {

World * worldPointer = nullptr;
#define world (*worldPointer)

// Whether `object` is still alive: ObjectClass's destructor takes it off
// the object listeners.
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

// Takes the animations made since out of AnimClass::Array and frees those
// the code under test has not deleted itself (AnimClass has no converted
// destructor, so a deleted animation stays listed there).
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

// (Kept for the places where a test names the animation about to go.)
void Unlist(AnimClass * anim)
{
	(void)anim;
}

AnimTypeClass * typeItems[5];

AnimTypeClass & Named(int index, char const * id)
{
	static AnimTypeClass types[5];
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

// The animation types the tests name, lent to AnimTypeClass's array.
struct Types
{
	Types()
		: Alpha(Named(0, "ALPHA")), Beta(Named(1, "BETA")), Gamma(Named(2, "GAMMA")), TowerC(Named(3, "TOWR_C")),
		  TowerD(Named(4, "TOWR_D")), OldItems(AnimTypeClass::ArrayItems), OldCount(AnimTypeClass::ArrayCount)
	{
		AnimTypeClass::ArrayItems = typeItems;
		AnimTypeClass::ArrayCount = 5;
	}
	~Types()
	{
		AnimTypeClass::ArrayItems = OldItems;
		AnimTypeClass::ArrayCount = OldCount;
	}
	AnimTypeClass & Alpha;
	AnimTypeClass & Beta;
	AnimTypeClass & Gamma;
	AnimTypeClass & TowerC;
	AnimTypeClass & TowerD;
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

BuildingTypeClass & FreshType()
{
	static BuildingTypeClass types[8];
	static int used = 0;
	BuildingTypeClass & type = types[used++];
	type.Strength = 100;
	return type;
}

void Stand(FakeBuilding & building, BuildingTypeClass & type)
{
	building.Type = &type;
	building.Location = CoordStruct{5 * 256 + 128, 5 * 256 + 128, 0};
	building.Health = 100;
	building.HasPower = true;
	building.StuffEnabled = true;
}

void Test_PlayAnim()
{
	Types types;
	Cleanup cleanup;
	BuildingTypeClass & type = FreshType();
	FakeBuilding building;
	Stand(building, type);
	BuildingTypeClass::BuildingAnimData & active = type.BuildingAnim[static_cast<int>(BuildingAnimSlot::Active)];
	active.Position = Point2D{12, 8};
	active.ZAdjust = 11;
	active.YSort = 22;

	// A name that is no animation type: nothing made.
	building.BuildingClass::PlayAnim("NOSUCH", BuildingAnimSlot::Active, false, false, 0);
	Check("play: an unknown name makes nothing", building.Anims[3] == nullptr && AnimClass::Array.Count == cleanup.Anims);

	// The animation is made at the slot's place and takes its numbers.
	// (An animation is only put on the map in a running game; it is taken
	// off the layers again right after.)
	Game::IsActive = true;
	building.BuildingClass::PlayAnim("ALPHA", BuildingAnimSlot::Active, false, false, 0);
	AnimClass * const first = building.Anims[3];
	if (first != nullptr && !first->InLimbo) {
		first->Limbo();
	}
	Game::IsActive = false;
	Check("play: an animation in the slot", first != nullptr && AnimClass::Array.Count == cleanup.Anims + 1);
	if (first == nullptr) {
		return;
	}
	CoordStruct offset;
	world.Tactical.PixelToCoords(&offset, active.Position);
	CoordStruct render;
	building.GetRenderCoords(&render);
	Check("play: the type", first->Type == &types.Alpha);
	Check("play: at the slot's place on the building",
		Same(first->Location, CoordStruct{render.X + offset.X, render.Y + offset.Y, render.Z + offset.Z}));
	Check("play: the slot's ZAdjust and YSort, a building animation", first->ZAdjust == 11 && first->YSortAdjust == 22
		&& first->IsBuildingAnim);
	Check("play: not fogged, powered, visible, running", !first->IsFogged && !first->PowerOff && !first->Invisible
		&& !first->Paused);

	// The animations already there take the building's translucency; the
	// new one is not in its slot yet.
	building.Translucency = 9;
	building.BuildingClass::PlayAnim("BETA", BuildingAnimSlot::ActiveTwo, false, false, 0);
	AnimClass * const second = building.Anims[4];
	Check("play: a second slot", second != nullptr && second->Type == &types.Beta && building.Anims[3] == first);
	Check("play: the others take the translucency, the new one does not", first->TranslucencyLevel == 9
		&& second != nullptr && second->TranslucencyLevel != 9);
	building.Translucency = 0;

	// Replacing: the new animation takes over the frame, the old one is
	// deleted.
	first->Animation.Value = 5;
	Unlist(first);
	building.BuildingClass::PlayAnim("GAMMA", BuildingAnimSlot::Active, false, false, 0);
	AnimClass * const third = building.Anims[3];
	Check("play: replaced, the frame handed on", third != nullptr && third != second && third->Type == &types.Gamma
		&& third->Animation.Value == 5);

	// A fogged building's animation is fogged; in the turret slot of a
	// type with a voxel barrel it is invisible; while the building is
	// warped out it is paused.
	building.IsFogged = true;
	type.BarrelAnimIsVoxel = true;
	building.BeingWarpedOut = true;
	building.BuildingClass::PlayAnim("ALPHA", BuildingAnimSlot::Turret, false, false, 0);
	AnimClass * const turret = building.Anims[9];
	Check("play: fogged, invisible turret, paused", turret != nullptr && turret->IsFogged && turret->Invisible
		&& turret->Paused);
	building.BuildingClass::PlayAnim("ALPHA", BuildingAnimSlot::Special, false, false, 0);
	Check("play: only the turret slot is invisible", building.Anims[10] != nullptr && !building.Anims[10]->Invisible);
	building.IsFogged = false;
	type.BarrelAnimIsVoxel = false;
	building.BeingWarpedOut = false;

	// A Powered slot of a Powered type starts powered down on a building
	// that is not working.
	type.Powered = true;
	type.BuildingAnim[static_cast<int>(BuildingAnimSlot::SpecialTwo)].Powered = true;
	building.StuffEnabled = false;
	building.BuildingClass::PlayAnim("ALPHA", BuildingAnimSlot::SpecialTwo, false, false, 0);
	Check("play: powered down when the extras are off", building.Anims[11] != nullptr && building.Anims[11]->PowerOff);
	building.StuffEnabled = true;
	building.BuildingClass::PlayAnim("ALPHA", BuildingAnimSlot::SpecialThree, false, false, 0);
	Check("play: a slot that is not Powered stays on", building.Anims[12] != nullptr && !building.Anims[12]->PowerOff);
	type.BuildingAnim[static_cast<int>(BuildingAnimSlot::SpecialFour)].Powered = true;
	building.BuildingClass::PlayAnim("ALPHA", BuildingAnimSlot::SpecialFour, false, false, 0);
	Check("play: a working building's Powered slot stays on", building.Anims[13] != nullptr && !building.Anims[13]->PowerOff);
	type.Powered = false;

	// A change of the damaged state replays every animation there is in
	// its other set (by the slot's own names).
	for (AnimClass *& anim : building.Anims) {
		anim = nullptr; // the Cleanup frees them
	}
	Name(type, BuildingAnimSlot::Active, "ALPHA", "BETA", "GAMMA");
	building.IsDamaged = false;
	building.BuildingClass::PlayAnim("ALPHA", BuildingAnimSlot::Active, false, false, 0);
	AnimClass * const healthy = building.Anims[3];
	Check("damage: the healthy animation", healthy != nullptr && healthy->Type == &types.Alpha && !building.IsDamaged);
	Unlist(healthy);
	building.BuildingClass::PlayAnim("GAMMA", BuildingAnimSlot::Super, true, false, 0);
	Check("damage: the state is noted", building.IsDamaged);
	Check("damage: the slot that had an animation plays its Damaged one", building.Anims[3] != nullptr
		&& building.Anims[3] != healthy && building.Anims[3]->Type == &types.Beta);
	Check("damage: the animation asked for", building.Anims[14] != nullptr && building.Anims[14]->Type == &types.Gamma);

	// PlayAnimOfSlot: Damaged, else Garrisoned, else Anim; nothing for an
	// empty name.
	for (AnimClass *& anim : building.Anims) {
		anim = nullptr;
	}
	building.IsDamaged = false;
	building.PlayAnimOfSlot(BuildingAnimSlot::Active, false, false, 0);
	Check("slot: the plain name", building.Anims[3] != nullptr && building.Anims[3]->Type == &types.Alpha);
	building.Anims[3] = nullptr;
	building.PlayAnimOfSlot(BuildingAnimSlot::Active, false, true, 0);
	Check("slot: the garrisoned name", building.Anims[3] != nullptr && building.Anims[3]->Type == &types.Gamma);
	building.Anims[3] = nullptr;
	building.PlayAnimOfSlot(BuildingAnimSlot::Active, true, true, 0);
	Check("slot: the damaged name comes first", building.Anims[3] != nullptr && building.Anims[3]->Type == &types.Beta
		&& building.IsDamaged);
	building.Anims[3] = nullptr;
	building.PlayAnimOfSlot(BuildingAnimSlot::ActiveTwo, true, false, 0);
	Check("slot: an empty name plays nothing", building.Anims[4] == nullptr);
	for (AnimClass *& anim : building.Anims) {
		anim = nullptr;
	}
}

void Test_AdvanceUpgrade()
{
	Types types;
	Cleanup cleanup;
	BuildingTypeClass & type = FreshType();
	FakeBuilding building;
	Stand(building, type);
	world.Rules.ConditionYellow = 0.5;
	world.Rules.WallTower = nullptr;
	Name(type, BuildingAnimSlot::Upgrade1, "ALPHA", "BETA", "");
	Name(type, BuildingAnimSlot::Active, "GAMMA", "", "");
	type.Upgrades = 1;

	// Not at full strength: repaired, the missing Active animations
	// start, a redraw; then the first upgrade's animation.
	building.Health = 40;
	building.NeedsRedraw = false;
	Check("upgrade: a level gained", building.AdvanceUpgrade());
	Check("upgrade: back to full strength, redrawn", building.Health == 100 && building.NeedsRedraw);
	Check("upgrade: the missing Active animation started", building.Anims[3] != nullptr
		&& building.Anims[3]->Type == &types.Gamma && building.Anims[4] == nullptr);
	Check("upgrade: level 1 and its animation", building.UpgradeLevel == 1 && building.Anims[0] != nullptr
		&& building.Anims[0]->Type == &types.Alpha);
	// All levels in: nothing more.
	building.NeedsRedraw = false;
	Check("upgrade: no level left", !building.AdvanceUpgrade() && building.UpgradeLevel == 1 && !building.NeedsRedraw);

	// A wall tower instead takes its next turret: "<ImageFile>_C", then
	// "_D", and counts the level up without limit.
	BuildingTypeClass & tower = FreshType();
	std::strcpy(tower.ImageFile, "TOWR");
	world.Rules.WallTower = &tower;
	FakeBuilding wall;
	Stand(wall, tower);
	Check("tower: counted", wall.AdvanceUpgrade() && wall.UpgradeLevel == 1 && wall.WallTowerTurret == 1);
	Check("tower: the second turret's animation", wall.Anims[9] != nullptr && wall.Anims[9]->Type == &types.TowerC);
	Unlist(wall.Anims[9]);
	Check("tower: the third turret", wall.AdvanceUpgrade() && wall.UpgradeLevel == 2 && wall.WallTowerTurret == 2
		&& wall.Anims[9] != nullptr && wall.Anims[9]->Type == &types.TowerD);
	// Back to the first turret: "TOWR_B" is no animation type, so the
	// slot stays empty; the turret number changes all the same.
	Unlist(wall.Anims[9]);
	Check("tower: around to the first turret", wall.AdvanceUpgrade() && wall.UpgradeLevel == 3 && wall.WallTowerTurret == 0
		&& wall.Anims[9] == nullptr);
	// A voxel turret has no animation to change.
	tower.TurretAnimIsVoxel = true;
	Check("tower: a voxel turret only counts", wall.AdvanceUpgrade() && wall.UpgradeLevel == 4 && wall.WallTowerTurret == 0
		&& wall.Anims[9] == nullptr);
	tower.TurretAnimIsVoxel = false;
	world.Rules.WallTower = nullptr;
	for (AnimClass *& anim : building.Anims) {
		anim = nullptr;
	}
	for (AnimClass *& anim : wall.Anims) {
		anim = nullptr;
	}
}

void Test_PowerDownAnims()
{
	Types types;
	Cleanup cleanup;
	BuildingTypeClass & type = FreshType();
	FakeBuilding building;
	Stand(building, type);
	world.Rules.ConditionYellow = 0.5;
	auto const play = [&](BuildingAnimSlot slot) {
		building.BuildingClass::PlayAnim("ALPHA", slot, false, false, 0);
		return building.Anims[static_cast<int>(slot)];
	};
	AnimClass * const powered = play(BuildingAnimSlot::Upgrade1);
	AnimClass * const light = play(BuildingAnimSlot::Upgrade2);
	AnimClass * const effect = play(BuildingAnimSlot::Upgrade3);
	AnimClass * const plain = play(BuildingAnimSlot::Idle);
	AnimClass * const special = play(BuildingAnimSlot::Special);
	AnimClass * const super3 = play(BuildingAnimSlot::SuperThree);
	Check("power down: the animations exist", powered && light && effect && plain && special && super3);
	type.BuildingAnim[0].Powered = true;
	type.BuildingAnim[1].PoweredLight = true;
	type.BuildingAnim[2].PoweredEffect = true;
	type.BuildingAnim[static_cast<int>(BuildingAnimSlot::Special)].PoweredLight = true;
	type.BuildingAnim[static_cast<int>(BuildingAnimSlot::SuperThree)].PoweredEffect = true;
	// The Special animation of a delayed-fire type brings the Active one
	// back (when that is Powered); SuperThree leaves SuperLowPower.
	type.IsAnimDelayedFire = true;
	type.BuildingAnim[static_cast<int>(BuildingAnimSlot::Active)].Powered = true;
	Name(type, BuildingAnimSlot::Active, "BETA", "GAMMA", "");
	Name(type, BuildingAnimSlot::SuperLowPower, "GAMMA", "BETA", "");
	Unlist(light);
	Unlist(effect);
	Unlist(special);
	Unlist(super3);
	building.PowerDownAnims();
	Check("power down: a Powered animation stops and stays", building.Anims[0] == powered && powered->PowerOff);
	Check("power down: a PoweredLight animation goes", building.Anims[1] == nullptr && !building.AnimStates[1]);
	Check("power down: a PoweredEffect animation goes and is remembered", building.Anims[2] == nullptr
		&& building.AnimStates[2]);
	Check("power down: other animations are left alone", building.Anims[18] == plain && !plain->PowerOff);
	Check("power down: Special gone, the Active animation played", building.Anims[10] == nullptr
		&& building.Anims[3] != nullptr && building.Anims[3]->Type == &types.Beta);
	Check("power down: SuperThree gone, SuperLowPower played", building.Anims[16] == nullptr && building.AnimStates[16]
		&& building.Anims[20] != nullptr && building.Anims[20]->Type == &types.Gamma);
	// (The Active animation just played is Powered: the loop reached slot 3
	// before slot 10 made it, so it is still running.)
	Check("power down: the Active animation made after its turn is not stopped", !building.Anims[3]->PowerOff);

	// Damaged: the Damaged names.
	AnimClass * const special2 = play(BuildingAnimSlot::Special);
	Unlist(special2);
	Unlist(building.Anims[3]);
	building.Health = 50;
	building.PowerDownAnims();
	Check("power down: damaged, the Damaged name", building.Anims[3] != nullptr && building.Anims[3]->Type == &types.Gamma
		&& building.IsDamaged);
	for (AnimClass *& anim : building.Anims) {
		anim = nullptr;
	}
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	static World theWorld;
	worldPointer = &theWorld;
	Test_PlayAnim();
	Test_AdvanceUpgrade();
	Test_PowerDownAnims();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
