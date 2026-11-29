// The typed text with a three-step cursor (wave 25a): MSTypingAnim::Update,
// 0x5CE0C0, which nothing in the executable reaches, over its own struct.
// Expected values by hand from the disassembly: "AB\nC" from (10, 20) in a
// font 12 high whose characters are 10 wide. Each line is drawn three times
// at frame offsets 0, 1 and 2, the last cursor rectangle restored from
// DSurface::Alternate before the second and third; at step 2 the line is
// done (Index past its break, the next line 12 lower). Once the text is
// out the answer is true and `dirty` is left alone. Without Cursor the
// step never moves, so the line is drawn at offset 0 forever. The "bleep1"
// sounds make nothing while the sound system is not started.
// VERIFIES 0x5CE0C0
#include "graphics/surface.h"
#include "runtime/wstring.h"
#include "shell/msanim.h"
#include "shell/msfont.h"

#include <cstdio>
#include <vector>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

bool Same(RectangleStruct const & a, int x, int y, int w, int h)
{
	return a.X == x && a.Y == y && a.Width == w && a.Height == h;
}

// A surface that records the copies made onto it.
struct Recorder : Surface
{
	Recorder() : Surface(0, 0) {}
	void * Lock(int, int) override { return nullptr; }
	bool Unlock() override { return true; }
	bool CopyFromPart(RectangleStruct const * toRect, Surface * source, RectangleStruct const * fromRect, bool unknown1,
		bool unknown2) override
	{
		Copies.push_back(Copy{*toRect, source, *fromRect, unknown1, unknown2});
		return true;
	}
	struct Copy
	{
		RectangleStruct To;
		Surface * Source;
		RectangleStruct From;
		bool Unknown1;
		bool Unknown2;
	};
	std::vector<Copy> Copies;
};

// A font of characters 10 wide and lines 12 high that records the
// characters drawn. Made while another font is counted, so it loads
// nothing.
struct TypeFont : MSFont
{
	TypeFont() : MSFont(false) { Height = 12; }
	int GetCharWidth(WideChar) override { return 10; }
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

bool GlyphIs(TypeFont const & font, std::size_t i, char character, int x, int y, int frame)
{
	return i < font.Drawn.size() && font.Drawn[i].Character == character && font.Drawn[i].X == x
		&& font.Drawn[i].Y == y && font.Drawn[i].Frame == frame && font.Drawn[i].Unused == 0;
}

bool RestoredOnce(Recorder const & screen, int x, int y, int w, int h)
{
	return screen.Copies.size() == 1 && Same(screen.Copies[0].To, x, y, w, h)
		&& Same(screen.Copies[0].From, x, y, w, h) && screen.Copies[0].Source == DSurface::Alternate
		&& !screen.Copies[0].Unknown1 && screen.Copies[0].Unknown2;
}

void Due(MSTypingAnim & anim)
{
	anim.Timer.StartTime = -1;
	anim.Timer.TimeLeft = 0;
}

struct Stage
{
	TypeFont Font;
	Recorder Screen;
	RectangleStruct Dirty{9, 9, 9, 9};
	MSTypingAnim Anim;

	Stage()
	{
		Anim.Text = WideWstring(u"AB\nC");
		Anim.X = 10;
		Anim.LineTop = 20;
		Anim.Visible = true;
		Anim.Delay = 5;
		Anim.Font = &Font;
		Anim.Rect = RectangleStruct{5, 6, 100, 50};
		Anim.Cursor = true;
	}

	bool Step()
	{
		Font.Drawn.clear();
		Screen.Copies.clear();
		Dirty = RectangleStruct{9, 9, 9, 9};
		Due(Anim);
		return Anim.Update(&Screen, &Dirty);
	}
};

void TestNotDue()
{
	Stage stage;
	stage.Anim.Timer.StartTime = -1;
	stage.Anim.Timer.TimeLeft = 5;
	Check("not due: false, dirty cleared", !stage.Anim.Update(&stage.Screen, &stage.Dirty)
		&& Same(stage.Dirty, 0, 0, 0, 0) && stage.Font.Drawn.empty() && stage.Anim.Timer.TimeLeft == 5);
	Due(stage.Anim);
	stage.Anim.Visible = false;
	stage.Dirty = RectangleStruct{9, 9, 9, 9};
	Check("hidden: false, dirty cleared", !stage.Anim.Update(&stage.Screen, &stage.Dirty)
		&& Same(stage.Dirty, 0, 0, 0, 0) && stage.Font.Drawn.empty() && stage.Anim.Timer.StartTime == -1);
}

void TestCursor()
{
	Stage stage;
	TypeFont const & font = stage.Font;
	MSTypingAnim const & anim = stage.Anim;

	Check("step 0: false", !stage.Step());
	Check("step 0: the timer restarted", anim.Timer.StartTime != -1 && anim.Timer.TimeLeft == 5);
	Check("step 0: the line at offset 0, nothing restored", font.Drawn.size() == 2
		&& GlyphIs(font, 0, 'A', 10, 20, 0) && GlyphIs(font, 1, 'B', 20, 20, 0) && font.Drawn[0].On == &stage.Screen
		&& stage.Screen.Copies.empty());
	Check("step 0: dirty is the line", Same(stage.Dirty, 5, 20, 100, 12));
	Check("step 0: kept as the last rectangle, Index stays", Same(anim.LastRect, 5, 20, 100, 12) && anim.Index == 0
		&& anim.CursorStep == 1);

	Check("step 1: false", !stage.Step());
	Check("step 1: restored, then offset 1", RestoredOnce(stage.Screen, 5, 20, 100, 12) && font.Drawn.size() == 2
		&& GlyphIs(font, 0, 'A', 10, 20, 1) && GlyphIs(font, 1, 'B', 20, 20, 1) && anim.CursorStep == 2
		&& anim.Index == 0);

	Check("step 2: false", !stage.Step());
	Check("step 2: restored, then offset 2", RestoredOnce(stage.Screen, 5, 20, 100, 12) && font.Drawn.size() == 2
		&& GlyphIs(font, 1, 'B', 20, 20, 2) && Same(stage.Dirty, 5, 20, 100, 12));
	Check("step 2: the line done", anim.Index == 3 && anim.LineTop == 32 && Same(anim.LastRect, 0, 0, 0, 0)
		&& anim.CursorStep == 0);

	Check("next line, step 0", !stage.Step() && stage.Screen.Copies.empty() && font.Drawn.size() == 1
		&& GlyphIs(font, 0, 'C', 10, 32, 0) && Same(stage.Dirty, 5, 32, 100, 12) && anim.CursorStep == 1);
	Check("next line, step 1", !stage.Step() && RestoredOnce(stage.Screen, 5, 32, 100, 12)
		&& GlyphIs(font, 0, 'C', 10, 32, 1));
	Check("next line, step 2", !stage.Step() && GlyphIs(font, 0, 'C', 10, 32, 2));
	Check("the text's end: past the terminator, no line down", anim.Index == 5 && anim.LineTop == 32
		&& anim.CursorStep == 0 && Same(anim.LastRect, 0, 0, 0, 0));

	Check("out: true", stage.Step());
	Check("out: nothing drawn, dirty left alone", font.Drawn.empty() && stage.Screen.Copies.empty()
		&& Same(stage.Dirty, 9, 9, 9, 9) && anim.Timer.TimeLeft == 5 && anim.Timer.StartTime != -1);
}

void TestCentredNoCursor()
{
	Stage stage;
	stage.Anim.Cursor = false;
	stage.Anim.Centred = true;
	stage.Anim.CentreOffset = 7;
	stage.Step();
	stage.Step();
	Check("no cursor: offset 0 again, nothing done", GlyphIs(stage.Font, 0, 'A', 17, 20, 0)
		&& GlyphIs(stage.Font, 1, 'B', 27, 20, 0) && stage.Anim.Index == 0 && stage.Anim.CursorStep == 0
		&& stage.Screen.Copies.empty() && Same(stage.Anim.LastRect, 5, 20, 100, 12));
	stage.Anim.CursorStep = 2;
	stage.Step();
	Check("no cursor at step 2: the line done, the step stays", stage.Anim.Index == 3 && stage.Anim.LineTop == 32
		&& stage.Anim.CursorStep == 2 && GlyphIs(stage.Font, 0, 'A', 17, 20, 2));
}

} // namespace

int main()
{
	MSFont::InstanceCount = 1;
	TestNotDue();
	TestCursor();
	TestCentredNoCursor();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
