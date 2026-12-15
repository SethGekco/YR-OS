// BuildingClass on the map (wave 11a, BuildingClass work).
// VERIFIES 0x43F180 (BuildingClass::Mark, slot 73)
// VERIFIES 0x440580 (BuildingClass::Unlimbo, slot 54)
//
// Expected values by hand from the pseudocode and the disassembly. The
// fakes' Mark and Unlimbo stay recorders; the converted bodies are called
// by their qualified names. What the map functions do to the cells
// (MapClass::AddContentAt / RemoveContentAt, CellClass::CanThisExistHere)
// is separately verified and asked of them here.
#include "w11y_common.h"
#include "w12a_typerules.h"

#include "convert/colorscheme.h"
#include "anim/animclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "display/displayclass.h"
#include "housetype/housetypeclass.h"
#include "isotiletype/isometrictiletypeclass.h"
#include "library/library.h"
#include "overlay/overlayclass.h"
#include "overlaytype/overlaytypeclass.h"
#include "power/powerclass.h"
#include "session/sessionclass.h"
#include "smudge/smudgetypeclass.h"
#include "trigger/destroyedobjects.h"

using namespace W11y;

namespace {

World * worldPointer = nullptr;
#define world (*worldPointer)

BuildingTypeClass & FreshType()
{
	static BuildingTypeClass types[12];
	static int used = 0;
	BuildingTypeClass & type = types[used++];
	type.Strength = 100;
	return type;
}

HouseClass & TheHouse()
{
	static HouseClass house;
	return house;
}

// A building whose origin cell can be reported as taken, and which counts
// the radio calls.
class OnMap : public FakeBuilding
{
public:
	int IsCellOccupied(CellClass * destination, FacingType facing, int level, CellClass * source, bool alt) const override
	{
		++Asked;
		AskedCell = destination;
		AskedFacing = static_cast<int>(facing);
		AskedLevel = level;
		AskedSource = source;
		AskedAlt = alt;
		return Occupied;
	}
	void SendToEachLink(RadioCommand command) override
	{
		++ToldLinks;
		LastTold = command;
	}
	RadioCommand SendToFirstLink(RadioCommand command) override
	{
		++ToldFirst;
		LastTold = command;
		return RadioCommand::AnswerInvalid;
	}
	bool DiscoveredBy(HouseClass * discoverer) override
	{
		++Discoveries;
		LastDiscoverer = discoverer;
		return true;
	}
	int Discoveries = 0;
	HouseClass * LastDiscoverer = nullptr;
	mutable int Asked = 0;
	mutable CellClass * AskedCell = nullptr;
	mutable int AskedFacing = 0;
	mutable int AskedLevel = 0;
	mutable CellClass * AskedSource = nullptr;
	mutable bool AskedAlt = false;
	int Occupied = 0;
	int ToldLinks = 0;
	int ToldFirst = 0;
	RadioCommand LastTold = RadioCommand::AnswerInvalid;
	~OnMap() override { Retire(*this); } // the destructor is real (tests/fakes.h)
};

void Place(OnMap & building, BuildingTypeClass & type, int x, int y)
{
	building.Type = &type;
	building.Owner = &TheHouse();
	building.Location = CoordStruct{x * 256 + 128, y * 256 + 128, 0};
	building.InLimbo = false;
	building.IsOnMap = false;
	building.Health = 100;
}

void Test_MarkDownUp()
{
	world.Reset();
	World::Forget();
	BuildingTypeClass & type = FreshType();
	type.Shape = Foundation::_2x2;
	static CellStruct footprint[5] = {CellStruct{0, 0}, CellStruct{1, 0}, CellStruct{0, 1}, CellStruct{1, 1},
		CellStruct{0x7FFF, 0x7FFF}};
	type.FoundationData = footprint;
	type.AllowCellContent = true;
	OnMap building;
	Place(building, type, 5, 5);
	// A smudge of two cells whose left half lies on the footprint's far
	// corner: taking it off (6, 6) takes it off (7, 6) too.
	static SmudgeTypeClass smudge;
	smudge.Width = 2;
	smudge.Height = 1;
	SmudgeTypeClass * smudges[1] = {&smudge};
	LentArray<SmudgeTypeClass *> lent(SmudgeTypeClass::Array, smudges, 1);
	world.At(6, 6).SmudgeTypeIndex = 0;
	world.At(6, 6).SmudgeData = 0;
	world.At(7, 6).SmudgeTypeIndex = 0;
	world.At(7, 6).SmudgeData = 1;
	// And one whose right half lies on the origin cell.
	world.At(4, 5).SmudgeTypeIndex = 0;
	world.At(4, 5).SmudgeData = 0;
	world.At(5, 5).SmudgeTypeIndex = 0;
	world.At(5, 5).SmudgeData = 1;
	// One outside stays.
	world.At(9, 9).SmudgeTypeIndex = 0;
	// An animation to be moved to its place.
	FakeAnim anim;
	building.Anims[3] = &anim;
	type.BuildingAnim[3].Position = Point2D{10, 6};

	// Taken: false, and TechnoClass's mark is not taken back (quirk).
	building.Occupied = 1;
	Check("down: a taken cell refuses", !building.BuildingClass::Mark(MarkType::Down));
	Check("down: asked about the origin cell", building.Asked == 1 && building.AskedCell == &world.At(5, 5)
		&& building.AskedFacing == -1 && building.AskedLevel == -1 && building.AskedSource == nullptr && building.AskedAlt);
	Check("down: the object's mark is not taken back (quirk)", building.IsOnMap);
	Check("down: nothing entered the cells", world.At(5, 5).SmudgeTypeIndex == 0);
	building.IsOnMap = false;

	// Free: the building enters its four cells.
	building.Occupied = 0;
	bool const oldActive = Game::IsActive;
	Game::IsActive = true; // CellClass::GetBuilding looks only in a running game
	Check("down: placed", building.BuildingClass::Mark(MarkType::Down) && building.IsOnMap);
	Check("down: on every cell of the footprint", world.At(5, 5).GetBuilding() == &building
		&& world.At(6, 5).GetBuilding() == &building && world.At(5, 6).GetBuilding() == &building
		&& world.At(6, 6).GetBuilding() == &building && world.At(7, 5).GetBuilding() == nullptr);
	CoordStruct const centre{5 * 256 + 128, 5 * 256 + 128, 0};
	Check("down: at the origin cell's centre on the ground", building.Location.X == centre.X
		&& building.Location.Y == centre.Y && building.Location.Z == MapClass::Instance.GetZPos(centre));
	CoordStruct offset;
	world.Tactical.PixelToCoords(&offset, type.BuildingAnim[3].Position);
	CoordStruct render;
	building.GetRenderCoords(&render);
	Check("down: the animation moved to its place", Same(anim.Location,
		CoordStruct{render.X + offset.X, render.Y + offset.Y, render.Z + offset.Z}));
	Check("down: smudges under the footprint go whole", world.At(6, 6).SmudgeTypeIndex == -1
		&& world.At(7, 6).SmudgeTypeIndex == -1 && world.At(5, 5).SmudgeTypeIndex == -1
		&& world.At(4, 5).SmudgeTypeIndex == -1);
	Check("down: a smudge elsewhere stays", world.At(9, 9).SmudgeTypeIndex == 0);
	Check("down: the footprint and the ring around it are redrawn", World::RadarHas(4, 4) && World::RadarHas(7, 7)
		&& World::RadarHas(5, 5) && World::RadarHas(7, 4) && !World::RadarHas(8, 8) && !World::RadarHas(3, 3));

	// Up: off the cells again.
	Check("up: taken off", building.BuildingClass::Mark(MarkType::Up) && !building.IsOnMap);
	Check("up: no cell holds it", world.At(5, 5).GetBuilding() == nullptr && world.At(6, 6).GetBuilding() == nullptr);
	Check("up: a second time is refused", !building.BuildingClass::Mark(MarkType::Up));

	// ChangeRedraw places without asking whether the cell is free.
	building.Occupied = 1;
	int const asked = building.Asked;
	Check("change-redraw: placed without asking", building.BuildingClass::Mark(MarkType::ChangeRedraw) && building.IsOnMap
		&& building.Asked == asked && world.At(6, 6).GetBuilding() == &building);
	building.BuildingClass::Mark(MarkType::Up);
	// In limbo nothing happens.
	building.InLimbo = true;
	Check("mark: in limbo, refused", !building.BuildingClass::Mark(MarkType::Down) && !building.IsOnMap);
	building.InLimbo = false;
	// The marks beyond ChangeRedraw only pass TechnoClass's body.
	Check("mark: OverlapDown answers TechnoClass's", building.BuildingClass::Mark(MarkType::OverlapDown)
		== false);
	building.Anims[3] = nullptr;
	world.At(9, 9).SmudgeTypeIndex = -1;
	Game::IsActive = oldActive;
	world.Reset();
	World::Forget();
}

void Test_MarkWallAndTile()
{
	world.Reset();
	int const destroyed = DestroyedObjects.Count;
	// A wall: its overlay is made on the origin cell and the building
	// goes.
	BuildingTypeClass & wallType = FreshType();
	wallType.Wall = true;
	static OverlayTypeClass overlayType;
	wallType.ToOverlay = &overlayType;
	static HouseTypeClass country;
	country.ArrayIndex = 3;
	TheHouse().Type = &country;
	{
		OnMap wall;
		Place(wall, wallType, 5, 5);
		int const overlays = OverlayClass::Array.Count;
		Check("wall: answers true", wall.BuildingClass::Mark(MarkType::Down));
		Check("wall: an overlay object is made", OverlayClass::Array.Count == overlays + 1);
		if (OverlayClass::Array.Count == overlays + 1) {
			OverlayClass * const made = OverlayClass::Array.Items[overlays];
			Check("wall: of the type's ToOverlay", made->Type == &overlayType);
			--OverlayClass::Array.Count;
			delete made;
		}
		Check("wall: the links are told and the building goes", wall.ToldLinks == 1
			&& wall.LastTold == RadioCommand::NotifyUnlink && wall.UnInits == 1 && wall.Asked == 0);
	}
	// A type that turns into ground: a taken origin cell takes the mark
	// back.
	BuildingTypeClass & tileType = FreshType();
	static IsometricTileTypeClass tile;
	tile.ArrayIndex = 77;
	tileType.ToTile = &tile;
	HouseClass * const oldPlayer = HouseClass::CurrentPlayer;
	HouseClass::CurrentPlayer = nullptr;
	{
		OnMap pad;
		Place(pad, tileType, 5, 5);
		pad.Occupied = 1;
		Check("tile: a taken cell refuses and takes the mark back", !pad.BuildingClass::Mark(MarkType::Down) && !pad.IsOnMap
			&& pad.UnInits == 0);
		// Free: every cell that could hold the building, shows another
		// tile and is no road counts; with one such cell the building
		// goes, with none the mark is taken back.
		pad.Occupied = 0;
		CellClass & cell = world.At(5, 5);
		bool const fits = cell.CanThisExistHere(tileType.SpeedType, &tileType, &TheHouse())
			&& cell.IsoTileTypeIndex != 77 && cell.Land != LandType::Road;
		bool const answer = pad.BuildingClass::Mark(MarkType::Down);
		Check("tile: placed exactly when the cell takes the tile", answer == fits);
		Check("tile: the building goes when placed, the mark is taken back when not", fits
			? (pad.UnInits == 1 && pad.ToldLinks == 1 && pad.IsOnMap) : (pad.UnInits == 0 && !pad.IsOnMap));
		if (!fits) {
			std::printf("note: the test cell cannot hold the building; the placed branch of the tile path is not pinned\n");
		}
		// A cell that shows the tile already takes none.
		OnMap again;
		Place(again, tileType, 5, 5);
		cell.IsoTileTypeIndex = 77;
		Check("tile: a cell that shows the tile already", !again.BuildingClass::Mark(MarkType::Down) && !again.IsOnMap
			&& again.UnInits == 0);
		cell.IsoTileTypeIndex = 0xFFFF;
		OnMap road;
		Place(road, tileType, 5, 5);
		cell.Land = LandType::Road;
		Check("tile: a road cell takes none", !road.BuildingClass::Mark(MarkType::Down) && !road.IsOnMap);
		cell.Land = LandType::Clear;
	}
	HouseClass::CurrentPlayer = oldPlayer;
	TheHouse().Type = nullptr;
	DestroyedObjects.Count = destroyed;
	world.Reset();
	World::Forget();
}

void Test_MarkChange()
{
	world.Reset();
	BuildingTypeClass & type = FreshType();
	OnMap building;
	Place(building, type, 5, 5);
	building.IsOnMap = true;
	building.NeedsRedraw = false;
	world.At(5, 5).Intensity_Normal = 700;
	FakeAnim one;
	FakeAnim two;
	building.Anims[1] = &one;
	building.Anims[19] = &two;
	building.Translucency = 6;
	Check("change: answers true", building.BuildingClass::Mark(MarkType::Change));
	CheckIs("change: the cell's light is noted", building.LightDrawn, 700);
	Check("change: the animations take the translucency", one.TranslucencyLevel == 6 && two.TranslucencyLevel == 6);
	// While it flashes the light is the flashing one.
	building.NeedsRedraw = false;
	building.Flashing.DurationRemaining = 2;
	building.BuildingClass::Mark(MarkType::Change);
	CheckIs("change: the flashing light", building.LightDrawn, 1200);
	building.Flashing.DurationRemaining = 0;
	// Under the iron curtain the light is tinted.
	building.NeedsRedraw = false;
	building.IronCurtainTimer.StartTime = Unsorted::CurrentFrame;
	building.IronCurtainTimer.TimeLeft = 50;
	Check("change: the building is under the curtain", building.IsIronCurtained());
	building.BuildingClass::Mark(MarkType::Change);
	CheckIs("change: the tinted light", building.LightDrawn, static_cast<short>(building.GetEffectTintIntensity(700)));
	building.IronCurtainTimer.TimeLeft = 0;
	// Already flagged for a redraw: TechnoClass's body refuses.
	building.NeedsRedraw = true;
	building.LightDrawn = 1;
	Check("change: already flagged, refused", !building.BuildingClass::Mark(MarkType::Change) && building.LightDrawn == 1);
	building.Anims[1] = nullptr;
	building.Anims[19] = nullptr;
	world.Reset();
	World::Forget();
}

void Test_UnlimboUpgradeAndWall()
{
	world.Reset();
	int const destroyed = DestroyedObjects.Count;
	bool const oldActive = Game::IsActive;
	Game::IsActive = true;
	HouseClass & house = TheHouse();
	CoordStruct const where{5 * 256 + 128, 5 * 256 + 128, 0};

	// The building to be upgraded stands on the cell.
	BuildingTypeClass & targetType = FreshType();
	std::strcpy(targetType.ID, "GAPOWR");
	targetType.Upgrades = 2;
	OnMap target;
	Place(target, targetType, 5, 5);
	target.NextObject = world.At(5, 5).FirstObject;
	world.At(5, 5).FirstObject = &target;
	Check("upgrade: the display finds the building on the cell",
		DisplayClass::Instance.GetObjectAt(CellStruct{5, 5}, CoordStruct{0, 0, 0}) == &target);

	BuildingTypeClass & upgradeType = FreshType();
	std::strcpy(upgradeType.PowersUpBuilding, "gapowr");
	std::strcpy(upgradeType.ImageFile, "GAPLUG");
	upgradeType.PowersUpToLevel = 1;
	{
		// Another house's building is not upgraded.
		OnMap upgrade;
		Place(upgrade, upgradeType, 5, 5);
		upgrade.InLimbo = true;
		upgrade.Owner = reinterpret_cast<HouseClass *>(0x1000);
		Check("upgrade: another house's building", !upgrade.BuildingClass::Unlimbo(where, DirType::North)
			&& target.UpgradeLevel == 0 && upgrade.UnInits == 0);
		upgrade.Owner = &house;
		// Nor one of another name.
		std::strcpy(upgradeType.PowersUpBuilding, "OTHER");
		Check("upgrade: a building of another name", !upgrade.BuildingClass::Unlimbo(where, DirType::North)
			&& target.UpgradeLevel == 0);
		std::strcpy(upgradeType.PowersUpBuilding, "gapowr");
		// A level outside 1..3 (and not -1) fits nowhere.
		upgradeType.PowersUpToLevel = 0;
		Check("upgrade: level 0", !upgrade.BuildingClass::Unlimbo(where, DirType::North));
		upgradeType.PowersUpToLevel = 4;
		Check("upgrade: level 4", !upgrade.BuildingClass::Unlimbo(where, DirType::North) && target.UpgradeLevel == 0);
		// No building on the cell.
		CoordStruct const empty{8 * 256 + 128, 8 * 256 + 128, 0};
		upgradeType.PowersUpToLevel = 1;
		Check("upgrade: nothing to upgrade there", !upgrade.BuildingClass::Unlimbo(empty, DirType::North));

		// It fits: the target takes the upgrade, the upgrade object goes.
		house.RecheckPower = false;
		house.RecheckRadar = false;
		house.RecheckTechTree = false;
		Check("upgrade: applied", upgrade.BuildingClass::Unlimbo(where, DirType::North));
		Check("upgrade: the target gained the level and notes the type", target.UpgradeLevel == 1
			&& target.Upgrades[0] == &upgradeType && target.Upgrades[1] == nullptr);
		Check("upgrade: the target's animation name is the upgrade's image",
			std::strcmp(targetType.BuildingAnim[0].Anim, "GAPLUG") == 0);
		Check("upgrade: the owner rechecks", house.RecheckPower && house.RecheckRadar && house.RecheckTechTree);
		Check("upgrade: the upgrade object goes", upgrade.UnInits == 1 && upgrade.InLimbo);
	}
	{
		// A numbered level only goes into an untouched building; -1 takes
		// the next free level.
		OnMap second;
		Place(second, upgradeType, 5, 5);
		second.InLimbo = true;
		Check("upgrade: a numbered level needs an untouched building", !second.BuildingClass::Unlimbo(where, DirType::North)
			&& target.UpgradeLevel == 1);
		upgradeType.PowersUpToLevel = -1;
		Check("upgrade: -1 takes the next free level", second.BuildingClass::Unlimbo(where, DirType::North)
			&& target.UpgradeLevel == 2 && target.Upgrades[1] == &upgradeType && second.UnInits == 1);
		OnMap third;
		Place(third, upgradeType, 5, 5);
		third.InLimbo = true;
		Check("upgrade: no level left", !third.BuildingClass::Unlimbo(where, DirType::North) && target.UpgradeLevel == 2);
	}
	// PowersUpToLevel=2 on an untouched building: gamemd names the first
	// level's animation; Library Delta 4 (Phobos 0.4) the second's, when
	// the building takes two upgrades.
	for (int const run : {0, 1, 2}) {
		Library::Clear();
		if (run != 0) {
			Library::Select(Library::Id::Delta4);
		}
		targetType.Upgrades = run == 2 ? 1 : 2;
		target.UpgradeLevel = 0;
		target.Upgrades[0] = target.Upgrades[1] = target.Upgrades[2] = nullptr;
		for (int i = 0; i < 3; ++i) {
			targetType.BuildingAnim[i].Anim[0] = '\0';
		}
		upgradeType.PowersUpToLevel = 2;
		OnMap fourth;
		Place(fourth, upgradeType, 5, 5);
		fourth.InLimbo = true;
		bool const applied = fourth.BuildingClass::Unlimbo(where, DirType::North);
		bool const first = std::strcmp(targetType.BuildingAnim[0].Anim, "GAPLUG") == 0;
		bool const second = std::strcmp(targetType.BuildingAnim[1].Anim, "GAPLUG") == 0;
		if (run == 0) {
			Check("upgrade level 2: gamemd names the first level's animation", applied && first && !second);
		} else if (run == 1) {
			Check("delta4 upgrade level 2: the second level's animation", applied && !first && second
				&& target.UpgradeLevel == 2);
		} else {
			Check("delta4 upgrade level 2, one upgrade taken: the first's, as gamemd", applied && first && !second);
		}
	}
	Library::Clear();
	targetType.Upgrades = 2;
	world.At(5, 5).FirstObject = nullptr;
	target.NextObject = nullptr;

	// A wall whose cell is taken, or whose overlay cannot be made, is not
	// placed.
	BuildingTypeClass & wallType = FreshType();
	wallType.Wall = true;
	static OverlayTypeClass overlayType;
	wallType.ToOverlay = &overlayType;
	{
		OnMap wall;
		Place(wall, wallType, 5, 5);
		wall.InLimbo = true;
		wall.Occupied = 1;
		Check("wall: a taken cell", !wall.BuildingClass::Unlimbo(where, DirType::North) && wall.UnInits == 0
			&& wall.ToldFirst == 0);
		wall.Occupied = 0;
		if (overlayType.CreateObject(&house) == nullptr) {
			Check("wall: no overlay object, not placed", !wall.BuildingClass::Unlimbo(where, DirType::North)
				&& wall.UnInits == 0 && world.At(5, 5).WallOwnerIndex == -1);
			std::printf("note: OverlayTypeClass::CreateObject makes nothing yet; the placed wall of Unlimbo is not pinned\n");
		}
	}

	// A fence section takes its dark frame by the facing before
	// TechnoClass's body (which refuses here: the building is not in
	// limbo).
	BuildingTypeClass & fenceType = FreshType();
	fenceType.LaserFence = true;
	{
		OnMap fence;
		Place(fence, fenceType, 6, 6);
		CoordStruct const there{6 * 256 + 128, 6 * 256 + 128, 0};
		fence.LaserFenceFrame = 99;
		bool const placed = fence.BuildingClass::Unlimbo(there, static_cast<DirType>(0x40));
		CheckIs("fence: facing east, frame 8", fence.LaserFenceFrame, 8);
		fence.LaserFenceFrame = 99;
		fence.BuildingClass::Unlimbo(there, static_cast<DirType>(0));
		CheckIs("fence: facing north, frame 12", fence.LaserFenceFrame, 12);
		fence.BuildingClass::Unlimbo(there, static_cast<DirType>(0x80));
		CheckIs("fence: facing south, frame 12", fence.LaserFenceFrame, 12);
		fence.BuildingClass::Unlimbo(there, static_cast<DirType>(0xC0));
		CheckIs("fence: facing west, frame 8", fence.LaserFenceFrame, 8);
		Check("fence: TechnoClass's body refuses an object that is not in limbo", !placed);
	}
	// A post replaces the owner's fence section on its cell.
	BuildingTypeClass & postType = FreshType();
	postType.LaserFencePost = true;
	{
		OnMap section;
		Place(section, fenceType, 7, 7);
		section.NextObject = world.At(7, 7).FirstObject;
		world.At(7, 7).FirstObject = &section;
		OnMap post;
		Place(post, postType, 7, 7);
		post.LaserFenceFrame = 5;
		CoordStruct const there{7 * 256 + 128, 7 * 256 + 128, 0};
		post.Occupied = 1;
		post.BuildingClass::Unlimbo(there, DirType::North);
		Check("post: a taken cell leaves the section", section.UnInits == 0 && post.LaserFenceFrame == 5);
		post.Occupied = 0;
		section.Owner = reinterpret_cast<HouseClass *>(0x1000);
		post.BuildingClass::Unlimbo(there, DirType::North);
		Check("post: another house's section stays", section.UnInits == 0 && post.LaserFenceFrame == 0);
		section.Owner = &house;
		post.BuildingClass::Unlimbo(there, DirType::North);
		Check("post: the owner's section goes", section.UnInits == 1);
		world.At(7, 7).FirstObject = nullptr;
		section.NextObject = nullptr;
	}
	Game::IsActive = oldActive;
	DestroyedObjects.Count = destroyed;
	world.Reset();
	World::Forget();
}

void Test_UnlimboPlaced()
{
	world.Reset();
	World::Forget();
	bool const oldActive = Game::IsActive;
	int const oldMode = SessionClass::Instance.GameMode;
	HouseClass * const oldPlayer = HouseClass::CurrentPlayer;
	Game::IsActive = true;
	SessionClass::Instance.GameMode = 0;
	HouseClass::CurrentPlayer = nullptr;
	HouseClass & house = TheHouse();
	static HouseTypeClass country;
	house.Type = &country;
	BuildingTypeClass & type = FreshType();
	type.ArrayIndex = 0;
	type.Shape = Foundation::_2x2;
	static CellStruct footprint[5] = {CellStruct{0, 0}, CellStruct{1, 0}, CellStruct{0, 1}, CellStruct{1, 1},
		CellStruct{0x7FFF, 0x7FFF}};
	type.FoundationData = footprint;
	type.AllowCellContent = true;
	type.SecretLab = true;
	type.FactoryPlant = true;
	BuildingTypeClass * types[1] = {&type};
	LentArray<BuildingTypeClass *> lentTypes(BuildingTypeClass::Array, types, 1);
	// MarkBaseSpacing (0x455F10) is converted (wave 11b): its effect on the
	// cells and the owner's base is checked instead of a handler.
	int const oldSpacing = RulesClass::Instance->AIBaseSpacing;
	RulesClass::Instance->AIBaseSpacing = 0;
	int const rimBefore = house.Base.Cells_24.Count;
	int const baseArea[4] = {house.Base.BaseAreaX, house.Base.BaseAreaY, house.Base.BaseAreaWidth, house.Base.BaseAreaHeight};
	{
		OnMap building;
		Place(building, type, 5, 5);
		building.InLimbo = true;
		building.IsPrimaryFactory = true;
		building.unknown_544 = 7;
		building.UnlimboResult = true;
		house.RecheckTechTree = false;
		int const before = house.Buildings.Count;
		int const labs = house.SecretLabs.Count;
		int const plants = house.FactoryPlants.Count;
		unsigned char const ring = world.At(4, 4).BlockedNeighbours;
		unsigned char const inside = world.At(6, 6).BlockedNeighbours;
		unsigned char const outside = world.At(8, 8).BlockedNeighbours;
		CoordStruct const where{5 * 256 + 128, 5 * 256 + 128, 0};
		bool const placed = building.BuildingClass::Unlimbo(where, DirType::North);
		Check("placed: TechnoClass's body put it on the map", placed && !building.InLimbo);
		if (placed) {
			unsigned const bit = 1u << (static_cast<unsigned>(house.ArrayIndex) & 0x1F);
			Check("placed: the base spacing is marked (with the rim)",
				(world.At(5, 5).BaseSpacerOfHouses & bit) != 0 && (world.At(6, 6).BaseSpacerOfHouses & bit) != 0
				&& (world.At(7, 7).BaseSpacerOfHouses & bit) == 0 && house.Base.Cells_24.Count == rimBefore + 4);
			Check("placed: the cells around count one more blocking neighbour",
				world.At(4, 4).BlockedNeighbours == ring + 1 && world.At(6, 6).BlockedNeighbours == inside + 1
				&& world.At(7, 7).BlockedNeighbours == 1 && world.At(8, 8).BlockedNeighbours == outside);
			Check("placed: the owner rechecks its tech tree", house.RecheckTechTree);
			Check("placed: the odd word is cleared, no primary factory", building.unknown_544 == 0
				&& !building.IsPrimaryFactory);
			Check("placed: in the owner's lists", house.Buildings.Count == before + 1
				&& house.Buildings.Items[before] == &building && house.SecretLabs.Count == labs + 1
				&& house.FactoryPlants.Count == plants + 1);
			// A campaign game, the cell not yet seen: only the owner (no
			// human's house) finds its own building.
			Check("placed: a computer player's building is found by its owner", !house.IsControlledByHuman()
				&& building.Discoveries == 1 && building.LastDiscoverer == &house);
			house.Buildings.RemoveItem(before);
			house.SecretLabs.RemoveItem(labs);
			house.FactoryPlants.RemoveItem(plants);
			Game::IsActive = false; // the fake's Limbo is a stub: the map is reset below
		}
	}
	house.Base.Cells_24.Count = rimBefore;
	house.Base.BaseAreaX = baseArea[0];
	house.Base.BaseAreaY = baseArea[1];
	house.Base.BaseAreaWidth = baseArea[2];
	house.Base.BaseAreaHeight = baseArea[3];
	RulesClass::Instance->AIBaseSpacing = oldSpacing;
	house.Type = nullptr;
	Game::IsActive = oldActive;
	SessionClass::Instance.GameMode = oldMode;
	HouseClass::CurrentPlayer = oldPlayer;
	world.Reset();
	World::Forget();
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	static World theWorld;
	worldPointer = &theWorld;
	// ColorScheme::Array[0], a scheme without a light convert: what
	// TechnoClass::GetRemapColour (0x705D70, wave 12b) answers for an owner
	// of colour 0 is null, as before.
	new ColorScheme();
	Test_MarkDownUp();
	Test_MarkWallAndTile();
	Test_MarkChange();
	Test_UnlimboUpgradeAndWall();
	Test_UnlimboPlaced();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
