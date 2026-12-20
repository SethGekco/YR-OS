// A voxel debris piece's frame (VoxelAnimClass::Update): the countdown,
// the tumble's answers (BounceClass::Update, 0x439B00, converted in wave
// 12b and run as it is), the bounce damage, the meteor's gravity, and the
// ends on water and on land; Delta 4's impact keys (delta4impact.cpp).
// VERIFIES 0x749F30 (VoxelAnimClass::Update)
// Expected values worked out by hand from the disassembly; the bounce
// damage's distance through the game's own TacticalClass::AdjustForZ. The
// tumbles are set up for each answer: flat ground at level 0 whose slope
// matrix (VoxelRampMatrix[0]) is the identity, no gravity unless a case
// sets it, an elasticity of 1; every sum is exact in float.
// Animations without a type stop at once but keep the loop delay and
// flags they were given, which shows what was asked for.
#include "fakes.h"

#include "anim/animclass.h"
#include "animtype/animtypeclass.h"
#include "cell/cellclass.h"
#include "game/globals.h"
#include "game/initialvalues.h"
#include "graphics/matrix3d.h"
#include "ini/cciniclass.h"
#include "library/delta4.h"
#include "library/delta6.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "rules/rulesclass.h"
#include "runtime/pending.h"
#include "runtime/randomizer.h"
#include "scenario/scenarioclass.h"
#include "tactical/tacticalclass.h"
#include "trigger/destroyedobjects.h"
#include "types/warheadtypeclass.h"
#include "voxelanim/voxelanimclass.h"
#include "voxelanim/voxelanimtypeclass.h"

#include <cstddef>
#include <cstdio>
#include <utility>
#include <vector>

namespace Library::Delta4 {
extern void (*Anim_Maker)(AnimTypeClass *, CoordStruct const &, HouseClass *, TechnoClass *, bool);
extern bool (*Full_Detonator)(WarheadTypeClass *, int, AbstractClass *, CoordStruct const &, TechnoClass *, HouseClass *);
} // namespace Library::Delta4

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

struct World
{
	World() : Cells(0x40000, nullptr), Storage(300)
	{
		ScenarioClass::Instance = &Scenario;
		RulesClass::Instance = &Rules;
		TacticalClass::Instance = &Tactical;
		MapClass::Instance.Cells.Items = Cells.data();
		MapClass::Instance.Cells.Capacity = static_cast<int>(Cells.size());
		for (int y = 0; y < 16; ++y) {
			for (int x = 0; x < 16; ++x) {
				At(x, y);
			}
		}
	}
	~World()
	{
		MapClass::Instance.Cells.Items = nullptr;
		MapClass::Instance.Cells.Capacity = 0;
		TacticalClass::Instance = nullptr;
	}
	CellClass & At(int x, int y)
	{
		CellClass *& slot = Cells[static_cast<std::size_t>(y * 0x200 + x)];
		if (slot == nullptr) {
			slot = &Storage[Used++];
			slot->MapCoords = CellStruct{static_cast<short>(x), static_cast<short>(y)};
		}
		return *slot;
	}
	ScenarioClass Scenario;
	RulesClass Rules;
	TacticalClass Tactical;
	std::vector<CellClass *> Cells;
	std::vector<CellClass> Storage;
	std::size_t Used = 0;
};

World & TheWorld()
{
	static World world;
	return world;
}

struct TestPiece : VoxelAnimClass
{
	void Update() override { VoxelAnimClass::Update(); }
	void DrawIt(Point2D const *, RectangleStruct const *) const override {}
	DamageState ReceiveDamage(int *, int, WarheadTypeClass *, ObjectClass *, bool, bool, HouseClass *) override
	{
		return DamageState::Unaffected;
	}
};

struct TestPieceType : VoxelAnimTypeClass
{
	bool LoadFromINI(INIClass *) override { return false; }
};

// An object that records the damage it is dealt.
struct Victim : FakeObject
{
	DamageState ReceiveDamage(int * damage, int distance, WarheadTypeClass * warhead, ObjectClass * attacker,
		bool ignoreDefenses, bool preventPassengerEscape, HouseClass * house) override
	{
		++Hits;
		Damage = damage;
		Distance = distance;
		Warhead = warhead;
		Clean = attacker == nullptr && !ignoreDefenses && !preventPassengerEscape && house == nullptr;
		return DamageState::Unaffected;
	}
	int Hits = 0;
	int * Damage = nullptr;
	int Distance = 0;
	WarheadTypeClass * Warhead = nullptr;
	bool Clean = false;
};

TestPiece * MakePiece(TestPieceType & type, CoordStruct const & where, int duration)
{
	TestPiece * const piece = new TestPiece();
	piece->Type = &type;
	piece->Duration = duration;
	piece->Location = where;
	piece->IsAlive = true;
	piece->Bounce.Coords = Vector3D<float>{static_cast<float>(where.X), static_cast<float>(where.Y),
		static_cast<float>(where.Z)};
	return piece;
}

void Test()
{
	World & world = TheWorld();
	bool const savedActive = Game::IsActive;
	Game::IsActive = false;
	static TestPieceType type;
	type.StartSound = -1;
	CoordStruct const here{1000, 2000, 300};

	// Told to die: it goes at once.
	TestPiece * const done = MakePiece(type, here, 5);
	done->TimeToDie = true;
	int destroyed = DestroyedObjects.Count;
	done->Update();
	Check("told to die: gone, the duration untouched", !done->IsAlive && done->Duration == 5
		&& DestroyedObjects.Count == destroyed + 1);

	// The slope matrix of flat ground: the identity, so a bounce keeps X
	// and Y and reverses Z (times the elasticity).
	Matrix3D & flat = VoxelRampMatrix[0];
	Matrix3D const savedFlat = flat;
	flat = Matrix3D{};
	flat.row[0][0] = 1.0f;
	flat.row[1][1] = 1.0f;
	flat.row[2][2] = 1.0f;

	// In flight: the duration counts down, the tumble moves on (10.5
	// leptons east, 300 above the ground: no bounce, liveliness 10, the
	// answer None) and the piece follows it (truncated).
	TestPiece * const flying = MakePiece(type, here, 5);
	flying->Bounce.Velocity = Vector3D<float>{10.5f, 0.0f, 0.0f};
	flying->Update();
	Check("flight: the tumble moved once, the duration down", flying->Bounce.Coords.X == 1010.5f
		&& flying->Duration == 4 && flying->IsAlive);
	Check("flight: at the tumble's position", flying->Location == CoordStruct{1010, 2000, 300});

	// A trailer every other frame: gamemd's at the height scaled (300 by
	// sqrt(131072) and 0.019245..., 2090); Library Delta 4 (Phobos 0.4)
	// at the piece's own (300).
	{
		static AnimTypeClass trailer;
		type.TrailerAnim = &trailer;
		int const savedFrame = Unsorted::CurrentFrame;
		Unsorted::CurrentFrame = 4;
		// In a game the trailer is placed (unlimboed) where it is made.
		Game::IsActive = true;
		TestPiece * const trailed = MakePiece(type, here, 5);
		int const before = AnimClass::Array.Count;
		trailed->Update();
		Check("trailer: one made", AnimClass::Array.Count == before + 1);
		if (AnimClass::Array.Count == before + 1) {
			CoordStruct const at = AnimClass::Array.Items[before]->Location;
			Check("trailer: at the height scaled", at.X == 1000 && at.Y == 2000 && at.Z == 2090);
		}
		Unsorted::CurrentFrame = 5;
		trailed->Update();
		Check("trailer: none on an odd frame", AnimClass::Array.Count == before + 1);
		Library::Clear();
		Library::Select(Library::Id::Delta4);
		Unsorted::CurrentFrame = 6;
		TestPiece * const fixed = MakePiece(type, here, 5);
		fixed->Update();
		Check("delta4 trailer: one made", AnimClass::Array.Count == before + 2);
		if (AnimClass::Array.Count == before + 2) {
			CoordStruct const at = AnimClass::Array.Items[before + 1]->Location;
			Check("delta4 trailer: at the piece's height", at.X == 1000 && at.Y == 2000 && at.Z == 300);
		}
		Library::Clear();
		// LIBRARY Delta6 Trailer.SpawnDelay= (Phobos 0.5): every third
		// frame.
		Library::Select(Library::Id::Delta6);
		CCINIClass art;
		art.WriteString("W11UPIECE", "Trailer.SpawnDelay", "3");
		Library::Delta6::Read_Voxel_Keys(&type, "W11UPIECE", &art);
		// A fresh piece each frame (each makes its trailer, if any, first).
		int const count = AnimClass::Array.Count;
		Unsorted::CurrentFrame = 8;
		TestPiece * const early = MakePiece(type, here, 5);
		early->Update();
		Check("delta6 trailer: none on frame 8 of every third", AnimClass::Array.Count == count);
		Unsorted::CurrentFrame = 9;
		TestPiece * const slow = MakePiece(type, here, 5);
		slow->Update();
		Check("delta6 trailer: one on frame 9", AnimClass::Array.Count == count + 1);
		Library::Clear();
		early->TimeToDie = true;
		early->Update();
		slow->TimeToDie = true;
		slow->Update();
		trailed->TimeToDie = true;
		trailed->Update();
		fixed->TimeToDie = true;
		fixed->Update();
		Unsorted::CurrentFrame = savedFrame;
		Game::IsActive = false;
		type.TrailerAnim = nullptr;
	}

	// A meteor gets the gravity back every frame: the tumble takes 1.5 off
	// the Z speed of -3, the meteor adds it again.
	type.IsMeteor = true;
	flying->Bounce.Gravity = 1.5;
	flying->Bounce.Velocity.Z = -3.0f;
	flying->Update();
	Check("flight: a meteor's Z speed regains the gravity", flying->Bounce.Velocity.Z == -3.0f);
	type.IsMeteor = false;
	flying->Bounce.Velocity.Z = -3.0f;
	flying->Update();
	Check("flight: an ordinary piece's does not", flying->Bounce.Velocity.Z == -4.5f);

	// The tumble comes to rest (no speed, no gravity: liveliness 0, the
	// answer Impact): the duration ends.
	flying->Bounce.Gravity = 0.0;
	flying->Bounce.Velocity = Vector3D<float>{0.0f, 0.0f, 0.0f};
	flying->Update();
	Check("impact: the duration ends", flying->Duration == 0 && flying->IsAlive);

	// A tumble 5 above the ground falling 10 goes under it: put on the
	// ground, it bounces (the answer Bounce) going up at 10 and on at 10.5.
	auto bouncer = [&here]() {
		TestPiece * const piece = MakePiece(type, here, 5);
		piece->Bounce.Coords.Z = 5.0f;
		piece->Bounce.Velocity = Vector3D<float>{10.5f, 0.0f, -10.0f};
		piece->Bounce.Elasticity = 1.0;
		return piece;
	};

	// A bounce over water ends it too.
	CellClass & cell = world.At(1000 / 256, 2000 / 256);
	cell.Land = LandType::Water;
	TestPiece * const skipping = bouncer();
	skipping->Update();
	Check("bounce on water: the tumble bounced", skipping->Bounce.Coords.Z == 0.0f
		&& skipping->Bounce.Velocity.Z == 10.0f);
	Check("bounce on water: the duration ends", skipping->Duration == 0);
	cell.Land = LandType::Clear;

	// A bounce on land: a BounceAnim where the piece was and the damage to
	// every object in the cell within DamageRadius (X plus Y distance).
	static WarheadTypeClass warhead;
	type.Damage = 40;
	type.DamageRadius = 100;
	type.Warhead = &warhead;
	type.BounceAnim = nullptr;
	Victim nearOne;
	nearOne.Location = CoordStruct{1050, 2030, 0};
	Victim farOne;
	farOne.Location = CoordStruct{1100, 2040, 0};
	cell.FirstObject = &nearOne;
	nearOne.NextObject = &farOne;
	farOne.NextObject = nullptr;
	TestPiece * const bouncing = bouncer();
	bouncing->Update();
	// The tumble moved to 1010.5 first: 1010 against 1050 and 2030: 70.
	Check("bounce: the near object hit with the type's own damage field", nearOne.Hits == 1
		&& nearOne.Damage == &type.Damage && nearOne.Warhead == &warhead && nearOne.Clean
		&& nearOne.Distance == TacticalClass::AdjustForZ(70));
	Check("bounce: the far object not (90 + 40 = 130 away)", farOne.Hits == 0);
	Check("bounce: the duration goes on", bouncing->Duration == 4);
	cell.FirstObject = nullptr;
	flat = savedFlat;

	// The end on land: no ExpireAnim, no ore: it simply goes.
	TestPiece * const landing = MakePiece(type, here, 1);
	int const anims = AnimClass::Array.Count;
	landing->Update();
	Check("end on land: gone", !landing->IsAlive && landing->Duration == 0 && AnimClass::Array.Count == anims);

	// The end on water near the ground: a wake and a splash (10 higher),
	// then it goes.
	world.Rules.Wake = nullptr;
	world.Rules.SplashList.AddItem(nullptr);
	world.Rules.SplashList.AddItem(nullptr);
	cell.Land = LandType::Water;
	CoordStruct const low{1000, 2000, 10};
	TestPiece * const sinking = MakePiece(type, low, 1);
	sinking->Update();
	Check("end on water: a wake and a splash", AnimClass::Array.Count == anims + 2
		&& AnimClass::Array.Items[anims]->LoopDelay == 0 && AnimClass::Array.Items[anims]->AnimFlags == 0x600u
		&& AnimClass::Array.Items[anims + 1]->AnimFlags == 0x600u);
	Check("end on water: gone", !sinking->IsAlive);
	// A meteor: one splash (the list's last).
	type.IsMeteor = true;
	TestPiece * const meteor = MakePiece(type, low, 1);
	meteor->Update();
	Check("end on water, a meteor: one splash", AnimClass::Array.Count == anims + 3 && !meteor->IsAlive);
	// High above the water it does not splash.
	CoordStruct const high{1000, 2000, MapClass::Instance.GetZPos(low) + InitialValues::g_b1d1bc};
	type.IsMeteor = false;
	TestPiece * const above = MakePiece(type, high, 1);
	above->Update();
	Check("end high over water: no splash", AnimClass::Array.Count == anims + 3 && !above->IsAlive);
	cell.Land = LandType::Clear;

	// A meteor on land throws two draws of 0..SpawnCount, the sum the
	// number of pieces of Spawns made at the impact, each with its
	// constructor's four draws (a piece that is not a meteor) and
	// BounceClass::Initialize's three for the spin's axis. The spawn
	// type flies at most 15 leptons a frame across (the executable divides
	// by twice that: 0 there is a fault, not run here) and plays no sound.
	static TestPieceType spawn;
	spawn.MaxXYVel = 15.0;
	spawn.MinZVel = 3.5;
	spawn.MaxZVel = 5.0;
	spawn.StartSound = -1;
	type.IsMeteor = true;
	type.Spawns = &spawn;
	type.SpawnCount = 3;
	world.Scenario.Random = Randomizer(5u);
	Randomizer twin(5u);
	int const first = twin.RandomRanged(0, 3);
	int const spawned = twin.RandomRanged(0, 3) + first;
	for (int piece = 0; piece < spawned; ++piece) {
		for (int draw = 0; draw < 4; ++draw) {
			(void)twin.Random();
		}
		for (int draw = 0; draw < 3; ++draw) {
			(void)twin.RandomRanged(-0xFFFF, 0xFFFF); // BounceClass::Initialize's axis
		}
	}
	TestPiece * const crater = MakePiece(type, here, 1);
	int const withCrater = VoxelAnimClass::Array.Count;
	crater->Update();
	Check("meteor: two draws for the spawns and seven for each piece, then gone",
		world.Scenario.Random.Random() == twin.Random() && !crater->IsAlive);
	bool spawnsRight = spawned > 0;
	for (int i = withCrater; i < VoxelAnimClass::Array.Count; ++i) {
		spawnsRight = spawnsRight && VoxelAnimClass::Array.Items[i]->Type == &spawn
			&& VoxelAnimClass::Array.Items[i]->OwnerHouse == nullptr;
	}
	Check("meteor: the spawned pieces", VoxelAnimClass::Array.Count - withCrater == spawned && spawnsRight);
	while (VoxelAnimClass::Array.Count > withCrater) {
		delete VoxelAnimClass::Array.Items[VoxelAnimClass::Array.Count - 1];
	}
	// A low IsTiberium meteor tries the eight cells around (none outside
	// the usable map takes ore) and redraws nothing; it goes.
	type.IsTiberium = true;
	type.Spawns = nullptr;
	TestPiece * const seed = MakePiece(type, CoordStruct{1000, 2000, 0}, 1);
	seed->Update();
	Check("tiberium meteor: gone", !seed->IsAlive);
	type.IsTiberium = false;
	type.IsMeteor = false;

	Game::IsActive = savedActive;
}

// Delta 4 (Phobos 0.4, delta4impact.cpp): WakeAnim=, SplashAnims= (the
// last, or one at random with .PickRandom=), ExplodeOnWater= and
// Warhead.Detonate= on a voxel piece's end on water; Delta 3 as gamemd.
std::vector<std::pair<AnimTypeClass *, CoordStruct>> made;
void Record_Anim(AnimTypeClass * type, CoordStruct const & at, HouseClass *, TechnoClass *, bool)
{
	made.emplace_back(type, at);
}
int fulls = 0;
int fullDamage = 0;
bool Record_Full(WarheadTypeClass *, int damage, AbstractClass *, CoordStruct const &, TechnoClass *, HouseClass *)
{
	++fulls;
	fullDamage = damage;
	return true;
}

void TestImpact()
{
	World & world = TheWorld();
	bool const savedActive = Game::IsActive;
	Game::IsActive = false;
	AnimTypeClass & splashA = *new AnimTypeClass("D4ISPLA"); // kept
	AnimTypeClass & splashB = *new AnimTypeClass("D4ISPLB"); // kept
	AnimTypeClass & wake = *new AnimTypeClass("D4IWAKE");    // kept
	static TestPieceType type;
	type.StartSound = -1;
	CCINIClass ini;
	ini.WriteString("D4IPIECE", "SplashAnims", "D4ISPLA, D4ISPLB");
	ini.WriteString("D4IPIECE", "WakeAnim", "D4IWAKE");
	auto const realMaker = Library::Delta4::Anim_Maker;
	auto const realFull = Library::Delta4::Full_Detonator;
	Library::Delta4::Anim_Maker = &Record_Anim;
	Library::Delta4::Full_Detonator = &Record_Full;
	auto read = [&](Library::Id id) {
		Library::Clear();
		Library::Select(id);
		Library::Delta4::Read_Impact_Keys(&type, "D4IPIECE", &ini);
	};
	CellClass & cell = world.At(1000 / 256, 2000 / 256);
	LandType const savedLand = cell.Land;
	cell.Land = LandType::Water;
	CoordStruct const low{1000, 2000, 10};
	int const anims = AnimClass::Array.Count;

	read(Library::Id::Delta3);
	TestPiece * const old = MakePiece(type, low, 1);
	old->Update();
	Check("delta3: gamemd's wake and splash, no keys", made.empty() && AnimClass::Array.Count == anims + 2 && !old->IsAlive);
	while (AnimClass::Array.Count > anims) {
		delete AnimClass::Array.Items[AnimClass::Array.Count - 1];
	}

	read(Library::Id::Delta4);
	TestPiece * const debris = MakePiece(type, low, 1);
	debris->Update();
	Check("delta4: WakeAnim= at the piece, SplashAnims='s last 10 over it", made.size() == 2 && made[0].first == &wake
		&& made[0].second.Z == 10 && made[1].first == &splashB && made[1].second.Z == 20
		&& AnimClass::Array.Count == anims && !debris->IsAlive);
	made.clear();
	type.IsMeteor = true;
	TestPiece * const meteor = MakePiece(type, low, 1);
	meteor->Update();
	Check("delta4 meteor: its WakeAnim= too, the splash 5 over", made.size() == 2 && made[0].first == &wake
		&& made[1].first == &splashB && made[1].second.Z == 15);
	made.clear();
	type.IsMeteor = false;

	ini.WriteString("D4IPIECE", "WakeAnim", "none");
	ini.WriteString("D4IPIECE", "SplashAnims.PickRandom", "yes");
	read(Library::Id::Delta4);
	world.Scenario.Random = Randomizer(9u);
	Randomizer twin(9u);
	AnimTypeClass * const picked = twin.RandomRanged(0, 1) == 0 ? &splashA : &splashB;
	TestPiece * const random = MakePiece(type, low, 1);
	random->Update();
	Check("delta4: WakeAnim=none; .PickRandom= one at random", made.size() == 1 && made[0].first == picked
		&& world.Scenario.Random.Random() == twin.Random());
	made.clear();

	// ExplodeOnWater=, Warhead.Detonate=: the end as on land, the warhead
	// detonated in full in place of the damage area.
	static TestPieceType boom;
	boom.StartSound = -1;
	boom.ExpireAnim = &splashA;
	boom.Damage = 50;
	WarheadTypeClass & warhead = *new WarheadTypeClass("D4IWH"); // kept
	boom.Warhead = &warhead;
	ini.WriteString("D4IBOOM", "ExplodeOnWater", "yes");
	ini.WriteString("D4IBOOM", "Warhead.Detonate", "yes");
	Library::Delta4::Read_Impact_Keys(&boom, "D4IBOOM", &ini);
	TestPiece * const exploding = MakePiece(boom, low, 1);
	exploding->Update();
	Check("delta4 ExplodeOnWater=: its ExpireAnim=, no splash", made.empty() && AnimClass::Array.Count == anims + 1
		&& AnimClass::Array.Items[anims]->AnimFlags == 0x2600u && !exploding->IsAlive);
	Check("delta4 Warhead.Detonate=: a full detonation", fulls == 1 && fullDamage == 50);
	Check("delta4: the flash's warhead taken once", Library::Delta4::Flash_Warhead(exploding, &warhead) == &warhead);
	while (AnimClass::Array.Count > anims) {
		delete AnimClass::Array.Items[AnimClass::Array.Count - 1];
	}
	Check("delta4: no keys, gamemd's", !Library::Delta4::Water_Impact(&splashA, false, low, 3)
		&& !Library::Delta4::Splash_Only(&type, false) && Library::Delta4::Splash_Only(&type, true)
		&& !Library::Delta4::Splash_Only(&boom, true));

	Library::Delta4::Anim_Maker = realMaker;
	Library::Delta4::Full_Detonator = realFull;
	boom.ExpireAnim = nullptr;
	boom.Warhead = nullptr;
	cell.Land = savedLand;
	Library::Clear();
	Game::IsActive = savedActive;
}

} // namespace

int main()
{
	Test();
	TestImpact();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("all passed\n");
	return 0;
}
