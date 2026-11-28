#pragma once

// The credits screen (wave 24a, foundation): Show_Who_Was_Responsible
// (0x4C3E30), the end of the campaign's last mission (Do_Win) and the
// extras menu's credits button. Its lines are EgoClass objects
// (ego/egoclass.h).

// (?) The credits. Named after the Tiberian Sun function (the executable's
// own source file is Egos.CPP). DSurface::Temp becomes the alternate
// surface; then CREDITSMD.TXT (a CCFileClass; nothing more without it):
// read whole into a block of its size plus one, GadgetClass's colour
// scheme name set to "Green", a space printed on Temp (Fancy_Text_Print_Wide
// in "LightGold" with one shade, style 0x148, at (0, 0) of Temp's
// rectangle), and the text cut into phrases. A tab moves the column to the
// next multiple of 8, a space one on, a carriage return starts the next
// line (16 pixels lower; the first at the hidden surface's height plus 2),
// a line feed does nothing. Any other byte starts a phrase, which ends at
// a tab, line feed, carriage return or the second of two spaces; a space
// before that end is cut off too. A phrase that reaches the end of the text
// is dropped (quirk kept: the text's last line counts only with a line end
// after it, and the scan starts again at the phrase's next byte). Each
// phrase becomes an EgoClass line at X 0, the line's Y, with the flags
// 0x148 at columns 4 to 7, 0x248 past column 8, else 0x48, plus 0x80 at
// columns 4 to 7 when the line is at least two below the previous phrase's
// and 0x20 otherwise; its text the phrase's bytes widened, each {LABEL} the
// string table's text of the label with its spaces and tabs left out:
// "{Missing Label}" for an empty one and "{Bad Label}" for one of 32 or more
// bytes (both quirks kept: the closing brace is then copied as text too).
// The column moves on by the phrase's length with its end; a phrase that
// ended at a carriage return starts the next line, one that ended at a tab
// moves the column on to the next multiple of 8 (quirk kept: when a space
// was cut off before the end, the end byte is read again: a line advances
// twice, a second space counts one more column). Then the theme is
// stopped, the hidden surface cleared and shown, the canvas (EgoClass::
// Canvas) made the window's size and given the hidden surface's picture,
// the keyboard flushed, a score volume of 0 (or NaN) raised to 0.4 for the
// credits, Temp set to the hidden surface, the theme "CREDITS" queued and
// the mouse hidden.
//
// While lines are left, frame after frame: when the screen asks for a
// redraw (MSEngine::RedrawPending, cleared) the primary surface and the
// canvas are cleared (not in a window) and the mouse shown and hidden
// again; every line moves up 2 pixels, from the last, until one is above
// -20 (that one is deleted and the frame's moving stops: quirk kept); the
// canvas's top and bottom bands of 0x22 rows are filled with 0; each line
// draws itself (EgoClass::Render, forced in a redraw frame) from the last;
// the top and bottom 32 rows of the locked canvas are darkened towards
// the edges (a row's channels times 0 .. 247 / 256); with the game window
// focused the canvas goes to the primary surface: all of it in a redraw
// frame, otherwise its two bands, and the primary surface's own middle
// moves up 2 pixels. Then the idle work (Game::CallBack) and a wait until
// the frame's time (EgoClass::FrameDelay ticks per frame on the tick
// stopwatch since the start) or a key; Escape ends the frames. The scroll's
// frames are counted, the count restarting after its 201st frame (16 times
// at most). Unless that count is past 187, frames of nothing but the idle
// work and the wait (ended by a key, which is left queued) follow, counting
// on from it (a count of 48 to 149 jumps to 150) until it passes 187. Last
// the hidden surface cleared and shown, the mouse shown, the colour scheme
// name "Blue", the theme stopped, the score volume set back, the canvas
// deleted (its pointer kept), the text block freed and every line deleted,
// the vector cleared.
void Show_Who_Was_Responsible();
