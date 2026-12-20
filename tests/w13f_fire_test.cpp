// VERIFIES 0x415EE0
// An aircraft's shot (slot 243, wave 13a), on the wave 10a ground, around
// TechnoClass::Fire 0x6FDD50 (converted), whose projectile comes from a
// recorded class factory: its launch (slot 124) records the velocity and
// keeps it, as BulletClass::MoveTo does.
// Expected values: the final velocities from a model of the disassembly
// (the steps below, over the converted Math callees and Pitch_Facing),
// held to hand-worked bounds on direction and length as well; the rest
// (paratrooper, kamikaze, reveal walk) by hand.
#include "w13f_common.h"
#include "w12a_typerules.h"

#include "bullet/bulletclass.h"
#include "bullettype/bullettypeclass.h"
#include "housetype/housetypeclass.h"
#include "ini/cciniclass.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "platform/com.h"
#include "rules/rulesclass.h"
#include "runtime/fixes.h"
#include "runtime/math.h"
#include "session/sessionclass.h"
#include "types/warheadtypeclass.h"
#include "types/weapontypeclass.h"

#include <cmath>
#include <cstring>
#include <cstdio>
#include <vector>

using namespace W13f;

namespace {

World * world = nullptr;

// A locomotor whose apparent speed (slot 33) the test sets.
struct Engine : Motor
{
	int OPENYR_SYSTEM_CALL Apparent_Speed() override { return Speed; }
	int Speed = 40;
};

// The projectile: its launch is recorded and kept as the velocity.
struct Shot : TypedFakeBullet
{
	bool MoveTo(CoordStruct const &, Vector3D<double> const & velocity) override
	{
		++Launches;
		Launched = velocity;
		Velocity = velocity;
		return true;
	}
	int Launches = 0;
	Vector3D<double> Launched{};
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

// A passenger the paratrooper drop is refused for (its cell taken).
struct Rider : Passenger
{
	void Undiscover() override { ++Undiscovers; }
	int Undiscovers = 0;
};

struct Things
{
	HouseTypeClass Country;
	HouseClass House;
	HouseClass Enemy;
	AircraftTypeClass Type;
	UnitTypeClass TargetType;
	UnitTypeClass RiderType;
	WeaponTypeClass Gun;
	WeaponTypeClass Other;
	WarheadTypeClass Warhead;
	BulletTypeClass Shell;
	Plane Jet;
	Vehicle Target;
	Rider Cargo;
	Engine Loco;
	Things()
	{
		House.Type = &Country;
		Enemy.Type = &Country;
		House.ArrayIndex = 0;
		Enemy.ArrayIndex = 1;
		for (WeaponTypeClass * weapon : {&Gun, &Other}) {
			weapon->Projectile = &Shell;
			weapon->Warhead = &Warhead;
			weapon->Range = 0x2000;
			weapon->Damage = 50;
			weapon->Burst = 1;
		}
		Gun.Speed = 100;
		Other.Speed = 30;
		Type.Weapon[0].WeaponType = &Gun;
		Type.Weapon[1].WeaponType = &Other;
		Type.Strength = 100;
		TargetType.Strength = 100;
		Jet.Type = &Type;
		Jet.Owner = &House;
		Target.Type = &TargetType;
		Target.Owner = &Enemy;
		Cargo.Type = &RiderType;
		Cargo.Owner = &House;
	}
	~Things()
	{
		Jet.Target = nullptr;
		Jet.Locomotor = nullptr;
		Jet.Passengers.FirstPassenger = nullptr;
		Jet.Passengers.NumPassengers = 0;
		Jet.Type = nullptr;
		Jet.Owner = nullptr;
		Target.Type = nullptr;
		Target.Owner = nullptr;
		Cargo.NextObject = nullptr;
		Cargo.Type = nullptr;
		Cargo.Owner = nullptr;
		Type.Weapon[0].WeaponType = nullptr;
		Type.Weapon[1].WeaponType = nullptr;
	}
};

// The jet at (7, 7) on the ground's height, the target two cells east,
// all cells mapped (nothing shrouded), the shot ready.
void Ready(Things & t, Shot & shot)
{
	world->Reset();
	for (int y = 0; y < World::Side; ++y) {
		for (int x = 0; x < World::Side; ++x) {
			world->At(x, y).Flags |= static_cast<unsigned>(CellFlag::IsPlot);
			world->At(x, y).AltFlags = static_cast<unsigned>(AltCellFlag::Mapped);
		}
	}
	Place(t.Jet, Centre(7, 7));
	Place(t.Target, Centre(9, 7));
	t.Jet.Target = &t.Target;
	t.Jet.Locomotor = &t.Loco;
	t.Jet.Ammo = -1;
	t.Jet.IsKamikaze = false;
	t.Jet.UnInits = 0;
	t.Jet.SecondaryFacing = FacingClass(4);
	t.Jet.SecondaryFacing.SetCurrent(Dir(0x3FFF));
	t.Jet.Passengers.FirstPassenger = nullptr;
	t.Jet.Passengers.NumPassengers = 0;
	t.Shell.ROT = 0;
	t.Loco.Speed = 40;
	t.Loco.Moving = false;
	shot.Launches = 0;
	shot.Launched = Vector3D<double>{};
	shot.Velocity = Vector3D<double>{};
	nextShot = &shot;
	shotsMade = 0;
}

// The model: the steps of 0x415EE0 written out again.
double Radians(int raw)
{
	return FPU::Chop_Multiply(static_cast<double>(static_cast<int>(static_cast<short>(raw)) - 0x3FFF), -0x1.9222d989f5e57p-14);
}

int Raw(double radians)
{
	return static_cast<unsigned short>(FPU::Ftol(FPU::Chop_Multiply(FPU::Chop_Subtract(radians, 0x1.921fb54442d18p+0),
		-0x1.45f07af68ecefp+13)));
}

void ModelScale(Vector3D<double> & v, double speed)
{
	if (v.X == 0.0 && v.Y == 0.0 && v.Z == 0.0) {
		v.X = 100.0;
	}
	double const k = FPU::Chop_Divide(speed, Math::Length(v));
	v = Vector3D<double>{FPU::Chop_Multiply(k, v.X), FPU::Chop_Multiply(k, v.Y), FPU::Chop_Multiply(k, v.Z)};
}

void ModelPitch(Vector3D<double> & v, double pitch)
{
	DirStruct now;
	AircraftClass::Pitch_Facing(&now, v);
	double const current = Radians(now.Raw);
	double const length = Math::Length(v);
	if (current != 0.0 && current == current) {
		v.X = FPU::Chop_Divide(v.X, Math::cos(current));
		v.Y = FPU::Chop_Divide(v.Y, Math::cos(current));
	}
	v.X = FPU::Chop_Multiply(Math::cos(pitch), v.X);
	v.Y = FPU::Chop_Multiply(Math::cos(pitch), v.Y);
	v.Z = FPU::Chop_Multiply(Math::sin(pitch), length);
}

void ModelTurn(Vector3D<double> & v, int facing)
{
	Vector2D<double> flat{v.X, v.Y};
	if (flat.X == 0.0 && flat.Y == 0.0) {
		flat.X = 100.0;
	}
	double const across = Math::Length(flat);
	v.X = FPU::Chop_Multiply(Math::cos(Radians(facing)), across);
	v.Y = -FPU::Chop_Multiply(Math::sin(Radians(facing)), across);
}

bool Same(Vector3D<double> const & a, Vector3D<double> const & b)
{
	return a.X == b.X && a.Y == b.Y && a.Z == b.Z;
}

bool Near(Vector3D<double> const & v, double x, double y, double z, double within)
{
	return std::fabs(v.X - x) <= within && std::fabs(v.Y - y) <= within && std::fabs(v.Z - z) <= within;
}

double Length(Vector3D<double> const & v)
{
	return std::sqrt(v.X * v.X + v.Y * v.Y + v.Z * v.Z);
}

void TestStraight(Things & t)
{
	static Shot shot;
	Ready(t, shot);
	Check("straight: the shot", t.Jet.Fire(&t.Target, 0) == &shot && shotsMade == 1 && shot.Launches == 1);
	Vector3D<double> model = shot.Launched;
	ModelScale(model, 40.0);
	ModelPitch(model, Radians(0x4000));
	ModelTurn(model, 0x3FFF);
	Check("straight: the model's velocity", Same(shot.Velocity, model));
	// By hand: east (facing 0x3FFF), level, the apparent speed long.
	Check("straight: east, level, 40 a frame", Near(shot.Velocity, 40.0, 0.0, 0.0, 0.5));
	Check("straight: no kamikaze, no UnInit", t.Jet.UnInits == 0);

	// Its body turned north (0): north whatever the launch was.
	Ready(t, shot);
	t.Jet.SecondaryFacing.SetCurrent(Dir(0));
	t.Loco.Speed = 64;
	t.Jet.Fire(&t.Target, 0);
	model = shot.Launched;
	ModelScale(model, 64.0);
	ModelPitch(model, Radians(0x4000));
	ModelTurn(model, 0);
	Check("straight, north: the model's velocity", Same(shot.Velocity, model));
	Check("straight, north: -Y, 64 a frame", Near(shot.Velocity, 0.0, -64.0, 0.0, 0.8));

	// FIX AircraftFireNoLocomotor: without a locomotor the length is kept
	// (the executable raises E_POINTER).
	if constexpr (Fixes::Enabled) {
		Ready(t, shot);
		t.Jet.Locomotor = nullptr;
		t.Jet.Fire(&t.Target, 0);
		model = shot.Launched;
		ModelPitch(model, Radians(0x4000));
		ModelTurn(model, 0x3FFF);
		Check("straight, no locomotor: not scaled", Same(shot.Velocity, model)
			&& std::fabs(Length(shot.Velocity) - Length(shot.Launched)) <= 0.02 * Length(shot.Launched));
	}
}

// LIBRARY Delta6 Vertical.AircraftFix= (Phobos 0.5): a Vertical= shot an
// aircraft fires drops straight down, its launch length kept; Delta 5 and
// Vertical.AircraftFix=no keep gamemd's level turn along the body.
void TestVerticalDrop(Things & t)
{
	static Shot shot;
	CCINIClass ini;
	std::strcpy(t.Shell.ID, "W13FVERT");
	auto choose = [&](Library::Id id) {
		Library::Clear();
		Library::Select(id);
		Library::Read_Bullet_Type(&t.Shell, &ini);
	};
	auto fire = [&](int rot) {
		Ready(t, shot);
		t.Shell.ROT = rot;
		t.Shell.Vertical = true;
		t.Jet.Fire(&t.Target, 0);
		t.Shell.Vertical = false;
		t.Shell.ROT = 0;
	};
	auto dropped = [&]() {
		return shot.Launches == 1 && shot.Velocity.X == 0.0 && shot.Velocity.Y == 0.0
			&& std::fabs(shot.Velocity.Z + Length(shot.Launched)) <= 1e-9 && Length(shot.Launched) > 0.0;
	};
	choose(Library::Id::Delta5);
	fire(0);
	Check("vertical, delta5: level along the body", Near(shot.Velocity, 40.0, 0.0, 0.0, 0.5));
	choose(Library::Id::Delta6);
	fire(0);
	Check("vertical, delta6: straight down, as launched long", dropped());
	fire(1);
	Check("vertical, delta6, ROT 1: straight down too", dropped());
	ini.WriteString("W13FVERT", "Vertical.AircraftFix", "no");
	choose(Library::Id::Delta6);
	fire(0);
	Check("vertical, delta6, Vertical.AircraftFix=no: level along the body", Near(shot.Velocity, 40.0, 0.0, 0.0, 0.5));
	Library::Clear();
	Ready(t, shot);
	Check("vertical, none: a plain shot level", t.Jet.Fire(&t.Target, 0) == &shot
		&& Near(shot.Velocity, 40.0, 0.0, 0.0, 0.5));
	t.Shell.ID[0] = '\0';
}

void TestHoming(Things & t)
{
	static Shot shot;
	// ROT 1: at the target, 3 cells east, 4 south and 1000 lower.
	Ready(t, shot);
	t.Shell.ROT = 1;
	t.Jet.Location.Z = 1000;
	Place(t.Target, Centre(10, 11));
	Check("homing: the shot", t.Jet.Fire(&t.Target, 0) == &shot && shot.Launches == 1);
	Vector3D<double> model = shot.Launched;
	double const dx = 768.0;
	double const dy = 1024.0;
	double const dz = -1000.0;
	ModelTurn(model, Raw(Math::atan2(-dy, dx)));
	ModelPitch(model, Radians(Raw(Math::atan2(dz, Math::Length(Vector2D<double>{dx, dy})))));
	ModelScale(model, 100.0);
	Check("homing: the model's velocity", Same(shot.Velocity, model));
	// By hand: 100 along (768, 1024, -1000) / 1624.3.
	Check("homing: toward the target at weapon 0's speed", Near(shot.Velocity, 47.28, 63.04, -61.56, 1.5));

	// The second weapon fired: still weapon 0's Speed.
	Ready(t, shot);
	t.Shell.ROT = 1;
	t.Jet.Location.Z = 1000;
	Place(t.Target, Centre(10, 11));
	t.Jet.Fire(&t.Target, 1);
	Check("homing, weapon 1: weapon 0's speed", Same(shot.Velocity, model) && shot.WeaponType == &t.Other);

	// FIX AircraftFireNoWeapon: weapon 0 gone, the length is kept (the
	// executable reads its Speed through null).
	if constexpr (Fixes::Enabled) {
		Ready(t, shot);
		t.Shell.ROT = 1;
		t.Jet.Location.Z = 1000;
		Place(t.Target, Centre(10, 11));
		t.Type.Weapon[0].WeaponType = nullptr;
		t.Jet.Fire(&t.Target, 1);
		t.Type.Weapon[0].WeaponType = &t.Gun;
		Check("homing, no weapon 0: not scaled", std::fabs(Length(shot.Velocity) - Length(shot.Launched))
			<= 0.02 * Length(shot.Launched) + 0.02);
	}
	// LIBRARY Delta4 (Phobos 0.4.0.1's fix, a FeedbackWeapon= conversion):
	// the same in every build in the Delta 4 series.
	Library::Clear();
	Library::Select(Library::Id::Delta4);
	Ready(t, shot);
	t.Shell.ROT = 1;
	t.Jet.Location.Z = 1000;
	Place(t.Target, Centre(10, 11));
	t.Type.Weapon[0].WeaponType = nullptr;
	t.Jet.Fire(&t.Target, 1);
	t.Type.Weapon[0].WeaponType = &t.Gun;
	Library::Clear();
	Check("delta4, homing, no weapon 0: not scaled", std::fabs(Length(shot.Velocity) - Length(shot.Launched))
		<= 0.02 * Length(shot.Launched) + 0.02);

	// ROT 2 is left as launched.
	Ready(t, shot);
	t.Shell.ROT = 2;
	t.Jet.Fire(&t.Target, 0);
	Check("homing, ROT 2: as launched", Same(shot.Velocity, shot.Launched));
	t.Shell.ROT = 0;
}

void TestParatrooper(Things & t)
{
	static Shot shot;
	Ready(t, shot);
	t.Jet.Ammo = 3;
	t.Jet.IsKamikaze = true;
	t.Cargo.Answers = {1}; // the cell taken: the drop is refused
	t.Cargo.Asked.clear();
	t.Cargo.Undiscovers = 0;
	t.Jet.Passengers.AddPassenger(&t.Cargo);
	Check("paratrooper: no shot", t.Jet.Fire(&t.Target, 0) == nullptr && shotsMade == 0);
	Check("paratrooper: the drop tried (Drop_Paratrooper), refused", t.Cargo.Asked.size() == 1
		&& t.Jet.Passengers.NumPassengers == 1 && t.Cargo.Undiscovers == 1 && t.Jet.Ammo == 3);
	Check("paratrooper: a kamikaze stays", t.Jet.UnInits == 0);
	t.Jet.Passengers.RemoveFirstPassenger();
	t.Cargo.NextObject = nullptr;
	// The list (+0x118) is asked, not the count (+0x114): a count without
	// a list fires (12-09: the conversion had asked the count).
	t.Jet.IsKamikaze = false;
	t.Jet.Passengers.NumPassengers = 1;
	int const shots = shotsMade;
	t.Cargo.Asked.clear();
	t.Jet.Fire(&t.Target, 0);
	Check("paratrooper: a count without a list fires, no drop", shotsMade == shots + 1 && t.Cargo.Asked.empty()
		&& t.Jet.Passengers.NumPassengers == 1);
	t.Jet.Passengers.NumPassengers = 0;
}

void TestKamikaze(Things & t)
{
	static Shot shot;
	Ready(t, shot);
	t.Jet.IsKamikaze = true;
	Check("kamikaze: the shot", t.Jet.Fire(&t.Target, 0) == &shot);
	CheckIs("kamikaze: gone after it", t.Jet.UnInits, 1);
	Ready(t, shot);
	t.Jet.IsKamikaze = true;
	nextShot = nullptr;
	Check("kamikaze, no shot: none", t.Jet.Fire(&t.Target, 0) == nullptr && shotsMade == 1);
	CheckIs("kamikaze, no shot: gone all the same", t.Jet.UnInits, 1);
}

// The cells RevealArea2 walked (their plot mark cleared).
std::vector<bool> Walked()
{
	std::vector<bool> walked;
	for (int y = 0; y < World::Side; ++y) {
		for (int x = 0; x < World::Side; ++x) {
			walked.push_back((world->At(x, y).Flags & static_cast<unsigned>(CellFlag::IsPlot)) == 0);
		}
	}
	return walked;
}

// Fires with the cell (x, y) shrouded; answers the cells walked.
std::vector<bool> FireShrouded(Things & t, int x, int y)
{
	static Shot shot;
	Ready(t, shot);
	if (x >= 0) {
		world->At(x, y).AltFlags = 0;
	}
	t.Jet.Fire(&t.Target, 0);
	return Walked();
}

// [General] AttackingAircraftSightRange at the constructor's 5 (the
// aircraft reads 5 until RulesClass declares it).
template<class Rules>
void SightOfFive(Rules & rules)
{
	if constexpr (requires { rules.AttackingAircraftSightRange; }) {
		rules.AttackingAircraftSightRange = 5;
	}
}

void TestReveal(Things & t)
{
	RulesClass & rules = *RulesClass::Instance;
	bool const savedHeight = rules.RevealByHeight;
	rules.RevealByHeight = false;
	SightOfFive(rules);
	HouseClass * const savedPlayer = HouseClass::CurrentPlayer;
	HouseClass::CurrentPlayer = &t.House;
	// A campaign: the player's house is the one controlled by a human.
	int const savedMode = SessionClass::Instance.GameMode;
	SessionClass::Instance.GameMode = 0;
	t.House.IsHumanPlayer = true;

	// What RevealArea2 walks by itself at the jet (radius 5, all rings,
	// height check), from (7, 7) on the ground.
	static Shot shot;
	Ready(t, shot);
	MapClass::Instance.RevealArea2(&t.Jet.Location, 5, &t.House, false, false, false, true, false);
	std::vector<bool> const around = Walked();
	std::vector<bool> const none(around.size(), false);
	Check("reveal: the walk is not empty", around != none);

	Check("reveal: nothing shrouded, nothing walked", FireShrouded(t, -1, 0) == none);
	Check("reveal: its own cell shrouded", FireShrouded(t, 7, 7) == around);
	Check("reveal: (+0x200, +0x200) shrouded", FireShrouded(t, 9, 9) == around);
	Check("reveal: (-0x200, -0x200) shrouded", FireShrouded(t, 5, 5) == around);
	Check("reveal: (+0x200, -0x200) shrouded", FireShrouded(t, 9, 5) == around);
	// Quirk kept: the fourth corner is never asked.
	Check("reveal: (-0x200, +0x200) not asked", FireShrouded(t, 5, 9) == none);
	// The target's place (two cells east, outside the corners).
	Check("reveal: the target's cell shrouded", FireShrouded(t, 9, 7) == around);

	// Not controlled by the player (RevealArea2 would still walk for the
	// current player's house): nothing.
	t.House.IsHumanPlayer = false;
	t.House.IsInPlayerControl = false;
	Check("reveal: not the player's, nothing", FireShrouded(t, 7, 7) == none);

	SessionClass::Instance.GameMode = savedMode;
	HouseClass::CurrentPlayer = savedPlayer;
	rules.RevealByHeight = savedHeight;
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	static World w;
	world = &w;
	Platform_RegisterComClass(BulletClassId, MakeShot);
	static Things things;
	TestStraight(things);
	TestVerticalDrop(things);
	TestHoming(things);
	TestParatrooper(things);
	TestKamikaze(things);
	TestReveal(things);
	nextShot = nullptr;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
