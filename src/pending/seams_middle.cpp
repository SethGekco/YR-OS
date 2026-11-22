// The middle range's forwarding seams (pending/seams_middle.h).

#include "pending/seams_middle.h"

#include "ui/ownerdraw.h"

#include "wol/accept.h"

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

// The real call: OwnerDraw::GetDialogID (0x60D320), converted in wave
// 22a (ui/ownerdrawlayout.cpp); the forwarder stays for its caller in the
// lobby's files.
int Seam::OwnerDraw_Dialog_Value(void * window)
{
	return OwnerDraw::GetDialogID(window); // 0x60D320
}

void Seam::WOL_Ask_Guest_To_Accept()
{
	WOL::Ask_Guest_To_Accept(); // 0x7A2750
}
