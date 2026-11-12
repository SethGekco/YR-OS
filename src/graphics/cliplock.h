#pragma once

#include "runtime/structures.h"

class Surface;

namespace Drawing {

// (?) The clip and the locks of a blit (named by behavior; a __fastcall
// free function in the original: `dest` in ECX, `destClip` in EDX). The
// three outputs are cleared first. With every rectangle non-empty (the
// two rectangles and the two clips, width and height above 0) and
// something left to copy after Drawing::BlitClip (`destRect` within
// `destClip`'s size, `sourceRect` within `sourceBounds`' size, both
// moved alike), `overlap` is set when `source` is `dest` and the two
// rectangles meet with the source's top row above the destination's (or
// on the same row and to its left); then `dest` is locked (slot 23) at
// `destClip`'s corner plus `destRect`'s into `destPixels`, and `source`
// at `sourceBounds`' corner plus `sourceRect`'s into `sourcePixels`.
// False when nothing is left or a lock gives null (the destination is
// unlocked again, slot 24, when the source's lock fails); true with both
// locked. Drawing::BitBlitClip asks it first.
bool ClipAndLock(Surface * dest, RectangleStruct const * destClip, RectangleStruct * destRect, Surface * source,
	RectangleStruct const * sourceBounds, RectangleStruct * sourceRect, bool * overlap, void ** destPixels,
	void ** sourcePixels);

} // namespace Drawing
