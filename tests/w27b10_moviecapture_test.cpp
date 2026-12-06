// Game::Capture_Movie_Frame (0x55CC20; wave 27b, batch 10). Expected values
// by hand from the disassembly:
// - nothing while MovieCapture (0xA8ED61) is clear;
// - the frame count once (a local static): the rules' MovieTime (+0x1770)
//   times 900.0 (0x7E27F8), _ftol;
// - without the list (0xABCE0C) one of that many pointers, all null;
// - GetClientRect (Game::hWnd), its answer unchecked; its top left turned
//   to the screen (ClientToScreen), then its bottom right (only for the
//   answer); either failing ends the call;
// - the rectangle: the screen corner and the client's right and bottom as
//   the size; a shake right (X > 0) moves it right and narrows it, a shake
//   left only narrows it; likewise down and up with Y;
// - below the count: the frame of this index made when null (a BSurface of
//   the rectangle's size), the primary copied into it (slot 2, from the
//   rectangle to 0, 0 of its size), the index counted on;
// - at the count: MovieCapture cleared; a DSurface of the rectangle's size;
//   for every frame taken "cap%04d.pcx" written (CopyFromWhole of the
//   frame into it, Write_PCX_File with the TEMPERAT palette); the index
//   back to 0 (the frames kept).
// The frames are 16-bit BSurfaces; the primary a BSurface whose pixels
// are x + 100 y; the written DSurface a w13s_ddraw.h fake. The files go
// to this test's own directory (w27b10_moviecapture_test.d).
// VERIFIES 0x55CC20
#include "fakes.h"
#include "w13s_ddraw.h"

#include "game/game.h"
#include "game/globals.h"
#include "game/moviecapture.h"
#include "graphics/surface.h"
#include "map/mapclass.h"
#include "platform/ddraw.h"
#include "platform/windowops.h"
#include "rules/rulesclass.h"

#include <sys/stat.h>
#include <unistd.h>

#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

char windowObject = 0;
int toScreen = 0;
int failAt = 0; // the ClientToScreen call (1-based) that fails, 0 none
LTRBStruct client{0, 0, 6, 4};
std::vector<std::string> calls;

void Install()
{
	Game::hWnd = &windowObject;
	Platform::ClientRectHandler = [](void * window, LTRBStruct * rect) {
		calls.push_back(window == &windowObject ? "client" : "client?");
		*rect = client;
		return 1;
	};
	Platform::ClientToScreenHandler = [](void * window, Point2D * point) {
		++toScreen;
		calls.push_back((window == &windowObject ? "screen " : "screen? ") + std::to_string(point->X) + " "
			+ std::to_string(point->Y));
		if (toScreen == failAt) {
			return 0;
		}
		point->X += 10;
		point->Y += 20;
		return 1;
	};
}

unsigned Pixel(Surface * surface, int x, int y)
{
	Point2D const point{x, y};
	return surface->GetPixel(&point);
}

// Every pixel of `frame` is the primary's at (x0 + x, y0 + y).
bool Copied(BSurface * frame, int x0, int y0)
{
	for (int y = 0; y < frame->GetHeight(); ++y) {
		for (int x = 0; x < frame->GetWidth(); ++x) {
			if (Pixel(frame, x, y) != static_cast<unsigned>((x0 + x) + 100 * (y0 + y))) {
				return false;
			}
		}
	}
	return true;
}

std::vector<unsigned char> ReadFile(char const * name)
{
	std::vector<unsigned char> bytes;
	std::FILE * const file = std::fopen(name, "rb");
	if (file == nullptr) {
		return bytes;
	}
	unsigned char buffer[4096];
	std::size_t got;
	while ((got = std::fread(buffer, 1, sizeof buffer, file)) > 0) {
		bytes.insert(bytes.end(), buffer, buffer + got);
	}
	std::fclose(file);
	return bytes;
}

int Word(std::vector<unsigned char> const & bytes, int offset)
{
	return bytes[static_cast<std::size_t>(offset)] | bytes[static_cast<std::size_t>(offset) + 1] << 8;
}

} // namespace

int main(int, char ** argv)
{
	std::string const dir = std::string(argv[0]) + ".d";
	mkdir(dir.c_str(), 0755);
	if (chdir(dir.c_str()) != 0) {
		std::printf("FAIL chdir\n");
		return 1;
	}
	std::remove("cap0000.pcx");
	std::remove("cap0001.pcx");
	std::remove("cap0002.pcx");

	LentRules rules;
	rules.Rules.MovieTime = 0.0025; // 2.25 frames: 2
	Install();
	BSurface primary(40, 40);
	for (int y = 0; y < 40; ++y) {
		for (int x = 0; x < 40; ++x) {
			Point2D const point{x, y};
			primary.SetPixel(&point, static_cast<unsigned>(x + 100 * y));
		}
	}
	DSurface::Primary = &primary;

	// Not capturing: nothing at all.
	Game::MovieCapture = false;
	Game::Capture_Movie_Frame();
	Check("off: nothing", calls.empty() && Game::MovieFrames == nullptr);

	// The first corner fails: the list made, nothing else.
	Game::MovieCapture = true;
	failAt = 1;
	Game::Capture_Movie_Frame();
	Check("corner fails: the list, two nulls", Game::MovieFrames != nullptr && Game::MovieFrames[0] == nullptr
		&& Game::MovieFrames[1] == nullptr && Game::MovieFrameIndex == 0);
	Check("corner fails: client, corner", calls == (std::vector<std::string>{"client", "screen 0 0"}));

	// The second fails.
	calls.clear();
	toScreen = 0;
	failAt = 2;
	BSurface ** const list = Game::MovieFrames;
	Game::Capture_Movie_Frame();
	Check("far corner fails: nothing taken", calls == (std::vector<std::string>{"client", "screen 0 0", "screen 6 4"})
		&& Game::MovieFrameIndex == 0 && Game::MovieFrames == list && Game::MovieFrames[0] == nullptr);
	failAt = 0;

	// A shake right and up: from (12, 20), 4 x 3.
	calls.clear();
	client = LTRBStruct{1, 2, 6, 4};
	MapClass::Instance.ScreenShakeX = 2;
	MapClass::Instance.ScreenShakeY = -1;
	Game::Capture_Movie_Frame();
	BSurface * const first = Game::MovieFrames[0];
	Check("frame 0: the corners asked", calls == (std::vector<std::string>{"client", "screen 1 2", "screen 6 4"}));
	Check("frame 0: 4 x 3 from (13, 22)", first != nullptr && first->GetWidth() == 4 && first->GetHeight() == 3
		&& first->GetBytesPerPixel() == 2 && Copied(first, 13, 22) && Game::MovieFrameIndex == 1);

	// A shake left and down: from (11, 24), 3 x 2.
	client = LTRBStruct{1, 2, 6, 4};
	MapClass::Instance.ScreenShakeX = -3;
	MapClass::Instance.ScreenShakeY = 2;
	Game::Capture_Movie_Frame();
	BSurface * const second = Game::MovieFrames[1];
	Check("frame 1: 3 x 2 from (11, 24)", second != nullptr && second->GetWidth() == 3 && second->GetHeight() == 2
		&& Copied(second, 11, 24) && Game::MovieFrameIndex == 2 && Game::MovieFrames[0] == first);

	// At the count: written out on a 5 x 3 surface (no shake: 5 x 3 from
	// a client of 5 x 3).
	client = LTRBStruct{0, 0, 5, 3};
	MapClass::Instance.ScreenShakeX = 0;
	MapClass::Instance.ScreenShakeY = 0;
	FakeDDSurface made(5, 3);
	FakeDirectDraw directDraw;
	directDraw.Next = &made;
	Platform::DirectDraw = &directDraw;
	Game::Capture_Movie_Frame();
	Check("out: capture off, index 0, frames kept", !Game::MovieCapture && Game::MovieFrameIndex == 0
		&& Game::MovieFrames[0] == first && Game::MovieFrames[1] == second);
	Check("out: one surface of 5 x 3", directDraw.Creates == 1 && directDraw.Asked.Width == 5
		&& directDraw.Asked.Height == 3 && directDraw.Asked.Caps == 0);
	std::vector<unsigned char> const file0 = ReadFile("cap0000.pcx");
	std::vector<unsigned char> const file1 = ReadFile("cap0001.pcx");
	// (Their header only: what Write_PCX_File, 0x7B05C0, writes of the
	// fake's pixels is not this function's.)
	Check("out: two files of the surface's size", file0.size() >= 0x80 && file1.size() >= 0x80 && file0[0] == 10
		&& Word(file0, 8) == 4 && Word(file0, 10) == 2 && Word(file1, 8) == 4 && Word(file1, 10) == 2
		&& ReadFile("cap0002.pcx").empty());

	// Capturing again: the kept frame reused, not made anew.
	Game::MovieCapture = true;
	client = LTRBStruct{0, 0, 4, 3};
	Game::Capture_Movie_Frame();
	Check("again: frame 0 reused", Game::MovieFrames[0] == first && Copied(first, 10, 20)
		&& Game::MovieFrameIndex == 1);

	Platform::DirectDraw = nullptr;
	DSurface::Primary = nullptr;
	Platform::ClientRectHandler = nullptr;
	Platform::ClientToScreenHandler = nullptr;
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
