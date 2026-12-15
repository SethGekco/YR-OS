// Library Delta 3 (Phobos 0.3 and 0.3.0.1), batch b, first part: 0.3's
// fixes of the game's own behaviour (src/library/delta3fixes.cpp) on the
// wave 10a world: Foundation=0x0 on a TerrainType (no cells, not the
// executable's endless row); an animated terrain object without
// SpawnsTiberium= joining the logic list (ObjectClass::Unlimbo) and
// standing still half way through its animation without spreading ore
// (TerrainClass::Update); a RadarInvisible= tree off the radar
// (CellClass::GetRadarColors); the preview read from the whole map when
// the part before [Map] has no [PreviewPack] (PreviewClass::ReadPreview's
// choice by code review); a self-healing building healthy again leaving
// its damaged animations; the self-heal sign lifted by
// PixelSelectionBracketDelta=. Delta 2 keeps gamemd's ways.
#include "w12n_common.h"
#include "w15l_radartiles.h"
#include "fakes.h"
#include "building/buildingclass.h"
#include "convert/colorscheme.h"
#include "buildingtype/buildingtypeclass.h"
#include "game/game.h"
#include "graphics/shpstruct.h"
#include "ground/groundtype.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "ini/cciniclass.h"
#include "layer/logicclass.h"
#include "library/delta3.h"
#include "library/delta4.h"
#include "library/library.h"
#include "rules/rulesclass.h"
#include "terraintype/terraintypeclass.h"
#include "unittype/unittypeclass.h"
#include <cstdio>
#include <memory>

using namespace W10a;
using namespace W12n;

namespace {

bool InLogic(ObjectClass const * object)
{
	for (int i = 0; i < LogicClass::Instance.Count; ++i) {
		if (LogicClass::Instance.Items[i] == object) {
			return true;
		}
	}
	return false;
}

TerrainTypeClass & Tree(char const * id)
{
	static CellStruct oneCell[2] = {{0, 0}, {0x7FFF, 0x7FFF}};
	TerrainTypeClass * const type = new TerrainTypeClass(id); // kept
	type->FoundationData = oneCell;
	type->AllowCellContent = true;
	type->Strength = 150;
	return *type;
}

void TestTerrain(World & world)
{
	// Foundation=0x0: the end alone; the others and Delta 2 as they were.
	Library::Clear();
	Library::Select(Library::Id::Delta2);
	CellStruct * const row21 = TerrainTypeClass::Foundations[21];
	Check("Delta2: 0x0 the executable's row", Library::Delta3::Terrain_Foundation(21, row21) == row21);
	Library::Select(Library::Id::Delta3);
	CellStruct const * const none = Library::Delta3::Terrain_Foundation(21, row21);
	Check("0x0: no cells", none != row21 && none[0].X == 0x7FFF && none[0].Y == 0x7FFF);
	CellStruct * const row3 = TerrainTypeClass::Foundations[3];
	Check("2x2 kept", Library::Delta3::Terrain_Foundation(3, row3) == row3);

	// An animated tree without ore joins the logic list.
	world.Reset();
	Unsorted::CurrentFrame = 500;
	TerrainTypeClass & type = Tree("D3FTREE");
	type.IsAnimated = true;
	static SHPStruct shape{};
	shape.Frames = 8;
	type.Image = &shape;
	GroundType::Array[static_cast<int>(LandType::Clear)].Cost[1] = 1.0f;
	bool const active = Game::IsActive;
	Game::IsActive = true;
	{
		FakeTerrain tree(&type, CellStruct{0, 0});
		tree.IsAlive = true;
		Check("animated: placed", tree.ObjectClass::Unlimbo(Centre(5, 5), static_cast<DirType>(0)));
		Check("animated: in the logic list", InLogic(&tree));
		LogicClass::Instance.RemoveObject(&tree);
		World::Forget();
	}
	type.IsAnimated = false;
	{
		FakeTerrain tree(&type, CellStruct{0, 0});
		tree.IsAlive = true;
		Check("still: placed", tree.ObjectClass::Unlimbo(Centre(6, 6), static_cast<DirType>(0)));
		Check("still: not in the logic list", !InLogic(&tree));
		World::Forget();
	}
	Game::IsActive = active;

	// Half way through (frame 4 of 8): standing still, no ore.
	world.Reset();
	type.IsAnimated = true;
	FakeTerrain tree(&type, CellStruct{0, 0});
	Place(tree, Centre(5, 5));
	auto midway = [&]() {
		tree.Animation.Value = 3;
		tree.Animation.Step = 1;
		tree.Animation.Rate = 2;
		tree.Animation.Timer.StartTime = 498;
		tree.Animation.Timer.TimeLeft = 2;
		tree.TerrainClass::Update();
	};
	midway();
	int ore = 0;
	for (int dy = -1; dy <= 1; ++dy) {
		for (int dx = -1; dx <= 1; ++dx) {
			ore += world.At(5 + dx, 5 + dy).OverlayData != 0 ? 1 : 0;
		}
	}
	Check("half way: frame 0, standing still", tree.Animation.Value == 0 && tree.Animation.Rate == 0
		&& tree.Animation.Timer.TimeLeft == 0);
	Check("half way: no ore", ore == 0);
	Library::Clear();
	Library::Select(Library::Id::Delta2);
	midway();
	Check("Delta2: on to frame 4", tree.Animation.Value == 4 && tree.Animation.Rate == 2);
	World::Forget();
}

void TestRadar(World & world)
{
	world.Reset();
	W15l::RadarTiles tiles;
	CellClass & cell = world.At(3, 3);
	tiles.Give(cell, ColorStruct{50, 60, 70});
	TerrainTypeClass & type = Tree("D3FHIDE");
	TerrainTypeClass & plain = Tree("D3FPLAIN"); // RadarInvisible from gamemd's constructor
	CCINIClass ini;
	ini.WriteString("D3FHIDE", "RadarInvisible", "yes");
	FakeTerrain tree(&type, CellStruct{0, 0});
	cell.FirstObject = &tree;
	bool const active = Game::IsActive;
	Game::IsActive = true;
	auto colour = [&]() {
		ColorStruct left{1, 2, 3};
		ColorStruct right{4, 5, 6};
		cell.GetRadarColors(&left, &right);
		return left;
	};
	Library::Clear();
	Library::Select(Library::Id::Delta3);
	Library::Read_Terrain_Type(&type, &ini);
	ColorStruct seen = colour();
	Check("RadarInvisible=yes: the ground's colour", seen.R == 50 && seen.G == 60 && seen.B == 70);
	tree.Type = &plain;
	seen = colour();
	Check("not set (gamemd's constructor: RadarInvisible): the tree colour", plain.RadarInvisible
		&& seen.R == 0xC8 && seen.G == 0xC8 && seen.B == 0xA0);
	tree.Type = &type;
	ini.WriteString("D3FHIDE", "RadarInvisible", "no");
	Library::Read_Terrain_Type(&type, &ini);
	seen = colour();
	Check("RadarInvisible=no: the tree colour", seen.R == 0xC8 && seen.G == 0xC8 && seen.B == 0xA0);
	ini.WriteString("D3FHIDE", "RadarInvisible", "yes");
	Library::Read_Terrain_Type(&type, &ini);
	Library::Clear();
	Library::Select(Library::Id::Delta2);
	seen = colour();
	Check("Delta2: the tree colour", seen.R == 0xC8 && seen.G == 0xC8 && seen.B == 0xA0);
	Game::IsActive = active;
	cell.FirstObject = nullptr;
}

void TestPreview()
{
	CCINIClass head;
	head.WriteString("Preview", "Size", "0,0,3,1");
	Library::Clear();
	Library::Select(Library::Id::Delta3);
	Check("no [PreviewPack] before [Map]: the whole map", Library::Delta3::Preview_After_Map(head));
	head.WriteString("PreviewPack", "1", "AAAA");
	Check("[PreviewPack] before [Map]: that part", !Library::Delta3::Preview_After_Map(head));
	CCINIClass empty;
	Library::Clear();
	Library::Select(Library::Id::Delta2);
	Check("Delta2: that part", !Library::Delta3::Preview_After_Map(empty));
}

void TestSelfHeal(World & world)
{
	world.Reset();
	HouseTypeClass & country = *new HouseTypeClass; // kept
	auto house = std::make_unique<HouseClass>();
	house->Type = &country;
	static BuildingTypeClass type;
	type.Strength = 100;
	type.PixelSelectionBracketDelta = -6;
	FakeBuilding building;
	building.Type = &type;
	building.Owner = house.get();
	building.IsAlive = true;
	building.InLimbo = false;
	double const yellow = RulesClass::Instance->ConditionYellow;
	RulesClass::Instance->ConditionYellow = 0.5;
	Library::Clear();
	Library::Select(Library::Id::Delta3);
	building.IsDamaged = true;
	building.NeedsRedraw = false;
	building.Health = 50;
	Library::Delta3::After_Self_Heal(&building, 49);
	Check("50%: still damaged", building.IsDamaged && !building.NeedsRedraw);
	building.Health = 51;
	Library::Delta3::After_Self_Heal(&building, 50);
	Check("above ConditionYellow: undamaged, redrawn", !building.IsDamaged && building.NeedsRedraw);
	building.IsDamaged = true;
	building.NeedsRedraw = false;
	building.Health = 52;
	Library::Delta3::After_Self_Heal(&building, 51);
	Check("already above: left alone", building.IsDamaged && !building.NeedsRedraw);
	CheckIs("the sign lifted", Library::Delta3::Heal_Pip_Lift(&building), -6);
	Library::Clear();
	Library::Select(Library::Id::Delta2);
	building.Health = 51;
	Library::Delta3::After_Self_Heal(&building, 50);
	Check("Delta2: still damaged", building.IsDamaged && !building.NeedsRedraw);
	CheckIs("Delta2: the sign where it was", Library::Delta3::Heal_Pip_Lift(&building), 0);
	RulesClass::Instance->ConditionYellow = yellow;
	Library::Clear();
}

// Delta 4 (Phobos 0.4): LandTargeting= and NavalTargeting= judge a tree
// by its cell's ground, and NavalTargeting=6 a water cell too.
void TestGroundRules(World & world)
{
	world.Reset();
	TerrainTypeClass & type = Tree("D4GTREE");
	FakeTerrain tree(&type, CellStruct{0, 0});
	Place(tree, Centre(5, 5));
	world.At(5, 5).Land = LandType::Clear;
	CellClass & sea = world.At(7, 7);
	sea.Land = LandType::Water;
	UnitTypeClass & gunType = *new UnitTypeClass("D4GGUN"); // kept
	FakeUnit gun;
	gun.Type = &gunType;

	Library::Clear();
	Library::Select(Library::Id::Delta3);
	gunType.LandTargeting = 1;
	Check("delta3: LandTargeting=1 may fire at a tree", !Library::Delta4::Ground_Illegal(&gun, &tree));
	Library::Clear();
	Library::Select(Library::Id::Delta4);
	Check("delta4: LandTargeting=1 may not fire at a tree on land", Library::Delta4::Ground_Illegal(&gun, &tree));
	gunType.LandTargeting = 2;
	Check("delta4: LandTargeting=2 may", !Library::Delta4::Ground_Illegal(&gun, &tree));
	Check("delta4: LandTargeting=2 takes the secondary", Library::Delta4::Terrain_Secondary(&gun, &tree));
	gunType.LandTargeting = 0;
	Check("delta4: LandTargeting=0 the primary", !Library::Delta4::Terrain_Secondary(&gun, &tree));
	gunType.NavalTargeting = 6;
	Check("delta4: NavalTargeting=6 may not fire at water", Library::Delta4::Ground_Illegal(&gun, &sea));
	Check("delta4: nor at a tree on water", (world.At(5, 5).Land = LandType::Water, Library::Delta4::Ground_Illegal(&gun, &tree)));
	world.At(5, 5).Land = LandType::Clear;
	Check("delta4: NavalTargeting=6 may fire at land", !Library::Delta4::Ground_Illegal(&gun, &world.At(5, 5)));
	gunType.NavalTargeting = 0;
	Check("delta4: NavalTargeting=0 may fire at water", !Library::Delta4::Ground_Illegal(&gun, &sea));
	Library::Clear();
	Check("none: nothing", !Library::Delta4::Ground_Illegal(&gun, &sea));
	World::Forget();
}

// Delta 4 (Phobos 0.4): a disguise is drawn in the disguise's palette.
void TestDisguisePalette(World & world)
{
	world.Reset();
	static char tokens[4];
	int const first = ColorScheme::Array.Count;
	ColorScheme * schemes[3] = {};
	for (int i = 0; i < 3; ++i) {
		schemes[i] = new ColorScheme();
		schemes[i]->LightConvert = reinterpret_cast<LightConvertClass *>(&tokens[i]);
	}
	HouseTypeClass & country = *new HouseTypeClass("D4PLAND"); // kept
	HouseClass owner;
	owner.Type = &country;
	owner.ColorSchemeIndex = first + 1;
	HouseClass shown;
	shown.Type = &country;
	shown.ColorSchemeIndex = first + 2;
	HouseClass player;
	player.Type = &country;
	HouseClass * const savedPlayer = HouseClass::CurrentPlayer;
	HouseClass::CurrentPlayer = &player;
	UnitTypeClass & own = *new UnitTypeClass("D4PMIRAGE"); // kept
	UnitTypeClass & look = *new UnitTypeClass("D4PLOOK");  // kept
	DynamicVectorClass<ColorScheme *> palette;
	for (int i = 0; i <= first + 2; ++i) {
		palette.AddItem(schemes[0]);
	}
	FakeUnit unit;
	unit.Type = &own;
	unit.Owner = &owner;
	unit.Location = CoordStruct{7 * 256 + 128, 7 * 256 + 128, 0};
	unit.Disguised = true;
	unit.Disguise = &look;
	unit.DisguisedAsHouse = &shown;
	LightConvertClass * const plain = schemes[2]->LightConvert;
	LightConvertClass * const custom = schemes[0]->LightConvert;

	own.Palette = &palette;
	Library::Clear();
	Library::Select(Library::Id::Delta3);
	Check("delta3: the own palette, whatever the disguise", unit.GetRemapColour() == custom);
	Library::Clear();
	Library::Select(Library::Id::Delta4);
	Check("delta4: the disguise's look, the shown house's colour", unit.GetRemapColour() == plain);
	own.Palette = nullptr;
	look.Palette = &palette;
	Check("delta4: the disguise's own palette", unit.GetRemapColour() == custom);
	look.Palette = nullptr;
	Check("delta4: neither: gamemd's", unit.GetRemapColour() == plain);
	Library::Clear();

	unit.Owner = nullptr;
	unit.Type = nullptr;
	unit.Disguise = nullptr;
	unit.DisguisedAsHouse = nullptr;
	unit.Disguised = false;
	HouseClass::CurrentPlayer = savedPlayer;
	for (ColorScheme * scheme : schemes) {
		scheme->LightConvert = nullptr;
		delete scheme;
	}
	World::Forget();
}

} // namespace

int main()
{
	static World world;
	TestTerrain(world);
	TestGroundRules(world);
	TestDisguisePalette(world);
	TestRadar(world);
	TestPreview();
	TestSelfHeal(world);
	Library::Clear();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
