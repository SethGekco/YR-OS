// The DirectDraw surface's own slots and helpers (wave 13a, surface pass)
// over the fake DirectDraw surface of tests/w13s_ddraw.h.
// VERIFIES 0x4BA5A0
// VERIFIES 0x4BA720
// VERIFIES 0x4BAC60
// VERIFIES 0x4BA6B0
// VERIFIES 0x4C1AC0
// VERIFIES 0x4BAD60
// VERIFIES 0x4BAD70
// VERIFIES 0x4C1AB0
// VERIFIES 0x4BAFE0
// VERIFIES 0x4BB000
// VERIFIES 0x4BAD80
// VERIFIES 0x4BAF40
// VERIFIES 0x4BAEC0
// VERIFIES 0x4BAF20
// VERIFIES 0x4C1A90
// VERIFIES 0x4BB080
// VERIFIES 0x4BB0D0
// VERIFIES 0x4BB5F0
// VERIFIES 0x4BB620
// VERIFIES 0x4BB830
// VERIFIES 0x4BBC30
// VERIFIES 0x4BBC40
// VERIFIES 0x4BBC50
// VERIFIES 0x4BBC60
// VERIFIES 0x4BBC70
// VERIFIES 0x4BBC80
// VERIFIES 0x4AEC60
//
// Expected values by hand from the disassembly; the FillRectTrans words
// from a small Python model of its loop (5:6:5 shifts): 0xFFFF darkened
// to black at 50 percent is 0x7BEF, black brightened to white at 100
// percent 0xF7DE, 0x1234 toward (200, 100, 40) at 30 percent 0x426F.
#include "drawing/drawing.h"
#include "graphics/surface.h"
#include "runtime/fixes.h"
#include "w13s_ddraw.h"

#include <cstdio>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

void Shifts565()
{
	Drawing::RedShiftLeft = 11;
	Drawing::RedShiftRight = 3;
	Drawing::GreenShiftLeft = 5;
	Drawing::GreenShiftRight = 2;
	Drawing::BlueShiftLeft = 0;
	Drawing::BlueShiftRight = 3;
}

bool Same(Platform::DDRect const & rect, int left, int top, int right, int bottom)
{
	return rect.Left == left && rect.Top == top && rect.Right == right && rect.Bottom == bottom;
}

void Constructors()
{
	// No DirectDraw object: the executable calls CreateSurface through null
	// (a fault); only FIX DSurfaceNoDirectDraw keeps the description alone.
	if constexpr (Fixes::Enabled) {
		// FIX DSurfaceNoDirectDraw
		Platform::DirectDraw = nullptr;
		DSurface surface(40, 30, true, false);
		Check("ctor size", surface.Width == 40 && surface.Height == 30);
		Check("ctor no surface", surface.VideoSurfacePtr == nullptr);
		Check("ctor desc", surface.VideoSurfaceDescription != nullptr && surface.VideoSurfaceDescription->Size == 0x6C
			&& surface.VideoSurfaceDescription->Flags == 7 && surface.VideoSurfaceDescription->Width == 40
			&& surface.VideoSurfaceDescription->Height == 30 && surface.VideoSurfaceDescription->Caps == 0x800);
		Check("ctor lock level", surface.LockLevel == 0 && surface.Buffer == nullptr && !surface.IsAllocated);
	}

	// With one: CreateSurface gets the description, the made surface's
	// description gives the bytes per pixel and IsInVideoRam.
	FakeDDSurface made(8, 6, 0, 16, Platform::DDSCAPS_VIDEOMEMORY);
	FakeDirectDraw directDraw;
	directDraw.Next = &made;
	Platform::DirectDraw = &directDraw;
	DSurface::AllowDirect3D = true;
	{
		DSurface surface(8, 6, true, true);
		Check("ctor create", directDraw.Creates == 1 && directDraw.Asked.Size == 0x6C && directDraw.Asked.Flags == 7
			&& directDraw.Asked.Width == 8 && directDraw.Asked.Height == 6);
		Check("ctor 3D caps replace system", directDraw.Asked.Caps == 0x2040);
		Check("ctor surface", surface.VideoSurfacePtr == &made && made.DescCalls == 1);
		Check("ctor bytes per pixel", surface.GetBytesPerPixel() == 2 && surface.IsInVideoRam);
		Check("ctor pitch from desc", surface.GetPitch() == made.Pitch);
	}
	Check("dtor releases", made.Releases == 1 && made.SetClippers == 0);
	DSurface::AllowDirect3D = false;
	{
		directDraw.Next = nullptr;
		DSurface surface(8, 6, false, true);
		Check("ctor no 3D without the flag", directDraw.Asked.Caps == 0);
		Check("ctor failed create", surface.VideoSurfacePtr == nullptr && surface.GetBytesPerPixel() == 0);
	}
	Platform::DirectDraw = nullptr;

	// 0x4BA720: no surface, an empty description.
	{
		DSurface surface;
		Check("default ctor", surface.VideoSurfacePtr == nullptr && surface.VideoSurfaceDescription != nullptr
			&& surface.VideoSurfaceDescription->Size == 0x6C && surface.VideoSurfaceDescription->Width == 0
			&& surface.Width == 0 && surface.Height == 0);
	}

	// 0x4BAC60: around an existing surface.
	{
		DSurface none(static_cast<Platform::IDirectDrawSurface *>(nullptr));
		Check("wrap null", none.VideoSurfacePtr == nullptr && none.VideoSurfaceDescription == nullptr);
		FakeDDSurface back(12, 9, 0, 32, 0);
		{
			DSurface surface(&back);
			Check("wrap size", surface.Width == 12 && surface.Height == 9 && surface.GetBytesPerPixel() == 4
				&& !surface.IsInVideoRam && surface.GetPitch() == back.Pitch);
		}
		Check("wrap released", back.Releases == 1);
		FakeDDSurface broken(12, 9);
		broken.DescAnswer = Platform::DDERR_SURFACELOST;
		{
			DSurface surface(&broken);
			Check("wrap failed desc", surface.Width == 0 && surface.Height == 0 && surface.GetBytesPerPixel() == 0
				&& surface.VideoSurfacePtr == &broken);
		}
	}

	// 0x4BA6B0 / 0x4C1AC0: the primary surface drops the clipper.
	{
		FakeDDSurface primary(4, 4);
		FakeClipper clipper;
		Platform::Clipper = &clipper;
		Surface * surface = new DSurface(&primary);
		static_cast<DSurface *>(surface)->IsAllocated = true;
		delete surface; // the deleting destructor through the base
		Check("dtor clipper", primary.SetClippers == 1 && primary.LastClipper == nullptr && clipper.Releases == 1
			&& Platform::Clipper == nullptr);
		Check("dtor release", primary.Releases == 1);
		// Not the primary: the clipper stays.
		FakeDDSurface other(4, 4);
		Platform::Clipper = &clipper;
		{
			DSurface plain(&other);
		}
		Check("dtor keeps clipper", other.SetClippers == 0 && clipper.Releases == 1 && Platform::Clipper == &clipper);
		Platform::Clipper = nullptr;
	}

	// 0x4AEC60: the base constructor stores the size.
	XSurface plain(3, 4);
	Check("surface ctor", plain.Width == 3 && plain.Height == 4 && plain.LockLevel == 0);
}

void Questions()
{
	FakeDDSurface fake(10, 10);
	DSurface surface(&fake);
	Check("is dsurface", surface.IsDSurface());
	Check("bytes per pixel", surface.GetBytesPerPixel() == 2);
	Check("pitch", surface.GetPitch() == 28);

	// 0x4BAFE0
	Check("not lost", !surface.IsSurfaceLost());
	fake.Lost = true;
	Check("lost", surface.IsSurfaceLost());
	fake.Lost = false;
	DSurface empty;
	Check("lost without surface", !empty.IsSurfaceLost());

	// 0x4BAF20
	Check("can blit", surface.CanBlit() && fake.LastStatusFlags == Platform::DDGBS_CANBLT);
	fake.BltStatusAnswer = Platform::DDERR_SURFACELOST;
	Check("cannot blit", !surface.CanBlit());
	fake.BltStatusAnswer = Platform::DD_OK;

	// 0x4BAEC0: a trial lock without waiting, given back.
	Check("can lock", surface.CanLock() && fake.Locks == 1 && fake.LastLockFlags == 0 && fake.Unlocks == 1
		&& fake.LastUnlocked == fake.Memory.data());
	fake.LockAnswer = Platform::DDERR_SURFACELOST;
	Check("cannot lock", !surface.CanLock() && fake.Unlocks == 1);
	surface.LockLevel = 1;
	Check("locked can lock", surface.CanLock() && fake.Locks == 2);
	surface.LockLevel = 0;
	fake.LockAnswer = Platform::DD_OK;

	// 0x4BBC30 to 0x4BBC80
	Shifts565();
	Check("shift getters", Drawing::GetRedShiftLeft() == 11 && Drawing::GetRedShiftRight() == 3
		&& Drawing::GetGreenShiftLeft() == 5 && Drawing::GetGreenShiftRight() == 2
		&& Drawing::GetBlueShiftLeft() == 0 && Drawing::GetBlueShiftRight() == 3);
}

void Locking()
{
	FakeDDSurface fake(10, 10);
	DSurface surface(&fake);

	// Neither the window mode nor the focus: nothing.
	DSurface::WindowedMode = false;
	DSurface::IsFocused = false;
	Check("lock unfocused", surface.Lock(0, 0) == nullptr && fake.Locks == 0);
	Check("restore unfocused", !surface.RestoreIfLost());

	DSurface::IsFocused = true;
	Check("lock negative", surface.Lock(-1, 0) == nullptr && surface.Lock(0, -1) == nullptr && fake.Locks == 0);
	char * const pixel = static_cast<char *>(surface.Lock(3, 2));
	Check("lock address", pixel == reinterpret_cast<char *>(fake.Memory.data()) + 2 * 28 + 3 * 2);
	Check("lock waits", fake.Locks == 1 && fake.LastLockFlags == Platform::DDLOCK_WAIT && surface.LockLevel == 1
		&& surface.Buffer == fake.Memory.data() && surface.IsLocked());
	Check("second lock", surface.Lock(0, 1) == fake.Memory.data() + 28 && fake.Locks == 1 && surface.LockLevel == 2);
	Check("unlock inner", surface.Unlock() && surface.LockLevel == 1 && fake.Unlocks == 0);
	Check("unlock last", surface.Unlock() && surface.LockLevel == 0 && fake.Unlocks == 1
		&& fake.LastUnlocked == fake.Memory.data() && surface.Buffer == nullptr);
	Check("unlock nothing", !surface.Unlock() && fake.Unlocks == 1);

	fake.LockAnswer = Platform::DDERR_SURFACELOST;
	Check("lock fails", surface.Lock(0, 0) == nullptr && surface.LockLevel == 0);
	fake.LockAnswer = Platform::DD_OK;

	// Without a DirectDraw surface the executable calls Lock through null (a
	// fault): only FIX DSurfaceLockNoSurface answers null.
	if constexpr (Fixes::Enabled) {
		// FIX DSurfaceLockNoSurface
		DSurface empty;
		Check("lock without surface", empty.Lock(0, 0) == nullptr && empty.LockLevel == 0);
	}

	// 0x4BB000: a lost surface is restored and locked again under the
	// same count.
	Check("restore not lost", surface.RestoreIfLost() && fake.Restores == 0);
	fake.Lost = true;
	surface.LockLevel = 2;
	int const locks = fake.Locks;
	Check("restore lost", surface.RestoreIfLost() && fake.Restores == 1 && !fake.Lost);
	Check("relock", fake.Locks == locks + 1 && surface.LockLevel == 2 && fake.Unlocks == 1);
	fake.Lost = true;
	fake.RestoreWorks = false;
	Check("restore fails", !surface.RestoreIfLost() && fake.Restores == 2);
	// Unlock goes on after a failed restore.
	Check("unlock after failed restore", surface.Unlock() && surface.LockLevel == 1);
	Check("lock after failed restore", surface.Lock(0, 0) == nullptr);
	fake.Lost = false;
	fake.RestoreWorks = true;
	surface.LockLevel = 0;
	DSurface::IsFocused = false;
	DSurface::WindowedMode = true;
	Check("window mode lock", surface.Lock(0, 0) == fake.Memory.data());
	surface.Unlock();
	DSurface::WindowedMode = false;
}

void Fills()
{
	DSurface::IsFocused = true;
	Shifts565();
	FakeDDSurface fake(64, 64);
	DSurface surface(&fake);

	// 0x4BB620 through DirectDraw: the rectangle moved by the clip's corner
	// and cut to the clip.
	RectangleStruct const clip{10, 10, 20, 20};
	RectangleStruct const rect{5, 5, 30, 30};
	Check("fill blt", surface.FillRectEx(clip, rect, 0x1234));
	Check("fill blt rect", fake.Blts == 1 && Same(fake.LastDest, 15, 15, 30, 30)
		&& fake.LastFlags == (Platform::DDBLT_WAIT | Platform::DDBLT_COLORFILL) && fake.LastFXSize == 100
		&& fake.LastFill == 0x1234 && fake.LastSource == nullptr);
	Check("fill blt pixels", fake.Word(15, 15) == 0x1234 && fake.Word(29, 29) == 0x1234 && fake.Word(30, 30) == 0
		&& fake.Word(14, 15) == 0);
	Check("fill empty", !surface.FillRectEx(clip, RectangleStruct{0, 0, 0, 4}, 1) && fake.Blts == 1);
	Check("fill outside", !surface.FillRectEx(clip, RectangleStruct{40, 0, 4, 4}, 1) && fake.Blts == 1);
	fake.BltAnswer = Platform::DDERR_SURFACELOST;
	Check("fill blt fails", !surface.FillRectEx(clip, rect, 2) && fake.Blts == 2);
	fake.BltAnswer = Platform::DD_OK;

	// 0x4BB5F0: the whole surface as the clip.
	Check("fill rect", surface.FillRect(RectangleStruct{2, 3, 4, 5}, 0x55) && Same(fake.LastDest, 2, 3, 6, 8)
		&& fake.Word(2, 3) == 0x55 && fake.Word(5, 7) == 0x55);

	// The software fill when DirectDraw may not fill.
	DSurface::AllowSoftwareBlitFills = false;
	int const blts = fake.Blts;
	Check("fill software", surface.FillRectEx(clip, RectangleStruct{0, 0, 2, 2}, 0x77) && fake.Blts == blts);
	Check("fill software pixels", fake.Word(10, 10) == 0x77 && fake.Word(11, 11) == 0x77 && fake.Word(12, 10) != 0x77
		&& surface.LockLevel == 0);
	DSurface::AllowSoftwareBlitFills = true;
	fake.BltStatusAnswer = Platform::DDERR_SURFACELOST;
	Check("fill busy software", surface.FillRectEx(clip, RectangleStruct{3, 3, 1, 1}, 0x99) && fake.Blts == blts
		&& fake.Word(13, 13) == 0x99);
	fake.BltStatusAnswer = Platform::DD_OK;

	// Lost and not restorable: false after the checks.
	fake.Lost = true;
	fake.RestoreWorks = false;
	Check("fill lost", !surface.FillRectEx(clip, rect, 3) && fake.Blts == blts);
	fake.Lost = false;
	fake.RestoreWorks = true;
	DSurface empty;
	Check("fill without surface", !empty.FillRectEx(clip, rect, 3));

	// 0x4BB830
	fake.FillWords(0xFFFF);
	ColorStruct const black{0, 0, 0};
	RectangleStruct const corner{-2, -2, 4, 4};
	Check("trans", surface.FillRectTrans(&corner, &black, 50));
	Check("trans pixels", fake.Word(0, 0) == 0x7BEF && fake.Word(1, 1) == 0x7BEF && fake.Word(2, 0) == 0xFFFF
		&& fake.Word(0, 2) == 0xFFFF && surface.LockLevel == 0);
	fake.FillWords(0);
	ColorStruct const white{255, 255, 255};
	RectangleStruct const block{1, 1, 2, 1};
	Check("trans full", surface.FillRectTrans(&block, &white, 100) && fake.Word(1, 1) == 0xF7DE
		&& fake.Word(2, 1) == 0xF7DE && fake.Word(3, 1) == 0);
	Check("trans negative is 100", surface.FillRectTrans(&block, &white, -1) && fake.Word(1, 1) == 0xF7DE);
	fake.Word(5, 5) = 0x1234;
	ColorStruct const tint{200, 100, 40};
	RectangleStruct const one{5, 5, 1, 1};
	Check("trans tint", surface.FillRectTrans(&one, &tint, 30) && fake.Word(5, 5) == 0x426F);
	RectangleStruct const none{5, 5, 0, 1};
	Check("trans empty", !surface.FillRectTrans(&none, &tint, 30));
	RectangleStruct const away{100, 100, 4, 4};
	Check("trans off surface", !surface.FillRectTrans(&away, &tint, 30));
	FakeDDSurface bytes(8, 8, 0, 8);
	DSurface narrow(&bytes);
	Check("trans one byte", !narrow.FillRectTrans(&one, &tint, 30) && bytes.Locks == 0);
	DSurface::IsFocused = false;
}

void Copies()
{
	DSurface::IsFocused = true;
	FakeDDSurface toFake(16, 16, 0, 16, Platform::DDSCAPS_VIDEOMEMORY);
	FakeDDSurface fromFake(8, 8, 0, 16, Platform::DDSCAPS_VIDEOMEMORY);
	for (int y = 0; y < 8; ++y) {
		for (int x = 0; x < 8; ++x) {
			fromFake.Word(x, y) = static_cast<unsigned short>(0x100 * (y + 1) + x + 1);
		}
	}
	DSurface to(&toFake);
	DSurface from(&fromFake);

	// 0x4BB080 / 0x4BB0D0: through DirectDraw.
	RectangleStruct const toRect{1, 2, 3, 3};
	RectangleStruct const fromRect{0, 1, 3, 3};
	Check("copy blt", to.CopyFromPart(&toRect, &from, &fromRect, false, false));
	Check("copy blt rects", toFake.Blts == 1 && Same(toFake.LastDest, 1, 2, 4, 5)
		&& Same(toFake.LastSourceRect, 0, 1, 3, 4) && toFake.LastSource == &fromFake
		&& toFake.LastFlags == Platform::DDBLT_WAIT && !toFake.HadFX);
	Check("copy blt pixels", toFake.Word(1, 2) == 0x201 && toFake.Word(3, 4) == 0x403 && toFake.Word(0, 2) == 0);

	// Clips: the rectangles are within their clips (cut to the surfaces);
	// the source clip's size cuts the copy (BlitClip, sizes kept equal), its
	// corner moves the source.
	RectangleStruct const toClip{0, 0, 16, 16};
	RectangleStruct const fromClip{1, 1, 7, 7};
	RectangleStruct const fromAll{4, 4, 4, 4};
	RectangleStruct const toAll{0, 0, 4, 4};
	Check("copy clipped", to.CopyFrom(&toClip, &toAll, &from, &fromClip, &fromAll, false, false));
	Check("copy clipped rects", toFake.Blts == 2 && Same(toFake.LastDest, 0, 0, 3, 3)
		&& Same(toFake.LastSourceRect, 5, 5, 8, 8));
	Check("copy clipped pixels", toFake.Word(0, 0) == 0x606 && toFake.Word(2, 2) == 0x808);

	// Empty rectangles: nothing.
	RectangleStruct const empty{0, 0, 0, 3};
	Check("copy empty", !to.CopyFrom(&toClip, &empty, &from, &fromClip, &fromAll, false, false)
		&& !to.CopyFrom(&empty, &toAll, &from, &fromClip, &fromAll, false, false)
		&& !to.CopyFrom(&toClip, &toAll, &from, &empty, &fromAll, false, false)
		&& !to.CopyFrom(&toClip, &toAll, &from, &fromClip, &empty, false, false) && toFake.Blts == 2);

	// Transparent: the software copy, zero pixels skipped.
	toFake.FillWords(0x7777);
	fromFake.Word(1, 1) = 0;
	RectangleStruct const small{0, 0, 2, 2};
	Check("copy transparent", to.CopyFromPart(&small, &from, &small, true, false) && toFake.Blts == 2);
	Check("copy transparent pixels", toFake.Word(0, 0) == 0x101 && toFake.Word(1, 0) == 0x102
		&& toFake.Word(0, 1) == 0x201 && toFake.Word(1, 1) == 0x7777 && to.LockLevel == 0 && from.LockLevel == 0);
	fromFake.Word(1, 1) = 0x202;

	// `unknown2` with one surface in system memory and the same size: by
	// hand; the primary surface in a window ignores it.
	toFake.Caps = 0;
	to.IsInVideoRam = false;
	toFake.FillWords(0);
	Check("copy by hand", to.CopyFromPart(&small, &from, &small, false, true) && toFake.Blts == 2
		&& toFake.Word(1, 1) == 0x202);
	to.IsAllocated = true;
	DSurface::WindowedMode = true;
	Check("copy primary in window", to.CopyFromPart(&small, &from, &small, false, true) && toFake.Blts == 3);
	to.IsAllocated = false;
	DSurface::WindowedMode = false;
	// A stretch is never by hand.
	RectangleStruct const wide{0, 0, 4, 2};
	Check("copy stretch", to.CopyFromPart(&wide, &from, &small, false, true) && toFake.Blts == 4);

	// A source of another pixel size or a locked one: by hand.
	FakeDDSurface wideFake(8, 8, 0, 32, Platform::DDSCAPS_VIDEOMEMORY);
	DSurface other(&wideFake);
	to.CopyFromPart(&small, &other, &small, false, false);
	Check("copy other size", toFake.Blts == 4);
	from.Lock(0, 0);
	to.CopyFromPart(&small, &from, &small, false, false);
	Check("copy locked source", toFake.Blts == 4);
	from.Unlock();

	// A Blt that fails.
	toFake.BltAnswer = Platform::DDERR_SURFACELOST;
	Check("copy blt fails", !to.CopyFromPart(&small, &from, &small, false, false) && toFake.Blts == 5);
	toFake.BltAnswer = Platform::DD_OK;

	// Not focused: nothing (the lost check).
	DSurface::IsFocused = false;
	Check("copy unfocused", !to.CopyFromPart(&small, &from, &small, false, false) && toFake.Blts == 5);
	DSurface::IsFocused = true;

	// 0x4C1A90: XSurface's whole copy, through slot 2: the two sizes differ,
	// so each rectangle is only cut to its surface (a stretch).
	Check("copy whole", to.CopyFromWhole(&from, false, false) && toFake.Blts == 6
		&& Same(toFake.LastDest, 0, 0, 16, 16) && Same(toFake.LastSourceRect, 0, 0, 8, 8));
	DSurface::IsFocused = false;
}

} // namespace

int main()
{
	int const savedRSL = Drawing::RedShiftLeft;
	int const savedRSR = Drawing::RedShiftRight;
	int const savedGSL = Drawing::GreenShiftLeft;
	int const savedGSR = Drawing::GreenShiftRight;
	int const savedBSL = Drawing::BlueShiftLeft;
	int const savedBSR = Drawing::BlueShiftRight;
	Constructors();
	Questions();
	Locking();
	Fills();
	Copies();
	Drawing::RedShiftLeft = savedRSL;
	Drawing::RedShiftRight = savedRSR;
	Drawing::GreenShiftLeft = savedGSL;
	Drawing::GreenShiftRight = savedGSR;
	Drawing::BlueShiftLeft = savedBSL;
	Drawing::BlueShiftRight = savedBSR;
	DSurface::WindowedMode = false;
	DSurface::IsFocused = false;
	Platform::DirectDraw = nullptr;
	Platform::Clipper = nullptr;
	if (failures != 0) {
		std::printf("%d failures\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
