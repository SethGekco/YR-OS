#include "pending/seams_foundation.h"

#include "game/optionsdialog.h"
#include "mpgamemode/mpscore.h"
#include "runtime/pending.h"
#include "shell/mapselect.h"
#include "ui/ownerdraw.h"

namespace Seam {

// pending 0x4C3E30 Show_Who_Was_Responsible() (?)
void Show_Who_Was_Responsible()
{
	return Pending::Call<void>(0x4C3E30);
}

// Converted in wave 23b by the middle range (MapSelect::Map_Selection,
// shell/mapselect.h).
char const * Map_Selection(ScenarioClass * scenario)
{
	return MapSelect::Map_Selection(scenario); // 0x5ADD10
}

// Converted in wave 23b by the middle range (MapSelect::Next_Mission,
// shell/mapselect.h).
char const * Next_Mission(ScenarioClass * scenario, char const * name)
{
	return MapSelect::Next_Mission(scenario, name); // 0x5ADE20
}

// Converted in wave 23b by the middle range (MPScore::Presentation,
// mpgamemode/mpscore.h). The object is not read: the converted function
// is static.
void MPScore_Presentation(MPScore *)
{
	MPScore::Presentation(); // 0x5C9720
}

// pending 0x6C8E80 ScoreClass::Presentation() (?)
void Score_Presentation(void * score)
{
	return Pending::Call<void>(0x6C8E80, score);
}

// Converted in wave 23b (OwnerDraw::LoadAllArt, ui/ownerdrawart.cpp).
void OwnerDraw_Load_Frame_Art()
{
	OwnerDraw::LoadAllArt(); // 0x72AA40
}

// Converted in wave 23b by the middle range (game/optionsdialog.cpp).
void Options_Dialog()
{
	::Options_Dialog(); // 0x55FC80
}

// Converted in wave 23b (OwnerDraw::LoadFSArt, ui/ownerdrawart.cpp).
void OwnerDraw_Load_Campaign_Art()
{
	OwnerDraw::LoadFSArt(); // 0x72D9A0
}

// Converted in wave 23b (OwnerDraw::UnloadFSArt, ui/ownerdrawart.cpp).
void OwnerDraw_Unload_Campaign_Art()
{
	OwnerDraw::UnloadFSArt(); // 0x72DAA0
}

// pending 0x77B2A0 WOL::Main(bool) (?)
int WOL_Main(bool resumed)
{
	return Pending::Call<int>(0x77B2A0, resumed);
}

} // namespace Seam
