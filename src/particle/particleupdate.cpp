#include "particle/particleclass.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "game/globals.h"
#include "game/initialvalues.h"
#include "graphics/matrix3d.h"
#include "graphics/matrix3dmath.h"
#include "library/delta4.h"
#include "library/gamma8.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "particle/particlesystemclass.h"
#include "particle/particletypeclass.h"
#include "rules/rulesclass.h"
#include "runtime/fpu.h"
#include "runtime/math.h"
#include "runtime/randomizer.h"
#include "scenario/scenarioclass.h"
#include "tactical/tacticalclass.h"
#include "types/warheadtypeclass.h"

// The particle behaviours. The x87 runs at 53 bits, chopping
// (runtime/fpu.h): every product, sum and conversion below is chopped as
// the executable's, and a float store chops to 24 bits.

namespace {

Randomizer & Random()
{
	return ScenarioClass::Instance->Random; // 0xA8B230, +0x218
}

// cdq / xor / sub: the absolute value in 32 bits (the most negative
// number stays as it is).
int Abs32(int value)
{
	int const sign = value >> 31;
	return static_cast<int>((static_cast<unsigned>(value) ^ static_cast<unsigned>(sign)) - static_cast<unsigned>(sign));
}

// A draw from RandomRanged(0, 0x7FFFFFFE) as a fraction: fild, then times
// the double 4.656612877414201e-10 (0x7E3570).
double Fraction()
{
	return FPU::Chop_Multiply(static_cast<double>(Random().RandomRanged(0, 0x7FFFFFFE)), 4.656612877414201e-10);
}

// An int to a float (fild / fstps).
float ToFloat(int value)
{
	return FPU::Chop_To_Float(static_cast<double>(value));
}

// The wind steps by Rules WindDirection: gas (0x836664 / 0x836684) and
// smoke (0x8366A4 / 0x8366C4). The gas table's X has 1 in direction 3
// where the smoke table has 2, as in the executable.
int const GasWindX[8] = {0, 2, 2, 1, 0, -2, -2, -2};
int const GasWindY[8] = {-2, -2, 0, 2, 2, 2, 0, -2};
int const SmokeWindX[8] = {0, 2, 2, 2, 0, -2, -2, -2};
int const SmokeWindY[8] = {-2, -2, 0, 2, 2, 2, 0, -2};

// The wind direction as a table index; one outside 0..7 reads past the
// tables in the original (other data), no wind here.
bool WindIndex(int & index)
{
	index = RulesClass::Instance->WindDirection; // 0x8871E0, +0x7AC
	return index >= 0 && index < 8;
}

// The cell under a position's X and Y.
CellClass * CellAt(CoordStruct const & coords)
{
	return MapClass::Instance.GetTargetCell(Point2D{coords.X, coords.Y}); // 0x565730
}

// The ground and bridge test UpdateGas and UpdateSpark both inline. The
// particle moved from `before` to `after` (`z` is its new height as a
// float). Answers whether it bounces, with `z` set to where it stops:
// - With a bridge (cell flag 0x100) under either place: passing down
//   through the deck (the ground height plus the bridge height at 0xAC4A0C)
//   stops it on the deck; passing up stops it 20 under the deck.
// - Otherwise below the ground, or within 150 above it on a building
//   (or a wall overlay, ConnectsToOverlay(-1, -1)) that is not a laser
//   fence post at frame 8 or later nor IsStrange: it is set onto the
//   ground, unless it is more than 100 under it.
bool HitsGround(CoordStruct const & before, CoordStruct const & after, float & z)
{
	int const ground = MapClass::Instance.GetZPos(after); // 0x578080
	int const deck = ground + InitialValues::g_ac4a0c;
	CellClass * const cell = CellAt(after);
	bool fromAbove = false;
	bool fromBelow = false;
	if ((cell->Flags & 0x100u) != 0 || (CellAt(before)->Flags & 0x100u) != 0) { // +0x140
		if (after.Z < deck) {
			fromAbove = before.Z >= deck;
		} else {
			fromBelow = before.Z < deck;
		}
	}
	bool onTop = false;
	if (!fromAbove && !fromBelow && z >= static_cast<double>(ground)
		&& FPU::Chop_Subtract(z, 150.0) < static_cast<double>(ground)) { // 150.0f at 0x7E3DA8
		ObjectClass * const object = cell->GetBuilding(); // 0x47C520
		if (object != nullptr || cell->ConnectsToOverlay(-1, -1)) { // 0x480510
			onTop = true;
			if (object != nullptr) {
				BuildingClass * const building = static_cast<BuildingClass *>(object);
				if (building->Type->LaserFence && building->LaserFenceFrame >= 8) { // +0x520, +0x16BF; +0x618
					onTop = false;
				}
				if (building->IsStrange()) { // slot 32
					onTop = false;
				}
			}
		}
	}
	float const floor = ToFloat(ground);
	if (fromAbove) {
		z = ToFloat(deck);
		return true;
	}
	if (fromBelow) {
		z = ToFloat(deck - 20);
		return true;
	}
	if (z < floor || onTop) {
		if (static_cast<double>(ground - 100) < z) {
			z = floor;
		}
		return true;
	}
	return false;
}

} // namespace

// gamemd 0x62CE40 ParticleClass::UpdateBehavior() (?)
void ParticleClass::UpdateBehavior()
{
	switch (Type->BehavesLike) { // +0x314
	case 0:
		UpdateGas(); // 0x62BD50
		break;
	case 1:
		UpdateSmoke(); // 0x62C540
		break;
	case 2:
		UpdateFire(); // 0x62CB10
		break;
	case 3:
		UpdateSpark(); // 0x62C6E0
		break;
	case 4:
		UpdateRailgun(); // 0x62C3A0
		break;
	default:
		break;
	}
	RemainingEC = static_cast<short>(RemainingEC - 1); // +0x128, decw
	if (RemainingEC == 0) {
		unknown_131 = 1;
	}
}

namespace {

// Whether the state advances this frame: the id plus (MaxEC - RemainingEC)
// is a multiple of `advance` plus the id's low bit (Fetch_ID asked twice).
// A divisor of 0 faults in the original; no step here.
bool StateStepDue(ParticleClass * particle, int advance)
{
	unsigned const sum = static_cast<unsigned>(particle->Fetch_ID())
		+ static_cast<unsigned>(particle->Type->MaxEC - static_cast<unsigned short>(particle->RemainingEC)); // +0x2E0, +0x128
	int const divisor = (particle->Fetch_ID() & 1) + advance;
	if (divisor == 0) {
		return false;
	}
	if (divisor == -1) {
		return true;
	}
	return static_cast<int>(sum) % divisor == 0;
}

// The colour step UpdateSpark and UpdateRailgun share (see UpdateRailgun).
void AdvanceColor(ParticleClass * particle)
{
	double const factor = FPU::Chop_Add(FPU::Chop_Add(FPU::Chop_Multiply(Fraction(), 0.05), // 0x7E8AE8
		particle->Type->ColorSpeed), particle->ColorFactor); // +0x2B0, +0xB8
	particle->ColorFactor = factor;
	if (factor > 1.0) {
		if (particle->ColorIndex < particle->Type->ColorList.Count - 2) { // +0xB4, +0x2C8
			++particle->ColorIndex;
			particle->ColorFactor = 0.0;
		} else {
			particle->ColorFactor = 1.0;
		}
	}
}

// One nudge of Velocity X or Y by -1, 0 or 1 (each draw's absolute value).
void Nudge(CoordStruct & velocity, int limit)
{
	int dx = 0;
	int dy = 0;
	if ((Abs32(Random().Random()) & 1) == 0) {
		dx = Abs32(Random().Random()) % 3 - 1;
	} else {
		dy = Abs32(Random().Random()) % 3 - 1;
	}
	velocity.X += dx;
	velocity.Y += dy;
	if (velocity.X < -limit) {
		velocity.X = -limit;
	} else if (velocity.X > limit) {
		velocity.X = limit;
	}
	if (velocity.Y < -limit) {
		velocity.Y = -limit;
	} else if (velocity.Y > limit) {
		velocity.Y = limit;
	}
}

} // namespace

// gamemd 0x62BD50 ParticleClass::UpdateGas() (?)
void ParticleClass::UpdateGas()
{
	if ((Unsorted::CurrentFrame & 1) == 0) { // 0xA8ED84
		CoordStruct const here = Location; // +0x9C
		if ((Abs32(Random().Random()) & 7) == 0) {
			// LIBRARY Delta4 Gas.MaxDriftSpeed= (Phobos 0.4).
			Nudge(Velocity, Library::Points ? Library::Delta4::Gas_Drift(Type) : 2); // +0xC0
		}
		Vector3D<float> position{ToFloat(here.X), ToFloat(here.Y), ToFloat(here.Z)};
		Drift[0] = 0.0f; // +0xCC
		Drift[1] = 0.0f;
		Drift[2] = -2.0f; // 0xC0000000
		Drift[2] = FPU::Chop_To_Float(FPU::Chop_Subtract(Drift[2], static_cast<double>(RulesClass::Instance->Gravity))); // +0x16B8
		CoordStruct const before{FPU::Ftol(position.X), FPU::Ftol(position.Y), FPU::Ftol(position.Z)};
		Vector3D<float> const drift{Drift[0], Drift[1], Drift[2]};
		Math::Add(position, drift); // 0x43A100
		CoordStruct const after{FPU::Ftol(position.X), FPU::Ftol(position.Y), FPU::Ftol(position.Z)};
		if (HitsGround(before, after, position.Z)) {
			// Drift turned into the ramp's frame (the transposed ramp
			// matrix, Y mirrored), its Z mirrored there, and back.
			Matrix3D ramp;
			CopyVoxelRampMatrix(&ramp, TacticalClass::Instance->GetSlopeIndexAt(&after)); // 0x6D6AD0, 0x7559B0
			Matrix3D inverse;
			Matrix3D_TransposeMatrix(&inverse, &ramp); // 0x5AFC20
			Vector3D<float> vector{Drift[0], -Drift[1], Drift[2]};
			Vector3D<float> turned;
			Matrix3D_RotateVector(&turned, &inverse, &vector); // 0x5AF4D0
			vector = turned;
			Math::Scale(vector, 1.0f); // 0x43A0D0
			vector.Z = -vector.Z;
			Matrix3D_RotateVector(&turned, &ramp, &vector);
			Drift[0] = turned.X;
			Drift[1] = -turned.Y;
			Drift[2] = turned.Z;
		}
		// The position itself is not stored: MoveGas moves the particle.
		if (GetHeight() > 5 && Unsorted::CurrentFrame % 2 == 0) { // slot 114; always an even frame here
			Velocity.Z = Velocity.Z - 1 >= -5 ? Velocity.Z - 1 : -5; // +0xC8
		} else {
			Velocity.Z = Velocity.Z <= 0 ? 0 : Velocity.Z;
		}
	}

	RemainingDC = static_cast<short>(RemainingDC - 1); // +0x12A, decw
	if (RemainingDC == 0 && Type->Damage != 0) { // +0x2E8
		RemainingDC = static_cast<short>(Type->MaxDC); // +0x2DC
		ObjectClass * object = CellAt(Location)->FirstObject; // +0xE4
		if constexpr (Library::Points) {
			// LIBRARY Gamma8 DamageRange= (Ares 0.C): every object in
			// range, once, in place of the cell's.
			if (Library::Gamma8::Gas_Damage(this)) {
				object = nullptr;
			}
		}
		while (object != nullptr) {
			ObjectClass * const next = object->NextObject; // +0x30, read before the damage
			int const distance = static_cast<int>(static_cast<unsigned>(Abs32(Location.Y - object->Location.Y))
				+ static_cast<unsigned>(Abs32(Location.X - object->Location.X)));
			if (object->IsAlive && object->Health > 0) { // +0x90, +0x6C
				HouseClass * const house = ParticleSystem != nullptr ? ParticleSystem->OwnerHouse : nullptr; // +0x124, +0xFC
				int damage = Type->Damage;
				object->ReceiveDamage(&damage, TacticalClass::AdjustForZ(distance), Type->Warhead, nullptr, false, false,
					house); // slot 91; 0x6D20E0 on the distance, as in the original; +0x2E4
			}
			object = next;
		}
	}

	if (StateStepDue(this, static_cast<signed char>(Type->StateAIAdvance))) { // +0x30B
		++StartStateAI; // +0x12E
	}
	if (StartStateAI == Type->EndStateAI) { // +0x309
		if (Type->DeleteOnStateLimit) { // +0x308
			unknown_131 = 1;
		} else {
			StartStateAI = 0;
		}
	}
}

// gamemd 0x62C540 ParticleClass::UpdateSmoke() (?)
void ParticleClass::UpdateSmoke()
{
	if ((Unsorted::CurrentFrame & 1) != 0) {
		if ((Abs32(Random().Random()) & 3) == 0) {
			Nudge(Velocity, 5);
		}
		Velocity.Z = 0;
	}
	if (static_cast<signed char>(StartStateAI) < static_cast<signed char>(Type->EndStateAI)) {
		if (StateStepDue(this, static_cast<signed char>(Type->StateAIAdvance))) {
			++StartStateAI;
		}
		if (StartStateAI == Type->EndStateAI && Type->DeleteOnStateLimit) {
			unknown_131 = 1;
		}
	}
	if (Speed > 3.0) { // 0x7E3D90
		Speed = FPU::Chop_To_Float(FPU::Chop_Subtract(Speed, Type->Deacc)); // +0x300
	}
}

// gamemd 0x62CB10 ParticleClass::UpdateFire() (?)
void ParticleClass::UpdateFire()
{
	if (!(Speed > 0.0)) {
		Speed = 0.0f;
		unknown_131 = 1;
		return;
	}
	int const step = Random().Random() % 10 - 5; // signed remainder
	double const scale = FPU::Chop_Add(FPU::Chop_Multiply(static_cast<double>(step), 0.02), 1.0); // 0x7EFB40
	float const x = FPU::Chop_To_Float(FPU::Chop_Multiply(scale, Direction[0])); // +0x10C
	float const y = FPU::Chop_To_Float(FPU::Chop_Multiply(scale, Direction[1]));
	double const z = FPU::Chop_Multiply(scale, Direction[2]); // kept on the stack, not stored
	unknown_coords_100 = CoordStruct{FPU::Ftol(FPU::Chop_Multiply(x, Speed)), FPU::Ftol(FPU::Chop_Multiply(y, Speed)),
		FPU::Ftol(FPU::Chop_Multiply(z, Speed))};

	if (static_cast<signed char>(StartStateAI) < static_cast<signed char>(Type->EndStateAI)) {
		if (StateStepDue(this, static_cast<signed char>(StateAIAdvance))) { // the particle's own, +0x12C
			++StartStateAI;
			int const state = static_cast<signed char>(StartStateAI);
			if (state == Type->Translucent25State) { // +0x30D
				Translucency = 0x19;
			}
			if (state == Type->Translucent50State) { // +0x30E
				Translucency = 0x32;
			}
		}
		if (StartStateAI == Type->EndStateAI && Type->DeleteOnStateLimit) {
			unknown_131 = 1;
			return;
		}
	}
	Speed = FPU::Chop_To_Float(FPU::Chop_Subtract(Speed, Type->Deacc));
	RemainingDC = static_cast<short>(RemainingDC - 1);
	if (RemainingDC != 0 || Type->Damage == 0
		|| static_cast<signed char>(StartStateAI) > static_cast<signed char>(Type->FinalDamageState)) { // +0x30C
		return;
	}
	RemainingDC = static_cast<short>(Type->MaxDC);
	CellClass * const cell = CellAt(Location);
	ObjectClass * object = cell->FirstObject;
	if ((cell->Flags & 0x100u) != 0 && Location.Z >= (static_cast<signed char>(cell->Level) + 4) * InitialValues::g_ac4a18) { // +0x11B; 0xAC4A18
		object = cell->AltObject; // +0xE8
	}
	for (; object != nullptr; object = object->NextObject) {
		CoordStruct const there = object->Location;
		CoordStruct mine;
		GetCoords(&mine); // slot 18
		double const dx = static_cast<double>(mine.X - there.X);
		double const dy = static_cast<double>(mine.Y - there.Y);
		double const dz = static_cast<double>(mine.Z - there.Z);
		double const sum = FPU::Chop_Add(FPU::Chop_Add(FPU::Chop_Multiply(dx, dx), FPU::Chop_Multiply(dz, dz)),
			FPU::Chop_Multiply(dy, dy));
		int const distance = FPU::Ftol(Math::sqrt(sum)); // 0x4CAC40
		int damage = Type->Damage;
		// A particle without a system reads its owner through null in the
		// original; it spares no one here.
		ObjectClass * const owner = ParticleSystem != nullptr ? ParticleSystem->Owner : nullptr; // +0x124, +0xE0
		if (object->Health > 0 && object->IsAlive && object != owner) {
			object->ReceiveDamage(&damage, distance / 10, Type->Warhead, nullptr, false, false, nullptr);
		}
		// The next object is read after the damage, as in the original.
	}
}

// gamemd 0x62C6E0 ParticleClass::UpdateSpark() (?)
void ParticleClass::UpdateSpark()
{
	CoordStruct const here = Location;
	double const gravity = static_cast<double>(RulesClass::Instance->Gravity); // fild
	Direction[2] = FPU::Chop_To_Float(FPU::Chop_Subtract(Direction[2], gravity));
	Vector3D<float> velocity{Direction[0], Direction[1], Direction[2]};
	Vector3D<float> position{ToFloat(here.X), ToFloat(here.Y), ToFloat(here.Z)};
	velocity.Z = FPU::Chop_To_Float(FPU::Chop_Subtract(velocity.Z, gravity)); // a second time, quirk kept
	CoordStruct const before{FPU::Ftol(position.X), FPU::Ftol(position.Y), FPU::Ftol(position.Z)};
	Math::Add(position, velocity);
	CoordStruct const after{FPU::Ftol(position.X), FPU::Ftol(position.Y), FPU::Ftol(position.Z)};
	if (HitsGround(before, after, position.Z)) {
		// The original then turns the step through the cell's ramp as
		// UpdateGas does (0x6D6AD0, 0x7559B0, 0x5AFC20, 0x5AF4D0) into a
		// local it never stores or reads: nothing of it is observable.
		unknown_131 = 1;
	}
	CoordStruct const there{FPU::Ftol(position.X), FPU::Ftol(position.Y), FPU::Ftol(position.Z)};
	SetLocation(there); // slot 109
	AdvanceColor(this);
}

// gamemd 0x62C3A0 ParticleClass::UpdateRailgun() (?)
void ParticleClass::UpdateRailgun()
{
	// Float times float is exact in a double; each step is stored as a
	// float.
	float const step[3] = {FPU::Chop_To_Float(static_cast<double>(Direction[0]) * Speed),
		FPU::Chop_To_Float(static_cast<double>(Direction[1]) * Speed),
		FPU::Chop_To_Float(static_cast<double>(Direction[2]) * Speed)};
	double const jitter = FPU::Chop_Multiply(FPU::Chop_Subtract(Fraction(), 0.5), 0.1); // 0x7E1738, 0x7E3860
	Speed = FPU::Chop_To_Float(FPU::Chop_Add(jitter, Speed));
	for (int axis = 0; axis < 3; ++axis) {
		Position[axis] = FPU::Chop_To_Float(FPU::Chop_Add(step[axis], Position[axis])); // +0x118
	}
	CoordStruct const there{FPU::Ftol(Position[0]), FPU::Ftol(Position[1]), FPU::Ftol(Position[2])};
	SetLocation(there);
	AdvanceColor(this);
}

// gamemd 0x62D5E0 ParticleClass::Move() (?)
void ParticleClass::Move()
{
	switch (Type->BehavesLike) {
	case 0:
		MoveGas(); // 0x62D2A0
		return;
	case 1:
		MoveSmoke(); // 0x62D3F0
		return;
	case 2:
		MoveFire(); // 0x62D510's body, in line here
		return;
	default:
		return;
	}
}

// gamemd 0x62D510 ParticleClass::MoveFire() (?)
void ParticleClass::MoveFire()
{
	CoordStruct const here = Location;
	CoordStruct next = here;
	if (Speed > 0.0) { // +0xE4; 0x7E2800
		next.X += unknown_coords_100.X; // +0x100
		next.Y += unknown_coords_100.Y;
		next.Z += unknown_coords_100.Z;
	}
	if (Speed > 0.0) {
		int const ground = MapClass::Instance.GetZPos(here); // 0x578080
		if (MapClass::Instance.GetZPos(next) > ground) {
			unknown_12D = 1; // +0x12D
			unknown_131 = 1; // +0x131
		}
	}
	SetLocation(next); // slot 109
}

// gamemd 0x62D2A0 ParticleClass::MoveGas() (?)
void ParticleClass::MoveGas()
{
	int const frame = Unsorted::CurrentFrame;
	CoordStruct place = Location;
	int const wind = Type->WindEffect; // +0x2F8
	if (wind > 0) {
		// 10 / WindEffect is 0 above 10: the original divides by it (a
		// fault); no wind here then.
		int const period = 10 / wind;
		int direction = 0;
		if (period != 0 && frame % period == 0 && WindIndex(direction)) {
			place.X += GasWindX[direction];
			place.Y += GasWindY[direction];
		}
	}
	if ((frame & 1) != 0) {
		place.X = FPU::Ftol(FPU::Chop_Add(static_cast<double>(place.X), Drift[0])); // fild / fadds
		place.Y = FPU::Ftol(FPU::Chop_Add(static_cast<double>(place.Y), Drift[1]));
		int const ground = MapClass::Instance.GetZPos(place);
		if (place.Z > ground + 5) {
			int const sink = place.Z - ground - 5;
			place.Z -= sink < 2 ? sink : 2;
		}
		place.X += Velocity.X;
		place.Y += Velocity.Y;
		place.Z += Velocity.Z;
		if (place.Z < MapClass::Instance.GetZPos(place) + 5) {
			place.Z = MapClass::Instance.GetZPos(place) + 5;
		}
	}
	SetLocation(place);
}

// gamemd 0x62D3F0 ParticleClass::MoveSmoke() (?)
void ParticleClass::MoveSmoke()
{
	CoordStruct const here = Location;
	int const wind = Type->WindEffect;
	int direction = 0;
	CoordStruct place = here;
	if (WindIndex(direction)) {
		place.X += SmokeWindX[direction] * wind;
		place.Y += SmokeWindY[direction] * wind;
	}
	place.Z += FPU::Ftol(Speed);
	place.X += Velocity.X;
	place.Y += Velocity.Y;
	place.Z += Velocity.Z;
	if ((CellAt(here)->Flags & 0x100u) != 0) {
		int const deck = MapClass::Instance.GetZPos(here) + InitialValues::g_ac4a0c;
		if (here.Z < deck) {
			// The deck less 2.5 levels (0xAC4A18 times 2.5 at 0x7EFB48).
			double const limit = FPU::Chop_Subtract(static_cast<double>(deck),
				FPU::Chop_Multiply(static_cast<double>(InitialValues::g_ac4a18), 2.5));
			if (!(limit > static_cast<double>(place.Z))) {
				unknown_131 = 1;
				return;
			}
		}
	}
	SetLocation(place);
}
