// The multiple-precision library (src/runtime/xmp.cpp) against the
// executable. Every routine is a fastcall of the executable's: the first
// two arguments in ECX and EDX, the rest on the stack, in the order our
// declarations have but for three: EncodeLength and EncodeInteger take
// their destination in EDX, after the length or number, and MultiplyAdd
// takes the destination digit's address, not the number and an index.
//
// Numbers are dword arrays of `precision` dwords (1 to 64: the executable's
// stack numbers are 0x100 bytes, which every caller's 0x40 fills); each is
// laid in a larger buffer of guard words so that a write past it shows.
//
// Not compared: ExponentMod, FermatTest and IsPrime (golden tests pin
// them), MillerRabin, RandomBits and RandomInRange (they draw from a
// Straw, an object with a vtable of the executable's).
#include "match.h"

#include "runtime/pkey.h"
#include "runtime/xmp.h"

using Match::Fastcall;
using Match::Global;

namespace {

constexpr int Room = 300; // dwords of each buffer: 2 * 64 and guards

struct Number
{
	unsigned W[Room];
};

int Any_Precision(Match::Context & c)
{
	switch (c.Random.Range(0, 3)) {
	case 0: return 64;
	case 1: return c.Random.Range(1, 4);
	default: return c.Random.Range(1, 64);
	}
}

// A number of `precision` dwords in the shapes the routines branch on:
// zero, small, negative (two's complement), a power of two, random words,
// a run of top bits; the rest of the buffer random (guards).
void Any_Number(Match::Context & c, Number & n, int precision)
{
	c.Random.Fill(n.W, sizeof n.W);
	switch (c.Random.Range(0, 7)) {
	case 0:
		for (int i = 0; i < precision; ++i)
			n.W[i] = 0;
		break;
	case 1:
		for (int i = 0; i < precision; ++i)
			n.W[i] = 0;
		n.W[0] = c.Random.Range(0, 70000);
		break;
	case 2:
		for (int i = 0; i < precision; ++i)
			n.W[i] = 0xFFFFFFFFu;
		n.W[0] = static_cast<unsigned>(-c.Random.Range(1, 70000));
		break;
	case 3: {
		for (int i = 0; i < precision; ++i)
			n.W[i] = 0;
		int const bit = c.Random.Range(0, 32 * precision - 1);
		n.W[bit / 32] = 1u << (bit % 32);
		break;
	}
	case 4: {
		// Random below a random length, zero above.
		int const words = c.Random.Range(1, precision);
		for (int i = words; i < precision; ++i)
			n.W[i] = 0;
		break;
	}
	case 5:
		if (c.Random.Chance(50))
			n.W[precision - 1] |= 0x80000000u;
		else
			n.W[precision - 1] &= 0x7FFFFFFFu;
		break;
	default:
		break; // random words throughout
	}
}

// A number that is positive and not zero (a divisor, a modulus).
void Positive_Number(Match::Context & c, Number & n, int precision)
{
	do {
		Any_Number(c, n, precision);
		n.W[precision - 1] &= 0x7FFFFFFFu;
	} while (XMP::Significant(n.W, precision) == 0);
}

void Compare(Match::Context & c, char const * what, Number const & theirs, Number const & ours)
{
	c.Expect_Bytes(what, theirs.W, ours.W, sizeof theirs.W);
}

// The staged modulus and its working numbers (0xABF59C to 0xABF8D8).
struct Stage
{
	int ModulusDigits;
	unsigned short ReciprocalLow;
	unsigned ReciprocalValue[4];
	unsigned Modulus[64];
	unsigned short ReciprocalHigh;
	int ModulusBits;
	unsigned Product[130];
	int ReciprocalShift;
	unsigned ModulusTop[4];
};

Stage Theirs_Stage()
{
	Stage s;
	s.ModulusDigits = Global<int>(0xABF59C);
	s.ReciprocalLow = Global<unsigned short>(0xABF5A0);
	std::memcpy(s.ReciprocalValue, &Global<unsigned>(0xABF5A4), sizeof s.ReciprocalValue);
	std::memcpy(s.Modulus, &Global<unsigned>(0xABF5B4), sizeof s.Modulus);
	s.ReciprocalHigh = Global<unsigned short>(0xABF6B4);
	s.ModulusBits = Global<int>(0xABF6B8);
	std::memcpy(s.Product, &Global<unsigned>(0xABF6BC), sizeof s.Product);
	s.ReciprocalShift = Global<int>(0xABF8C4);
	std::memcpy(s.ModulusTop, &Global<unsigned>(0xABF8C8), sizeof s.ModulusTop);
	return s;
}

Stage Our_Stage()
{
	Stage s;
	s.ModulusDigits = XMP::ModulusDigits;
	s.ReciprocalLow = XMP::ReciprocalLow;
	std::memcpy(s.ReciprocalValue, XMP::ReciprocalValue, sizeof s.ReciprocalValue);
	std::memcpy(s.Modulus, XMP::Modulus, sizeof s.Modulus);
	s.ReciprocalHigh = XMP::ReciprocalHigh;
	s.ModulusBits = XMP::ModulusBits;
	std::memcpy(s.Product, XMP::Product, sizeof s.Product);
	s.ReciprocalShift = XMP::ReciprocalShift;
	std::memcpy(s.ModulusTop, XMP::ModulusTop, sizeof s.ModulusTop);
	return s;
}

// Both sides' stage set to the same words.
void Set_Stages(Stage const & s)
{
	Global<int>(0xABF59C) = s.ModulusDigits;
	Global<unsigned short>(0xABF5A0) = s.ReciprocalLow;
	std::memcpy(&Global<unsigned>(0xABF5A4), s.ReciprocalValue, sizeof s.ReciprocalValue);
	std::memcpy(&Global<unsigned>(0xABF5B4), s.Modulus, sizeof s.Modulus);
	Global<unsigned short>(0xABF6B4) = s.ReciprocalHigh;
	Global<int>(0xABF6B8) = s.ModulusBits;
	std::memcpy(&Global<unsigned>(0xABF6BC), s.Product, sizeof s.Product);
	Global<int>(0xABF8C4) = s.ReciprocalShift;
	std::memcpy(&Global<unsigned>(0xABF8C8), s.ModulusTop, sizeof s.ModulusTop);
	XMP::ModulusDigits = s.ModulusDigits;
	XMP::ReciprocalLow = s.ReciprocalLow;
	std::memcpy(XMP::ReciprocalValue, s.ReciprocalValue, sizeof s.ReciprocalValue);
	std::memcpy(XMP::Modulus, s.Modulus, sizeof s.Modulus);
	XMP::ReciprocalHigh = s.ReciprocalHigh;
	XMP::ModulusBits = s.ModulusBits;
	std::memcpy(XMP::Product, s.Product, sizeof s.Product);
	XMP::ReciprocalShift = s.ReciprocalShift;
	std::memcpy(XMP::ModulusTop, s.ModulusTop, sizeof s.ModulusTop);
}

void Compare_Stages(Match::Context & c)
{
	Stage const theirs = Theirs_Stage(), ours = Our_Stage();
	c.Expect("ModulusDigits", theirs.ModulusDigits, ours.ModulusDigits);
	c.Expect("ReciprocalLow", theirs.ReciprocalLow, ours.ReciprocalLow);
	c.Expect_Bytes("ReciprocalValue", theirs.ReciprocalValue, ours.ReciprocalValue, sizeof ours.ReciprocalValue);
	c.Expect_Bytes("Modulus", theirs.Modulus, ours.Modulus, sizeof ours.Modulus);
	c.Expect("ReciprocalHigh", theirs.ReciprocalHigh, ours.ReciprocalHigh);
	c.Expect("ModulusBits", theirs.ModulusBits, ours.ModulusBits);
	c.Expect_Bytes("Product", theirs.Product, ours.Product, sizeof ours.Product);
	c.Expect("ReciprocalShift", theirs.ReciprocalShift, ours.ReciprocalShift);
	c.Expect_Bytes("ModulusTop", theirs.ModulusTop, ours.ModulusTop, sizeof ours.ModulusTop);
}

// A stage of random words on both sides (what an earlier staging left).
void Random_Stages(Match::Context & c)
{
	Stage s;
	c.Random.Fill(&s, sizeof s);
	Set_Stages(s);
}

// One routine of a number in place: f(number, precision).
template<class R, class F>
void In_Place(Match::Context & c, unsigned address, F ours)
{
	int const p = Any_Precision(c);
	Number theirs, mine;
	Any_Number(c, theirs, p);
	mine = theirs;
	c.Note("precision %d, top 0x%08x, low 0x%08x", p, theirs.W[p - 1], theirs.W[0]);
	R a{}, b{};
	if (!c.Theirs([&] { a = Fastcall<R>(address, theirs.W, p); }) || !c.Ours([&] { b = ours(mine.W, p); }))
		return;
	c.Expect("result", a, b);
	Compare(c, "number", theirs, mine);
}

// The same for a routine of no answer (EAX is whatever it left).
template<class F>
void In_Place_Void(Match::Context & c, unsigned address, F ours)
{
	int const p = Any_Precision(c);
	Number theirs, mine;
	Any_Number(c, theirs, p);
	mine = theirs;
	c.Note("precision %d, top 0x%08x, low 0x%08x", p, theirs.W[p - 1], theirs.W[0]);
	if (!c.Theirs([&] { Fastcall<void>(address, theirs.W, p); }) || !c.Ours([&] { ours(mine.W, p); }))
		return;
	Compare(c, "number", theirs, mine);
}

} // namespace

MATCH(0x5C6590, "XMP::Significant") { In_Place<int>(c, 0x5C6590, [](unsigned * n, int p) { return XMP::Significant(n, p); }); }
MATCH(0x5C6960, "XMP::SignificantBits") { In_Place<int>(c, 0x5C6960, [](unsigned * n, int p) { return XMP::SignificantBits(n, p); }); }
MATCH(0x5C69A0, "XMP::NonZeroBytes") { In_Place<int>(c, 0x5C69A0, [](unsigned * n, int p) { return XMP::NonZeroBytes(n, p); }); }
MATCH(0x5C65B0, "XMP::Increment") { In_Place_Void(c, 0x5C65B0, [](unsigned * n, int p) { XMP::Increment(n, p); }); }
MATCH(0x5C65D0, "XMP::Decrement") { In_Place_Void(c, 0x5C65D0, [](unsigned * n, int p) { XMP::Decrement(n, p); }); }
MATCH(0x5C65F0, "XMP::Negate") { In_Place_Void(c, 0x5C65F0, [](unsigned * n, int p) { XMP::Negate(n, p); }); }
MATCH(0x5C6620, "XMP::Absolute") { In_Place_Void(c, 0x5C6620, [](unsigned * n, int p) { XMP::Absolute(n, p); }); }
MATCH(0x5C6920, "XMP::Complement") { In_Place_Void(c, 0x5C6920, [](unsigned * n, int p) { XMP::Complement(n, p); }); }

MATCH(0x5C61F0, "XMP::EqualsValue")
{
	int const p = Any_Precision(c);
	Number n;
	Any_Number(c, n, p);
	unsigned const value = c.Random.Chance(50) ? n.W[0] : c.Random.AnyUnsigned();
	c.Note("precision %d, low 0x%08x, value 0x%08x", p, n.W[0], value);
	bool a = false, b = false;
	if (!c.Theirs([&] { a = Fastcall<bool>(0x5C61F0, n.W, value, p); }) || !c.Ours([&] { b = XMP::EqualsValue(n.W, value, p); }))
		return;
	c.Expect("result", a, b);
}

// Shifts of 0 to 32 * precision bits (the callers' range); the
// executable's shift of a dword count past the precision is not reached.
MATCH(0x5C6660, "XMP::ShiftRight", 3000)
{
	int const p = Any_Precision(c);
	int const bits = c.Random.Chance(30) ? c.Random.Range(0, 33) : c.Random.Range(0, 32 * p);
	Number theirs, mine;
	Any_Number(c, theirs, p);
	mine = theirs;
	c.Note("precision %d, %d bits", p, bits);
	if (!c.Theirs([&] { Fastcall<void>(0x5C6660, theirs.W, bits, p); }) || !c.Ours([&] { XMP::ShiftRight(mine.W, bits, p); }))
		return;
	Compare(c, "number", theirs, mine);
}

MATCH(0x5C67A0, "XMP::ShiftLeft", 3000)
{
	int const p = Any_Precision(c);
	int const bits = c.Random.Chance(30) ? c.Random.Range(0, 33) : c.Random.Range(0, 32 * p);
	Number theirs, mine;
	Any_Number(c, theirs, p);
	mine = theirs;
	c.Note("precision %d, %d bits", p, bits);
	if (!c.Theirs([&] { Fastcall<void>(0x5C67A0, theirs.W, bits, p); }) || !c.Ours([&] { XMP::ShiftLeft(mine.W, bits, p); }))
		return;
	Compare(c, "number", theirs, mine);
}

MATCH(0x5C68E0, "XMP::RotateLeft")
{
	int const p = Any_Precision(c);
	bool const carry = c.Random.Chance(50);
	Number theirs, mine;
	Any_Number(c, theirs, p);
	mine = theirs;
	c.Note("precision %d, carry %d", p, carry);
	bool a = false, b = false;
	if (!c.Theirs([&] { a = Fastcall<bool>(0x5C68E0, theirs.W, static_cast<int>(carry), p); })
		|| !c.Ours([&] { b = XMP::RotateLeft(mine.W, carry, p); }))
		return;
	c.Expect("carry", a, b);
	Compare(c, "number", theirs, mine);
}

MATCH(0x5C69C0, "XMP::Move")
{
	int const p = Any_Precision(c);
	Number source, theirs, mine;
	Any_Number(c, source, p);
	c.Random.Fill(theirs.W, sizeof theirs.W);
	mine = theirs;
	c.Note("%d dwords", p);
	if (!c.Theirs([&] { Fastcall<void>(0x5C69C0, theirs.W, source.W, p); }) || !c.Ours([&] { XMP::Move(mine.W, source.W, p); }))
		return;
	Compare(c, "number", theirs, mine);
}

MATCH(0x5C69E0, "XMP::Compare")
{
	int const p = Any_Precision(c);
	Number a, b;
	Any_Number(c, a, p);
	if (c.Random.Chance(40)) {
		b = a;
		if (c.Random.Chance(50))
			b.W[c.Random.Range(0, p - 1)] ^= 1u << c.Random.Range(0, 31);
	} else {
		Any_Number(c, b, p);
	}
	c.Note("precision %d", p);
	int theirs = 0, ours = 0;
	if (!c.Theirs([&] { theirs = Fastcall<int>(0x5C69E0, a.W, b.W, p); }) || !c.Ours([&] { ours = XMP::Compare(a.W, b.W, p); }))
		return;
	c.Expect("result", theirs, ours);
}

namespace {

// result = f(first, second, carry), with the result alone or the first
// number itself (the routines' callers pass both).
template<class F>
void Add_Like(Match::Context & c, unsigned address, F ours)
{
	int const p = Any_Precision(c);
	bool const carry = c.Random.Chance(30);
	bool const inPlace = c.Random.Chance(40);
	Number first, second, theirs, mine;
	Any_Number(c, first, p);
	Any_Number(c, second, p);
	c.Random.Fill(theirs.W, sizeof theirs.W);
	if (inPlace)
		theirs = first;
	mine = theirs;
	Number theirFirst = first, myFirst = first;
	c.Note("precision %d, carry %d%s", p, carry, inPlace ? ", in place" : "");
	bool a = false, b = false;
	if (!c.Theirs([&] { a = Fastcall<bool>(address, theirs.W, inPlace ? theirs.W : theirFirst.W, second.W, static_cast<int>(carry), p); })
		|| !c.Ours([&] { b = ours(mine.W, inPlace ? mine.W : myFirst.W, second.W, carry, p); }))
		return;
	c.Expect("carry", a, b);
	Compare(c, "result", theirs, mine);
}

template<class F>
void Add_Value_Like(Match::Context & c, unsigned address, F ours)
{
	int const p = Any_Precision(c);
	bool const carry = c.Random.Chance(30);
	bool const inPlace = c.Random.Chance(40);
	unsigned const value = c.Random.Chance(50) ? static_cast<unsigned>(c.Random.Range(0, 0x10000)) : c.Random.AnyUnsigned();
	Number first, theirs, mine;
	Any_Number(c, first, p);
	c.Random.Fill(theirs.W, sizeof theirs.W);
	if (inPlace)
		theirs = first;
	mine = theirs;
	Number theirFirst = first, myFirst = first;
	c.Note("precision %d, value 0x%08x, carry %d%s", p, value, carry, inPlace ? ", in place" : "");
	bool a = false, b = false;
	if (!c.Theirs([&] { a = Fastcall<bool>(address, theirs.W, inPlace ? theirs.W : theirFirst.W, value, static_cast<int>(carry), p); })
		|| !c.Ours([&] { b = ours(mine.W, inPlace ? mine.W : myFirst.W, value, carry, p); }))
		return;
	c.Expect("carry", a, b);
	Compare(c, "result", theirs, mine);
}

} // namespace

MATCH(0x5C6A30, "XMP::Add") { Add_Like(c, 0x5C6A30, [](unsigned * r, unsigned const * a, unsigned const * b, bool k, int p) { return XMP::Add(r, a, b, k, p); }); }
MATCH(0x5C6B00, "XMP::Subtract") { Add_Like(c, 0x5C6B00, [](unsigned * r, unsigned const * a, unsigned const * b, bool k, int p) { return XMP::Subtract(r, a, b, k, p); }); }
MATCH(0x5C6AA0, "XMP::AddValue") { Add_Value_Like(c, 0x5C6AA0, [](unsigned * r, unsigned const * a, unsigned v, bool k, int p) { return XMP::AddValue(r, a, v, k, p); }); }
MATCH(0x5C6B60, "XMP::SubtractValue") { Add_Value_Like(c, 0x5C6B60, [](unsigned * r, unsigned const * a, unsigned v, bool k, int p) { return XMP::SubtractValue(r, a, v, k, p); }); }

namespace {

template<class F>
void Multiply_Like(Match::Context & c, unsigned address, F ours, bool answer = true)
{
	int const p = Any_Precision(c);
	Number first, second, theirs, mine;
	Any_Number(c, first, p);
	Any_Number(c, second, p);
	c.Random.Fill(theirs.W, sizeof theirs.W);
	mine = theirs;
	c.Note("precision %d", p);
	int a = 0, b = 0;
	if (!c.Theirs([&] { a = Fastcall<int>(address, theirs.W, first.W, second.W, p); }) || !c.Ours([&] { b = ours(mine.W, first.W, second.W, p); }))
		return;
	if (answer)
		c.Expect("result", a, b);
	Compare(c, "product", theirs, mine);
}

} // namespace

MATCH(0x5C6BC0, "XMP::Multiply", 600) { Multiply_Like(c, 0x5C6BC0, [](unsigned * r, unsigned const * a, unsigned const * b, int p) { return XMP::Multiply(r, a, b, p); }); }
MATCH(0x5C6FE0, "XMP::SignedMultiply", 600) { Multiply_Like(c, 0x5C6FE0, [](unsigned * r, unsigned const * a, unsigned const * b, int p) { return XMP::SignedMultiply(r, a, b, p); }); }
MATCH(0x5C7E00, "XMP::MultiplyDouble", 600)
{
	Multiply_Like(c, 0x5C7E00, [](unsigned * r, unsigned const * a, unsigned const * b, int p) { XMP::MultiplyDouble(r, a, b, p); return 0; }, false);
}

MATCH(0x5C6D90, "XMP::MultiplyDigit")
{
	int const p = Any_Precision(c);
	unsigned short const digit = static_cast<unsigned short>(c.Random.AnyShort());
	bool const inPlace = c.Random.Chance(30);
	Number number, theirs, mine;
	Any_Number(c, number, p);
	c.Random.Fill(theirs.W, sizeof theirs.W);
	if (inPlace)
		theirs = number;
	mine = theirs;
	c.Note("precision %d, digit 0x%04x%s", p, digit, inPlace ? ", in place" : "");
	int a = 0, b = 0;
	if (!c.Theirs([&] { a = Fastcall<int>(0x5C6D90, theirs.W, inPlace ? theirs.W : number.W, static_cast<unsigned>(digit), p); })
		|| !c.Ours([&] { b = XMP::MultiplyDigit(mine.W, inPlace ? mine.W : number.W, digit, p); }))
		return;
	c.Expect("result", a, b);
	Compare(c, "product", theirs, mine);
}

MATCH(0x5C6DD0, "XMP::SignedMultiplyDigit")
{
	int const p = Any_Precision(c);
	short const digit = c.Random.AnyShort();
	Number number, theirs, mine;
	Any_Number(c, number, p);
	c.Random.Fill(theirs.W, sizeof theirs.W);
	mine = theirs;
	c.Note("precision %d, digit %d", p, digit);
	int a = 0, b = 0;
	if (!c.Theirs([&] { a = Fastcall<int>(0x5C6DD0, theirs.W, number.W, static_cast<int>(digit), p); })
		|| !c.Ours([&] { b = XMP::SignedMultiplyDigit(mine.W, number.W, digit, p); }))
		return;
	c.Expect("result", a, b);
	Compare(c, "product", theirs, mine);
}

MATCH(0x5C71E0, "XMP::DivideDigit")
{
	int const p = Any_Precision(c);
	unsigned short const divisor = static_cast<unsigned short>(c.Random.Chance(5) ? 0 : c.Random.Chance(50) ? c.Random.Range(1, 300) : c.Random.Range(1, 0xFFFF));
	Number dividend, theirs, mine;
	Any_Number(c, dividend, p);
	c.Random.Fill(theirs.W, sizeof theirs.W);
	mine = theirs;
	c.Note("precision %d, divisor %u", p, divisor);
	unsigned short a = 0, b = 0;
	if (!c.Theirs([&] { a = Fastcall<unsigned short>(0x5C71E0, theirs.W, dividend.W, static_cast<unsigned>(divisor), p); })
		|| !c.Ours([&] { b = XMP::DivideDigit(mine.W, dividend.W, divisor, p); }))
		return;
	c.Expect("remainder", a, b);
	Compare(c, "quotient", theirs, mine);
}

namespace {

template<class F>
void Divide_Like(Match::Context & c, unsigned address, F ours)
{
	int const p = Any_Precision(c);
	Number dividend, divisor, theirR, theirQ, myR, myQ;
	Any_Number(c, dividend, p);
	Any_Number(c, divisor, p);
	if (c.Random.Chance(30)) {
		// A short divisor: many quotient bits.
		for (int i = 1; i < p; ++i)
			divisor.W[i] = 0;
		divisor.W[0] = static_cast<unsigned>(c.Random.Range(0, 1000));
	}
	c.Random.Fill(theirR.W, sizeof theirR.W);
	c.Random.Fill(theirQ.W, sizeof theirQ.W);
	myR = theirR;
	myQ = theirQ;
	c.Note("precision %d, dividend top 0x%08x, divisor top 0x%08x low 0x%08x", p, dividend.W[p - 1], divisor.W[p - 1], divisor.W[0]);
	int a = 0, b = 0;
	if (!c.Theirs([&] { a = Fastcall<int>(address, theirR.W, theirQ.W, dividend.W, divisor.W, p); })
		|| !c.Ours([&] { b = ours(myR.W, myQ.W, dividend.W, divisor.W, p); }))
		return;
	c.Expect("result", a, b);
	Compare(c, "remainder", theirR, myR);
	Compare(c, "quotient", theirQ, myQ);
}

} // namespace

MATCH(0x5C7310, "XMP::Divide", 800)
{
	Divide_Like(c, 0x5C7310, [](unsigned * r, unsigned * q, unsigned const * a, unsigned const * b, int p) { return XMP::Divide(r, q, a, b, p); });
}

// The executable returns nothing in particular (EAX as the tail leaves it):
// only the numbers are compared.
MATCH(0x5C7520, "XMP::SignedDivide", 800)
{
	int const p = Any_Precision(c);
	Number dividend, divisor, theirR, theirQ, myR, myQ;
	Any_Number(c, dividend, p);
	Any_Number(c, divisor, p);
	c.Random.Fill(theirR.W, sizeof theirR.W);
	c.Random.Fill(theirQ.W, sizeof theirQ.W);
	myR = theirR;
	myQ = theirQ;
	c.Note("precision %d, dividend top 0x%08x, divisor top 0x%08x low 0x%08x", p, dividend.W[p - 1], divisor.W[p - 1], divisor.W[0]);
	if (!c.Theirs([&] { Fastcall<void>(0x5C7520, theirR.W, theirQ.W, dividend.W, divisor.W, p); })
		|| !c.Ours([&] { XMP::SignedDivide(myR.W, myQ.W, dividend.W, divisor.W, p); }))
		return;
	Compare(c, "remainder", theirR, myR);
	Compare(c, "quotient", theirQ, myQ);
}

// Moduli the callers have (positive); the number below it or any.
MATCH(0x5C7740, "XMP::InverseMod", 400)
{
	int const p = c.Random.Chance(50) ? c.Random.Range(1, 8) : Any_Precision(c);
	Number number, modulus, theirs, mine;
	Positive_Number(c, modulus, p);
	Any_Number(c, number, p);
	c.Random.Fill(theirs.W, sizeof theirs.W);
	mine = theirs;
	c.Note("precision %d, number low 0x%08x, modulus low 0x%08x", p, number.W[0], modulus.W[0]);
	if (!c.Theirs([&] { Fastcall<void>(0x5C7740, theirs.W, number.W, modulus.W, p); })
		|| !c.Ours([&] { XMP::InverseMod(mine.W, number.W, modulus.W, p); }))
		return;
	Compare(c, "result", theirs, mine);
}

MATCH(0x5C7990, "XMP::Reciprocal", 1000)
{
	int const p = c.Random.Chance(60) ? 2 : Any_Precision(c);
	Number divisor, theirs, mine;
	Any_Number(c, divisor, p);
	c.Random.Fill(theirs.W, sizeof theirs.W);
	mine = theirs;
	c.Note("precision %d, divisor top 0x%08x low 0x%08x", p, divisor.W[p - 1], divisor.W[0]);
	int a = 0, b = 0;
	if (!c.Theirs([&] { a = Fastcall<int>(0x5C7990, theirs.W, divisor.W, p); }) || !c.Ours([&] { b = XMP::Reciprocal(mine.W, divisor.W, p); }))
		return;
	c.Expect("result", a, b);
	Compare(c, "reciprocal", theirs, mine);
}

MATCH(0x5C7DB0, "XMP::MultiplyAdd")
{
	int const count = c.Random.Range(1, 128);
	int const at = c.Random.Range(0, 128);
	unsigned const digit = c.Random.Chance(50) ? c.Random.Bits() & 0xFFFF : c.Random.Bits();
	Number source, theirs, mine;
	c.Random.Fill(source.W, sizeof source.W);
	c.Random.Fill(theirs.W, sizeof theirs.W);
	mine = theirs;
	c.Note("at digit %d, %d digits, digit 0x%08x", at, count, digit);
	if (!c.Theirs([&] { Fastcall<void>(0x5C7DB0, reinterpret_cast<unsigned short *>(theirs.W) + at, source.W, digit, count); })
		|| !c.Ours([&] { XMP::MultiplyAdd(mine.W, at, source.W, digit, count); }))
		return;
	Compare(c, "number", theirs, mine);
}

MATCH(0x5C7EC0, "XMP::StageModulus", 1000)
{
	int const p = Any_Precision(c);
	Number modulus;
	Positive_Number(c, modulus, p);
	Random_Stages(c);
	c.Note("precision %d, modulus top 0x%08x low 0x%08x", p, modulus.W[p - 1], modulus.W[0]);
	int a = 0, b = 0;
	if (!c.Theirs([&] { a = Fastcall<int>(0x5C7EC0, modulus.W, p); }) || !c.Ours([&] { b = XMP::StageModulus(modulus.W, p); }))
		return;
	c.Expect("result", a, b);
	Compare_Stages(c);
}

// A modulus staged on both sides (by our StageModulus, which the case
// above compares), then a product modulo it of numbers below it.
MATCH(0x5C80A0, "XMP::ModMultiply", 600)
{
	int const p = c.Random.Chance(50) ? 64 : Any_Precision(c);
	Number modulus, first, second, theirs, mine;
	Positive_Number(c, modulus, p);
	Random_Stages(c);
	XMP::StageModulus(modulus.W, p);
	Set_Stages(Our_Stage());
	Any_Number(c, first, p);
	Any_Number(c, second, p);
	if (c.Random.Chance(70)) {
		// Below the modulus, as ExponentMod keeps them.
		Number q;
		XMP::Divide(first.W, q.W, Number(first).W, modulus.W, p);
		Number r = second;
		XMP::Divide(second.W, q.W, r.W, modulus.W, p);
	}
	c.Random.Fill(theirs.W, sizeof theirs.W);
	mine = theirs;
	c.Note("precision %d, modulus top 0x%08x low 0x%08x", p, modulus.W[p - 1], modulus.W[0]);
	int a = 0, b = 0;
	if (!c.Theirs([&] { a = Fastcall<int>(0x5C80A0, theirs.W, first.W, second.W, p); })
		|| !c.Ours([&] { b = XMP::ModMultiply(mine.W, first.W, second.W, p); }))
		return;
	c.Expect("result", a, b);
	Compare(c, "product", theirs, mine);
	Compare_Stages(c);
}

MATCH(0x5C83C0, "XMP::UnstageModulus")
{
	int const p = Any_Precision(c);
	Random_Stages(c);
	c.Note("precision %d", p);
	if (!c.Theirs([&] { Fastcall<void>(0x5C83C0, p); }) || !c.Ours([&] { XMP::UnstageModulus(p); }))
		return;
	Compare_Stages(c);
}

MATCH(0x5C8470, "XMP::QuotientEstimate", 3000)
{
	Random_Stages(c);
	if (c.Random.Chance(70)) {
		// A stage StageModulus makes.
		int const p = Any_Precision(c);
		Number modulus;
		Positive_Number(c, modulus, p);
		XMP::StageModulus(modulus.W, p);
		Set_Stages(Our_Stage());
	}
	unsigned short top[3];
	c.Random.Fill(top, sizeof top);
	c.Note("digits 0x%04x 0x%04x 0x%04x, shift %d", top[0], top[1], top[2], XMP::ReciprocalShift);
	unsigned a = 0, b = 0;
	if (!c.Theirs([&] { a = Fastcall<unsigned>(0x5C8470, top + 2); }) || !c.Ours([&] { b = XMP::QuotientEstimate(top + 2); }))
		return;
	c.Expect("estimate", a, b);
}

MATCH(0x5C8890, "XMP::CompareDigits")
{
	unsigned short a = static_cast<unsigned short>(c.Random.AnyShort());
	unsigned short b = c.Random.Chance(30) ? a : static_cast<unsigned short>(c.Random.AnyShort());
	c.Note("0x%04x, 0x%04x", a, b);
	int theirs = 0, ours = 0;
	if (!c.Theirs([&] { theirs = Fastcall<int>(0x5C8890, &a, &b); }) || !c.Ours([&] { ours = XMP::CompareDigits(&a, &b); }))
		return;
	c.Expect("result", theirs, ours);
}

MATCH(0x5C8870, "XMP::ReverseBytes")
{
	unsigned char theirs[300], mine[300];
	c.Random.Fill(theirs, sizeof theirs);
	std::memcpy(mine, theirs, sizeof mine);
	int const length = c.Random.Range(0, 290);
	c.Note("%d bytes", length);
	if (!c.Theirs([&] { Fastcall<void>(0x5C8870, theirs, length); }) || !c.Ours([&] { XMP::ReverseBytes(mine, length); }))
		return;
	c.Expect_Bytes("bytes", theirs, mine, sizeof mine);
}

MATCH(0x5C88B0, "XMP::IsSmallPrime", 3000)
{
	int const p = Any_Precision(c);
	Number n;
	Any_Number(c, n, p);
	if (c.Random.Chance(60)) {
		for (int i = 1; i < p; ++i)
			n.W[i] = 0;
		n.W[0] = static_cast<unsigned>(c.Random.Range(0, 33000));
	}
	c.Note("precision %d, low %u", p, n.W[0]);
	bool a = false, b = false;
	if (!c.Theirs([&] { a = Fastcall<bool>(0x5C88B0, n.W, p); }) || !c.Ours([&] { b = XMP::IsSmallPrime(n.W, p); }))
		return;
	c.Expect("result", a, b);
}

MATCH(0x5C8930, "XMP::NoSmallDivisor", 300)
{
	int const p = c.Random.Chance(50) ? c.Random.Range(1, 4) : Any_Precision(c);
	Number n;
	Any_Number(c, n, p);
	if (c.Random.Chance(40))
		n.W[0] |= 1;
	c.Note("precision %d, low %u", p, n.W[0]);
	bool a = false, b = false;
	if (!c.Theirs([&] { a = Fastcall<bool>(0x5C8930, n.W, p); }) || !c.Ours([&] { b = XMP::NoSmallDivisor(n.W, p); }))
		return;
	c.Expect("result", a, b);
}

// ---------------------------------------------------------------------------
// Encoding.

MATCH(0x5C6230, "XMP::EncodeLength")
{
	unsigned const length = c.Random.Chance(50) ? static_cast<unsigned>(c.Random.Range(0, 0x20000)) : c.Random.AnyUnsigned();
	unsigned char theirs[16], mine[16];
	c.Random.Fill(theirs, sizeof theirs);
	std::memcpy(mine, theirs, sizeof mine);
	c.Note("length %u", length);
	int a = 0, b = 0;
	// The executable's order: the length in ECX, the destination in EDX.
	if (!c.Theirs([&] { a = Fastcall<int>(0x5C6230, length, theirs); }) || !c.Ours([&] { b = XMP::EncodeLength(mine, length); }))
		return;
	c.Expect("size", a, b);
	c.Expect_Bytes("bytes", theirs, mine, sizeof mine);
}

MATCH(0x5C6490, "XMP::ToSignedBytes")
{
	int const p = Any_Precision(c);
	Number n;
	Any_Number(c, n, p);
	unsigned char theirs[300], mine[300];
	c.Random.Fill(theirs, sizeof theirs);
	std::memcpy(mine, theirs, sizeof mine);
	c.Note("precision %d", p);
	int a = 0, b = 0;
	if (!c.Theirs([&] { a = Fastcall<int>(0x5C6490, theirs, n.W, p); }) || !c.Ours([&] { b = XMP::ToSignedBytes(mine, n.W, p); }))
		return;
	c.Expect("count", a, b);
	c.Expect_Bytes("bytes", theirs, mine, sizeof mine);
}

MATCH(0x5C62B0, "XMP::EncodeInteger")
{
	int const p = Any_Precision(c);
	Number n;
	Any_Number(c, n, p);
	unsigned char theirs[300], mine[300];
	c.Random.Fill(theirs, sizeof theirs);
	std::memcpy(mine, theirs, sizeof mine);
	c.Note("precision %d", p);
	int a = 0, b = 0;
	// The executable's order: the number in ECX, the destination in EDX.
	if (!c.Theirs([&] { a = Fastcall<int>(0x5C62B0, n.W, theirs, p); }) || !c.Ours([&] { b = XMP::EncodeInteger(mine, n.W, p); }))
		return;
	c.Expect("size", a, b);
	c.Expect_Bytes("bytes", theirs, mine, sizeof mine);
}

// DER text: well formed (an INTEGER of a fitting length), or with a wrong
// tag, a long length form, a length past the number; the buffer is big
// enough for whatever the length bytes say up to 0xFFFF.
MATCH(0x5C6370, "XMP::DecodeInteger", 3000)
{
	int const p = Any_Precision(c);
	static unsigned char der[0x10010];
	c.Random.Fill(der, 600);
	int const length = c.Random.Range(0, 4 * p + 4);
	der[0] = c.Random.Chance(90) ? 2 : static_cast<unsigned char>(c.Random.Bits());
	switch (c.Random.Range(0, 3)) {
	case 0:
	case 1:
		if (length < 0x80) {
			der[1] = static_cast<unsigned char>(length);
			break;
		}
		[[fallthrough]];
	case 2:
		der[1] = 0x82;
		der[2] = static_cast<unsigned char>(length >> 8);
		der[3] = static_cast<unsigned char>(length);
		break;
	default:
		der[1] = static_cast<unsigned char>(c.Random.Chance(50) ? 0x80 | c.Random.Range(0, 3) : 0x81);
		der[2] = static_cast<unsigned char>(length);
		break;
	}
	Number theirs, mine;
	c.Random.Fill(theirs.W, sizeof theirs.W);
	mine = theirs;
	c.Note("precision %d, tag 0x%02x, length bytes %02x %02x %02x", p, der[0], der[1], der[2], der[3]);
	if (!c.Theirs([&] { Fastcall<void>(0x5C6370, theirs.W, der, p); }) || !c.Ours([&] { XMP::DecodeInteger(mine.W, der, p); }))
		return;
	Compare(c, "number", theirs, mine);
}

// A size from 4 * precision up (the callers'); a smaller one fills on past
// the destination for about 4 gigabytes in both.
MATCH(0x5C63F0, "XMP::EncodeBytes")
{
	int const p = Any_Precision(c);
	int const size = 4 * p + c.Random.Range(0, 20);
	Number n;
	Any_Number(c, n, p);
	unsigned char theirs[300], mine[300];
	c.Random.Fill(theirs, sizeof theirs);
	std::memcpy(mine, theirs, sizeof mine);
	c.Note("precision %d, size %d", p, size);
	int a = 0, b = 0;
	if (!c.Theirs([&] { a = Fastcall<int>(0x5C63F0, theirs, size, n.W, p); }) || !c.Ours([&] { b = XMP::EncodeBytes(mine, size, n.W, p); }))
		return;
	c.Expect("size", a, b);
	c.Expect_Bytes("bytes", theirs, mine, sizeof mine);
}

// Lengths up to the number's bytes (a longer text writes below it).
MATCH(0x5C6500, "XMP::DecodeSigned")
{
	int const p = Any_Precision(c);
	int const length = c.Random.Range(0, 4 * p);
	unsigned char text[300];
	c.Random.Fill(text, sizeof text);
	Number theirs, mine;
	c.Random.Fill(theirs.W, sizeof theirs.W);
	mine = theirs;
	c.Note("precision %d, %d bytes", p, length);
	if (!c.Theirs([&] { Fastcall<void>(0x5C6500, theirs.W, text, length, p); }) || !c.Ours([&] { XMP::DecodeSigned(mine.W, text, length, p); }))
		return;
	Compare(c, "number", theirs, mine);
}

MATCH(0x5C6550, "XMP::DecodeUnsigned")
{
	int const p = Any_Precision(c);
	int const length = c.Random.Range(0, 4 * p);
	unsigned char text[300];
	c.Random.Fill(text, sizeof text);
	Number theirs, mine;
	c.Random.Fill(theirs.W, sizeof theirs.W);
	mine = theirs;
	c.Note("precision %d, %d bytes", p, length);
	if (!c.Theirs([&] { Fastcall<void>(0x5C6550, theirs.W, text, length, p); }) || !c.Ours([&] { XMP::DecodeUnsigned(mine.W, text, length, p); }))
		return;
	Compare(c, "number", theirs, mine);
}

// Numbers as text: decimal, or binary, octal and hexadecimal with their
// suffix letters, signs, commas, stray characters; null and empty.
MATCH(0x5C7BA0, "XMP::DecodeText", 3000)
{
	int const p = Any_Precision(c);
	static char const alphabet[] = "0123456789abcdefABCDEF,-+ xHhBbOoGz\x80\xff";
	char text[120];
	int const length = c.Random.Range(0, 100);
	for (int i = 0; i < length; ++i) {
		int const k = c.Random.Range(0, 9) < 7 ? c.Random.Range(0, 9) : c.Random.Range(0, static_cast<int>(sizeof alphabet) - 2);
		text[i] = alphabet[k];
	}
	text[length] = '\0';
	if (length > 0 && c.Random.Chance(50)) {
		static char const ends[] = "HhBbOo";
		text[length - 1] = ends[c.Random.Range(0, 5)];
	}
	if (length > 0 && c.Random.Chance(20))
		text[0] = '-';
	bool const null = c.Random.Chance(3);
	Number theirs, mine;
	c.Random.Fill(theirs.W, sizeof theirs.W);
	mine = theirs;
	c.Note("precision %d, \"%s\"", p, null ? "(null)" : text);
	char const * const t = null ? nullptr : text;
	if (!c.Theirs([&] { Fastcall<void>(0x5C7BA0, t, theirs.W, p); }) || !c.Ours([&] { XMP::DecodeText(t, mine.W, p); }))
		return;
	Compare(c, "number", theirs, mine);
}

// The initializer: the number the executable's start-up left at 0xA8F7F8
// against ours after our DLL's start-up.
MATCH(0x538C10, "XMP::Unused_A8F7F8 initializer", 1)
{
	c.Expect_Bytes("number", &Global<unsigned>(0xA8F7F8), XMP::Unused_A8F7F8, sizeof XMP::Unused_A8F7F8);
}
