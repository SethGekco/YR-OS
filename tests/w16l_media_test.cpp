// The sound system's index loader (AudioIDXData::Create) over files on
// the host and the find-file shim, and the CD number of the drive in use
// (CDDriveManagerClass::GetCurrentCDNumber) through the volume label shim,
// wave 16b. Expected values by hand from the disassembly.
#include "audio/audioidxdata.h"
#include "cddrive/cddrivemanagerclass.h"
#include "file/cdfileclass.h"
#include "file/fileclass.h"
#include "file/rawfileclass.h"
#include "platform/cd.h"
#include "platform/findfile.h"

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

void WriteBytes(char const * name, std::vector<unsigned char> const & bytes)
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

void PutWord(std::vector<unsigned char> & bytes, int value)
{
	unsigned const word = static_cast<unsigned>(value);
	for (int i = 0; i < 4; ++i) {
		bytes.push_back(static_cast<unsigned char>(word >> (8 * i)));
	}
}

// An entry: the 16-byte name, offset, size, rate, flags and (when
// `chunk` is not negative) the chunk size.
void PutEntry(std::vector<unsigned char> & bytes, char const * name, int offset, int chunk)
{
	char padded[16] = {};
	std::strncpy(padded, name, 15);
	bytes.insert(bytes.end(), padded, padded + 16);
	PutWord(bytes, offset);
	PutWord(bytes, offset * 2);
	PutWord(bytes, 22050);
	PutWord(bytes, 4);
	if (chunk >= 0) {
		PutWord(bytes, chunk);
	}
}

// The find-file handlers: the pattern asked, then the attributes of the
// matches in turn.
std::vector<std::string> patterns;
std::vector<unsigned> matches;
std::size_t nextMatch = 0;
int closes = 0;
int searchHandle = 0;

void * FindFirst(char const * pattern, Platform::FindData * data)
{
	patterns.push_back(pattern);
	nextMatch = 0;
	if (matches.empty()) {
		return Platform::Find_Invalid();
	}
	data->Attributes = matches[nextMatch++];
	return &searchHandle;
}

int FindNext(void * handle, Platform::FindData * data)
{
	if (handle != &searchHandle || nextMatch >= matches.size()) {
		return 0;
	}
	data->Attributes = matches[nextMatch++];
	return 1;
}

int FindClose(void * handle)
{
	closes += handle == &searchHandle ? 1 : 0;
	return 1;
}

char const * const IndexName = "w16l_audio.idx";
char const * const BagName = "w16l_audio.bag";

void TestCreate()
{
	Platform::FindFirstHandler = &FindFirst;
	Platform::FindNextHandler = &FindNext;
	Platform::FindCloseHandler = &FindClose;
	Remove(IndexName);
	Remove(BagName);

	// VERIFIES 0x4011C0
	Check("create: no index", AudioIDXData::Create("w16l_audio.mix", "w16l_dir") == nullptr && patterns.empty());

	// Version 1: entries of 0x20 bytes, sorted by name without case.
	std::vector<unsigned char> index;
	PutWord(index, 0x12345678);
	PutWord(index, 1);
	PutWord(index, 3);
	PutEntry(index, "zeta", 1, -1);
	PutEntry(index, "Alpha", 2, -1);
	PutEntry(index, "beta", 3, -1);
	WriteBytes(IndexName, index);
	Check("create: no bag", AudioIDXData::Create("w16l_audio.mix", "w16l_dir") == nullptr);

	WriteBytes(BagName, std::vector<unsigned char>(16, 0));
	// The path's last backslash is taken off for the search; the first
	// match is a file, the second a directory: PathFound 1; the backslash
	// is put back.
	matches = {Platform::FILE_ATTRIBUTE_NORMAL, Platform::FILE_ATTRIBUTE_DIRECTORY, Platform::FILE_ATTRIBUTE_NORMAL};
	patterns.clear();
	closes = 0;
	AudioIDXData * data = AudioIDXData::Create("w16l_audio.mix", "w16l_dir\\");
	Check("create: made", data != nullptr);
	if (data != nullptr) {
		Check("create: entries", data->SampleCount == 3 && std::strcmp(data->Samples[0].Name, "Alpha") == 0
			&& std::strcmp(data->Samples[1].Name, "beta") == 0 && std::strcmp(data->Samples[2].Name, "zeta") == 0
			&& data->Samples[0].Offset == 2 && data->Samples[0].Size == 4 && data->Samples[2].SampleRate == 22050
			&& data->Samples[1].Flags == 4 && data->Samples[0].ChunkSize == 0 && data->Samples[2].ChunkSize == 0);
		Check("create: the bag", data->BagFile != nullptr && std::strcmp(data->BagFile->GetFileName(), BagName) == 0
			&& data->BagFile->HasHandle() && data->ExternalFile == nullptr && data->CurrentSampleFile == nullptr);
		Check("create: the path", std::strcmp(data->Path, "w16l_dir\\") == 0 && data->PathFound == 1
			&& patterns == std::vector<std::string>{"w16l_dir"} && closes == 1 && nextMatch == 2);
		Check("create: found by name", data->FindSampleIndex("BETA") == 1);
		delete data;
	}

	// Version 2: whole entries in one read; a path that names nothing gets
	// its backslash; no path: none.
	index.clear();
	PutWord(index, 0);
	PutWord(index, 2);
	PutWord(index, 2);
	PutEntry(index, "two", 5, 0x200);
	PutEntry(index, "one", 6, 0x400);
	WriteBytes(IndexName, index);
	matches.clear();
	patterns.clear();
	closes = 0;
	data = AudioIDXData::Create("w16l_audio", "music");
	Check("create: version 2", data != nullptr);
	if (data != nullptr) {
		Check("create: version 2 entries", data->SampleCount == 2 && std::strcmp(data->Samples[0].Name, "one") == 0
			&& data->Samples[0].ChunkSize == 0x400 && data->Samples[1].ChunkSize == 0x200);
		Check("create: nothing found", std::strcmp(data->Path, "music\\") == 0 && data->PathFound == 0
			&& patterns == std::vector<std::string>{"music"} && closes == 0);
		delete data;
	}
	patterns.clear();
	data = AudioIDXData::Create("w16l_audio.mix", nullptr);
	Check("create: no path", data != nullptr && data->Path[0] == '\0' && data->PathFound == 0 && patterns.empty());
	delete data;
	// An empty path: no backslash to take off, nothing found, one added.
	data = AudioIDXData::Create("w16l_audio.mix", "");
	Check("create: empty path", data != nullptr && std::strcmp(data->Path, "\\") == 0 && data->SampleCount == 2);
	delete data;

	// No entries: nothing read or sorted.
	index.clear();
	PutWord(index, 0);
	PutWord(index, 1);
	PutWord(index, 0);
	WriteBytes(IndexName, index);
	data = AudioIDXData::Create("w16l_audio.mix", nullptr);
	Check("create: no entries", data != nullptr && data->SampleCount == 0 && data->Samples == nullptr);
	delete data;

	// A short file: null.
	index.clear();
	PutWord(index, 0);
	PutWord(index, 1);
	PutWord(index, 3);
	PutEntry(index, "one", 1, -1);
	WriteBytes(IndexName, index);
	Check("create: entries missing", AudioIDXData::Create("w16l_audio.mix", nullptr) == nullptr);
	index.resize(8);
	WriteBytes(IndexName, index);
	Check("create: header short", AudioIDXData::Create("w16l_audio.mix", nullptr) == nullptr);

	Remove(IndexName);
	Remove(BagName);
	Platform::FindFirstHandler = nullptr;
	Platform::FindNextHandler = nullptr;
	Platform::FindCloseHandler = nullptr;
}

std::vector<std::string> roots;

bool Label(char const * root, char * label, unsigned size, unsigned * lastError)
{
	roots.push_back(root);
	if (std::strcmp(root, "R:\\") == 0) {
		std::snprintf(label, size, "yr1");
		return true;
	}
	*lastError = 0x15; // not ready
	return false;
}

void TestCurrentCDNumber()
{
	Platform::VolumeLabelHandler = &Label;
	int const saved = CDFileClass::CurrentDrive;
	char const * const marker = "R:\\YR1.dsk"; // a plain file name on POSIX, a drive on Windows
	std::FILE * const file = std::fopen(marker, "wb");
#ifdef _WIN32
	// The marker needs a writable R:, which the Wine prefix has not: the
	// case with the disc is skipped.
	bool const marked = file != nullptr;
	if (!marked) {
		std::printf("note: no drive R: to put %s on; the case with the disc is skipped\n", marker);
	}
#else
	bool const marked = true;
	Check("cd: the marker", file != nullptr);
#endif
	if (file != nullptr) {
		std::fclose(file);
	}
	CDFileClass::CurrentDrive = 17; // R:
	// VERIFIES 0x4790A0
	int const current = CDDriveManagerClass::GetCurrentCDNumber(0);
	if (marked) {
		Check("cd: R: holds the disc", current == 2 && roots == std::vector<std::string>{"R:\\"});
	}
	// S: is not ready: with a timeout of 0, -1 at once.
	roots.clear();
	CDFileClass::CurrentDrive = 18;
	Check("cd: S: not ready", CDDriveManagerClass::GetCurrentCDNumber(0) == -1
		&& roots == std::vector<std::string>{"S:\\"});
	std::remove(marker);
	CDFileClass::CurrentDrive = saved;
	Platform::VolumeLabelHandler = nullptr;
}

} // namespace

int main()
{
	TestCreate();
	TestCurrentCDNumber();
	if (failures != 0) {
		std::printf("%d failures\n", failures);
		return 1;
	}
	std::printf("w16l_media_test: all passed\n");
	return 0;
}
