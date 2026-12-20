// VERIFIES 0x421EA0 (the AnimClass constructor),
// VERIFIES 0x424CE0 (AnimClass::Start),
// VERIFIES 0x424F00 (AnimClass::Middle),
// VERIFIES 0x425530 (AnimClass::Limbo) and
// VERIFIES 0x4255B0 (AnimClass::UnInit).
// Expected values worked out by hand from the pseudocode and the
// disassembly; whatever depends on the scenario's random numbers is
// compared with a second generator on the same seed, the tumble's start
// velocity through the same chopped arithmetic (runtime/fpu.h) written out
// again here from the disassembly.
#include "w10a_world.h"

#include "anim/animclass.h"
#include "animtype/animtypeclass.h"
#include "audio/vocclass.h"
#include "convert/colorscheme.h"
#include "display/displayclass.h"
#include "game/gameoptionsclass.h"
#include "graphics/shpstruct.h"
#include "ini/cciniclass.h"
#include "library/delta6.h"
#include "library/library.h"
#include "runtime/fixes.h"
#include "runtime/fpu.h"
#include "runtime/priorityqueue.h"
#include "smudge/smudgeclass.h"
#include "smudge/smudgetypeclass.h"
#include "trigger/destroyedobjects.h"
#include "types/tiberiumclass.h"
#include "types/warheadtypeclass.h"
#include "w18a_testqueue.h"

#include <bit>
#include <cstring>

using namespace W10a;

namespace {

World * worldPointer = nullptr;
#define world (*worldPointer)

struct Shape
{
	SHPStruct Header;
	SHPFrame Frames[16];
};

// An owner that records being told its animation died (slot 24).
class Owner : public FakeObject
{
public:
	void AnimPointerExpired(AnimClass * anim) override
	{
		++Told;
		LastAnim = anim;
		FakeObject::AnimPointerExpired(anim);
	}
	int Told = 0;
	AnimClass * LastAnim = nullptr;
};

int Abs(int draw)
{
	return draw < 0 ? -draw : draw;
}

// Takes the animations (and what they queued) made since the counts were
// taken out of the lists again and frees them.
struct Cleanup
{
	int Anims = AnimClass::Array.Count;
	int Destroyed = DestroyedObjects.Count;
	~Cleanup()
	{
		while (AnimClass::Array.Count > Anims) {
			AnimClass * const anim = AnimClass::Array.Items[AnimClass::Array.Count - 1];
			--AnimClass::Array.Count;
			delete anim;
		}
		DestroyedObjects.Count = Destroyed;
	}
};

AnimClass * Newest()
{
	return AnimClass::Array.Items[AnimClass::Array.Count - 1];
}

CoordStruct const Here{5 * 256 + 128, 5 * 256 + 128, 0};

// A plain type: frames 0 to 9, no sounds, no Middle at the start.
void Plain(AnimTypeClass & type)
{
	type.End = 10;
	type.LoopEnd = 8;
	type.LoopCount = 2;
	type.Rate = 3;
	type.MiddleFrameIndex = 5;
	type.YSortAdjust = 5;
	type.ZAdjust = 7;
}

// The first seed from `from` on whose first draw satisfies `wanted`.
template<class F>
unsigned SeedWhere(unsigned from, F wanted)
{
	for (unsigned seed = from;; ++seed) {
		Randomizer probe(seed);
		if (wanted(probe.Random())) {
			return seed;
		}
	}
}

// --- 0x421EA0 --------------------------------------------------------------

void TestConstructor()
{
	world.Reset();
	ScenarioClass & scenario = world.Scenario;
	Unsorted::CurrentFrame = 500;

	// No type: built, listed, and removed again at once.
	{
		Cleanup cleanup;
		AnimClass * const anim = new AnimClass(nullptr, Here, 0, 1, 0x600u, 0, false);
		Check("no type: listed", AnimClass::Array.Count == cleanup.Anims + 1 && Newest() == anim);
		Check("no type: removed again (not alive, queued as destroyed)", !anim->IsAlive
			&& DestroyedObjects.Count == cleanup.Destroyed + 1 && DestroyedObjects.Items[cleanup.Destroyed] == anim);
		Check("no type: the members", anim->Type == nullptr && anim->unknown_D0 == -1 && anim->LightConvertIndex == -1
			&& anim->TintColor == 1000 && anim->Accum == 1.0 && anim->RemainingIterations == 1 && anim->SkipProcessOnce
			&& anim->AnimFlags == 0x600u && anim->Animation.Step == 1 && anim->Animation.Timer.StartTime == 500);
	}

	static AnimTypeClass type;
	Plain(type);
	{
		Cleanup cleanup;
		scenario.Random = Randomizer(31u);
		Randomizer twin(31u);
		AnimClass * const anim = new AnimClass(&type, Here, 4, 3, 0x1600u, 0, false);
		Check("plain: listed and alive", Newest() == anim && anim->IsAlive);
		Check("plain: the type's adjustments", anim->Type == &type && anim->YSortAdjust == 5 && anim->ZAdjust == 7);
		Check("plain: the stage: frame 0, the type's rate, forwards", anim->Animation.Value == 0 && anim->Animation.Rate == 3
			&& anim->Animation.Step == 1 && anim->Animation.Timer.StartTime == 500 && anim->Animation.Timer.TimeLeft == 3
			&& !anim->Animation.HasChanged);
		Check("plain: the arguments", anim->LoopDelay == 4 && anim->AnimFlags == 0x1600u && !anim->Reverse);
		// LoopCount 2 times three loops.
		Check("plain: the iterations", anim->RemainingIterations == 6);
		Check("plain: the flags", !anim->HasExtras && anim->SkipProcessOnce && !anim->IsInert && !anim->Invisible && !anim->PowerOff
			&& !anim->UseCellLightConvert && !anim->DeleteOnMapCleanup && !anim->TimeToDie && !anim->Paused);
		Check("plain: the rest", anim->OwnerObject == nullptr && anim->unknown_D0 == -1 && anim->LightConvert == nullptr
			&& anim->LightConvertIndex == -1 && anim->TintColor == 1000 && anim->Accum == 1.0 && anim->AttachedBullet == nullptr
			&& anim->Owner == nullptr && anim->PaletteName[0] == '\0' && anim->FlamingGuyRetries == 0);
		Check("plain: the tumble is at rest", anim->Bounce.Elasticity == 0.0 && anim->Bounce.CurrentAngle.W == 1.0f
			&& anim->Bounce.CurrentAngle.X == 0.0f && anim->Bounce.AngularVelocity.W == 1.0f);
		Check("plain: outside a game it stays in limbo", anim->InLimbo);
		Check("plain: no draw", scenario.Random.Random() == twin.Random());
	}

	// The z adjustment given; reverse; the loop count's low byte.
	{
		Cleanup cleanup;
		AnimClass * anim = new AnimClass(&type, Here, 4, 0, 0x600u, 9, true);
		Check("given ZAdjust wins", anim->ZAdjust == 9);
		Check("reverse: the frame before LoopEnd, backwards", anim->Reverse && anim->Animation.Value == 7 && anim->Animation.Step == -1);
		Check("a loop count of 0 counts as 1", anim->RemainingIterations == 2);
		type.Reverse = true;
		anim = new AnimClass(&type, Here, 4, -5, 0x600u, 0, false);
		Check("a Reverse type: backwards, the object's flag stays", !anim->Reverse && anim->Animation.Value == 7
			&& anim->Animation.Step == -1 && anim->RemainingIterations == 2);
		type.Reverse = false;
		type.LoopCount = 100;
		anim = new AnimClass(&type, Here, 4, 3, 0x600u, 0, false);
		Check("the iterations keep the product's low byte (300 -> 44)", anim->RemainingIterations == 44);
		type.LoopCount = 128;
		anim = new AnimClass(&type, Here, 4, 2, 0x600u, 0, false);
		Check("a product of 256 is 0 and becomes 1", anim->RemainingIterations == 1);
		type.LoopCount = 0;
		anim = new AnimClass(&type, Here, 4, 2, 0x600u, 0, false);
		Check("no loop count becomes 1", anim->RemainingIterations == 1);
		type.LoopCount = 2;
	}

	// End and LoopEnd from the picture.
	{
		Cleanup cleanup;
		static Shape shape;
		shape.Header.Frames = 12;
		type.Image = &shape.Header;
		type.End = -1;
		type.LoopEnd = -1;
		new AnimClass(&type, Here, 4, 1, 0x600u, 0, false);
		Check("End -1: the picture's frame count; LoopEnd -1: End", type.End == 12 && type.LoopEnd == 12);
		type.End = -1;
		type.LoopEnd = 5;
		type.Shadow = true;
		new AnimClass(&type, Here, 4, 1, 0x600u, 0, false);
		Check("End -1 with Shadow: half the frames; a set LoopEnd stays", type.End == 6 && type.LoopEnd == 5);
		type.Shadow = false;
		type.End = 3;
		new AnimClass(&type, Here, 4, 1, 0x600u, 0, false);
		Check("a set End stays", type.End == 3);
		type.Image = nullptr;
		type.End = -1;
		type.LoopEnd = -1;
		new AnimClass(&type, Here, 4, 1, 0x600u, 0, false);
		Check("End -1 without a picture stays -1", type.End == -1 && type.LoopEnd == -1);
		Plain(type);
	}

	// The rate: RandomRate, Normalized.
	{
		Cleanup cleanup;
		scenario.Random = Randomizer(77u);
		Randomizer twin(77u);
		type.RandomRateMin = 2;
		type.RandomRateMax = 9;
		AnimClass * anim = new AnimClass(&type, Here, 4, 1, 0x600u, 0, false);
		int const drawn = twin.RandomRanged(2, 9);
		Check("RandomRate: a rate drawn between its ends", anim->Animation.Rate == drawn && anim->Animation.Timer.TimeLeft == drawn);
		type.RandomRateMin = 0;
		type.RandomRateMax = 4;
		anim = new AnimClass(&type, Here, 4, 1, 0x600u, 0, false);
		Check("RandomRate from 0", anim->Animation.Rate == twin.RandomRanged(0, 4));
		type.RandomRateMin = 9;
		type.RandomRateMax = 2;
		anim = new AnimClass(&type, Here, 4, 1, 0x600u, 0, false);
		Check("RandomRate out of order: the type's Rate", anim->Animation.Rate == 3);
		type.RandomRateMin = 0;
		type.RandomRateMax = 0;
		anim = new AnimClass(&type, Here, 4, 1, 0x600u, 0, false);
		Check("no RandomRate: the type's Rate", anim->Animation.Rate == 3);
		Check("RandomRate: two draws in all", scenario.Random.Random() == twin.Random());
		type.Normalized = true;
		type.Rate = 6;
		anim = new AnimClass(&type, Here, 4, 1, 0x600u, 0, false);
		Check("Normalized: scaled by the game speed", anim->Animation.Rate == GameOptionsClass::Instance.GetAnimSpeed(6)
			&& anim->Animation.Timer.TimeLeft == anim->Animation.Rate);
		type.Normalized = false;
		type.Rate = 3;
	}

	// The layer: air and top types fly at FlightLevel, the others stand
	// on the ground (the floor here is at height 0).
	{
		Cleanup cleanup;
		world.Rules.FlightLevel = 1500;
		type.Layer = Layer::Air;
		AnimClass * anim = new AnimClass(&type, Here, 4, 1, 0x600u, 0, false);
		Check("an Air type is put at FlightLevel", anim->Location.Z == 1500);
		type.Layer = Layer::Top;
		anim = new AnimClass(&type, Here, 4, 1, 0x600u, 0, false);
		Check("a Top type too", anim->Location.Z == 1500);
		type.Layer = Layer::Ground;
		anim = new AnimClass(&type, Here, 4, 1, 0x600u, 0, false);
		Check("a Ground type stands on the ground", anim->Location.Z == 0);
		type.Layer = Layer::Surface;
		anim = new AnimClass(&type, Here, 4, 1, 0x600u, 0, false);
		Check("a Surface type too", anim->Location.Z == 0);
		type.Layer = Layer::Ground;
	}

	// In a game the animation goes on the map at the position given.
	Game::IsActive = true;
	Unsorted::ScenarioInit = 1;
	{
		Cleanup cleanup;
		CoordStruct const at{5 * 256 + 100, 5 * 256 + 60, 40};
		AnimClass * const anim = new AnimClass(&type, at, 4, 1, 0x600u, 0, false);
		Check("on the map: at the position", !anim->InLimbo && anim->IsOnMap && anim->Location.X == at.X && anim->Location.Y == at.Y
			&& anim->Location.Z == 40);
		Check("on the map: in the ground layer", anim->LastLayer == Layer::Ground);
		anim->Limbo();
	}

	// A Bouncer: tumbling from where it is, 10 leptons up.
	{
		Cleanup cleanup;
		type.Bouncer = true;
		type.Elasticity = 0.75;
		type.MaxXYVel = 2.6;          // 2 * 2.6 = 5.2: a range of 5
		type.MinZVel = 3.5;
		type.unknown_double_320 = 9.25; // 9.25 - 3.5 + 1 = 6.75: a range of 6
		scenario.Random = Randomizer(2024u);
		Randomizer twin(2024u);
		CoordStruct const at{5 * 256 + 100, 5 * 256 + 60, 40};
		AnimClass * const anim = new AnimClass(&type, at, 4, 1, 0x600u, 0, false);
		int const first = twin.Random();
		int const second = twin.Random();
		int const third = twin.Random();
		float const vx = FPU::Chop_To_Float(FPU::Chop_Subtract(static_cast<double>(Abs(third) % 5), 2.6));
		float const vy = FPU::Chop_To_Float(FPU::Chop_Subtract(static_cast<double>(Abs(second) % 5), 2.6));
		float const vz = FPU::Chop_To_Float(FPU::Chop_Add(static_cast<double>(Abs(first) % 6), 3.5));
		Check("bouncer: flagged, on the map where it was put", anim->HasExtras && anim->Location.X == at.X && anim->Location.Z == 40);
		Check("bouncer: the tumble starts 10 leptons up", anim->Bounce.Coords.X == static_cast<float>(at.X)
			&& anim->Bounce.Coords.Y == static_cast<float>(at.Y) && anim->Bounce.Coords.Z == 50.0f);
		Check("bouncer: the velocity (third, second and first draw)", anim->Bounce.Velocity.X == vx && anim->Bounce.Velocity.Y == vy
			&& anim->Bounce.Velocity.Z == vz);
		Check("bouncer: elasticity, gravity 1.4 (a float's worth), no speed cap", anim->Bounce.Elasticity == 0.75
			&& anim->Bounce.Gravity == std::bit_cast<double>(0x3FF6666660000000ull) && anim->Bounce.MaxVelocity == 0.0);
		// BounceClass::Initialize draws three more for the tumbling axis.
		(void)twin.Random();
		(void)twin.Random();
		(void)twin.Random();
		Check("bouncer: six draws", scenario.Random.Random() == twin.Random());
		anim->Limbo();

		// A velocity range of 0: the executable divides by zero (a fault),
		// so only FIX AnimVelocityRangeZero gives no remainder.
		if constexpr (Fixes::Enabled) {
			type.MaxXYVel = 0.25;
			type.MinZVel = 2.0;
			type.unknown_double_320 = 1.5; // 1.5 - 2 + 1 = 0.5: a range of 0
			AnimClass * const still = new AnimClass(&type, at, 4, 1, 0x600u, 0, false);
			Check("bouncer: an empty range gives its lower end", still->Bounce.Velocity.X == -0.25f && still->Bounce.Velocity.Y == -0.25f
				&& still->Bounce.Velocity.Z == 2.0f);
			still->Limbo();
		}
		type.Bouncer = false;
	}

	// A meteor: starting back along its velocity.
	for (unsigned seed : {5u, 6u, 7u, 8u, 9u, 10u}) {
		Cleanup cleanup;
		type.IsMeteor = true;
		type.Elasticity = 0.5;
		type.MaxXYVel = 8.0; // a range of 16
		type.MinZVel = -12.5;
		scenario.Random = Randomizer(seed);
		Randomizer twin(seed);
		CoordStruct const at{6 * 256 + 10, 5 * 256 + 20, 300};
		AnimClass * const anim = new AnimClass(&type, at, 4, 1, 0x600u, 0, false);
		int const first = twin.Random();
		int const second = twin.Random();
		float y = FPU::Chop_To_Float(FPU::Chop_Subtract(static_cast<double>(Abs(first) % 16), 8.0));
		float x = FPU::Chop_To_Float(FPU::Chop_Subtract(static_cast<double>(Abs(second) % 16), 8.0));
		// X below -Y: both turn around.
		if (x < -y) {
			x = -x;
			y = -y;
		}
		int const steps = 70 - Abs(twin.Random() % 20);
		CoordStruct const start{
			FPU::Ftol(FPU::Chop_Subtract(static_cast<double>(at.X), FPU::Chop_Multiply(static_cast<double>(steps), static_cast<double>(x)))),
			FPU::Ftol(FPU::Chop_Subtract(static_cast<double>(at.Y), FPU::Chop_Multiply(static_cast<double>(steps), static_cast<double>(y)))),
			FPU::Ftol(FPU::Chop_Subtract(static_cast<double>(at.Z), FPU::Chop_Multiply(static_cast<double>(steps), -12.5)))};
		bool ok = anim->HasExtras && anim->Bounce.Velocity.X == x && anim->Bounce.Velocity.Y == y && anim->Bounce.Velocity.Z == -12.5f;
		ok = ok && x >= -y && steps >= 51 && steps <= 70;
		// It is put on the map at the start (no 10 leptons added) and the
		// tumble begins there.
		ok = ok && anim->Location.X == start.X && anim->Location.Y == start.Y && anim->Location.Z == start.Z;
		ok = ok && anim->Bounce.Coords.X == static_cast<float>(start.X) && anim->Bounce.Coords.Z == static_cast<float>(start.Z)
			&& anim->Bounce.Elasticity == 0.5;
		if (!ok) {
			std::printf("  seed %u: velocity %g %g %g expected %g %g; at %d %d %d expected %d %d %d\n", seed,
				static_cast<double>(anim->Bounce.Velocity.X), static_cast<double>(anim->Bounce.Velocity.Y),
				static_cast<double>(anim->Bounce.Velocity.Z), static_cast<double>(x), static_cast<double>(y), anim->Location.X,
				anim->Location.Y, anim->Location.Z, start.X, start.Y, start.Z);
		}
		Check("meteor: velocity and start", ok);
		anim->Limbo();
		type.IsMeteor = false;
	}
	Game::IsActive = false;
	Unsorted::ScenarioInit = 0;

	// A loop delay of 0 starts the animation at once: Start silences the
	// stop sound's handle.
	{
		Cleanup cleanup;
		// Nothing to see on a fresh handle; the Start test below pins the
		// body. Here: a type whose Middle is at frame 0 and leaves a crater
		// takes ore from the cell under it, which only Start does.
		type.MiddleFrameIndex = 0;
		type.Crater = true;
		CellClass & origin = world.At(0, 0); // a limbo animation is at the zero position
		static OverlayTypeClass oreType;
		static TiberiumClass ore;
		oreType.Tiberium = true;
		oreType.ArrayIndex = 0;
		ore.ArrayIndex = 0;
		ore.Image = &oreType;
		ore.NumImages = 1;
		OverlayTypeClass * overlayItems[1] = {&oreType};
		LentArray<OverlayTypeClass *> lent(OverlayTypeClass::Array, overlayItems, 1);
		TiberiumClass * oreItems[1] = {&ore};
		TiberiumClass ** const savedOre = TiberiumClass::Array.Items;
		int const savedOreCount = TiberiumClass::Array.Count;
		TiberiumClass::Array.Items = oreItems;
		TiberiumClass::Array.Count = 1;
		origin.OverlayTypeIndex = 0;
		origin.OverlayData = 9;
		new AnimClass(&type, Here, 3, 1, 0x600u, 0, false);
		Check("a loop delay keeps it from starting", origin.OverlayData == 9);
		new AnimClass(&type, Here, 0, 1, 0x600u, 0, false);
		Check("no loop delay: started at once (the Middle took 6 units)", origin.OverlayData == 3);
		origin.OverlayTypeIndex = -1;
		origin.OverlayData = 0;
		TiberiumClass::Array.Items = savedOre;
		TiberiumClass::Array.Count = savedOreCount;
		Plain(type);
		type.Crater = false;
	}
}

// --- 0x425530, 0x4255B0 ----------------------------------------------------

void TestLimboAndUnInit()
{
	world.Reset();
	static AnimTypeClass type;
	Plain(type);
	Game::IsActive = true;
	Unsorted::ScenarioInit = 1;
	{
		Cleanup cleanup;
		CoordStruct const at{5 * 256 + 100, 5 * 256 + 60, 0};
		AnimClass * const anim = new AnimClass(&type, at, 4, 1, 0x600u, 0, false);
		CellClass & under = world.At(5, 5);
		under.Flags = static_cast<unsigned>(CellFlag::AnimAttached) | static_cast<unsigned>(CellFlag::Explored);
		Check("limbo: on the map first", !anim->InLimbo && anim->LastLayer == Layer::Ground);
		Check("limbo: answers true", anim->Limbo());
		Check("limbo: off the map and out of the layers", anim->InLimbo && anim->LastLayer == Layer::None);
		Check("limbo: an ordinary type leaves the cell's flag", under.Flags
			== (static_cast<unsigned>(CellFlag::AnimAttached) | static_cast<unsigned>(CellFlag::Explored)));
		Check("limbo: a second time answers false", !anim->Limbo());

		// A veins type clears the cell's flag, also when the limbo fails.
		type.IsVeins = true;
		Check("limbo: veins, already in limbo", !anim->Limbo());
		Check("limbo: the veins flag of the cell under it is cleared", under.Flags == static_cast<unsigned>(CellFlag::Explored));
		type.IsVeins = false;
	}

	// UnInit.
	{
		Cleanup cleanup;
		CoordStruct const at{5 * 256 + 100, 5 * 256 + 60, 0};
		AnimClass * const anim = new AnimClass(&type, at, 4, 1, 0x600u, 0, false);
		static Owner owner;
		owner.InLimbo = false;
		owner.Location = CoordStruct{1000, 1000, 0};
		anim->SetOwnerObject(&owner);
		Check("uninit: following an owner", anim->OwnerObject == &owner);
		AudioEventClassTag * const marker = reinterpret_cast<AudioEventClassTag *>(&owner);
		anim->StartSoundAudioController.EventType = marker;
		anim->StopSoundAudioController.EventType = marker;
		anim->UnInit();
		Check("uninit: the owner is told", owner.Told == 1 && owner.LastAnim == anim);
		Check("uninit: the animation lets go of it", anim->OwnerObject == nullptr);
		Check("uninit: the start sound's handle forgets its type, the stop sound's is left alone",
			anim->StartSoundAudioController.EventType == nullptr && anim->StopSoundAudioController.EventType == marker);
		Check("uninit: removed", !anim->IsAlive && anim->InLimbo && anim->LastLayer == Layer::None
			&& DestroyedObjects.Count == cleanup.Destroyed + 1 && DestroyedObjects.Items[cleanup.Destroyed] == anim);

		// Without an owner; an inert one and one with a stop sound run the
		// same way here (the sounds are off: VocClass::PlayAt plays
		// nothing).
		AnimClass * const plain = new AnimClass(&type, at, 4, 1, 0x600u, 0, false);
		type.StopSound = 3;
		plain->UnInit();
		Check("uninit: without an owner, with a stop sound", !plain->IsAlive && owner.Told == 1);
		AnimClass * const inert = new AnimClass(&type, at, 4, 1, 0x600u, 0, false);
		inert->IsInert = true;
		inert->UnInit();
		Check("uninit: inert", !inert->IsAlive);
		type.StopSound = -1;
	}
	Game::IsActive = false;
	Unsorted::ScenarioInit = 0;
}

// --- 0x424F00 --------------------------------------------------------------

void TestMiddle()
{
	world.Reset();
	ScenarioClass & scenario = world.Scenario;
	static AnimTypeClass type;
	Plain(type);
	static Shape shape;
	shape.Header.Frames = 12;
	for (int f = 0; f < 12; ++f) {
		shape.Frames[f].Width = static_cast<short>(60 + f);
		shape.Frames[f].Height = static_cast<short>(40 + 2 * f);
	}

	// Smudge types: a small burn, a small crater, a big crater. Tile 0 is
	// what cells without a tile count as; it must be Morphable.
	static SmudgeTypeClass burn, crater, bigCrater;
	burn.Burn = true;
	burn.Width = burn.Height = 1;
	crater.Crater = true;
	crater.Width = crater.Height = 1;
	bigCrater.Crater = true;
	bigCrater.Width = bigCrater.Height = 2;
	SmudgeTypeClass * smudgeItems[3] = {&burn, &crater, &bigCrater};
	LentArray<SmudgeTypeClass *> lentSmudges(SmudgeTypeClass::Array, smudgeItems, 3);
	static IsometricTileTypeClass tile;
	tile.Morphable = true;
	IsometricTileTypeClass * tileItems[1] = {&tile};
	LentArray<IsometricTileTypeClass *> lentTiles(IsometricTileTypeClass::Array, tileItems, 1);
	static OverlayTypeClass oreType;
	static TiberiumClass ore;
	oreType.Tiberium = true;
	oreType.ArrayIndex = 0;
	ore.ArrayIndex = 0;
	ore.Image = &oreType;
	ore.NumImages = 1;
	OverlayTypeClass * overlayItems[1] = {&oreType};
	LentArray<OverlayTypeClass *> lentOverlays(OverlayTypeClass::Array, overlayItems, 1);
	TiberiumClass * oreItems[1] = {&ore};
	TiberiumClass ** const savedOre = TiberiumClass::Array.Items;
	int const savedOreCount = TiberiumClass::Array.Count;
	TiberiumClass::Array.Items = oreItems;
	TiberiumClass::Array.Count = 1;

	Cleanup cleanup;
	AnimClass * const anim = new AnimClass(&type, Here, 4, 1, 0x600u, 0, false);
	anim->Location = Here; // in limbo: put by hand over cell (5, 5)
	CellClass & under = world.At(5, 5);
	int const smudges = SmudgeClass::Array.Count;
	// What the Middle left: the type of the one smudge made, null for none
	// (the smudge is freed again).
	auto const made = [&]() -> SmudgeTypeClass * {
		SmudgeTypeClass * result = nullptr;
		while (SmudgeClass::Array.Count > smudges) {
			SmudgeClass * const smudge = SmudgeClass::Array.Items[SmudgeClass::Array.Count - 1];
			result = smudge->Type;
			delete smudge; // leaves the array
		}
		DestroyedObjects.Count = cleanup.Destroyed;
		return result;
	};

	// Neither Scorch nor Crater: nothing.
	anim->Middle();
	Check("middle: a type that leaves no mark", made() == nullptr);

	// Scorch: a burn.
	type.Scorch = true;
	anim->Middle();
	Check("middle: Scorch leaves a burn", made() == &burn);
	// 30 leptons up or more: nothing.
	anim->Location.Z = 30;
	anim->Middle();
	Check("middle: nothing from 30 leptons up", made() == nullptr);
	anim->Location.Z = 29;
	anim->Middle();
	Check("middle: 29 leptons up still marks", made() == &burn);
	anim->Location.Z = 0;

	// Crater: 6 units of ore go and a small crater is left.
	type.Scorch = false;
	type.Crater = true;
	under.OverlayTypeIndex = 0;
	under.OverlayData = 9;
	anim->Middle();
	Check("middle: Crater takes 6 units of ore", under.OverlayData == 3);
	// (The ore keeps smudges off the cell.)
	Check("middle: no crater on a cell with an overlay", made() == nullptr);
	// LIBRARY Delta6 (Phobos 0.5): [General] AnimCraterDestroyTiberium=no
	// keeps the ore.
	{
		Library::Select(Library::Id::Delta6);
		under.OverlayData = 9;
		anim->Middle();
		Check("middle: delta6, the ore taken by default", under.OverlayData == 3);
		CCINIClass rules;
		rules.WriteString("General", "AnimCraterDestroyTiberium", "no");
		Library::Delta6::Read_Keys_Rules(&rules);
		under.OverlayData = 9;
		anim->Middle();
		Check("middle: delta6, AnimCraterDestroyTiberium=no keeps the ore", under.OverlayData == 9);
		made();
		Library::Clear();
	}
	under.OverlayTypeIndex = -1;
	under.OverlayData = 0;
	anim->Middle();
	Check("middle: Crater leaves a small crater", made() == &crater);
	type.ForceBigCraters = true;
	anim->Middle();
	Check("middle: ForceBigCraters leaves a big one", made() == &bigCrater);
	type.ForceBigCraters = false;

	// The mark's size is the middle frame's, measured once: frame 5 is 65
	// by 50, which is wider than 60 but not higher than 50: small only.
	type.Image = &shape.Header;
	type.MiddleFrameWidth = -1;
	type.MiddleFrameHeight = -1;
	anim->Middle();
	Check("middle: the middle frame is measured", type.MiddleFrameWidth == 65 && type.MiddleFrameHeight == 50);
	Check("middle: 65 by 50 is still a small crater", made() == &crater);
	// Frame 6 is 66 by 52: any crater fits, one is drawn.
	type.MiddleFrameIndex = 6;
	type.MiddleFrameWidth = -1;
	type.MiddleFrameHeight = -1;
	scenario.Random = Randomizer(11u);
	Randomizer twin(11u);
	anim->Middle();
	SmudgeTypeClass * const expected = twin.RandomRanged(0, 1) == 0 ? &crater : &bigCrater;
	Check("middle: 66 by 52 lets any crater fit", type.MiddleFrameWidth == 66 && type.MiddleFrameHeight == 52 && made() == expected);
	// Measured sizes are kept.
	type.MiddleFrameWidth = 10;
	anim->Middle();
	Check("middle: a measured size is not measured again", type.MiddleFrameWidth == 10 && type.MiddleFrameHeight == 52);
	made();
	type.Image = nullptr;

	// Scorch and Crater: a burn when a draw (0 to 0x7FFFFFFE, over
	// 0x7FFFFFFE) is below one half, else the crater.
	type.Scorch = true;
	type.MiddleFrameIndex = 5;
	bool agree = true;
	int burns = 0;
	scenario.Random = Randomizer(321u);
	Randomizer coin(321u);
	for (int i = 0; i < 24; ++i) {
		anim->Middle();
		bool const expectBurn = FPU::Chop_Multiply(static_cast<double>(coin.RandomRanged(0, 0x7FFFFFFE)), 4.656612877414201e-10) < 0.5;
		SmudgeTypeClass * const got = made();
		agree = agree && got == (expectBurn ? &burn : &crater);
		burns += expectBurn ? 1 : 0;
	}
	Check("middle: Scorch and Crater go by the draw", agree && burns > 3 && burns < 21);
	type.Scorch = false;
	type.Crater = false;

	TiberiumClass::Array.Items = savedOre;
	TiberiumClass::Array.Count = savedOreCount;
}

// --- 0x424CE0 --------------------------------------------------------------

// What the techno standing at the animation's place was told when the
// blast reached it. MapClass::DamageArea (0x489280) is the real function
// (pinned in w11a_damage_test): with the warhead's reach of one cell here,
// a distance of 0 says the blast was at the techno's very position.
struct Blast
{
	int Calls = 0;
	int Distance = -1;
	int Damage = 0;
	ObjectClass * Source = nullptr;
	WarheadTypeClass * Warhead = nullptr;
	HouseClass * House = nullptr;
	// What the cell under the blast looked like when the blast came.
	int OverlayThen = 0;
};

struct Struck : FakeTechno
{
	DamageState ReceiveDamage(int * damage, int distance, WarheadTypeClass * warhead, ObjectClass * attacker,
		bool, bool, HouseClass * attackingHouse) override
	{
		++Record->Calls;
		Record->Distance = distance;
		Record->Damage = *damage;
		Record->Source = attacker;
		Record->Warhead = warhead;
		Record->House = attackingHouse;
		Record->OverlayThen = Under->OverlayTypeIndex;
		return DamageState::Unaffected;
	}
	Blast * Record = nullptr;
	CellClass * Under = nullptr;
};

void TestStart()
{
	world.Reset();
	ScenarioClass & scenario = world.Scenario;
	RulesClass & rules = world.Rules;
	static AnimTypeClass type;
	Plain(type);
	static AnimTypeClass debrisType;
	Plain(debrisType);
	static WarheadTypeClass warhead;
	rules.C4Warhead = &warhead;
	rules.TiberiumExplosionDamage = 150;

	static OverlayTypeClass oreType;
	static TiberiumClass ore;
	oreType.Tiberium = true;
	oreType.ArrayIndex = 0;
	ore.ArrayIndex = 0;
	ore.Image = &oreType;
	ore.NumImages = 1;
	OverlayTypeClass * overlayItems[2] = {&oreType, nullptr};
	LentArray<OverlayTypeClass *> lentOverlays(OverlayTypeClass::Array, overlayItems, 1);
	TiberiumClass * oreItems[1] = {&ore};
	TiberiumClass ** const savedOre = TiberiumClass::Array.Items;
	int const savedOreCount = TiberiumClass::Array.Count;
	TiberiumClass::Array.Items = oreItems;
	TiberiumClass::Array.Count = 1;
	std::vector<char> spreadBytes(static_cast<std::size_t>(SurfaceDataCount()), 0);
	std::vector<PriorityQueueNode> spreadNodes(static_cast<std::size_t>(SurfaceDataCount() + 8));
	TestQueue spreadQueue{};
	PriorityQueueNode * spreadHeap[32] = {};
	spreadQueue.Capacity = 32;
	spreadQueue.Nodes = spreadHeap;
	ore.SpreadLogic.Queue = &spreadQueue;
	ore.SpreadLogic.Nodes = spreadNodes.data();
	ore.SpreadLogic.CellIndexesWithTiberium = reinterpret_cast<bool *>(spreadBytes.data());

	Cleanup cleanup;
	AnimClass * const anim = new AnimClass(&type, Here, 4, 1, 0x600u, 0, false);
	anim->Location = Here;
	CellClass & under = world.At(5, 5);
	AudioEventClassTag * const marker = reinterpret_cast<AudioEventClassTag *>(&type);

	Blast blast;
	// The techno that takes the blast, and next door an overlay that would
	// react to a blast with affectsTiberium (Start passes false).
	Struck struck;
	struck.Record = &blast;
	struck.Under = &under;
	struck.InLimbo = false;
	struck.IsOnMap = true;
	struck.Health = 100;
	struck.Location = CoordStruct{Here.X, Here.Y, 33};
	warhead.CellSpread = 1.0f;
	static OverlayTypeClass reactive;
	reactive.ChainReaction = true;
	reactive.ArrayIndex = 1;
	overlayItems[1] = &reactive;
	OverlayTypeClass::Array.Count = 2;
	CellClass & nextDoor = world.At(6, 5);

	// Redrawn, both sound handles silenced (no Report).
	anim->InLimbo = false;
	anim->IsOnMap = true;
	anim->NeedsRedraw = false;
	anim->StartSoundAudioController.EventType = marker;
	anim->StopSoundAudioController.EventType = marker;
	anim->Start();
	Check("start: redrawn", anim->NeedsRedraw);
	Check("start: no Report: both sound handles are silenced", anim->StartSoundAudioController.EventType == nullptr
		&& anim->StopSoundAudioController.EventType == nullptr);
	// With a Report the start handle is handed to the sound instead (the
	// sounds are off here, so it is left as it was).
	type.Report = 2;
	bool const savedVoices = VocClass::VoicesEnabled;
	VocClass::VoicesEnabled = false;
	anim->StartSoundAudioController.EventType = marker;
	anim->StopSoundAudioController.EventType = marker;
	anim->Start();
	Check("start: with a Report the start handle is not silenced, the stop handle is",
		anim->StartSoundAudioController.EventType == marker && anim->StopSoundAudioController.EventType == nullptr);
	// An inert animation plays nothing.
	anim->IsInert = true;
	anim->StartSoundAudioController.EventType = marker;
	anim->Start();
	Check("start: inert: silenced", anim->StartSoundAudioController.EventType == nullptr);
	anim->IsInert = false;
	type.Report = -1;
	VocClass::VoicesEnabled = savedVoices;

	// The Middle at the start only for MiddleFrameIndex 0.
	type.Crater = true;
	under.OverlayTypeIndex = 0;
	under.OverlayData = 20;
	anim->Start();
	Check("start: a middle frame other than 0: no Middle yet", under.OverlayData == 20);
	type.MiddleFrameIndex = 0;
	anim->Start();
	Check("start: middle frame 0: the Middle runs", under.OverlayData == 14);
	type.MiddleFrameIndex = 5;
	type.Crater = false;
	Check("start: no chain reaction, no blast", blast.Calls == 0);

	// The chain reaction: all the ore under it goes, the area is damaged.
	type.TiberiumChainReaction = true;
	under.OverlayTypeIndex = -1;
	anim->Start();
	Check("chain reaction: nothing without ore", blast.Calls == 0);
	under.OverlayTypeIndex = 0;
	under.OverlayData = 4;
	under.Land = LandType::Tiberium;
	anim->IsInert = true;
	anim->Start();
	Check("chain reaction: not for an inert animation", blast.Calls == 0 && under.OverlayTypeIndex == 0);
	anim->IsInert = false;
	anim->Location.Z = 33;
	under.FirstObject = &struck;
	nextDoor.OverlayTypeIndex = 1;
	nextDoor.OverlayData = 5;
	anim->Start();
	Check("chain reaction: the ore is gone", under.OverlayTypeIndex == -1 && under.OverlayData == 0 && under.Land == LandType::Clear);
	Check("chain reaction: one blast at the animation", blast.Calls == 1 && blast.Distance == 0);
	Check("chain reaction: TiberiumExplosionDamage with the C4 warhead, nobody's", blast.Damage == 150 && blast.Warhead == &warhead
		&& blast.Source == nullptr && blast.House == nullptr);
	Check("chain reaction: the blast does not set off the ore around", nextDoor.OverlayTypeIndex == 1 && nextDoor.OverlayData == 5);
	Check("chain reaction: the ore went before the blast", blast.OverlayThen == -1);
	nextDoor.OverlayTypeIndex = -1;
	nextDoor.OverlayData = 0;
	Check("chain reaction: no debris types, no debris", AnimClass::Array.Count == cleanup.Anims + 1);
	anim->Location.Z = 0;

	// Debris: one time in three, one of the ore's debris animations, 10
	// leptons up, tinted by the cell.
	AnimTypeClass * debrisItems[1] = {&debrisType};
	LentArray<AnimTypeClass *> lentDebris(ore.Debris, debrisItems, 1);
	under.Intensity_Normal = 0xFFF0; // read as a signed word: -16
	// The ore's colour names a scheme; the debris takes its LightConvert
	// (a stand-in pointer here, taken out again before the scheme goes).
	static ColorScheme scheme;
	LightConvertClass * const palette = reinterpret_cast<LightConvertClass *>(&debrisType);
	scheme.LightConvert = palette;
	ore.Color = scheme.ArrayIndex - 1;
	Check("the test's scheme is listed", ColorScheme::Array.Items[ore.Color] == &scheme);
	unsigned const hit = SeedWhere(1u, [](int draw) { return Abs(draw) % 3 == 0; });
	unsigned const miss = SeedWhere(1u, [](int draw) { return Abs(draw) % 3 != 0; });
	under.OverlayTypeIndex = 0;
	under.OverlayData = 4;
	scenario.Random = Randomizer(miss);
	anim->Start();
	Check("debris: two times in three none", AnimClass::Array.Count == cleanup.Anims + 1 && blast.Calls == 2);
	under.OverlayTypeIndex = 0;
	under.OverlayData = 4;
	scenario.Random = Randomizer(hit);
	Randomizer twin(hit);
	anim->Start();
	Check("debris: one time in three", AnimClass::Array.Count == cleanup.Anims + 2 && blast.Calls == 3);
	if (AnimClass::Array.Count == cleanup.Anims + 2) {
		AnimClass * const debris = Newest();
		Check("debris: the ore's debris type, playing once", debris->Type == &debrisType && debris->AnimFlags == 0x600u
			&& debris->LoopDelay == 0 && debris->RemainingIterations == 2);
		Check("debris: tinted by the cell's brightness, a signed word", debris->TintColor == -16);
		Check("debris: drawn with the palette of the ore's colour scheme", debris->LightConvert == palette);
	}
	(void)twin.Random();
	(void)twin.RandomRanged(0, 0);
	Check("debris: the draws", scenario.Random.Random() == twin.Random());
	scheme.LightConvert = nullptr;
	under.FirstObject = nullptr;
	warhead.CellSpread = 0.0f;

	TiberiumClass::Array.Items = savedOre;
	TiberiumClass::Array.Count = savedOreCount;
	rules.C4Warhead = nullptr;
	// The blocks were this test's own: nulled before the (static) ore
	// dies, whose destructor frees them (wave 18b).
	ore.SpreadLogic = TiberiumLogic{};
}

} // namespace

int main()
{
	static World theWorld;
	worldPointer = &theWorld;

	TestConstructor();
	TestLimboAndUnInit();
	TestMiddle();
	TestStart();

	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
