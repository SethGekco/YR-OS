#include "pending/seams_upper.h"

#include "runtime/pending.h"

namespace Seam {

InputManagerClass * InputManagerInstance = nullptr; // 0x87F770

// pending 0x54F720 InputManagerClass::DoSomething()
void InputManagerClass_DoSomething(InputManagerClass * self)
{
	Pending::Call<void>(0x54F720, self);
}

} // namespace Seam
