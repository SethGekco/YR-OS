#include "ui/titlepicture.h"

#include "convert/convertclass.h"
#include "display/displayclass.h"
#include "drawing/shapedraw.h"
#include "file/ccfileclass.h"
#include "graphics/readpcx.h"
#include "graphics/surface.h"
#include "shell/msengine.h"
#include "shell/msfont.h"
#include "tactical/tacticalclass.h"
#include "ui/ownerdraw.h"

// gamemd 0x52FEC0 Draw_Dialog_Frame(Surface *, bool) (?)
void Draw_Dialog_Frame(Surface * surface, bool show)
{
	if (surface == nullptr) {
		surface = DSurface::Hidden; // 0x88730C
	}
	surface->Fill(0); // slot 6
	// The frame with its main screen on a 16-bit surface of the surface's
	// size (the BSurface constructor in line, operator new 0x7C8E17),
	// copied whole onto the surface.
	int const width = surface->GetWidth();   // slot 31
	int const height = surface->GetHeight(); // slot 32
	RectangleStruct const whole{0, 0, width, height};
	BSurface * const frame = new BSurface(width, height);
	OwnerDraw::DrawFrameAndScreen(frame, &whole, false); // 0x72E820
	surface->CopyFromWhole(frame, false, true);          // slot 1
	delete frame;                                         // slot 0 with 1
	if (show) {
		DisplayClass::UpdatePrimarySurface(false, surface, nullptr); // 0x4F4780
	}
}

// The same byte as MSEngine::RedrawPending (one global, two names).
bool & DialogFrameDirty = MSEngine::RedrawPending; // 0x8A00A0

// gamemd 0x52FFD0 Clear_Hidden_Surface(bool) (?)
void Clear_Hidden_Surface(bool show)
{
	DSurface::Hidden->Fill(0); // 0x88730C; slot 6
	if (show) {
		DisplayClass::UpdatePrimarySurface(true, DSurface::Hidden, nullptr); // 0x4F4780
	}
}

// gamemd 0x532100 Refresh_Dialog_Frame(bool) (?)
void Refresh_Dialog_Frame(bool force)
{
	if (!DialogFrameDirty && !force) {
		return;
	}
	DialogFrameDirty = false;
	Draw_Dialog_Frame(nullptr, true);                                    // 0x52FEC0
	DisplayClass::UpdatePrimarySurface(false, DSurface::Hidden, nullptr); // 0x4F4780; 0x88730C
}

// gamemd 0x52FF90 Load_Title_Picture(char const *, bool) (?)
void Load_Title_Picture(char const * name, bool show)
{
	DSurface::Hidden->Fill(0);                                  // slot 6
	Draw_Picture_File(name, DSurface::Hidden, &MSFont::Palette); // 0x778210, 0x886080
	if (show) {
		DisplayClass::UpdatePrimarySurface(true, DSurface::Hidden, nullptr); // 0x4F4780
	}
}

// gamemd 0x778210 Draw_Picture_File(char const *, Surface *, BytePalette *) (?)
void Draw_Picture_File(char const * name, Surface * surface, BytePalette * palette)
{
	CCFileClass file(name); // 0x4739F0
	// The PCX palette, for an 8-bit picture, goes to `palette`.
	Surface * const picture = Read_PCX_File(&file, palette, nullptr, 0); // 0x630310
	if (picture == nullptr) {
		return; // the file's destructors (0x43AE50, 0x431B80)
	}
	// The dialog frame first: drawn with its main screen on a 16-bit
	// surface of the surface's size (the BSurface constructor in line,
	// operator new 0x7C8E17) and copied whole onto the surface.
	int const width = surface->GetWidth();   // slot 31
	int const height = surface->GetHeight(); // slot 32
	RectangleStruct const whole{0, 0, width, height};
	BSurface * const frame = new BSurface(width, height);
	OwnerDraw::DrawFrameAndScreen(frame, &whole, false); // 0x72E820
	surface->CopyFromWhole(frame, false, true);          // slot 1
	delete frame;                                         // slot 0 with 1

	// The picture centred in the tactical view on a surface wider than
	// 1024 (the constant at 0x7F5BE8); at the corner otherwise.
	int x = 0;
	int y = 0;
	int const pictureWidth = picture->GetWidth();
	int const pictureHeight = picture->GetHeight();
	if (surface->GetWidth() > 1024) {
		RectangleStruct view;
		RectangleStruct const * const bounds = TacticalClass::ViewBounds(&view); // 0x72AD20
		x = (bounds->Width - pictureWidth) / 2;
		y = (bounds->Height - pictureHeight) / 2;
	}
	if (palette != nullptr && picture->GetBytesPerPixel() == 1) { // slot 28
		// An 8-bit picture through a ConvertClass of its palette (one
		// shade, blitters made; operator new(0x188)).
		ConvertClass * const convert = new ConvertClass(*palette, *palette, surface, 1, false); // 0x48E740
		Point2D const where{x, y};
		RectangleStruct surfaceRect;
		RectangleStruct pictureRect;
		RectangleStruct const * const clip = surface->GetRect(&surfaceRect); // slot 30
		RectangleStruct const * const source = picture->GetRect(&pictureRect);
		Drawing::DrawSurface(surface, convert, picture, source, &where, clip, nullptr, nullptr, 0, 0, 1000, 0, 0); // 0x4AF2A0
		delete convert; // slot 0 with 1
	} else {
		// Copied as it is (the picture's size asked again).
		RectangleStruct const to{x, y, picture->GetWidth(), picture->GetHeight()};
		RectangleStruct fromRect;
		RectangleStruct fromClip;
		RectangleStruct toClip;
		RectangleStruct const * const from = picture->GetRect(&fromRect);
		RectangleStruct const * const clip = picture->GetRect(&fromClip);
		RectangleStruct const * const surfaceClip = surface->GetRect(&toClip);
		surface->CopyFrom(surfaceClip, &to, picture, clip, from, false, true); // slot 3
	}
	delete picture; // slot 0 with 1
}
