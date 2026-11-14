// BuildingClass functions from the frontier list (wave 12a, item 4).
// VERIFIES 0x451EE0 (BuildingClass::ToggleDamagedAnims)
// VERIFIES 0x44ABD0 (BuildingClass::FireLaser)
// VERIFIES 0x459470 (BuildingClass::ClearBunker)
//
// Expected values by hand from the pseudocode and the disassembly. The
// animations are real (BuildingClass::PlayAnim, 0x451890, separately
// verified): what a slot holds afterwards, and its type, is the effect read;
// an animation the code deleted is off the object listeners. The cleanup
// frees the animations made since that are still alive. The beam is a real LaserDrawClass (0x54FE60, separately
// verified) read back from LaserDrawClass::Array. The building's muzzle
// (slot 44) and its radio send (slot 157) are recorders.
#include "w11y_common.h"
#include "w12a_typerules.h"

#include "anim/animclass.h"
#include "animtype/animtypeclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "house/houseclass.h"
#include "laserdraw/laserdrawclass.h"
#include "object/pointerexpirednotification.h"
#include "trigger/destroyedobjects.h"

#include <cstring>
#include <vector>

using namespace W11y;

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

// Takes the animations made since out of AnimClass::Array and frees those
// still alive (a deleted one may still be listed); DestroyedObjects back to
// its count.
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

// ALPHA, BETA and GAMMA lent to AnimTypeClass's array.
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

void Name(BuildingTypeClass & type, BuildingAnimSlot slot, char const * anim, char const * damaged)
{
	BuildingTypeClass::BuildingAnimData & data = type.BuildingAnim[static_cast<int>(slot)];
	std::strcpy(data.Anim, anim);
	std::strcpy(data.Damaged, damaged);
}

BuildingTypeClass & FreshType()
{
	static BuildingTypeClass types[6];
	static int used = 0;
	BuildingTypeClass & type = types[used++];
	type.Strength = 100;
	return type;
}

// A building whose muzzle and first radio link are recorders.
class Tower : public FakeBuilding
{
public:
	CoordStruct * GetFLH(CoordStruct * result, int weaponIndex, CoordStruct base) const override
	{
		++FLHAsked;
		FLHWeapon = weaponIndex;
		FLHBase = base;
		*result = Muzzle;
		return result;
	}
	RadioCommand SendToFirstLink(RadioCommand command) override
	{
		Sent.push_back(static_cast<int>(command));
		return RadioCommand::AnswerPositive;
	}
	CoordStruct Muzzle{100, 200, 300};
	mutable int FLHAsked = 0;
	mutable int FLHWeapon = -1;
	mutable CoordStruct FLHBase{-1, -1, -1};
	std::vector<int> Sent;
};

void Stand(Tower & building, BuildingTypeClass & type)
{
	building.Type = &type;
	building.Location = CoordStruct{5 * 256 + 128, 5 * 256 + 128, 0};
	building.Health = 100;
	building.HasPower = true;
	building.StuffEnabled = true;
}

AnimClass *& Slot(BuildingClass & building, BuildingAnimSlot slot)
{
	return building.Anims[static_cast<int>(slot)];
}

void Test_ToggleDamagedAnims()
{
	Types types;
	Cleanup cleanup;
	BuildingTypeClass & type = FreshType();
	Name(type, BuildingAnimSlot::Active, "ALPHA", "BETA");
	Name(type, BuildingAnimSlot::ActiveTwo, "ALPHA", "");
	Name(type, BuildingAnimSlot::Special, "GAMMA", "BETA");
	Tower building;
	Stand(building, type);
	building.BuildingClass::PlayAnim("ALPHA", BuildingAnimSlot::Active, false, false, 0);
	building.BuildingClass::PlayAnim("ALPHA", BuildingAnimSlot::ActiveTwo, false, false, 0);
	AnimClass * const active = Slot(building, BuildingAnimSlot::Active);
	AnimClass * const activeTwo = Slot(building, BuildingAnimSlot::ActiveTwo);
	Check("toggle: two animations to start with", active != nullptr && activeTwo != nullptr && !building.IsDamaged);
	int const made = AnimClass::Array.Count;

	// Already in that state: nothing.
	building.BuildingClass::ToggleDamagedAnims(false);
	Check("toggle: the same state changes nothing", !building.IsDamaged && AnimClass::Array.Count == made
		&& Slot(building, BuildingAnimSlot::Active) == active && Slot(building, BuildingAnimSlot::ActiveTwo) == activeTwo);

	// Damaged: a slot with an animation and a Damaged name gets it; one with
	// no Damaged name keeps its animation; a slot with no animation stays
	// empty though it names both.
	building.BuildingClass::ToggleDamagedAnims(true);
	AnimClass * const damaged = Slot(building, BuildingAnimSlot::Active);
	Check("toggle: damaged", building.IsDamaged);
	Check("toggle: the Damaged name played", damaged != nullptr && damaged != active && damaged->Type == &types.Beta);
	Check("toggle: no Damaged name, the animation kept", Slot(building, BuildingAnimSlot::ActiveTwo) == activeTwo);
	Check("toggle: an empty slot stays empty", Slot(building, BuildingAnimSlot::Special) == nullptr);
	Check("toggle: the one replaced is gone", !Alive(active) && Alive(activeTwo));

	// Back: the plain names, for every slot that has an animation.
	building.BuildingClass::ToggleDamagedAnims(false);
	AnimClass * const plain = Slot(building, BuildingAnimSlot::Active);
	AnimClass * const plainTwo = Slot(building, BuildingAnimSlot::ActiveTwo);
	Check("toggle back: not damaged", !building.IsDamaged);
	Check("toggle back: the plain names played in both slots", plain != nullptr && plain != damaged
		&& plain->Type == &types.Alpha && plainTwo != nullptr && plainTwo != activeTwo && plainTwo->Type == &types.Alpha);
	Check("toggle back: the empty slot still empty", Slot(building, BuildingAnimSlot::Special) == nullptr);
	for (AnimClass *& anim : building.Anims) {
		anim = nullptr; // the Cleanup frees them
	}
	Retire(building);
}

void Test_FireLaser()
{
	BuildingTypeClass & type = FreshType();
	Tower building;
	Stand(building, type);
	static HouseClass owner;
	owner.LaserColor = ColorStruct{10, 20, 30};
	building.Owner = &owner;
	world.Rules.PrismSupportDuration = 15;
	world.Rules.PrismSupportDelay = 40;
	building.SupportingPrisms = 4;
	building.RearmTimer = CDTimerClass{};
	Unsorted::CurrentFrame = 100;
	int const lasers = LaserDrawClass::Array.Count;

	building.BuildingClass::FireLaser(CoordStruct{1000, 2000, 30});
	Check("laser: one beam", LaserDrawClass::Array.Count == lasers + 1);
	if (LaserDrawClass::Array.Count != lasers + 1) {
		Retire(building);
		return;
	}
	LaserDrawClass * const laser = LaserDrawClass::Array.Items[lasers];
	Check("laser: the muzzle of weapon 0 over no offset", building.FLHAsked == 1 && building.FLHWeapon == 0
		&& Same(building.FLHBase, CoordStruct{0, 0, 0}));
	Check("laser: from the muzzle to the place", Same(laser->Source, CoordStruct{100, 200, 300})
		&& Same(laser->Target, CoordStruct{1000, 2000, 30}));
	Check("laser: ZAdjust 0, the byte 1", laser->ZAdjust == 0 && laser->field_40 == 1);
	Check("laser: the owner's LaserColor inside, black outside", laser->InnerColor.R == 10 && laser->InnerColor.G == 20
		&& laser->InnerColor.B == 30 && laser->OuterColor.R == 0 && laser->OuterColor.G == 0 && laser->OuterColor.B == 0
		&& laser->OuterSpread.R == 0 && laser->OuterSpread.G == 0 && laser->OuterSpread.B == 0);
	Check("laser: PrismSupportDuration, no blinking, fading from 1 to 0", laser->Duration == 15 && !laser->Blinks
		&& laser->Fades && laser->StartIntensity == 1.0f && laser->EndIntensity == 0.0f);
	Check("laser: the house colour, three thick", laser->IsHouseColor && laser->Thickness == 3);
	Check("laser: the supporting prisms forgotten", building.SupportingPrisms == 0);
	// The rearm timer from this frame for PrismSupportDelay; its clock word
	// is the place's Y (the stack word under the temporary timer).
	Check("laser: the rearm timer", building.RearmTimer.StartTime == 100 && building.RearmTimer.TimeLeft == 40
		&& building.RearmTimer.Clock == 2000);
	delete laser; // leaves the array
	Check("laser: cleaned up", LaserDrawClass::Array.Count == lasers);
	world.Rules.PrismSupportDuration = 0;
	world.Rules.PrismSupportDelay = 0;
	Retire(building);
}

void Test_ClearBunker()
{
	Types types;
	Cleanup cleanup;
	world.Rules.ConditionYellow = 0.5;
	world.Rules.BunkerWallsDownSound = -1;
	BuildingTypeClass & type = FreshType();
	Name(type, BuildingAnimSlot::Special, "ALPHA", "");
	Name(type, BuildingAnimSlot::SpecialTwo, "ALPHA", "");
	Name(type, BuildingAnimSlot::SpecialThree, "ALPHA", "BETA");
	Name(type, BuildingAnimSlot::SpecialFour, "GAMMA", "");

	// No tank inside: the two wall animations go, nothing else happens.
	{
		Tower bunker;
		Stand(bunker, type);
		bunker.BuildingClass::PlayAnim("ALPHA", BuildingAnimSlot::Special, false, false, 0);
		bunker.BuildingClass::PlayAnim("ALPHA", BuildingAnimSlot::SpecialTwo, false, false, 0);
		AnimClass * const wall = Slot(bunker, BuildingAnimSlot::Special);
		AnimClass * const wallTwo = Slot(bunker, BuildingAnimSlot::SpecialTwo);
		bunker.TankBunkerState = 2;
		bunker.QueuedMission = Mission::None;
		bunker.BuildingClass::ClearBunker();
		Check("empty bunker: the walls gone", wall != nullptr && wallTwo != nullptr
			&& Slot(bunker, BuildingAnimSlot::Special) == nullptr && Slot(bunker, BuildingAnimSlot::SpecialTwo) == nullptr
			&& !Alive(wall) && !Alive(wallTwo));
		Check("empty bunker: no lids, no message, state and mission kept",
			Slot(bunker, BuildingAnimSlot::SpecialThree) == nullptr && Slot(bunker, BuildingAnimSlot::SpecialFour) == nullptr
			&& bunker.Sent.empty() && bunker.TankBunkerState == 2 && bunker.QueuedMission == Mission::None);
		Retire(bunker);
	}

	// A tank inside, the bunker healthy: the plain lid names, the tank told
	// to unlink, both links cleared, the state back to 0, guarding queued.
	{
		Tower bunker;
		Stand(bunker, type);
		FakeTechno tank(AbstractType::Unit);
		bunker.BunkerLinkedItem = &tank;
		tank.BunkerLinkedItem = &bunker;
		bunker.TankBunkerState = 3;
		bunker.CurrentMission = Mission::Sleep;
		bunker.QueuedMission = Mission::None;
		bunker.BuildingClass::ClearBunker();
		AnimClass * const lid = Slot(bunker, BuildingAnimSlot::SpecialThree);
		AnimClass * const lidTwo = Slot(bunker, BuildingAnimSlot::SpecialFour);
		Check("bunker: the plain lids", lid != nullptr && lid->Type == &types.Alpha && lidTwo != nullptr
			&& lidTwo->Type == &types.Gamma && !bunker.IsDamaged);
		Check("bunker: NotifyUnlink to the first link", bunker.Sent.size() == 1
			&& bunker.Sent[0] == static_cast<int>(RadioCommand::NotifyUnlink));
		Check("bunker: both links cleared", bunker.BunkerLinkedItem == nullptr && tank.BunkerLinkedItem == nullptr);
		Check("bunker: state 0, guarding queued", bunker.TankBunkerState == 0 && bunker.QueuedMission == Mission::Guard);
		for (AnimClass *& anim : bunker.Anims) {
			anim = nullptr;
		}
		Retire(bunker);
	}

	// At ConditionYellow exactly (health 50 of 100) the bunker counts as
	// damaged: the Damaged lid name; the fourth slot has none, so nothing
	// is played there.
	{
		Tower bunker;
		Stand(bunker, type);
		bunker.Health = 50;
		FakeTechno tank(AbstractType::Unit);
		bunker.BunkerLinkedItem = &tank;
		tank.BunkerLinkedItem = &bunker;
		bunker.BuildingClass::ClearBunker();
		AnimClass * const lid = Slot(bunker, BuildingAnimSlot::SpecialThree);
		Check("damaged bunker: the Damaged lid", lid != nullptr && lid->Type == &types.Beta && bunker.IsDamaged);
		Check("damaged bunker: no fourth lid", Slot(bunker, BuildingAnimSlot::SpecialFour) == nullptr);
		Check("damaged bunker: unlinked", bunker.BunkerLinkedItem == nullptr && tank.BunkerLinkedItem == nullptr
			&& bunker.Sent.size() == 1);
		for (AnimClass *& anim : bunker.Anims) {
			anim = nullptr;
		}
		Retire(bunker);
	}
	world.Rules.ConditionYellow = 0.0;
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	static World theWorld;
	worldPointer = &theWorld;
	Test_ToggleDamagedAnims();
	Test_FireLaser();
	Test_ClearBunker();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
