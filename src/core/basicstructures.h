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

	// Two copies of the Vector3D<int> constructor exist in the executable
	// (one per translation unit that used it); both store the three words.
	// gamemd 0x41C230 Vector3D<int>::Vector3D(int, int, int)
	// gamemd 0x437090 Vector3D<int>::Vector3D(int, int, int)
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

	// Inlined in the executable; keeps {x, y, width, height} initialization.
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
