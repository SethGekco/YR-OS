// Library Delta 3 (Phobos 0.3), batch d-7a: terrain objects and ore
// (delta3terrain.cpp), on the wave 10a world. IsPassable= through
// TerrainClass's occupation bits and CellClass::RecalcPassability;
// CanBeBuiltOn= through CellClass::CanThisExistHere and the clearing as a
// building arrives; MinimapColor= of TerrainTypes and Tiberiums through
// CellClass::GetRadarColors. The hooks in TerrainClass::ReceiveDamage
// (DestroyAnim=, DestroySound=), UnitClass::IsCellOccupied,
// TechnoClass::MouseOverObject, BuildingTypeClass::FlushForPlacement and
// BuildingClass::Unlimbo are checked by the code review.

#include "w10a_world.h"
#include "fakes.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "ini/cciniclass.h"
#include "library/delta3.h"
#include "library/library.h"
#include "overlaytype/overlaytypeclass.h"
#include "runtime/structures.h"
#include "terrain/terrainclass.h"
#include "terraintype/terraintypeclass.h"
#include "types/tiberiumclass.h"

#include <cstdio>
#include <cstring>
#include <initializer_list>

using namespace W10a;

namespace {

// A terrain object whose going is noted.
struct Tree : TerrainClass
{
	void UnInit() override
	{
		Gone = true;
		IsAlive = false;
	}
	bool Gone = false;
};

void Read(std::initializer_list<Library::Id> ids, CCINIClass & ini, std::initializer_list<TerrainTypeClass *> types)
{
	Library::Clear();
	for (Library::Id id : ids) {
		Library::Select(id);
	}
	for (TerrainTypeClass * type : types) {
		Library::Read_Terrain_Type(type, &ini);
	}
}

void Stand(CellClass & cell, ObjectClass * object)
{
	cell.FirstObject = object;
	if (object != nullptr) {
		object->NextObject = nullptr;
		object->Location = CoordStruct{cell.MapCoords.X * 256 + 128, cell.MapCoords.Y * 256 + 128, 0};
	}
}

void TestTerrain(World & world)
{
	world.Reset();
	bool const wasActive = Game::IsActive;
	Game::IsActive = true; // CellClass's object lookups
	TerrainTypeClass & reedType = *new TerrainTypeClass("D3TREEDS"); // kept
	TerrainTypeClass & shrubType = *new TerrainTypeClass("D3TSHRUB"); // kept
	TerrainTypeClass & oakType = *new TerrainTypeClass("D3TOAK");     // kept
	for (TerrainTypeClass * type : {&reedType, &shrubType, &oakType}) {
		type->TemperateOccupationBits = 7;
	}
	CCINIClass ini;
	ini.WriteString("D3TREEDS", "IsPassable", "yes");
	ini.WriteString("D3TREEDS", "MinimapColor", "10,20,30");
	ini.WriteString("D3TSHRUB", "CanBeBuiltOn", "yes");
	auto const types = {&reedType, &shrubType, &oakType};
	Tree reeds;
	reeds.Type = &reedType;
	Tree shrub;
	shrub.Type = &shrubType;
	Tree oak;
	oak.Type = &oakType;
	for (Tree * tree : {&reeds, &shrub, &oak}) {
		tree->IsAlive = true;
	}
	CellClass & cell = world.At(5, 5);
	CoordStruct const centre{5 * 256 + 128, 5 * 256 + 128, 0};

	Read({Library::Id::Delta2}, ini, types);
	Check("Delta2: not passable", !Library::Delta3::Passable_Terrain(&reeds));
	cell.OccupationFlags = 0;
	reeds.MarkAllOccupationBits(centre);
	CheckIs("Delta2: gamemd's bits", static_cast<int>(cell.OccupationFlags & 0x1C), 0x1C);
	reeds.UnmarkAllOccupationBits(centre);

	Read({Library::Id::Delta3}, ini, types);
	Check("IsPassable=", Library::Delta3::Passable_Terrain(&reeds) && !Library::Delta3::Passable_Terrain(&oak));
	Check("CanBeBuiltOn=", Library::Delta3::Buildable_Terrain(&shrub) && !Library::Delta3::Buildable_Terrain(&oak));
	cell.OccupationFlags = 0;
	reeds.MarkAllOccupationBits(centre);
	CheckIs("a passable one takes no bits", static_cast<int>(cell.OccupationFlags), 0);
	oak.MarkAllOccupationBits(centre);
	CheckIs("another its own", static_cast<int>(cell.OccupationFlags & 0x1C), 0x1C);
	reeds.UnmarkAllOccupationBits(centre);
	CheckIs("the passable one frees none", static_cast<int>(cell.OccupationFlags & 0x1C), 0x1C);
	oak.UnmarkAllOccupationBits(centre);
	CheckIs("the other its own", static_cast<int>(cell.OccupationFlags), 0);

	// Passability.
	Stand(cell, &reeds);
	cell.RecalcPassability();
	CheckIs("passable: the ground's", static_cast<int>(cell.Passability), 0);
	Stand(cell, &oak);
	cell.RecalcPassability();
	CheckIs("a full tree: blocked (2)", static_cast<int>(cell.Passability), 2);

	// The minimap.
	ColorStruct left{};
	ColorStruct right{};
	Stand(cell, &reeds);
	cell.GetRadarColors(&left, &right);
	Check("MinimapColor= (gamemd's RadarInvisible from the constructor not counted)", left.R == 10 && left.G == 20 && left.B == 30 && right.B == 30);
	Stand(cell, &oak);
	cell.GetRadarColors(&left, &right);
	Check("without: the tree colour", left.R == 0xC8 && left.G == 0xC8 && left.B == 0xA0);

	// Building over it.
	Stand(cell, &shrub);
	cell.OccupationFlags = 0x1C;
	CheckIs("the buildable one's bits", static_cast<int>(Library::Delta3::Buildable_Bits(&cell)), 0x1C);
	HouseTypeClass & land = *new HouseTypeClass("D3TLAND"); // kept
	HouseClass & house = *new HouseClass; // kept
	house.Type = &land;
	BuildingTypeClass & hut = *new BuildingTypeClass("D3THUT"); // kept
	hut.Strength = 100;
	static CellStruct one[] = {{0, 0}, {0x7FFF, 0x7FFF}};
	hut.FoundationData = one;
	Check("a building may be placed over it", cell.CanThisExistHere(2, &hut, &house));
	Stand(cell, &oak);
	CheckIs("not over another's bits", static_cast<int>(Library::Delta3::Buildable_Bits(&cell)), 0);
	Check("nor over another", !cell.CanThisExistHere(2, &hut, &house));
	Stand(cell, nullptr);
	cell.OccupationFlags = 0;
	Check("an empty cell takes it", cell.CanThisExistHere(2, &hut, &house));
	Read({Library::Id::Delta2}, ini, types);
	Stand(cell, &shrub);
	cell.OccupationFlags = 0x1C;
	Check("Delta2: not over a tree", !cell.CanThisExistHere(2, &hut, &house));
	Read({Library::Id::Delta3}, ini, types);
	FakeBuilding & building = *new FakeBuilding; // kept
	building.Type = &hut;
	building.Owner = &house;
	Stand(cell, &shrub);
	Library::Delta3::Clear_Buildable_Terrain(&building, centre);
	Check("it goes as the building arrives", shrub.Gone);
	Stand(cell, &oak);
	Library::Delta3::Clear_Buildable_Terrain(&building, centre);
	Check("another stays", !oak.Gone);

	// Delta 6 (Phobos 0.5): the [General] defaults for a type without the
	// keys, Tibtree.* for a SpawnsTiberium= one, Terrain.* for the others.
	{
		TerrainTypeClass & treeType = *new TerrainTypeClass("D6TTREE"); // kept
		treeType.SpawnsTiberium = true;
		treeType.TemperateOccupationBits = 7;
		Tree tree;
		tree.Type = &treeType;
		tree.IsAlive = true;
		CCINIClass rules;
		rules.WriteString("General", "Tibtree.IsPassable", "yes");
		rules.WriteString("General", "Terrain.CanBeBuiltOn", "yes");
		rules.WriteString("D3TSHRUB", "CanBeBuiltOn", "no");
		rules.WriteString("D3TREEDS", "IsPassable", "no");
		auto defaults = [&](Library::Id id) {
			Read({id}, rules, {&reedType, &shrubType, &oakType, &treeType});
			Library::Read_General(&rules);
		};
		defaults(Library::Id::Delta5);
		Check("delta5 [General] defaults: the tree not passable, the oak not built on",
			!Library::Delta3::Passable_Terrain(&tree) && !Library::Delta3::Buildable_Terrain(&oak));
		defaults(Library::Id::Delta6);
		Check("delta6 Tibtree.IsPassable=yes: the tree passable", Library::Delta3::Passable_Terrain(&tree));
		Check("delta6 Terrain.IsPassable= (no): the oak not", !Library::Delta3::Passable_Terrain(&oak));
		Check("delta6 Terrain.CanBeBuiltOn=yes: the oak built on", Library::Delta3::Buildable_Terrain(&oak));
		Check("delta6 Tibtree.CanBeBuiltOn= (no): the tree not", !Library::Delta3::Buildable_Terrain(&tree));
		Check("delta6 a type's own no over the defaults", !Library::Delta3::Buildable_Terrain(&shrub)
			&& !Library::Delta3::Passable_Terrain(&reeds));
		Stand(cell, &oak);
		cell.OccupationFlags = 0x1C;
		CheckIs("delta6 the oak's bits may be built over", static_cast<int>(Library::Delta3::Buildable_Bits(&cell)), 0x1C);
		Library::Delta3::Clear_Buildable_Terrain(&building, centre);
		Check("delta6 the oak goes as the building arrives", oak.Gone);
		cell.OccupationFlags = 0;
		Stand(cell, &tree);
		tree.MarkAllOccupationBits(centre);
		CheckIs("delta6 the passable tree takes no bits", static_cast<int>(cell.OccupationFlags), 0);
		tree.Type = nullptr;
	}

	Stand(cell, nullptr);
	cell.OccupationFlags = 0;
	Library::Clear();
	for (Tree * tree : {&reeds, &shrub, &oak}) {
		tree->Type = nullptr;
	}
	Game::IsActive = wasActive;
}

struct Ores
{
	OverlayTypeClass Types[3];
	TiberiumClass Ore;
	TiberiumClass Gems;
	TiberiumClass * Items[2] = {&Ore, &Gems};

	Ores()
	{
		for (int i = 0; i < 3; ++i) {
			Types[i].ArrayIndex = i;
			Types[i].Tiberium = i != 0;
			OverlayTypeClass::Array.AddItem(&Types[i]);
		}
		std::strcpy(Ore.ID, "D3TORE");
		std::strcpy(Gems.ID, "D3TGEMS");
		Ore.ArrayIndex = 0;
		Ore.Image = &Types[1];
		Ore.NumImages = 1;
		Gems.ArrayIndex = 1;
		Gems.Image = &Types[2];
		Gems.NumImages = 1;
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

void TestOre(World & world)
{
	world.Reset();
	Ores ores;
	CCINIClass ini;
	ini.WriteString("D3TORE", "MinimapColor", "200,100,50");
	CellClass & cell = world.At(5, 5);

	Library::Clear();
	Library::Select(Library::Id::Delta3);
	Library::Delta3::Read_Ore_Keys(&ores.Ore, &ini);
	Library::Delta3::Read_Ore_Keys(&ores.Gems, &ini);
	ColorStruct left{};
	ColorStruct right{};
	cell.OverlayTypeIndex = 1;
	cell.GetRadarColors(&left, &right);
	Check("the ore's MinimapColor=", left.R == 200 && left.G == 100 && left.B == 50 && right.R == 200);
	cell.OverlayTypeIndex = 2;
	cell.GetRadarColors(&left, &right);
	Check("without: gamemd's ore colour", left.R == 0xAA && left.G == 0xAA && left.B == 0x82);

	Library::Clear();
	Library::Select(Library::Id::Delta2);
	Library::Delta3::Read_Ore_Keys(&ores.Ore, &ini);
	cell.OverlayTypeIndex = 1;
	cell.GetRadarColors(&left, &right);
	Check("Delta2: gamemd's ore colour", left.R == 0xAA && left.B == 0x82);

	cell.OverlayTypeIndex = -1;
	Library::Clear();
}

} // namespace

int main()
{
	static World world;
	TestTerrain(world);
	TestOre(world);
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
