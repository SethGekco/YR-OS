// INIClass and its nested classes, one pin per line:
// VERIFIES 0x535AA0 (INIClass::INIClass)
// VERIFIES 0x5256F0 (INIClass::~INIClass)
// VERIFIES 0x526B00 (Reset)
// VERIFIES 0x5257C0 (Clear)
// VERIFIES 0x526810 (GetSection)
// VERIFIES 0x526B10 (GetEntry)
// VERIFIES 0x526960 and VERIFIES 0x526A30 (GetKeyCount, char and Wstring)
// VERIFIES 0x526CC0 and VERIFIES 0x526D90 (GetKeyName, char and Wstring)
// VERIFIES 0x528A10 (ReadString)
// VERIFIES 0x528660 and VERIFIES 0x5289E0 (WriteString)
// VERIFIES 0x5276D0 and VERIFIES 0x5278F0 (ReadInteger)
// VERIFIES 0x5275C0 and VERIFIES 0x527640 (WriteInteger)
// VERIFIES 0x5295F0 (ReadBool)
// VERIFIES 0x529560 and VERIFIES 0x5295A0 (WriteBool)
// VERIFIES 0x5283D0 (ReadDouble) and VERIFIES 0x5285B0 (WriteDouble)
// VERIFIES 0x529880 and VERIFIES 0x529A30 (ReadPoint2D)
// VERIFIES 0x5297E0 and VERIFIES 0x529820 (Write2Integers)
// VERIFIES 0x529CA0 (ReadPoint3D)
// VERIFIES 0x527CC0 and VERIFIES 0x527F20 (Read4Integers)
// VERIFIES 0x527C10 (Write4Integers)
// VERIFIES 0x52A760 (ReadTime) and VERIFIES 0x52A940 (WriteTime)
// VERIFIES 0x528F00 (ReadUnicodeString)
// VERIFIES 0x528E00 and VERIFIES 0x528ED0 (WriteUnicodeString)
// VERIFIES 0x5271E0 (WriteTextBlock)
// VERIFIES 0x526470 (Save)
// VERIFIES 0x52A9E0 (ScanLineCursors) and VERIFIES 0x52AA90 (StripComments)
// VERIFIES 0x52AF00 (INIEntry::INIEntry)
// VERIFIES 0x52AAF0 and VERIFIES 0x52AD50 (INIEntry::~INIEntry)
// VERIFIES 0x52AB80 and VERIFIES 0x52AE00 (INISection::~INISection)
// VERIFIES 0x52AF50 and VERIFIES 0x52AFC0 (List<INIEntry> ctor and dtor)
// The file is built in memory with the writers and read back; expected
// texts and numbers worked out by hand from the pseudocode (the text-block
// split and the Save output also checked with a small Python model).
#include "ini/iniclass.h"

#include "runtime/pipe.h"
#include "runtime/wstring.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

bool Same(char const * a, char const * b)
{
	return a != nullptr && b != nullptr && std::strcmp(a, b) == 0;
}

// Reads a string value into a fresh buffer.
std::string Read(INIClass & ini, char const * section, char const * key, char const * defaultValue = "def")
{
	char buffer[128];
	ini.ReadString(section, key, defaultValue, buffer, sizeof(buffer));
	return buffer;
}

// A Pipe that keeps what it is given.
class StringPipe : public Pipe
{
public:
	int End() override { return 0; }
	int Put(void const * source, int length) override
	{
		Text.append(static_cast<char const *>(source), static_cast<std::size_t>(length));
		return length;
	}
	std::string Text;
};

char * Dup(char const * text)
{
	char * copy = static_cast<char *>(std::malloc(std::strlen(text) + 1));
	std::strcpy(copy, text);
	return copy;
}

INIClass::INIComment * Comment(char const * text)
{
	INIClass::INIComment * node = static_cast<INIClass::INIComment *>(::operator new(sizeof(INIClass::INIComment)));
	node->Value = Dup(text);
	node->Next = nullptr;
	return node;
}

} // namespace

int main()
{
	INIClass ini;
	Check("new file has no sections", ini.GetSection("General") == nullptr && ini.GetKeyCount("General") == 0);
	Check("null names refused", !ini.WriteString(nullptr, "k", "v") && !ini.WriteString("s", nullptr, "v"));

	// Writers (the value is stored as given; readers trim).
	Check("write string", ini.WriteString("General", "Name", "  Alpha  "));
	Check("write integer", ini.WriteInteger("General", "Count", 42, 0));
	Check("write hex h", ini.WriteInteger("General", "Hex", 255, 1));
	Check("write hex $", ini.WriteInteger("General", "Dollar", 255, 2));
	Check("write bool", ini.WriteBool("General", "Flag", true));
	Check("write double", ini.WriteDouble("General", "Ratio", 0.5));
	ini.WriteString("General", "Percent", "25%");
	int const two[2] = {3, -4};
	Check("write pair", ini.Write2Integers("General", "Pair", two));
	int const four[4] = {1, 2, 3, 4};
	Check("write quad", ini.Write4Integers("General", "Quad", four));
	Check("write time", ini.WriteTime("General", "Time", (1 * 3600 + 2 * 60 + 3) * 60));
	Check("write unicode", ini.WriteUnicodeString("General", "Wide", u"Hi"));
	ini.WriteString("General", "Triple", "1,2,3");
	ini.WriteString("Other", "Key", "v");

	// Stored texts.
	Check("integer text", Same(ini.GetEntry("General", "Count")->Value, "42"));
	Check("hex h text", Read(ini, "General", "Hex") == "FFh");
	Check("hex $ text", Read(ini, "General", "Dollar") == "$FF");
	Check("bool text", Read(ini, "General", "Flag") == "yes");
	Check("double text", Read(ini, "General", "Ratio") == "0.500000");
	Check("pair text", Read(ini, "General", "Pair") == "3,-4");
	Check("quad text", Read(ini, "General", "Quad") == "1,2,3,4");
	Check("time text", Read(ini, "General", "Time") == "01:02:03");
	Check("unicode text", Read(ini, "General", "Wide") == "48,69,");

	// Sections and keys.
	Check("section found", ini.GetSection("General") != nullptr && Same(ini.GetSection("General")->Name, "General"));
	Check("section missing", ini.GetSection("Nope") == nullptr && ini.GetSection(nullptr) == nullptr);
	Check("key count", ini.GetKeyCount("General") == 12 && ini.GetKeyCount("Other") == 1 && ini.GetKeyCount("Nope") == 0);
	Check("key names in file order", Same(ini.GetKeyName("General", 0), "Name") && Same(ini.GetKeyName("General", 11), "Triple"));
	Check("key index out of range", ini.GetKeyName("General", 12) == nullptr && ini.GetKeyName("General", -1) == nullptr);
	Check("entry", ini.GetEntry("General", "Pair") != nullptr && ini.GetEntry("General", "none") == nullptr
		&& ini.GetEntry("Nope", "Pair") == nullptr && ini.GetEntry("General", nullptr) == nullptr);

	// ReadString: trimmed, truncated to the buffer, default when absent.
	{
		char buffer[32];
		Check("read string trims", ini.ReadString("General", "Name", "def", buffer, sizeof(buffer)) == 5 && Same(buffer, "Alpha"));
		Check("read string truncates then trims", ini.ReadString("General", "Name", "def", buffer, 4) == 1 && Same(buffer, "A"));
		Check("read string default", ini.ReadString("General", "none", "def", buffer, sizeof(buffer)) == 3 && Same(buffer, "def"));
		Check("read string missing section", ini.ReadString("Nope", "Name", " d ", buffer, sizeof(buffer)) == 1 && Same(buffer, "d"));
		std::strcpy(buffer, "keep");
		Check("read string tiny buffer", ini.ReadString("General", "Name", "def", buffer, 1) == 0 && Same(buffer, "keep"));
		Check("read string null default", ini.ReadString("General", "none", nullptr, buffer, sizeof(buffer)) == 0 && buffer[0] == '\0');
		Check("read string null buffer", ini.ReadString("General", "Name", "def", nullptr, 8) == 0);
	}

	// ReadInteger: decimal, "$FF", "FFh", not a number.
	Check("read integer", ini.ReadInteger("General", "Count", 7) == 42);
	Check("read hex h", ini.ReadInteger("General", "Hex", 7) == 255);
	Check("read hex $", ini.ReadInteger("General", "Dollar", 7) == 255);
	Check("read integer default", ini.ReadInteger("General", "none", 7) == 7 && ini.ReadInteger("Nope", "Count", 7) == 7);
	Check("read integer from text", ini.ReadInteger("General", "Name", 7) == 0);
	Check("read integer null names", ini.ReadInteger(nullptr, "Count", 7) == 7 && ini.ReadInteger("General", nullptr, 7) == 7);

	// ReadBool: first letter, case-insensitive.
	Check("read bool", ini.ReadBool("General", "Flag", false));
	ini.WriteString("General", "Off", "False");
	Check("read bool false", !ini.ReadBool("General", "Off", true));
	ini.WriteString("General", "One", "1");
	Check("read bool digit", ini.ReadBool("General", "One", false));
	Check("read bool default", ini.ReadBool("General", "none", true) && !ini.ReadBool("General", "none", false));
	Check("read bool other text", ini.ReadBool("General", "Name", true));

	// ReadDouble: single precision, percent.
	Check("read double", ini.ReadDouble("General", "Ratio", 1.0) == 0.5);
	Check("read percent", std::fabs(ini.ReadDouble("General", "Percent", 1.0) - 0.25) < 1e-12);
	Check("read double default", ini.ReadDouble("General", "none", 1.5) == 1.5);
	ini.WriteString("General", "Third", "0.1");
	Check("read double has float precision", ini.ReadDouble("General", "Third", 0.0) == static_cast<double>(0.1f));

	// Points.
	{
		Point2D point{};
		Point2D fallback{9, 9};
		ini.ReadPoint2D(point, "General", "Pair", fallback);
		Check("read point", point.X == 3 && point.Y == -4);
		ini.ReadPoint2D(point, "General", "none", fallback);
		Check("read point default", point.X == 9 && point.Y == 9);
		ini.ReadPoint2D(point, "General", nullptr, fallback);
		Check("read point null key", point.X == 9 && point.Y == 9);
		CoordStruct coords{};
		CoordStruct fallback3{7, 8, 9};
		ini.ReadPoint3D(coords, "General", "Triple", fallback3);
		Check("read point 3d", coords.X == 1 && coords.Y == 2 && coords.Z == 3);
		ini.ReadPoint3D(coords, "Nope", "Triple", fallback3);
		Check("read point 3d default", coords.X == 7 && coords.Y == 8 && coords.Z == 9);
		int quad[4] = {};
		int const defaults[4] = {5, 6, 7, 8};
		ini.Read4Integers(quad, "General", "Quad", defaults);
		Check("read quad", quad[0] == 1 && quad[1] == 2 && quad[2] == 3 && quad[3] == 4);
		// A missing key reads the built-in text "0,0,0,0", not the defaults;
		// those are used only for a null name (and for what a short text
		// leaves out).
		ini.Read4Integers(quad, "General", "none", defaults);
		Check("read quad missing gives zeros", quad[0] == 0 && quad[1] == 0 && quad[2] == 0 && quad[3] == 0);
		ini.Read4Integers(quad, "General", nullptr, defaults);
		Check("read quad null key gives the defaults", quad[0] == 5 && quad[3] == 8);
		ini.WriteString("General", "Half", "11,12");
		ini.Read4Integers(quad, "General", "Half", defaults);
		Check("read quad partial keeps defaults", quad[0] == 11 && quad[1] == 12 && quad[2] == 7 && quad[3] == 8);
	}

	// Time: hh:mm:ss in sixtieths.
	Check("read time", ini.ReadTime("General", "Time", 0) == (1 * 3600 + 2 * 60 + 3) * 60);
	Check("read time default", ini.ReadTime("General", "none", 5) == 5);

	// Unicode.
	{
		WideChar wide[8] = {u'x', u'x', u'x', u'x', u'x', u'x', u'x', u'x'};
		Check("read unicode", ini.ReadUnicodeString("General", "Wide", u"d", wide, 8) == 2 && wide[0] == u'H' && wide[1] == u'i' && wide[2] == 0);
		Check("read unicode default", ini.ReadUnicodeString("General", "none", u"xyz", wide, 8) == 3 && wide[2] == u'z' && wide[3] == 0 && wide[7] == 0);
		// A full buffer: the original terminates one unit past it; here the
		// last unit becomes the terminator instead.
		Check("read unicode full buffer", ini.ReadUnicodeString("General", "Wide", u"d", wide, 2) == 1 && wide[0] == u'H' && wide[1] == 0);
		WideChar const high[2] = {static_cast<WideChar>(0x8000), 0};
		ini.WriteUnicodeString("General", "High", high);
		Check("write unicode sign-extends", Read(ini, "General", "High") == "ffff8000,");
		Check("read unicode back", ini.ReadUnicodeString("General", "High", u"", wide, 8) == 1 && wide[0] == static_cast<WideChar>(0x8000));
		Check("write unicode null", !ini.WriteUnicodeString("General", "Null", nullptr));
	}

	// The section cache compares the pointer of the name, not its text.
	{
		char name[16];
		std::strcpy(name, "General");
		Check("cache primed", ini.ReadInteger(name, "Count", -1) == 42);
		std::strcpy(name, "Other");
		Check("same pointer, new text: cached section", ini.ReadInteger(name, "Count", -1) == 42);
		ini.Reset();
		Check("after Reset the text counts", ini.ReadInteger(name, "Count", -1) == -1);
		char other[16];
		std::strcpy(other, "Other");
		Check("other buffer, same text", Read(ini, other, "Key") == "v");
	}

	// Clear: one entry, then one section, then everything.
	// 17 entries by now: the twelve above plus Off, One, Third, Half, High.
	Check("clear entry", ini.Clear("General", "Hex") && ini.GetKeyCount("General") == 16 && ini.ReadInteger("General", "Hex", 7) == 7);
	Check("clear missing entry", ini.Clear("General", "Hex") && ini.Clear("Nope", "Hex"));
	Check("empty value deletes", ini.WriteString("General", "Count", "") && ini.GetKeyCount("General") == 15 && ini.GetEntry("General", "Count") == nullptr);
	Check("null value deletes", ini.WriteString("General", "Dollar", nullptr) && ini.GetKeyCount("General") == 14);
	Check("replace moves to the end", ini.WriteString("General", "Name", "Beta") && ini.GetKeyCount("General") == 14
		&& Same(ini.GetKeyName("General", 0), "Flag") && Same(ini.GetKeyName("General", 13), "Name") && Read(ini, "General", "Name") == "Beta");
	Check("clear section", ini.Clear("Other", nullptr) && ini.GetSection("Other") == nullptr && ini.GetSection("General") != nullptr);
	Check("clear all", ini.Clear(nullptr, nullptr) && ini.GetSection("General") == nullptr && ini.GetKeyCount("General") == 0);
	Check("write after clear", ini.WriteString("General", "Again", "1") && ini.GetKeyCount("General") == 1);

	// Wstring overloads.
	{
		Wstring section("General");
		Wstring key("Again");
		Wstring value("two");
		Check("wstring write", ini.WriteString(section, key, value) && Read(ini, "General", "Again") == "two");
		Check("wstring key count", ini.GetKeyCount(section) == 1);
		Check("wstring key name", ini.GetKeyName(section, 0) == "Again");
		Check("wstring key name missing", ini.GetKeyName(section, 5) == "");
		Wstring number("Number");
		Check("wstring write integer", ini.WriteInteger(section, number, 31, 1) && Read(ini, "General", "Number") == "1Fh");
		Check("wstring read integer", ini.ReadInteger(section, number, 0) == 31);
		Wstring flag("Flag");
		Check("wstring write bool", ini.WriteBool(section, flag, false) && Read(ini, "General", "Flag") == "no");
		Wstring pair("Pair");
		Check("wstring write pair", ini.Write2Integers(section, pair, two));
		Point2D point{};
		Point2D fallback{1, 1};
		ini.ReadPoint2D(point, section, pair, fallback);
		Check("wstring read pair", point.X == 3 && point.Y == -4);
		int quad[4] = {};
		int const defaults[4] = {5, 6, 7, 8};
		Wstring missing("missing");
		ini.Read4Integers(quad, section, missing, defaults);
		Check("wstring read quad missing gives zeros", quad[1] == 0);
		Wstring quadKey("Quad");
		ini.Write4Integers("General", "Quad", four);
		ini.Read4Integers(quad, section, quadKey, defaults);
		Check("wstring read quad", quad[0] == 1 && quad[3] == 4);
		WideWstring wide;
		wide.Buffer = new WideChar[3]{u'O', u'k', 0};
		Wstring wideKey("Wide");
		Check("wstring write unicode", ini.WriteUnicodeString(section, wideKey, wide) && Read(ini, "General", "Wide") == "4f,6b,");
	}

	// WriteTextBlock: numbered lines of at most 75 characters, cut at a
	// blank; the model gives two lines for this text.
	{
		INIClass block;
		block.WriteString("Text", "old", "x");
		Check("text block", block.WriteTextBlock("Text",
			"The quick brown fox jumps over the lazy dog and keeps running far beyond the edge of the line, then stops."));
		Check("text block replaces the section", block.GetKeyCount("Text") == 2 && block.GetEntry("Text", "old") == nullptr);
		Check("text block line 1", Read(block, "Text", "1") == "The quick brown fox jumps over the lazy dog and keeps running far beyond");
		Check("text block line 2", Read(block, "Text", "2") == "the edge of the line, then stops.");
		Check("text block short", block.WriteTextBlock("Text", "short") && block.GetKeyCount("Text") == 1 && Read(block, "Text", "1") == "short");
		Check("text block unbreakable", block.WriteTextBlock("Text", std::string(80, 'x').c_str()) && block.GetKeyCount("Text") == 0);
		Check("text block null", block.WriteTextBlock("Text", nullptr) && block.GetKeyCount("Text") == 0);
	}

	// Save: "\r\n" line ends, a blank line before a section without
	// comments, indentation from the entry cursors.
	{
		INIClass file;
		file.WriteString("A", "k1", "v1");
		file.WriteString("A", "k2", "v2");
		file.WriteString("B", "x", "y");
		StringPipe plain;
		Check("save plain count", file.Save(plain) == 31);
		Check("save plain text", plain.Text == "[A]\r\nk1=v1\r\nk2=v2\r\n\r\n[B]\r\nx=y\r\n");

		INIClass::INISection * a = file.GetSection("A");
		a->Comments = Comment("; top");
		INIClass::INIEntry * k1 = file.GetEntry("A", "k1");
		k1->PreIndentCursor = 6;
		k1->PostIndentCursor = 10;
		k1->CommentString = Dup("note");
		k1->CommentCursor = 16;
		file.GetSection("B")->Comments = Comment("; b");
		file.LineComments = Comment("; end");
		StringPipe decorated;
		Check("save decorated count", file.Save(decorated) == 64);
		Check("save decorated text", decorated.Text == "; top\r\n[A]\r\nk1    =   v1    ;note\r\nk2=v2\r\n; b\r\n[B]\r\nx=y\r\n; end\r\n");

		// Rewriting the entry keeps its comments and columns.
		file.WriteString("A", "k1", "new");
		StringPipe rewritten;
		file.Save(rewritten);
		Check("rewrite keeps the columns", rewritten.Text.find("k2=v2\r\nk1    =   new   ;note\r\n") != std::string::npos);

		// Padding is capped at 256 spaces.
		file.GetEntry("A", "k2")->PreIndentCursor = 1000;
		StringPipe capped;
		file.Save(capped);
		Check("padding capped", capped.Text.find("k2" + std::string(256, ' ') + "=v2\r\n") != std::string::npos);
	}

	// ScanLineCursors and StripComments.
	{
		int equals = 9;
		int value = 9;
		int comment = 9;
		char * rest = INIClass::ScanLineCursors("Key  = Value ; comment", equals, value, comment);
		Check("cursors", equals == 5 && value == 7 && comment == 13 && Same(rest, " comment"));
		rest = INIClass::ScanLineCursors("\tK=V", equals, value, comment);
		Check("cursors with a tab", equals == 9 && value == 10 && comment == 0 && rest == nullptr);
		rest = INIClass::ScanLineCursors("plain", equals, value, comment);
		Check("cursors without marks", equals == 0 && value == 0 && comment == 0 && rest == nullptr);
		rest = INIClass::ScanLineCursors("=x", equals, value, comment);
		Check("cursors at the start", equals == 0 && value == 1 && comment == 0);
		rest = INIClass::ScanLineCursors("a=b=c", equals, value, comment);
		Check("first equals counts", equals == 1 && value == 2);
		rest = INIClass::ScanLineCursors("", equals, value, comment);
		Check("empty line", equals == 0 && value == 0 && comment == 0 && rest == nullptr);

		char line[32];
		std::strcpy(line, "abc ; def");
		INIClass::StripComments(line);
		Check("strip comment", Same(line, "abc"));
		std::strcpy(line, "  x ");
		INIClass::StripComments(line);
		Check("strip without comment leaves blanks", Same(line, "  x "));
		std::strcpy(line, ";only");
		INIClass::StripComments(line);
		Check("strip whole line", Same(line, ""));
		INIClass::StripComments(nullptr);
	}

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
