// Library Performance's archive preload (performanceram.cpp): the budget
// and when an archive is read into memory as it opens; its files then
// served from memory (CCFileClass); an archive inside one in memory read
// where it lies, at no cost; the movie archives and an archive over the
// budget left on the disk; the same archive opened again reusing its
// block; the movies' lookup (no address asked) still given the place in
// the archive's file; Library::Clear putting open archives back on the
// disk. The archives are old-format ones the test writes.

#include "file/ccfileclass.h"
#include "file/rawfileclass.h"
#include "game/globals.h"
#include "ini/cciniclass.h"
#include "library/library.h"
#include "library/performance.h"
#include "library/performancegpu.h"
#include "library/performanceram.h"
#include "mix/mixfileclass.h"
#include "runtime/crc.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstring>
#include <string>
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

namespace P = Library::Performance;

void Choose(bool chosen, char const * preload)
{
	Library::Clear();
	if (chosen) {
		Library::Select(Library::Id::Performance);
	}
	CCINIClass ini;
	if (preload != nullptr) {
		ini.WriteString("Performance", "PreloadArchives", preload);
	}
	P::Video_Settings(ini);
}

struct Member
{
	char const * Name;
	std::string Body;
};

void Put(std::string & out, void const * bytes, int count)
{
	out.append(static_cast<char const *>(bytes), static_cast<std::size_t>(count));
}

// An old-format archive: the file count (a short), the body's size, the
// directory sorted by id (signed), then the body.
std::string Archive(std::vector<Member> const & members)
{
	std::vector<MixHeaderData> entries;
	std::string body;
	for (Member const & member : members) {
		std::string name = member.Name;
		for (char & c : name) {
			c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
		}
		CRCEngine crc;
		MixHeaderData entry{};
		entry.ID = static_cast<int>(crc(name.c_str(), static_cast<int>(name.size())));
		entry.Offset = static_cast<int>(body.size());
		entry.Size = static_cast<int>(member.Body.size());
		entries.push_back(entry);
		body += member.Body;
	}
	std::sort(entries.begin(), entries.end(), [](MixHeaderData const & a, MixHeaderData const & b) { return a.ID < b.ID; });
	std::string out;
	short const count = static_cast<short>(entries.size());
	int const size = static_cast<int>(body.size());
	Put(out, &count, 2);
	Put(out, &size, 4);
	for (MixHeaderData const & entry : entries) {
		Put(out, &entry, 12);
	}
	return out + body;
}

void Write(char const * name, std::string const & bytes)
{
	RawFileClass file(name);
	file.Open(FileAccessMode::Write);
	file.WriteBytes(bytes.data(), static_cast<int>(bytes.size()));
	file.Close();
}

void Remove(char const * name)
{
	RawFileClass file(name);
	file.DeleteFile();
}

// A file's contents through CCFileClass, and whether they came from memory.
std::string Read_Member(char const * name, bool * fromMemory)
{
	CCFileClass file(name);
	std::string out;
	if (!file.Open(FileAccessMode::Read)) {
		return "(not opened)";
	}
	if (fromMemory != nullptr) {
		*fromMemory = file.Buffer.Block != nullptr;
	}
	char buffer[64] = {};
	int const count = file.ReadBytes(buffer, sizeof(buffer));
	file.Close();
	return std::string(buffer, static_cast<std::size_t>(std::max(count, 0)));
}

std::string Read_Raw(char const * name, int offset, int count)
{
	RawFileClass file(name);
	std::string out(static_cast<std::size_t>(count), '\0');
	if (!file.Open(FileAccessMode::Read)) {
		return "(not opened)";
	}
	file.Seek(offset, FileSeekMode::Set);
	file.ReadBytes(&out[0], count);
	file.Close();
	return out;
}

MixFileClass * Open(char const * name)
{
	return new MixFileClass(name, &MixFileClass::ArchiveKey);
}

int Listed()
{
	int count = 0;
	for (GenericNode * node = MixFileClass::MIXes.FirstLink(); node != nullptr && IsLinked(node); node = node->Next()) {
		++count;
	}
	return count;
}

void Write_Archives()
{
	Write("PRAMOUT.MIX", Archive({{"PRAMIN.MIX", Archive({{"PRAMA.TXT", "inner a"}})}, {"PRAMB.TXT", "outer bee"}}));
	Write("MOVIES09.MIX", Archive({{"PRAMM.TXT", "a movie"}}));
	Write("PRAMBIG.MIX", Archive({{"PRAMC.TXT", std::string(1536 * 1024, 'c')}}));
}

void TestPreload()
{
	Choose(true, "2");
	MixFileClass * const outer = Open("PRAMOUT.MIX");
	Check("outer: open", Listed() == 1 && outer->CountFiles == 2);
	Check("outer: in memory", outer->Buffer != nullptr && P::Preloaded(*outer) && !outer->BufferAllocated);
	Check("outer: counted", P::Preloaded_Bytes() == outer->FileSize);
	bool fromMemory = false;
	Check("outer: B from memory", Read_Member("PRAMB.TXT", &fromMemory) == "outer bee" && fromMemory);

	// Inside the archive in memory: read where it lies, nothing more read.
	MixFileClass * const inner = Open("PRAMIN.MIX");
	Check("inner: open", Listed() == 2 && inner->CountFiles == 1);
	Check("inner: in the outer block", inner->Buffer != nullptr && P::Preloaded(*inner)
		&& static_cast<char *>(inner->Buffer) > static_cast<char *>(outer->Buffer)
		&& static_cast<char *>(inner->Buffer) < static_cast<char *>(outer->Buffer) + outer->FileSize);
	Check("inner: not counted", P::Preloaded_Bytes() == outer->FileSize);
	fromMemory = false;
	Check("inner: A from memory", Read_Member("PRAMA.TXT", &fromMemory) == "inner a" && fromMemory);

	// The movies' lookup: no address asked, the place in the archive's file.
	MixFileClass * found = nullptr;
	int offset = -1;
	Check("movies' lookup: found", MixFileClass::Offset("PRAMB.TXT", nullptr, &found, &offset, nullptr) && found == outer);
	Check("movies' lookup: the place in the file", Read_Raw("PRAMOUT.MIX", offset, 9) == "outer bee");
	// CCFileClass's lookup: the address in memory.
	void * data = nullptr;
	int length = 0;
	Check("member lookup: the address", MixFileClass::Offset("PRAMB.TXT", &data, nullptr, nullptr, &length) && length == 9
		&& data != nullptr && std::memcmp(data, "outer bee", 9) == 0);

	// A movie archive stays on the disk; its files still read.
	MixFileClass * const movies = Open("MOVIES09.MIX");
	Check("movies: on the disk", movies->Buffer == nullptr && !P::Preloaded(*movies));
	fromMemory = true;
	Check("movies: read from the disk", Read_Member("PRAMM.TXT", &fromMemory) == "a movie" && !fromMemory);

	// Over the budget (2 MB, 1.5 MB of it left is less than this one).
	Write("PRAMBG2.MIX", Archive({{"PRAMD.TXT", std::string(1024 * 1024, 'd')}}));
	MixFileClass * const fits = Open("PRAMBG2.MIX");
	Check("budget: a 1 MB archive fits", fits->Buffer != nullptr);
	MixFileClass * const big = Open("PRAMBIG.MIX");
	Check("budget: a 1.5 MB one does not", big->Buffer == nullptr && P::Preloaded_Bytes() == outer->FileSize + fits->FileSize);
	fromMemory = true;
	Check("budget: its file from the disk", Read_Member("PRAMC.TXT", &fromMemory) == std::string(64, 'c') && !fromMemory);

	// Opened again: the same block.
	void * const block = outer->Buffer;
	long long const before = P::Preloaded_Bytes();
	delete outer;
	MixFileClass * const again = Open("PRAMOUT.MIX");
	Check("again: the same block", again->Buffer == block && P::Preloaded_Bytes() == before);
	Check("again: the inner one still reads", Read_Member("PRAMA.TXT", nullptr) == "inner a");

	// Library::Clear: the open archives back on the disk (a loose one reads
	// from its file again); the blocks freed.
	delete inner;
	delete fits;
	Library::Clear();
	Check("clear: on the disk", again->Buffer == nullptr && P::Preloaded_Bytes() == 0);
	fromMemory = true;
	Check("clear: B from the disk", Read_Member("PRAMB.TXT", &fromMemory) == "outer bee" && !fromMemory);
	delete again;
	delete movies;
	delete big;
	Check("all closed", Listed() == 0);
	Remove("PRAMBG2.MIX");
}

void TestSettings()
{
	// Not chosen: nothing read.
	Choose(false, "1024");
	MixFileClass * archive = Open("PRAMOUT.MIX");
	Check("not chosen: on the disk", archive->Buffer == nullptr && P::Preloaded_Bytes() == 0);
	delete archive;
	// PreloadArchives=0: none.
	Choose(true, "0");
	archive = Open("PRAMOUT.MIX");
	Check("0: on the disk", archive->Buffer == nullptr);
	delete archive;
	// The default (1024 MB): read.
	Choose(true, nullptr);
	archive = Open("PRAMOUT.MIX");
	Check("default: in memory", archive->Buffer != nullptr && P::Preloaded_Bytes() == archive->FileSize);
	delete archive;
	Library::Clear();
}

} // namespace

int main()
{
	Game::RequiredCD = -2; // the archives' CD check asks for no disc
	Write_Archives();
	TestPreload();
	TestSettings();
	Remove("PRAMOUT.MIX");
	Remove("MOVIES09.MIX");
	Remove("PRAMBIG.MIX");
	if (failures == 0) {
		std::printf("performanceram_test: all passed\n");
	}
	return failures == 0 ? 0 : 1;
}
