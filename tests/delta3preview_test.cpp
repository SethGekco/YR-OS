// Library Delta 3 (Phobos 0.3), batch d-8b: the placement preview
// (Preview_Of: shape, frame, palette, translucency and place for the
// building being placed), the grid's translucency and the observers' PCX
// loading screen (src/library/delta3preview.cpp). The drawing hooks
// (TacticalClass::DrawPlacement, CellClass::DrawPlacement,
// LoadProgressManager::Draw) are checked by the code review.

#include "w12n_common.h"
#include "fakes.h"

#include "buildingtype/buildingtypeclass.h"
#include "convert/colorscheme.h"
#include "display/displayclass.h"
#include "file/filesystem.h"
#include "graphics/shpstruct.h"
#include "house/houseclass.h"
#include "ini/cciniclass.h"
#include "library/delta3.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "tactical/tacticalclass.h"

#include <cstdio>
#include <cstring>

using namespace W12n;

namespace {

int paletteStandIn = 0;
int unitsStandIn = 0;
LightConvertClass * const Palette = reinterpret_cast<LightConvertClass *>(&paletteStandIn);
ConvertClass * const Drawer = reinterpret_cast<ConvertClass *>(&paletteStandIn);
ConvertClass * const Units = reinterpret_cast<ConvertClass *>(&unitsStandIn);

void Choose(Library::Id id, CCINIClass & rules)
{
	Library::Clear();
	Library::Select(id);
	CCINIClass * const saved = CCINIClass::INI_Rules;
	CCINIClass::INI_Rules = &rules;
	Library::Delta3::Read_Preview_Rules(&rules);
	CCINIClass::INI_Rules = saved;
}

void TestPreview()
{
	ColorScheme * const scheme = new ColorScheme(); // kept
	scheme->LightConvert = Palette;
	HouseClass & house = *new HouseClass; // kept
	house.ColorSchemeIndex = scheme->ArrayIndex - 1;
	BuildingTypeClass & yard = *new BuildingTypeClass("D3PVYARD"); // kept
	static SHPStruct buildup{};
	buildup.Frames = 10;
	static SHPStruct image{};
	image.Frames = 4;
	yard.Buildup = &buildup;
	yard.Image = &image;
	FakeBuilding & building = *new FakeBuilding; // kept
	building.Type = &yard;
	building.Owner = &house;
	TacticalClass & tactical = *new TacticalClass; // kept
	tactical.TacticalPos = Point2D{100, 50};
	DisplayClass & display = DisplayClass::Instance;
	ObjectClass * const savedBuilding = display.CurrentBuilding;
	display.CurrentBuilding = &building;
	display.CurrentFoundation_CenterCell = CellStruct{5, 6};
	display.CurrentFoundation_TopLeftOffset = CellStruct{0, 0};
	ConvertClass * const savedUnits = FileSystem::UNITx_PAL;
	FileSystem::UNITx_PAL = Units;
	CoordStruct corner{5 * 256, 6 * 256, 0};
	corner.Z = MapClass::Instance.GetZPos(corner);
	Point2D screen;
	tactical.CoordsToScreen(&screen, &corner);
	Point2D const at{screen.X - 100, screen.Y - 50};

	CCINIClass rules;
	rules.WriteString("AudioVisual", "PlacementPreview", "yes");
	Library::Delta3::PreviewDraw draw{};
	Choose(Library::Id::Delta2, rules);
	Check("Delta2: none", !Library::Delta3::Preview_Of(&tactical, &draw));
	CCINIClass off;
	Choose(Library::Id::Delta3, off);
	Check("PlacementPreview not set: none", !Library::Delta3::Preview_Of(&tactical, &draw));

	Choose(Library::Id::Delta3, rules);
	Check("on: the build-up's last frame before its shadows, the house's colours, 75%",
		Library::Delta3::Preview_Of(&tactical, &draw) && draw.Shape == &buildup && draw.Frame == 4
			&& draw.Convert == Drawer && draw.Flags == 0x606u && draw.ZAdjust == 1);
	Check("where the building stands, 15 up", draw.Where.X == at.X && draw.Where.Y == at.Y - 15);
	Check("the grid: as gamemd's", Library::Delta3::Grid_Translucency() == 0u);

	rules.WriteString("D3PVYARD", "PlacementPreview.ShapeFrame", "2");
	rules.WriteString("D3PVYARD", "PlacementPreview.Offset", "3,4,5");
	rules.WriteString("D3PVYARD", "PlacementPreview.Translucency", "50");
	rules.WriteString("AudioVisual", "PlacementGrid.Translucency", "25");
	Choose(Library::Id::Delta3, rules);
	Library::Delta3::Read_Preview_Keys(&yard, &rules);
	Check("the type's frame, offset and translucency", Library::Delta3::Preview_Of(&tactical, &draw)
		&& draw.Frame == 2 && draw.Flags == 0x604u && draw.Where.X == at.X + 3 && draw.Where.Y == at.Y + 4
		&& draw.ZAdjust == 5);
	Check("PlacementGrid.Translucency=25", Library::Delta3::Grid_Translucency() == 2u);
	// Delta 4: PlacementGrid.TranslucencyWithPreview= while the preview
	// shows; not given, PlacementGrid.Translucency='s.
	Choose(Library::Id::Delta4, rules);
	Library::Delta3::Read_Preview_Keys(&yard, &rules);
	Check("Delta4: no TranslucencyWithPreview, the grid's", Library::Delta3::Grid_Translucency() == 2u);
	rules.WriteString("AudioVisual", "PlacementGrid.TranslucencyWithPreview", "75");
	Choose(Library::Id::Delta3, rules);
	Library::Delta3::Read_Preview_Keys(&yard, &rules);
	Check("Delta3: TranslucencyWithPreview not read", Library::Delta3::Grid_Translucency() == 2u);
	Choose(Library::Id::Delta4, rules);
	Library::Delta3::Read_Preview_Keys(&yard, &rules);
	Check("Delta4: TranslucencyWithPreview=75 with the preview", Library::Delta3::Grid_Translucency() == 6u);
	rules.WriteString("D3PVYARD", "PlacementPreview", "no");
	Library::Delta3::Read_Preview_Keys(&yard, &rules);
	Check("Delta4: no preview for the building, the grid's", Library::Delta3::Grid_Translucency() == 2u);
	rules.WriteString("D3PVYARD", "PlacementPreview", "yes");
	rules.WriteString("AudioVisual", "PlacementGrid.TranslucencyWithPreview", "");
	Choose(Library::Id::Delta3, rules);
	Library::Delta3::Read_Preview_Keys(&yard, &rules);

	rules.WriteString("D3PVYARD", "PlacementPreview.ShapeFrame", "30");
	rules.WriteString("D3PVYARD", "PlacementPreview.Remap", "no");
	Library::Delta3::Read_Preview_Keys(&yard, &rules);
	Check("a frame past the shape: the first; Remap=no: the units' palette",
		Library::Delta3::Preview_Of(&tactical, &draw) && draw.Frame == 0 && draw.Convert == Units);

	yard.Buildup = nullptr;
	rules.WriteString("D3PVYARD", "PlacementPreview.ShapeFrame", "-1");
	rules.WriteString("D3PVYARD", "PlacementPreview.Remap", "yes");
	Library::Delta3::Read_Preview_Keys(&yard, &rules);
	Check("no build-up: the building's first frame", Library::Delta3::Preview_Of(&tactical, &draw)
		&& draw.Shape == &image && draw.Frame == 0 && draw.Convert == Drawer);
	yard.Buildup = &buildup;

	rules.WriteString("D3PVYARD", "PlacementPreview.Shape", "D3PVNONE.SHP");
	Library::Delta3::Read_Preview_Keys(&yard, &rules);
	Check("a .Shape= not found: none", !Library::Delta3::Preview_Of(&tactical, &draw));
	rules.WriteString("D3PVYARD", "PlacementPreview.Shape", "<none>");
	rules.WriteString("D3PVYARD", "PlacementPreview", "no");
	Library::Delta3::Read_Preview_Keys(&yard, &rules);
	Check("PlacementPreview=no on the type: none", !Library::Delta3::Preview_Of(&tactical, &draw));

	CCINIClass::INI_RA2MD.WriteString("Phobos", "ShowPlacementPreview", "no");
	CCINIClass plain;
	plain.WriteString("AudioVisual", "PlacementPreview", "yes");
	Choose(Library::Id::Delta3, plain);
	Check("ShowPlacementPreview=no: none", !Library::Delta3::Preview_Of(&tactical, &draw));
	CCINIClass::INI_RA2MD.WriteString("Phobos", "ShowPlacementPreview", "yes");
	Choose(Library::Id::Delta3, plain);
	Check("ShowPlacementPreview=yes", Library::Delta3::Preview_Of(&tactical, &draw));
	display.CurrentBuilding = nullptr;
	Check("nothing being placed: none", !Library::Delta3::Preview_Of(&tactical, &draw));

	display.CurrentBuilding = savedBuilding;
	FileSystem::UNITx_PAL = savedUnits;
	Library::Clear();
}

void TestScreens()
{
	char name[0x40] = "ls800obs.shp";
	CCINIClass rules;
	Choose(Library::Id::Delta3, rules);
	Check("no LS800OBS.PCX: the shape", !Library::Delta3::Observer_Screen("800", name, sizeof name)
		&& std::strcmp(name, "ls800obs.shp") == 0);
	std::FILE * const out = std::fopen("ls913obs.pcx", "wb");
	if (out != nullptr) {
		std::fputs("x", out);
		std::fclose(out);
	}
	std::strcpy(name, "ls913obs.shp");
	Check("LS913OBS.PCX there: it", Library::Delta3::Observer_Screen("913", name, sizeof name)
		&& std::strcmp(name, "ls913obs.pcx") == 0);
	Check("a campaign's PCX", Library::Delta3::Campaign_PCX("D3PVMISSION.PCX")
		&& !Library::Delta3::Campaign_PCX("D3PVMISSION.SHP"));
	Choose(Library::Id::Delta2, rules);
	std::strcpy(name, "ls913obs.shp");
	Check("Delta2: the shape", !Library::Delta3::Observer_Screen("913", name, sizeof name)
		&& std::strcmp(name, "ls913obs.shp") == 0);
	Check("Delta2: a campaign's PCX is not one", !Library::Delta3::Campaign_PCX("D3PVMISSION.PCX"));
	std::remove("ls913obs.pcx");
	Library::Clear();
}

} // namespace

int main()
{
	static World world;
	world.Reset();
	TestPreview();
	TestScreens();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
