// AircraftClass's drawing (wave 20b, lower range): DrawIt (slot 69), read
// in the disassembly of 0x4144B0 (the pseudocode loses most of the stack
// arguments).
#include "aircraft/aircraftclass.h"

#include "aircrafttype/aircrafttypeclass.h"
#include "cell/cellclass.h"
#include "game/globals.h"
#include "game/initialvalues.h"
#include "graphics/matrix3d.h"
#include "graphics/matrix3dmath.h"
#include "graphics/motlib.h"
#include "graphics/voxlib.h"
#include "house/houseclass.h"
#include "library/delta4.h"
#include "library/library.h"
#include "locomotion/locomotionclass.h"
#include "map/mapclass.h"
#include "rules/rulesclass.h"
#include "runtime/comerror.h"
#include "runtime/fixes.h"
#include "scenario/scenarioclass.h"
#include "super/lightningstorm.h"
#include "tactical/tacticalclass.h"

namespace {

// The motion frame of `type`'s main voxel at `stage`: the stage modulo the
// motion data's frame count (+0xB4, +0x08; a signed division), read
// unchecked: without motion data a null read, without frames a divide
// fault.
int MotionFrame(ObjectTypeClass const * type, int stage)
{
	return stage % static_cast<int>(type->MainVoxel.HVA->FrameCount);
}

// The cell flag bits DrawIt tests.
constexpr unsigned BridgeHead = static_cast<unsigned>(CellFlag::BridgeHead);
constexpr unsigned BridgeDir = static_cast<unsigned>(CellFlag::BridgeDir);

} // namespace

// gamemd 0x4144B0 AircraftClass::DrawIt(Point2D const *, RectangleStruct const *) const
// (Ghidra's FUN_004144B0; slot 69 of AircraftClass's vtable, 0x7E23B8.)
void AircraftClass::DrawIt(Point2D const * location, RectangleStruct const * bounds) const
{
	// The drawing and the height changes go through non-const slots.
	AircraftClass * const self = const_cast<AircraftClass *>(this);

	// Without a locomotor (+0x674) the executable raises E_POINTER
	// (0x7DC720) at its first call on it.
	if constexpr (Fixes::Enabled) {
		// FIX AircraftDrawNoLocomotor: the executable raises E_POINTER
		// (0x7DC720, the game ends) at its first call on a missing
		// locomotor; this draws nothing then.
		if (Locomotor == nullptr) {
			return;
		}
	}

	// Under fog of war (a window, not Armageddon mode): an aircraft whose
	// heading and position are both fogged is not drawn unless the player
	// controls it. Quirk kept: the heading is tested at the aircraft's own
	// height (its Z is overwritten by Location's before the test).
	if (!Unsorted::ArmageddonMode && Game::hWnd != nullptr // 0xA8ED6B; 0xB73550
		&& (ScenarioClass::Instance->SpecialFlags & static_cast<unsigned>(ScenarioFlag::FogOfWar)) != 0) { // 0xA8B230; +0x00
		if (Locomotor == nullptr) {
			ComSupport::Issue_Error(ComSupport::PointerError);
		}
		CoordStruct const heading = Locomotor->Head_To_Coord(); // ILocomotion slot 6
		CoordStruct const ahead{heading.X, heading.Y, Location.Z}; // +0x9C
		if (MapClass::Instance.IsLocationFogged(ahead) && MapClass::Instance.IsLocationFogged(Location) // 0x5865E0
			&& !Owner->IsControlledByCurrentPlayer()) { // +0x21C; 0x50B6F0
			return;
		}
	}

	// The motion frame of the type the player sees: the disguise (slot 51,
	// asked against allies) when not clearly visible to the player (slot
	// 272), unchecked: without a disguise the motion data is read through
	// null.
	ObjectTypeClass const * art = Type; // +0x6C4
	if (!IsClearlyVisibleTo(HouseClass::CurrentPlayer)) { // 0xA83D4C
		ObjectTypeClass const * const disguise = GetDisguise(true);
		if constexpr (Fixes::Enabled) {
			// FIX AircraftDrawNoDisguise: the executable reads the motion
			// data of a null disguise (a fault); this keeps the own type.
			if (disguise != nullptr) {
				art = disguise;
			}
		} else {
			art = disguise;
		}
	}
	int frame = 0;
	if constexpr (Fixes::Enabled) {
		// FIX AircraftDrawNoMotion: the executable reads the frame count
		// through null motion data and divides by a count of 0 (faults);
		// this takes motion frame 0 for them.
		MotLib const * const motion = art->MainVoxel.HVA;
		if (motion != nullptr && motion->FrameCount != 0) {
			frame = MotionFrame(art, WalkedFramesSoFar);
		}
	} else {
		frame = MotionFrame(art, WalkedFramesSoFar); // +0x538
	}

	// The point: `location` moved by the locomotor's draw point. A
	// Carryall's cargo is drawn there first.
	if (Locomotor == nullptr) {
		ComSupport::Issue_Error(ComSupport::PointerError);
	}
	Point2D const drawOffset = Locomotor->Draw_Point(); // ILocomotion slot 11
	Point2D const point{location->X + drawOffset.X, location->Y + drawOffset.Y};
	if (Passengers.FirstPassenger != nullptr && Type->Carryall) { // +0x118; +0xDFC
		Passengers.GetFirstPassenger()->DrawIt(&point, bounds); // 0x473450; slot 69
	}
	// The map coordinates are asked for (slot 110); their place is reused
	// before they are read.
	CellStruct unused;
	GetMapCoords(&unused);

	if (Type->Voxel && Type->MainVoxel.VXL != nullptr) { // +0x236; +0xB0
		// The shadow's point: the ground under the aircraft on the screen,
		// moved by the locomotor's shadow point (DrawLocomotorShadow adds
		// it once more: kept).
		CoordStruct const ground{Location.X, Location.Y, MapClass::Instance.GetZPos(Location)}; // 0x578080
		Point2D client;
		TacticalClass::Instance->CoordsToClient(&ground, &client); // 0x887324; 0x6D2140
		Point2D const shadowOffset = Locomotor->Shadow_Point(); // ILocomotion slot 12
		Point2D shadow{client.X + shadowOffset.X, client.Y + shadowOffset.Y};
		// The shadow's cache key: the motion frame's low five bits (the
		// executable shifts a zero it has just stored, after testing it
		// against -1).
		VoxelIndexKey shadowKey{frame & 0x1F};
		int const height = GetHeight(); // slot 114
		// Not standing still while the shadow is made; set back after.
		bool const still = IsStandingStill(); // slot 48
		self->FrozenStill = false; // +0x6B6

		// For the moment on the ground (slot 115), or at a bridge's height
		// (0x889EBC), the shadow that much higher on the screen, when the
		// aircraft is at least that high (on a bridge: not below the
		// ground) over a bridge head whose neighbour along the bridge
		// (north for BridgeDir, else west) is a bridge head too.
		CellClass const * const cell = MapClass::Instance.GetTargetCell(Point2D{Location.X, Location.Y}); // 0x565730
		bool const high = OnBridge ? height >= 0 : height >= InitialValues::g_889ebc; // +0x8C
		bool bridge = false;
		if (high && (cell->Flags & BridgeHead) != 0) { // +0x140
			FacingType const along = (cell->Flags & BridgeDir) != 0 ? FacingType::North : FacingType::West;
			bridge = (cell->GetNeighbourCell(along)->Flags & BridgeHead) != 0; // 0x481810
		}
		if constexpr (Library::Points) {
			// LIBRARY Delta4 HeightShadowScaling= (Phobos 0.4): the height
			// the shadow is scaled by.
			Library::Delta4::Shadow_Height(this, height);
		}
		if (bridge) {
			self->SetHeight(InitialValues::g_889ebc);
			shadow.Y -= TacticalClass::AdjustForZ(InitialValues::g_889ebc); // 0x6D20E0
		} else {
			self->SetHeight(0);
		}
		Matrix3D const shadowMatrix = Locomotor->Shadow_Matrix(&shadowKey); // ILocomotion slot 10; 0x5AE610
		if (!IsSinking) { // +0x3CD
			Matrix3D camera;
			Matrix3D product;
			Matrix3D_MatrixMultiply(&product, GetVoxelDefaultMatrix(&camera), &shadowMatrix); // 0x754BE0; 0x5AF980
			if constexpr (Library::Points) {
				// LIBRARY Delta4 ShadowIndices= (Phobos 0.4): several sections.
				if (!Library::Delta4::Section_Shadows(self, Type, bounds, &shadow, &product, nullptr, Point2D{0, 0})) {
					self->DrawLocomotorShadow(&Type->MainVoxel, Type->ShadowIndex, shadowKey.Value, &Type->VoxelShadowCache,
						bounds, &shadow, &product, true, nullptr, Point2D{0, 0});
				}
			} else {
				self->DrawLocomotorShadow(&Type->MainVoxel, Type->ShadowIndex, shadowKey.Value, &Type->VoxelShadowCache,
					bounds, &shadow, &product, true, nullptr, Point2D{0, 0}); // 0x4DB0D0; +0x7FC, +0x26C
			}
		}
		if constexpr (Library::Points) {
			Library::Delta4::Shadow_Height(nullptr, 0);
		}
		self->SetHeight(height);
		self->FrozenStill = still;

		TacticalClass::Instance->AddSelectable(self, point.X, point.Y); // 0x6D9EF0

		// The brightness: the cell's light (signed) plus ExtraAircraftLight
		// plus the height over twice a level (0x889EC8; both divisions
		// toward zero) times the ambient level (the ion storm's or the
		// normal lighting's).
		ScenarioClass const * const scenario = ScenarioClass::Instance;
		// LIBRARY Delta4 (Phobos 0.4): the Dominator's and the nuke's too.
		int const level = Library::Points
			? Library::Delta4::Aircraft_Level(LightningStorm::IsActive() ? scenario->IonLighting.Level
																		 : scenario->NormalLighting.Level)
			: LightningStorm::IsActive() ? scenario->IonLighting.Level // 0x53A100; +0x355C
										 : scenario->NormalLighting.Level; // +0x3544
		int const lift = GetHeight() / (InitialValues::g_889ec8 + InitialValues::g_889ec8) * level;
		CellClass const * const lit = MapClass::Instance.GetTargetCell(Point2D{Location.X, Location.Y});
		// LIBRARY Delta4 AircraftLevelLightMultiplier= (Phobos 0.4).
		int const brightness = static_cast<short>(lit->Intensity_Normal) // +0x10A
			+ RulesClass::Instance->ExtraAircraftLight + (Library::Points ? Library::Delta4::Aircraft_Lift(lift) : lift); // 0x8871E0; +0x17DC

		// The body: the draw matrix keyed by the frame's low five bits,
		// at the point, untinted.
		VoxelIndexKey bodyKey{frame & 0x1F};
		Matrix3D const bodyMatrix = Locomotor->Draw_Matrix(&bodyKey); // ILocomotion slot 9
		Matrix3D camera;
		Matrix3D product;
		Matrix3D_MatrixMultiply(&product, GetVoxelDefaultMatrix(&camera), &bodyMatrix);
		// LIBRARY Delta4 (Phobos 0.4): the Iron Curtain's light and tint and
		// the berzerk's tint, as a voxel vehicle's.
		self->Draw_A_VXL(&Type->MainVoxel, frame, bodyKey.Value, &Type->VoxelMainCache, bounds, &point, &product,
			Library::Points ? Library::Delta4::Effect_Light(this, brightness) : brightness,
			Library::Points ? Library::Delta4::Effect_Tint(this, 0) : 0, 0); // slot 324; +0x244
	}
	FootClass::DrawIt(location, bounds); // 0x4DB250
}
