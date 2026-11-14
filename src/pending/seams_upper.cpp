#include "pending/seams_upper.h"

#include "runtime/pending.h"

namespace Seam {

// pending 0x534FA0 Game::Prepare_Side_Mixfiles(int) (?)
bool Game_Prepare_Side_Mixfiles(int side)
{
	return Pending::Call<bool>(0x534FA0, side);
}

// pending 0x5349C0 Theater::Init(TheaterType)
void Theater_Init(int theater)
{
	Pending::Call<void>(0x5349C0, theater);
}

// pending 0x4C6320 EvadeClass::Load(IStream *) (?)
long EvadeClass_Load(EvadeClass * self, IStream * stream)
{
	return Pending::Call<long>(0x4C6320, self, stream);
}

// pending 0x5BDF70 MouseClass::Load(IStream *)
long MouseClass_Load(DisplayClass * self, IStream * stream)
{
	return Pending::Call<long>(0x5BDF70, self, stream);
}

// pending 0x751710 VocClass::LoadTracked(IStream *) (?)
long VocClass_LoadTracked(IStream * stream)
{
	return Pending::Call<long>(0x751710, stream);
}

// pending 0x4A8930 DisplayClass::Init_IO()
void DisplayClass_Init_IO(DisplayClass * self)
{
	Pending::Call<void>(0x4A8930, self);
}

} // namespace Seam
