#include "pending/seams_lower.h"

#include "runtime/pending.h"

namespace Seam {

// pending 0x70F0B0 FUN_0070f0b0
int sub_70F0B0(int action, CellStruct const * cell, ObjectClass * object)
{
	return Pending::Call<int>(0x70F0B0, action, cell, object);
}

// pending 0x731CB0 FUN_00731cb0
int sub_731CB0()
{
	return Pending::Call<int>(0x731CB0);
}

// pending 0x731CC0 FUN_00731cc0
int sub_731CC0()
{
	return Pending::Call<int>(0x731CC0);
}

// pending 0x731CF0 FUN_00731cf0
void sub_731CF0()
{
	Pending::Call<void>(0x731CF0);
}

// pending 0x6D9FF0 FUN_006d9ff0
void TacticalClass_sub_6D9FF0(TacticalClass * self, void (*callback)(ObjectClass * object))
{
	Pending::Call<void>(0x6D9FF0, self, callback);
}

// pending 0x639040 FUN_00639040
bool sub_639040()
{
	return Pending::Call<bool>(0x639040);
}

// pending 0x639130 FUN_00639130
bool sub_639130()
{
	return Pending::Call<bool>(0x639130);
}

// pending 0x7327D0 Game::UICommands_TypeSelect_7327D0(const char*)
void Game_UICommands_TypeSelect_7327D0(char const * id)
{
	Pending::Call<void>(0x7327D0, id);
}

// pending 0x732600 FUN_00732600
void sub_732600(char const * id)
{
	Pending::Call<void>(0x732600, id);
}

} // namespace Seam
