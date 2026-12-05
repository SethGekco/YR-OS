// Wave 26 (w26a12): the main menu's shell functions no caller reaches:
// MSVQAnim's second constructor, MSPrintAnim's constructor and its
// helpers, MSFont::GetTextRect, MSTypingAnim::Draw, MapSelect::Page_Text,
// MapStage's choice lookups and MSEngine's Blit_Rect and Play_Sfx.
//
// Expected values by hand from the disassembly. The font is a recorder
// (MSFont::InstanceCount held at 1 so that no shape is loaded) whose
// characters are 10 pixels wide ('W' 15), Width 4, Height 12. The movie is
// a real one (tests/w16m_vqafixture.h) played through the converted VQA
// player; MAPSELMD.INI and the movie are written in this test's own
// directory w26a12_shell.d.
// VERIFIES 0x5CCA20
// VERIFIES 0x5CD570
// VERIFIES 0x5CD690
// VERIFIES 0x5CDB90
// VERIFIES 0x5CE2E0
// VERIFIES 0x5CE330
// VERIFIES 0x5CE3A0
// VERIFIES 0x5D0190
// VERIFIES 0x5D0240
// VERIFIES 0x5D2350
// VERIFIES 0x5D2650
// VERIFIES 0x5D30C0
#include "audio/audiocontroller.h"
#include "game/gameoptionsclass.h"
#include "graphics/surface.h"
#include "movie/movie.h"
#include "movie/vqaclass.h"
#include "movie/vqaplayer.h"
#include "runtime/fixes.h"
#include "runtime/wstring.h"
#include "shell/mapselect.h"
#include "shell/msanim.h"
#include "shell/msengine.h"
#include "shell/msfont.h"
#include "ui/wwmouseclass.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <sys/stat.h>
#include <unistd.h>
#include <vector>

#include "w16m_vqafixture.h"

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

bool Same(RectangleStruct const & r, int x, int y, int w, int h)
{
	return r.X == x && r.Y == y && r.Width == w && r.Height == h;
}

struct Copy
{
	RectangleStruct To;
	Surface * Source;
	RectangleStruct From;
	bool A;
	bool B;
};

struct RecSurface : Surface
{
	RecSurface(int width, int height)
		: Surface(width, height), Pixels(static_cast<std::size_t>(width) * height * 2)
	{}
	void * Lock(int, int) override { return Pixels.data(); }
	bool Unlock() override { return true; }
	int GetBytesPerPixel() const override { return 2; }
	int GetPitch() const override { return Width * 2; }
	int GetHeight() const override { return High != 0 ? High : Height; }
	bool CopyFromPart(RectangleStruct const * toRect, Surface * source, RectangleStruct const * fromRect, bool a,
		bool b) override
	{
		Copies.push_back(Copy{*toRect, source, *fromRect, a, b});
		return true;
	}
	std::vector<unsigned char> Pixels;
	std::vector<Copy> Copies;
	int High = 0;
};

struct TypeFont : MSFont
{
	TypeFont() : MSFont(false)
	{
		Width = 4;
		Height = 12;
	}
	int GetCharWidth(WideChar character) override { return character == u'W' ? 15 : 10; }
	void DrawChar(Surface * surface, char character, int x, int y, int frameOffset, int unused) override
	{
		Drawn.push_back(Glyph{surface, character, x, y, frameOffset, unused});
	}
	struct Glyph
	{
		Surface * On;
		char Character;
		int X, Y, Frame, Unused;
	};
	std::vector<Glyph> Drawn;
};

bool GlyphIs(TypeFont const & font, std::size_t i, char character, int x, int y)
{
	return i < font.Drawn.size() && font.Drawn[i].Character == character && font.Drawn[i].X == x
		&& font.Drawn[i].Y == y && font.Drawn[i].Frame == 2 && font.Drawn[i].Unused == 1;
}

void TestTextRect(TypeFont & font)
{
	RectangleStruct rect{9, 9, 9, 9};
	Check("text rect: null", font.GetTextRect(nullptr, &rect) == &rect && Same(rect, 0, 0, 0, 0));
	rect = RectangleStruct{9, 9, 9, 9};
	Check("text rect: empty", font.GetTextRect(u"", &rect) == &rect && Same(rect, 0, 0, 0, 0));
	// "AB" 20, "WWW" 45: 45 + Width 4; two lines.
	Check("text rect: two lines", font.GetTextRect(u"AB\nWWW", &rect) == &rect && Same(rect, 0, 0, 49, 24));
	// A closing line break adds a line.
	Check("text rect: closing break", font.GetTextRect(u"A\n", &rect) == &rect && Same(rect, 0, 0, 14, 24));
}

void TestPrintAnim(TypeFont & font)
{
	// An empty box: Rect is the text's size at (X, Y).
	RectangleStruct const none{0, 0, 0, 0};
	MSPrintAnim plain(WideWstring(u"AB\nC"), 10, 20, &font, &none, 3, 5, true, false);
	Check("print: fields", plain.X == 10 && plain.Y == 20 && plain.Visible && plain.Index == 3
		&& plain.Timer.TimeLeft == 3 && plain.Delay == 5 && plain.Cursor && !plain.Keep && !plain.Centred
		&& plain.LineStart == 0 && plain.EndCount == 0 && plain.CentreOffset == 0 && plain.Font == &font
		&& plain.Text == u"AB\nC");
	Check("print: rect at the corner", Same(plain.Rect, 10, 20, 24, 24));

	// A box: X 10 + (200 - 34) / 2 = 93, Y 20 + (100 - 96) / 2 = 22; Rect
	// {93, 22, 34, 24} inside the box; X then 95. Centred: (34 - 10 - 4) / 2.
	RectangleStruct const box{0, 0, 200, 100};
	MSPrintAnim centred(WideWstring(u"A\nWW"), 10, 20, &font, &box, 0, 1, false, true);
	Check("print: box", centred.X == 95 && centred.Y == 22 && Same(centred.Rect, 93, 22, 34, 24));
	Check("print: centred", centred.Centred && centred.CentreOffset == 10);

	// Cut on the right: X 100 + 83 = 183, Rect {183, 2, 34, 24} cut to 17.
	MSPrintAnim right(WideWstring(u"A\nWW"), 100, 0, &font, &box, 0, 1, false, false);
	Check("print: cut right", right.X == 185 && right.Y == 2 && Same(right.Rect, 183, 2, 17, 24));

	// A box narrower than the text: (20 - 34) / 2 = -7 (toward zero); Y 3;
	// Rect {-7, 3, 34, 12} cut to {0, 3, 20, 12}; X -5.
	RectangleStruct const narrow{0, 0, 20, 30};
	MSPrintAnim wide(WideWstring(u"WW"), 0, 0, &font, &narrow, 0, 1, false, false);
	Check("print: narrow box", wide.X == -5 && wide.Y == 3 && Same(wide.Rect, 0, 3, 20, 12));

	// No overlap: Rect {98 - 3, ...}: X 10 + 88 = 98, Y 22 above the box at
	// Y 50: all zero; X 100. Centred over a zero Rect: (0 - 20 - 4) / 2.
	RectangleStruct const low{100, 50, 200, 100};
	MSPrintAnim missed(WideWstring(u"AB\nC"), 10, 20, &font, &low, 0, 1, false, true);
	Check("print: no overlap", missed.X == 100 && missed.Y == 22 && Same(missed.Rect, 0, 0, 0, 0)
		&& missed.CentreOffset == -12);

	plain.SetKeep(true);
	Check("keep: set", plain.Keep);
	plain.SetKeep(true);
	plain.SetKeep(false);
	Check("keep: cleared", !plain.Keep);

	Check("line width", plain.Line_Width(WideWstring(u"AW\nB")) == 25);
	Check("line width: empty", plain.Line_Width(WideWstring(u"")) == 0);
	Check("line width: a break first", plain.Line_Width(WideWstring(u"\nAB")) == 0);
	Check("line width: one line", plain.Line_Width(WideWstring(u"WWA")) == 40);
}

void TestTypingDraw(TypeFont & font)
{
	RecSurface screen(100, 100);
	MSTypingAnim anim;
	anim.Text = WideWstring(u"AB\nC");
	anim.X = 5;
	anim.Y = 7;
	anim.Font = &font;
	anim.Rect = RectangleStruct{0, 0, 50, 50};
	anim.Index = 4;
	font.Drawn.clear();
	anim.Draw(&screen, nullptr);
	Check("typing draw: all", font.Drawn.size() == 3 && GlyphIs(font, 0, 'A', 5, 7) && GlyphIs(font, 1, 'B', 15, 7)
		&& GlyphIs(font, 2, 'C', 5, 19) && font.Drawn[0].On == &screen);

	// The next line would reach the surface's height (12 + 19 >= 30).
	screen.High = 30;
	font.Drawn.clear();
	anim.Draw(&screen, nullptr);
	Check("typing draw: the bottom", font.Drawn.size() == 2);
	screen.High = 0;

	RectangleStruct const away{60, 60, 10, 10};
	font.Drawn.clear();
	anim.Draw(&screen, &away);
	Check("typing draw: clip misses", font.Drawn.empty());
	RectangleStruct const inside{10, 10, 5, 5};
	anim.Index = 1;
	anim.Draw(&screen, &inside);
	Check("typing draw: clip overlaps, one character", font.Drawn.size() == 1 && GlyphIs(font, 0, 'A', 5, 7));
}

void TestPageText(TypeFont & font)
{
	WideWstring none;
	Check("pages: null text", MapSelect::Page_Text(none, &font, 100) == 0);
	WideWstring text(u"ABC");
	Check("pages: no font", MapSelect::Page_Text(text, nullptr, 100) == 0);
	Check("pages: below a line", MapSelect::Page_Text(text, &font, 11) == 0);
	WideWstring empty(u"");
	Check("pages: empty", MapSelect::Page_Text(empty, &font, 12) == 0);
	// The end adds a line (12): a page at 12, the mark not set at the end.
	Check("pages: one", MapSelect::Page_Text(text, &font, 12) == 1 && text == u"ABC");
	Check("pages: none", MapSelect::Page_Text(text, &font, 24) == 0);
	if constexpr (Fixes::Enabled) {
		// The line breaks are passed over; only the end counts.
		WideWstring lines(u"A\nB\nC");
		Check("pages: fixed, line breaks", MapSelect::Page_Text(lines, &font, 12) == 1);
	}
}

void TestStage()
{
	FILE * const file = std::fopen("MAPSELMD.INI", "wb");
	std::fputs("[MapSelect]\r\n1=Stage1\r\n\r\n[Stage1]\r\nScenario=A.MAP\r\n0=Zero\r\n7=Seven\r\n"
			   "9=seven\r\n255=Last\r\n",
		file);
	std::fclose(file);
	MapSelectData data;
	Wstring section("MapSelect");
	Check("stage: load", data.Load(section) && data.Stages.Count == 1);
	if (data.Stages.Count != 1) {
		return;
	}
	MapStage const & stage = *data.Stages.Items[0];
	Check("stage: choices", stage.Selections.Count == 4);
	if (stage.Selections.Count != 4) {
		return;
	}
	// Without case, the first that matches.
	Check("find: without case", stage.Find_Selection("SEVEN") == stage.Selections.Items[1]);
	Check("find: last", stage.Find_Selection("last") == stage.Selections.Items[3]);
	Check("find: none", stage.Find_Selection("Nine") == nullptr);
	Check("value: numbered", stage.Selection_Value(9) == "seven" && stage.Selection_Value(255) == "Last");
	Wstring const missing = stage.Selection_Value(8);
	Check("value: none is empty", missing.PeekBuffer() != nullptr && missing == "");
	std::remove("MAPSELMD.INI");
}

void TestEngine()
{
	RecSurface primary(640, 480);
	RecSurface hidden(640, 480);
	Surface * const savedPrimary = DSurface::Primary;
	DSurface::Primary = &primary;
	WWMouseClass * const savedMouse = WWMouseClass::Instance;
	WWMouseClass::Instance = nullptr;
	RectangleStruct const empty{1, 2, 0, 5};
	MSEngine::Blit_Rect(&hidden, &empty);
	Check("blit: empty", primary.Copies.empty());
	RectangleStruct const rect{1, 2, 30, 40};
	MSEngine::Blit_Rect(&hidden, &rect);
	// Without a client rectangle handler the corner is (0, 0).
	Check("blit: one copy", primary.Copies.size() == 1 && Same(primary.Copies[0].To, 1, 2, 30, 40)
		&& primary.Copies[0].Source == &hidden && Same(primary.Copies[0].From, 1, 2, 30, 40) && !primary.Copies[0].A
		&& primary.Copies[0].B);
	DSurface::Primary = savedPrimary;
	WWMouseClass::Instance = savedMouse;

	// Play_Sfx reaches only an empty function: it must return quietly
	// with and without a device, a name, a match.
	AudioDeviceTag * const savedDevice = Audio::Device;
	Audio::Device = reinterpret_cast<AudioDeviceTag *>(static_cast<std::uintptr_t>(0x5550));
	{
		MSEngine engine;
		static int const data = 1;
		engine.Add_Sfx("Click", &data);
		engine.Play_Sfx("CLICK", 10);
		engine.Play_Sfx("other", 10);
		engine.Play_Sfx(nullptr, 10);
		Check("sfx: kept", engine.Sfx.Count == 1);
	}
	Audio::Device = savedDevice;
}

void TestMovie()
{
	RecSurface target(800, 600);
	DynamicVectorClass<MSAnim *> others;
	Drawing::RenderWidth = 640;
	Drawing::RenderHeight = 400;
	GameOptionsClass::Instance.SoundVolume = 0.5f;
	RectangleStruct const area{1, 2, 3, 4};
	MSVQAnim untargeted(Wstring("w26a12_intro.vqa"), nullptr, &others, &area, true);
	Check("movie: no target", untargeted.Player == nullptr && untargeted.Image == nullptr && untargeted.Keep
		&& untargeted.Target == nullptr && untargeted.Others == &others && !untargeted.Visible);
	auto * const anim = new MSVQAnim(Wstring("w26a12_intro.vqa"), &target, &others, &area, false);
	// Source: the render size centred on the 800 x 600 target; Area as
	// given; the volume 0.5 x 255 cut to 127; no picture file.
	Check("movie: made", anim->Player != nullptr && anim->Player->Movie != nullptr
		&& anim->Player->Movie->Config.Volume == 127 && anim->Image == nullptr);
	Check("movie: source and area", anim->Player != nullptr && Same(anim->Player->Source, 80, 100, 640, 400)
		&& Same(anim->Player->Area, 1, 2, 3, 4));
	delete anim;
}

} // namespace

int main()
{
	mkdir("w26a12_shell.d", 0755);
	if (chdir("w26a12_shell.d") != 0) {
		std::printf("FAIL chdir\n");
		return 1;
	}
	W16m::WriteMovie("w26a12_intro.vqa", W16m::Blank(200, 100, 3).Build());
	Game::CurrentVQA = nullptr;
	VQAClass::ClearOptions();
	MSFont::InstanceCount = 1;
	{
		TypeFont font;
		TestTextRect(font);
		TestPrintAnim(font);
		TestTypingDraw(font);
		TestPageText(font);
	}
	MSFont::InstanceCount = 0;
	TestStage();
	TestEngine();
	TestMovie();
	std::remove("w26a12_intro.vqa");
	if (chdir("..") != 0) {
		std::printf("FAIL chdir back\n");
		return 1;
	}
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
