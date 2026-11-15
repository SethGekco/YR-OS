// The class factories' constructors of the animation, particle, particle
// system and terrain classes (wave 18a, world), run over objects the C++
// default constructors made (ConstructNoInit).
// VERIFIES 0x422720
// VERIFIES 0x62BB20
// VERIFIES 0x62DF20
// VERIFIES 0x71BDF0
//
// Expected values by hand from the disassembly. Every field each
// constructor writes is scribbled over first and checked afterwards;
// fields it does not write keep the scribbles. The animation: stage 0
// with its timer started at the current frame (321 here), no type,
// followed object or palette (index -1), TintColor 1000, the depth
// adjustments 0, the state flags cleared but RemainingIterations 1 and
// SkipProcessOnce, the tumble's doubles 0 and its angles the identity
// (0, 0, 0, 1), Accum 0, LoopDelay 0, listed in AnimClass::Array, both
// sound handles fresh, alive; no id made. The particle: everything 0 but
// the drift (0, 0, -1); listed in ParticleClass::Array. The system: the
// list empty with no storage, growing by 10; the counts 0; listed in
// ParticleSystemClass::Array and twice among the object listeners (once
// from ObjectClass's constructor). The terrain object: stage 0 with its
// timer started now, no type, not burning or crumbling, the rectangle 0;
// listed in TerrainClass::Array and in TargetIndex under its id. Each
// leaves its lists again when deleted.
#include "w12n_common.h"

#include "object/pointerexpirednotification.h"
#include "particle/particleclass.h"
#include "particle/particlesystemclass.h"
#include "target/targetindex.h"
#include "terrain/terrainclass.h"

#include <cstdint>
#include <cstring>

using namespace W12n;

namespace {

template<class T>
T * Fake(unsigned id)
{
	return reinterpret_cast<T *>(static_cast<std::uintptr_t>(id));
}

// A particle system that only holds its fields (Update and DrawIt are
// pure in ParticleSystemClass's header).
struct System final : ParticleSystemClass
{
	void Update() override {}
	void DrawIt(Point2D const *, RectangleStruct const *) const override {}
};

int Listed(DynamicVectorClass<AbstractClass *> const & list, AbstractClass const * object)
{
	int count = 0;
	for (int i = 0; i < list.Count; ++i) {
		if (list.Items[i] == object) {
			++count;
		}
	}
	return count;
}

void TestAnim()
{
	int const anims = AnimClass::Array.Count;
	Unsorted::CurrentFrame = 321;
	AnimClass * const anim = new AnimClass;
	anim->UniqueID = 0x7001;
	// Written by the constructor.
	anim->Animation.Value = 9;
	anim->Animation.HasChanged = true;
	anim->Animation.Timer.StartTime = 5;
	anim->Animation.Timer.TimeLeft = 6;
	anim->Animation.Rate = 4;
	anim->Animation.Step = 3;
	anim->Type = Fake<AnimTypeClass>(0x10);
	anim->OwnerObject = Fake<ObjectClass>(0x20);
	anim->unknown_D0 = 5;
	anim->LightConvert = Fake<LightConvertClass>(0x30);
	anim->LightConvertIndex = 3;
	anim->TintColor = 7;
	anim->ZAdjust = 8;
	anim->YSortAdjust = 9;
	anim->IsBuildingAnim = true;
	anim->UnderTemporal = true;
	anim->Paused = true;
	anim->Unpaused = true;
	anim->PausedAnimFrame = 4;
	anim->Reverse = true;
	anim->Bounce.Elasticity = 1.5;
	anim->Bounce.Gravity = 2.5;
	anim->Bounce.MaxVelocity = 3.5;
	anim->Bounce.CurrentAngle = Quaternion(1.0f, 2.0f, 3.0f, 4.0f);
	anim->Bounce.AngularVelocity = Quaternion(5.0f, 6.0f, 7.0f, 8.0f);
	anim->Accum = 0.5;
	anim->TimeToDie = true;
	anim->LoopDelay = 6;
	anim->HasExtras = true;
	anim->RemainingIterations = 9;
	anim->UseCellLightConvert = true;
	anim->DeleteOnMapCleanup = true;
	anim->UnableToContinue = true;
	anim->SkipProcessOnce = false;
	anim->Invisible = true;
	anim->PowerOff = true;
	anim->StartSoundAudioController.Stamp = 99;
	anim->StopSoundAudioController.Stamp = 98;
	anim->IsAlive = false;
	// Not written.
	anim->Bounce.Coords = Vector3D<float>{1.0f, 2.0f, 3.0f};
	anim->FlamingGuyCoords = CoordStruct{1, 2, 3};
	anim->FlamingGuyRetries = 4;
	std::strcpy(anim->PaletteName, "KEEP.PAL");
	anim->TranslucencyLevel = 7;
	anim->AttachedBullet = Fake<BulletClass>(0x40);
	anim->Owner = Fake<HouseClass>(0x50);
	anim->AnimFlags = 0x601;
	anim->IsInert = true;
	anim->IsFogged = true;
	anim->FlamingGuyExpire = true;

	anim->ConstructNoInit();
	Check("anim: stage 0, its timer started now with nothing left, step 1", anim->Animation.Value == 0
		&& !anim->Animation.HasChanged && anim->Animation.Timer.StartTime == 321 && anim->Animation.Timer.TimeLeft == 0
		&& anim->Animation.Rate == 0 && anim->Animation.Step == 1);
	Check("anim: no type, followed object or palette, index -1, D0 -1", anim->Type == nullptr
		&& anim->OwnerObject == nullptr && anim->LightConvert == nullptr && anim->LightConvertIndex == -1
		&& anim->unknown_D0 == -1);
	Check("anim: TintColor 1000, no depth adjustments", anim->TintColor == 1000 && anim->ZAdjust == 0
		&& anim->YSortAdjust == 0);
	Check("anim: building, temporal, pause and reverse flags cleared", !anim->IsBuildingAnim && !anim->UnderTemporal
		&& !anim->Paused && !anim->Unpaused && anim->PausedAnimFrame == 0 && !anim->Reverse);
	Check("anim: the tumble's doubles 0, identity angles, its position kept", anim->Bounce.Elasticity == 0.0
		&& anim->Bounce.Gravity == 0.0 && anim->Bounce.MaxVelocity == 0.0 && anim->Bounce.CurrentAngle.X == 0.0f
		&& anim->Bounce.CurrentAngle.Y == 0.0f && anim->Bounce.CurrentAngle.Z == 0.0f
		&& anim->Bounce.CurrentAngle.W == 1.0f && anim->Bounce.AngularVelocity.X == 0.0f
		&& anim->Bounce.AngularVelocity.W == 1.0f && anim->Bounce.Coords.X == 1.0f);
	Check("anim: Accum 0, no loop delay, not dying", anim->Accum == 0.0 && anim->LoopDelay == 0 && !anim->TimeToDie);
	Check("anim: RemainingIterations 1 and SkipProcessOnce, the other flags cleared", !anim->HasExtras
		&& anim->RemainingIterations == 1 && !anim->UseCellLightConvert && !anim->DeleteOnMapCleanup
		&& !anim->UnableToContinue && anim->SkipProcessOnce && !anim->Invisible && !anim->PowerOff);
	Check("anim: both sound handles fresh", anim->StartSoundAudioController.Stamp == 0
		&& anim->StartSoundAudioController.Event == nullptr && anim->StopSoundAudioController.Stamp == 0);
	Check("anim: alive, listed in Array", anim->IsAlive && AnimClass::Array.Count == anims + 1
		&& AnimClass::Array.Items[anims] == anim);
	Check("anim: no id made", anim->UniqueID == 0x7001);
	Check("anim: the fields it does not write kept", anim->FlamingGuyCoords.X == 1 && anim->FlamingGuyCoords.Z == 3
		&& anim->FlamingGuyRetries == 4 && std::strcmp(anim->PaletteName, "KEEP.PAL") == 0
		&& anim->TranslucencyLevel == 7 && anim->AttachedBullet == Fake<BulletClass>(0x40)
		&& anim->Owner == Fake<HouseClass>(0x50) && anim->AnimFlags == 0x601 && anim->IsInert && anim->IsFogged
		&& anim->FlamingGuyExpire);

	anim->AttachedBullet = nullptr;
	anim->Owner = nullptr;
	delete anim;
	CheckIs("anim: deleted, Array as it was", AnimClass::Array.Count, anims);
}

void TestParticle()
{
	int const particles = ParticleClass::Array.Count;
	ParticleClass * const particle = new ParticleClass;
	particle->Type = Fake<ParticleTypeClass>(0x10);
	particle->Color = ColorStruct{1, 2, 3};
	particle->ColorIndex = 4;
	particle->ColorFactor = 0.5;
	particle->Velocity = CoordStruct{5, 6, 7};
	particle->Drift[0] = 1.0f;
	particle->Drift[1] = 2.0f;
	particle->Drift[2] = 3.0f;
	particle->unknown_D8 = 8;
	particle->unknown_DC = 9;
	particle->unknown_E0 = 10;
	particle->Speed = 11.0f;
	particle->TargetCoords = CoordStruct{12, 13, 14};
	particle->StartCoords = CoordStruct{15, 16, 17};
	particle->unknown_coords_100 = CoordStruct{18, 19, 20};
	for (int i = 0; i < 3; ++i) {
		particle->Direction[i] = 1.5f;
		particle->Position[i] = 2.5f;
	}
	particle->ParticleSystem = Fake<ParticleSystemClass>(0x20);
	particle->StateAIAdvance = 1;
	particle->unknown_12D = 2;
	particle->StartStateAI = 3;
	particle->Translucency = 4;
	particle->unknown_130 = 5;
	particle->unknown_131 = 6;
	// Not written.
	particle->RemainingEC = 21;
	particle->RemainingDC = 22;

	particle->ConstructNoInit();
	Check("particle: no type or system, black, no colour entry or blend", particle->Type == nullptr
		&& particle->ParticleSystem == nullptr && particle->Color.R == 0 && particle->Color.G == 0
		&& particle->Color.B == 0 && particle->ColorIndex == 0 && particle->ColorFactor == 0.0);
	Check("particle: no velocity or speed, the drift (0, 0, -1)", particle->Velocity.X == 0 && particle->Velocity.Y == 0
		&& particle->Velocity.Z == 0 && particle->Speed == 0.0f && particle->Drift[0] == 0.0f
		&& particle->Drift[1] == 0.0f && particle->Drift[2] == -1.0f);
	Check("particle: D8, DC and E0 0", particle->unknown_D8 == 0 && particle->unknown_DC == 0 && particle->unknown_E0 == 0);
	Check("particle: the three coordinates zero", particle->TargetCoords.X == 0 && particle->TargetCoords.Z == 0
		&& particle->StartCoords.Y == 0 && particle->unknown_coords_100.X == 0 && particle->unknown_coords_100.Z == 0);
	Check("particle: no direction or position", particle->Direction[0] == 0.0f && particle->Direction[2] == 0.0f
		&& particle->Position[1] == 0.0f && particle->Position[2] == 0.0f);
	Check("particle: the state bytes 0", particle->StateAIAdvance == 0 && particle->unknown_12D == 0
		&& particle->StartStateAI == 0 && particle->Translucency == 0 && particle->unknown_130 == 0
		&& particle->unknown_131 == 0);
	Check("particle: the remaining counts kept", particle->RemainingEC == 21 && particle->RemainingDC == 22);
	Check("particle: listed in Array", ParticleClass::Array.Count == particles + 1
		&& ParticleClass::Array.Items[particles] == particle);

	delete particle;
	CheckIs("particle: deleted, Array as it was", ParticleClass::Array.Count, particles);
}

void TestSystem()
{
	DynamicVectorClass<AbstractClass *> const & listeners = PointerExpiredNotification::NotifyInvalidObject.Array;
	int const systems = ParticleSystemClass::Array.Count;
	System * const system = new System;
	CheckIs("system: listed once by ObjectClass's constructor", Listed(listeners, system), 1);
	system->Type = Fake<ParticleSystemTypeClass>(0x10);
	system->Particles.CapacityIncrement = 3;
	system->TargetCoords = CoordStruct{1, 2, 3};
	system->Owner = Fake<ObjectClass>(0x20);
	system->Target = Fake<AbstractClass>(0x30);
	system->SpawnFrames = 4.0f;
	system->Lifetime = 5;
	system->SparkSpawnFrames = 6;
	system->SpotlightRadius = 29;
	system->TimeToDie = true;
	system->unknown_bool_F9 = true;
	// Not written.
	system->SpawnDistanceToOwner = CoordStruct{7, 8, 9};
	system->OwnerHouse = Fake<HouseClass>(0x40);

	system->ConstructNoInit();
	Check("system: no type, owner or target, the target coordinates zero", system->Type == nullptr
		&& system->Owner == nullptr && system->Target == nullptr && system->TargetCoords.X == 0
		&& system->TargetCoords.Y == 0 && system->TargetCoords.Z == 0);
	Check("system: the list empty, no storage, growing by 10", system->Particles.Items == nullptr
		&& system->Particles.Capacity == 0 && system->Particles.Count == 0 && system->Particles.IsInitialized
		&& !system->Particles.IsAllocated && system->Particles.CapacityIncrement == 10);
	Check("system: the counts 0, not told to die", system->SpawnFrames == 0.0f && system->Lifetime == 0
		&& system->SparkSpawnFrames == 0 && system->SpotlightRadius == 0 && !system->TimeToDie
		&& !system->unknown_bool_F9);
	Check("system: SpawnDistanceToOwner and OwnerHouse kept", system->SpawnDistanceToOwner.X == 7
		&& system->SpawnDistanceToOwner.Z == 9 && system->OwnerHouse == Fake<HouseClass>(0x40));
	Check("system: listed in Array", ParticleSystemClass::Array.Count == systems + 1
		&& ParticleSystemClass::Array.Items[systems] == system);
	CheckIs("system: listed a second time among the object listeners", Listed(listeners, system), 2);

	system->OwnerHouse = nullptr;
	delete system;
	CheckIs("system: deleted, Array as it was", ParticleSystemClass::Array.Count, systems);
	CheckIs("system: deleted, out of the object listeners", Listed(listeners, system), 0);
}

void TestTerrain()
{
	int const objects = TerrainClass::Array.Count;
	int const indexed = TargetIndex.Count();
	Unsorted::CurrentFrame = 654;
	TerrainClass * const tree = new TerrainClass;
	tree->UniqueID = 0x7002;
	tree->Animation.Value = 3;
	tree->Animation.HasChanged = true;
	tree->Animation.Timer.TimeLeft = 7;
	tree->Animation.Rate = 2;
	tree->Animation.Step = 4;
	tree->Type = Fake<TerrainTypeClass>(0x10);
	tree->IsBurning = true;
	tree->IsCrumbling = true;
	tree->unknown_rect_D0 = RectangleStruct{1, 2, 3, 4};

	tree->ConstructNoInit();
	Check("terrain: stage 0, its timer started now with nothing left, step 1", tree->Animation.Value == 0
		&& !tree->Animation.HasChanged && tree->Animation.Timer.StartTime == 654 && tree->Animation.Timer.TimeLeft == 0
		&& tree->Animation.Rate == 0 && tree->Animation.Step == 1);
	Check("terrain: no type, not burning or crumbling, the rectangle 0", tree->Type == nullptr && !tree->IsBurning
		&& !tree->IsCrumbling && tree->unknown_rect_D0.X == 0 && tree->unknown_rect_D0.Y == 0
		&& tree->unknown_rect_D0.Width == 0 && tree->unknown_rect_D0.Height == 0);
	Check("terrain: listed in Array", TerrainClass::Array.Count == objects + 1
		&& TerrainClass::Array.Items[objects] == tree);
	Check("terrain: in TargetIndex under its id, no id made", tree->UniqueID == 0x7002
		&& TargetIndex.Count() == indexed + 1 && TargetIndex.Is_Present(0x7002) && TargetIndex[0x7002] == tree);

	delete tree;
	Check("terrain: deleted, Array and TargetIndex as they were", TerrainClass::Array.Count == objects
		&& TargetIndex.Count() == indexed && !TargetIndex.Is_Present(0x7002));
}

} // namespace

int main()
{
	static World world;
	TestAnim();
	TestParticle();
	TestSystem();
	TestTerrain();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
