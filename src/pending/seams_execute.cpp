#include "pending/seams_execute.h"

#include "runtime/pending.h"

namespace Seam {

// pending 0x4F4480 GScreenClass::Render()
void GScreenClass_Render(MapClass * self)
{
	Pending::Call<void>(0x4F4480, self);
}

// pending 0x65D8E0 sub_65D8E0(TeamTypeClass *, int)
bool sub_65D8E0(TeamTypeClass * type, int waypoint)
{
	return Pending::Call<bool>(0x65D8E0, type, waypoint);
}

// pending 0x65EC30 sub_65EC30(TeamTypeClass *, int)
bool sub_65EC30(TeamTypeClass * type, int waypoint)
{
	return Pending::Call<bool>(0x65EC30, type, waypoint);
}

// pending 0x72DDB0 sub_72DDB0()
void sub_72DDB0()
{
	Pending::Call<void>(0x72DDB0);
}

// pending 0x72DEF0 sub_72DEF0()
void sub_72DEF0()
{
	Pending::Call<void>(0x72DEF0);
}

// pending 0x6842F0 sub_6842F0(bool)
void sub_6842F0(bool flag)
{
	Pending::Call<void>(0x6842F0, flag);
}

// pending 0x5BF260 sub_5BF260(int, int, int, int, int)
void sub_5BF260(int movie, int theme, int first, int second, int third)
{
	Pending::Call<void>(0x5BF260, movie, theme, first, second, third);
}

// pending 0x5BF390 sub_5BF390(int, bool)
void sub_5BF390(int movie, bool pause)
{
	Pending::Call<void>(0x5BF390, movie, pause);
}

} // namespace Seam
