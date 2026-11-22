// The network pass's forwarding seams (pending/seams_net.h).

#include "pending/seams_net.h"

#include "audio/audiocontroller.h"
#include "ini/cciniclass.h"
#include "lobby/modemregistry.h"
#include "ui/ownerdraw.h"
#include "ui/ui.h"

// The registry's modem: ModemRegistryEntry's constructor (0x5BB6E0) is
// real since wave 22a (the lobby pass, lobby/modemregistry.cpp), so the
// forwarder is the real call.
void Seam::ModemRegistryEntry_Construct(ModemRegistryEntry * self, int index)
{
	ModemRegistry::Construct(self, index); // 0x5BB6E0
}

// The sound serviced: Audio::Service (0x406F70) is real since wave 19b
// (audio/audioservice.cpp), so the forwarder is the real call.
void Seam::Audio_Service()
{
	Audio::Service(); // 0x406F70
}

// (0x5BC3C0 DebugPages::Show had a forwarder here; converted in wave
// 20b, game/debugpages.h. Game::Process_Network_Events calls it.)

// (0x5BC450 DebugPages::Page, 0x5BCC40 DebugPage::Set_Cursor and 0x5BD1F0
// DebugPage::Printf had forwarders here; converted in wave 20a.)

// The real call: OwnerDraw::LoadScoreArt (0x72D300), converted in wave
// 19a (ui/ownerdrawart.cpp).
void Seam::OwnerDraw_Load_Score_Art(int side)
{
	OwnerDraw::LoadScoreArt(side);
}

// The real call: OwnerDraw::UnloadScoreArt (0x72D350), converted in wave
// 19a (ui/ownerdrawart.cpp).
void Seam::OwnerDraw_Unload_Score_Art()
{
	OwnerDraw::UnloadScoreArt();
}

// The real call: OwnerDraw::LoadEndScoreArt (0x72D730), converted in
// wave 19a (ui/ownerdrawart.cpp).
void Seam::OwnerDraw_Load_End_Score_Art(int side)
{
	OwnerDraw::LoadEndScoreArt(side);
}

// The real call: OwnerDraw::UnloadEndScoreArt (0x72D780), converted in
// wave 19a (ui/ownerdrawart.cpp).
void Seam::OwnerDraw_Unload_End_Score_Art()
{
	OwnerDraw::UnloadEndScoreArt();
}

// The real call: UI::RunModalDialog (0x60D380), converted in wave 19a
// (ui/ui.cpp).
int Seam::UI_Run_Modal_Dialog(char const * name, Platform::DialogProc proc, bool flag)
{
	return UI::RunModalDialog(name, proc, flag);
}

// (0x5DFE00 NetShare::Answer_Query had a forwarder here; converted in
// wave 20b, session/netsharequery.h. Game::Service_Global_Channel and
// CampaignScoreClass::Show call it.)
