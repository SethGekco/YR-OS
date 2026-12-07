#include "runtime/xmp.h"

#include "runtime/fixes.h"
#include "runtime/pkey.h"
#include "runtime/primes.h"
#include "runtime/straw.h"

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

// Modelling: the executable's stack numbers are 0x100 bytes (64 dwords),
// which a precision above 64 would run past; here they grow with the
// precision. No mod sees the difference: every caller passes 64 (0x40).
int Room(int precision)
{
	return precision > 64 ? precision : 64;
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
	UnstageModulus(words); // inlined: 0x5C83C0
	return 0;
}

// gamemd 0x5C6960 XMP::SignificantBits(unsigned int const *, int) (?)
int SignificantBits(unsigned int const * number, int precision)
{
	// The loop the other routines inline. With a precision below 1 the
	// executable reads below the number (dwords before it until a non-zero
	// one), as Significant does here (FIX XMPSignificantBelow: 0).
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

// ---- The rest of the library (wave 26, w26a06), in address order -------

// gamemd 0x5C61F0 XMP::EqualsValue(unsigned int const *, unsigned int, int) (?)
bool EqualsValue(unsigned int const * number, unsigned int value, int precision)
{
	return number[0] == value && Significant(number, precision) <= 1;
}

// gamemd 0x5C63F0 XMP::EncodeBytes(unsigned char *, int, unsigned int const *, int) (?)
int EncodeBytes(unsigned char * dest, int size, unsigned int const * number, int precision)
{
	unsigned char const * const bytes = reinterpret_cast<unsigned char const *>(number);
	unsigned int const length = static_cast<unsigned int>(precision) * 4;
	unsigned int const wanted = static_cast<unsigned int>(size);
	unsigned char const sign = static_cast<int>(number[precision - 1]) < 0 ? 0xFF : 0x00;
	// The fill count unsigned (rep stosd / stosb): a size below the
	// number's bytes fills on past the destination, as in the executable.
	for (unsigned int left = wanted - length; left != 0; --left) {
		*dest++ = sign;
	}
	unsigned int const count = wanted < length ? wanted : length;
	for (unsigned int i = 0; i < count; ++i) {
		*dest++ = bytes[count - 1 - i];
	}
	return size;
}

// gamemd 0x5C6500 XMP::DecodeSigned(unsigned int *, unsigned char const *, int, int) (?)
void DecodeSigned(unsigned int * number, unsigned char const * text, int length, int precision)
{
	unsigned char const fill = (text[0] & 0x80) != 0 ? 0xFF : 0x00;
	unsigned char * out = reinterpret_cast<unsigned char *>(number) + precision * 4;
	for (int left = precision * 4 - length; left > 0; --left) {
		*--out = fill;
	}
	for (int left = length; left > 0; --left) {
		*--out = *text++;
	}
}

// gamemd 0x5C6550 XMP::DecodeUnsigned(unsigned int *, unsigned char const *, int, int) (?)
void DecodeUnsigned(unsigned int * number, unsigned char const * text, int length, int precision)
{
	unsigned char * out = reinterpret_cast<unsigned char *>(number) + precision * 4;
	for (int left = precision * 4 - length; left > 0; --left) {
		*--out = 0;
	}
	for (int left = length; left > 0; --left) {
		*--out = *text++;
	}
}

// gamemd 0x5C6590 XMP::Significant(unsigned int const *, int) (?)
int Significant(unsigned int const * number, int precision)
{
	if constexpr (Fixes::Enabled) {
		// FIX XMPSignificantBelow: with a precision below 1 the executable
		// reads the dwords below the number until one is not zero (a
		// fault when it walks off the memory), answering the count it
		// reached; this answers the precision.
		if (precision < 1) {
			return precision;
		}
	}
	int count = precision;
	while (number[count - 1] == 0) {
		if (--count == 0) {
			break;
		}
	}
	return count;
}

// gamemd 0x5C65B0 XMP::Increment(unsigned int *, int) (?)
void Increment(unsigned int * number, int precision)
{
	int left = precision;
	for (;;) {
		if (++*number != 0) {
			return;
		}
		++number;
		if (--left == 0) {
			return;
		}
	}
}

// gamemd 0x5C65D0 XMP::Decrement(unsigned int *, int) (?)
void Decrement(unsigned int * number, int precision)
{
	int left = precision;
	for (;;) {
		if ((*number)-- != 0) {
			return;
		}
		++number;
		if (--left == 0) {
			return;
		}
	}
}

// gamemd 0x5C65F0 XMP::Negate(unsigned int *, int) (?)
void Negate(unsigned int * number, int precision)
{
	Complement(number, precision); // inlined: 0x5C6920
	Increment(number, precision);  // inlined: 0x5C65B0
}

// gamemd 0x5C6620 XMP::Absolute(unsigned int *, int) (?)
void Absolute(unsigned int * number, int precision)
{
	if (static_cast<int>(number[precision - 1]) < 0) {
		Negate(number, precision); // inlined: 0x5C65F0
	}
}

// gamemd 0x5C68E0 XMP::RotateLeft(unsigned int *, bool, int) (?)
bool RotateLeft(unsigned int * number, bool carry, int precision)
{
	for (int left = precision; left != 0; --left, ++number) {
		unsigned int const value = *number;
		bool const out = (value >> 31) != 0;
		*number = value << 1 | (carry ? 1u : 0u);
		carry = out;
	}
	return carry;
}

// gamemd 0x5C6920 XMP::Complement(unsigned int *, int) (?)
void Complement(unsigned int * number, int precision)
{
	for (int left = precision; left > 0; --left, ++number) {
		*number = ~*number;
	}
}

// gamemd 0x5C69A0 XMP::NonZeroBytes(unsigned int const *, int) (?)
int NonZeroBytes(unsigned int const * number, int precision)
{
	unsigned char const * const bytes = reinterpret_cast<unsigned char const *>(number);
	unsigned int const size = static_cast<unsigned int>(precision) << 2;
	unsigned int count = 0;
	while (count < size && bytes[count] != 0) {
		++count;
	}
	return static_cast<int>(count);
}

// gamemd 0x5C69E0 XMP::Compare(unsigned int const *, unsigned int const *, int) (?)
int Compare(unsigned int const * first, unsigned int const * second, int precision)
{
	// From the top dword down; with a precision below 1 the executable
	// reads on below the numbers until two dwords differ.
	int left = precision;
	unsigned int const * a = first + precision - 1;
	unsigned int const * b = second + precision - 1;
	for (;;) {
		if (*a < *b) {
			return -1;
		}
		if (*a > *b) {
			return 1;
		}
		if (--left == 0) {
			return 0;
		}
		--a;
		--b;
	}
}

// gamemd 0x5C6A30 XMP::Add(unsigned int *, unsigned int const *, unsigned int const *, bool, int) (?)
bool Add(unsigned int * result, unsigned int const * first, unsigned int const * second, bool carry, int precision)
{
	for (int left = precision; left != 0; --left) {
		unsigned int const a = *first++;
		unsigned int const sum = *second++ + a;
		unsigned int const total = sum + (carry ? 1u : 0u);
		carry = sum < a || (carry && total == 0);
		*result++ = total;
	}
	return carry;
}

// gamemd 0x5C6AA0 XMP::AddValue(unsigned int *, unsigned int const *, unsigned int, bool, int) (?)
bool AddValue(unsigned int * result, unsigned int const * number, unsigned int value, bool carry, int precision)
{
	for (int left = precision; left != 0; --left) {
		unsigned int const a = *number++;
		unsigned int const sum = value + a;
		unsigned int const total = sum + (carry ? 1u : 0u);
		carry = sum < a || (carry && total == 0);
		*result++ = total;
		value = 0;
	}
	return carry;
}

// gamemd 0x5C6B00 XMP::Subtract(unsigned int *, unsigned int const *, unsigned int const *, bool, int) (?)
bool Subtract(unsigned int * result, unsigned int const * first, unsigned int const * second, bool borrow,
	int precision)
{
	int const digits = 2 * precision;
	for (int i = 0; i != digits; ++i) {
		unsigned int const value = Digit(first, i) - Digit(second, i) - (borrow ? 1u : 0u);
		SetDigit(result, i, value);
		borrow = ((value >> 16) & 1) != 0;
	}
	return borrow;
}

// gamemd 0x5C6B60 XMP::SubtractValue(unsigned int *, unsigned int const *, unsigned int, bool, int) (?)
bool SubtractValue(unsigned int * result, unsigned int const * number, unsigned int value, bool borrow,
	int precision)
{
	int const digits = 2 * precision;
	unsigned int taken = value & 0xFFFFu;
	for (int i = 0; i != digits; ++i) {
		unsigned int const digit = Digit(number, i) - taken - (borrow ? 1u : 0u);
		SetDigit(result, i, digit);
		borrow = ((digit >> 16) & 1) != 0;
		taken = 0;
	}
	return borrow;
}

// gamemd 0x5C6BC0 XMP::Multiply(unsigned int *, unsigned int const *, unsigned int const *, int) (?)
int Multiply(unsigned int * result, unsigned int const * first, unsigned int const * second, int precision)
{
	for (int i = 0; i < precision; ++i) { // rep stosd
		result[i] = 0;
	}
	result[0] = 0;
	if (EqualsValue(first, 0, precision)) { // in line
		return 0;
	}
	if (EqualsValue(second, 0, precision)) {
		return 0;
	}
	int const bits = BitLength(second, precision);
	int const words = (bits + 31) / 32;
	if (words == 0 || bits == 0) {
		return 0;
	}
	unsigned int mask = 1u << (static_cast<unsigned int>(bits - 1) & 31);
	unsigned int const * word = second + words - 1;
	for (int left = bits; left != 0; --left) {
		ShiftLeft(result, 1, precision); // 0x5C67A0
		if ((*word & mask) != 0) {
			Add(result, result, first, false, precision); // inlined: 0x5C6A30, the carry lost
		}
		mask >>= 1;
		if (mask == 0) {
			mask = 0x80000000u;
			--word;
		}
	}
	return 0;
}

// gamemd 0x5C6D90 XMP::MultiplyDigit(unsigned int *, unsigned int const *, unsigned short, int) (?)
int MultiplyDigit(unsigned int * result, unsigned int const * number, unsigned short multiplier, int precision)
{
	// movsx, then imul: the low 32 bits of digit * (signed multiplier).
	unsigned int const factor = static_cast<unsigned int>(static_cast<int>(static_cast<short>(multiplier)));
	unsigned int carry = 0;
	for (int i = 0; i < 2 * precision; ++i) {
		unsigned int const value = Digit(number, i) * factor + carry;
		SetDigit(result, i, value);
		carry = value >> 16;
	}
	return 0;
}

// gamemd 0x5C6DD0 XMP::SignedMultiplyDigit(unsigned int *, unsigned int const *, short, int) (?)
int SignedMultiplyDigit(unsigned int * result, unsigned int const * number, short multiplier, int precision)
{
	// neg, then movsx of the low 16 bits: -32,768 stays -32,768.
	unsigned short const negated = static_cast<unsigned short>(-static_cast<int>(multiplier));
	if (static_cast<int>(number[precision - 1]) < 0) {
		std::vector<unsigned int> positive(static_cast<std::size_t>(Room(precision)));
		for (int i = 0; i < precision; ++i) { // rep movsd
			positive[static_cast<std::size_t>(i)] = number[i];
		}
		Negate(positive.data(), precision); // inlined: 0x5C65F0
		if (multiplier < 0) {
			MultiplyDigit(result, positive.data(), negated, precision); // inlined: 0x5C6D90
			return 0;
		}
		MultiplyDigit(result, positive.data(), static_cast<unsigned short>(multiplier), precision);
		Negate(result, precision);
		return 0;
	}
	if (multiplier < 0) {
		MultiplyDigit(result, number, negated, precision);
		Negate(result, precision);
		return 0;
	}
	MultiplyDigit(result, number, static_cast<unsigned short>(multiplier), precision);
	return 0;
}

// gamemd 0x5C6FE0 XMP::SignedMultiply(unsigned int *, unsigned int const *, unsigned int const *, int) (?)
int SignedMultiply(unsigned int * result, unsigned int const * first, unsigned int const * second, int precision)
{
	std::size_t const room = static_cast<std::size_t>(Room(precision));
	std::vector<unsigned int> positiveFirst(room);  // the stack's 0x100 bytes at -0x100
	std::vector<unsigned int> positiveSecond(room); // and at -0x200
	auto const copyNegated = [precision](std::vector<unsigned int> & to, unsigned int const * from) {
		for (int i = 0; i < precision; ++i) { // rep movsd
			to[static_cast<std::size_t>(i)] = from[i];
		}
		Negate(to.data(), precision); // in line
	};
	if (static_cast<int>(first[precision - 1]) < 0) {
		for (int i = 0; i < precision; ++i) {
			positiveFirst[static_cast<std::size_t>(i)] = first[i];
		}
		Complement(positiveFirst.data(), precision); // in line
		Increment(positiveFirst.data(), precision);  // 0x5C65B0, the one call
		if (static_cast<int>(second[precision - 1]) < 0) {
			copyNegated(positiveSecond, second);
			Multiply(result, positiveFirst.data(), positiveSecond.data(), precision); // 0x5C6BC0
			return 0;
		}
		Multiply(result, positiveFirst.data(), second, precision);
		Negate(result, precision); // in line
		return 0;
	}
	if (static_cast<int>(second[precision - 1]) < 0) {
		copyNegated(positiveSecond, second);
		Multiply(result, first, positiveSecond.data(), precision);
		Negate(result, precision);
		return 0;
	}
	Multiply(result, first, second, precision);
	return 0;
}

// gamemd 0x5C71E0 XMP::DivideDigit(unsigned int *, unsigned int const *, unsigned short, int) (?)
unsigned short DivideDigit(unsigned int * quotient, unsigned int const * dividend, unsigned short divisor,
	int precision)
{
	if (divisor == 0) {
		return 0; // AX cleared, the quotient left alone
	}
	for (int i = 0; i < precision; ++i) { // rep stosd
		quotient[i] = 0;
	}
	quotient[0] = 0;
	int const bits = BitLength(dividend, precision);
	int const words = (bits + 31) / 32;
	if (words == 0 || bits == 0) {
		return 0;
	}
	unsigned int mask = 1u << (static_cast<unsigned int>(bits - 1) & 31);
	unsigned int * word = quotient + words - 1;
	unsigned int const * source = dividend + words - 1; // read beside `word`
	unsigned short remainder = 0;
	for (int left = bits; left != 0; --left) {
		// 16 bits (cmp cx, si): a remainder of 0x8000 or more loses its
		// top bit here.
		remainder = static_cast<unsigned short>(remainder << 1);
		if ((*source & mask) != 0) {
			++remainder;
		}
		if (remainder >= divisor) {
			remainder = static_cast<unsigned short>(remainder - divisor);
			*word |= mask;
		}
		mask >>= 1;
		if (mask == 0) {
			mask = 0x80000000u;
			--word;
			--source;
		}
	}
	return remainder;
}

// gamemd 0x5C7310 XMP::Divide(unsigned int *, unsigned int *, unsigned int const *, unsigned int const *, int) (?)
int Divide(unsigned int * remainder, unsigned int * quotient, unsigned int const * dividend,
	unsigned int const * divisor, int precision)
{
	if (EqualsValue(divisor, 0, precision)) { // in line
		return -1;
	}
	for (int i = 0; i < precision; ++i) { // rep stosd
		remainder[i] = 0;
	}
	remainder[0] = 0;
	for (int i = 0; i < precision; ++i) {
		quotient[i] = 0;
	}
	quotient[0] = 0;
	int const bits = BitLength(dividend, precision);
	int const words = (bits + 31) / 32;
	if (words == 0 || bits == 0) {
		return 0;
	}
	unsigned int mask = 1u << (static_cast<unsigned int>(bits - 1) & 31);
	unsigned int * word = quotient + words - 1;
	unsigned int const * source = dividend + words - 1;
	for (int left = bits; left != 0; --left) {
		ShiftLeft(remainder, 1, precision); // 0x5C67A0
		if ((*source & mask) != 0) {
			Increment(remainder, precision); // inlined: 0x5C65B0
		}
		if (!Below(remainder, divisor, precision)) {
			Subtract(remainder, remainder, divisor, false, precision); // inlined: 0x5C6B00, the borrow dropped
			*word |= mask;
		}
		mask >>= 1;
		if (mask == 0) {
			mask = 0x80000000u;
			--word;
			--source;
		}
	}
	return 0;
}

// gamemd 0x5C7520 XMP::SignedDivide(unsigned int *, unsigned int *, unsigned int const *, unsigned int const *, int) (?)
// gamemd 0x5C7690 XMP::SignedDivide(unsigned int *, unsigned int *, unsigned int const *, unsigned int const *, int) (?) (no function starts there: part of 0x5C7520)
void SignedDivide(unsigned int * remainder, unsigned int * quotient, unsigned int const * dividend,
	unsigned int const * divisor, int precision)
{
	std::size_t const room = static_cast<std::size_t>(Room(precision));
	std::vector<unsigned int> positiveDividend(room);
	std::vector<unsigned int> positiveDivisor(room);
	for (int i = 0; i < precision; ++i) { // rep movsd, both
		positiveDividend[static_cast<std::size_t>(i)] = dividend[i];
	}
	for (int i = 0; i < precision; ++i) {
		positiveDivisor[static_cast<std::size_t>(i)] = divisor[i];
	}
	bool negative = false;
	if (static_cast<int>(positiveDividend[static_cast<std::size_t>(precision - 1)]) < 0) {
		Negate(positiveDividend.data(), precision); // in line
		negative = true;
	}
	if (static_cast<int>(positiveDivisor[static_cast<std::size_t>(precision - 1)]) < 0) {
		Negate(positiveDivisor.data(), precision);
		negative = !negative;
	}
	Divide(remainder, quotient, positiveDividend.data(), positiveDivisor.data(), precision); // 0x5C7310
	if (!negative) {
		return;
	}
	Negate(quotient, precision);
	if (EqualsValue(remainder, 0, precision)) { // in line
		return;
	}
	// The tail the ledger cut off as 0x5C7690.
	Decrement(quotient, precision); // in line
	Negate(remainder, precision);
	Add(remainder, remainder, positiveDivisor.data(), false, precision); // in line, the carry lost
}

// gamemd 0x5C7740 XMP::InverseMod(unsigned int *, unsigned int const *, unsigned int const *, int) (?)
void InverseMod(unsigned int * result, unsigned int const * number, unsigned int const * modulus, int precision)
{
	std::size_t const room = static_cast<std::size_t>(Room(precision));
	std::vector<unsigned int> remainders(3 * room);   // -0x300 .. -0x100 on the stack
	std::vector<unsigned int> coefficients(3 * room); // -0x700 .. -0x500
	std::vector<unsigned int> quotient(room);         // -0x400
	auto const g = [&](int k) { return remainders.data() + static_cast<std::size_t>(k) * room; };
	auto const v = [&](int k) { return coefficients.data() + static_cast<std::size_t>(k) * room; };
	for (int i = 0; i < precision; ++i) { // rep movsd
		g(0)[i] = modulus[i];
		g(1)[i] = number[i];
	}
	for (int i = 0; i < precision; ++i) { // rep stosd
		v(0)[i] = 0;
		v(1)[i] = 0;
	}
	v(0)[0] = 0;
	v(1)[0] = 1;
	for (int i = 1;; ++i) {
		unsigned int * const current = g(i % 3);
		if (EqualsValue(current, 0, precision)) { // in line
			unsigned int * const last = v((i - 1) % 3);
			if (static_cast<int>(last[precision - 1]) < 0) {
				Add(last, last, modulus, false, precision); // in line, the carry lost
			}
			for (int j = 0; j < precision; ++j) { // rep movsd
				result[j] = last[j];
			}
			return;
		}
		Divide(g((i + 1) % 3), quotient.data(), g((i - 1) % 3), current, precision); // 0x5C7310
		// The product is made in the caller's result.
		Multiply(result, v(i % 3), quotient.data(), precision); // 0x5C6BC0
		Subtract(v((i + 1) % 3), v((i - 1) % 3), result, false, precision); // in line
	}
}

namespace {

// The CRT's character tests and toupper (0x7C99B4, 0x7C998C, 0x7C97D3)
// for the ASCII the "C" locale knows.
bool IsDigitCharacter(int c)
{
	return c >= '0' && c <= '9';
}

bool IsHexCharacter(int c)
{
	return IsDigitCharacter(c) || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F');
}

int UpperCharacter(int c)
{
	return c >= 'a' && c <= 'z' ? c - 'a' + 'A' : c;
}

} // namespace

// gamemd 0x5C7BA0 XMP::DecodeText(char const *, unsigned int *, int) (?)
void DecodeText(char const * text, unsigned int * number, int precision)
{
	for (int left = precision; left != 0; --left) { // rep stosd
		number[precision - left] = 0;
	}
	number[0] = 0;
	if (text == nullptr) {
		return;
	}
	std::size_t const length = std::strlen(text); // repne scasb
	if (length == 0) {
		return;
	}
	unsigned int base = 10;
	switch (UpperCharacter(static_cast<signed char>(text[length - 1]))) { // 0x7C97D3
	case 'B':
		base = 2;
		break;
	case 'H':
		base = 16;
		break;
	case 'O':
		base = 8;
		break;
	default:
		break;
	}
	char const sign = text[0];
	char const * at = text;
	if (sign == '-') {
		++at;
	}
	while (*at != 0) {
		int const c = static_cast<signed char>(*at++);
		if (c == ',') {
			continue;
		}
		if (!IsHexCharacter(c)) { // 0x7C99B4
			break;
		}
		unsigned int digit;
		if (!IsDigitCharacter(c)) { // 0x7C998C
			digit = static_cast<unsigned char>(UpperCharacter(c) - 'A') + 10u;
		} else {
			digit = static_cast<unsigned int>(c - '0');
		}
		if (digit >= base) {
			break;
		}
		MultiplyDigit(number, number, static_cast<unsigned short>(base), precision); // inlined: 0x5C6D90
		AddValue(number, number, digit, false, precision);                            // inlined: 0x5C6AA0
	}
	if (sign == '-') {
		Negate(number, precision); // in line
	}
}

// gamemd 0x5C7E00 XMP::MultiplyDouble(unsigned int *, unsigned int const *, unsigned int const *, int) (?)
void MultiplyDouble(unsigned int * result, unsigned int const * first, unsigned int const * second, int precision)
{
	int const digits = 2 * precision;
	for (int i = 0; i < digits; ++i) { // rep stosd, 2 * precision dwords
		result[i] = 0;
	}
	result[0] = 0;
	for (int i = 0; i < digits; ++i) {
		MultiplyAdd(result, i, first, Digit(second, i), digits); // inlined: 0x5C7DB0
	}
}

// gamemd 0x5C83C0 XMP::UnstageModulus(int) (?)
void UnstageModulus(int precision)
{
	for (int i = 0; i < precision; ++i) { // rep stosd
		Modulus[i] = 0;
	}
	ModulusBits = 0;
	Modulus[0] = 0;
	for (int i = 0; i < precision; ++i) {
		Product[i] = 0;
	}
	ReciprocalShift = 0;
	ReciprocalLow = 0;
	for (int i = 0; i < 4; ++i) {
		ReciprocalValue[i] = 0;
		ModulusTop[i] = 0;
	}
	Product[0] = 0;
	ReciprocalHigh = 0;
	ModulusDigits = 0;
}

// gamemd 0x5C8470 XMP::QuotientEstimate(unsigned short const *) (?)
unsigned int QuotientEstimate(unsigned short const * top)
{
	unsigned int const low = ReciprocalLow;   // 0xABF5A0
	unsigned int const high = ReciprocalHigh; // 0xABF6B4
	unsigned int const third = static_cast<unsigned short>(~top[0]);
	unsigned int const second = static_cast<unsigned short>(~top[-1]);
	unsigned int const first = static_cast<unsigned short>(~top[-2]) + 1u;
	unsigned int const a = (second * low + 0x10000u) >> 1;
	unsigned int const b = (first * high) >> 1;
	unsigned int const c = (second * high) >> 1;
	unsigned int const sum = ((b + a + 1) >> 16) + c;
	unsigned int const d = (third * low) >> 1;
	unsigned int quotient = ((sum + d + 1) >> 14) + third * high * 2;
	quotient >>= static_cast<unsigned int>(ReciprocalShift) & 31; // 0xABF8C4
	if (quotient > 0xFFFEu) {
		quotient = 0xFFFFu;
	}
	return quotient;
}

// gamemd 0x5C8870 XMP::ReverseBytes(unsigned char *, int) (?)
void ReverseBytes(unsigned char * bytes, int length)
{
	for (int front = 0, back = length - 1; front < back; ++front, --back) {
		unsigned char const swap = bytes[front];
		bytes[front] = bytes[back];
		bytes[back] = swap;
	}
}

// gamemd 0x5C8890 XMP::CompareDigits(unsigned short const *, unsigned short const *) (?)
int CompareDigits(unsigned short const * first, unsigned short const * second)
{
	if (*second > *first) {
		return -1;
	}
	return *second < *first ? 1 : 0; // sbb, neg
}

// gamemd 0x5C88B0 XMP::IsSmallPrime(unsigned int const *, int) (?)
bool IsSmallPrime(unsigned int const * number, int precision)
{
	if (Significant(number, precision) > 1) { // in line
		return false;
	}
	unsigned short const * const table = Primes::Table(); // 0x82E174
	int const count = Primes::Count();                    // 0xDB7
	if (number[0] > table[count - 1]) { // 0x82FCE0, 32,719
		return false;
	}
	// bsearch in line, by the low 16 bits.
	unsigned short const key = static_cast<unsigned short>(number[0]);
	unsigned short const * low = table;
	int left = count;
	while (left > 0) {
		int const half = left / 2;
		unsigned short const * const middle = low + half;
		if (*middle > key) {
			left = half;
		} else if (*middle == key) {
			return true;
		} else {
			low = middle + 1;
			left = left - half - 1;
		}
	}
	return false;
}

// gamemd 0x5C8930 XMP::NoSmallDivisor(unsigned int const *, int) (?)
bool NoSmallDivisor(unsigned int const * number, int precision)
{
	std::vector<unsigned int> quotient(static_cast<std::size_t>(Room(precision))); // -0x100 on the stack
	unsigned short const * const table = Primes::Table(); // 0x82E174 up to 0x82FCE2
	int const count = Primes::Count();
	for (int i = 0; i < count; ++i) {
		if (DivideDigit(quotient.data(), number, table[i], precision) == 0) { // 0x5C71E0
			return false;
		}
	}
	return true;
}

// gamemd 0x5C8980 XMP::FermatTest(unsigned int const *, unsigned int, int) (?)
bool FermatTest(unsigned int const * number, unsigned int rounds, int precision)
{
	std::size_t const room = static_cast<std::size_t>(Room(precision));
	std::vector<unsigned int> less(room);   // -0x300 on the stack
	std::vector<unsigned int> base(room);   // -0x200
	std::vector<unsigned int> answer(room); // -0x100
	for (int i = 0; i < precision; ++i) { // rep movsd
		less[static_cast<std::size_t>(i)] = number[i];
	}
	Decrement(less.data(), precision); // in line
	unsigned short const * prime = Primes::Table(); // 0x82E174; read on past its end for more rounds
	for (unsigned int round = 0; round < rounds; ++round, ++prime) {
		for (int i = 0; i < precision; ++i) { // rep stosd
			base[static_cast<std::size_t>(i)] = 0;
		}
		base[0] = *prime;
		ExponentMod(answer.data(), base.data(), less.data(), number, precision); // 0x5C8500, its answer unread
		if (!EqualsValue(answer.data(), 1, precision)) { // in line
			return false;
		}
	}
	return true;
}

// gamemd 0x5C9020 XMP::IsPrime(unsigned int const *, int) (?)
bool IsPrime(unsigned int const * number, int precision)
{
	if ((number[0] & 1) == 0) { // an even number, 2 included
		return false;
	}
	// The three tests in line, each as its own function has it: the
	// binary search (a number found is prime), the division by every prime
	// of the table into a stack quotient (0x5C71E0), and Fermat's test over
	// the two words 0x82E174 and 0x82E176 (2 and 3) with ExponentMod
	// (0x5C8500) into the same stack buffer.
	if (IsSmallPrime(number, precision)) {
		return true;
	}
	if (!NoSmallDivisor(number, precision)) {
		return false;
	}
	return FermatTest(number, 2, precision);
}

// gamemd 0x5C8AB0 XMP::MillerRabin(Straw *, unsigned int const *, int, int) (?)
bool MillerRabin(Straw * random, unsigned int const * number, int rounds, int precision)
{
	// The stack frame's seven numbers in its order (RandomBits' byte past
	// a full-width draw lands in `two`, as there).
	std::size_t const room = static_cast<std::size_t>(Room(precision));
	std::vector<unsigned int> frame(7 * room);
	unsigned int * const power = frame.data();          // -0x700
	unsigned int * const less = power + room;           // -0x600, number - 1
	unsigned int * const base = less + room;            // -0x500
	unsigned int * const two = base + room;             // -0x400
	unsigned int * const lessThree = two + room;        // -0x300, number - 3
	unsigned int * const odd = lessThree + room;        // -0x200
	unsigned int * const square = odd + room;           // -0x100
	SubtractValue(less, number, 1, false, precision); // inlined: 0x5C6B60
	unsigned int shift = 0;
	unsigned int const width = static_cast<unsigned int>(precision) << 5;
	while (shift < width && (less[shift >> 5] & (1u << (shift & 31))) == 0) {
		++shift;
	}
	for (int i = 0; i < precision; ++i) { // rep movsd
		odd[i] = less[i];
	}
	ShiftRight(odd, static_cast<int>(shift), precision); // 0x5C6660
	for (int round = 0; round < rounds; ++round) {
		for (int i = 0; i < precision; ++i) { // rep stosd
			two[i] = 0;
		}
		two[0] = 2;
		Subtract(lessThree, less, two, false, precision); // inlined: 0x5C6B00
		int const bits = SignificantBits(lessThree, precision); // 0x5C6960
		do {
			RandomBits(base, random, bits, precision); // 0x5C8DD0
		} while (Compare(base, lessThree, precision) > 0); // 0x5C69E0
		Add(base, base, two, false, precision); // 0x5C6A30
		ExponentMod(power, base, odd, number, precision); // 0x5C8500
		if (EqualsValue(power, 1, precision)) { // in line
			continue;
		}
		if (Compare(power, less, precision) == 0) { // in line
			continue;
		}
		unsigned int squarings = 1;
		if (shift > 1) {
			for (;;) {
				// Quirk: the same power is squared each time, into
				// another buffer.
				ExponentMod(square, power, two, number, precision);
				if (Compare(square, less, precision) == 0) { // in line
					break;
				}
				if (EqualsValue(power, 1, precision)) { // the power, not its square
					return false;
				}
				if (++squarings >= shift) {
					break;
				}
			}
		}
		if (squarings == shift) {
			return false;
		}
	}
	return true;
}

// gamemd 0x5C8DD0 XMP::RandomBits(unsigned int *, Straw *, int, int) (?)
void RandomBits(unsigned int * result, Straw * random, int bits, int precision)
{
	int const width = precision * 32;
	if (bits >= width) {
		bits = width;
	}
	for (int i = 0; i < precision; ++i) { // rep stosd
		result[i] = 0;
	}
	result[0] = 0;
	int const bytes = bits / 8 + 1;
	random->Get(result, bytes); // slot 2
	unsigned char * const last = reinterpret_cast<unsigned char *>(result) + bytes - 1;
	unsigned int const keep = static_cast<unsigned int>(bits % 8) & 31; // shl dl, cl
	*last &= static_cast<unsigned char>(~static_cast<unsigned char>(0xFFu << keep));
}

// gamemd 0x5C8E40 XMP::RandomInRange(unsigned int *, Straw *, unsigned int const *, unsigned int const *, int) (?)
void RandomInRange(unsigned int * result, Straw * random, unsigned int const * minimum, unsigned int const * maximum,
	int precision)
{
	std::vector<unsigned int> range(static_cast<std::size_t>(Room(precision))); // -0x100 on the stack
	Subtract(range.data(), maximum, minimum, false, precision); // inlined: 0x5C6B00
	int const bits = BitLength(range.data(), precision);       // in line
	do {
		RandomBits(result, random, bits, precision); // inlined: 0x5C8DD0
	} while (Below(range.data(), result, precision)); // in line: above the range, again
	Add(result, result, minimum, false, precision); // inlined: 0x5C6A30, the carry lost
}

} // namespace XMP
