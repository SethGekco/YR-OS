// The C runtime's text to float conversions as linked into the executable;
// crtfloat.h.

#include "runtime/crtfloat.h"

#include <cstring>

namespace {

// _ld12cvt's format descriptors: the largest and smallest exponents, the
// precision, the exponent's width, the format's width and the bias.
const int DoubleFormat[6] = {1024, -1023, 53, 11, 64, 1023}; // 0x87D3C0
const int FloatFormat[6] = {128, -127, 24, 8, 32, 127};      // 0x87D3D8

// __multtenpow12's tables (_pow10pos and _pow10neg): 12-byte numbers, six
// words each, low word first; 10 to the 1 to 7, then 8 to 56 by 8, 64 to
// 448 by 64, 512 to 3584 by 512, and 4096 (and their inverses).
std::uint16_t const TenPowersUp[29 * 6] = { // 0x87D720
	0x0000, 0x0000, 0x0000, 0x0000, 0xA000, 0x4002, // 1e1
	0x0000, 0x0000, 0x0000, 0x0000, 0xC800, 0x4005, // 1e2
	0x0000, 0x0000, 0x0000, 0x0000, 0xFA00, 0x4008, // 1e3
	0x0000, 0x0000, 0x0000, 0x0000, 0x9C40, 0x400C, // 1e4
	0x0000, 0x0000, 0x0000, 0x0000, 0xC350, 0x400F, // 1e5
	0x0000, 0x0000, 0x0000, 0x0000, 0xF424, 0x4012, // 1e6
	0x0000, 0x0000, 0x0000, 0x8000, 0x9896, 0x4016, // 1e7
	0x0000, 0x0000, 0x0000, 0x2000, 0xBEBC, 0x4019, // 1e8
	0x0000, 0x0000, 0x0400, 0xC9BF, 0x8E1B, 0x4034, // 1e16
	0x0000, 0xA100, 0xCCED, 0x1BCE, 0xD3C2, 0x404E, // 1e24
	0xF020, 0xB59E, 0x2B70, 0xADA8, 0x9DC5, 0x4069, // 1e32
	0x5DD0, 0x25FD, 0x1AE5, 0x4F8E, 0xEB19, 0x4083, // 1e40
	0x9671, 0x95D7, 0x0E43, 0x8D05, 0xAF29, 0x409E, // 1e48
	0xBFF9, 0x44A0, 0x81ED, 0x8F12, 0x8281, 0x40B9, // 1e56
	0x3CBF, 0xA6D5, 0xFFCF, 0x1F49, 0xC278, 0x40D3, // 1e64
	0xC66F, 0x8CE0, 0x80E9, 0x47C9, 0x93BA, 0x41A8, // 1e128
	0x85BC, 0x556B, 0x3927, 0xF78D, 0xE070, 0x427C, // 1e192
	0xDDBC, 0xDE8E, 0x9DF9, 0xEBFB, 0xAA7E, 0x4351, // 1e256
	0xE6A1, 0xE376, 0xF2CC, 0x2F29, 0x8184, 0x4426, // 1e320
	0x1028, 0xAA17, 0xAEF8, 0xE310, 0xC4C5, 0x44FA, // 1e384
	0xA7EB, 0xF3D4, 0xEBF7, 0x4AE1, 0x957A, 0x45CF, // 1e448
	0xCC65, 0x91C7, 0xA60E, 0xA0AE, 0xE319, 0x46A3, // 1e512
	0x650D, 0x0C17, 0x8175, 0x7586, 0xC976, 0x4D48, // 1e1024
	0x4258, 0xA7E4, 0x3993, 0x353B, 0xB2B8, 0x53ED, // 1e1536
	0xA74D, 0x5DE5, 0xC53D, 0x3B5D, 0x9E8B, 0x5A92, // 1e2048
	0x5DFF, 0xF0A6, 0x20A1, 0x54C0, 0x8CA5, 0x6137, // 1e2560
	0xFDD1, 0x5A8B, 0xD88B, 0x5D25, 0xF989, 0x67DB, // 1e3072
	0x95AA, 0xF3F8, 0xBF27, 0xC8A2, 0xDD5D, 0x6E80, // 1e3584
	0xC94C, 0x979B, 0x8A20, 0x5202, 0xC460, 0x7525, // 1e4096
};
std::uint16_t const TenPowersDown[29 * 6] = { // 0x87D880
	0xCCCD, 0xCCCD, 0xCCCC, 0xCCCC, 0xCCCC, 0x3FFB, // 1e-1
	0x3D71, 0xD70A, 0x70A3, 0x0A3D, 0xA3D7, 0x3FF8, // 1e-2
	0x645A, 0xDF3B, 0x8D4F, 0x6E97, 0x8312, 0x3FF5, // 1e-3
	0xD3C3, 0x652C, 0xE219, 0x1758, 0xD1B7, 0x3FF1, // 1e-4
	0x0FD0, 0x8423, 0x1B47, 0xAC47, 0xA7C5, 0x3FEE, // 1e-5
	0xA640, 0x69B6, 0xAF6C, 0xBD05, 0x8637, 0x3FEB, // 1e-6
	0x3D33, 0x42BC, 0xE57A, 0x94D5, 0xD6BF, 0x3FE7, // 1e-7
	0xFDC2, 0xCEFD, 0x8461, 0x7711, 0xABCC, 0x3FE4, // 1e-8
	0x4C2F, 0xE15B, 0xC44D, 0x94BE, 0xE695, 0x3FC9, // 1e-16
	0xC492, 0x3B53, 0x4475, 0x14CD, 0x9ABE, 0x3FAF, // 1e-24
	0x67DE, 0x94BA, 0x4539, 0x1EAD, 0xCFB1, 0x3F94, // 1e-32
	0x2324, 0xE2C6, 0xBABC, 0x313B, 0x8B61, 0x3F7A, // 1e-40
	0x5561, 0xC159, 0xB17E, 0x7C53, 0xBB12, 0x3F5F, // 1e-48
	0xEED7, 0x8D2F, 0xBE06, 0x8592, 0xFB15, 0x3F44, // 1e-56
	0x3F24, 0xE9A5, 0xA539, 0xEA27, 0xA87F, 0x3F2A, // 1e-64
	0xAC7D, 0xE4A1, 0x64BC, 0x467C, 0xDDD0, 0x3E55, // 1e-128
	0x7B63, 0xCC06, 0x5423, 0x8377, 0x91FF, 0x3D81, // 1e-192
	0xFA91, 0x193A, 0x637A, 0x4325, 0xC031, 0x3CAC, // 1e-256
	0x8921, 0x38D1, 0x4782, 0xB897, 0xFD00, 0x3BD7, // 1e-320
	0x88DC, 0x0858, 0xB11B, 0xE3E8, 0xA686, 0x3B03, // 1e-384
	0x84C6, 0x4245, 0xB607, 0x7599, 0xDB37, 0x3A2E, // 1e-448
	0x7133, 0xD21C, 0xDB23, 0xEE32, 0x9049, 0x395A, // 1e-512
	0x87A6, 0xC0BE, 0xDA57, 0x82A5, 0xA2A6, 0x32B5, // 1e-1024
	0x68E2, 0x11B2, 0x52A7, 0x449F, 0xB759, 0x2C10, // 1e-1536
	0x4925, 0x2DE4, 0x3436, 0x534F, 0xCEAE, 0x256B, // 1e-2048
	0x598F, 0xA404, 0xDEC0, 0x7DC2, 0xE8FB, 0x1EC6, // 1e-2560
	0xE79E, 0x5A88, 0x9157, 0xBF3C, 0x8350, 0x1822, // 1e-3072
	0x4B4E, 0x6265, 0x83FD, 0xAF8F, 0x9406, 0x117D, // 1e-3584
	0x2DE4, 0x9FDE, 0xD2CE, 0x04C8, 0xA6DD, 0x0AD8, // 1e-4096
};

// The decimal point (__decimal_point, 0x87C7A0: '.' in the C locale the
// game keeps).
char const DecimalPoint = '.';

// The C locale's classes (_pctype, 0x87C590): _DIGIT and _SPACE.
bool Is_Digit(int c)
{
	return c >= '0' && c <= '9';
}

bool Is_Space(int c)
{
	return c == ' ' || (c >= 0x09 && c <= 0x0D);
}

unsigned Word(CRT_LongDouble12 const & number, int index)
{
	return (number.D[index >> 1] >> ((index & 1) * 16)) & 0xFFFFu;
}

void Set_Word(CRT_LongDouble12 & number, int index, unsigned value)
{
	int const shift = (index & 1) * 16;
	number.D[index >> 1] = (number.D[index >> 1] & ~(0xFFFFu << shift)) | ((value & 0xFFFFu) << shift);
}

// The dword at a word's place (two words, possibly across D's dwords).
std::uint32_t Dword_At(CRT_LongDouble12 const & number, int word)
{
	return Word(number, word) | (Word(number, word + 1) << 16);
}

void Set_Dword_At(CRT_LongDouble12 & number, int word, std::uint32_t value)
{
	Set_Word(number, word, value & 0xFFFFu);
	Set_Word(number, word + 1, value >> 16);
}

// gamemd 0x7DB066 CRT::__addl(unsigned, unsigned, unsigned *)
int Add_Long(std::uint32_t left, std::uint32_t right, std::uint32_t * sum)
{
	std::uint32_t const result = left + right;
	int const carry = result < left || result < right ? 1 : 0;
	*sum = result;
	return carry;
}

// gamemd 0x7DB087 CRT::___add_12(_LDBL12 *, _LDBL12 const *)
void Add_12(CRT_LongDouble12 & sum, CRT_LongDouble12 const & addend)
{
	if (Add_Long(sum.D[0], addend.D[0], &sum.D[0]) != 0) {
		if (Add_Long(sum.D[1], 1, &sum.D[1]) != 0) {
			++sum.D[2];
		}
	}
	if (Add_Long(sum.D[1], addend.D[1], &sum.D[1]) != 0) {
		++sum.D[2];
	}
	Add_Long(sum.D[2], addend.D[2], &sum.D[2]);
}

// gamemd 0x7DB0E5 CRT::__shl_12(_LDBL12 *)
void Shift_Left_12(CRT_LongDouble12 & number)
{
	std::uint32_t const low = number.D[0];
	std::uint32_t const middle = number.D[1];
	number.D[0] = low << 1;
	number.D[1] = (middle << 1) | (low >> 31);
	number.D[2] = (number.D[2] << 1) | (middle >> 31);
}

// gamemd 0x7DB113 CRT::__shr_12(_LDBL12 *)
void Shift_Right_12(CRT_LongDouble12 & number)
{
	std::uint32_t const middle = number.D[1];
	number.D[1] = (middle >> 1) | (number.D[2] << 31);
	number.D[2] = number.D[2] >> 1;
	number.D[0] = (number.D[0] >> 1) | (middle << 31);
}

// gamemd 0x7DB140 CRT::__mtold12(char *, unsigned, _LDBL12 *)
// The digits (values 0 to 10: the 25th digit's rounding may make the 24th
// a 10) times ten each, then normalized: the top bit at bit 79.
void Mantissa_To_Ld12(char const * digits, unsigned count, CRT_LongDouble12 & number)
{
	std::uint16_t exponent = 0x404E;
	number = CRT_LongDouble12{{0, 0, 0}};
	for (; count != 0; --count, ++digits) {
		CRT_LongDouble12 const saved = number;
		Shift_Left_12(number);
		Shift_Left_12(number);
		Add_12(number, saved);
		Shift_Left_12(number);
		CRT_LongDouble12 const digit{{static_cast<std::uint32_t>(static_cast<int>(static_cast<signed char>(*digits))), 0, 0}};
		Add_12(number, digit);
	}
	while (number.D[2] == 0) {
		number.D[2] = number.D[1] >> 16;
		exponent = static_cast<std::uint16_t>(exponent + 0xFFF0);
		number.D[1] = (number.D[0] >> 16) | (number.D[1] << 16);
		number.D[0] = number.D[0] << 16;
	}
	while ((number.D[2] & 0x8000) == 0) {
		Shift_Left_12(number);
		exponent = static_cast<std::uint16_t>(exponent + 0xFFFF);
	}
	Set_Word(number, 5, exponent);
}

bool Mantissa_Zero(CRT_LongDouble12 const & number)
{
	return (number.D[2] & 0x7FFFFFFF) == 0 && number.D[1] == 0 && number.D[0] == 0;
}

// gamemd 0x7DBED6 CRT::__ld12mul(_LDBL12 *, _LDBL12 const *)
// The product's top 96 bits (the partial products of word pairs whose
// places add up to 4 or more, the lower ones dropped), normalized, rounded
// half to even at the 16 bits below the 80 kept.
void Ld12_Multiply(CRT_LongDouble12 & number, CRT_LongDouble12 const & by)
{
	unsigned const exponentNumber = Word(number, 5) & 0x7FFF;
	unsigned const exponentBy = Word(by, 5) & 0x7FFF;
	unsigned const sign = (Word(by, 5) ^ Word(number, 5)) & 0x8000;
	std::uint16_t exponent = static_cast<std::uint16_t>(exponentBy + exponentNumber);
	if (exponentNumber >= 0x7FFF || exponentBy >= 0x7FFF || exponent >= 0xBFFE) {
		// Too large: infinity.
		number.D[1] = 0;
		number.D[0] = 0;
		number.D[2] = (sign != 0 ? 0x80000000u : 0u) + 0x7FFF8000u;
		return;
	}
	if (exponent < 0x3FC0) {
		number = CRT_LongDouble12{{0, 0, 0}};
		return;
	}
	if (exponentNumber == 0) {
		++exponent;
		if (Mantissa_Zero(number)) {
			Set_Word(number, 5, 0);
			return;
		}
	}
	if (exponentBy == 0) {
		++exponent;
		if (Mantissa_Zero(by)) {
			number = CRT_LongDouble12{{0, 0, 0}};
			return;
		}
	}
	CRT_LongDouble12 product{{0, 0, 0}};
	for (int place = 0, count = 5; count > 0; ++place, --count) {
		for (int k = 0; k < count; ++k) {
			std::uint32_t const part = Word(number, place + k) * Word(by, 4 - k);
			std::uint32_t sum = Dword_At(product, place);
			int const carry = Add_Long(sum, part, &sum);
			Set_Dword_At(product, place, sum);
			if (carry != 0 && place + 2 < 6) {
				// The word above, 16 bits (a carry out of the top dword cannot
				// happen: the product's top 96 bits fit).
				Set_Word(product, place + 2, Word(product, place + 2) + 1);
			}
		}
	}
	auto result = static_cast<std::int16_t>(static_cast<std::uint16_t>(exponent + 0xC002));
	if (result > 0) {
		do {
			if ((product.D[2] & 0x80000000u) != 0) {
				break;
			}
			Shift_Left_12(product);
			--result;
		} while (result > 0);
	}
	if (result <= 0) {
		// Below the smallest exponent: shifted right, the bits shifted out
		// kept as the lowest bit.
		--result;
		if (result < 0) {
			int shifts = -result;
			result = 0;
			int sticky = 0;
			do {
				if ((product.D[0] & 1) != 0) {
					++sticky;
				}
				Shift_Right_12(product);
			} while (--shifts != 0);
			if (sticky != 0) {
				product.D[0] |= 1;
			}
		}
	}
	if ((product.D[0] & 0xFFFF) > 0x8000 || (product.D[0] & 0x1FFFF) == 0x18000) {
		std::uint32_t low = Dword_At(product, 1);
		std::uint32_t high = Dword_At(product, 3);
		unsigned top = Word(product, 5);
		if (low == 0xFFFFFFFFu) {
			low = 0;
			if (high == 0xFFFFFFFFu) {
				high = 0;
				if (top == 0xFFFF) {
					++result;
					top = 0x8000;
				} else {
					++top;
				}
			} else {
				++high;
			}
		} else {
			++low;
		}
		Set_Dword_At(product, 1, low);
		Set_Dword_At(product, 3, high);
		Set_Word(product, 5, top);
	}
	if (static_cast<std::uint16_t>(result) > 0x7FFE) {
		number.D[1] = 0;
		number.D[0] = 0;
		number.D[2] = (sign != 0 ? 0x80000000u : 0u) + 0x7FFF8000u;
		return;
	}
	for (int word = 0; word < 5; ++word) {
		Set_Word(number, word, Word(product, word + 1));
	}
	Set_Word(number, 5, static_cast<std::uint16_t>(result) | sign);
}

// gamemd 0x7DC0F6 CRT::__multtenpow12(_LDBL12 *, int, int)
void Multiply_Ten_Power(CRT_LongDouble12 & number, int power, int mult12)
{
	if (power == 0) {
		return;
	}
	std::uint16_t const * table = TenPowersUp;
	auto left = static_cast<std::uint32_t>(power);
	if (power < 0) {
		left = 0u - left;
		table = TenPowersDown;
	}
	if (mult12 == 0) {
		Set_Word(number, 0, 0);
	}
	for (int group = 0; left != 0; ++group) {
		unsigned const digit = left & 7;
		left = static_cast<std::uint32_t>(static_cast<std::int32_t>(left) >> 3);
		if (digit == 0) {
			continue;
		}
		std::uint16_t const * const entry = table + (group * 7 + static_cast<int>(digit) - 1) * 6;
		CRT_LongDouble12 power10{{0, 0, 0}};
		for (int word = 0; word < 6; ++word) {
			Set_Word(power10, word, entry[word]);
		}
		if (Word(power10, 0) >= 0x8000) {
			// The table's entry was rounded up: one off its middle dword.
			Set_Dword_At(power10, 1, Dword_At(power10, 1) - 1);
		}
		Ld12_Multiply(number, power10);
	}
}

// _ld12cvt's mantissa: three dwords, the most significant first; bit
// places count from its top bit (0).
using Man = std::uint32_t[3];

// gamemd 0x7D78B5 CRT::_IsZeroTail(_PMAN, int) (?)
// Whether the bits after place `place` (not that place itself) are all
// zero.
int Is_Zero_Tail(Man const & man, int place)
{
	unsigned const shift = static_cast<unsigned>(31 - place % 32) & 31;
	if ((man[place / 32] & ~(0xFFFFFFFFu << shift)) != 0) {
		return 0;
	}
	for (int index = place / 32 + 1; index < 3; ++index) {
		if (man[index] != 0) {
			return 0;
		}
	}
	return 1;
}

// gamemd 0x7D78FE CRT::_IncMan(_PMAN, int) (?)
int Increment_Man(Man & man, int place)
{
	int index = place / 32;
	int carry = Add_Long(man[index], 1u << ((31 - place % 32) & 31), &man[index]);
	for (--index; index >= 0 && carry != 0; --index) {
		carry = Add_Long(man[index], 1, &man[index]);
	}
	return carry;
}

// gamemd 0x7D7954 CRT::_RoundMan(_PMAN, int) (?)
// Up when the bit at `precision` (the first one dropped) is set and a bit
// after the one following it is: a halfway mantissa is cut, and so is one
// whose only other bit dropped is the next one.
int Round_Man(Man & man, int precision)
{
	int carry = 0;
	int const index = precision / 32;
	unsigned const shift = static_cast<unsigned>(31 - precision % 32) & 31;
	if ((man[index] & (1u << shift)) != 0 && Is_Zero_Tail(man, precision + 1) == 0) {
		carry = Increment_Man(man, precision - 1);
	}
	man[index] &= 0xFFFFFFFFu << shift;
	for (int later = index + 1; later < 3; ++later) {
		man[later] = 0;
	}
	return carry;
}

// gamemd 0x7D79E0 CRT::_CopyMan(_PMAN, _PMAN) (?)
void Copy_Man(Man & to, Man const & from)
{
	for (int index = 0; index < 3; ++index) {
		to[index] = from[index];
	}
}

// gamemd 0x7D79FB CRT::_ZeroMan(_PMAN) (?)
void Zero_Man(Man & man)
{
	man[0] = 0;
	man[1] = 0;
	man[2] = 0;
}

// gamemd 0x7D7A07 CRT::_IsZeroMan(_PMAN) (?)
int Is_Zero_Man(Man const & man)
{
	for (int index = 0; index < 3; ++index) {
		if (man[index] != 0) {
			return 0;
		}
	}
	return 1;
}

// gamemd 0x7D7A22 CRT::_ShrMan(_PMAN, int) (?)
void Shift_Right_Man(Man & man, int count)
{
	int const words = count / 32;
	unsigned const bits = static_cast<unsigned>(count % 32) & 31;
	std::uint32_t carried = 0;
	for (int index = 0; index < 3; ++index) {
		std::uint32_t const value = man[index];
		man[index] = (value >> bits) | carried;
		carried = (value & ~(0xFFFFFFFFu << bits)) << ((32 - bits) & 31);
	}
	for (int index = 2; index >= 0; --index) {
		man[index] = index < words ? 0 : man[index - words];
	}
}

// gamemd 0x7D7AAF CRT::_ld12cvt(_LDBL12 *, void *, FpFormatDescriptor *)
int Ld12_Convert(CRT_LongDouble12 const & number, std::uint32_t * out, int const (&format)[6])
{
	int const maxExponent = format[0];
	int const minExponent = format[1];
	int const precision = format[2];
	int const exponentWidth = format[3];
	int const width = format[4];
	int const bias = format[5];
	unsigned const top = Word(number, 5);
	Man man = {Dword_At(number, 3), Dword_At(number, 1), Word(number, 0) << 16};
	unsigned const biased = top & 0x7FFF;
	int exponent = static_cast<int>(biased) - 0x3FFF;
	int result = 2;
	bool done = false;
	if (exponent == -0x3FFF) {
		exponent = 0;
		if (Is_Zero_Man(man) != 0) {
			result = 0;
			done = true;
		} else {
			Zero_Man(man);
		}
	} else {
		Man saved;
		Copy_Man(saved, man);
		if (Round_Man(man, precision) != 0) {
			exponent = static_cast<int>(biased) - 0x3FFE;
		}
		if (exponent < minExponent - precision) {
			Zero_Man(man);
		} else if (minExponent < exponent) {
			if (maxExponent <= exponent) {
				// Infinity.
				Zero_Man(man);
				man[0] |= 0x80000000u;
				Shift_Right_Man(man, exponentWidth);
				exponent = bias + maxExponent;
				result = 1;
			} else {
				man[0] &= 0x7FFFFFFFu;
				exponent = bias + exponent;
				Shift_Right_Man(man, exponentWidth);
				result = 0;
			}
			done = true;
		} else {
			// A denormal: from the unrounded mantissa.
			Copy_Man(man, saved);
			Shift_Right_Man(man, minExponent - exponent);
			Round_Man(man, precision);
			Shift_Right_Man(man, exponentWidth + 1);
		}
	}
	if (!done) {
		exponent = 0;
		result = 2;
	}
	man[0] = (static_cast<std::uint32_t>(exponent) << ((31 - exponentWidth) & 31))
		| ((top & 0x8000) != 0 ? 0x80000000u : 0u) | man[0];
	if (width == 64) {
		out[1] = man[0];
		out[0] = man[1];
	} else if (width == 32) {
		out[0] = man[0];
	}
	return result;
}

// gamemd 0x7D151E CRT::_fltin2(_flt *, char const *, int, int, int)
// The flags (0x80 too large, 0x100 too small, 0x200 no number), the
// characters read and the double.
struct Float_In
{
	int Flags;
	int Read;
	double Value;
};

void Float_In_2(Float_In & answer, char const * text)
{
	CRT_LongDouble12 number;
	char const * end = text;
	int flags = 0;
	int const parsed = CRT_strgtold12(&number, &end, text, 0, 0, 0, 0);
	double value = 0.0;
	if ((parsed & 4) == 0) {
		int const converted = CRT_ld12tod(&number, &value);
		if ((parsed & 2) != 0 || converted == 1) {
			flags = 0x80;
		}
		if ((parsed & 1) != 0 || converted == 2) {
			flags |= 0x100;
		}
	} else {
		flags = 0x200;
	}
	answer.Flags = flags;
	answer.Value = value;
	answer.Read = static_cast<int>(end - text);
}

// gamemd 0x7D7D1C CRT::_atoflt(_CRT_FLOAT *, char *)
void Text_To_Float(float * out, char const * text)
{
	CRT_LongDouble12 number;
	char const * end = text;
	CRT_strgtold12(&number, &end, text, 0, 0, 0, 0);
	CRT_ld12tof(&number, out);
}

// gamemd 0x7D7CC1 CRT::_atodbl(_CRT_DOUBLE *, char *)
void Text_To_Double(double * out, char const * text)
{
	CRT_LongDouble12 number;
	char const * end = text;
	CRT_strgtold12(&number, &end, text, 0, 0, 0, 0);
	CRT_ld12tod(&number, out);
}

// gamemd 0x7CEBE8 CRT::__fassign(int, char *, char *)
// A float (`isDouble` 0) or a double from the scanned text into the
// argument.
void Float_Assign(int isDouble, void * argument, char const * text)
{
	if (isDouble != 0) {
		Text_To_Double(static_cast<double *>(argument), text);
		return;
	}
	Text_To_Float(static_cast<float *>(argument), text);
}

// _input's string stream: the characters of the text, then EOF.
class Scan_Text
{
public:
	explicit Scan_Text(char const * text) : Text(reinterpret_cast<unsigned char const *>(text)) {}

	// _inc (0x7D2169).
	int Next()
	{
		if (Text[At] == 0) {
			return -1;
		}
		return Text[At++];
	}

	// _un_inc (0x7D2183): nothing for EOF.
	void Back(int c)
	{
		if (c != -1) {
			--At;
		}
	}

	// _whiteout (0x7D219A): the first character that is not white space.
	int Past_Space()
	{
		int c;
		do {
			c = Next();
		} while (c != -1 && Is_Space(c));
		return c;
	}

private:
	unsigned char const * Text;
	std::size_t At = 0;
};

} // namespace

// gamemd 0x7D9872 CRT::__strgtold12(_LDBL12 *, char const **, char const *, int, int, int, int)
int CRT_strgtold12(CRT_LongDouble12 * out, char const ** end, char const * text, int mult12, int scale,
	int decimalPoint, int implicitE)
{
	char digits[28] = {};
	unsigned count = 0;      // digits kept, at most 25
	int exponentShift = 0;   // the decimal exponent the digits' places add
	int exponent = 0;        // the written exponent's value
	int exponentSign = 1;
	bool anyDigit = false;   // a digit seen (local_14)
	bool exponentDigits = false;
	bool pointSeen = false;
	unsigned sign = 0;
	auto const * p = reinterpret_cast<unsigned char const *>(text);
	while (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r') {
		++p;
	}
	auto const * stop = reinterpret_cast<unsigned char const *>(text);
	// The states of the executable's machine: 0 start, 1 leading zeros, 2
	// after the sign, 3 whole digits, 4 after the point, 5 a point first,
	// 6 after the exponent's letter, 7 after its sign, 8 its leading zeros,
	// 9 its digits, 11 a sign after the digits (an implicit E), 10 done.
	int state = 0;
	for (;;) {
		unsigned char c = *p;
		bool finished = false;
		switch (state) {
		case 0:
			if (c >= '1' && c <= '9') {
				state = 3;
			} else if (c == DecimalPoint) {
				state = 5;
				++p;
			} else if (c == '+') {
				sign = 0;
				state = 2;
				++p;
			} else if (c == '-') {
				sign = 0x8000;
				state = 2;
				++p;
			} else if (c == '0') {
				state = 1;
				++p;
			} else {
				stop = p;
				finished = true;
			}
			break;
		case 1:
			anyDigit = true;
			if (c >= '1' && c <= '9') {
				state = 3;
			} else if (c == DecimalPoint) {
				state = 4;
				++p;
			} else if (c == '+' || c == '-') {
				state = 11;
			} else if (c == '0') {
				++p;
			} else if (c == 'D' || c == 'E' || c == 'd' || c == 'e') {
				state = 6;
				++p;
			} else {
				stop = p;
				finished = true;
			}
			break;
		case 2:
			if (c >= '1' && c <= '9') {
				state = 3;
			} else if (c == DecimalPoint) {
				state = 5;
				++p;
			} else if (c == '0') {
				state = 1;
				++p;
			} else {
				stop = reinterpret_cast<unsigned char const *>(text);
				finished = true;
			}
			break;
		case 3:
			anyDigit = true;
			while (Is_Digit(c)) {
				if (count < 25) {
					digits[count++] = static_cast<char>(c - '0');
				} else {
					++exponentShift;
				}
				c = *++p;
			}
			++p;
			if (c == DecimalPoint) {
				state = 4;
			} else if (c == '+' || c == '-') {
				--p;
				state = 11;
			} else if (c == 'D' || c == 'E' || c == 'd' || c == 'e') {
				state = 6;
			} else {
				stop = p - 1;
				finished = true;
			}
			break;
		case 4:
			anyDigit = true;
			pointSeen = true;
			if (count == 0) {
				while (c == '0') {
					--exponentShift;
					c = *++p;
				}
			}
			while (Is_Digit(c)) {
				if (count < 25) {
					digits[count++] = static_cast<char>(c - '0');
					--exponentShift;
				}
				c = *++p;
			}
			++p;
			if (c == '+' || c == '-') {
				--p;
				state = 11;
			} else if (c == 'D' || c == 'E' || c == 'd' || c == 'e') {
				state = 6;
			} else {
				stop = p - 1;
				finished = true;
			}
			break;
		case 5:
			pointSeen = true;
			if (Is_Digit(c)) {
				state = 4;
			} else {
				stop = reinterpret_cast<unsigned char const *>(text);
				finished = true;
			}
			break;
		case 6:
			// The number ends before the letter unless an exponent follows.
			text = reinterpret_cast<char const *>(p - 1);
			if (c >= '1' && c <= '9') {
				state = 9;
			} else if (c == '+') {
				state = 7;
				++p;
			} else if (c == '-') {
				exponentSign = -1;
				state = 7;
				++p;
			} else if (c == '0') {
				state = 8;
				++p;
			} else {
				stop = reinterpret_cast<unsigned char const *>(text);
				finished = true;
			}
			break;
		case 7:
			if (c >= '1' && c <= '9') {
				state = 9;
			} else if (c == '0') {
				state = 8;
				++p;
			} else {
				stop = reinterpret_cast<unsigned char const *>(text);
				finished = true;
			}
			break;
		case 8:
			exponentDigits = true;
			while (c == '0') {
				c = *++p;
			}
			if (c >= '1' && c <= '9') {
				state = 9;
			} else {
				stop = p;
				finished = true;
			}
			break;
		case 9: {
			exponentDigits = true;
			int value = 0;
			while (Is_Digit(c)) {
				value = value * 10 + (c - '0');
				if (value > 0x1450) {
					value = 0x1451;
					while (Is_Digit(c)) {
						c = *++p;
					}
					break;
				}
				c = *++p;
			}
			exponent = value;
			stop = p;
			finished = true;
			break;
		}
		case 11:
			if (implicitE != 0) {
				text = reinterpret_cast<char const *>(p);
				if (c == '+') {
					state = 7;
					++p;
				} else if (c == '-') {
					exponentSign = -1;
					state = 7;
					++p;
				} else {
					stop = p;
					finished = true;
				}
			} else {
				stop = p;
				finished = true;
			}
			break;
		default:
			stop = p;
			finished = true;
			break;
		}
		if (finished) {
			break;
		}
	}
	*end = reinterpret_cast<char const *>(stop);

	CRT_LongDouble12 number{{0, 0, 0}};
	int flags = 0;
	if (!anyDigit) {
		flags = 4;
	} else {
		unsigned last = count;
		if (count > 24) {
			// More than 24 digits: the 24th rounded up when it (not the 25th)
			// is 5 or more, and the 25th dropped.
			if (digits[23] >= 5) {
				++digits[23];
			}
			count = 24;
			++exponentShift;
			last = 24;
		}
		if (count != 0) {
			while (digits[last - 1] == 0) {
				--last;
				--count;
				++exponentShift;
			}
			Mantissa_To_Ld12(digits, count, number);
			int power = (exponentSign < 0 ? -exponent : exponent) + exponentShift;
			if (!exponentDigits) {
				power += scale;
			}
			if (!pointSeen) {
				power -= decimalPoint;
			}
			if (power > 0x1450) {
				number = CRT_LongDouble12{{0, 0, 0}};
				Set_Dword_At(number, 3, 0x80000000u);
				Set_Word(number, 5, 0x7FFF);
				flags = 2;
			} else if (power < -0x1450) {
				number = CRT_LongDouble12{{0, 0, 0}};
				flags = 1;
			} else {
				Multiply_Ten_Power(number, power, mult12);
			}
		}
	}
	Set_Word(number, 5, Word(number, 5) | sign);
	*out = number;
	return flags;
}

// gamemd 0x7D7C1B CRT::_ld12tod(_LDBL12 *, _CRT_DOUBLE *)
int CRT_ld12tod(CRT_LongDouble12 const * number, double * out)
{
	std::uint32_t bits[2] = {0, 0};
	int const result = Ld12_Convert(*number, bits, DoubleFormat);
	std::uint64_t const whole = static_cast<std::uint64_t>(bits[1]) << 32 | bits[0];
	std::memcpy(out, &whole, sizeof(whole));
	return result;
}

// gamemd 0x7D7C31 CRT::_ld12tof(_LDBL12 *, _CRT_FLOAT *)
int CRT_ld12tof(CRT_LongDouble12 const * number, float * out)
{
	std::uint32_t bits[1] = {0};
	int const result = Ld12_Convert(*number, bits, FloatFormat);
	std::memcpy(out, &bits[0], sizeof(bits[0]));
	return result;
}

// gamemd 0x7C9D66 CRT::atof(char const *)
double CRT_atof(char const * text)
{
	while (Is_Space(static_cast<unsigned char>(*text))) {
		++text;
	}
	Float_In answer{};
	Float_In_2(answer, text);
	return answer.Value;
}

// The float part of sscanf (0x7CA530) as _input (0x7D170D) reads it
// (crtfloat.h); the integer conversions stay the host's.
int CRT_sscanf_floats(char const * text, char const * format, float * first, float * second, float * third)
{
	float * const fields[3] = {first, second, third};
	Scan_Text in(text);
	int assigned = 0;   // the floats assigned (local_38)
	int directives = 0; // the conversions made (local_19)
	int last = 0;       // the character read last (local_18)
	auto const * f = reinterpret_cast<unsigned char const *>(format);
	for (;;) {
		if (*f == 0) {
			break;
		}
		if (Is_Space(*f)) {
			// Any white space of the text, the format's run of it at once.
			in.Back(in.Past_Space());
			while (Is_Space(f[1])) {
				++f;
			}
			++f;
		}
		if (*f == '%') {
			if (f[1] != 'f' || assigned >= 3 || fields[assigned] == nullptr) {
				// Not converted (crtfloat.h).
				return assigned;
			}
			f += 2;
			// The float's characters as _input gathers them: a sign, digits,
			// the point and digits, then an exponent only after a digit; at
			// most 349 characters.
			char gathered[0x160];
			char * out = gathered;
			int digits = 0;
			int width = 0x15D;
			int c = in.Past_Space();
			last = c;
			if (c == '-') {
				*out++ = '-';
				c = in.Next();
			} else if (c == '+') {
				c = in.Next();
			}
			while (Is_Digit(c) && width-- != 0) {
				++digits;
				*out++ = static_cast<char>(c);
				c = in.Next();
			}
			if (c == DecimalPoint && width-- != 0) {
				c = in.Next();
				*out++ = DecimalPoint;
				while (Is_Digit(c) && width-- != 0) {
					++digits;
					*out++ = static_cast<char>(c);
					c = in.Next();
				}
			}
			if (digits != 0 && (c == 'e' || c == 'E') && width-- != 0) {
				*out++ = 'e';
				c = in.Next();
				if (c == '-' || c == '+') {
					if (c == '-') {
						*out++ = '-';
					}
					if (width-- != 0) {
						c = in.Next();
					} else {
						width = 0;
					}
				}
				while (Is_Digit(c) && width-- != 0) {
					++digits;
					*out++ = static_cast<char>(c);
					c = in.Next();
				}
			}
			last = c;
			in.Back(c);
			if (digits == 0) {
				break;
			}
			*out = '\0';
			Float_Assign(0, fields[assigned], gathered);
			++assigned;
			++directives;
		} else {
			// A character to match (the format's end too, after white space:
			// it matches nothing).
			int const c = in.Next();
			last = c;
			if (static_cast<int>(*f) != c) {
				in.Back(c);
				break;
			}
			++f;
		}
		if (last == -1) {
			break;
		}
	}
	if (last == -1 && assigned == 0 && directives == 0) {
		return -1;
	}
	return assigned;
}
