#include "pending/seams_upper.h"

#include "bomb/bombclass.h"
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

// pending 0x5C6940 sub_5C6940(unsigned int *, unsigned int, int)
void sub_5C6940(unsigned int * number, unsigned int value, int precision)
{
	Pending::Call<void>(0x5C6940, number, value, precision);
}

// pending 0x5C8500 sub_5C8500(unsigned int *, unsigned int const *, unsigned int const *, unsigned int const *, int)
int sub_5C8500(unsigned int * answer, unsigned int const * base, unsigned int const * exponent,
	unsigned int const * modulus, int precision)
{
	return Pending::Call<int>(0x5C8500, answer, base, exponent, modulus, precision);
}

// pending 0x5F3E70 ObjectClass::Update()
void ObjectClass_Update(ObjectClass * self)
{
	Pending::Call<void>(0x5F3E70, self);
}

// pending 0x5AC370 CellStruct::operator!=(CellStruct const &) const
bool CellStruct_NotEqual(CellStruct const * self, CellStruct const * other)
{
	return Pending::Call<bool>(0x5AC370, self, other);
}

} // namespace Seam
