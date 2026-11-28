#pragma once

// Not game functions: two helpers the movie players (movie/binkplayer.cpp,
// movie/vqaplayer.cpp, movie/moviehandle.cpp) carry inline in the
// executable, written once here (defined in movie/binkplayer.cpp).

#include "core/basicstructures.h"

namespace MovieScreen {

// The window's client corner on the screen: GetClientRect then
// ClientToScreen on the rectangle's first two ints (platform/windowops.h).
// When GetClientRect fails (no window: never in the game) the executable
// reads whatever was on its stack; the body (src/movie/binkplayer.cpp,
// the lower range's file) starts the rectangle at zero, giving (0, 0): a
// FIX owed there (WindowCornerNoClient).
Point2D WindowCorner();

// The `width` x `height` at (x, y), clipped to `bounds`, or the empty
// rectangle when the bounds or the rectangle are empty or nothing of it is
// left (the clip the players carry inline: the left and top edges first,
// each followed by a check that something is left, then the right and
// bottom edges).
RectangleStruct ClipArea(RectangleStruct const & bounds, int x, int y, int width, int height);

} // namespace MovieScreen
