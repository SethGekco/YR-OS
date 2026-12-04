// The owner-drawn hot key control's window procedure (wave 25b). Expected
// values by hand from the disassembly; the painted screen from a twin
// surface the same verified helpers draw on in the executable's order
// (XSurface's CopyFromPart 0x7BBB90, DrawBeveledBorder 0x6208F0). The key's
// name is drawn in an empty font (nothing on the screen): its box and
// colour are checked on the font.
// VERIFIES 0x61ECA0
#include "w25w_od_world.h"

#include "bitfont/bitfont.h"
#include "platform/keyboard.h"
#include "platform/window.h"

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

bool Same(Surface & a, Surface & b)
{
	for (int y = 0; y < a.GetHeight(); ++y) {
		for (int x = 0; x < a.GetWidth(); ++x) {
			if (PixelAt(a, x, y) != PixelAt(b, x, y)) {
				return false;
			}
		}
	}
	return true;
}

std::intptr_t Send(void * control, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	return OwnerDraw::HotkeyHandlerProc(control, message, wParam, lParam);
}

// HKM_GETHOTKEY answers this (logged as the world logs sends).
std::intptr_t HotKey = 0x800;

void TestMessages()
{
	W25wOd::Reset();
	W19a::Add(nullptr, "msctls_hotkey32", 0, W19a::Box(10, 20, 60, 16));
	void * const control = W19a::Handle(0);
	Check(Send(control, 0x14, 0, 0) == 1 && Send(control, 0x85, 1, 0) == 0 && W19a::Log.empty(),
		"WM_ERASEBKGND 1, WM_NCPAINT 0");
	Check(Send(control, 0xF, 0, 0) == 0 && W19a::Log.empty(), "WM_PAINT, not in Dialogs: 0, nothing");
	Send(control, 0x100, 0x41, 0);
	Check(W19a::Since(0) == "call 0x0 w0 0x100 0x41\n", "other messages: the old procedure (none)");
	W19a::Log.clear();
	OwnerDraw::DialogProcs.Insert(control, std::uintptr_t{0x4321});
	Send(control, 0x402, 0, 0);
	Check(W19a::Since(0) == "call 0x4321 w0 0x402 0x0\n", "HKM_GETHOTKEY: the old procedure");
	W25wOd::Uninstall();
}

void TestPaint()
{
	W25wOd::Reset();
	unsigned const savedBorder = OwnerDraw::DefaultBorderColor;
	unsigned const savedText = OwnerDraw::PrimaryTextColor;
	OwnerDraw::DefaultBorderColor = 0x00FF0000;
	OwnerDraw::PrimaryTextColor = 0x0000FF00; // green: 0x07E0
	Platform::SendMessageHandler = [](void * window, unsigned message, std::uintptr_t wParam, std::intptr_t)
		-> std::intptr_t {
		W19a::Log.push_back("send " + W19a::Name(window) + " " + W19a::Hex(message) + " " + W19a::Hex(wParam));
		return message == 0x402 ? HotKey : 0;
	};
	// The key names: the scan code is the virtual key; VK_CONTROL "Ctrl",
	// anything else "A".
	Platform::Keyboard_MapVirtualKeyHandler = [](unsigned code, unsigned) { return code; };
	Platform::Keyboard_GetKeyNameTextHandler = [](long keyWord, char * buffer, int size) {
		char const * const name = ((keyWord >> 16) & 0xFF) == 0x11 ? "Ctrl" : "A";
		std::snprintf(buffer, static_cast<std::size_t>(size), "%s", name);
		return static_cast<int>(std::strlen(name));
	};

	// The control 10,20, 60 by 16: the display rectangle 10,20 to 70,36,
	// the place 61 by 17.
	W19a::Add(nullptr, "msctls_hotkey32", 0, W19a::Box(10, 20, 60, 16));
	void * const control = W19a::Handle(0);
	OwnerDrawDialogElement * element = W25wOd::Enter(control, 10);
	static BitFont font;
	element->Font = &font;
	BSurface screen(100, 60);
	BSurface twin(100, 60);
	Fill(screen, 0x7BEF);
	Fill(twin, 0x7BEF);
	Surface * const savedAlternate = DSurface::Alternate;
	DSurface::Alternate = &screen;

	// No key (bit 0x800: the name empty): the picture saved, the border,
	// no text.
	int const count = OwnerDraw::CacheSurfaceCount;
	font.Bounds = LTRBStruct{};
	Check(Send(control, 0xF, 0, 0) == 0 && W19a::Since(0) == "send w0 0x402 0x0\nvalidate w0 all\n",
		"paint: the key asked, validated");
	element = OwnerDraw::Dialogs.Find(control);
	Surface * const picture = element->CacheSurface;
	Check(picture != nullptr && picture->GetWidth() == 61 && picture->GetHeight() == 17
			&& OwnerDraw::CacheSurfaceCount == count + 1 && PixelAt(*picture, 0, 0) == 0x7BEF,
		"paint: the screen under the control saved");
	RectangleStruct place{10, 20, 61, 17};
	OwnerDraw::DrawBeveledBorder(&twin, &place, 2, -1);
	Check(Same(screen, twin), "paint: the screen as the twin");
	Check(font.Bounds.Right == 0, "paint, no key name: no text");

	// Ctrl+A over a changed screen: the saved picture put back first.
	HotKey = 0x241;
	Fill(screen, 0x1234);
	Fill(twin, 0x1234);
	W19a::Log.clear();
	Send(control, 0xF, 0, 0);
	Check(OwnerDraw::Dialogs.Find(control)->CacheSurface == picture && OwnerDraw::CacheSurfaceCount == count + 1,
		"paint again: the picture kept");
	RectangleStruct const whole{0, 0, 61, 17};
	twin.CopyFromPart(&place, picture, &whole, false, true);
	OwnerDraw::DrawBeveledBorder(&twin, &place, 2, -1);
	Check(Same(screen, twin), "paint again: the picture put back, the border");
	Check(PixelAt(screen, 40, 28) == 0x7BEF && PixelAt(screen, 5, 5) == 0x1234, "paint again: by hand");
	Check(font.Bounds.Left == 14 && font.Bounds.Top == 24 && font.Bounds.Right == 66 && font.Bounds.Bottom == 32
			&& font.Color == 0x07E0,
		"paint, Ctrl+A: the text 4 in from the display rectangle, in the text colour");

	delete OwnerDraw::Dialogs.Find(control)->CacheSurface;
	OwnerDraw::Dialogs.Find(control)->CacheSurface = nullptr;
	OwnerDraw::CacheSurfaceCount = count;
	DSurface::Alternate = savedAlternate;
	Platform::Keyboard_MapVirtualKeyHandler = nullptr;
	Platform::Keyboard_GetKeyNameTextHandler = nullptr;
	OwnerDraw::DefaultBorderColor = savedBorder;
	OwnerDraw::PrimaryTextColor = savedText;
	W25wOd::Uninstall();
}

} // namespace

int main()
{
	TestMessages();
	TestPaint();
	if (W25wOd::Failures != 0) {
		std::printf("%d failure(s)\n", W25wOd::Failures);
		return 1;
	}
	std::printf("w25w_od_hotkey: ok\n");
	return 0;
}
