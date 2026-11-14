#include "pending/seams_foundation.h"

#include "runtime/pending.h"

namespace Seam {

// pending 0x4BA770 DSurface::Create_Primary(DSurface * *)
Surface * DSurface_Create_Primary(Surface ** backBuffer)
{
	return Pending::Call<Surface *>(0x4BA770, backBuffer);
}

// pending 0x6D03A0 TabClass::sub_6D03A0()
void TabClass_sub_6D03A0(TabClass * self)
{
	Pending::Call<void>(0x6D03A0, self);
}

// pending 0x608070 OwnerDraw::FadeDialog(HWND) (?)
bool OwnerDraw_FadeDialog(void * window)
{
	return Pending::Call<bool>(0x608070, window);
}

// pending 0x67E440 ScenarioClass::LoadGame(const char*)
bool ScenarioClass_LoadGame(char const * name)
{
	return Pending::Call<bool>(0x67E440, name);
}

// pending 0x67CEF0 ScenarioClass::SaveGame(const char*, const wchar_t*, bool)
bool ScenarioClass_SaveGame(char const * name, WideChar const * description, bool barGraph)
{
	return Pending::Call<bool>(0x67CEF0, name, description, barGraph);
}

} // namespace Seam
