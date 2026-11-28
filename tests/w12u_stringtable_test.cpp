// The string table is loaded from a CSF file (wave 12b, upper range).
// VERIFIES 0x7346A0
// VERIFIES 0x734990
// VERIFIES 0x6977C0
//
// Expected values by hand from the disassembly. The test writes its own
// CSF files into the working directory and removes them again.
#include "runtime/fixes.h"
#include "session/sessionclass.h"
#include "text/stringtable.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL: %s\n", what);
		++failures;
	}
}

// A CSF file built in memory.
struct Csf
{
	void Int(int value)
	{
		unsigned char bytes[4];
		std::memcpy(bytes, &value, 4);
		Data.insert(Data.end(), bytes, bytes + 4);
	}
	void Header(int version, int labels, int values, int language)
	{
		Int(0x43534620); // " FSC"
		Int(version);
		Int(labels);
		Int(values);
		Int(0);
		Int(language);
	}
	void Label(char const * name, int values)
	{
		Int(0x4C424C20); // " LBL"
		Int(values);
		Int(static_cast<int>(std::strlen(name)));
		Data.insert(Data.end(), name, name + std::strlen(name));
	}
	void Value(std::u16string const & text, char const * extra = nullptr)
	{
		Int(extra != nullptr ? 0x53545257 : 0x53545220); // "WRTS", " RTS"
		Int(static_cast<int>(text.size()));
		for (char16_t c : text) {
			unsigned short const inverted = static_cast<unsigned short>(~c);
			Data.push_back(static_cast<unsigned char>(inverted & 0xFF));
			Data.push_back(static_cast<unsigned char>(inverted >> 8));
		}
		if (extra != nullptr) {
			Int(static_cast<int>(std::strlen(extra)));
			Data.insert(Data.end(), extra, extra + std::strlen(extra));
		}
	}
	void Write(char const * name) const
	{
		std::FILE * const out = std::fopen(name, "wb");
		Check("file written", out != nullptr && std::fwrite(Data.data(), 1, Data.size(), out) == Data.size());
		if (out != nullptr) {
			std::fclose(out);
		}
	}
	std::vector<unsigned char> Data;
};

bool Same(WideChar const * text, std::u16string const & expected)
{
	return text != nullptr && std::u16string(text) == expected;
}

void Reset()
{
	StringTable::Unload();
	for (int i = 0; i < SessionClass::Instance.WaitTexts.Count; ++i) {
		std::free(SessionClass::Instance.WaitTexts.Items[i]);
	}
	SessionClass::Instance.WaitTexts.Clear();
}

void TestLoad()
{
	Csf csf;
	csf.Header(3, 4, 5, 2);
	csf.Label("TXT_ZED", 1);
	csf.Value(u"  Hello   world \n  next\tline  ");
	csf.Label("alpha", 1);
	csf.Value(u"a\t b", "speech");
	csf.Label("b_two", 2);
	csf.Value(u"first ");
	csf.Value(u"second", "");
	csf.Label("TXT_CUSTOM", 1);
	csf.Value(u"Custom");
	csf.Write("w12u_strings.csf");

	Check("load: true", StringTable::LoadFile("w12u_strings.txt"));
	Check("load: the name kept, the path with .csf", std::strcmp(StringTable::FilePath, "w12u_strings.csf") == 0
		&& std::strcmp(StringTable::FileName, "w12u_strings.txt") == 0);
	Check("load: the counts and language 2", StringTable::LabelCount == 4 && StringTable::ValueCount == 5
		&& StringTable::Language == 2 && StringTable::IsLoaded);
	Check("load: the longest name, 10", StringTable::MaxLabelLen == 10);
	Check("load: sorted without case", std::strcmp(StringTable::Labels[0].Name, "alpha") == 0
		&& std::strcmp(StringTable::Labels[1].Name, "b_two") == 0
		&& std::strcmp(StringTable::Labels[2].Name, "TXT_CUSTOM") == 0
		&& std::strcmp(StringTable::Labels[3].Name, "TXT_ZED") == 0);
	Check("load: each label's first value", StringTable::Labels[3].FirstValueIndex == 0
		&& StringTable::Labels[0].FirstValueIndex == 1 && StringTable::Labels[1].FirstValueIndex == 2
		&& StringTable::Labels[1].NumValues == 2 && StringTable::Labels[2].FirstValueIndex == 4);
	Check("load: spaces tidied", Same(StringTable::Values[0], u"Hello world\nnext\tline"));
	Check("load: no space after a tab", Same(StringTable::Values[1], u"a\tb"));
	Check("load: no space at the end", Same(StringTable::Values[2], u"first") && Same(StringTable::Values[3], u"second"));
	Check("load: the extra value kept", StringTable::ExtraValues[1] != nullptr
		&& std::strcmp(StringTable::ExtraValues[1], "speech") == 0);
	Check("load: an empty extra value is none", StringTable::ExtraValues[3] == nullptr
		&& StringTable::ExtraValues[0] == nullptr);
	char * extra = nullptr;
	Check("lookup: found without case", Same(StringTable::LoadString("ALPHA", &extra, "", 0), u"a\tb")
		&& extra != nullptr && std::strcmp(extra, "speech") == 0);
	Check("lookup: the first of two values", Same(StringTable::LoadString("b_two", nullptr, "", 0), u"first"));

	// The session's wait texts: three missing, TXT_CUSTOM found.
	DynamicVectorClass<WideChar *> const & waits = SessionClass::Instance.WaitTexts;
	Check("wait texts: four copies", waits.Count == 4 && Same(waits.Items[0], u"MISSING:'TXT_CWAIT_STAR70'")
		&& Same(waits.Items[2], u"MISSING:'TXT_CWAIT_1170'") && Same(waits.Items[3], u"Custom")
		&& waits.Items[3] != StringTable::Values[4]);

	// Loaded already: true at once, nothing read again.
	Check("again: true, nothing more", StringTable::LoadFile("w12u_other") && waits.Count == 4);
	Reset();
	std::remove("w12u_strings.csf");
}

void TestOld()
{
	// Version 1: language 0. A name longer than 31 characters is cut (FIX
	// StringTableLabelNameBound: the executable copies it on past the
	// name's 0x20 bytes, so the default build is given 31 characters).
	Csf csf;
	csf.Header(1, 1, 1, 7);
	csf.Label(Fixes::Enabled ? "A_LABEL_NAME_OF_FORTY_CHARACTERS_LONG_X" : "A_LABEL_NAME_OF_FORTY_CHARACTER", 1);
	csf.Value(u"x");
	csf.Write("w12u_old.csf");
	Check("old: true", StringTable::LoadFile("w12u_old"));
	Check("old: language 0", StringTable::Language == 0);
	Check("old: the longest length, the name cut to 31", StringTable::MaxLabelLen == (Fixes::Enabled ? 39 : 31)
		&& std::strcmp(StringTable::Labels[0].Name, "A_LABEL_NAME_OF_FORTY_CHARACTER") == 0);
	Reset();
	std::remove("w12u_old.csf");
}

void TestFailures()
{
	// No name: nothing at all.
	Check("no name: false, not loaded", !StringTable::LoadFile(nullptr) && !StringTable::LoadFile("")
		&& !StringTable::IsLoaded);
	// No file: false, but marked loaded (quirk).
	Check("no file: false", !StringTable::LoadFile("w12u_nothing"));
	Check("no file: marked loaded all the same", StringTable::IsLoaded && StringTable::Labels == nullptr);
	Reset();

	// A wrong header tag.
	Csf bad;
	bad.Int(0x12345678);
	for (int i = 0; i < 5; ++i) {
		bad.Int(1);
	}
	bad.Write("w12u_bad.csf");
	Check("bad header: false, no tables", !StringTable::LoadFile("w12u_bad.csf") && StringTable::Labels == nullptr);
	Reset();

	// No labels counted: false.
	Csf empty;
	empty.Header(3, 0, 1, 0);
	empty.Write("w12u_bad.csf");
	Check("no labels: false", !StringTable::LoadFile("w12u_bad.csf") && StringTable::Labels == nullptr);
	Reset();

	// ReadFile by itself: a wrong value tag stops it (what was read stays).
	Csf wrong;
	wrong.Header(3, 2, 2, 0);
	wrong.Label("ONE", 1);
	wrong.Value(u"one");
	wrong.Label("TWO", 1);
	wrong.Int(0x11111111);
	wrong.Write("w12u_bad.csf");
	StringTable::Labels = new CSFLabel[2]();
	StringTable::Values = new WideChar *[2]();
	StringTable::ExtraValues = new char *[2]();
	StringTable::ValueCount = 2;
	Check("read: a wrong tag, false", !StringTable::ReadFile("w12u_bad.csf"));
	Check("read: the first label stays", std::strcmp(StringTable::Labels[0].Name, "ONE") == 0
		&& Same(StringTable::Values[0], u"one") && std::strcmp(StringTable::Labels[1].Name, "TWO") == 0
		&& StringTable::Values[1] == nullptr);
	// Only a header: true.
	Csf bare;
	bare.Header(3, 1, 1, 0);
	bare.Write("w12u_bad.csf");
	Check("read: no labels, true", StringTable::ReadFile("w12u_bad.csf"));
	Check("read: no file, false", !StringTable::ReadFile("w12u_nothing.csf"));
	Reset();
	std::remove("w12u_bad.csf");
}

} // namespace

int main()
{
	TestLoad();
	TestOld();
	TestFailures();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
