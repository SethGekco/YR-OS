#pragma once

// Library Performance: the OpenGL renderer's picture effects (YR OS's own
// plugin; performancegpu.h has the renderer). RA2MD.INI [Performance]:
// - Effects= (none): graphics-card effects run on the game's picture each
//   time it is shown, in the order written, separated by commas. Each is a
//   built-in effect's name or the name of a shader of your own,
//   Shaders\<name>.glsl in the game's folder, optionally followed by
//   `:strength`, 0 to 100 (50 when not given). At most 8. For example
//   `Effects=Vibrance:40, Sharpen:30, MyGrade`.
// They need the OpenGL renderer (Renderer=OpenGL), OpenGL 2.0 and
// framebuffer objects, which every graphics card of the last fifteen
// years has. The game's own drawing does not change: the effects work on
// the finished picture, at its own size; the last one draws it on the
// window. Each start with Effects= set writes openyr-effects.log in the
// game's folder: the graphics card's OpenGL, what ran, and why an effect
// did not (a bad name, a missing file, the compiler's message for a
// shader of your own; its line numbers are the file's).
//
// A shader of your own is the body of a GLSL 1.10 fragment shader: a
// `void main()` that sets gl_FragColor. Before it come:
//   uniform sampler2D Picture;  // the picture so far
//   uniform vec2 PictureSize;   // its size in game pixels (1024 x 768 ...)
//   uniform vec2 TextureSize;   // Picture's own size (a power of two)
//   uniform vec2 OutputSize;    // the pixels this pass makes
//   uniform float Strength;     // the effect's strength, 0.0 to 1.0
//   uniform float Time;         // seconds since the renderer started
//   varying vec2 Coord;         // this pixel's place in Picture
//   vec3 Pixel(vec2 offset);    // the picture's colour `offset` game
//                               // pixels from here (y down), held to the
//                               // picture's edges
// (Effect_Prelude below.) Coord counts down from the picture's top row
// in every pass, so Pixel(vec2(0.0, 1.0)) is the pixel below.

#include <string>
#include <vector>

namespace Library {
namespace Performance {

// The most effects Effects= takes.
constexpr int MaxEffects = 8;

// One effect asked for: its name, its strength (0 to 100) and its shader
// body (the built-in one, or the file's text once read; empty until then).
struct Effect_Request
{
	std::string Name;
	int Strength = 50;
	bool BuiltIn = false;
	std::string Body;
};

// Effects= read: names in order, each with its strength; a name that is
// not a built-in effect is a file's (Shaders\<name>.glsl). A name may hold
// only letters, digits, '_' and '-'; another, an empty one or one past the
// eighth is left out, with a line saying so in `problems`.
std::vector<Effect_Request> Parse_Effects(char const * text, std::vector<std::string> * problems);

// The built-in effects' names, and a built-in effect's shader body
// (null for a name that is none; any case).
std::vector<char const *> Built_In_Effects();
char const * Built_In_Effect(char const * name);

// What comes before every shader body (above), the whole fragment shader
// for a body (the renderer hands the two to OpenGL as two strings, so a
// message's line numbers in string 1 are the body's), and the vertex
// shader every pass uses.
char const * Effect_Prelude();
std::string Fragment_Source(std::string const & body);
char const * Vertex_Source();

// A compiler's message with its places in the body: the renderer gives
// the prelude and the body as source strings 0 and 1, but some drivers
// (Mesa) count lines through both as string 0. A message line that starts
// (after "ERROR: " or "WARNING: ") with string 0 and a line past the
// prelude's, as "0:19(35):" or "0(19) :", is given string 1 and the
// body's own line ("1:4(35):"); any other is left as it is.
std::string Body_Line_Numbers(std::string const & message);

// Shaders\<name>.glsl, relative to the game's folder.
std::string Effect_File(std::string const & name);

} // namespace Performance
} // namespace Library
