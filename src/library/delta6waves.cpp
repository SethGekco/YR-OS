// Library Delta 6 (Phobos 0.6): "Fixed a rare crash when an IsSonic=true
// wave was drawn near the top edge of the screen" and "Fixed a crash or
// memory corruption when a wave (e.g. IsSonic=true) was drawn while its
// firer was at the same horizontal position as its target"; delta6.h.
//
// The top edge (Ripple_Edge, WaveClass's ripple drawers, 0x75FA90 and
// 0x7602E0): a sonic or magnetron pixel takes its colour from a pixel up
// to three away toward the wave's facing (WaveClass::ColorData). The
// drawers' fast walk keeps three pixels inside the view; the pixel-by-pixel
// walk they take when the rows cross the end of the depth buffer keeps two,
// so on the view's top row a wave facing up reads the row before the
// screen surface's first. From Delta 6 that walk keeps three as well.
//
// Over its target (Upright_Wave, Flat_Run; the shape a traveling wave is
// given every frame, WaveClass::Draw_NonMagnetic and Draw_Magnetic): the
// shape's turn is the arc cosine of dx over the ground distance and each
// corner's height its distance along times the rise over the length; with
// the firer's weapon over the target both are 0 / 0 and every corner's
// coordinates come out as the integer the x87 gives for nothing (-2^31),
// so the shape's rows on the screen run to billions. From Delta 6 such a
// wave is not turned (angle 0) and its corners lie at its start's height.
// Modelled: the shape is then the kind's corners around the start, with its
// two middle points (the start's and the end's) where gamemd puts them; the
// cells it hurts (FindCells) follow those corners.
//
// The rows (Span_Limit, Span_Full; ConvexPolygonSpans, 0x63F080, and its
// ScanPolygonEdge, 0x63F2E0): the rows are allocated for the shape's
// height plus 200, and each edge going down writes its rows one after the
// other; an outline that goes down, up and down again on one side (a wave
// whose firer is nearly over its target: its corners' heights then reach
// thousands) writes more than that, past the allocation. From Delta 6 an
// edge stops at the allocation's end (rows it does not reach keep what they
// held; they are drawn only inside the view).

#include "library/delta6.h"

#include "wave/wavepolygon.h"

#include <cstddef>

namespace Library {
namespace Delta6 {

namespace {

PolygonSpan const * spanEnd = nullptr;

} // namespace

int Ripple_Edge()
{
	return In_Series() ? 3 : 2;
}

bool Upright_Wave(double distance)
{
	return In_Series() && distance == 0.0;
}

bool Flat_Run(int run)
{
	return In_Series() && run == 0;
}

void Span_Limit(PolygonSpan const * spans, int length)
{
	if (!In_Series() || spans == nullptr) {
		spanEnd = nullptr;
		return;
	}
	// The allocation's own size, as operator new was asked for it (wrapping
	// in a 32-bit size_t as gamemd's does).
	std::size_t const bytes = static_cast<std::size_t>(length) * 8 + 0x640;
	spanEnd = spans + bytes / sizeof(PolygonSpan);
}

bool Span_Full(PolygonSpan const * span)
{
	return spanEnd != nullptr && span >= spanEnd;
}

} // namespace Delta6
} // namespace Library
