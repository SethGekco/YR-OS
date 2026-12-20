#include "techno/technoclass.h"

#include "library/delta4.h"
#include "library/delta6.h"
#include "library/gamma1.h"
#include "library/library.h"
#include "runtime/fixes.h"
#include "airstrike/airstrikeclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "convert/colorscheme.h"
#include "game/globals.h"
#include "graphics/shpstruct.h"
#include "graphics/surface.h"
#include "house/houseclass.h"
#include "lighting/lightconvertclass.h"
#include "map/mapclass.h"
#include "drawing/shapedraw.h"
#include "rules/rulesclass.h"
#include "runtime/systemtimer.h"
#include "tactical/tacticalclass.h"
#include "types/objecttypeclass.h"
#include "types/technotypeclass.h"
#include "unit/unitclass.h"
#include "unittype/unittypeclass.h"

bool TechnoClass::DrawShadows = true; // 0x822CF1

// gamemd 0x705D70 TechnoClass::GetRemapColour() const
LightConvertClass * TechnoClass::GetRemapColour() const
{
	TechnoTypeClass * const type = GetTechnoType(); // slot 33
	// Owner is read unchecked (a game object always has one).
	if constexpr (Fixes::Enabled) {
		// FIX RemapColourNoOwner: the executable reads the owner's colour
		// unchecked (through null for an object without an owner); this
		// answers ObjectClass's null for it.
		if (Owner == nullptr) {
			return nullptr;
		}
	}
	if constexpr (Library::Points) {
		// LIBRARY Delta4 (Phobos 0.4): a disguise in its own palette.
		if (LightConvertClass * const look = Library::Delta4::Disguise_Remap(this)) {
			return look;
		}
	}
	int const colour = Owner->ColorSchemeIndex; // +0x21C; +0x16054
	if (type->Palette != nullptr) { // +0xDF0
		return type->Palette->Items[colour]->LightConvert; // +0x30C
	}
	if (!IsClearlyVisibleTo(HouseClass::CurrentPlayer)) { // slot 272; 0xA83D4C
		// The disguise house is asked twice.
		if (GetDisguiseHouse(true) != nullptr) { // slot 52
			return ColorScheme::Array.Items[GetDisguiseHouse(true)->ColorSchemeIndex]->LightConvert; // 0xB054D4
		}
	}
	return ColorScheme::Array.Items[colour]->LightConvert;
}

// gamemd 0x70EE30 TechnoClass::IsClearlyVisibleTo(HouseClass *) const
bool TechnoClass::IsClearlyVisibleTo(HouseClass * house) const
{
	if (DisguiseBlinkTimer.GetTimeLeft() != 0 && !Owner->IsControlledByCurrentPlayer()) { // +0x1EC; +0x21C
		return true;
	}
	// LIBRARY Delta4 DisguiseBlinkingVisibility= (Phobos 0.4): the players
	// who see it blink.
	if ((Library::Points ? Library::Delta4::Disguise_Blinks(this) : Owner->IsControlledByCurrentPlayer())
		&& IsDisguised()) { // slot 49
		// The place in a 256-frame cycle that began 64 frames before the
		// disguise was made (a signed remainder: negative before that).
		int const phase = (Unsorted::CurrentFrame - DisguiseCreationFrame + 0x40) % 256; // +0x1DC
		return phase < 0x48 || phase > 0x77;
	}
	CellClass * const cell = GetCell(); // slot 111
	if (IsDisguised() && cell != nullptr) {
		return cell->DisguiseSensors_InclHouse(house->ArrayIndex); // 0x4870F0; +0x30
	}
	return true;
}

namespace {

// The cell `coords` lie in: each coordinate over 256, toward zero
// (`cdq / and 0xFF / add / sar 8`).
CellStruct CellOf(CoordStruct const & coords)
{
	return CellStruct{static_cast<short>(coords.X / 256), static_cast<short>(coords.Y / 256)};
}

// A cell's light convert, made (InitLightConvert(null, 0x10000, 0, 1000,
// 1000, 1000)) when it has none; null when that made none either.
LightConvertClass * CellConvertOf(CellClass * cell)
{
	if (cell->LightConvert == nullptr) { // +0x34
		cell->InitLightConvert(nullptr, 0x10000, 0, 1000, 1000, 1000); // 0x483E30
	}
	return cell->LightConvert;
}

// The colour scheme palette of a house (ColorScheme::Array, 0xB054D0).
LightConvertClass * SchemeConvertOf(HouseClass const * house)
{
	return ColorScheme::Array.Items[house->ColorSchemeIndex]->LightConvert; // +0x16054; +0x30C
}

} // namespace

// gamemd 0x705E00 TechnoClass::DrawObject(SHPStruct *, int, Point2D *, RectangleStruct *, int, int, int, ZGradient, int, int, int, SHPStruct *, int, int, int, int)
void TechnoClass::DrawObject(SHPStruct * shape, int frame, Point2D const * location, RectangleStruct const * bounds,
	int unknown5, int unknown6, int zAdjust, int zGradient, bool zWrite, int brightness, int tint,
	SHPStruct * zShape, int zFrame, int zOffsetX, int zOffsetY, unsigned removeFlags) const
{
	(void)unknown5;
	(void)unknown6;
	if (shape == nullptr) {
		return;
	}
	bool shadow = DrawShadows; // 0x822CF1
	int const visual = VisualCharacter(0, nullptr); // slot 26
	unsigned flags = 0;
	if (removeFlags == 0) {
		switch (visual) {
		case 1: // Indistinct
			flags = 2;
			break;
		case 2: // Darken
		case 3: // Shadowy
			flags = 4;
			break;
		case 4: // Ripple
			flags = CloakProgress.Value != 0 ? 4 : 2; // +0x224
			break;
		case 5: // Hidden
			return;
		default:
			break;
		}
	}
	if (IsBeingWarpedOut() || IsWarpingIn()) { // slots 117, 118
		// The `this != null` test of the inlined building cast is kept
		// out: `this` is never null here.
		if (WhatAmI() == AbstractType::Building
			&& static_cast<BuildingClass const *>(this)->Type->DoubleThick) { // +0x520; +0x16B1
			flags |= 6;
		} else {
			flags |= 4;
		}
	}

	ConvertClass * convert; // a LightConvertClass but for the units' terrain drawer
	if (WhatAmI() == AbstractType::Building
		&& static_cast<BuildingClass const *>(this)->Type->TerrainPalette) { // +0x1702
		CoordStruct coords;
		GetCoords(&coords); // slot 18
		CellClass * const cell = MapClass::Instance.GetCellAt(CellOf(coords)); // 0x5657A0
		convert = CellConvertOf(cell);
		if (convert == nullptr) {
			return;
		}
		brightness = static_cast<short>(cell->Intensity_Terrain); // +0x10C, sign-extended
	} else if (WhatAmI() == AbstractType::Unit && static_cast<UnitClass const *>(this)->TerrainPalette) { // +0x6D3
		convert = UnitClass::TerrainPaletteConvert; // 0xB1D140
	} else {
		convert = GetRemapColour(); // slot 121
	}

	Point2D point = *location;
	int depth = zAdjust;
	switch (WhatAmI()) {
	case AbstractType::Unit: {
		UnitTypeClass const * const type = static_cast<UnitClass const *>(this)->Type; // +0x6C4
		if (type->SmallVisceroid || type->LargeVisceroid) { // +0xE18, +0xE19
			shadow = false;
		}
	}
		[[fallthrough]];
	case AbstractType::Infantry:
		if (GetHeight() == 0) { // slot 114
			depth = GetZAdjustment() + zAdjust; // slot 187
		} else {
			depth = zAdjust - TacticalClass::AdjustForZ(GetZ()); // slot 116; 0x6D20E0
			shadow = false;
		}
		break;
	case AbstractType::Aircraft:
		point.Y -= TacticalClass::AdjustForZ(GetZ());
		depth = zAdjust - TacticalClass::AdjustForZ(GetZ());
		break;
	default:
		break;
	}
	if constexpr (Library::Points) {
		// LIBRARY Gamma1 (Ares 0.1): an airborne jumpjet vehicle's too.
		if (Library::Gamma1::Ground_Shadow(this)) {
			shadow = true;
		}
	}
	if (GetTechnoType()->NoShadow) { // slot 33; +0xD98
		shadow = false;
	}

	if (!IsClearlyVisibleTo(HouseClass::CurrentPlayer)) { // slot 272; 0xA83D4C
		// The disguise is asked twice, as the executable does.
		if (GetDisguise(true)->WhatAmI() == AbstractType::OverlayType // slot 51; 0x15
			|| GetDisguise(true)->WhatAmI() == AbstractType::TerrainType) { // 0x25
			CellClass * const cell = GetCell(); // slot 111
			convert = CellConvertOf(cell);
			brightness = static_cast<short>(cell->Intensity_Terrain);
		} else {
			convert = SchemeConvertOf(GetDisguiseHouse(true)); // slot 52
		}
		if (convert == nullptr) {
			convert = SchemeConvertOf(HouseClass::CurrentPlayer);
		}
	}

	if (zGradient != -1) {
		flags |= 0x2000;
	}
	if (zWrite) {
		flags |= 0x4000;
	}
	flags |= 0x800;
	if (WhatAmI() == AbstractType::Unit && static_cast<UnitClass const *>(this)->TerrainPalette) {
		flags |= 0x20;
		shadow = false;
	}
	flags &= ~removeFlags;

	if (WhatAmI() == AbstractType::Unit && static_cast<UnitClass const *>(this)->TerrainPalette) {
		// The frame's rectangle on the screen joins TerrainPaletteArea.
		RectangleStruct frameRect;
		RectangleStruct const & rect = *shape->GetFrameBounds(&frameRect, frame); // 0x69E7E0
		int const left = rect.X - shape->Width / 2 + point.X;
		int const top = rect.Y - shape->Height / 2 + point.Y;
		RectangleStruct & area = UnitClass::TerrainPaletteArea; // 0xB1CFC0
		if (area.Width <= 0 || area.Height <= 0) {
			area = RectangleStruct{left, top, rect.Width, rect.Height};
		} else if (rect.Width > 0 && rect.Height > 0) {
			int x = area.X;
			int y = area.Y;
			int width = area.Width;
			int height = area.Height;
			if (x > left) {
				width += x - left;
				x = left;
			}
			if (y > top) {
				height += y - top;
				y = top;
			}
			// One pixel more than the frame reaches (kept).
			if (width + x < rect.Width + left) {
				width = rect.Width - x + 1 + left;
			}
			if (height + y < rect.Height + top) {
				height = rect.Height - y + 1 + top;
			}
			area = RectangleStruct{x, y, width, height};
		}
	}

	if (Owner->IsControlledByCurrentPlayer() && IsDisguised()) { // 0x50B6F0; slot 49
		flags = GetDisguiseFlags(flags); // slot 271
	}
	int light = GetFlashingIntensity(brightness); // slot 281
	if ((IsIronCurtained() // slot 88
			|| (WhatAmI() == AbstractType::Building && Airstrike != nullptr // +0x294
				&& Airstrike->Target == static_cast<ObjectClass const *>(this))) // +0x50
		// LIBRARY Delta6 (Phobos 0.5's fix): not for one seen as a tree or
		// an overlay (its disguise); gamemd lights the tree as curtained.
		&& !(Library::Points && Library::Delta6::Scenery_Disguise(this))) {
		light = GetAirstrikeTintIntensity(GetInvulnerabilityTintIntensity(light)); // 0x70E380, 0x70E4B0
	}
	if constexpr (Library::Points) {
		// LIBRARY Delta4 Tint.Color=, Tint.Intensity= (Phobos 0.4); in
		// Delta 6 not for one seen as a tree or an overlay.
		if (!Library::Delta6::Scenery_Disguise(this)) {
			light = Library::Delta4::Shape_Light(this, light);
			tint = Library::Delta4::Shape_Tint(this, tint);
		}
	}
	CoordStruct coords;
	GetCoords(&coords);
	int const shownTint = MapClass::Instance.GetCellAt(CellOf(coords))->IsShrouded() ? 0 : tint; // 0x487950

	switch (visual) {
	case 0: // Normal
	case 1: // Indistinct: the same two calls
		CC_Draw_Shape(DSurface::Temp, convert, shape, frame, &point, bounds, flags | 0x600, nullptr, depth - 2, // 0x4AED70; 0x887314
			zGradient, light, shownTint, zShape, zFrame, zOffsetX, zOffsetY);
		if (!shadow) {
			return;
		}
		{
			int const lift = TacticalClass::AdjustForZ(GetZ());
			if (IsOnCarryall) { // +0x424
				point.Y -= 14;
			}
			if constexpr (Library::Points) {
				// LIBRARY Gamma1 (Ares 0.1): on the ground below it.
				if (Library::Gamma1::Ground_Shadow(this)) {
					point.Y += Library::Gamma1::Shadow_Drop(this);
					CC_Draw_Shape(DSurface::Temp, convert, shape, frame + shape->Frames / 2, &point, bounds,
						(flags & ~6u) | 0x601, nullptr, -4 - TacticalClass::AdjustForZ(GetZ() - GetHeight()), 0, 1000, 0,
						nullptr, 0, 0, 0);
					return;
				}
			}
			CC_Draw_Shape(DSurface::Temp, convert, shape, frame + shape->Frames / 2, &point, bounds,
				(flags & ~6u) | 0x601, nullptr, -4 - lift, 0, 1000, 0, nullptr, 0, 0, 0);
		}
		return;
	case 2:
	case 3:
	case 4:
		CC_Draw_Shape(DSurface::Temp, convert, shape, frame, &point, bounds, flags | 0x600, nullptr, depth - 2,
			zGradient, light, shownTint, zShape, zFrame, zOffsetX, zOffsetY);
		return;
	default:
		return;
	}
}

TechnoClass * TechnoClass::TalkBubbleObject = nullptr; // 0xB0EB38
int TechnoClass::TalkBubbleKind = 0;                   // 0xB0EB3C
// gamemd 0x6F2AF0 TechnoClass::TalkBubbleTimer initializer (?)
// gamemd 0x6F2B20 TechnoClass::TalkBubbleTimer exit routine (?)
// The timer started on the system clock with no time left; the clock word
// is not written. Its exit routine (0x6F2B20) only sets a guard bit.
CDTimerClass TechnoClass::TalkBubbleTimer{static_cast<int>(SystemTimer::GetTime()), 0, 0}; // 0xB0EA70

// gamemd 0x70F120 TechnoClass::SetTalkBubble(TechnoClass *, int) (?)
void TechnoClass::SetTalkBubble(TechnoClass * techno, int bubble)
{
	if (techno == nullptr || bubble == 0) {
		TalkBubbleKind = 0;          // 0xB0EB3C
		TalkBubbleObject = nullptr;  // 0xB0EB38
		TalkBubbleTimer.StartTime = static_cast<int>(SystemTimer::GetTime()); // 0xB0EA70; 0x6C8C40
		TalkBubbleTimer.TimeLeft = 0;                                        // 0xB0EA78
		return;
	}
	int const time = RulesClass::Instance->TalkBubbleTime; // 0x8871E0; +0x1800
	TalkBubbleKind = bubble;
	TalkBubbleObject = techno;
	TalkBubbleTimer.StartTime = static_cast<int>(SystemTimer::GetTime());
	TalkBubbleTimer.TimeLeft = time;
	CoordStruct buffer;
	CoordStruct * const coords = techno->GetCoords(&buffer); // slot 18
	// Pushed as 2, the player, 0, 0, 0, 1, 1: no outer rings only, unshroud,
	// not fog only, the height check and through the radar.
	MapClass::Instance.RevealArea1(coords, 2, HouseClass::CurrentPlayer, false, false, false, true, true); // 0x5673A0 on 0x87F7E8
}
