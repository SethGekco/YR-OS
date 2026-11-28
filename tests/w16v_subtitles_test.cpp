// A movie's subtitles (movie/moviesubtitles.h), wave 16v: SubTitle, the
// MovieSubtitles object, the subtitlemd.txt parser and the vectors of
// lines. The subtitles file is written (UTF-16LE with its mark) in a
// directory of the test's own. Expected values by hand from the
// disassembly (the times and the placing sums are worked in the comments).
#include "w15a_ownedfont.h"

#include "bitfont/bitfont.h"
#include "runtime/fixes.h"
#include "drawing/drawing.h"
#include "graphics/surface.h"
#include "movie/moviesubtitles.h"
#include "runtime/straw.h"

#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include <sys/stat.h>
#include <unistd.h>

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

bool SameText(WideChar const * text, char const * expected)
{
	if (text == nullptr) {
		return false;
	}
	for (;; ++text, ++expected) {
		if (*text != static_cast<unsigned char>(*expected)) {
			return false;
		}
		if (*expected == 0) {
			return true;
		}
	}
}

// `text` as 16-bit units (ASCII), terminated.
std::u16string Wide(char const * text)
{
	std::u16string wide;
	for (char const * c = text; *c != 0; ++c) {
		wide.push_back(static_cast<char16_t>(static_cast<unsigned char>(*c)));
	}
	return wide;
}

// The subtitles file: the mark (unless `mark` is false), then `text` in
// UTF-16LE.
void WriteSubtitles(char const * text, bool mark = true)
{
	std::FILE * const file = std::fopen("subtitlemd.txt", "wb");
	if (file == nullptr) {
		Check("cannot write subtitlemd.txt", false);
		return;
	}
	if (mark) {
		unsigned char const bytes[2] = {0xFF, 0xFE};
		std::fwrite(bytes, 1, 2, file);
	}
	for (char const * c = text; *c != 0; ++c) {
		unsigned char const unit[2] = {static_cast<unsigned char>(*c), 0};
		std::fwrite(unit, 1, 2, file);
	}
	std::fclose(file);
}

// A straw over bytes in memory (its Get answers what is left of them).
struct ByteStraw : Straw
{
	explicit ByteStraw(std::string bytes) : Bytes(std::move(bytes)) {}
	int Get(void * buffer, int length) override
	{
		int const left = static_cast<int>(Bytes.size()) - At;
		int const count = length < left ? length : left;
		std::memcpy(buffer, Bytes.data() + At, static_cast<std::size_t>(count > 0 ? count : 0));
		At += count > 0 ? count : 0;
		return count;
	}
	std::string Bytes;
	int At = 0;
};

// `text` as UTF-16LE bytes, after the mark.
std::string Utf16(char const * text)
{
	std::string bytes("\xFF\xFE", 2);
	for (char const * c = text; *c != 0; ++c) {
		bytes.push_back(*c);
		bytes.push_back('\0');
	}
	return bytes;
}

// A surface that records its fills (nothing is drawn).
struct FillSurface : BSurface
{
	FillSurface() : BSurface(640, 255) {}
	bool FillRect(RectangleStruct const & rect, unsigned color) override
	{
		Fills.push_back(rect);
		Colors.push_back(color);
		return true;
	}
	std::vector<RectangleStruct> Fills;
	std::vector<unsigned> Colors;
};

// A surface that counts its destruction.
int SurfacesGone = 0;
struct GoneSurface : BSurface
{
	GoneSurface() : BSurface(4, 4) {}
	~GoneSurface() override { ++SurfacesGone; }
};

// A vector of lines that counts its destruction.
int VectorsGone = 0;
struct GoneLines : DynamicVectorClass<SubTitle *>
{
	GoneLines() : DynamicVectorClass<SubTitle *>(0, nullptr) {}
	~GoneLines() override { ++VectorsGone; }
};

// The lines handed to the callback.
std::vector<SubTitle const *> Called;
void Record(SubTitle const * line)
{
	Called.push_back(line);
}

// --- SubTitle -----------------------------------------------------------------

void TestSubTitle()
{
	SubTitle line;
	// 0x4B0 = 1200 sixtieths (20 s), white, row 15, centred, no text.
	Check("line: defaults", line.Time == 0 && line.Duration == 0x4B0 && line.Color == 0xFFFFFF && line.Row == 15
		&& line.Align == SubTitle::Center && line.Text == nullptr);
	// The low byte of each: 0x1FF -> 0xFF, 0x234 -> 0x34, -1 -> 0xFF.
	line.SetColor(0x1FF, 0x234, -1);
	Check("line: colour from low bytes", line.Color == 0xFF34FF);
	line.SetColor(1, 2, 3);
	Check("line: colour", line.Color == 0x010203);
	std::u16string const hello = Wide("hello");
	line.SetText(hello.c_str());
	Check("line: text copied", SameText(line.Text, "hello") && line.Text != hello.c_str());
	WideChar const * const first = line.Text;
	line.SetText(Wide("x").c_str());
	Check("line: text replaced", SameText(line.Text, "x") && line.Text != nullptr);
	(void)first;
	line.SetText(nullptr);
	Check("line: text dropped", line.Text == nullptr);
	line.SetText(Wide("kept").c_str()); // the destructor frees it
}

// --- The parser ----------------------------------------------------------------

void TestParseTime()
{
	// ((0 * 60 + 1) * 60 + 2) * 60 + 50 * 60 / 100 = 3720 + 30 = 3750.
	Check("time: h:m:s:ff", SubtitleParser::ParseTime(Wide("00:01:02:50").c_str()) == 3750);
	// 99 * 60 / 100 = 59 (whole).
	Check("time: hundredths cut", SubtitleParser::ParseTime(Wide("0:0:0:99").c_str()) == 59);
	// Only 11 units are read: "00:00:01:00" of "00:00:01:00123" -> 60.
	Check("time: 11 units", SubtitleParser::ParseTime(Wide("00:00:01:00123").c_str()) == 60);
	// FIX SubtitleTimeColons: missing parts read 0; "1:2" -> (60 + 2) *
	// 3600 (the default build writes through wcschr's null answer).
	if constexpr (Fixes::Enabled) {
		Check("time: missing parts", SubtitleParser::ParseTime(Wide("1:2").c_str()) == 223200);
		Check("time: none", SubtitleParser::ParseTime(Wide("").c_str()) == 0);
	}
	// wcstoul skips white space and stops at the first non-digit.
	Check("time: spaces", SubtitleParser::ParseTime(Wide(" 1: 2:3x:4").c_str()) == ((60 + 2) * 60 + 3) * 60 + 2);
}

void TestReadPosition()
{
	SubTitle line;
	std::u16string value = Wide("3:Left");
	SubtitleParser::ReadPosition(&value[0], &line);
	Check("position: row and left", line.Row == 3 && line.Align == SubTitle::Left);
	value = Wide("0x10:RIGHT");
	SubtitleParser::ReadPosition(&value[0], &line);
	Check("position: any base, case ignored", line.Row == 16 && line.Align == SubTitle::Right);
	value = Wide("Center");
	line.Row = 7;
	SubtitleParser::ReadPosition(&value[0], &line);
	Check("position: no row kept", line.Row == 7 && line.Align == SubTitle::Center);
	line.Align = SubTitle::Left;
	value = Wide("010:middle");
	SubtitleParser::ReadPosition(&value[0], &line);
	Check("position: octal, unknown centres", line.Row == 8 && line.Align == SubTitle::Center);
	SubTitle timed;
	value = Wide("00:00:02:00");
	SubtitleParser::ReadTime(&value[0], &timed);
	Check("time: read", timed.Time == 120);
}

void TestParseLine()
{
	ByteStraw straw(Utf16(""));
	SubtitleParser parser(&straw);
	SubTitle line;
	std::u16string text = Wide("Time=00:00:01:50, Duration=00:00:02:00, Position=3:Left, Color=255:128:64, "
		"Text=\"Hello, world\"");
	Check("parse: a whole line", parser.ParseLine(&text[0], &line));
	// 60 + 50 * 60 / 100 = 90; 2 * 60 = 120.
	Check("parse: the fields", line.Time == 90 && line.Duration == 120 && line.Row == 3 && line.Align == SubTitle::Left
		&& line.Color == 0xFF8040 && SameText(line.Text, "Hello, world"));

	// Spaces separate too; a quoted value then the next pair; keys ignore
	// case; an unknown key is skipped.
	SubTitle spaced;
	text = Wide("text=\"Second\" TIME=00:00:05:00 Bogus=1 Position=Right");
	Check("parse: spaces", parser.ParseLine(&text[0], &spaced) && SameText(spaced.Text, "Second")
		&& spaced.Time == 300 && spaced.Align == SubTitle::Right && spaced.Row == 15);
	// A duration of 0 keeps the one there.
	SubTitle kept;
	text = Wide("Duration=0:0:0:0");
	Check("parse: zero duration kept", parser.ParseLine(&text[0], &kept) && kept.Duration == 0x4B0);
	// FIX SubtitleColorColons: a colour without its ':' reads the rest as
	// 0 (the default build writes through wcschr's null answer).
	if constexpr (Fixes::Enabled) {
		text = Wide("Color=7");
		Check("parse: short colour", parser.ParseLine(&text[0], &kept) && kept.Color == 0x070000);
	}

	SubTitle failed;
	text = Wide("Bogus");
	Check("parse: no '='", !parser.ParseLine(&text[0], &failed));
	text = Wide("=5");
	Check("parse: no key", !parser.ParseLine(&text[0], &failed));
	text = Wide("Text=\"open");
	Check("parse: unmatched quote", !parser.ParseLine(&text[0], &failed) && failed.Text == nullptr);
	// The first pair is used before the second fails.
	text = Wide("Time=00:00:01:00, junk");
	Check("parse: a later pair without '='", !parser.ParseLine(&text[0], &failed) && failed.Time == 60);
}

void TestReadLine()
{
	ByteStraw straw(std::string("a\0\r\0b\0\n\0cde", 11));
	WideChar buffer[8];
	Check("read: a line, '\\r' dropped", !SubtitleParser::ReadLine(&straw, buffer, 4) && SameText(buffer, "ab"));
	// "cde" then a short read (one byte left over: 'e' and nothing): "c" and
	// the end.
	ByteStraw shortStraw(std::string("c\0d\0e", 5));
	Check("read: to the end", SubtitleParser::ReadLine(&shortStraw, buffer, 4) && SameText(buffer, "cd"));
	// The limit: 3 units, then the rest on the next read.
	ByteStraw longStraw(std::string("w\0x\0y\0z\0", 8));
	Check("read: the limit", !SubtitleParser::ReadLine(&longStraw, buffer, 3) && SameText(buffer, "wxy"));
	Check("read: the rest, then the end", SubtitleParser::ReadLine(&longStraw, buffer, 3) && SameText(buffer, "z"));
	// A limit of 0 reads nothing.
	Check("read: none", !SubtitleParser::ReadLine(&longStraw, buffer, 0) && buffer[0] == 0);
}

// The movie's entry among others.
char const Entries[] = "; comment\n"
					   "BeginMovie other\n"
					   "<Time=00:00:01:00, Text=\"Other\">\n"
					   "EndMovie\n"
					   "\n"
					   "  beginmovie   W16VCLIP  \r\n"
					   "<Time=00:00:01:50, Duration=00:00:02:00, Position=3:Left, Color=255:128:64, Text=\"Hello, world\">\n"
					   "  <Text=\"Second\" Time=00:00:05:00 Position=Right>  \n"
					   "<Bogus>\n"
					   "<Time=00:00:09:00, Text=\"unmatched>\n"
					   "not a line\n"
					   "; <Time=00:00:09:00, Text=\"commented\">\n"
					   "<   >\n"
					   "ENDMOVIE\n"
					   "<Time=00:00:20:00, Text=\"after\">\n";

void TestFindMovie()
{
	{
		ByteStraw straw(Utf16(Entries));
		SubtitleParser parser(&straw);
		DynamicVectorClass<SubTitle *> * const lines = parser.FindMovie("w16vclip");
		Check("find: the entry", lines != nullptr && lines->Count == 2);
		if (lines != nullptr && lines->Count == 2) {
			SubTitle const * const one = lines->Items[0];
			SubTitle const * const two = lines->Items[1];
			Check("find: line one", one->Time == 90 && one->Duration == 120 && one->Row == 3
				&& one->Align == SubTitle::Left && one->Color == 0xFF8040 && SameText(one->Text, "Hello, world"));
			Check("find: line two", two->Time == 300 && two->Align == SubTitle::Right
				&& SameText(two->Text, "Second"));
			// 14 lines read: the entry ends at line 14 (ENDMOVIE).
			Check("find: lines counted", parser.LineNumber() == 14);
		}
		if (lines != nullptr) {
			for (int i = 0; i < lines->Count; ++i) {
				delete lines->Items[i];
			}
			delete lines;
		}
	}
	{
		ByteStraw straw(Utf16(Entries));
		SubtitleParser parser(&straw);
		Check("find: no entry", parser.FindMovie("w16vnone") == nullptr);
	}
	{
		// An entry without a line that parses: deleted, null.
		ByteStraw straw(Utf16("BeginMovie empty\n<Bogus>\nEndMovie\n"));
		SubtitleParser parser(&straw);
		Check("find: empty entry", parser.FindMovie("empty") == nullptr);
	}
	if constexpr (Fixes::Enabled) {
		// FIX SubtitleEntryNoEnd: the end of the input ends an entry
		// without EndMovie (the default build reads on forever); the last
		// line (without '\n') counts.
		ByteStraw straw(Utf16("BeginMovie open\n<Time=0:0:0:0, Text=\"a\">\n<Time=0:0:1:0, Text=\"b\">"));
		SubtitleParser parser(&straw);
		DynamicVectorClass<SubTitle *> * const lines = parser.FindMovie("open");
		Check("find: no EndMovie", lines != nullptr && lines->Count == 2);
		if (lines != nullptr) {
			for (int i = 0; i < lines->Count; ++i) {
				delete lines->Items[i];
			}
			delete lines;
		}
	}
	{
		// BeginMovie without a name, or another keyword, is passed over.
		ByteStraw straw(Utf16("BeginMovie\nBeginMovies x\nBeginMovie x\n<Text=\"t\">\nEndMovie\n"));
		SubtitleParser parser(&straw);
		DynamicVectorClass<SubTitle *> * const lines = parser.FindMovie("x");
		// "BeginMovies x": the first 10 letters match, the name after the
		// space is "x": that entry is taken (its first line is the next
		// BeginMovie line, not a subtitle).
		Check("find: the keyword's first ten letters", lines != nullptr && lines->Count == 1);
		if (lines != nullptr) {
			delete lines->Items[0];
			delete lines;
		}
	}
	{
		// Quirk kept: a full line (0x400 units) is ended on the line
		// number's low half, which the line then reads through (unit 1,
		// trimmed away as white space, zeroing it): line one is counted 0,
		// the rest of it (line two) 1, BeginMovie 2, its line 3, EndMovie 4.
		std::string text(0x403, 'x');
		text += "\nBeginMovie long\n<Text=\"t\">\nEndMovie\n";
		ByteStraw straw(Utf16(text.c_str()));
		SubtitleParser parser(&straw);
		DynamicVectorClass<SubTitle *> * const lines = parser.FindMovie("long");
		Check("find: a full line", lines != nullptr && lines->Count == 1 && parser.LineNumber() == 4);
		if (lines != nullptr) {
			delete lines->Items[0];
			delete lines;
		}
	}
	{
		// Without the mark the first two bytes are taken all the same (the
		// complaint is logged, dropped).
		ByteStraw straw(std::string("B\0e\0", 4));
		SubtitleParser parser(&straw);
		Check("find: no mark", parser.Input == &straw && straw.At == 2 && parser.LineNumber() == 0);
	}
}

// --- MovieSubtitles ------------------------------------------------------------

void TestLoad()
{
	Check("load: null name", MovieSubtitles::Load(nullptr) == nullptr);
	Check("load: empty name", MovieSubtitles::Load("") == nullptr);

	// No subtitles file: an object without lines or picture.
	std::remove("subtitlemd.txt");
	MovieSubtitles * const bare = MovieSubtitles::Load("w16vclip.vqa");
	Check("load: no file", bare != nullptr && bare->Lines == nullptr && bare->Picture == nullptr && bare->NextLine == 0
		&& bare->CurrentLine == nullptr && bare->Callback == nullptr && Same(bare->Drawn, 0, 0, 0, 0)
		&& Same(bare->Previous, 0, 0, 0, 0));
	Check("loadfile: no file", bare != nullptr && !bare->LoadFile("w16vclip") && bare->Lines == nullptr);
	if (bare != nullptr) {
		bare->Free();
		delete bare;
	}

	WriteSubtitles(Entries);
	// The path and the extension go (_splitpath): "w16vclip".
	MovieSubtitles * const subtitles = MovieSubtitles::Load("C:\\movies/sub.dir\\w16vclip.vqa");
	Check("load: the lines", subtitles != nullptr && subtitles->Lines != nullptr && subtitles->Lines->Count == 2);
	if (subtitles != nullptr) {
		// 640 x 255 at two bytes a pixel, filled with 0.
		Surface * const picture = subtitles->Picture;
		Check("load: the picture", picture != nullptr && picture->GetWidth() == 640 && picture->GetHeight() == 255
			&& picture->GetBytesPerPixel() == 2);
		if (picture != nullptr) {
			auto const * const pixels = static_cast<unsigned short const *>(picture->Lock(0, 0));
			bool zero = pixels != nullptr;
			for (int i = 0; zero && i < 640 * 255; ++i) {
				zero = pixels[i] == 0;
			}
			picture->Unlock();
			Check("load: the picture cleared", zero);
		}
		subtitles->Free();
		delete subtitles;
	}
	// A movie the file does not name: no lines, no picture.
	MovieSubtitles * const other = MovieSubtitles::Load("w16vnone");
	Check("load: not named", other != nullptr && other->Lines == nullptr && other->Picture == nullptr);
	if (other != nullptr) {
		// LoadFile: false for no name, the lines for one named.
		Check("loadfile: no name", !other->LoadFile(nullptr) && !other->LoadFile(""));
		Check("loadfile: named", other->LoadFile("OTHER") && other->Lines != nullptr && other->Lines->Count == 1
			&& other->Picture == nullptr);
		other->Free();
		other->Lines = nullptr;
		Check("loadfile: not named", !other->LoadFile("w16vnone") && other->Lines == nullptr);
		other->Free();
		delete other;
	}
	std::remove("subtitlemd.txt");
}

void TestFree()
{
	MovieSubtitles subtitles;
	GoneLines * const lines = new GoneLines;
	SubTitle * const line = new SubTitle;
	line->SetText(Wide("t").c_str());
	lines->AddItem(line);
	lines->AddItem(nullptr); // a null item is passed over
	subtitles.Lines = lines;
	subtitles.Picture = new GoneSurface;
	VectorsGone = 0;
	SurfacesGone = 0;
	subtitles.Free();
	Check("free: the vector and the picture deleted", VectorsGone == 1 && SurfacesGone == 1);
	Check("free: the pointers kept", subtitles.Lines == lines);
	subtitles.Lines = nullptr;
	subtitles.Picture = nullptr;
	subtitles.Free();
	Check("free: nothing", VectorsGone == 1 && SurfacesGone == 1);
}

void TestUpdate()
{
	MovieSubtitles subtitles;
	Check("update: no lines", !subtitles.Update(100));

	DynamicVectorClass<SubTitle *> lines(0, nullptr);
	SubTitle one;
	one.Time = 10;
	one.Duration = 20;
	SubTitle two;
	two.Time = 10;
	two.Duration = 5;
	SubTitle three;
	three.Time = 50;
	lines.AddItem(&one);
	lines.AddItem(&two);
	lines.AddItem(&three);
	subtitles.Lines = &lines;
	FillSurface picture;
	// The drawn lines without a font (FIX SubtitleDrawNoFont; the default
	// build calls through the null font): only under Fixes. The default
	// build hands the lines to a callback from the start.
	if constexpr (Fixes::Enabled) {
		subtitles.Picture = &picture;
		subtitles.Drawn = RectangleStruct{1, 2, 3, 4};

		Check("update: too early", !subtitles.Update(9) && subtitles.NextLine == 0 && subtitles.CurrentLine == nullptr);
		// Both lines of 10 drawn (no font: each only clears the place of the
		// line before, Drawn): the second one current.
		Check("update: two due", subtitles.Update(10) && subtitles.NextLine == 2 && subtitles.CurrentLine == &two
			&& picture.Fills.size() == 2 && Same(picture.Fills[0], 1, 2, 3, 4));
		// 10 + 5 = 15: the current line over; its place filled with 0 and kept
		// as Previous, Drawn emptied.
		Check("update: still shown", !subtitles.Update(14) && subtitles.CurrentLine == &two);
		Check("update: over", subtitles.Update(15) && subtitles.CurrentLine == nullptr && picture.Fills.size() == 3
			&& picture.Colors[2] == 0 && Same(subtitles.Previous, 1, 2, 3, 4) && Same(subtitles.Drawn, 0, 0, 0, 0));
		Check("update: nothing more", !subtitles.Update(16) && picture.Fills.size() == 3);

		// A callback instead: the line handed over, nothing drawn, no change.
		Called.clear();
		subtitles.SetCallback(&Record);
		Check("callback: set", subtitles.Callback == &Record);
		Check("callback: the line", !subtitles.Update(50) && Called.size() == 1 && Called[0] == &three
			&& subtitles.CurrentLine == &three && picture.Fills.size() == 3);
		// 50 + 0x4B0 = 1250: over; with a callback nothing is filled.
		Check("callback: over", !subtitles.Update(1250) && subtitles.CurrentLine == nullptr && picture.Fills.size() == 3);
	} else {
		subtitles.SetCallback(&Record);
		Called.clear();
		Check("callback (default): two due", !subtitles.Update(10) && Called.size() == 2);
		Check("callback (default): the third", !subtitles.Update(50) && Called.size() == 3 && Called[2] == &three);
		Check("callback (default): over", !subtitles.Update(1250) && subtitles.CurrentLine == nullptr);
	}

	// Rewind: from the first line again.
	subtitles.CurrentLine = &one;
	subtitles.Rewind();
	Check("rewind", subtitles.NextLine == 0 && subtitles.CurrentLine == nullptr);
	Called.clear();
	Check("rewind: all again", !subtitles.Update(10) && Called.size() == 2);

	// Unsigned times: a line at 0xFFFFFFF0 is not due at 5; with a
	// duration of 0x20 it ends at 0x10 (the sum wraps), so it is over at
	// once when it shows.
	DynamicVectorClass<SubTitle *> late(0, nullptr);
	SubTitle wrap;
	wrap.Time = 0xFFFFFFF0u;
	wrap.Duration = 0x20;
	late.AddItem(&wrap);
	MovieSubtitles other;
	other.Lines = &late;
	other.SetCallback(&Record);
	Called.clear();
	Check("unsigned: not due", !other.Update(5) && Called.empty());
	Check("unsigned: shown and over", !other.Update(0xFFFFFFF0u) && Called.size() == 1 && other.CurrentLine == nullptr);
	// Without a picture and a callback: the line is current, nothing drawn,
	// "changed" all the same; its end changes nothing.
	MovieSubtitles blind;
	DynamicVectorClass<SubTitle *> single(0, nullptr);
	SubTitle only;
	single.AddItem(&only);
	blind.Lines = &single;
	Check("blind: shown", blind.Update(0) && blind.CurrentLine == &only);
	Check("blind: over", !blind.Update(0x4B0) && blind.CurrentLine == nullptr);
}

// RGB 5:6:5: red >> 3 << 11, green >> 2 << 5, blue >> 3.
struct Shifts
{
	Shifts()
	{
		Drawing::RedShiftLeft = 11;
		Drawing::RedShiftRight = 3;
		Drawing::GreenShiftLeft = 5;
		Drawing::GreenShiftRight = 2;
		Drawing::BlueShiftLeft = 0;
		Drawing::BlueShiftRight = 3;
	}
	~Shifts()
	{
		Drawing::RedShiftLeft = Saved[0];
		Drawing::RedShiftRight = Saved[1];
		Drawing::GreenShiftLeft = Saved[2];
		Drawing::GreenShiftRight = Saved[3];
		Drawing::BlueShiftLeft = Saved[4];
		Drawing::BlueShiftRight = Saved[5];
	}
	int Saved[6] = {Drawing::RedShiftLeft, Drawing::RedShiftRight, Drawing::GreenShiftLeft, Drawing::GreenShiftRight,
		Drawing::BlueShiftLeft, Drawing::BlueShiftRight};
};

void TestDrawLine()
{
	Shifts shifts;
	BitFont * const savedFont = BitFont::Instance;

	// No picture: nothing.
	MovieSubtitles subtitles;
	SubTitle line;
	line.SetText(Wide("AA").c_str());
	subtitles.DrawLine(&line);
	Check("draw: no picture", Same(subtitles.Drawn, 0, 0, 0, 0));

	// No font (FIX SubtitleDrawNoFont): the old place cleared, nothing
	// more. The default build calls through the null font.
	FillSurface fills;
	subtitles.Picture = &fills;
	if constexpr (Fixes::Enabled) {
		subtitles.Drawn = RectangleStruct{1, 2, 3, 4};
		BitFont::Instance = nullptr;
		subtitles.DrawLine(&line);
		Check("draw: no font", fills.Fills.size() == 1 && Same(fills.Fills[0], 1, 2, 3, 4)
			&& Same(subtitles.Drawn, 1, 2, 3, 4) && Same(subtitles.Previous, 0, 0, 0, 0));
	}

	// A font whose 'A' is 3 pixels wide, one row high (the left three
	// bits), lines 10 apart.
	BitFont font;
	unsigned short table[0x42] = {};
	table[0x41] = 1;
	unsigned char glyphs[2] = {3, 0xE0};
	BitFont::InternalData shape{3, 1, 1, 10, 1, 2, table, glyphs, 1};
	W15aFont::Own(font, shape, sizeof(glyphs), 0x42);
	font.GlyphRowBytes = 1;
	font.LineHeight = 10;
	BitFont::Instance = &font;
	int textWidth = 0;
	int textHeight = 0;
	font.GetTextDimension(line.Text, &textWidth, &textHeight, 640);
	Check("draw: the text's size", textWidth == 6 && textHeight == 10);

	BSurface picture(640, 255);
	picture.Fill(0);
	subtitles.Picture = &picture;
	subtitles.Drawn = RectangleStruct{0, 0, 0, 0};
	subtitles.Previous = RectangleStruct{9, 9, 9, 9};
	line.Color = 0xFF8040;
	// Centred: (640 - 6) / 2 = 317; row 15: (15 - 1) * 10 = 140. The colour
	// 0xFF >> 3 << 11 | 0x80 >> 2 << 5 | 0x40 >> 3 = 0xF800 | 0x400 | 8.
	subtitles.DrawLine(&line);
	Check("draw: centred", Same(subtitles.Drawn, 317, 140, 6, 10) && Same(subtitles.Previous, 0, 0, 0, 0));
	// The bounds given, {0, 0, 640, 255}, cut to the surface when the text
	// printer locks it: right and bottom 639 and 254.
	Check("draw: the font set", font.Color == 0xFC08 && font.Bounds.Left == 0 && font.Bounds.Top == 0
		&& font.Bounds.Right == 639 && font.Bounds.Bottom == 254);
	auto * pixels = static_cast<unsigned short *>(picture.Lock(0, 0));
	Check("draw: the glyphs", pixels[140 * 640 + 317] == 0xFC08 && pixels[140 * 640 + 319] == 0xFC08
		&& pixels[140 * 640 + 320] == 0xFC08 && pixels[140 * 640 + 322] == 0xFC08 && pixels[140 * 640 + 323] == 0
		&& pixels[140 * 640 + 316] == 0 && pixels[141 * 640 + 317] == 0);
	picture.Unlock();

	// Right on row 1: 640 - 6 = 634, y 0; the old line's place cleared.
	line.Align = SubTitle::Right;
	line.Row = 1;
	subtitles.DrawLine(&line);
	pixels = static_cast<unsigned short *>(picture.Lock(0, 0));
	Check("draw: right", Same(subtitles.Drawn, 634, 0, 6, 10) && Same(subtitles.Previous, 317, 140, 6, 10)
		&& pixels[140 * 640 + 317] == 0 && pixels[634] == 0xFC08 && pixels[639] == 0xFC08);
	picture.Unlock();
	// Left on row 3: x 0, y 20.
	line.Align = SubTitle::Left;
	line.Row = 3;
	subtitles.DrawLine(&line);
	Check("draw: left", Same(subtitles.Drawn, 0, 20, 6, 10));
	// 107 glyphs, 321 pixels: (640 - 321) / 2 = 159.
	line.Align = SubTitle::Center;
	line.Row = 2;
	std::u16string const wide(107, u'A');
	line.SetText(wide.c_str());
	subtitles.DrawLine(&line);
	Check("draw: an odd width", Same(subtitles.Drawn, 159, 10, 321, 10));
	// No text: no size (GetTextDimension answers 0 x 0), centred at 320.
	line.SetText(nullptr);
	subtitles.DrawLine(&line);
	Check("draw: no text", Same(subtitles.Drawn, 320, 10, 0, 0));

	BitFont::Instance = savedFont;
	subtitles.Picture = nullptr;
}

// --- The vectors of lines -------------------------------------------------------

void TestVectors()
{
	SubTitle a;
	SubTitle b;
	SubTitle c;
	DynamicVectorClass<SubTitle *> * const lines = new DynamicVectorClass<SubTitle *>(0, nullptr);
	Check("vector: made", lines->Capacity == 0 && lines->Count == 0 && lines->CapacityIncrement == 10);
	lines->AddItem(&a);
	lines->AddItem(&b);
	Check("vector: grown", lines->Capacity == 10 && lines->Count == 2);
	Check("vector: find", lines->FindItemIndex(&b) == 1 && lines->FindItemIndex(&c) == -1);
	Check("vector: item and index", lines->GetItem(1) == &b && lines->GetItemIndex(&lines->Items[1]) == 1);
	Check("vector: capacity cut", lines->SetCapacity(1, nullptr) && lines->Count == 1 && lines->Capacity == 1);
	VectorClass<SubTitle *> plain(2, nullptr);
	plain.Items[0] = &a;
	plain.Items[1] = &c;
	Check("vector: plain", plain.FindItemIndex(&c) == 1 && plain.GetItemIndex(&plain.Items[0]) == 0
		&& plain.GetItem(1) == &c);
	VectorClass<SubTitle *> same(2, nullptr);
	same.Items[0] = &a;
	same.Items[1] = &c;
	Check("vector: equal", plain == same);
	same.Items[1] = &b;
	Check("vector: unequal", !(plain == same));
	Check("vector: plain capacity", plain.SetCapacity(3, nullptr) && plain.Capacity == 3 && plain.Items[1] == &c);
	plain.Clear();
	Check("vector: plain cleared", plain.Capacity == 0 && plain.Items == nullptr);
	lines->Clear();
	Check("vector: cleared", lines->Count == 0 && lines->Capacity == 0);
	delete lines;
}

} // namespace

int main()
{
	// The test's files in a directory of its own: the subtitles file has a
	// fixed name that other tests write too.
	mkdir("w16v_subtitles.d", 0755);
	if (chdir("w16v_subtitles.d") != 0) {
		std::printf("FAIL cannot enter w16v_subtitles.d\n");
		return 1;
	}

	// VERIFIES 0x6C9900
	// VERIFIES 0x6C9930
	// VERIFIES 0x6C9940
	// VERIFIES 0x6C9960
	TestSubTitle();
	// VERIFIES 0x6CA5A0
	TestParseTime();
	// VERIFIES 0x6CA670
	// VERIFIES 0x6CA6A0
	TestReadPosition();
	// VERIFIES 0x6CA310
	TestParseLine();
	// VERIFIES 0x6CA940
	TestReadLine();
	// VERIFIES 0x6C9EC0
	// VERIFIES 0x6C9F10
	TestFindMovie();
	// VERIFIES 0x6C99D0
	// VERIFIES 0x6C9B40
	TestLoad();
	// VERIFIES 0x6C9AE0
	TestFree();
	// VERIFIES 0x6C9C60
	// VERIFIES 0x6C9D20
	// VERIFIES 0x6C9D30
	TestUpdate();
	// VERIFIES 0x6C9D40
	TestDrawLine();
	// VERIFIES 0x6CABA0
	// VERIFIES 0x6CA7C0
	// VERIFIES 0x6CA7F0
	// VERIFIES 0x6CA810
	// VERIFIES 0x6CA820
	// VERIFIES 0x6CA860
	// VERIFIES 0x6CA910
	// VERIFIES 0x6CA9C0
	// VERIFIES 0x6CAA10
	// VERIFIES 0x6CAAC0
	// VERIFIES 0x6CAAF0
	// VERIFIES 0x6CAB30
	// VERIFIES 0x6CAB50
	TestVectors();

	std::remove("subtitlemd.txt");
	if (chdir("..") == 0) {
		rmdir("w16v_subtitles.d");
	}
	return failures == 0 ? 0 : 1;
}
