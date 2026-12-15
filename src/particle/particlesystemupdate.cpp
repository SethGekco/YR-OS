#include "particle/particlesystemclass.h"

#include "abstract/abstractclass.h"
#include "foot/footclass.h"
#include "game/gameoptionsclass.h"
#include "game/globals.h"
#include "game/initialvalues.h"
#include "graphics/matrix3d.h"
#include "graphics/matrix3dmath.h"
#include "laserdraw/laserdrawclass.h"
#include "library/delta4.h"
#include "library/library.h"
#include "particle/particleclass.h"
#include "particle/particlesystemtypeclass.h"
#include "particle/particletypeclass.h"
#include "runtime/cellcoords.h"
#include "runtime/fpu.h"
#include "runtime/gamenew.h"
#include "runtime/math.h"
#include "runtime/randomizer.h"
#include "scenario/scenarioclass.h"
#include "spotlight/spotlightclass.h"
#include "tactical/screendirection.h"
#include "techno/technoclass.h"
#include "trigger/destroyedobjects.h"
#include "wave/waveclass.h"

// The particle systems' frames. The x87 runs at 53 bits, chopping
// (runtime/fpu.h).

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

// A draw from RandomRanged(0, 0x7FFFFFFE) times 4.656612877414201e-10
// (0x7E3570).
double Fraction()
{
	return FPU::Chop_Multiply(static_cast<double>(Random().RandomRanged(0, 0x7FFFFFFE)), 4.656612877414201e-10);
}

// A remainder by `divisor`; the original's idiv faults on 0, nothing is
// drawn apart here (0).
int Remainder(int value, int divisor)
{
	if (divisor == 0) {
		return 0;
	}
	if (divisor == -1) {
		return 0;
	}
	return value % divisor;
}

// The zero target at 0xAC4A58 new particles of a NextParticle head for.
CoordStruct Nowhere()
{
	return CoordStruct{InitialValues::g_ac4a58, InitialValues::g_ac4a5c, InitialValues::g_ac4a60};
}

// The sum of three squares the code works out on the x87: (a * a + b * b)
// + c * c, each step chopped.
double SumOfSquares(double a, double b, double c)
{
	return FPU::Chop_Add(FPU::Chop_Add(FPU::Chop_Multiply(a, a), FPU::Chop_Multiply(b, b)), FPU::Chop_Multiply(c, c));
}

// The float vector made a unit vector in place (each component divided
// by the length the x87 holds; left alone when the length is 0).
void Normalize(float * vector)
{
	double const length = Math::sqrt(SumOfSquares(vector[0], vector[1], vector[2])); // 0x4CAC40
	if (length == 0.0) { // 0x7E2800
		return;
	}
	float const x = FPU::Chop_To_Float(FPU::Chop_Divide(vector[0], length));
	float const y = FPU::Chop_To_Float(FPU::Chop_Divide(vector[1], length));
	float const z = FPU::Chop_To_Float(FPU::Chop_Divide(vector[2], length));
	vector[0] = x;
	vector[1] = y;
	vector[2] = z;
}

// Every particle takes its frame, front to back (the count read each
// time), then the finished ones are UnInit, back to front.
void UpdateAndSweep(DynamicVectorClass<ParticleClass *> & particles)
{
	for (int i = 0; i < particles.Count; ++i) {
		particles.Items[i]->UpdateBehavior(); // 0x62CE40
	}
	for (int i = particles.Count - 1; i >= 0; --i) {
		ParticleClass * const particle = particles.Items[i];
		if (particle->unknown_131) { // +0x131
			particle->UnInit(); // slot 62
		}
	}
}

} // namespace

// gamemd 0x62FD60 ParticleSystemClass::Update()
void ParticleSystemClass::Update()
{
	switch (Type->BehavesLike) { // +0x2B4
	case 0:
		UpdateSmoke(); // 0x62ED40
		break;
	case 1:
		UpdateGas(); // 0x62E6D0
		break;
	case 2:
		UpdateFire(); // 0x62F9A0
		break;
	case 3:
		UpdateSpark(); // 0x62E840
		break;
	case 4:
		UpdateRailgun(); // 0x62F230
		break;
	default:
		break;
	}
	--Lifetime; // +0xEC
	if (Lifetime == 0) {
		UnInit(); // slot 62
	}
	if (IsAlive && TimeToDie && Particles.Count == 0) { // +0x90, +0xF8, +0xCC
		Limbo(); // slot 53
		IsAlive = false;
		DestroyedObjects.AddItem(this); // 0xB0F698, inlined
	}
}

// gamemd 0x62E280 ParticleSystemClass::DrawIt(Point2D const *, RectangleStruct const *) const
void ParticleSystemClass::DrawIt(Point2D const * location, RectangleStruct const * bounds) const
{
	(void)location;
	(void)bounds;
	if (!Type->OneFrameLight || Type->LightSize <= 0 || Particles.Count <= 0) { // +0x30C, +0x304
		return;
	}
	// The share of the cap that is out, as a double (fild / fidiv), kept
	// between 0.4 (0x7E3550) and 1 (the float at 0x7E2AC8). A cap of 0
	// gives infinity, so 1.
	double share = FPU::Chop_Divide(static_cast<double>(Particles.Count), static_cast<double>(Type->ParticleCap)); // +0x2A4
	if (1.0 < share) {
		share = 1.0;
	}
	if (share < 0.4) {
		share = 0.4;
	} else if (1.0 < share) {
		share = 1.0;
	}
	int const size = FPU::Ftol(FPU::Chop_Multiply(share, static_cast<double>(Type->LightSize))); // fimul
	// operator new(0x18); the original writes through null when that
	// fails, nothing is drawn here.
	SpotlightClass * const light = new SpotlightClass(Location, size); // 0x5FF250
	light->MovementRadius = SpotlightRadius; // +0xC; +0xF4
	light->Draw(); // 0x5FF850
	delete light; // 0x5FF2D0, operator delete
}

// gamemd 0x62E4C0 ParticleSystemClass::SpawnParticleAmong(CoordStruct const *, CoordStruct const *, int) (?)
ParticleClass * ParticleSystemClass::SpawnParticleAmong(CoordStruct const * coords, CoordStruct const * target, int spread)
{
	if (Type->HoldsWhat == -1) { // +0x294
		return nullptr;
	}
	ParticleClass * const particle =
		GameNew<ParticleClass>(ParticleTypeClass::Array.Items[Type->HoldsWhat], coords, target, this); // 0x62B5E0
	if (particle == nullptr) {
		return nullptr;
	}
	if (spread <= 0) {
		return nullptr; // made, but neither listed nor answered: quirk kept
	}
	Particles.AddItem(particle); // inlined; the answer is not looked at
	int const count = Particles.Count;
	ParticleClass ** const items = Particles.Items;
	if (count < spread) {
		spread = count;
	}
	// With nothing listed (the add failed on an empty list) the original
	// divides by 0; the particle stays where it is here.
	if (spread == 0) {
		return particle;
	}
	int const back = Abs32(Random().Random()) % spread;
	// Entries count - 1 - back .. count - 2 move up by one; the particle
	// takes the freed place.
	for (int i = count - 2; i > count - back - 2; --i) {
		items[i + 1] = items[i];
	}
	items[count - back - 1] = particle;
	return particle;
}

// gamemd 0x62E6D0 ParticleSystemClass::UpdateGas() (?)
void ParticleSystemClass::UpdateGas()
{
	for (int i = Particles.Count - 1; i >= 0; --i) {
		Particles.Items[i]->UpdateBehavior(); // 0x62CE40
	}
	for (int i = Particles.Count - 1; i >= 0; --i) {
		ParticleClass * const particle = Particles.Items[i];
		if (!particle->unknown_131) {
			particle->Move(); // 0x62D5E0
			continue;
		}
		ParticleTypeClass * const type = particle->Type;
		if (type->NextParticle != -1) { // +0x310
			CoordStruct const place{particle->Location.X + type->NextParticleOffset.X,
				particle->Location.Y + type->NextParticleOffset.Y, particle->Location.Z + type->NextParticleOffset.Z}; // +0x294
			CoordStruct const nowhere = Nowhere();
			ParticleClass * const next =
				GameNew<ParticleClass>(ParticleTypeClass::Array.Items[type->NextParticle], &place, &nowhere, this);
			if (next != nullptr) {
				Particles.AddItem(next); // inlined
				next->Speed = particle->Speed; // +0xE4
				next->Velocity = particle->Velocity; // +0xC0
			}
		}
		particle->UnInit(); // slot 62
	}
}

namespace {

// A NextParticle's translucency: the finished particle's, plus 25 unless a
// draw by 6 has no remainder (a byte sum).
unsigned char NextTranslucency(unsigned char translucency)
{
	unsigned char const extra = Random().Random() % 6 != 0 ? 0x19 : 0;
	return static_cast<unsigned char>(translucency + extra);
}

// An offset of up to `reach` and at least `reach` away from 0: a draw's
// remainder by `reach`, pushed out by `reach` on its own side (0 goes
// down).
int SmokeOffset(int reach)
{
	int const remainder = Remainder(Random().Random(), reach);
	return remainder > 0 ? remainder + reach : remainder - reach;
}

} // namespace

// gamemd 0x62ED40 ParticleSystemClass::UpdateSmoke() (?)
void ParticleSystemClass::UpdateSmoke()
{
	if (Owner != nullptr && (Owner->AbstractFlags & 0x2u) != 0 // +0xE0; +0x14 bit 1, an object
		&& Owner->WhatAmI() != AbstractType::Building) { // IRTTITypeInfo slot 3
		CoordStruct owner;
		Owner->GetCoords(&owner); // slot 18
		CoordStruct const place{owner.X + SpawnDistanceToOwner.X, owner.Y + SpawnDistanceToOwner.Y,
			owner.Z + SpawnDistanceToOwner.Z}; // +0xB0
		SetLocation(place); // slot 109
	}
	for (int i = 0; i < Particles.Count; ++i) {
		Particles.Items[i]->UpdateBehavior();
	}
	for (int i = Particles.Count - 1; i >= 0; --i) {
		ParticleClass * const particle = Particles.Items[i];
		if (!particle->unknown_131) {
			particle->Move();
			continue;
		}
		if (particle->Type->NextParticle != -1) {
			CoordStruct const here = particle->Location;
			int const dx = SmokeOffset(particle->Type->Radius >> 3); // +0x304, sar
			int const dy = SmokeOffset(particle->Type->Radius >> 3);
			ParticleTypeClass * const nextType = ParticleTypeClass::Array.Items[particle->Type->NextParticle];
			CoordStruct const nowhere = Nowhere();
			CoordStruct const one{here.X + dx, here.Y + dy, here.Z};
			ParticleClass * const first = GameNew<ParticleClass>(nextType, &one, &nowhere, this);
			if (first != nullptr) {
				Particles.AddItem(first); // 0x630250
				first->Speed = particle->Speed;
				first->Translucency = NextTranslucency(particle->Translucency); // +0x12F
			}
			CoordStruct const other{here.X - dx, here.Y - dy, here.Z};
			ParticleClass * const second = GameNew<ParticleClass>(nextType, &other, &nowhere, this);
			if (second != nullptr) {
				Particles.AddItem(second);
				second->Speed = particle->Speed;
				second->Translucency = NextTranslucency(particle->Translucency);
			}
		}
		particle->UnInit();
	}

	if (!TimeToDie && IsAlive) {
		int const period = FPU::Ftol(SpawnFrames); // +0xE8
		// A period of 0 faults in the original (idiv); no spawn here.
		bool spawn = period != 0 && (period == -1 || Unsorted::CurrentFrame % period == 0);
		if (spawn && Owner != nullptr && (Owner->AbstractFlags & 0x4u) != 0 // a foot
			&& static_cast<FootClass *>(Owner)->TubeIndex >= 0) { // +0x684
			spawn = false;
		}
		if (spawn) {
			int const first = Random().Random();
			int const reach = Type->SpawnRadius + 1; // +0x2A8
			int const dy = Remainder(Random().Random(), reach);
			int const dx = Remainder(first, reach);
			CoordStruct const place{Location.X + dx, Location.Y + dy, Location.Z + 10};
			if (Type->HoldsWhat != -1) {
				ParticleClass * const particle =
					GameNew<ParticleClass>(ParticleTypeClass::Array.Items[Type->HoldsWhat], &place, &TargetCoords, this); // +0xD4
				if (particle != nullptr) {
					Particles.AddItem(particle); // inlined
					if (SpawnFrames > Type->SpawnTranslucencyCutoff) { // +0x2B0
						particle->Translucency = static_cast<unsigned char>(particle->Translucency + 0x19);
					}
					double const over = FPU::Chop_Subtract(SpawnFrames, static_cast<double>(Type->SpawnFrames)); // +0x29C
					double const speed = FPU::Chop_Subtract(particle->Speed,
						FPU::Chop_Multiply(over, static_cast<double>(0.35f))); // the float at 0x7EFB50
					particle->Speed = FPU::Chop_To_Float(speed);
					if (speed < 2.0) { // 0x7E1708, the unstored value
						particle->Speed = 2.0f;
					}
				}
			}
		}
	}
	double const frames = FPU::Chop_Add(Type->Slowdown, SpawnFrames); // +0x2A0
	SpawnFrames = FPU::Chop_To_Float(frames);
	if (frames > Type->SpawnCutoff) { // +0x2AC, the unstored value
		TimeToDie = true;
	}
}

// gamemd 0x62F9A0 ParticleSystemClass::UpdateFire() (?)
void ParticleSystemClass::UpdateFire()
{
	for (int i = Particles.Count - 1; i >= 0; --i) {
		ParticleClass * const particle = Particles.Items[i];
		particle->UpdateBehavior();
		particle->Move();
	}
	for (int i = Particles.Count - 1; i >= 0; --i) {
		ParticleClass * const particle = Particles.Items[i];
		if (particle->unknown_131) {
			particle->UnInit();
		}
	}

	bool swung = false;
	TechnoClass * const owner = AbstractClass::AsTechno(Owner); // 0x40DD70
	if (owner == nullptr || !owner->IsAlive) {
		UnInit();
	} else {
		// LIBRARY Delta4 AdjustTargetCoordsOnRotation=no (Phobos 0.4): the
		// target place kept.
		if (owner->Target != nullptr && owner->PrimaryFacing.IsRotating() // +0x2B4; +0x388, 0x4C9480
			&& !(Library::Points && !Library::Delta4::Fire_Follows(Type))) {
			CoordStruct aim;
			owner->Target->GetCoords(&aim); // slot 18
			CoordStruct const base = owner->Location;
			double const distance = static_cast<double>(FPU::Ftol(Math::sqrt(SumOfSquares(
				static_cast<double>(aim.X - base.X), static_cast<double>(aim.Y - base.Y),
				static_cast<double>(aim.Z - base.Z)))));
			// The facing as an angle: (raw - 0x3FFF) times -pi / 32767
			// (0x7E2810).
			int const raw = static_cast<short>(owner->PrimaryFacing.Current().Raw); // 0x4C93D0, movsx
			double const angle = FPU::Chop_Multiply(static_cast<double>(raw - 0x3FFF), -9.587672516830327e-05);
			int const y = FPU::Ftol(FPU::Chop_Subtract(static_cast<double>(base.Y),
				FPU::Chop_Multiply(Math::sin(angle), distance))); // 0x4CACB0
			int const x = FPU::Ftol(FPU::Chop_Add(FPU::Chop_Multiply(Math::cos(angle), distance),
				static_cast<double>(base.X))); // 0x4CAD00, fiadd
			TargetCoords = CoordStruct{x, y, base.Z};
			CoordStruct muzzle;
			SetLocation(*owner->GetFLH(&muzzle, 0, CoordStruct{0, 0, 0})); // slot 44, slot 109
			swung = true;
		}
		if (!owner->IsAlive) {
			UnInit();
		}
	}

	if (TimeToDie) {
		return;
	}
	int const frame = Unsorted::CurrentFrame;
	// A SpawnFrames of 0 faults in the original (idiv); only the third
	// frames after a swing spawn here then.
	bool const due = Type->SpawnFrames != 0 && (Type->SpawnFrames == -1 || frame % Type->SpawnFrames == 0);
	if (!due && !(frame % 3 == 0 && swung)) {
		return;
	}
	int const phase = frame % 500;
	// The squared distance to the target in 32-bit integers (imul), as a
	// double, then its root: within 200 (0x7EFD88) the wobble is three
	// times larger. A sum that wrapped negative is rooted as its absolute
	// value (Math::sqrt). The compare tests C0 alone, which an unordered
	// result would also set: written as "not at least 200".
	unsigned const dx = static_cast<unsigned>(Location.X) - static_cast<unsigned>(TargetCoords.X);
	unsigned const dy = static_cast<unsigned>(Location.Y) - static_cast<unsigned>(TargetCoords.Y);
	unsigned const dz = static_cast<unsigned>(Location.Z) - static_cast<unsigned>(TargetCoords.Z);
	int const squared = static_cast<int>(dz * dz + dy * dy + dx * dx);
	int const divisor = !(Math::sqrt(static_cast<double>(squared)) >= 200.0) ? 3 : 1;
	// The phase indexes the wave tables' sine (0xB46254); a negative frame
	// gives a negative phase, read before the table in the original
	// (other data): 0 here.
	int const wobble = phase >= 0 ? WaveClass::SineTable[phase] : 0;
	int const reach = FPU::Ftol(FPU::Chop_Divide(static_cast<double>(wobble * 12),
		FPU::Chop_Multiply(static_cast<double>(divisor), 3.0))); // 3.0f at 0x7EFD84; fdivp
	Point2D const from{Location.X, Location.Y};
	Point2D const to{TargetCoords.X, TargetCoords.Y};
	int const direction = ScreenDirection8(&from, &to); // 0x75F230, on leptons
	static int const SideX[8] = {1, 1, 0, -1, -1, -1, 0, 1}; // 0x836704
	static int const SideY[8] = {0, 1, 1, 1, 0, -1, -1, -1}; // 0x836724
	CoordStruct const aim{TargetCoords.X + SideX[direction] * reach, TargetCoords.Y + SideY[direction] * reach,
		TargetCoords.Z};
	CoordStruct const start{Location.X, Location.Y, Location.Z + 1};
	SpawnParticleAmong(&start, &aim, 4); // 0x62E4C0
}

// gamemd 0x62E840 ParticleSystemClass::UpdateSpark() (?)
void ParticleSystemClass::UpdateSpark()
{
	if (SparkSpawnFrames > 0) { // +0xF0
		bool burst = SparkSpawnFrames == 1;
		if (!burst) {
			double const draw = Fraction();
			burst = !(draw > Type->SpawnSparkPercentage); // +0x2F8
		}
		if (burst) {
			int const first = Random().Random();
			int const half = Type->ParticleCap / 2; // +0x2A4, toward zero
			int const count = Remainder(Abs32(first), half) + half;
			ParticleTypeClass * const sparkType = ParticleTypeClass::Array.Items[Type->HoldsWhat]; // unchecked
			int const a = Random().Random();
			int const b = Random().Random();
			int const c = Random().Random();
			float const offsetZ = FPU::Chop_To_Float(static_cast<double>(Remainder(c, sparkType->ZVelocityRange))); // +0x2AC
			float const offsetX = FPU::Chop_To_Float(static_cast<double>(Remainder(b, sparkType->XVelocity))); // +0x2A0
			float const offsetY = FPU::Chop_To_Float(static_cast<double>(Remainder(a, sparkType->YVelocity))); // +0x2A4
			for (int left = count; left > 0; --left) {
				CoordStruct const here = Location;
				// The original writes through null when the type holds no
				// particle or memory runs out; no spark here then.
				if (Type->HoldsWhat == -1) {
					continue;
				}
				ParticleClass * const spark =
					GameNew<ParticleClass>(ParticleTypeClass::Array.Items[Type->HoldsWhat], &here, &here, this);
				if (spark == nullptr) {
					continue;
				}
				Particles.AddItem(spark); // 0x630250
				ParticleTypeClass * const type = spark->Type;
				spark->Direction[0] = FPU::Chop_To_Float(static_cast<double>(Remainder(Random().Random(), type->XVelocity)));
				spark->Direction[1] = FPU::Chop_To_Float(static_cast<double>(Remainder(Random().Random(), type->YVelocity)));
				spark->Direction[2] = FPU::Chop_To_Float(static_cast<double>(
					Remainder(Abs32(Random().Random()), type->ZVelocityRange) + type->MinZVelocity)); // +0x2A8
				float const length = FPU::Chop_To_Float(Math::sqrt(SumOfSquares(spark->Direction[0], spark->Direction[1],
					spark->Direction[2])));
				float const bend[3] = {
					unknown_bool_F9 ? offsetX : Type->SpawnDirection[0], // +0xF9; +0x2BC
					unknown_bool_F9 ? offsetY : Type->SpawnDirection[1],
					unknown_bool_F9 ? offsetZ : Type->SpawnDirection[2],
				};
				for (int axis = 0; axis < 3; ++axis) {
					spark->Direction[axis] = FPU::Chop_To_Float(FPU::Chop_Add(bend[axis], spark->Direction[axis]));
				}
				Normalize(spark->Direction);
				for (int axis = 0; axis < 3; ++axis) {
					spark->Direction[axis] = FPU::Chop_To_Float(static_cast<double>(length) * spark->Direction[axis]);
				}
			}
			if (GameOptionsClass::Instance.DetailLevel == 2 && SparkSpawnFrames == Type->SparkSpawnFrames // +0x300
				&& Type->LightSize > 0 && !Type->OneFrameLight) {
				new SpotlightClass(Location, Type->LightSize); // 0x5FF250; it lists itself
			}
		}
		--SparkSpawnFrames;
		if (SparkSpawnFrames <= 0) {
			TimeToDie = true;
		}
		double const draw = Fraction();
		if (draw < 0.3) { // 0x7E5138
			SpotlightRadius = SpotlightRadius - 3 > 17 ? SpotlightRadius - 3 : 17; // +0xF4
		} else if (draw < 0.6) { // 0x7E3558
			SpotlightRadius = SpotlightRadius + 3 < 41 ? SpotlightRadius + 3 : 41;
		}
	}
	UpdateAndSweep(Particles);
}

// gamemd 0x62F230 ParticleSystemClass::UpdateRailgun() (?)
void ParticleSystemClass::UpdateRailgun()
{
	if (!TimeToDie && Particles.Count == 0) {
		int const dx = TargetCoords.X - Location.X;
		int const dy = TargetCoords.Y - Location.Y;
		int const dz = TargetCoords.Z - Location.Z;
		double const fx = static_cast<double>(dx);
		double const fy = static_cast<double>(dy);
		double const fz = static_cast<double>(dz);
		int const length = FPU::Ftol(Math::sqrt(SumOfSquares(fx, fy, fz)));
		int const across = FPU::Ftol(Math::sqrt(FPU::Chop_Add(FPU::Chop_Multiply(fy, fy), FPU::Chop_Multiply(fx, fx))));
		int const rise = dz < -length ? -length : (dz > length ? length : dz);
		int const run = dx < -across ? -across : (dx > across ? across : dx);
		int const count = FPU::Ftol(FPU::Chop_Multiply(static_cast<double>(length), Type->ParticlesPerCoord)); // +0x2C8
		float const lengthF = FPU::Chop_To_Float(static_cast<double>(length));
		float const pitch = FPU::Chop_To_Float(Math::asin(FPU::Chop_Divide(static_cast<double>(rise), lengthF))); // 0x4CAD80
		float yaw = FPU::Chop_To_Float(Math::acos(FPU::Chop_Divide(static_cast<double>(run),
			static_cast<double>(across)))); // 0x4CADB0, fidiv
		if (dy < 0) {
			yaw = -yaw;
		}
		Matrix3D turn;
		Matrix3D_MakeIdentity(&turn); // 0x5AE860
		Matrix3D_RotateZ(&turn, yaw); // 0x5AF1A0
		Matrix3D_RotateX(&turn, pitch); // 0x5AEF60
		float speedStep = 0.0f;
		float const countF = FPU::Chop_To_Float(static_cast<double>(count));
		for (int i = 0; i < count; ++i) {
			float const along = FPU::Chop_To_Float(FPU::Chop_Divide(static_cast<double>(i), countF));
			double const angle = FPU::Chop_Multiply(static_cast<double>(lengthF) * along, Type->SpiralDeltaPerCoord); // +0x2D0
			double const sine = Math::sin(angle);
			float const cosine = FPU::Chop_To_Float(Math::cos(angle));
			Vector3D<float> const ring{0.0f, cosine, FPU::Chop_To_Float(sine)};
			Vector3D<float> heading;
			Matrix3D_MatrixApply(&heading, &turn, &ring); // 0x5AFB80
			double const radius = Type->SpiralRadius; // +0x2D8
			float const spiral[3] = {FPU::Chop_To_Float(FPU::Chop_Multiply(heading.X, radius)),
				FPU::Chop_To_Float(FPU::Chop_Multiply(heading.Y, radius)),
				FPU::Chop_To_Float(FPU::Chop_Multiply(heading.Z, radius))};
			// Three draws; the last one jitters X (kept unstored), the
			// second Y and the first Z (each stored as a float).
			int const drawZ = Random().RandomRanged(0, 0x7FFFFFFE);
			int const drawY = Random().RandomRanged(0, 0x7FFFFFFE);
			int const drawX = Random().RandomRanged(0, 0x7FFFFFFE);
			double const position = Type->PositionPerturbationCoefficient; // +0x2E0
			double const jitterX = FPU::Chop_Multiply(FPU::Chop_Subtract(FPU::Chop_Multiply(static_cast<double>(drawX),
				4.656612877414201e-10), 0.5), position);
			float const jitterY = FPU::Chop_To_Float(FPU::Chop_Multiply(FPU::Chop_Subtract(
				FPU::Chop_Multiply(static_cast<double>(drawY), 4.656612877414201e-10), 0.5), position));
			float const jitterZ = FPU::Chop_To_Float(FPU::Chop_Multiply(FPU::Chop_Subtract(
				FPU::Chop_Multiply(static_cast<double>(drawZ), 4.656612877414201e-10), 0.5), position));
			int const ox = FPU::Ftol(FPU::Chop_Add(jitterX, spiral[0]));
			int const oy = FPU::Ftol(FPU::Chop_To_Float(FPU::Chop_Add(jitterY, spiral[1])));
			int const oz = FPU::Ftol(FPU::Chop_To_Float(FPU::Chop_Add(jitterZ, spiral[2])));
			CoordStruct const here = Location;
			CoordStruct point;
			LerpCoords(&point, &here, &TargetCoords, along); // 0x75F540
			CoordStruct const place{point.X + ox, point.Y + oy, point.Z + oz};
			// The original writes through null when the type holds no
			// particle or memory runs out; none is placed here then.
			if (Type->HoldsWhat == -1) {
				continue;
			}
			ParticleClass * const particle =
				GameNew<ParticleClass>(ParticleTypeClass::Array.Items[Type->HoldsWhat], &place, &place, this);
			if (particle == nullptr) {
				continue;
			}
			Particles.AddItem(particle); // 0x630250
			particle->Direction[0] = heading.X; // +0x10C
			particle->Direction[1] = heading.Y;
			particle->Direction[2] = heading.Z;
			int const moveZ = Random().RandomRanged(0, 0x7FFFFFFE);
			int const moveY = Random().RandomRanged(0, 0x7FFFFFFE);
			int const moveX = Random().RandomRanged(0, 0x7FFFFFFE);
			double const movement = Type->MovementPerturbationCoefficient; // +0x2E8
			double const bendX = FPU::Chop_Multiply(FPU::Chop_Subtract(FPU::Chop_Multiply(static_cast<double>(moveX),
				4.656612877414201e-10), 0.5), movement);
			float const bendY = FPU::Chop_To_Float(FPU::Chop_Multiply(FPU::Chop_Subtract(
				FPU::Chop_Multiply(static_cast<double>(moveY), 4.656612877414201e-10), 0.5), movement));
			float const bendZ = FPU::Chop_To_Float(FPU::Chop_Multiply(FPU::Chop_Subtract(
				FPU::Chop_Multiply(static_cast<double>(moveZ), 4.656612877414201e-10), 0.5), movement));
			particle->Direction[0] = FPU::Chop_To_Float(FPU::Chop_Add(bendX, particle->Direction[0]));
			particle->Direction[1] = FPU::Chop_To_Float(FPU::Chop_Add(bendY, particle->Direction[1]));
			particle->Direction[2] = FPU::Chop_To_Float(FPU::Chop_Add(bendZ, particle->Direction[2]));
			Normalize(particle->Direction);
			// The speed's random walk: (draw + the last step - 0.5) times
			// half the VelocityPerturbationCoefficient, at most that
			// coefficient and at least minus the MovementPerturbation-
			// Coefficient (quirk kept: the lower bound reads +0x2E8).
			double const velocity = Type->VelocityPerturbationCoefficient; // +0x2F0
			double const walk = FPU::Chop_Multiply(FPU::Chop_Subtract(FPU::Chop_Add(FPU::Chop_Multiply(
				static_cast<double>(Random().RandomRanged(0, 0x7FFFFFFE)), 4.656612877414201e-10), speedStep), 0.5),
				FPU::Chop_Multiply(velocity, 0.5)); // 0x7E1738
			double step = velocity > walk ? walk : velocity;
			if (!(step > -movement)) {
				step = -movement;
			}
			speedStep = FPU::Chop_To_Float(step);
			particle->Speed = FPU::Chop_To_Float(FPU::Chop_Add(speedStep, particle->Type->Velocity)); // +0x2FC
		}
		if (Type->Laser) { // +0x30B
			// operator new(0x5C); not kept: the beam lists itself.
			new LaserDrawClass(Location, TargetCoords, 0, 1, Type->LaserColor, ColorStruct{0, 0, 0}, ColorStruct{0, 0, 0},
				10, false, true, 0.5f, 0.0f); // 0x54FE60; +0x308
		}
		TimeToDie = true;
	}
	UpdateAndSweep(Particles);
}
