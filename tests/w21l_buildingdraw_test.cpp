// BuildingClass::DrawAgain (0x43D030, slot 70; wave 21b lower range) on the
// w11y_draw_test fixture: the shapes go through TechnoClass::DrawObject to
// CC_Draw_Shape, read back through the spy of tests/w12u_shapespy.h (one
// run per row; each spy frame is one row, placed by its Top). The image is
// 40 rows tall, so the split row is the location's Y less 20: the top band
// ends there and the bottom band starts there; a frame row above the
// shape's box (Top < 0) falls in the top band, one inside it in the bottom
// band. Depths through the spy's model of BitBlitClip (DrawObject takes 2
// off what it is given), flags 0x600 | 0x800 | 0x2000 (a gradient, depth
// not written). Expected values by hand from the disassembly.
// VERIFIES 0x43D030
#include "w11y_common.h"
#include "w12a_typerules.h"
#include "w12u_shapespy.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "convert/colorscheme.h"
#include "convert/convertclass.h"
#include "factory/factoryclass.h"
#include "mission/missioncontrolclass.h"
#include "types/technotypeclass.h"

#include <vector>

using namespace W11y;

namespace {

World * worldPointer = nullptr;

void Test_DrawAgain()
{
	World & world = *worldPointer;
	ShapeSpy::Spy spy;
	ShapeSpy::Palette palette;
	ColorScheme::Array.Items[0]->LightConvert = palette.Get();
	std::vector<ShapeSpy::Drawn> draws;
	auto drawn = [&spy, &draws]() {
		draws = spy.Draws();
		spy.Clear();
	};
	bool const savedShadows = TechnoClass::DrawShadows;
	TechnoClass::DrawShadows = false;
	world.Reset();
	ShapeSpy::Sprite image(40, 40, 10, 400);
	ShapeSpy::Sprite deploying(40, 40, 10, 400);
	spy.Watch(image);
	spy.Watch(deploying);
	static BuildingTypeClass type;
	type.Image = image.Get();
	type.Strength = 100;
	type.LaserFence = true; // GetShapeNumber answers LaserFenceFrame
	HouseClass house;
	FakeBuilding building;
	building.Type = &type;
	building.Owner = &house;
	building.BState = 1;
	building.ActuallyPlacedOnMap = true;
	building.Health = 100;
	building.Location = CoordStruct{5 * 256 + 128, 5 * 256 + 128, 0};
	building.LaserFenceFrame = 3;
	building.CurrentMission = Mission::Guard;
	world.At(5, 5).Intensity_Normal = 600;
	int const altitude = TacticalClass::AdjustForZ(0);
	unsigned const flags = 0x600u | 0x800u | 0x2000u;
	Point2D const location{111, 222};
	RectangleStruct const bounds{0, 0, 640, 400};

	// A frame row inside the shape's box: the bottom band (split row 202,
	// the row at 202), depth -altitude less 2, gradient 0.
	building.BuildingClass::DrawAgain(location, bounds);
	drawn();
	Check("inside the box: one row", draws.size() == 1);
	if (draws.size() == 1) {
		ShapeSpy::Drawn const & d = draws[0];
		Check("bottom band: the image, frame 3", d.Shape == image.Get() && d.Frame == 3);
		CheckIs("bottom band: the row at the split", d.Pixel.Y, 202);
		CheckIs("bottom band: the flags' blitter", d.Entry, palette.EntryFor(flags));
		CheckIs("bottom band: depth -altitude, less 2, gradient 0", d.Depth,
			ShapeSpy::Spy::DepthAt(d.Pixel.Y, -altitude - 2, 0));
		CheckIs("bottom band: the cell's light", d.Brightness, 600);
	}

	// A row five above the box: the top band, depth -2 - altitude less 2,
	// gradient 2.
	image.Frame(3, 0, -5, 400, 1);
	building.BuildingClass::DrawAgain(location, bounds);
	drawn();
	Check("above the box: one row", draws.size() == 1);
	if (draws.size() == 1) {
		ShapeSpy::Drawn const & d = draws[0];
		CheckIs("top band: the row five above the split", d.Pixel.Y, 197);
		CheckIs("top band: depth -2 - altitude, less 2, gradient 2", d.Depth,
			ShapeSpy::Spy::DepthAt(d.Pixel.Y, -2 - altitude - 2, 2));
		CheckIs("top band: the cell's light", d.Brightness, 600);
	}
	image.Frame(3, 0, 0, 400, 1);

	// The bottom band held to the bounds' bottom: 210 rows tall bounds
	// leave rows 202 to 209.
	image.Frame(3, 0, 7, 400, 1);
	building.BuildingClass::DrawAgain(location, RectangleStruct{0, 0, 640, 210});
	drawn();
	Check("row 209 of bounds 210 tall: drawn", draws.size() == 1 && draws[0].Pixel.Y == 209);
	image.Frame(3, 0, 8, 400, 1);
	building.BuildingClass::DrawAgain(location, RectangleStruct{0, 0, 640, 210});
	drawn();
	Check("row 210: cut away", draws.empty());

	// The bottom band held to the bounds' top: at Y 10 the split is -10; the
	// band starts at 0, ten rows shorter, the point ten rows up (the top
	// band has no rows).
	image.Frame(3, 0, 12, 400, 1);
	building.BuildingClass::DrawAgain(Point2D{111, 10}, bounds);
	drawn();
	Check("split above the bounds: the row at 2", draws.size() == 1 && draws[0].Pixel.Y == 2);
	image.Frame(3, 0, 5, 400, 1);
	building.BuildingClass::DrawAgain(Point2D{111, 10}, bounds);
	drawn();
	Check("split above the bounds: a row above 0 cut away", draws.empty());
	image.Frame(3, 0, 0, 400, 1);

	// Nothing without an image or for an invisible type.
	type.Image = nullptr;
	building.BuildingClass::DrawAgain(location, bounds);
	drawn();
	Check("no image: nothing", draws.empty());
	type.Image = image.Get();
	type.InvisibleInGame = true;
	building.BuildingClass::DrawAgain(location, bounds);
	drawn();
	Check("invisible: nothing", draws.empty());
	type.InvisibleInGame = false;

	// A gate opening: nothing while the transition is under way, drawn
	// once it is not.
	building.CurrentMission = Mission::Open;
	building.UnloadTimer.StartTimer11(1.0); // StartTimer10 from rest (00) does nothing
	building.BuildingClass::DrawAgain(location, bounds);
	drawn();
	Check("opening, under way: nothing", draws.empty());
	building.UnloadTimer = TransitionTimer{};
	building.BuildingClass::DrawAgain(location, bounds);
	drawn();
	Check("opening, transition at rest: drawn", draws.size() == 1);

	// Unloading with a DeployingAnim: that shape instead (no factory
	// object: not the roof one).
	building.CurrentMission = Mission::Unload;
	type.DeployingAnim = deploying.Get();
	FactoryClass * const savedFactory = building.Factory;
	FactoryClass factory;
	building.Factory = &factory;
	building.BuildingClass::DrawAgain(location, bounds);
	drawn();
	Check("unloading: the DeployingAnim", draws.size() == 1 && draws[0].Shape == deploying.Get());
	type.DeployingAnim = nullptr;
	building.BuildingClass::DrawAgain(location, bounds);
	drawn();
	Check("unloading without one: the image", draws.size() == 1 && draws[0].Shape == image.Get());
	building.Factory = savedFactory;
	building.CurrentMission = Mission::Guard;

	TechnoClass::DrawShadows = savedShadows;
}

} // namespace

int main()
{
	RulesToTheEnd();
	static World theWorld;
	worldPointer = &theWorld;
	new ColorScheme();
	Test_DrawAgain();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
