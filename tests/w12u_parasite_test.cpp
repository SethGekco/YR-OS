// A parasite goes for a victim (wave 12b, upper range).
// VERIFIES 0x62A980
//
// Expected values by hand from the disassembly. CanInfect (0x62A8E0,
// tested in w6u_parasite_test) decides; the target here is or is not of a
// Parasiteable type. The owner's Unlimbo, UnInit, SetTarget,
// SetDestination and EnterIdleMode are the test doubles' recorders; its
// locomotor is a recording drive locomotor. The owner stands outside the
// playfield, so taking its sight back (TechnoClass slot 291, converted)
// does nothing; the shroud pass (RevealArea3) runs on the test world.
#include "w10a_world.h"

#include "anim/animclass.h"
#include "housetype/housetypeclass.h"
#include "object/pointerexpirednotification.h"
#include "parasite/parasiteclass.h"
#include "unittype/unittypeclass.h"

using namespace W10a;

namespace {

World * worldPointer = nullptr;

bool Watching(AbstractClass * object)
{
	return PointerExpiredNotification::NotifyInvalidAnim.Array.FindItemIndex(object) != -1;
}

// A drone with a grapple under way (its animation watched) that goes for
// a unit at cell (7, 7); it last stood on cell (6, 5).
struct Scene
{
	explicit Scene(bool parasiteable)
	{
		DroneType.SpeedType = 2;
		VictimType.Parasiteable = parasiteable;
		Owner.TypePtr = &DroneType;
		Owner.Owner = &House;
		Owner.Health = 120;
		Owner.LastMapCoords = CellStruct{6, 5};
		Owner.Locomotor = &Drive;
		Target.TypePtr = &VictimType;
		Target.IsAlive = true;
		Target.Health = 200;
		Target.InLimbo = false;
		Target.Location = CoordStruct{7 * 256 + 128, 7 * 256 + 128, 0};
		Parasite = new ParasiteClass(&Owner);
		Parasite->GrappleAnim = &Grapple;
		Parasite->GrappleState = 2;
		Parasite->GrappleAnimFrame = 6;
		Parasite->GrappleAnimDelay = 3;
		Parasite->GrappleAnimGotInvalid = true;
		Parasite->DamageDeliveryTimer.StartTime = 7;
		Parasite->DamageDeliveryTimer.TimeLeft = 40;
		PointerExpiredNotification::NotifyInvalidAnim.Array.AddItem(Parasite);
	}
	~Scene()
	{
		DynamicVectorClass<AbstractClass *> & list = PointerExpiredNotification::NotifyInvalidAnim.Array;
		int const index = list.FindItemIndex(Parasite);
		if (index != -1) {
			list.RemoveItem(index);
		}
		Parasite->GrappleAnim = nullptr;
		Parasite->GrappleAnimGotInvalid = false;
		Owner.Locomotor = nullptr;
		Target.ParasiteEatingMe = nullptr;
		delete Parasite;
	}
	// The grapple reset and the delivery timer started with no time.
	bool Reset() const
	{
		return Parasite->GrappleAnim == nullptr && Grapple.UnInits == 1 && Parasite->GrappleState == 0
			&& Parasite->GrappleAnimFrame == 0 && Parasite->GrappleAnimDelay == 0 && !Parasite->GrappleAnimGotInvalid
			&& !Watching(Parasite) && Parasite->DamageDeliveryTimer.StartTime == 100
			&& Parasite->DamageDeliveryTimer.TimeLeft == 0;
	}
	HouseTypeClass Country;
	HouseClass House;
	UnitTypeClass DroneType;
	UnitTypeClass VictimType;
	FakeFoot Owner{AbstractType::Unit};
	FakeFoot Target{AbstractType::Unit};
	FakeDrive Drive;
	FakeAnim Grapple;
	ParasiteClass * Parasite = nullptr;
};

void TestIn()
{
	// Each scene ends before the next: a living target eaten by an owner
	// with no parasite half (the rig's owner holds none) faults when told
	// of an expired pointer (FootClass::PointerExpired, 0x4D9960).
	{
		Scene scene(true);
		scene.Parasite->TryInfect(&scene.Target);
		Check("in: the grapple reset, the timer started", scene.Reset());
		Check("in: the locomotor forced onto the target, track -1", scene.Drive.TracksForced == 1
			&& scene.Drive.LastForcedTrack == -1 && scene.Drive.LastForcedCoord.X == 1920
			&& scene.Drive.LastForcedCoord.Y == 1920 && scene.Drive.LastForcedCoord.Z == 0);
		Check("in: the target eaten by the owner, the victim", scene.Target.ParasiteEatingMe == &scene.Owner
			&& scene.Parasite->Victim == &scene.Target);
		Check("in: the owner not placed", scene.Owner.Unlimbos == 0 && scene.Owner.EnterIdles == 0);
	}

	// Without a locomotor (a COM error in the original) the target is
	// still taken.
	Scene bare(true);
	bare.Owner.Locomotor = nullptr;
	bare.Parasite->TryInfect(&bare.Target);
	Check("in, no locomotor: still the victim", bare.Parasite->Victim == &bare.Target && bare.Drive.TracksForced == 0);
}

void TestOut()
{
	Scene scene(false);
	scene.Parasite->TryInfect(&scene.Target);
	Check("out: the grapple reset, the timer started", scene.Reset());
	Check("out: no victim, the locomotor left alone", scene.Parasite->Victim == nullptr
		&& scene.Target.ParasiteEatingMe == nullptr && scene.Drive.TracksForced == 0);
	Check("out: placed on the last cell's centre facing 0", scene.Owner.Unlimbos == 1
		&& scene.Owner.LastUnlimboCoords.X == 6 * 256 + 128 && scene.Owner.LastUnlimboCoords.Y == 5 * 256 + 128
		&& scene.Owner.LastUnlimboFacing == static_cast<DirType>(0));
	Check("out: no mega mission: target and destination dropped", scene.Owner.TargetsSet == 1
		&& scene.Owner.LastTargetSet == nullptr && scene.Owner.DestinationsSet == 1
		&& scene.Owner.LastDestinationSet == nullptr);
	Check("out: idle (false, true)", scene.Owner.EnterIdles == 1 && !scene.Owner.LastEnterIdleInitial
		&& scene.Owner.LastEnterIdleUnused && scene.Owner.UnInits == 0);

	// With a mega mission the orders stay.
	Scene mega(false);
	mega.Owner.MegaMission = Mission::Move;
	mega.Parasite->TryInfect(&mega.Target);
	Check("out, mega mission: orders kept, idle", mega.Owner.TargetsSet == 0 && mega.Owner.DestinationsSet == 0
		&& mega.Owner.EnterIdles == 1);

	// No room: the owner dies.
	Scene stuck(false);
	stuck.Owner.UnlimboResult = false;
	stuck.Parasite->TryInfect(&stuck.Target);
	Check("out, no room: UnInit, nothing more", stuck.Owner.Unlimbos == 1 && stuck.Owner.UnInits == 1
		&& stuck.Owner.EnterIdles == 0 && stuck.Owner.TargetsSet == 0 && stuck.Reset());
}

} // namespace

int main()
{
	static World world;
	worldPointer = &world;
	Unsorted::CurrentFrame = 100;
	TestIn();
	TestOut();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
