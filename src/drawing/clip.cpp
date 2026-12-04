#include "drawing/clip.h"

#include "drawing/drawing.h"

// gamemd 0x7BBE20 Drawing::BlitClip(RectangleStruct & src, RectangleStruct const & srcBounds, RectangleStruct & dest, RectangleStruct const & destBounds)
bool Drawing::BlitClip(RectangleStruct & src, RectangleStruct const & srcBounds,
	RectangleStruct & dest, RectangleStruct const & destBounds)
{
	if (src.Width == dest.Width && src.Height == dest.Height) {
		if (src.X < 0) {
			dest.X -= src.X;
			dest.Width += src.X;
			int x = src.X;
			src.X = 0;
			src.Width += x;
		}
		if (src.Y < 0) {
			dest.Y -= src.Y;
			dest.Height += src.Y;
			int y = src.Y;
			src.Y = 0;
			src.Height += y;
		}
		// Quirk: the source bounds' X and Y are ignored; only their size
		// clips.
		int over = src.X - srcBounds.Width + src.Width;
		if (over > 0) {
			dest.Width -= over;
			src.Width -= over;
		}
		over = src.Height - srcBounds.Height + src.Y;
		if (over > 0) {
			dest.Height -= over;
			src.Height -= over;
		}
		if (dest.X < 0) {
			src.X -= dest.X;
			dest.Width += dest.X;
			src.Width += dest.X;
			dest.X = 0;
		}
		if (dest.Y < 0) {
			src.Y -= dest.Y;
			dest.Height += dest.Y;
			src.Height += dest.Y;
			dest.Y = 0;
		}
		over = dest.Width - destBounds.Width + dest.X;
		if (over > 0) {
			dest.Width -= over;
			src.Width -= over;
		}
		over = dest.Y - destBounds.Height + dest.Height;
		if (over > 0) {
			dest.Height -= over;
			src.Height -= over;
		}
	} else {
		RectangleStruct clipped;
		Drawing::Intersect(&clipped, src, srcBounds, nullptr, nullptr);
		src = clipped;
		Drawing::Intersect(&clipped, dest, destBounds, nullptr, nullptr);
		dest = clipped;
	}
	return src.Width > 0 && src.Height > 0 && dest.Width > 0 && dest.Height > 0;
}

namespace {

// The region code of a point: 1 left of the bounds, 2 at or right of the
// right edge, 4 at or below the bottom edge, 8 above the top.
unsigned OutCode(double x, double y, double left, double top, double right, double bottom)
{
	unsigned code = 0;
	if (x < right) {
		if (x < left) {
			code = 1;
		}
	} else {
		code = 2;
	}
	if (y < bottom) {
		if (y < top) {
			code |= 8;
		}
	} else {
		code |= 4;
	}
	return code;
}

} // namespace

// gamemd 0x7BC2B0 Line_In_Bounds(Point2D * start, Point2D * end, RectangleStruct const * bounds)
// Float policy: the original does this in x87 double arithmetic; the slopes
// of a vertical or horizontal line divide by zero and give infinities the
// game carries along (an infinite coordinate truncates to INT_MIN there).
// Quirk: a line through an exclusive corner exactly (for example through
// (right, top)) alternates between the top clip, which lands on x = right,
// and the right clip, which lands on y = top - 1, forever. Kept.
bool Line_In_Bounds(Point2D * start, Point2D * end, RectangleStruct const * bounds)
{
	double const left = bounds->X;
	int const rightEdge = bounds->Width + bounds->X;
	double const top = bounds->Y;
	double x0 = start->X;
	double y0 = start->Y;
	double x1 = end->X;
	double y1 = end->Y;
	// Both slopes are computed up front, whichever is needed.
	double const dxdy = (x1 - x0) / (y1 - y0);
	double const dydx = (y1 - y0) / (x1 - x0);
	double const right = rightEdge;
	int const bottomEdge = bounds->Height + bounds->Y;
	double const bottom = bottomEdge;

	unsigned startCode = OutCode(x0, y0, left, top, right, bottom);
	unsigned endCode = OutCode(x1, y1, left, top, right, bottom);

	for (;;) {
		if (startCode == 0 && endCode == 0) {
			start->X = static_cast<int>(x0);
			start->Y = static_cast<int>(y0);
			end->X = static_cast<int>(x1);
			end->Y = static_cast<int>(y1);
			return true;
		}
		if ((startCode & endCode) != 0) {
			return false;
		}
		unsigned const code = startCode != 0 ? startCode : endCode;
		double nx;
		double ny;
		if ((code & 8) != 0) {
			ny = top;
			nx = (top - y0) * dxdy + x0;
		} else if ((code & 4) != 0) {
			ny = bottomEdge - 1;
			nx = (ny - y0) * dxdy + x0;
		} else if ((code & 2) != 0) {
			nx = rightEdge - 1;
			ny = (nx - x0) * dydx + y0;
		} else {
			// code & 1
			ny = (left - x0) * dydx + y0;
			nx = left;
		}
		// The new point is always projected from the current start point;
		// it lies on the same line, so this works for the end point too.
		if (code == startCode) {
			x0 = nx;
			y0 = ny;
			startCode = OutCode(x0, y0, left, top, right, bottom);
		} else {
			x1 = nx;
			y1 = ny;
			endCode = OutCode(x1, y1, left, top, right, bottom);
		}
	}
}

// gamemd 0x7BC580 Clip_Code(RectangleStruct const *, double, double) (?)
// Float policy: the edges are loaded as integers (fild) and compared in
// double precision; a NaN coordinate counts as at or past the far edge.
unsigned Clip_Code(RectangleStruct const * bounds, double x, double y)
{
	unsigned code = 0;
	int const rightEdge = bounds->X + bounds->Width; // +0x00, +0x08
	if (x < static_cast<double>(rightEdge)) {
		if (x < static_cast<double>(bounds->X)) {
			code = 1;
		}
	} else {
		code = 2;
	}
	int const bottomEdge = bounds->Y + bounds->Height; // +0x04, +0x0C
	if (!(y < static_cast<double>(bottomEdge))) {
		return code | 4;
	}
	if (y < static_cast<double>(bounds->Y)) {
		code |= 8;
	}
	return code;
}
