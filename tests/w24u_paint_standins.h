// What the owner-draw paint (OwnerDraw::Paint 0x621E90, WM_PAINT through
// UI::StandardWndProc) reads unchecked and the game always has (wave 24u):
// the screen it copies onto (DSurface::Alternate, FIX PaintNoScreen) and,
// for a dialog of the picture band, the background picture "dbak6440.pcx"
// (FIX PaintNoPicture); and, without handlers of the test's own, the client
// and window rectangles (GetClientRect and GetWindowRect answering zeros: a
// failed one leaves the paint's stack as it was, FIX PaintRectsUnset and
// UIDisplayRectOrigin). Lent for the object's life in both
// builds, so that both take the same paths; what was there before is put
// back.
#pragma once

#include "graphics/surface.h"
#include "platform/windowops.h"
#include "runtime/wstring.h"
#include "ui/pcx.h"

namespace W24uPaint {

inline int Zero_Client(void *, LTRBStruct * rect) // a rectangle of zeros, found
{
	*rect = LTRBStruct{};
	return 1;
}

struct StandIns
{
	BSurface Screen{640, 480};
	BSurface Picture{640, 480};
	Surface * SavedAlternate = nullptr;
	int (*SavedClient)(void *, LTRBStruct *) = nullptr;
	int (*SavedWindow)(void *, LTRBStruct *) = nullptr;
	bool PictureLent = false;

	StandIns()
	{
		SavedClient = Platform::ClientRectHandler;
		if (Platform::ClientRectHandler == nullptr) {
			Platform::ClientRectHandler = &Zero_Client;
		}
		SavedWindow = Platform::WindowRectHandler;
		if (Platform::WindowRectHandler == nullptr) {
			Platform::WindowRectHandler = &Zero_Client;
		}
		SavedAlternate = DSurface::Alternate;
		if (DSurface::Alternate == nullptr) {
			DSurface::Alternate = &Screen;
		}
		if (PCX::Instance.GetSurface("dbak6440.pcx", nullptr) == nullptr) {
			PCX::Entry entry;
			entry.Surface = &Picture;
			PCX::Instance.Pictures.Insert(Wstring("dbak6440.pcx"), entry);
			PictureLent = true;
		}
	}
	~StandIns()
	{
		if (PictureLent) {
			PCX::Entry out;
			PCX::Instance.Pictures.Remove(Wstring("dbak6440.pcx"), &out);
		}
		DSurface::Alternate = SavedAlternate;
		Platform::ClientRectHandler = SavedClient;
		Platform::WindowRectHandler = SavedWindow;
	}
	StandIns(StandIns const &) = delete;
	StandIns & operator=(StandIns const &) = delete;
};

} // namespace W24uPaint
