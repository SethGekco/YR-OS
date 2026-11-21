// The middle range's forwarding seams (pending/seams_middle.h).

#include "pending/seams_middle.h"

#include "runtime/pending.h"

// (Wave 18g closed the last four: 0x6A5030 SidebarClass::Init_Clear,
// 0x6D02B0 TabClass::Load_Command_Bar, 0x6A5000 SidebarClass::One_Time and
// 0x6922E0 ScrollClass::Update; their callers call the members on the
// map's layer instances.)

// (0x658640 RadarClass::Refresh_Diplomacy_Dialog, opened in wave 18b, was
// closed in the same wave: radar/radarpanels.cpp.)

namespace Seam {

// pending 0x732280 Game::CombatantSelect(bool) (?)
void Game_CombatantSelect(bool shiftUp)
{
	Pending::Call<void>(0x732280, shiftUp);
}

// pending 0x733380 Game::HealthNav(bool) (?)
void Game_HealthNav(bool shiftUp)
{
	Pending::Call<void>(0x733380, shiftUp);
}

// pending 0x7336C0 Game::VeterancyNav(bool) (?)
void Game_VeterancyNav(bool shiftUp)
{
	Pending::Call<void>(0x7336C0, shiftUp);
}

// pending 0x732CA0 Game::BeginTypeSelect() (?)
void Game_BeginTypeSelect()
{
	Pending::Call<void>(0x732CA0);
}

// pending 0x732CC0 Game::EndTypeSelect() (?)
void Game_EndTypeSelect()
{
	Pending::Call<void>(0x732CC0);
}

} // namespace Seam
