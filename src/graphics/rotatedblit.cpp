// RotatedBlit (wave 26, w26c18): a picture drawn turned and scaled onto an
// 8-bit surface. Nothing in the executable calls it.
#include "graphics/rotatedblit.h"

#include "core/basicstructures.h"
#include "graphics/surface.h"
#include "runtime/fixes.h"

namespace {

// The executable's 32-bit products (imul): wrapped, never undefined.
int Mul(int left, int right)
{
	return static_cast<int>(static_cast<unsigned>(left) * static_cast<unsigned>(right));
}

} // namespace

int const RotatedBlit::Sine[256] = { // 0x84026C
	0, 6, 12, 18, 25, 31, 37, 43, 49, 56, 62, 68, 74, 80, 86, 92,
	97, 103, 109, 115, 120, 126, 131, 136, 142, 147, 152, 157, 162, 167, 171, 176,
	180, 185, 189, 193, 197, 201, 205, 209, 212, 216, 219, 222, 225, 228, 231, 233,
	236, 238, 240, 243, 244, 246, 248, 249, 251, 252, 253, 254, 254, 255, 255, 255,
	255, 255, 255, 255, 254, 254, 253, 252, 251, 249, 248, 246, 245, 243, 241, 238,
	236, 234, 231, 228, 225, 222, 219, 216, 213, 209, 205, 201, 198, 194, 189, 185,
	181, 176, 172, 167, 162, 157, 152, 147, 142, 137, 131, 126, 120, 115, 109, 104,
	98, 92, 86, 80, 74, 68, 62, 56, 50, 44, 37, 31, 25, 19, 12, 6,
	0, -5, -12, -18, -24, -30, -37, -43, -49, -55, -61, -67, -73, -79, -85, -91,
	-97, -103, -109, -114, -120, -125, -131, -136, -141, -147, -152, -157, -162, -166, -171, -176,
	-180, -185, -189, -193, -197, -201, -205, -208, -212, -215, -219, -222, -225, -228, -231, -233,
	-236, -238, -240, -242, -244, -246, -248, -249, -250, -252, -253, -254, -254, -255, -255, -255,
	-255, -255, -255, -255, -254, -254, -253, -252, -251, -249, -248, -246, -245, -243, -241, -239,
	-236, -234, -231, -228, -226, -223, -219, -216, -213, -209, -206, -202, -198, -194, -190, -185,
	-181, -177, -172, -167, -162, -158, -153, -148, -142, -137, -132, -126, -121, -115, -110, -104,
	-98, -92, -86, -81, -75, -69, -62, -56, -50, -44, -38, -32, -25, -19, -13, -7,
};

int const RotatedBlit::Cosine[256] = { // 0x84066C
	256, 255, 255, 255, 254, 254, 253, 252, 251, 249, 248, 246, 244, 243, 241, 238,
	236, 234, 231, 228, 225, 222, 219, 216, 212, 209, 205, 201, 197, 193, 189, 185,
	181, 176, 171, 167, 162, 157, 152, 147, 142, 137, 131, 126, 120, 115, 109, 103,
	98, 92, 86, 80, 74, 68, 62, 56, 50, 43, 37, 31, 25, 19, 12, 6,
	0, -6, -12, -18, -24, -31, -37, -43, -49, -55, -61, -68, -74, -80, -86, -91,
	-97, -103, -109, -114, -120, -125, -131, -136, -141, -147, -152, -157, -162, -166, -171, -176,
	-180, -185, -189, -193, -197, -201, -205, -209, -212, -216, -219, -222, -225, -228, -231, -233,
	-236, -238, -240, -242, -244, -246, -248, -249, -251, -252, -253, -254, -254, -255, -255, -255,
	-255, -255, -255, -255, -254, -254, -253, -252, -251, -249, -248, -246, -245, -243, -241, -239,
	-236, -234, -231, -228, -225, -222, -219, -216, -213, -209, -205, -202, -198, -194, -190, -185,
	-181, -176, -172, -167, -162, -157, -152, -147, -142, -137, -132, -126, -121, -115, -109, -104,
	-98, -92, -86, -80, -74, -68, -62, -56, -50, -44, -38, -31, -25, -19, -13, -6,
	0, 5, 11, 18, 24, 30, 36, 43, 49, 55, 61, 67, 73, 79, 85, 91,
	97, 103, 108, 114, 120, 125, 131, 136, 141, 146, 151, 156, 161, 166, 171, 176,
	180, 184, 189, 193, 197, 201, 205, 208, 212, 215, 219, 222, 225, 228, 231, 233,
	236, 238, 240, 242, 244, 246, 248, 249, 250, 252, 253, 253, 254, 255, 255, 255,
};

// gamemd 0x6B8F00 RotatedBlit::Draw(Surface *, RotatedBlit::Image const *, Point2D const *, int, int) (?)
void RotatedBlit::Draw(Surface * surface, Image const * image, Point2D const * center, int scale, int angle)
{
	unsigned char * const bits = static_cast<unsigned char *>(surface->Lock(0, 0)); // slot 23, not checked
	int const sine = Sine[angle & 0xFF];
	int const cosine = Cosine[angle & 0xFF];
	// Half the scaled size, then the corners: each product shifted right
	// by 8 (sar), the sums by 8 again.
	int const halfWidth = Mul(image->Width, scale) >> 1;
	int const halfHeight = Mul(image->Height, scale) >> 1;
	int const a = Mul(halfHeight, cosine) >> 8;
	int const b = Mul(halfWidth, sine) >> 8;
	int const c = -Mul(halfHeight, sine) >> 8;
	int const d = Mul(halfWidth, cosine) >> 8;
	int const e = -Mul(halfHeight, cosine) >> 8;
	int const f = Mul(halfHeight, sine) >> 8;
	int const x0 = ((a - b) >> 8) + center->X;
	int const y0 = ((c - d) >> 8) + center->Y;
	int const x1 = ((a + b) >> 8) + center->X;
	int const y1 = ((c + d) >> 8) + center->Y;
	int const x2 = ((e - b) >> 8) + center->X;
	int const y2 = ((f - d) >> 8) + center->Y;

	// The first edge (x0, y0) to (x1, y1) and the second (x0, y0) to
	// (x2, y2): their sides and the steps along the surface for each, the
	// pitch asked again for each one turned negative.
	int dx1 = x1 - x0;
	int dy1 = y1 - y0;
	int step1x = 1;
	int step1y = surface->GetPitch(); // slot 29
	int dx2 = x2 - x0;
	int dy2 = y2 - y0;
	int step2x = 1;
	int step2y = surface->GetPitch();
	if (dy1 < 0) {
		dy1 = -dy1;
		step1y = -surface->GetPitch();
	}
	if (dx1 < 0) {
		dx1 = -dx1;
		step1x = -1;
	}
	if (dy2 < 0) {
		dy2 = -dy2;
		step2y = -surface->GetPitch();
	}
	if (dx2 < 0) {
		dx2 = -dx2;
		step2x = -1;
	}
	int offset = Mul(surface->GetPitch(), y0) + x0;

	// FIX RotatedBlitBound: the executable writes along the pitch
	// unchecked, before or past the surface for a picture that does not
	// fit (only a row that starts before the first byte stops the walk)
	// and through null when the lock fails; this writes only the pixels
	// inside the surface's pitch times its height (slots 29 and 32,
	// asked once).
	int limit = 0;
	if constexpr (Fixes::Enabled) {
		limit = surface->GetPitch() * surface->GetHeight();
	}
	auto const put = [&](int at, unsigned char pixel) {
		if constexpr (Fixes::Enabled) {
			if (bits == nullptr || at < 0 || at >= limit) {
				return;
			}
		}
		bits[at] = pixel;
	};

	int source = 0;      // the picture's pixel
	int columnError = 0; // the picture's columns against the drawn side
	int rowError = 0;    // the picture's rows against the second edge
	int error1 = 0;      // the first edge's shorter side
	int error2 = 0;      // the second edge's shorter side
	if (offset >= 0) {
		if (dx1 > dy1) {
			// Across first: dx1 pixels a row, a row for each of dy2.
			for (int row = 0; row < dy2; ++row) {
				if (offset < 0) {
					break;
				}
				int at = offset;
				for (int n = dx1; n > 0; --n) {
					unsigned char const pixel = image->Pixels[source];
					if (pixel != 0) {
						put(at, pixel);
					}
					columnError += image->Width;
					while (columnError > dx1) {
						columnError -= dx1;
						++source;
					}
					at += step1x;
					error1 += dy1;
					if (error1 > dx1) {
						// The step down: the pixel again where it lands.
						if (pixel != 0) {
							put(at, pixel);
						}
						error1 -= dx1;
						at += step1y;
					}
				}
				source += 1 - image->Width;
				columnError = 0;
				rowError += image->Height;
				while (rowError > dy2) {
					rowError -= dy2;
					source += image->Width;
				}
				offset += step2y;
				error2 += dx2;
				error1 = 0;
				if (error2 > dy2) {
					error2 -= dy2;
					offset += step2x;
				}
			}
		} else {
			// Down first: dy1 pixels a row, a row for each of dx2.
			for (int row = 0; row < dx2; ++row) {
				if (offset < 0) {
					break;
				}
				int at = offset;
				for (int n = dy1; n > 0; --n) {
					unsigned char const pixel = image->Pixels[source];
					if (pixel != 0) {
						put(at, pixel);
					}
					columnError += image->Width;
					while (columnError > dy1) {
						columnError -= dy1;
						++source;
					}
					at += step1y;
					error1 += dx1;
					if (error1 > dy1) {
						if (pixel != 0) {
							put(at, pixel);
						}
						error1 -= dy1;
						at += step1x;
					}
				}
				source += 1 - image->Width;
				columnError = 0;
				rowError += image->Height;
				while (rowError > dx2) {
					rowError -= dx2;
					source += image->Width;
				}
				offset += step2x;
				error2 += dy2;
				error1 = 0;
				if (error2 > dx2) {
					error2 -= dx2;
					offset += step2y;
				}
			}
		}
	}
	surface->Unlock(); // slot 24
}
