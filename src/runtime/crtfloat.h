#pragma once

// The C runtime's text to float conversions as linked into the executable
// (MSVC 6's atof and sscanf's %f), converted because their answers are
// observable: every float of the rules goes through them (atof through
// FPU::Atof, INIClass::ReadDouble and the three-float readers through
// sscanf "%f"), and they differ from a host's correctly rounded strtod in
// the last bit (ledger/library.tsv: behavior matters). The executable:
//   - reads the digits into a 12-byte number (an 80-bit mantissa with an
//     explicit top bit, and a 16-bit sign and exponent) keeping at most
//     24 of them, rounding a 25th oddly (it looks at the 24th);
//   - multiplies by powers of ten from two tables of 12-byte numbers,
//     each product cut to 96 bits and rounded half to even to 80;
//   - rounds that to the double's or float's precision up only above
//     the halfway point (a halfway number is cut, and the bit right after
//     the first one dropped is not looked at);
//   - takes `d` and `D` as the exponent's letter in atof, not in sscanf,
//     and no hexadecimal, infinity or NaN.
// Integer arithmetic only: the answers do not depend on the x87 control
// word.

#include <cstdint>

// A 12-byte long double (_LDBL12) as the executable keeps it: bytes 0 to 9
// the mantissa, its top bit explicit; bytes 10 and 11 the exponent
// (biased by 0x3FFF) and the sign (0x8000). Dwords little-endian: D[0] is
// bytes 0 to 3.
struct CRT_LongDouble12
{
	std::uint32_t D[3];
};

// __strgtold12 (0x7D9872): the number at the start of `text` (after
// spaces, tabs, line feeds and carriage returns) into `out`; `end` gets
// where it stopped (`text` itself when there was no number). `mult12`,
// `scale`, `decimalPoint` and `implicitE` are the caller's (0 for atof and
// sscanf). Answers 0, or 1 (too small: zero), 2 (too large: infinity), 4
// (no number: zero).
int CRT_strgtold12(CRT_LongDouble12 * out, char const ** end, char const * text, int mult12, int scale,
	int decimalPoint, int implicitE);

// _ld12tod (0x7D7C1B) and _ld12tof (0x7D7C31): the 12-byte number as a
// double or a float. Answer 0, 1 (overflow: infinity) or 2 (underflow:
// zero or a denormal).
int CRT_ld12tod(CRT_LongDouble12 const * number, double * out);
int CRT_ld12tof(CRT_LongDouble12 const * number, float * out);

// atof (0x7C9D66).
double CRT_atof(char const * text);

// sscanf (0x7CA530) for the formats the game gives it with floats: "%f"
// conversions (into a float each, as _input 0x7D170D reads them; no
// width, no `*`, no `l`), white space (any run of it in the text) and
// other characters (matched one for one). Answers what sscanf answers:
// the floats assigned, or -1 when the text ended before the first. Any
// other conversion, or a fourth float, is not converted: the call stops
// there and answers the floats assigned so far.
int CRT_sscanf_floats(char const * text, char const * format, float * first, float * second = nullptr,
	float * third = nullptr);
