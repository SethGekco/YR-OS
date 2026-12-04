// The owner-drawn progress bar's window procedure (wave 25b). Expected
// values by hand from the pseudocode and the disassembly; the bar's pixels
// from BlendGradientRect (0x6217E0, verified) run on a twin surface.
// VERIFIES 0x61D6D0
#include "w25w_od_world.h"

#include <cstring>

namespace {

using W25wOd::Check;

unsigned short PixelAt(Surface & surface, int x, int y)
{
	auto const * const pixels = static_cast<unsigned char const *>(surface.Lock(0, 0));
	unsigned short value;
	std::memcpy(&value, pixels + (y * surface.GetWidth() + x) * 2, 2);
	surface.Unlock();
	return value;
}

void Fill(Surface & surface, unsigned short color)
{
	auto * const pixels = static_cast<unsigned char *>(surface.Lock(0, 0));
	for (int i = 0; i < surface.GetWidth() * surface.GetHeight(); ++i) {
		std::memcpy(pixels + i * 2, &color, 2);
	}
	surface.Unlock();
}

void TestMessages()
{
	W25wOd::Reset();
	W19a::Add(nullptr, "msctls_progress32", 0, W19a::Box(4, 2, 19, 3));
	void * const bar = W19a::Handle(0);
	Check(OwnerDraw::ProgressHandlerProc(bar, 0x402, 5, 0) == 0 && W19a::Log.empty(), "not in Dialogs: 0, nothing");
	OwnerDrawDialogElement * const element = W25wOd::Enter(bar, 6);
	Check(OwnerDraw::ProgressHandlerProc(bar, 0x497, 0, 0) == 0 && element->Word(0xEC) == 100, "0x497: top 100");
	Check(OwnerDraw::ProgressHandlerProc(bar, 0x401, 0, 0x00C8000A) == 0 && element->Word(0xE8) == 10
			&& element->Word(0xEC) == 200,
		"PBM_SETRANGE: low and high words");
	OwnerDraw::ProgressHandlerProc(bar, 0x402, 5, 0);
	Check(element->Word(0xF0) == 10, "PBM_SETPOS: below the range");
	OwnerDraw::ProgressHandlerProc(bar, 0x402, 300, 0);
	Check(element->Word(0xF0) == 200, "PBM_SETPOS: above the range");
	OwnerDraw::ProgressHandlerProc(bar, 0x402, static_cast<std::uintptr_t>(-7), 0);
	Check(element->Word(0xF0) == 10, "PBM_SETPOS: signed");
	OwnerDraw::ProgressHandlerProc(bar, 0x402, 50, 0);
	Check(element->Word(0xF0) == 50, "PBM_SETPOS: inside");
	Check(W19a::Since(0) == "invalidate w0 all 0\ninvalidate w0 all 0\ninvalidate w0 all 0\ninvalidate w0 all 0\n",
		"PBM_SETPOS: invalidated, no erase");
	W19a::Log.clear();
	Check(OwnerDraw::ProgressHandlerProc(bar, 0x111, 1, 2) == 0 && W19a::Log.empty(), "others: 0, no call");
	W25wOd::Uninstall();
}

void TestPaint()
{
	W25wOd::Reset();
	// The window rectangle 4,2 to 23,5: 20 by 4 pixels (the ends plus one).
	W19a::Add(nullptr, "msctls_progress32", 0, W19a::Box(4, 2, 19, 3));
	void * const bar = W19a::Handle(0);
	OwnerDrawDialogElement * const element = W25wOd::Enter(bar, 6);
	element->SetWord(0xE8, 0);
	element->SetWord(0xEC, 100);
	element->SetWord(0xF0, 50);
	BSurface screen(40, 12);
	BSurface twin(40, 12);
	Fill(screen, 0x0421);
	Fill(twin, 0x0421);
	Surface * const savedAlternate = DSurface::Alternate;
	DSurface::Alternate = &screen;
	int const count = OwnerDraw::CacheSurfaceCount;
	Check(OwnerDraw::ProgressHandlerProc(bar, 0xF, 0, 0) == 0, "paint: 0");
	Check(element->CacheSurface != nullptr && OwnerDraw::CacheSurfaceCount == count + 1
			&& element->CacheSurface->GetWidth() == 20 && element->CacheSurface->GetHeight() == 4,
		"paint: the picture made, 20 by 4");
	RectangleStruct place{4, 2, 20, 4};
	OwnerDraw::BlendGradientRect(&place, &twin, 0xF800, (50 << 16) / 100);
	bool same = true;
	for (int y = 0; y < 12; ++y) {
		for (int x = 0; x < 40; ++x) {
			same = same && PixelAt(screen, x, y) == PixelAt(twin, x, y);
		}
	}
	Check(same, "paint: red over half of the place");
	Check(PixelAt(*element->CacheSurface, 0, 0) == 0x0421 && PixelAt(*element->CacheSurface, 19, 3) == 0x0421,
		"paint: the picture holds the screen under it");
	Check(W19a::Since(0) == "validate w0 all\n", "paint: validated");
	// Again over a changed screen: the picture puts the old background back
	// first, then the bar of the new position.
	Fill(screen, 0x7FFF);
	element->SetWord(0xF0, 25);
	OwnerDraw::ProgressHandlerProc(bar, 0xF, 0, 0);
	Fill(twin, 0x7FFF);
	RectangleStruct back{0, 0, 20, 4};
	twin.CopyFromPart(&place, element->CacheSurface, &back, false, true);
	OwnerDraw::BlendGradientRect(&place, &twin, 0xF800, (25 << 16) / 100);
	same = true;
	for (int y = 0; y < 12; ++y) {
		for (int x = 0; x < 40; ++x) {
			same = same && PixelAt(screen, x, y) == PixelAt(twin, x, y);
		}
	}
	Check(same && OwnerDraw::CacheSurfaceCount == count + 1, "paint again: the old background back, the bar on it");
	Check(PixelAt(screen, 0, 0) == 0x7FFF && PixelAt(screen, 24, 6) == 0x7FFF && PixelAt(screen, 23, 5) == 0x0421,
		"paint again: only the place");
	// The position is not taken from the low end (quirk kept).
	element->SetWord(0xE8, 40);
	element->SetWord(0xF0, 40);
	OwnerDraw::ProgressHandlerProc(bar, 0xF, 0, 0);
	RectangleStruct const back2{0, 0, 20, 4};
	twin.CopyFromPart(&place, element->CacheSurface, &back2, false, true);
	OwnerDraw::BlendGradientRect(&place, &twin, 0xF800, (40 << 16) / 60);
	same = true;
	for (int y = 0; y < 12; ++y) {
		for (int x = 0; x < 40; ++x) {
			same = same && PixelAt(screen, x, y) == PixelAt(twin, x, y);
		}
	}
	Check(same, "paint: position 40 of 40..100 draws 40/60 of the place");
	delete element->CacheSurface;
	element->CacheSurface = nullptr;
	OwnerDraw::CacheSurfaceCount = count;
	DSurface::Alternate = savedAlternate;
	W25wOd::Uninstall();
}

} // namespace

int main()
{
	TestMessages();
	TestPaint();
	if (W25wOd::Failures != 0) {
		std::printf("%d failures\n", W25wOd::Failures);
		return 1;
	}
	std::printf("all passed\n");
	return 0;
}
