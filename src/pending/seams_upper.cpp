#include "pending/seams_upper.h"

#include "runtime/pending.h"

namespace Seam {

// (0x5BDF70 MouseClass::Load had a forwarder here; converted in wave
// 19g.)

// pending 0x5E2820 FUN_005e2820(int, wchar_t const *, HWND)
void List_Add_Text(int color, WideChar const * text, void * list)
{
	Pending::Call<void>(0x5E2820, color, text, list);
}

// pending 0x5F0120 FUN_005f0120()
bool NullModem_Reconnect()
{
	return Pending::Call<bool>(0x5F0120);
}

// pending 0x5BCC90 FUN_005bcc90() (?)
void DebugPage_Clear(void * page)
{
	Pending::Call<void>(0x5BCC90, page);
}

// pending 0x5BD1F0 DebugPage::Printf(char const *, ...) (?)
void DebugPage_Printf(void * page, char const * format, char const * name, int value)
{
	Pending::Call<void>(0x5BD1F0, page, format, name, value);
}

// pending 0x5CAFC0 FUN_005cafc0() (?)
int CPU_Speed()
{
	return Pending::Call<int>(0x5CAFC0);
}

} // namespace Seam
