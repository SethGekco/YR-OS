// The middle range's forwarding seams (pending/seams_middle.h).

#include "pending/seams_middle.h"

#include "runtime/pending.h"

// (Wave 18g closed the last four: 0x6A5030 SidebarClass::Init_Clear,
// 0x6D02B0 TabClass::Load_Command_Bar, 0x6A5000 SidebarClass::One_Time and
// 0x6922E0 ScrollClass::Update; their callers call the members on the
// map's layer instances.)

// (0x658640 RadarClass::Refresh_Diplomacy_Dialog, opened in wave 18b, was
// closed in the same wave: radar/radarpanels.cpp.)
