#pragma once

// Library Performance, the renderer and the processor cores (YR OS's own
// plugin; performance.h has the speeds). RA2MD.INI [Performance]:
// - Renderer= (DirectDraw): OpenGL puts the game's screen on the display
//   with the graphics card instead of DirectDraw. The game draws as it
//   always has, into 16-bit surfaces, which this plugin keeps in memory (a
//   stand-in DirectDraw object); a thread of its own uploads the screen to
//   the card each time it changes and the card draws it, scaled to the
//   window keeping its shape. A full-screen game sets the display to its
//   size as DirectDraw does (and back at the end); if the display refuses,
//   the picture is scaled to the display instead. A windowed game (-WIN)
//   and an 8-bit one keep DirectDraw. The OpenGL renderer works on Windows
//   (and under Wine); elsewhere the stand-in only keeps the surfaces.
// - VSync= (yes): the card waits for the display's refresh to show a
//   picture.
// - Threads= (0: one less than the processor's cores, at most 16; 1: no
//   helpers): the threads that share the stand-in's large copies and fills
//   row by row. Only pixels are shared out: the game's own ticks stay on
//   one thread, so every machine plays the same game.
// - LaserGlow= (0): with the OpenGL renderer, a glow the card draws around
//   the game's laser beams, 1 (faint) to 100 (strong), in each beam's
//   inner colour and as bright as the beam is (a fading beam's glow fades
//   with it), within the battlefield. The beams are still the game's own
//   (the same lines, behind the same buildings); only the glow is added,
//   over everything on the battlefield. 0: none. PreloadArchives= is
//   performanceram.h's; Effects= (the card's picture effects, built in or
//   a modder's own shaders) is performanceeffects.h's.

#include "runtime/structures.h"

#include <vector>

class INIClass;
class Surface;

namespace Platform {
class IDirectDraw;
} // namespace Platform

namespace Library {
namespace Performance {

// The settings above, read in WinMain after RA2MD.INI (before the video
// mode is set); with the plugin chosen and Renderer=OpenGL the stand-in's
// DirectDraw is put in place of the platform's.
void Video_Settings(INIClass & ini);

// Whether the stand-in DirectDraw (the OpenGL renderer) is in place.
bool Gpu_Renderer();

// A new stand-in DirectDraw object: 16-bit (5-6-5) surfaces in memory,
// copies (stretched when the sizes differ) and colour fills; its primary
// surface is the one the renderer shows. For the tests too.
Platform::IDirectDraw * Make_Soft_DirectDraw(int width, int height);

// The helper threads Threads= asks for (0 when there are none).
int Helpers();

// `work` run on rows 0 to `rows` - 1, shared among the helpers and the
// calling thread when there are helpers and the rows are many enough
// (`first` to `last` - 1 each); on the calling thread alone otherwise.
void Parallel_Rows(int rows, void (*work)(int first, int last, void * context), void * context);

// The renderer's thread stopped, the display mode put back and the helpers
// let go (Library::Clear, the end of the game).
void Gpu_Shutdown();

// Whether beams get a glow (LaserGlow= and the OpenGL renderer).
bool Laser_Glow_On();

// A frame's beams start on `surface` (LaserDrawClass::DrawAll): the glow
// lines recorded for it before are forgotten.
void Laser_Frame(Surface * surface);

// A beam's line from `start` to `end` (pixels of `surface`) in `color` at
// `intensity` (1 full): its glow is shown once `surface` is copied to the
// screen.
void Laser_Glow(Surface * surface, Point2D const & start, Point2D const & end, ColorStruct const & color,
	float intensity);

// `fromRect` of `from` copied to `toRect` of the screen
// (DisplayClass::UpdatePrimarySurface; the stand-in's own copies come
// here too): the frame's glow lines go with the picture.
void Laser_Shown(Surface * from, RectangleStruct const & fromRect, RectangleStruct const & toRect);

// The glow lines the screen shows now (for the tests): each is x0, y0, x1,
// y1 in screen pixels and red, green, blue and strength from 0 to 1. None
// once a copy or fill from elsewhere covers the battlefield's part of the
// screen, or the battlefield has not been copied there for a second.
struct Glow_Line
{
	float X0;
	float Y0;
	float X1;
	float Y1;
	float R;
	float G;
	float B;
	float A;
};
std::vector<Glow_Line> Shown_Glow();

} // namespace Performance
} // namespace Library
