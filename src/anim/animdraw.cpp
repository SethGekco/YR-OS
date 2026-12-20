#include "anim/animclass.h"

#include "animtype/animtypeclass.h"
#include "cell/cellclass.h"
#include "convert/colorscheme.h"
#include "drawing/drawing.h"
#include "drawing/shapedraw.h"
#include "game/fpscounter.h"
#include "game/gameoptionsclass.h"
#include "graphics/shpstruct.h"
#include "graphics/surface.h"
#include "house/houseclass.h"
#include "library/alpha4.h"
#include "library/delta1.h"
#include "library/delta3.h"
#include "library/delta4.h"
#include "library/gamma1.h"
#include "library/gamma2.h"
#include "library/delta6.h"
#include "library/library.h"
#include "lighting/lightconvertclass.h"
#include "map/mapclass.h"
#include "particle/particleclass.h"
#include "rules/rulesclass.h"
#include "runtime/fpu.h"
#include "tactical/tacticalclass.h"
#include "techno/technoclass.h"

namespace {

// The colour word DrawIt adds to a building animation for entry `index` of
// [ColorAdd] (the same packing as BuildingClass::DrawIt's). The
// executable's switch on the screen's colour mode has no breaks: mode 2
// ors three packings together, mode 1 the last two, any other mode only
// the last (kept). The bytes are packed unmasked, so red spills past bit
// 15 and green into red's bits (kept); the bits above the word are dropped
// here, where the executable ors in what its registers held before.
unsigned AnimTintWord(int index)
{
	ColorStruct const & colour = RulesClass::Instance->ColorAdd[index]; // +0x1874, unchecked
	unsigned const red = colour.R;
	unsigned const green = colour.G;
	unsigned const blue = colour.B;
	int const mode = Drawing::GetColorMode(); // 0x4BBC90
	unsigned word = 0;
	if (mode == 2) {
		word |= (((red << 6) | green) << 5) | blue;
	}
	if (mode == 1 || mode == 2) {
		word |= (((green >> 1) | (red << 5)) << 6) | blue;
	}
	word |= (((green >> 1) | (red << 5)) << 5) | blue;
	return word & 0xFFFFu;
}

// The cell under a lepton position, each coordinate divided by 256 toward
// zero (the sign-corrected shift the executable inlines).
CellStruct AnimCellUnder(CoordStruct const & coords)
{
	return CellStruct{static_cast<short>((coords.X + ((coords.X >> 31) & 0xFF)) >> 8),
		static_cast<short>((coords.Y + ((coords.Y >> 31) & 0xFF)) >> 8)};
}

} // namespace

// gamemd 0x422CA0 AnimClass::DrawIt(Point2D const *, RectangleStruct const *) const
void AnimClass::DrawIt(Point2D const * location, RectangleStruct const * bounds) const
{
	// The executable first draws a "RING1" animation as a Direct3D quad
	// when its flag (0x8A0DF0) and ZBuffer::Instance are set (the helpers
	// 0x4A35A0, 0x4A35F0 and 0x4A3840). That flag is only ever cleared
	// (WinMain, 0x6BB9A0; see DisplayClass::vt_entry_44), so the branch is
	// never taken and is left out.

	if (FPSCounter::CurrentFrameRate < Detail::GetMinFrameRate() && Type->DetailLevel > 1) { // 0xABCD44, 0x55AF60; +0x2D4
		return;
	}
	if (Invisible) { // +0x19D
		return;
	}
	if constexpr (Library::Points) {
		// LIBRARY Delta4 VisibleTo=, RestrictVisibilityIfCloaked= (Phobos
		// 0.4): not for this player.
		if (Library::Delta4::Anim_Hidden(this)) {
			return;
		}
	}
	if (Type->DetailLevel > GameOptionsClass::Instance.DetailLevel) { // 0xA8EB78
		return;
	}
	if (IsFogged && Type->ShouldFogRemove) { // +0x199, +0x374
		return;
	}
	SHPStruct * const image = GetImage(); // slot 27
	if (image == nullptr) {
		return;
	}

	int const frame = Type->Start + Animation.Value; // +0x2B4, +0xAC
	unsigned flags = AnimFlags; // +0x190
	if (UnderTemporal) { // +0x119
		flags |= Type->DoubleThick ? 6u : 4u; // +0x368
	}
	if (Type->TranslucencyDetailLevel <= GameOptionsClass::Instance.DetailLevel) { // +0x2D8
		signed char const level = static_cast<signed char>(TranslucencyLevel); // +0x178
		if (Type->Translucent) { // +0x36A
			// Fading out over the run: the frame against End at 0.6, 0.4
			// and 0.2 (fmul at the x87's chopped 53 bits).
			if (level >= 15) {
				return;
			}
			double const at = static_cast<double>(Animation.Value);
			double const end = static_cast<double>(Type->End); // +0x2C0
			if (at > FPU::Chop_Multiply(end, 0.6)) { // 0x7E3558
				flags |= 6;
			} else if (at > FPU::Chop_Multiply(end, 0.4)) { // 0x7E3550
				flags |= 4;
			} else if (at > FPU::Chop_Multiply(end, 0.2)) { // 0x7E3548
				flags |= 2;
			}
		} else if (Type->Translucency > 0) { // +0x2EC
			if (level >= 15) {
				return;
			}
			if (Type->Translucency == 25) {
				flags |= 2;
			} else if (Type->Translucency == 50) {
				flags |= 4;
			} else if (Type->Translucency == 75) {
				flags |= 6;
			}
		} else if (level != 0) {
			if (level > 15) {
				return;
			}
			// Quirk kept: 11 to 15 give 4 as 6 to 10 do, not 6.
			if (level > 10) {
				flags |= 4;
			} else if (level > 5) {
				flags |= 4;
			} else {
				flags |= 2;
			}
		}
	}
	if ((flags & 1) == 0) {
		flags |= 0x800;
	}

	int const height = GetHeight(); // slot 114
	int brightness = 1000;
	ConvertClass * convert = nullptr;
	if (Type->IsVeins) { // +0x355
		convert = ColorScheme::Array.Items[HouseClass::CurrentPlayer->ColorSchemeIndex]->LightConvert; // 0xA83D4C, +0x16054, +0x30C
		if (!Type->UseNormalLight) { // +0x35D
			CoordStruct render{};
			CoordStruct const * const at = GetRenderCoords(&render); // slot 43
			brightness = static_cast<short>(MapClass::Instance.GetTargetCell(Point2D{at->X, at->Y})->Intensity_Terrain); // 0x565730, +0x10C
		}
	} else if (UseCellLightConvert) { // +0x196
		CoordStruct render{};
		CellClass * const cell = MapClass::Instance.GetCellAt(AnimCellUnder(*GetRenderCoords(&render))); // 0x5657A0
		if (cell->LightConvert == nullptr) { // +0x34
			cell->InitLightConvert(nullptr, 0x10000, 0, 1000, 1000, 1000); // 0x483E30
		}
		convert = cell->LightConvert;
		if (!Type->UseNormalLight) {
			brightness = static_cast<short>(cell->Intensity_Terrain);
		}
	} else if (LightConvert != nullptr) { // +0xD4
		convert = LightConvert;
		if (!Type->UseNormalLight) {
			// LIBRARY Delta4 (Phobos 0.4): a MakeInfantry= animation lit by
			// its cell.
			brightness = Library::Points ? Library::Delta4::Infantry_Anim_Light(this, TintColor) : TintColor; // +0xFC
		}
	} else {
		convert = ParticleClass::AnimPalette; // 0x87F6C0 (ANIM.PAL; MERGE: a FileSystem name)
		if (Type->AltPalette) { // +0x361
			convert = ColorScheme::Array.Items[0]->LightConvert;
		}
		if constexpr (Library::Points) {
			// LIBRARY Delta4 (Phobos 0.4): AltPalette in the owner's scheme.
			if (LightConvertClass * const owners = Library::Delta4::Alt_Palette(this)) {
				convert = owners;
			}
			// LIBRARY Gamma1 (Ares 0.1): a building's DestroyAnims in its
			// owner's colour scheme.
			if (LightConvertClass * const owners = Library::Gamma1::Destroy_Anim_Convert(this)) {
				convert = owners;
			}
			// LIBRARY Delta3 CreateUnit.RemapAnim= (Phobos 0.3): in the
			// owner's colours.
			if (LightConvertClass * const remapped = Library::Delta3::Remap_Convert(this)) {
				convert = remapped;
			}
			// LIBRARY Alpha4 Palette (1.07): the animation's own palette.
			if (ConvertClass * const own = Library::Alpha4::Anim_Palette(Type)) {
				convert = own;
			}
			// LIBRARY Gamma2 CustomPalette= (Ares 0.2).
			if (ConvertClass * const custom = Library::Gamma2::Custom_Palette(Type->ID)) {
				convert = custom;
			}
		}
		if (!Type->UseNormalLight) {
			CoordStruct render{};
			CellStruct const cell = AnimCellUnder(*GetRenderCoords(&render));
			brightness = static_cast<short>(MapClass::Instance.GetCellAt(cell)->Intensity_Normal); // +0x10A
		}
	}

	// LIBRARY Delta1 (Phobos 0.1): only with Shadow=yes.
	if (HasExtras && (!Library::Points || Library::Delta1::Debris_Shadow(Type))) { // +0x194
		// The tumbling part's ground picture: raised by the height over the
		// ground, plain light, no tint.
		// LIBRARY Delta3 XDrawOffset= (Phobos 0.3), here and below.
		Point2D const ground{location->X + (Library::Points ? Library::Delta3::X_Draw_Offset(Type) : 0),
			location->Y + TacticalClass::AdjustForZ(height) + Type->YDrawOffset}; // +0x344
		int const lift = TacticalClass::AdjustForZ(GetZ()); // slot 116
		CC_Draw_Shape(DSurface::Temp, convert, image, frame, &ground, bounds, 0x2601, nullptr, Type->YDrawOffset - lift,
			0, 1000, 0, nullptr, 0, 0, 0); // 0x887314, 0x4AED70
	}

	unsigned tint = 0;
	if (IsBuildingAnim) { // +0x118
		CoordStruct coords{};
		CoordStruct const * const at = GetCoords(&coords); // slot 18
		// LIBRARY Delta4 (Phobos 0.4): the building whose animation it is.
		ObjectClass * const object = Library::Points
			? Library::Delta4::Anim_Building(this, MapClass::Instance.GetTargetCell(Point2D{at->X, at->Y})->GetBuilding())
			: MapClass::Instance.GetTargetCell(Point2D{at->X, at->Y})->GetBuilding(); // 0x47C520
		if (object != nullptr) {
			TechnoClass const * const building = static_cast<TechnoClass const *>(object);
			if (building->Airstrike != nullptr) { // +0x294
				// LIBRARY Delta6 LaserTargetColor= (Phobos 0.5): the designator's.
				tint |= AnimTintWord(Library::Points
						? Library::Delta6::Laser_Color(building->Airstrike, RulesClass::Instance->LaserTargetColor)
						: RulesClass::Instance->LaserTargetColor); // +0x18A4
			}
			// LIBRARY Delta4 (Phobos 0.4): the Iron Curtain's own colour too.
			if (building->IsIronCurtained()
				&& (building->ForceShielded == 1 || (Library::Points && Library::Delta4::Curtain_Tinted(building)))) { // slot 88, +0x1C4
				tint |= AnimTintWord(Library::Points
						? Library::Delta4::Curtain_Color(building, RulesClass::Instance->ForceShieldColor)
						: RulesClass::Instance->ForceShieldColor); // +0x18B0
			}
		}
	}
	{
		CoordStruct coords{};
		if (MapClass::Instance.GetCellAt(AnimCellUnder(*GetCoords(&coords)))->IsShrouded()) { // 0x487950
			tint = 0;
		}
	}

	if (Type->Tiled) { // +0x35B
		// A column of the picture from `location` up past the top of the
		// screen, frame 0's height apart, through ANIM.PAL whatever the
		// palette above, within the tactical view.
		RectangleStruct frameBounds{};
		int const step = image->GetFrameBounds(&frameBounds, 0)->Height; // 0x69E7E0, +0xC
		int const half = step / 2;
		int y = location->Y - half;
		int depth = Type->YDrawOffset + ZAdjust - TacticalClass::AdjustForZ(GetZ()) - 0x32; // +0x100
		flags |= 0x2000;
		bool done = false;
		do {
			Point2D const point{location->X + (Library::Points ? Library::Delta3::X_Draw_Offset(Type) : 0),
				Type->YDrawOffset + y};
			// LIBRARY Delta4 (Phobos 0.4): CustomPalette= (Gamma 2's key).
			CC_Draw_Shape(DSurface::Temp,
				Library::Points ? Library::Delta4::Tiled_Palette(Type, ParticleClass::AnimPalette) : ParticleClass::AnimPalette,
				image, frame, &point, &DSurface::ViewBounds, flags, nullptr, depth, 2, brightness, static_cast<int>(tint),
				nullptr, 0, 0, 0); // 0x886FA0
			if (y < 0) {
				done = true;
			}
			// A frame without height never leaves the original's loop (the
			// game hangs); one draw is made here.
			if (step <= 0) {
				done = true;
			}
			y -= step;
			depth -= half + step;
		} while (!done);
		return;
	}

	Point2D const point{location->X + (Library::Points ? Library::Delta3::X_Draw_Offset(Type) : 0),
		location->Y + Type->YDrawOffset};
	if (Type->Flat) { // +0x369
		int const depth = Type->YDrawOffset + ZAdjust - TacticalClass::AdjustForZ(GetZ()) - 3;
		CC_Draw_Shape(DSurface::Temp, convert, image, frame, &point, bounds, flags | 0x2000, nullptr, depth, 0, brightness,
			static_cast<int>(tint), nullptr, 0, 0, 0);
		return;
	}

	int const depth = Type->YDrawOffset + ZAdjust - TacticalClass::AdjustForZ(GetZ()) - 2;
	CC_Draw_Shape(DSurface::Temp, convert, image, frame, &point, bounds, flags | 0x2000, nullptr, depth, 2, brightness,
		static_cast<int>(tint), nullptr, 0, 0, 0);
	if (Type->Shadow) { // +0x372
		// The shadow half the frames on, at `location` itself (not raised
		// by YDrawOffset), plain light, no tint.
		int const shadowDepth = -2 - TacticalClass::AdjustForZ(GetZ());
		CC_Draw_Shape(DSurface::Temp, convert, image, frame + image->Frames / 2, location, bounds,
			(flags & ~6u) | 0x601, nullptr, shadowDepth, 0, 1000, 0, nullptr, 0, 0, 0); // +0x06
	}
}
