// The Westwood Online pass's forwarding seams (pending/seams_wol.h).

#include "pending/seams_wol.h"

#include "runtime/pending.h"
#include "runtime/wstring.h"

// pending 0x5E2CD0 FUN_005E2CD0(wchar_t const *, int, void *, bool)
int Seam::NetShare_Message_Box(WideChar const * text, int kind, bool (*service)(), bool flag)
{
	return Pending::Call<int>(0x5E2CD0, text, kind, service, flag);
}

// pending 0x5E7920 FUN_005E7920()
void Seam::NetShare_Download_Preview()
{
	Pending::Call<void>(0x5E7920);
}

// pending 0x7B82E0 FUN_007B82E0()
Wstring Seam::Wstring_From_Wide_Packed(WideWstring const * wide)
{
	return Pending::Call<Wstring>(0x7B82E0, wide);
}
