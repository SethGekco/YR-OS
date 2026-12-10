// AnimClass's frame and saved-game read (wave 18a, world).
// VERIFIES 0x423AC0
// VERIFIES 0x425280
//
// Expected values by hand from the disassembly; random-dependent ones
// replayed from a copy of the scenario's generator taken before the call;
// the damage left over in Accum from a Python model of the x87's chopped
// add and subtract (0.4 + 1.0 is 1.4, less the 1 dealt 0.3999999999999999;
// 0.4 * 5 is 2.0, plus 0.25 is 2.25, less the 2 dealt 0.25). The game is
// not active, so the animations stay in limbo where they are made. Update:
// the trailer every TrailerSeperation frames (0 divides by zero in the
// executable; none only under FIX AnimTrailerNoSeparation); an animation
// that cannot go on is gone (UnInit: not alive,
// listed in DestroyedObjects, still in AnimClass::Array until that list is
// processed); a first frame is skipped; a loop delay counts down; the
// stage steps once its timer has run out; a loop ends at LoopEnd (from
// LoopStart again, or LoopEnd for a reversed one), the last at End (the
// next type plays on, or the animation is gone); PingPong turns round;
// damage over time gathers in Accum and deals each whole point. Load:
// ObjectClass's answer; both sound handles start afresh; the type, the
// followed object, the attached bullet and the house swizzled; the palette
// again from the colour scheme Save noted (an index past the list leaves
// it null here: the image does not restore an address), or none.
#include "w12n_common.h"

#include "convert/colorscheme.h"
#include "game/gameoptionsclass.h"
#include "graphics/shpstruct.h"
#include "overlaytype/overlaytypeclass.h"
#include "runtime/fixes.h"
#include "terrain/terrainclass.h"

#include <cstdint>
#include <cstring>

using namespace W12n;

namespace {

World * worldPointer = nullptr;

struct FailingStream : ByteStream
{
	long OPENYR_SYSTEM_CALL Read(void *, unsigned long, unsigned long *) override
	{
		return static_cast<long>(static_cast<int>(0x80004005u));
	}
};

template<class T>
T * Fake(unsigned id)
{
	return reinterpret_cast<T *>(static_cast<std::uintptr_t>(id));
}

bool SameGenerator(Randomizer const & a, Randomizer const & b)
{
	return std::memcmp(&a, &b, sizeof(Randomizer)) == 0;
}

ScenarioClass & scenario()
{
	return worldPointer->Scenario;
}

// A plain type: frames 0 to 10, loops from 2 to 8, two frames each, no
// middle frame reached (Start's Middle is skipped too). Every field a test
// changes is set again here.
AnimTypeClass & Plain()
{
	static AnimTypeClass type;
	type.Start = 0;
	type.End = 10;
	type.LoopStart = 2;
	type.LoopEnd = 8;
	type.Rate = 2;
	type.MiddleFrameIndex = 50;
	type.RandomLoopDelayMin = 0;
	type.RandomLoopDelayMax = 0;
	type.PingPong = false;
	type.Next = nullptr;
	type.TrailerAnim = nullptr;
	type.TrailerSeperation = 0;
	type.IsAnimatedTiberium = false;
	type.HideIfNoOre = false;
	type.Damage = 0.0;
	type.Image = nullptr;
	type.Shadow = false;
	return type;
}

// An animation of `type` at (5, 5) with `loops` loops left, past its
// first frame.
AnimClass * Make(AnimTypeClass & type, int loops)
{
	AnimClass * const anim = new AnimClass(&type, Centre(5, 5), 0, 1, 0x600u, 0, false);
	anim->Location = Centre(5, 5);
	anim->SkipProcessOnce = false;
	anim->RemainingIterations = static_cast<unsigned char>(loops);
	return anim;
}

// The stage's timer run out at this frame.
void Due(AnimClass * anim)
{
	anim->Animation.Timer.StartTime = Unsorted::CurrentFrame - anim->Animation.Rate;
	anim->Animation.Timer.TimeLeft = anim->Animation.Rate;
}

void TestStages()
{
	worldPointer->Reset();
	Unsorted::CurrentFrame = 200;
	int const anims = AnimClass::Array.Count;
	int const destroyed = DestroyedObjects.Count;
	AnimTypeClass & type = Plain();

	// The first frame is skipped.
	AnimClass * const first = new AnimClass(&type, Centre(5, 5), 0, 1, 0x600u, 0, false);
	Due(first);
	first->Update();
	Check("first frame: skipped once, nothing stepped", !first->SkipProcessOnce && first->Animation.Value == 0
		&& first->IsAlive);
	first->Update();
	Check("first frame: then it steps", first->Animation.Value == 1 && first->Animation.HasChanged);

	// A loop delay counts down.
	AnimClass * const delayed = Make(type, 1);
	delayed->LoopDelay = 3;
	Due(delayed);
	delayed->Update();
	Check("loop delay: one less, nothing stepped", delayed->LoopDelay == 2 && delayed->Animation.Value == 0);

	// The stage: a step when the timer has run out, none while it runs.
	AnimClass * const anim = Make(type, 3);
	anim->Animation.Value = 3;
	Due(anim);
	anim->Update();
	Check("step: stage 4, changed, the timer from now for 2", anim->Animation.Value == 4 && anim->Animation.HasChanged
		&& anim->Animation.Timer.StartTime == 200 && anim->Animation.Timer.TimeLeft == 2);
	anim->Update();
	Check("step: the timer running, unchanged", anim->Animation.Value == 4 && !anim->Animation.HasChanged);
	anim->PowerOff = true;
	Due(anim);
	anim->Update();
	Check("powered off: no step", anim->Animation.Value == 4);
	anim->PowerOff = false;
	anim->Paused = true;
	anim->Update();
	Check("paused: no step", anim->Animation.Value == 4);
	anim->Paused = false;

	// A loop ends at LoopEnd: from LoopStart again, one loop fewer.
	anim->Animation.Value = 7;
	Due(anim);
	anim->Update();
	Check("loop: one fewer, from LoopStart (2)", anim->RemainingIterations == 2 && anim->Animation.Value == 2
		&& anim->IsAlive && anim->LoopDelay == 0);
	// With a random loop delay.
	type.RandomLoopDelayMin = 5;
	type.RandomLoopDelayMax = 9;
	anim->Animation.Value = 7;
	Due(anim);
	Randomizer twin = scenario().Random;
	int const delay = twin.RandomRanged(5, 9);
	anim->Update();
	Check("loop: the delay drawn", anim->RemainingIterations == 1 && anim->LoopDelay == delay
		&& SameGenerator(twin, scenario().Random));
	type.RandomLoopDelayMin = 0;
	type.RandomLoopDelayMax = 0;
	anim->LoopDelay = 0;

	// Reversed: the loop ends at frame 0 and starts again at LoopEnd.
	AnimClass * const back = Make(type, 3);
	back->Reverse = true;
	back->Animation.Step = -1;
	back->Animation.Value = 1;
	Due(back);
	back->Update();
	Check("reversed: at 0 one fewer, from LoopEnd (8)", back->RemainingIterations == 2 && back->Animation.Value == 8);

	// Looping for ever (255): no fewer.
	AnimClass * const ever = Make(type, 0xFF);
	ever->Animation.Value = 7;
	Due(ever);
	ever->Update();
	Check("for ever: still 255, from LoopStart", ever->RemainingIterations == 0xFF && ever->Animation.Value == 2);

	// The last loop ends at End: gone.
	anim->Animation.Value = 9;
	Due(anim);
	anim->Update();
	Check("last loop: at End (10) gone (UnInit)", anim->Animation.Value == 10 && anim->RemainingIterations == 0
		&& anim->TimeToDie && !anim->IsAlive && DestroyedObjects.Count == destroyed + 1
		&& DestroyedObjects.Items[destroyed] == anim);
	DestroyedObjects.Count = destroyed;

	// PingPong turns round at End on the last loop.
	type.PingPong = true;
	AnimClass * const pong = Make(type, 1);
	pong->Animation.Value = 9;
	Due(pong);
	pong->Update();
	Check("ping-pong: turned round at End, still there", pong->Animation.Value == 10 && pong->Animation.Step == -1
		&& pong->RemainingIterations == 1 && pong->IsAlive);
	type.PingPong = false;

	// The next type plays on.
	static SHPStruct shape{};
	shape.Frames = 12;
	static AnimTypeClass next;
	next.Image = &shape;
	next.Shadow = true;
	next.End = -1;
	next.LoopEnd = -1;
	next.LoopCount = 3;
	next.Start = 1;
	next.Rate = 4;
	next.MiddleFrameIndex = 50;
	type.Next = &next;
	AnimClass * const chain = Make(type, 1);
	chain->Accum = 0.75;
	chain->Animation.Value = 9;
	Due(chain);
	chain->Update();
	Check("next: the next type, its End learnt (12 frames, Shadow: 6) and LoopEnd", chain->Type == &next
		&& next.End == 6 && next.LoopEnd == 6);
	Check("next: its loops, rate and start, Accum cleared", chain->RemainingIterations == 3
		&& chain->Animation.Rate == 4 && chain->Animation.Timer.StartTime == 200 && chain->Animation.Timer.TimeLeft == 4
		&& chain->Animation.Value == 1 && chain->Accum == 0.0 && chain->IsAlive && !chain->UnableToContinue);
	// A random rate.
	next.RandomRateMin = 3;
	next.RandomRateMax = 7;
	AnimClass * const random = Make(type, 1);
	random->Animation.Value = 9;
	Due(random);
	twin = scenario().Random;
	int const rate = twin.RandomRanged(3, 7);
	random->Update();
	Check("next: a random rate drawn", random->Animation.Rate == rate && random->Animation.Timer.TimeLeft == rate
		&& SameGenerator(twin, scenario().Random));
	type.Next = nullptr;

	// End learnt from the picture when the type has none yet.
	AnimTypeClass & learnt = Plain();
	AnimClass * const fresh = Make(learnt, 3);
	learnt.End = -1;
	learnt.LoopEnd = -1;
	learnt.Image = &shape;
	learnt.Shadow = false;
	fresh->Update();
	Check("learn: End from the picture (12), LoopEnd from End", learnt.End == 12 && learnt.LoopEnd == 12);
	learnt.Image = nullptr;

	DropAnims(anims, destroyed);
}

void TestEffects()
{
	worldPointer->Reset();
	Unsorted::CurrentFrame = 99;
	int const anims = AnimClass::Array.Count;
	int const destroyed = DestroyedObjects.Count;
	AnimTypeClass & type = Plain();

	// The trailer every TrailerSeperation frames.
	static AnimTypeClass trail;
	trail.End = 10;
	trail.LoopEnd = 10;
	type.TrailerAnim = &trail;
	type.TrailerSeperation = 3;
	AnimClass * const smoky = Make(type, 3);
	int const before = AnimClass::Array.Count;
	smoky->Update(); // frame 99: 99 % 3 == 0
	Check("trailer: one at frame 99 (every 3)", AnimClass::Array.Count == before + 1
		&& AnimClass::Array.Items[before]->Type == &trail);
	Unsorted::CurrentFrame = 100;
	smoky->Update();
	Check("trailer: none at frame 100", AnimClass::Array.Count == before + 1);
	type.TrailerSeperation = 1;
	smoky->Update();
	Check("trailer: separation 1, every frame", AnimClass::Array.Count == before + 2);
	if constexpr (Fixes::Enabled) {
		// FIX AnimTrailerNoSeparation (the executable divides by zero).
		type.TrailerSeperation = 0;
		smoky->Update();
		Check("trailer: separation 0, none", AnimClass::Array.Count == before + 2);
	}
	smoky->UnableToContinue = true;
	smoky->Update();
	Check("trailer: none once it cannot go on", AnimClass::Array.Count == before + 2);
	type.TrailerAnim = nullptr;
	type.TrailerSeperation = 0;

	// Unable to continue: gone.
	Check("cannot go on: gone (UnInit)", !smoky->IsAlive && DestroyedObjects.Count == destroyed + 1
		&& DestroyedObjects.Items[destroyed] == smoky);
	DestroyedObjects.Count = destroyed;

	// An ore animation whose ore went: the cell 0x180 leptons up and left
	// of (5, 5)'s centre is (4, 4).
	type.IsAnimatedTiberium = true;
	AnimClass * const shine = Make(type, 3);
	shine->Update();
	Check("ore animation: no overlay at (4, 4), it cannot go on", shine->UnableToContinue && shine->IsAlive);
	static OverlayTypeClass overlay;
	overlay.CellAnim = &type;
	static OverlayTypeClass * overlayItems[1] = {&overlay};
	{
		LentArray<OverlayTypeClass *> lent(OverlayTypeClass::Array, overlayItems, 1);
		worldPointer->At(4, 4).OverlayTypeIndex = 0;
		AnimClass * const kept = Make(type, 3);
		kept->Update();
		Check("ore animation: the overlay's CellAnim is its type, it goes on", !kept->UnableToContinue);
		worldPointer->At(4, 4).OverlayTypeIndex = -1;
	}
	type.IsAnimatedTiberium = false;

	// Hidden: HideIfNoOre on a bare cell; the Behind type by ShowHidden.
	type.HideIfNoOre = true;
	AnimClass * const hidden = Make(type, 3);
	hidden->Update();
	Check("no ore: invisible", hidden->Invisible);
	type.HideIfNoOre = false;
	worldPointer->Rules.Behind = &type;
	bool const show = GameOptionsClass::Instance.ShowHidden;
	GameOptionsClass::Instance.ShowHidden = true;
	AnimClass * const behind = Make(type, 3);
	behind->Invisible = true;
	behind->Update();
	Check("Behind, ShowHidden: visible", !behind->Invisible);
	GameOptionsClass::Instance.ShowHidden = false;
	behind->Update();
	Check("Behind, not ShowHidden: invisible", behind->Invisible);
	GameOptionsClass::Instance.ShowHidden = show;
	worldPointer->Rules.Behind = nullptr;

	// Damage over time (FlameDamage2 none here: MapClass::DamageArea misses).
	type.Damage = 0.4;
	AnimClass * const fire = Make(type, 3);
	Check("damage: Accum starts at 1", fire->Accum == 1.0);
	Due(fire);
	fire->Update();
	Check("damage: 1.4 gathered, 1 dealt, 0.3999999999999999 left", fire->Accum == 0.3999999999999999);
	Due(fire);
	fire->IsInert = true;
	fire->Update();
	Check("damage: inert gathers (0.7999999999999999), deals nothing", fire->Accum == 0.7999999999999999);
	fire->IsInert = false;
	static FakeTerrain tree;
	fire->OwnerObject = &tree;
	fire->Accum = 0.25;
	Due(fire);
	fire->Update();
	Check("damage: on a tree five times (2.0), 2 dealt, 0.25 left", fire->Accum == 0.25);
	fire->OwnerObject = nullptr;
	Due(fire);
	fire->Accum = 0.25;
	fire->Update();
	Check("damage: below 1 nothing dealt", fire->Accum == 0.65);
	type.Damage = 0.0;

	DropAnims(anims, destroyed);
}

void TestLoad()
{
	worldPointer->Reset();
	ColorScheme * const scheme = new ColorScheme();
	int const schemeIndex = ColorScheme::Array.FindItemIndex(scheme);
	scheme->LightConvert = Fake<LightConvertClass>(0x7700);

	AnimClass anim;
	anim.Type = Fake<AnimTypeClass>(0x5100);
	anim.OwnerObject = Fake<ObjectClass>(0x5200);
	anim.AttachedBullet = Fake<BulletClass>(0x5300);
	anim.Owner = Fake<HouseClass>(0x5400);
	anim.LightConvert = Fake<LightConvertClass>(0x7700);
	anim.Animation.Value = 6;
	anim.Animation.Rate = 3;
	anim.TintColor = 640;
	anim.ZAdjust = -12;
	anim.LoopDelay = 4;
	anim.Accum = 0.5;
	anim.RemainingIterations = 7;
	anim.Reverse = true;
	std::strcpy(anim.PaletteName, "W18W.PAL");
	ByteStream stream;
	long const saved = anim.AnimClass::Save(&stream, 1);
	Check("save: 0, the scheme's index noted, the 0x1C8-byte image", saved == 0 && schemeIndex != -1
		&& anim.LightConvertIndex == schemeIndex && stream.Bytes.size() == 4 + 0x1C8);

	AnimClass back;
	back.StartSoundAudioController.Stamp = 99;
	back.StopSoundAudioController.Stamp = 98;
	long const loaded = back.AnimClass::Load(&stream);
	CheckIs("load: ObjectClass's 0", loaded, 0);
	Check("load: the fields back", back.Animation.Value == 6 && back.Animation.Rate == 3 && back.TintColor == 640
		&& back.ZAdjust == -12 && back.LoopDelay == 4 && back.Accum == 0.5 && back.RemainingIterations == 7
		&& back.Reverse && std::strcmp(back.PaletteName, "W18W.PAL") == 0 && back.LightConvertIndex == schemeIndex);
	Check("load: both sound handles afresh", back.StartSoundAudioController.Stamp == 0
		&& back.StartSoundAudioController.Event == nullptr && back.StopSoundAudioController.Stamp == 0);
	Check("load: the palette from the scheme noted", back.LightConvert == Fake<LightConvertClass>(0x7700));
	static int typeStandIn = 0;
	static int ownerStandIn = 0;
	static int bulletStandIn = 0;
	static int houseStandIn = 0;
	SwizzleManagerClass::Instance.Here_I_Am(0x5100, &typeStandIn);
	SwizzleManagerClass::Instance.Here_I_Am(0x5200, &ownerStandIn);
	SwizzleManagerClass::Instance.Here_I_Am(0x5300, &bulletStandIn);
	SwizzleManagerClass::Instance.Here_I_Am(0x5400, &houseStandIn);
	SwizzleManagerClass::Instance.Reset();
	Check("load: the type, followed object, bullet and house swizzled", static_cast<void *>(back.Type) == &typeStandIn
		&& static_cast<void *>(back.OwnerObject) == &ownerStandIn
		&& static_cast<void *>(back.AttachedBullet) == &bulletStandIn
		&& static_cast<void *>(back.Owner) == &houseStandIn);
	ClearSwizzles();
	SwizzleManagerClass::Instance.Reset();

	// The scheme gone by the time of the read: an index past the list.
	ByteStream again;
	anim.AnimClass::Save(&again, 1);
	scheme->LightConvert = nullptr;
	delete scheme;
	AnimClass past;
	past.AnimClass::Load(&again);
	Check("load: an index past the list, no palette", past.LightConvertIndex == schemeIndex
		&& past.LightConvert == nullptr);
	ClearSwizzles();
	SwizzleManagerClass::Instance.Reset();

	// No scheme noted and no palette name: none.
	anim.LightConvert = nullptr;
	anim.PaletteName[0] = '\0';
	ByteStream plain;
	anim.AnimClass::Save(&plain, 1);
	AnimClass none;
	none.LightConvert = Fake<LightConvertClass>(0x7800);
	none.AnimClass::Load(&plain);
	Check("load: no scheme, no palette name: none", none.LightConvertIndex == -1 && none.LightConvert == nullptr);
	ClearSwizzles();
	SwizzleManagerClass::Instance.Reset();

	// A failed read: its answer, nothing restarted.
	AnimClass failing;
	failing.StartSoundAudioController.Stamp = 5;
	FailingStream nothing;
	long const failed = failing.AnimClass::Load(&nothing);
	Check("load: a failed read, its answer, the handles kept", static_cast<unsigned>(failed) == 0x80004005u
		&& failing.StartSoundAudioController.Stamp == 5);

	for (AnimClass * a : {&anim, &back, &past, &none, &failing}) {
		a->Type = nullptr;
		a->OwnerObject = nullptr;
		a->AttachedBullet = nullptr;
		a->Owner = nullptr;
		a->LightConvert = nullptr;
		a->StartSoundAudioController.Stamp = 0;
	}
}

} // namespace

int main()
{
	static World world;
	worldPointer = &world;
	TestStages();
	TestEffects();
	TestLoad();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
