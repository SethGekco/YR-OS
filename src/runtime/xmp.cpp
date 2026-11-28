#include "runtime/xmp.h"

#include "runtime/fixes.h"
#include "runtime/pkey.h"

#include <cstring>
#include <vector>

namespace XMP {

int ModulusDigits = 0;
unsigned short ReciprocalLow = 0;
unsigned int ReciprocalValue[4] = {};
unsigned int Modulus[64] = {};
unsigned short ReciprocalHigh = 0;
int ModulusBits = 0;
unsigned int Product[130] = {};
int ReciprocalShift = 0;
unsigned int ModulusTop[4] = {};

// gamemd 0x538C10 XMP::Unused_A8F7F8 initializer (?)
// The initializer is SetNumber(0xA8F7F8, 0, 0x40) (0x5C6940); nothing in
// the executable reads the number.
unsigned int Unused_A8F7F8[0x40]; // 0xA8F7F8 (?)
namespace {
bool const Unused_A8F7F8_Set = (SetNumber(Unused_A8F7F8, 0, 0x40), true);
} // namespace

namespace {

// The inlined helpers every routine repeats.

// The number of dwords up to the highest non-zero one (0 when all are 0).
int Significant(unsigned int const * number, int count)
{
	while (count > 0 && number[count - 1] == 0) {
		--count;
	}
	return count;
}

// The bit length over `count` dwords (0 for zero).
int BitLength(unsigned int const * number, int count)
{
	int const words = Significant(number, count);
	if (words == 0) {
		return 0;
	}
	int bits = words * 32;
	unsigned int mask = 0x80000000u;
	while ((number[words - 1] & mask) == 0) {
		mask >>= 1;
		--bits;
	}
	return bits;
}

// Whether a < b, both of `count` dwords compared from the top.
bool Below(unsigned int const * a, unsigned int const * b, int count)
{
	for (int i = count - 1; i >= 0; --i) {
		if (a[i] != b[i]) {
			return a[i] < b[i];
		}
	}
	return false;
}

// One added with the carry, up to `count` dwords.
void Increment(unsigned int * number, int count)
{
	for (int i = 0; i < count; ++i) {
		if (++number[i] != 0) {
			return;
		}
	}
}

// One taken off with the borrow, up to `count` dwords.
void Decrement(unsigned int * number, int count)
{
	for (int i = 0; i < count; ++i) {
		if (number[i]-- != 0) {
			return;
		}
	}
}

void Complement(unsigned int * number, int count)
{
	for (int i = 0; i < count; ++i) {
		number[i] = ~number[i];
	}
}

// A number's 16-bit digit `i` (two a dword, the low one first).
unsigned int Digit(unsigned int const * number, int i)
{
	return (number[i >> 1] >> ((i & 1) * 16)) & 0xFFFFu;
}

void SetDigit(unsigned int * number, int i, unsigned int value)
{
	unsigned int const shift = static_cast<unsigned int>(i & 1) * 16;
	number[i >> 1] = (number[i >> 1] & ~(0xFFFFu << shift)) | ((value & 0xFFFFu) << shift);
}

// The product's digit `i`. Digit -1 is read once, for a modulus of one
// digit: the dword before Product is ModulusBits, whose high half is read.
unsigned int ProductDigit(int i)
{
	if (i < 0) {
		return (static_cast<unsigned int>(ModulusBits) >> 16) & 0xFFFFu;
	}
	return Digit(Product, i);
}

// The staged modulus' dword `i`: for a modulus of one dword the dword
// below it is read, the last of ReciprocalValue (never set, only cleared).
unsigned int ModulusWord(int i)
{
	if (i >= 0) {
		return Modulus[i];
	}
	return ReciprocalValue[4 + i];
}

} // namespace

// gamemd 0x5C6660 XMP::ShiftRight(unsigned int *, int, int) (?)
void ShiftRight(unsigned int * number, int bits, int precision)
{
	if (bits == 0) {
		return;
	}
	if (bits == 32) {
		unsigned int carry = 0;
		for (int i = precision - 1; i >= 0; --i) {
			unsigned int const next = number[i];
			number[i] = carry;
			carry = next;
		}
		return;
	}
	if (bits < 32) {
		// Also a negative count: the shifts take it modulo 32.
		unsigned int const shift = static_cast<unsigned int>(bits) & 31;
		unsigned int const back = static_cast<unsigned int>(32 - bits) & 31;
		unsigned int const kept = (1u << shift) - 1;
		unsigned int carry = 0;
		for (int i = precision - 1; i >= 0; --i) {
			unsigned int const value = number[i];
			number[i] = (value >> shift) | (carry << back);
			carry = value & kept;
		}
		return;
	}
	int const words = bits / 32;
	unsigned int const shift = static_cast<unsigned int>(bits % 32);
	unsigned int const back = (32 - shift) & 31; // a rest of 0: shifted by 0
	int at = 0;
	if (words < precision - 1) {
		for (int left = precision - 1 - words; left != 0; --left, ++at) {
			number[at] = (number[at + words + 1] << back) | (number[at + words] >> shift);
		}
	}
	if (words < precision) {
		number[at] = number[at + words] >> shift;
		++at;
	}
	int const cleared = words < precision ? words : precision;
	for (int i = 0; i < cleared; ++i) {
		number[at++] = 0;
	}
}

// gamemd 0x5C67A0 XMP::ShiftLeft(unsigned int *, int, int) (?)
void ShiftLeft(unsigned int * number, int bits, int precision)
{
	if (bits == 0) {
		return;
	}
	if (bits == 32) {
		unsigned int carry = 0;
		for (int i = 0; i < precision; ++i) {
			unsigned int const next = number[i];
			number[i] = carry;
			carry = next;
		}
		return;
	}
	if (bits < 32) {
		unsigned int const shift = static_cast<unsigned int>(bits) & 31;
		unsigned int const back = static_cast<unsigned int>(32 - bits) & 31;
		unsigned int const kept = ~(0xFFFFFFFFu >> shift);
		unsigned int carry = 0;
		for (int i = 0; i < precision; ++i) {
			unsigned int const value = number[i];
			number[i] = (value << shift) | (carry >> back);
			carry = value & kept;
		}
		return;
	}
	int const words = bits / 32;
	unsigned int const shift = static_cast<unsigned int>(bits % 32);
	unsigned int const back = (32 - shift) & 31;
	int at = precision - 1;
	if (words < precision - 1) {
		for (int left = precision - 1 - words; left != 0; --left, --at) {
			number[at] = (number[at - words - 1] >> back) | (number[at - words] << shift);
		}
	}
	if (words < precision) {
		number[at] = number[at - words] << shift;
		--at;
	}
	int const cleared = words < precision ? words : precision;
	for (int i = 0; i < cleared; ++i) {
		number[at--] = 0;
	}
}

// gamemd 0x5C7990 XMP::Reciprocal(unsigned int *, unsigned int const *, int) (?)
int Reciprocal(unsigned int * result, unsigned int const * divisor, int precision)
{
	if (divisor[0] == 0 && Significant(divisor, precision) <= 1) {
		return -1;
	}
	// A stack buffer of 0x100 bytes; the callers' precision is 2.
	unsigned int remainder[64];
	for (int i = 0; i < precision; ++i) {
		remainder[i] = 0;
		result[i] = 0;
	}
	int const bits = BitLength(divisor, precision);
	// 1 << (bits mod 32); 0 when bits + 1 is 0, which a divisor that is
	// not 0 never gives.
	unsigned int mask = bits + 1 == 0 ? 0 : 1u << (static_cast<unsigned int>(bits) & 31);
	unsigned int const start = static_cast<unsigned int>(bits - 1);
	remainder[start >> 5] |= 1u << (start & 31);
	int word = (bits + 32) / 32 - 1;
	if (bits == 0) {
		return 0;
	}
	for (int left = bits; left != 0; --left) {
		ShiftLeft(remainder, 1, precision); // 0x5C67A0
		if (!Below(remainder, divisor, precision)) {
			// Taken off 16 bits at a time; the last borrow is dropped.
			unsigned int borrow = 0;
			for (int i = 0; i < 2 * precision; ++i) {
				unsigned int const value = Digit(remainder, i) - Digit(divisor, i) - borrow;
				SetDigit(remainder, i, value);
				borrow = (value >> 16) & 1;
			}
			result[word] |= mask;
		}
		mask >>= 1;
		if (mask == 0) {
			mask = 0x80000000u;
			--word;
		}
	}
	return 0;
}

// gamemd 0x5C7DB0 XMP::MultiplyAdd(unsigned int *, int, unsigned int const *, unsigned int, int) (?)
void MultiplyAdd(unsigned int * number, int at, unsigned int const * source, unsigned int digit, int count)
{
	unsigned int carry = 0;
	unsigned int const factor = digit & 0xFFFFu;
	for (int i = 0; i < count; ++i) {
		unsigned int const value = Digit(source, i) * factor + Digit(number, at + i) + carry;
		SetDigit(number, at + i, value);
		carry = value >> 16;
	}
	int const last = count > 0 ? at + count : at;
	SetDigit(number, last, Digit(number, last) + carry);
}

// gamemd 0x5C7EC0 XMP::StageModulus(unsigned int const *, int) (?)
int StageModulus(unsigned int const * modulus, int precision)
{
	for (int i = 0; i < precision; ++i) {
		Modulus[i] = modulus[i];
	}
	ModulusBits = BitLength(Modulus, precision);
	ModulusDigits = (ModulusBits + 15) / 16;
	// The top two dwords; below a one-dword modulus the last dword of
	// ReciprocalValue is read (0: it is only ever cleared).
	int const top = Significant(Modulus, precision);
	ModulusTop[0] = ModulusWord(top - 2);
	ModulusTop[1] = ModulusWord(top - 1);
	ReciprocalShift = BitLength(ModulusTop, 2) - 32;
	ShiftRight(ModulusTop, ReciprocalShift, 2);         // 0x5C6660
	Reciprocal(ReciprocalValue, ModulusTop, 2);         // 0x5C7990, its answer unread
	ShiftRight(ReciprocalValue, 1, 2);
	ReciprocalShift = (ReciprocalShift + 15) % 16 + 1; // the remainder toward zero
	Increment(ReciprocalValue, 2);
	if (BitLength(ReciprocalValue, 2) > 32) {
		ShiftRight(ReciprocalValue, 1, 2);
		--ReciprocalShift;
	}
	ReciprocalLow = static_cast<unsigned short>(ReciprocalValue[0]);
	ReciprocalHigh = static_cast<unsigned short>(ReciprocalValue[0] >> 16);
	return 0;
}

// gamemd 0x5C80A0 XMP::ModMultiply(unsigned int *, unsigned int const *, unsigned int const *, int) (?)
int ModMultiply(unsigned int * result, unsigned int const * first, unsigned int const * second, int precision)
{
	int const digits = 2 * precision;
	for (int i = 0; i < digits; ++i) {
		Product[i] = 0;
	}
	for (int i = 0; i < digits; ++i) {
		MultiplyAdd(Product, i, first, Digit(second, i), digits); // 0x5C7DB0
	}
	int const words = digits + 1;
	Product[digits] = 0;
	int const top = 2 * Significant(Product, words);
	if (top >= ModulusDigits) {
		// The product is complemented (one added, every bit flipped, one
		// added again: ~P), so each quotient digit times the modulus is
		// added rather than taken off.
		Increment(Product, words);
		Complement(Product, words);
		Increment(Product, words);
		int head = top + 1;
		int at = top + 1 - ModulusDigits;
		unsigned int const low = ReciprocalLow;
		unsigned int const high = ReciprocalHigh;
		for (int left = top - ModulusDigits + 1; left != 0; --left) {
			// The top three digits, complemented back.
			unsigned int const third = (~ProductDigit(head - 1)) & 0xFFFFu;
			unsigned int const second16 = (~ProductDigit(head - 2)) & 0xFFFFu;
			unsigned int const first16 = ((~ProductDigit(head - 3)) & 0xFFFFu) + 1;
			--head;
			--at;
			// The quotient estimate, in 32-bit arithmetic that wraps.
			unsigned int const a = (second16 * low + 0x10000u) >> 1;
			unsigned int const b = (first16 * high) >> 1;
			unsigned int const c = (second16 * high) >> 1;
			unsigned int const sum = ((b + a + 1) >> 16) + c;
			unsigned int const d = (third * low) >> 1;
			unsigned int quotient = ((sum + d + 1) >> 14) + third * high * 2;
			quotient >>= static_cast<unsigned int>(ReciprocalShift) & 31;
			if (quotient >= 0xFFFFu) {
				quotient = 0xFFFFu;
			} else if ((quotient & 0xFFFFu) == 0) {
				continue;
			}
			unsigned int carry = 0;
			for (int j = 0; j < digits; ++j) {
				unsigned int const value = Digit(Modulus, j) * quotient + Digit(Product, at + j) + carry;
				SetDigit(Product, at + j, value);
				carry = value >> 16;
			}
			SetDigit(Product, at + digits, Digit(Product, at + digits) + carry);
			if ((Digit(Product, head) & 0x8000u) == 0) {
				// One modulus too many: taken off again.
				unsigned int borrow = 0;
				for (int j = 0; j < digits; ++j) {
					unsigned int const value = Digit(Product, at + j) - Digit(Modulus, j) - borrow;
					SetDigit(Product, at + j, value);
					borrow = (value >> 16) & 1;
				}
				if (digits != 0 && borrow != 0) {
					SetDigit(Product, head, Digit(Product, head) - 1);
				}
			}
		}
		// Back from the complement over the low `precision` dwords: every
		// bit flipped, one added and one taken off again.
		Complement(Product, precision);
		Increment(Product, precision);
		Decrement(Product, precision);
	}
	for (int i = 0; i < precision; ++i) {
		result[i] = Product[i];
	}
	return 0;
}

// gamemd 0x5C8500 XMP::ExponentMod(unsigned int *, unsigned int const *, unsigned int const *, unsigned int const *, int) (?)
int ExponentMod(unsigned int * answer, unsigned int const * base, unsigned int const * exponent,
	unsigned int const * modulus, int precision)
{
	for (int i = 0; i < precision; ++i) {
		answer[i] = 0;
	}
	answer[0] = 1;
	if constexpr (Fixes::Enabled) {
		// FIX XmpPrecisionBound: the routines' buffers hold 64 dwords (the
		// callers pass 0x40); the executable writes past them for a larger
		// precision and reads before the numbers for one below 1; this
		// answers 0 then.
		if (precision < 1 || precision > 64) {
			return 0;
		}
	}
	if (exponent[0] == 0 && Significant(exponent, precision) <= 1) {
		if (base[0] == 0 && Significant(base, precision) <= 1) {
			return -1;
		}
		return 0;
	}
	if (modulus[0] == 0 && Significant(modulus, precision) <= 1) {
		return -2;
	}
	if (!Below(base, modulus, precision)) {
		return -3;
	}
	if (!Below(exponent, modulus, precision)) {
		return -4;
	}
	int const words = Significant(modulus, precision);
	if (StageModulus(modulus, words) != 0) { // 0x5C7EC0
		return -5;
	}
	int bits = BitLength(exponent, words);
	int index = (bits + 31) / 32;
	if (index == 0) {
		// Without clearing the staged state.
		return 0;
	}
	unsigned int mask = bits == 0 ? 0 : 1u << (static_cast<unsigned int>(bits - 1) & 31);
	--index;
	for (int i = 0; i < words; ++i) {
		answer[i] = base[i];
	}
	mask >>= 1;
	if (mask == 0) {
		mask = 0x80000000u;
		--index;
	}
	// A stack buffer of 0x100 bytes.
	unsigned int square[64];
	for (int left = bits - 1; left != 0; --left) {
		ModMultiply(square, answer, answer, words); // 0x5C80A0
		if ((exponent[index] & mask) != 0) {
			ModMultiply(answer, square, base, words);
		} else {
			for (int i = 0; i < words; ++i) {
				answer[i] = square[i];
			}
		}
		mask >>= 1;
		if (mask == 0) {
			mask = 0x80000000u;
			--index;
		}
	}
	// The staged state cleared (the modulus and the product as far as
	// the modulus went).
	for (int i = 0; i < words; ++i) {
		Modulus[i] = 0;
		Product[i] = 0;
	}
	ModulusBits = 0;
	ReciprocalShift = 0;
	ReciprocalLow = 0;
	ReciprocalHigh = 0;
	ModulusDigits = 0;
	for (int i = 0; i < 4; ++i) {
		ReciprocalValue[i] = 0;
		ModulusTop[i] = 0;
	}
	return 0;
}

// gamemd 0x5C6960 XMP::SignificantBits(unsigned int const *, int) (?)
int SignificantBits(unsigned int const * number, int precision)
{
	// The loop the other routines inline. With a precision below 1 the
	// executable reads below the number (dwords before it until a non-zero
	// one); here that is 0.
	return BitLength(number, precision);
}

// gamemd 0x5C6490 XMP::ToSignedBytes(unsigned char *, unsigned int const *, int) (?)
int ToSignedBytes(unsigned char * dest, unsigned int const * number, int precision)
{
	unsigned char const * const bytes = reinterpret_cast<unsigned char const *>(number);
	// The sign is the top dword's ...
	bool const negative = static_cast<int>(number[precision - 1]) < 0;
	unsigned char const sign = negative ? 0xFF : 0x00;
	// ... but the walk starts at byte precision - 1: the precision is taken
	// as a byte count here, so with the dword count every caller passes
	// only the low quarter of the number is written (2^32 in two dwords
	// comes out as one 0 byte).
	unsigned char const * at = bytes + precision - 1;
	while (at > bytes && *at == sign) {
		--at;
	}
	int count = 0;
	// A sign byte goes first when the top byte left would read with the
	// other sign.
	bool const top = (*at & 0x80) != 0;
	if ((top && !negative) || (!top && negative)) {
		dest[0] = sign;
		count = 1;
	}
	dest[count++] = *at;
	while (at != bytes) {
		--at;
		dest[count++] = *at;
	}
	return count;
}

// gamemd 0x5C62B0 XMP::EncodeInteger(unsigned char *, unsigned int const *, int) (?)
int EncodeInteger(unsigned char * dest, unsigned int const * number, int precision)
{
	// The executable's stack buffer is 0x104 bytes (a precision above
	// 0x103 would run past it); here it grows with the precision.
	std::vector<unsigned char> bytes(precision + 1 > 0x104 ? precision + 1 : 0x104);
	unsigned int const count = static_cast<unsigned int>(ToSignedBytes(bytes.data(), number, precision));
	dest[0] = 2; // INTEGER
	int at; // the last length byte
	if (count <= 0x7F) {
		dest[1] = static_cast<unsigned char>(count);
		at = 1;
	} else {
		// The long form: 0x80 with the number of length bytes, then the
		// length, most significant byte first (the count is worked out
		// twice).
		int size = 4;
		for (int shift = 24; shift != -8; shift -= 8, --size) {
			if ((count >> shift) != 0) {
				break;
			}
		}
		dest[1] = static_cast<unsigned char>(0x80 | size);
		at = 1;
		for (int left = size; left != 0; --left) {
			dest[++at] = static_cast<unsigned char>(count >> (8 * (left - 1)));
		}
	}
	std::memcpy(dest + at + 1, bytes.data(), count); // rep movsd / movsb
	return static_cast<int>(count) + 1 + at;
}

// gamemd 0x5C6370 XMP::DecodeInteger(unsigned int *, unsigned char const *, int) (?)
void DecodeInteger(unsigned int * number, unsigned char const * der, int precision)
{
	if (der[0] != 2) { // not an INTEGER: the number is left alone
		return;
	}
	unsigned char const * at = der + 1;
	unsigned int length = *at;
	++at;
	if ((length & 0x80) != 0) {
		int const size = static_cast<int>(length & 0x7F);
		if (size > 2) {
			return;
		}
		// Sizes 0 and 1 both read one length byte.
		length = *at;
		++at;
		if (size > 1) {
			length = length << 8 | *at;
			++at;
		}
	}
	unsigned int const room = static_cast<unsigned int>(precision) * 4;
	if (length > room) { // too long: left alone
		return;
	}
	// The first content byte's sign fills the top (read even when the
	// length is 0), then the bytes go in from the top down: the number is
	// the big-endian text reversed.
	unsigned char const fill = (*at & 0x80) != 0 ? 0xFF : 0x00;
	unsigned char * out = reinterpret_cast<unsigned char *>(number) + room;
	for (int left = static_cast<int>(room - length); left > 0; --left) {
		*--out = fill;
	}
	for (int left = static_cast<int>(length); left > 0; --left) {
		*--out = *at++;
	}
}

// gamemd 0x5C6230 XMP::EncodeLength(unsigned char *, unsigned int) (?)
int EncodeLength(unsigned char * dest, unsigned int length)
{
	if (length < 0x80) {
		dest[0] = static_cast<unsigned char>(length);
		return 1;
	}
	// The count of significant bytes, from the top byte down (at least
	// one: the length is 0x80 or more).
	unsigned char size = 4;
	for (int shift = 24; shift != -8; shift -= 8, --size) {
		if ((length >> shift) != 0) {
			break;
		}
	}
	dest[0] = static_cast<unsigned char>(size | 0x80);
	// Counted again for the bytes.
	int left = 4;
	for (int shift = 24; shift != -8; shift -= 8, --left) {
		if ((length >> shift) != 0) {
			break;
		}
	}
	int at = 1;
	for (int shift = left * 8; left != 0; --left) {
		shift -= 8;
		dest[at++] = static_cast<unsigned char>(length >> shift);
	}
	return at;
}

// gamemd 0x5C69C0 XMP::Move(unsigned int *, unsigned int const *, int) (?)
void Move(unsigned int * dest, unsigned int const * source, int count)
{
	for (unsigned int left = static_cast<unsigned int>(count); left != 0; --left) { // rep movsd
		*dest++ = *source++;
	}
}

} // namespace XMP
