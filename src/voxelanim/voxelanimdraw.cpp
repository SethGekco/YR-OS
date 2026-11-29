#include "voxelanim/voxelanimclass.h"

#include "cell/cellclass.h"
#include "convert/colorscheme.h"
#include "convert/convertclass.h"
#include "drawing/drawing.h"
#include "drawing/shapedraw.h"
#include "file/filesystem.h"
#include "game/globals.h"
#include "game/initialvalues.h"
#include "graphics/matrix3d.h"
#include "graphics/matrix3dmath.h"
#include "graphics/surface.h"
#include "graphics/voxeldraw.h"
#include "graphics/voxlib.h"
#include "house/houseclass.h"
#include "lighting/lightconvertclass.h"
#include "map/mapclass.h"
#include "scenario/scenarioclass.h"
#include "tactical/tacticalclass.h"
#include "terrain/terrainclass.h"
#include "voxelanim/voxelanimtypeclass.h"

// gamemd 0x749B70 VoxelAnimClass::DrawIt(Point2D const *, RectangleStruct const *) const
void VoxelAnimClass::DrawIt(Point2D const * location, RectangleStruct const * bounds) const
{
	// Under fog of war (the scenario's flag 0x1000, ScenarioClass +0x00) a
	// piece over a fogged spot is not drawn.
	if ((ScenarioClass::Instance->SpecialFlags & static_cast<unsigned>(ScenarioFlag::FogOfWar)) != 0) { // 0xA8B230
		CoordStruct const where = Location; // +0x9C
		if (MapClass::Instance.IsLocationFogged(where)) { // 0x5865E0
			return;
		}
	}
	Point2D const screen = *location; // copied first

	// The shadow's place: the ground under the piece (GetZPos); over a
	// bridge head with the piece at least a bridge's height up, the deck
	// (one lepton above it for the projection; the depth is the deck's).
	CoordStruct ground = Location;
	ground.Z = MapClass::Instance.GetZPos(ground); // 0x578080
	CellClass const * const under = MapClass::Instance.GetTargetCell(Point2D{ground.X, ground.Y}); // 0x565730
	int shadowHeight = ground.Z;
	Point2D shadowPoint;
	if ((under->Flags & static_cast<unsigned>(CellFlag::BridgeHead)) != 0 // +0x140
		&& Location.Z >= InitialValues::g_b1d1bc + ground.Z) { // 0xB1D1BC, the bridge height
		shadowHeight = InitialValues::g_b1d1bc + ground.Z;
		CoordStruct const deck{ground.X, ground.Y, InitialValues::g_b1d1bc + 1 + ground.Z};
		TacticalClass::Instance->CoordsToClient(&deck, &shadowPoint); // 0x887324; 0x6D2140
	} else {
		TacticalClass::Instance->CoordsToClient(&ground, &shadowPoint);
	}

	// Nothing more for an invisible piece or a type without a voxel body
	// (the type itself is read unchecked).
	if (Invisible) { // +0x13C
		return;
	}
	VoxLib * const voxel = Type->MainVoxel.VXL; // +0x104; +0xB0
	if (voxel == nullptr) {
		return;
	}

	// The shadow: the section's outline turned by the tumble's matrix
	// (BounceClass::GetDrawingMatrix, copied), flattened and seen through
	// the voxel view (Drawing::VoxelTransformMatrix), moved by
	// VoxelDraw::ShadowShift, with no ground surface; blitted from the
	// voxel buffer onto DSurface::Temp at the shadow's place through
	// UNITx_PAL (0x87F6B4) with flags 0x2001, depth -4 less the shadow
	// height's, full brightness.
	Matrix3D made;
	Matrix3D matrix = *Bounce.GetDrawingMatrix(&made); // +0xB0; 0x4399E0
	VoxelDraw::Begin(); // 0x753E00
	VoxelDraw::AddShadow(voxel, Type->VoxelIndex, 0, &Drawing::VoxelTransformMatrix, &matrix, &VoxelDraw::ShadowShift,
		nullptr, 0, 0); // +0x298; 0x753F90; 0x887430, 0x887420
	RectangleStruct drawn;
	int x = 0;
	int y = 0;
	VoxelDraw::DrawInto(&drawn, &x, &y); // 0x7542F0
	Point2D where{shadowPoint.X + x, shadowPoint.Y + y};
	int depth = -4 - TacticalClass::AdjustForZ(shadowHeight); // 0x6D20E0
	Blitter * blitter = FileSystem::UNITx_PAL->SelectPlainBlitter(static_cast<BlitterFlags>(0x2001)); // 0x490B90
	Drawing::DrawSurface(DSurface::Temp, FileSystem::UNITx_PAL, VoxelDraw::GetSurface(), &drawn, &where, bounds,
		nullptr, blitter, depth, 0, 1000, 0, 0); // 0x887314; 0x753C70; 0x4AF2A0

	// The piece: lit from Unsorted::VoxelLightSource (0x887470) by the
	// tumble's matrix, its section (the type's VoxelIndex) seen through the
	// voxel view, blitted at `location` plus the drawn offset. Flags
	// 0x2800, 0x2804 for a Translucent type; depth -2 less GetZ's (slot
	// 116). The palette and brightness: the owner's colour scheme's light
	// drawer with the cell's Intensity_Normal (read signed); without an
	// owner an IsTiberium type's GRFTXT_TIBERIUM_PAL (0x87F6BC) with that
	// brightness, any other UNITx_PAL at full brightness (1000).
	matrix = *Bounce.GetDrawingMatrix(&made);
	Drawing::SetupVoxelSingleLighting(voxel, 0, 0, &matrix, &Unsorted::VoxelLightSource); // 0x753C80
	VoxelDraw::Begin();
	Matrix3D viewed;
	Matrix3D_MatrixMultiply(&viewed, &Drawing::VoxelTransformMatrix, &matrix); // 0x5AF980
	VoxelDraw::AddSection(voxel, Type->VoxelIndex, 0, &viewed); // 0x7540F0
	VoxelDraw::DrawInto(&drawn, &x, &y);
	unsigned const flags = Type->Translucent ? 0x2804u : 0x2800u; // +0x295
	CoordStruct const here = Location;
	int brightness = static_cast<short>(MapClass::Instance.GetTargetCell(Point2D{here.X, here.Y})->Intensity_Normal); // +0x10A
	ConvertClass * convert;
	if (OwnerHouse != nullptr) { // +0x10C
		convert = ColorScheme::Array.Items[OwnerHouse->ColorSchemeIndex]->LightConvert; // 0xB054D4; +0x16054; +0x30C
	} else if (Type->IsTiberium) { // +0x300
		convert = TerrainClass::TiberiumPalette; // 0x87F6BC
	} else {
		convert = FileSystem::UNITx_PAL;
		brightness = 1000;
	}
	where = Point2D{screen.X + x, screen.Y + y};
	depth = -2 - TacticalClass::AdjustForZ(GetZ()); // slot 116
	blitter = convert->SelectPlainBlitter(static_cast<BlitterFlags>(flags));
	Drawing::DrawSurface(DSurface::Temp, convert, VoxelDraw::GetSurface(), &drawn, &where, bounds, nullptr, blitter,
		depth, 0, brightness, 0, 0);
}
