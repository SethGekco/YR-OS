// Library Alpha 7's files: the added string tables stringtable00.csf to
// stringtable99.csf and strtbl*.csf (RockPatch_Docs_New_string_tables.htm)
// and ROCKPATCH.MIX opened when it exists.

#include "w10a_world.h"

#include "game/globals.h"
#include "library/alpha7.h"
#include "library/library.h"
#include "mix/mixfileclass.h"
#include "platform/findfile.h"
#include "session/sessionclass.h"
#include "text/stringtable.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <string>
#include <vector>

using namespace W10a;

namespace {

// A CSF file built in memory (as w12u_stringtable_test's).
struct Csf
{
	void Int(int value)
	{
		unsigned char bytes[4];
		std::memcpy(bytes, &value, 4);
		Data.insert(Data.end(), bytes, bytes + 4);
	}
	void Header(int labels)
	{
		Int(0x43534620); // " FSC"
		Int(3);
		Int(labels);
		Int(labels);
		Int(0);
		Int(0);
	}
	void Entry(char const * name, std::u16string const & text, char const * extra = nullptr)
	{
		Int(0x4C424C20); // " LBL"
		Int(1);
		Int(static_cast<int>(std::strlen(name)));
		Data.insert(Data.end(), name, name + std::strlen(name));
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

bool Same(char const * label, std::u16string const & expected)
{
	WideChar const * const text = StringTable::LoadString(label, nullptr, "test", 0);
	return text != nullptr && std::u16string(text) == expected;
}

// The strtbl*.csf the "directory" holds, in the order it gives them.
std::vector<std::string> found;
std::size_t next = 0;
int handle = 0;

void * Find_First(char const * pattern, Platform::FindData * data)
{
	if (std::string(pattern) != "strtbl*.csf" || found.empty()) {
		return Platform::Find_Invalid();
	}
	next = 0;
	std::strcpy(data->FileName, found[next++].c_str());
	data->Attributes = Platform::FILE_ATTRIBUTE_NORMAL;
	return &handle;
}

int Find_Next(void *, Platform::FindData * data)
{
	if (next >= found.size()) {
		return 0;
	}
	std::strcpy(data->FileName, found[next++].c_str());
	data->Attributes = Platform::FILE_ATTRIBUTE_NORMAL;
	return 1;
}

int Find_Close(void *)
{
	return 1;
}

void Reset()
{
	StringTable::Unload();
	for (int i = 0; i < SessionClass::Instance.WaitTexts.Count; ++i) {
		std::free(SessionClass::Instance.WaitTexts.Items[i]);
	}
	SessionClass::Instance.WaitTexts.Clear();
}

void TestTables()
{
	Csf main;
	main.Header(3);
	main.Entry("TXT_A", u"main a");
	main.Entry("TXT_B", u"main b");
	main.Entry("TXT_C", u"main c", "speechc");
	main.Write("a7main.csf");
	Csf zero;
	zero.Header(2);
	zero.Entry("TXT_B", u"zero b");
	zero.Entry("TXT_NEW", u"zero new");
	zero.Write("stringtable00.csf");
	Csf one;
	one.Header(1);
	one.Entry("txt_new", u"one new");
	one.Write("stringtable01.csf");
	Csf five;
	five.Header(1);
	five.Entry("TXT_FIVE", u"five");
	five.Write("stringtable05.csf");
	Csf a;
	a.Header(1);
	a.Entry("TXT_A", u"strtbl a");
	a.Write("strtbl_a.csf");
	Csf b;
	b.Header(1);
	b.Entry("TXT_A", u"strtbl b");
	b.Write("strtbl_b.csf");
	found = {"strtbl_b.csf", "strtbl_a.csf"};
	Platform::FindFirstHandler = Find_First;
	Platform::FindNextHandler = Find_Next;
	Platform::FindCloseHandler = Find_Close;

	Reset();
	Library::Clear();
	Library::Select(Library::Id::Alpha6);
	Check("alpha6: loaded", StringTable::LoadFile("a7main.csf"));
	Check("alpha6: ra2md.csf alone", Same("TXT_B", u"main b") && Same("TXT_A", u"main a")
		&& Same("TXT_NEW", u"MISSING:'TXT_NEW'") && StringTable::LabelCount == 3);

	Reset();
	Library::Clear();
	Library::Select(Library::Id::Alpha7);
	Check("alpha7: loaded", StringTable::LoadFile("a7main.csf"));
	Check("stringtable00 overwrites and adds", Same("TXT_B", u"zero b"));
	Check("stringtable01 overwrites 00 (any letter case)", Same("TXT_NEW", u"one new"));
	Check("a gap: stringtable05 still read", Same("TXT_FIVE", u"five"));
	Check("strtbl*.csf after, by name: strtbl_b last", Same("TXT_A", u"strtbl b"));
	char * extra = nullptr;
	StringTable::LoadString("TXT_C", &extra, "test", 0);
	Check("a label no file has: kept, its extra value too", Same("TXT_C", u"main c") && extra != nullptr
		&& std::strcmp(extra, "speechc") == 0);
	Check("five labels", StringTable::LabelCount == 5 && StringTable::ValueCount == 5);

	Reset();
	Platform::FindFirstHandler = nullptr;
	Platform::FindNextHandler = nullptr;
	Platform::FindCloseHandler = nullptr;
	Library::Clear();
}

void TestRockpatchMix()
{
	// The archives' CD check asks for no disc (Bootstrap's -2 while it
	// opens the expansions).
	int const requiredCD = Game::RequiredCD;
	Game::RequiredCD = -2;
	int const count = MixFileClass::Array.Count;
	Library::Clear();
	Library::Select(Library::Id::Alpha7);
	Library::Alpha7::Load_Rockpatch_Mix();
	Check("no ROCKPATCH.MIX: nothing opened", MixFileClass::Array.Count == count);
	std::FILE * const out = std::fopen("ROCKPATCH.MIX", "wb");
	unsigned char const empty[6] = {0, 0, 0, 0, 0, 0}; // no files, an empty body
	std::fwrite(empty, 1, sizeof(empty), out);
	std::fclose(out);
	Library::Clear();
	Library::Select(Library::Id::Alpha6);
	Library::Alpha7::Load_Rockpatch_Mix();
	Check("alpha6: not opened", MixFileClass::Array.Count == count);
	Library::Clear();
	Library::Select(Library::Id::Alpha7);
	Library::Alpha7::Load_Rockpatch_Mix();
	Check("alpha7: opened as an expansion archive", MixFileClass::Array.Count == count + 1);
	if (MixFileClass::Array.Count == count + 1) {
		delete MixFileClass::Array.Items[count];
		MixFileClass::Array.RemoveItem(count);
	}
	// Beta 1 (NPatch 1.00): its own NPATCH.MIX, ROCKPATCH.MIX not read.
	Library::Clear();
	Library::Select(Library::Id::Beta1);
	Library::Alpha7::Load_Rockpatch_Mix();
	Check("beta1: no NPATCH.MIX, ROCKPATCH.MIX not opened", MixFileClass::Array.Count == count);
	std::FILE * const own = std::fopen("NPATCH.MIX", "wb");
	std::fwrite(empty, 1, sizeof(empty), own);
	std::fclose(own);
	Library::Alpha7::Load_Rockpatch_Mix();
	Check("beta1: NPATCH.MIX opened", MixFileClass::Array.Count == count + 1);
	if (MixFileClass::Array.Count == count + 1) {
		delete MixFileClass::Array.Items[count];
		MixFileClass::Array.RemoveItem(count);
	}
	std::remove("NPATCH.MIX");
	Library::Clear();
	Game::RequiredCD = requiredCD;
}

} // namespace

int main()
{
	static World world;
	std::filesystem::path const before = std::filesystem::current_path();
	std::filesystem::path const dir = std::filesystem::temp_directory_path() / "openyr_alpha7_files_test";
	std::filesystem::remove_all(dir);
	std::filesystem::create_directories(dir);
	std::filesystem::current_path(dir);
	TestTables();
	TestRockpatchMix();
	std::filesystem::current_path(before);
	std::filesystem::remove_all(dir);
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
