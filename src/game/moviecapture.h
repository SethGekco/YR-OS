#pragma once

// The game's movie capture (w26a10, middle range): the screen's frames
// kept in memory and written out as numbered PCX pictures.

class BSurface;

namespace Game {

// (?) Whether frames are being captured (0xA8ED61): Capture_Movie_Frame
// works only while it is set, and clears it once the frames are written
// (or the frame list cannot be had). Nothing converted sets it. Named by
// behavior.
extern bool MovieCapture; // 0xA8ED61

// (?) The captured frames (0xABCE0C): a list of RulesClass::MovieTime *
// 900 surfaces made on the first capture, each one made when its frame is
// first taken and kept for the next movie. Named by behavior.
extern BSurface ** MovieFrames; // 0xABCE0C

// (?) The next frame's number (0xABCE10). Named by behavior.
extern int MovieFrameIndex; // 0xABCE10

// (?) One frame of the movie taken (0x55CC20; no caller in the
// executable reaches it). Nothing while MovieCapture is clear. The frame
// count, Ftol(MovieTime * 900.0) of the rules, is a local static taken on
// the first capture; the list of that many is made (zeroed) when there is
// none (MovieCapture cleared when that fails, the capture going on). The
// game window's client area turned to the screen (Get_Client_Rect, its
// answer not checked; nothing more when either Client_To_Screen of its
// two corners fails) is the frame's rectangle: the corner and the
// client's right and bottom as its size, moved in by the map's shake (a
// positive shake moves the side in, a negative one shortens it). While
// frames are left, the frame's surface (a BSurface of the rectangle's
// size, two bytes a pixel) is made when it has none and the rectangle of
// DSurface::Primary copied into it (CopyFromPart, slot 2), and the number
// goes on. Once all are taken: MovieCapture cleared, every frame taken
// copied into a DSurface of this frame's size (in system memory) and
// written as "cap%04d.pcx" with its number (Write_PCX_File, the temperate
// palette), the number back to 0. Named by behavior.
void Capture_Movie_Frame();

} // namespace Game
