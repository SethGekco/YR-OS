// VERIFIES 0x526950 (INIClass::Section_Count)
// VERIFIES 0x5272B0 (INIClass::ReadTextBlock)
// VERIFIES 0x527B90 (INIClass::WriteClassID)
// VERIFIES 0x527C60 (INIClass::Write4Integers, Wstring)
// VERIFIES 0x528170 (INIClass::WriteHex)
// VERIFIES 0x5281C0 (INIClass::WriteHex, Wstring)
// VERIFIES 0x528220 (INIClass::ReadHex)
// VERIFIES 0x528600 (INIClass::WriteDouble, Wstring)
// VERIFIES 0x529350 (INIClass::ReadStringtableEntry with a default label)
// VERIFIES 0x529BF0 (INIClass::WritePoint3D)
// VERIFIES 0x529C40 (INIClass::WritePoint3D, Wstring)
// VERIFIES 0x529E70 (INIClass::ReadPoint3D, Wstring)
// VERIFIES 0x52A040 (INIClass::WriteFloatPoint3D)
// VERIFIES 0x52A0A0 (INIClass::WriteFloatPoint3D, Wstring)
// VERIFIES 0x52A110 (INIClass::ReadFloatPoint3D)
// VERIFIES 0x52A2F0 (INIClass::ReadFloatPoint3D, Wstring)
// VERIFIES 0x52A4D0 (INIClass::INISection::Find_Entry)
// VERIFIES 0x52A610 (INIClass::PutPKey)
// VERIFIES 0x52AAC0 (INIClass::Is_Section_Line)
// VERIFIES 0x52B6A0 (IndexClass comparator of the entry index)
// VERIFIES 0x52B720 (IndexClass comparator of the section index)
//
// INIClass's readers and writers found between the functions (wave 25b,
// middle range). The file is built in memory with the writers and read
// back; expected texts and numbers by hand from the pseudocode. PutPKey's
// encoders are the upper range's real PKey ones.
#include "ini/iniclass.h"

#include "runtime/indexclass.h"
#include "runtime/pkey.h"
#include "runtime/wstring.h"
#include "text/stringtable.h"

#include <climits>
#include <cstdint>
#include <cstdio>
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

std::string Value(INIClass & ini, char const * section, char const * key)
{
	char buffer[256];
	ini.ReadString(section, key, "", buffer, sizeof(buffer));
	return buffer;
}

void TestWriters()
{
	INIClass ini;
	Check("sections: none", ini.Section_Count() == 0);
	ini.WriteHex("Numbers", "Hex", 0x1F2E);
	Check("hex: upper case, bare", Value(ini, "Numbers", "Hex") == "1F2E");
	Check("sections: one", ini.Section_Count() == 1);
	Wstring numbers("Numbers");
	Wstring hexKey("Hex2");
	ini.WriteHex(numbers, hexKey, -1);
	Check("hex Wstring: a negative as 32 bits", Value(ini, "Numbers", "Hex2") == "FFFFFFFF");
	Check("read hex", ini.ReadHex("Numbers", "Hex", 5) == 0x1F2E);
	Check("read hex: missing key, the default", ini.ReadHex("Numbers", "None", 5) == 5);
	Check("read hex: missing section, the default", ini.ReadHex("Missing", "Hex", 7) == 7);
	Check("read hex: no names, the default", ini.ReadHex(nullptr, "Hex", 9) == 9 && ini.ReadHex("Numbers", nullptr, 9) == 9);
	ini.WriteString("Numbers", "Word", "zz");
	Check("read hex: not hexadecimal, the default", ini.ReadHex("Numbers", "Word", 3) == 3);

	Wstring fourKey("Four");
	int const four[4] = {1, -2, 3, 40};
	ini.Write4Integers(numbers, fourKey, four);
	Check("four Wstring", Value(ini, "Numbers", "Four") == "1,-2,3,40");

	Wstring doubleKey("Double");
	ini.WriteDouble(numbers, doubleKey, 2.5);
	Check("double Wstring", Value(ini, "Numbers", "Double") == "2.500000");

	CoordStruct const point{10, -20, 30};
	ini.WritePoint3D("Points", "P", &point);
	Check("point3D", Value(ini, "Points", "P") == "10,-20,30");
	Wstring points("Points");
	Wstring pointKey("Q");
	ini.WritePoint3D(points, pointKey, &point);
	Check("point3D Wstring", Value(ini, "Points", "Q") == "10,-20,30");

	float const floats[3] = {1.5f, -0.25f, 3.0f};
	ini.WriteFloatPoint3D("Floats", "F", floats);
	Check("float point", Value(ini, "Floats", "F") == "1.500000,-0.250000,3.000000");
	Wstring floatSection("Floats");
	Wstring floatKey("G");
	ini.WriteFloatPoint3D(floatSection, floatKey, floats);
	Check("float point Wstring", Value(ini, "Floats", "G") == "1.500000,-0.250000,3.000000");

	ClassID const id{0x4A582742u, 0x9839, 0x11D1, {0xB7, 0x09, 0x00, 0xA0, 0x24, 0xDD, 0xAF, 0xD1}};
	Check("class id written", ini.WriteClassID("Ids", "Hover", &id));
	Check("class id text", Value(ini, "Ids", "Hover") == "{4A582742-9839-11D1-B709-00A024DDAFD1}");
	ClassID const none{};
	ClassID const back = ini.ReadClassID("Ids", "Hover", none);
	Check("class id read back", std::memcmp(&back, &id, sizeof(id)) == 0);
	Check("sections: four", ini.Section_Count() == 4);
}

void TestReaders()
{
	INIClass ini;
	ini.WriteString("P", "Full", "4,5,6");
	ini.WriteString("P", "Short", "4");
	Wstring p("P");
	Wstring full("Full");
	Wstring missing("Missing");
	CoordStruct def{7, 8, 9};
	CoordStruct got{0, 0, 0};
	ini.ReadPoint3D(got, p, full, def);
	Check("point3D Wstring: read", got.X == 4 && got.Y == 5 && got.Z == 6);
	ini.ReadPoint3D(got, p, missing, def);
	Check("point3D Wstring: the default", got.X == 7 && got.Y == 8 && got.Z == 9);
	Wstring shortKey("Short");
	ini.ReadPoint3D(got, p, shortKey, def);
	// The rest of a short text: the default's address (truncated) in Y
	// and the uninitialized word, 0 here, in Z.
	Check("point3D Wstring: a short text", got.X == 4
		&& got.Y == static_cast<int>(reinterpret_cast<std::uintptr_t>(&def)) && got.Z == 0);

	ini.WriteString("F", "Full", "1.5,2.5,-3");
	ini.WriteString("F", "Short", "1.5");
	float const fdef[3] = {9.0f, 8.0f, 7.0f};
	float out[3] = {0, 0, 0};
	ini.ReadFloatPoint3D(out, "F", "Full", fdef);
	Check("float point: read", out[0] == 1.5f && out[1] == 2.5f && out[2] == -3.0f);
	ini.ReadFloatPoint3D(out, "F", "Missing", fdef);
	Check("float point: the default", out[0] == 9.0f && out[1] == 8.0f && out[2] == 7.0f);
	ini.ReadFloatPoint3D(out, "Nowhere", "Full", fdef);
	Check("float point: no section, the default", out[0] == 9.0f && out[2] == 7.0f);
	// A short text leaves the words of the slots: Z the default's address.
	ini.ReadFloatPoint3D(out, "F", "Short", fdef);
	unsigned zBits;
	std::memcpy(&zBits, &out[2], sizeof(zBits));
	Check("float point: a short text", out[0] == 1.5f
		&& zBits == static_cast<unsigned>(reinterpret_cast<std::uintptr_t>(fdef)));
	Wstring f("F");
	ini.ReadFloatPoint3D(out, f, full, fdef);
	Check("float point Wstring: read", out[0] == 1.5f && out[1] == 2.5f && out[2] == -3.0f);
	ini.ReadFloatPoint3D(out, f, missing, fdef);
	Check("float point Wstring: the default", out[0] == 9.0f && out[1] == 8.0f && out[2] == 7.0f);
	ini.ReadFloatPoint3D(out, f, shortKey, fdef);
	unsigned yBits;
	std::memcpy(&yBits, &out[1], sizeof(yBits));
	Check("float point Wstring: a short text", out[0] == 1.5f
		&& yBits == static_cast<unsigned>(reinterpret_cast<std::uintptr_t>(fdef)) && out[2] == 0.0f);

	INIClass::INISection * const section = ini.GetSection("P");
	Check("find entry: by name", section != nullptr && section->Find_Entry("Full") != nullptr
		&& std::strcmp(section->Find_Entry("Full")->Value, "4,5,6") == 0);
	Check("find entry: missing and null", section->Find_Entry("Gone") == nullptr && section->Find_Entry(nullptr) == nullptr);

	Check("section line", INIClass::Is_Section_Line("[General]") && INIClass::Is_Section_Line(" \t[A]x"));
	Check("section line: not one", !INIClass::Is_Section_Line("[Open") && !INIClass::Is_Section_Line("x[A]")
		&& !INIClass::Is_Section_Line("") && !INIClass::Is_Section_Line(nullptr));
}

void TestTextBlock()
{
	INIClass ini;
	ini.WriteTextBlock("Text", "The quick brown fox");
	char buffer[64];
	std::memset(buffer, 'x', sizeof(buffer));
	int const length = ini.ReadTextBlock("Text", buffer, sizeof(buffer));
	Check("text block: back", length == 19 && std::strcmp(buffer, "The quick brown fox") == 0);
	ini.WriteString("Lines", "1", "abc");
	ini.WriteString("Lines", "2", "defg");
	ini.WriteString("Lines", "3", "hi");
	Check("text block: joined with spaces", ini.ReadTextBlock("Lines", buffer, sizeof(buffer)) == 11
		&& std::strcmp(buffer, "abc defg hi") == 0);
	// Six characters: "abc", the space, then "d" (two left, one for the
	// terminator); the loop ends with one left.
	Check("text block: cut", ini.ReadTextBlock("Lines", buffer, 6) == 5 && std::strcmp(buffer, "abc d") == 0);
	Check("text block: no section", ini.ReadTextBlock("None", buffer, sizeof(buffer)) == 0 && buffer[0] == '\0');
	buffer[0] = 'q';
	Check("text block: size 1 empties", ini.ReadTextBlock("Lines", buffer, 1) == 0 && buffer[0] == '\0');
	buffer[0] = 'q';
	Check("text block: size 0 leaves it", ini.ReadTextBlock("Lines", buffer, 0) == 0 && buffer[0] == 'q');
}

bool WideEquals(WideChar const * text, char16_t const * expected)
{
	for (; *text == *expected; ++text, ++expected) {
		if (*text == 0) {
			return true;
		}
	}
	return false;
}

WideChar * WideCopy(char16_t const * text)
{
	std::size_t n = 0;
	while (text[n] != 0) {
		++n;
	}
	WideChar * copy = new WideChar[n + 1];
	for (std::size_t i = 0; i <= n; ++i) {
		copy[i] = text[i];
	}
	return copy;
}

void SetLabel(CSFLabel & label, char const * name, int index)
{
	std::memset(&label, 0, sizeof(label));
	std::strcpy(label.Name, name);
	label.NumValues = 1;
	label.FirstValueIndex = index;
}

// A table of two labels (sorted as _stricmp sorts them).
void TestStringtable()
{
	CSFLabel * const labels = new CSFLabel[2];
	SetLabel(labels[0], "GUI:Cancel", 0);
	SetLabel(labels[1], "GUI:Ok", 1);
	WideChar ** const values = new WideChar *[2];
	values[0] = WideCopy(u"Cancel");
	values[1] = WideCopy(u"Okay");
	char ** const extras = new char *[2];
	extras[0] = nullptr;
	extras[1] = nullptr;
	StringTable::Labels = labels;
	StringTable::Values = values;
	StringTable::ExtraValues = extras;
	StringTable::LabelCount = 2;
	StringTable::ValueCount = 2;
	StringTable::MaxLabelLen = 10;
	StringTable::IsLoaded = true;

	INIClass ini;
	ini.WriteString("Names", "Label", "GUI:Ok");
	WideChar buffer[64];
	int length = ini.ReadStringtableEntry("Names", "Label", buffer, "GUI:Cancel", 64);
	Check("stringtable: the label read", WideEquals(buffer, u"Okay") && length == 4);
	length = ini.ReadStringtableEntry("Names", "Gone", buffer, "GUI:Cancel", 64);
	Check("stringtable: the default label", WideEquals(buffer, u"Cancel") && length == 6);
	ini.ReadStringtableEntry("Nowhere", "Label", buffer, "GUI:Cancel", 64);
	Check("stringtable: no section, the default label", WideEquals(buffer, u"Cancel"));
	ini.ReadStringtableEntry(nullptr, "Label", buffer, "GUI:Cancel", 64);
	Check("stringtable: no section name, the default label", WideEquals(buffer, u"Cancel"));
	// wcsncpy of the size, the last unit then 0.
	length = ini.ReadStringtableEntry("Names", "Label", buffer, "GUI:Cancel", 3);
	Check("stringtable: cut to the size", length == 2 && WideEquals(buffer, u"Ok"));
	StringTable::Unload();
}

void TestPutPKey()
{
	// The real encoders (0x631FC0, 0x631FE0, runtime/pkey.cpp): each number
	// as a DER INTEGER of its shortest signed bytes. Modulus 0x41 gives
	// 02 01 41, exponent 0x0101 gives 02 02 01 01 (by hand).
	INIClass ini;
	PKey key;
	key.Modulus[0] = 0x41;  // the low byte of the first (low) dword
	key.Exponent[0] = 0x01;
	key.Exponent[1] = 0x01;
	Check("put key: true", ini.PutPKey(key));
	unsigned char block[16] = {};
	Check("put key: the modulus as [PublicKey]", ini.ReadUUBlock("PublicKey", block, sizeof(block)) == 3
		&& block[0] == 2 && block[1] == 1 && block[2] == 0x41);
	Check("put key: the exponent as [PrivateKey]", ini.ReadUUBlock("PrivateKey", block, sizeof(block)) == 4
		&& block[0] == 2 && block[1] == 2 && block[2] == 0x01 && block[3] == 0x01);
}

template<class T>
void TestCompare(char const * name)
{
	// Compare is the table's private qsort comparator: pinned through
	// Sort_Table, which sorts by it. Ids that a difference would overflow
	// are ordered as signed values.
	IndexClass<T> index;
	int const ids[] = {9, INT_MIN, 2, INT_MAX, -1, 0, 2};
	for (int id : ids) {
		index.Add_Index(id, T{});
	}
	index.Sort_Table();
	int const sorted[] = {INT_MIN, -1, 0, 2, 2, 9, INT_MAX};
	bool ok = index.Count() == 7 && index.IsSorted;
	for (int i = 0; ok && i < 7; ++i) {
		ok = index.IndexTable[i].ID == sorted[i];
	}
	char what[96];
	std::snprintf(what, sizeof(what), "%s: sorted by signed id", name);
	Check(what, ok);
	std::snprintf(what, sizeof(what), "%s: found after the sort", name);
	Check(what, index.Is_Present(INT_MIN) && index.Is_Present(INT_MAX) && index.Is_Present(2) && !index.Is_Present(3));
}

} // namespace

int main()
{
	TestWriters();
	TestReaders();
	TestTextBlock();
	TestStringtable();
	TestPutPKey();
	TestCompare<INIClass::INIEntry *>("entry index (0x52B6A0)");
	TestCompare<INIClass::INISection *>("section index (0x52B720)");
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
