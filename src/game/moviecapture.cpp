// The game's movie capture (w26a10): see game/moviecapture.h.
#include "game/moviecapture.h"

#include "convert/bytepalette.h"
#include "file/ccfileclass.h"
#include "game/globals.h"
#include "graphics/readpcx.h"
#include "graphics/surface.h"
#include "map/mapclass.h"
#include "platform/windowops.h"
#include "rules/rulesclass.h"
#include "runtime/fpu.h"

#include <cstdio>
#include <new>

bool Game::MovieCapture = false;          // 0xA8ED61
BSurface ** Game::MovieFrames = nullptr;  // 0xABCE0C
int Game::MovieFrameIndex = 0;            // 0xABCE10

// gamemd 0x55CC20 Game::Capture_Movie_Frame() (?)
void Game::Capture_Movie_Frame()
{
	if (!MovieCapture) {
		return;
	}
	// A local static (its guard bit 0 of 0xABCDA8, the value 0xABCDD8):
	// fifteen frames a second for MovieTime minutes.
	static int const frameCount = FPU::Ftol(FPU::Chop_Multiply(RulesClass::Instance->MovieTime, 900.0)); // 0x8871E0, +0x1770; 0x7E27F8, 0x7C5F00
	if (MovieFrames == nullptr) {
		// operator new (0x7C8E17), four bytes a frame; zeroed before it is
		// checked (quirk kept: a failed allocation is written through).
		MovieFrames = static_cast<BSurface **>(::operator new(static_cast<std::size_t>(frameCount) * sizeof(BSurface *), std::nothrow));
		for (int i = 0; i < frameCount; ++i) {
			MovieFrames[i] = nullptr;
		}
		if (MovieFrames == nullptr) {
			MovieCapture = false; // and on (quirk kept)
		}
	}
	LTRBStruct client;
	Platform::Get_Client_Rect(hWnd, &client); // 0x7E14C4; 0xB73550; the answer is not checked
	Point2D corner{client.Left, client.Top};
	if (Platform::Client_To_Screen(hWnd, &corner) == 0) { // 0x7E14B8
		return;
	}
	// The bottom right corner is turned too, only for its answer.
	Point2D far{client.Right, client.Bottom};
	if (Platform::Client_To_Screen(hWnd, &far) == 0) {
		return;
	}
	RectangleStruct from(corner.X, corner.Y, client.Right, client.Bottom);
	int const shakeX = MapClass::Instance.ScreenShakeX; // 0x87F7EC
	int const shakeY = MapClass::Instance.ScreenShakeY; // 0x87F7F0
	if (shakeX > 0) {
		from.X += shakeX;
		from.Width -= shakeX;
	} else if (shakeX < 0) {
		from.Width += shakeX;
	}
	if (shakeY > 0) {
		from.Y += shakeY;
		from.Height -= shakeY;
	} else if (shakeY < 0) {
		from.Height += shakeY;
	}
	if (MovieFrameIndex >= frameCount) {
		// The movie is written out.
		MovieCapture = false;
		DSurface picture(from.Width, from.Height, false, false); // 0x4BA5A0
		for (int i = 0; i < MovieFrameIndex; ++i) {
			char name[0x20];
			std::snprintf(name, sizeof name, "cap%04d.pcx", i); // 0x7C8EF4; 0x82A038
			CCFileClass file(name);                              // 0x4739F0
			picture.XSurface::CopyFromWhole(MovieFrames[i], false, true); // 0x7BBAF0
			Write_PCX_File(&file, &picture, &FileSystem::TEMPERAT_PAL);   // 0x7B05C0; 0x885780
		} // ~CCFileClass in line (0x43AE50, 0x431B80)
		MovieFrameIndex = 0;
		return; // ~DSurface (0x4BA6B0)
	}
	if (MovieFrames[MovieFrameIndex] == nullptr) {
		// 0x20 bytes (0x7C8E17): XSurface in line with LockLevel 0 and two
		// bytes a pixel, its buffer (0x43AD00), the vtable BSurface's
		// (0x7E2070); null when that fails.
		MovieFrames[MovieFrameIndex] = new (std::nothrow) BSurface(from.Width, from.Height);
	}
	if (MovieFrames[MovieFrameIndex] != nullptr) {
		RectangleStruct const to(0, 0, from.Width, from.Height);
		MovieFrames[MovieFrameIndex]->CopyFromPart(&to, DSurface::Primary, &from, false, true); // slot 2; 0x887308
	}
	++MovieFrameIndex;
}
