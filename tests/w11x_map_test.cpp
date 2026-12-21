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
// VERIFIES 0x6A7590 (SidebarClass::SetTab)
// VERIFIES 0x6AC5F0 (SidebarClass::FlashCameo)
// VERIFIES 0x773030 (WeaponTypeClass::FindIndex)
// VERIFIES 0x7315A0 (TacticalClass::JumpToPlayerBase)
// (The four callees through the actions above: the tab and the flash by
// hand from the disassembly; the weapons found by an ID of another case;
// the camera against TacticalClass::SetTacticalPosition called by hand on
// the construction yard's coordinates.)
// Expected values worked out by hand from the disassembly; the meteor
// positions and the two missile velocities come from a model in the test
// (a second generator with the same seed; the game's own sine and cosine
// multiplied in the executable's order), with bounds worked out by hand.
// The callees that are not converted are pending seams whose calls the
// tests record (w11x_world.h).
#include "ini/cciniclass.h"
#include "library/delta1.h"
#include "library/library.h"
#include "lighting/lightsourceclass.h"
#include "scenario/scenarioclass.h"
#include "w11x_world.h"
#include "w12a_typerules.h"
#include "w11y_common.h"
#include "w12u_relit.h"
#include "w15a_videostage.h"
#include "w27_shroudstandin.h"

#include "anim/animclass.h"
#include "audio/vocclass.h"
#include "audio/voxclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "bullettype/bullettypeclass.h"
#include "convert/colorscheme.h"
#include "convert/convertclass.h"
#include "crate/crate.h"
#include "drawing/drawing.h"
#include "game/globals.h"
#include "game/gameoptionsclass.h"
#include "graphics/abuffer.h"
#include "graphics/surface.h"
#include "graphics/zbuffer.h"
#include "lighting/lightconvertclass.h"
#include "movie/movie.h"
#include "platform/com.h"
#include "radar/radarclass.h"
#include "runtime/fixes.h"
#include "smudge/smudgetypeclass.h"
#include "display/displayclass.h"
#include "overlay/overlayclass.h"
#include "runtime/fpu.h"
#include "runtime/gamenew.h"
#include "runtime/math.h"
#include "session/sessionclass.h"
#include "super/chronoscreeneffect.h"
#include "super/lightningstorm.h"
#include "trigger/destroyedobjects.h"
#include "types/tiberiumclass.h"
#include "types/warheadtypeclass.h"
#include "types/weapontypeclass.h"
#include "unittype/unittypeclass.h"
#include "voxelanim/voxelanimclass.h"
#include "voxelanim/voxelanimtypeclass.h"
#include "ui/ownerdraw.h"

#include <array>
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

// One LightConvertClass in LightConvertClass::Array (a scheme's, made on
// a surface of 16-bit pixels as the game makes them), for seeing the light
// ScenarioClass::RecalcLighting hands on.
class FakeScreen : public Surface
{
public:
	void * Lock(int, int) override { return nullptr; }
	bool Unlock() override { return true; }
	int GetBytesPerPixel() const override { return 2; }
};

// A surface of a given size without pixels (the composite surface the
// chrono screen effect's snapshot is made after).
class Picture : public Surface
{
public:
	Picture(int width, int height) : Surface(width, height) {}
	void * Lock(int, int) override { return nullptr; }
	bool Unlock() override { return true; }
};

struct Lights
{
	Lights()
	{
		Drawing::RedShiftLeft = 11;
		Drawing::RedShiftRight = 3;
		Drawing::GreenShiftLeft = 5;
		Drawing::GreenShiftRight = 2;
		Drawing::BlueShiftLeft = 0;
		Drawing::BlueShiftRight = 3;
		Drawing::HalfbrightMask = 0x7BEF;
		Drawing::QuarterbrightMask = 0x39E7;
		Drawing::ColorMode = -1;
		LightConvertClass::ColorMode = -1;
		SavedPrimary = ScreenSurface::Primary;
		ScreenSurface::Primary = &Screen;
		Scheme = new ColorScheme("Lit", ColorStruct{1, 2, 3}, FileSystem::TEMPERAT_PAL, FileSystem::TEMPERAT_PAL, 1, false);
		LightConvertClass::Array.AddItem(Scheme->LightConvert);
	}
	~Lights()
	{
		LightConvertClass::Array.RemoveItem(LightConvertClass::Array.Count - 1);
		delete Scheme;
		ScreenSurface::Primary = SavedPrimary;
	}
	bool LitWith(int red, int green, int blue) const
	{
		LightConvertClass const * const light = Scheme->LightConvert;
		return light != nullptr && light->Color1[0] == red && light->Color1[1] == green && light->Color1[2] == blue
			&& !light->Tinted;
	}
	FakeScreen Screen;
	Surface * SavedPrimary;
	ColorScheme * Scheme;
};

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

	// LightningStorm::Strike is converted: one cloud of the rules' only
	// cloud type over the middle of the waypoint's cell, listed as
	// manifesting.
	{
		Cleanup cleanup;
		static W11y::Shape boltPicture(30, 40, 1);
		static AnimTypeClass bolt, cloud;
		Plain(bolt);
		Plain(cloud);
		bolt.Image = boltPicture.Get();
		AnimTypeClass * bolts[1] = {&bolt};
		AnimTypeClass * clouds[1] = {&cloud};
		LentArray<AnimTypeClass *> lentBolts(world.Rules.WeatherConBolts, bolts, 1);
		LentArray<AnimTypeClass *> lentClouds(world.Rules.WeatherConClouds, clouds, 1);
		int const manifesting = LightningStorm::CloudsManifesting.Count;
		int const present = LightningStorm::CloudsPresent.Count;
		Game::IsActive = true; // an animation is placed only in a running game
		int layerCounts[5];
		for (int i = 0; i < 5; ++i) {
			layerCounts[i] = LayerArray[i].Count;
		}
		calls.clear();
		action.Waypoint = 3;
		Check("LightningStrikeAt answers true", action.LightningStrikeAt(nullptr, nullptr, nullptr, NoCell));
		AnimClass const * const made = AnimClass::Array.Count == cleanup.Anims + 1 ? AnimClass::Array.Items[cleanup.Anims] : nullptr;
		Check("LightningStrikeAt: one cloud over the waypoint's cell", made != nullptr && made->Type == &cloud
			&& made->Location.X == 6 * 256 + 128 && made->Location.Y == 7 * 256 + 128
			&& LightningStorm::CloudsManifesting.Count == manifesting + 1
			&& LightningStorm::CloudsManifesting.Items[manifesting] == made);
		LightningStorm::CloudsManifesting.Count = manifesting;
		LightningStorm::CloudsPresent.Count = present;
		Game::IsActive = false;
		// The cloud leaves the display's layers with the test (the
		// cleanup's Limbo leaves an animation listed).
		for (int i = 0; i < 5; ++i) {
			LayerArray[i].Count = layerCounts[i];
		}
	}

	// LightningStorm::Start is converted: with a deferment it only books
	// the storm (place, owner, deferment, duration). The undefined cell
	// (0, 0) is the zero cell Start replaces by a legal one drawn from
	// the scenario's generator (the row first): a twin generator and the
	// map's own legality test give the expected cell.
	auto booked = [](CellStruct cell, HouseClass * owner, int wantDeferment, int wantDuration) {
		return LightningStorm::Coords.X == cell.X && LightningStorm::Coords.Y == cell.Y && LightningStorm::Owner == owner
			&& LightningStorm::Deferment == wantDeferment && LightningStorm::Duration == wantDuration
			&& !LightningStorm::Active;
	};
	LightningStorm::Active = false;
	LightningStorm::Deferment = 0;
	LightningStorm::Duration = -1;
	LightningStorm::Owner = nullptr;
	// The draw is bounded by the map's cell bounds (the test map's 16 x 16
	// cells; left as zero the draw would never end, as in the game).
	LTRBStruct const savedBounds = MapClass::Instance.MapCoordBounds;
	MapClass::Instance.MapCoordBounds = LTRBStruct{0, 0, World::Side - 1, World::Side - 1};
	world.Scenario.Random = Randomizer(321u);
	Randomizer twin(321u);
	CellStruct drawn{InitialValues::g_b0e680, InitialValues::g_b0e682};
	while (!MapClass::Instance.CoordinatesLegal(drawn)) {
		short const y = static_cast<short>(twin.RandomRanged(0, MapClass::Instance.MapCoordBounds.Bottom));
		short const x = static_cast<short>(twin.RandomRanged(0, MapClass::Instance.MapCoordBounds.Right));
		drawn = CellStruct{x, y};
	}
	calls.clear();
	action.Value = 123;
	Check("LightningStormStart answers true", action.LightningStormStart(&houses.HouseB, nullptr, nullptr, NoCell));
	if (declared) {
		Check("LightningStormStart: Value frames, the rules' deferment, a drawn place, for nobody",
			booked(drawn, nullptr, deferment, 123));
	}
	// At a waypoint: the rules' duration and deferment, the waypoint's
	// cell, for the acting house.
	calls.clear();
	Check("LightningStormAtWP answers true", action.LightningStormAtWP(&houses.HouseB, nullptr, nullptr, NoCell));
	if (declared) {
		Check("LightningStormAtWP: the rules' duration and deferment, the cell, the house",
			booked(CellStruct{6, 7}, &houses.HouseB, deferment, duration));
	}
	// While a storm is under way both refuse.
	LightningStorm::Active = true;
	LightningStorm::Coords = CellStruct{1, 1};
	calls.clear();
	Check("LightningStormStart: false during a storm", !action.LightningStormStart(nullptr, nullptr, nullptr, NoCell));
	Check("LightningStormAtWP: false during a storm", !action.LightningStormAtWP(nullptr, nullptr, nullptr, NoCell));
	Check("no storm is started during a storm", LightningStorm::Coords.X == 1 && LightningStorm::Coords.Y == 1);
	LightningStorm::Active = false;
	LightningStorm::Deferment = 0;
	LightningStorm::Duration = -1;
	LightningStorm::Owner = nullptr;
	MapClass::Instance.MapCoordBounds = savedBounds;

	// The tints: ten times the new value for that colour with the map's
	// other two, then the map remembers the value. ScenarioClass::
	// RecalcLighting is converted: a LightConvert of the list remembers
	// the light it was given (untinted: Color1), the cells' lighting
	// (0x4AE4C0, a walk over the map's cells) is redone once and the
	// sidebar redrawn.
	Lights lights;
	CellsRelit relit(world.At(5, 5));
	world.Scenario.NormalLighting.Tint = LightingTint{11, 22, 33};
	calls.clear();
	action.Value = 7;
	MapClass::Instance.RedrawBitfield = 0;
	Check("SetTintRed answers true", action.SetTintRed(nullptr, nullptr, nullptr, NoCell));
	Check("SetTintRed: 70, 220, 330, no tint flag", lights.LitWith(70, 220, 330) && calls.empty()
		&& relit.Count() == 1 && MapClass::Instance.RedrawBitfield == 1);
	Check("SetTintRed: red remembered", world.Scenario.NormalLighting.Tint.Red == 7
		&& world.Scenario.NormalLighting.Tint.Green == 22 && world.Scenario.NormalLighting.Tint.Blue == 33);
	calls.clear();
	action.Value = 8;
	Check("SetTintGreen answers true", action.SetTintGreen(nullptr, nullptr, nullptr, NoCell));
	Check("SetTintGreen: 70, 80, 330", lights.LitWith(70, 80, 330) && calls.empty() && relit.Count() == 2);
	Check("SetTintGreen: green remembered", world.Scenario.NormalLighting.Tint.Red == 7
		&& world.Scenario.NormalLighting.Tint.Green == 8 && world.Scenario.NormalLighting.Tint.Blue == 33);
	calls.clear();
	action.Value = 9;
	Check("SetTintBlue answers true", action.SetTintBlue(nullptr, nullptr, nullptr, NoCell));
	Check("SetTintBlue: 70, 80, 90", lights.LitWith(70, 80, 90) && calls.empty() && relit.Count() == 3);
	Check("SetTintBlue: blue remembered", world.Scenario.NormalLighting.Tint.Blue == 9
		&& world.Scenario.NormalLighting.Tint.Green == 8);

	// Library Delta 3 (Phobos 0.3): after a retint the cells' converts are
	// made again (DisplayClass::ResetAllLighting), so a cell lit by a red
	// light keeps the light's colour; under Delta 2 its convert is left
	// with the bare map tint the action wrote into every convert. The
	// fixture's scheme convert is kept out of the rebuild's reach (it
	// deletes the list's converts) and put back after.
	{
		LightingTint const savedTint = world.Scenario.NormalLighting.Tint;
		int const savedDetail = GameOptionsClass::Instance.DetailLevel;
		GameOptionsClass::Instance.DetailLevel = 2;
		LightConvertClass::Array.RemoveItem(LightConvertClass::Array.Count - 1);
		LightSourceClass * const light = new LightSourceClass(5 * 256 + 128, 5 * 256 + 128, 0, 300, 100, 1000, 0, 0);
		CellClass & lit = world.At(5, 5);
		// The colour the cell's convert is to have: the cell's own (the map
		// tint and the lights) as the game rounds it.
		auto const due = [](CellClass & cell) {
			int scale, shares, ambient, normal, terrain, red, green, blue;
			cell.ProcessColourComponents(&scale, &shares, &ambient, &normal, &terrain, &red, &green, &blue);
			ScenarioClass::ScenarioLighting(&red, &green, &blue);
			return std::array<int, 3>{red, green, blue};
		};
		auto const shown = [](CellClass const & cell) {
			LightConvertClass const * const convert = cell.LightConvert;
			return convert != nullptr ? std::array<int, 3>{convert->Color1[0], convert->Color1[1], convert->Color1[2]}
				: std::array<int, 3>{-1, -1, -1};
		};
		for (Library::Id const id : {Library::Id::Delta2, Library::Id::Delta3}) {
			bool const delta3 = id == Library::Id::Delta3;
			Library::Clear();
			Library::Select(id);
			world.Scenario.NormalLighting.Tint = LightingTint{50, 50, 50};
			light->Activate(false);
			std::array<int, 3> const before = due(lit);
			Check(delta3 ? "delta3 retint: the red light shows" : "delta2 retint: the red light shows",
				shown(lit) == before && before[0] > before[1]);
			action.Value = 60;
			action.SetTintRed(nullptr, nullptr, nullptr, NoCell);
			std::array<int, 3> const after = due(lit);
			if (delta3) {
				Check("delta3 retint: the light kept", shown(lit) == after && after[0] > 600);
				Check("delta3 retint: an unlit cell the new tint", shown(world.At(8, 8)) == due(world.At(8, 8))
					&& due(world.At(8, 8))[0] > due(world.At(8, 8))[1]);
			} else {
				Check("delta2 retint: the light lost, the bare tint", shown(lit) == (std::array<int, 3>{600, 500, 500}));
			}
			light->Deactivate(false);
		}
		Library::Clear();
		delete light;
		LightConvertClass::Array.AddItem(lights.Scheme->LightConvert);
		GameOptionsClass::Instance.DetailLevel = savedDetail;
		world.Scenario.NormalLighting.Tint = savedTint;
	}

	// ChronoScreenEffect::Start is converted (wave 12a): its effects are
	// read. The snapshot is a DSurface (0x4BA5A0, converted in wave 13a)
	// of the composite surface's size in system memory (it asks DirectDraw
	// unchecked, so a DirectDraw object that makes no surface is lent: it
	// has no pixels and the copy from the composite does nothing; the copy
	// is read in w12a_chronoscreen_test.cpp); the
	// effect runs for Value frames; the input is locked (the cursor hidden
	// and the input manager's two message pumps, 0x5D4D50, each peeking once,
	// recorded).
	Picture composite(300, 200);
	Surface * const savedComposite = DSurface::Composite;
	DSurface::Composite = &composite;
	bool const voices = VocClass::VoicesEnabled;
	int const disabled = VoxClass::DisableCount;
	bool const locked = world.Scenario.UserInputLocked;
	bool const lockedToo = Unsorted::UserInputLocked;
	world.Scenario.UserInputLocked = false;
	// The pump runs only with a window (since wave 14b): a stand-in here.
	void * const pumpWindow = Game::hWnd;
	int windowStandIn = 0;
	Game::hWnd = &windowStandIn;
	calls.clear();
	action.Value = 55;
	FakeDirectDraw directDraw;
	Platform::IDirectDraw * const savedDirectDraw = Platform::DirectDraw;
	Platform::DirectDraw = &directDraw;
	Check("SetChronoScreenEffectState answers true", action.SetChronoScreenEffectState(nullptr, nullptr, nullptr, NoCell));
	Platform::DirectDraw = savedDirectDraw;
	Check("SetChronoScreenEffectState: the effect runs for Value frames", ChronoScreenEffect::Status == 1
		&& ChronoScreenEffect::Duration == 55 && ChronoScreenEffect::FullDuration == 55);
	auto const * const snapshot = dynamic_cast<DSurface const *>(ChronoScreenEffect::Snapshot);
	Check("SetChronoScreenEffectState: the snapshot made at the composite's size in system memory", snapshot != nullptr
		&& snapshot->GetWidth() == 300 && snapshot->GetHeight() == 200 && snapshot->VideoSurfaceDescription != nullptr
		&& snapshot->VideoSurfaceDescription->Caps == Platform::DDSCAPS_SYSTEMMEMORY && calls.size() == 3);
	Check("SetChronoScreenEffectState: the input locked", world.Scenario.UserInputLocked && !ChronoScreenEffect::InputWasLocked
		&& Was(0, 0x7B9610, {}) && Was(1, 0x53E770, {0}) && Was(2, 0x53E770, {0}));
	Game::hWnd = pumpWindow;
	CheckIs("SetChronoScreenEffectState: the announcer disabled", VoxClass::DisableCount, disabled + 1);
	ChronoScreenEffect::Status = 0;
	delete ChronoScreenEffect::Snapshot;
	ChronoScreenEffect::Snapshot = nullptr;
	DSurface::Composite = savedComposite;
	VocClass::VoicesEnabled = voices;
	VoxClass::DisableCount = disabled;
	world.Scenario.UserInputLocked = locked;
	Unsorted::UserInputLocked = lockedToo;
	calls.clear();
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
		TiberiumClass ** const savedOre = TiberiumClass::Array.Items;
		int const savedOreCount = TiberiumClass::Array.Count;
		TiberiumClass::Array.Items = oreItems;
		TiberiumClass::Array.Count = 1;
		c4.Tiberium = true;
		CellClass & under = world.At(5, 5);
		under.OverlayTypeIndex = 0;
		under.OverlayData = 60;
		action.Apply100DamageAt(nullptr, nullptr, nullptr, NoCell);
		CheckIs("Apply100DamageAt: the blasts include ore: five times a tenth of the damage is gone", under.OverlayData, 10);
		under.OverlayTypeIndex = -1;
		under.OverlayData = 0;
		c4.Tiberium = false;
		TiberiumClass::Array.Items = savedOre;
		TiberiumClass::Array.Count = savedOreCount;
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

	// DisplayClass::GrowShroud is converted: a mapped cell still in fog
	// is shrouded again; the sidebar is redrawn (mode 1).
	unsigned const mapped = static_cast<unsigned>(AltCellFlag::Mapped);
	world.At(6, 7).AltFlags = mapped;
	MapClass::Instance.RedrawBitfield = 0;
	calls.clear();
	Check("GrowShroud answers true", action.GrowShroud(nullptr, nullptr, nullptr, NoCell));
	Check("GrowShroud: the fogged mapped cell is shrouded, the sidebar redrawn", (world.At(6, 7).AltFlags & mapped) == 0
		&& MapClass::Instance.RedrawBitfield == 1);
	world.Reset();

	// MapClass::ReduceTiberiumAround is converted: the cell of waypoint
	// Value loses one step of ore for each of the 109 offsets within five
	// cells (by hand: i * i + j * j < 36 over -5..5), its neighbour none.
	{
		static OverlayTypeClass overlays[2];
		static OverlayTypeClass * overlayItems[2] = {&overlays[0], &overlays[1]};
		overlays[0].ArrayIndex = 0;
		overlays[1].ArrayIndex = 1;
		overlays[1].Tiberium = true;
		LentArray<OverlayTypeClass *> lentOverlays(OverlayTypeClass::Array, overlayItems, 2);
		static TiberiumClass ore;
		ore.ArrayIndex = 0;
		ore.Image = &overlays[1];
		ore.NumImages = 1;
		TiberiumClass * oreItems[1] = {&ore};
		TiberiumClass ** const savedOre = TiberiumClass::Array.Items;
		int const savedOreCount = TiberiumClass::Array.Count;
		TiberiumClass::Array.Items = oreItems;
		TiberiumClass::Array.Count = 1;
		for (int x : {5, 6}) {
			world.At(x, 7).OverlayTypeIndex = 1;
			world.At(x, 7).OverlayData = 200;
		}
		calls.clear();
		action.Value = 3;
		Check("ReduceTiberiumAt answers true", action.ReduceTiberiumAt(nullptr, nullptr, nullptr, NoCell));
		Check("ReduceTiberiumAt: the cell of waypoint Value", world.At(6, 7).OverlayData == 200 - 109
			&& world.At(5, 7).OverlayData == 200);
		TiberiumClass::Array.Items = savedOre;
		TiberiumClass::Array.Count = savedOreCount;
		world.Reset();
	}

	// MapClass::ClearAllSmudges is converted: a one-cell smudge goes.
	{
		static SmudgeTypeClass crater;
		crater.Width = 1;
		crater.Height = 1;
		SmudgeTypeClass * smudges[1] = {&crater};
		LentArray<SmudgeTypeClass *> lentSmudges(SmudgeTypeClass::Array, smudges, 1);
		world.At(6, 7).SmudgeTypeIndex = 0;
		world.At(6, 7).SmudgeData = 0;
		calls.clear();
		unsigned char const redraws = MapClass::Instance.Redraws;
		Check("ClearSmudges answers true", action.ClearSmudges(nullptr, nullptr, nullptr, NoCell));
		Check("ClearSmudges: the smudge is gone, then the sidebar is redrawn", world.At(6, 7).SmudgeTypeIndex == -1
			&& MapClass::Instance.Redraws == static_cast<unsigned char>(redraws + 1));
		world.Reset();
	}

	// TacticalClass::JumpToPlayerBase is converted: the view is put where
	// TacticalClass::SetTacticalPosition puts it for the player's
	// construction yard (worked out by calling it by hand first).
	{
		static BuildingTypeClass yardType;
		yardType.ConstructionYard = true;
		FakeBuilding yard;
		yard.Type = &yardType;
		yard.InLimbo = false;
		yard.Location = CoordStruct{4 * 256 + 128, 9 * 256 + 128, 0};
		BuildingClass * buildings[1] = {&yard};
		LentArray<BuildingClass *> lentBuildings(houses.HouseA.Buildings, buildings, 1);
		CoordStruct where;
		yard.GetCoords(&where);
		world.Tactical.SetTacticalPosition(&where);
		Point2D const expected = world.Tactical.TacticalCoord1;
		world.Tactical.TacticalCoord1 = Point2D{-1, -1};
		calls.clear();
		Check("JumpCameraHome answers true", action.JumpCameraHome(nullptr, nullptr, nullptr, NoCell));
		Check("JumpCameraHome: the view on the player's construction yard", world.Tactical.TacticalCoord1.X == expected.X
			&& world.Tactical.TacticalCoord1.Y == expected.Y);
		world.Reset();
		Retire(yard); // the destructor is real (tests/fakes.h)
	}

	// Reshroud: as RevealAroundWaypoint moves the cell. Level 6 and a
	// bridge (four more): 10 levels, half 5: cell (1, 2), height 10 levels.
	// MapClass::ReshroudArea and ApplyReshroud are converted: the action
	// leaves the cells as the two calls made by hand with that place and
	// the rules' radius leave them.
	auto shroudOf = []() {
		std::vector<long long> state;
		for (int y = 0; y < World::Side; ++y) {
			for (int x = 0; x < World::Side; ++x) {
				CellClass const & cell = world.At(x, y);
				state.push_back(cell.ShroudCounter);
				state.push_back(cell.AltFlags);
				state.push_back(cell.Flags);
				state.push_back(cell.Visibility);
			}
		}
		return state;
	};
	// The world as it starts: open ground, nothing shrouded, the
	// waypoint's cell at `level` with `flags`.
	auto fresh = [](int level, unsigned flags) {
		world.Reset();
		for (int y = 0; y < World::Side; ++y) {
			for (int x = 0; x < World::Side; ++x) {
				CellClass & cell = world.At(x, y);
				cell.ShroudCounter = 0;
				cell.AltFlags = static_cast<unsigned>(AltCellFlag::Mapped) | static_cast<unsigned>(AltCellFlag::NoFog);
				cell.Visibility = 0;
			}
		}
		world.At(6, 7).Level = static_cast<char>(level);
		world.At(6, 7).Flags = flags;
	};
	auto reshroudByHand = [&shroudOf](CoordStruct const & where) {
		MapClass::Instance.ReshroudArea(&where, 4);
		MapClass::Instance.ApplyReshroud();
		return shroudOf();
	};
	world.Rules.RevealTriggerRadius = 4;
	houses.HouseA.Visionary = 0;
	fresh(6, 0x400);
	std::vector<long long> const untouched = shroudOf();
	std::vector<long long> const moved = reshroudByHand(CoordStruct{1 * 256 + 128, 2 * 256 + 128, InitialValues::g_b0e6e0 * 10});
	fresh(6, 0x400);
	calls.clear();
	Check("Reshroud answers true", action.ReshroudMapAroundWaypoint(nullptr, nullptr, nullptr, NoCell));
	Check("Reshroud: the moved cell at the level's height, the rules' radius", shroudOf() == moved && moved != untouched);
	// No bridge, level 3: half 1 (toward zero).
	fresh(3, 0);
	std::vector<long long> const once = reshroudByHand(CoordStruct{5 * 256 + 128, 6 * 256 + 128, InitialValues::g_b0e6e0 * 3});
	fresh(3, 0);
	action.ReshroudMapAroundWaypoint(nullptr, nullptr, nullptr, NoCell);
	Check("Reshroud: level 3 moves the cell by one", shroudOf() == once);
	fresh(0, 0);
	std::vector<long long> const plain = shroudOf();
	// A visionary player: nothing.
	houses.HouseA.Visionary = 1;
	calls.clear();
	Check("Reshroud: nothing for a visionary player", action.ReshroudMapAroundWaypoint(nullptr, nullptr, nullptr, NoCell)
		&& shroudOf() == plain);
	world.Reset();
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

	// MapClass::ZoneIteratorReset / ZoneIteratorNext are converted (the
	// middle range verifies them): the walk hands out the visible area's
	// cells, the rim among them in another zone. Each cell of the
	// waypoint's zone is revealed from its moved place: half its level,
	// half of that again up-left, at the half's height, radius 2, twice
	// (shroud, then count). The waypoint's cell is on level 6 (moved by
	// one), the others on level 0. The same reveals made here by hand,
	// over the cells the walk hands out, give the same map.
	world.At(5, 5).Level = 6;
	Shroud();
	std::vector<unsigned> const before = Flags();
	int const zone = MapClass::Instance.GetMovementZoneType(CellStruct{5, 5}, MovementZone::Crusher, false);
	bool waypointWalked = false;
	bool otherZoneWalked = false;
	MapClass::Instance.ZoneIteratorReset();
	for (CellClass * cell = MapClass::Instance.ZoneIteratorNext(); cell != nullptr; cell = MapClass::Instance.ZoneIteratorNext()) {
		if (MapClass::Instance.GetMovementZoneType(cell->MapCoords, MovementZone::Crusher, false) != zone) {
			otherZoneWalked = true;
			continue;
		}
		waypointWalked = waypointWalked || (cell->MapCoords.X == 5 && cell->MapCoords.Y == 5);
		int const half = cell->Level / 2;
		int const quarter = half / 2;
		CoordStruct where{(cell->MapCoords.X - quarter) * 256 + 128, (cell->MapCoords.Y - quarter) * 256 + 128,
			InitialValues::g_b0e6e0 * half};
		MapClass::Instance.RevealArea2(&where, 2, player, false, false, false, true, false);
		MapClass::Instance.RevealArea2(&where, 2, player, false, false, false, true, true);
	}
	std::vector<unsigned> const byHand = Flags();
	Check("the walk hands out the waypoint's cell and a cell of another zone", waypointWalked && otherZoneWalked);
	Check("revealing by hand uncovers something", byHand != before);

	// The cell's own place and level would uncover something else.
	Shroud();
	CoordStruct plain{5 * 256 + 128, 5 * 256 + 128, InitialValues::g_b0e6e0 * 6};
	MapClass::Instance.RevealArea2(&plain, 2, player, false, false, false, true, false);
	MapClass::Instance.RevealArea2(&plain, 2, player, false, false, false, true, true);
	Check("the unmoved place at full height reveals another set of cells", Flags() != byHand);

	world.At(5, 5).Level = 0;
	world.Reset();
	MapClass::Instance.RedrawBitfield = savedRedraw;
	SessionClass::Instance.GameMode = savedMode;
}

// LIBRARY Delta6 Reveal= and CreateGap= (Phobos 0.5): a warhead's reveal
// and gap by range, through Delta 1's detonation; the same as gamemd's
// own calls made by hand.
void TestWarheadGap()
{
	int const savedMode = SessionClass::Instance.GameMode;
	SessionClass::Instance.GameMode = 0;
	int const savedRedraw = MapClass::Instance.RedrawBitfield;
	MapClass::Instance.RedrawBitfield = 0;
	HouseClass * const player = &houses.HouseA;
	player->Visionary = 0;
	static WarheadTypeClass warhead;
	std::strcpy(warhead.ID, "W11XGAP");
	FakeBuilding ours;
	ours.Owner = player;
	FakeBuilding theirs;
	theirs.Owner = &houses.HouseB;
	CoordStruct const middle{8 * 256 + 128, 8 * 256 + 128, 0};
	auto detonate = [&](Library::Id id, char const * key, char const * value, TechnoClass * firer,
		CoordStruct const & where) {
		CCINIClass ini;
		ini.WriteString("W11XGAP", key, value);
		Library::Clear();
		Library::Select(id);
		Library::Read_Warhead_Type(&warhead, &ini);
		Library::Delta1::Detonated(&warhead, where, firer);
		Library::Clear();
	};

	// Reveal=3: as RevealArea2 twice with radius 3.
	Shroud();
	std::vector<unsigned> const covered = Flags();
	MapClass::Instance.RevealArea2(&middle, 3, player, false, false, false, true, false);
	MapClass::Instance.RevealArea2(&middle, 3, player, false, false, false, true, true);
	std::vector<unsigned> const byHand = Flags();
	Shroud();
	detonate(Library::Id::Delta5, "Reveal", "3", &ours, middle);
	Check("delta5 Reveal=3: nothing", Flags() == covered);
	Shroud();
	detonate(Library::Id::Delta6, "Reveal", "3", &ours, middle);
	Check("delta6 Reveal=3: RevealArea2's cells", Flags() == byHand && byHand != covered);
	// Another house's reveal: not for the player.
	Shroud();
	detonate(Library::Id::Delta6, "Reveal", "3", &theirs, middle);
	Check("delta6 Reveal=3 by another house: nothing for the player", Flags() == covered);
	// Past RevealArea2's ten cells: from the tip of the world's diamond
	// (cell 4, 2) 12 uncovers more of the map than 10 (cell 10, 12 is 11.7
	// cells away).
	unsigned const plot = static_cast<unsigned>(CellFlag::IsPlot);
	auto uncovered = [plot] {
		int count = 0;
		for (int y = 0; y < World::Side; ++y) {
			for (int x = 0; x < World::Side; ++x) {
				count += (world.At(x, y).Flags & plot) == 0 ? 1 : 0;
			}
		}
		return count;
	};
	CoordStruct const tip{4 * 256 + 128, 2 * 256 + 128, 0};
	Shroud();
	detonate(Library::Id::Delta6, "Reveal", "10", &ours, tip);
	int const ten = uncovered();
	bool const tenFar = (world.At(10, 12).Flags & plot) == 0;
	Shroud();
	detonate(Library::Id::Delta6, "Reveal", "12", &ours, tip);
	int const twelve = uncovered();
	Check("delta6 Reveal=12 uncovers more than Reveal=10, cell (10, 12) among them", ten > 0 && twelve > ten
		&& !tenFar && (world.At(10, 12).Flags & plot) == 0);
	// Below 0: the whole map (MapClass::Reveal).
	player->MapIsClear = false;
	Shroud();
	detonate(Library::Id::Delta6, "Reveal", "-1", &ours, middle);
	Check("delta6 Reveal=-1: the whole map for the firer", player->MapIsClear && player->Visionary != 0);
	player->Visionary = 0;
	player->MapIsClear = false;

	// CreateGap=4 by an enemy: as ReshroudArea and ApplyReshroud by hand.
	auto open = [] {
		world.Reset();
		for (int y = 0; y < World::Side; ++y) {
			for (int x = 0; x < World::Side; ++x) {
				CellClass & cell = world.At(x, y);
				cell.ShroudCounter = 0;
				cell.AltFlags = static_cast<unsigned>(AltCellFlag::Mapped) | static_cast<unsigned>(AltCellFlag::NoFog);
				cell.Visibility = 0;
			}
		}
	};
	auto shroudOf = [] {
		std::vector<long long> state;
		for (int y = 0; y < World::Side; ++y) {
			for (int x = 0; x < World::Side; ++x) {
				CellClass const & cell = world.At(x, y);
				state.push_back(cell.ShroudCounter);
				state.push_back(cell.AltFlags);
				state.push_back(cell.Flags);
				state.push_back(cell.Visibility);
			}
		}
		return state;
	};
	open();
	std::vector<long long> const clear = shroudOf();
	MapClass::Instance.ReshroudArea(&middle, 4);
	MapClass::Instance.ApplyReshroud();
	std::vector<long long> const gapByHand = shroudOf();
	open();
	detonate(Library::Id::Delta5, "CreateGap", "4", &theirs, middle);
	Check("delta5 CreateGap=4: nothing", shroudOf() == clear);
	open();
	detonate(Library::Id::Delta6, "CreateGap", "4", &theirs, middle);
	Check("delta6 CreateGap=4 by an enemy: ReshroudArea's cells", shroudOf() == gapByHand && gapByHand != clear);
	open();
	detonate(Library::Id::Delta6, "CreateGap", "4", &ours, middle);
	Check("delta6 CreateGap=4 by the player's own: nothing", shroudOf() == clear);
	player->SpySatActive = true;
	open();
	detonate(Library::Id::Delta6, "CreateGap", "4", &theirs, middle);
	Check("delta6 CreateGap=4: a player with a spy satellite keeps the view", shroudOf() == clear);
	player->SpySatActive = false;
	// Below 0: the whole map again for the enemies (HouseClass::ReshroudMap).
	open();
	player->MapIsClear = true;
	detonate(Library::Id::Delta6, "CreateGap", "-1", &theirs, middle);
	Check("delta6 CreateGap=-1: the whole map covered for the player", !player->MapIsClear
		&& world.At(8, 8).ShroudCounter == 1 && world.At(14, 14).ShroudCounter == 1);
	player->MapIsClear = false;

	warhead.ID[0] = '\0';
	world.Reset();
	MapClass::Instance.RedrawBitfield = savedRedraw;
	SessionClass::Instance.GameMode = savedMode;
}

void TestResize()
{
	static TActionClass action;
	RectangleStruct const savedRect = MapClass::Instance.VisibleRect;
	// TechnoClass slot 296 (RadarTrackingUpdate) is a recorder here: the
	// converted body, 0x70D990, is tested by its qualified name.
	struct Tracked : FakeBuilding
	{
		void RadarTrackingUpdate(bool recompute) override { Note(0x70D990u, static_cast<TechnoClass *>(this), recompute); }
	};
	Tracked first, second;
	BuildingClass * all[2] = {&first, &second};
	LentArray<BuildingClass *> lent(BuildingClass::Array, all, 2);
	first.IsRadarTracked = true;
	second.IsRadarTracked = true;
	RadarClass & radar = RadarClass::Instance;
	RadarClass::TrackTable * const savedTable = radar.unknown_1258;
	radar.unknown_1258 = nullptr;
	// The action's four numbers {3, 1, 5, 2}; RadarClass::sub_655990
	// (converted, wave 12a) hands them to SetVisibleRect, which cuts the
	// world's MapRect {0, 0, 4, 11} to them: {3, 1, 1, 2}; X stays (over
	// 2), Y is raised to 2, the width cut to 4 - 3 - 2 = -1, the height
	// stays (under 11 - 2 - 6 = 3). By hand.
	action.Param3 = 3;
	action.Param4 = 1;
	action.Param5 = 5;
	action.Param6 = 2;
	calls.clear();
	Check("ResizePlayerView answers true", action.ResizePlayerView(nullptr, nullptr, nullptr, NoCell));
	RectangleStruct const now = MapClass::Instance.VisibleRect;
	Check("ResizePlayerView: the playable area is the action's four numbers, cut to the map", now.X == 3 && now.Y == 2
		&& now.Width == -1 && now.Height == 2);
	Check("ResizePlayerView: the radar's track table made afresh", radar.unknown_1258 != nullptr
		&& radar.unknown_1258->BucketCount == 256 && radar.unknown_1258->BucketHashFunction == &RadarClass::TrackHash);
	// After the zones and MapClass::RebuildAllSubzones (converted) every
	// building from the last to the first; no techno is radar-tracked
	// any more (the slot 296 recorder leaves the flag alone).
	// (The radar's pictures, 0x654650, are converted since wave 13b: with
	// the picture's rectangle SetVisibleRect leaves here, of no width,
	// they make nothing, so no picture maker is called.)
	Check("ResizePlayerView: the buildings backwards", calls.size() == 2
		&& radar.unknown_rect_149C.Width == 0
		&& Was(0, 0x70D990, {P(static_cast<TechnoClass *>(&second)), 1})
		&& Was(1, 0x70D990, {P(static_cast<TechnoClass *>(&first)), 1}));
	Check("ResizePlayerView: no techno radar-tracked any more", !first.IsRadarTracked && !second.IsRadarTracked);
	delete[] radar.unknown_1258->Buckets;
	delete radar.unknown_1258;
	radar.unknown_1258 = savedTable;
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
	// Movie 12 of the rules' list is played by name (Game::PlayMovieByIndex,
	// 0x5BF260, is converted: no theme, the three 1s and 0, the
	// battlefield stopped meanwhile and running again after).
	char const * movies[13] = {};
	char const * const name = "TESTMOVIE";
	movies[12] = name;
	LentArray<char const *> lentMovies(MovieInfo::Array, movies, 13);
	bool const savedActive = Unsorted::TacticalActive;
	Unsorted::TacticalActive = true;
	// The display mode around the movie (ScenarioClass::ToggleDisplayMode,
	// 0x6842F0, converted in wave 12b; Game::ChangeVideoMode, 0x560BF0,
	// converted in wave 15a, run windowed on the stage of
	// tests/w15a_videostage.h with the fixture's mouse): a 1024 x 768 game
	// window is set to the 800 x 600 shell before and back after; each
	// change hides the mouse (0x7B9610) and shows it again (0x7B9750).
	// DisplayClass::Set_View_Dimensions (0x4A8960) is real since wave 15b:
	// with the world's tactical view it hides and shows the mouse once more
	// inside each change, around the depth and alpha buffers it makes anew
	// (put back after).
	GameOptionsClass & options = GameOptionsClass::Instance;
	int const savedSizes[4] = {options.ScreenWidth, options.ScreenHeight, options.ShellWidth, options.ShellHeight};
	RectangleStruct const savedWindow = DSurface::WindowBounds;
	ZBuffer * const savedDepth = ZBuffer::Instance;
	ABuffer * const savedAlpha = ABuffer::Instance;
	// Set_View_Dimensions frees the buffers it replaces: it is given copies
	// to free, and the saved ones (the view stage's own, freed again at
	// exit) are put back after. Restoring the freed ones only held on
	// glibc's heap; on Windows' the next allocations took their blocks.
	ZBuffer::Instance = savedDepth != nullptr ? new ZBuffer(savedDepth->Bounds) : nullptr;
	ABuffer::Instance = savedAlpha != nullptr ? new ABuffer(savedAlpha->Bounds) : nullptr;
	RectangleStruct const savedViewBound = TacticalClass::view_bound;
	W15aVideo::Stage video(true);
	// Each mode change repacks every palette for the new pixel format
	// (ConvertClass::RepackAll, 0x491100), making its blitters anew; the
	// fixture's palettes have recorders for blitters (the tab stage's), so
	// the palette list is empty meanwhile.
	LentArray<ConvertClass *> noPalettes(ConvertClass::Array, nullptr, 0);
	DSurface::WindowedMode = true;
	options.ScreenWidth = 1024;
	options.ScreenHeight = 768;
	options.ShellWidth = 800;
	options.ShellHeight = 600;
	DSurface::WindowBounds = RectangleStruct{0, 0, 1024, 768};
	// The frame is loaded by OwnerDraw::LoadFrame (0x72DDB0, converted in
	// wave 13b) and unloaded by OwnerDraw::UnloadFrame (0x72DEF0). Without
	// the shell's files the layout would read null shapes, so the frame
	// counts as loaded already (the stage's shapes): the loader leaves it,
	// the unloader takes it down.
	OwnerDraw::FrameLoaded = true;
	Check("PlayMovie answers true", action.PlayMovie(nullptr, nullptr, nullptr, NoCell));
	// Game::PlayMovie (0x5BED40) is converted since wave 15b: no file of
	// the name exists, so nothing plays between the two mode changes.
	Check("PlayMovie: the mouse released, the shell's mode, the game's mode, the mouse taken again",
		calls.size() == 10
		&& Was(0, 0x7B9930, {}) && Was(1, 0x7B9610, {}) && Was(2, 0x7B9610, {}) && Was(3, 0x7B9750, {})
		&& Was(4, 0x7B9750, {}) && Was(5, 0x7B9610, {}) && Was(6, 0x7B9610, {}) && Was(7, 0x7B9750, {})
		&& Was(8, 0x7B9750, {}) && Was(9, 0x7B9A60, {P(WWMouseClass::Instance)}) && !OwnerDraw::FrameLoaded);
	Check("PlayMovie: the two sizes, the game's last", video.Allocations == 2
		&& video.AllocHidden.Width == 1024 && video.AllocHidden.Height == 768
		&& DSurface::WindowBounds.Width == 1024 && DSurface::WindowBounds.Height == 768
		&& Drawing::RenderWidth == 1024 && Drawing::RenderHeight == 768);
	Check("PlayMovie: the battlefield running again", Unsorted::TacticalActive);
	// A number past the list plays nothing. A window of the shell's size
	// stays so before and is set to the game's after.
	calls.clear();
	action.Value = 13;
	DSurface::WindowBounds = RectangleStruct{0, 0, 800, 600};
	OwnerDraw::FrameLoaded = true;
	W15aVideo::Stage::Frame();
	int const allocated = video.Allocations;
	action.PlayMovie(nullptr, nullptr, nullptr, NoCell);
	Check("PlayMovie: past the list, no movie; the game's mode after", calls.size() == 6
		&& video.Allocations == allocated + 1
		&& Was(1, 0x7B9610, {}) && Was(2, 0x7B9610, {}) && Was(3, 0x7B9750, {}) && Was(4, 0x7B9750, {})
		&& DSurface::WindowBounds.Width == 1024 && DSurface::WindowBounds.Height == 768);
	// The shell's width but another height: the shell's mode is not set (a
	// quirk of 0x6842F0: both sides must differ).
	calls.clear();
	DSurface::WindowBounds = RectangleStruct{0, 0, 800, 768};
	OwnerDraw::FrameLoaded = true;
	W15aVideo::Stage::Frame();
	int const allocatedAgain = video.Allocations;
	action.PlayMovie(nullptr, nullptr, nullptr, NoCell);
	Check("PlayMovie: the shell's width already, no shell mode", Count(0x7B9610) == 2
		&& video.Allocations == allocatedAgain + 1
		&& Was(1, 0x7B9610, {}) && video.AllocHidden.Width == 1024 && video.AllocHidden.Height == 768);
	options.ScreenWidth = savedSizes[0];
	options.ScreenHeight = savedSizes[1];
	options.ShellWidth = savedSizes[2];
	options.ShellHeight = savedSizes[3];
	DSurface::WindowBounds = savedWindow;
	if (ZBuffer::Instance != savedDepth) {
		ZBuffer::Instance->ReleaseSurface();
		delete ZBuffer::Instance;
		ZBuffer::Instance = savedDepth;
	}
	if (ABuffer::Instance != savedAlpha) {
		ABuffer::Instance->ReleaseSurface();
		delete ABuffer::Instance;
		ABuffer::Instance = savedAlpha;
	}
	TacticalClass::view_bound = savedViewBound;
	action.Value = 12;
	Unsorted::TacticalActive = savedActive;
	// Game::PlayMovieInSidebar (0x5BF390) runs for real since wave 15b (its
	// own test is w15m_vqaplayer_test). Movie 12 is "TESTMOVIE" in a
	// campaign (GameMode 0), and no file of that name is found, so no
	// player is made: nothing is listed and nothing else is called. A
	// movie that plays, its place and its pause flag are that test's.
	calls.clear();
	int const moviesBefore = Game::InGameMovies.Count;
	bool const listed = MovieInfo::Array.Count == 13 && SessionClass::Instance.GameMode == 0;
	Check("PlayMovieInSidebar answers true", action.PlayMovieInSidebar(nullptr, nullptr, nullptr, NoCell));
	Check("PlayMovieInSidebar: no file for movie 12, nothing listed", listed && calls.empty()
		&& Game::InGameMovies.Count == moviesBefore);
	calls.clear();
	Check("PlayMovieInSidebarPauseGame answers true", action.PlayMovieInSidebarPauseGame(nullptr, nullptr, nullptr, NoCell));
	Check("PlayMovieInSidebarPauseGame: no file for movie 12, nothing listed", listed && calls.empty()
		&& Game::InGameMovies.Count == moviesBefore);
}

unsigned slept = 0;
void RecordSleep(unsigned milliseconds) { slept += milliseconds; }

void TestZoom()
{
	// The screen is drawn: the shroud blit needs its pictures, and the
	// radar's picture its surface (asked unchecked, a fault without one in
	// the executable, see RadarPictureNoSurface): an empty one is lent.
	W27ShroudStandIn shroud;
	BSurface radarPicture(0, 0);
	Surface * const savedRadarPicture = RadarClass::Instance.unknown_121C;
	RadarClass::Instance.unknown_121C = &radarPicture;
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
	// The pump runs only with a window (since wave 14b): a stand-in here;
	// each run peeks once (0x53E770, noted).
	void * const pumpWindow = Game::hWnd;
	int windowStandIn = 0;
	Game::hWnd = &windowStandIn;
	calls.clear();
	Check("ZoomIn answers true", action.ZoomIn(nullptr, nullptr, nullptr, NoCell));
	Check("ZoomIn: the input manager, the cursor hidden, the screen drawn", calls.size() == 4
		&& Was(0, 0x53E770, {0}) && Was(1, 0x53E770, {0}) && Was(2, 0x7B9610, {}) && Was(3, 0x4F45B0, {Map()}));
	// The redraw ZoomIn asks for (RedrawSidebar(0) sets the view's
	// Redrawing) is drawn by the screen drawn after it: the last tactical
	// pass (TacticalClass::Render, real since wave 19g) clears it again.
	Check("ZoomIn: input locked, the redraw drawn, one second slept", Unsorted::UserInputLocked
		&& !world.Tactical.Redrawing && slept == 1000);
	if (declared) {
		Check("ZoomIn: the view takes the rules' factor", ZoomOf(&world.Tactical) == 0.85);
	}

	// Out: factor 1, the lock back to the scenario's own, the cursor shown.
	world.Scenario.UserInputLocked = false;
	world.Tactical.Redrawing = false;
	slept = 0;
	calls.clear();
	Check("ZoomOut answers true", action.ZoomOut(nullptr, nullptr, nullptr, NoCell));
	Check("ZoomOut: the input manager, the cursor shown, the screen drawn", calls.size() == 4
		&& Was(0, 0x53E770, {0}) && Was(1, 0x53E770, {0}) && Was(2, 0x7B9750, {}) && Was(3, 0x4F45B0, {Map()}));
	Game::hWnd = pumpWindow;
	Check("ZoomOut: the lock is the scenario's own (off), the redraw drawn, no sleep", !Unsorted::UserInputLocked
		&& !world.Tactical.Redrawing && slept == 0);
	if (declared) {
		Check("ZoomOut: factor 1", ZoomOf(&world.Tactical) == 1.0);
	}
	world.Scenario.UserInputLocked = true;
	action.ZoomOut(nullptr, nullptr, nullptr, NoCell);
	Check("ZoomOut: the lock is the scenario's own (on)", Unsorted::UserInputLocked);
	world.Scenario.UserInputLocked = false;
	Unsorted::UserInputLocked = false;
	TActionClass::SystemSleep = savedSleep;
	RadarClass::Instance.unknown_121C = savedRadarPicture;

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

	// SidebarClass::SetTab is converted: the active tab becomes Value and
	// its strip may draw.
	int const savedActive = sidebar.ActiveTabIndex;
	sidebar.ActiveTabIndex = 0;
	sidebar.Tabs[2].CameoCount = 0;
	calls.clear();
	action.Value = 2;
	Check("SwitchToTab: false for a tab without cameos", !action.SwitchToTab(nullptr, nullptr, nullptr, NoCell)
		&& sidebar.ActiveTabIndex == 0);
	sidebar.Tabs[2].CameoCount = 1;
	sidebar.Tabs[2].AllowedToDraw = false;
	Check("SwitchToTab answers true", action.SwitchToTab(nullptr, nullptr, nullptr, NoCell));
	Check("SwitchToTab: tab Value", sidebar.ActiveTabIndex == 2 && sidebar.Tabs[2].AllowedToDraw
		&& !sidebar.Tabs[0].AllowedToDraw);
	calls.clear();
	action.Value = 4;
	Check("SwitchToTab: false above tab 3", !action.SwitchToTab(nullptr, nullptr, nullptr, NoCell));
	action.Value = -1;
	Check("SwitchToTab: false below tab 0", !action.SwitchToTab(nullptr, nullptr, nullptr, NoCell)
		&& sidebar.ActiveTabIndex == 2);
	sidebar.SetTab(savedActive);
	sidebar.Tabs[2].CameoCount = savedCount;

	// FlashCameo: the last type whose ID is TechnoID, case mattering.
	static UnitTypeClass first, twin, other;
	std::strcpy(first.ID, "HTNK");
	std::strcpy(twin.ID, "HTNK");
	std::strcpy(other.ID, "htnk");
	TechnoTypeClass * types[3] = {&first, &twin, &other};
	LentArray<TechnoTypeClass *> lent(TechnoTypeClass::Array, types, 3);
	// SidebarClass::FlashCameo is converted: the type's cameo (by its
	// index among the vehicle types: twin is number 1) flashes Value
	// frames from now, and the sidebar is due a redraw a frame later.
	UnitTypeClass * units[3] = {&first, &twin, &other};
	LentArray<UnitTypeClass *> lentUnits(UnitTypeClass::Array, units, 3);
	int const tab = SidebarClass::GetObjectTabIdx(AbstractType::UnitType, 1, 0);
	StripClass & strip = sidebar.Tabs[tab < 0 ? 0 : tab];
	BuildType const savedCameo = strip.Cameos[0];
	strip.Cameos[0].ItemIndex = 1;
	strip.Cameos[0].ItemType = AbstractType::UnitType;
	strip.Cameos[0].FlashEndFrame = 0;
	Unsorted::CurrentFrame = 500;
	std::strcpy(action.TechnoID, "HTNK");
	action.Value = 30;
	calls.clear();
	Check("FlashCameo answers true", action.FlashCameo(nullptr, nullptr, nullptr, NoCell));
	Check("FlashCameo: the last type of that ID, with Value", tab >= 0 && strip.Cameos[0].FlashEndFrame == 530
		&& sidebar.unknown_53A0 == 531);
	sidebar.unknown_53A0 = 0;
	strip.Cameos[0].FlashEndFrame = 0;
	std::strcpy(action.TechnoID, "HTNx");
	Check("FlashCameo: false without such a type", !action.FlashCameo(nullptr, nullptr, nullptr, NoCell)
		&& strip.Cameos[0].FlashEndFrame == 0 && sidebar.unknown_53A0 == 0);
	strip.Cameos[0] = savedCameo;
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
	// WeaponTypeClass::FindIndex is converted: the weapons are found by
	// their IDs (any case).
	std::strcpy(filler.ID, "Other");
	std::strcpy(weapon.ID, "NUKEPAYLOAD");
	WeaponTypeClass * weapons[2] = {&filler, &weapon};
	LentArray<WeaponTypeClass *> lent(WeaponTypeClass::Array, weapons, 2);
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
		// With an animation: made once (flags 0x2600) with
		// Game::GetExplosionZAdjust's Z adjustment (converted: -15).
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
		Check("FireWeaponAtWP: the animation's Z adjustment is -15, and the blast follows",
			AnimClass::Array.Items[cleanup.Anims]->ZAdjust == -15 && blasts.size() == 1 && blasts[0].Distance == 0);
		// Either bridge flag raises the place by the bridge height: the
		// animation shows where.
		target->FirstObject = nullptr;
		for (unsigned flags : {0x400u, 0x100u}) {
			target->Flags = flags;
			int const before = AnimClass::Array.Count;
			calls.clear();
			action.FireWeaponAtWP(nullptr, nullptr, nullptr, NoCell);
			Check("FireWeaponAtWP: a bridge higher on a bridge cell", AnimClass::Array.Count == before + 1
				&& AnimClass::Array.Items[before]->Location.Z == bridge && AnimClass::Array.Items[before]->ZAdjust == -15);
			target->Flags = 0;
		}
		target->FirstObject = nullptr;
	}

	// PlayVoxelAnimAtWP: answers true; a voxel animation of type number
	// Value, no owner (VoxelAnimClass is concrete since wave 25a). The
	// type flies at most 15 leptons a frame across (the constructor
	// divides by twice that: a type of 0 there is a fault, not run here)
	// and plays no start sound.
	{
		static VoxelAnimTypeClass voxelType;
		voxelType.MaxXYVel = 15.0;
		voxelType.MinZVel = 3.5;
		voxelType.MaxZVel = 5.0;
		voxelType.StartSound = -1;
		VoxelAnimTypeClass * voxelTypes[1] = {&voxelType};
		LentArray<VoxelAnimTypeClass *> lentVoxels(VoxelAnimTypeClass::Array, voxelTypes, 1);
		int const before = VoxelAnimClass::Array.Count;
		action.Value = 0;
		Check("PlayVoxelAnimAtWP answers true", action.PlayVoxelAnimAtWP(nullptr, nullptr, nullptr, NoCell));
		Check("PlayVoxelAnimAtWP: one voxel animation of the type", VoxelAnimClass::Array.Count == before + 1
			&& VoxelAnimClass::Array.Items[before]->Type == &voxelType
			&& VoxelAnimClass::Array.Items[before]->OwnerHouse == nullptr);
		while (VoxelAnimClass::Array.Count > before) {
			delete VoxelAnimClass::Array.Items[VoxelAnimClass::Array.Count - 1];
		}
	}

	// The missiles. The velocity is (cos yaw x cos pitch, sin yaw x cos
	// pitch, sin pitch) x speed with the game's own table sine and cosine,
	// each product chopped.
	double const quarter = std::bit_cast<double>(0x3FF921C90FE8FBDAull);
	double const level = std::bit_cast<double>(0xBF19222D989F5E57ull);
	// BulletTypeClass::CreateBullet is converted: it asks the COM registry
	// for a BulletClass, here the test's own projectile, and fills it in.
	// BulletClass slot 124 (MoveTo) is a recorder here (the converted
	// body, 0x468670, is tested by its qualified name).
	struct Missile : FakeBullet
	{
		bool MoveTo(CoordStruct const & where, Vector3D<double> const & velocity) override
		{
			++Launches;
			Source = where;
			Launched = velocity;
			return true;
		}
		int Launches = 0;
		CoordStruct Source{0, 0, 0};
		Vector3D<double> Launched{0.0, 0.0, 0.0};
	};
	static Missile bullet;
	static Missile * nextMissile = nullptr;
	ClassID const bulletId{0x0E272DC9, 0x9C0F, 0x11D1, {0xB7, 0x09, 0x00, 0xA0, 0x24, 0xDD, 0xAF, 0xD1}};
	Platform_RegisterComClass(bulletId, [](ClassID const &, void ** out) -> long {
		*out = static_cast<BulletClass *>(nextMissile);
		return nextMissile != nullptr ? 0 : static_cast<long>(0x8007000Eu);
	});
	auto made = [&](int speed) {
		return bullet.Type == &projectile && bullet.Target == static_cast<AbstractClass *>(target) && bullet.Owner == nullptr
			&& bullet.Health == 250 && bullet.WH == &warhead && bullet.Speed == speed && !bullet.Bright;
	};

	// NukeAtWP: the NukePayload weapon's projectile aimed at the cell,
	// speed 50, from 20000 leptons above, both angles the quarter turn,
	// speed -100: straight down.
	nextMissile = &bullet;
	bullet.SetWeaponType(nullptr);
	bullet.Launches = 0;
	calls.clear();
	Check("NukeAtWP answers true", action.NukeAtWP(nullptr, nullptr, nullptr, NoCell));
	Check("NukeAtWP: the NukePayload projectile at the cell, the weapon's damage and warhead, speed 50", made(50)
		&& bullet.Launches == 1);
	Check("NukeAtWP: the projectile is told its weapon", bullet.GetWeaponType() == &weapon);
	Check("NukeAtWP: it starts 20000 leptons above the target", bullet.Source.X == x && bullet.Source.Y == x
		&& bullet.Source.Z == 20000);
	double const sq = Math::sin(quarter);
	double const cq = Math::cos(quarter);
	Check("NukeAtWP: the velocity", bullet.Launched.X == FPU::Chop_Multiply(FPU::Chop_Multiply(cq, cq), -100.0)
		&& bullet.Launched.Y == FPU::Chop_Multiply(FPU::Chop_Multiply(cq, sq), -100.0)
		&& bullet.Launched.Z == FPU::Chop_Multiply(sq, -100.0));
	// By hand: the angle is 0.00005 short of a quarter turn, so the sine
	// is 1 within the table's step and the cosine about its step (2.5
	// turns in 10,240 entries: 0.0015).
	Check("NukeAtWP: straight down at 100", bullet.Launched.Z <= -99.99 && bullet.Launched.Z >= -100.0
		&& bullet.Launched.X > -0.001 && bullet.Launched.X <= 0.0 && bullet.Launched.Y > -0.2 && bullet.Launched.Y <= 0.2);
	// Only the 0x100 flag counts as a bridge here.
	target->Flags = 0x400;
	action.NukeAtWP(nullptr, nullptr, nullptr, NoCell);
	Check("NukeAtWP: flag 0x400 is no bridge", bullet.Source.Z == 20000);
	target->Flags = 0x100;
	action.NukeAtWP(nullptr, nullptr, nullptr, NoCell);
	Check("NukeAtWP: flag 0x100 is one", bullet.Source.Z == 20000 + bridge);
	target->Flags = 0;
	// No projectile: false, nothing launched (with the fixes: the
	// executable names the weapon through the missing projectile first, a
	// fault, see NukeBulletNotMade).
	bullet.Launches = 0;
	if constexpr (Fixes::Enabled) {
		nextMissile = nullptr;
		Check("NukeAtWP: false without a projectile", !action.NukeAtWP(nullptr, nullptr, nullptr, NoCell)
			&& bullet.Launches == 0);
	}

	// ChemLauncherAtWP: the ChemLauncher weapon, speed 20, from the middle
	// of the launch cell MapClass::PickEdgeCell (converted) names for the
	// target cell: by hand for the test map (MapRect width 4, visible
	// area (-10, -2, 30, 30)) and cell (5, 5): u = 0 / 2 + 2 + 10 = 12,
	// v = 5 - 4 + 5 + 2 = 8; |u - 15| = 3 < |v - 15| = 7, u before the
	// middle: u = 0; row 8 - 2 = 6, column -10: X = 7 / 2 - 10 = -7,
	// Y = 6 / 2 + 10 + 4 = 17. Level toward the quarter turn at 100.
	std::strcpy(weapon.ID, "chemlauncher");
	nextMissile = &bullet;
	RectangleStruct const savedVisible = MapClass::Instance.VisibleRect;
	MapClass::Instance.VisibleRect = RectangleStruct{-10, -2, 30, 30};
	CellStruct launch{0, 0};
	CellStruct const aim{5, 5};
	MapClass::Instance.PickEdgeCell(&launch, &aim, false);
	calls.clear();
	Check("ChemLauncherAtWP answers true", action.ChemLauncherAtWP(nullptr, nullptr, nullptr, NoCell));
	Check("ChemLauncherAtWP: the ChemLauncher projectile at speed 20", made(20) && bullet.Launches == 1);
	Check("ChemLauncherAtWP: the edge cell worked out by hand", launch.X == -7 && launch.Y == 17);
	Check("ChemLauncherAtWP: from the middle of the launch cell at height 0", bullet.Source.X == -7 * 256 + 128
		&& bullet.Source.Y == 17 * 256 + 128 && bullet.Source.Z == 0);
	double const cl = Math::cos(level);
	double const sl = Math::sin(level);
	Check("ChemLauncherAtWP: the velocity", bullet.Launched.X == FPU::Chop_Multiply(FPU::Chop_Multiply(cq, cl), 100.0)
		&& bullet.Launched.Y == FPU::Chop_Multiply(FPU::Chop_Multiply(sq, cl), 100.0)
		&& bullet.Launched.Z == FPU::Chop_Multiply(sl, 100.0));
	Check("ChemLauncherAtWP: level, along Y at 100", bullet.Launched.Y >= 99.99 && bullet.Launched.Y <= 100.0
		&& bullet.Launched.X >= 0.0 && bullet.Launched.X < 0.2 && bullet.Launched.Z > -0.2 && bullet.Launched.Z <= 0.0);
	nextMissile = nullptr;
	bullet.Launches = 0;
	Check("ChemLauncherAtWP: false without a projectile", !action.ChemLauncherAtWP(nullptr, nullptr, nullptr, NoCell)
		&& bullet.Launches == 0);
	MapClass::Instance.VisibleRect = savedVisible;
	Platform_ClearComClasses();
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
	// AnimTypeClass::FindIndexUnlessNone is converted: the two meteor
	// types are found by their IDs.
	static AnimTypeClass small, large;
	Plain(small);
	Plain(large);
	std::strcpy(small.ID, "METSMALL");
	std::strcpy(large.ID, "METLARGE");
	AnimTypeClass * types[2] = {&small, &large};
	AnimTypeClass ** const savedItems = AnimTypeClass::ArrayItems;
	int const savedCount = AnimTypeClass::ArrayCount;
	AnimTypeClass::ArrayItems = types;
	AnimTypeClass::ArrayCount = 2;
	static int const sizes[4] = {1, 5, 9, 15};
	int const x = 5 * 256 + 128;

	for (int size = 0; size < 4; ++size) {
		Cleanup cleanup;
		world.Scenario.Random = Randomizer(900u + static_cast<unsigned>(size));
		Randomizer twin(900u + static_cast<unsigned>(size));
		action.Value = size;
		calls.clear();
		Check("StartMeteorShower answers true", action.StartMeteorShower(nullptr, nullptr, nullptr, NoCell));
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
		std::strcpy(small.ID, "<none>");
		std::strcpy(large.ID, "Other");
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
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	static World theWorld;
	worldPointer = &theWorld;
	static Houses theHouses;
	housesPointer = &theHouses;
	Seams seams;

	TestWeather();
	TestDamage();
	TestMapCalls();
	TestRevealZone();
	TestWarheadGap();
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
