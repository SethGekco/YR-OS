// CCINIClass::WriteCCFile and ReadCCFile with and without their digest,
// the SHA pipe they hash through (its destructor; Put and Result are
// pending, the upper range's), and the inline INI constructors' copies the
// coop campaign code calls (wave 17b lower). Expected values by hand from
// the disassembly; the [Digest] line is Python's base64 of the bytes 1 to
// 20.
// VERIFIES 0x474430
// VERIFIES 0x4741F0
// VERIFIES 0x477750
// VERIFIES 0x49E8E0
// VERIFIES 0x49EA10
#include "file/fileclass.h"
#include "ini/cciniclass.h"
#include "runtime/pending.h"
#include "runtime/shapipe.h"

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

class MemoryFile : public FileClass
{
public:
	MemoryFile() { SkipCDCheck = false; }
	char const * GetFileName() const override { return "memory"; }
	char const * SetFileName(char const *) override { return nullptr; }
	bool CreateFile() override { Data.clear(); return true; }
	bool DeleteFile() override { return false; }
	bool Exists(bool) override { return true; }
	bool HasHandle() const override { return Opened; }
	bool Open(FileAccessMode mode) override
	{
		Opened = true;
		++Opens;
		if (mode == FileAccessMode::Write) {
			Data.clear();
		}
		return true;
	}
	bool OpenEx(char const *, FileAccessMode mode) override { return Open(mode); }
	int ReadBytes(void * buffer, int count) override
	{
		std::size_t const left = Data.size() - Position;
		std::size_t const take = static_cast<std::size_t>(count) < left ? static_cast<std::size_t>(count) : left;
		std::memcpy(buffer, Data.data() + Position, take);
		Position += take;
		return static_cast<int>(take);
	}
	int Seek(int, FileSeekMode) override { return 0; }
	int GetFileSize() override { return static_cast<int>(Data.size()); }
	int WriteBytes(void const * buffer, int count) override
	{
		Data.append(static_cast<char const *>(buffer), static_cast<std::size_t>(count));
		return count;
	}
	void Close() override { Opened = false; ++Closes; }
	void CDCheck(unsigned, bool, char const *) override {}
	std::string Data;
	std::size_t Position = 0;
	int Closes = 0;
	bool Opened = false;
	int Opens = 0;
};

struct Sink : Pipe
{
};

void TestPlain()
{
	CCINIClass ini;
	ini.WriteString("A", "K", "V");
	MemoryFile file;
	int const written = ini.WriteCCFile(&file, false);
	Check("plain: the text", file.Data == "[A]\r\nK=V\r\n");
	Check("plain: the count", written == static_cast<int>(file.Data.size()));
	Check("plain: opened once, closed by the pipe", file.Opens == 1 && !file.Opened);
	Check("plain: no digest", !ini.Digested);

	// Without the digest an old [Digest] section is written as it is.
	ini.WriteString("Digest", "1", "old");
	MemoryFile again;
	ini.WriteCCFile(&again, false);
	Check("plain: an old digest section kept", again.Data == "[A]\r\nK=V\r\n\r\n[Digest]\r\n1=old\r\n");
}

void TestDigest()
{
	CCINIClass ini;
	ini.WriteString("A", "K", "V");
	ini.WriteString("Digest", "1", "stale");

	std::string hashed;
	int puts = 0;
	SHAPipe const * hasher = nullptr;
	Pending::Handler put(0x69E9B0, [&](SHAPipe * self, void const * source, int length) {
		++puts;
		hasher = self;
		hashed.append(static_cast<char const *>(source), static_cast<std::size_t>(length));
		return length;
	});
	bool engineFresh = false;
	int results = 0;
	Pending::Handler result(0x69E9E0, [&](SHAPipe * self, void * out) {
		++results;
		engineFresh = self == hasher && !self->SHA.IsCached && self->SHA.Acc[0] == 0x67452301u
			&& self->SHA.Acc[4] == 0xC3D2E1F0u && self->SHA.Length == 0 && self->SHA.PartialCount == 0
			&& self->ChainTo == nullptr && self->ChainFrom == nullptr;
		unsigned char digest[20];
		for (int i = 0; i < 20; ++i) {
			digest[i] = static_cast<unsigned char>(i + 1);
		}
		std::memcpy(out, digest, sizeof(digest));
		return 20;
	});

	MemoryFile file;
	int const written = ini.WriteCCFile(&file, true);
	Check("digest: the old section dropped before hashing", hashed == "[A]\r\nK=V\r\n");
	Check("digest: hashed through a fresh, unchained SHA pipe", puts > 0 && results == 1 && engineFresh);
	Check("digest: kept, flagged", ini.Digested && ini.Digest[0] == 1 && ini.Digest[19] == 20);
	Check("digest: the file has the section",
		file.Data == "[A]\r\nK=V\r\n\r\n[Digest]\r\n1=AQIDBAUGBwgJCgsMDQ4PEBESExQ=\r\n");
	Check("digest: the file's count", written == static_cast<int>(file.Data.size()));
	Check("digest: the section dropped after", ini.GetSection("Digest") == nullptr && ini.GetSection("A") != nullptr);
	Check("digest: the file opened once, closed", file.Opens == 1 && !file.Opened);
}

// The digest bytes 1..20 as the hash of whatever is saved.
struct FakeHash
{
	std::string Hashed;
	int Results = 0;
	unsigned char Answer[20];
	Pending::Handler Put;
	Pending::Handler Result;
	FakeHash()
		: Put(0x69E9B0, [this](SHAPipe *, void const * source, int length) {
			Hashed.append(static_cast<char const *>(source), static_cast<std::size_t>(length));
			return length;
		})
		, Result(0x69E9E0, [this](SHAPipe *, void * out) {
			++Results;
			std::memcpy(out, Answer, sizeof(Answer));
			return 20;
		})
	{
		for (int i = 0; i < 20; ++i) {
			Answer[i] = static_cast<unsigned char>(i + 1);
		}
	}
};

void TestRead()
{
	char const * const body = "[A]\r\nK=V\r\n";
	std::string const digestLine = "[Digest]\r\n1=AQIDBAUGBwgJCgsMDQ4PEBESExQ=\r\n";
	{
		// No digest asked: loaded, 1; the section stays; not digested.
		CCINIClass ini;
		ini.Digested = true;
		MemoryFile file;
		file.Data = std::string(body) + digestLine;
		Check("read plain: 1", ini.ReadCCFile(&file, false, false) == 1);
		Check("read plain: Digested cleared", !ini.Digested);
		Check("read plain: the digest section kept", ini.GetSection("Digest") != nullptr);
		Check("read plain: the straw opened and closed the file", file.Opens == 1 && file.Closes == 1 && !file.Opened);
	}
	{
		// A matching digest: 1, the section dropped, the hash kept.
		FakeHash hash;
		CCINIClass ini;
		MemoryFile file;
		file.Data = std::string(body) + digestLine;
		Check("read match: 1", ini.ReadCCFile(&file, true, false) == 1);
		Check("read match: hashed without the section", hash.Hashed == "[A]\r\nK=V\r\n" && hash.Results == 1);
		Check("read match: digested", ini.Digested && ini.Digest[0] == 1 && ini.Digest[19] == 20);
		Check("read match: the section dropped", ini.GetSection("Digest") == nullptr && ini.GetSection("A") != nullptr);
	}
	{
		// A different digest: 2, still digested with the computed one.
		FakeHash hash;
		hash.Answer[7] = 0xEE;
		CCINIClass ini;
		MemoryFile file;
		file.Data = std::string(body) + digestLine;
		Check("read mismatch: 2", ini.ReadCCFile(&file, true, false) == 2);
		Check("read mismatch: digested", ini.Digested && ini.Digest[7] == 0xEE);
	}
	{
		// No digest section: 2, nothing hashed.
		FakeHash hash;
		CCINIClass ini;
		MemoryFile file;
		file.Data = body;
		Check("read missing: 2", ini.ReadCCFile(&file, true, false) == 2);
		Check("read missing: nothing hashed", hash.Results == 0 && !ini.Digested);
	}
	{
		// A file without a section fails to load: 0 whatever the digest.
		FakeHash hash;
		CCINIClass ini;
		MemoryFile file;
		file.Data = "no sections\r\n";
		Check("read empty: 0", ini.ReadCCFile(&file, true, false) == 0);
		Check("read empty: nothing hashed", hash.Results == 0);
	}
	{
		// Comments kept with loadComments.
		CCINIClass ini;
		MemoryFile file;
		file.Data = "; top\r\n[A]\r\nK=V\r\n";
		Check("read comments: 1", ini.ReadCCFile(&file, false, true) == 1);
		MemoryFile out;
		ini.WriteCCFile(&out, false);
		Check("read comments: written back", out.Data.find("; top") != std::string::npos);
	}
}

void TestPipeAndConstructors()
{
	// The deleting destructor: Pipe's, unchaining the sink.
	Sink sink;
	Pipe * const sha = new SHAPipe();
	sha->Put_To(&sink);
	Check("sha pipe: chained", sink.ChainFrom == sha && sha->ChainTo == &sink);
	delete sha;
	Check("sha pipe: deleted, the sink unchained", sink.ChainFrom == nullptr);

	// The inline INI constructors' copies: an empty list, an empty index.
	List<INIClass::INISection> list;
	Check("list: empty, its sentinels linked", list.FirstNode.Next() == &list.LastNode
		&& list.LastNode.Prev() == &list.FirstNode && !IsLinked(list.FirstLink()));
	IndexClass<INIClass::INISection *> index;
	Check("index: empty", index.IndexTable == nullptr && index.IndexCount == 0 && index.IndexSize == 0
		&& !index.IsSorted && index.Archive == nullptr);
}

} // namespace

int main()
{
	TestPlain();
	TestDigest();
	TestRead();
	TestPipeAndConstructors();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
