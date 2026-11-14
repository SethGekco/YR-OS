#include "pending/seams_upper.h"

#include "bomb/bombclass.h"
#include "runtime/pending.h"

namespace Seam {

// BombClass::Detonate() (0x438720, converted in wave 13b)
void BombClass_Detonate(BombClass * self)
{
	self->Detonate();
}

// pending 0x560BF0 sub_560BF0(int, int)
bool sub_560BF0(int width, int height)
{
	return Pending::Call<bool>(0x560BF0, width, height);
}

} // namespace Seam
