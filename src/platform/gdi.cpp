// The GDI shim (platform/gdi.h).

#include "platform/gdi.h"

namespace Platform {

void * (*GetDCHandler)(void * window) = nullptr;
int (*ReleaseDCHandler)(void * window, void * dc) = nullptr;
int (*SetBkModeHandler)(void * dc, int mode) = nullptr;
unsigned (*SetBkColorHandler)(void * dc, unsigned color) = nullptr;
unsigned (*SetTextColorHandler)(void * dc, unsigned color) = nullptr;
void * (*SelectObjectHandler)(void * dc, void * object) = nullptr;
int (*TextOutHandler)(void * dc, int x, int y, char const * text, int count) = nullptr;
int (*DeleteObjectHandler)(void * object) = nullptr;

void * Get_DC(void * window)
{
	return GetDCHandler != nullptr ? GetDCHandler(window) : nullptr;
}

int Release_DC(void * window, void * dc)
{
	return ReleaseDCHandler != nullptr ? ReleaseDCHandler(window, dc) : 0;
}

int Set_Bk_Mode(void * dc, int mode)
{
	return SetBkModeHandler != nullptr ? SetBkModeHandler(dc, mode) : 0;
}

unsigned Set_Bk_Color(void * dc, unsigned color)
{
	return SetBkColorHandler != nullptr ? SetBkColorHandler(dc, color) : 0;
}

unsigned Set_Text_Color(void * dc, unsigned color)
{
	return SetTextColorHandler != nullptr ? SetTextColorHandler(dc, color) : 0;
}

void * Select_Object(void * dc, void * object)
{
	return SelectObjectHandler != nullptr ? SelectObjectHandler(dc, object) : nullptr;
}

int Text_Out(void * dc, int x, int y, char const * text, int count)
{
	return TextOutHandler != nullptr ? TextOutHandler(dc, x, y, text, count) : 0;
}

int Delete_Object(void * object)
{
	return DeleteObjectHandler != nullptr ? DeleteObjectHandler(object) : 0;
}

} // namespace Platform

namespace Platform {

void * (*CreateDIBSectionHandler)(void * dc, void const * info, unsigned usage, void ** bits, void * section,
	unsigned offset) = nullptr;

void * Create_DIB_Section(void * dc, void const * info, unsigned usage, void ** bits, void * section, unsigned offset)
{
	return CreateDIBSectionHandler != nullptr ? CreateDIBSectionHandler(dc, info, usage, bits, section, offset)
	                                          : nullptr;
}

} // namespace Platform
