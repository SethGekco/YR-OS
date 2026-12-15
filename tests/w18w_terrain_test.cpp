// TerrainClass's destructor, damage, frame, [Terrain] section and saved
// game (wave 18a, world).
// VERIFIES 0x71B7B0
// VERIFIES 0x71D350
// VERIFIES 0x71B920
// VERIFIES 0x71C730
// VERIFIES 0x71CA70
// VERIFIES 0x71CB90
// VERIFIES 0x71CDA0
//
// Expected values by hand from the disassembly; random-dependent ones
// replayed from a copy of the scenario's generator taken before the call.
// The test object is Concrete<TerrainClass> (tests/fakes.h), whose
// Disappear and UnInit count before running ObjectClass's bodies and whose
// render rectangle is RenderDimensions; the converted bodies are called by
// their qualified names. The destructor runs TerrainClass's own (the
// object is a TerrainClass by then): it leaves Array and TargetIndex and,
// in a game and with a type, the map (TerrainClass::Limbo: the eight
// neighbours' blocked counts given back, the cell's contents left).
// ReceiveDamage: only a Wood warhead harms a type that is not Immune;
// ObjectClass's answer is handed on; a kill bursts an ore tree (the
// C4Warhead animation for 100 points: AnimList entry 100 / 25 = 4 of
// five), ends a burning tree's fire animations (their RemainingIterations
// 0) or makes a standing one crumble (stage 0, rate 2, its timer from now
// for 2); then the rectangle is redrawn, the object disappears for good
// (a second time: ObjectClass's kill already did) and is gone (UnInit).
// Update: an animated type standing still starts (stage 0, AnimationRate)
// when a draw's |draw| % 1000000 times 1e-06 is below the probability; the
// stage steps when its timer has run out; a crumbling tree goes at its
// shape's last frame (Frames - 1); an animated ore tree at Frames / 2
// stands still again and its cell spreads ore (forced: the first ore, into
// the neighbour the generator picks, 3 units; the game is not active, so
// the new overlay is not placed and only the amount is seen).
#include "w12n_common.h"

#include "display/displayclass.h"
#include "game/game.h"
#include "graphics/shpstruct.h"
#include "ground/groundtype.h"
#include "ini/cciniclass.h"
#include "library/delta4.h"
#include "library/library.h"
#include "overlaytype/overlaytypeclass.h"
#include "scenario/scenarioclass.h"
#include "target/targetindex.h"
#include "terrain/terrainclass.h"
#include "terraintype/terraintypeclass.h"
#include "types/tiberiumclass.h"
#include "types/warheadtypeclass.h"

#include <cstdint>
#include <cstdlib>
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

bool Contains(CellClass & cell, ObjectClass * object)
{
	for (ObjectClass * o = cell.FirstObject; o != nullptr; o = o->NextObject) {
		if (o == object) {
			return true;
		}
	}
	return false;
}

int Blocked(CellStruct const & center)
{
	int sum = 0;
	for (int dy = -1; dy <= 1; ++dy) {
		for (int dx = -1; dx <= 1; ++dx) {
			if (dx != 0 || dy != 0) {
				sum += worldPointer->At(center.X + dx, center.Y + dy).BlockedNeighbours;
			}
		}
	}
	return sum;
}

bool SameGenerator(Randomizer const & a, Randomizer const & b)
{
	return std::memcmp(&a, &b, sizeof(Randomizer)) == 0;
}

// The terrain type every test uses: a one-cell foundation whose cell
// takes it among its contents.
TerrainTypeClass & TreeType()
{
	static CellStruct oneCell[2] = {{0, 0}, {0x7FFF, 0x7FFF}};
	static TerrainTypeClass * type = nullptr;
	if (type == nullptr) {
		type = new TerrainTypeClass("W18WTREE");
		type->FoundationData = oneCell;
		type->AllowCellContent = true;
	}
	type->Strength = 150;
	type->Immune = false;
	type->IsAnimated = false;
	type->SpawnsTiberium = false;
	type->AnimationRate = 0;
	type->AnimationProbability = 0.0f;
	type->Image = nullptr;
	type->AmbientSound = -1; // no sound to follow it
	return *type;
}

void TestDestructor()
{
	worldPointer->Reset();
	TerrainTypeClass & type = TreeType();
	Game::IsActive = false;
	int const count = TerrainClass::Array.Count;
	FakeTerrain * const nowhere = new FakeTerrain(&type, CellStruct{0, 0});
	int const id = nowhere->Fetch_ID();
	Check("set up: listed and indexed", TerrainClass::Array.Count == count + 1 && TargetIndex.Is_Present(id));
	delete nowhere;
	Check("delete: out of Array and TargetIndex", TerrainClass::Array.Count == count && !TargetIndex.Is_Present(id));

	// In a game: the map is left too.
	Game::IsActive = true;
	CellStruct const where{5, 6};
	FakeTerrain * const placed = new FakeTerrain(&type, where);
	CellClass & cell = worldPointer->At(5, 6);
	int const placedId = placed->Fetch_ID();
	Check("in a game: placed, its neighbours blocked", !placed->InLimbo && Contains(cell, placed) && Blocked(where) == 8);
	delete placed;
	Check("in a game: off the map (TerrainClass::Limbo), out of the lists", !Contains(cell, placed)
		&& Blocked(where) == 0 && TerrainClass::Array.Count == count && !TargetIndex.Is_Present(placedId));

	// In a game without a type: not taken off the map.
	FakeTerrain * const typeless = new FakeTerrain(&type, where);
	typeless->Type = nullptr;
	// Taken off the display's layers first (not part of what is checked)
	// so later placements do not meet the freed object there.
	DisplayClass::Instance.Remove(typeless);
	delete typeless;
	Check("no type: the map left as it was, out of the lists", Blocked(where) == 8 && TerrainClass::Array.Count == count);
	Game::IsActive = false;
	worldPointer->Reset();
}

void TestReceiveDamage()
{
	worldPointer->Reset();
	Unsorted::CurrentFrame = 300;
	TerrainTypeClass & type = TreeType();
	static WarheadTypeClass wood;
	wood.Wood = true;
	static WarheadTypeClass steel;
	steel.Wood = false;
	int const anims = AnimClass::Array.Count;
	int const destroyed = DestroyedObjects.Count;
	World::Forget();

	FakeTerrain tree(&type, CellStruct{0, 0});
	int damage = 10;
	Check("no warhead: Unaffected", tree.TerrainClass::ReceiveDamage(&damage, 0, nullptr, nullptr, true, false, nullptr)
		== DamageState::Unaffected && tree.Health == 150);
	Check("not Wood: Unaffected", tree.TerrainClass::ReceiveDamage(&damage, 0, &steel, nullptr, true, false, nullptr)
		== DamageState::Unaffected && tree.Health == 150);
	type.Immune = true;
	Check("Immune: Unaffected", tree.TerrainClass::ReceiveDamage(&damage, 0, &wood, nullptr, true, false, nullptr)
		== DamageState::Unaffected && tree.Health == 150);
	type.Immune = false;
	Check("hurt: ObjectClass's Unchanged, 10 off, nothing else", tree.TerrainClass::ReceiveDamage(&damage, 0, &wood,
		nullptr, true, false, nullptr) == DamageState::Unchanged && tree.Health == 140 && tree.UnInits == 0
		&& tree.Disappears == 0 && World::DirtyCount() == 0);

	// Killed: it starts to crumble.
	tree.RenderDimensions = RectangleStruct{10, 20, 30, 40};
	damage = 500;
	DamageState const dead = tree.TerrainClass::ReceiveDamage(&damage, 0, &wood, nullptr, true, false, nullptr);
	Check("killed: NowDead", dead == DamageState::NowDead && tree.Health == 0);
	Check("killed: crumbling from stage 0, rate 2, the timer from now for 2", tree.IsCrumbling
		&& tree.Animation.Value == 0 && tree.Animation.Rate == 2 && tree.Animation.Timer.StartTime == 300
		&& tree.Animation.Timer.TimeLeft == 2);
	Check("killed: redrawn, gone for good twice, uninitialized", World::DirtyCount() == 1 && tree.Disappears == 2
		&& tree.LastDisappearPermanent && tree.UnInits == 1 && !tree.IsAlive
		&& DestroyedObjects.Count == destroyed + 1);
	DestroyedObjects.Count = destroyed;
	World::Forget();

	// Killed while crumbling already: the stage left alone.
	FakeTerrain falling(&type, CellStruct{0, 0});
	falling.IsCrumbling = true;
	falling.Animation.Value = 3;
	falling.Animation.Rate = 5;
	damage = 500;
	Check("crumbling: NowDead, the stage left alone", falling.TerrainClass::ReceiveDamage(&damage, 0, &wood, nullptr,
		true, false, nullptr) == DamageState::NowDead && falling.Animation.Value == 3 && falling.Animation.Rate == 5
		&& falling.UnInits == 1);
	DestroyedObjects.Count = destroyed;
	World::Forget();

	// Killed while burning: its fire animations end, no crumbling. An
	// animation that listens for dying objects hears of the kill first
	// (ObjectClass's Disappear announces it) and follows nothing by the
	// time the fires are ended; one taken off that list shows the ending
	// (AnimClass::EndAnimsFollowing: RemainingIterations 0).
	static AnimTypeClass fireType;
	fireType.End = 10;
	fireType.LoopEnd = 10;
	FakeTerrain burning(&type, CellStruct{0, 0});
	burning.IsBurning = true;
	AnimClass * const fire = new AnimClass(&fireType, Centre(3, 3), 0, 5, 0x600u, 0, false);
	fire->OwnerObject = &burning;
	fire->RemainingIterations = 5;
	DynamicVectorClass<AbstractClass *> & listeners = PointerExpiredNotification::NotifyInvalidObject.Array;
	listeners.RemoveItem(listeners.FindItemIndex(fire));
	AnimClass * const heard = new AnimClass(&fireType, Centre(3, 3), 0, 5, 0x600u, 0, false);
	heard->OwnerObject = &burning;
	heard->RemainingIterations = 5;
	AnimClass * const other = new AnimClass(&fireType, Centre(3, 3), 0, 5, 0x600u, 0, false);
	other->RemainingIterations = 5;
	damage = 500;
	Check("burning: NowDead", burning.TerrainClass::ReceiveDamage(&damage, 0, &wood, nullptr, true, false, nullptr)
		== DamageState::NowDead);
	Check("burning: its fire ended, no crumbling", fire->RemainingIterations == 0 && !burning.IsCrumbling
		&& burning.Animation.Rate == 0 && burning.UnInits == 1);
	Check("burning: the listening fire told first (follows nothing, cannot go on)", heard->OwnerObject == nullptr
		&& heard->UnableToContinue && heard->RemainingIterations == 5);
	Check("burning: another animation untouched", other->RemainingIterations == 5);
	fire->OwnerObject = nullptr;
	listeners.AddItem(fire);
	DropAnims(anims, destroyed);
	World::Forget();

	// An ore tree bursts: the damage animation, 100 points of C4Warhead
	// (the scenario Inert here, so MapClass::DamageArea misses at once).
	static AnimTypeClass blasts[5];
	static AnimTypeClass * blastItems[5];
	static WarheadTypeClass c4;
	for (int i = 0; i < 5; ++i) {
		blasts[i].End = 10;
		blasts[i].LoopEnd = 10;
		blastItems[i] = &blasts[i];
	}
	LentArray<AnimTypeClass *> lent(c4.AnimList, blastItems, 5);
	unsigned const flags = worldPointer->Scenario.SpecialFlags;
	worldPointer->Scenario.SpecialFlags |= static_cast<unsigned>(ScenarioFlag::Inert);
	worldPointer->Rules.C4Warhead = &c4;
	type.SpawnsTiberium = true;
	FakeTerrain ore(&type, CellStruct{0, 0});
	ore.Location = Centre(4, 4);
	damage = 500;
	Check("ore tree: NowDead", ore.TerrainClass::ReceiveDamage(&damage, 0, &wood, nullptr, true, false, nullptr)
		== DamageState::NowDead);
	Check("ore tree: one animation, AnimList entry 4 (100 points)", AnimClass::Array.Count == anims + 1
		&& AnimClass::Array.Items[anims]->Type == &blasts[4]);
	Check("ore tree: no crumbling, gone", !ore.IsCrumbling && ore.UnInits == 1 && ore.Disappears == 2);
	type.SpawnsTiberium = false;
	worldPointer->Rules.C4Warhead = nullptr;
	worldPointer->Scenario.SpecialFlags = flags;
	DropAnims(anims, destroyed);
	World::Forget();
}

// One ore: overlay types 4 to 15 are its images.
struct Ore
{
	OverlayTypeClass Overlays[0x20];
	OverlayTypeClass * OverlayItems[0x20];
	TiberiumClass Tiberium;
};

void TestUpdate(ScenarioClass & scenario)
{
	worldPointer->Reset();
	Unsorted::CurrentFrame = 500;
	TerrainTypeClass & type = TreeType();
	static SHPStruct shape{};
	shape.Frames = 8;
	type.Image = &shape;

	FakeTerrain tree(&type, CellStruct{0, 0});
	Place(tree, Centre(5, 5));
	tree.Health = 150;

	// Standing still, not animated: no draw, nothing changes.
	Randomizer before = scenario.Random;
	tree.TerrainClass::Update();
	Check("still: no draw, no change", SameGenerator(before, scenario.Random) && !tree.Animation.HasChanged
		&& tree.Animation.Value == 0 && tree.Animation.Rate == 0);

	// Animated, standing still: a draw; probability 1 always starts.
	type.IsAnimated = true;
	type.AnimationRate = 5;
	type.AnimationProbability = 1.0f;
	Randomizer twin = scenario.Random;
	(void)twin.Random();
	tree.TerrainClass::Update();
	Check("probability 1: one draw, started (stage 0, rate 5, the timer from now)", SameGenerator(twin, scenario.Random)
		&& tree.Animation.Value == 0 && tree.Animation.Rate == 5 && tree.Animation.Timer.StartTime == 500
		&& tree.Animation.Timer.TimeLeft == 5);
	Check("probability 1: the timer just started, no step", !tree.Animation.HasChanged);

	// Probability 0: a draw, never starts.
	tree.Animation.Rate = 0;
	tree.Animation.Timer.TimeLeft = 0;
	type.AnimationProbability = 0.0f;
	twin = scenario.Random;
	(void)twin.Random();
	tree.TerrainClass::Update();
	Check("probability 0: one draw, still", SameGenerator(twin, scenario.Random) && tree.Animation.Rate == 0);

	// Probability one half: the draw decides. |draw| % 1000000 times the
	// double 1e-06 (a hair below one millionth) is below 0.5 up to 500000
	// (a Python model of the chopped product: 500000 gives
	// 0.49999999999999994).
	type.AnimationProbability = 0.5f;
	twin = scenario.Random;
	int const draw = twin.Random();
	long long const magnitude = draw < 0 ? -static_cast<long long>(draw) : draw;
	bool const starts = static_cast<int>(magnitude % 1000000) <= 500000;
	tree.TerrainClass::Update();
	Check("probability 0.5: as the draw says", (tree.Animation.Rate == 5) == starts);
	type.IsAnimated = false;

	// The stage steps once its timer has run out.
	tree.Animation.Value = 2;
	tree.Animation.Step = 1;
	tree.Animation.Rate = 3;
	tree.Animation.Timer.StartTime = 497;
	tree.Animation.Timer.TimeLeft = 3;
	tree.TerrainClass::Update();
	Check("step: stage 3, changed, the timer from now for 3", tree.Animation.Value == 3 && tree.Animation.HasChanged
		&& tree.Animation.Timer.StartTime == 500 && tree.Animation.Timer.TimeLeft == 3);
	tree.TerrainClass::Update();
	Check("step: the timer running, unchanged", tree.Animation.Value == 3 && !tree.Animation.HasChanged);

	// Crumbling: gone at the shape's last frame (7), not before.
	tree.IsCrumbling = true;
	tree.Animation.Value = 5;
	tree.Animation.Timer.StartTime = 497;
	tree.TerrainClass::Update();
	Check("crumbling: frame 6 kept", tree.Animation.Value == 6 && tree.UnInits == 0);
	tree.Animation.Timer.StartTime = 497;
	int const destroyed = DestroyedObjects.Count;
	tree.TerrainClass::Update();
	Check("crumbling: frame 7 (Frames - 1) gone", tree.Animation.Value == 7 && tree.UnInits == 1);
	DestroyedObjects.Count = destroyed;
	World::Forget();

	// An animated ore tree half way through (frame 4 of 8) spreads ore.
	static Ore ore;
	for (int i = 0; i < 0x20; ++i) {
		ore.Overlays[i].ArrayIndex = i;
		ore.Overlays[i].Land = LandType::Clear;
		ore.Overlays[i].Tiberium = i >= 4 && i < 16;
		ore.OverlayItems[i] = &ore.Overlays[i];
	}
	ore.Tiberium.ArrayIndex = 0;
	ore.Tiberium.Image = &ore.Overlays[4];
	ore.Tiberium.NumImages = 12;
	ore.Tiberium.NumFrames = 12;
	LentArray<OverlayTypeClass *> lentOverlays(OverlayTypeClass::Array, ore.OverlayItems, 0x20);
	TiberiumClass::Array.Clear();
	TiberiumClass::Array.AddItem(&ore.Tiberium);
	TiberiumClass::InitAllSpreadLogic();
	TiberiumClass::InitAllGrowthLogic();
	bool const buildable = GroundType::Array[static_cast<int>(LandType::Clear)].Buildable;
	GroundType::Array[static_cast<int>(LandType::Clear)].Buildable = true;

	FakeTerrain oreTree(&type, CellStruct{0, 0});
	Place(oreTree, Centre(5, 5));
	type.SpawnsTiberium = true;
	type.IsAnimated = true;
	oreTree.Animation.Value = 3;
	oreTree.Animation.Rate = 2;
	oreTree.Animation.Timer.StartTime = 498;
	oreTree.Animation.Timer.TimeLeft = 2;
	twin = scenario.Random;
	int const first = twin.RandomRanged(0, 7);
	oreTree.TerrainClass::Update();
	Check("ore tree: stage 0, standing still, the timer from now with nothing left", oreTree.Animation.Value == 0
		&& oreTree.Animation.Rate == 0 && oreTree.Animation.Timer.StartTime == 500
		&& oreTree.Animation.Timer.TimeLeft == 0);
	CellStruct const step = Unsorted::AdjacentCell[first];
	int spread = 0;
	for (int dy = -1; dy <= 1; ++dy) {
		for (int dx = -1; dx <= 1; ++dx) {
			spread += worldPointer->At(5 + dx, 5 + dy).OverlayData != 0 ? 1 : 0;
		}
	}
	Check("ore tree: 3 units in the neighbour picked, nowhere else",
		worldPointer->At(5 + step.X, 5 + step.Y).OverlayData == 3 && spread == 1);

	type.SpawnsTiberium = false;
	type.IsAnimated = false;
	type.Image = nullptr;
	GroundType::Array[static_cast<int>(LandType::Clear)].Buildable = buildable;
	TiberiumClass::FreeAllSpreadLogic();
	TiberiumClass::FreeAllGrowthLogic();
	TiberiumClass::Array.Clear();
	DestroyedObjects.Count = destroyed;
	World::Forget();
}

int TerrainCount(CCINIClass & ini)
{
	return ini.GetKeyCount("Terrain");
}

void TestIni()
{
	worldPointer->Reset();
	TerrainTypeClass & type = TreeType();
	int const count = TerrainClass::Array.Count;
	Game::IsActive = true;

	// Read: X + Y * 1000 from NewINIFormat 4; an empty value makes nothing.
	CCINIClass ini;
	ini.WriteString("Terrain", "5005", "w18wtree");
	ini.WriteString("Terrain", "7006", "W18WTREE");
	ini.WriteString("Terrain", "8008", "");
	int const format = ScenarioClass::NewINIFormat;
	ScenarioClass::NewINIFormat = 4;
	TerrainClass::Read_INI(ini);
	Check("read: two objects of the type", TerrainClass::Array.Count == count + 2
		&& TerrainClass::Array.Items[count]->Type == &type && TerrainClass::Array.Items[count + 1]->Type == &type);
	if (TerrainClass::Array.Count == count + 2) {
		TerrainClass * const one = TerrainClass::Array.Items[count];
		TerrainClass * const two = TerrainClass::Array.Items[count + 1];
		Check("read: at (5, 5) and (6, 7), on the map", !one->InLimbo && one->Location.X == 5 * 256 + 128
			&& one->Location.Y == 5 * 256 + 128 && !two->InLimbo && two->Location.X == 6 * 256 + 128
			&& two->Location.Y == 7 * 256 + 128);
	}

	// Write: [Terrain] afresh, only what is out of limbo and alive.
	CCINIClass out;
	out.WriteString("Terrain", "1", "OLD");
	FakeTerrain * const nowhere = new FakeTerrain(&type, CellStruct{0, 0}); // in limbo
	FakeTerrain * const dead = new FakeTerrain(&type, CellStruct{9, 9});
	dead->IsAlive = false;
	TerrainClass::Write_INI(out);
	char value[32] = {};
	Check("write: two entries", TerrainCount(out) == 2);
	out.ReadString("Terrain", "5005", "", value, sizeof(value));
	Check("write: 5005 = the type's ID", std::strcmp(value, "W18WTREE") == 0);
	out.ReadString("Terrain", "7006", "", value, sizeof(value));
	Check("write: 7006 = the type's ID", std::strcmp(value, "W18WTREE") == 0);
	out.ReadString("Terrain", "1", "", value, sizeof(value));
	Check("write: the old entry gone", value[0] == '\0');
	out.ReadString("Terrain", "9009", "", value, sizeof(value));
	Check("write: the dead one left out", value[0] == '\0');
	dead->IsAlive = true;
	delete dead;
	delete nowhere;
	while (TerrainClass::Array.Count > count) {
		delete TerrainClass::Array.Items[TerrainClass::Array.Count - 1];
	}

	// Read before NewINIFormat 4: X + Y * 128.
	CCINIClass old;
	old.WriteString("Terrain", "645", "W18WTREE");
	ScenarioClass::NewINIFormat = 2;
	TerrainClass::Read_INI(old);
	Check("read, old format: 645 is (5, 5)", TerrainClass::Array.Count == count + 1
		&& TerrainClass::Array.Items[count]->Location.X == 5 * 256 + 128
		&& TerrainClass::Array.Items[count]->Location.Y == 5 * 256 + 128);
	while (TerrainClass::Array.Count > count) {
		delete TerrainClass::Array.Items[TerrainClass::Array.Count - 1];
	}
	ScenarioClass::NewINIFormat = format;
	Game::IsActive = false;
	worldPointer->Reset();
}

void TestLoad()
{
	worldPointer->Reset();
	TerrainTypeClass & type = TreeType();
	FakeTerrain tree(&type, CellStruct{0, 0});
	tree.Type = Fake<TerrainTypeClass>(0x7100);
	tree.Animation.Value = 3;
	tree.Animation.HasChanged = true;
	tree.Animation.Timer.StartTime = 40;
	tree.Animation.Timer.TimeLeft = 5;
	tree.Animation.Rate = 6;
	tree.Animation.Step = -1;
	tree.IsBurning = true;
	tree.IsCrumbling = false;
	tree.unknown_rect_D0 = RectangleStruct{1, 2, 3, 4};
	ByteStream stream;
	long const saved = tree.TerrainClass::Save(&stream, 1);
	Check("save: 0, the address and the 0xE0-byte image", saved == 0 && stream.Bytes.size() == 4 + 0xE0);
	int const id = tree.Fetch_ID();
	tree.Type = &type;
	TargetIndex.Remove_Index(id); // the saving world is gone

	FakeTerrain back(&type, CellStruct{0, 0});
	int const backId = back.Fetch_ID();
	Check("set up: the new object indexed under its own id", TargetIndex.Is_Present(backId) && backId != id);
	long const loaded = back.TerrainClass::Load(&stream);
	CheckIs("load: ObjectClass's 0", loaded, 0);
	Check("load: the saved id, indexed under it, the old id gone", back.Fetch_ID() == id && TargetIndex.Is_Present(id)
		&& TargetIndex[id] == &back && !TargetIndex.Is_Present(backId));
	Check("load: the stage back", back.Animation.Value == 3 && back.Animation.HasChanged
		&& back.Animation.Timer.StartTime == 40 && back.Animation.Timer.TimeLeft == 5 && back.Animation.Rate == 6
		&& back.Animation.Step == -1);
	Check("load: the flags and rectangle back", back.IsBurning && !back.IsCrumbling && back.unknown_rect_D0.X == 1
		&& back.unknown_rect_D0.Y == 2 && back.unknown_rect_D0.Width == 3 && back.unknown_rect_D0.Height == 4);
	SwizzleManagerClass::Instance.Here_I_Am(0x7100, &type);
	SwizzleManagerClass::Instance.Reset();
	Check("load: the type swizzled", back.Type == &type);

	// A failed read: its answer; the object has left TargetIndex already.
	FakeTerrain failing(&type, CellStruct{0, 0});
	int const failingId = failing.Fetch_ID();
	FailingStream nothing;
	long const failed = failing.TerrainClass::Load(&nothing);
	Check("load: a failed read, its answer, out of TargetIndex, not back", static_cast<unsigned>(failed) == 0x80004005u
		&& !TargetIndex.Is_Present(failingId) && failing.Fetch_ID() == failingId);
	ClearSwizzles();
	SwizzleManagerClass::Instance.Reset();
	// The saving tree's id is back's now: it is not removed a second time.
	TargetIndex.Add_Index(id, &tree);
	TargetIndex.Add_Index(failingId, &failing);
}

} // namespace

// Library Delta 4 (Phobos 0.4): HasDamagedFrames=, AnimationLength=,
// HasCrumblingFrames= (the tree stays on the map, its crumbling frames
// from the first after the regular and damaged ones to half the image's,
// a step every 2 frames, then it is gone).
void TestDelta4()
{
	worldPointer->Reset();
	Unsorted::CurrentFrame = 700;
	TerrainTypeClass & type = TreeType();
	static SHPStruct shape{};
	shape.Frames = 20;
	type.Image = &shape;
	static WarheadTypeClass wood;
	wood.Wood = true;
	int const destroyed = DestroyedObjects.Count;
	World::Forget();
	FakeTerrain tree(&type, CellStruct{0, 0});
	Place(tree, Centre(5, 5));
	tree.Health = 1;
	auto read = [&](CCINIClass & ini) {
		Library::Clear();
		Library::Select(Library::Id::Delta4);
		Library::Read_Terrain_Type(&type, &ini);
		Library::Read_General(&ini);
	};

	Library::Clear();
	CheckIs("out of the series: gamemd's frame", Library::Delta4::Terrain_Frame(&tree, 1, false), 1);
	CCINIClass none;
	read(none);
	CheckIs("delta4: no damaged frame at 1 point without the key", Library::Delta4::Terrain_Frame(&tree, 1, false), 0);

	CCINIClass ini;
	ini.WriteString("W18WTREE", "HasDamagedFrames", "yes");
	ini.WriteString("W18WTREE", "HasCrumblingFrames", "yes");
	ini.WriteString("AudioVisual", "ConditionYellow.Terrain", "0.5");
	read(ini);
	tree.Health = 150;
	CheckIs("HasDamagedFrames: whole, frame 0", Library::Delta4::Terrain_Frame(&tree, 0, false), 0);
	tree.Health = 76;
	CheckIs("HasDamagedFrames: above ConditionYellow.Terrain, frame 0", Library::Delta4::Terrain_Frame(&tree, 0, false), 0);
	tree.Health = 75;
	CheckIs("HasDamagedFrames: at it, frame 1", Library::Delta4::Terrain_Frame(&tree, 0, false), 1);
	type.IsAnimated = true;
	tree.Animation.Value = 3;
	CheckIs("animated: AnimationLength a quarter (5)", Library::Delta4::Terrain_Anim_Length(&type, 10), 5);
	CheckIs("animated, damaged: after the 5 regular frames", Library::Delta4::Terrain_Frame(&tree, 3, false), 8);
	CheckIs("animated, damaged, drawn again: its first damaged frame", Library::Delta4::Terrain_Frame(&tree, 0, true), 5);
	ini.WriteString("W18WTREE", "AnimationLength", "4");
	read(ini);
	CheckIs("AnimationLength=4", Library::Delta4::Terrain_Anim_Length(&type, 10), 4);
	CheckIs("AnimationLength=4, damaged", Library::Delta4::Terrain_Frame(&tree, 3, false), 7);
	type.IsAnimated = false;
	tree.Animation.Value = 0;
	ini.WriteString("W18WTREE", "AnimationLength", "");
	read(ini);
	CheckIs("no Palette=: the cell's", reinterpret_cast<std::uintptr_t>(Library::Delta4::Terrain_Palette(&type,
		Fake<ConvertClass>(0x44))), 0x44u);

	// Killed: it stays, crumbling from frame 2 (after frames 0 and 1) to
	// frame 9.
	tree.Health = 150;
	int damage = 500;
	Check("crumbles: NowDead", tree.TerrainClass::ReceiveDamage(&damage, 0, &wood, nullptr, true, false, nullptr)
		== DamageState::NowDead && tree.Health == 0);
	Check("crumbles: on the map still, crumbling", tree.IsCrumbling && tree.Disappears == 0 && tree.UnInits == 0
		&& tree.Animation.Rate == 2 && tree.Animation.Value == 0);
	CheckIs("crumbles: its first crumbling frame", Library::Delta4::Terrain_Frame(&tree, 1, false), 2);
	damage = 500;
	Check("crumbling: no more damage", tree.TerrainClass::ReceiveDamage(&damage, 0, &wood, nullptr, true, false, nullptr)
		== DamageState::Unaffected);
	int steps = 0;
	while (tree.UnInits == 0 && steps < 20) {
		Unsorted::CurrentFrame += 2;
		tree.TerrainClass::Update();
		++steps;
	}
	Check("crumbled: gone after frames 2 to 9 (8 steps)", steps == 8 && tree.UnInits == 1 && tree.Disappears == 1
		&& tree.LastDisappearPermanent);
	type.SpawnsTiberium = true;
	FakeTerrain ore(&type, CellStruct{0, 0});
	Check("an ore tree does not crumble", !Library::Delta4::Terrain_Stays(&ore));
	type.SpawnsTiberium = false;

	Library::Clear();
	type.Image = nullptr;
	DestroyedObjects.Count = destroyed;
	World::Forget();
}

int main()
{
	static World world;
	worldPointer = &world;
	// Clear ground tracked vehicles cross (speed 1): a tree is placed only
	// where its foundation could stand (TerrainClass::IsCellOccupied).
	GroundType::Array[static_cast<int>(LandType::Clear)].Cost[1] = 1.0f;
	TestDestructor();
	TestReceiveDamage();
	TestUpdate(world.Scenario);
	TestIni();
	TestLoad();
	TestDelta4();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
