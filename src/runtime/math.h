#pragma once

// The game's own math routines (YRpp YRMath.h). They replace the C runtime's
// with table-driven single-precision versions, so results differ from
// std::sqrt in the last bits and must be reproduced, not approximated.
namespace Math {

// Square root through a 16,384-entry mantissa table. The argument is
// narrowed to a float first and the result has float precision. A negative
// argument gives the root of its magnitude (see the definition).
double sqrt(double value);

} // namespace Math
