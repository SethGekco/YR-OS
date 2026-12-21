// A parasite's frame, its way out when its victim goes, and where it comes
// out (wave 23b, upper range).
//
// Expected values by hand from the disassembly. The world is
// w12a_parasiteexit_test's: clear ground at frame 100, cells at level 0
// unless a case raises one, a victim at the centre of cell (7, 7). The
// cell beside a victim facing north (DirStruct 0, direction 0) is (7, 6),
// centre (1920, 1664). The bridge height (the int at 0xAC497C) is four
// levels, 416 leptons; one level is 104. A drone is a vehicle (its exit
// snaps to a cell centre), so FindInfantrySubposition's spot never shows
// except for the zero answer of an occupied cell (0x20), which snaps to
// cell (0, 0). The random side of the rock is replayed on a copy of the
// scenario's randomizer (Randomizer::RandomRanged, verified elsewhere).
// For a victim facing 0x5FFF the facing less two quarter turns as the
// executable computes it is -8191, the angle 8191 * 2 pi / 65534 = 0.7853
// (an eighth turn): sine and cosine 0.7071, so 2 leptons across are
// 1.414 each way (well clear of the truncation): from (1920, 1920) the rock
// starts at (1921, 1918) for side +2 (a draw of 0) or (1918, 1921) for -2;
// its muzzle direction is ((5 + 1) >> 1) & 7 = 3. A victim facing 0x2100
// comes out at DirType ((0x42 + 1) >> 1) = 33. A vehicle's damage step
// makes a spark system of DefaultSparkSystem at the victim (0x62DC50, for
// nobody, aimed nowhere); a scene deletes the systems it made.
#include "w10a_world.h"
#include "w27c2_systems.h"

#include "anim/animclass.h"
#include "animtype/animtypeclass.h"
#include "display/displayclass.h"
#include "game/initialvalues.h"
#include "housetype/housetypeclass.h"
#include "ini/cciniclass.h"
#include "library/library.h"
#include "object/pointerexpirednotification.h"
#include "parasite/parasiteclass.h"
#include "scenario/scenarioclass.h"
#include "types/warheadtypeclass.h"
#include "types/weapontypeclass.h"
#include "unittype/unittypeclass.h"

#include <cstring>

using namespace W10a;

namespace {

World * worldPointer = nullptr;
#define world (*worldPointer)

void Fresh()
{
	static unsigned short zones[4] = {7, 7, 7, 7};
	MapClass::Instance.MovementZones[2] = nullptr;
	world.Reset();
	MapClass::Instance.MovementZones[2] = zones;
	Unsorted::CurrentFrame = 100;
	Unsorted::ScenarioInit = 0;
	Game::ScenarioStarted = false;
	Game::IsActive = false;
}

bool At(CoordStruct const & a, int x, int y, int z)
{
	return a.X == x && a.Y == y && a.Z == z;
}

// The drone: its first weapon (25 damage, ROF 30, a warhead paralyzing for
// 45 frames) and what the way out asks of it beyond the doubles' records;
// its Unlimbo also notes ScenarioInit while it runs.
class Drone : public FakeFoot
{
public:
	explicit Drone(AbstractType kind = AbstractType::Unit) : FakeFoot(kind)
	{
		Weapon.WeaponType = &Gun;
		Gun.Warhead = &Head;
		Gun.Damage = 25;
		Gun.ROF = 30;
		Head.Paralyzes = 45;
	}
	bool Select() override
	{
		++Selects;
		return true;
	}
	void UpdateSight(bool outerRingsOnly, bool unused, bool forHouse, HouseClass * house, int range) override
	{
		++Sights;
		SightZero = !outerRingsOnly && !unused && !forHouse && house == nullptr && range == 0;
	}
	WeaponStruct * GetWeapon(int index) override
	{
		++WeaponAsks;
		LastWeaponIndex = index;
		return &Weapon;
	}
	bool Unlimbo(CoordStruct const & coords, DirType facing) override
	{
		InitDuringUnlimbo = Unsorted::ScenarioInit;
		return FakeFoot::Unlimbo(coords, facing);
	}
	int Selects = 0;
	int Sights = 0;
	bool SightZero = false;
	int WeaponAsks = 0;
	int LastWeaponIndex = -1;
	int InitDuringUnlimbo = -1;
	WarheadTypeClass Head;
	WeaponTypeClass Gun;
	WeaponStruct Weapon{};
};

// A drone (or a `kind` owner) inside a victim of `victimKind` at the
// centre of cell (7, 7) facing `facing`, the suppression over.
struct Scene
{
	explicit Scene(unsigned short facing = 0, AbstractType kind = AbstractType::Unit,
		AbstractType victimKind = AbstractType::Unit)
		: Owner(kind), Victim(victimKind)
	{
		DroneType.SpeedType = 2;
		DroneType.MovementZone = 2;
		VictimType.SpeedType = 2;
		VictimType.MovementZone = 2;
		Owner.TypePtr = &DroneType;
		Owner.Owner = &House;
		Owner.Health = 120;
		Victim.TypePtr = &VictimType;
		Victim.Health = 90;
		Victim.Location = CoordStruct{7 * 256 + 128, 7 * 256 + 128, 0};
		Victim.PrimaryFacing.DesiredFacing = DirStruct{facing, 0};
		Victim.PrimaryFacing.StartFacing = DirStruct{facing, 0};
		Victim.PrimaryFacing.RotationTimer.TimeLeft = 0;
		Victim.ParalysisTimer.StartTime = 3;
		Victim.ParalysisTimer.TimeLeft = 77;
		Victim.ParasiteEatingMe = &Owner;
		Parasite = new ParasiteClass(&Owner);
		Parasite->Victim = &Victim;
		Parasite->SuppressionTimer.StartTime = Unsorted::CurrentFrame - 60;
		Parasite->SuppressionTimer.TimeLeft = 50;
		Owner.ParasiteImUsing = Parasite;
		Anims = AnimClass::Array.Count;
		Systems = ParticleSystemClass::Array.Count;
		Random = ScenarioClass::Instance->Random;
	}
	~Scene()
	{
		W27c2::DropSystems(Systems);
		while (AnimClass::Array.Count > Anims) {
			AnimClass * const anim = AnimClass::Array.Items[AnimClass::Array.Count - 1];
			--AnimClass::Array.Count;
			if (anim->LastLayer != Layer::None) {
				DisplayClass::Instance.Remove(anim);
			}
			delete anim;
		}
		Victim.IsOnMap = false;
		Owner.ParasiteImUsing = nullptr;
		Victim.ParasiteEatingMe = nullptr;
		delete Parasite;
	}
	// Where ExitCoords puts the owner.
	CoordStruct Exit() const
	{
		CoordStruct buffer{-1, -1, -1};
		CoordStruct const * const answer = Parasite->ExitCoords(&buffer);
		return answer == &buffer ? buffer : CoordStruct{-2, -2, -2};
	}
	// The victim up in the air (not on the floor), so it may not keep its
	// parasite where it is.
	void Lift()
	{
		Victim.IsOnMap = true;
		Victim.Height = 300;
	}
	bool Untouched() const
	{
		return Victim.DamagesReceived == 0 && Victim.Rocks == 0 && Victim.ParalysisTimer.StartTime == 3
			&& Victim.ParalysisTimer.TimeLeft == 77;
	}
	int Made() const { return AnimClass::Array.Count - Anims; }
	// Whether `count` systems of DefaultSparkSystem were made, for nobody.
	bool Sparks(int count) const
	{
		return W27c2::MadeSystems(Systems, count, RulesClass::Instance->DefaultSparkSystem, nullptr, nullptr, nullptr);
	}
	HouseTypeClass Country;
	HouseClass House;
	UnitTypeClass DroneType;
	UnitTypeClass VictimType;
	Drone Owner;
	FakeFoot Victim;
	ParasiteClass * Parasite = nullptr;
	int Anims = 0;
	int Systems = 0;
	Randomizer Random{0u}; // the scenario's, copied when the scene begins
};

// VERIFIES 0x62AC30
void TestExitCoords()
{
	Fresh();
	CheckIs("the bridge height", InitialValues::g_ac497c, 416);

	// No victim: the zero coordinates, the owner's OnBridge untouched.
	{
		Scene scene;
		scene.Parasite->Victim = nullptr;
		scene.Owner.OnBridge = true;
		Check("no victim: zero", At(scene.Exit(), 0, 0, 0) && scene.Owner.OnBridge);
	}
	// Where it may stay: a vehicle owner at the centre of the victim's
	// cell, taking the victim's OnBridge.
	{
		Scene scene;
		scene.Victim.Location = CoordStruct{7 * 256 + 30, 7 * 256 + 200, 5};
		scene.Owner.OnBridge = true;
		Check("stays, vehicle: the cell centre", At(scene.Exit(), 1920, 1920, 0) && !scene.Owner.OnBridge);
		scene.Victim.OnBridge = true;
		Check("stays, vehicle on a bridge: raised 416", At(scene.Exit(), 1920, 1920, 416) && scene.Owner.OnBridge);
	}
	// An infantry owner keeps the victim's position as it is, bridge or not.
	{
		Scene scene(0, AbstractType::Infantry);
		scene.Victim.Location = CoordStruct{7 * 256 + 30, 7 * 256 + 200, 5};
		scene.Victim.OnBridge = true;
		Check("stays, infantry: the victim's position", At(scene.Exit(), 1822, 1992, 5) && scene.Owner.OnBridge);
	}
	// Not here (the victim in the air): the cell beside it the way it
	// faces, its centre for a vehicle owner, OnBridge cleared.
	{
		Scene scene;
		scene.Lift();
		scene.Owner.OnBridge = true;
		Check("beside, north: (7, 6)'s centre", At(scene.Exit(), 1920, 1664, 0) && !scene.Owner.OnBridge);
		scene.Victim.PrimaryFacing.StartFacing = DirStruct{0x6000, 0};
		scene.Victim.PrimaryFacing.DesiredFacing = DirStruct{0x6000, 0};
		Check("beside, 0x6000 rounds to south-east: (8, 8)'s centre", At(scene.Exit(), 2176, 2176, 0));
	}
	// The cell beside is water: the owner gives up unless the victim's own
	// cell (quirk: not the one beside) is a bridge.
	{
		Scene scene;
		scene.Lift();
		world.At(7, 6).Land = LandType::Water;
		scene.Owner.OnBridge = true;
		Check("beside water: zero, OnBridge untouched", At(scene.Exit(), 0, 0, 0) && scene.Owner.OnBridge);
		world.At(7, 6).Land = LandType::Beach;
		Check("beside beach: zero", At(scene.Exit(), 0, 0, 0));
		world.At(7, 6).Land = LandType::Rock;
		Check("beside rock: zero", At(scene.Exit(), 0, 0, 0));
		world.At(7, 7).Flags = 0x100;
		Check("beside rock, the victim's cell a bridge: out there", At(scene.Exit(), 1920, 1664, 0)
			&& !scene.Owner.OnBridge);
		world.At(7, 7).Flags = 0;
		world.At(7, 7).OverlayTypeIndex = 74;
		Check("the victim's overlay 74: out", At(scene.Exit(), 1920, 1664, 0));
		world.At(7, 7).OverlayTypeIndex = 100;
		Check("the victim's overlay 100: zero", At(scene.Exit(), 0, 0, 0));
		world.At(7, 7).OverlayTypeIndex = 230;
		Check("the victim's overlay 230: out", At(scene.Exit(), 1920, 1664, 0));
		world.At(7, 7).OverlayTypeIndex = -1;
		// The bridge flag on the cell beside does not count there.
		world.At(7, 6).Flags = 0x100;
		Check("beside rock, its own bridge flag: still zero", At(scene.Exit(), 0, 0, 0));
		world.At(7, 6).Flags = 0;
		// A Naval owner goes into water.
		scene.DroneType.Naval = true;
		Check("Naval owner: into the water", At(scene.Exit(), 1920, 1664, 0));

		// LIBRARY Delta6 Parasite.AllowWaterExit= (Phobos 0.5): yes gets
		// out as a Naval= owner, no as one not Naval=; the type's over
		// [General]'s; not given, gamemd's.
		std::strcpy(scene.DroneType.ID, "W23UDRONE");
		world.At(7, 6).Land = LandType::Water;
		CCINIClass ini;
		auto read = [&](Library::Id id) {
			Library::Clear();
			Library::Select(id);
			Library::Read_General(&ini);
			Library::Read_Techno_Type(&scene.DroneType, &ini);
		};
		ini.WriteString("General", "Parasite.AllowWaterExit", "no");
		read(Library::Id::Delta5);
		Check("delta5 [General] =no, Naval: into the water", At(scene.Exit(), 1920, 1664, 0));
		read(Library::Id::Delta6);
		Check("delta6 [General] =no, Naval: zero", At(scene.Exit(), 0, 0, 0));
		ini.WriteString("W23UDRONE", "Parasite.AllowWaterExit", "yes");
		read(Library::Id::Delta6);
		scene.DroneType.Naval = false;
		Check("delta6 the type's =yes over it, not Naval: into the water", At(scene.Exit(), 1920, 1664, 0));
		// Where it may stay: the victim's own cell is water, the victim
		// on the ground.
		world.At(7, 6).Land = LandType::Clear;
		scene.Victim.Height = 0;
		world.At(7, 7).Land = LandType::Water;
		Check("delta6 =yes, the victim's cell water: may stay", scene.Parasite->CanExistOnVictimCell());
		ini.WriteString("W23UDRONE", "Parasite.AllowWaterExit", "no");
		read(Library::Id::Delta6);
		scene.DroneType.Naval = true;
		Check("delta6 =no, Naval, the victim's cell water: may not", !scene.Parasite->CanExistOnVictimCell());
		read(Library::Id::Delta5);
		Check("delta5: Naval, may", scene.Parasite->CanExistOnVictimCell());
		Library::Clear();
		world.At(7, 7).Land = LandType::Clear;
		world.At(7, 6).Land = LandType::Clear;
	}
	// Quirk: a vehicle in the cell beside makes the infantry spot zero,
	// which a vehicle owner turns into cell (0, 0)'s centre.
	{
		Scene scene;
		scene.Lift();
		world.At(7, 6).OccupationFlags = 0x20;
		Check("beside occupied: cell (0, 0)'s centre", At(scene.Exit(), 128, 128, 0));
		world.At(7, 6).OccupationFlags = 0;
	}
	// Bridges beside: the victim on a bridge, a bridge cell raises the
	// owner and marks it; a cell without the flag clears OnBridge.
	{
		Scene scene;
		scene.Lift();
		scene.Victim.OnBridge = true;
		world.At(7, 6).Flags = 0x100;
		Check("on a bridge, beside a bridge: raised and marked", At(scene.Exit(), 1920, 1664, 416)
			&& scene.Owner.OnBridge);
		world.At(7, 6).Flags = 0;
		Check("on a bridge, beside no bridge: as it is, cleared", At(scene.Exit(), 1920, 1664, 0)
			&& !scene.Owner.OnBridge);
		// Off a bridge: a bridge cell beside raises the owner only when its
		// spot lies below the victim's cell.
		scene.Victim.OnBridge = false;
		world.At(7, 6).Flags = 0x100;
		world.At(7, 7).Level = 1;
		Check("off a bridge, the bridge below: raised and marked", At(scene.Exit(), 1920, 1664, 416)
			&& scene.Owner.OnBridge);
		world.At(7, 7).Level = 0;
		Check("off a bridge, the bridge level: as it is, cleared", At(scene.Exit(), 1920, 1664, 0)
			&& !scene.Owner.OnBridge);
		world.At(7, 6).Level = 1;
		world.At(7, 7).Level = 1;
		Check("both a level up: 104, cleared", At(scene.Exit(), 1920, 1664, 104) && !scene.Owner.OnBridge);
		world.At(7, 6).Level = 0;
		world.At(7, 7).Level = 0;
		world.At(7, 6).Flags = 0;
	}
}

// VERIFIES 0x62A260
void TestPointerExpired()
{
	Fresh();
	FakeAnim grapple;
	FakeFoot stranger(AbstractType::Unit);

	// Outside a started scenario the victim is only forgotten.
	{
		Scene scene;
		scene.Parasite->GrappleAnim = &grapple;
		scene.Parasite->PointerExpired(&stranger, true);
		Check("a stranger: nothing", scene.Parasite->Owner == &scene.Owner && scene.Parasite->Victim == &scene.Victim
			&& scene.Parasite->GrappleAnim == &grapple && !scene.Parasite->GrappleAnimGotInvalid);
		scene.Parasite->PointerExpired(&grapple, false);
		Check("the grapple: forgotten and marked", scene.Parasite->GrappleAnim == nullptr
			&& scene.Parasite->GrappleAnimGotInvalid && scene.Parasite->Victim == &scene.Victim);
		scene.Parasite->PointerExpired(&scene.Victim, false);
		Check("the victim, not started: forgotten only", scene.Parasite->Victim == nullptr
			&& scene.Victim.ParasiteEatingMe == &scene.Owner && scene.Owner.UnInits == 0 && scene.Owner.Unlimbos == 0
			&& scene.Owner.Health == 120);
		scene.Parasite->PointerExpired(&scene.Owner, false);
		Check("the owner: forgotten", scene.Parasite->Owner == nullptr && scene.Owner.UnInits == 0);
	}
	// Quirk: a null object matches a missing grapple animation.
	{
		Scene scene;
		scene.Parasite->PointerExpired(nullptr, false);
		Check("null, no grapple: marked", scene.Parasite->GrappleAnimGotInvalid && scene.Parasite->Victim == &scene.Victim
			&& scene.Owner.UnInits == 0);
	}

	Game::ScenarioStarted = true;
	// Still suppressed (50 frames from now) and not iron-curtained: the
	// owner dies with the victim, which lets go.
	{
		Scene scene;
		scene.Parasite->SuppressionTimer.StartTime = 100;
		scene.Parasite->PointerExpired(&scene.Victim, false);
		Check("suppressed: the owner goes, nothing more", scene.Owner.UnInits == 1 && scene.Owner.Health == 120
			&& scene.Owner.Unlimbos == 0 && scene.Parasite->Victim == nullptr && scene.Victim.ParasiteEatingMe == nullptr);
	}
	// Iron-curtained, the owner comes out all the same.
	{
		Scene scene;
		scene.Parasite->SuppressionTimer.StartTime = 100;
		scene.Owner.IronCurtainTimer.StartTime = 100;
		scene.Owner.IronCurtainTimer.TimeLeft = 20;
		scene.Parasite->PointerExpired(&scene.Victim, false);
		Check("suppressed, curtained: out", scene.Owner.Unlimbos == 1 && scene.Owner.UnInits == 0);
	}
	// Quirk: the time left is tested as above 0, so a timer never started
	// with time below 0 counts as over (ExitUnit would count it running).
	{
		Scene scene;
		scene.Parasite->SuppressionTimer.StartTime = -1;
		scene.Parasite->SuppressionTimer.TimeLeft = -5;
		scene.Parasite->PointerExpired(&scene.Victim, false);
		Check("negative time: out", scene.Owner.Unlimbos == 1 && scene.Owner.UnInits == 0);
	}
	// The way out: on the victim's cell, facing as the victim, with
	// ScenarioInit raised; then idle, its targets dropped, its sight
	// updated and the shroud pictures around it recomputed from spread 2 to
	// 8 (LastSightRange 5, less and plus 3); every cell starts at 100,
	// which no computation gives. The victim keeps ParasiteEatingMe.
	{
		Scene scene(0x2100);
		for (int y = 0; y < World::Side; ++y) {
			for (int x = 0; x < World::Side; ++x) {
				world.At(x, y).Visibility = 100;
				world.At(x, y).VisibilityChanged = false;
			}
		}
		scene.Owner.Location = CoordStruct{1920, 1920, 0};
		scene.Owner.LastSightRange = 5;
		scene.Owner.ArchiveTarget = &scene.Victim;
		scene.Owner.LastTargetSet = &scene.Victim;
		scene.Parasite->PointerExpired(&scene.Victim, false);
		Check("out: placed, facing 33, ScenarioInit raised meanwhile", scene.Owner.Unlimbos == 1
			&& At(scene.Owner.LastUnlimboCoords, 1920, 1920, 0) && scene.Owner.LastUnlimboFacing == static_cast<DirType>(33)
			&& scene.Owner.InitDuringUnlimbo == 1 && Unsorted::ScenarioInit == 0);
		Check("out: alive, not reselected", scene.Owner.Health == 120 && scene.Owner.UnInits == 0 && scene.Owner.Selects == 0);
		Check("out: targets dropped", scene.Owner.ArchiveTarget == nullptr && scene.Owner.TargetsSet == 1
			&& scene.Owner.LastTargetSet == nullptr && scene.Owner.DestinationsSet == 1
			&& scene.Owner.LastDestinationSet == nullptr);
		Check("out: idle (false, true), a look around with zeros", scene.Owner.EnterIdles == 1
			&& !scene.Owner.LastEnterIdleInitial && scene.Owner.LastEnterIdleUnused && scene.Owner.Sights == 1
			&& scene.Owner.SightZero);
		Check("out: spread 2 to 8 recomputed", world.At(7, 7).Visibility == 100 && world.At(7, 8).Visibility == 100
			&& world.At(7, 11).Visibility != 100 && world.At(7, 11).VisibilityChanged
			&& world.At(13, 7).Visibility != 100);
		Check("out: the victim forgotten, its ParasiteEatingMe kept", scene.Parasite->Victim == nullptr
			&& scene.Victim.ParasiteEatingMe == &scene.Owner && scene.Victim.ParalysisTimer.TimeLeft == 77);
		Check("out: no weapon asked, no paralysis", scene.Owner.WeaponAsks == 0 && scene.Owner.ParalysisTimer.TimeLeft == 0);
	}
	// The player's drone is reselected; with a mega mission the targets
	// stay.
	{
		Scene scene;
		scene.Owner.ShouldBeReselectOnUnlimbo = true;
		HouseClass::CurrentPlayer = &scene.House;
		scene.House.IsHumanPlayer = true;
		scene.Owner.MegaMission = Mission::Attack;
		scene.Owner.ArchiveTarget = &scene.Victim;
		scene.Parasite->PointerExpired(&scene.Victim, false);
		Check("out, the player's: reselected once", !scene.Owner.ShouldBeReselectOnUnlimbo && scene.Owner.Selects == 1);
		Check("out, mega mission: targets kept, still idles", scene.Owner.ArchiveTarget == &scene.Victim
			&& scene.Owner.TargetsSet == 0 && scene.Owner.DestinationsSet == 0 && scene.Owner.EnterIdles == 1);
		HouseClass::CurrentPlayer = nullptr;
	}
	// Unlimbo refuses: the owner dies (health 0), ScenarioInit restored.
	{
		Scene scene;
		scene.Owner.UnlimboResult = false;
		scene.Parasite->PointerExpired(&scene.Victim, false);
		Check("refused: the owner dies", scene.Owner.Unlimbos == 1 && scene.Owner.Health == 0 && scene.Owner.UnInits == 1
			&& scene.Owner.EnterIdles == 0 && scene.Parasite->Victim == nullptr && Unsorted::ScenarioInit == 0);
	}
	// Nowhere to go (in the air beside water): never tried, the owner dies.
	{
		Scene scene;
		scene.Lift();
		world.At(7, 6).Land = LandType::Water;
		scene.Parasite->PointerExpired(&scene.Victim, false);
		Check("nowhere: not tried, the owner dies", scene.Owner.Unlimbos == 0 && scene.Owner.Health == 0
			&& scene.Owner.UnInits == 1 && scene.Parasite->Victim == nullptr && Unsorted::ScenarioInit == 0);
		world.At(7, 6).Land = LandType::Clear;
	}
	// Quirk: a null object for a parasite without a victim kills the owner
	// in a running game.
	{
		Scene scene;
		scene.Parasite->Victim = nullptr;
		scene.Parasite->PointerExpired(nullptr, false);
		Check("null, no victim: the owner dies", scene.Owner.Health == 0 && scene.Owner.UnInits == 1
			&& scene.Owner.Unlimbos == 0 && !scene.Parasite->GrappleAnimGotInvalid);
	}
	Game::ScenarioStarted = false;
}

AnimTypeClass * MakeType(char const * id)
{
	AnimTypeClass * const type = new AnimTypeClass; // never deleted
	std::strcpy(type->ID, id);
	type->End = 10;
	type->LoopEnd = 8;
	type->LoopCount = 1;
	type->Rate = 3;
	return type;
}

// VERIFIES 0x629FD0
void TestUpdate()
{
	Fresh();
	Game::IsActive = true;
	Unsorted::ScenarioInit = 1;
	world.Rules.DefaultSparkSystem = W27c2::SystemType();

	// No victim: nothing, not even the weapon.
	{
		Scene scene;
		scene.Parasite->Victim = nullptr;
		scene.Parasite->Update();
		Check("no victim: nothing", scene.Owner.WeaponAsks == 0 && scene.Untouched()
			&& scene.Parasite->DamageDeliveryTimer.TimeLeft == 0);
	}
	// The timer running: the weapon is asked for, nothing else.
	{
		Scene scene;
		scene.Parasite->DamageDeliveryTimer.StartTime = 90;
		scene.Parasite->DamageDeliveryTimer.TimeLeft = 30;
		scene.Parasite->Update();
		Check("waiting: weapon 0 asked, nothing done", scene.Owner.WeaponAsks == 1 && scene.Owner.LastWeaponIndex == 0
			&& scene.Untouched() && scene.Parasite->DamageDeliveryTimer.StartTime == 90 && scene.Made() == 0
			&& scene.Sparks(0));
	}
	// An infantry victim takes its whole health, defenses ignored.
	{
		Scene scene(0, AbstractType::Unit, AbstractType::Infantry);
		scene.Parasite->Update();
		Check("infantry: the timer again with ROF", scene.Parasite->DamageDeliveryTimer.StartTime == 100
			&& scene.Parasite->DamageDeliveryTimer.TimeLeft == 30);
		Check("infantry: paralyzed 45", scene.Victim.ParalysisTimer.StartTime == 100
			&& scene.Victim.ParalysisTimer.TimeLeft == 45);
		Check("infantry: 90 damage (its health), ignoring defenses", scene.Victim.DamagesReceived == 1
			&& scene.Victim.LastDamage == 90 && scene.Victim.LastDamageDistance == 0
			&& scene.Victim.LastDamageWarhead == &scene.Owner.Head && scene.Victim.LastDamageAttacker == &scene.Owner
			&& scene.Victim.LastDamageIgnoredDefenses && scene.Victim.LastDamagePreventedEscape
			&& scene.Victim.LastDamageHouse == nullptr);
		Check("infantry: no rock, no draw, no sparks", scene.Victim.Rocks == 0 && scene.Made() == 0 && scene.Sparks(0));
	}
	// A vehicle: rocked across its facing and the weapon's damage; the
	// weapon without muzzle animations.
	{
		Scene scene(0x5FFF);
		int const draw = scene.Random.RandomRanged(0, 1);
		scene.Parasite->Update();
		Check("vehicle: paralyzed, the timer again", scene.Victim.ParalysisTimer.TimeLeft == 45
			&& scene.Parasite->DamageDeliveryTimer.StartTime == 100 && scene.Parasite->DamageDeliveryTimer.TimeLeft == 30);
		Check("vehicle: rocked 1.5 from across its facing", scene.Victim.Rocks == 1
			&& (draw != 0 ? At(scene.Victim.LastRockFrom, 1918, 1921, 0) : At(scene.Victim.LastRockFrom, 1921, 1918, 0))
			&& scene.Victim.LastRockForce == 1.5f && !scene.Victim.LastRockUnknown);
		Check("vehicle: 25 damage, defenses count", scene.Victim.DamagesReceived == 1 && scene.Victim.LastDamage == 25
			&& scene.Victim.LastDamageWarhead == &scene.Owner.Head && scene.Victim.LastDamageAttacker == &scene.Owner
			&& !scene.Victim.LastDamageIgnoredDefenses && scene.Victim.LastDamagePreventedEscape);
		Check("vehicle: one draw, no animation", scene.Made() == 0
			&& ScenarioClass::Instance->Random.Next1 == scene.Random.Next1
			&& ScenarioClass::Instance->Random.Next2 == scene.Random.Next2);
		Check("vehicle: a spark system of DefaultSparkSystem at the victim", scene.Sparks(1)
			&& At(ParticleSystemClass::Array.Items[scene.Systems]->Location, 1920, 1920, 0));
	}
	// The other side and the muzzle animation for direction 3.
	{
		AnimTypeClass * const muzzle = MakeType("MUZZLE3");
		AnimTypeClass * listed[8] = {nullptr, nullptr, nullptr, muzzle, nullptr, nullptr, nullptr, nullptr};
		Scene scene(0x5FFF);
		LentNodes<AnimTypeClass *> lent(scene.Owner.Gun.Anim);
		scene.Owner.Gun.Anim.Items = listed;
		scene.Owner.Gun.Anim.Count = 8;
		scene.Owner.Gun.Anim.Capacity = 8;
		int const draw = scene.Random.RandomRanged(0, 1);
		scene.Parasite->Update();
		Check("muzzle: one animation of direction 3's type at the victim", scene.Made() == 1
			&& AnimClass::Array.Items[scene.Anims]->Type == muzzle
			&& At(AnimClass::Array.Items[scene.Anims]->Location, 1920, 1920, 0));
		Check("muzzle: rocked by the draw", scene.Victim.Rocks == 1
			&& (draw != 0 ? At(scene.Victim.LastRockFrom, 1918, 1921, 0) : At(scene.Victim.LastRockFrom, 1921, 1918, 0)));
		// A list without an animation for the direction makes none.
		listed[3] = nullptr;
		listed[2] = muzzle;
		scene.Parasite->DamageDeliveryTimer.TimeLeft = 0;
		scene.Parasite->Update();
		Check("muzzle, none for direction 3: none made", scene.Made() == 1 && scene.Victim.Rocks == 2);
		Check("muzzle: a spark system each time", scene.Sparks(2));
	}
	// Both sides come up over a few frames.
	{
		bool plus = false;
		bool minus = false;
		for (int i = 0; i < 8; ++i) {
			Scene scene(0x5FFF);
			scene.Parasite->Update();
			plus = plus || At(scene.Victim.LastRockFrom, 1921, 1918, 0);
			minus = minus || At(scene.Victim.LastRockFrom, 1918, 1921, 0);
		}
		Check("both sides of the rock seen", plus && minus);
	}
	// A Naval and Organic owner (a squid) runs UpdateSquid instead: here
	// on land it lets go (ExitUnit: out on the victim's cell, its own
	// paralysis 0) without the damage step.
	{
		Scene scene;
		scene.DroneType.Naval = true;
		scene.DroneType.Organic = true;
		scene.Parasite->Update();
		Check("squid: UpdateSquid's way out", scene.Owner.Unlimbos == 1 && scene.Parasite->Victim == nullptr
			&& scene.Owner.ParalysisTimer.StartTime == 100 && scene.Owner.ParalysisTimer.TimeLeft == 0);
		Check("squid: no damage step", scene.Victim.DamagesReceived == 0 && scene.Victim.Rocks == 0
			&& scene.Parasite->DamageDeliveryTimer.TimeLeft == 0 && scene.Sparks(0));
	}
	// Naval only, or Organic only: the plain step.
	{
		Scene naval(0x5FFF);
		naval.DroneType.Naval = true;
		naval.Parasite->Update();
		Scene organic(0x5FFF);
		organic.DroneType.Organic = true;
		organic.Parasite->Update();
		Check("Naval or Organic alone: damage", naval.Victim.DamagesReceived == 1 && organic.Victim.DamagesReceived == 1
			&& naval.Owner.Unlimbos == 0 && organic.Owner.Unlimbos == 0);
	}
	// LIBRARY Delta6 (Phobos 0.5): Parasite.ParticleSystem= another system,
	// Parasite.DisableParticleSystem=yes none, Parasite.CullingTarget=units
	// a vehicle dealt its whole health and a soldier the weapon's damage.
	{
		ParticleSystemTypeClass * const other = W27c2::SystemType(); // kept
		std::strcpy(other->ID, "D6PSPARK");
		ParticleSystemTypeClass::Array.AddItem(other);
		CCINIClass ini;
		ini.WriteString("D6PARAWH", "Parasite.ParticleSystem", "D6PSPARK");
		auto read = [&](Scene & scene) {
			std::strcpy(scene.Owner.Head.ID, "D6PARAWH");
			Library::Clear();
			Library::Select(Library::Id::Delta6);
			Library::Read_General(&ini);
			Library::Read_Warhead_Type(&scene.Owner.Head, &ini);
		};
		{
			Scene scene(0x5FFF);
			read(scene);
			scene.Parasite->Update();
			Check("delta6 Parasite.ParticleSystem=: that system in place of the sparks",
				W27c2::MadeSystems(scene.Systems, 1, other, nullptr, nullptr, nullptr));
		}
		ini.WriteString("CombatDamage", "Parasite.DisableParticleSystem", "yes");
		{
			Scene scene(0x5FFF);
			read(scene);
			scene.Parasite->Update();
			Check("delta6 [CombatDamage] Parasite.DisableParticleSystem=yes: none, the bite all the same",
				scene.Sparks(0) && scene.Victim.DamagesReceived == 1 && scene.Victim.LastDamage == 25);
		}
		ini.WriteString("D6PARAWH", "Parasite.DisableParticleSystem", "no");
		ini.WriteString("D6PARAWH", "Parasite.CullingTarget", "units");
		{
			Scene scene(0x5FFF);
			read(scene);
			scene.Parasite->Update();
			Check("delta6 the warhead's DisableParticleSystem=no: its system again",
				W27c2::MadeSystems(scene.Systems, 0, other, nullptr, nullptr, nullptr));
			Check("delta6 CullingTarget=units: a vehicle dealt its whole health, no rock",
				scene.Victim.DamagesReceived == 1 && scene.Victim.LastDamage == 90
				&& scene.Victim.LastDamageIgnoredDefenses && scene.Victim.Rocks == 0);
		}
		{
			Scene scene(0, AbstractType::Unit, AbstractType::Infantry);
			read(scene);
			scene.Parasite->Update();
			Check("delta6 CullingTarget=units: a soldier the weapon's damage",
				scene.Victim.DamagesReceived == 1 && scene.Victim.LastDamage == 25
				&& !scene.Victim.LastDamageIgnoredDefenses);
		}
		Library::Clear();
		ParticleSystemTypeClass::Array.RemoveItem(ParticleSystemTypeClass::Array.FindItemIndex(other));
	}
	world.Rules.DefaultSparkSystem = nullptr;
	Game::IsActive = false;
	Unsorted::ScenarioInit = 0;
}

} // namespace

int main()
{
	static World theWorld;
	worldPointer = &theWorld;
	int const parasites = ParasiteClass::Array.Count;
	TestExitCoords();
	TestPointerExpired();
	TestUpdate();
	Check("every parasite gone again", ParasiteClass::Array.Count == parasites);
	MapClass::Instance.MovementZones[2] = nullptr;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
