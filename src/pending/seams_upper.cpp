#include "pending/seams_upper.h"

#include "runtime/pending.h"

namespace Seam {

// pending 0x5FF850 SpotlightClass::Draw()
void SpotlightClass_Draw(SpotlightClass * self)
{
	Pending::Call<void>(0x5FF850, self);
}

// pending 0x4690B0 BulletClass::Detonate(CoordStruct const &)
void BulletClass_Detonate(BulletClass * self, CoordStruct const & coords)
{
	Pending::Call<void>(0x4690B0, self, &coords);
}

// pending 0x438720 BombClass::Detonate()
void BombClass_Detonate(BombClass * self)
{
	Pending::Call<void>(0x438720, self);
}

// pending 0x560BF0 sub_560BF0(int, int)
bool sub_560BF0(int width, int height)
{
	return Pending::Call<bool>(0x560BF0, width, height);
}

} // namespace Seam
