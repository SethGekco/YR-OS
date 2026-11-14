// VERIFIES 0x661EC0
// VERIFIES 0x6635C0
// VERIFIES 0x6633D0
// VERIFIES 0x663410
// VERIFIES 0x6635B0
// VERIFIES 0x661F50
// VERIFIES 0x661F90
// VERIFIES 0x661FB0
// VERIFIES 0x6632E0
// VERIFIES 0x6633C0
// VERIFIES 0x663460
// VERIFIES 0x661FE0
// VERIFIES 0x663470
// VERIFIES 0x6620F0
// VERIFIES 0x663030
// The missile locomotor's small slots and its position ahead (0x661FE0).
// Expected values by hand from the pseudocode and the disassembly; the
// x87 rounds toward zero (runtime/fpu.h). The position ahead uses level
// and vertical flight on the cardinal headings, whose sines and cosines
// the game's tables give exactly (1.0, 0, and the table's tiny sin(pi)
// residue for the cosine of the quarter turn; checked with a Python model
// of the tables, src/runtime/math.cpp's generation).
#include "w12n_common.h"
#include "w12a_typerules.h"

#include "aircraft/aircraftclass.h"
#include "aircraft/aircrafttrackerclass.h"
#include "aircrafttype/aircrafttypeclass.h"
#include "cell/cellclass.h"
#include "game/initialvalues.h"
#include "graphics/matrix3dmath.h"
#include "locomotion/rocketlocomotionclass.h"
#include "map/mapclass.h"
#include "rules/rulesclass.h"
#include "types/warheadtypeclass.h"

#include <limits>

using namespace W12n;

namespace {

World * world = nullptr;

struct Things
{
	AircraftTypeClass V3;
	AircraftTypeClass Dread;
	AircraftTypeClass Other;
	FakeAircraft Missile;
	RocketLocomotionClass Loco;
};

constexpr int Frame = 100;
constexpr double HalfPi = 0x1.921fb54442d18p+0; // 0x7E2820

void Ready(Things & t, AircraftTypeClass * type)
{
	world->Reset();
	Unsorted::CurrentFrame = Frame;
	RulesClass & rules = world->Rules;
	rules.V3Rocket = RocketStruct{};
	rules.V3Rocket.Type = &t.V3;
	rules.V3Rocket.PauseFrames = 10;
	rules.V3Rocket.TiltFrames = 20;
	rules.V3Rocket.PitchInitial = 0.5f;
	rules.CMisl = RocketStruct{};
	rules.CMisl.Type = &t.Dread;
	rules.CMisl.PauseFrames = 0;
	rules.CMisl.TiltFrames = 6;
	rules.CMisl.PitchInitial = 1.0f;
	rules.DMisl = RocketStruct{};
	rules.DMisl.Type = nullptr;
	rules.DMisl.PauseFrames = 3;
	rules.DMisl.TiltFrames = 4;
	rules.DMisl.PitchInitial = 0.25f;
	t.Missile.Type = type;
	t.Missile.PrimaryFacing = FacingClass(4);
	t.Missile.PrimaryFacing.SetCurrent(Dir(0));
	Place(t.Missile, CoordStruct{1000, 2000, 300});
	t.Loco.~RocketLocomotionClass();
	new (&t.Loco) RocketLocomotionClass();
	t.Loco.Link_To_Object(&t.Missile);
}

bool Is(CoordStruct const & coord, int x, int y, int z)
{
	return coord.X == x && coord.Y == y && coord.Z == z;
}

void TestBasics(Things & t)
{
	Ready(t, &t.V3);
	RocketLocomotionClass & loco = t.Loco;
	Check("ctor: no destination", Is(loco.MovingDestination, 0, 0, 0));
	Check("ctor: mission timer", loco.MissionTimer.StartTime == Frame && loco.MissionTimer.TimeLeft == 0
		&& loco.MissionRate == 0);
	Check("ctor: trailer timer", loco.TrailerTimer.StartTime == Frame && loco.TrailerTimer.TimeLeft == 0);
	Check("ctor: state, speed, pitch", loco.MissionState == 0 && loco.CurrentSpeed == 0.0 && loco.CurrentPitch == 0.0f
		&& loco.unknown_58 == 0 && !loco.SpawnerIsElite);
	Check("ctor: flag set", loco.unknown_bool_4C);
	CheckIs("size", loco.Size(), 0x60);
	ClassID id{};
	CheckIs("class id: no buffer", loco.GetClassID(nullptr), static_cast<long>(0x80004003u));
	CheckIs("class id: ok", loco.GetClassID(&id), 0);
	Check("class id: {B7B49766-E576-11D3-9BD9-00104B972FE8}",
		SameId(id, 0xB7B49766u, 0xE576, 0x11D3, {0x9B, 0xD9, 0x00, 0x10, 0x4B, 0x97, 0x2F, 0xE8}));
	CheckIs("layer: air", static_cast<int>(loco.In_Which_Layer()), static_cast<int>(Layer::Air));

	Check("no destination: not moving", !loco.Is_Moving() && Is(loco.Destination(), 0, 0, 0));
	loco.MovingDestination = CoordStruct{0, 0, 1};
	Check("a destination: moving", loco.Is_Moving() && Is(loco.Destination(), 0, 0, 1));
	for (int s = 0; s < 8; ++s) {
		loco.MissionState = s;
		Check("moving now: states 3 to 5", loco.Is_Moving_Now() == (s >= 3 && s <= 5));
	}
	// Stop_Moving does nothing.
	loco.MissionState = 4;
	loco.Stop_Moving();
	Check("stop: nothing", loco.MissionState == 4 && Is(loco.MovingDestination, 0, 0, 1));
}

void TestMoveTo(Things & t)
{
	// A V3 rocket: the pause first.
	Ready(t, &t.V3);
	RocketLocomotionClass & loco = t.Loco;
	Unsorted::CurrentFrame = 150;
	loco.Move_To(CoordStruct{5000, 6000, 0});
	Check("V3: pausing", loco.MissionState == 1);
	Check("V3: the pause on the timer", loco.MissionTimer.StartTime == 150 && loco.MissionTimer.TimeLeft == 10
		&& loco.MissionRate == 10);
	Check("V3: pitch 0.5 * pi / 2", loco.CurrentPitch == FPU::Chop_To_Float(0x1.921fb54442d18p-1));
	Check("V3: destination", Is(loco.MovingDestination, 5000, 6000, 0));
	// A rocket on its way ignores another order.
	Unsorted::CurrentFrame = 160;
	loco.MissionState = 4;
	loco.Move_To(CoordStruct{1, 1, 1});
	Check("V3 under way: ignored", loco.MissionState == 4 && loco.MissionTimer.StartTime == 150
		&& Is(loco.MovingDestination, 5000, 6000, 0));

	// A Dreadnought missile: no pause, the tilt straight away.
	Ready(t, &t.Dread);
	loco.Move_To(CoordStruct{7, 8, 9});
	Check("CMisl: tilting", loco.MissionState == 2 && loco.MissionTimer.TimeLeft == 6 && loco.MissionRate == 6);
	Check("CMisl: pitch pi / 2", loco.CurrentPitch == FPU::Chop_To_Float(HalfPi));

	// Any other type flies as a DMisl.
	Ready(t, &t.Other);
	loco.Move_To(CoordStruct{7, 8, 9});
	Check("other: the DMisl's pause", loco.MissionState == 1 && loco.MissionTimer.TimeLeft == 3 && loco.MissionRate == 3);
	Check("other: pitch 0.25 * pi / 2", loco.CurrentPitch == FPU::Chop_To_Float(0x1.921fb54442d18p-2));
	// With no pause it tilts for TiltFrames.
	world->Rules.DMisl.PauseFrames = 0;
	loco.MovingDestination = CoordStruct{0, 0, 0};
	loco.Move_To(CoordStruct{7, 8, 9});
	Check("other, no pause: tilting", loco.MissionState == 2 && loco.MissionTimer.TimeLeft == 4);
	// An order to the zero coordinate is taken, and the rocket is still
	// "not moving" afterwards.
	Ready(t, &t.Other);
	loco.Move_To(CoordStruct{0, 0, 0});
	Check("zero order: started but not moving", loco.MissionState == 1 && !loco.Is_Moving());
}

void TestPositionAfter(Things & t)
{
	Ready(t, &t.V3);
	RocketLocomotionClass & loco = t.Loco;
	CoordStruct result{-1, -1, -1};
	// Level, heading east (0x3FFF, which the code takes as no turn from
	// east): 100 ahead in X.
	t.Missile.PrimaryFacing.SetCurrent(Dir(0x3FFF));
	Check("level east: returns the buffer", loco.Position_After(&result, 100) == &result);
	Check("level east", Is(result, 1100, 2000, 300));
	// Level, heading north (direction 0): 100 less Y; the cosine of the
	// quarter turn is the table's residue, which adds nothing.
	t.Missile.PrimaryFacing.SetCurrent(Dir(0));
	loco.Position_After(&result, 100);
	Check("level north", Is(result, 1000, 1900, 300));
	// Straight up (pitch pi/2 as a float): the level part is that residue
	// times 100, truncated to 0; 100 up.
	loco.CurrentPitch = FPU::Chop_To_Float(HalfPi);
	t.Missile.PrimaryFacing.SetCurrent(Dir(0x3FFF));
	loco.Position_After(&result, 100);
	Check("straight up", Is(result, 1000, 2000, 400));
	// A negative distance goes back.
	loco.CurrentPitch = 0.0f;
	loco.Position_After(&result, -50);
	Check("level east, back 50", Is(result, 950, 2000, 300));
}

void TestStream(Things & t)
{
	Ready(t, &t.V3);
	RocketLocomotionClass & loco = t.Loco;
	loco.LinkedTo = nullptr;
	loco.Owner = nullptr;
	loco.MovingDestination = CoordStruct{1, 2, 3};
	loco.MissionTimer.StartTime = 40;
	loco.MissionTimer.TimeLeft = 12;
	loco.MissionRate = 12;
	loco.TrailerTimer.StartTime = 41;
	loco.TrailerTimer.TimeLeft = 3;
	loco.MissionState = 4;
	loco.CurrentSpeed = 37.5;
	loco.unknown_bool_4C = false;
	loco.SpawnerIsElite = true;
	loco.CurrentPitch = 0.75f;
	loco.unknown_58 = 1234;
	ByteStream out;
	CheckIs("save: ok", loco.LocomotionClass::Save(&out, 1), 0);
	CheckIs("save: id and 0x60 bytes", static_cast<long long>(out.Bytes.size()), 4 + 0x60);
	Check("save: vtables", out.Word(4) == 0x7F0BE8u && out.Word(8) == 0x7F0B1Cu);
	CheckIs("save: state", out.Word(4 + 0x40), 4);
	ClearSwizzles();
	Unsorted::CurrentFrame = 500;
	RocketLocomotionClass * const in = new RocketLocomotionClass();
	out.Position = 0;
	CheckIs("load: ok", in->Load(&out), 0);
	Check("load: fields", Is(in->MovingDestination, 1, 2, 3) && in->MissionTimer.StartTime == 40
		&& in->MissionTimer.TimeLeft == 12 && in->MissionRate == 12 && in->MissionState == 4
		&& in->CurrentSpeed == 37.5 && !in->unknown_bool_4C && in->SpawnerIsElite && in->CurrentPitch == 0.75f
		&& in->unknown_58 == 1234);
	Check("load: trailer timer made anew", in->TrailerTimer.StartTime == 500 && in->TrailerTimer.TimeLeft == 0);
	ClearSwizzles();
	delete in;
	Unsorted::CurrentFrame = Frame;
}

// The matrix LocomotionClass::Draw_Matrix (0x55A730, separately verified)
// makes for the missile's facing, turned about Y by -pitch when pitched.
Matrix3D Expected(RocketLocomotionClass & loco, float pitch)
{
	Matrix3D matrix = loco.LocomotionClass::Draw_Matrix(nullptr);
	if (pitch != 0.0f) {
		Matrix3D_RotateY(&matrix, -pitch);
	}
	return matrix;
}

void TestDrawMatrix(Things & t)
{
	Ready(t, &t.V3);
	RocketLocomotionClass & loco = t.Loco;
	world->Rules.V3Rocket.PitchFinal = 0.25f;
	// Facing east: direction 8 of 32 ((0x4000 >> 10) + 1 >> 1).
	t.Missile.PrimaryFacing.SetCurrent(Dir(0x4000));
	VoxelIndexKey key;
	// Level: the facing's turn only; the facing ORed into the key, which
	// is not shifted (unlike LocomotionClass's).
	key.Value = 5;
	Check("level: the base's matrix", SameMatrix(loco.Draw_Matrix(&key), Expected(loco, 0.0f)));
	CheckIs("level: key 5 | 8", key.Value, 13);
	Check("level, no key", SameMatrix(loco.Draw_Matrix(nullptr), Expected(loco, 0.0f)));

	// At the final pitch (as Chop_To_Float stores it): 0x40.
	float const final = FPU::Chop_To_Float(FPU::Chop_Multiply(0.25, HalfPi));
	loco.CurrentPitch = final;
	key.Value = 0;
	Check("final pitch: turned about Y", SameMatrix(loco.Draw_Matrix(&key), Expected(loco, final)));
	CheckIs("final pitch: key 0x40 | 8", key.Value, 0x48);
	Check("final pitch, no key", SameMatrix(loco.Draw_Matrix(nullptr), Expected(loco, final)));

	// At the initial pitch as Move_To stores it: the float differs from
	// the double product it is compared with (0.5 * pi / 2 is not a
	// float), so the key is spoiled, and the facing still ORed in (-1).
	float const initial = FPU::Chop_To_Float(FPU::Chop_Multiply(0.5, HalfPi));
	Check("initial pitch: the float is not the product", static_cast<double>(initial) != FPU::Chop_Multiply(0.5, HalfPi));
	loco.CurrentPitch = initial;
	key.Value = 0;
	loco.Draw_Matrix(&key);
	CheckIs("initial pitch as stored: spoiled", key.Value, -1);
	// A pitch between the two: spoiled.
	loco.CurrentPitch = 0.3f;
	key.Value = 2;
	Check("between: turned", SameMatrix(loco.Draw_Matrix(&key), Expected(loco, 0.3f)));
	CheckIs("between: spoiled", key.Value, -1);

	// An initial pitch the product equals: an infinite one. 0x20, and the
	// final pitch is not looked at.
	world->Rules.V3Rocket.PitchInitial = std::numeric_limits<float>::infinity();
	world->Rules.V3Rocket.PitchFinal = std::numeric_limits<float>::infinity();
	loco.CurrentPitch = std::numeric_limits<float>::infinity();
	t.Missile.PrimaryFacing.SetCurrent(Dir(0x0C00)); // direction 2
	key.Value = 0x100;
	loco.Draw_Matrix(&key);
	CheckIs("infinite initial pitch: 0x20 | 2", key.Value, 0x122);
	// A NaN initial pitch compares "equal" (unordered) to any pitch.
	world->Rules.V3Rocket.PitchInitial = std::numeric_limits<float>::quiet_NaN();
	world->Rules.V3Rocket.PitchFinal = 0.25f;
	loco.CurrentPitch = 0.3f;
	key.Value = 0;
	loco.Draw_Matrix(&key);
	CheckIs("NaN initial pitch: 0x20 | 2", key.Value, 0x22);
	// A NaN pitch is level.
	world->Rules.V3Rocket.PitchInitial = 0.5f;
	loco.CurrentPitch = std::numeric_limits<float>::quiet_NaN();
	key.Value = 1;
	Check("NaN pitch: level", SameMatrix(loco.Draw_Matrix(&key), Expected(loco, 0.0f)));
	CheckIs("NaN pitch: key 1 | 2", key.Value, 3);

	// The struct is the linked type's: a Dreadnought missile at the CMisl
	// final pitch.
	Ready(t, &t.Dread);
	world->Rules.CMisl.PitchFinal = 0.5f;
	t.Loco.CurrentPitch = initial; // 0.5 * pi / 2 as a float
	key.Value = 0;
	t.Loco.Draw_Matrix(&key);
	CheckIs("CMisl: its final pitch: 0x40", key.Value, 0x40);
	world->Rules.CMisl.PitchFinal = 0.0f;
}

// The blast world: a warhead per kind (V3, DMisl, CMisl, and their elite
// ones), each with an explosion list of one type of its own.
struct Blasts
{
	Blasts()
	{
		for (int i = 0; i < 6; ++i) {
			Types[i].End = 10;
			Types[i].Rate = 1;
			Items[i] = &Types[i];
			Lent[i] = new LentArray<AnimTypeClass *>(Warheads[i].AnimList, &Items[i], 1);
		}
		RulesClass & rules = world->Rules;
		rules.V3Warhead = &Warheads[0];
		rules.V3EliteWarhead = &Warheads[1];
		rules.DMislWarhead = &Warheads[2];
		rules.DMislEliteWarhead = &Warheads[3];
		rules.CMislWarhead = &Warheads[4];
		rules.CMislEliteWarhead = &Warheads[5];
	}
	~Blasts()
	{
		RulesClass & rules = world->Rules;
		rules.V3Warhead = rules.V3EliteWarhead = rules.DMislWarhead = rules.DMislEliteWarhead = nullptr;
		rules.CMislWarhead = rules.CMislEliteWarhead = nullptr;
		for (int i = 0; i < 6; ++i) {
			delete Lent[i];
		}
	}
	AnimTypeClass Types[6];
	AnimTypeClass * Items[6];
	WarheadTypeClass Warheads[6];
	LentArray<AnimTypeClass *> * Lent[6];
};

// The animations made since `anims` taken off the map (out of the display
// layers; Limbo acts only in a running game) and dropped.
void Drop(int anims, int destroyed)
{
	Game::IsActive = true;
	for (int i = anims; i < AnimClass::Array.Count; ++i) {
		AnimClass::Array.Items[i]->Limbo();
	}
	Game::IsActive = false;
	DropAnims(anims, destroyed);
}

bool Tracked(TechnoClass * object)
{
	for (auto & row : AircraftTrackerClass::Instance.TrackerVectors) {
		for (auto & list : row) {
			for (int i = 0; i < list.Count; ++i) {
				if (list.Items[i] == object) {
					return true;
				}
			}
		}
	}
	return false;
}

// One explosion: the animation it made (null when it made none or more
// than one), the missile's UnInit counted.
AnimClass * Blast(Things & t, int anims, int destroyed, int & uninits)
{
	int const before = t.Missile.UnInits;
	Game::IsActive = true;
	t.Loco.Explode();
	Game::IsActive = false;
	uninits = t.Missile.UnInits - before;
	AnimClass * const anim = AnimClass::Array.Count == anims + 1 ? AnimClass::Array.Items[anims] : nullptr;
	(void)destroyed;
	return anim;
}

void TestExplode(Things & t)
{
	static Blasts * blasts = new Blasts;
	int const anims = AnimClass::Array.Count;
	int const destroyed = DestroyedObjects.Count;
	int uninits = 0;

	// A V3 rocket heading east, level, 100 long: the blast at its nose,
	// 100 leptons east.
	Ready(t, &t.V3);
	world->Rules.V3Rocket.BodyLength = 100;
	world->Rules.V3Rocket.Damage = 50;
	world->Rules.V3Rocket.EliteDamage = 80;
	t.Missile.PrimaryFacing.SetCurrent(Dir(0x3FFF));
	AircraftTrackerClass::Instance.Add(&t.Missile);
	Check("explode: tracked first", Tracked(&t.Missile));
	AnimClass * anim = Blast(t, anims, destroyed, uninits);
	Check("V3: one blast of the V3 warhead's", anim != nullptr && anim->Type == &blasts->Types[0]);
	Check("V3: at the nose", anim != nullptr && Is(anim->Location, 1100, 2000, 300));
	CheckIs("V3: the rocket gone (UnInit)", uninits, 1);
	Check("V3: out of the tracker", !Tracked(&t.Missile));
	Drop(anims, destroyed);

	// Elite: the elite warhead. (Ready empties the structs.)
	Ready(t, &t.V3);
	world->Rules.V3Rocket.EliteDamage = 80;
	t.Missile.PrimaryFacing.SetCurrent(Dir(0x3FFF));
	t.Loco.SpawnerIsElite = true;
	anim = Blast(t, anims, destroyed, uninits);
	Check("V3 elite: the elite warhead's blast", anim != nullptr && anim->Type == &blasts->Types[1]);
	Drop(anims, destroyed);

	// A Dreadnought missile flying north, straight down (pitch -pi/2 as a
	// float): the nose 100 below (the level part is the table's residue
	// times 100, truncated to 0).
	Ready(t, &t.Dread);
	world->Rules.CMisl.BodyLength = 100;
	world->Rules.CMisl.Damage = 30;
	t.Loco.CurrentPitch = -FPU::Chop_To_Float(HalfPi);
	anim = Blast(t, anims, destroyed, uninits);
	Check("CMisl: its warhead's blast", anim != nullptr && anim->Type == &blasts->Types[4]);
	Check("CMisl: below", anim != nullptr && Is(anim->Location, 1000, 2000, 200));
	Drop(anims, destroyed);
	Ready(t, &t.Dread);
	t.Loco.SpawnerIsElite = true;
	world->Rules.CMisl.EliteDamage = 30;
	anim = Blast(t, anims, destroyed, uninits);
	Check("CMisl elite", anim != nullptr && anim->Type == &blasts->Types[5]);
	Drop(anims, destroyed);

	// Any other type: the DMisl's.
	Ready(t, &t.Other);
	world->Rules.DMisl.Damage = 20;
	anim = Blast(t, anims, destroyed, uninits);
	Check("DMisl", anim != nullptr && anim->Type == &blasts->Types[2]);
	Drop(anims, destroyed);
	Ready(t, &t.Other);
	world->Rules.DMisl.EliteDamage = 20;
	t.Loco.SpawnerIsElite = true;
	anim = Blast(t, anims, destroyed, uninits);
	Check("DMisl elite", anim != nullptr && anim->Type == &blasts->Types[3]);
	Drop(anims, destroyed);

	// No damage: no type (SelectDamageAnimation), the animation is made
	// all the same; the rocket still goes.
	Ready(t, &t.Other);
	anim = Blast(t, anims, destroyed, uninits);
	Check("no damage: an animation without a type", anim != nullptr && anim->Type == nullptr);
	CheckIs("no damage: gone", uninits, 1);
	Drop(anims, destroyed);
}

void TestHasHit(Things & t)
{
	int const anims = AnimClass::Array.Count;
	int const destroyed = DestroyedObjects.Count;
	Ready(t, &t.V3);
	RocketLocomotionClass & loco = t.Loco;
	RocketStruct & rocket = world->Rules.V3Rocket;
	rocket.BodyLength = 100;
	rocket.Damage = 10;
	t.Missile.Height = 50;
	// Level at Z 300: the nose is at 300.
	auto hit = [&](int & uninits) {
		int const before = t.Missile.UnInits;
		Game::IsActive = true;
		bool const answer = loco.Has_Hit(rocket);
		Game::IsActive = false;
		uninits = t.Missile.UnInits - before;
		Drop(anims, destroyed);
		return answer;
	};
	int uninits = 0;
	loco.MovingDestination = CoordStruct{5000, 5000, 299};
	Check("above the destination: flying", !hit(uninits) && uninits == 0);
	loco.MovingDestination.Z = 300;
	Check("the nose at the destination's height: hit", hit(uninits) && uninits == 1);
	loco.MovingDestination.Z = 400;
	Check("below it: hit", hit(uninits) && uninits == 1);
	// Pitched up (pi/2 as a float; the table's sine is 1.0): the nose is
	// 100 higher.
	loco.CurrentPitch = FPU::Chop_To_Float(HalfPi);
	loco.MovingDestination.Z = 399;
	Check("pitched up: the nose at 400, above 399", !hit(uninits) && uninits == 0);
	loco.MovingDestination.Z = 400;
	Check("pitched up: 400 hit", hit(uninits) && uninits == 1);
	loco.CurrentPitch = 0.0f;
	// On the ground (the fake's height): hit.
	loco.MovingDestination.Z = 0;
	t.Missile.Height = 0;
	Check("on the ground: hit", hit(uninits) && uninits == 1);
	t.Missile.Height = -5;
	Check("below the ground: hit", hit(uninits) && uninits == 1);
	t.Missile.Height = 50;

	// Over a bridge head cell (its height 0 in the flat world): within a
	// bridge's height of a destination at that height.
	CellClass * const cell = MapClass::Instance.GetCellAt(CellStruct{3, 7}); // the missile's cell
	CoordStruct centre;
	cell->GetCoords(&centre);
	CheckIs("bridge: the cell's height", centre.Z, 0);
	unsigned const flags = cell->Flags;
	cell->Flags |= static_cast<unsigned>(CellFlag::BridgeHead);
	int const bridge = InitialValues::g_b04e6c;
	Check("bridge: a bridge's height above 0", bridge > 0);
	loco.MovingDestination.Z = 0;
	t.Missile.Location.Z = bridge;
	Check("bridge: the nose a bridge's height up: hit", hit(uninits) && uninits == 1);
	t.Missile.Location.Z = bridge + 1;
	Check("bridge: one higher: flying", !hit(uninits) && uninits == 0);
	// A destination at another height: no bridge rule.
	loco.MovingDestination.Z = 1;
	t.Missile.Location.Z = 2;
	Check("bridge: destination off the cell's height: flying", !hit(uninits) && uninits == 0);
	cell->Flags = flags;
	loco.MovingDestination.Z = 0;
	t.Missile.Location.Z = bridge;
	Check("no bridge head: flying", !hit(uninits) && uninits == 0);
	t.Missile.Location.Z = 300;
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	world = new World;
	Things * const things = new Things;
	TestBasics(*things);
	TestMoveTo(*things);
	TestPositionAfter(*things);
	TestStream(*things);
	TestDrawMatrix(*things);
	TestExplode(*things);
	TestHasHit(*things);
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
