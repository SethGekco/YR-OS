// VERIFIES 0x6214B0 (OwnerDraw::CopyDimmedBackground)
//
// A dialog's dimmed picture (wave 19a, foundation pass): made the first
// time one pixel wider and higher than the client area, filled from the
// parent's picture or the primary screen and dimmed; every time, the asked
// part copied onto the screen (DSurface::Alternate, recorded). Expected
// values by hand from the disassembly: the rectangles, and the dimmed
// pixels in 5-6-5 (0xFFFF at weight 0x40, inverse 0xBF: red 0xF800 * 191
// >> 8 = 0xB908, masked 0xB800; green 0x7E0 * 191 >> 8 = 0x5E0; blue 31 *
// 191 >> 8 = 0x17: 0xBDF7. At weight 0, inverse 0xFF: 0xF708 masked
// 0xF000, 0x7D8 masked 0x7C0, 0x1E: 0xF7DE). Other pixels are checked
// against the same rule written out in the test. The fill is the
// converted XSurface copy (0x7BBB90) of equal sizes, a plain copy.
#include "graphics/surface.h"
#include "runtime/fixes.h"
#include "ui/ownerdraw.h"

#include "w19a_windowworld.h"

#include <cstdio>
#include <vector>

namespace {

int failures = 0;

void Check(bool ok, char const * what)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

bool Same(RectangleStruct const & rect, int x, int y, int width, int height)
{
	return rect.X == x && rect.Y == y && rect.Width == width && rect.Height == height;
}

struct Copy
{
	RectangleStruct To;
	Surface * Source;
	RectangleStruct From;
	bool Transparent;
	bool Unknown2;
};

// The screen: its slot 2 copies are recorded (not made).
struct Screen final : BSurface
{
	Screen() : BSurface(200, 100, 2, nullptr) {}
	bool CopyFromPart(RectangleStruct const * toRect, Surface * source, RectangleStruct const * fromRect,
		bool transparent, bool unknown2) override
	{
		Copies.push_back(Copy{*toRect, source, *fromRect, transparent, unknown2});
		return true;
	}
	std::vector<Copy> Copies;
};

unsigned short & PixelOf(Surface * surface, int x, int y)
{
	auto * const bsurface = static_cast<BSurface *>(surface);
	auto * const base = static_cast<unsigned char *>(bsurface->Buffer.Block);
	return *reinterpret_cast<unsigned short *>(base + y * bsurface->GetPitch() + x * 2);
}

void Pattern(BSurface & surface, unsigned seed)
{
	for (int y = 0; y < surface.GetHeight(); ++y) {
		for (int x = 0; x < surface.GetWidth(); ++x) {
			PixelOf(&surface, x, y) = static_cast<unsigned short>((x * 0x0841u + y * 0x1234u + seed) & 0xFFFF);
		}
	}
}

// The rule, written out: each channel times the inverse over 256, red and
// green masked again.
unsigned short Dim(unsigned short pixel, unsigned inverse)
{
	unsigned const red = ((0xF800u & pixel) * inverse >> 8) & 0xF800u;
	unsigned const green = ((0x07E0u & pixel) * inverse >> 8) & 0x07E0u;
	unsigned const blue = (0x001Fu & pixel) * inverse >> 8;
	return static_cast<unsigned short>(red | green | blue);
}

// Whether `picture` (width x height) is `source` from (x, y), dimmed.
bool DimmedFrom(Surface * picture, Surface * source, int x, int y, int width, int height, unsigned inverse)
{
	for (int j = 0; j < height; ++j) {
		for (int i = 0; i < width; ++i) {
			if (PixelOf(picture, i, j) != Dim(PixelOf(source, x + i, y + j), inverse)) {
				return false;
			}
		}
	}
	return true;
}

bool IsCopy(Copy const & copy, RectangleStruct const & to, Surface * source, RectangleStruct const & from)
{
	return Same(copy.To, to.X, to.Y, to.Width, to.Height) && copy.Source == source
		&& Same(copy.From, from.X, from.Y, from.Width, from.Height) && !copy.Transparent && copy.Unknown2;
}

OwnerDrawDialogElement * Enter(void * window)
{
	OwnerDraw::Dialogs.Insert(window, OwnerDrawDialogElement{});
	return OwnerDraw::Dialogs.Find(window);
}

} // namespace

int main()
{
	using namespace OwnerDraw;
	W19a::Reset();
	ColorShiftRed = 0xF800;
	ColorShiftGreen = 0x07E0;
	ColorShiftBlue = 0x001F;
	Screen screen;
	BSurface primary(64, 48);
	Pattern(primary, 0x55);
	PixelOf(&primary, 30, 20) = 0xFFFF;
	Surface * const savedAlternate = DSurface::Alternate;
	Surface * const savedPrimary = DSurface::Primary;
	DSurface::Alternate = &screen;
	DSurface::Primary = &primary;

	// w0: at (30, 20), 5 x 3 (display {30, 20, 35, 23}), client 5 x 3; no
	// parent. w1: a parent at (10, 5), 40 x 30, with a picture; w2 its
	// child at (30, 20), 5 x 3. w3: a parent without a picture; w4 its
	// child at (31, 22), 2 x 2.
	W19a::Win & w0 = W19a::Add(nullptr, "#32770", 0, W19a::Box(30, 20, 5, 3));
	(void)w0;
	W19a::Add(nullptr, "#32770", 0, W19a::Box(10, 5, 40, 30));
	W19a::Add(W19a::Handle(1), "#32770", 0, W19a::Box(30, 20, 5, 3));
	W19a::Add(nullptr, "#32770", 0, W19a::Box(0, 0, 60, 40));
	W19a::Add(W19a::Handle(3), "#32770", 0, W19a::Box(31, 22, 2, 2));
	void * const dialog = W19a::Handle(0);
	// The default build reads the parent's element through null when it is
	// not listed (FIX DimmedBackgroundNoElement), so there w0 is given w3,
	// listed without a picture: the same primary-screen path.
	if constexpr (!Fixes::Enabled) {
		W19a::Find(dialog)->Parent = W19a::Handle(3);
		Enter(W19a::Handle(3));
	}

	RectangleStruct const part{33, 21, 2, 2};

	// Not in Dialogs: nothing (FIX DimmedBackgroundNoElement; the default
	// build reads through null).
	int const counted = CacheSurfaceCount;
	if constexpr (Fixes::Enabled) {
		CopyDimmedBackground(&part, dialog, 0x140);
		Check(screen.Copies.empty() && CacheSurfaceCount == counted, "not in Dialogs: nothing");
	}

	// Made from the primary screen (no parent): 6 x 4, the display
	// rectangle's corner (30, 20) and its size plus one (6 x 4); dimmed at
	// weight 0x40 (the low byte of 0x140); then the part copied onto the
	// screen from (33 - 30, 21 - 20).
	OwnerDrawDialogElement * element = Enter(dialog);
	BlendAlpha = 0;
	BlendInverse = 0;
	CopyDimmedBackground(&part, dialog, 0x140);
	element = Dialogs.Find(dialog);
	Surface * const picture = element->CacheSurface;
	Check(picture != nullptr && picture->GetWidth() == 6 && picture->GetHeight() == 4
			&& picture->GetBytesPerPixel() == 2 && CacheSurfaceCount == counted + 1,
		"made: one pixel wider and higher than the client area, counted");
	if (picture != nullptr) {
		Check(PixelOf(picture, 0, 0) == 0xBDF7, "made: 0xFFFF dimmed at 0x40 is 0xBDF7");
		Check(DimmedFrom(picture, &primary, 30, 20, 6, 4, 0xBF), "made: the primary's 6 x 4 at (30, 20), dimmed");
	}
	Check(BlendAlpha == 0x40 && BlendInverse == 0xBF, "made: the blend weights stored");
	Check(screen.Copies.size() == 1 && IsCopy(screen.Copies[0], part, picture, RectangleStruct{3, 1, 2, 2}),
		"made: the part onto the screen");

	// Again: the picture kept, not dimmed again; only the copy.
	unsigned short const kept = picture != nullptr ? PixelOf(picture, 2, 1) : 0;
	RectangleStruct const other{30, 20, 6, 4};
	CopyDimmedBackground(&other, dialog, 0);
	Check(Dialogs.Find(dialog)->CacheSurface == picture && CacheSurfaceCount == counted + 1, "again: the picture kept");
	Check(picture != nullptr && PixelOf(picture, 2, 1) == kept, "again: not dimmed again");
	Check(screen.Copies.size() == 2 && IsCopy(screen.Copies[1], other, picture, RectangleStruct{0, 0, 6, 4}),
		"again: the copy from the corner");
	FreeCacheSurface(dialog);
	Check(CacheSurfaceCount == counted, "freed");

	// From the parent's picture: from (30 - 10, 20 - 5) = (20, 15); weight
	// 0 still dims (inverse 0xFF).
	BSurface parentPicture(41, 31);
	Pattern(parentPicture, 0x9A);
	PixelOf(&parentPicture, 20, 15) = 0xFFFF;
	Enter(W19a::Handle(1))->CacheSurface = &parentPicture;
	Enter(W19a::Handle(2));
	screen.Copies.clear();
	CopyDimmedBackground(&part, W19a::Handle(2), 0x300);
	Surface * const childPicture = Dialogs.Find(W19a::Handle(2))->CacheSurface;
	Check(childPicture != nullptr && PixelOf(childPicture, 0, 0) == 0xF7DE, "parent: 0xFFFF at weight 0 is 0xF7DE");
	Check(childPicture != nullptr && DimmedFrom(childPicture, &parentPicture, 20, 15, 6, 4, 0xFF),
		"parent: its picture's 6 x 4 at (20, 15), dimmed");
	Check(BlendAlpha == 0 && BlendInverse == 0xFF, "parent: weights 0 and 0xFF");
	Check(screen.Copies.size() == 1 && IsCopy(screen.Copies[0], part, childPicture, RectangleStruct{3, 1, 2, 2}),
		"parent: the part onto the screen");
	FreeCacheSurface(W19a::Handle(2));
	Dialogs.Find(W19a::Handle(1))->CacheSurface = nullptr;

	// A parent in Dialogs without a picture: the primary screen at the
	// display corner (31, 22), 3 x 3 (client 2 x 2 plus one).
	if (Dialogs.Find(W19a::Handle(3)) == nullptr) {
		Enter(W19a::Handle(3));
	}
	Enter(W19a::Handle(4));
	screen.Copies.clear();
	RectangleStruct const small{31, 22, 3, 3};
	CopyDimmedBackground(&small, W19a::Handle(4), 0xFF);
	Surface * const smallPicture = Dialogs.Find(W19a::Handle(4))->CacheSurface;
	Check(smallPicture != nullptr && smallPicture->GetWidth() == 3 && smallPicture->GetHeight() == 3,
		"no parent picture: 3 x 3");
	// Weight 0xFF: inverse 0, every pixel black.
	bool black = smallPicture != nullptr;
	for (int y = 0; black && y < 3; ++y) {
		for (int x = 0; black && x < 3; ++x) {
			black = PixelOf(smallPicture, x, y) == 0;
		}
	}
	Check(black, "weight 0xFF: black");
	Check(screen.Copies.size() == 1 && IsCopy(screen.Copies[0], small, smallPicture, RectangleStruct{0, 0, 3, 3}),
		"no parent picture: onto the screen");
	FreeCacheSurface(W19a::Handle(4));

	// No primary screen either: nothing copied in (the new block's pixels,
	// whatever they are, dimmed), the picture kept and the copy onto the
	// screen still made.
	DSurface::Primary = nullptr;
	screen.Copies.clear();
	CopyDimmedBackground(&part, dialog, 0x10);
	Surface * const bare = Dialogs.Find(dialog)->CacheSurface;
	Check(bare != nullptr && bare->GetWidth() == 6 && BlendAlpha == 0x10 && BlendInverse == 0xEF,
		"no primary: made and dimmed");
	Check(screen.Copies.size() == 1 && IsCopy(screen.Copies[0], part, bare, RectangleStruct{3, 1, 2, 2}),
		"no primary: still onto the screen");
	FreeCacheSurface(dialog);

	// No screen: the picture made, nothing copied out (FIX
	// DimmedBackgroundNoScreen; the default build copies through null).
	DSurface::Primary = &primary;
	if constexpr (Fixes::Enabled) {
		DSurface::Alternate = nullptr;
		screen.Copies.clear();
		CopyDimmedBackground(&part, dialog, 0x40);
		Check(Dialogs.Find(dialog)->CacheSurface != nullptr && screen.Copies.empty(), "no screen: made, no copy");
		FreeCacheSurface(dialog);
	}

	// A parent not in Dialogs counts as one without a picture (FIX
	// DimmedBackgroundNoElement; the default build reads through null):
	// w2's parent w1 taken out.
	W19a::Clear(Dialogs);
	DSurface::Alternate = &screen;
	if constexpr (Fixes::Enabled) {
		Enter(W19a::Handle(2));
		CopyDimmedBackground(&part, W19a::Handle(2), 0x40);
		Surface * const orphan = Dialogs.Find(W19a::Handle(2))->CacheSurface;
		Check(orphan != nullptr && DimmedFrom(orphan, &primary, 30, 20, 6, 4, 0xBF), "parent not listed: the primary");
		FreeCacheSurface(W19a::Handle(2));
	}

	W19a::Clear(Dialogs);
	DSurface::Alternate = savedAlternate;
	DSurface::Primary = savedPrimary;
	if (failures == 0) {
		std::printf("w19a_dimmedcopy: all checks passed\n");
	}
	return failures == 0 ? 0 : 1;
}
