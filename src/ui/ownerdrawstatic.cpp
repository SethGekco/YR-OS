// The owner-drawn static control's window procedure (wave 25b;
// ui/ownerdraw.h). Its two jump tables and index tables follow the body
// (0x616304 for the messages 0x498 to 0x4D3, 0x616354 for 0x4D5 to 0x4F0).

#include "platform/systemcall.h"
#include "library/gamma2uicolors.h"
#include "library/library.h"
#include "ui/ownerdraw.h"
#include "audio/vocclass.h"
#include "drawing/drawing.h"
#include "drawing/shapedraw.h"
#include "graphics/shpstruct.h"
#include "graphics/surface.h"
#include "movie/movie.h"
#include "movie/moviehandle.h"
#include "platform/dialogcontrol.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "platform/windowtree.h"
#include "platform/wintimer.h"
#include "runtime/debuglog.h"
#include "runtime/fixes.h"
#include "ui/dialogshims.h"
#include "ui/pcx.h"
#include "ui/ui.h"


namespace {

int const MovieTimer = 0x65;

// A COLORREF as a pixel (inline in the body): each channel shifted right
// and then left by the Drawing shifts.
unsigned PixelOf(unsigned colorRef)
{
	unsigned const red = colorRef & 0xFF;
	unsigned const green = (colorRef >> 8) & 0xFF;
	unsigned const blue = (colorRef >> 16) & 0xFF;
	return ((blue >> (Drawing::BlueShiftRight & 31)) << (Drawing::BlueShiftLeft & 31))
		| ((green >> (Drawing::GreenShiftRight & 31)) << (Drawing::GreenShiftLeft & 31))
		| ((red >> (Drawing::RedShiftRight & 31)) << (Drawing::RedShiftLeft & 31));
}

// The movie and the second movie deleted (slot 0 with 1), the movie timer
// killed between them, as every movie message and WM_DESTROY do it.
void StopMovies(void * window, OwnerDrawDialogElement * element)
{
	if (element->StaticMovie != nullptr) { // +0x58
		delete element->StaticMovie;
		element->StaticMovie = nullptr;
	}
	Platform::Timer_Kill(window, MovieTimer); // 0x7E148C
	if (element->StaticMovieAuxHandle != nullptr) { // +0x60
		delete element->StaticMovieAuxHandle;
		element->StaticMovieAuxHandle = nullptr;
	}
}

// Messages 0x4DF and 0x4E4: the movies stopped, the movie `name` made on
// the screen (InitMovieHandle, the whole surface), placed at the control's
// display corner and the control moved there at the movie's size (not
// repainted), its timer every 0x22 ms; without a movie the timer killed
// and the second movie deleted (again).
void StartMovie(void * window, OwnerDrawDialogElement * element, char const * name)
{
	if (element->StaticMovie != nullptr) {
		delete element->StaticMovie;
		element->StaticMovie = nullptr;
	}
	Platform::Timer_Kill(window, MovieTimer);
	if (element->StaticMovieAuxHandle != nullptr) {
		delete element->StaticMovieAuxHandle;
		element->StaticMovieAuxHandle = nullptr;
	}
	LTRBStruct display; // (see FIX StaticRectsUnset)
	if constexpr (Fixes::Enabled) {
		display = LTRBStruct{};
	}
	UI::GetDisplayRect(window, &display); // 0x775690
	MovieHandle * const movie = OwnerDraw::InitMovieHandle(name, DSurface::Alternate, nullptr); // 0x887310; 0x5C07D0
	element->StaticMovie = movie;
	if (movie != nullptr) {
		movie->SetPosition(display.Left, display.Top); // slot 6
		Platform::Move_Window(window, display.Left, display.Top, element->StaticMovie->Width,
			element->StaticMovie->Height, 0); // 0x7E1398
		Platform::Timer_Set(window, MovieTimer, 0x22); // 0x7E1494
		return;
	}
	Platform::Timer_Kill(window, MovieTimer);
	if (element->StaticMovieAuxHandle != nullptr) {
		delete element->StaticMovieAuxHandle;
		element->StaticMovieAuxHandle = nullptr;
	}
}

} // namespace

// gamemd 0x6153E0 OwnerDraw::StaticHandler(HWND, UINT, WPARAM, LPARAM)
std::intptr_t OPENYR_CALLBACK OwnerDraw::StaticHandlerProc(void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	OwnerDrawDialogElement * element = Dialogs.Find(window); // inline, hash 0xAC1B18
	if (element == nullptr) {
		return 0;
	}
	switch (message) {
	case 2: // WM_DESTROY: everything freed, then the control's own procedure
		if (element->CacheSurface != nullptr) { // +0x10
			delete element->CacheSurface; // slot 0 with 1
			element->CacheSurface = nullptr;
		}
		if (element->StaticShapeFlags != 0) { // +0x7C: the shape loaded for the control
			::operator delete(element->StaticShape); // 0x7C8B3D; +0x78
			element->StaticShape = nullptr;
		}
		if ((element->StaticDrawMode == 1 && element->StaticAnimationRunning()) || element->StaticDrawMode == 4) { // +0x70, +0xA8
			Platform::Timer_Kill(window, 0); // 0x7E148C
		}
		StopMovies(window, element);
		break;

	case 3:    // WM_MOVE
	case 5:    // WM_SIZE
	case 0x47: // WM_WINDOWPOSCHANGED: the picture made again at the next paint
		if (element->CacheSurface != nullptr) {
			delete element->CacheSurface; // slot 0 with 1
		}
		element->CacheSurface = nullptr;
		Platform::Invalidate_Rect(window, nullptr, 0); // 0x7E149C
		return 0;

	case 0xF: { // WM_PAINT
		if (element->SkipDraw()) { // +0xBC
			Platform::Validate_Rect(window, nullptr); // 0x7E1478
			return 0;
		}
		if (element->StaticMovie != nullptr) { // +0x58: the movie draws itself
			Platform::Validate_Rect(window, nullptr);
			return 0;
		}
		LTRBStruct display; // what the stack held when the calls fail
		LTRBStruct client;
		if constexpr (Fixes::Enabled) {
			// FIX StaticRectsUnset: the executable reads its stack (garbage
			// C++ cannot reproduce) for the display and client rectangles
			// when GetDisplayRect or GetClientRect fails; this makes them
			// zero (here, for 0x4B2 and 0x4B4 and in the movies' StartMovie).
			display = LTRBStruct{};
			client = LTRBStruct{};
		}
		if (element->CacheSurface == nullptr) {
			// The screen under the control kept, once (a picture of the
			// client area's ends plus one; operator new(0x20) and the
			// BSurface constructor inline).
			UI::GetDisplayRect(window, &display); // 0x775690
			Platform::Get_Client_Rect(window, &client); // 0x7E14C4
			int const width = client.Right + 1;
			int const height = client.Bottom + 1;
			Surface * const picture = new BSurface(width, height);
			element->CacheSurface = picture;
			++CacheSurfaceCount; // 0xAC48B4
			RectangleStruct const whole{0, 0, width, height};
			RectangleStruct const under{display.Left, display.Top, width, height};
			picture->CopyFromPart(&whole, DSurface::Alternate, &under, false, true); // slot 2; 0x887310
		}
		UI::GetDisplayRect(window, &display); // 0x775690
		if (element->Byte(0xB4) != 0) { // the background colour of 0x4B1
			RectangleStruct const fill{display.Left, display.Top, display.Right - display.Left, display.Bottom - display.Top};
			DSurface::Alternate->FillRect(fill, PixelOf(static_cast<unsigned>(element->Word(0xB8)))); // slot 5
		}
		int const mode = element->StaticDrawMode; // +0x70
		if (mode == 0 || mode == 1) {
			if (element->TextBuffer != nullptr // +0x28
				&& (mode == 0 || element->StaticAnimationRunning())) {
				unsigned const style = static_cast<unsigned>(Platform::Get_Window_Long(window, -16)); // GWL_STYLE; 0x7E1474
				int alignment = 0x10;
				if ((style & 1) != 0) { // SS_CENTER
					alignment = 0x11;
				} else if ((style & 2) != 0) { // SS_RIGHT
					alignment = 0x12;
				}
				unsigned color = static_cast<unsigned>(element->Word(0xEC));
				if ((style & 0x8000000) != 0) { // WS_DISABLED
					color = DisabledTextColor; // 0xAC1CB4
				}
				if constexpr (Library::Points) {
					// LIBRARY Gamma2 [UISettings] Color.Label.Text=, .Disabled= (Ares 0.2).
					color = Library::Gamma2::Ui_Color(Library::Gamma2::Ui_Label, color);
				}
				DrawWideText(DSurface::Alternate, element->TextBuffer, &display, element->Font, color, alignment,
					element->Word(0xAC), 0, element->StaticTextRevealCount, element->StaticColorAdjust); // 0x621040; +0x64, +0x80, +0x8C
				if (element->StaticSoundIndex != -1) { // +0x90: played at every paint
					VocClass::PlayGlobal(element->StaticSoundIndex, 0x2000, 1.0f, nullptr); // 0x750920
				}
				if (mode == 1) {
					// The typewriter: the text's length plus one plus the
					// colour adjustment is the end.
					int length = 0; // wcslen 0x7CA405
					while (element->TextBuffer[length] != 0) {
						++length;
					}
					int const end = length + 1 + element->StaticColorAdjust;
					if (element->StaticTextRevealCount < end) {
						element->StaticTextRevealCount += element->StaticTextRevealStep; // +0x88
						if (element->StaticTextRevealCount >= end) {
							Platform::Timer_Kill(window, 0); // 0x7E148C
						}
					}
				}
			}
		} else if ((mode == 2 || mode == 3 || mode == 4)
			&& static_cast<int>(Platform::Get_Tick_Count() - static_cast<unsigned>(element->StaticLastFrameTick()))
				> element->StaticFrameDelayMs()) { // 0x7E1138; +0x9C, +0xA0
			// The control's saved picture back under it first.
			RectangleStruct const place{display.Left, display.Top, display.Right - display.Left, display.Bottom - display.Top};
			Platform::Get_Client_Rect(window, &client); // 0x7E14C4
			RectangleStruct const saved{client.Left, client.Top, client.Right - client.Left, client.Bottom - client.Top};
			DSurface::Alternate->CopyFromPart(&place, element->CacheSurface, &saved, false, true); // slot 2
			if (mode == 2) {
				// The PCX picture centred on the place when smaller (the
				// halves toward zero), keyed magenta.
				Surface * const picture = element->ControlImage; // +0x14
				if (picture != nullptr) {
					int const width = picture->GetWidth();   // slot 31
					int const height = picture->GetHeight(); // slot 32
					RectangleStruct where = place;
					if (width < place.Width) {
						where.Width = width;
						where.X = place.X + (place.Width - width) / 2;
					}
					if (height < place.Height) {
						where.Height = height;
						where.Y = place.Y + (place.Height - height) / 2;
					}
					unsigned const magenta = PixelOf(0x00FF00FF);
					PCX::Instance.BlitToSurface(&where, DSurface::Alternate, picture, static_cast<unsigned short>(magenta)); // 0x6BA580
					Platform::Validate_Rect(window, nullptr);
					return 0;
				}
			} else {
				SHPStruct * const shape = element->StaticShape; // +0x78
				if (shape != nullptr) {
					ConvertClass * const drawer = element->StaticShapeDrawer; // +0x74
					Point2D where{place.X, place.Y};
					if (shape->Width < place.Width) {
						where.X = place.X + (place.Width - shape->Width) / 2;
					}
					if (shape->Height < place.Height) {
						where.Y = place.Y + (place.Height - shape->Height) / 2;
					}
					RectangleStruct bounds;
					bounds = *DSurface::Alternate->GetRect(&bounds); // slot 30
					int const frame = element->StaticCurrentFrame(); // +0x98
					CC_Draw_Shape(DSurface::Alternate, drawer, shape, frame, &where, &bounds, 0x400, nullptr, 0, 0, 1000, 0,
						nullptr, 0, 0, 0); // 0x4AED70
					if (mode == 4 && element->StaticAnimationRunning()) {
						int next = frame + 1;
						if (next >= element->StaticFrameCount()) { // +0x94
							next = 0;
						}
						element->SetStaticCurrentFrame(next);
						if (element->StaticFrameListener != nullptr) { // +0xA4
							Platform::Send_Message(element->StaticFrameListener, 0x4D8, static_cast<std::uintptr_t>(next),
								reinterpret_cast<std::intptr_t>(window)); // 0x7E14A4
							Platform::Validate_Rect(window, nullptr);
							return 0;
						}
					}
				}
			}
		}
		Platform::Validate_Rect(window, nullptr); // 0x7E1478
		return 0;
	}

	case 0x113: // WM_TIMER
		if (wParam == MovieTimer) {
			MovieHandle * const movie = element->StaticMovie;
			if (movie == nullptr) {
				return 0;
			}
			if (movie->AdvanceFrame()) { // slot 1
				Platform::Invalidate_Rect(window, nullptr, 0); // 0x7E149C
			}
			if (!element->StaticMovie->FramesLeft()) { // slot 5: not played out yet
				return 0;
			}
			if (element->StaticLoopMovie != 0) { // +0x5C
				element->StaticMovie->SeekToFrame(1); // slot 7
				Debug::Log("Looping movie\n"); // 0x835958; 0x4068E0
				return 0;
			}
			StopMovies(window, element);
			return 0;
		}
		{
			int const mode = element->StaticDrawMode;
			if (mode == 1) {
				Platform::Invalidate_Rect(window, nullptr, 1); // the typewriter's next step
				return 0;
			}
			bool const still = mode == 2 || mode == 3;
			if (!still && mode != 4) {
				return 0;
			}
			if (static_cast<int>(Platform::Get_Tick_Count() - static_cast<unsigned>(element->StaticLastFrameTick()))
				<= element->StaticFrameDelayMs()) {
				return 0;
			}
			if (still || (mode == 4 && element->StaticAnimationRunning())) {
				Platform::Invalidate_Rect(window, nullptr, 1);
				if (still) {
					Platform::Timer_Kill(window, 0);
					return 0;
				}
			}
			if (element->StaticFrameCount() != 0) {
				return 0;
			}
			// The frame count not known yet: the timer made again with the
			// shape's frame count as its elapse (quirk kept), the count kept.
			Platform::Timer_Kill(window, 0);
			if (element->StaticShape == nullptr) {
				return 0;
			}
			int const frames = element->StaticShape->Frames; // +0x06
			element->SetStaticFrameCount(frames);
			Platform::Timer_Set(window, 0, static_cast<unsigned>(frames));
			return 0;
		}

	case 0x497: {
		// The control set up as text. The executable also looks the window
		// up in DialogProcs and its parent in Dialogs and asks its id, and
		// uses none of the three.
		void * const parent = Platform::Get_Parent(window); // 0x7E14EC
		(void)parent;
		element->StaticDrawMode = 0;
		Platform::Get_Dialog_Control_Id(window); // 0x7E13B4
		element->SetWord(0xAC, 0xC);
		element->SetWord(0xEC, static_cast<int>(PrimaryTextColor)); // 0xAC18A4
		return 0;
	}
	case 0x498: // the text colour (-1: PrimaryTextColor), invalidated when another
		if (lParam != element->Word(0xEC)) {
			Platform::Invalidate_Rect(window, nullptr, 0);
		}
		element->SetWord(0xEC, lParam == -1 ? static_cast<int>(PrimaryTextColor) : static_cast<int>(lParam));
		return 0;
	case 0x4B1: // a background colour filled before drawing
		element->SetByte(0xB4, 1);
		element->SetWord(0xB8, static_cast<int>(lParam));
		return 0;
	case 0x4B2:
	case 0x4B4: { // the saved picture put back on the screen; 1
		Surface * const picture = element->CacheSurface;
		if (picture != nullptr) {
			LTRBStruct display; // (see FIX StaticRectsUnset)
			LTRBStruct client;
			if constexpr (Fixes::Enabled) {
				display = LTRBStruct{};
				client = LTRBStruct{};
			}
			UI::GetDisplayRect(window, &display);
			Platform::Get_Client_Rect(window, &client);
			int const width = client.Right + 1;
			int const height = client.Bottom + 1;
			RectangleStruct const place{display.Left, display.Top, width, height};
			RectangleStruct const whole{0, 0, width, height};
			DSurface::Alternate->CopyFromPart(&place, picture, &whole, false, true); // slot 2
			Platform::Invalidate_Rect(window, nullptr, 0);
		}
		return 1;
	}
	case 0x4D3: // the animated shape started (once), its timer the dialog's interval for it
		if (element->StaticShape == nullptr || element->StaticDrawMode != 4 || element->StaticAnimationRunning()) {
			return 0;
		}
		element->SetStaticAnimationRunning(true);
		Platform::Timer_Set(window, 0,
			static_cast<unsigned>(Static_Animation_Interval(Platform::Get_Parent(window), window))); // 0x6033F0
		return 0;
	case 0x4D4: // the animated shape stopped
		if (element->StaticDrawMode == 4 && element->StaticAnimationRunning()) {
			Platform::Timer_Kill(window, 0);
			element->SetStaticAnimationRunning(false);
		}
		return 0;
	case 0x4D5: // the animated shape's frame
		if (element->StaticDrawMode == 4) {
			element->SetStaticCurrentFrame(static_cast<int>(lParam));
			Platform::Invalidate_Rect(window, nullptr, 1);
		}
		return 0;
	case 0x4D6:
		return element->StaticDrawMode == 4 ? element->StaticCurrentFrame() : -1;
	case 0x4D7: // the window told of each frame
		if (element->StaticDrawMode == 4) {
			element->StaticFrameListener = reinterpret_cast<void *>(lParam);
		}
		return 0;
	case 0x4DF: // the movie of MovieInfo::Array at wParam
		if (static_cast<int>(wParam) >= 0 && static_cast<int>(wParam) < MovieInfo::Array.Count) { // 0xABF3A0
			StartMovie(window, element, MovieInfo::Array.Items[wParam]); // 0xABF394
		}
		return 0;
	case 0x4E0: // paused
		if (element->StaticMovie != nullptr) {
			element->StaticMovie->Pause(1); // slot 3
		}
		return 0;
	case 0x4E1: // going on
		if (element->StaticMovie != nullptr) {
			element->StaticMovie->Pause(0);
		}
		return 0;
	case 0x4E2: // stopped
		StopMovies(window, element);
		return 0;
	case 0x4E3: // looping or not
		element->StaticLoopMovie = static_cast<int>(wParam);
		return 0;
	case 0x4E4: // the movie named by lParam
		StartMovie(window, element, reinterpret_cast<char const *>(lParam));
		return 0;
	case 0x4EE: // the typewriter started (once), from one character
		if (element->StaticDrawMode == 1 && !element->StaticAnimationRunning()) {
			element->SetStaticAnimationRunning(true);
			element->StaticTextRevealCount = 1;
			Platform::Timer_Set(window, 0, static_cast<unsigned>(element->StaticTextRevealDelay)); // +0x84
			Platform::Invalidate_Rect(window, nullptr, 0);
		}
		return 0;
	case 0x4F0: // the movie's frame onto the screen
		if (element->StaticMovie != nullptr) {
			element->StaticMovie->Blit(); // slot 10
		}
		return 0;
	default:
		break;
	}

	// The control's own procedure (DialogProcs, inline: 0xAC1B48, hash
	// 0xAC1B60; 0 without one).
	std::uintptr_t const * const old = DialogProcs.Find(window);
	return Platform::Call_Window_Proc(old != nullptr ? *old : 0, window, message, wParam, lParam); // 0x7E1488
}
