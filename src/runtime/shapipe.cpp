#include "runtime/shapipe.h"

#include <cstring>

// gamemd 0x477750 SHAPipe::~SHAPipe() (deleting)
SHAPipe::~SHAPipe()
{
	// Pipe's destructor (0x631C80) runs after this; the engine needs none.
}

// gamemd 0x69E9B0 SHAPipe::Put(void const *, int)
int SHAPipe::Put(void const * source, int length)
{
	SHA.Hash(source, length); // 0x69D960 on +0x0C
	return Pipe::Put(source, length); // 0x631D10
}

// gamemd 0x69E9E0 SHAPipe::Result(void *)
int SHAPipe::Result(void * result)
{
	return SHA.Result(result); // 0x69D9E0 on +0x0C
}

namespace {

unsigned Rotate_Left(unsigned value, int bits)
{
	return (value << bits) | (value >> (32 - bits));
}

unsigned Swap_Bytes(unsigned value)
{
	return (value >> 24) | ((value >> 8) & 0xFF00u) | ((value << 8) & 0xFF0000u) | (value << 24);
}

} // namespace

// gamemd 0x69D8C0 SHAPipe::Engine::Process_Partial(void const * &, int &) (?)
void SHAPipe::Engine::Process_Partial(unsigned char const ** data, int * length)
{
	if (*length == 0 || *data == nullptr || (PartialCount == 0 && *length >= 64)) {
		return;
	}
	int take = 64 - PartialCount;
	if (*length < take) {
		take = *length;
	}
	std::memcpy(Partial + PartialCount, *data, static_cast<std::size_t>(take));
	*data += take;
	PartialCount += take;
	*length -= take;
	if (PartialCount == 64) {
		Process_Block(Partial, Acc); // 0x69DB30
		PartialCount = 0;
		Length += 64;
	}
}

// gamemd 0x69D960 SHAPipe::Engine::Hash(void const *, int) (?)
void SHAPipe::Engine::Hash(void const * data, int length)
{
	IsCached = false;
	unsigned char const * bytes = static_cast<unsigned char const *>(data);
	Process_Partial(&bytes, &length);
	if (length == 0) {
		return;
	}
	for (int blocks = length / 64; blocks > 0; --blocks) { // toward zero
		Process_Block(bytes, Acc); // 0x69DB30
		bytes += 64;
		Length += 64;
		length -= 64;
	}
	Process_Partial(&bytes, &length);
}

// gamemd 0x69D9E0 SHAPipe::Engine::Result(void *) (?)
int SHAPipe::Engine::Result(void * result)
{
	if (IsCached) {
		std::memcpy(result, FinalResult, sizeof(FinalResult));
	}
	int const waiting = PartialCount;
	unsigned const total = static_cast<unsigned>(Length + waiting);
	unsigned char block[64];
	std::memcpy(block, Partial, sizeof(block));
	unsigned acc[5];
	std::memcpy(acc, Acc, sizeof(acc));
	block[waiting] = 0x80;
	int start = waiting + 1;
	if (64 - waiting < 9) {
		if (waiting + 1 < 64) {
			std::memset(block + waiting + 1, 0, static_cast<std::size_t>(63 - waiting));
		}
		Process_Block(block, acc);
		start = 0;
	}
	std::memset(block + start, 0, static_cast<std::size_t>(64 - start));
	unsigned const bits = Swap_Bytes(total * 8u); // the count's low word, big-endian
	std::memcpy(block + 60, &bits, 4);
	Process_Block(block, acc);
	for (int i = 0; i < 5; ++i) {
		FinalResult[i] = Swap_Bytes(acc[i]);
	}
	IsCached = true;
	std::memcpy(result, FinalResult, sizeof(FinalResult));
	return 20;
}

// gamemd 0x69DB30 SHAPipe::Engine::Process_Block(void const *, unsigned *) (?)
void SHAPipe::Engine::Process_Block(void const * block, unsigned * acc)
{
	unsigned w[80];
	unsigned char const * bytes = static_cast<unsigned char const *>(block);
	for (int i = 0; i < 16; ++i) {
		unsigned word;
		std::memcpy(&word, bytes + 4 * i, 4);
		w[i] = Swap_Bytes(word);
	}
	for (int i = 16; i < 80; ++i) {
		w[i] = Rotate_Left(w[i - 3] ^ w[i - 8] ^ w[i - 14] ^ w[i - 16], 1);
	}
	unsigned a = acc[0];
	unsigned b = acc[1];
	unsigned c = acc[2];
	unsigned d = acc[3];
	unsigned e = acc[4];
	for (int i = 0; i < 80; ++i) {
		unsigned f;
		unsigned k;
		if (i < 20) {
			f = ((c ^ d) & b) ^ d;
			k = 0x5A827999u;
		} else if (i < 40) {
			f = b ^ c ^ d;
			k = 0x6ED9EBA1u;
		} else if (i < 60) {
			f = ((b | c) & d) | (b & c);
			k = 0x8F1BBCDCu;
		} else {
			f = b ^ c ^ d;
			k = 0xCA62C1D6u;
		}
		unsigned const next = Rotate_Left(a, 5) + w[i] + k + f + e;
		e = d;
		d = c;
		c = Rotate_Left(b, 30);
		b = a;
		a = next;
	}
	acc[0] += a;
	acc[1] += b;
	acc[2] += c;
	acc[3] += d;
	acc[4] += e;
}
