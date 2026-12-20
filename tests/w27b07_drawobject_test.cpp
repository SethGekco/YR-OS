// TechnoClass::DrawObject (0x705E00) of wave 27, batch b07. Expected values
// by hand from the disassembly (the calls to CC_Draw_Shape read back
// through the shape spy, tests/w12u_shapespy.h):
// - nothing for a null shape; shadow = DrawShadows (0x822CF1); the visual
//   character (slot 26 with 0, 0). With no flags to remove, the table at
//   0x70660C (read from the executable) for 1 to 5: 1 flags 2, 2 and 3
//   flags 4, 4 CloakProgress (+0x224) ? 4 : 2, 5 nothing drawn.
// - warping (slots 117, 118): | 6 for a DoubleThick building, else | 4.
// - the drawer: GetRemapColour (slot 121) unless a TerrainPalette
//   building (its cell's light) or unit (0xB1D140).
// - the point; a unit (no shadow for a visceroid, +0xE18, +0xE19) or
//   infantry: slot 114 == 0: depth slot 187 + zAdjust; else zAdjust -
//   AdjustForZ(slot 116), no shadow. Aircraft: Y and depth less
//   AdjustForZ(slot 116). NoShadow (+0xD98, slot 33): no shadow.
// - not clearly visible to the player (slot 272): the disguise (slot 51,
//   asked again when the first answer is no overlay type) of kind 0x15 or
//   0x25: the cell's (slot 111) light and Intensity_Terrain; else the
//   disguise house's (slot 52) scheme; none there: the player's.
// - flags: 0x2000 for zGradient != -1, 0x4000 for zWrite, 0x800, 0x20 for
//   a TerrainPalette unit (no shadow); less removeFlags.
// - the player's own (0x50B6F0) disguised (slot 49): slot 271's flags.
// - light: slot 281 of the brightness; iron curtained (slot 88): 0x70E380
//   then 0x70E4B0.
// - the tint 0 on a shrouded cell (0x487950 of slot 18's cell).
// - the table at 0x706620 for 0 to 4: 0 and 1 draw (flags | 0x600, no
//   remap, depth - 2, zGradient, light, tint, the depth shape and its
//   frame and offset) and, with shadow, the shadow: frame + Frames / 2,
//   flags & ~6 | 0x601, -4 - AdjustForZ(slot 116), gradient 0, 1000, 14
//   up on a carryall (+0x424); 2 to 4 draw once; anything else nothing.
// VERIFIES 0x705E00
#include "w10a_world.h"
#include "w12u_shapespy.h"

#include "convert/colorscheme.h"
#include "house/houseclass.h"
#include "overlaytype/overlaytypeclass.h"
#include "session/sessionclass.h"
#include "tactical/tacticalclass.h"
#include "terraintype/terraintypeclass.h"
#include "unittype/unittypeclass.h"
#include "library/library.h"

#include <cstdio>
#include <string>
#include <vector>

using namespace W10a;

namespace {

static_assert(static_cast<int>(AbstractType::OverlayType) == 0x15);
static_assert(static_cast<int>(AbstractType::TerrainType) == 0x25);

CoordStruct const Spot{5 * 256 + 128, 5 * 256 + 128, 0};

template<class Base>
class Probe : public Base
{
public:
	template<class... A>
	explicit Probe(A... a) : Base(a...)
	{
		this->Location = Spot;
		this->InLimbo = false;
	}
	int VisualCharacter(short, HouseClass *) const override { return Visual; }
	bool IsBeingWarpedOut() const override { return WarpOut; }
	bool IsWarpingIn() const override { return WarpIn; }
	LightConvertClass * GetRemapColour() const override { return Remap; }
	int GetZAdjustment() const override { return ZAdjust; }
	int GetZ() const override { return ZAnswer; }
	int GetHeight() const override { return HeightAnswer; }
	TechnoTypeClass * GetTechnoType() const override { return TypeP; }
	bool IsClearlyVisibleTo(HouseClass *) const override { return Clear; }
	bool IsDisguised() const override { return Disguised; }
	ObjectTypeClass * GetDisguise(bool) const override
	{
		++DisguiseAsks;
		return DisguiseP;
	}
	HouseClass * GetDisguiseHouse(bool) const override { return DisguiseHouseP; }
	unsigned GetDisguiseFlags(unsigned flags) const override { return flags ^ 0x100; }
	int GetFlashingIntensity(int intensity) const override { return intensity + 5; }
	bool IsIronCurtained() const override { return Curtained; }
	CoordStruct * GetCoords(CoordStruct * result) const override
	{
		*result = Spot;
		return result;
	}

	int Visual = 0;
	bool WarpOut = false;
	bool WarpIn = false;
	LightConvertClass * Remap = nullptr;
	int ZAdjust = 0;
	int ZAnswer = 0;
	int HeightAnswer = 0;
	TechnoTypeClass * TypeP = nullptr;
	bool Clear = true;
	bool Disguised = false;
	ObjectTypeClass * DisguiseP = nullptr;
	HouseClass * DisguiseHouseP = nullptr;
	mutable int DisguiseAsks = 0;
	bool Curtained = false;
};

struct Want
{
	ShapeSpy::Palette * Convert;
	int Frame;
	int X;
	int Y;
	unsigned Flags;
	int ZAdjust;
	int ZGradient;
	int Brightness;
	int Tint;
};

RectangleStruct const Bounds{8, 4, 1000, 700};

bool Drew(ShapeSpy::Spy & spy, SHPStruct * shape, std::vector<Want> const & wants)
{
	std::vector<ShapeSpy::Drawn> const draws = spy.Draws(Point2D{Bounds.X, Bounds.Y});
	spy.Clear();
	if (draws.size() != wants.size()) {
		std::printf("  %d draws, %d wanted\n", static_cast<int>(draws.size()), static_cast<int>(wants.size()));
		return false;
	}
	bool all = true;
	for (std::size_t i = 0; i < draws.size(); ++i) {
		ShapeSpy::Drawn const & d = draws[i];
		Want const & w = wants[i];
		bool const ok = d.Target == DSurface::Temp && d.Convert == w.Convert->Get() && d.Shape == shape
			&& d.Frame == w.Frame && d.Where.X == w.X && d.Where.Y == w.Y && d.Entry == w.Convert->EntryFor(w.Flags)
			&& d.Remap == nullptr && d.Depth == ShapeSpy::Spy::DepthAt(d.Pixel.Y, w.ZAdjust, w.ZGradient)
			&& d.Brightness == w.Brightness && d.Tint == w.Tint;
		if (!ok) {
			std::printf("  draw %d: convert %s, at (%d, %d), frame %d, entry %d (%d), depth %d (%d), brightness %d, "
				"tint %d\n", static_cast<int>(i), d.Convert == w.Convert->Get() ? "ok" : "wrong", d.Where.X, d.Where.Y,
				d.Frame, d.Entry, w.Convert->EntryFor(w.Flags), d.Depth,
				ShapeSpy::Spy::DepthAt(d.Pixel.Y, w.ZAdjust, w.ZGradient), d.Brightness, d.Tint);
		}
		all = all && ok;
	}
	return all;
}

void TestDrawObject(World & world)
{
	world.Reset();
	ShapeSpy::Spy spy;
	ShapeSpy::Palette remap;
	ShapeSpy::Palette playerLight;
	ShapeSpy::Palette otherLight;
	ShapeSpy::Palette cellLight;
	ShapeSpy::Sprite sprite(4, 2, 8);
	spy.Watch(sprite);
	SHPStruct * const shape = sprite.Get();
	bool const savedShadows = TechnoClass::DrawShadows;
	int const savedMode = SessionClass::Instance.GameMode;
	HouseClass * const savedPlayer = HouseClass::CurrentPlayer;
	SessionClass::Instance.GameMode = 1; // not a campaign: the player's own is CurrentPlayer
	static HouseClass me;
	static HouseClass them;
	static HouseClass plain;
	me.ColorSchemeIndex = 1;
	them.ColorSchemeIndex = 2;
	plain.ColorSchemeIndex = 0;
	HouseClass::CurrentPlayer = &me;
	ColorScheme none;
	ColorScheme mine;
	ColorScheme other;
	mine.LightConvert = playerLight.Get();
	other.LightConvert = otherLight.Get();
	ColorScheme * schemes[3] = {&none, &mine, &other};
	LentArray<ColorScheme *> lentSchemes(ColorScheme::Array, schemes, 3);
	CellClass & cell = world.At(5, 5);
	cell.LightConvert = cellLight.Get();
	cell.Intensity_Terrain = 640;
	cell.AltFlags |= static_cast<unsigned>(AltCellFlag::Mapped);
	Check("the cell is not shrouded", !cell.IsShrouded()); // 0x487950, separately verified
	int const tint = 0x123;

	UnitTypeClass & type = *new UnitTypeClass();
	Probe<FakeTechno> t(AbstractType::Infantry);
	t.Owner = &them;
	t.Remap = remap.Get();
	t.TypeP = &type;
	t.ZAdjust = 3;
	Point2D const at{300, 200};
	// The point read back as passed (inside the bounds).
	int const ax = at.X;
	int const ay = at.Y;
	auto draw = [&](int frame, int zAdjust, int zGradient, bool zWrite, int brightness, unsigned remove) {
		t.TechnoClass::DrawObject(shape, frame, &at, &Bounds, 0, 0, zAdjust, zGradient, zWrite, brightness, tint,
			nullptr, 0, 0, 0, remove);
	};

	t.TechnoClass::DrawObject(nullptr, 0, &at, &Bounds, 0, 0, 0, 0, false, 1000, 0, nullptr, 0, 0, 0, 0);
	Check("DrawObject: no shape, nothing", spy.Count() == 0);

	// Infantry on the ground, shadows on: the picture (depth slot 187 +
	// zAdjust, less 2), then the shadow (half the frames on, -4 -
	// AdjustForZ(0)).
	TechnoClass::DrawShadows = true;
	int const lift0 = TacticalClass::AdjustForZ(0); // 0x6D20E0, separately verified
	draw(1, 10, 0, true, 900, 0);
	Check("DrawObject: normal, picture and shadow", Drew(spy, shape, {
		{&remap, 1, ax, ay, 0x6E00, 3 + 10 - 2, 0, 905, tint},
		{&remap, 5, ax, ay, 0x6E01, -4 - lift0, 0, 1000, 0}}));
	// zGradient -1: no 0x2000; no zWrite: no 0x4000.
	draw(2, 10, -1, false, 900, 0);
	Check("DrawObject: gradient -1, no write", Drew(spy, shape, {
		{&remap, 2, ax, ay, 0xE00, 11, -1, 905, tint},
		{&remap, 6, ax, ay, 0xE01, -4 - lift0, 0, 1000, 0}}));
	// A shrouded cell: no tint.
	cell.AltFlags &= ~static_cast<unsigned>(AltCellFlag::Mapped);
	Check("the cell is shrouded", cell.IsShrouded());
	draw(1, 10, 0, true, 900, 0);
	Check("DrawObject: shrouded, tint 0", Drew(spy, shape, {
		{&remap, 1, ax, ay, 0x6E00, 11, 0, 905, 0}, {&remap, 5, ax, ay, 0x6E01, -4 - lift0, 0, 1000, 0}}));
	cell.AltFlags |= static_cast<unsigned>(AltCellFlag::Mapped);
	// Shadows off; NoShadow.
	TechnoClass::DrawShadows = false;
	draw(1, 10, 0, true, 900, 0);
	Check("DrawObject: shadows off", Drew(spy, shape, {{&remap, 1, ax, ay, 0x6E00, 11, 0, 905, tint}}));
	TechnoClass::DrawShadows = true;
	type.NoShadow = true;
	draw(1, 10, 0, true, 900, 0);
	Check("DrawObject: NoShadow", Drew(spy, shape, {{&remap, 1, ax, ay, 0x6E00, 11, 0, 905, tint}}));
	type.NoShadow = false;
	// Off the ground: depth zAdjust - AdjustForZ(Z), no shadow.
	t.HeightAnswer = 50;
	t.ZAnswer = 300;
	int const lift = TacticalClass::AdjustForZ(300);
	Check("AdjustForZ(300) is no lift of 0", lift != lift0);
	draw(1, 10, 0, true, 900, 0);
	Check("DrawObject: infantry in the air", Drew(spy, shape, {{&remap, 1, ax, ay, 0x6E00, 10 - lift - 2, 0, 905, tint}}));
	t.HeightAnswer = 0;
	// On a carryall (height 0): the shadow 14 up and its lift from Z.
	t.IsOnCarryall = true;
	draw(1, 10, 0, true, 900, 0);
	Check("DrawObject: carryall, the shadow 14 up", Drew(spy, shape, {
		{&remap, 1, ax, ay, 0x6E00, 11, 0, 905, tint},
		{&remap, 5, ax, ay - 14, 0x6E01, -4 - lift, 0, 1000, 0}}));
	t.IsOnCarryall = false;
	t.ZAnswer = 0;

	// The visual characters with nothing removed.
	struct Visual
	{
		int Character;
		int Cloak;
		unsigned Extra;
		bool Draws;
		bool Shadow;
	};
	Visual const visuals[] = {
		{0, 0, 0, true, true}, {1, 0, 2, true, true}, {2, 0, 4, true, false}, {3, 0, 4, true, false},
		{4, 0, 2, true, false}, {4, 1, 4, true, false}, {5, 0, 0, false, false}, {6, 0, 0, false, false},
		{-1, 0, 0, false, false},
	};
	for (Visual const & v : visuals) {
		t.Visual = v.Character;
		t.CloakProgress.Value = v.Cloak;
		draw(1, 10, 0, true, 900, 0);
		std::vector<Want> wants;
		if (v.Draws) {
			wants.push_back({&remap, 1, ax, ay, 0x6E00 | v.Extra, 11, 0, 905, tint});
		}
		if (v.Shadow) {
			wants.push_back({&remap, 5, ax, ay, (0x6E01 | v.Extra) & ~6u, -4 - lift0, 0, 1000, 0});
		}
		std::string const what = "DrawObject: visual " + std::to_string(v.Character) + " cloak " + std::to_string(v.Cloak);
		Check(what.c_str(), Drew(spy, shape, wants));
	}
	t.CloakProgress.Value = 0;
	// With flags to remove the first table is skipped: Indistinct adds
	// nothing, Hidden (5) still draws nothing (the second table).
	t.Visual = 1;
	draw(1, 10, 0, true, 900, 0x4000);
	Check("DrawObject: removeFlags skip the visual's flags", Drew(spy, shape, {
		{&remap, 1, ax, ay, 0x2E00, 11, 0, 905, tint}, {&remap, 5, ax, ay, 0x2E01, -4 - lift0, 0, 1000, 0}}));
	t.Visual = 5;
	draw(1, 10, 0, true, 900, 0x4000);
	Check("DrawObject: hidden with removeFlags, nothing", spy.Count() == 0);
	t.Visual = 2;
	draw(1, 10, 0, true, 900, 0x800);
	Check("DrawObject: removeFlags take 0x800 (0x600 added after)", Drew(spy, shape, {
		{&remap, 1, ax, ay, 0x6600, 11, 0, 905, tint}}));
	t.Visual = 0;

	// Warping out or in: | 4 (not a building); the shadow drops it.
	t.WarpOut = true;
	draw(1, 10, 0, true, 900, 0);
	Check("DrawObject: warping out", Drew(spy, shape, {
		{&remap, 1, ax, ay, 0x6E04, 11, 0, 905, tint}, {&remap, 5, ax, ay, 0x6E01, -4 - lift0, 0, 1000, 0}}));
	t.WarpOut = false;
	t.WarpIn = true;
	draw(1, 10, 0, true, 900, 0);
	Check("DrawObject: warping in", Drew(spy, shape, {
		{&remap, 1, ax, ay, 0x6E04, 11, 0, 905, tint}, {&remap, 5, ax, ay, 0x6E01, -4 - lift0, 0, 1000, 0}}));
	t.WarpIn = false;

	// The player's own and disguised: slot 271's flags.
	t.Owner = &me;
	t.Disguised = true;
	draw(1, 10, 0, true, 900, 0);
	Check("DrawObject: mine and disguised, slot 271", Drew(spy, shape, {
		{&remap, 1, ax, ay, 0x6F00, 11, 0, 905, tint}, {&remap, 5, ax, ay, 0x6F01, -4 - lift0, 0, 1000, 0}}));
	t.Owner = &them;
	draw(1, 10, 0, true, 900, 0);
	Check("DrawObject: theirs and disguised, no change", Drew(spy, shape, {
		{&remap, 1, ax, ay, 0x6E00, 11, 0, 905, tint}, {&remap, 5, ax, ay, 0x6E01, -4 - lift0, 0, 1000, 0}}));
	t.Disguised = false;

	// Not clearly visible to the player.
	TechnoClass::DrawShadows = false;
	t.Clear = false;
	OverlayTypeClass & overlay = *new OverlayTypeClass();
	TerrainTypeClass & tree = *new TerrainTypeClass();
	UnitTypeClass & tank = *new UnitTypeClass();
	struct Seen
	{
		ObjectTypeClass * Disguise;
		HouseClass * House;
		ShapeSpy::Palette * Convert;
		int Brightness;
		int Asks;
		char const * What;
	};
	Seen const seen[] = {
		{&overlay, &them, &cellLight, 645, 1, "an overlay: the cell's light"},
		{&tree, &them, &cellLight, 645, 2, "a tree: the cell's light, asked twice"},
		{&tank, &them, &otherLight, 905, 2, "a tank: the disguise house's scheme"},
		{&tank, &plain, &playerLight, 905, 2, "a house without a scheme light: the player's"},
	};
	for (Seen const & s : seen) {
		t.DisguiseP = s.Disguise;
		t.DisguiseHouseP = s.House;
		t.DisguiseAsks = 0;
		draw(1, 10, 0, true, 900, 0);
		std::string const what = std::string("DrawObject: not clearly visible, ") + s.What;
		Check(what.c_str(), Drew(spy, shape, {{s.Convert, 1, ax, ay, 0x6E00, 11, 0, s.Brightness, tint}})
			&& t.DisguiseAsks == s.Asks);
	}
	t.DisguiseP = nullptr;
	t.DisguiseHouseP = nullptr;
	t.Clear = true;

	// Aircraft: up by AdjustForZ(Z), depth likewise.
	Probe<FakeTechno> plane(AbstractType::Aircraft);
	plane.Owner = &them;
	plane.Remap = remap.Get();
	plane.TypeP = &type;
	plane.ZAnswer = 300;
	plane.HeightAnswer = 300;
	plane.TechnoClass::DrawObject(shape, 3, &at, &Bounds, 0, 0, 10, 0, true, 900, tint, nullptr, 0, 0, 0, 0);
	Check("DrawObject: aircraft", Drew(spy, shape, {{&remap, 3, ax, ay - lift, 0x6E00, 10 - lift - 2, 0, 905, tint}}));

	// Iron curtained: the light through 0x70E380 and 0x70E4B0 (both
	// separately verified; stage 2 doubles).
	t.Curtained = true;
	t.IronTintStage = 2;
	int const curtained = t.GetAirstrikeTintIntensity(t.GetInvulnerabilityTintIntensity(905));
	Check("the iron curtain tint changes the light", curtained != 905);
	draw(1, 10, 0, true, 900, 0);
	Check("DrawObject: iron curtained light", Drew(spy, shape, {{&remap, 1, ax, ay, 0x6E00, 11, 0, curtained, tint}}));
	{
		// Seen as a tree: gamemd lights the tree as curtained; LIBRARY
		// Delta6 (Phobos 0.5's fix) the tree's own light. Seen as a tank it
		// is still curtained.
		t.Clear = false;
		t.DisguiseP = &tree;
		t.DisguiseHouseP = &them;
		int const treeCurtained = t.GetAirstrikeTintIntensity(t.GetInvulnerabilityTintIntensity(645));
		Check("the iron curtain tint changes the tree's light", treeCurtained != 645);
		draw(1, 10, 0, true, 900, 0);
		Check("DrawObject: curtained, seen as a tree", Drew(spy, shape, {
			{&cellLight, 1, ax, ay, 0x6E00, 11, 0, treeCurtained, tint}}));
		Library::Select(Library::Id::Delta6);
		draw(1, 10, 0, true, 900, 0);
		Check("DrawObject: curtained, seen as a tree, delta6: the tree's light", Drew(spy, shape, {
			{&cellLight, 1, ax, ay, 0x6E00, 11, 0, 645, tint}}));
		t.DisguiseP = &overlay;
		draw(1, 10, 0, true, 900, 0);
		Check("DrawObject: curtained, seen as an overlay, delta6: its light", Drew(spy, shape, {
			{&cellLight, 1, ax, ay, 0x6E00, 11, 0, 645, tint}}));
		t.DisguiseP = &tank;
		draw(1, 10, 0, true, 900, 0);
		Check("DrawObject: curtained, seen as a tank, delta6: curtained", Drew(spy, shape, {
			{&otherLight, 1, ax, ay, 0x6E00, 11, 0, curtained, tint}}));
		Library::Clear();
		t.DisguiseP = nullptr;
		t.DisguiseHouseP = nullptr;
		t.Clear = true;
	}
	t.Curtained = false;
	draw(1, 10, 0, true, 900, 0);
	Check("DrawObject: not curtained, the tint stage unread", Drew(spy, shape, {
		{&remap, 1, ax, ay, 0x6E00, 11, 0, 905, tint}}));
	t.IronTintStage = 0;

	// A unit: a visceroid casts no shadow.
	TechnoClass::DrawShadows = true;
	UnitTypeClass & blob = *new UnitTypeClass();
	Probe<FakeUnit> & unit = *new Probe<FakeUnit>(); // never deleted
	unit.Type = &blob;
	unit.Owner = &them;
	unit.Remap = remap.Get();
	unit.TypeP = &blob;
	unit.ZAdjust = 3;
	auto drawUnit = [&]() {
		unit.TechnoClass::DrawObject(shape, 1, &at, &Bounds, 0, 0, 10, 0, true, 900, tint, nullptr, 0, 0, 0, 0);
	};
	drawUnit();
	Check("DrawObject: a unit, with shadow", Drew(spy, shape, {
		{&remap, 1, ax, ay, 0x6E00, 11, 0, 905, tint}, {&remap, 5, ax, ay, 0x6E01, -4 - lift0, 0, 1000, 0}}));
	blob.LargeVisceroid = true;
	drawUnit();
	Check("DrawObject: a large visceroid, no shadow", Drew(spy, shape, {{&remap, 1, ax, ay, 0x6E00, 11, 0, 905, tint}}));
	blob.LargeVisceroid = false;
	blob.SmallVisceroid = true;
	drawUnit();
	Check("DrawObject: a small visceroid, no shadow", Drew(spy, shape, {{&remap, 1, ax, ay, 0x6E00, 11, 0, 905, tint}}));
	blob.SmallVisceroid = false;
	unit.HeightAnswer = 50;
	unit.ZAnswer = 300;
	drawUnit();
	Check("DrawObject: a unit off the ground", Drew(spy, shape, {{&remap, 1, ax, ay, 0x6E00, 10 - lift - 2, 0, 905, tint}}));
	RetireVehicle(unit);

	cell.LightConvert = nullptr;
	cell.AltFlags &= ~static_cast<unsigned>(AltCellFlag::Mapped);
	TechnoClass::DrawShadows = savedShadows;
	SessionClass::Instance.GameMode = savedMode;
	HouseClass::CurrentPlayer = savedPlayer;
	mine.LightConvert = nullptr;
	other.LightConvert = nullptr;
	t.Owner = nullptr;
	plane.Owner = nullptr;
}

} // namespace

int main()
{
	static World world;
	TestDrawObject(world);
	if (failures != 0) {
		std::printf("%d failures\n", failures);
		return 1;
	}
	std::printf("all passed\n");
	return 0;
}
