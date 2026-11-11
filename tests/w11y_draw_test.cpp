// BuildingClass drawing slots (wave 11a, BuildingClass work).
// VERIFIES 0x43D290 (BuildingClass::DrawIt, slot 69)
// VERIFIES 0x455C20 (BuildingClass::GetRenderDimensions, slot 75)
// VERIFIES 0x456580 (BuildingClass::RadarTrackingStart, slot 293)
// VERIFIES 0x4565E0 (BuildingClass::RadarTrackingStop, slot 294)
//
// Expected values by hand from the disassembly. What DrawIt hands to
// TechnoClass::DrawObject (0x705E00, a pending seam) is recorded by a
// handler. The depth offsets follow TacticalClass::AdjustForZShapeMove
// ((x - y) * 30 / 256, (x + y) * 15 / 256); the altitude part is asked of
// TacticalClass::AdjustForZ and the screen positions of CoordsToClient
// (both separately verified).
#include "w11y_common.h"

#include "airstrike/airstrikeclass.h"
#include "anim/animclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "pending/seams_building.h"
#include "radar/radarclass.h"
#include "types/technotypeclass.h"
#include "unittype/unittypeclass.h"

#include <vector>

using namespace W11y;

namespace {

World * worldPointer = nullptr;
#define world (*worldPointer)

// One call of the drawing seam.
struct Drawn
{
	TechnoClass const * Self;
	SHPStruct * Shape;
	int Frame;
	Point2D const * Location;
	RectangleStruct const * Bounds;
	int Unknown5;
	int Unknown6;
	int ZAdjust;
	int ZGradient;
	int Unknown9;
	int Brightness;
	int Tint;
	SHPStruct * ZShape;
	int ZFrame;
	int ZOffsetX;
	int ZOffsetY;
	int Unknown16;
};

std::vector<Drawn> draws;

void Record(TechnoClass const * self, SHPStruct * shape, int frame, Point2D const * location, RectangleStruct const * bounds,
	int unknown5, int unknown6, int zAdjust, int zGradient, int unknown9, int brightness, int tint, SHPStruct * zShape,
	int zFrame, int zOffsetX, int zOffsetY, int unknown16)
{
	draws.push_back(Drawn{self, shape, frame, location, bounds, unknown5, unknown6, zAdjust, zGradient, unknown9, brightness,
		tint, zShape, zFrame, zOffsetX, zOffsetY, unknown16});
}

// The index into [ColorAdd] the air-strike tint uses: RulesClass's
// LaserTargetColor when it is declared (set to 3 here), else entry 0.
template<class Rules>
int UseLaserTargetColor(Rules & rules)
{
	if constexpr (requires { rules.LaserTargetColor; }) {
		rules.LaserTargetColor = 3;
		return 3;
	} else {
		return 0;
	}
}

void Test_DrawIt()
{
	Pending::Handler guard(0x705E00, &Record);
	world.Reset();
	world.Rules.ConditionYellow = 0.5;
	Shape image(40, 40, 10);
	Shape zShape(10, 10, 1);
	SHPStruct * const savedZ = BuildingClass::BuildingZShape;
	BuildingClass::BuildingZShape = zShape.Get();
	static BuildingTypeClass type;
	type.Image = image.Get();
	type.Strength = 100;
	type.Shape = Foundation::_3x2;
	type.NormalZAdjust = 7;
	type.ZShapePointMove = Point2D{3, 4};
	type.ExtraLight = 20;
	type.LaserFence = true; // GetShapeNumber answers LaserFenceFrame
	FakeBuilding building;
	building.Type = &type;
	building.BState = 1;
	building.ActuallyPlacedOnMap = true;
	building.Health = 100;
	building.Location = CoordStruct{5 * 256 + 128, 5 * 256 + 128, 0};
	building.LaserFenceFrame = 3;
	world.At(5, 5).Intensity_Normal = 600;
	Point2D const location{111, 222};
	RectangleStruct const bounds{0, 0, 640, 400};
	int const altitude = TacticalClass::AdjustForZ(0);

	// No image: nothing is drawn.
	type.Image = nullptr;
	building.BuildingClass::DrawIt(&location, &bounds);
	Check("draw: no image, nothing", draws.empty());
	type.Image = image.Get();
	type.InvisibleInGame = true;
	building.BuildingClass::DrawIt(&location, &bounds);
	Check("draw: an invisible type, nothing", draws.empty());
	type.InvisibleInGame = false;

	// The plain draw: the shape number, the cell's light plus ExtraLight,
	// the depth shape moved by the 3 x 2 footprint ((512 - 256) * 30 /
	// 256 = 30 across, 768 * 15 / 256 = 45 down) and ZShapePointMove.
	building.BuildingClass::DrawIt(&location, &bounds);
	Check("draw: one call", draws.size() == 1);
	if (draws.size() == 1) {
		Drawn const & d = draws[0];
		Check("draw: the building and its image", d.Self == &building && d.Shape == image.Get() && d.Frame == 3);
		Check("draw: location and bounds handed on", d.Location == &location && d.Bounds == &bounds);
		Check("draw: the fixed words", d.Unknown5 == 0 && d.Unknown6 == 0x100 && d.ZGradient == 2 && d.Unknown9 == 1
			&& d.ZFrame == 0 && d.Unknown16 == 0);
		CheckIs("draw: NormalZAdjust less the altitude", d.ZAdjust, 7 - altitude);
		CheckIs("draw: the cell's light plus ExtraLight", d.Brightness, 620);
		CheckIs("draw: no tint", d.Tint, 0);
		Check("draw: the depth shape", d.ZShape == zShape.Get());
		CheckIs("draw: depth offset across", d.ZOffsetX, 198 + 3 - 30);
		CheckIs("draw: depth offset down", d.ZOffsetY, 446 + 4 - 45);
	}
	draws.clear();

	// A shape number past the first half of the frames is held to it.
	building.LaserFenceFrame = 7;
	building.BuildingClass::DrawIt(&location, &bounds);
	Check("draw: the frame is held to half the frames", draws.size() == 1 && draws[0].Frame == 5);
	draws.clear();
	building.LaserFenceFrame = 3;

	// Being sold: the depth shape is not moved by ZShapePointMove.
	building.CurrentMission = Mission::Selling;
	building.BuildingClass::DrawIt(&location, &bounds);
	Check("draw: selling, no ZShapePointMove", draws.size() == 1 && draws[0].ZOffsetX == 198 - 30
		&& draws[0].ZOffsetY == 446 - 45);
	draws.clear();
	building.CurrentMission = Mission::Guard;

	// The bib follows once past the build-up state; with empty bounds only
	// the bib is drawn.
	Shape bib(40, 40, 10);
	type.BibShape = bib.Get();
	building.BuildingClass::DrawIt(&location, &bounds);
	Check("draw: the shape, then the bib", draws.size() == 2 && draws[0].Shape == image.Get() && draws[1].Shape == bib.Get());
	if (draws.size() == 2) {
		Drawn const & d = draws[1];
		Check("draw: the bib's frame, depth and light", d.Frame == 3 && d.ZAdjust == -1 - altitude && d.ZGradient == 0
			&& d.Unknown9 == 1 && d.Brightness == 620 && d.ZShape == nullptr && d.ZOffsetX == 0 && d.ZOffsetY == 0
			&& d.Unknown6 == 0x100);
	}
	draws.clear();
	RectangleStruct const flat{0, 0, 640, 0};
	building.BuildingClass::DrawIt(&location, &flat);
	Check("draw: bounds without height, only the bib", draws.size() == 1 && draws[0].Shape == bib.Get());
	draws.clear();
	building.BState = 0;
	type.Buildup = image.Get(); // the build-up state draws the build-up shape
	building.BuildingClass::DrawIt(&location, &bounds);
	Check("draw: no bib in the build-up state", draws.size() == 1 && draws[0].Shape == image.Get());
	draws.clear();

	// Sold out of the build-up state: the animations turn invisible.
	FakeAnim anim;
	building.Anims[4] = &anim;
	building.CurrentMission = Mission::Selling;
	building.BuildingClass::DrawIt(&location, &bounds);
	Check("draw: sold from the build-up state, the animations hide", anim.Invisible);
	anim.Invisible = false;
	building.CurrentMission = Mission::Guard;
	building.BuildingClass::DrawIt(&location, &bounds);
	Check("draw: otherwise they stay", !anim.Invisible);
	building.Anims[4] = nullptr;
	draws.clear();
	building.BState = 1;
	type.Buildup = nullptr;
	type.BibShape = nullptr;

	// The air-strike tint: the three packings of the colour mode switch,
	// which has no breaks. Colour (0x10, 0x21, 0x05): mode 2 packs
	// 0x8425, mode 1 0x8405, any mode 0x4205.
	int const entry = UseLaserTargetColor(world.Rules);
	world.Rules.ColorAdd[entry] = ColorStruct{0x10, 0x21, 0x05};
	int marker = 0;
	building.Airstrike = reinterpret_cast<AirstrikeClass *>(&marker); // only tested against null
	int const oldMode = Drawing::ColorMode;
	Drawing::ColorMode = 0;
	// The centre cell (6, 6: Location plus 256 and 128 leptons) is under the shroud: no tint at all.
	building.BuildingClass::DrawIt(&location, &bounds);
	Check("draw: no tint on a shrouded centre cell", draws.size() == 1 && draws[0].Tint == 0);
	draws.clear();
	unsigned const oldAlt = world.At(6, 6).AltFlags;
	world.At(6, 6).AltFlags |= static_cast<unsigned>(AltCellFlag::Mapped);
	building.BuildingClass::DrawIt(&location, &bounds);
	Drawing::ColorMode = 1;
	building.BuildingClass::DrawIt(&location, &bounds);
	Drawing::ColorMode = 2;
	building.BuildingClass::DrawIt(&location, &bounds);
	Check("draw: three tinted draws", draws.size() == 3);
	if (draws.size() == 3) {
		CheckIs("draw: tint, another mode", draws[0].Tint, 0x4205);
		CheckIs("draw: tint, mode 1 ors two packings", draws[1].Tint, 0x8405 | 0x4205);
		CheckIs("draw: tint, mode 2 ors all three", draws[2].Tint, 0x8425 | 0x8405 | 0x4205);
	}
	draws.clear();
	Drawing::ColorMode = oldMode;
	building.Airstrike = nullptr;
	world.At(6, 6).AltFlags = oldAlt;

	// Unloading: the door shape instead of the image, at depth -20, and
	// what shows under the door after it (frame 1 when damaged).
	Shape door(40, 40, 6);
	Shape under(40, 40, 2);
	Shape roofDoor(40, 40, 6);
	Shape underRoof(40, 40, 2);
	type.DeployingAnim = door.Get();
	type.UnderDoorAnim = under.Get();
	type.RoofDeployingAnim = roofDoor.Get();
	type.UnderRoofDoorAnim = underRoof.Get();
	building.CurrentMission = Mission::Unload;
	building.BuildingClass::DrawIt(&location, &bounds);
	Check("draw: unloading, the door then what is under it", draws.size() == 2 && draws[0].Shape == door.Get()
		&& draws[0].ZAdjust == -20 - altitude && draws[1].Shape == under.Get() && draws[1].Frame == 0
		&& draws[1].ZAdjust == -altitude && draws[1].ZGradient == 0 && draws[1].ZShape == nullptr);
	draws.clear();
	building.Health = 50; // not above ConditionYellow
	building.BuildingClass::DrawIt(&location, &bounds);
	Check("draw: damaged, frame 1 under the door", draws.size() == 2 && draws[1].Frame == 1);
	draws.clear();
	// A jumpjet on the first radio link leaves through the roof.
	static UnitTypeClass flyer;
	flyer.JumpJet = true;
	FakeTechno link(AbstractType::Unit);
	link.TypePtr = &flyer;
	building.RadioLinks.Items[0] = &link;
	building.BuildingClass::DrawIt(&location, &bounds);
	Check("draw: a jumpjet link, the roof shapes", draws.size() == 2 && draws[0].Shape == roofDoor.Get()
		&& draws[0].ZAdjust == -40 - altitude && draws[1].Shape == underRoof.Get() && draws[1].Frame == 1);
	draws.clear();
	flyer.JumpJet = false;
	flyer.BalloonHover = true;
	building.BuildingClass::DrawIt(&location, &bounds);
	Check("draw: a balloon hoverer too", draws.size() == 2 && draws[0].Shape == roofDoor.Get());
	draws.clear();
	building.RadioLinks.Items[0] = nullptr;
	building.Health = 100;
	building.CurrentMission = Mission::Guard;

	// A gate on the move: one draw of the stage the transition has
	// reached. Eight stages, half done: stage 4; the damaged set starts
	// GateStages + 1 frames further.
	type.GateStages = 8;
	building.CurrentMission = Mission::Open;
	int const oldFrame = Unsorted::CurrentFrame;
	building.UnloadTimer.StartTimer11(1.0); // 900 frames
	Unsorted::CurrentFrame = oldFrame + 450;
	Check("gate: the transition is under way", building.UnloadTimer.AreStates11()
		&& building.UnloadTimer.PercentageDone() == 0.5);
	building.BuildingClass::DrawIt(&location, &bounds);
	Check("gate: one draw of stage 4, the cell's light alone", draws.size() == 1 && draws[0].Shape == image.Get()
		&& draws[0].Frame == 4 && draws[0].Brightness == 600 && draws[0].ZAdjust == 7 - altitude && draws[0].ZGradient == 2
		&& draws[0].ZShape == nullptr);
	draws.clear();
	building.Health = 50;
	building.BuildingClass::DrawIt(&location, &bounds);
	Check("gate: damaged, GateStages + 1 frames further", draws.size() == 1 && draws[0].Frame == 9 + 4);
	draws.clear();
	Unsorted::CurrentFrame = oldFrame;
	building.CurrentMission = Mission::Guard;
	BuildingClass::BuildingZShape = savedZ;
	type.Image = nullptr;
	world.Reset();
}

void Test_GetRenderDimensions()
{
	Shape image(60, 40, 1);
	image.Frame(0, 10, 4, 30, 20);
	static BuildingTypeClass type;
	type.Image = image.Get();
	FakeBuilding building;
	building.Type = &type;
	building.Location = CoordStruct{5 * 256 + 128, 5 * 256 + 128, 0};
	CoordStruct where;
	Point2D screen;
	world.Tactical.CoordsToClient(building.GetRenderCoords(&where), &screen);
	RectangleStruct result{0, 0, 0, 0};
	// The type's bounds about the middle of the frame area, (10 - 30, 4 -
	// 20, 30, 20), moved to the screen position.
	Check("dimensions: answers the result", building.BuildingClass::GetRenderDimensions(&result) == &result);
	Check("dimensions: the type's bounds at the screen position",
		Same(result, RectangleStruct{screen.X - 20, screen.Y - 16, 30, 20}));
	Check("dimensions: kept with the position and the view's corner", Same(building.RenderDimensionsDrawn, result)
		&& Same(building.RenderCoordsDrawn, where) && building.TacticalPosDrawn.X == world.Tactical.TacticalPos.X
		&& building.TacticalPosDrawn.Y == world.Tactical.TacticalPos.Y);
	// Neither changed: the kept rectangle, whatever it says.
	building.RenderDimensionsDrawn = RectangleStruct{1, 2, 3, 4};
	building.BuildingClass::GetRenderDimensions(&result);
	Check("dimensions: the kept answer while nothing moves", Same(result, RectangleStruct{1, 2, 3, 4}));
	// The view scrolls: worked out again.
	world.Tactical.TacticalPos = Point2D{world.Tactical.TacticalPos.X + 16, world.Tactical.TacticalPos.Y + 8};
	world.Tactical.CoordsToClient(building.GetRenderCoords(&where), &screen);
	building.BuildingClass::GetRenderDimensions(&result);
	Check("dimensions: worked out again after a scroll", Same(result, RectangleStruct{screen.X - 20, screen.Y - 16, 30, 20})
		&& building.TacticalPosDrawn.X == world.Tactical.TacticalPos.X);
	// The building moves: worked out again.
	building.RenderDimensionsDrawn = RectangleStruct{1, 2, 3, 4};
	building.Location.X += 256;
	world.Tactical.CoordsToClient(building.GetRenderCoords(&where), &screen);
	building.BuildingClass::GetRenderDimensions(&result);
	Check("dimensions: worked out again after a move", Same(result, RectangleStruct{screen.X - 20, screen.Y - 16, 30, 20})
		&& Same(building.RenderCoordsDrawn, where));
	world.Tactical.TacticalPos = Point2D{0, 0};
	type.Image = nullptr;
}

void Test_RadarTracking()
{
	static BuildingTypeClass type;
	FakeBuilding building;
	building.Type = &type;
	building.RadarPosition = Point2D{40, 50};
	DynamicVectorClass<Point2D> pixels;
	Point2D const two[2] = {Point2D{0, 0}, Point2D{1, 0}};
	pixels.Items = const_cast<Point2D *>(two);
	pixels.Count = 2;
	pixels.Capacity = 2;
	pixels.IsAllocated = false;
	int asked = 0;
	RadarClass * askedRadar = nullptr;
	BuildingTypeClass * askedType = nullptr;
	Pending::Handler guard(0x656580, [&](RadarClass * radar, BuildingTypeClass * of) {
		++asked;
		askedRadar = radar;
		askedType = of;
		return &pixels;
	});
	// Without the radar's tracking table TrackObject and UntrackObject
	// keep nothing; the flag and the question asked are what shows.
	building.BuildingClass::RadarTrackingStart();
	Check("radar: start asks for the foundation's pixels", asked == 1 && askedRadar == &RadarClass::Instance
		&& askedType == &type);
	Check("radar: start sets the flag", building.IsRadarTracked);
	building.BuildingClass::RadarTrackingStop();
	Check("radar: stop asks again and clears the flag", asked == 2 && !building.IsRadarTracked);
	// An empty list: the flag alone.
	pixels.Count = 0;
	building.BuildingClass::RadarTrackingStart();
	Check("radar: an empty list still sets the flag", building.IsRadarTracked);
	building.IsRadarTracked = false;
	pixels.Items = nullptr;
	pixels.Capacity = 0;
}

} // namespace

int main()
{
	static World theWorld;
	worldPointer = &theWorld;
	Test_DrawIt();
	Test_GetRenderDimensions();
	Test_RadarTracking();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
