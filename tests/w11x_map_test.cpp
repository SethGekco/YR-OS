// The trigger actions that work on the map, the weather, the camera and
// the sidebar.
// VERIFIES 0x6E0050 (TActionClass::LightningStrikeAt)
// VERIFIES 0x6E2600 (TActionClass::LightningStormStart)
// VERIFIES 0x6E35F0 (TActionClass::LightningStormAtWP)
// VERIFIES 0x6E0490 (TActionClass::Apply100DamageAt)
// VERIFIES 0x6E0F90 (TActionClass::GrowShroud)
// VERIFIES 0x6E1180 (TActionClass::ReduceTiberiumAt)
// VERIFIES 0x6E2C20 (TActionClass::ClearSmudges)
// VERIFIES 0x6E2850 (TActionClass::JumpCameraHome)
// VERIFIES 0x6E11C0 (TActionClass::RevealZoneOfWaypoint)
// VERIFIES 0x6E1A70 (TActionClass::ReshroudMapAroundWaypoint)
// VERIFIES 0x6E21E0 (TActionClass::ResizePlayerView)
// VERIFIES 0x6E16D0 (TActionClass::PlayMovie)
// VERIFIES 0x6E1720 (TActionClass::PlayMovieInSidebar)
// VERIFIES 0x6E1740 (TActionClass::PlayMovieInSidebarPauseGame)
// VERIFIES 0x6E2390 (TActionClass::FireWeaponAtWP)
// VERIFIES 0x6E2520 (TActionClass::PlayVoxelAnimAtWP)
// VERIFIES 0x6E2C40 (TActionClass::StartMeteorShower)
// VERIFIES 0x6E3410 (TActionClass::NukeAtWP)
// VERIFIES 0x6E38F0 (TActionClass::ChemLauncherAtWP)
// VERIFIES 0x6E38B0 (TActionClass::CrateAtWP)
// VERIFIES 0x6E2860 (TActionClass::ZoomIn)
// VERIFIES 0x6E28DC (TActionClass::ZoomOut)
// VERIFIES 0x6E2E60 (TActionClass::SetTintRed)
// VERIFIES 0x6E2EB0 (TActionClass::SetTintGreen)
// VERIFIES 0x6E2F00 (TActionClass::SetTintBlue)
// VERIFIES 0x6E2F90 (TActionClass::SetChronoScreenEffectState)
// VERIFIES 0x6E4080 (TActionClass::PauseScenarioFor)
// VERIFIES 0x6E4100 (TActionClass::SwitchToTab)
// VERIFIES 0x6E4150 (TActionClass::FlashCameo)
// Expected values worked out by hand from the disassembly; the meteor
// positions and the two missile velocities come from a model in the test
// (a second generator with the same seed; the game's own sine and cosine
// multiplied in the executable's order), with bounds worked out by hand.
// The callees that are not converted are pending seams whose calls the
// tests record (w11x_world.h).
#include "w11x_world.h"

#include "anim/animclass.h"
#include "building/buildingclass.h"
#include "bullettype/bullettypeclass.h"
#include "crate/crate.h"
#include "display/displayclass.h"
#include "overlay/overlayclass.h"
#include "runtime/fpu.h"
#include "runtime/gamenew.h"
#include "runtime/math.h"
#include "session/sessionclass.h"
#include "super/lightningstorm.h"
#include "trigger/destroyedobjects.h"
#include "types/tiberiumclass.h"
#include "types/warheadtypeclass.h"
#include "types/weapontypeclass.h"
#include "unittype/unittypeclass.h"
#include "voxelanim/voxelanimclass.h"
#include "voxelanim/voxelanimtypeclass.h"

#include <bit>

using namespace W11x;
using W10a::LentArray;
using W10a::World;

namespace {

World * worldPointer = nullptr;
Houses * housesPointer = nullptr;
#define world (*worldPointer)
#define houses (*housesPointer)

std::intptr_t Map() { return P(&MapClass::Instance); }

// Animations made by a test go away with it.
struct Cleanup
{
	int Anims = AnimClass::Array.Count;
	int Destroyed = DestroyedObjects.Count;
	~Cleanup()
	{
		while (AnimClass::Array.Count > Anims) {
			AnimClass * const anim = AnimClass::Array.Items[AnimClass::Array.Count - 1];
			--AnimClass::Array.Count;
			if (!anim->InLimbo) {
				anim->Limbo();
			}
			delete anim;
		}
		DestroyedObjects.Count = Destroyed;
	}
};

void Plain(AnimTypeClass & type)
{
	type.End = 10;
	type.LoopEnd = 8;
	type.LoopCount = 2;
	type.Rate = 3;
	type.MiddleFrameIndex = 5;
}

// Rules fields the handlers read through `requires` guards: set when the
// header declares them; the answer says whether it does.
template<class Rules>
bool SetLightning(Rules * rules, int deferment, int duration)
{
	if constexpr (requires { rules->LightningDeferment; rules->LightningStormDuration; }) {
		rules->LightningDeferment = deferment;
		rules->LightningStormDuration = duration;
		return true;
	} else {
		(void)rules;
		(void)deferment;
		(void)duration;
		return false;
	}
}

template<class Rules, class Tactical>
bool SetZoom(Rules * rules, Tactical * tactical, double ruleFactor, double viewFactor)
{
	if constexpr (requires { rules->ZoomInFactor; tactical->ZoomInFactor; }) {
		rules->ZoomInFactor = ruleFactor;
		tactical->ZoomInFactor = viewFactor;
		return true;
	} else {
		(void)rules;
		(void)tactical;
		(void)ruleFactor;
		(void)viewFactor;
		return false;
	}
}

template<class Tactical>
double ZoomOf(Tactical const * tactical)
{
	if constexpr (requires { tactical->ZoomInFactor; }) {
		return tactical->ZoomInFactor;
	} else {
		(void)tactical;
		return 0.0;
	}
}

void TestWeather()
{
	static TActionClass action;
	world.Scenario.Waypoints[3] = CellStruct{6, 7};
	bool const declared = SetLightning(&world.Rules, 25, 400);
	if (!declared) {
		std::printf("note: RulesClass::LightningDeferment / LightningStormDuration are not declared; the storm handlers pass 0\n");
	}
	int const deferment = declared ? 25 : 0;
	int const duration = declared ? 400 : 0;

	calls.clear();
	action.Waypoint = 3;
	Check("LightningStrikeAt answers true", action.LightningStrikeAt(nullptr, nullptr, nullptr, NoCell));
	Check("LightningStrikeAt: one bolt on the waypoint's cell", calls.size() == 1 && Was(0, 0x53A140, {6, 7}));

	// Start: Value frames, the rules' deferment, the undefined cell, nobody.
	LightningStorm::Active = false;
	calls.clear();
	action.Value = 123;
	Check("LightningStormStart answers true", action.LightningStormStart(&houses.HouseB, nullptr, nullptr, NoCell));
	Check("LightningStormStart: Value frames, the rules' deferment, nowhere, for nobody", calls.size() == 1
		&& Was(0, 0x539EB0, {123, deferment, InitialValues::g_b0e680, InitialValues::g_b0e682, 0}));
	// At a waypoint: the rules' duration and deferment, the waypoint's
	// cell, for the acting house.
	calls.clear();
	Check("LightningStormAtWP answers true", action.LightningStormAtWP(&houses.HouseB, nullptr, nullptr, NoCell));
	Check("LightningStormAtWP: the rules' duration and deferment, the cell, the house", calls.size() == 1
		&& Was(0, 0x539EB0, {duration, deferment, 6, 7, P(&houses.HouseB)}));
	// While a storm is under way both refuse.
	LightningStorm::Active = true;
	calls.clear();
	Check("LightningStormStart: false during a storm", !action.LightningStormStart(nullptr, nullptr, nullptr, NoCell));
	Check("LightningStormAtWP: false during a storm", !action.LightningStormAtWP(nullptr, nullptr, nullptr, NoCell));
	Check("no storm is started during a storm", calls.empty());
	LightningStorm::Active = false;

	// The tints: ten times the new value for that colour with the map's
	// other two, then the map remembers the value.
	world.Scenario.NormalLighting.Tint = LightingTint{11, 22, 33};
	calls.clear();
	action.Value = 7;
	Check("SetTintRed answers true", action.SetTintRed(nullptr, nullptr, nullptr, NoCell));
	Check("SetTintRed: 70, 220, 330, no tint flag", calls.size() == 1 && Was(0, 0x53AD00, {70, 220, 330, 0}));
	Check("SetTintRed: red remembered", world.Scenario.NormalLighting.Tint.Red == 7
		&& world.Scenario.NormalLighting.Tint.Green == 22 && world.Scenario.NormalLighting.Tint.Blue == 33);
	calls.clear();
	action.Value = 8;
	Check("SetTintGreen answers true", action.SetTintGreen(nullptr, nullptr, nullptr, NoCell));
	Check("SetTintGreen: 70, 80, 330", calls.size() == 1 && Was(0, 0x53AD00, {70, 80, 330, 0}));
	Check("SetTintGreen: green remembered", world.Scenario.NormalLighting.Tint.Red == 7
		&& world.Scenario.NormalLighting.Tint.Green == 8 && world.Scenario.NormalLighting.Tint.Blue == 33);
	calls.clear();
	action.Value = 9;
	Check("SetTintBlue answers true", action.SetTintBlue(nullptr, nullptr, nullptr, NoCell));
	Check("SetTintBlue: 70, 80, 90", calls.size() == 1 && Was(0, 0x53AD00, {70, 80, 90, 0}));
	Check("SetTintBlue: blue remembered", world.Scenario.NormalLighting.Tint.Blue == 9
		&& world.Scenario.NormalLighting.Tint.Green == 8);

	calls.clear();
	action.Value = 55;
	Check("SetChronoScreenEffectState answers true", action.SetChronoScreenEffectState(nullptr, nullptr, nullptr, NoCell));
	Check("SetChronoScreenEffectState: Value", calls.size() == 1 && Was(0, 0x53B460, {55}));
}

void TestDamage()
{
	static TActionClass action;
	// MapClass::DamageArea is the real function: a warhead reaching one
	// cell, and five witnesses in the waypoint's cell, one at each place a
	// blast is due. Every blast reaches all five; the one standing at the
	// blast's very position is hit from distance 0.
	static WarheadTypeClass c4;
	c4.CellSpread = 1.0f;
	c4.Tiberium = false;
	world.Rules.C4Warhead = &c4;
	world.Scenario.ClearWaypoints();
	world.Scenario.Waypoints[3] = CellStruct{5, 5};
	CoordStruct at;
	world.Scenario.GetWaypointCoords3D(&at, 3);
	Check("the waypoint's position is the middle of its cell", at.X == 5 * 256 + 128 && at.Y == 5 * 256 + 128);

	// Five blasts: the waypoint, then (+85, +85), (-85, +85), (+85, -85),
	// (-85, -85); 100 points of the C4 warhead from nobody.
	static int const offsets[5][2] = {{0, 0}, {85, 85}, {-85, 85}, {85, -85}, {-85, -85}};
	action.Value = 3;
	RectangleStruct const expected = RedrawAround(CellStruct{5, 5});
	{
		Witness witnesses[5];
		for (int i = 0; i < 5; ++i) {
			witnesses[i].Put(CoordStruct{at.X + offsets[i][0], at.Y + offsets[i][1], at.Z});
		}
		blasts.clear();
		calls.clear();
		Check("Apply100DamageAt answers true", action.Apply100DamageAt(nullptr, nullptr, nullptr, NoCell));
		// The hits from distance 0, in the order they came.
		std::vector<Blast> direct;
		for (Blast const & blast : blasts) {
			if (blast.Distance == 0) {
				direct.push_back(blast);
			}
		}
		bool inOrder = direct.size() == 5;
		for (int i = 0; i < 5 && inOrder; ++i) {
			inOrder = direct[static_cast<std::size_t>(i)].Who == &witnesses[i];
		}
		Check("Apply100DamageAt: five blasts, each at its place, in order", inOrder);
		Check("Apply100DamageAt: every blast reaches the whole cell", blasts.size() == 25);
		Check("Apply100DamageAt: 100 points of the C4 warhead from nobody", !direct.empty() && direct[0].Damage == 100
			&& direct[0].Warhead == &c4 && direct[0].Attacker == nullptr && direct[0].House == nullptr);
		// Then the bridge at the waypoint's cell is hit
		// (MapClass::DamageBridgeAt, converted; this plain cell has none)
		// and the 256 x 256 pixels around where the cell's middle at
		// bridge height shows are redrawn. (Not pinned: that the hits stop
		// at the first one that changes the bridge, after four at most.)
		bool redrawn = false;
		for (int i = 0; i < Drawing::DirtyAreas.Count; ++i) {
			redrawn = redrawn || Same(World::Dirty(i), expected);
		}
		Check("Apply100DamageAt: the redraw is 256 x 256 around the cell at bridge height", redrawn && expected.Width > 0);
		Check("Apply100DamageAt: no pending function is asked", calls.empty());
		Drawing::DirtyAreas.Count = 0;
		world.At(5, 5).FirstObject = nullptr;
	}

	// Ore included: each blast takes a tenth of its damage (10) from ore
	// that reacts to it (a ChainReaction overlay; ore needs a Tiberium
	// warhead).
	{
		static OverlayTypeClass oreType;
		static TiberiumClass ore;
		oreType.Tiberium = true;
		oreType.ChainReaction = true;
		oreType.ArrayIndex = 0;
		ore.ArrayIndex = 0;
		ore.Image = &oreType;
		ore.NumImages = 1;
		OverlayTypeClass * overlayItems[1] = {&oreType};
		LentArray<OverlayTypeClass *> lentOverlays(OverlayTypeClass::Array, overlayItems, 1);
		TiberiumClass * oreItems[1] = {&ore};
		TiberiumClass ** const savedOre = TiberiumClass::ArrayItems;
		int const savedOreCount = TiberiumClass::ArrayCount;
		TiberiumClass::ArrayItems = oreItems;
		TiberiumClass::ArrayCount = 1;
		c4.Tiberium = true;
		CellClass & under = world.At(5, 5);
		under.OverlayTypeIndex = 0;
		under.OverlayData = 60;
		action.Apply100DamageAt(nullptr, nullptr, nullptr, NoCell);
		CheckIs("Apply100DamageAt: the blasts include ore: five times a tenth of the damage is gone", under.OverlayData, 10);
		under.OverlayTypeIndex = -1;
		under.OverlayData = 0;
		c4.Tiberium = false;
		TiberiumClass::ArrayItems = savedOre;
		TiberiumClass::ArrayCount = savedOreCount;
		Drawing::DirtyAreas.Count = 0;
	}

	// An undefined waypoint: the blasts only, no bridge, no redraw.
	{
		CoordStruct nowhere;
		world.Scenario.GetWaypointCoords3D(&nowhere, 9);
		Witness witness;
		witness.Put(nowhere);
		CellClass * const there = MapClass::Instance.GetCellAt(
			CellStruct{static_cast<short>(nowhere.X / 256), static_cast<short>(nowhere.Y / 256)});
		blasts.clear();
		action.Value = 9;
		Check("Apply100DamageAt answers true for an undefined waypoint", action.Apply100DamageAt(nullptr, nullptr, nullptr, NoCell));
		int direct = 0;
		for (Blast const & blast : blasts) {
			direct += blast.Distance == 0 ? 1 : 0;
		}
		Check("Apply100DamageAt: the blasts happen for an undefined waypoint too", blasts.size() == 5 && direct == 1);
		Check("Apply100DamageAt: no redraw for an undefined waypoint", Drawing::DirtyAreas.Count == 0);
		there->FirstObject = nullptr;
	}
	world.Reset();
}

void TestMapCalls()
{
	static TActionClass action;
	world.Scenario.Waypoints[3] = CellStruct{6, 7};

	calls.clear();
	Check("GrowShroud answers true", action.GrowShroud(nullptr, nullptr, nullptr, NoCell));
	Check("GrowShroud: 0x4ACAC0 on the map", calls.size() == 1 && Was(0, 0x4ACAC0, {P(&DisplayClass::Instance)}));

	calls.clear();
	action.Value = 3;
	Check("ReduceTiberiumAt answers true", action.ReduceTiberiumAt(nullptr, nullptr, nullptr, NoCell));
	Check("ReduceTiberiumAt: the cell of waypoint Value", calls.size() == 1 && Was(0, 0x57B790, {Map(), 6, 7}));

	calls.clear();
	unsigned char const redraws = MapClass::Instance.Redraws;
	Check("ClearSmudges answers true", action.ClearSmudges(nullptr, nullptr, nullptr, NoCell));
	Check("ClearSmudges: 0x588AC0, then the sidebar is redrawn", calls.size() == 1 && Was(0, 0x588AC0, {Map()})
		&& MapClass::Instance.Redraws == static_cast<unsigned char>(redraws + 1));

	calls.clear();
	Check("JumpCameraHome answers true", action.JumpCameraHome(nullptr, nullptr, nullptr, NoCell));
	Check("JumpCameraHome: 0x7315A0", calls.size() == 1 && Was(0, 0x7315A0, {}));

	// Reshroud: as RevealAroundWaypoint moves the cell. Level 6 and a
	// bridge (four more): 10 levels, half 5: cell (1, 2), height 10 levels.
	world.Rules.RevealTriggerRadius = 4;
	houses.HouseA.Visionary = 0;
	world.At(6, 7).Level = 6;
	world.At(6, 7).Flags = 0x400;
	calls.clear();
	Check("Reshroud answers true", action.ReshroudMapAroundWaypoint(nullptr, nullptr, nullptr, NoCell));
	Check("Reshroud: the moved cell at the level's height, the rules' radius, then 0x578100", calls.size() == 2
		&& Was(0, 0x567F70, {Map(), 1 * 256 + 128, 2 * 256 + 128, InitialValues::g_b0e6e0 * 10, 4})
		&& Was(1, 0x578100, {Map()}));
	// No bridge, level 3: half 1 (toward zero).
	world.At(6, 7).Flags = 0;
	world.At(6, 7).Level = 3;
	calls.clear();
	action.ReshroudMapAroundWaypoint(nullptr, nullptr, nullptr, NoCell);
	Check("Reshroud: level 3 moves the cell by one", calls.size() == 2
		&& Was(0, 0x567F70, {Map(), 5 * 256 + 128, 6 * 256 + 128, InitialValues::g_b0e6e0 * 3, 4}));
	world.At(6, 7).Level = 0;
	// A visionary player: nothing.
	houses.HouseA.Visionary = 1;
	calls.clear();
	Check("Reshroud: nothing for a visionary player", action.ReshroudMapAroundWaypoint(nullptr, nullptr, nullptr, NoCell)
		&& calls.empty());
	houses.HouseA.Visionary = 0;
}

// The shroud flags of every cell of the world.
std::vector<unsigned> Flags()
{
	std::vector<unsigned> flags;
	for (int y = 0; y < World::Side; ++y) {
		for (int x = 0; x < World::Side; ++x) {
			flags.push_back(world.At(x, y).Flags);
		}
	}
	return flags;
}

void Shroud()
{
	++Unsorted::CurrentFrame;
	world.Tactical.VisibleCellCount = 0;
	for (int y = 0; y < World::Side; ++y) {
		for (int x = 0; x < World::Side; ++x) {
			world.At(x, y).Flags = static_cast<unsigned>(CellFlag::IsPlot);
			world.At(x, y).ShroudCounter = 0;
		}
	}
}

void TestRevealZone()
{
	static TActionClass action;
	world.Scenario.Waypoints[3] = CellStruct{5, 5};
	action.Value = 3;
	int const savedMode = SessionClass::Instance.GameMode;
	SessionClass::Instance.GameMode = 0;
	int const savedRedraw = MapClass::Instance.RedrawBitfield;
	MapClass::Instance.RedrawBitfield = 0;
	HouseClass * const player = &houses.HouseA;

	// A visionary player: nothing, not even the walk.
	player->Visionary = 1;
	calls.clear();
	Check("RevealZone: nothing for a visionary player", action.RevealZoneOfWaypoint(nullptr, nullptr, nullptr, NoCell)
		&& calls.empty());
	player->Visionary = 0;

	// The walk hands out an inner cell on level 6, a rim cell (another
	// zone: the rim is impassable) and nothing more. Only the inner cell
	// is revealed: half its level is 3, half of that 1, so from cell
	// (4, 4) at three levels' height, radius 2, twice (shroud, then
	// count). The same two reveals made here by hand give the same map.
	world.At(5, 5).Level = 6;
	Shroud();
	std::vector<unsigned> const before = Flags();
	CoordStruct where{4 * 256 + 128, 4 * 256 + 128, InitialValues::g_b0e6e0 * 3};
	MapClass::Instance.RevealArea2(&where, 2, player, false, false, false, true, false);
	MapClass::Instance.RevealArea2(&where, 2, player, false, false, false, true, true);
	std::vector<unsigned> const byHand = Flags();
	Check("revealing by hand uncovers something", byHand != before);

	Shroud();
	answers.ZoneCells = {&world.At(5, 5), &world.At(0, 8)};
	answers.ZoneNext = 0;
	calls.clear();
	Check("RevealZone answers true", action.RevealZoneOfWaypoint(nullptr, nullptr, nullptr, NoCell));
	Check("RevealZone: the walk is followed to its end", calls.size() == 3 && Count(0x578710) == 3);
	Check("RevealZone: the zone's cell is revealed from its moved place, the other zone's is not", Flags() == byHand);

	// The cell's own place and level would uncover something else.
	Shroud();
	CoordStruct plain{5 * 256 + 128, 5 * 256 + 128, InitialValues::g_b0e6e0 * 6};
	MapClass::Instance.RevealArea2(&plain, 2, player, false, false, false, true, false);
	MapClass::Instance.RevealArea2(&plain, 2, player, false, false, false, true, true);
	Check("the unmoved place at full height reveals another set of cells", Flags() != byHand);

	answers.ZoneCells.clear();
	world.At(5, 5).Level = 0;
	world.Reset();
	MapClass::Instance.RedrawBitfield = savedRedraw;
	SessionClass::Instance.GameMode = savedMode;
}

void TestResize()
{
	static TActionClass action;
	RectangleStruct const savedRect = MapClass::Instance.VisibleRect;
	FakeBuilding first, second;
	BuildingClass * all[2] = {&first, &second};
	LentArray<BuildingClass *> lent(BuildingClass::Array, all, 2);
	action.Param3 = savedRect.X + 1;
	action.Param4 = savedRect.Y;
	action.Param5 = savedRect.Width - 2;
	action.Param6 = savedRect.Height - 1;
	calls.clear();
	Check("ResizePlayerView answers true", action.ResizePlayerView(nullptr, nullptr, nullptr, NoCell));
	RectangleStruct const now = MapClass::Instance.VisibleRect;
	Check("ResizePlayerView: the playable area is the action's four numbers", now.X == savedRect.X + 1 && now.Y == savedRect.Y
		&& now.Width == savedRect.Width - 2 && now.Height == savedRect.Height - 1);
	// The radar first, 0x581F50 after the zones, then every building from
	// the last to the first.
	Check("ResizePlayerView: the radar, the map, then the buildings backwards", calls.size() == 4
		&& Was(0, 0x655990, {P(&RadarClass::Instance)}) && Was(1, 0x581F50, {Map()})
		&& Was(2, 0x70D990, {P(static_cast<TechnoClass *>(&second)), 1})
		&& Was(3, 0x70D990, {P(static_cast<TechnoClass *>(&first)), 1}));
	MapClass::Instance.VisibleRect = savedRect;
	world.Reset();
}

void TestMovies()
{
	static TActionClass action;
	Seams * const unused = nullptr;
	(void)unused;
	calls.clear();
	action.Value = 12;
	Check("PlayMovie answers true", action.PlayMovie(nullptr, nullptr, nullptr, NoCell));
	Check("PlayMovie: the mouse released, the movie, the mouse taken again", calls.size() == 7
		&& Was(0, 0x72DDB0, {}) && Was(1, 0x7B9930, {}) && Was(2, 0x6842F0, {0}) && Was(3, 0x5BF260, {12, -1, 1, 1, 1})
		&& Was(4, 0x6842F0, {1}) && Was(5, 0x7B9A60, {P(WWMouseClass::Instance)}) && Was(6, 0x72DEF0, {}));
	calls.clear();
	Check("PlayMovieInSidebar answers true", action.PlayMovieInSidebar(nullptr, nullptr, nullptr, NoCell));
	Check("PlayMovieInSidebar: the movie, no pause", calls.size() == 1 && Was(0, 0x5BF390, {12, 0}));
	calls.clear();
	Check("PlayMovieInSidebarPauseGame answers true", action.PlayMovieInSidebarPauseGame(nullptr, nullptr, nullptr, NoCell));
	Check("PlayMovieInSidebarPauseGame: the movie, paused", calls.size() == 1 && Was(0, 0x5BF390, {12, 1}));
}

unsigned slept = 0;
void RecordSleep(unsigned milliseconds) { slept += milliseconds; }

void TestZoom()
{
	static TActionClass action;
	void (*const savedSleep)(unsigned) = TActionClass::SystemSleep;
	TActionClass::SystemSleep = &RecordSleep;
	bool const declared = SetZoom(&world.Rules, &world.Tactical, 0.85, 0.25);
	if (!declared) {
		std::printf("note: RulesClass::ZoomInFactor / TacticalClass::ZoomInFactor are not declared; the zoom factor is not checked\n");
	}

	// In: the rules' factor, input locked, the cursor hidden, the screen
	// drawn, a second's sleep.
	Unsorted::UserInputLocked = false;
	world.Tactical.Redrawing = false;
	slept = 0;
	calls.clear();
	Check("ZoomIn answers true", action.ZoomIn(nullptr, nullptr, nullptr, NoCell));
	Check("ZoomIn: the input manager, the cursor hidden, the screen drawn", calls.size() == 3
		&& Was(0, 0x54F720, {P(InputManagerClass::Instance)}) && Was(1, 0x7B9610, {}) && Was(2, 0x4F4480, {Map()}));
	Check("ZoomIn: input locked, a redraw asked for, one second slept", Unsorted::UserInputLocked && world.Tactical.Redrawing
		&& slept == 1000);
	if (declared) {
		Check("ZoomIn: the view takes the rules' factor", ZoomOf(&world.Tactical) == 0.85);
	}

	// Out: factor 1, the lock back to the scenario's own, the cursor shown.
	world.Scenario.UserInputLocked = false;
	world.Tactical.Redrawing = false;
	slept = 0;
	calls.clear();
	Check("ZoomOut answers true", action.ZoomOut(nullptr, nullptr, nullptr, NoCell));
	Check("ZoomOut: the input manager, the cursor shown, the screen drawn", calls.size() == 3
		&& Was(0, 0x54F720, {P(InputManagerClass::Instance)}) && Was(1, 0x7B9750, {}) && Was(2, 0x4F4480, {Map()}));
	Check("ZoomOut: the lock is the scenario's own (off), a redraw, no sleep", !Unsorted::UserInputLocked
		&& world.Tactical.Redrawing && slept == 0);
	if (declared) {
		Check("ZoomOut: factor 1", ZoomOf(&world.Tactical) == 1.0);
	}
	world.Scenario.UserInputLocked = true;
	action.ZoomOut(nullptr, nullptr, nullptr, NoCell);
	Check("ZoomOut: the lock is the scenario's own (on)", Unsorted::UserInputLocked);
	world.Scenario.UserInputLocked = false;
	Unsorted::UserInputLocked = false;
	TActionClass::SystemSleep = savedSleep;

	// PauseScenarioFor: ScenarioClass::PauseFor with Value.
	int const savedMode = SessionClass::Instance.GameMode;
	SessionClass::Instance.GameMode = 0;
	world.Scenario.PauseCount = 0;
	action.Value = 0;
	Check("PauseScenarioFor answers true", action.PauseScenarioFor(nullptr, nullptr, nullptr, NoCell));
	Check("PauseScenarioFor: the game is paused once", world.Scenario.PauseCount == 1);
	ScenarioClass::EndPause();
	Check("the pause ends", world.Scenario.PauseCount == 0);
	SessionClass::Instance.GameMode = savedMode;
	world.Scenario.UserInputLocked = false;
	Unsorted::UserInputLocked = false;
}

void TestSidebar()
{
	static TActionClass action;
	TabClass & sidebar = TabClass::Instance;
	int const savedCount = sidebar.Tabs[2].CameoCount;

	sidebar.Tabs[2].CameoCount = 0;
	calls.clear();
	action.Value = 2;
	Check("SwitchToTab: false for a tab without cameos", !action.SwitchToTab(nullptr, nullptr, nullptr, NoCell) && calls.empty());
	sidebar.Tabs[2].CameoCount = 1;
	Check("SwitchToTab answers true", action.SwitchToTab(nullptr, nullptr, nullptr, NoCell));
	Check("SwitchToTab: tab Value", calls.size() == 1 && Was(0, 0x6A7590, {P(static_cast<SidebarClass *>(&sidebar)), 2}));
	calls.clear();
	action.Value = 4;
	Check("SwitchToTab: false above tab 3", !action.SwitchToTab(nullptr, nullptr, nullptr, NoCell));
	action.Value = -1;
	Check("SwitchToTab: false below tab 0", !action.SwitchToTab(nullptr, nullptr, nullptr, NoCell) && calls.empty());
	sidebar.Tabs[2].CameoCount = savedCount;

	// FlashCameo: the last type whose ID is TechnoID, case mattering.
	static UnitTypeClass first, twin, other;
	std::strcpy(first.ID, "HTNK");
	std::strcpy(twin.ID, "HTNK");
	std::strcpy(other.ID, "htnk");
	TechnoTypeClass * types[3] = {&first, &twin, &other};
	LentArray<TechnoTypeClass *> lent(TechnoTypeClass::Array, types, 3);
	std::strcpy(action.TechnoID, "HTNK");
	action.Value = 30;
	calls.clear();
	Check("FlashCameo answers true", action.FlashCameo(nullptr, nullptr, nullptr, NoCell));
	Check("FlashCameo: the last type of that ID, with Value", calls.size() == 1
		&& Was(0, 0x6AC5F0, {P(static_cast<SidebarClass *>(&sidebar)), P(static_cast<TechnoTypeClass *>(&twin)), 30}));
	calls.clear();
	std::strcpy(action.TechnoID, "HTNx");
	Check("FlashCameo: false without such a type", !action.FlashCameo(nullptr, nullptr, nullptr, NoCell) && calls.empty());
	action.TechnoID[0] = '\0';
}

void TestWeapons()
{
	static TActionClass action;
	world.Scenario.ClearWaypoints();
	world.Scenario.Waypoints[3] = CellStruct{5, 5};
	action.Waypoint = 3;
	static WarheadTypeClass warhead;
	static BulletTypeClass projectile;
	static WeaponTypeClass filler, weapon;
	weapon.Damage = 250;
	weapon.Warhead = &warhead;
	weapon.Projectile = &projectile;
	WeaponTypeClass * weapons[2] = {&filler, &weapon};
	LentArray<WeaponTypeClass *> lent(InitialValues::g_887568, weapons, 2);
	CellClass * const target = &world.At(5, 5);
	int const x = 5 * 256 + 128;
	int const bridge = InitialValues::g_b0e6d4;

	// FireWeaponAtWP: a warhead without animations: the blast only
	// (MapClass::DamageArea, the real function), at the waypoint's middle
	// on the ground: the witness standing exactly there is hit from
	// distance 0 with the weapon's damage and warhead, from nobody.
	{
		Cleanup cleanup;
		warhead.CellSpread = 1.0f;
		Witness witness;
		witness.Put(CoordStruct{x, x, 0});
		action.Value = 1;
		calls.clear();
		blasts.clear();
		Check("FireWeaponAtWP answers true", action.FireWeaponAtWP(nullptr, nullptr, nullptr, NoCell));
		Check("FireWeaponAtWP: one blast at the waypoint's middle with the weapon's damage and warhead", blasts.size() == 1
			&& blasts[0].Who == &witness && blasts[0].Distance == 0 && blasts[0].Damage == 250 && blasts[0].Warhead == &warhead
			&& blasts[0].Attacker == nullptr && blasts[0].House == nullptr);
		Check("FireWeaponAtWP: no animation without one in the warhead's list, no pending function",
			AnimClass::Array.Count == cleanup.Anims && calls.empty());
		// A witness a little off is not at the blast.
		witness.Location.X = x + 40;
		blasts.clear();
		action.FireWeaponAtWP(nullptr, nullptr, nullptr, NoCell);
		Check("FireWeaponAtWP: a witness 40 leptons off is hit from 40 leptons", blasts.size() == 1 && blasts[0].Distance == 40);
		witness.Location.X = x;
		// With an animation: made once (flags 0x2600) with 0x48ACE0's Z
		// adjustment for the position.
		static AnimTypeClass boom;
		Plain(boom);
		AnimTypeClass * list[1] = {&boom};
		LentArray<AnimTypeClass *> lentList(warhead.AnimList, list, 1);
		calls.clear();
		blasts.clear();
		action.FireWeaponAtWP(nullptr, nullptr, nullptr, NoCell);
		Check("FireWeaponAtWP: the warhead's animation at the waypoint", AnimClass::Array.Count == cleanup.Anims + 1
			&& AnimClass::Array.Items[cleanup.Anims]->Type == &boom && AnimClass::Array.Items[cleanup.Anims]->Location.X == x
			&& AnimClass::Array.Items[cleanup.Anims]->Location.Y == x && AnimClass::Array.Items[cleanup.Anims]->Location.Z == 0);
		Check("FireWeaponAtWP: 0x48ACE0 is asked for the position, and the blast follows", calls.size() == 1
			&& Was(0, 0x48ACE0, {x, x, 0}) && blasts.size() == 1 && blasts[0].Distance == 0);
		// Either bridge flag raises the place by the bridge height: the
		// animation shows where.
		target->FirstObject = nullptr;
		for (unsigned flags : {0x400u, 0x100u}) {
			target->Flags = flags;
			int const before = AnimClass::Array.Count;
			calls.clear();
			action.FireWeaponAtWP(nullptr, nullptr, nullptr, NoCell);
			Check("FireWeaponAtWP: a bridge higher on a bridge cell", AnimClass::Array.Count == before + 1
				&& AnimClass::Array.Items[before]->Location.Z == bridge && calls.size() == 1 && Was(0, 0x48ACE0, {x, x, bridge}));
			target->Flags = 0;
		}
		target->FirstObject = nullptr;
	}

	// PlayVoxelAnimAtWP: answers true; a voxel animation of type number
	// Value once the class can be made.
	{
		static VoxelAnimTypeClass voxelType;
		VoxelAnimTypeClass * voxelTypes[1] = {&voxelType};
		LentArray<VoxelAnimTypeClass *> lentVoxels(VoxelAnimTypeClass::Array, voxelTypes, 1);
		int const before = VoxelAnimClass::Array.Count;
		action.Value = 0;
		Check("PlayVoxelAnimAtWP answers true", action.PlayVoxelAnimAtWP(nullptr, nullptr, nullptr, NoCell));
		if (GameNewWorks<VoxelAnimClass>) {
			Check("PlayVoxelAnimAtWP: one voxel animation of the type", VoxelAnimClass::Array.Count == before + 1
				&& VoxelAnimClass::Array.Items[before]->Type == &voxelType);
		} else {
			std::printf("note: VoxelAnimClass is still abstract; PlayVoxelAnimAtWP makes nothing yet\n");
			Check("PlayVoxelAnimAtWP: nothing is made while the class is abstract", VoxelAnimClass::Array.Count == before);
		}
	}

	// The missiles. The velocity is (cos yaw x cos pitch, sin yaw x cos
	// pitch, sin pitch) x speed with the game's own table sine and cosine,
	// each product chopped.
	double const quarter = std::bit_cast<double>(0x3FF921C90FE8FBDAull);
	double const level = std::bit_cast<double>(0xBF19222D989F5E57ull);
	FakeBullet bullet;
	auto B = [&]() { return P(static_cast<BulletClass *>(&bullet)); };

	// NukeAtWP: the NukePayload weapon's projectile aimed at the cell,
	// speed 50, from 20000 leptons above, both angles the quarter turn,
	// speed -100: straight down.
	answers.WeaponIndex = 1;
	answers.Bullet = &bullet;
	bullet.SetWeaponType(nullptr);
	calls.clear();
	Check("NukeAtWP answers true", action.NukeAtWP(nullptr, nullptr, nullptr, NoCell));
	Check("NukeAtWP asks for the weapon NukePayload", std::strcmp(answers.WeaponName, "NukePayload") == 0);
	Check("NukeAtWP: the projectile at the cell, the weapon's damage and warhead, speed 50", calls.size() == 3
		&& Was(0, 0x773030, {})
		&& Was(1, 0x46B050, {P(&projectile), P(static_cast<AbstractClass *>(target)), 0, 250, P(&warhead), 50, 0})
		&& Was(2, 0x468670, {B()}));
	Check("NukeAtWP: the projectile is told its weapon", bullet.GetWeaponType() == &weapon);
	Check("NukeAtWP: it starts 20000 leptons above the target", answers.Source.X == x && answers.Source.Y == x
		&& answers.Source.Z == 20000);
	double const sq = Math::sin(quarter);
	double const cq = Math::cos(quarter);
	Check("NukeAtWP: the velocity", answers.Velocity.X == FPU::Chop_Multiply(FPU::Chop_Multiply(cq, cq), -100.0)
		&& answers.Velocity.Y == FPU::Chop_Multiply(FPU::Chop_Multiply(cq, sq), -100.0)
		&& answers.Velocity.Z == FPU::Chop_Multiply(sq, -100.0));
	// By hand: the angle is 0.00005 short of a quarter turn, so the sine
	// is 1 within the table's step and the cosine about its step (2.5
	// turns in 10,240 entries: 0.0015).
	Check("NukeAtWP: straight down at 100", answers.Velocity.Z <= -99.99 && answers.Velocity.Z >= -100.0
		&& answers.Velocity.X > -0.001 && answers.Velocity.X <= 0.0 && answers.Velocity.Y > -0.2 && answers.Velocity.Y <= 0.2);
	// Only the 0x100 flag counts as a bridge here.
	target->Flags = 0x400;
	action.NukeAtWP(nullptr, nullptr, nullptr, NoCell);
	Check("NukeAtWP: flag 0x400 is no bridge", answers.Source.Z == 20000);
	target->Flags = 0x100;
	action.NukeAtWP(nullptr, nullptr, nullptr, NoCell);
	Check("NukeAtWP: flag 0x100 is one", answers.Source.Z == 20000 + bridge);
	target->Flags = 0;
	// No projectile: false, nothing launched.
	answers.Bullet = nullptr;
	calls.clear();
	Check("NukeAtWP: false without a projectile", !action.NukeAtWP(nullptr, nullptr, nullptr, NoCell) && Count(0x468670) == 0);

	// ChemLauncherAtWP: the ChemLauncher weapon, speed 20, from the middle
	// of the launch cell 0x586AC0 names for the target cell, level toward
	// the quarter turn at 100.
	answers.Bullet = &bullet;
	answers.LaunchCell = CellStruct{3, 4};
	calls.clear();
	Check("ChemLauncherAtWP answers true", action.ChemLauncherAtWP(nullptr, nullptr, nullptr, NoCell));
	Check("ChemLauncherAtWP asks for the weapon ChemLauncher", std::strcmp(answers.WeaponName, "ChemLauncher") == 0);
	Check("ChemLauncherAtWP: the launch cell, the weapon, the projectile at speed 20", calls.size() == 4
		&& Was(0, 0x586AC0, {Map(), 5, 5, 0}) && Was(1, 0x773030, {})
		&& Was(2, 0x46B050, {P(&projectile), P(static_cast<AbstractClass *>(target)), 0, 250, P(&warhead), 20, 0})
		&& Was(3, 0x468670, {B()}));
	Check("ChemLauncherAtWP: from the middle of the launch cell at height 0", answers.Source.X == 3 * 256 + 128
		&& answers.Source.Y == 4 * 256 + 128 && answers.Source.Z == 0);
	double const cl = Math::cos(level);
	double const sl = Math::sin(level);
	Check("ChemLauncherAtWP: the velocity", answers.Velocity.X == FPU::Chop_Multiply(FPU::Chop_Multiply(cq, cl), 100.0)
		&& answers.Velocity.Y == FPU::Chop_Multiply(FPU::Chop_Multiply(sq, cl), 100.0)
		&& answers.Velocity.Z == FPU::Chop_Multiply(sl, 100.0));
	Check("ChemLauncherAtWP: level, along Y at 100", answers.Velocity.Y >= 99.99 && answers.Velocity.Y <= 100.0
		&& answers.Velocity.X >= 0.0 && answers.Velocity.X < 0.2 && answers.Velocity.Z > -0.2 && answers.Velocity.Z <= 0.0);
	answers.Bullet = nullptr;
	calls.clear();
	Check("ChemLauncherAtWP: false without a projectile", !action.ChemLauncherAtWP(nullptr, nullptr, nullptr, NoCell)
		&& Count(0x468670) == 0);
}

// The magnitude as the handler takes it, and the remainder C++ gives.
int Mag(int value)
{
	return value < 0 ? static_cast<int>(0u - static_cast<unsigned>(value)) : value;
}

void TestMeteors()
{
	static TActionClass action;
	world.Scenario.ClearWaypoints();
	world.Scenario.Waypoints[3] = CellStruct{5, 5};
	action.Waypoint = 3;
	static AnimTypeClass small, large;
	Plain(small);
	Plain(large);
	AnimTypeClass * types[2] = {&small, &large};
	AnimTypeClass ** const savedItems = AnimTypeClass::ArrayItems;
	int const savedCount = AnimTypeClass::ArrayCount;
	AnimTypeClass::ArrayItems = types;
	AnimTypeClass::ArrayCount = 2;
	answers.LargeMeteor = 1;
	answers.SmallMeteor = 0;
	static int const sizes[4] = {1, 5, 9, 15};
	int const x = 5 * 256 + 128;

	for (int size = 0; size < 4; ++size) {
		Cleanup cleanup;
		world.Scenario.Random = Randomizer(900u + static_cast<unsigned>(size));
		Randomizer twin(900u + static_cast<unsigned>(size));
		action.Value = size;
		calls.clear();
		Check("StartMeteorShower answers true", action.StartMeteorShower(nullptr, nullptr, nullptr, NoCell));
		Check("StartMeteorShower: both meteor types are looked up, the large one first", calls.size() == 2
			&& Was(0, 0x422B20, {1}) && Was(1, 0x422B20, {0}));
		int const count = Mag(twin.Random()) % 3 + sizes[size];
		CheckIs("StartMeteorShower: 0 to 2 meteors and the size's own number", AnimClass::Array.Count - cleanup.Anims, count);
		bool placed = AnimClass::Array.Count - cleanup.Anims == count;
		for (int i = 0; i < count && placed; ++i) {
			int const dx = twin.Random() % (count * 70);
			int const dy = twin.Random() % (count * 70);
			bool const odd = Mag(twin.Random()) % 2 != 0;
			AnimClass const * const meteor = AnimClass::Array.Items[cleanup.Anims + i];
			placed = meteor->Location.X == x + dx && meteor->Location.Y == x + dy && meteor->Type == (odd ? &large : &small);
		}
		Check("StartMeteorShower: each within 70 leptons per meteor of the waypoint, large on an odd draw", placed);
	}
	// A size outside the table adds nothing; a name that is no animation
	// makes no meteor (the draws still happen).
	{
		Cleanup cleanup;
		world.Scenario.Random = Randomizer(77u);
		Randomizer twin(77u);
		action.Value = 4;
		action.StartMeteorShower(nullptr, nullptr, nullptr, NoCell);
		CheckIs("StartMeteorShower: a size outside 0..3 adds none", AnimClass::Array.Count - cleanup.Anims, Mag(twin.Random()) % 3);
	}
	{
		Cleanup cleanup;
		answers.LargeMeteor = -1;
		answers.SmallMeteor = -1;
		world.Scenario.Random = Randomizer(78u);
		action.Value = 1;
		Check("StartMeteorShower answers true without the types", action.StartMeteorShower(nullptr, nullptr, nullptr, NoCell));
		Check("StartMeteorShower: no meteor for a name that is no animation", AnimClass::Array.Count == cleanup.Anims);
		Randomizer twin(78u);
		int const count = Mag(twin.Random()) % 3 + 5;
		for (int i = 0; i < count * 3; ++i) {
			twin.Random();
		}
		Check("StartMeteorShower: the draws are made all the same", world.Scenario.Random.Random() == twin.Random());
	}
	answers.LargeMeteor = 0;
	AnimTypeClass::ArrayItems = savedItems;
	AnimTypeClass::ArrayCount = savedCount;
}

void TestCrate()
{
	static TActionClass action;
	world.Scenario.ClearWaypoints();
	world.Scenario.Waypoints[3] = CellStruct{7, 7};
	action.Waypoint = 3;
	action.Value = 3;
	MapClass & map = MapClass::Instance;
	float const savedCost = GroundType::Array[static_cast<int>(LandType::Clear)].Cost[1];
	GroundType::Array[static_cast<int>(LandType::Clear)].Cost[1] = 1.0f;
	static OverlayTypeClass crateType;
	static OverlayTypeClass * overlayItems[1] = {&crateType};
	LentArray<OverlayTypeClass *> lentOverlays(OverlayTypeClass::Array, overlayItems, 1);
	crateType.ArrayIndex = 0;
	world.Rules.WoodCrateImg = &crateType;
	world.Rules.WaterCrateImg = &crateType;
	world.Rules.CrateRegen = 1.0;

	// Every crate in use: MapClass::PlacePowerupCrate refuses, and so
	// does the action.
	for (Crate & crate : map.Crates) {
		crate.Location = CellStruct{1, 1};
	}
	Check("CrateAtWP: false when no crate can be placed", !action.CrateAtWP(nullptr, nullptr, nullptr, NoCell));
	// One free crate: it takes the waypoint's cell, the powerup is Value.
	map.Crates[9].Location = CellStruct{0, 0};
	Check("CrateAtWP answers true", action.CrateAtWP(nullptr, nullptr, nullptr, NoCell));
	Check("CrateAtWP: a crate of kind Value on the waypoint's cell", map.Crates[9].Location.X == 7
		&& map.Crates[9].Location.Y == 7 && world.At(7, 7).OverlayData == 3);
	for (Crate & crate : map.Crates) {
		crate.Location = CellStruct{0, 0};
	}
	world.At(7, 7).OverlayData = 0;
	world.At(7, 7).OverlayTypeIndex = -1;
	GroundType::Array[static_cast<int>(LandType::Clear)].Cost[1] = savedCost;
}

} // namespace

int main()
{
	static World theWorld;
	worldPointer = &theWorld;
	static Houses theHouses;
	housesPointer = &theHouses;
	Seams seams;

	TestWeather();
	TestDamage();
	TestMapCalls();
	TestRevealZone();
	TestResize();
	TestMovies();
	TestZoom();
	TestSidebar();
	// ObjectClass::Unlimbo places nothing unless the game is active: the
	// animations these two make are placed.
	Game::IsActive = true;
	TestWeapons();
	TestMeteors();
	Game::IsActive = false;
	TestCrate();

	if (W10a::failures != 0) {
		std::printf("%d failure(s)\n", W10a::failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
