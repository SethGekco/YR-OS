#include "convert/palettefade.h"

#include "graphics/surface.h"
#include "platform/ddrawpalette.h"
#include "runtime/systemtimer.h"

BytePalette CurrentPalette; // 0x89F990

// gamemd 0x4A4780 Set_Palette(BytePalette const &) (?)
void Set_Palette(BytePalette const & palette)
{
	if (&palette != &CurrentPalette) {
		CurrentPalette = palette; // memcpy of 0x300 bytes, 0x7CA090
	}
	if (Platform::DirectDraw == nullptr || Platform::PaletteSurface == nullptr) { // 0x8A0094, 0x8A009C
		return;
	}
	// The table at 0x89FC94: red, green and blue of each entry; the fourth
	// byte (the flags) is left as it is.
	for (int i = 0; i < 256; ++i) {
		Platform::PaletteEntries[i].Red = palette.Entries[i].R;
		Platform::PaletteEntries[i].Green = palette.Entries[i].G;
		Platform::PaletteEntries[i].Blue = palette.Entries[i].B;
	}
	if (Platform::Palette == nullptr) { // 0x89FC90
		return;
	}
	if (!Platform::PaletteAttached) { // 0x8A0098
		Platform::SurfaceSetPalette(Platform::PaletteSurface, Platform::Palette); // +0x7C
		Platform::PaletteAttached = true;
	}
	Platform::Palette->SetEntries(0, 0, 256, Platform::PaletteEntries); // +0x18
}

namespace {

// The countdown the fade keeps on the system clock (a timer of the
// executable's TimerClass kind, inlined): what is left of `timeLeft`
// ticks started at `start`; a start of -1 means the clock was not read and
// the whole time is left. The comparison is signed (`jge`).
int TicksLeft(unsigned start, int timeLeft)
{
	if (start == 0xFFFFFFFFu) {
		return timeLeft;
	}
	int const elapsed = static_cast<int>(SystemTimer::GetTime() - start); // 0x6C8C40
	if (elapsed >= timeLeft) {
		return 0;
	}
	return timeLeft - elapsed;
}

} // namespace

// gamemd 0x4A3C30 Fade_Palette_To(BytePalette const &, int, void (*)()) (?)
void Fade_Palette_To(BytePalette const & palette, int delay, void (*callback)())
{
	if (DSurface::Primary->GetBytesPerPixel() != 1) { // 0x887308, slot 28 (+0x70)
		return;
	}
	unsigned const start = SystemTimer::GetTime();
	BytePalette const original = CurrentPalette; // 0x89F990
	BytePalette const target = palette;

	for (;;) {
		if (TicksLeft(start, delay) == 0) {
			break;
		}
		BytePalette work = original;
		int const left = TicksLeft(start, delay);
		// (delay - left) * 256 / delay, a signed division; 255 at most.
		int ratio = static_cast<int>(static_cast<unsigned>(delay - left) << 8) / delay;
		if (ratio >= 0xFF) {
			ratio = 0xFF;
		}
		work.Adjust(ratio, target); // 0x626120
		// The time left when the step is shown; the loop below waits for
		// it to change (calling the callback meanwhile) unless it is
		// already over.
		int const shown = TicksLeft(start, delay);
		Set_Palette(work); // 0x4A4780
		if (callback != nullptr) {
			callback();
		}
		for (;;) {
			int const now = TicksLeft(start, delay);
			if (now != shown || shown == 0) {
				break;
			}
			if (callback != nullptr) {
				callback();
			}
		}
	}
	Set_Palette(target);
}

// gamemd 0x4A4830 Wait_Blit() (?)
void Wait_Blit()
{
	Platform::IDirectDrawSurface * const surface = Platform::PaletteSurface; // 0x8A009C
	if (surface == nullptr) {
		return; // Modelling: no DirectDraw device (see the header)
	}
	for (;;) {
		int const status = surface->GetBltStatus(Platform::DDGBS_ISBLTDONE); // +0x34
		if (status == Platform::DD_OK || status == Platform::DDERR_SURFACELOST) {
			return;
		}
	}
}
