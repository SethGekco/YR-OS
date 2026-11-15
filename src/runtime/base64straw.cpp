#include "runtime/base64straw.h"

#include "runtime/base64.h"

#include <cstddef>
#include <cstring>

// gamemd 0x52AEA0 Base64Straw::~Base64Straw() (deleting) (?)
Base64Straw::~Base64Straw()
{
	// Only Straw's destructor (0x6C9850).
}

// gamemd 0x42DF90 Base64Straw::Get(void *, int) (?)
int Base64Straw::Get(void * buffer, int length)
{
	// The block read from the source and the one coded into.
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
	int total = 0;
	if (length <= 0) {
		return 0;
	}
	auto * to = static_cast<unsigned char *>(buffer);
	for (;;) {
		if (Counter > 0) {
			int take = length;
			if (Counter <= length) {
				take = Counter;
			}
			// From the block's end (see the header).
			std::memmove(to, toBlock + (toSize - Counter), static_cast<std::size_t>(take)); // 0x7CA090
			Counter -= take;
			length -= take;
			to += take;
			total += take;
		}
		if (length == 0) {
			return total;
		}
		int const read = Straw::Get(fromBlock, fromSize); // 0x6C98E0, a direct call
		Counter = Mode == Encode ? Base64Encode(fromBlock, read, toBlock, toSize)  // 0x42FD30
								 : Base64Decode(fromBlock, read, toBlock, toSize); // 0x42FE50
		if (Counter == 0 || length <= 0) {
			return total;
		}
	}
}
