// The middle range's forwarding seams (pending/seams_middle.h).

#include "pending/seams_middle.h"

#include "runtime/pending.h"

// (Wave 18g closed the last four: 0x6A5030 SidebarClass::Init_Clear,
// 0x6D02B0 TabClass::Load_Command_Bar, 0x6A5000 SidebarClass::One_Time and
// 0x6922E0 ScrollClass::Update; their callers call the members on the
// map's layer instances.)

// (0x658640 RadarClass::Refresh_Diplomacy_Dialog, opened in wave 18b, was
// closed in the same wave: radar/radarpanels.cpp.)

// (The five forwarders of wave 19b, 0x732280, 0x733380, 0x7336C0,
// 0x732CA0 and 0x732CC0, were closed in wave 20a: game/typeselecting.cpp.)

// (0x694760 Send_Remote_File, opened in wave 20b, was closed in wave 21b:
// session/sendfile.cpp.)

// (0x600630, the list cell's constructor, opened in wave 21b, was closed
// in wave 21b: OwnerDraw::Construct_List_Cell in ui/ownerdrawdialogs.cpp.)

// pending 0x60D320 FUN_0060d320()
int Seam::OwnerDraw_Dialog_Value(void * window)
{
	return Pending::Call<int>(0x60D320, window);
}

// pending 0x7A2750 FUN_007a2750()
void Seam::WOL_Ask_Guest_To_Accept()
{
	Pending::Call<void>(0x7A2750);
}
