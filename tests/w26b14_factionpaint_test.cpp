// The faction control's shown picture painted (wave 26, w26b14;
// FactionSelectDialogControl::Paint_Picture, the out-of-line copy of the
// faction dialog's WM_PAINT block): with DSurface::Alternate and a shown
// picture, the picture's rectangle (its GetRect: the whole surface at
// 0, 0) filled with 0 on Alternate, then the picture copied to the same
// rectangle (not transparent, the fifth argument true); nothing without
// Alternate or without a shown picture. Recorder surfaces stand in for
// both. Expected values by hand from the disassembly.
// VERIFIES 0x7AF640
#include "graphics/surface.h"
#include "wol/wdtfaction.h"

#include <cstdio>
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

std::string Text(RectangleStruct const & rect)
{
	return std::to_string(rect.X) + "," + std::to_string(rect.Y) + "," + std::to_string(rect.Width) + ","
		+ std::to_string(rect.Height);
}

struct Recorder : Surface
{
	std::vector<std::string> Calls;

	Recorder(int width, int height) : Surface(width, height) {}

	void * Lock(int, int) override { return nullptr; }
	bool Unlock() override { return true; }
	bool FillRect(RectangleStruct const & rect, unsigned color) override
	{
		Calls.push_back("fill " + Text(rect) + " " + std::to_string(color));
		return true;
	}
	bool CopyFromPart(RectangleStruct const * toRect, Surface * source, RectangleStruct const * fromRect,
		bool unknown1, bool unknown2) override
	{
		Calls.push_back("copy " + Text(*toRect) + " from " + (source != nullptr ? "picture" : "none") + " "
			+ Text(*fromRect) + " " + std::to_string(unknown1) + std::to_string(unknown2));
		return true;
	}
};

} // namespace

int main()
{
	using WorldDominationTour::FactionSelectDialogControl;
	Recorder alternate(640, 480);
	Recorder picture(300, 200);
	Surface * const saved = DSurface::Alternate;
	char dialog = 0;
	{
		FactionSelectDialogControl control(FactionSelectDialogControl::NoPictures{});
		DSurface::Alternate = &alternate;
		control.unknown_1C = &picture;
		control.Paint_Picture(&dialog);
		Check("painted: filled, then copied", alternate.Calls == std::vector<std::string>{
			"fill 0,0,300,200 0", "copy 0,0,300,200 from picture 0,0,300,200 01"});
		Check("painted: nothing drawn on the picture", picture.Calls.empty());

		alternate.Calls.clear();
		control.unknown_1C = nullptr;
		control.Paint_Picture(&dialog);
		Check("no shown picture: nothing", alternate.Calls.empty());

		control.unknown_1C = &picture;
		DSurface::Alternate = nullptr;
		control.Paint_Picture(&dialog);
		Check("no Alternate: nothing", alternate.Calls.empty() && picture.Calls.empty());
		control.unknown_1C = nullptr; // not owned
	}
	DSurface::Alternate = saved;
	if (failures == 0) {
		std::printf("w26b14_factionpaint: ok\n");
	}
	return failures == 0 ? 0 : 1;
}
