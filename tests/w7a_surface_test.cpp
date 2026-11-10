// VERIFIES 0x4114F0 (Surface::CanLock)
// VERIFIES 0x411500 (Surface::vt_entry_68)
// VERIFIES 0x411510 (Surface::GetRect)
// VERIFIES 0x411540 (Surface::GetWidth)
// VERIFIES 0x411550 (Surface::GetHeight)
// VERIFIES 0x4115C0 (Surface::IsDSurface)
// VERIFIES 0x5FE020 (XSurface::XSurface)
// VERIFIES 0x411560 (XSurface::Lock)
// VERIFIES 0x411570 (XSurface::Unlock)
// VERIFIES 0x411580 (XSurface::IsLocked)
// VERIFIES 0x411590 (XSurface::IsDSurface)
// VERIFIES 0x411650 (BSurface::~BSurface)
// VERIFIES 0x4115F0 (BSurface::Lock)
// VERIFIES 0x411630 (BSurface::GetBytesPerPixel)
// VERIFIES 0x411640 (BSurface::GetPitch)
// VERIFIES 0x499CC0 (Blitter::~Blitter)
// Expected values by hand: a surface of 7 x 5 pixels of two bytes has rows
// of 14 bytes, so pixel (3, 2) lies 2 * 14 + 3 * 2 = 34 bytes into the
// buffer; a lock count that goes 0, 1, 2, 1, 0, -1 is "locked" at every
// value but 0.
#include "graphics/blitters.h"
#include "graphics/surface.h"

#include <cstdio>
#include <memory>

namespace
{

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

// A bare Surface cannot be made (Lock and Unlock are pure): one that adds
// only those two, to ask Surface's own answers.
class PlainSurface : public Surface
{
public:
	PlainSurface(int width, int height) : Surface(width, height) {}
	void * Lock(int, int) override { return nullptr; }
	bool Unlock() override { return true; }
};

int blitterDeaths = 0;

// A blitter that says when it dies, to see the base destructor reached
// through a Blitter pointer.
class CountingBlitter : public Blitter
{
public:
	~CountingBlitter() override { ++blitterDeaths; }
	void Blit_Copy(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, int) override {}
	void Blit_Copy_Tinted(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, int,
		unsigned short) override
	{
	}
	void Blit_Move(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int) override {}
	void Blit_Move_Tinted(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int,
		unsigned short) override
	{
	}
};

void TestSurface()
{
	PlainSurface plain(640, 400);
	Surface & surface = plain;
	Check("Surface: the width", surface.GetWidth() == 640);
	Check("Surface: the height", surface.GetHeight() == 400);
	RectangleStruct rect{9, 9, 9, 9};
	RectangleStruct * const answer = surface.GetRect(&rect);
	Check("Surface: GetRect answers its argument", answer == &rect);
	Check("Surface: the whole surface at (0, 0)",
		rect.X == 0 && rect.Y == 0 && rect.Width == 640 && rect.Height == 400);
	Check("Surface: CanLock is always true", surface.CanLock(0, 0) && surface.CanLock(7, 0xFFFFFFFFu));
	Check("Surface: vt_entry_68 is always true", surface.vt_entry_68(0, 0) && surface.vt_entry_68(3, 4));
	Check("Surface: not a DSurface", !surface.IsDSurface());
	Check("Surface: never locked, no bytes per pixel, no pitch",
		!surface.IsLocked() && surface.GetBytesPerPixel() == 0 && surface.GetPitch() == 0);

	PlainSurface empty(0, 0);
	RectangleStruct none{1, 2, 3, 4};
	empty.GetRect(&none);
	Check("Surface: an empty one", none.X == 0 && none.Y == 0 && none.Width == 0 && none.Height == 0);
}

void TestXSurface()
{
	XSurface x(12, 34);
	Surface & surface = x;
	Check("XSurface: the constructor keeps the size", surface.GetWidth() == 12 && surface.GetHeight() == 34);
	Check("XSurface: starts unlocked", x.LockLevel == 0 && !surface.IsLocked());
	Check("XSurface: Lock answers null", surface.Lock(3, 4) == nullptr);
	Check("XSurface: and counts", x.LockLevel == 1 && surface.IsLocked());
	Check("XSurface: a second lock", surface.Lock(0, 0) == nullptr && x.LockLevel == 2 && surface.IsLocked());
	Check("XSurface: Unlock answers true", surface.Unlock());
	Check("XSurface: one lock left", x.LockLevel == 1 && surface.IsLocked());
	Check("XSurface: the last lock", surface.Unlock() && x.LockLevel == 0 && !surface.IsLocked());
	// No floor: one unlock too many leaves the count at -1, which counts
	// as locked.
	Check("XSurface: an unlock too many", surface.Unlock() && x.LockLevel == -1 && surface.IsLocked());
	Check("XSurface: not a DSurface", !surface.IsDSurface());
	Check("XSurface: no pixels of its own", surface.GetBytesPerPixel() == 0 && surface.GetPitch() == 0);
	RectangleStruct rect{};
	surface.GetRect(&rect);
	Check("XSurface: Surface's rectangle", rect.X == 0 && rect.Y == 0 && rect.Width == 12 && rect.Height == 34);
}

void TestBSurface()
{
	auto * const b = new BSurface(7, 5);
	Surface * const surface = b;
	Check("BSurface: two bytes per pixel", surface->GetBytesPerPixel() == 2 && b->BytesPerPixel == 2);
	Check("BSurface: the pitch", surface->GetPitch() == 14);
	Check("BSurface: a buffer of its own", b->Buffer.Block != nullptr && b->Buffer.Size == 70 && b->Buffer.IsAllocated);
	char * const base = static_cast<char *>(b->Buffer.Block);
	Check("BSurface: Lock at the origin", surface->Lock(0, 0) == base && b->LockLevel == 1);
	Check("BSurface: Lock at (3, 2)", surface->Lock(3, 2) == base + 34 && b->LockLevel == 2);
	Check("BSurface: Lock at the last pixel", surface->Lock(6, 4) == base + 68 && b->LockLevel == 3);
	Check("BSurface: locked", surface->IsLocked());
	surface->Unlock();
	surface->Unlock();
	surface->Unlock();
	Check("BSurface: unlocked again", !surface->IsLocked() && b->LockLevel == 0);

	// The pixels can be written through the lock.
	unsigned short * const pixel = static_cast<unsigned short *>(surface->Lock(3, 2));
	*pixel = 0xBEEF;
	surface->Unlock();
	Check("BSurface: the pixel is in the buffer",
		static_cast<unsigned short *>(b->Buffer.Block)[2 * 7 + 3] == 0xBEEF);

	// The pitch asks the width through its slot.
	b->Width = 9;
	Check("BSurface: the pitch follows the width", surface->GetPitch() == 18);
	b->BytesPerPixel = 4;
	Check("BSurface: and the bytes per pixel", surface->GetPitch() == 36 && surface->GetBytesPerPixel() == 4);
	Check("BSurface: Lock uses both", surface->Lock(1, 1) == base + 40);
	surface->Unlock();
	Check("BSurface: not a DSurface", !surface->IsDSurface());

	// The deleting destructor through the base: frees the buffer (a leak
	// or a double free would show under a sanitizer; here it must simply
	// run).
	delete surface;
	Check("BSurface: deleted through a Surface pointer", true);

	// A buffer that could not be had: the lock is still counted.
	BSurface none(0, 0);
	Check("BSurface: no buffer for no pixels", none.Buffer.Block == nullptr);
	Check("BSurface: Lock without a buffer", none.Lock(2, 3) == nullptr && none.LockLevel == 1);
}

void TestBlitter()
{
	Blitter * const blitter = new CountingBlitter();
	delete blitter;
	Check("Blitter: deleted through the base", blitterDeaths == 1);
	{
		std::unique_ptr<Blitter> held(new CountingBlitter());
	}
	Check("Blitter: and again", blitterDeaths == 2);
}

} // namespace

int main()
{
	TestSurface();
	TestXSurface();
	TestBSurface();
	TestBlitter();
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
