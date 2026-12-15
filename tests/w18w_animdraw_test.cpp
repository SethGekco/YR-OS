// AnimClass's draw (wave 18a, world).
// VERIFIES 0x422CA0
//
// Expected values by hand from the disassembly; the fading thresholds from
// a Python model of the x87's chopped multiply (10 * 0.6 chops to
// 5.999999999999999, so frame 6 of End 10 is past it; 10 * 0.4 and
// 10 * 0.2 are exact). The draws run CC_Draw_Shape (0x4AED70, converted)
// into tests/w12u_shapespy.h's screen; DepthAt is that file's model of the
// depth formula. TacticalClass::HeightToPixelFactor is 1/64, so
// AdjustForZ is height / 64 (plus 1 from 728 up) plus a half, truncated:
// 0 for 0, 4 for 256, 13 for 768, 14 for 800. The cell's light is given,
// so the branch that makes one (CellClass::InitLightConvert, verified
// elsewhere) is not run. The tint words are [ColorAdd] packed by hand for
// colour modes 2 and 0 (TintWord's packing, as BuildingClass::DrawIt's).
#include "ini/cciniclass.h"
#include "library/delta3.h"
#include "library/delta4.h"
#include "library/gamma5.h"
#include "library/library.h"
#include "w12n_common.h"
#include "w12u_shapespy.h"
#include "fakes.h"

#include "convert/colorscheme.h"
#include "drawing/drawing.h"
#include "game/fpscounter.h"
#include "game/gameoptionsclass.h"
#include "graphics/shpstruct.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "particle/particleclass.h"
#include "tactical/tacticalclass.h"
#include "techno/technoclass.h"

#include <cstdint>
#include <cstring>
#include <vector>

using namespace W12n;

namespace {

World * worldPointer = nullptr;

template<class T>
T * Fake(unsigned id)
{
	return reinterpret_cast<T *>(static_cast<std::uintptr_t>(id));
}

RectangleStruct const View{0, 0, 640, 400};
Point2D const Where{100, 120};

// The palettes and the picture the draws go through.
struct Scene
{
	ShapeSpy::Spy Spy;
	ShapeSpy::Palette CellLight; // the cell's LightConvert
	ShapeSpy::Palette Anim;      // ParticleClass::AnimPalette (ANIM.PAL)
	ShapeSpy::Palette Scheme;    // the colour scheme's LightConvert
	ShapeSpy::Palette Own;       // the animation's own LightConvert
	ShapeSpy::Palette Owners;    // its owner's colour scheme's (Delta 4)
	ShapeSpy::Sprite Image{20, 10, 8};
};

// A plain type: frames 0 to 10, drawn 3 pixels down; every field a test
// changes is set again here.
AnimTypeClass & Plain(Scene & scene)
{
	static AnimTypeClass type;
	type.Start = 0;
	type.End = 10;
	type.LoopStart = 0;
	type.LoopEnd = 10;
	type.Rate = 1;
	type.Image = scene.Image.Get();
	type.YDrawOffset = 3;
	type.DetailLevel = 0;
	type.TranslucencyDetailLevel = 0;
	type.Translucent = false;
	type.Translucency = 0;
	type.DoubleThick = false;
	type.ShouldFogRemove = false;
	type.IsVeins = false;
	type.UseNormalLight = false;
	type.AltPalette = false;
	type.Tiled = false;
	type.Flat = false;
	type.Shadow = false;
	return type;
}

// An animation of `type` at the centre of (5, 5), on frame 3, ZAdjust 7.
AnimClass * Make(AnimTypeClass & type)
{
	AnimClass * const anim = new AnimClass(&type, Centre(5, 5), 0, 1, 0x600u, 0, false);
	anim->Location = Centre(5, 5);
	anim->Animation.Value = 3;
	anim->ZAdjust = 7;
	return anim;
}

std::vector<ShapeSpy::Drawn> Draw(Scene & scene, AnimClass const * anim, Point2D where = Where)
{
	scene.Spy.Clear();
	anim->DrawIt(&where, &View);
	return scene.Spy.Draws();
}

// The palette entry one draw of `flags` picks.
bool Flags(Scene & scene, ShapeSpy::Drawn const & drawn, unsigned flags)
{
	ShapeSpy::Palette * palette = &scene.Anim;
	if (drawn.Convert == scene.CellLight.Get()) {
		palette = &scene.CellLight;
	} else if (drawn.Convert == scene.Scheme.Get()) {
		palette = &scene.Scheme;
	} else if (drawn.Convert == scene.Own.Get()) {
		palette = &scene.Own;
	}
	return drawn.Entry == palette->EntryFor(flags);
}

// One draw of frame `frame` at `y` (x 100) with `flags`: the result.
bool One(Scene & scene, std::vector<ShapeSpy::Drawn> const & draws, int frame, int y, unsigned flags)
{
	return draws.size() == 1 && draws[0].Frame == frame && draws[0].Where.X == 100 && draws[0].Where.Y == y
		&& Flags(scene, draws[0], flags);
}

void TestPlain(Scene & scene)
{
	AnimTypeClass & type = Plain(scene);
	AnimClass * const anim = Make(type);
	Check("entries: 0x2E00, 0x2E02, 0x2E04, 0x2E06, 0x2601 and 0xE01 pick blitters of their own",
		scene.Anim.EntryFor(0x2E00) != scene.Anim.EntryFor(0x2E02)
			&& scene.Anim.EntryFor(0x2E02) != scene.Anim.EntryFor(0x2E04)
			&& scene.Anim.EntryFor(0x2E04) != scene.Anim.EntryFor(0x2E06)
			&& scene.Anim.EntryFor(0x2E00) != scene.Anim.EntryFor(0x2E06)
			&& scene.Anim.EntryFor(0x2601) != scene.Anim.EntryFor(0x2E00)
			&& scene.Anim.EntryFor(0xE01) != scene.Anim.EntryFor(0x2E00));

	// A plain draw: frame 3 through ANIM.PAL at the cell's normal light,
	// YDrawOffset down, flags 0x600 | 0x800 | 0x2000, YDrawOffset +
	// ZAdjust - 0 - 2 closer, gradient 2.
	std::vector<ShapeSpy::Drawn> draws = Draw(scene, anim);
	CheckIs("plain: one draw", static_cast<long long>(draws.size()), 1);
	if (draws.size() == 1) {
		ShapeSpy::Drawn const & d = draws[0];
		Check("plain: onto DSurface::Temp through ANIM.PAL", d.Target == &scene.Spy.Screen && d.Convert == scene.Anim.Get());
		Check("plain: frame 3, YDrawOffset below `location`", d.Shape == scene.Image.Get() && d.Frame == 3
			&& d.Where.X == 100 && d.Where.Y == 123);
		Check("plain: flags 0x2E00", Flags(scene, d, 0x2E00));
		CheckIs("plain: depth 3 + 7 - 2, gradient 2", d.Depth, ShapeSpy::Spy::DepthAt(118, 8, 2));
		Check("plain: the cell's normal light, no remap or tint", d.Brightness == 600 && d.Remap == nullptr
			&& d.Tint == 0);
	}

	// The shadow: half the frames on, at `location` itself, the
	// translucency bits off and 0x601 on, -2 closer, gradient 0, 1000.
	type.Shadow = true;
	draws = Draw(scene, anim);
	CheckIs("shadow: two draws", static_cast<long long>(draws.size()), 2);
	if (draws.size() == 2) {
		ShapeSpy::Drawn const & s = draws[1];
		Check("shadow: frame 7 at `location`, ANIM.PAL", s.Frame == 7 && s.Where.X == 100 && s.Where.Y == 120
			&& s.Convert == scene.Anim.Get());
		Check("shadow: flags 0xE01", Flags(scene, s, 0xE01));
		CheckIs("shadow: depth -2, gradient 0", s.Depth, ShapeSpy::Spy::DepthAt(115, -2, 0));
		Check("shadow: brightness 1000, no tint", s.Brightness == 1000 && s.Tint == 0);
	}
	anim->TranslucencyLevel = 8;
	draws = Draw(scene, anim);
	Check("shadow: translucent picture 0x2E04, its shadow still 0xE01", draws.size() == 2
		&& Flags(scene, draws[0], 0x2E04) && Flags(scene, draws[1], 0xE01));
	anim->TranslucencyLevel = 0;

	// Raised: AdjustForZ(800) is 14, taken from both depths.
	anim->Location.Z = 800;
	draws = Draw(scene, anim);
	Check("raised: the picture 3 + 7 - 14 - 2, the shadow -2 - 14", draws.size() == 2
		&& draws[0].Depth == ShapeSpy::Spy::DepthAt(118, -6, 2) && draws[1].Depth == ShapeSpy::Spy::DepthAt(115, -16, 0));
	anim->Location.Z = 0;

	// Flat: one draw (no shadow), 3 closer, gradient 0.
	type.Flat = true;
	draws = Draw(scene, anim);
	Check("flat: one draw, frame 3, 0x2E00", One(scene, draws, 3, 123, 0x2E00));
	if (draws.size() == 1) {
		CheckIs("flat: depth 3 + 7 - 3, gradient 0", draws[0].Depth, ShapeSpy::Spy::DepthAt(118, 7, 0));
		CheckIs("flat: the normal light", draws[0].Brightness, 600);
	}
	type.Flat = false;
	type.Shadow = false;

	// Shadow-flagged (1): no 0x800.
	anim->AnimFlags = 0x601;
	draws = Draw(scene, anim);
	Check("flags 0x601: drawn 0x2601", One(scene, draws, 3, 123, 0x2601));
	anim->AnimFlags = 0x600;

	delete anim;
}

// LIBRARY Delta3 XDrawOffset= (Phobos 0.3): across by it, as YDrawOffset=
// down; Delta 2 does not read it.
void TestXOffset(Scene & scene)
{
	AnimTypeClass & type = Plain(scene);
	std::strcpy(type.ID, "W18WXOFF");
	AnimClass * const anim = Make(type);
	CCINIClass ini;
	ini.WriteString("W18WXOFF", "XDrawOffset", "-7");
	for (Library::Id const id : {Library::Id::Delta3, Library::Id::Delta2}) {
		bool const delta3 = id == Library::Id::Delta3;
		Library::Clear();
		Library::Select(id);
		Library::Read_Anim_Type(&type, &ini);
		std::vector<ShapeSpy::Drawn> const draws = Draw(scene, anim);
		Check(delta3 ? "delta3 XDrawOffset=-7: 7 to the left" : "delta2: XDrawOffset not read",
			draws.size() == 1 && draws[0].Where.X == (delta3 ? 93 : 100) && draws[0].Where.Y == 123);
	}
	Library::Clear();
	type.ID[0] = '\0';
	delete anim;
}

void TestNothing(Scene & scene)
{
	AnimTypeClass & type = Plain(scene);
	AnimClass * const anim = Make(type);

	type.Image = nullptr;
	CheckIs("no picture: nothing", static_cast<long long>(Draw(scene, anim).size()), 0);
	type.Image = scene.Image.Get();

	anim->Invisible = true;
	CheckIs("invisible: nothing", static_cast<long long>(Draw(scene, anim).size()), 0);
	anim->Invisible = false;

	type.DetailLevel = 3;
	CheckIs("type DetailLevel 3 over the options' 2: nothing", static_cast<long long>(Draw(scene, anim).size()), 0);
	type.DetailLevel = 2;
	CheckIs("type DetailLevel 2: drawn", static_cast<long long>(Draw(scene, anim).size()), 1);

	// Below the minimum rate (30): a type above DetailLevel 1 is left out.
	FPSCounter::CurrentFrameRate = 20;
	CheckIs("rate 20 of 30, DetailLevel 2: nothing", static_cast<long long>(Draw(scene, anim).size()), 0);
	type.DetailLevel = 1;
	CheckIs("rate 20 of 30, DetailLevel 1: drawn", static_cast<long long>(Draw(scene, anim).size()), 1);
	FPSCounter::CurrentFrameRate = 60;
	FPSCounter::ReducedEffects = false;
	type.DetailLevel = 0;

	anim->IsFogged = true;
	CheckIs("fogged: drawn", static_cast<long long>(Draw(scene, anim).size()), 1);
	type.ShouldFogRemove = true;
	CheckIs("fogged, ShouldFogRemove: nothing", static_cast<long long>(Draw(scene, anim).size()), 0);
	anim->IsFogged = false;
	CheckIs("ShouldFogRemove, not fogged: drawn", static_cast<long long>(Draw(scene, anim).size()), 1);
	type.ShouldFogRemove = false;

	delete anim;
}

void TestTranslucency(Scene & scene)
{
	AnimTypeClass & type = Plain(scene);
	AnimClass * const anim = Make(type);

	// Fading over the run (End 10).
	type.Translucent = true;
	anim->Animation.Value = 6;
	Check("fading: frame 6 past 10 * 0.6 (chopped): 0x2E06", One(scene, Draw(scene, anim), 6, 123, 0x2E06));
	anim->Animation.Value = 5;
	Check("fading: frame 5 past 10 * 0.4: 0x2E04", One(scene, Draw(scene, anim), 5, 123, 0x2E04));
	anim->Animation.Value = 4;
	Check("fading: frame 4 not past 4: 0x2E02", One(scene, Draw(scene, anim), 4, 123, 0x2E02));
	anim->Animation.Value = 2;
	Check("fading: frame 2 not past 2: 0x2E00", One(scene, Draw(scene, anim), 2, 123, 0x2E00));
	anim->TranslucencyLevel = 15;
	CheckIs("fading: TranslucencyLevel 15: nothing", static_cast<long long>(Draw(scene, anim).size()), 0);
	anim->TranslucencyLevel = 14;
	Check("fading: TranslucencyLevel 14: drawn", Draw(scene, anim).size() == 1);
	anim->TranslucencyLevel = 0;
	anim->Animation.Value = 3;
	type.Translucent = false;

	// The type's Translucency.
	type.Translucency = 25;
	Check("Translucency 25: 0x2E02", One(scene, Draw(scene, anim), 3, 123, 0x2E02));
	type.Translucency = 50;
	Check("Translucency 50: 0x2E04", One(scene, Draw(scene, anim), 3, 123, 0x2E04));
	type.Translucency = 75;
	Check("Translucency 75: 0x2E06", One(scene, Draw(scene, anim), 3, 123, 0x2E06));
	type.Translucency = 30;
	Check("Translucency 30: 0x2E00", One(scene, Draw(scene, anim), 3, 123, 0x2E00));
	anim->TranslucencyLevel = 15;
	CheckIs("Translucency, TranslucencyLevel 15: nothing", static_cast<long long>(Draw(scene, anim).size()), 0);
	type.Translucency = 0;

	// The animation's TranslucencyLevel (15 still drawn here).
	anim->TranslucencyLevel = 16;
	CheckIs("level 16: nothing", static_cast<long long>(Draw(scene, anim).size()), 0);
	anim->TranslucencyLevel = 15;
	Check("level 15: 0x2E04 (quirk: not 6)", One(scene, Draw(scene, anim), 3, 123, 0x2E04));
	anim->TranslucencyLevel = 11;
	Check("level 11: 0x2E04", One(scene, Draw(scene, anim), 3, 123, 0x2E04));
	anim->TranslucencyLevel = 6;
	Check("level 6: 0x2E04", One(scene, Draw(scene, anim), 3, 123, 0x2E04));
	anim->TranslucencyLevel = 5;
	Check("level 5: 0x2E02", One(scene, Draw(scene, anim), 3, 123, 0x2E02));
	anim->TranslucencyLevel = 1;
	Check("level 1: 0x2E02", One(scene, Draw(scene, anim), 3, 123, 0x2E02));

	// Above the options' detail: none of it (not even the cut-off).
	anim->TranslucencyLevel = 16;
	type.TranslucencyDetailLevel = 3;
	Check("TranslucencyDetailLevel 3: level 16 drawn plain", One(scene, Draw(scene, anim), 3, 123, 0x2E00));
	type.TranslucencyDetailLevel = 0;
	anim->TranslucencyLevel = 0;

	// Under a temporal weapon.
	anim->UnderTemporal = true;
	Check("temporal: 0x2E04", One(scene, Draw(scene, anim), 3, 123, 0x2E04));
	type.DoubleThick = true;
	Check("temporal, DoubleThick: 0x2E06", One(scene, Draw(scene, anim), 3, 123, 0x2E06));
	anim->UnderTemporal = false;
	type.DoubleThick = false;

	delete anim;
}

void TestPalettes(Scene & scene, int schemeIndex)
{
	AnimTypeClass & type = Plain(scene);
	AnimClass * const anim = Make(type);

	type.UseNormalLight = true;
	std::vector<ShapeSpy::Drawn> draws = Draw(scene, anim);
	Check("UseNormalLight: ANIM.PAL at 1000", draws.size() == 1 && draws[0].Convert == scene.Anim.Get()
		&& draws[0].Brightness == 1000);
	type.UseNormalLight = false;

	type.AltPalette = true;
	draws = Draw(scene, anim);
	Check("AltPalette: the first colour scheme's, the normal light", draws.size() == 1
		&& draws[0].Convert == scene.Scheme.Get() && draws[0].Brightness == 600);
	{
		// LIBRARY Delta4 (Phobos 0.4): the owner's scheme.
		ColorScheme * const second = new ColorScheme();
		second->LightConvert = scene.Owners.Get();
		HouseClass house;
		house.ColorSchemeIndex = ColorScheme::Array.FindItemIndex(second);
		anim->Owner = &house;
		draws = Draw(scene, anim);
		Check("AltPalette, an owner, no series: the first scheme", draws.size() == 1
			&& draws[0].Convert == scene.Scheme.Get());
		Library::Clear();
		Library::Select(Library::Id::Delta4);
		draws = Draw(scene, anim);
		Check("delta4: AltPalette in the owner's scheme, the normal light", draws.size() == 1
			&& draws[0].Convert == scene.Owners.Get() && draws[0].Brightness == 600);
		anim->Owner = nullptr;
		draws = Draw(scene, anim);
		Check("delta4: no owner, the first scheme", draws.size() == 1 && draws[0].Convert == scene.Scheme.Get());
		Library::Clear();
		second->LightConvert = nullptr;
		delete second;
	}
	type.AltPalette = false;

	anim->LightConvert = scene.Own.Get();
	anim->TintColor = 850;
	draws = Draw(scene, anim);
	Check("its own palette at TintColor", draws.size() == 1 && draws[0].Convert == scene.Own.Get()
		&& draws[0].Brightness == 850);
	type.UseNormalLight = true;
	draws = Draw(scene, anim);
	Check("its own palette, UseNormalLight: 1000", draws.size() == 1 && draws[0].Convert == scene.Own.Get()
		&& draws[0].Brightness == 1000);
	type.UseNormalLight = false;
	// One that makes infantry: gamemd at TintColor still; Library Delta 4
	// (Phobos 0.4) at the cell's normal light.
	type.MakeInfantry = 0;
	draws = Draw(scene, anim);
	Check("makes infantry: its own palette at TintColor", draws.size() == 1 && draws[0].Brightness == 850);
	Library::Clear();
	Library::Select(Library::Id::Delta4);
	draws = Draw(scene, anim);
	Check("delta4 makes infantry: at the cell's normal light", draws.size() == 1 && draws[0].Convert == scene.Own.Get()
		&& draws[0].Brightness == 600);
	type.UseNormalLight = true;
	draws = Draw(scene, anim);
	Check("delta4 makes infantry, UseNormalLight: 1000", draws.size() == 1 && draws[0].Brightness == 1000);
	type.UseNormalLight = false;
	type.MakeInfantry = -1;
	draws = Draw(scene, anim);
	Check("delta4 no infantry made: TintColor", draws.size() == 1 && draws[0].Brightness == 850);
	Library::Clear();

	// A tile animation: the cell's palette at its terrain light, before
	// the animation's own.
	anim->UseCellLightConvert = true;
	draws = Draw(scene, anim);
	Check("tile animation: the cell's palette at its terrain light", draws.size() == 1
		&& draws[0].Convert == scene.CellLight.Get() && draws[0].Brightness == 700);
	type.UseNormalLight = true;
	draws = Draw(scene, anim);
	Check("tile animation, UseNormalLight: 1000", draws.size() == 1 && draws[0].Convert == scene.CellLight.Get()
		&& draws[0].Brightness == 1000);
	type.UseNormalLight = false;

	// Veins: the player's colour scheme at the cell's terrain light,
	// before everything else.
	static HouseClass * const player = new HouseClass();
	player->ColorSchemeIndex = schemeIndex;
	HouseClass::CurrentPlayer = player;
	type.IsVeins = true;
	draws = Draw(scene, anim);
	Check("veins: the player's scheme at the terrain light", draws.size() == 1
		&& draws[0].Convert == scene.Scheme.Get() && draws[0].Brightness == 700);
	type.UseNormalLight = true;
	draws = Draw(scene, anim);
	Check("veins, UseNormalLight: 1000", draws.size() == 1 && draws[0].Brightness == 1000);
	type.UseNormalLight = false;
	type.IsVeins = false;
	HouseClass::CurrentPlayer = nullptr;

	anim->UseCellLightConvert = false;
	anim->LightConvert = nullptr;
	delete anim;
}

void TestExtras(Scene & scene)
{
	AnimTypeClass & type = Plain(scene);
	AnimClass * const anim = Make(type);

	// Following an object 512 up: GetZ 256 + 512 (AdjustForZ 13), the
	// height over the ground 256 (AdjustForZ 4).
	static FakeObject carrier;
	carrier.Location = CoordStruct{0, 0, 512};
	anim->OwnerObject = &carrier;
	anim->Location.Z = 256;
	anim->HasExtras = true;
	std::vector<ShapeSpy::Drawn> draws = Draw(scene, anim);
	CheckIs("tumbler: two draws", static_cast<long long>(draws.size()), 2);
	if (draws.size() == 2) {
		ShapeSpy::Drawn const & g = draws[0];
		Check("tumbler: the ground picture first, 4 + 3 below, ANIM.PAL", g.Frame == 3 && g.Where.X == 100
			&& g.Where.Y == 127 && g.Convert == scene.Anim.Get());
		Check("tumbler: flags 0x2601", Flags(scene, g, 0x2601));
		CheckIs("tumbler: depth 3 - 13, gradient 0", g.Depth, ShapeSpy::Spy::DepthAt(122, -10, 0));
		Check("tumbler: brightness 1000, no tint", g.Brightness == 1000 && g.Tint == 0);
		ShapeSpy::Drawn const & d = draws[1];
		Check("tumbler: then the picture", d.Where.Y == 123 && Flags(scene, d, 0x2E00) && d.Brightness == 600);
		CheckIs("tumbler: the picture 3 + 7 - 13 - 2", d.Depth, ShapeSpy::Spy::DepthAt(118, -5, 2));
	}
	anim->HasExtras = false;
	anim->OwnerObject = nullptr;
	delete anim;
}

void TestTiled(Scene & scene)
{
	AnimTypeClass & type = Plain(scene);
	AnimClass * const anim = Make(type);
	anim->LightConvert = scene.Own.Get(); // not used by the column
	anim->TintColor = 850;
	type.YDrawOffset = 20;
	type.Shadow = true;
	type.Tiled = true;
	scene.Image.Frame(0, 0, 0, 1, 40); // frame 0 40 high: the step

	// From 90 - 20 = 70: drawn at 70, 30 and -10 (each 20 down), the
	// last below 0; depths 20 + 7 - 0 - 50, then 60 less each time.
	std::vector<ShapeSpy::Drawn> draws = Draw(scene, anim, Point2D{100, 90});
	CheckIs("tiled: three draws", static_cast<long long>(draws.size()), 3);
	if (draws.size() == 3) {
		Check("tiled: frame 3 at 90, 50 and 10", draws[0].Frame == 3 && draws[1].Frame == 3 && draws[2].Frame == 3
			&& draws[0].Where.Y == 90 && draws[1].Where.Y == 50 && draws[2].Where.Y == 10 && draws[0].Where.X == 100
			&& draws[2].Where.X == 100);
		Check("tiled: ANIM.PAL, not its own palette, at TintColor", draws[0].Convert == scene.Anim.Get()
			&& draws[2].Convert == scene.Anim.Get() && draws[0].Brightness == 850);
		Check("tiled: flags 0x2E00", Flags(scene, draws[0], 0x2E00) && Flags(scene, draws[2], 0x2E00));
		CheckIs("tiled: first depth -23, gradient 2", draws[0].Depth, ShapeSpy::Spy::DepthAt(85, -23, 2));
		CheckIs("tiled: second depth -83", draws[1].Depth, ShapeSpy::Spy::DepthAt(45, -83, 2));
		CheckIs("tiled: third depth -143", draws[2].Depth, ShapeSpy::Spy::DepthAt(5, -143, 2));
	}
	// From above the top: one draw.
	draws = Draw(scene, anim, Point2D{100, 15});
	Check("tiled: from 15 - 20 below 0, one draw at 15", draws.size() == 1 && draws[0].Where.Y == 15);

	scene.Image.Frame(0, 0, 0, 1, 1);
	anim->LightConvert = nullptr;
	delete anim;
}

void TestTint(Scene & scene, World & world)
{
	AnimTypeClass & type = Plain(scene);
	AnimClass * const anim = Make(type);
	CellClass & cell = world.At(5, 5);
	unsigned const savedAlt = cell.AltFlags;
	int const savedMode = Drawing::ColorMode;
	world.Rules.ColorAdd[3] = ColorStruct{0x10, 0x20, 0x04};
	world.Rules.ColorAdd[4] = ColorStruct{0x01, 0x02, 0x03};
	world.Rules.LaserTargetColor = 3;
	world.Rules.ForceShieldColor = 4;
	static FakeBuilding building;
	building.Airstrike = Fake<AirstrikeClass>(0x10);
	building.NextObject = nullptr;
	cell.FirstObject = &building;
	cell.AltFlags |= static_cast<unsigned>(AltCellFlag::Mapped);
	anim->IsBuildingAnim = true;
	Game::IsActive = true; // CellClass::GetBuilding answers only then

	// Mode 2: (0x420 << 5 | 4) | (0x210 << 6 | 4) | (0x210 << 5 | 4).
	Drawing::ColorMode = 2;
	std::vector<ShapeSpy::Drawn> draws = Draw(scene, anim);
	Check("airstrike: LaserTargetColor's word 0xC604", draws.size() == 1 && draws[0].Tint == 0xC604);
	building.IronCurtainTimer.Start(50);
	building.ForceShielded = 1;
	draws = Draw(scene, anim);
	Check("and force shielded: | ForceShieldColor's 0x0C63", draws.size() == 1 && draws[0].Tint == 0xCE67);
	building.ForceShielded = 0;
	draws = Draw(scene, anim);
	Check("iron curtained, not force shielded: the airstrike's alone", draws.size() == 1 && draws[0].Tint == 0xC604);
	// Library Delta 4 (Phobos 0.4): the Iron Curtain's own colour.
	world.Rules.IronCurtainColor = 4;
	Library::Clear();
	Library::Select(Library::Id::Delta4);
	draws = Draw(scene, anim);
	Check("delta4 iron curtained: | IronCurtainColor's 0x0C63", draws.size() == 1 && draws[0].Tint == 0xCE67);
	Library::Clear();
	world.Rules.IronCurtainColor = 0;
	building.ForceShielded = 1;
	building.Airstrike = nullptr;
	draws = Draw(scene, anim);
	Check("force shielded alone: 0x0C63", draws.size() == 1 && draws[0].Tint == 0x0C63);
	building.IronCurtainTimer.StartTime = -1;
	building.IronCurtainTimer.TimeLeft = 0;
	draws = Draw(scene, anim);
	Check("force shield flag without the curtain: none", draws.size() == 1 && draws[0].Tint == 0);
	building.ForceShielded = 0;

	// Mode 0: only the last packing, 0x210 << 5 | 4.
	building.Airstrike = Fake<AirstrikeClass>(0x10);
	Drawing::ColorMode = 0;
	draws = Draw(scene, anim);
	Check("mode 0: 0x4204", draws.size() == 1 && draws[0].Tint == 0x4204);

	// Off its building's cells: gamemd no tint, no building there; Library
	// Delta 4 (Phobos 0.4) the tint of the building whose animation it is.
	{
		FakeBuilding owner;
		owner.Airstrike = Fake<AirstrikeClass>(0x10);
		owner.Anims[0] = anim;
		int const buildings = BuildingClass::Array.Count;
		BuildingClass::Array.AddItem(&owner);
		cell.FirstObject = nullptr;
		draws = Draw(scene, anim);
		Check("off the building: no tint", draws.size() == 1 && draws[0].Tint == 0);
		Library::Clear();
		Library::Select(Library::Id::Delta4);
		draws = Draw(scene, anim);
		Check("delta4 off the building: its building's 0x4204", draws.size() == 1 && draws[0].Tint == 0x4204);
		// On another building's cell: that one's tint in gamemd, its own in
		// Delta 4.
		cell.FirstObject = &building;
		building.Airstrike = nullptr;
		draws = Draw(scene, anim);
		Check("delta4 on another building's cell: its own building's", draws.size() == 1 && draws[0].Tint == 0x4204);
		Library::Clear();
		draws = Draw(scene, anim);
		Check("on another building's cell: that one's, none", draws.size() == 1 && draws[0].Tint == 0);
		BuildingClass::Array.Count = buildings;
		owner.Anims[0] = nullptr;
		owner.Airstrike = nullptr;
	}
	// (Not before: the building going hears of it, and asks its strike.)
	building.Airstrike = Fake<AirstrikeClass>(0x10);

	// Shrouded: none.
	cell.AltFlags = savedAlt & ~static_cast<unsigned>(AltCellFlag::Mapped);
	draws = Draw(scene, anim);
	Check("shrouded: no tint", draws.size() == 1 && draws[0].Tint == 0);
	cell.AltFlags |= static_cast<unsigned>(AltCellFlag::Mapped);

	// Not a building's animation: none.
	anim->IsBuildingAnim = false;
	draws = Draw(scene, anim);
	Check("not a building's animation: no tint", draws.size() == 1 && draws[0].Tint == 0);

	Game::IsActive = false;
	Drawing::ColorMode = savedMode;
	cell.AltFlags = savedAlt;
	cell.FirstObject = nullptr;
	building.Airstrike = nullptr;
	delete anim;
}

} // namespace

// LIBRARY Delta4 (Phobos 0.4): VisibleTo=, VisibleTo.ConsiderInvokerAsOwner=,
// RestrictVisibilityIfCloaked= (DrawIt) and DetachOnCloak= (PointerExpired
// while a techno cloaks).
struct Seen : FakeUnit
{
	int Look = 0;
	int VisualCharacter(short, HouseClass *) const override
	{
		return Look;
	}
};

void TestVisibility(Scene & scene)
{
	static HouseTypeClass houseType;
	static HouseTypeClass otherType;
	houseType.ArrayIndex = 2;
	otherType.ArrayIndex = 3;
	static HouseClass house;
	static HouseClass other;
	house.ArrayIndex = 1;
	house.Type = &houseType;
	other.ArrayIndex = 6;
	other.Type = &otherType;
	static Seen unit;
	unit.Owner = &other;
	HouseClass * const savedPlayer = HouseClass::CurrentPlayer;
	HouseClass * const savedObserver = HouseClass::Observer;

	AnimTypeClass & type = Plain(scene);
	std::strcpy(type.ID, "W18WSEEN");
	// Two more of Plain's settings.
	auto like = [&](AnimTypeClass & one, char const * id) {
		one.Start = type.Start;
		one.End = type.End;
		one.LoopStart = type.LoopStart;
		one.LoopEnd = type.LoopEnd;
		one.Rate = type.Rate;
		one.Image = type.Image;
		one.YDrawOffset = type.YDrawOffset;
		one.DetailLevel = 0;
		one.TranslucencyDetailLevel = 0;
		std::strcpy(one.ID, id);
	};
	static AnimTypeClass invoked;
	like(invoked, "W18WINVOKED");
	static AnimTypeClass plain;
	like(plain, "W18WPLAINSEEN");
	CCINIClass art;
	art.WriteString("W18WSEEN", "VisibleTo", "owner");
	art.WriteString("W18WSEEN", "RestrictVisibilityIfCloaked", "yes");
	art.WriteString("W18WSEEN", "DetachOnCloak", "no");
	art.WriteString("W18WINVOKED", "VisibleTo", "owner");
	art.WriteString("W18WINVOKED", "VisibleTo.ConsiderInvokerAsOwner", "yes");
	auto read = [&](Library::Id id) {
		Library::Clear();
		Library::Select(id);
		for (AnimTypeClass * one : {&type, &invoked, &plain}) {
			Library::Read_Anim_Type(one, &art);
		}
	};
	auto drawn = [&](AnimClass const * anim) {
		return Draw(scene, anim).size() == 1;
	};
	AnimClass * const anim = Make(type);
	anim->Owner = &house;

	read(Library::Id::Delta3);
	HouseClass::CurrentPlayer = &other;
	Check("delta3: VisibleTo= not read, drawn", drawn(anim));
	read(Library::Id::Delta4);
	HouseClass::CurrentPlayer = &house;
	Check("delta4 VisibleTo=owner: the owner sees it", drawn(anim));
	HouseClass::CurrentPlayer = &other;
	Check("delta4 VisibleTo=owner: an enemy does not", !drawn(anim));
	HouseClass::Observer = &other;
	Check("delta4: the observer sees it", drawn(anim));
	HouseClass::Observer = savedObserver;

	// Attached: the techno's house is the owner.
	anim->OwnerObject = &unit;
	Check("delta4 attached: the techno's house sees it", drawn(anim));
	HouseClass::CurrentPlayer = &house;
	Check("delta4 attached: the animation's own house does not", !drawn(anim));
	// RestrictVisibilityIfCloaked=: a cloaked techno the player cannot see.
	HouseClass::CurrentPlayer = &other;
	unit.Look = 5;
	Check("delta4 RestrictVisibilityIfCloaked: on a hidden techno, nothing", !drawn(anim));
	unit.Look = 0;
	Check("delta4 RestrictVisibilityIfCloaked: seen, drawn", drawn(anim));

	// DetachOnCloak=no: kept while the techno cloaks; taken off otherwise.
	Library::Gamma5::Cloak_Disappearing(&unit);
	anim->PointerExpired(&unit, false);
	Check("delta4 DetachOnCloak=no: kept on a cloaking techno", anim->OwnerObject == &unit);
	anim->PointerExpired(&unit, true);
	Check("delta4 DetachOnCloak=no: removed for good, taken off", anim->OwnerObject == nullptr);
	Library::Gamma5::Cloak_Disappearing(nullptr);
	AnimClass * const other1 = Make(plain);
	other1->OwnerObject = &unit;
	Library::Gamma5::Cloak_Disappearing(&unit);
	other1->PointerExpired(&unit, false);
	Check("delta4 DetachOnCloak= not given: taken off (gamemd)", other1->OwnerObject == nullptr);
	Library::Gamma5::Cloak_Disappearing(nullptr);
	other1->OwnerObject = &unit;
	unit.Look = 5;
	Check("delta4 no RestrictVisibilityIfCloaked: on a hidden techno, drawn", drawn(other1));
	other1->OwnerObject = nullptr;

	// A Trailer= follows its aircraft's cloak.
	anim->OwnerObject = nullptr;
	anim->Owner = &other;
	Library::Delta4::Trailer_Made(anim, &unit);
	Check("delta4 trailer: its aircraft hidden, nothing", !drawn(anim));
	unit.Look = 0;
	Check("delta4 trailer: its aircraft seen, drawn", drawn(anim));
	unit.Look = 5;
	Library::Delta4::Forget_Trailers(&unit);
	Check("delta4 trailer: its aircraft gone, drawn", drawn(anim));
	unit.Look = 0;

	// ConsiderInvokerAsOwner=: the invoker's house.
	AnimClass * const fired = Make(invoked);
	fired->Owner = &house;
	Library::Delta3::Anim_Invoker(fired, nullptr, &other);
	HouseClass::CurrentPlayer = &other;
	Check("delta4 ConsiderInvokerAsOwner: the invoker's house sees it", drawn(fired));
	HouseClass::CurrentPlayer = &house;
	Check("delta4 ConsiderInvokerAsOwner: the owning house does not", !drawn(fired));

	Library::Clear();
	HouseClass::CurrentPlayer = savedPlayer;
	type.ID[0] = '\0';
	delete fired;
	delete other1;
	delete anim;
	house.Type = nullptr;
	other.Type = nullptr;
	unit.Owner = nullptr;
}

int main()
{
	static World world;
	worldPointer = &world;
	Scene scene;
	scene.Spy.Watch(scene.Image);

	double const savedFactor = TacticalClass::HeightToPixelFactor;
	ConvertClass * const savedAnim = ParticleClass::AnimPalette;
	int const savedDetail = GameOptionsClass::Instance.DetailLevel;
	unsigned const savedRate = FPSCounter::CurrentFrameRate;
	unsigned const savedMinimum = Detail::MinFrameRate;
	unsigned const savedZone = Detail::BufferZoneWidth;
	TacticalClass::HeightToPixelFactor = 1.0 / 64.0;
	ParticleClass::AnimPalette = scene.Anim.Get();
	GameOptionsClass::Instance.DetailLevel = 2;
	FPSCounter::CurrentFrameRate = 60;
	FPSCounter::ReducedEffects = false;
	Detail::MinFrameRate = 30;
	Detail::BufferZoneWidth = 0;

	CellClass & cell = world.At(5, 5);
	cell.LightConvert = scene.CellLight.Get();
	cell.Intensity_Terrain = 700;
	cell.Intensity_Normal = 600;
	ColorScheme * const scheme = new ColorScheme();
	scheme->LightConvert = scene.Scheme.Get();
	int const schemeIndex = ColorScheme::Array.FindItemIndex(scheme);
	Check("the scheme listed first (AltPalette's)", schemeIndex == 0);

	int const anims = AnimClass::Array.Count;
	TestPlain(scene);
	TestXOffset(scene);
	TestNothing(scene);
	TestTranslucency(scene);
	TestPalettes(scene, schemeIndex);
	TestExtras(scene);
	TestTiled(scene);
	TestTint(scene, world);
	TestVisibility(scene);
	CheckIs("clean: AnimClass::Array as it was", AnimClass::Array.Count, anims);

	scheme->LightConvert = nullptr;
	delete scheme;
	cell.LightConvert = nullptr;
	TacticalClass::HeightToPixelFactor = savedFactor;
	ParticleClass::AnimPalette = savedAnim;
	GameOptionsClass::Instance.DetailLevel = savedDetail;
	FPSCounter::CurrentFrameRate = savedRate;
	FPSCounter::ReducedEffects = false;
	Detail::MinFrameRate = savedMinimum;
	Detail::BufferZoneWidth = savedZone;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
