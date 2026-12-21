// The wave drawers' convex polygon fill (wave 13b, upper range): the rows
// a polygon covers (the top and bottom points, the flat or pointed top,
// the left edge by X or by the turn of the edges, the right edge a column
// in, the storage made for the rows plus 200) and one edge's columns
// (upright, diagonal, steep and shallow, either way, the first row
// skipped). Expected values by hand from the disassembly (the integer
// line walk worked through row by row in the comments).
// VERIFIES 0x63F080
// VERIFIES 0x63F2E0
#include "wave/wavepolygon.h"

#include "library/delta6.h"
#include "library/library.h"

#include <cstdio>
#include <new>
#include <vector>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

struct Row
{
	int Start;
	int End;
};

// The rows of `points` filled into fresh storage.
bool Fill(std::vector<Point2D> points, int yStart, std::vector<Row> const & rows)
{
	PolygonPointList polygon;
	polygon.Count = static_cast<int>(points.size());
	polygon.Points = points.data();
	PolygonSpanList spans;
	ConvexPolygonSpans(&polygon, &spans);
	bool same = spans.Length == static_cast<int>(rows.size()) && spans.YStart == yStart && spans.Spans != nullptr;
	for (std::size_t i = 0; same && i < rows.size(); ++i) {
		same = spans.Spans[i].XStart == rows[i].Start && spans.Spans[i].XEnd == rows[i].End;
	}
	::operator delete(spans.Spans);
	return same;
}

void TestEdges()
{
	PolygonSpan rows[8] = {};
	PolygonSpan * edge = rows;
	// Upright, 3 rows, XEnd.
	ScanPolygonEdge(5, 0, 5, 3, 0, 0, &edge);
	Check("upright: three rows of XEnd", edge == rows + 3 && rows[0].XEnd == 5 && rows[2].XEnd == 5
		&& rows[0].XStart == 0 && rows[3].XEnd == 0);
	// Diagonal to the left with the first row skipped: 4, 3.
	edge = rows;
	ScanPolygonEdge(5, 0, 2, 3, 1, 1, &edge);
	Check("diagonal, first skipped", edge == rows + 2 && rows[0].XStart == 4 && rows[1].XStart == 3);
	// Steep to the right, (1, 0) to (3, 4), first skipped: error 0 + 2 >
	// 0 steps to 2 (error -2); rows: 2 (0), 2 (2 > 0: 3, -2), 3.
	edge = rows;
	ScanPolygonEdge(1, 0, 3, 4, 0, 1, &edge);
	Check("steep right", edge == rows + 3 && rows[0].XEnd == 2 && rows[1].XEnd == 2 && rows[2].XEnd == 3);
	// Shallow to the left, (5, 0) to (0, 3), first skipped: whole -1,
	// part 2, error 1 - 3 + 2 = 0 at x 4; rows: 4 (2 > 0: x 2, -1), 2.
	edge = rows;
	ScanPolygonEdge(5, 0, 0, 3, 1, 1, &edge);
	Check("shallow left", edge == rows + 2 && rows[0].XStart == 4 && rows[1].XStart == 2);
	// No height: nothing, the pointer left alone.
	edge = rows + 1;
	rows[1].XStart = 77;
	ScanPolygonEdge(0, 3, 9, 3, 1, 0, &edge);
	ScanPolygonEdge(0, 3, 9, 1, 1, 0, &edge);
	Check("no height: nothing", edge == rows + 1 && rows[1].XStart == 77);
	// Skipping the only row: the pointer stays.
	ScanPolygonEdge(0, 0, 4, 1, 1, 1, &edge);
	Check("one row skipped: nothing", edge == rows + 1 && rows[1].XStart == 77);
}

void TestPolygons()
{
	// A rectangle, flat top: rows 0..2 from x 0 to 3 (bottom and right
	// left out), either way round.
	Check("rectangle clockwise", Fill({{0, 0}, {4, 0}, {4, 3}, {0, 3}}, 0, {{0, 3}, {0, 3}, {0, 3}}));
	Check("rectangle the other way", Fill({{0, 0}, {0, 3}, {4, 3}, {4, 0}}, 0, {{0, 3}, {0, 3}, {0, 3}}));
	// A pointed top: from row 1. Left (2, 0)-(0, 4): 2, 1, 1; right (1,
	// 0)-(3, 4): 2, 2, 3.
	Check("triangle", Fill({{2, 0}, {4, 4}, {0, 4}}, 1, {{2, 2}, {1, 2}, {1, 3}}));
	// The same triangle the other way round: the turn swaps the ends.
	Check("triangle the other way", Fill({{2, 0}, {0, 4}, {4, 4}}, 1, {{2, 2}, {1, 2}, {1, 3}}));
	// A parallelogram with shallow sides: 0..5, 2..7.
	Check("parallelogram", Fill({{0, 0}, {6, 0}, {10, 2}, {4, 2}}, 0, {{0, 5}, {2, 7}}));
	// Shallow left side with a remainder: rows 1 and 2, 4..5 and 2..5.
	Check("shallow triangle", Fill({{5, 0}, {6, 3}, {0, 3}}, 1, {{4, 5}, {2, 5}}));
	// The top found anywhere in the list.
	Check("top in the middle", Fill({{4, 3}, {0, 3}, {0, 0}, {4, 0}}, 0, {{0, 3}, {0, 3}, {0, 3}}));

	// Nothing: no points, one point, no height; a pointed polygon one row
	// high has no rows (Length 0, no storage made).
	PolygonSpanList spans;
	spans.Length = 9;
	PolygonPointList polygon;
	ConvexPolygonSpans(&polygon, &spans);
	Point2D one[1] = {{3, 3}};
	polygon.Count = 1;
	polygon.Points = one;
	ConvexPolygonSpans(&polygon, &spans);
	Point2D flat[3] = {{0, 2}, {5, 2}, {9, 2}};
	polygon.Count = 3;
	polygon.Points = flat;
	ConvexPolygonSpans(&polygon, &spans);
	Check("empty, single, flat: untouched", spans.Length == 9 && spans.Spans == nullptr);
	Point2D thin[3] = {{2, 0}, {4, 1}, {0, 1}};
	polygon.Points = thin;
	ConvexPolygonSpans(&polygon, &spans);
	Check("one row high, pointed: no rows", spans.Length == 0 && spans.Spans == nullptr);

	// Storage handed in is used as it is.
	PolygonSpan own[4] = {};
	spans.Spans = own;
	Point2D square[4] = {{0, 0}, {2, 0}, {2, 2}, {0, 2}};
	polygon.Count = 4;
	polygon.Points = square;
	ConvexPolygonSpans(&polygon, &spans);
	Check("own storage", spans.Spans == own && spans.Length == 2 && own[0].XStart == 0 && own[0].XEnd == 1
		&& own[1].XEnd == 1);
}

// LIBRARY Delta6 (Phobos 0.6): an edge stops at the end of the rows
// allocated (the shape's height plus 200).
void TestDelta6Limit()
{
	// One edge, 300 rows, into storage the size gamemd's allocation for a
	// height of 1 (201 rows) followed by more.
	std::vector<PolygonSpan> rows(400, PolygonSpan{77, 77});
	PolygonSpan * edge = rows.data();
	Library::Delta6::Span_Limit(rows.data(), 1);
	ScanPolygonEdge(5, 0, 5, 300, 1, 0, &edge);
	Check("limit: before Delta 6 all 300 rows", edge == rows.data() + 300 && rows[299].XStart == 5);
	rows.assign(400, PolygonSpan{77, 77});
	Library::Select(Library::Id::Delta6);
	Library::Delta6::Span_Limit(rows.data(), 1);
	edge = rows.data();
	ScanPolygonEdge(5, 0, 5, 300, 1, 0, &edge);
	Check("delta6 limit: stops at row 201", edge == rows.data() + 201 && rows[200].XStart == 5 && rows[201].XStart == 77);
	// The other walks stop there too.
	edge = rows.data() + 199;
	ScanPolygonEdge(0, 0, 10, 10, 0, 0, &edge);
	Check("delta6 limit: a diagonal stops too", edge == rows.data() + 201 && rows[201].XEnd == 77);
	edge = rows.data() + 199;
	ScanPolygonEdge(0, 0, 3, 10, 0, 0, &edge);
	Check("delta6 limit: a steep edge stops too", edge == rows.data() + 201);
	edge = rows.data() + 199;
	ScanPolygonEdge(0, 0, 30, 10, 0, 0, &edge);
	Check("delta6 limit: a shallow edge stops too", edge == rows.data() + 201 && rows[201].XEnd == 77);
	Library::Delta6::Span_Limit(nullptr, 0);
	Check("delta6 limit: cleared", !Library::Delta6::Span_Full(rows.data() + 300));

	// An outline down, up and down again on its left: 999 + 1,005 rows
	// written on that side into storage for 1,009 + 200 (gamemd writes past
	// it). The polygon's rows end at the bottom; the limit is cleared after.
	Point2D notched[5] = {{0, 0}, {0, 1000}, {2, 5}, {2, 1010}, {10, 500}};
	PolygonPointList polygon;
	polygon.Count = 5;
	polygon.Points = notched;
	PolygonSpanList spans;
	ConvexPolygonSpans(&polygon, &spans);
	Check("delta6 notched: its rows", spans.Length == 1009 && spans.YStart == 1 && spans.Spans != nullptr);
	Check("delta6 notched: the limit cleared after", !Library::Delta6::Span_Full(spans.Spans + 5000));
	::operator delete(spans.Spans);
	Library::Clear();
}

} // namespace

int main()
{
	TestEdges();
	TestPolygons();
	TestDelta6Limit();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
