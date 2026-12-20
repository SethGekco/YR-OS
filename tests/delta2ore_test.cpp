// Library Delta 2 (Phobos 0.2 to 0.2.2.2), batch g: an ore tree's
// SpawnsTiberium.* (src/library/delta2ore.cpp), the harvester's
// OreGathering.* animation and projectile interception
// (src/library/delta2intercept.cpp), on the wave 10a world. The hooks
// (TerrainTypeClass::LoadFromINI, TerrainClass::Update, UnitClass::DrawIt,
// TechnoClass::Update, BulletClass::Detonate, Update and the destructor)
// are checked by the code review.
#include "w10a_world.h"
#include "fakes.h"

#include "animtype/animtypeclass.h"
#include "bullettype/bullettypeclass.h"
#include "graphics/shpstruct.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "ini/cciniclass.h"
#include "library/delta2.h"
#include "library/library.h"
#include "overlay/overlayclass.h"
#include "overlaytype/overlaytypeclass.h"
#include "particle/particletypeclass.h"
#include "terraintype/terraintypeclass.h"
#include "types/tiberiumclass.h"
#include "types/weapontypeclass.h"
#include "unittype/unittypeclass.h"
#include "ground/groundtype.h"

#include <cstdio>
#include <memory>
#include <vector>

using namespace W10a;

namespace {

struct Ores
{
	OverlayTypeClass Types[4];
	TiberiumClass Ore;
	TiberiumClass Gems;
	TiberiumClass * Items[2] = {&Ore, &Gems};

	Ores()
	{
		for (int i = 0; i < 4; ++i) {
			Types[i].ArrayIndex = i;
			OverlayTypeClass::Array.AddItem(&Types[i]);
		}
		Types[1].Tiberium = true;
		Types[2].Tiberium = true;
		Types[3].Tiberium = true;
		Ore.ArrayIndex = 0;
		Ore.Image = &Types[1];
		Ore.NumImages = 1;
		Gems.ArrayIndex = 1;
		Gems.Image = &Types[2];
		Gems.NumImages = 2;
		TiberiumClass::Array.Items = Items;
		TiberiumClass::Array.Count = 2;
	}
	~Ores()
	{
		TiberiumClass::Array.Items = nullptr;
		TiberiumClass::Array.Count = 0;
		OverlayTypeClass::Array.Clear();
	}
};

void TestGathering(World & world)
{
	world.Reset();
	Ores ores;
	UnitTypeClass & harvester = *new UnitTypeClass("D2GHARV"); // kept
	AnimTypeClass & gemAnim = *new AnimTypeClass("D2GGEMS");   // kept
	static SHPStruct gemShape{};
	gemAnim.Image = &gemShape;
	SHPStruct fallback{};
	CCINIClass ini;
	ini.WriteString("D2GHARV", "OreGathering.Anims", "D2GGEMS");
	ini.WriteString("D2GHARV", "OreGathering.FramesPerDir", "12");
	ini.WriteString("D2GHARV", "OreGathering.Tiberiums", "1");
	FakeUnit unit;
	unit.Type = &harvester;
	unit.Location = CoordStruct{5 * 256 + 128, 5 * 256 + 128, 0};
	world.At(5, 5).OverlayTypeIndex = 2; // the gems
	world.At(5, 5).OverlayData = 3;

	Library::Clear();
	Library::Read_Techno_Type(&harvester, &ini);
	Check("not chosen: OREGATH.SHP, 15", Library::Delta2::Ore_Gather_Shape(&unit, &fallback) == &fallback
		&& Library::Delta2::Ore_Gather_Frames(&unit) == 15);
	Library::Select(Library::Id::Delta2);
	Library::Read_Techno_Type(&harvester, &ini);
	Check("on gems: the gems' animation, 12 a direction",
		Library::Delta2::Ore_Gather_Shape(&unit, &fallback) == &gemShape && Library::Delta2::Ore_Gather_Frames(&unit) == 12);
	world.At(5, 5).OverlayTypeIndex = 1; // the ore
	Check("on ore not listed: OREGATH.SHP, 15", Library::Delta2::Ore_Gather_Shape(&unit, &fallback) == &fallback
		&& Library::Delta2::Ore_Gather_Frames(&unit) == 15);
	world.At(5, 5).OverlayTypeIndex = -1;
	Check("on nothing: OREGATH.SHP", Library::Delta2::Ore_Gather_Shape(&unit, &fallback) == &fallback);
	Library::Clear();
}

void TestSpawner(World & world)
{
	world.Reset();
	Ores ores;
	TerrainTypeClass & tree = *new TerrainTypeClass("D2GTREE"); // kept
	TerrainTypeClass & plain = *new TerrainTypeClass("D2GPLAIN"); // kept
	CCINIClass ini;
	ini.WriteString("D2GTREE", "SpawnsTiberium.Type", "1");
	ini.WriteString("D2GTREE", "SpawnsTiberium.Range", "1");
	ini.WriteString("D2GTREE", "SpawnsTiberium.CellsPerAnim", "2");
	ini.WriteString("D2GTREE", "SpawnsTiberium.GrowthStage", "2,2");
	FakeTerrain terrain;
	terrain.Type = &tree;
	terrain.Location = CoordStruct{8 * 256 + 128, 8 * 256 + 128, 0};

	Library::Clear();
	Library::Read_Terrain_Type(&tree, &ini);
	Check("not chosen: gamemd's spread", !Library::Delta2::Spawn_Tiberium(&terrain));
	Library::Select(Library::Id::Delta2);
	Library::Read_Terrain_Type(&tree, &ini);
	Library::Read_Terrain_Type(&plain, &ini);
	FakeTerrain other;
	other.Type = &plain;
	Check("a type without the keys: gamemd's spread", !Library::Delta2::Spawn_Tiberium(&other));
	bool const savedBuildable = GroundType::Array[static_cast<int>(LandType::Clear)].Buildable;
	GroundType::Array[static_cast<int>(LandType::Clear)].Buildable = true;
	CellStruct cells[16];
	int stages[16];
	int type = -1;
	int const count = Library::Delta2::Plan_Tiberium(&terrain, &type, cells, stages, 16);
	CheckIs("two cells drawn", count, 2);
	CheckIs("the gems", type, 1);
	bool around = count == 2;
	for (int index = 0; index < count && around; ++index) {
		CellStruct const at = cells[index];
		around = at.X >= 7 && at.X <= 9 && at.Y >= 7 && at.Y <= 9 && !(at.X == 8 && at.Y == 8) && stages[index] == 2;
	}
	Check("around it, not under it, at stage 2", around && !(cells[0].X == cells[1].X && cells[0].Y == cells[1].Y));
	world.At(7, 7).OverlayTypeIndex = 0;
	world.At(7, 8).OverlayTypeIndex = 0;
	world.At(7, 9).OverlayTypeIndex = 0;
	world.At(8, 7).OverlayTypeIndex = 0;
	world.At(8, 9).OverlayTypeIndex = 0;
	world.At(9, 7).OverlayTypeIndex = 0;
	world.At(9, 8).OverlayTypeIndex = 0;
	Check("one cell left: that one", Library::Delta2::Plan_Tiberium(&terrain, &type, cells, stages, 16) == 1
		&& cells[0].X == 9 && cells[0].Y == 9);
	GroundType::Array[static_cast<int>(LandType::Clear)].Buildable = savedBuildable;
	Library::Clear();
}

// Delta 6 (Phobos 0.5) SpawnsTiberium.Particle=: a particle at the centre
// of each cell the tree gives ore (IncreaseTiberium yes); none where the
// ore is refused; Delta 5 reads no such key. The ore grows for real: the
// ore's twelve overlay types (1 to 12), its frames, and each cell's
// OverlayData 11 beforehand so that RegisterForGrowth leaves the queues
// alone (it reads the old amount).
struct Puff
{
	ParticleTypeClass * Type;
	CoordStruct Where;
};
std::vector<Puff> puffs;

void Record_Puff(ParticleTypeClass * type, CoordStruct const & where)
{
	puffs.push_back(Puff{type, where});
}

void TestSpawnerParticle(World & world)
{
	world.Reset();
	Ores ores;
	OverlayTypeClass more[9];
	for (int i = 0; i < 9; ++i) {
		more[i].ArrayIndex = 4 + i;
		more[i].Tiberium = true;
		OverlayTypeClass::Array.AddItem(&more[i]);
	}
	TerrainTypeClass & tree = *new TerrainTypeClass("D6GTREE"); // kept
	ParticleTypeClass sparkle("D6GSPARK"); // in the type array till it goes
	CCINIClass ini;
	ini.WriteString("D6GTREE", "SpawnsTiberium.Particle", "D6GSPARK");
	CCINIClass also;
	also.WriteString("D6GTREE", "SpawnsTiberium.Particle", "D6GSPARK");
	also.WriteString("D6GTREE", "SpawnsTiberium.CellsPerAnim", "2");
	FakeTerrain terrain;
	terrain.Type = &tree;
	terrain.Location = CoordStruct{8 * 256 + 128, 8 * 256 + 128, 0};
	bool const savedBuildable = GroundType::Array[static_cast<int>(LandType::Clear)].Buildable;
	GroundType::Array[static_cast<int>(LandType::Clear)].Buildable = true;
	auto * const seam = Library::Delta2::Ore_Particle;
	Library::Delta2::Ore_Particle = Record_Puff;
	int const overlaysBefore = OverlayClass::Array.Count;
	auto ring = [&](int data) {
		for (int y = 7; y <= 9; ++y) {
			for (int x = 7; x <= 9; ++x) {
				world.At(x, y).OverlayTypeIndex = -1;
				world.At(x, y).OverlayData = static_cast<unsigned char>(data);
			}
		}
	};
	auto given = [&] {
		int count = 0;
		for (int y = 7; y <= 9; ++y) {
			for (int x = 7; x <= 9; ++x) {
				count += world.At(x, y).OverlayData == 3 ? 1 : 0;
			}
		}
		return count;
	};
	auto read = [&](Library::Id id, CCINIClass & from) {
		Library::Clear();
		Library::Select(id);
		Library::Read_Terrain_Type(&tree, &from);
	};

	// The ore refused (no frames): Phobos's spawn (the key alone), no
	// particle.
	ring(11);
	read(Library::Id::Delta6, ini);
	puffs.clear();
	Check("delta6 Particle=, the key alone: Phobos's spawn", Library::Delta2::Spawn_Tiberium(&terrain));
	Check("delta6 Particle=: none where no ore was given", puffs.empty() && given() == 0);
	// Two cells given ore at stage 3: a particle at each one's centre.
	ores.Ore.NumFrames = 12;
	read(Library::Id::Delta6, also);
	puffs.clear();
	Check("delta6 Particle=: spawned", Library::Delta2::Spawn_Tiberium(&terrain));
	bool centred = puffs.size() == 2 && given() == 2
		&& !(puffs[0].Where.X == puffs[1].Where.X && puffs[0].Where.Y == puffs[1].Where.Y);
	for (Puff const & puff : puffs) {
		CellClass & cell = world.At(puff.Where.X / 256, puff.Where.Y / 256);
		centred = centred && puff.Type == &sparkle && puff.Where.X % 256 == 128 && puff.Where.Y % 256 == 128
			&& cell.OverlayData == 3;
	}
	Check("delta6 Particle=: one at the centre of each cell given ore", centred);
	// Delta 5 reads the cells key, not the particle.
	ring(11);
	read(Library::Id::Delta5, also);
	puffs.clear();
	Check("delta5: Phobos's spawn, no Particle=", Library::Delta2::Spawn_Tiberium(&terrain) && puffs.empty()
		&& given() == 2);

	ring(0);
	while (OverlayClass::Array.Count > overlaysBefore) {
		delete OverlayClass::Array.Items[OverlayClass::Array.Count - 1];
	}
	Library::Delta2::Ore_Particle = seam;
	GroundType::Array[static_cast<int>(LandType::Clear)].Buildable = savedBuildable;
	Library::Clear();
}

void TestInterception(World & world)
{
	world.Reset();
	HouseTypeClass & country = *new HouseTypeClass; // kept
	auto ours = std::make_unique<HouseClass>();
	ours->Type = &country;
	ours->ArrayIndex = 0;
	auto theirs = std::make_unique<HouseClass>();
	theirs->Type = &country;
	theirs->ArrayIndex = 1;
	UnitTypeClass & guardType = *new UnitTypeClass("D2GGUARD"); // kept
	UnitTypeClass & tank = *new UnitTypeClass("D2GTANK");        // kept
	WeaponTypeClass & flak = *new WeaponTypeClass("D2GFLAK");    // kept
	flak.Range = 6 * 256;
	guardType.Weapon[0].WeaponType = &flak;
	BulletTypeClass & shell = *new BulletTypeClass("D2GSHELL"); // kept
	BulletTypeClass & other = *new BulletTypeClass("D2GOTHER"); // kept
	CCINIClass ini;
	ini.WriteString("D2GGUARD", "Interceptor", "yes");
	ini.WriteString("D2GGUARD", "Interceptor.GuardRange", "8");
	ini.WriteString("D2GGUARD", "Interceptor.MinimumGuardRange", "1");
	ini.WriteString("D2GSHELL", "Interceptable", "yes");

	FakeUnit guard;
	guard.Type = &guardType;
	guard.Owner = ours.get();
	guard.IsAlive = true;
	guard.IsOnMap = true;
	guard.InLimbo = false;
	guard.Location = CoordStruct{1000, 1000, 0};
	FakeUnit enemy;
	enemy.Type = &tank;
	enemy.Owner = theirs.get();
	FakeUnit friendly;
	friendly.Type = &tank;
	friendly.Owner = ours.get();
	auto bullet = [&](BulletTypeClass & type, TechnoClass * owner, int x) {
		auto * const made = new TypedFakeBullet;
		made->Type = &type;
		made->Owner = owner;
		made->IsAlive = true;
		made->InLimbo = false;
		made->Location = CoordStruct{1000 + x, 1000, 0};
		return made;
	};
	TypedFakeBullet * const far = bullet(shell, &enemy, 7 * 256);   // past the weapon's 6
	TypedFakeBullet * const close = bullet(shell, &enemy, 128);     // within the minimum 1
	TypedFakeBullet * const plainShot = bullet(other, &enemy, 3 * 256);
	TypedFakeBullet * const ours1 = bullet(shell, &friendly, 3 * 256);

	Library::Clear();
	Library::Read_Techno_Type(&guardType, &ini);
	Library::Read_Bullet_Type(&shell, &ini);
	Check("not chosen: nothing aimed at", Library::Delta2::Intercept_Target(&guard) == nullptr);
	Library::Select(Library::Id::Delta2);
	Library::Read_Techno_Type(&guardType, &ini);
	Library::Read_Bullet_Type(&shell, &ini);
	Library::Read_Bullet_Type(&other, &ini);
	Check("nothing in reach: none", Library::Delta2::Intercept_Target(&guard) == nullptr);
	TypedFakeBullet * const target = bullet(shell, &enemy, 4 * 256);
	TypedFakeBullet * const nearer = bullet(shell, &enemy, 2 * 256);
	Check("the nearest enemy shell in reach", Library::Delta2::Intercept_Target(&guard) == nearer);
	nearer->IsAlive = false;
	Check("a dead one passed over", Library::Delta2::Intercept_Target(&guard) == target);
	Library::Delta2::Interceptor_Hit(&enemy, target);
	Check("a hit by no interceptor: nothing", !Library::Delta2::Intercepted(target));
	Library::Delta2::Interceptor_Hit(&guard, target);
	Check("hit: not aimed at again", Library::Delta2::Intercept_Target(&guard) == nullptr);
	Check("hit: goes off once", Library::Delta2::Intercepted(target) && !Library::Delta2::Intercepted(target));
	Library::Delta2::Interceptor_Hit(&guard, plainShot);
	Check("not interceptable: no hit", !Library::Delta2::Intercepted(plainShot));
	Library::Delta2::Interceptor_Hit(&guard, nearer);
	Check("a dead one: no hit", !Library::Delta2::Intercepted(nearer));
	Library::Delta2::Interceptor_Hit(&guard, target);
	delete target;
	Check("forgotten when it goes", !Library::Delta2::Intercepted(target));
	for (TypedFakeBullet * each : {far, close, plainShot, ours1, nearer}) {
		delete each;
	}
	Library::Clear();
}

} // namespace

int main()
{
	static World world;
	TestGathering(world);
	TestSpawner(world);
	TestSpawnerParticle(world);
	TestInterception(world);
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
