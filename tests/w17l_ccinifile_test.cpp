// CCINIClass::WriteCCFile and ReadCCFile with and without their digest,
// the SHA pipe they hash through (its destructor; Put and Result are
// real since wave 18a: the digest is the body's SHA-1), and the inline INI
// constructors' copies the coop campaign code calls (wave 17b lower).
// Expected values by hand from the disassembly; the [Digest] lines are
// Python's base64 of hashlib.sha1(b"[A]\r\nK=V\r\n") (79 a7 0f 0b ... 9c
// 64) and of the bytes 1 to 20 (a digest that does not match).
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

	// The body's SHA-1: the old section dropped before hashing, through a
	// fresh engine.
	MemoryFile file;
	int const written = ini.WriteCCFile(&file, true);
	Check("digest: kept, flagged", ini.Digested && ini.Digest[0] == 0x79 && ini.Digest[7] == 0x72
		&& ini.Digest[19] == 0x64);
	Check("digest: the file has the section",
		file.Data == "[A]\r\nK=V\r\n\r\n[Digest]\r\n1=eacPCxSZJnLVV6gtogfRfUPfnGQ=\r\n");
	Check("digest: the file's count", written == static_cast<int>(file.Data.size()));
	Check("digest: the section dropped after", ini.GetSection("Digest") == nullptr && ini.GetSection("A") != nullptr);
	Check("digest: the file opened once, closed", file.Opens == 1 && !file.Opened);
}

void TestRead()
{
	char const * const body = "[A]\r\nK=V\r\n";
	std::string const digestLine = "[Digest]\r\n1=eacPCxSZJnLVV6gtogfRfUPfnGQ=\r\n";
	std::string const otherLine = "[Digest]\r\n1=AQIDBAUGBwgJCgsMDQ4PEBESExQ=\r\n";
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
		// A matching digest (the body hashed without the section): 1, the
		// section dropped, the hash kept.
		CCINIClass ini;
		MemoryFile file;
		file.Data = std::string(body) + digestLine;
		Check("read match: 1", ini.ReadCCFile(&file, true, false) == 1);
		Check("read match: digested", ini.Digested && ini.Digest[0] == 0x79 && ini.Digest[19] == 0x64);
		Check("read match: the section dropped", ini.GetSection("Digest") == nullptr && ini.GetSection("A") != nullptr);
	}
	{
		// A different digest: 2, still digested with the computed one.
		CCINIClass ini;
		MemoryFile file;
		file.Data = std::string(body) + otherLine;
		Check("read mismatch: 2", ini.ReadCCFile(&file, true, false) == 2);
		Check("read mismatch: digested", ini.Digested && ini.Digest[7] == 0x72);
	}
	{
		// No digest section: 2, not digested.
		CCINIClass ini;
		MemoryFile file;
		file.Data = body;
		Check("read missing: 2", ini.ReadCCFile(&file, true, false) == 2);
		Check("read missing: not digested", !ini.Digested);
	}
	{
		// A file without a section fails to load: 0 whatever the digest.
		CCINIClass ini;
		MemoryFile file;
		file.Data = "no sections\r\n";
		Check("read empty: 0", ini.ReadCCFile(&file, true, false) == 0 && !ini.Digested);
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
