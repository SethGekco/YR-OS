#include "pending/seams_middle.h"

#include "runtime/pending.h"

namespace Seam {

// pending 0x688380 ScenarioClass::StartingCells() (?)
void ScenarioClass_StartingCells(DynamicVectorClass<CellStruct> * out)
{
	Pending::Call<void>(0x688380, out);
}

} // namespace Seam
