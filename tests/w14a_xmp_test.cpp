// The public-key cipher's big-number routines (wave 14a): the shifts, the
// reciprocal, the digit multiply-add, the staged modulus, the modular
// product and the exponentiation. Expected values: the shifts, the
// reciprocal, the staged values for the modulus 5 and the answers of the
// error cases by hand from the disassembly; the products and powers from a
// Python model (pow and % on Python integers) for moduli of 17 to 512
// bits. (Moduli of 3 to 5 bits are not covered: the quotient estimate is
// built for full 16-bit digits, and some answers there are not reduced.)
// VERIFIES 0x5C6660
// VERIFIES 0x5C67A0
// VERIFIES 0x5C7990
// VERIFIES 0x5C7DB0
// VERIFIES 0x5C7EC0
// VERIFIES 0x5C80A0
// VERIFIES 0x5C8500
#include "runtime/xmp.h"

#include <cstdio>
#include <cstring>
#include <initializer_list>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

struct Number
{
	unsigned int Words[64] = {};
	Number() = default;
	Number(std::initializer_list<unsigned int> words)
	{
		int i = 0;
		for (unsigned int word : words) {
			Words[i++] = word;
		}
	}
	bool Is(std::initializer_list<unsigned int> words, int count = 64) const
	{
		int i = 0;
		for (unsigned int word : words) {
			if (Words[i++] != word) {
				return false;
			}
		}
		for (; i < count; ++i) {
			if (Words[i] != 0) {
				return false;
			}
		}
		return true;
	}
};

void TestShifts()
{
	Number n{0x89ABCDEFu, 0x01234567u, 0xFEDCBA98u};
	XMP::ShiftRight(n.Words, 0, 3);
	Check("right 0: nothing", n.Is({0x89ABCDEFu, 0x01234567u, 0xFEDCBA98u}));
	XMP::ShiftRight(n.Words, 4, 3);
	Check("right 4", n.Is({0x789ABCDEu, 0x80123456u, 0x0FEDCBA9u}));
	XMP::ShiftRight(n.Words, 32, 3);
	Check("right 32: a dword down", n.Is({0x80123456u, 0x0FEDCBA9u, 0}));
	Number m{1, 2, 3, 4};
	XMP::ShiftRight(m.Words, 36, 4);
	// 36: one dword and 4 bits: (n[i + 2] << 28) | (n[i + 1] >> 4).
	Check("right 36", m.Is({0x30000000u, 0x40000000u, 0, 0}));
	// 64: a rest of 0 shifts the dword above by 0 too: they are ORed.
	Number o{1, 2, 4, 8};
	XMP::ShiftRight(o.Words, 64, 4);
	Check("right 64: ORed", o.Is({4 | 8, 8, 0, 0}));
	// A negative count: by 31 (-1 modulo 32), the bits kept from above
	// (those below bit 31) shifted left by 1 (33 modulo 32).
	Number q{0x80000000u, 3};
	XMP::ShiftRight(q.Words, -1, 2);
	Check("right -1", q.Is({1 | (3u << 1), 0}));

	Number l{0x89ABCDEFu, 0x01234567u, 0x00000098u};
	XMP::ShiftLeft(l.Words, 4, 3);
	Check("left 4", l.Is({0x9ABCDEF0u, 0x12345678u, 0x00000980u}));
	XMP::ShiftLeft(l.Words, 32, 3);
	Check("left 32", l.Is({0, 0x9ABCDEF0u, 0x12345678u}));
	Number r{1, 2, 3, 4};
	XMP::ShiftLeft(r.Words, 36, 4);
	Check("left 36", r.Is({0, 0x10, 0x20, 0x30}));
	Number s{1, 2, 4, 8};
	XMP::ShiftLeft(s.Words, 64, 4);
	Check("left 64: ORed", s.Is({0, 0, 1, 1 | 2}));
}

void TestReciprocal()
{
	// 0xA0000000 has 32 bits: twice 2^63 / 0xA0000000 = 2 * 0xCCCCCCCC.
	Number r;
	Number const d{0xA0000000u, 0};
	Check("reciprocal: 0", XMP::Reciprocal(r.Words, d.Words, 2) == 0);
	Check("reciprocal: twice the quotient", r.Is({0x99999998u, 1}));
	// 3 (2 bits): twice 2^3 / 3 = 4.
	Number const three{3, 0};
	XMP::Reciprocal(r.Words, three.Words, 2);
	Check("reciprocal of 3", r.Is({4, 0}));
	// 2^32 (33 bits): the quotient 2^33 needs 34 bits; the remainder is
	// 2^32 after every step, so each of the 33 steps sets its bit (33
	// down to 1): 2^34 - 2.
	Number const big{0, 1};
	XMP::Reciprocal(r.Words, big.Words, 2);
	Check("reciprocal of 2^32", r.Is({0xFFFFFFFEu, 3}));
	// A divisor of 0: -1, the result untouched.
	Number const zero;
	r = Number{7, 7};
	Check("reciprocal of 0", XMP::Reciprocal(r.Words, zero.Words, 2) == -1 && r.Is({7, 7}));
}

void TestMultiplyAdd()
{
	// 0x0001FFFF times 0xFFFF into digit 1 of 0x00000005_00000000: digits
	// 0xFFFF * 0xFFFF = 0xFFFE0001, then 1 * 0xFFFF + 0xFFFE carry; the
	// last carry into the digit after.
	Number n{0x00010000u, 0x00000005u};
	Number const source{0x0001FFFFu};
	XMP::MultiplyAdd(n.Words, 1, source.Words, 0x1FFFF, 2); // the digit taken as 16 bits
	// digit 1: 1 + 0x0001 = 0x0002 (0xFFFE0001 + 1: low 0x0002, carry 0xFFFE);
	// digit 2: 5 + 0xFFFF + 0xFFFE = 0x20002: 0x0002, carry 2; digit 3: 2.
	Check("multiply-add", n.Is({0x00020000u, 0x00020002u}));
	Number m{0x12345678u};
	XMP::MultiplyAdd(m.Words, 0, source.Words, 3, 0);
	Check("multiply-add of no digits", m.Is({0x12345678u}));
}

void TestStage()
{
	// 5: 3 bits, 1 digit; its top 0x00000000_00000005 shifted right by
	// 35 - 32 = 3 (the bits from above): 0xA0000000; twice 2^63 over that
	// halved, plus 1: 0xCCCCCCCD; the shift (3 + 15) % 16 + 1 = 3.
	Number const five{5};
	Check("stage: 0", XMP::StageModulus(five.Words, 1) == 0);
	Check("stage: counts", XMP::ModulusBits == 3 && XMP::ModulusDigits == 1 && XMP::Modulus[0] == 5);
	Check("stage: the top", XMP::ModulusTop[0] == 0xA0000000u && XMP::ModulusTop[1] == 0);
	Check("stage: the reciprocal", XMP::ReciprocalValue[0] == 0xCCCCCCCDu && XMP::ReciprocalValue[1] == 0
		&& XMP::ReciprocalLow == 0xCCCD && XMP::ReciprocalHigh == 0xCCCC && XMP::ReciprocalShift == 3);
}

// Python: m = 0xC0000000000000000000000000000001 (128 bits), a and b
// below it; (a * b) % m.
void TestModMultiply()
{
	Number const m{1, 0, 0, 0xC0000000u};
	Number const a{0x9ABCDEF0u, 0x12345678u, 0x0F1E2D3Cu, 0x4B5A6978u};
	Number const b{0x01020304u, 0xA0B0C0D0u, 0x55555555u, 0xBFFFFFFFu};
	XMP::StageModulus(m.Words, 4);
	Number r;
	Check("product: 0", XMP::ModMultiply(r.Words, a.Words, b.Words, 4) == 0);
	Check("product", r.Is({0x5A78C6CBu, 0x395D2337u, 0x0CD475FFu, 0x9E2FE2B4u}));
	// A product of fewer digits than the modulus is copied as it is.
	Number const five{5};
	Number const seven{7};
	XMP::ModMultiply(r.Words, five.Words, seven.Words, 4);
	Check("product: small", r.Is({35}));
}

struct Case
{
	unsigned int Base[16];
	unsigned int Exponent[16];
	unsigned int Modulus[16];
	unsigned int Answer[16];
};

// Python: random.seed(1414); per modulus size m = getrandbits(bits) | top bit | 1,
// base = randrange(m), exponent = randrange(1, m), answer = pow(base, exponent, m).
Case const Cases[] = {
	// 17 bits
	{{0x472Du}, {0x1573Cu}, {0x1B021u}, {0x1203Au}},
	// 32 bits
	{{0x17F659BAu}, {0x7824B680u}, {0xB4ABF387u}, {0x6CA6701Du}},
	// 33 bits
	{{0x3B76E98Fu}, {0xE631BDE5u}, {0x1560572Du, 0x1u}, {0xF42CF61Du}},
	// 64 bits
	{{0x105D7720u, 0xBFD1B991u}, {0x5E85BFE9u, 0xD07B69u}, {0x59197861u, 0xFA5FACA5u}, {0xA3281B7Du, 0xC3FB42BAu}},
	// 100 bits
	{{0x42C6B310u, 0x8EFF4C6u, 0x2328605u, 0x5u}, {0x21A7E53Eu, 0x97121F2Du, 0xF86C0571u, 0x6u}, {0xCC75345Bu, 0x1EB409CEu, 0xAC7A8EADu, 0x8u}, {0x21800F47u, 0x9B1BA8F8u, 0xEFD94332u, 0x7u}},
	// 128 bits
	{{0x3E637144u, 0xFD8577EEu, 0x153FA601u, 0x170B6038u}, {0x8BB2AD99u, 0x26F0FE2Bu, 0x694DAEB1u, 0x9C04660Eu}, {0xD971F0C7u, 0x9EB5B275u, 0x3285F0A9u, 0xE46D3E75u}, {0x44FBA8C2u, 0x326D25C5u, 0x87D05CB3u, 0xC971687Fu}},
	// 255 bits
	{{0xBFA7C9E4u, 0xA641C5A2u, 0x305395F2u, 0x29720DA6u, 0x5CBEA5D7u, 0x9D7A103Fu, 0xA4714E87u, 0x79B2270u}, {0x87C707u, 0xEFA1A1D1u, 0x141AB94u, 0xAD80E992u, 0xD37B3F1u, 0x44EC44B0u, 0xEA263FBCu, 0x36AFFA9Bu}, {0xB12B289Fu, 0xB57D9227u, 0xC807EB58u, 0xE2F13E72u, 0x84BF448u, 0xCE0A0F4Au, 0x599B832u, 0x5A34D22Cu}, {0x8FAA0B02u, 0xAA4ABD3Bu, 0x45CB0785u, 0x934E602u, 0xB7BB4D09u, 0x388559AEu, 0xF452E0D2u, 0x347048D6u}},
	// 320 bits
	{{0x5E0A5AB2u, 0xD50E1E33u, 0x47885302u, 0x84AD8E2Au, 0x2B66E1CDu, 0xEB98494u, 0x5AB9B2u, 0xD368625Bu, 0x7D2C0F49u, 0x6F181553u}, {0x3B39A16Cu, 0x99B91EA7u, 0xC7A989D9u, 0xF626E4E2u, 0x2E8FB46u, 0x7BF6F25Au, 0x32A1E122u, 0x4553AEE9u, 0x9B002FE7u, 0x2F6E5BE3u}, {0xE7704027u, 0x34862594u, 0x3154660Au, 0xF68E00CFu, 0xBB93A1C3u, 0x1E6F0251u, 0x9C903B98u, 0xABC67DC2u, 0x1718CE95u, 0xBE70A9B1u}, {0x3815E47Au, 0x6168FA72u, 0xC2BF723Cu, 0x822BDBDFu, 0xA0D51ADBu, 0xA28D160Eu, 0x8B35BD6Du, 0xFD270807u, 0xB9EC309Bu, 0x546B8BEDu}},
	// 512 bits
	{{0x7A958637u, 0x6F4C1217u, 0x77488189u, 0x15A8273Fu, 0x5089AB99u, 0x10484FB1u, 0x22F78B79u, 0xA28A7A25u, 0x9E4CEA67u, 0xDFBFC0D0u, 0x45C8630Cu, 0x2567FD96u, 0x55BA149Du, 0x8CD117EAu, 0x79C81A9Eu, 0x76D0C096u}, {0xDD9977E1u, 0xC311BF8Eu, 0xB61AE52Cu, 0xB244B210u, 0x642786DBu, 0xCC4337E2u, 0xB7722B6Du, 0xFFE9ACBFu, 0x96AACA03u, 0x84493A96u, 0xD76311CBu, 0x775E5885u, 0xC1BB685Cu, 0x1664E017u, 0x39874DB6u, 0x4C222D1Bu}, {0x4A7E6E2Du, 0x9ED9044Du, 0x3EA820C4u, 0xE80662BDu, 0xE08CF5C0u, 0x1B30DDB4u, 0x2DFB2F48u, 0x97BEEA86u, 0x9CCA14C8u, 0x44FBA402u, 0x511D7CC9u, 0x725E5CE2u, 0x38510AE8u, 0x9586ACA1u, 0xEC9C9EE4u, 0xB84C46ACu}, {0xA9394F4Eu, 0xAF28E424u, 0xA81387CBu, 0x2CFD4017u, 0x4D38ECF8u, 0x4FDF71A3u, 0x542D8BF7u, 0xBE9CE65Fu, 0x2BF33BBEu, 0x7E1948A9u, 0x9A89980Eu, 0xD3CCEAE9u, 0xECC89479u, 0xD4EB5EB3u, 0xD0A72649u, 0x63ECAB0Bu}},
};

void TestPowers()
{
	int index = 0;
	for (Case const & c : Cases) {
		Number base;
		Number exponent;
		Number modulus;
		std::memcpy(base.Words, c.Base, sizeof(c.Base));
		std::memcpy(exponent.Words, c.Exponent, sizeof(c.Exponent));
		std::memcpy(modulus.Words, c.Modulus, sizeof(c.Modulus));
		Number answer;
		int const code = XMP::ExponentMod(answer.Words, base.Words, exponent.Words, modulus.Words, 0x40);
		char what[64];
		std::snprintf(what, sizeof what, "power %d", index++);
		Check(what, code == 0 && std::memcmp(answer.Words, c.Answer, sizeof(c.Answer)) == 0);
	}
	// The staged state is cleared after.
	Check("power: state cleared", XMP::ModulusDigits == 0 && XMP::ModulusBits == 0 && XMP::ReciprocalShift == 0
		&& XMP::ReciprocalLow == 0 && XMP::ReciprocalHigh == 0 && XMP::Modulus[0] == 0 && XMP::Product[0] == 0
		&& XMP::ReciprocalValue[0] == 0 && XMP::ModulusTop[0] == 0);
}

void TestErrors()
{
	Number answer;
	Number const zero;
	Number const one{1};
	Number const seven{7};
	Number const eleven{11};
	// Exponent 0: 1, and -1 when the base is 0 too.
	answer = Number{9, 9};
	Check("x^0", XMP::ExponentMod(answer.Words, seven.Words, zero.Words, eleven.Words, 0x40) == 0 && answer.Is({1}));
	Check("0^0", XMP::ExponentMod(answer.Words, zero.Words, zero.Words, eleven.Words, 0x40) == -1 && answer.Is({1}));
	// The modulus 0, a base and an exponent not below the modulus.
	Check("modulus 0", XMP::ExponentMod(answer.Words, seven.Words, one.Words, zero.Words, 0x40) == -2 && answer.Is({1}));
	Check("base too big", XMP::ExponentMod(answer.Words, eleven.Words, one.Words, eleven.Words, 0x40) == -3
		&& answer.Is({1}));
	Check("exponent too big", XMP::ExponentMod(answer.Words, seven.Words, eleven.Words, seven.Words, 0x40) == -3);
	Check("exponent too big (base below)", XMP::ExponentMod(answer.Words, one.Words, eleven.Words, seven.Words, 0x40)
		== -4 && answer.Is({1}));
	// Exponent 1: the base itself; 7^2 mod 11 = 5; 0^5 = 0.
	Check("x^1", XMP::ExponentMod(answer.Words, seven.Words, one.Words, eleven.Words, 0x40) == 0 && answer.Is({7}));
	Number const two{2};
	Number const five{5};
	Check("7^2 mod 11", XMP::ExponentMod(answer.Words, seven.Words, two.Words, eleven.Words, 0x40) == 0
		&& answer.Is({5}));
	Check("0^5 mod 11", XMP::ExponentMod(answer.Words, zero.Words, five.Words, eleven.Words, 0x40) == 0
		&& answer.Is({0}));
}

} // namespace

int main()
{
	TestShifts();
	TestReciprocal();
	TestMultiplyAdd();
	TestStage();
	TestModMultiply();
	TestPowers();
	TestErrors();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
