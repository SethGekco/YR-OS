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

// (?) atan2 of two floats: the same tests, ratio and table as atan2 of
// doubles (the arguments already floats). The result stays on the x87
// stack in the executable and its caller goes on in double, so it is
// answered as a double (pi minus the table's float, chopped, for a
// negative x). Named by behavior.
double atan2f(float y, float x);

// (?) sin and cos of a float, with the same scale (8192 / pi as a float),
// index logic and table as sin and cos of a double, the table's float
// answered as it is. The float's product with the scale is exact, so each
// answers what the double overload does for the same value. Named by
// behavior.
float sinf(float radians);
float cosf(float radians);

// (?) 0x4CB060: sqrt of a float, sqrt's steps (zero and NaN give 0, a
// negative argument is made positive, the table answers); the float's
// chop is exact, so it answers what sqrt does for the same value. Named
// by behavior.
float sqrtf(float value);

// (?) 0x4CB260 / 0x4CB290: asin and acos of a float, the same index and
// table as asin and acos of a double (fadds 1.0f, fmuls -2048.0f: exact
// as the double steps are); acos stays on the x87 stack (pi/2 as a
// double less the table's float, chopped) and is answered as a double.
// Named by behavior.
float asinf(float value);
double acosf(float value);

// (?) 0x4CB320: tan of a float, tan's scale (2048 / pi as a double),
// index and table. Named by behavior.
float tanf(float radians);

// (?) 0x4CB480: atan of a float, atan's ratio (over the step at
// 0x8650B8), table and sign test. Named by behavior.
float atanf(float value);

// (?) The table builders the executable keeps beside the functions; each
// fills its table from the fast lookup itself (the compiler put the
// table-reading functions in line), so a table mostly gets its own
// entries back. Nothing calls them. Named by behavior.
// - 0x4CAF20: the sqrt table: entry i is the mantissa sqrt gives for
//   1 + i/8192 and entry 0x2000 + i the one for 2 (1 + i/8192), read
//   from the table and written back, in that order for each i.
// - 0x4CB0E0: the sin table and the word after it (0x2801 words): entry
//   i becomes the entry sinf's index logic picks for i * (2 pi / 8192),
//   read as the entries before it are rewritten; the extra quarter turn
//   (0x2000 on) takes entries from the first turn, and the word after
//   the table (the gap before asin's, 0x859084) gets one too.
// - 0x4CB200: the asin table, each entry from asinf's index of
//   i / 2048 - 1 (its own entry).
// - 0x4CB2C0: the tan table, each entry from tan's index of i * pi / 2048.
void Build_Sqrt_Table();
void Build_Sin_Table();
void Build_Asin_Table();
void Build_Tan_Table();
// - 0x4CB360: the atan table: the step at 0x8650B8 made anew from the
//   float at 0x85E088 (quirk: the tan table's entry 1017) over 4096, then
//   entry i from atan's index of i steps (accumulated on the x87 stack),
//   pi/2 beyond the table.
void Build_Atan_Table();

// The step atan divides by (0x8650B8), for tests. Named by behavior.
float Atan_Step();

// The sin table entry the Build_Sin_Table's last write lands in (the word
// after the table at 0x859084), for tests. Named by behavior.
float Sin_Table_Gap();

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
