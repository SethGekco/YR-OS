#include "runtime/crtrand.h"

namespace {

// ptd->_holdrand (+0x14 of the thread's data, 0x7D140B), 1 at the
// thread's start.
thread_local unsigned HoldRand = 1;

} // namespace

// gamemd 0x7CB49D CRT::srand(unsigned)
void CRT_srand(unsigned seed)
{
	HoldRand = seed;
}

// gamemd 0x7CB4AA CRT::rand()
int CRT_rand()
{
	HoldRand = HoldRand * 0x343FDu + 0x269EC3u;
	return static_cast<int>(HoldRand >> 16 & 0x7FFF);
}
