#include "ui/titlepicture.h"

#include "graphics/surface.h"
#include "pending/seams_dialog.h"
#include "runtime/pending.h"
#include "shell/msfont.h"

// gamemd 0x52FF90 Load_Title_Picture(char const *, bool) (?)
void Load_Title_Picture(char const * name, bool show)
{
	DSurface::Hidden->Fill(0);                                  // slot 6
	Draw_Picture_File(name, DSurface::Hidden, &MSFont::Palette); // 0x778210, 0x886080
	if (show) {
		Seam::GScreenClass_UpdatePrimarySurface(true, DSurface::Hidden, nullptr); // 0x4F4780
	}
}

// pending 0x778210 Draw_Picture_File(char const *, Surface *, BytePalette *) (?)
void Draw_Picture_File(char const * name, Surface * surface, BytePalette * palette)
{
	Pending::Call<void>(0x778210, name, surface, palette);
}
