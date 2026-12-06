// TechnoClass's radar slots of wave 27, batch b07. Expected values by hand
// from the disassembly:
// - 0x70D1D0 (slot 201): false for an Invisible type (slot 33, +0xC9A), a
//   sinking (+0x3CD), dead (+0x90) or limbo (+0x81) object; the player's
//   own (0x50B6F0 on +0x21C): DiscoveredByCurrentPlayer (+0x41B). Else
//   false outside the usable area (0x578460 with the cell of slot 18,
//   true); the height (slot 114); radar-invisible: a veteran (0x74FF90)
//   with veteran ability 11 (+0x2A7) or an elite (0x750010) with veteran
//   or elite ability 11 (+0x2B9); shrouded: 0x586360 on Location (+0x9C)
//   and a game window (0xB73550); fogged: scenario flag 0x1000 and
//   0x5865E0. Not fogged, uncloaked (+0x220 != 2), height -20 or more, not
//   radar-invisible, not shrouded: true. Else slot 202 false: false;
//   else, not allied to the player (0x4F9A50 on 0xA83D4C), not
//   radar-invisible, fogged or shrouded, *detection = height < -20 ? 2 :
//   1; true.
// - 0x70D990 (slot 296): not discovered in a campaign (0xA8B238 == 0):
//   discovered = not 0x586360 at slot 18. The pixel: RadarPosition
//   (+0x208) for a Building (slot 11 == 6) not recomputing, else
//   0x6557F0 of Location, no clamp. Slot 201 with a zeroed detection;
//   the radar surface's (0x880A04) slot 30 rectangle. Detection and shown:
//   a radar event 5 (0x65FA70) at Location's cell unless a foot (+0x14 bit
//   2) with TubeIndex (+0x684, a signed byte) 0 or more. Outside the
//   rectangle and shown: shown = 0x578540 on slot 113 (true), and then the
//   clamped pixel. In limbo: not shown. Tracked (+0x423) and moved or not
//   shown: slot 294. RadarPosition the pixel; untracked (read again) and
//   shown: slot 293. The player's own (0xA83D4C) with RadarFlashTimer
//   (+0x174, +0x17C) time left above 0 that FlashFrameTime (+0x88)
//   divides: slot 295.
// VERIFIES 0x70D1D0
// VERIFIES 0x70D990
#include "w10a_world.h"

#include "foot/footclass.h"
#include "radar/radareventclass.h"
#include "runtime/fixes.h"
#include "session/sessionclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <string>
#include <vector>

using namespace W10a;

namespace {

std::vector<std::string> calls;

template<class Base>
class Probe : public Base
{
public:
	explicit Probe(AbstractType kind) : Base(kind) {}
	TechnoTypeClass * GetTechnoType() const override { return TypeP; }
	CoordStruct * GetCoords(CoordStruct * result) const override
	{
		calls.push_back("coords");
		*result = Coords;
		return result;
	}
	int GetHeight() const override { return HeightAnswer; }
	bool IsSensorVisibleToPlayer() const override
	{
		calls.push_back("sensor");
		return SensorVisible;
	}
	bool IsRadarVisible(int * detection) const override
	{
		if (!ScriptVisible) {
			return this->TechnoClass::IsRadarVisible(detection);
		}
		calls.push_back("visible " + std::to_string(*detection));
		*detection = DetectionAnswer;
		return VisibleAnswer;
	}
	CellClass * GetCellAgain() const override
	{
		calls.push_back("cell again");
		return CellAgain;
	}
	void RadarTrackingStart() override
	{
		calls.push_back("start");
		this->IsRadarTracked = true;
	}
	void RadarTrackingStop() override
	{
		calls.push_back("stop");
		if (StopClears) {
			this->IsRadarTracked = false;
		}
	}
	void RadarTrackingFlash() override { calls.push_back("flash"); }

	TechnoTypeClass * TypeP = nullptr;
	CoordStruct Coords{0, 0, 0};
	int HeightAnswer = 0;
	bool SensorVisible = true;
	bool ScriptVisible = false;
	bool VisibleAnswer = false;
	int DetectionAnswer = 0;
	CellClass * CellAgain = nullptr;
	bool StopClears = true;
};

// A surface whose slot 30 answers a rectangle of the test's.
class RectSurface : public BSurface
{
public:
	RectSurface() : BSurface(1, 1) {}
	RectangleStruct * GetRect(RectangleStruct * rect) const override
	{
		*rect = Rect;
		return rect;
	}
	RectangleStruct Rect{0, 0, 0, 0};
};

CoordStruct const Centre{5 * 256 + 128, 5 * 256 + 128, 0};

void Map(World & world, int x, int y, bool mapped)
{
	CellClass & cell = world.At(x, y);
	unsigned const bit = static_cast<unsigned>(AltCellFlag::Mapped);
	cell.AltFlags = mapped ? (cell.AltFlags | bit) : (cell.AltFlags & ~bit);
}

void TestIsRadarVisible(World & world)
{
	world.Reset();
	int const savedMode = SessionClass::Instance.GameMode;
	void * const savedWindow = Game::hWnd;
	unsigned const savedFlags = ScenarioClass::Instance->SpecialFlags;
	SessionClass::Instance.GameMode = 1; // the player's own is CurrentPlayer's
	static HouseClass me;
	static HouseClass them;
	me.ArrayIndex = 0;
	them.ArrayIndex = 1;
	HouseClass::CurrentPlayer = &me;
	UnitTypeClass & type = *new UnitTypeClass();
	Probe<FakeTechno> t(AbstractType::Unit);
	t.TypeP = &type;
	t.Owner = &them;
	t.IsAlive = true;
	t.InLimbo = false;
	t.Location = Centre;
	t.Coords = Centre;
	Map(world, 5, 5, true);
	Game::hWnd = reinterpret_cast<void *>(1);
	int detection = 77;

	Check("IsRadarVisible: plain, true", t.TechnoClass::IsRadarVisible(&detection) && detection == 77);
	type.Invisible = true;
	Check("IsRadarVisible: an Invisible type", !t.TechnoClass::IsRadarVisible(&detection));
	type.Invisible = false;
	t.IsSinking = true;
	Check("IsRadarVisible: sinking", !t.TechnoClass::IsRadarVisible(&detection));
	t.IsSinking = false;
	t.IsAlive = false;
	Check("IsRadarVisible: dead", !t.TechnoClass::IsRadarVisible(&detection));
	t.IsAlive = true;
	t.InLimbo = true;
	Check("IsRadarVisible: in limbo", !t.TechnoClass::IsRadarVisible(&detection));
	t.InLimbo = false;

	// The player's own: whether discovered, nothing else asked.
	t.Owner = &me;
	t.DiscoveredByCurrentPlayer = false;
	t.CloakState = 2;
	calls.clear();
	Check("IsRadarVisible: mine, undiscovered", !t.TechnoClass::IsRadarVisible(&detection) && calls.empty());
	t.DiscoveredByCurrentPlayer = true;
	Check("IsRadarVisible: mine, discovered", t.TechnoClass::IsRadarVisible(&detection) && detection == 77);
	t.Owner = &them;
	t.CloakState = 0;

	// Outside the usable area (slot 18's cell, not Location's).
	t.Coords = CoordStruct{128, 128, 0};
	Check("IsRadarVisible: slot 18 outside the usable area", !t.TechnoClass::IsRadarVisible(&detection));
	t.Coords = Centre;
	t.Location = CoordStruct{128, 128, 0};
	Map(world, 0, 0, true);
	Check("IsRadarVisible: Location outside does not count", t.TechnoClass::IsRadarVisible(&detection));
	t.Location = Centre;

	// Detected: cloaked, deep (below -20), radar-invisible or shrouded,
	// then slot 202 and the alliance decide.
	struct Case
	{
		char const * What;
		int Cloak;
		int Height;
		float Veterancy;
		bool VetAbility;
		bool EliteAbility;
		bool Mapped;
		bool Window;
		bool Sensor;
		bool Allied;
		bool Expected;
		int Detection;
	};
	Case const cases[] = {
		{"uncloaked, -20", 0, -20, 0.0f, false, false, true, true, true, false, true, 77},
		{"cloaked", 2, 0, 0.0f, false, false, true, true, true, false, true, 1},
		{"cloaking (1) shows", 1, 0, 0.0f, false, false, true, true, true, false, true, 77},
		{"deep", 0, -21, 0.0f, false, false, true, true, true, false, true, 2},
		{"cloaked and deep", 2, -100, 0.0f, false, false, true, true, true, false, true, 2},
		{"cloaked, slot 202 false", 2, 0, 0.0f, false, false, true, true, false, false, false, 77},
		{"cloaked, allied", 2, 0, 0.0f, false, false, true, true, true, true, true, 77},
		{"shrouded", 0, 0, 0.0f, false, false, false, true, true, false, true, 77},
		{"shrouded, slot 202 false", 0, 0, 0.0f, false, false, false, true, false, false, false, 77},
		{"shrouded without a window", 0, 0, 0.0f, false, false, false, false, true, false, true, 77},
		{"veteran, veteran ability", 0, 0, 1.0f, true, false, true, true, true, false, true, 77},
		{"veteran, elite ability only", 0, 0, 1.0f, false, true, true, true, true, false, true, 77},
		{"elite, elite ability", 0, 0, 2.0f, false, true, true, true, true, false, true, 77},
		{"elite, veteran ability", 0, 0, 2.0f, true, false, true, true, true, false, true, 77},
		{"elite, veteran ability, slot 202 false", 0, 0, 2.0f, true, false, true, true, false, false, false, 77},
		{"rookie, both abilities", 0, 0, 0.5f, true, true, true, true, true, false, true, 77},
		{"veteran with ability and cloaked", 2, 0, 1.0f, true, false, true, true, true, false, true, 77},
	};
	for (Case const & c : cases) {
		t.CloakState = c.Cloak;
		t.HeightAnswer = c.Height;
		t.Veterancy.Veterancy = c.Veterancy;
		type.VeteranAbilities.Flags[11] = c.VetAbility;
		type.EliteAbilities.Flags[11] = c.EliteAbility;
		Map(world, 5, 5, c.Mapped);
		Game::hWnd = c.Window ? reinterpret_cast<void *>(1) : nullptr;
		t.SensorVisible = c.Sensor;
		me.Allies = c.Allied ? (1u << 1) : 0u;
		detection = 77;
		std::string const what = std::string("IsRadarVisible: ") + c.What;
		bool const got = t.TechnoClass::IsRadarVisible(&detection);
		if (got != c.Expected || detection != c.Detection) {
			std::printf("  got %d, detection %d\n", got, detection);
		}
		Check(what.c_str(), got == c.Expected && detection == c.Detection);
	}
	// Plain but the scenario's fog flag: the fog test (0x5865E0) answers
	// false, so still plainly true.
	t.CloakState = 0;
	t.HeightAnswer = 0;
	t.Veterancy.Veterancy = 0.0f;
	Map(world, 5, 5, true);
	Game::hWnd = reinterpret_cast<void *>(1);
	me.Allies = 0;
	ScenarioClass::Instance->SpecialFlags = 0x1000;
	calls.clear();
	Check("IsRadarVisible: fog flag, not fogged", t.TechnoClass::IsRadarVisible(&detection) && detection == 77
		&& calls == std::vector<std::string>{"coords"});

	ScenarioClass::Instance->SpecialFlags = savedFlags;
	type.VeteranAbilities.Flags[11] = false;
	type.EliteAbilities.Flags[11] = false;
	Game::hWnd = savedWindow;
	SessionClass::Instance.GameMode = savedMode;
	HouseClass::CurrentPlayer = nullptr;
}

struct RadarStage
{
	RectSurface Screen;
	Surface * SavedSurface = RadarClass::Instance.unknown_121C;
	double SavedFactor = RadarClass::Instance.RadarSizeFactor;
	int Saved1490 = RadarClass::Instance.unknown_1490;
	int Saved1498 = RadarClass::Instance.unknown_1498;
	RectangleStruct SavedRect = RadarClass::Instance.unknown_rect_149C;
	int SavedEvents = RadarEventClass::Array.Count;

	RadarStage()
	{
		RadarClass::Instance.unknown_121C = &Screen;
		RadarClass::Instance.RadarSizeFactor = 1.0;
		RadarClass::Instance.unknown_1490 = 0;
		RadarClass::Instance.unknown_1498 = 0;
		RadarClass::Instance.unknown_rect_149C = RectangleStruct{0, 0, 6, 6};
	}
	~RadarStage()
	{
		RadarClass::Instance.unknown_121C = SavedSurface;
		RadarClass::Instance.RadarSizeFactor = SavedFactor;
		RadarClass::Instance.unknown_1490 = Saved1490;
		RadarClass::Instance.unknown_1498 = Saved1498;
		RadarClass::Instance.unknown_rect_149C = SavedRect;
		RadarEventClass::Array.Count = SavedEvents;
	}
	static Point2D Pixel(CoordStruct const & where, bool clamp)
	{
		Point2D pixel{0, 0};
		RadarClass::Instance.GetCrdOnRadar(&pixel, &where, clamp); // separately verified
		return pixel;
	}
	// The events made since the last call: their type and cell.
	std::vector<std::string> Events()
	{
		std::vector<std::string> made;
		for (int i = SavedEvents; i < RadarEventClass::Array.Count; ++i) {
			RadarEventClass const * const e = RadarEventClass::Array.Items[i];
			made.push_back(std::to_string(e->Type) + " " + std::to_string(e->MapCoords.X) + ","
				+ std::to_string(e->MapCoords.Y));
		}
		RadarEventClass::Array.Count = SavedEvents; // the events are left (never freed)
		return made;
	}
};

void TestRadarTrackingUpdate(World & world)
{
	world.Reset();
	RadarStage stage;
	int const savedMode = SessionClass::Instance.GameMode;
	SessionClass::Instance.GameMode = 0;
	static HouseClass me;
	static HouseClass them;
	HouseClass::CurrentPlayer = &me;
	Unsorted::CurrentFrame = 500;
	Probe<FakeTechno> t(AbstractType::Unit);
	t.Owner = &them;
	t.ScriptVisible = true;
	t.InLimbo = false; // objects start in limbo
	t.Location = Centre;
	t.Coords = CoordStruct{3 * 256, 9 * 256, 0};
	Point2D const plain = RadarStage::Pixel(Centre, false); // (0, 11)
	Point2D const clamped = RadarStage::Pixel(Centre, true);
	CheckIs("radar: the centre's pixel X", plain.X, 0);
	CheckIs("radar: the centre's pixel Y", plain.Y, 11);
	stage.Screen.Rect = RectangleStruct{0, 0, 20, 20};

	// Discovery in a campaign from slot 18's place.
	Map(world, 3, 9, true);
	t.DiscoveredByCurrentPlayer = false;
	t.VisibleAnswer = false;
	calls.clear();
	t.TechnoClass::RadarTrackingUpdate(false);
	Check("RadarTrackingUpdate: discovered where slot 18 is mapped", t.DiscoveredByCurrentPlayer);
	Check("RadarTrackingUpdate: slot 18, then slot 201 with 0", calls == std::vector<std::string>{"coords", "visible 0"});
	Map(world, 3, 9, false);
	t.DiscoveredByCurrentPlayer = false;
	t.TechnoClass::RadarTrackingUpdate(false);
	Check("RadarTrackingUpdate: shrouded, not discovered", !t.DiscoveredByCurrentPlayer);
	SessionClass::Instance.GameMode = 1;
	Map(world, 3, 9, true);
	calls.clear();
	t.TechnoClass::RadarTrackingUpdate(false);
	Check("RadarTrackingUpdate: not a campaign, not looked at", !t.DiscoveredByCurrentPlayer
		&& calls == std::vector<std::string>{"visible 0"});
	SessionClass::Instance.GameMode = 0;
	t.DiscoveredByCurrentPlayer = true;

	// Shown inside: tracking starts at the pixel; an event with detection.
	t.VisibleAnswer = true;
	t.DetectionAnswer = 1;
	t.IsRadarTracked = false;
	calls.clear();
	t.TechnoClass::RadarTrackingUpdate(false);
	Check("RadarTrackingUpdate: shown, tracking starts", calls == std::vector<std::string>{"visible 0", "start"}
		&& t.RadarPosition.X == plain.X && t.RadarPosition.Y == plain.Y);
	Check("RadarTrackingUpdate: an event 5 at Location's cell", stage.Events() == std::vector<std::string>{"5 5,5"});
	// Again at the same pixel: nothing more; no detection, no event.
	t.DetectionAnswer = 0;
	calls.clear();
	t.TechnoClass::RadarTrackingUpdate(false);
	Check("RadarTrackingUpdate: tracked, not moved", calls == std::vector<std::string>{"visible 0"});
	Check("RadarTrackingUpdate: no detection, no event", stage.Events().empty());
	// Detected but not shown: no event; tracking stops.
	t.DetectionAnswer = 2;
	t.VisibleAnswer = false;
	calls.clear();
	t.TechnoClass::RadarTrackingUpdate(false);
	Check("RadarTrackingUpdate: not shown, tracking stops", calls == std::vector<std::string>{"visible 0", "stop"}
		&& !t.IsRadarTracked);
	Check("RadarTrackingUpdate: not shown, no event", stage.Events().empty());
	// Moved while tracked: stop, then start again (tracking read again).
	t.VisibleAnswer = true;
	t.DetectionAnswer = 0;
	t.IsRadarTracked = true;
	t.RadarPosition = Point2D{plain.X + 1, plain.Y};
	calls.clear();
	t.TechnoClass::RadarTrackingUpdate(false);
	Check("RadarTrackingUpdate: moved, stop then start", calls == std::vector<std::string>{"visible 0", "stop", "start"});
	t.RadarPosition = Point2D{plain.X, plain.Y + 1};
	t.StopClears = false;
	calls.clear();
	t.TechnoClass::RadarTrackingUpdate(false);
	Check("RadarTrackingUpdate: a stop that leaves it tracked, no start",
		calls == std::vector<std::string>{"visible 0", "stop"} && t.RadarPosition.Y == plain.Y);
	t.StopClears = true;
	// In limbo: not shown.
	t.InLimbo = true;
	calls.clear();
	t.TechnoClass::RadarTrackingUpdate(false);
	Check("RadarTrackingUpdate: in limbo, tracking stops", calls == std::vector<std::string>{"visible 0", "stop"});
	t.InLimbo = false;

	// A building keeps its RadarPosition unless recomputing.
	Probe<FakeTechno> b(AbstractType::Building);
	b.Owner = &them;
	b.ScriptVisible = true;
	b.InLimbo = false;
	b.VisibleAnswer = true;
	b.DiscoveredByCurrentPlayer = true;
	b.Location = Centre;
	b.RadarPosition = Point2D{3, 4};
	b.IsRadarTracked = true;
	calls.clear();
	b.TechnoClass::RadarTrackingUpdate(false);
	Check("RadarTrackingUpdate: a building keeps its pixel", calls == std::vector<std::string>{"visible 0"}
		&& b.RadarPosition.X == 3 && b.RadarPosition.Y == 4);
	calls.clear();
	b.TechnoClass::RadarTrackingUpdate(true);
	Check("RadarTrackingUpdate: a building recomputing", calls == std::vector<std::string>{"visible 0", "stop", "start"}
		&& b.RadarPosition.X == plain.X && b.RadarPosition.Y == plain.Y);

	// Outside the rectangle: slot 113's cell in the usable area keeps it
	// shown at the clamped pixel; outside it, not shown.
	stage.Screen.Rect = RectangleStruct{0, 0, 20, 11};
	t.CellAgain = &world.At(5, 5);
	t.IsRadarTracked = false;
	calls.clear();
	t.TechnoClass::RadarTrackingUpdate(false);
	Check("RadarTrackingUpdate: outside, a usable cell, the clamped pixel",
		calls == std::vector<std::string>{"visible 0", "cell again", "start"} && t.RadarPosition.X == clamped.X
		&& t.RadarPosition.Y == clamped.Y && clamped.Y == 5);
	t.CellAgain = &world.At(0, 0);
	calls.clear();
	t.TechnoClass::RadarTrackingUpdate(false);
	Check("RadarTrackingUpdate: outside, an unusable cell, not shown",
		calls == std::vector<std::string>{"visible 0", "cell again", "stop"} && t.RadarPosition.X == plain.X
		&& t.RadarPosition.Y == plain.Y);
	// Each edge of the rectangle.
	struct Edge
	{
		RectangleStruct Rect;
		bool Inside;
	};
	Edge const edges[] = {
		{{0, 11, 1, 1}, true}, {{1, 0, 5, 20}, false}, {{-5, 0, 5, 20}, false}, {{-5, 0, 6, 20}, true},
		{{0, 12, 5, 5}, false}, {{0, 6, 5, 5}, false}, {{0, 7, 5, 5}, true},
	};
	t.CellAgain = &world.At(0, 0);
	for (Edge const & e : edges) {
		stage.Screen.Rect = e.Rect;
		t.IsRadarTracked = false;
		calls.clear();
		t.TechnoClass::RadarTrackingUpdate(false);
		bool const asked = calls.size() > 1 && calls[1] == "cell again";
		Check("RadarTrackingUpdate: the rectangle's edges", asked != e.Inside);
	}
	stage.Screen.Rect = RectangleStruct{0, 0, 20, 20};

	// Feet in a tunnel raise no event.
	Probe<FakeFoot> & foot = *new Probe<FakeFoot>(AbstractType::Unit); // never deleted
	foot.Owner = &them;
	foot.ScriptVisible = true;
	foot.InLimbo = false;
	foot.VisibleAnswer = true;
	foot.DetectionAnswer = 1;
	foot.DiscoveredByCurrentPlayer = true;
	foot.Location = CoordStruct{6 * 256 + 3, 4 * 256 + 255, 0};
	foot.TubeIndex = -1;
	foot.TechnoClass::RadarTrackingUpdate(false);
	Check("RadarTrackingUpdate: a foot outside a tunnel raises one", stage.Events() == std::vector<std::string>{"5 6,4"});
	foot.TubeIndex = 0;
	foot.TechnoClass::RadarTrackingUpdate(false);
	Check("RadarTrackingUpdate: a foot in tunnel 0 raises none", stage.Events().empty());
	foot.TubeIndex = 100;
	foot.TechnoClass::RadarTrackingUpdate(false);
	Check("RadarTrackingUpdate: a foot in tunnel 100 raises none", stage.Events().empty());

	// The flash: the player's own, time left above 0 that FlashFrameTime
	// divides.
	RulesClass::Instance->FlashFrameTime = 7;
	t.Owner = &me;
	t.VisibleAnswer = false;
	t.DetectionAnswer = 0;
	t.IsRadarTracked = false;
	struct Flash
	{
		int Start;
		int Left;
		bool Expected;
	};
	Flash const flashes[] = {
		{-1, 14, true}, {-1, 15, false}, {-1, 0, false}, {-1, -7, false}, {497, 10, true}, {497, 11, false},
		{490, 10, false}, {480, 10, false}, {-1, 7, true},
	};
	for (Flash const & f : flashes) {
		t.RadarFlashTimer.StartTime = f.Start;
		t.RadarFlashTimer.TimeLeft = f.Left;
		calls.clear();
		t.TechnoClass::RadarTrackingUpdate(false);
		bool const flashed = !calls.empty() && calls.back() == "flash";
		std::string const what = "RadarTrackingUpdate: flash, start " + std::to_string(f.Start) + " left "
			+ std::to_string(f.Left);
		Check(what.c_str(), flashed == f.Expected);
	}
	// FIX RadarTrackingFlashZeroTime: a FlashFrameTime of 0 is no flash
	// step (the executable's idiv traps; SIGFPE by default).
	if constexpr (Fixes::Enabled) {
		RulesClass::Instance->FlashFrameTime = 0;
		t.RadarFlashTimer.StartTime = -1;
		t.RadarFlashTimer.TimeLeft = 14;
		calls.clear();
		t.TechnoClass::RadarTrackingUpdate(false);
		Check("RadarTrackingUpdate: a step of 0 frames does not flash", calls.empty() || calls.back() != "flash");
		RulesClass::Instance->FlashFrameTime = 7;
	}
	t.Owner = &them;
	t.RadarFlashTimer.StartTime = -1;
	t.RadarFlashTimer.TimeLeft = 14;
	calls.clear();
	t.TechnoClass::RadarTrackingUpdate(false);
	Check("RadarTrackingUpdate: not the player's, no flash", calls == std::vector<std::string>{"visible 0"});

	t.Owner = nullptr;
	b.Owner = nullptr;
	foot.Owner = nullptr;
	SessionClass::Instance.GameMode = savedMode;
	HouseClass::CurrentPlayer = nullptr;
}

} // namespace

int main()
{
	static World world;
	TestIsRadarVisible(world);
	TestRadarTrackingUpdate(world);
	if (failures != 0) {
		std::printf("%d failures\n", failures);
		return 1;
	}
	std::printf("all passed\n");
	return 0;
}
