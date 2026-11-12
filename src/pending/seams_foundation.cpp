#include "pending/seams_foundation.h"

#include "runtime/pending.h"
#include "wave/waveclass.h"

namespace Seam {

// pending 0x75E950 WaveClass::WaveClass(CoordStruct const &, CoordStruct const &, TechnoClass *, WaveType, AbstractClass *)
WaveClass * WaveClass_New(CoordStruct const & from, CoordStruct const & to, TechnoClass * owner, WaveType type,
	AbstractClass * target)
{
	return Pending::Call<WaveClass *>(0x75E950, &from, &to, owner, type, target);
}

} // namespace Seam
