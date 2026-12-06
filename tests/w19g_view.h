#pragma once

// Not a test: what tests that draw the screen (GScreenClass::Render,
// 0x4F4480) need now that the tactical passes it calls (TacticalClass::
// Render, 0x6D3D10) are real (wave 19g). For the stage's life:
//
// - ZBuffer::Instance and ABuffer::Instance (pass 0 of a redraw fills
//   both, a scroll moves them) are lent 8 x 8 buffers while there are
//   none;
// - Game::TileSurface (passes 1 and 3 lock it, draw on it and copy its
//   ViewBounds to Temp) is lent a 16-bit BSurface the size of
//   DSurface::ViewBounds' corner plus size (at least 1 x 1) while there is
//   none;
// - WWMouseClass::MousePalette (the waypoint pass keeps and puts back its
//   colours 1 to 8) is lent a 16-bit ConvertClass while there is none;
// - ScenarioClass::Instance (the mission timer, the theater) and
//   HouseClass::CurrentPlayer (the waypoint pass makes and reads its
//   twelve planning paths) are lent while there are none; the lent house
//   and its paths live on, as the executable's houses do;
// - the laser draws (LaserDrawClass::DrawAll, 0x550240, real since wave
//   19b) are seen through a probe laser the stage puts in LaserDrawClass::
//   Array: a house-coloured one that never runs out (Duration 0x7FFFFFFF,
//   no blinking) and has no side lines (Thickness 0), so each frame its
//   Draw (0x550260) hands it to the house-colour draw (0x5509F0, real
//   since wave 20a), which draws its core line on DSurface::Temp (slot
//   13, or slot 16 for additive lines) with a start depth ProbeDepth more
//   than its end's (the probe's ZAdjust; both ends at height 0). A surface
//   made SeesLasers<...> (below) tells the stage of each line it is asked
//   to draw, and the probe's is noted "lasers"; on another surface the
//   line goes unseen (an XSurface or BSurface draws no such line). The
//   probe is taken out and freed with the stage (unless the code under
//   test deleted the lasers, LaserDrawClass::DeleteAll);
// - (rand, 0x7CB4AA, which the glints of water and ore take, is real
//   since wave 22a: the stage's cells are clear ground without ore, so no
//   glint is made);
// - the cells' tile draws (CellClass::DrawTile, DrawTileExtra and
//   DrawBlankTile, real since wave 19b, as are the tile types' cell
//   picture, 0x547CF0, and the smudges' drawing, 0x6B55F0) read the tile
//   type array at the clear tile: while it is empty it is lent one tile
//   type without a picture (so no tile is drawn; kept after the stage:
//   its destructor, real since wave 20a, tells the rules, which a test
//   may not have), and a negative ClearTile is 0 meanwhile.
//   (The psychic sensor question, 0x43B150, is real since wave 19a: the
//   lent player has no detectors.)
// - the rad beams' frame (RadBeam::DrawAll, 0x6591B0, real since wave
//   19b) is counted by a probe beam the stage puts in RadBeam::Array: a
//   RadBeam-kind beam that draws nothing and never ends (it follows no
//   owner, its frame count bounces), so its frame count (+0x7C) is the
//   number of frames drawn (BeamFrames); the count when the lasers were
//   last noted is kept too (BeamFramesAtLasers), so a test can tell the
//   beams came after them. The probe is taken out and freed with the
//   stage.
// - the fogged objects of an area (FoggedObjectClass::DrawIn, 0x4D1890,
//   real since wave 19a) are watched by a probe (tests/w19a_fogprobe.h)
//   and noted "fogged" each time they are drawn; DrawIn draws only with a
//   game window (Game::hWnd), which the test gives.
//
// The note is the test's (none: nothing is noted). Everything lent is
// taken back and the handlers it installed removed.

#include "w19a_fogprobe.h"
#include "w27_shroudstandin.h"

#include "convert/bytepalette.h"
#include "convert/convertclass.h"
#include "game/globals.h"
#include "graphics/abuffer.h"
#include "graphics/surface.h"
#include "graphics/zbuffer.h"
#include "house/houseclass.h"
#include "radbeam/radbeam.h"
#include "isotiletype/isometrictiletypeclass.h"
#include "laserdraw/laserdrawclass.h"
#include "lighting/lightconvertclass.h"
#include "runtime/pending.h"
#include "scenario/scenarioclass.h"
#include "smudge/smudgetypeclass.h"
#include "ui/wwmouseclass.h"

#include <functional>
#include <memory>
#include <string>
#include <utility>
#include <vector>

class CellClass;
class TechnoClass;

namespace W19gView {

using Note = std::function<void(std::string const &)>;

// A 16-bit surface for the lent mouse palette (only its pixel size is
// asked).
class PaletteSurface : public Surface
{
public:
	void * Lock(int, int) override { return nullptr; }
	bool Unlock() override { return true; }
	int GetBytesPerPixel() const override { return 2; }
};

class Stage
{
public:
	explicit Stage(Note note = {}) : Noted(std::move(note))
	{
		SavedZ = ZBuffer::Instance;
		if (ZBuffer::Instance == nullptr) {
			Depth = std::make_unique<ZBuffer>(RectangleStruct{0, 0, 8, 8});
			ZBuffer::Instance = Depth.get();
		}
		SavedA = ABuffer::Instance;
		if (ABuffer::Instance == nullptr) {
			Alpha = std::make_unique<ABuffer>(RectangleStruct{0, 0, 8, 8});
			ABuffer::Instance = Alpha.get();
		}
		SavedTiles = Game::TileSurface;
		if (Game::TileSurface == nullptr) {
			RectangleStruct const & view = DSurface::ViewBounds;
			int const width = view.X + view.Width > 0 ? view.X + view.Width : 1;
			int const height = view.Y + view.Height > 0 ? view.Y + view.Height : 1;
			Tiles = std::make_unique<BSurface>(width, height);
			Game::TileSurface = Tiles.get();
		}
		SavedPalette = WWMouseClass::MousePalette;
		if (WWMouseClass::MousePalette == nullptr) {
			BytePalette bytes{};
			Palette = std::make_unique<ConvertClass>(bytes, bytes, &PaletteOwner, 1, true);
			WWMouseClass::MousePalette = Palette.get();
		}
		SavedScenario = ScenarioClass::Instance;
		if (ScenarioClass::Instance == nullptr) {
			ScenarioClass::Instance = &LentScenario();
		}
		SavedPlayer = HouseClass::CurrentPlayer;
		if (HouseClass::CurrentPlayer == nullptr) {
			HouseClass::CurrentPlayer = &LentPlayer();
		}
		LaserProbe = new LaserDrawClass(CoordStruct{0, 0, 0}, CoordStruct{0, 0, 0}, ProbeDepth, 0,
			ColorStruct{0, 0, 0}, ColorStruct{0, 0, 0}, ColorStruct{0, 0, 0}, 0x7FFFFFFF, false, false, 1.0f, 1.0f);
		LaserProbe->IsHouseColor = true; // +0x20: Draw goes to DrawHouseColor (0x5509F0)
		LaserProbe->Thickness = 0;       // +0x1C: the core line only
		SavedActive = Active;
		Active = this;
		BeamProbe = new RadBeam(RadBeamType::RadBeam);
		BeamProbe->unknown_8 = true;  // measured: a line of 0
		BeamProbe->unknown_9 = false; // draws nothing
		BeamProbe->unknown_58 = true; // the bouncing count: never done
		BeamProbe->Period = 0x7FFFFFFF;
		RadBeam::Array.AddItem(BeamProbe);
		SavedTileItems = IsometricTileTypeClass::Array.Items;
		SavedTileCount = IsometricTileTypeClass::Array.Count;
		SavedTileCapacity = IsometricTileTypeClass::Array.Capacity;
		SavedTileAllocated = IsometricTileTypeClass::Array.IsAllocated;
		if (IsometricTileTypeClass::Array.Count == 0) {
			LentTile = new IsometricTileTypeClass; // kept (see above)
			LentTileItems[0] = LentTile;
			IsometricTileTypeClass::Array.Items = LentTileItems;
			IsometricTileTypeClass::Array.Count = 1;
			IsometricTileTypeClass::Array.Capacity = 1;
			IsometricTileTypeClass::Array.IsAllocated = false;
		}
		SavedClearTile = IsometricTileTypeClass::ClearTile;
		if (IsometricTileTypeClass::ClearTile < 0) {
			IsometricTileTypeClass::ClearTile = 0;
		}
	}

	~Stage()
	{
		for (unsigned address : Installed) {
			Pending::Remove(address);
		}
		Active = SavedActive;
		if (LaserDrawClass::Array.FindItemIndex(LaserProbe) != -1) {
			delete LaserProbe; // leaves the array
		}
		int const index = RadBeam::Array.FindItemIndex(BeamProbe);
		if (index != -1) {
			RadBeam::Array.RemoveItem(index);
		}
		delete BeamProbe;
		IsometricTileTypeClass::ClearTile = SavedClearTile;
		if (LentTile != nullptr && IsometricTileTypeClass::Array.Items == LentTileItems) {
			IsometricTileTypeClass::Array.Items = SavedTileItems;
			IsometricTileTypeClass::Array.Count = SavedTileCount;
			IsometricTileTypeClass::Array.Capacity = SavedTileCapacity;
			IsometricTileTypeClass::Array.IsAllocated = SavedTileAllocated;
		}
		if (HouseClass::CurrentPlayer == &LentPlayer()) {
			HouseClass::CurrentPlayer = SavedPlayer;
		}
		if (ScenarioClass::Instance == &LentScenario()) {
			ScenarioClass::Instance = SavedScenario;
		}
		if (Palette != nullptr && WWMouseClass::MousePalette == Palette.get()) {
			WWMouseClass::MousePalette = SavedPalette;
		}
		if (Tiles != nullptr && Game::TileSurface == Tiles.get()) {
			Game::TileSurface = SavedTiles;
		}
		if (Alpha != nullptr && ABuffer::Instance == Alpha.get()) {
			ABuffer::Instance = SavedA;
		}
		if (Depth != nullptr && ZBuffer::Instance == Depth.get()) {
			ZBuffer::Instance = SavedZ;
		}
	}

	Stage(Stage const &) = delete;
	Stage & operator=(Stage const &) = delete;

	static ScenarioClass & LentScenario()
	{
		static ScenarioClass scenario;
		return scenario;
	}

	static HouseClass & LentPlayer()
	{
		static HouseClass * const house = new HouseClass; // kept: the executable's houses live on
		return *house;
	}

	// The surface the passes draw the battlefield on while it is lent.
	BSurface * LentTiles() const { return Tiles.get(); }

	// The rad beams' frames drawn while the stage lives (RadBeam::DrawAll
	// calls), and their number when the lasers were last noted.
	int BeamFrames() const { return BeamProbe->unknown_7C; }
	int BeamFramesAtLasers() const { return BeamsAtLasers; }

	// The probe laser's ZAdjust: its core line starts this much deeper
	// than it ends.
	static constexpr int ProbeDepth = 0x3A5;

	// A line drawn on a watching surface with the depths `startZ` and
	// `endZ` (SeesLasers): the probe's is noted "lasers" by the stage
	// living now, the rad beams' frames counted at that moment.
	static void LineDrawn(unsigned startZ, unsigned endZ)
	{
		if (Active != nullptr && static_cast<int>(startZ - endZ) == ProbeDepth) {
			Active->BeamsAtLasers = Active->BeamFrames();
			Active->Say("lasers");
		}
	}

private:
	template<class F>
	void On(unsigned address, F handler)
	{
		if (!Pending::Installed(address)) {
			Pending::Install(address, std::move(handler));
			Installed.push_back(address);
		}
	}

	void Say(char const * what) const
	{
		if (Noted) {
			Noted(what);
		}
	}

	Note Noted;
	LaserDrawClass * LaserProbe = nullptr;
	RadBeam * BeamProbe = nullptr;
	int BeamsAtLasers = -1;
	FogProbe::Probe Fog{[this](RectangleStruct const &) { Say("fogged"); }};
	std::vector<unsigned> Installed;
	PaletteSurface PaletteOwner;
	std::unique_ptr<ZBuffer> Depth;
	std::unique_ptr<ABuffer> Alpha;
	std::unique_ptr<BSurface> Tiles;
	std::unique_ptr<ConvertClass> Palette;
	ZBuffer * SavedZ = nullptr;
	ABuffer * SavedA = nullptr;
	Surface * SavedTiles = nullptr;
	ConvertClass * SavedPalette = nullptr;
	ScenarioClass * SavedScenario = nullptr;
	HouseClass * SavedPlayer = nullptr;
	IsometricTileTypeClass * LentTile = nullptr;
	IsometricTileTypeClass * LentTileItems[1] = {};
	IsometricTileTypeClass ** SavedTileItems = nullptr;
	int SavedTileCount = 0;
	int SavedTileCapacity = 0;
	bool SavedTileAllocated = false;
	int SavedClearTile = -1;
	Stage * SavedActive = nullptr;
	// SHROUD.SHP and FOG.SHP, which the executable's shroud blit needs.
	W27ShroudStandIn Shroud;

	// The stage living now (the last made), which SeesLasers tells.
	static inline Stage * Active = nullptr;
};

// A surface that tells the living stage of each solid (slot 13) or
// additive (slot 16) line it is asked to draw, then draws it as `Base`
// does: so the probe laser's draw is seen where it lands.
template<class Base>
class SeesLasers : public Base
{
public:
	using Base::Base;

	bool DrawLineColor_AZ(RectangleStruct const * clip, Point2D const * start, Point2D const * end, unsigned color,
		unsigned startZ, unsigned endZ, bool writeDepth) override
	{
		Stage::LineDrawn(startZ, endZ);
		return Base::DrawLineColor_AZ(clip, start, end, color, startZ, endZ, writeDepth);
	}
	bool DrawRGBMultiplyingLine_AZ(RectangleStruct const * clip, Point2D const * start, Point2D const * end,
		ColorStruct const * color, float intensity, unsigned startZ, unsigned endZ) override
	{
		Stage::LineDrawn(startZ, endZ);
		return Base::DrawRGBMultiplyingLine_AZ(clip, start, end, color, intensity, startZ, endZ);
	}
};

} // namespace W19gView
