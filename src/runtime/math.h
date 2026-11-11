#pragma once

#include "core/basicstructures.h"

// The game's own math routines (YRpp YRMath.h). They replace the C runtime's
// with table-driven single-precision versions, so results differ from
// std::sqrt in the last bits and must be reproduced, not approximated.
namespace Math {

// Square root through a 16,384-entry mantissa table. The argument is
// narrowed to a float first and the result has float precision. A negative
// argument gives the root of its magnitude (see the definition).
double sqrt(double value);

// Trigonometry through tables of floats (sin/cos 10,240 entries over 2.5
// turns, tan 4,096 over one turn, asin 4,097 over [-1, 1], atan 4,097 over
// [0, 100)). The argument is scaled, truncated to an index (x87 chop) and
// looked up; nothing is interpolated, so sin(1.0) is 0.84155, not 0.84147.
// Results carry float precision. Each has quirks noted at its definition.
double sin(double radians);
double cos(double radians);
double tan(double radians);
double asin(double value);
double acos(double value);
double atan(double value);
double atan2(double y, double x);

// The length of a lepton vector, rounded toward zero (?). Ghidra's
// FUN_0041C380; named by behavior.
int Length(Vector3D<int> const & vector);

// (?) The lengths of double and float vectors: the game's table square
// root of the sum of the squares (x * x + y * y, then + z * z), each
// product and sum rounded toward zero as the x87 does. The two-component
// body exists twice in the executable. Named by behavior.
double Length(Vector2D<double> const & vector);
double Length(Vector3D<double> const & vector);
double Length(Vector3D<float> const & vector);

// (?) A vector that is all zeroes gets an X of 100. Named by behavior.
void MakeNonZero(Vector2D<double> & vector);
void MakeNonZero(Vector3D<double> & vector);

// (?) vector *= factor and vector += other for float vectors, each
// component stored as a float under the x87's rounding. Named by behavior.
void Scale(Vector3D<float> & vector, float factor);
void Add(Vector3D<float> & vector, Vector3D<float> const & other);

} // namespace Math
