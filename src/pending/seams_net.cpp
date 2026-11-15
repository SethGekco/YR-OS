// The network pass's forwarding seams (pending/seams_net.h).

#include "pending/seams_net.h"

#include "ini/cciniclass.h"
#include "runtime/pending.h"
#include "ui/ownerdraw.h"
#include "ui/ui.h"

// pending 0x5BB6E0 FUN_005BB6E0(int)
void Seam::ModemRegistryEntry_Construct(ModemRegistryEntry * self, int index)
{
	Pending::Call<void>(0x5BB6E0, self, index);
}

// pending 0x406F70 Audio::Service() (?)
void Seam::Audio_Service()
{
	Pending::Call<void>(0x406F70);
}

// pending 0x4FB0E0 HouseClass::Place_Object(AbstractType, int, bool, CellStruct const*) (?)
bool Seam::HouseClass_Place_Object(HouseClass * self, int kind, int heapID, bool naval, CellStruct const * cell)
{
	return Pending::Call<bool>(0x4FB0E0, self, kind, heapID, naval, cell);
}

// pending 0x50A5C0 HouseClass::Become_Computer() (?)
void Seam::HouseClass_Become_Computer(HouseClass * self)
{
	Pending::Call<void>(0x50A5C0, self);
}

// pending 0x5E2700 FUN_005E2700(int, wchar_t const*, ...)
void Seam::Print_To_Chat_Output(int color, WideChar const * format, WideChar const * first, WideChar const * second)
{
	Pending::Call<void>(0x5E2700, color, format, first, second);
}

// pending 0x5E2790 FUN_005E2790(int, wchar_t const*, ...)
void Seam::Print_To_Chat_Output_5B5(int color, WideChar const * format)
{
	Pending::Call<void>(0x5E2790, color, format);
}

// pending 0x5BC3C0 DebugPages::Show() (?)
void Seam::DebugPages_Show()
{
	Pending::Call<void>(0x5BC3C0);
}

// pending 0x5BC450 DebugPages::Page(int) (?)
void * Seam::DebugPages_Page(int index)
{
	return Pending::Call<void *>(0x5BC450, index);
}

// pending 0x5BCC40 DebugPage::Set_Cursor(int, int) (?)
void Seam::DebugPages_Set_Cursor(void * page, int x, int y)
{
	Pending::Call<void>(0x5BCC40, page, x, y);
}

// pending 0x5BD1F0 DebugPage::Printf(char const *, ...) (?)
void Seam::DebugPages_Print(void * page, char const * format, int first, int second)
{
	Pending::Call<void>(0x5BD1F0, page, format, first, second);
}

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

// pending 0x5DFE00 NetShare::Answer_Query(GlobalPacketType *, IPXAddressClass *) (?)
bool Seam::NetShare_Answer_Query(GlobalPacketType * packet, IPXAddressClass * address)
{
	return Pending::Call<bool>(0x5DFE00, packet, address);
}
