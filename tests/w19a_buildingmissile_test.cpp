// A building's missile mission (wave 19a, foundation): BuildingClass::
// Mission_Missile for a nuclear silo through its five statuses, the launch
// of a building that only has a superweapon to fire, and an EMP cannon
// through its four; the pitch a building aims with (vtable slot 178:
// BuildingClass 0x43E940 for a laser and the EMP cannon, TechnoClass
// 0x6FDA00 otherwise).
//
// Expected values by hand from the disassembly, on the wave 10a world,
// except where a line says "oracle": there the arc is the converted
// Ballistics::FindDirection (pinned in w13a_fire) or the game's table
// functions (Math::sqrt, asin, sin, cos) on inputs the test chose, and the
// line checks which inputs reach it. The real-math values a check is near
// come from a Python model (math.asin, and a round-toward-zero model of the
// x87 for the 45-degree pitch 0x1FFF). The building's firing point (slot
// 44), muzzle (slot 192), render coordinates (slot 43), weapon (slot 254),
// turret (slot 255), body angle (slot 314) and, where a line says so, its
// pitch (slot 178) are scripted; its mission queue and Fire are recorders.
// Projectiles come from a recorded class factory and record their launch.
// The animations are real; outside an active game they stay in limbo, so
// where they are put is not checked. Not exercised: the sounds (no audio
// here; the draw for one is checked).
// VERIFIES 0x44C980
// VERIFIES 0x43E940
// VERIFIES 0x6FDA00
#include "w12n_common.h"
#include "ini/cciniclass.h"
#include "library/alpha2.h"
#include "library/library.h"
#include "w12a_typerules.h"

#include "building/buildingclass.h"
#include "bullet/bulletclass.h"
#include "bullettype/bullettypeclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "map/mapclass.h"
#include "mission/missioncontrolclass.h"
#include "platform/com.h"
#include "rules/rulesclass.h"
#include "runtime/fixes.h"
#include "runtime/math.h"
#include "runtime/randomizer.h"
#include "super/superweapontypeclass.h"
#include "trajectory/ballistics.h"
#include "types/warheadtypeclass.h"
#include "types/weapontypeclass.h"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <utility>
#include <vector>

using namespace W12n;

namespace {

World * world = nullptr;

// The projectiles: the class factory answers `nextShot` (a failure while
// it is null); the launch is recorded and answers Accept.
int shotsDeleted = 0;

struct Shot : TypedFakeBullet
{
	~Shot() override { ++shotsDeleted; }
	bool MoveTo(CoordStruct const & from, Vector3D<double> const & velocity) override
	{
		++Launches;
		LastFrom = from;
		LastVelocity = velocity;
		return Accept;
	}
	bool Accept = true;
	int Launches = 0;
	CoordStruct LastFrom{};
	Vector3D<double> LastVelocity{0.0, 0.0, 0.0};
};

ClassID const BulletClassId{0x0E272DC9, 0x9C0F, 0x11D1, {0xB7, 0x09, 0x00, 0xA0, 0x24, 0xDD, 0xAF, 0xD1}};
Shot * nextShot = nullptr;
int shotsMade = 0;

long MakeShot(ClassID const &, void ** out)
{
	++shotsMade;
	if (nextShot == nullptr) {
		*out = nullptr;
		return static_cast<long>(0x80004005u); // E_FAIL
	}
	*out = static_cast<BulletClass *>(nextShot);
	return 0;
}

// A fresh projectile for the next shot (kept unless the code deletes it).
Shot * Load()
{
	nextShot = new Shot;
	return nextShot;
}

using Queue = std::vector<std::pair<Mission, bool>>;

// The building, its firing geometry scripted.
struct Silo : FakeBuilding
{
	void QueueMission(Mission mission, bool start) override { Queued.emplace_back(mission, start); }
	BulletClass * Fire(AbstractClass * target, int weaponIndex) override
	{
		Fired.emplace_back(target, weaponIndex);
		return nullptr;
	}
	CoordStruct * GetFLH(CoordStruct * result, int, CoordStruct) const override
	{
		++FlhAsked;
		*result = Flh;
		return result;
	}
	CoordStruct * vt_entry_300(CoordStruct * result, int weaponIndex) const override
	{
		LastMuzzleWeapon = weaponIndex;
		*result = Muzzle;
		return result;
	}
	CoordStruct * GetRenderCoords(CoordStruct * result) const override
	{
		*result = Render;
		return result;
	}
	DirStruct * FireAngleTo(DirStruct * result, AbstractClass * target) const override
	{
		BodyAskedAt = target;
		*result = Body;
		return result;
	}
	DirStruct * vt_entry_2C8(DirStruct * result, AbstractClass * target) override
	{
		if (!PitchScripted) {
			return BuildingClass::vt_entry_2C8(result, target);
		}
		PitchAskedAt.push_back(target);
		*result = Pitch;
		return result;
	}
	WeaponStruct * GetWeapon(int index) override
	{
		LastWeaponIndex = index;
		return &Weapon;
	}
	bool HasTurret() const override { return Turret; }

	void Forget()
	{
		Queued.clear();
		Fired.clear();
		FlhAsked = 0;
		LastMuzzleWeapon = -1;
		BodyAskedAt = nullptr;
		PitchAskedAt.clear();
		LastWeaponIndex = -1;
	}

	Queue Queued;
	std::vector<std::pair<AbstractClass *, int>> Fired;
	mutable int FlhAsked = 0;
	CoordStruct Flh{};
	mutable int LastMuzzleWeapon = -1;
	CoordStruct Muzzle{};
	CoordStruct Render{};
	mutable AbstractClass * BodyAskedAt = nullptr;
	DirStruct Body{};
	bool PitchScripted = false;
	std::vector<AbstractClass *> PitchAskedAt;
	DirStruct Pitch{};
	WeaponStruct Weapon{};
	int LastWeaponIndex = -1;
	bool Turret = false;
};

// A target whose centre (slot 22) the test sets.
struct Mark : Vehicle
{
	CoordStruct * GetCenterCoords(CoordStruct * result) const override
	{
		*result = Aim;
		return result;
	}
	CoordStruct Aim{};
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

struct Things
{
	HouseTypeClass Country;
	HouseClass House;
	BuildingTypeClass Type;
	UnitTypeClass MarkType;
	WeaponTypeClass Nuke;
	WeaponTypeClass Gun;
	BulletTypeClass Shell;
	WarheadTypeClass Blast;
	SuperWeaponTypeClass Super;
	SuperWeaponTypeClass * SuperItems[1] = {nullptr};
	CellStruct Foundation[2] = {{0, 0}, {0x7FFF, 0x7FFF}};
	Mark Target;
	Silo * Building = nullptr;
	AnimTypeClass * PsiWarn = nullptr;
	AnimTypeClass * PulseBall = nullptr;
	AnimTypeClass * TakeOff = nullptr;
};

Things * things = nullptr;
int anims = 0;
int destroyed = 0;

CellClass * CellAt(int x, int y)
{
	return MapClass::Instance.GetCellAt(CellStruct{static_cast<short>(x), static_cast<short>(y)});
}

bool Same(CoordStruct const & a, CoordStruct const & b)
{
	return a.X == b.X && a.Y == b.Y && a.Z == b.Z;
}

bool Near(double got, double expected, double tolerance)
{
	return std::fabs(got - expected) <= tolerance;
}

bool QueuedOnly(Queue const & queue, Mission mission, bool start)
{
	return queue.size() == 1 && queue[0].first == mission && queue[0].second == start;
}

unsigned short Now(FacingClass const & facing)
{
	return facing.Current().Raw;
}

// The newest animation made since `before`, or null.
AnimClass * Newest(int before)
{
	return AnimClass::Array.Count > before ? AnimClass::Array.Items[AnimClass::Array.Count - 1] : nullptr;
}

// The building at (5, 5), owned by the house, on its missile mission at
// status 0, none of the kinds, with no state yet (BState -1); its first
// weapon the gun (50 damage, bright, a straight projectile of speed 55,
// two Report sounds); the nuke the superweapon's weapon (1000 damage); the
// house's nuke and EMP targets (8, 6); gravity 6; the mission control's
// Rate 0.5 (450 frames).
Silo & Fresh()
{
	world->Reset();
	world->Rules.Gravity = 6;
	world->Rules.NukeTakeOff = things->TakeOff;
	MissionControlClass::Array[static_cast<int>(Mission::Missile)].Rate = 0.5;
	Unsorted::ArmageddonMode = false;
	Things & t = *things;
	t.House.Type = &t.Country;
	t.House.NukeTarget = CellStruct{8, 6};
	t.House.EMPTarget = CellStruct{8, 6};

	t.Shell.ROT = 5;
	t.Shell.Floater = false;
	t.Shell.AnimRate = 0;
	t.Shell.FirersPalette = false;
	t.Nuke.Projectile = &t.Shell;
	t.Nuke.Damage = 1000;
	t.Nuke.Warhead = &t.Blast;
	t.Gun.Projectile = &t.Shell;
	t.Gun.Damage = 50;
	t.Gun.Warhead = &t.Blast;
	t.Gun.Bright = true;
	t.Gun.Speed = 55;
	t.Gun.Lobber = false;
	t.Gun.IsLaser = false;
	t.Gun.Report.Clear();
	t.Gun.Report.AddItem(7);
	t.Gun.Report.AddItem(9);
	t.Super.WeaponType = &t.Nuke;

	BuildingTypeClass & type = t.Type;
	type.Strength = 100;
	type.FoundationData = t.Foundation;
	type.NukeSilo = false;
	type.EMPulseCannon = false;
	type.TurretRecoil = false;
	type.IsGattling = false;
	type.FireAngle = 0;
	type.TurretCount = 0;
	type.BuildingAnim[static_cast<int>(BuildingAnimSlot::Turret)].Position = Point2D{0, 0};

	Silo & b = *t.Building;
	DropAnims(anims, destroyed);
	b.Forget();
	b.Type = &type;
	b.Owner = &t.House;
	Place(b, Centre(5, 5));
	b.BState = -1;
	b.QueueBState = -1;
	b.CurrentMission = Mission::Missile;
	b.MissionStatus = 0;
	b.IsReadyToCommence = false;
	b.PsiWarnAnim = nullptr;
	b.FiringSWType = 0;
	b.Target = nullptr;
	b.CurrentWeaponNumber = 0;
	b.Weapon = WeaponStruct{};
	b.Weapon.WeaponType = &t.Gun;
	b.Turret = false;
	b.PitchScripted = false;
	b.Flh = CoordStruct{1000, 1500, 300};
	b.Muzzle = CoordStruct{1100, 1600, 200};
	b.Render = CoordStruct{1408, 1408, 0};
	b.Body = Dir(0);
	b.Pitch = Dir(0);
	b.PrimaryFacing.SetCurrent(Dir(0));
	b.BarrelFacing.SetCurrent(Dir(0));
	b.TurretRecoil = RecoilData{};
	b.BarrelRecoil = RecoilData{};

	t.MarkType.Strength = 100;
	t.Target.Type = &t.MarkType;
	t.Target.Owner = &t.House;
	t.Target.Locomotor = nullptr;
	Place(t.Target, Centre(9, 7));
	t.Target.Aim = Centre(9, 7);

	nextShot = nullptr;
	shotsMade = 0;
	shotsDeleted = 0;
	return b;
}

// ---------------------------------------------------------------------------
// The silo.

void TestSiloLaunch()
{
	Things & t = *things;
	Silo & b = Fresh();
	t.Type.NukeSilo = true;
	b.IsReadyToCommence = true;
	Shot * const shot = Load();
	int const before = AnimClass::Array.Count;
	int const answer = b.Mission_Missile();
	CheckIs("silo 0: answer 1", answer, 1);
	CheckIs("silo 0: launched at once (status 3)", b.MissionStatus, 3);
	Check("silo 0: not ready (the open state waits for it)", !b.IsReadyToCommence);
	CheckIs("silo 0: the launch state", b.BState, 2);
	CheckIs("silo 0: no state queued (not ready: no open state)", b.QueueBState, -1);
	CheckIs("silo 0: two animations", AnimClass::Array.Count - before, 2);
	if (AnimClass::Array.Count - before == 2) {
		AnimClass * const warn = AnimClass::Array.Items[before];
		AnimClass * const lift = AnimClass::Array.Items[before + 1];
		Check("silo 0: PSIWARN first", warn->Type == t.PsiWarn);
		Check("silo 0: PSIWARN owned by the house, invisible", warn->Owner == &t.House && warn->Invisible);
		Check("silo 0: PSIWARN follows the projectile", warn->AttachedBullet == shot);
		Check("silo 0: the rules' NukeTakeOff second", lift->Type == t.TakeOff);
		CheckIs("silo 0: the take-off's ZAdjust", lift->ZAdjust, -100);
	}
	Check("silo 0: PsiWarnAnim handed over", b.PsiWarnAnim == nullptr);
	CheckIs("silo 0: one projectile", shotsMade, 1);
	Check("silo 0: at the target cell, from the silo", shot->Target == CellAt(8, 6) && shot->Owner == &b);
	CheckIs("silo 0: the nuke's damage", shot->Health, 1000);
	Check("silo 0: the nuke's warhead and weapon", shot->WH == &t.Blast && shot->WeaponType == &t.Nuke && shot->Type == &t.Shell);
	CheckIs("silo 0: speed 255", shot->Speed, 255);
	Check("silo 0: bright", shot->Bright);
	CheckIs("silo 0: taken off the map first", shot->Limbos, 1);
	CheckIs("silo 0: launched once", shot->Launches, 1);
	Check("silo 0: from the firing point", Same(shot->LastFrom, b.Flh));
	// Oracle (the game's sin and cos tables) for the exact values; by hand
	// it is 10 leptons a frame straight up.
	double const angle = 0x1.921c90fe8fbdap+0;
	double const sine = Math::sin(angle);
	double const cosine = Math::cos(angle);
	double const y = FPU::Chop_Multiply(FPU::Chop_Multiply(cosine, sine), 10.0);
	double const x = FPU::Chop_Multiply(FPU::Chop_Multiply(cosine, cosine), 10.0);
	double const z = FPU::Chop_Multiply(sine, 10.0);
	Check("silo 0: the velocity (oracle)", shot->LastVelocity.X == x && shot->LastVelocity.Y == y && shot->LastVelocity.Z == z);
	Check("silo 0: about 10 up", Near(shot->LastVelocity.Z, 10.0, 0.01) && Near(shot->LastVelocity.X, 0.0, 0.01)
		&& Near(shot->LastVelocity.Y, 0.0, 0.05));
	Check("silo 0: nothing fired, nothing queued", b.Fired.empty() && b.Queued.empty());
	CheckIs("silo 0: the firing point asked once", b.FlhAsked, 1);
}

// Library Alpha 2 (RockPatch 1.05b): the silo of a Type=NewNuke clone
// (its index in FiringSWType) warns with the clone's PsiWarning, launches
// the clone's Projectile with the clone's weapon and takes off with its
// TakeOff; the missile is kept with the clone. Without the library, the
// original's.
void TestSiloClone()
{
	Things & t = *things;
	BulletTypeClass * const up = new BulletTypeClass("W19AUP"); // kept
	std::strcpy(t.Super.ID, "W19ANUKE");
	CCINIClass ini;
	ini.WriteString("W19ANUKE", "Type", "NewNuke");
	ini.WriteString("W19ANUKE", "Projectile", "W19AUP");
	ini.WriteString("W19ANUKE", "TakeOff", "PSIWARN");
	ini.WriteString("W19ANUKE", "PsiWarning", "PULSBALL");
	Library::Select(Library::Id::Alpha2);
	Library::Read_Super_Weapon_Type(&t.Super, &ini);

	Silo & b = Fresh();
	t.Type.NukeSilo = true;
	b.IsReadyToCommence = true;
	Shot * const shot = Load();
	int const before = AnimClass::Array.Count;
	CheckIs("alpha2 clone silo: answer 1", b.Mission_Missile(), 1);
	CheckIs("alpha2 clone silo: launched (status 3)", b.MissionStatus, 3);
	CheckIs("alpha2 clone silo: two animations", AnimClass::Array.Count - before, 2);
	if (AnimClass::Array.Count - before == 2) {
		AnimClass * const warn = AnimClass::Array.Items[before];
		AnimClass * const lift = AnimClass::Array.Items[before + 1];
		Check("alpha2 clone silo: its PsiWarning, invisible, on the missile", warn->Type == t.PulseBall
			&& warn->Invisible && warn->AttachedBullet == shot);
		Check("alpha2 clone silo: its TakeOff, ZAdjust -100", lift->Type == t.PsiWarn && lift->ZAdjust == -100);
	}
	CheckIs("alpha2 clone silo: one projectile", shotsMade, 1);
	Check("alpha2 clone silo: its Projectile, the weapon's damage and warhead", shot->Type == up
		&& shot->WeaponType == &t.Nuke && shot->WH == &t.Blast && shot->Health == 1000 && shot->Speed == 255
		&& shot->Owner == &b && shot->Target == CellAt(8, 6));
	Check("alpha2 clone silo: launched once, taken off the map", shot->Launches == 1 && shot->Limbos == 1
		&& Same(shot->LastFrom, b.Flh));
	Check("alpha2 clone silo: kept with the clone, going up", Library::Alpha2::Nuke_Up_Of(shot) == 0
		&& Library::Alpha2::Nuke_Payload_Of(shot) == -1);

	// Without the library: the weapon's projectile, PSIWARN, the rules'
	// take-off.
	Library::Clear();
	Fresh();
	t.Type.NukeSilo = true;
	b.IsReadyToCommence = true;
	Shot * const plain = Load();
	int const first = AnimClass::Array.Count;
	b.Mission_Missile();
	Check("clone silo without the library: the original's", plain->Type == &t.Shell
		&& AnimClass::Array.Count - first == 2 && AnimClass::Array.Items[first]->Type == t.PsiWarn
		&& AnimClass::Array.Items[first + 1]->Type == t.TakeOff);
	t.Super.ID[0] = '\0';
}

void TestSiloOpen()
{
	Things & t = *things;
	Silo & b = Fresh();
	t.Type.NukeSilo = true;
	b.MissionStatus = 1;
	b.IsReadyToCommence = true;
	Shot * const shot = Load();
	int const before = AnimClass::Array.Count;
	CheckIs("silo 1: answer 1", b.Mission_Missile(), 1);
	CheckIs("silo 1: the open state", b.BState, 4);
	CheckIs("silo 1: then launched (status 3)", b.MissionStatus, 3);
	Check("silo 1: still ready", b.IsReadyToCommence);
	CheckIs("silo 1: the take-off only", AnimClass::Array.Count - before, 1);
	CheckIs("silo 1: launched", shot->Launches, 1);

	// Not ready: no state, straight to the launch.
	Fresh();
	t.Type.NukeSilo = true;
	b.MissionStatus = 1;
	b.IsReadyToCommence = false;
	Load();
	b.Mission_Missile();
	CheckIs("silo 1 not ready: no state", b.BState, -1);
	CheckIs("silo 1 not ready: launched anyway (status 3)", b.MissionStatus, 3);
}

void TestSiloNoProjectile()
{
	Things & t = *things;
	Silo & b = Fresh();
	t.Type.NukeSilo = true;
	b.MissionStatus = 2;
	AnimClass * const fake = reinterpret_cast<AnimClass *>(&t.Target); // never touched
	b.PsiWarnAnim = fake;
	int const before = AnimClass::Array.Count;
	CheckIs("silo 2 no projectile: answer 1", b.Mission_Missile(), 1);
	CheckIs("silo 2 no projectile: the factory asked", shotsMade, 1);
	CheckIs("silo 2 no projectile: status kept", b.MissionStatus, 2);
	Check("silo 2 no projectile: PSIWARN kept", b.PsiWarnAnim == fake);
	CheckIs("silo 2 no projectile: no animation", AnimClass::Array.Count - before, 0);
	CheckIs("silo 2 no projectile: no firing point asked", b.FlhAsked, 0);
	b.PsiWarnAnim = nullptr;

	if constexpr (Fixes::Enabled) {
		// An unset superweapon type: the executable reads the word before
		// the array (not run in the default build); FIX
		// BuildingMissileSiloNoWeapon makes no projectile.
		Fresh();
		t.Type.NukeSilo = true;
		b.MissionStatus = 2;
		b.FiringSWType = -1;
		Load();
		CheckIs("silo 2 no type: answer 1 (fixed)", b.Mission_Missile(), 1);
		CheckIs("silo 2 no type: the factory not asked (fixed)", shotsMade, 0);
		CheckIs("silo 2 no type: status kept (fixed)", b.MissionStatus, 2);
	}
}

void TestSiloRefused()
{
	Things & t = *things;
	Silo & b = Fresh();
	t.Type.NukeSilo = true;
	b.MissionStatus = 2;
	Shot * const shot = Load();
	shot->Accept = false;
	int const before = AnimClass::Array.Count;
	CheckIs("silo refused: answer 1", b.Mission_Missile(), 1);
	CheckIs("silo refused: the projectile deleted", shotsDeleted, 1);
	CheckIs("silo refused: status 3", b.MissionStatus, 3);
	CheckIs("silo refused: no take-off", AnimClass::Array.Count - before, 0);
}

void TestSiloClose()
{
	Things & t = *things;
	Silo & b = Fresh();
	t.Type.NukeSilo = true;
	b.MissionStatus = 3;
	CheckIs("silo 3: answer 6", b.Mission_Missile(), 6);
	CheckIs("silo 3: the closing state", b.BState, 5);
	CheckIs("silo 3: status 4", b.MissionStatus, 4);
	Check("silo 3: nothing queued or fired", b.Queued.empty() && b.Fired.empty());

	b.BState = -1;
	CheckIs("silo 4: answer 60", b.Mission_Missile(), 60);
	CheckIs("silo 4: idle", b.BState, 1);
	Check("silo 4: Guard queued", QueuedOnly(b.Queued, Mission::Guard, false));
	CheckIs("silo 4: status kept", b.MissionStatus, 4);
	Check("silo 4: nothing fired", b.Fired.empty());
}

void TestOtherStatusesAndBuildings()
{
	Things & t = *things;
	Silo & b = Fresh();
	t.Type.NukeSilo = true;
	b.MissionStatus = 5;
	CheckIs("silo 5: the mission control's rate", b.Mission_Missile(), 450);
	Check("silo 5: fires weapon 0 at the nuke target", b.Fired.size() == 1 && b.Fired[0].first == CellAt(8, 6) && b.Fired[0].second == 0);
	Check("silo 5: Guard queued", QueuedOnly(b.Queued, Mission::Guard, false));
	CheckIs("silo 5: status kept", b.MissionStatus, 5);

	Fresh();
	b.FiringSWType = 3;
	b.MissionStatus = 0;
	CheckIs("other: the rate", b.Mission_Missile(), 450);
	Check("other: fires at the nuke target", b.Fired.size() == 1 && b.Fired[0].first == CellAt(8, 6));
	Check("other: Guard queued", QueuedOnly(b.Queued, Mission::Guard, false));
	CheckIs("other: no projectile of its own", shotsMade, 0);

	Fresh();
	b.FiringSWType = -1;
	CheckIs("none: the rate", b.Mission_Missile(), 450);
	Check("none: nothing fired or queued", b.Fired.empty() && b.Queued.empty());

	Fresh();
	b.FiringSWType = -1;
	t.Type.NukeSilo = true;
	b.MissionStatus = -1; // above 4 unsigned
	CheckIs("silo -1: the rate", b.Mission_Missile(), 450);
	CheckIs("silo -1: status kept", b.MissionStatus, -1);
}

// ---------------------------------------------------------------------------
// The EMP cannon.

void TestEmpAim()
{
	Things & t = *things;
	Silo & b = Fresh();
	t.Type.EMPulseCannon = true;
	b.FiringSWType = -1;
	b.PitchScripted = true;
	b.Body = Dir(0x2000);
	b.Pitch = Dir(0x1000);
	CheckIs("emp 0: answer 1", b.Mission_Missile(), 1);
	CheckIs("emp 0: the body turns", Desired(b.PrimaryFacing), 0x2000);
	CheckIs("emp 0: the barrel not yet", Desired(b.BarrelFacing), 0);
	Check("emp 0: the body's angle to the EMP target", b.BodyAskedAt == CellAt(8, 6));
	Check("emp 0: the pitch asked at the EMP target too", b.PitchAskedAt.size() == 1 && b.PitchAskedAt[0] == CellAt(8, 6));
	CheckIs("emp 0: status kept", b.MissionStatus, 0);

	b.PrimaryFacing.SetCurrent(Dir(0x2000));
	CheckIs("emp 0 body there: answer 1", b.Mission_Missile(), 1);
	CheckIs("emp 0 body there: the barrel turns", Desired(b.BarrelFacing), 0x1000);
	CheckIs("emp 0 body there: status kept", b.MissionStatus, 0);

	b.BarrelFacing.SetCurrent(Dir(0x1000));
	CheckIs("emp 0 both there: answer 1", b.Mission_Missile(), 1);
	CheckIs("emp 0 both there: status 1", b.MissionStatus, 1);
	CheckIs("emp 0 both there: no turn", Now(b.PrimaryFacing), 0x2000);

	// A half turn apart is not there either (the difference 0x8000 is
	// -32768 as a short; its size counts).
	Fresh();
	t.Type.EMPulseCannon = true;
	b.FiringSWType = -1;
	b.PitchScripted = true;
	b.Body = Dir(0x8000);
	b.Mission_Missile();
	CheckIs("emp 0 half turn: the body turns", Desired(b.PrimaryFacing), 0x8000);
}

void TestEmpBall()
{
	Things & t = *things;
	Silo & b = Fresh();
	t.Type.EMPulseCannon = true;
	b.FiringSWType = -1;
	b.MissionStatus = 1;
	int const before = AnimClass::Array.Count;
	CheckIs("emp 1: answer 32", b.Mission_Missile(), 32);
	CheckIs("emp 1: status 2", b.MissionStatus, 2);
	AnimClass * const ball = Newest(before);
	Check("emp 1: PULSBALL", AnimClass::Array.Count - before == 1 && ball != nullptr && ball->Type == t.PulseBall);
	CheckIs("emp 1: the firing point asked", b.FlhAsked, 1);
}

void TestEmpRefusals()
{
	Things & t = *things;
	Silo & b = Fresh();
	t.Type.EMPulseCannon = true;
	b.FiringSWType = -1;
	b.MissionStatus = 2;
	b.PitchScripted = true;
	Load();
	Unsorted::ArmageddonMode = true;
	CheckIs("emp 2 armageddon: answer 60", b.Mission_Missile(), 60);
	CheckIs("emp 2 armageddon: idle", b.BState, 1);
	Check("emp 2 armageddon: Guard queued", QueuedOnly(b.Queued, Mission::Guard, false));
	CheckIs("emp 2 armageddon: no projectile", shotsMade, 0);
	Check("emp 2 armageddon: no aim", b.PitchAskedAt.empty());
	CheckIs("emp 2 armageddon: status kept", b.MissionStatus, 2);
	Unsorted::ArmageddonMode = false;

	Fresh();
	t.Type.EMPulseCannon = true;
	b.FiringSWType = -1;
	b.MissionStatus = 2;
	b.PitchScripted = true;
	Load();
	t.House.EMPTarget = CellStruct{0, 0};
	CheckIs("emp 2 no target: answer 60", b.Mission_Missile(), 60);
	Check("emp 2 no target: Guard queued", QueuedOnly(b.Queued, Mission::Guard, false));
	CheckIs("emp 2 no target: no projectile", shotsMade, 0);

	// The launch refused: released (one reference less), idle.
	Fresh();
	t.Type.EMPulseCannon = true;
	b.FiringSWType = -1;
	b.MissionStatus = 2;
	b.PitchScripted = true;
	b.Turret = true;
	t.Type.TurretRecoil = true;
	b.TurretRecoil.Travel = 4;
	Shot * const shot = Load();
	shot->Accept = false;
	shot->RefCount = 5;
	Randomizer const draws = Randomizer::Global;
	CheckIs("emp 2 refused: answer 60", b.Mission_Missile(), 60);
	CheckIs("emp 2 refused: released", shot->RefCount, 4);
	CheckIs("emp 2 refused: not deleted", shotsDeleted, 0);
	CheckIs("emp 2 refused: idle", b.BState, 1);
	Check("emp 2 refused: Guard queued", QueuedOnly(b.Queued, Mission::Guard, false));
	CheckIs("emp 2 refused: no recoil", b.TurretRecoil.State, 0);
	Check("emp 2 refused: no sound drawn", std::memcmp(&draws, &Randomizer::Global, sizeof draws) == 0);
	CheckIs("emp 2 refused: status kept", b.MissionStatus, 2);

	if constexpr (Fixes::Enabled) {
		// No projectile from the factory: the executable launches the
		// null (not run in the default build); FIX BuildingMissileNoBullet
		// goes idle too.
		Fresh();
		t.Type.EMPulseCannon = true;
		b.FiringSWType = -1;
		b.MissionStatus = 2;
		b.PitchScripted = true;
		CheckIs("emp 2 no projectile: answer 60 (fixed)", b.Mission_Missile(), 60);
		CheckIs("emp 2 no projectile: the factory asked (fixed)", shotsMade, 1);
		Check("emp 2 no projectile: Guard queued (fixed)", QueuedOnly(b.Queued, Mission::Guard, false));
	}
}

// The EMP target due east of the firing point and above the muzzle: the
// heading 0x3FFF (atan2 0, so no turn of the velocity: by hand 100 east),
// the arc FindAngle's fixed 45 degrees (0x1FFF, Python model).
void TestEmpFire()
{
	Things & t = *things;
	Silo & b = Fresh();
	t.Type.EMPulseCannon = true;
	b.FiringSWType = -1;
	b.MissionStatus = 2;
	b.PitchScripted = true;
	b.Pitch = Dir(0x3000);
	b.Flh = CoordStruct{1000, Centre(8, 6).Y, 300};
	b.Muzzle = CoordStruct{1100, 1600, -100};
	b.Turret = true;
	t.Type.TurretRecoil = true;
	b.TurretRecoil.Travel = 4;
	b.TurretRecoil.CompressFrames = 2;
	b.BarrelRecoil.Travel = 2;
	b.BarrelRecoil.CompressFrames = 1;
	Shot * const shot = Load();
	CellClass * const cell = CellAt(8, 6);
	int const speed = Ballistics::SpeedForRange(b.DistanceFrom3D(cell), 6.0); // oracle
	Randomizer draws = Randomizer::Global;
	draws.Random();
	CheckIs("emp 2: answer 1", b.Mission_Missile(), 1);
	CheckIs("emp 2: status 3", b.MissionStatus, 3);
	CheckIs("emp 2: the barrel to the pitch", Desired(b.BarrelFacing), 0x3000);
	Check("emp 2: the pitch asked at the EMP target", b.PitchAskedAt.size() == 1 && b.PitchAskedAt[0] == cell);
	Check("emp 2: at the EMP target, from the cannon", shot->Target == cell && shot->Owner == &b);
	CheckIs("emp 2: the gun's damage", shot->Health, 50);
	Check("emp 2: the gun's warhead, bright", shot->WH == &t.Blast && shot->Bright && shot->Type == &t.Shell);
	CheckIs("emp 2: 3/4 of the speed for the range (oracle)", shot->Speed, speed * 3 / 4);
	CheckIs("emp 2: launched once", shot->Launches, 1);
	Check("emp 2: from the muzzle", Same(shot->LastFrom, b.Muzzle));
	// The speed, east, turned up 45 degrees: by hand speed / sqrt(2) east
	// and up (the tables' sqrt and cos within 0.5%), nothing north.
	double const half = static_cast<double>(speed) / std::sqrt(2.0);
	Check("emp 2: east and up at 45 degrees", Near(shot->LastVelocity.X, half, half * 0.005)
		&& Near(shot->LastVelocity.Z, half, half * 0.005) && shot->LastVelocity.Y == 0.0);
	// Oracle: the game's tables through the code's steps: the level
	// 100 east (cos of the heading 0x3FFF, which is 0 radians), scaled to
	// the speed, turned by the cos and sin of 0x1FFF less 0x3FFF.
	double const heading = FPU::Chop_Multiply(0.0, -0x1.9222d989f5e57p-14);
	double const level = FPU::Chop_Multiply(Math::cos(heading), Math::sqrt(10000.0));
	double const ratio = FPU::Chop_Divide(static_cast<double>(speed), Math::sqrt(FPU::Chop_Multiply(level, level)));
	double const east = FPU::Chop_Multiply(ratio, level);
	double const lift = FPU::Chop_Multiply(static_cast<double>(0x1FFF - 0x3FFF), -0x1.9222d989f5e57p-14);
	Check("emp 2: the velocity's east (oracle)", shot->LastVelocity.X == FPU::Chop_Multiply(Math::cos(lift), east));
	Check("emp 2: the velocity's up (oracle)", shot->LastVelocity.Z == FPU::Chop_Multiply(Math::sin(lift), Math::sqrt(FPU::Chop_Multiply(east, east))));
	CheckIs("emp 2: the turret recoils", b.TurretRecoil.State, RecoilData::Compressing);
	CheckIs("emp 2: the barrel recoils", b.BarrelRecoil.State, RecoilData::Compressing);
	Check("emp 2: one draw for the Report sound", std::memcmp(&draws, &Randomizer::Global, sizeof draws) == 0);

	// A Gattling type plays no Report sound (nothing drawn); no turret, no
	// recoil.
	Fresh();
	t.Type.EMPulseCannon = true;
	t.Type.IsGattling = true;
	t.Type.TurretRecoil = true;
	b.FiringSWType = -1;
	b.MissionStatus = 2;
	b.PitchScripted = true;
	b.TurretRecoil.Travel = 4;
	Load();
	Randomizer const kept = Randomizer::Global;
	CheckIs("emp 2 gattling: answer 1", b.Mission_Missile(), 1);
	Check("emp 2 gattling: no draw", std::memcmp(&kept, &Randomizer::Global, sizeof kept) == 0);
	CheckIs("emp 2 gattling: no turret, no recoil", b.TurretRecoil.State, 0);

	// LIBRARY Delta6 TurretRecoil.Suppress= (Phobos 0.5): the gun's shot
	// starts no recoil (Delta 5: it does).
	for (Library::Id const id : {Library::Id::Delta5, Library::Id::Delta6}) {
		Silo & s = Fresh();
		t.Type.EMPulseCannon = true;
		t.Type.IsGattling = false;
		t.Type.TurretRecoil = true;
		s.FiringSWType = -1;
		s.MissionStatus = 2;
		s.PitchScripted = true;
		s.Turret = true;
		s.TurretRecoil.Travel = 4;
		s.TurretRecoil.CompressFrames = 2;
		char savedId[sizeof(t.Gun.ID)];
		std::memcpy(savedId, t.Gun.ID, sizeof(savedId));
		std::strcpy(t.Gun.ID, "W19AGUN");
		CCINIClass ini;
		ini.WriteString("W19AGUN", "TurretRecoil.Suppress", "yes");
		Library::Clear();
		Library::Select(id);
		Library::Read_Weapon_Type(&t.Gun, &ini);
		Load();
		s.Mission_Missile();
		CheckIs(id == Library::Id::Delta6 ? "emp 2 delta6 TurretRecoil.Suppress: no recoil"
			: "emp 2 delta5 TurretRecoil.Suppress: the turret recoils",
			s.TurretRecoil.State, id == Library::Id::Delta6 ? 0 : RecoilData::Compressing);
		Library::Clear();
		std::memcpy(t.Gun.ID, savedId, sizeof(savedId));
	}

	if constexpr (Fixes::Enabled) {
		// No Report sounds: the executable divides by the zero count (not
		// run in the default build); with FIX BuildingMissileNoReport the
		// number is drawn and nothing plays.
		Fresh();
		t.Type.EMPulseCannon = true;
		b.FiringSWType = -1;
		b.MissionStatus = 2;
		b.PitchScripted = true;
		t.Gun.Report.Clear();
		Load();
		Randomizer drawn = Randomizer::Global;
		drawn.Random();
		CheckIs("emp 2 silent: answer 1 (fixed)", b.Mission_Missile(), 1);
		Check("emp 2 silent: one draw (fixed)", std::memcmp(&drawn, &Randomizer::Global, sizeof drawn) == 0);
	}
}

// No arc at the speed or 10/8 of it: the pitch 0xFA00 (-1536 as a short)
// turns the level velocity up past the vertical (-17919 steps of
// -2 pi / 65536, 1.718 radians): by hand cos -0.147, sin 0.989 of the
// speed.
void TestEmpNoArc()
{
	Things & t = *things;
	Silo & b = Fresh();
	t.Type.EMPulseCannon = true;
	b.FiringSWType = -1;
	b.MissionStatus = 2;
	b.PitchScripted = true;
	b.Flh = CoordStruct{1000, Centre(8, 6).Y, 300};
	CoordStruct centre;
	CellAt(8, 6)->GetCoords(&centre);
	b.Muzzle = CoordStruct{centre.X - 20000, centre.Y, centre.Z}; // 20,000 leptons west, level
	Shot * const shot = Load();
	int const speed = Ballistics::SpeedForRange(b.DistanceFrom3D(CellAt(8, 6)), 6.0); // oracle
	CheckIs("emp no arc: answer 1", b.Mission_Missile(), 1);
	double const lift = FPU::Chop_Multiply(static_cast<double>(-1536 - 0x3FFF), -0x1.9222d989f5e57p-14);
	Check("emp no arc: about -0.147 of the speed east", Near(shot->LastVelocity.X, -0.147 * speed, 0.01 * speed));
	Check("emp no arc: about 0.989 of it up", Near(shot->LastVelocity.Z, 0.989 * speed, 0.01 * speed));
	Check("emp no arc: the game's cos of the pitch (oracle)", Near(shot->LastVelocity.X / speed, Math::cos(lift), 1e-3));
}

void TestEmpLevel()
{
	Things & t = *things;
	Silo & b = Fresh();
	t.Type.EMPulseCannon = true;
	b.FiringSWType = -1;
	b.MissionStatus = 3;
	CheckIs("emp 3: answer 60", b.Mission_Missile(), 60);
	CheckIs("emp 3: the barrel levels", Desired(b.BarrelFacing), 0x4000);
	CheckIs("emp 3: idle", b.BState, 1);
	Check("emp 3: Guard queued", QueuedOnly(b.Queued, Mission::Guard, false));

	Fresh();
	t.Type.EMPulseCannon = true;
	b.FiringSWType = -1;
	b.MissionStatus = 4;
	CheckIs("emp 4: the rate", b.Mission_Missile(), 450);
	Check("emp 4: nothing queued", b.Queued.empty());
}

// ---------------------------------------------------------------------------
// The pitch (slot 178).

// A laser first weapon: from the turret's place to the lead-aim
// coordinates (the target's centre, standing still).
void TestPitchLaser()
{
	Things & t = *things;
	Silo & b = Fresh();
	t.Gun.IsLaser = true;
	b.BarrelFacing.SetCurrent(Dir(0x1234));
	DirStruct d{0xAAAA, 0xBBBB};
	b.BuildingClass::vt_entry_2C8(&d, nullptr);
	CheckIs("laser no target: the barrel's facing", d.Raw, 0x1234);

	// The turret's pixel (10, 20) through an identity matrix.
	world->Tactical.IsoTransformMatrix = Matrix3D{};
	world->Tactical.IsoTransformMatrix.row[0][0] = 1.0f;
	world->Tactical.IsoTransformMatrix.row[1][1] = 1.0f;
	world->Tactical.IsoTransformMatrix.row[2][2] = 1.0f;
	t.Type.BuildingAnim[static_cast<int>(BuildingAnimSlot::Turret)].Position = Point2D{10, 20};
	b.Weapon.FLH = CoordStruct{0, 0, 30};
	b.Render = CoordStruct{1000, 2000, 50};
	b.Target = &t.Target;
	t.Target.Aim = CoordStruct{1310, 2420, 80}; // 300 east, 400 south, level with the FLH

	d = DirStruct{0xAAAA, 0xBBBB};
	b.BuildingClass::vt_entry_2C8(&d, &t.Target);
	Check("laser level: 0x4000, the padding left", d.Raw == 0x4000 && d.Padding == 0xBBBB);

	// 1200 up: asin(500 / 1300) as a facing. Python model 4117.8 (real
	// math); oracle: the tables' sqrt and asin in the code's order.
	t.Target.Aim.Z = 1280;
	d = DirStruct{0xAAAA, 0xBBBB};
	b.BuildingClass::vt_entry_2C8(&d, &t.Target);
	int const distance = FPU::Ftol(Math::sqrt(1690000.0));
	double const ratio = FPU::Chop_Divide(Math::sqrt(250000.0), static_cast<double>(distance));
	int const up = FPU::Ftol(FPU::Chop_Multiply(FPU::Chop_Multiply(Math::asin(ratio), 16384.0), 0x1.45f306dc9c883p-1));
	CheckIs("laser up: the angle (oracle)", d.Raw, up);
	// The asin table steps 1/2048 in the ratio: up to 6 units low here.
	Check("laser up: near 4117 (Python model)", up >= 4110 && up <= 4120);
	CheckIs("laser up: the padding (the distance's high half)", d.Padding, 0);

	t.Target.Aim.Z = -1120; // 1200 down
	d = DirStruct{0xAAAA, 0xBBBB};
	b.BuildingClass::vt_entry_2C8(&d, &t.Target);
	CheckIs("laser down: mirrored (0x8000 less the angle)", d.Raw, 0x8000 - up);

	// 100,000 up: the distance's high half (1) is the padding.
	t.Target.Aim.Z = 80 + 100000;
	d = DirStruct{0xAAAA, 0xBBBB};
	b.BuildingClass::vt_entry_2C8(&d, &t.Target);
	CheckIs("laser far up: the padding", d.Padding, 1);
	Check("laser far up: a small angle", d.Raw > 40 && d.Raw < 60); // by hand 0.005 rad = 52
	world->Tactical.IsoTransformMatrix = Matrix3D{};
	t.Type.BuildingAnim[static_cast<int>(BuildingAnimSlot::Turret)].Position = Point2D{0, 0};
}

// The EMP cannon: the arc from the muzzle to the cell's centre.
void TestPitchEmp()
{
	Things & t = *things;
	Silo & b = Fresh();
	t.Type.EMPulseCannon = true;
	CellClass * const cell = CellAt(8, 6);
	CoordStruct centre;
	cell->GetCoords(&centre); // slot 18

	// Above the muzzle: FindAngle's fixed 45 degrees, 0x1FFF (Python
	// model); the padding the height's high half.
	b.Muzzle = CoordStruct{centre.X - 300, centre.Y - 400, centre.Z - 100};
	DirStruct d{0xAAAA, 0xBBBB};
	b.BuildingClass::vt_entry_2C8(&d, cell);
	Check("emp pitch up: 0x1FFF, padding 0", d.Raw == 0x1FFF && d.Padding == 0);

	// No arc at the speed or at 10/8 of it: the stack words (here 0).
	int const speed = Ballistics::SpeedForRange(b.DistanceFrom3D(cell), 6.0); // oracle
	b.Muzzle = CoordStruct{centre.X - 20000, centre.Y, centre.Z};
	d = DirStruct{0xAAAA, 0xBBBB};
	b.BuildingClass::vt_entry_2C8(&d, cell);
	Check("emp pitch out of reach: 0, padding 0", d.Raw == 0 && d.Padding == 0);
	Check("emp pitch out of reach: the speed is too low for 20,000", 6 * 20000 > (speed * 10 / 8) * (speed * 10 / 8));

	// Level, out of reach at the speed (v^2 < g d) but not at 10/8 of it:
	// the second arc. Oracle: FindDirection on the faster speed and the
	// table's distance.
	int const faster = speed * 10 / 8;
	int const run = faster * faster / 6 - 2;
	Check("emp pitch second: out of reach at the speed", speed * speed < 6 * (run - 1));
	b.Muzzle = CoordStruct{centre.X - run, centre.Y, centre.Z};
	d = DirStruct{0xAAAA, 0xBBBB};
	b.BuildingClass::vt_entry_2C8(&d, cell);
	DirStruct expected{0, 0};
	int const level = FPU::Ftol(Math::sqrt(static_cast<double>(run) * static_cast<double>(run)));
	bool const reached = Ballistics::FindDirection(false, faster, level, 0, 6.0, &expected); // oracle
	Check("emp pitch second: the faster arc reaches", reached);
	Check("emp pitch second: its direction (oracle)", d.Raw == expected.Raw && d.Padding == expected.Padding);
	DirStruct slower{0, 0};
	Check("emp pitch second: not the first speed's", !Ballistics::FindDirection(false, speed, level, 0, 6.0, &slower));

	// Neither a laser nor the EMP cannon: TechnoClass's (FireAngle 0x56 as
	// the high byte without a target).
	t.Type.EMPulseCannon = false;
	t.Type.FireAngle = 0x156;
	d = DirStruct{0xAAAA, 0xBBBB};
	b.BuildingClass::vt_entry_2C8(&d, nullptr);
	Check("plain building: TechnoClass's default", d.Raw == 0x5600 && d.Padding == 0);
}

// TechnoClass's pitch: the lead-aim coordinates of Target (300 east, 400
// south of the muzzle, level), the weapon's speed for the level distance,
// gravity 6: in reach from speed 55 (55^2 = 3025 >= 6 * 500), not at 54.
void TestPitchTechno()
{
	Things & t = *things;
	Silo & b = Fresh();
	t.Type.FireAngle = 0x1234; // the low byte 0x34 counts
	DirStruct d{0xAAAA, 0xBBBB};
	b.TechnoClass::vt_entry_2C8(&d, nullptr);
	Check("techno no target: FireAngle's byte as the high byte", d.Raw == 0x3400 && d.Padding == 0);

	b.Target = &t.Target;
	t.Target.Aim = CoordStruct{b.Muzzle.X + 300, b.Muzzle.Y + 400, b.Muzzle.Z};
	t.Gun.Speed = 54;
	d = DirStruct{0xAAAA, 0xBBBB};
	b.TechnoClass::vt_entry_2C8(&d, &t.Target);
	Check("techno out of reach: 0xE000, padding 0", d.Raw == 0xE000 && d.Padding == 0);
	CheckIs("techno: the first weapon", b.LastWeaponIndex, 0);
	CheckIs("techno: the first weapon's muzzle", b.LastMuzzleWeapon, 0);

	t.Gun.Speed = 55;
	d = DirStruct{0xAAAA, 0xBBBB};
	b.TechnoClass::vt_entry_2C8(&d, &t.Target);
	int const run = FPU::Ftol(Math::sqrt(250000.0));
	DirStruct expected{0, 0};
	Check("techno in reach (oracle reaches)", Ballistics::FindDirection(false, 55, run, 0, 6.0, &expected));
	Check("techno in reach: the arc (oracle)", d.Raw == expected.Raw && d.Padding == expected.Padding);

	// A Floater projectile: half the gravity (3), so 54 reaches.
	t.Gun.Speed = 54;
	t.Shell.Floater = true;
	d = DirStruct{0xAAAA, 0xBBBB};
	b.TechnoClass::vt_entry_2C8(&d, &t.Target);
	Check("techno floater (oracle reaches)", Ballistics::FindDirection(false, 54, run, 0, 3.0, &expected));
	Check("techno floater: the arc under gravity 3 (oracle)", d.Raw == expected.Raw);
	t.Shell.Floater = false;

	// Multiple turrets: the current weapon's muzzle and weapon.
	t.Type.TurretCount = 2;
	b.CurrentWeaponNumber = 1;
	b.TechnoClass::vt_entry_2C8(&d, &t.Target);
	CheckIs("techno turrets: the current weapon", b.LastWeaponIndex, 1);
	CheckIs("techno turrets: its muzzle", b.LastMuzzleWeapon, 1);

	// The parameter only decides "no target": the aim is Target's.
	b.Target = nullptr;
	t.Type.TurretCount = 0;
	t.Gun.Speed = 55;
	b.Muzzle = CoordStruct{-300, -400, 0}; // Target's zero aim is 300 east, 400 south of it
	d = DirStruct{0xAAAA, 0xBBBB};
	b.TechnoClass::vt_entry_2C8(&d, &t.Target);
	DirStruct zero{0, 0};
	Ballistics::FindDirection(false, 55, run, 0, 6.0, &zero);
	Check("techno no Target: the same arc from 500 away (oracle)", d.Raw == zero.Raw);
}

} // namespace

int main()
{
	RulesToTheEnd(); // building types die announcing themselves to the rules
	world = new World;
	things = new Things; // never deleted
	things->PsiWarn = &Named(0, "PSIWARN");
	things->PulseBall = &Named(1, "PULSBALL");
	things->TakeOff = &Named(2, "NUKETAKE");
	AnimTypeClass ** const oldItems = AnimTypeClass::ArrayItems;
	int const oldCount = AnimTypeClass::ArrayCount;
	AnimTypeClass::ArrayItems = typeItems;
	AnimTypeClass::ArrayCount = 3;
	things->SuperItems[0] = &things->Super;
	SuperWeaponTypeClass ** const oldSupers = SuperWeaponTypeClass::ArrayItems;
	int const oldSuperCount = SuperWeaponTypeClass::ArrayCount;
	SuperWeaponTypeClass::ArrayItems = things->SuperItems;
	SuperWeaponTypeClass::ArrayCount = 1;
	Platform_RegisterComClass(BulletClassId, MakeShot);
	anims = AnimClass::Array.Count;
	destroyed = DestroyedObjects.Count;
	things->Building = new Silo; // never deleted

	TestSiloLaunch();
	TestSiloClone();
	TestSiloOpen();
	TestSiloNoProjectile();
	TestSiloRefused();
	TestSiloClose();
	TestOtherStatusesAndBuildings();
	TestEmpAim();
	TestEmpBall();
	TestEmpRefusals();
	TestEmpFire();
	TestEmpNoArc();
	TestEmpLevel();
	TestPitchLaser();
	TestPitchEmp();
	TestPitchTechno();

	Fresh(); // the animations dropped
	Retire(*things->Building);
	Platform_ClearComClasses();
	AnimTypeClass::ArrayItems = oldItems;
	AnimTypeClass::ArrayCount = oldCount;
	SuperWeaponTypeClass::ArrayItems = oldSupers;
	SuperWeaponTypeClass::ArrayCount = oldSuperCount;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w19a_buildingmissile: all passed\n");
	return 0;
}
