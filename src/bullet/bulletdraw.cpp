// BulletClass: drawing. Converted from the disassembly (the pseudocode
// loses the arguments 0x46B0C0 is handed early on the stack, and the
// arguments of its last two calls).
#include "bullet/bulletclass.h"

#include "bullettype/bullettypeclass.h"
#include "cell/cellclass.h"
#include "convert/colorscheme.h"
#include "convert/convertclass.h"
#include "drawing/drawing.h"
#include "drawing/shapedraw.h"
#include "game/initialvalues.h"
#include "graphics/matrix3d.h"
#include "game/globals.h"
#include "graphics/matrix3dmath.h"
#include "graphics/motlib.h"
#include "graphics/surface.h"
#include "graphics/voxeldraw.h"
#include "graphics/voxlib.h"
#include "house/houseclass.h"
#include "library/gamma2.h"
#include "library/library.h"
#include "lighting/lightconvertclass.h"
#include "map/mapclass.h"
#include "particle/particleclass.h"
#include "runtime/fpu.h"
#include "runtime/math.h"
#include "scenario/scenarioclass.h"
#include "tactical/tacticalclass.h"
#include "ui/shapebuttonclass.h"

namespace {

// One of the 32 facings of an angle as GetAnimFrame takes it: less pi / 2
// (0x7E2820), times -10430.06 (0x7E2818), chopped to a word; its top six
// bits, rounded to five.
int Facing32(double angle)
{
	unsigned const raw = static_cast<unsigned short>(FPU::Ftol(
		FPU::Chop_Multiply(FPU::Chop_Subtract(angle, 0x1.921fb54442d18p+0), -0x1.45f07af68ecefp+13))); // 0x7C5F00
	return static_cast<int>((((raw >> 10) + 1) >> 1) & 0x1F);
}

// The turn of a facing: eight facings less, times -pi / 16 (0x7E4408).
double FacingTurn(int facing)
{
	return FPU::Chop_Multiply(static_cast<double>(facing - 8), -0x1.921fb54442d18p-3);
}

} // namespace

// gamemd 0x468090 BulletClass::DrawIt(Point2D const *, RectangleStruct const *) const
void BulletClass::DrawIt(Point2D const * location, RectangleStruct const * bounds) const
{
	// Under fog of war (0xA8B230) a projectile over fogged ground is not
	// drawn (MapClass::IsLocationFogged, which finds nothing fogged).
	if ((ScenarioClass::Instance->SpecialFlags & static_cast<unsigned>(ScenarioFlag::FogOfWar)) != 0) {
		CoordStruct const where = Location; // +0x9C
		if (MapClass::Instance.IsLocationFogged(where)) { // 0x5865E0 on 0x87F7E8
			return;
		}
	}
	if (Type->Inviso || SpawnNextAnim) { // +0xAC: +0x29E; +0x158
		return;
	}

	if (Type->Voxel) { // +0x236
		// Turned to the facing of the velocity (+0xE8): about Z by its
		// heading (atan2 of -Y and X), then about Y by its pitch (atan2 of
		// Z and the length across, the angle negated), on the voxel view.
		Matrix3D turn;
		Matrix3D_MakeIdentity(&turn); // 0x5AE860
		int const heading = Facing32(Math::atan2(-Velocity.Y, Velocity.X)); // 0x4CAE30
		Matrix3D_RotateZ(&turn, FPU::Chop_To_Float(FacingTurn(heading))); // 0x5AF1A0
		double const across = Math::sqrt(
			FPU::Chop_Add(FPU::Chop_Multiply(Velocity.X, Velocity.X), FPU::Chop_Multiply(Velocity.Y, Velocity.Y))); // 0x4CAC40
		int const pitch = Facing32(Math::atan2(Velocity.Z, across));
		Matrix3D_RotateY(&turn, FPU::Chop_To_Float(-FacingTurn(pitch))); // 0x5AF080
		Matrix3D view;
		GetVoxelDefaultMatrix(&view); // 0x754BE0
		Matrix3D matrix;
		Matrix3D_MatrixMultiply(&matrix, &view, &turn); // 0x5AF980
		DrawVoxel(Type->MainVoxel, &matrix, location, bounds, 0, 0x800, 1000); // +0xB0; 0x46B0C0
		return;
	}

	SHPStruct * const image = GetImage(); // slot 27
	if (image == nullptr) {
		return;
	}
	int const frame = GetAnimFrame(); // slot 122
	int height = GetHeight();         // slot 114
	CoordStruct const where = Location;
	int ground = MapClass::Instance.GetZPos(where); // 0x578080
	// Over a bridge head at least as high as the deck (BridgeHeight, the
	// copy at 0x89DE64) and not on the bridge: the shadow falls on the
	// deck.
	if (!OnBridge) { // +0x8C
		CellClass const * const cell = MapClass::Instance.GetTargetCell(Point2D{where.X, where.Y}); // 0x565730
		if ((cell->Flags & static_cast<unsigned>(CellFlag::BridgeHead)) != 0 // +0x140
			&& height >= InitialValues::g_89de64) {
			height -= InitialValues::g_89de64;
			ground += InitialValues::g_89de64;
		}
	}
	// The shadow of a Shadow type (+0x29A) in the air: the image lowered
	// by its height on the screen, through PALETTE_PAL (0x87F6C4) on
	// DSurface::Temp (0x887314), its depth that of the ground.
	if (height > 0 && Type->Shadow) {
		Point2D const shadow{location->X, location->Y + TacticalClass::AdjustForZ(height)}; // 0x6D20E0
		CC_Draw_Shape(DSurface::Temp, ShapeButtonClass::PalettePal, image, frame, &shadow, bounds, 0x2601, nullptr,
			-10 - TacticalClass::AdjustForZ(ground), 0, 1000, 0, nullptr, 0, 0, 0); // 0x4AED70
	}

	// The palette: PALETTE_PAL; ANIM_PAL (0x87F6C0) for an AnimPalette type
	// (+0x2A8); for a FirersPalette type (+0x2A9) the light of its
	// InheritedColor (+0x114), or of the player's color scheme without
	// one (HouseClass::CurrentPlayer 0xA83D4C, read unchecked; +0x16054),
	// in ColorScheme::Array (0xB054D4; +0x30C).
	ConvertClass * convert = ShapeButtonClass::PalettePal;
	if (Type->AnimPalette) {
		convert = ParticleClass::AnimPalette;
	} else if (Type->FirersPalette) {
		int const scheme = InheritedColor != -1 ? InheritedColor : HouseClass::CurrentPlayer->ColorSchemeIndex;
		convert = ColorScheme::Array.Items[scheme]->LightConvert;
	}
	if constexpr (Library::Points) {
		// LIBRARY Gamma2 CustomPalette= (Ares 0.2): the animation of the
		// projectile's name.
		if (ConvertClass * const custom = Library::Gamma2::Custom_Palette(Type->ID)) {
			convert = custom;
		}
	}
	CC_Draw_Shape(DSurface::Temp, convert, image, frame, location, bounds, 0x2E00, nullptr,
		-30 - TacticalClass::AdjustForZ(GetZ()), 0, 1000, 0, nullptr, 0, 0, 0); // slot 116; 0x4AED70
}

int BulletClass::FlatZAdjust = -65; // 0x81AF00

// gamemd 0x46B0C0 BulletClass::DrawVoxel(VoxelStruct const &, Matrix3D const *, Point2D const *, RectangleStruct const *, unsigned, unsigned, int) const (?)
void BulletClass::DrawVoxel(VoxelStruct const & voxel, Matrix3D const * matrix, Point2D const * location,
	RectangleStruct const * bounds, unsigned frame, unsigned flags, int brightness) const
{
	VoxLib * const body = voxel.VXL;    // +0x00
	MotLib const * const motion = voxel.HVA; // +0x04
	Drawing::SetupVoxelSingleLighting(body, 0, 0, matrix, &Unsorted::VoxelLightSource); // 0x753C80; 0x887470
	VoxelDraw::Begin(); // 0x753E00
	// Modelling: without motion data the executable multiplies a stack
	// matrix nothing wrote (garbage C++ cannot reproduce); here it is all
	// zeros.
	Matrix3D placed{};
	for (unsigned section = 0; section < body->CountHeaders; ++section) { // +0x04
		if (motion != nullptr) {
			// The section's transform of this frame (+0x08 frames, +0x04
			// sections a frame, +0x0C the transforms), then `matrix` on it.
			Matrix3D const own = motion->Matrixes[(frame % motion->FrameCount) * motion->LayerCount + section];
			Matrix3D_MatrixMultiply(&placed, matrix, &own); // 0x5AF980
		}
		Matrix3D viewed;
		Matrix3D_MatrixMultiply(&viewed, &Drawing::VoxelTransformMatrix, &placed); // 0x887430
		VoxelDraw::AddSection(body, static_cast<int>(section), 0, &viewed); // 0x7540F0
	}
	VoxelDraw::DrawnArea const area = VoxelDraw::Draw(); // 0x754510

	unsigned blitFlags = flags & ~static_cast<unsigned>(BlitterFlags::ZRemap);
	int zAdjust = 0;
	if (Type->Flat) { // +0xAC: +0x2F7
		blitFlags |= static_cast<unsigned>(BlitterFlags::Flat);
		zAdjust = FlatZAdjust; // 0x81AF00
	}
	int const zGradient = Type->Flat ? 0 : 2;
	Point2D const where{location->X + area.Offset.X, location->Y + area.Offset.Y};
	ConvertClass * const convert = ColorScheme::Array.Items[Type->Color]->LightConvert; // 0xB054D4; +0x2D4; +0x30C
	Blitter * const blitter = convert->SelectPlainBlitter(static_cast<BlitterFlags>(blitFlags)); // 0x490B90
	Drawing::DrawSurface(DSurface::Temp, ColorScheme::Array.Items[Type->Color]->LightConvert,
		VoxelDraw::GetSurface(), &area.Rect, &where, bounds, nullptr, blitter, zAdjust, zGradient, brightness, 0,
		0); // 0x887314; 0x753C70; 0x4AF2A0
}
