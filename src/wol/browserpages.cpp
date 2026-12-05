// The browser page openers (wol/waitdialog.h), wave 26 (w26b13): kept
// apart from Open_Browser_Dialog so a test can stand in for it.

#include "wol/waitdialog.h"

// gamemd 0x77D8C0 WOL::Open_Battleclans_Page() (?)
// gamemd 0x77D8D0 WOL::Open_Battleclans_Page() (?) (the second copy)
void WOL::Open_Battleclans_Page()
{
	Open_Browser_Dialog("Battleclans"); // 0x84A45C; 0x773E90
}

// gamemd 0x77D8E0 WOL::Open_Ladder_Page() (?)
void WOL::Open_Ladder_Page()
{
	Open_Browser_Dialog("Ladder"); // 0x84A468
}

// gamemd 0x77D8F0 WOL::Open_News_Page() (?)
void WOL::Open_News_Page()
{
	Open_Browser_Dialog("News"); // 0x84A470
}

// gamemd 0x77D900 WOL::Open_Manage_Page() (?)
void WOL::Open_Manage_Page()
{
	Open_Browser_Dialog("Manage"); // 0x84A478
}
