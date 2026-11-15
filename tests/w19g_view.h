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
// - the pending seams the passes reach get a handler unless the test has
//   one: the laser draws (0x550240) and the rad beams (0x6591B0), noted
//   "lasers" and "beams"; a cell's tile, extra picture and blank tile
//   (0x480350, 0x4802A0, 0x480180) silent; rand (0x7CB4AA) answers 0.
//   (The psychic sensor question, 0x43B150, is real since wave 19a: the
//   lent player has no detectors.)
// - the fogged objects of an area (FoggedObjectClass::DrawIn, 0x4D1890,
//   real since wave 19a) are watched by a probe (tests/w19a_fogprobe.h)
//   and noted "fogged" each time they are drawn; DrawIn draws only with a
//   game window (Game::hWnd), which the test gives.
//
// The note is the test's (none: nothing is noted). Everything lent is
// taken back and the handlers it installed removed.

#include "w19a_fogprobe.h"

#include "convert/bytepalette.h"
#include "convert/convertclass.h"
#include "game/globals.h"
#include "graphics/abuffer.h"
#include "graphics/surface.h"
#include "graphics/zbuffer.h"
#include "house/houseclass.h"
#include "runtime/pending.h"
#include "scenario/scenarioclass.h"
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
		On(0x550240, [this]() { Say("lasers"); });
		On(0x6591B0, [this]() { Say("beams"); });
		On(0x480350, [](CellClass *, Point2D const *, RectangleStruct const *, bool) {});
		On(0x4802A0, [](CellClass *, Point2D const *, RectangleStruct const *) {});
		On(0x480180, [](CellClass *, Point2D const *, RectangleStruct const *) {});
		On(0x7CB4AA, []() { return 0; });
	}

	~Stage()
	{
		for (unsigned address : Installed) {
			Pending::Remove(address);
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
};

} // namespace W19gView
