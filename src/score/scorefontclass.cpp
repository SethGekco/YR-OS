#include "score/scorefontclass.h"

#include "audio/audiocontroller.h"
#include "drawing/shapedraw.h"
#include "file/ccfileclass.h"
#include "graphics/shpstruct.h"
#include "graphics/surface.h"
#include "mix/mixfileclass.h"
#include "runtime/fixes.h"

#include <new>

int ScoreFontClass::InstanceCount = 0;                        // 0xB0558C
ScoreFontClass::Sound ScoreFontClass::Sounds[3] = {};         // 0xB05590

namespace {

// CharToOemBuffA (the import at 0x7E14FC) on one byte; see the class
// comment: the byte is returned as it is.
char OemOf(char character)
{
	return character;
}

// The glyph number of an OEM byte, as the slots compute it: the byte taken
// signed (movsbl) less '!', the numbers from 0xD8 on cut to 0xD8 (the
// executable tests for 0 first and leaves it as it is). Quirk kept: the
// negative numbers (the control characters, the bytes from 0x80 on) are
// not corrected.
int GlyphOf(char oem)
{
	int const glyph = static_cast<signed char>(oem) - 0x21;
	return glyph >= 0xD8 ? 0xD8 : glyph;
}

// The bounds of frame `frame` of `shape` (SHPStruct::GetFrameBounds,
// 0x69E7E0). A font without a shape (the default constructor leaves it
// null) faults here in the executable.
RectangleStruct BoundsOf(SHPStruct * shape, int frame)
{
	RectangleStruct bounds{0, 0, 0, 0};
	if constexpr (Fixes::Enabled) {
		// FIX score-font-no-shape: the executable reads the frame through
		// the null shape of a default font; this gives frames of no size.
		if (shape == nullptr) {
			return bounds;
		}
	}
	shape->GetFrameBounds(&bounds, frame);
	return bounds;
}

// One glyph as Print and DrawChar draw it: frame 3n + `frameOffset` of the
// shape at (`x` less the measuring frame's left edge, `y`), through the
// font's palette within the surface's rectangle (slot 30), flag 0x400,
// full brightness, nothing else (CC_Draw_Shape, 0x4AED70).
void DrawGlyph(ScoreFontClass const & font, Surface * surface, int glyph, int x, int y, int frameOffset)
{
	RectangleStruct const measure = BoundsOf(font.Shape, glyph * 3 + 2);
	Point2D const where{x - measure.X, y};
	RectangleStruct bounds;
	surface->GetRect(&bounds);
	CC_Draw_Shape(surface, font.Convert, font.Shape, glyph * 3 + frameOffset, &where, &bounds, 0x400, nullptr, 0, 0,
		1000, 0, nullptr, 0, 0, 0);
}

} // namespace

// gamemd 0x690580 ScoreFontClass::ScoreFontClass() (?)
ScoreFontClass::ScoreFontClass()
{
	Load_Sounds(); // 0x690640
	++InstanceCount;
}

// gamemd 0x6905B0 ScoreFontClass::ScoreFontClass(int, int, SHPStruct *, ConvertClass *) (?)
ScoreFontClass::ScoreFontClass(int width, int height, SHPStruct * shape, ConvertClass * convert)
	: Width(width), Height(height), Shape(shape), Convert(convert)
{
	Load_Sounds(); // 0x690640
	++InstanceCount;
}

// gamemd 0x6905F0 ScoreFontClass::~ScoreFontClass() (?)
// gamemd 0x691040 ScoreFontClass::~ScoreFontClass() (deleting)
ScoreFontClass::~ScoreFontClass()
{
	if (Shape != nullptr && ShapeAllocated) {
		::operator delete(Shape); // 0x7C8B3D
		Shape = nullptr;
		ShapeAllocated = false;
	}
	--InstanceCount;
	if (InstanceCount == 0) {
		// The data are not freed (quirk kept, see the header).
		for (Sound & sound : Sounds) {
			sound.Data = nullptr;
			sound.Read = false;
		}
	}
}

// gamemd 0x690A10 ScoreFullFontClass::ScoreFullFontClass(ConvertClass *) (?)
ScoreFullFontClass::ScoreFullFontClass(ConvertClass * convert)
{
	ShapeAllocated = false; // +0x10
	Shape = static_cast<SHPStruct *>(MixFileClass::Retrieve("FULLFNT3.SHP", false)); // 0x5B40B0; 0x830664
	if (Shape == nullptr) {
		CCFileClass file("FULLFNT3.SHP"); // 0x4739F0
		Shape = static_cast<SHPStruct *>(file.ReadWholeFile()); // 0x4A3890
		ShapeAllocated = true;
		file.CCFileClass::Close(); // 0x473CE0
		// (A debug print, "ScoreScreen: Loaded FULLFNT3.SHP", compiled out.)
	}
	Width = 11;          // +0x04
	Convert = convert;   // +0x14
	Height = 21;         // +0x08
}

// gamemd 0x690AE0 ScoreBigFontClass::ScoreBigFontClass(ConvertClass *) (?)
ScoreBigFontClass::ScoreBigFontClass(ConvertClass * convert)
{
	ShapeAllocated = false;
	Shape = static_cast<SHPStruct *>(MixFileClass::Retrieve("BIGFONT.SHP", false)); // 0x83E6DC
	if (Shape == nullptr) {
		CCFileClass file("BIGFONT.SHP");
		Shape = static_cast<SHPStruct *>(file.ReadWholeFile());
		ShapeAllocated = true;
		file.CCFileClass::Close();
	}
	Width = 20;
	Convert = convert;
	Height = 35;
}

// gamemd 0x6910A0 ScoreFullFontClass::~ScoreFullFontClass() (deleting)
ScoreFullFontClass::~ScoreFullFontClass() = default;

// gamemd 0x691100 ScoreBigFontClass::~ScoreBigFontClass() (deleting)
ScoreBigFontClass::~ScoreBigFontClass() = default;

// gamemd 0x690640 ScoreFontClass::Load_Sounds() (?)
void ScoreFontClass::Load_Sounds()
{
	if (!Audio::HasDevice()) { // 0x407000
		return;
	}
	static char const * const names[3] = {"TEXT1.AUD", "TEXT2.AUD", "TEXT3.AUD"}; // 0x83E640, 0x83E614, 0x83E5E8
	CCFileClass file; // 0x473A80
	for (int i = 0; i < 3; ++i) {
		Sounds[i].Data = MixFileClass::Retrieve(names[i], false); // 0x5B40B0
		if (Sounds[i].Data == nullptr) {
			file.SetFileName(names[i]);       // slot 2
			file.Open(FileAccessMode::Read);  // slot 7
			Sounds[i].Data = file.ReadWholeFile(); // 0x4A3890
			Sounds[i].Read = true;
			file.CCFileClass::Close(); // 0x473CE0
			// (A debug print, 0x4068E0, "ScoreScreen: Loaded TEXTn.AUD",
			// compiled out.)
		}
	}
}

// gamemd 0x6907E0 ScoreFontClass::GetCharWidth(wchar_t) (?)
int ScoreFontClass::GetCharWidth(WideChar character)
{
	if (character == u' ') {
		return 8;
	}
	char const oem = OemOf(static_cast<char>(character & 0xFF)); // 0x7E14FC
	return BoundsOf(Shape, GlyphOf(oem) * 3 + 2).Width;
}

// gamemd 0x6907A0 ScoreFontClass::GetTextWidth(wchar_t const *) (?)
int ScoreFontClass::GetTextWidth(WideChar const * text)
{
	int width = 0;
	for (; *text != 0; ++text) {
		width += GetCharWidth(*text) + 1; // slot 1
	}
	return width;
}

// gamemd 0x690910 ScoreFontClass::Print(Surface *, wchar_t const *, int, int, int) (?)
void ScoreFontClass::Print(Surface * surface, WideChar const * text, int x, int y, int frameOffset)
{
	for (; *text != 0; ++text) {
		if (*text != u' ') {
			// (The executable converts the character in the stack slot of
			// `surface`, whose value it holds in a register already.)
			char const oem = OemOf(static_cast<char>(*text & 0xFF)); // 0x7E14FC
			DrawGlyph(*this, surface, GlyphOf(oem), x, y, frameOffset);
		}
		x += GetCharWidth(*text) + 1; // slot 1
	}
}

// gamemd 0x690850 ScoreFontClass::DrawChar(Surface *, char, int, int, int, int) (?)
void ScoreFontClass::DrawChar(Surface * surface, char character, int x, int y, int frameOffset, int unused)
{
	(void)unused;
	char const oem = OemOf(character); // 0x7E14FC, in place
	if (oem == ' ') {
		return;
	}
	DrawGlyph(*this, surface, GlyphOf(oem), x, y, frameOffset);
}
