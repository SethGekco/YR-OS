#include "pending/seams_upper.h"

#include "runtime/pending.h"

namespace Seam {

// pending 0x534FA0 Game::Prepare_Side_Mixfiles(int) (?)
bool Game_Prepare_Side_Mixfiles(int side)
{
	return Pending::Call<bool>(0x534FA0, side);
}

// pending 0x5BDF70 MouseClass::Load(IStream *)
long MouseClass_Load(DisplayClass * self, IStream * stream)
{
	return Pending::Call<long>(0x5BDF70, self, stream);
}

// pending 0x534450 Game::Clear_All_Objects() (?)
void Game_Clear_All_Objects()
{
	Pending::Call<void>(0x534450);
}

// pending 0x52CB90 Game::Init_Campaigns() (?)
void Game_Init_Campaigns()
{
	Pending::Call<void>(0x52CB90);
}

// pending 0x6370B0 PlanningTokenClass::Clear_All() (?)
void PlanningTokenClass_Clear_All()
{
	Pending::Call<void>(0x6370B0);
}

// pending 0x5BDF50 MouseClass::Init_Clear() (?)
void MouseClass_Init_Clear(DisplayClass * self)
{
	Pending::Call<void>(0x5BDF50, self);
}

} // namespace Seam
