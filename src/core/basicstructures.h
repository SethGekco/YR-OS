#pragma once

// Plain data types the game passes everywhere. Names follow the modding
// community's header set (YRpp); layouts are the executable's. The
// constructors the executable has as functions carry markers; the others are
// inlined there and exist so brace-initialization keeps working.

template <typename T>
struct Vector2D
{
	Vector2D() = default;

	// The CellStruct instantiation is the one the executable has as a
	// function; Point2D's is inlined at every use.
	// gamemd 0x42D470 CellStruct::CellStruct(short, short)
	Vector2D(T x, T y) : X(x), Y(y) {}

	T X;
	T Y;
};

template <typename T>
struct Vector3D
{
	Vector3D() = default;

	// Three copies of the Vector3D<int> constructor exist in the executable
	// (one per translation unit that used it); all store the three words.
	// gamemd 0x41C230 Vector3D<int>::Vector3D(int, int, int)
	// gamemd 0x437090 Vector3D<int>::Vector3D(int, int, int)
	// gamemd 0x43A0B0 Vector3D<int>::Vector3D(int, int, int)
	Vector3D(T x, T y, T z) : X(x), Y(y), Z(z) {}

	T X;
	T Y;
	T Z;
};

// A map cell, 4 bytes.
using CellStruct = Vector2D<short>;

// A pixel position, 8 bytes.
using Point2D = Vector2D<int>;

struct RectangleStruct
{
	RectangleStruct() = default;

	// Inlined in the executable mostly; keeps {x, y, width, height}
	// initialization. Two out-of-line copies store the four ints in order
	// (Ghidra's library match names them CRect::CRect).
	// gamemd 0x42E410 RectangleStruct::RectangleStruct(int, int, int, int)
	// gamemd 0x54A120 RectangleStruct::RectangleStruct(int, int, int, int)
	RectangleStruct(int x, int y, int width, int height) : X(x), Y(y), Width(width), Height(height) {}

	// A rectangle of the given size at `position`.
	RectangleStruct(Point2D const & position, int width, int height);

	// (?) X and Y as a point. Named by behavior: the executable returns the
	// first eight bytes of the rectangle through a hidden result pointer
	// wherever the drawing code offsets a rectangle by the tactical position.
	Point2D TopLeft() const;

	int X;
	int Y;
	int Width;
	int Height;
};

// The game's wide character is 16 bits (its strings are UTF-16); wchar_t is
// 32 bits on Linux, so the conversion uses char16_t for it.
using WideChar = char16_t;

// A COM class id, laid out as the platform's GUID (the executable stores it
// as four dwords).
struct ClassID
{
	unsigned int Data1;      // +0x00
	unsigned short Data2;    // +0x04
	unsigned short Data3;    // +0x06
	unsigned char Data4[8];  // +0x08
};
static_assert(sizeof(ClassID) == 0x10);

// The CoordStruct, Point2D and RectangleStruct operators the executable
// has as member functions; free functions here like the CellStruct ones in
// runtime/structures.h.
bool operator==(Vector3D<int> const & left, Vector3D<int> const & right); // CoordStruct

// (?) The cell a position in leptons lies in: X and Y divided by 256,
// rounding toward zero, as 16-bit words. Named after YRpp's
// CellClass::Coord2Cell helper; the executable has it as a member function
// of the coordinate.
CellStruct Coord2Cell(Vector3D<int> const & coords);

// Point2D's comparison is inlined at every use in the executable (no
// function of its own).
inline bool operator==(Point2D const & left, Point2D const & right)
{
	return left.X == right.X && left.Y == right.Y;
}
RectangleStruct operator-(RectangleStruct const & rectangle, Point2D const & offset);

// The sum of two points, component by component (the blitters add a
// rectangle's corner to its clip rectangle's with it).
Point2D operator+(Point2D const & left, Point2D const & right);

// The difference of two coordinates, component by component (a building's
// light and an infantry's offsets are measured with it).
Vector3D<int> operator-(Vector3D<int> const & left, Vector3D<int> const & right);

// The sum of two coordinates, component by component (the chronosphere's
// animation is placed with it).
Vector3D<int> operator+(Vector3D<int> const & left, Vector3D<int> const & right);

// A coordinate divided by a number, component by component, toward zero
// (idiv); dividing by 0 gives (0, 0, 0).
Vector3D<int> operator/(Vector3D<int> const & coords, int divisor);

// (?) The length of a Point2D as the game's table square root, truncated;
// named by behavior (YRpp's Vector2D::Magnitude returns a double).
int Magnitude(Point2D const & point);
