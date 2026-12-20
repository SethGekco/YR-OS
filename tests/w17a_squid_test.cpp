// A squid holds its victim (wave 17a).
// VERIFIES 0x6297F0
//
// Expected values by hand from the disassembly. The world and the way out
// (ExitUnit, 0x62A4A0, w12a_parasiteexit_test) are that test's: clear
// ground in movement zone 7 at frame 100, a victim at cell (7, 7) facing
// north (DirStruct 0) whose drone comes out on the victim's cell facing
// east (DirType 64) and is held for three times its weapon's ROF (90).
// Here the victim's cell has a water tile (WaterSet 40, tile 45) unless a
// case says otherwise, and the game is running (Game::IsActive,
// ScenarioInit) so that the animations made stand where they were made.
// The random draws are replayed on a copy of the scenario's randomizer
// (Randomizer::RandomRanged, verified elsewhere). The splash places for a
// victim facing 0x5FFF (an eighth turn from east) are by hand from
// cos = sin = 0.7071 (each product at least 0.24 from a whole number, so
// the sine table's float precision does not reach the truncation).
#include "w10a_world.h"

#include "runtime/fixes.h"
#include "anim/animclass.h"
#include "animtype/animtypeclass.h"
#include "display/displayclass.h"
#include "housetype/housetypeclass.h"
#include "ini/cciniclass.h"
#include "isotiletype/isometrictiletypeclass.h"
#include "library/library.h"
#include "object/pointerexpirednotification.h"
#include "parasite/parasiteclass.h"
#include "rules/rulesclass.h"
#include "scenario/scenarioclass.h"
#include "trigger/destroyedobjects.h"
#include "types/warheadtypeclass.h"
#include "types/weapontypeclass.h"
#include "unittype/unittypeclass.h"

#include <cmath>
#include <cstring>

using namespace W10a;

namespace {

World * worldPointer = nullptr;
#define world (*worldPointer)

// The remap the drone hands its grapple animation (never read).
alignas(8) unsigned char remapStorage[64];
LightConvertClass * const Remap = reinterpret_cast<LightConvertClass *>(remapStorage);

// The animation types: the wake, two splashes and the squid's grab.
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
AnimTypeClass * wake = nullptr;
AnimTypeClass * splashes[2] = {};
AnimTypeClass * grab = nullptr;

int const WaterSet = 40;

// Bare clear ground at frame 100 (one movement zone table for movement
// zone 2), the victim's cell a water tile, the game running.
void Fresh()
{
	static unsigned short zones[4] = {7, 7, 7, 7};
	MapClass::Instance.MovementZones[2] = nullptr;
	world.Reset();
	MapClass::Instance.MovementZones[2] = zones;
	Unsorted::CurrentFrame = 100;
	world.At(7, 7).IsoTileTypeIndex = WaterSet + 5;
	world.At(7, 7).Intensity_Normal = 0x9000;
	Game::IsActive = true;
	Unsorted::ScenarioInit = 1;
}

bool At(CoordStruct const & a, int x, int y, int z)
{
	return a.X == x && a.Y == y && a.Z == z;
}

bool Watching(AbstractClass * object)
{
	return PointerExpiredNotification::NotifyInvalidAnim.Array.FindItemIndex(object) != -1;
}

// The squid: its first weapon (30 damage, ROF 30, a warhead paralyzing
// for 45 frames), the remap above, and what the way out asks of it.
class Squid : public FakeFoot
{
public:
	Squid() : FakeFoot(AbstractType::Unit)
	{
		Weapon.WeaponType = &Gun;
		Gun.Warhead = &Head;
		Gun.Damage = 30;
		Gun.ROF = 30;
		Head.Paralyzes = 45;
	}
	bool Select() override { return true; }
	void UpdateSight(bool, bool, bool, HouseClass *, int) override {}
	WeaponStruct * GetWeapon(int index) override
	{
		++WeaponAsks;
		LastWeaponIndex = index;
		return &Weapon;
	}
	LightConvertClass * GetRemapColour() const override { return Remap; }
	int WeaponAsks = 0;
	int LastWeaponIndex = -1;
	WarheadTypeClass Head;
	WeaponTypeClass Gun;
	WeaponStruct Weapon{};
};

// The victim: the doubles' damage recorder, dying (the parasite's victim
// cleared, as the way out does) when Dies says so.
class Prey : public FakeFoot
{
public:
	Prey() : FakeFoot(AbstractType::Unit) {}
	DamageState ReceiveDamage(int * damage, int distance, WarheadTypeClass * warhead, ObjectClass * attacker,
		bool ignoreDefenses, bool preventPassengerEscape, HouseClass * attackingHouse) override
	{
		DamageState const state = FakeFoot::ReceiveDamage(damage, distance, warhead, attacker, ignoreDefenses,
			preventPassengerEscape, attackingHouse);
		if (Dies && Eater != nullptr) {
			Eater->Victim = nullptr;
		}
		return state;
	}
	bool Dies = false;
	ParasiteClass * Eater = nullptr;
};

// A squid inside a victim at cell (7, 7) facing `facing`, the grapple at
// `state` (frame 6, delay 3) with no animation, the suppression over.
struct Scene
{
	Scene(int state, unsigned short facing = 0)
	{
		Country.CostUnitsMult = 1.0f;
		House.Type = &Country;
		RivalCountry.CostUnitsMult = 1.5f;
		Rival.Type = &RivalCountry;
		SquidType.SpeedType = 2;
		SquidType.MovementZone = 2;
		SquidType.Cost = 100;
		VictimType.SpeedType = 2;
		VictimType.MovementZone = 2;
		VictimType.Strength = 100;
		VictimType.Cost = 200;
		Owner.TypePtr = &SquidType;
		Owner.Owner = &House;
		Owner.Health = 120;
		Victim.TypePtr = &VictimType;
		Victim.Owner = &Rival;
		Victim.Health = 100;
		Victim.Location = CoordStruct{7 * 256 + 128, 7 * 256 + 128, 0};
		Victim.PrimaryFacing.DesiredFacing = DirStruct{facing, 0};
		Victim.PrimaryFacing.StartFacing = DirStruct{facing, 0};
		Victim.PrimaryFacing.RotationTimer.TimeLeft = 0;
		Victim.AngleRotatedSideways = 0.5f;
		Victim.ParalysisTimer.StartTime = 3;
		Victim.ParalysisTimer.TimeLeft = 77;
		Parasite = new ParasiteClass(&Owner);
		Parasite->Victim = &Victim;
		Victim.ParasiteEatingMe = &Owner;
		Victim.Eater = Parasite;
		Parasite->SuppressionTimer.StartTime = Unsorted::CurrentFrame - 60;
		Parasite->SuppressionTimer.TimeLeft = 50;
		Parasite->GrappleState = state;
		Parasite->GrappleAnimFrame = 6;
		Parasite->GrappleAnimDelay = 3;
		Owner.ParasiteImUsing = Parasite;
		Anims = AnimClass::Array.Count;
		Destroyed = DestroyedObjects.Count;
		Random = ScenarioClass::Instance->Random;
	}
	~Scene()
	{
		// The animations made go first (they may still follow the victim),
		// out of the display's layers; the grapple given leaves them too.
		while (AnimClass::Array.Count > Anims) {
			AnimClass * const anim = AnimClass::Array.Items[AnimClass::Array.Count - 1];
			--AnimClass::Array.Count;
			if (anim->LastLayer != Layer::None) {
				DisplayClass::Instance.Remove(anim);
			}
			delete anim;
		}
		if (Grapple.LastLayer != Layer::None) {
			DisplayClass::Instance.Remove(&Grapple);
		}
		DestroyedObjects.Count = Destroyed;
		DynamicVectorClass<AbstractClass *> & list = PointerExpiredNotification::NotifyInvalidAnim.Array;
		int const index = list.FindItemIndex(Parasite);
		if (index != -1) {
			list.RemoveItem(index);
		}
		Parasite->GrappleAnim = nullptr;
		Parasite->GrappleAnimGotInvalid = false;
		Owner.ParasiteImUsing = nullptr;
		Victim.ParasiteEatingMe = nullptr;
		delete Parasite;
	}
	// The grapple as given: a FakeAnim, watched.
	void Hold()
	{
		Parasite->GrappleAnim = &Grapple;
		Parasite->GrappleAnimGotInvalid = true;
		PointerExpiredNotification::NotifyInvalidAnim.Array.AddItem(Parasite);
	}
	// The victim held for the warhead's 45 frames from now.
	bool Paralyzed() const { return Victim.ParalysisTimer.StartTime == 100 && Victim.ParalysisTimer.TimeLeft == 45; }
	// The victim let go by the way out.
	bool Released() const
	{
		return Parasite->Victim == nullptr && Victim.ParasiteEatingMe == nullptr
			&& Victim.ParalysisTimer.StartTime == 100 && Victim.ParalysisTimer.TimeLeft == 0;
	}
	// The way out placed the drone on the victim's cell.
	bool Placed() const
	{
		return Owner.Unlimbos == 1 && At(Owner.LastUnlimboCoords, 1920, 1920, 0)
			&& Owner.LastUnlimboFacing == static_cast<DirType>(64) && Owner.UnInits == 0;
	}
	// The grapple ended: nothing left of it.
	bool Dropped() const
	{
		return Parasite->GrappleAnim == nullptr && Parasite->GrappleState == 0 && Parasite->GrappleAnimFrame == 0
			&& Parasite->GrappleAnimDelay == 0 && !Parasite->GrappleAnimGotInvalid && !Watching(Parasite);
	}
	// The animations made since the scene began.
	int Made() const { return AnimClass::Array.Count - Anims; }
	AnimClass * MadeAt(int index) const { return AnimClass::Array.Items[Anims + index]; }
	// The scenario's randomizer where the replay left it.
	bool SameRandom() const
	{
		Randomizer const & live = ScenarioClass::Instance->Random;
		return live.Disabled == Random.Disabled && live.Next1 == Random.Next1 && live.Next2 == Random.Next2
			&& std::memcmp(live.Table, Random.Table, sizeof(live.Table)) == 0;
	}
	// The draws of one round of the struggle: the shake's side and three
	// wakes' (along, across); the state it picks.
	int ReplayStruggle()
	{
		int const state = Random.RandomRanged(0, 1) != 0 ? 2 : 3;
		for (int i = 0; i < 3; ++i) {
			Random.RandomRanged(-180, 180);
			Random.RandomRanged(-64, 64);
		}
		return state;
	}

	HouseTypeClass Country;
	HouseClass House;
	HouseTypeClass RivalCountry;
	HouseClass Rival;
	UnitTypeClass SquidType;
	UnitTypeClass VictimType;
	Squid Owner;
	Prey Victim;
	FakeAnim Grapple;
	ParasiteClass * Parasite = nullptr;
	int Anims = 0;
	int Destroyed = 0;
	Randomizer Random{0u}; // the scenario's, copied when the scene begins
};

// The wakes of one round, made after `first` animations.
bool Wakes(Scene const & scene, int first)
{
	for (int i = first; i < first + 3; ++i) {
		if (scene.MadeAt(i)->Type != wake) {
			return false;
		}
	}
	return true;
}

void TestAshore()
{
	Fresh();
	world.At(7, 7).IsoTileTypeIndex = WaterSet + 14; // just past the water tiles
	Scene scene(4);
	scene.Hold();
	scene.Parasite->UpdateSquid();
	Check("ashore: the first weapon asked", scene.Owner.LastWeaponIndex == 0);
	Check("ashore: the way out: placed, the victim let go", scene.Placed() && scene.Released());
	Check("ashore: the drone held no longer (not 90)", scene.Owner.ParalysisTimer.StartTime == 100
		&& scene.Owner.ParalysisTimer.TimeLeft == 0);
	Check("ashore: the grapple ended by the way out", scene.Dropped() && scene.Grapple.UnInits == 1);
	CheckIs("ashore: nothing made", scene.Made(), 0);
	Check("ashore: no bite", scene.Victim.DamagesReceived == 0);
	Check("ashore: no draw", scene.SameRandom());

	Scene first(0);
	world.At(7, 7).IsoTileTypeIndex = WaterSet - 1; // just before
	first.Parasite->UpdateSquid();
	Check("ashore, grabbing: let go, no grab", first.Placed() && first.Released() && first.Made() == 0
		&& first.Parasite->GrappleState == 0);
}

void TestGrab()
{
	Fresh();
	AnimTypeClass * const listed[1] = {grab};
	AnimTypeClass ** const oldItems = AnimTypeClass::ArrayItems;
	int const oldCount = AnimTypeClass::ArrayCount;
	AnimTypeClass::ArrayItems = const_cast<AnimTypeClass **>(listed);
	AnimTypeClass::ArrayCount = 1;
	{
		Scene scene(0);
		scene.Parasite->UpdateSquid();
		Check("grab: held for the warhead's time", scene.Paralyzed());
		Check("grab: upright", scene.Victim.AngleRotatedSideways == 0.0f);
		CheckIs("grab: one animation", scene.Made(), 1);
		AnimClass * const anim = scene.Parasite->GrappleAnim;
		Check("grab: SQDG, the grapple", anim != nullptr && anim == scene.MadeAt(0) && anim->Type == grab);
		// Made on the victim, then following it at no offset.
		Check("grab: on the victim, no delay", At(anim->Location, 0, 0, 0) && anim->LoopDelay == 0);
		Check("grab: the parasite watches it, GotInvalid not set", Watching(scene.Parasite)
			&& !scene.Parasite->GrappleAnimGotInvalid);
		Check("grab: state 1, the first picture's first frame counted", scene.Parasite->GrappleState == 1
			&& scene.Parasite->GrappleAnimFrame == 0 && scene.Parasite->GrappleAnimDelay == 1);
		Check("grab: it follows the victim", anim->OwnerObject == &scene.Victim && scene.Victim.HasParachute);
		Check("grab: in the drone's colours", anim->LightConvert == Remap);
		CheckIs("grab: in the cell's light (sign-extended)", anim->TintColor, -0x7000);
		Check("grab: no draw", scene.SameRandom());
	}
	AnimTypeClass::ArrayCount = 0;
	{
		Scene scene(0);
		scene.Parasite->UpdateSquid();
		Check("grab, no SQDG: nothing made, not watched", scene.Made() == 0 && scene.Parasite->GrappleAnim == nullptr
			&& !Watching(scene.Parasite));
		Check("grab, no SQDG: state 1 all the same", scene.Parasite->GrappleState == 1
			&& scene.Parasite->GrappleAnimFrame == 0 && scene.Parasite->GrappleAnimDelay == 1);
	}
	AnimTypeClass::ArrayItems = oldItems;
	AnimTypeClass::ArrayCount = oldCount;

	// LIBRARY Delta6 Parasite.GrappleAnim= (Phobos 0.5): [AudioVisual]'s,
	// then the warhead's, in place of SQDG.
	AnimTypeClass * const audio = MakeType("D6GRABAV");
	AnimTypeClass * const own = MakeType("D6GRABWH");
	AnimTypeClass::Array.AddItem(audio);
	AnimTypeClass::Array.AddItem(own);
	CCINIClass ini;
	ini.WriteString("AudioVisual", "Parasite.GrappleAnim", "D6GRABAV");
	for (int pass = 0; pass < 2; ++pass) {
		Scene scene(0);
		std::strcpy(scene.Owner.Head.ID, "D6SQUIDW");
		if (pass == 1) {
			ini.WriteString("D6SQUIDW", "Parasite.GrappleAnim", "D6GRABWH");
		}
		Library::Clear();
		Library::Select(Library::Id::Delta6);
		Library::Read_General(&ini);
		Library::Read_Warhead_Type(&scene.Owner.Head, &ini);
		scene.Parasite->UpdateSquid();
		AnimClass * const anim = scene.Parasite->GrappleAnim;
		Check(pass == 0 ? "delta6 [AudioVisual] Parasite.GrappleAnim=: its animation"
						: "delta6 the warhead's Parasite.GrappleAnim=: its own",
			anim != nullptr && anim->Type == (pass == 0 ? audio : own) && Watching(scene.Parasite));
	}
	Library::Clear();
	AnimTypeClass::Array.RemoveItem(AnimTypeClass::Array.FindItemIndex(audio));
	AnimTypeClass::Array.RemoveItem(AnimTypeClass::Array.FindItemIndex(own));
}

void TestHold()
{
	Fresh();
	// Not through: one more frame counted.
	Scene waiting(1);
	waiting.Hold();
	waiting.Parasite->GrappleAnimFrame = 2;
	waiting.Parasite->GrappleAnimDelay = 0;
	waiting.Parasite->UpdateSquid();
	Check("hold: held", waiting.Paralyzed());
	Check("hold: one frame counted", waiting.Parasite->GrappleState == 1 && waiting.Parasite->GrappleAnimFrame == 2
		&& waiting.Parasite->GrappleAnimDelay == 1);
	Check("hold: the roll left alone", waiting.Victim.AngleRotatedSideways == 0.5f);
	Check("hold: nothing made, no draw", waiting.Made() == 0 && waiting.SameRandom());
	Check("hold: the grapple follows the victim now", waiting.Grapple.OwnerObject == &waiting.Victim
		&& waiting.Grapple.LightConvert == Remap);

	// The last picture: a shake, with wakes.
	Scene through(1);
	through.Hold();
	through.Parasite->GrappleAnimFrame = 9;
	through.Parasite->GrappleAnimDelay = 2;
	int const state = through.ReplayStruggle();
	through.Parasite->UpdateSquid();
	Check("hold, through: a shake from the model's draw", through.Parasite->GrappleState == state
		&& through.Parasite->GrappleAnimFrame == 0 && through.Parasite->GrappleAnimDelay == 1);
	Check("hold, through: three wakes", through.Made() == 3 && Wakes(through, 0));
	Check("hold, through: the draws", through.SameRandom());

	// Already following: the colours and the light are not asked again.
	Scene following(1);
	following.Hold();
	following.Grapple.OwnerObject = &following.Victim;
	following.Grapple.TintColor = 5;
	following.Parasite->GrappleAnimDelay = 0;
	following.Parasite->UpdateSquid();
	Check("hold, following: left as it was", following.Grapple.LightConvert == nullptr
		&& following.Grapple.TintColor == 5);
	following.Grapple.OwnerObject = nullptr;
}

void TestShake()
{
	Fresh();
	// sin(4 * pi / 10) * pi / 4 = 0.9511 * 0.7854 = 0.74697.
	Scene right(3);
	right.Hold();
	right.Parasite->GrappleAnimFrame = 4;
	right.Parasite->GrappleAnimDelay = 0;
	right.Parasite->UpdateSquid();
	Check("shake 3: held, one frame counted", right.Paralyzed() && right.Parasite->GrappleState == 3
		&& right.Parasite->GrappleAnimFrame == 4 && right.Parasite->GrappleAnimDelay == 1);
	Check("shake 3: rolled one way", std::fabs(right.Victim.AngleRotatedSideways - 0.74697f) < 1e-4f);
	Check("shake 3: nothing made, no draw", right.Made() == 0 && right.SameRandom());

	Scene left(2);
	left.Hold();
	left.Parasite->GrappleAnimFrame = 4;
	left.Parasite->GrappleAnimDelay = 0;
	left.Parasite->UpdateSquid();
	Check("shake 2: rolled the other way", std::fabs(left.Victim.AngleRotatedSideways + 0.74697f) < 1e-4f);

	// State 2 counts four frames a picture: the last picture through, the
	// bite comes next, the roll back at its first picture.
	Scene done(2);
	done.Hold();
	done.Parasite->GrappleAnimFrame = 9;
	done.Parasite->GrappleAnimDelay = 3;
	done.Parasite->UpdateSquid();
	Check("shake, through: state 4", done.Parasite->GrappleState == 4 && done.Parasite->GrappleAnimFrame == 0
		&& done.Parasite->GrappleAnimDelay == 1);
	Check("shake, through: upright", done.Victim.AngleRotatedSideways == 0.0f);
	Check("shake, through: nothing made", done.Made() == 0 && done.SameRandom());
}

// The splashes of a bite at `facing`: their places relative to the victim
// for a first draw of 0 (across +64) and of 1 (across -64), per splash.
void Bite(unsigned short facing, int const (&plus)[3][2], int const (&minus)[3][2], char const * name)
{
	Scene scene(4, facing);
	scene.Hold();
	int across[3];
	int pick[3];
	for (int i = 0; i < 3; ++i) {
		across[i] = scene.Random.RandomRanged(0, 1);
		pick[i] = scene.Random.RandomRanged(0, 1);
	}
	int const state = scene.ReplayStruggle();
	scene.Parasite->UpdateSquid();
	bool placed = scene.Made() == 6;
	for (int i = 0; placed && i < 3; ++i) {
		AnimClass const * const splash = scene.MadeAt(i);
		int const (&offset)[2] = across[i] != 0 ? minus[i] : plus[i];
		placed = splash->Type == splashes[pick[i]] && At(splash->Location, 1920 + offset[0], 1920 + offset[1], 0)
			&& splash->LoopDelay == 2;
	}
	Check(name, placed);
	Check("bite: the wakes after them", scene.Made() == 6 && Wakes(scene, 3));
	Check("bite: the draws", scene.SameRandom());
	Check("bite: the weapon's damage, at no distance, from the drone, defences minded, passengers kept",
		scene.Victim.DamagesReceived == 1 && scene.Victim.LastDamage == 30 && scene.Victim.LastDamageDistance == 0
			&& scene.Victim.LastDamageWarhead == &scene.Owner.Head && scene.Victim.LastDamageAttacker == &scene.Owner
			&& !scene.Victim.LastDamageIgnoredDefenses && scene.Victim.LastDamagePreventedEscape
			&& scene.Victim.LastDamageHouse == nullptr);
	Check("bite: held, upright, another shake", scene.Paralyzed() && scene.Victim.AngleRotatedSideways == 0.0f
		&& scene.Parasite->GrappleState == state && scene.Parasite->GrappleAnimFrame == 0
		&& scene.Parasite->GrappleAnimDelay == 1 && scene.Parasite->GrappleAnim == &scene.Grapple);
	Check("bite: not destroyed", scene.Victim.DestroyedCalls == 0 && scene.Victim.Stuns == 0);
}

void TestBite()
{
	Fresh();
	AnimTypeClass * list[2] = {splashes[0], splashes[1]};
	LentArray<AnimTypeClass *> lent(world.Rules.SplashList, list, 2);

	// Facing 0x3FFF: no turn (sin 0, cos 1); along -128, 0, 128 and
	// across +-64 as they are.
	int const plainPlus[3][2] = {{-128, 64}, {0, 64}, {128, 64}};
	int const plainMinus[3][2] = {{-128, -64}, {0, -64}, {128, -64}};
	Bite(0x3FFF, plainPlus, plainMinus, "bite, 0x3FFF: the splashes in a row");
	// An eighth turn on: (along c - across s, along s + across c),
	// truncated toward zero.
	int const turnedPlus[3][2] = {{-135, -45}, {-45, 45}, {45, 135}};
	int const turnedMinus[3][2] = {{-45, -135}, {45, -45}, {135, 45}};
	Bite(0x5FFF, turnedPlus, turnedMinus, "bite, 0x5FFF: the splashes turned, truncated");

	// The victim dies of it: the grapple ends there, no shake, no wakes.
	Scene killed(4, 0x3FFF);
	killed.Hold();
	killed.Victim.Dies = true;
	for (int i = 0; i < 6; ++i) {
		killed.Random.RandomRanged(0, 1);
	}
	killed.Parasite->UpdateSquid();
	Check("bite, killed: three splashes only", killed.Made() == 3 && killed.SameRandom());
	Check("bite, killed: the grapple ended", killed.Dropped() && killed.Grapple.UnInits == 1);
	Check("bite, killed: the drone not held by this", killed.Owner.ParalysisTimer.TimeLeft == 0
		&& killed.Owner.Unlimbos == 0);
}

void TestNoSplashes()
{
	Fresh();
	// An empty SplashList (the original reads outside it): no splash, the
	// picks drawn all the same (0 or -1).
	Scene scene(4, 0x3FFF);
	scene.Hold();
	for (int i = 0; i < 3; ++i) {
		scene.Random.RandomRanged(0, 1);
		scene.Random.RandomRanged(0, -1);
	}
	int const state = scene.ReplayStruggle();
	scene.Parasite->UpdateSquid();
	Check("no splashes: only the wakes", scene.Made() == 3 && Wakes(scene, 0));
	Check("no splashes: the draws", scene.SameRandom());
	Check("no splashes: bitten, shaken", scene.Victim.DamagesReceived == 1 && scene.Parasite->GrappleState == state);
}

void TestCull()
{
	Fresh();
	AnimTypeClass * list[2] = {splashes[0], splashes[1]};
	LentArray<AnimTypeClass *> lent(world.Rules.SplashList, list, 2);
	world.Rules.ConditionRed = 0.25;
	world.Rules.ConditionYellow = 0.5;
	world.Rules.VeteranRatio = 3.0;
	world.Rules.VeteranCap = 2.0;

	// In the red: finished. A Trainable drone gains 300 / (100 * 3): the
	// victim's cost (200, its house's 1.5) over its own (100).
	Scene red(4);
	red.Hold();
	red.Owner.Head.Culling = true;
	red.SquidType.Trainable = true;
	red.Victim.Health = 25;
	for (int i = 0; i < 6; ++i) {
		red.Random.RandomRanged(0, 1);
	}
	red.Parasite->UpdateSquid();
	Check("cull, red: three splashes, no more draws", red.Made() == 3 && red.SameRandom());
	Check("cull, red: no bite", red.Victim.DamagesReceived == 0);
	Check("cull, red: the kill counted (victim cost / own cost)", red.Owner.Veterancy.Veterancy == 1.0f);
	Check("cull, red: the way out", red.Placed() && red.Released());
	Check("cull, red: the victim sinks, destroyed by the drone, stunned", red.Victim.IsSinking
		&& red.Victim.DestroyedCalls == 1 && red.Victim.LastDestroyedBy == &red.Owner && red.Victim.Stuns == 1);
	Check("cull, red: the grapple ended", red.Dropped() && red.Grapple.UnInits == 1);
	Check("cull, red: the drone held no longer (not 90)", red.Owner.ParalysisTimer.StartTime == 100
		&& red.Owner.ParalysisTimer.TimeLeft == 0);

	// In the yellow: only for an elite drone; not Trainable, no gain.
	Scene yellow(4);
	yellow.Hold();
	yellow.Owner.Head.Culling = true;
	yellow.Victim.Health = 50;
	yellow.Parasite->UpdateSquid();
	Check("cull, yellow, not elite: bitten instead", yellow.Victim.DamagesReceived == 1
		&& yellow.Victim.DestroyedCalls == 0 && yellow.Parasite->Victim == &yellow.Victim);

	Scene elite(4);
	elite.Hold();
	elite.Owner.Head.Culling = true;
	elite.Owner.Veterancy.Veterancy = 2.0f;
	elite.Victim.Health = 50;
	elite.Parasite->UpdateSquid();
	Check("cull, yellow, elite: finished", elite.Victim.DamagesReceived == 0 && elite.Victim.DestroyedCalls == 1
		&& elite.Victim.IsSinking && elite.Released());
	Check("cull, not Trainable: no gain", elite.Owner.Veterancy.Veterancy == 2.0f);

	Scene green(4);
	green.Hold();
	green.Owner.Head.Culling = true;
	green.Owner.Veterancy.Veterancy = 2.0f;
	green.Victim.Health = 51;
	green.Parasite->UpdateSquid();
	Check("cull, green: bitten", green.Victim.DamagesReceived == 1 && green.Victim.DestroyedCalls == 0);

	Scene plain(4);
	plain.Hold();
	plain.Victim.Health = 25;
	plain.Parasite->UpdateSquid();
	Check("no Culling, red: bitten", plain.Victim.DamagesReceived == 1 && plain.Victim.DestroyedCalls == 0);

	// LIBRARY Delta6 Sinkable.SquidGrab=no (Phobos 0.5): the victim is
	// dealt its health in place of sinking.
	CCINIClass rules;
	rules.WriteString("General", "Sinkable.SquidGrab", "no");
	Library::Clear();
	Library::Select(Library::Id::Delta6);
	Library::Read_General(&rules);
	Scene lethal(4);
	lethal.Hold();
	lethal.Owner.Head.Culling = true;
	lethal.Victim.Health = 25;
	lethal.Parasite->UpdateSquid();
	Check("SquidGrab=no: dealt its health, not sunk", lethal.Victim.DamagesReceived == 1
		&& lethal.Victim.LastDamage == 25 && !lethal.Victim.IsSinking && lethal.Victim.DestroyedCalls == 0);
	Check("SquidGrab=no: the way out, the grapple ended", lethal.Released() && lethal.Dropped());
	Library::Clear();
}

void TestOtherStates()
{
	Fresh();
	for (int state : {5, -1}) {
		Scene scene(state);
		scene.Hold();
		scene.Parasite->UpdateSquid();
		Check("other state: the way out", scene.Placed() && scene.Released());
		Check("other state: the drone held for 90 (the way out's)", scene.Owner.ParalysisTimer.StartTime == 100
			&& scene.Owner.ParalysisTimer.TimeLeft == 90);
		Check("other state: the grapple ended", scene.Dropped() && scene.Grapple.UnInits == 1);
		Check("other state: nothing made, no draw", scene.Made() == 0 && scene.SameRandom());
	}
}

} // namespace

int main()
{
	static World theWorld;
	worldPointer = &theWorld;
	int const savedWater = IsometricTileTypeClass::WaterSet;
	IsometricTileTypeClass::WaterSet = WaterSet;
	wake = MakeType("WAKE1");
	splashes[0] = MakeType("SPLASH1");
	splashes[1] = MakeType("SPLASH2");
	grab = MakeType("SQDG");
	world.Rules.Wake = wake;
	int const parasites = ParasiteClass::Array.Count;

	TestAshore();
	TestGrab();
	TestHold();
	TestShake();
	TestBite();
	if constexpr (Fixes::Enabled) {
		TestNoSplashes(); // FIX SquidEmptySplashList (the executable reads outside the empty list)
	}
	TestCull();
	TestOtherStates();

	Check("every parasite gone again", ParasiteClass::Array.Count == parasites);
	world.Rules.Wake = nullptr;
	IsometricTileTypeClass::WaterSet = savedWater;
	Game::IsActive = false;
	Unsorted::ScenarioInit = 0;
	MapClass::Instance.MovementZones[2] = nullptr;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w17a_squid: all passed\n");
	return 0;
}
