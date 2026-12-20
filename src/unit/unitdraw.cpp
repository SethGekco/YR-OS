// UnitClass's drawing (wave 21a, foundation pass): DrawIt (slot 69), read
// in the disassembly of 0x73CEC0 (the pseudocode loses the stack
// arguments of both shape draws).
#include "unit/unitclass.h"

#include "library/alpha2.h"
#include "library/alpha5.h"
#include "library/beta4.h"
#include "library/delta2.h"
#include "library/delta3.h"
#include "library/delta4.h"
#include "library/gamma2.h"
#include "library/library.h"
#include "runtime/comerror.h"
#include "runtime/fixes.h"
#include "cell/cellclass.h"
#include "convert/colorscheme.h"
#include "lighting/lightconvertclass.h"
#include "drawing/shapedraw.h"
#include "game/globals.h"
#include "game/initialvalues.h"
#include "graphics/surface.h"
#include "house/houseclass.h"
#include "locomotion/locomotionclass.h"
#include "map/mapclass.h"
#include "mix/mixfileclass.h"
#include "particle/particleclass.h"
#include "rules/rulesclass.h"
#include "runtime/fpu.h"
#include "runtime/math.h"
#include "scenario/scenarioclass.h"
#include "super/lightningstorm.h"
#include "super/nukeflash.h"
#include "super/psydom.h"
#include "tactical/tacticalclass.h"
#include "unittype/unittypeclass.h"

namespace {

// The cell flag bits DrawIt tests.
constexpr unsigned BridgeHead = static_cast<unsigned>(CellFlag::BridgeHead);
constexpr unsigned BridgeDir = static_cast<unsigned>(CellFlag::BridgeDir);
constexpr unsigned DrawDarkenIfInAir = static_cast<unsigned>(CellFlag::DrawDarkenIfInAir);

// The facing's eighth, rounded: ((raw >> 12) + 1) >> 1 (0 to 8; 8 for
// the last sixteenth below a full turn). The executable reads the facing's
// whole dword; the padding word cannot reach the bits kept.
unsigned Eighth(DirStruct const & facing)
{
	return ((static_cast<unsigned>(facing.Raw) >> 12) + 1) >> 1;
}

} // namespace

// gamemd 0x73CEC0 UnitClass::DrawIt(Point2D const *, RectangleStruct const *) const
// (Ghidra's FUN_0073CEC0; slot 69 of UnitClass's vtable, 0x7F5C70.)
void UnitClass::DrawIt(Point2D const * location, RectangleStruct const * bounds) const
{
	// The drawing, the selection list and the type swap go through
	// non-const paths.
	UnitClass * const self = const_cast<UnitClass *>(this);

	// OREGATH.SHP, fetched once (guard bit 0 of 0xB1CF9C, the shape at
	// 0xB1CF98; 0x845904).
	static void * const oreGather = MixFileClass::Retrieve("OREGATH.SHP", false); // 0x5B40B0

	// Two points: `location` raised by +0x6B4 (the ripple, a signed
	// byte), and the same lowered 14 pixels for a unit on a carryall.
	Point2D const raised{location->X, location->Y - static_cast<signed char>(IonRippleBump)}; // +0x6B4
	Point2D placed = raised;
	if (IsOnCarryall) { // +0x424
		placed.Y += 14;
	}
	// The map coordinates (slot 110) are kept for the light below; the
	// executable writes them over its `location` argument.
	CellStruct mapCell;
	GetMapCoords(&mapCell);
	if (VisualCharacter(0, nullptr) == 5) { // slot 26; 5 hidden
		return;
	}
	if (Deploying || Undeploying) { // +0x6E1, +0x6E2
		// LIBRARY Delta3 DeployingAnim.KeepUnitVisible= (Phobos 0.3).
		if (!(Library::Points && Library::Delta3::Deploy_Visible(this))) {
			return;
		}
	}
	TacticalClass::Instance->AddSelectable(self, placed.X, placed.Y); // 0x887324; 0x6D9EF0

	// The brightness: on a bridge (at least a bridge's height, 0xB1D0AC,
	// off one; not below the ground on one) over a bridge head whose
	// neighbour along the bridge (north for BridgeDir, else west) is a
	// bridge head too: the map cell's light (signed) plus four times the
	// ambient level (the ion storm's, the dominator's, the nuke flash's or
	// the normal lighting's). Else the map cell's light, less 500 on a
	// DrawDarkenIfInAir cell for a unit not in the air (slot 21). Then
	// ExtraUnitLight.
	int const height = GetHeight(); // slot 114
	CellClass const * const cell = MapClass::Instance.GetTargetCell(Point2D{Location.X, Location.Y}); // 0x87F7E8; 0x565730; +0x9C
	bool const high = OnBridge ? height >= 0 : height >= InitialValues::g_b1d0ac; // +0x8C
	bool bridge = false;
	if (high && (cell->Flags & BridgeHead) != 0) { // +0x140
		FacingType const along = (cell->Flags & BridgeDir) != 0 ? FacingType::North : FacingType::West;
		bridge = (cell->GetNeighbourCell(along)->Flags & BridgeHead) != 0; // 0x481810
	}
	int brightness;
	if (bridge) {
		ScenarioClass const * const scenario = ScenarioClass::Instance; // 0xA8B230
		int level;
		if (LightningStorm::IsActive()) { // 0x53A100
			level = scenario->IonLighting.Level; // +0x355C
			if constexpr (Library::Points) {
				// LIBRARY Alpha5 NewLightningStorm (1.08): a clone's own lighting.
				if (LightingStruct const * const clone = Library::Alpha5::Storm_Lighting()) {
					level = clone->Level;
				}
			}
		} else if (PsyDom::Active()) { // 0x53B400
			level = scenario->DominatorLighting.Level; // +0x3590
			if constexpr (Library::Points) {
				// LIBRARY Alpha2 NewDominator (1.05): a clone's own lighting.
				if (LightingStruct const * const clone = Library::Alpha2::Dominator_Lighting()) {
					level = clone->Level;
				}
			}
		} else if (NukeFlash::IsFadingIn()) { // 0x53A110
			level = scenario->NukeLighting.Level; // +0x3574
			if constexpr (Library::Points) {
				// LIBRARY Gamma2 Light.* (Ares 0.2): the nuke's own lighting
				// (the map's with Light.Enabled=no).
				if (LightingStruct const * const own = Library::Gamma2::Super_Lighting(0)) {
					level = own->Level;
				}
			}
		} else {
			level = scenario->NormalLighting.Level; // +0x3544
		}
		brightness = static_cast<short>(MapClass::Instance.GetCellAt(mapCell)->Intensity_Normal) + level * 4; // 0x5657A0; +0x10A
	} else {
		int darken = 0;
		if ((MapClass::Instance.GetCellAt(mapCell)->Flags & DrawDarkenIfInAir) != 0 && !IsInAir()) {
			darken = -500;
		}
		brightness = static_cast<short>(MapClass::Instance.GetCellAt(mapCell)->Intensity_Normal) + darken;
		if constexpr (Library::Points) {
			// LIBRARY Delta4 JumpjetLevelLightMultiplier= (Phobos 0.4).
			brightness += Library::Delta4::Jumpjet_Lift(this);
		}
	}
	brightness += RulesClass::Instance->ExtraUnitLight; // 0x8871E0; +0x17D4

	// A harvester harvesting and not moving (ILocomotion slot 32): the ore
	// gathering animation, 30 leptons ahead of where it is drawn (slot 43)
	// along its body's facing rounded to an eighth, 15 frames for each of
	// the eight directions (counted back from 7), stepped by the frame and
	// WalkedFramesSoFar. Not while a temporal weapon holds it or it warps.
	// FIX UnitDrawNoLocomotor: the executable raises a COM error
	// (0x7DC720, E_POINTER) for a missing locomotor; this counts it as
	// moving.
	// LIBRARY Delta4 (Phobos 0.4): a weeder's too.
	bool harvesting = (Type->Harvester || (Library::Points && Library::Delta4::Weeder_Docks(this)))
		&& IsHarvesting; // +0xE0E; +0x6D2
	if (harvesting) {
		if constexpr (Fixes::Enabled) {
			harvesting = Locomotor != nullptr; // FIX UnitDrawNoLocomotor
		} else if (Locomotor == nullptr) { // +0x674
			ComSupport::Issue_Error(ComSupport::PointerError); // 0x7DC720
		}
	}
	if (harvesting && !Locomotor->Is_Moving_Now()) {
		// The eighth as a turn from north: the raw facing rounded to 0x2000
		// (as a short) less 0x3FFF, times the double at 0x7E2810.
		int const units = static_cast<short>(Eighth(PrimaryFacing.Current()) << 13) - 0x3FFF; // +0x388; 0x4C93D0
		double const angle = FPU::Chop_Multiply(static_cast<double>(units), -0x1.9222d989f5e57p-14); // 0x7E2810
		CoordStruct rendered;
		CoordStruct const * const at = GetRenderCoords(&rendered); // slot 43
		// Y less sin times 30, X plus cos times 30 (0x7F61D0), each
		// truncated.
		int const y = FPU::Ftol(FPU::Chop_Subtract(static_cast<double>(at->Y), FPU::Chop_Multiply(Math::sin(angle), 30.0))); // 0x4CACB0
		int const x = FPU::Ftol(FPU::Chop_Add(FPU::Chop_Multiply(Math::cos(angle), 30.0), static_cast<double>(at->X))); // 0x4CAD00
		CoordStruct const ahead{x, y, at->Z};
		Point2D gather;
		TacticalClass::Instance->CoordsToClient(&ahead, &gather); // 0x6D2140
		int const direction = 7 - static_cast<int>(Eighth(PrimaryFacing.Current()) & 7);
		if (TemporalTargetingMe == nullptr && !IsBeingWarpedOut() && !IsWarpingIn()) { // +0x278; slots 117, 118
			int const zAdjust = GetZAdjustment() - 2; // slot 187
			// LIBRARY Delta2 OreGathering.* (Phobos 0.2.2): the type's
			// animation for the ore under it.
			int const frames = Library::Points ? Library::Delta2::Ore_Gather_Frames(this) : 15;
			SHPStruct * const shape = Library::Points
				? Library::Delta2::Ore_Gather_Shape(this, static_cast<SHPStruct *>(oreGather))
				: static_cast<SHPStruct *>(oreGather);
			int const frame = (WalkedFramesSoFar + Unsorted::CurrentFrame) % frames + direction * frames; // +0x538; 0xA8ED84
			CC_Draw_Shape(DSurface::Temp, ParticleClass::AnimPalette, shape, frame, &gather,
				bounds, 0x2A00, nullptr, zAdjust, 0, brightness, 0, nullptr, 0, 0, 0); // 0x887314, 0x87F6C0; 0x4AED70
		}
	}

	// The body. A harvester unloading is drawn as its UnloadingClass for
	// the moment (+0x6B8; the field itself is swapped and set back).
	UnitTypeClass * const ownType = Type; // +0x6C4
	if constexpr (Library::Points) {
		// LIBRARY Gamma2 WaterImage= (Ares 0.2): on water the named type,
		// as UnloadingClass.
		if (UnitTypeClass * const water = Library::Gamma2::Water_Image(this)) {
			self->Type = water;
		}
		// LIBRARY Beta4 AlternateOnWaterArt= (NPatch Extended).
		if (UnitTypeClass * const water = Library::Beta4::Water_Art(this)) {
			self->Type = water;
		}
	}
	if (ownType->Harvester && Unloading && ownType->UnloadingClass != nullptr) { // +0x6D1
		self->Type = ownType->UnloadingClass;
	}
	// Whether it is a voxel is asked of what the player sees: the type, or
	// its disguise against allies (slot 51) when the player does not see
	// it clearly (slot 272); a deployed unit's (swapped) type's
	// UnloadingClass when it has one. Without a disguise the executable
	// reads through null.
	ObjectTypeClass const * art = Type;
	if (!IsClearlyVisibleTo(HouseClass::CurrentPlayer)) { // 0xA83D4C
		ObjectTypeClass const * const disguise = GetDisguise(true);
		art = disguise;
		if constexpr (Fixes::Enabled) {
			// FIX UnitDrawNoDisguise: the executable takes the disguise
			// unchecked (a null read without one); this keeps the type.
			if (disguise == nullptr) {
				art = Type;
			}
		}
	}
	if (Deployed && Type->UnloadingClass != nullptr) { // +0x6E0
		art = Type->UnloadingClass;
	}
	if (TubeIndex == -1) { // +0x684, a signed byte
		if (art->Voxel) { // +0x236
			if (art->MainVoxel.VXL != nullptr) { // +0xB0
				self->DrawAsVXL(placed, *bounds, brightness, 0); // slot 341
			}
		} else {
			self->DrawAsSHP(placed, *bounds, brightness, 0); // slot 342
		}
	}
	self->Type = ownType;

	// A flag carried: frame (frame % 14) of FLAGFLY.SHP (fetched each time,
	// 0x8458F8) in the flag house's colours, at the raised point.
	if (FlagHouseIndex != -1) { // +0x6CC
		HouseClass const * const flagHouse = HouseClass::ArrayItems[FlagHouseIndex]; // 0xA8022C
		ColorScheme const * const scheme = ColorScheme::Array.Items[flagHouse->ColorSchemeIndex]; // 0xB054D4; +0x16054
		void * const flag = MixFileClass::Retrieve("FLAGFLY.SHP", false);
		CC_Draw_Shape(DSurface::Temp, scheme->LightConvert, static_cast<SHPStruct *>(flag), Unsorted::CurrentFrame % 14,
			&raised, bounds, 0xA00, nullptr, 0, 0, brightness, 0, nullptr, 0, 0, 0); // +0x30C
	}
	FootClass::DrawIt(&raised, bounds); // 0x4DB250
	if (TargetLaserTimer.GetTimeLeft() != 0) { // +0x3BC (inlined)
		self->DrawTargetLine(); // 0x6FF960
	}
}
