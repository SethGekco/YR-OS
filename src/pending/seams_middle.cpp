// The middle range's forwarding seams (pending/seams_middle.h).

#include "pending/seams_middle.h"

#include "runtime/pending.h"

// pending 0x6A5030 SidebarClass::Init_Clear() (?)
void Seam::SidebarClass_Init_Clear(MapClass * self)
{
	Pending::Call<void>(0x6A5030, self);
}

// pending 0x69E210 SHPReference::Clear_All() (?)
void Seam::SHPReference_Clear_All()
{
	Pending::Call<void>(0x69E210);
}

// pending 0x722C40 TiberiumClass::Growth_All() (?)
void Seam::TiberiumClass_Growth_All()
{
	Pending::Call<void>(0x722C40);
}

// pending 0x7221B0 TiberiumClass::Spread_All() (?)
void Seam::TiberiumClass_Spread_All()
{
	Pending::Call<void>(0x7221B0);
}

// pending 0x647040 EventClass::Queue_Options() (?)
bool Seam::EventClass_Queue_Options()
{
	return Pending::Call<bool>(0x647040);
}

// pending 0x6ABC40 TabClass::Special_Dialog() (?)
void Seam::TabClass_Special_Dialog(MapClass * self)
{
	Pending::Call<void>(0x6ABC40, self);
}

// pending 0x72F350 OwnerDraw::Load_Side_Art() (?)
void Seam::OwnerDraw_Load_Side_Art()
{
	Pending::Call<void>(0x72F350);
}

// pending 0x72F440 OwnerDraw::Set_Side_Color(int) (?)
void Seam::OwnerDraw_Set_Side_Color(int side)
{
	Pending::Call<void>(0x72F440, side);
}

// pending 0x674650 RulesClass::Read_AdvancedCommandBar(CCINIClass *, bool)
bool Seam::RulesClass_Read_AdvancedCommandBar(RulesClass * self, CCINIClass * ini, bool multiplayer)
{
	return Pending::Call<bool>(0x674650, self, ini, multiplayer);
}

// pending 0x6D02B0 TabClass::Load_Command_Bar() (?)
void Seam::TabClass_Load_Command_Bar(MapClass * self)
{
	Pending::Call<void>(0x6D02B0, self);
}

// pending 0x6A5000 SidebarClass::One_Time()
void Seam::SidebarClass_One_Time(MapClass * self)
{
	Pending::Call<void>(0x6A5000, self);
}

// pending 0x6922E0 ScrollClass::Update(int const &, Point2D const &)
void Seam::ScrollClass_Update(MapClass * self, int const & key, Point2D const & mouse)
{
	Pending::Call<void>(0x6922E0, self, &key, &mouse);
}
