// VERIFIES 0x4690B0
// The projectile goes off (wave 14b, lower range): the special warheads of
// BulletClass::Detonate that the wave 14a test leaves out (mind control,
// electric assault, the parasite and the temporal weapon) and the screen
// shake words it now writes into the map, on the wave 10a world.
//
// Expected values by hand from the disassembly: each warhead flag calls one
// converted callee (CaptureManagerClass::CaptureUnit 0x471D40,
// BuildingClass::ListOverpowerer 0x452820, ParasiteClass::TryInfect
// 0x62A980, TemporalClass::Fire 0x71AF20), so the test checks what those
// leave behind; a shake is RandomRanged(lo, hi) of the global generator
// stored at +0x04 / +0x08 of the map. The bullet does no damage (Health 0),
// so MapClass::DamageArea answers Missed at once.
#include "w12n_common.h"
#include "w12a_typerules.h"
#include "w24l_standinlocomotor.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "bullet/bulletclass.h"
#include "bullettype/bullettypeclass.h"
#include "capture/capturemanagerclass.h"
#include "house/houseclass.h"
#include "infantry/infantryclass.h"
#include "ini/cciniclass.h"
#include "library/library.h"
#include "lighting/lightsourceclass.h"
#include "map/mapclass.h"
#include "parasite/parasiteclass.h"
#include "platform/com.h"
#include "runtime/randomizer.h"
#include "session/sessionclass.h"
#include "temporal/temporalclass.h"
#include "types/warheadtypeclass.h"
#include "types/weapontypeclass.h"
#include "unittype/unittypeclass.h"

#include <cstring>

using namespace W12n;

namespace {

World * world = nullptr;

BulletTypeClass * shell = nullptr;
WarheadTypeClass * plain = nullptr;
WeaponTypeClass * gun = nullptr;
HouseClass * friendly = nullptr;
HouseClass * hostile = nullptr;

// A harmless bullet of the plain type at `where`, alive, on the map.
void Ready(TypedFakeBullet & bullet, CoordStruct const & where)
{
	Place(bullet, where);
	bullet.Height = where.Z;
	bullet.Health = 0;
	bullet.Type = shell;
	bullet.WH = plain;
	bullet.WeaponType = gun;
}

// A techno of `house` at `where`, on the map.
void Stand(TechnoClass & techno, HouseClass * house, CoordStruct const & where)
{
	Place(techno, where);
	techno.Owner = house;
}

void TestShakeWords()
{
	world->Reset();
	WarheadTypeClass & warhead = *new WarheadTypeClass;
	warhead.ShakeXlo = 2;
	warhead.ShakeXhi = 6;
	warhead.ShakeYlo = 1;
	warhead.ShakeYhi = 3;
	TypedFakeBullet bullet;
	Ready(bullet, Centre(5, 5));
	bullet.WH = &warhead;
	MapClass::Instance.ScreenShakeX = -7;
	MapClass::Instance.ScreenShakeY = -7;
	Randomizer expected = Randomizer::Global;
	int const x = expected.RandomRanged(2, 6);
	int const y = expected.RandomRanged(1, 3);
	bullet.Detonate(bullet.Location);
	Check("shake: X drawn into +0x04", MapClass::Instance.ScreenShakeX == x && x >= 2 && x <= 6);
	Check("shake: Y drawn into +0x08", MapClass::Instance.ScreenShakeY == y && y >= 1 && y <= 3);
	// No shake: the words are left as they are.
	warhead.ShakeXlo = warhead.ShakeXhi = 0;
	warhead.ShakeYlo = warhead.ShakeYhi = 0;
	MapClass::Instance.ScreenShakeX = 11;
	MapClass::Instance.ScreenShakeY = 12;
	bullet.Detonate(bullet.Location);
	Check("no shake: the words kept", MapClass::Instance.ScreenShakeX == 11 && MapClass::Instance.ScreenShakeY == 12);

	// LIBRARY Delta6 RA2MD.INI [Phobos] HideShakeEffects= (Phobos 0.5).
	warhead.ShakeXlo = 2;
	warhead.ShakeXhi = 6;
	warhead.ShakeYlo = 1;
	warhead.ShakeYhi = 3;
	CCINIClass::INI_RA2MD.WriteBool("Phobos", "HideShakeEffects", true);
	CCINIClass rules;
	auto shaken = [&](Library::Id id) {
		Library::Clear();
		Library::Select(id);
		Library::Read_General(&rules);
		MapClass::Instance.ScreenShakeX = 11;
		MapClass::Instance.ScreenShakeY = 12;
		bullet.Detonate(bullet.Location);
		return MapClass::Instance.ScreenShakeX != 11 && MapClass::Instance.ScreenShakeY != 12;
	};
	Check("delta5 HideShakeEffects=yes: shaken", shaken(Library::Id::Delta5));
	Check("delta6 HideShakeEffects=yes: the words kept", !shaken(Library::Id::Delta6)
		&& MapClass::Instance.ScreenShakeX == 11 && MapClass::Instance.ScreenShakeY == 12);
	CCINIClass::INI_RA2MD.WriteBool("Phobos", "HideShakeEffects", false);
	Check("delta6 HideShakeEffects=no: shaken", shaken(Library::Id::Delta6));
	Library::Clear();
	MapClass::Instance.ScreenShakeX = 0;
	MapClass::Instance.ScreenShakeY = 0;
}

// The controller's warhead: CaptureUnit takes the target to the firer's
// house; a target of the firer's own house is refused (CanCapture). The
// target's house is a human's, so DecideUnitFate leaves it alone.
void TestMindControl()
{
	world->Reset();
	int const anims = AnimClass::Array.Count;
	int const destroyed = DestroyedObjects.Count;
	WarheadTypeClass & psi = *new WarheadTypeClass;
	psi.MindControl = true;
	AnimTypeClass ringType;
	std::strcpy(ringType.ID, "MINDRING");
	ringType.End = 10;
	ringType.LoopEnd = 8;
	ringType.Rate = 1;
	world->Rules.ControlledAnimationType = &ringType;
	world->Rules.YuriMindControlSound = -1;
	UnitTypeClass type;
	type.MindClearedSound = -1;
	type.MindControlRingOffset = 100;

	FakeTechno yuri(AbstractType::Infantry);
	Stand(yuri, friendly, Centre(4, 4));
	yuri.TypePtr = &type;
	FakeTechno victim(AbstractType::Infantry);
	Stand(victim, hostile, Centre(6, 6));
	victim.TypePtr = &type;
	victim.SetOwningHouseResult = true;
	TypedFakeBullet bullet;
	Ready(bullet, Centre(6, 6));
	bullet.WH = &psi;
	bullet.Owner = &yuri;
	bullet.Target = &victim;
	bool const wasHuman = hostile->IsHumanPlayer;
	hostile->IsHumanPlayer = true;

	bullet.Detonate(bullet.Location);
	Check("mind control: no capture manager, nothing", victim.MindControlledBy == nullptr
		&& victim.OwningHousesSet == 0);

	CaptureManagerClass manager;
	manager.Owner = &yuri;
	manager.MaxControlNodes = 3;
	yuri.CaptureManager = &manager;
	victim.Owner = friendly;
	bullet.Detonate(bullet.Location);
	Check("mind control: the firer's own house, refused", manager.ControlNodes.Count == 0
		&& victim.MindControlledBy == nullptr && victim.OwningHousesSet == 0);

	victim.Owner = hostile;
	bullet.Detonate(bullet.Location);
	Check("mind control: taken", manager.ControlNodes.Count == 1 && manager.ControlNodes.Items[0]->Unit == &victim
		&& manager.ControlNodes.Items[0]->OriginalOwner == hostile);
	Check("mind control: to the firer's house, controlled by the firer", victim.LastOwningHouseSet == friendly
		&& victim.MindControlledBy == &yuri);
	Check("mind control: the ring over it", victim.MindControlRingAnim != nullptr
		&& victim.MindControlRingAnim->Type == &ringType);

	for (int i = manager.ControlNodes.Count - 1; i >= 0; --i) {
		delete manager.ControlNodes.Items[i];
	}
	manager.ControlNodes.Count = 0;
	yuri.CaptureManager = nullptr;
	victim.MindControlRingAnim = nullptr;
	victim.MindControlledBy = nullptr;
	DropAnims(anims, destroyed);
	world->Rules.ControlledAnimationType = nullptr;
	hostile->IsHumanPlayer = wasHuman;
}

// Electric assault: infantry firing on a building is listed among its
// overpowerers (once, at the end); any other firer or target, nothing.
void TestElectricAssault()
{
	world->Reset();
	WarheadTypeClass & shock = *new WarheadTypeClass;
	shock.ElectricAssault = true;
	FakeBuilding & plant = *new FakeBuilding; // never deleted, as the other building tests
	Stand(plant, hostile, Centre(6, 6));
	FakeInfantry trooper;
	Stand(trooper, friendly, Centre(4, 4));
	FakeTechno tank(AbstractType::Unit);
	Stand(tank, friendly, Centre(4, 5));
	FakeTechno notBuilding(AbstractType::Unit);
	Stand(notBuilding, hostile, Centre(6, 7));
	TypedFakeBullet bullet;
	Ready(bullet, Centre(6, 6));
	bullet.WH = &shock;
	bullet.Target = &plant;

	bullet.Detonate(bullet.Location);
	Check("electric assault: no firer, nothing", plant.Overpowerers.Count == 0);
	bullet.Owner = &tank;
	bullet.Detonate(bullet.Location);
	Check("electric assault: a vehicle firing, nothing", plant.Overpowerers.Count == 0);
	bullet.Owner = &trooper;
	bullet.Detonate(bullet.Location);
	Check("electric assault: the infantry listed", plant.Overpowerers.Count == 1
		&& plant.Overpowerers.Items[0] == &trooper);
	bullet.Detonate(bullet.Location);
	Check("electric assault: listed once", plant.Overpowerers.Count == 1);
	bullet.Target = &notBuilding;
	bullet.Detonate(bullet.Location);
	Check("electric assault: not a building, nothing", plant.Overpowerers.Count == 1);
	plant.Overpowerers.Clear();
	Retire(plant);
	trooper.Owner = nullptr;
}

// The parasite: the firer's parasite infects a foot it can (alive, on the
// map, Parasiteable, unbunkered): the victim's ParasiteEatingMe is the
// firer and the parasite's Victim the victim.
void TestParasite()
{
	world->Reset();
	WarheadTypeClass & bite = *new WarheadTypeClass;
	bite.Parasite = true;
	UnitTypeClass droneType;
	UnitTypeClass preyType;
	preyType.Parasiteable = true;
	FakeFoot drone(AbstractType::Unit);
	Stand(drone, friendly, Centre(4, 4));
	drone.TypePtr = &droneType;
	FakeFoot prey(AbstractType::Unit);
	Stand(prey, hostile, Centre(6, 6));
	prey.TypePtr = &preyType;
	prey.Health = 50;
	prey.IsAlive = true;
	prey.InLimbo = false;
	ParasiteClass * const parasite = new ParasiteClass(&drone);
	drone.ParasiteImUsing = parasite;
	TypedFakeBullet bullet;
	Ready(bullet, Centre(6, 6));
	bullet.WH = &bite;
	bullet.Target = &prey;

	bullet.Detonate(bullet.Location);
	Check("parasite: no firer, nothing", parasite->Victim == nullptr && prey.ParasiteEatingMe == nullptr);
	bullet.Owner = &drone;
	Unsorted::CurrentFrame = 321;
	bullet.Detonate(bullet.Location);
	Check("parasite: in", parasite->Victim == &prey && prey.ParasiteEatingMe == &drone);
	Check("parasite: the delivery timer started now", parasite->DamageDeliveryTimer.StartTime == 321
		&& parasite->DamageDeliveryTimer.TimeLeft == 0);

	parasite->Victim = nullptr;
	prey.ParasiteEatingMe = nullptr;
	drone.ParasiteImUsing = nullptr;
	delete parasite;
}

// A foot above the ground (another layer) is not warped.
struct Flier : FakeFoot
{
	using FakeFoot::FakeFoot;
	Layer InWhichLayer() const override { return Layer::Air; }
};

// The temporal weapon warps a foot on the ground or any other techno; a
// unit in a bunker gives way to the bunker, which the firer aims at.
void TestTemporal()
{
	world->Reset();
	WarheadTypeClass & warp = *new WarheadTypeClass;
	warp.Temporal = true;
	UnitTypeClass warpable;
	warpable.Warpable = true;
	warpable.Strength = 120;
	FakeTechno chrono(AbstractType::Infantry);
	Stand(chrono, friendly, Centre(4, 4));
	TemporalClass * const weapon = new TemporalClass(&chrono);
	chrono.TemporalImUsing = weapon;
	FakeFoot walker(AbstractType::Infantry);
	Stand(walker, hostile, Centre(6, 6));
	walker.TypePtr = &warpable;
	Flier flier(AbstractType::Infantry);
	Stand(flier, hostile, Centre(6, 6));
	flier.TypePtr = &warpable;
	LentLocomotor lent(walker, flier); // the detonation asks their layers
	TypedFakeBullet bullet;
	Ready(bullet, Centre(6, 6));
	bullet.WH = &warp;
	bullet.Target = &walker;

	bullet.Detonate(bullet.Location);
	Check("temporal: no firer, nothing", weapon->Target == nullptr && walker.TemporalTargetingMe == nullptr);
	bullet.Owner = &chrono;
	bullet.Target = &flier;
	bullet.Detonate(bullet.Location);
	Check("temporal: a foot in the air, nothing", weapon->Target == nullptr && flier.TemporalTargetingMe == nullptr);
	bullet.Target = &walker;
	bullet.Detonate(bullet.Location);
	Check("temporal: the foot on the ground warped", weapon->Target == &walker && walker.TemporalTargetingMe == weapon);
	Check("temporal: Strength * 10 to go", weapon->WarpRemaining == 1200);
	walker.TemporalTargetingMe = nullptr;
	weapon->Target = nullptr;

	// A unit in a bunker: the bunker is warped, the firer aims at it.
	FakeTechno tank(AbstractType::Unit);
	Stand(tank, hostile, Centre(6, 6));
	tank.TypePtr = &warpable;
	BuildingTypeClass bunkerType;
	bunkerType.Warpable = true;
	bunkerType.Strength = 40;
	bunkerType.Insignificant = true; // no BuildingUnderAttack for the bunker
	FakeBuilding & bunker = *new FakeBuilding; // never deleted, as the other building tests
	Stand(bunker, hostile, Centre(6, 6));
	bunker.Type = &bunkerType;
	bunker.HasPower = true;
	hostile->RecheckPower = false;
	tank.BunkerLinkedItem = &bunker;
	bullet.Target = &tank;
	bullet.Detonate(bullet.Location);
	Check("temporal: the bunker warped instead", weapon->Target == &bunker && bunker.TemporalTargetingMe == weapon
		&& tank.TemporalTargetingMe == nullptr && weapon->WarpRemaining == 400);
	Check("temporal: the bunker switched off", !bunker.HasPower && hostile->RecheckPower);
	Check("temporal: the firer aims at the bunker", chrono.LastTargetSet == &bunker);
	bunker.TemporalTargetingMe = nullptr;
	bunker.BeingWarpedOut = false;
	weapon->Target = nullptr;
	tank.BunkerLinkedItem = nullptr;
	Retire(bunker);

	chrono.TemporalImUsing = nullptr;
	delete weapon;
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	static World theWorld;
	world = &theWorld;
	LightSourceClass::LightingEnabled = false;
	Platform_ClearComClasses();
	SessionClass::Instance.GameMode = 0;
	shell = new BulletTypeClass;
	plain = new WarheadTypeClass;
	gun = new WeaponTypeClass;
	gun->Projectile = new BulletTypeClass;
	friendly = new HouseClass;
	friendly->ArrayIndex = 1;
	friendly->Allies = 0;
	hostile = new HouseClass;
	hostile->ArrayIndex = 2;
	hostile->Allies = 0;
	TestShakeWords();
	TestMindControl();
	TestElectricAssault();
	TestParasite();
	TestTemporal();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
