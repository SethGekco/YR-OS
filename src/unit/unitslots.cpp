#include "unit/unitclass.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "convert/colorscheme.h"
#include "convert/convertclass.h"
#include "drawing/shapedraw.h"
#include "graphics/surface.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "library/delta3.h"
#include "library/gamma10.h"
#include "library/library.h"
#include "lighting/lightconvertclass.h"
#include "map/mapclass.h"
#include "overlaytype/overlaytypeclass.h"
#include "infantry/infantryclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "platform/wprintf.h"
#include "runtime/fpu.h"
#include "text/stringtable.h"
#include "unittype/unittypeclass.h"

#include <cstdarg>

// gamemd 0x746630 UnitClass::DisguiseAsType(ObjectTypeClass *) (?)
void UnitClass::DisguiseAsType(ObjectTypeClass * type)
{
	if (type == nullptr) {
		return;
	}
	Disguise = type; // +0x518
	DisguisedAsHouse = nullptr; // +0x51C
	Disguised = true; // +0x1D8
	DisguiseCreationFrame = Unsorted::CurrentFrame; // +0x1DC; 0xA8ED84
	RadarTrackingFlash(); // slot 295, a jump
}

// gamemd 0x7438B0 UnitClass::GetLoadValue() const (?)
int UnitClass::GetLoadValue() const
{
	float const value = static_cast<float>(Tiberium.GetTotalValue()); // +0x33C; 0x6C9600, fild then fstp
	return FPU::Ftol(static_cast<double>(Owner->Get_Income_Multiplier()) * value); // +0x21C; 0x50C160; _ftol 0x7C5F00
}

// gamemd 0x746670 UnitClass::DisguiseAs(AbstractClass *)
void UnitClass::DisguiseAs(AbstractClass * target)
{
	if (target == nullptr) {
		return;
	}
	switch (target->WhatAmI()) { // slot 11
	case AbstractType::Unit: {
		ObjectClass * const other = static_cast<ObjectClass *>(target);
		if (!other->IsDisguised()) { // slot 49
			return;
		}
		Disguise = other->GetDisguise(true);              // slot 51; +0x518
		DisguisedAsHouse = other->GetDisguiseHouse(true); // slot 52; +0x51C
		break;
	}
	case AbstractType::Cell:
		if (!CanDisguiseAs(target)) { // slot 230
			return;
		}
		// The overlay index is not checked here: slot 230 answers true for
		// a cell only when it has an overlay (a rock).
		Disguise = OverlayTypeClass::ArrayItems[static_cast<CellClass *>(target)->OverlayTypeIndex]; // 0xA83D84; +0x44
		DisguisedAsHouse = nullptr;
		break;
	case AbstractType::Terrain:
		Disguise = static_cast<ObjectClass *>(target)->GetType(); // slot 34
		DisguisedAsHouse = nullptr;
		break;
	default:
		return;
	}
	TechnoClass::DisguiseAs(target); // 0x70E280
}

// gamemd 0x73B140 UnitClass::DrawObject(Surface *, Point2D, RectangleStruct, int, int)
void UnitClass::DrawObject(Surface * surface, Point2D location, RectangleStruct bounds, int brightness, int tint)
{
	CoordStruct coords;
	CoordStruct const * const at = GetCoords(&coords); // slot 18
	CellStruct const cell{static_cast<short>(at->X / 256), static_cast<short>(at->Y / 256)};
	if (MapClass::Instance.GetCellAt(cell)->IsShrouded()) { // 0x87F7E8, 0x5657A0; 0x487950
		tint = 0;
	}

	bool split = false;
	if (Type->TooBigToFitUnderBridge) { // +0x6C4, +0xE16
		if (IsAtBridgeHead() && CountBridgeTilesBehind() == 0) { // 0x703B10, 0x703E70
			split = true;
		} else {
			// The link is asked before the destination is looked at.
			TechnoClass * const link = GetNthLink(0); // 0x65AD40
			if (Destination != nullptr && link != nullptr // +0x5A4
				&& link->WhatAmI() == AbstractType::Building // slot 11
				&& static_cast<BuildingClass *>(link)->Type->WeaponsFactory) { // +0x520, +0x16BD
				split = true;
			}
		}
	}

	unsigned flags = 0x2800;
	int phase = 0; // only BitBlitClip's unread last argument
	switch (VisualCharacter(0, nullptr)) { // slot 26
	case 1: // Indistinct
		flags = 0x2802;
		break;
	case 2: // Darken
	case 3: // Shadowy
		flags = 0x2804;
		break;
	case 4: // Ripple
		flags = CloakProgress.Value != 0 ? 0x280C : 0x280A; // +0x224
		phase = GetWarpPhase(); // 0x70BE50
		break;
	default:
		break;
	}
	if (IsBeingWarpedOut() || IsWarpingIn()) { // slots 117, 118
		flags |= 4;
	}
	if (Owner->IsControlledByCurrentPlayer() && IsDisguised()) { // +0x21C, 0x50B6F0; slot 49
		flags = GetDisguiseFlags(flags); // slot 271
	}
	// LIBRARY Delta3 (Phobos 0.3): through the type's Palette=.
	Blitter * const blitter = (Library::Points
			? Library::Delta3::Unit_Convert(this, ColorScheme::Array.Items[Owner->ColorSchemeIndex]->LightConvert)
			: ColorScheme::Array.Items[Owner->ColorSchemeIndex]->LightConvert) // 0xB054D4; +0x16054; +0x30C
		->SelectPlainBlitter(static_cast<BlitterFlags>(flags)); // 0x490B90

	RectangleStruct const & area = TerrainPaletteArea; // 0xB1CFC0
	RectangleStruct to{area.X - 128 + location.X, location.Y - 128 + area.Y, area.Width, area.Height};
	RectangleStruct whole;
	if (split && area.Height > 16) {
		// All but the bottom 16 rows, then those rows, each piece from the
		// same rows of the area.
		RectangleStruct from{area.X, area.Y, area.Width, area.Height - 16};
		to.Height = area.Height - 16;
		int depth = GetZAdjustment() - 5; // slot 187
		Drawing::BitBlitClip(surface, &bounds, &to, DSurface::Temp, DSurface::Temp->GetRect(&whole), &from, blitter, // 0x4373B0; 0x887314, slot 30
			depth, 0, brightness, tint, phase);
		to.Y += to.Height;
		from.Y += to.Height;
		to.Height = 16;
		from.Height = 16;
		depth = GetZAdjustment(); // slot 187
		Drawing::BitBlitClip(surface, &bounds, &to, DSurface::Temp, DSurface::Temp->GetRect(&whole), &from, blitter,
			depth, 2, brightness, tint, phase);
		return;
	}
	int const gradient = GetZGradient(); // slot 188 (FootClass's 0x4DB0A0 in this vtable)
	int const depth = GetZAdjustment();  // slot 187
	Drawing::BitBlitClip(surface, &bounds, &to, DSurface::Temp, DSurface::Temp->GetRect(&whole), &TerrainPaletteArea,
		blitter, depth, gradient, brightness, tint, phase);
}

namespace {

// swprintf (0x7CA564) into ToolTipText; unbounded there, cut at its 255
// characters here.
void FormatTip(WideChar (&out)[0x100], WideChar const * format, ...)
{
	std::va_list args;
	va_start(args, format);
	Platform_Vswprintf(out, 0x100, format, args);
	va_end(args);
}

char const UnitFile[] = "D:\\ra2mdpost\\Unit.CPP"; // 0x845964, only for the debug print

} // namespace

// gamemd 0x746B20 UnitClass::GetUIName() const
WideChar const * UnitClass::GetUIName() const
{
	if (IsDisguisedAs(HouseClass::CurrentPlayer) && GetDisguise(true) != nullptr) { // slots 50, 51; 0xA83D4C
		if (GetDisguiseHouse(true) == nullptr) { // slot 52
			return nullptr;
		}
		return GetDisguise(true)->UIName; // slot 51 again; +0x60
	}
	if constexpr (Library::Points) {
		// LIBRARY Gamma10 (Ares 0.E): WeaponUINameX of the active weapon.
		if (WideChar const * const named = Library::Gamma10::Weapon_UI_Name(this)) {
			return named;
		}
	}
	if (!HasMultipleTurrets() || !HasTurretTooltips()) { // 0x70DC60, 0x70DC50
		return Type->UIName; // +0x6C4; +0x60
	}
	WideChar const * turret = nullptr;
	FootClass * const passenger = Passengers.GetFirstPassenger(); // +0x114; 0x473450
	if (passenger != nullptr && passenger->WhatAmI() == AbstractType::Infantry) { // slot 11
		bool const ownName = static_cast<InfantryClass *>(passenger)->Type->UseOwnName; // +0x6C0; +0xECA
		switch (GetCurrentTurretNumber()) { // 0x70DCF0
		case 0:
			turret = StringTable::LoadString("Tip:Rocket", nullptr, UnitFile, 0x2C90); // 0x845958; 0x734E60
			break;
		case 1:
			turret = ownName ? passenger->GetType()->UIName // slot 34; +0x60
				: StringTable::LoadString("Tip:MachineGun", nullptr, UnitFile, 0x2C94); // 0x845948
			break;
		case 2:
			turret = StringTable::LoadString("Tip:Repair", nullptr, UnitFile, 0x2C98); // 0x84593C
			break;
		case 3:
			turret = passenger->GetType()->UIName;
			break;
		default:
			if (ownName) {
				turret = passenger->GetType()->UIName;
			}
			break;
		}
	}
	if (turret == nullptr) {
		turret = StringTable::LoadString("Tip:Rocket", nullptr, UnitFile, 0x2CBE);
	}
	FormatTip(ToolTipText, u"%s %s", turret, Type->UIName); // 0x826960; +0x6E8
	return ToolTipText;
}
