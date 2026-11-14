#include "runtime/base64pipe.h"

#include "runtime/base64.h"

#include <cstring>

// gamemd 0x52AEE0 Base64Pipe::~Base64Pipe() (deleting) (?)
Base64Pipe::~Base64Pipe()
{
	// Only Pipe's destructor (0x631C80).
}

// gamemd 0x42DDB0 Base64Pipe::Put(void const *, int) (?)
int Base64Pipe::Put(void const * source, int length)
{
	if (source == nullptr || length < 1) {
		return Pipe::Put(source, length);
	}
	unsigned char const * from = static_cast<unsigned char const *>(source);
	// The block filled from the source and the one coded into.
	unsigned char * fromBlock;
	int fromSize;
	unsigned char * toBlock;
	int toSize;
	if (Mode == Encode) {
		fromBlock = Plain;
		fromSize = 3;
		toBlock = reinterpret_cast<unsigned char *>(Coded);
		toSize = 4;
	} else {
		fromBlock = reinterpret_cast<unsigned char *>(Coded);
		fromSize = 4;
		toBlock = Plain;
		toSize = 3;
	}
	auto code = [&](void const * block) {
		return Mode == Encode ? Base64Encode(block, fromSize, toBlock, toSize)
			: Base64Decode(block, fromSize, toBlock, toSize);
	};
	int total = 0;
	if (Counter > 0) {
		int take = length;
		if (length >= fromSize - Counter) {
			take = fromSize - Counter;
		}
		std::memmove(fromBlock + Counter, from, static_cast<std::size_t>(take)); // 0x7CA090
		Counter += take;
		length -= take;
		from += take;
		if (Counter == fromSize) {
			// Assigned, not added (the total is 0 here anyway).
			total = Pipe::Put(toBlock, code(fromBlock));
			Counter = 0;
		}
	}
	while (length >= fromSize) {
		int const coded = code(from);
		from += fromSize;
		total += Pipe::Put(toBlock, coded);
		length -= fromSize;
	}
	if (length > 0) {
		std::memmove(fromBlock, from, static_cast<std::size_t>(length)); // 0x7CA090
		Counter = length;
	}
	return total;
}

// gamemd 0x42DF40 Base64Pipe::Flush() (?)
int Base64Pipe::Flush()
{
	int written = 0;
	if (Counter != 0) {
		if (Mode == Encode) {
			written = Pipe::Put(Coded, Base64Encode(Plain, Counter, Coded, 4));
		} else {
			written = Pipe::Put(Plain, Base64Decode(Coded, Counter, Plain, 3));
		}
		Counter = 0;
	}
	return Pipe::Flush() + written;
}
