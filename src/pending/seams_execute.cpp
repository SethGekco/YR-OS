#include "pending/seams_execute.h"

#include "runtime/pending.h"

namespace Seam {

// pending 0x5BF390 sub_5BF390(int, bool)
void sub_5BF390(int movie, bool pause)
{
	Pending::Call<void>(0x5BF390, movie, pause);
}

} // namespace Seam
