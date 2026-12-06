#include "cell/cellclass.h"

#include "graphics/abuffer.h"
#include "graphics/shpstruct.h"
#include "graphics/surface.h"
#include "house/houseclass.h"
#include "mix/mixfileclass.h"
#include "runtime/fixes.h"
#include "scenario/scenarioclass.h"
#include "tactical/tacticalclass.h"

#include <algorithm>
#include <cstdint>

SHPStruct * CellClass::ShroudShape = nullptr;    // 0x89E794
SHPStruct * CellClass::ShroudFogShape = nullptr; // 0x89E790
bool CellClass::ShroudShapesFetched = false;     // 0x89E7C5
SHPStruct * CellClass::FogShape = nullptr;       // 0x89E760
bool CellClass::FogShapeFetched = false;         // 0x89E7C6

namespace {

// The part of a frame both blitters draw, as each works it out inline:
// view pixels Left .. EndX by Top .. EndY, the frame's first SkipRows rows
// and SkipColumns columns left out, and the words to step over at the end
// of each row in the frame (SourceSkip) and in the alpha buffer
// (TargetSkip).
struct AlphaWindow
{
	int Left;
	int Top;
	int EndX;
	int EndY;
	int SkipColumns;
	int SkipRows;
	int SourceSkip;
	int TargetSkip;
};

// False when the frame (its rectangle `frame` placed at `point`) lies
// wholly outside `clip`: its bottom not below the clip's top, its top not
// above the clip's bottom, and the same across.
bool ClipFrame(Point2D const & point, RectangleStruct const & clip, RectangleStruct const & frame, AlphaWindow & window)
{
	int const bottom = point.Y + frame.Y + frame.Height;
	if (bottom < clip.Y + 1) {
		return false;
	}
	int const clipBottom = clip.Y + clip.Height;
	if (point.Y >= clipBottom) {
		return false;
	}
	int const right = point.X + frame.X + frame.Width;
	if (right < clip.X + 1) {
		return false;
	}
	int const clipRight = clip.X + clip.Width;
	if (point.X >= clipRight) {
		return false;
	}
	window.Top = std::max(clip.Y, point.Y + frame.Y);
	window.SkipRows = window.Top - point.Y - frame.Y;
	window.EndY = std::min(clipBottom, bottom);
	window.Left = std::max(clip.X, point.X + frame.X);
	window.SkipColumns = window.Left - point.X - frame.X;
	window.EndX = std::min(clipRight, right);
	window.SourceSkip = frame.Width - (window.EndX - window.Left);
	window.TargetSkip = ABuffer::Instance->Width - (window.EndX - window.Left);
	return true;
}

// Whether the last word the rows reach (plus two) lies below the ring's
// tail, so that the rows need no wrapping: the address of `target` plus
// (EndX - Left) + Width * rows + 2 words, compared unsigned.
bool EndsBeforeTail(unsigned short const * target, AlphaWindow const & window)
{
	ABuffer const & alpha = *ABuffer::Instance;
	std::intptr_t const words = static_cast<std::intptr_t>(window.EndX - window.Left)
		+ static_cast<std::intptr_t>(alpha.Width) * (window.EndY - window.Top) + 2;
	std::uintptr_t const end = reinterpret_cast<std::uintptr_t>(target) + static_cast<std::uintptr_t>(words * 2);
	return end < reinterpret_cast<std::uintptr_t>(alpha.BufferTail);
}

// The fog's darkening of one word (see BlitFog).
unsigned short Darken(unsigned short word, unsigned char pixel)
{
	if (word == 0x7F) {
		return pixel;
	}
	int const sum = static_cast<int>(word) + pixel - 0x7F;
	return sum <= 0 ? 0 : static_cast<unsigned short>(sum);
}

} // namespace

// gamemd 0x47EFE0 CellClass::BlitShroud(Point2D const &, RectangleStruct const &, int) (?)
void CellClass::BlitShroud(Point2D const & point, RectangleStruct const & clip, int frame)
{
	if (!ShroudShapesFetched) {
		ShroudShapesFetched = true;
		ShroudShape = static_cast<SHPStruct *>(MixFileClass::Retrieve("SHROUD.SHP", false)); // 0x81CE18
		ShroudFogShape = static_cast<SHPStruct *>(MixFileClass::Retrieve("FOG.SHP", false)); // 0x81CE10
	}
	bool const fogOfWar = (ScenarioClass::Instance->SpecialFlags & static_cast<unsigned>(ScenarioFlag::FogOfWar)) != 0;
	SHPStruct * const shape = fogOfWar ? ShroudFogShape : ShroudShape;
	if constexpr (Fixes::Enabled) {
		// FIX ShroudNoPicture: the executable asks the null picture for
		// its frame (a fault); this draws nothing.
		if (shape == nullptr) {
			return;
		}
	}
	RectangleStruct bounds;
	shape->GetFrameBounds(&bounds, frame);
	AlphaWindow window;
	if (!ClipFrame(point, clip, bounds, window)) {
		return;
	}
	unsigned char const * const pixels = shape->GetPixels(frame);
	ABuffer & alpha = *ABuffer::Instance; // 0x87E8A4
	auto * target = static_cast<unsigned short *>(alpha.GetBuffer(window.Left, window.Top - DSurface::ViewBounds.Y)); // 0x886FA4
	if constexpr (Fixes::Enabled) {
		// FIX ShroudNoPixels: the executable reads a frame without
		// pixels at the null pointer (a fault); this draws nothing.
		if (pixels == nullptr) {
			return;
		}
	}
	unsigned char const * source = pixels + window.SkipRows * bounds.Width + window.SkipColumns;
	int const columns = window.EndX - window.Left;
	if (EndsBeforeTail(target, window)) {
		// No wrapping; both loops test their counts at the end (dec; jg),
		// so a clip that leaves no rows or columns still writes one.
		int rows = window.EndY - window.Top;
		do {
			int count = columns;
			do {
				unsigned char const pixel = *source++;
				if (pixel != 0xFE) { // the dword at 0x7E4EB8
					*target = pixel;
				}
				++target;
			} while (--count > 0);
			source += window.SourceSkip;
			target += window.TargetSkip;
		} while (--rows > 0);
		return;
	}
	if (window.Top >= window.EndY) {
		return;
	}
	for (int rows = window.EndY - window.Top; rows != 0; --rows) {
		if (window.Left < window.EndX) {
			for (int count = columns; count != 0; --count) {
				unsigned char const pixel = *source++;
				if (pixel != 0xFE) {
					*target = pixel;
				}
				target = alpha.AdjustPointer(target + 1); // +0x1C, +0x20
			}
		}
		target = alpha.AdjustPointer(target + window.TargetSkip);
		source += window.SourceSkip;
	}
}

// gamemd 0x47F250 CellClass::BlitFog(Point2D const &, RectangleStruct const &, int) (?)
void CellClass::BlitFog(Point2D const & point, RectangleStruct const & clip, int frame)
{
	if (!FogShapeFetched) {
		FogShapeFetched = true;
		FogShape = static_cast<SHPStruct *>(MixFileClass::Retrieve("FOG.SHP", false)); // 0x81CE10
	}
	if constexpr (Fixes::Enabled) {
		// FIX FogNoPicture: the executable asks the null picture for its
		// frame (a fault); this draws nothing.
		if (FogShape == nullptr) {
			return;
		}
	}
	RectangleStruct bounds;
	FogShape->GetFrameBounds(&bounds, frame);
	AlphaWindow window;
	if (!ClipFrame(point, clip, bounds, window)) {
		return;
	}
	unsigned char const * const pixels = FogShape->GetPixels(frame);
	ABuffer & alpha = *ABuffer::Instance; // 0x87E8A4
	auto * target = static_cast<unsigned short *>(alpha.GetBuffer(window.Left, window.Top - DSurface::ViewBounds.Y)); // 0x886FA4
	if constexpr (Fixes::Enabled) {
		// FIX FogNoPixels: the executable reads a frame without pixels
		// at the null pointer (a fault); this draws nothing.
		if (pixels == nullptr) {
			return;
		}
	}
	unsigned char const * source = pixels + window.SkipRows * bounds.Width + window.SkipColumns;
	bool const straight = EndsBeforeTail(target, window);
	if (window.Top >= window.EndY) {
		return;
	}
	for (int rows = window.EndY - window.Top; rows != 0; --rows) {
		if (window.Left < window.EndX) {
			for (int count = window.EndX - window.Left; count != 0; --count) {
				unsigned char const pixel = *source++;
				if (pixel <= 0x7F) {
					*target = Darken(*target, pixel);
				}
				++target;
				if (!straight) {
					target = alpha.AdjustPointer(target);
				}
			}
		}
		source += window.SourceSkip;
		target += window.TargetSkip;
		if (!straight) {
			target = alpha.AdjustPointer(target);
		}
	}
}

// gamemd 0x4801F0 CellClass::DrawShroudAndFog(Point2D const &, RectangleStruct const &) (?)
void CellClass::DrawShroudAndFog(Point2D const & point, RectangleStruct const & clip)
{
	// The pictures -2 (covered) and -1 (clear) become frames 15 and 0.
	auto const frameOf = [](char picture) {
		int const value = picture;
		return value == -2 ? 15 : (value == -1 ? 0 : value);
	};
	Visibility = TacticalClass::Instance->GetOcclusion(MapCoords, false); // 0x887324; +0x120
	BlitShroud(point, clip, frameOf(Visibility));
	Foggedness = TacticalClass::Instance->GetOcclusion(MapCoords, true); // +0x121
	if ((ScenarioClass::Instance->SpecialFlags & static_cast<unsigned>(ScenarioFlag::FogOfWar)) != 0
		&& !HouseClass::CurrentPlayer->Defeated) { // 0xA83D4C; +0x1F5
		BlitFog(point, clip, frameOf(Foggedness));
	}
}
