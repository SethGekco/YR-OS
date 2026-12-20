// Library Performance, the memory; performanceram.h.

#include "library/performanceram.h"

#include "file/ccfileclass.h"
#include "ini/iniclass.h"
#include "library/performance.h"
#include "mix/mixfileclass.h"
#include "platform/stricmp.h"
#include "runtime/debuglog.h"

#include <algorithm>
#include <cstring>
#include <memory>
#include <new>
#include <string>
#include <vector>

namespace Library {
namespace Performance {

namespace {

int const DefaultPreloadMegabytes = 1024;

long long budget = static_cast<long long>(DefaultPreloadMegabytes) * 1024 * 1024;
long long used = 0;

// A body read into memory: the archive's name, sizes (to know it again
// when the game opens the same archive a second time) and bytes.
struct Block
{
	std::string Name;
	int Size;
	int Count;
	std::unique_ptr<char[]> Data;
};

std::vector<Block> & Blocks()
{
	static std::vector<Block> blocks;
	return blocks;
}

// The file name without its folders.
char const * Base_Name(char const * name)
{
	char const * base = name;
	for (char const * p = name; *p != '\0'; ++p) {
		if (*p == '\\' || *p == '/' || *p == ':') {
			base = p + 1;
		}
	}
	return base;
}

bool Starts_With(char const * text, char const * prefix)
{
	for (; *prefix != '\0'; ++text, ++prefix) {
		char const c = *text >= 'a' && *text <= 'z' ? static_cast<char>(*text - 'a' + 'A') : *text;
		if (c != *prefix) {
			return false;
		}
	}
	return true;
}

// The movie archives Game::Init_Secondary_Mixfiles looks for
// ("MOVMD*.MIX" 0x826748, "MOVIES*.MIX" 0x82672C).
bool Movie_Archive(char const * name)
{
	char const * const base = Base_Name(name);
	return Starts_With(base, "MOVMD") || Starts_With(base, "MOVIES");
}

bool Inside(void const * address, Block const & block)
{
	char const * const at = static_cast<char const *>(address);
	return at >= block.Data.get() && at < block.Data.get() + block.Size;
}

} // namespace

void Ram_Settings(INIClass & ini)
{
	int const megabytes = std::clamp(ini.ReadInteger("Performance", "PreloadArchives", DefaultPreloadMegabytes), 0, 3072);
	budget = static_cast<long long>(megabytes) * 1024 * 1024;
}

void Preload_Archive(MixFileClass & archive, CCFileClass & file)
{
	if (!Chosen() || budget <= 0 || archive.Buffer != nullptr || archive.FileSize <= 0 || archive.FileName == nullptr) {
		return;
	}
	int const start = file.Seek(0, FileSeekMode::Current);
	if (file.Buffer.Block != nullptr) {
		// Inside an archive already in memory: the body is where it lies.
		if (start >= 0 && start <= file.Buffer.Size && archive.FileSize <= file.Buffer.Size - start) {
			archive.Buffer = static_cast<char *>(file.Buffer.Block) + start;
		}
		return;
	}
	if (Movie_Archive(archive.FileName)) {
		return;
	}
	for (Block const & block : Blocks()) {
		if (block.Size == archive.FileSize && block.Count == archive.CountFiles
			&& Platform_Stricmp(block.Name.c_str(), archive.FileName) == 0) {
			// The same archive opened again (the neutral ones around movies).
			archive.Buffer = block.Data.get();
			return;
		}
	}
	if (used + archive.FileSize > budget) {
		return;
	}
	std::unique_ptr<char[]> data(new (std::nothrow) char[static_cast<std::size_t>(archive.FileSize)]);
	if (data == nullptr) {
		return;
	}
	if (start < 0 || file.ReadBytes(data.get(), archive.FileSize) != archive.FileSize) {
		return;
	}
	used += archive.FileSize;
	archive.Buffer = data.get();
	Debug::Log("Performance: %s read into memory (%d KB, %lld KB in all)\n", archive.FileName, archive.FileSize / 1024,
		used / 1024);
	Blocks().push_back(Block{archive.FileName, archive.FileSize, archive.CountFiles, std::move(data)});
}

long long Preloaded_Bytes()
{
	return used;
}

bool Preloaded(MixFileClass const & archive)
{
	if (archive.Buffer == nullptr) {
		return false;
	}
	for (Block const & block : Blocks()) {
		if (Inside(archive.Buffer, block)) {
			return true;
		}
	}
	return false;
}

void Ram_Shutdown()
{
	for (GenericNode * node = MixFileClass::MIXes.FirstLink(); node != nullptr && IsLinked(node); node = node->Next()) {
		MixFileClass * const archive = static_cast<MixFileClass *>(node);
		if (Preloaded(*archive)) {
			archive->Buffer = nullptr;
		}
	}
	Blocks().clear();
	used = 0;
	budget = static_cast<long long>(DefaultPreloadMegabytes) * 1024 * 1024;
}

} // namespace Performance
} // namespace Library
