#include "shell/radialindicator.h"

#include "color/colorstruct.h"
#include "drawing/drawing.h"
#include "game/globals.h"
#include "graphics/surface.h"
#include "library/gamma10.h"
#include "library/library.h"
#include "runtime/fixes.h"
#include "runtime/fpu.h"
#include "runtime/math.h"
#include "tactical/tacticalclass.h"

#include <cmath>

namespace {

// The line intensities (doubles, 0x818CC8 .. 0x818CE0).
double const LineIntensity[4] = {0.05, 0.2, 0.4, 1.0};

// The executable's constants, as doubles.
double const QuarterTurn = 1.5707963267948966;      // 0x7E2820
double const HalfTurn = 3.141592653589793;          // 0x7E44D0
double const ThreeQuarterTurn = 4.71238898038469;   // 0x7E44D8
double const Turn = 6.283185307179586;              // 0x7E3CC0
double const TurnsPerRadian = 0.15915494309189535;  // 0x7E44E0

} // namespace

// gamemd 0x456980 Game::DrawRadialIndicator(bool, bool, const CoordStruct, ColorStruct, float, bool, bool)
// (from the disassembly; the pseudocode loses the x87 and stack values)
void Game::DrawRadialIndicator(bool drawLine, bool adjustColor, CoordStruct coords, ColorStruct color, float radius,
	bool radiusInPixels, bool wholeCells)
{
	double cells = static_cast<double>(radius); // flds
	if (wholeCells) {
		cells = static_cast<double>(FPU::Ftol(cells));
	}
	int width;
	if (radiusInPixels) {
		width = FPU::Ftol(cells);
	} else {
		// (radius + 0.5) / sqrt(2.0) * 60: half a cell's diagonal per cell.
		double const padded = FPU::Chop_Add(cells, 0.5);                          // 0x7E1738
		double const across = FPU::Chop_Divide(padded, Math::sqrt(2.0));          // 0x4CAC40
		width = FPU::Ftol(FPU::Chop_Multiply(across, 60.0));                      // 0x7E1728
	}
	// The view and the Temp surface are used unchecked.
	TacticalClass const * const tactical = TacticalClass::Instance; // 0x887324
	if constexpr (Fixes::Enabled) {
		// FIX RadialNoView: the executable reads through a null TacticalClass or Temp surface (a fault); this draws nothing without them.
		if (tactical == nullptr || DSurface::Temp == nullptr) {
			return;
		}
	}
	if constexpr (Library::Points) {
		// LIBRARY Gamma10 (Ares 1.0p1): nothing drawn without them (a
		// minimized game).
		if (Library::Gamma10::In_Series() && (tactical == nullptr || DSurface::Temp == nullptr)) {
			return;
		}
	}
	Point2D client{};
	tactical->CoordsToClient(&coords, &client); // 0x6D2140; the answer is not used
	Point2D const center{client.X + DSurface::ViewBounds.X, client.Y + DSurface::ViewBounds.Y}; // 0x886FA0
	int const height = width / 2; // cdq; sub; sar: toward zero
	RectangleStruct const box{center.X - width, center.Y - height, width * 2, width};
	RectangleStruct visible;
	Drawing::Intersect(&visible, box, DSurface::ViewBounds, nullptr, nullptr); // 0x421B60
	if (visible.Width <= 0 || visible.Height <= 0) {
		return;
	}

	ColorStruct ring = color;
	if (adjustColor) {
		ColorStruct const black{0, 0, 0};
		AdjustColor(ring, 50, black); // 0x6612C0
	}
	// Packed inline in the original, the same sums as RGB_To_Int on bytes.
	unsigned const packed = Drawing::RGB_To_Int(ring.R, ring.G, ring.B);
	DSurface::Temp->DrawEllipse(center.X, center.Y, width, height, DSurface::ViewBounds, packed);         // slot 8
	DSurface::Temp->DrawEllipse(center.X, center.Y, width - 1, height - 1, DSurface::ViewBounds, packed); // slot 8
	if (!drawLine) {
		return;
	}

	double const across = static_cast<double>(width); // fild, the sizes before the second ellipse
	double const down = static_cast<double>(height);
	for (int i = 0; i < 4; ++i) {
		// The angle (CurrentFrame + i) * 0.005, less its whole turns.
		double const turned = FPU::Chop_Multiply(static_cast<double>(Unsorted::CurrentFrame + i), 0.005); // 0x7E44E8
		int const turns = FPU::Ftol(FPU::Chop_Multiply(turned, TurnsPerRadian));
		double const angle = FPU::Chop_Subtract(turned, FPU::Chop_Multiply(static_cast<double>(turns), Turn));
		Point2D end;
		if (std::fabs(FPU::Chop_Subtract(angle, QuarterTurn)) < 0.001) { // 0x7E3818
			end = Point2D{center.X, center.Y + FPU::Ftol(-down)};
		} else if (std::fabs(FPU::Chop_Subtract(angle, ThreeQuarterTurn)) < 0.001) {
			end = Point2D{center.X, center.Y + FPU::Ftol(down)};
		} else {
			// Where the line y = tan * x meets the ellipse of half sizes
			// width and height.
			double const tangent = Math::tan(angle); // 0x4CAD50
			double const down2 = FPU::Chop_Multiply(down, down);
			double const across2 = FPU::Chop_Multiply(across, across);
			double const sum = FPU::Chop_Add(FPU::Chop_Divide(FPU::Chop_Multiply(tangent, tangent), down2),
				FPU::Chop_Divide(1.0, across2));
			double const x = Math::sqrt(FPU::Chop_Divide(1.0, sum));
			double const y = Math::sqrt(FPU::Chop_Multiply(
				FPU::Chop_Subtract(1.0, FPU::Chop_Divide(FPU::Chop_Multiply(x, x), across2)), down2));
			double const signedX = (angle > QuarterTurn && angle < ThreeQuarterTurn) ? -x : x;
			double const signedY = angle < HalfTurn ? -y : y;
			int const offsetX = FPU::Ftol(signedX);
			int const offsetY = FPU::Ftol(signedY);
			end = Point2D{center.X + offsetX, center.Y + offsetY};
		}
		// The line's ends are given within ViewBounds (the line adds the
		// clip's corner back).
		Point2D const from{center.X - DSurface::ViewBounds.X, center.Y - DSurface::ViewBounds.Y};
		Point2D const to{end.X - DSurface::ViewBounds.X, end.Y - DSurface::ViewBounds.Y};
		DSurface::Temp->DrawSubtractiveLine_AZ(&DSurface::ViewBounds, &from, &to, &color, 0xFFFFFE0Cu, 0xFFFFFE0Cu,
			false, true, true, true, FPU::Chop_To_Float(LineIntensity[i])); // slot 15; fstps
	}
}
