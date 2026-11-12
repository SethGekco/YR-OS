// A voxel debris piece's frame (VoxelAnimClass::Update): the countdown,
// the tumble's answers (through the 0x439B00 seam), the bounce damage, the
// meteor's gravity, and the ends on water and on land.
// VERIFIES 0x749F30 (VoxelAnimClass::Update)
// Expected values worked out by hand from the disassembly; the bounce
// damage's distance through the game's own TacticalClass::AdjustForZ.
// Animations without a type stop at once but keep the loop delay and
// flags they were given, which shows what was asked for.
#include "fakes.h"

#include "anim/animclass.h"
#include "cell/cellclass.h"
#include "game/globals.h"
#include "game/initialvalues.h"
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
#include <vector>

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
		MapClass::Instance.CellItems = Cells.data();
		MapClass::Instance.CellCapacity = static_cast<int>(Cells.size());
		for (int y = 0; y < 16; ++y) {
			for (int x = 0; x < 16; ++x) {
				At(x, y);
			}
		}
	}
	~World()
	{
		MapClass::Instance.CellItems = nullptr;
		MapClass::Instance.CellCapacity = 0;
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

	int answer = 0;
	int tumbles = 0;
	Pending::Handler bounce(0x439B00, [&answer, &tumbles](BounceClass * tumble) {
		++tumbles;
		tumble->Coords.X += 10.5f;
		return answer;
	});

	// In flight: the duration counts down, the tumble moves on and the
	// piece follows it (truncated).
	TestPiece * const flying = MakePiece(type, here, 5);
	answer = 0;
	flying->Update();
	Check("flight: one tumble, the duration down", tumbles == 1 && flying->Duration == 4 && flying->IsAlive);
	Check("flight: at the tumble's position", flying->Location == CoordStruct{1010, 2000, 300});

	// A meteor gets the gravity back every frame.
	type.IsMeteor = true;
	flying->Bounce.Gravity = 1.5;
	flying->Bounce.Velocity.Z = -3.0f;
	flying->Update();
	Check("flight: a meteor's Z speed regains the gravity", flying->Bounce.Velocity.Z == -1.5f);
	type.IsMeteor = false;
	flying->Bounce.Velocity.Z = -3.0f;
	flying->Update();
	Check("flight: an ordinary piece's does not", flying->Bounce.Velocity.Z == -3.0f);

	// The tumble comes to rest: the duration ends.
	answer = 2;
	flying->Update();
	Check("impact: the duration ends", flying->Duration == 0 && flying->IsAlive);

	// A bounce over water ends it too.
	CellClass & cell = world.At(1000 / 256, 2000 / 256);
	cell.Land = LandType::Water;
	TestPiece * const skipping = MakePiece(type, here, 5);
	answer = 1;
	skipping->Update();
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
	TestPiece * const bouncing = MakePiece(type, here, 5);
	bouncing->Update();
	// The tumble moved to 1010.5 first: 1010 against 1050 and 2030: 70.
	Check("bounce: the near object hit with the type's own damage field", nearOne.Hits == 1
		&& nearOne.Damage == &type.Damage && nearOne.Warhead == &warhead && nearOne.Clean
		&& nearOne.Distance == TacticalClass::AdjustForZ(70));
	Check("bounce: the far object not (90 + 40 = 130 away)", farOne.Hits == 0);
	Check("bounce: the duration goes on", bouncing->Duration == 4);
	cell.FirstObject = nullptr;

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

	// A meteor on land throws two draws of 0..SpawnCount pieces of Spawns
	// (none are made while VoxelAnimClass is abstract).
	static TestPieceType spawn;
	type.IsMeteor = true;
	type.Spawns = &spawn;
	type.SpawnCount = 3;
	world.Scenario.Random = Randomizer(5u);
	Randomizer twin(5u);
	twin.RandomRanged(0, 3);
	twin.RandomRanged(0, 3);
	TestPiece * const crater = MakePiece(type, here, 1);
	crater->Update();
	Check("meteor: two draws for the spawns, then gone", world.Scenario.Random.Random() == twin.Random()
		&& !crater->IsAlive);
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

} // namespace

int main()
{
	Test();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("all passed\n");
	return 0;
}
