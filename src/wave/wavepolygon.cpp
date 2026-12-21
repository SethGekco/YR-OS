#include "wave/wavepolygon.h"

#include "library/delta6.h"
#include "library/library.h"

#include <new>

namespace {

// The row's column goes to XStart for `setStart` 1, XEnd otherwise.
void Put(PolygonSpan * span, int setStart, int x)
{
	if (setStart == 1) {
		span->XStart = x;
	} else {
		span->XEnd = x;
	}
}

// The products of the edge test as the 32-bit imul gives them.
int Product(int a, int b)
{
	return static_cast<int>(static_cast<unsigned>(a) * static_cast<unsigned>(b));
}

} // namespace

// gamemd 0x63F2E0 ScanPolygonEdge(int, int, int, int, int, int, PolygonSpan **) (?)
void ScanPolygonEdge(int x1, int y1, int x2, int y2, int setStart, int skipFirst, PolygonSpan ** edge)
{
	PolygonSpan * span = *edge;
	int const deltaX = x2 - x1;
	int const step = deltaX > 0 ? 1 : -1;
	int const height = y2 - y1;
	if (height <= 0) {
		return;
	}
	int const width = deltaX < 0 ? -deltaX : deltaX;
	int x = x1;
	if (width == 0) {
		// Upright: the same column all the way.
		for (int rows = height - skipFirst; rows > 0; --rows) {
		if constexpr (Library::Points) {
			// LIBRARY Delta6 (Phobos 0.6): not past the rows allocated.
			if (Library::Delta6::Span_Full(span)) {
				break;
			}
		}
			Put(span, setStart, x);
			++span;
		}
	} else if (width == height) {
		// Diagonal: a column a row.
		if (skipFirst != 0) {
			x += step;
		}
		for (int rows = height - skipFirst; rows > 0; --rows) {
		if constexpr (Library::Points) {
			// LIBRARY Delta6 (Phobos 0.6): not past the rows allocated.
			if (Library::Delta6::Span_Full(span)) {
				break;
			}
		}
			Put(span, setStart, x);
			x += step;
			++span;
		}
	} else if (height > width) {
		// Steep: a column now and then.
		int error = deltaX >= 0 ? 0 : 1 - height;
		if (skipFirst != 0) {
			error += width;
			if (error > 0) {
				x += step;
				error -= height;
			}
		}
		for (int rows = height - skipFirst; rows > 0; --rows) {
		if constexpr (Library::Points) {
			// LIBRARY Delta6 (Phobos 0.6): not past the rows allocated.
			if (Library::Delta6::Span_Full(span)) {
				break;
			}
		}
			Put(span, setStart, x);
			error += width;
			if (error > 0) {
				x += step;
				error -= height;
			}
			++span;
		}
	} else {
		// Shallow: several columns a row, one more now and then.
		int const whole = (width / height) * step;
		int const part = width % height;
		int error = deltaX >= 0 ? 0 : 1 - height;
		if (skipFirst != 0) {
			error += part;
			x += whole;
			if (error > 0) {
				x += step;
				error -= height;
			}
		}
		for (int rows = height - skipFirst; rows > 0; --rows) {
		if constexpr (Library::Points) {
			// LIBRARY Delta6 (Phobos 0.6): not past the rows allocated.
			if (Library::Delta6::Span_Full(span)) {
				break;
			}
		}
			Put(span, setStart, x);
			error += part;
			x += whole;
			if (error > 0) {
				x += step;
				error -= height;
			}
			++span;
		}
	}
	*edge = span;
}

// gamemd 0x63F080 ConvexPolygonSpans(PolygonPointList const *, PolygonSpanList *) (?)
void ConvexPolygonSpans(PolygonPointList const * polygon, PolygonSpanList * spans)
{
	int const count = polygon->Count;
	Point2D const * const points = polygon->Points;
	if (count == 0) {
		return;
	}
	int minIndex = 0;
	int maxIndex = 0;
	int minY = points[0].Y;
	int maxY = points[0].Y;
	if (count <= 1) {
		return;
	}
	for (int i = 1; i < count; ++i) {
		int const y = points[i].Y;
		if (y < minY) {
			minIndex = i;
			minY = y;
		} else if (y > maxY) {
			maxIndex = i;
			maxY = y;
		}
	}
	if (minY == maxY) {
		return;
	}

	// The two ends of the run of points at the top's height.
	int right = minIndex;
	do {
		right = (right + 1) % count;
	} while (points[right].Y == minY);
	right = (count - 1 + right) % count;
	int left = minIndex;
	do {
		left = (count - 1 + left) % count;
	} while (points[left].Y == minY);
	left = (left + 1) % count;

	int leftDirection = -1;
	int const flatTop = points[left].X != points[right].X ? 1 : 0;
	if (flatTop == 1) {
		if (points[left].X > points[right].X) {
			int const other = left;
			left = right;
			right = other;
			leftDirection = 1;
		}
	} else {
		int const next = (right + 1) % count;
		int const previous = (count - 1 + left) % count;
		int const turn = Product(points[previous].Y - points[left].Y, points[next].X - points[left].X)
			- Product(points[next].Y - points[left].Y, points[previous].X - points[left].X);
		if (turn < 0) {
			int const other = left;
			left = right;
			right = other;
			leftDirection = 1;
		}
	}

	int const length = flatTop - minY + maxY - 1;
	spans->Length = length;
	if (length <= 0) {
		return;
	}
	spans->YStart = minY + 1 - flatTop;
	if (spans->Spans == nullptr) {
		void * const block = ::operator new(static_cast<std::size_t>(length) * 8 + 0x640, std::nothrow); // 0x7C8E17
		spans->Spans = static_cast<PolygonSpan *>(block);
		if constexpr (Library::Points) {
			// LIBRARY Delta6 (Phobos 0.6): the edges stop at its end.
			Library::Delta6::Span_Limit(spans->Spans, length);
		}
	}
	if (spans->Spans == nullptr) {
		spans->Length = 0;
		return;
	}

	int const skip = flatTop == 0 ? 1 : 0;
	PolygonSpan * edge = spans->Spans;
	int skipFirst = skip;
	int current = left;
	int next = 0;
	do {
		next = leftDirection > 0 ? (current + 1) % polygon->Count : (current - 1 + polygon->Count) % polygon->Count;
		ScanPolygonEdge(points[current].X, points[current].Y, points[next].X, points[next].Y, 1, skipFirst, &edge);
		skipFirst = 0;
		current = next;
	} while (current != maxIndex);

	// The right edge one column in.
	edge = spans->Spans;
	skipFirst = skip;
	int const rightDirection = -leftDirection;
	current = right;
	do {
		next = rightDirection > 0 ? (current + 1) % polygon->Count : (current - 1 + polygon->Count) % polygon->Count;
		ScanPolygonEdge(points[current].X - 1, points[current].Y, points[next].X - 1, points[next].Y, 0, skipFirst, &edge);
		skipFirst = 0;
		current = next;
	} while (current != maxIndex);
	if constexpr (Library::Points) {
		Library::Delta6::Span_Limit(nullptr, 0);
	}
}
