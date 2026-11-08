#pragma once

// Plain data types the game passes everywhere. Names follow the modding
// community's header set (YRpp); layouts are the executable's.

template <typename T>
struct Vector2D
{
	T X;
	T Y;
};

template <typename T>
struct Vector3D
{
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
	int X;
	int Y;
	int Width;
	int Height;
};

// The game's wide character is 16 bits (its strings are UTF-16); wchar_t is
// 32 bits on Linux, so the conversion uses char16_t for it.
using WideChar = char16_t;
