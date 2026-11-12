#include "pending/seams_team.h"

#include "runtime/pending.h"

namespace Seam {

// pending 0x410960 AbstractTypeClass::AbstractTypeClass(noinit_t)
void AbstractTypeClass_NoInit(AbstractTypeClass * self)
{
	Pending::Call<void>(0x410960, self);
}

// pending 0x523C90 InfantryTypeClass::FindIndex(char const *)
int InfantryTypeClass_FindIndex(char const * name)
{
	return Pending::Call<int>(0x523C90, name);
}

// pending 0x41CAA0 AircraftTypeClass::FindIndex(char const *)
int AircraftTypeClass_FindIndex(char const * name)
{
	return Pending::Call<int>(0x41CAA0, name);
}

// pending 0x475540 INIClass::ReadHouseType(const char*, const char*, int)
int INIClass_ReadHouseType(INIClass * self, char const * section, char const * key, int defaultValue)
{
	return Pending::Call<int>(0x475540, self, section, key, defaultValue);
}

// pending 0x475610 INIClass::WriteHouseType(const char*, const char*, int)
void INIClass_WriteHouseType(INIClass * self, char const * section, char const * key, int value)
{
	Pending::Call<void>(0x475610, self, section, key, value);
}

// pending 0x4F6A00 HouseClass::Power_Output() const
long HouseClass_Power_Output(HouseClass * self)
{
	return Pending::Call<long>(0x4F6A00, self);
}

// pending 0x4F6A10 HouseClass::Power_Drain() const
long HouseClass_Power_Drain(HouseClass * self)
{
	return Pending::Call<long>(0x4F6A10, self);
}

// pending 0x509610 HouseClass::CanFillTaskForce(TeamTypeClass *)
bool HouseClass_sub_509610(HouseClass * self, TeamTypeClass * type)
{
	return Pending::Call<bool>(0x509610, self, type);
}

// pending 0x4E0080 FootClass::sub_4E0080()
bool FootClass_sub_4E0080(FootClass * self)
{
	return Pending::Call<bool>(0x4E0080, self);
}

// pending 0x4DA020 FootClass::sub_4DA020(CellStruct *, CellStruct const *)
CellStruct * FootClass_sub_4DA020(FootClass * self, CellStruct * out, CellStruct const * in)
{
	return Pending::Call<CellStruct *>(0x4DA020, self, out, in);
}

} // namespace Seam
