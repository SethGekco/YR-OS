#include "runtime/pkey.h"

#include "runtime/xmp.h"

#include <cstring>

int PKey::ExponentAnswer = 0; // 0xA8F8F8 (?)

// gamemd 0x5C6940 SetNumber(unsigned int *, unsigned int, int) (?)
void SetNumber(unsigned int * number, unsigned int value, int precision)
{
	for (int i = 0; i < precision; ++i) { // rep stosd
		number[i] = 0;
	}
	number[0] = value;
}

PKey::PKey()
{
	SetNumber(reinterpret_cast<unsigned int *>(Modulus), 0, 0x40);
	SetNumber(reinterpret_cast<unsigned int *>(Exponent), 0, 0x40);
	BitPrecision = 0;
}

// gamemd 0x631F60 PKey::PKey(void const *, void const *) (?)
PKey::PKey(void const * exponent, void const * modulus)
{
	unsigned int * const number = reinterpret_cast<unsigned int *>(Modulus);
	unsigned int * const power = reinterpret_cast<unsigned int *>(Exponent); // +0x100
	SetNumber(number, 0, 0x40); // 0x5C6940
	SetNumber(power, 0, 0x40);
	XMP::DecodeInteger(number, static_cast<unsigned char const *>(modulus), 0x40); // 0x5C6370
	XMP::DecodeInteger(power, static_cast<unsigned char const *>(exponent), 0x40);
	BitPrecision = XMP::SignificantBits(number, 0x40) - 1; // 0x5C6960; +0x200
}

// gamemd 0x631FC0 PKey::EncodeModulus(void *) const (?)
int PKey::EncodeModulus(void * buffer) const
{
	if (buffer == nullptr) {
		return 0;
	}
	return XMP::EncodeInteger(static_cast<unsigned char *>(buffer), reinterpret_cast<unsigned int const *>(Modulus), 0x40); // 0x5C62B0
}

// gamemd 0x631FE0 PKey::EncodeExponent(void *) const (?)
int PKey::EncodeExponent(void * buffer) const
{
	if (buffer == nullptr) {
		return 0;
	}
	return XMP::EncodeInteger(static_cast<unsigned char *>(buffer), reinterpret_cast<unsigned int const *>(Exponent), 0x40); // +0x100
}

// gamemd 0x632030 PKey::DecodeExponent(void const *) (?)
void PKey::DecodeExponent(void const * der)
{
	XMP::DecodeInteger(reinterpret_cast<unsigned int *>(Exponent), static_cast<unsigned char const *>(der), 0x40);
}

// gamemd 0x632000 PKey::DecodeModulus(void const *) (?)
void PKey::DecodeModulus(void const * der)
{
	XMP::DecodeInteger(reinterpret_cast<unsigned int *>(Modulus), static_cast<unsigned char const *>(der), 0x40);
	BitPrecision = XMP::SignificantBits(reinterpret_cast<unsigned int const *>(Modulus), 0x40) - 1;
}

// gamemd 0x632740 PKey::Encrypt(void const *, int, void *) const (?)
int PKey::Encrypt(void const * source, int length, void * dest) const
{
	unsigned char const * from = static_cast<unsigned char const *>(source);
	unsigned char * to = static_cast<unsigned char *>(dest);
	int written = 0;
	if (length < PlainBlockSize()) {
		return 0;
	}
	// The two numbers are stack buffers of 0x40 dwords.
	unsigned int plain[0x40];
	unsigned int crypt[0x40];
	int block;
	do {
		SetNumber(plain, 0, 0x40);
		std::memmove(plain, from, PlainBlockSize()); // 0x7CA090
		SetNumber(crypt, 0, 0x40);
		ExponentAnswer = XMP::ExponentMod(crypt, plain, reinterpret_cast<unsigned int const *>(Exponent),
			reinterpret_cast<unsigned int const *>(Modulus), 0x40);
		std::memcpy(plain, crypt, sizeof(plain)); // rep movsd
		std::memmove(to, plain, CryptBlockSize()); // 0x7CA090
		block = PlainBlockSize();
		length -= block;
		from += block;
		written += block + 1;
		to += block + 1;
	} while (block <= length);
	return written;
}

// gamemd 0x632870 PKey::Decrypt(void const *, int, void *) const (?)
int PKey::Decrypt(void const * source, int length, void * dest) const
{
	unsigned char const * from = static_cast<unsigned char const *>(source);
	unsigned char * to = static_cast<unsigned char *>(dest);
	int written = 0;
	// Three stack buffers of 0x40 dwords; the cipher block is cleared
	// first, before the length is looked at, as in the executable.
	unsigned int crypt[0x40];
	unsigned int plain[0x40];
	unsigned int zero[0x40];
	SetNumber(crypt, 0, 0x40);
	if (length < CryptBlockSize()) {
		return 0;
	}
	int block;
	do {
		// The cipher block is cleared by copying a cleared number over it.
		SetNumber(zero, 0, 0x40);
		std::memcpy(crypt, zero, sizeof(crypt)); // rep movsd
		std::memmove(crypt, from, CryptBlockSize()); // 0x7CA090
		SetNumber(plain, 0, 0x40);
		ExponentAnswer = XMP::ExponentMod(plain, crypt, reinterpret_cast<unsigned int const *>(Exponent),
			reinterpret_cast<unsigned int const *>(Modulus), 0x40);
		std::memcpy(crypt, plain, sizeof(crypt)); // rep movsd
		std::memmove(to, crypt, PlainBlockSize()); // 0x7CA090
		block = PlainBlockSize();
		to += block;
		length += -1 - block;
		from += block + 1;
		written += block;
	} while (block + 1 <= length);
	return written;
}
