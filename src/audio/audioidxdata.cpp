#include "audio/audioidxdata.h"

#include "audio/audiostream.h"
#include "file/ccfileclass.h"
#include "file/fileclass.h"
#include "file/rawfileclass.h"
#include "library/gamma1.h"
#include "library/gamma7.h"
#include "library/library.h"
#include "platform/findfile.h"
#include "platform/stricmp.h"
#include "runtime/fixes.h"
#include "runtime/qsort.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

AudioIDXData * AudioIDXData::Instance = nullptr; // 0x87E294

namespace {

// The name with what follows its last '.' (wherever that is, a
// directory's dot too) replaced by `extension`.
void ReplaceExtension(std::string & name, char const * extension)
{
	std::size_t const dot = name.rfind('.'); // strrchr, 0x7C8DF0
	if (dot != std::string::npos) {
		name.erase(dot);
	}
	name += extension;
}

// The last character of Path, read at Path[length - 1]: for an empty path
// the byte before Path, the top byte of SampleCount (+0x07).
char LastPathChar(AudioIDXData const * data)
{
	std::size_t const length = std::strlen(data->Path);
	if (length == 0) {
		return static_cast<char>(static_cast<unsigned>(data->SampleCount) >> 24);
	}
	return data->Path[length - 1];
}

} // namespace

// gamemd 0x4011B0 AudioIDXData::GetEntry(int) const (?)
AudioIDXEntry * AudioIDXData::GetEntry(int index) const
{
	return Samples + index; // +0x00, 0x24 bytes an entry, unchecked
}

// gamemd 0x4011C0 AudioIDXData::Create(const char*, const char*)
AudioIDXData * AudioIDXData::Create(char const * name, char const * path)
{
	AudioIDXData * const data = new AudioIDXData; // 0x7C8E17, 0x124 bytes, zero-filled
	// A local buffer of 260 bytes in the executable (a longer name would
	// overrun it); a host string here.
	std::string fileName = name;
	ReplaceExtension(fileName, ".idx"); // 0x815E80
	CCFileClass index(fileName.c_str()); // on the stack, 0x4739F0
	bool made = false;
	if (index.CCFileClass::Exists(false)) { // 0x473C50
		ReplaceExtension(fileName, ".bag"); // 0x815E78
		data->BagFile = new CCFileClass(fileName.c_str()); // 0x6C bytes
		if (data->BagFile->Exists(false)) { // +0x14
			index.CCFileClass::Open(FileAccessMode::Read); // 0x473D10, its answer not looked at
			data->BagFile->Open(FileAccessMode::Read);     // +0x1C, likewise
			int header[3] = {}; // a word, the version, the count
			if (index.CCFileClass::ReadBytes(header, 12) == 12) { // 0x473B10
				data->SampleCount = header[2];
				bool read = true;
				if (data->SampleCount > 0) {
					int const bytes = static_cast<int>(static_cast<unsigned>(data->SampleCount) * 0x24u);
					data->Samples = static_cast<AudioIDXEntry *>(::operator new(static_cast<std::size_t>(static_cast<unsigned>(bytes))));
					std::memset(static_cast<void *>(data->Samples), 0, static_cast<std::size_t>(static_cast<unsigned>(bytes)));
					if (header[1] == 1) {
						// Version 1: entries of 0x20 bytes, without ChunkSize.
						for (int i = 0; i < data->SampleCount; ++i) {
							if (index.CCFileClass::ReadBytes(&data->Samples[i], 0x20) != 0x20) {
								read = false;
								break;
							}
							data->Samples[i].ChunkSize = 0;
						}
					} else if (index.CCFileClass::ReadBytes(data->Samples, bytes) != bytes) {
						read = false;
					}
				}
				if (read) {
					// Sorted by name with _stricmp (0x7C8D20) as the
					// comparison, whatever the count: a negative one is
					// handed to qsort as a count of about 4 billion entries
					// at a null pointer (a fault).
					bool sort = true;
					if constexpr (Fixes::Enabled) {
						// FIX AudioIDXNegativeCount: the executable hands
						// qsort a negative count (about 4 billion entries at
						// a null pointer); this sorts nothing then.
						sort = data->SampleCount > 0;
					}
					if (sort) {
						CRT_qsort(data->Samples, static_cast<std::size_t>(static_cast<unsigned>(data->SampleCount)), sizeof(AudioIDXEntry),
							[](void const * left, void const * right) {
								return Platform_Stricmp(static_cast<char const *>(left), static_cast<char const *>(right));
							});
					}
					data->PathFound = 0;
					if (path != nullptr) {
						// strcpy into Path: a path of 260 characters or more
						// runs over BagFile and what follows.
						if constexpr (Fixes::Enabled) {
							// FIX AudioIDXPathBound: the executable copies the
							// path into the 260 bytes of Path unbounded (and
							// appends the backslash unbounded below); this
							// cuts it to 259 and drops a backslash that does
							// not fit.
							std::strncpy(data->Path, path, sizeof(data->Path) - 1);
							data->Path[sizeof(data->Path) - 1] = '\0';
						} else {
							std::strcpy(data->Path, path);
						}
						if (LastPathChar(data) == '\\') {
							std::size_t const length = std::strlen(data->Path);
							if (length != 0) {
								data->Path[length - 1] = '\0';
							} else {
								// The byte before Path: SampleCount's top byte.
								data->SampleCount = static_cast<int>(static_cast<unsigned>(data->SampleCount) & 0x00FFFFFFu);
							}
						}
						Platform::FindData found;
						void * const search = Platform::Find_First(data->Path, &found); // 0x7E1208
						if (search != Platform::Find_Invalid()) {
							bool directory = (found.Attributes & Platform::FILE_ATTRIBUTE_DIRECTORY) != 0;
							while (!directory && Platform::Find_Next(search, &found) != 0) { // 0x7E120C
								directory = (found.Attributes & Platform::FILE_ATTRIBUTE_DIRECTORY) != 0;
							}
							if (directory) {
								data->PathFound = 1;
							}
							Platform::Find_Close(search); // 0x7E1300
						}
						if (LastPathChar(data) != '\\') {
							// strcat of "\\" (0x815E74), unbounded.
							std::size_t const length = std::strlen(data->Path);
							bool fits = true;
							if constexpr (Fixes::Enabled) {
								// FIX AudioIDXPathBound (as above)
								fits = length + 1 < sizeof(data->Path);
							}
							if (fits) {
								data->Path[length] = '\\';
								data->Path[length + 1] = '\0';
							}
						}
					}
					made = true;
				}
			}
		}
	}
	if (!made) {
		// The files through their deleting destructors, the entries and
		// the object itself through operator delete (0x7C8B3D; the object
		// without its destructor, which then finds nothing left here).
		delete data->BagFile;
		data->BagFile = nullptr;
		delete data->ExternalFile;
		data->ExternalFile = nullptr;
		::operator delete(static_cast<void *>(data->Samples));
		data->Samples = nullptr;
		delete data;
		return nullptr;
	}
	// The stack file's destructor (0x43AE50, 0x431B80) runs here.
	return data;
}

// gamemd 0x401580 AudioIDXData::~AudioIDXData()
AudioIDXData::~AudioIDXData()
{
	// Each file goes through its vtable's deleting destructor (slot 0 with
	// the delete flag); the entries block goes back to operator delete.
	// The original then frees the object itself.
	if (BagFile != nullptr) {
		delete BagFile;
	}
	if (ExternalFile != nullptr) {
		delete ExternalFile;
	}
	if (Samples != nullptr) {
		::operator delete(static_cast<void *>(Samples));
	}
}

// gamemd 0x401910 AudioIDXData::ClearCurrentSample()
void AudioIDXData::ClearCurrentSample()
{
	CurrentSampleFile = nullptr; // +0x118
	if (ExternalFile != nullptr) { // +0x110
		delete ExternalFile;
		ExternalFile = nullptr;
	}
}

// gamemd 0x4016F0 AudioIDXData::StartSample(int) (?)
bool AudioIDXData::StartSample(int index)
{
	AudioIDXEntry & entry = Samples[index]; // +0x00
	bool result = true;
	CurrentSampleFile = nullptr;
	if (ExternalFile != nullptr) {
		delete ExternalFile;
		ExternalFile = nullptr;
	}
	CurrentSampleFile = BagFile; // +0x10C
	CurrentSampleSize = entry.Size; // +0x14
	if (BagFile->Seek(entry.Offset, FileSeekMode::Set) != entry.Offset) { // slot 10; +0x10
		result = false;
	}
	if (entry.Size == 0) {
		result = false;
	}
	if constexpr (Library::Points) {
		// LIBRARY Gamma7 (Ares 0.A): a sample of audio01 to audio99 from
		// its own bag.
		if (FileClass * const own = Library::Gamma7::Sample_Bag(entry.Name)) {
			CurrentSampleFile = own;
			result = own->Seek(entry.Offset, FileSeekMode::Set) == entry.Offset && entry.Size != 0;
		}
	}
	if (PathFound == 0) { // +0x114
		return result;
	}
	// strcpy, strcat, strcat into a 260-byte stack buffer the executable
	// does not bound (Path is 260 bytes too); a name of all 16 bytes runs
	// on into the entry's Offset and on to the first zero byte.
	char name[Fixes::Enabled ? 0x104 + sizeof(entry.Name) + 8 : 0x104];
	if constexpr (Fixes::Enabled) {
		// FIX AudioIDXSampleNameBound: the executable strcat's the entry's
		// name unbounded (a name of all 16 bytes runs on into Offset)
		// after the path into its 260-byte stack buffer, past it for a
		// long path; this cuts the name at 16 and has room for the rest.
		std::snprintf(name, sizeof(name), "%s%.*s.wav", Path, static_cast<int>(sizeof(entry.Name)), entry.Name); // 0x815E90
	} else {
		std::strcpy(name, Path);
		std::strcat(name, entry.Name);
		std::strcat(name, ".wav"); // 0x815E90
	}
	// operator new(0x24), then the constructor (0x65CA80); the executable
	// uses the answer unchecked (C++'s new throws instead: either way the
	// game stops). Modelling: the constructor keeps the pointer to the
	// stack buffer, which dangles once this returns; only an error
	// report or a reopen would read it and neither happens to a sample
	// file, so the file keeps a copy of the name here (SetFileName: the
	// same fresh position and size).
	bool mixed = false;
	if constexpr (Library::Points) {
		// LIBRARY Gamma2 (Ares 0.2): a WAV file in the MIX files.
		mixed = Library::Gamma1::Mix_Sample(entry.Name);
	}
	if (mixed) {
		ExternalFile = new CCFileClass(name);
	} else {
		ExternalFile = new RawFileClass(name);
	}
	ExternalFile->SetFileName(name);
	if (ExternalFile->Exists(false) && ExternalFile->Open(FileAccessMode::Read)) { // slots 5 and 7
		AudioSampleData format;
		format.Clear(); // 0x4085A0
		int dataSize = 0;
		if (Audio::ReadWAVFile(ExternalFile, &format, &dataSize)) { // 0x408610
			entry.Flags = 2; // +0x1C
			if (format.BytesPerSample == 2) {
				entry.Flags = 6;
			}
			if (format.NumChannels == 2) {
				entry.Flags |= 1;
			}
			entry.SampleRate = format.SampleRate; // +0x18
			if constexpr (Library::Points) {
				// LIBRARY Gamma7 (Ares 0.A): an IMA ADPCM file as such.
				Library::Gamma7::Wav_Format(format, entry);
			}
			CurrentSampleSize = dataSize;
			CurrentSampleFile = ExternalFile;
			return true;
		}
	}
	if (ExternalFile != nullptr) {
		delete ExternalFile;
		ExternalFile = nullptr;
	}
	return result;
}

// gamemd 0x4018C0 AudioIDXData::ReadSample(void *, int) (?)
int AudioIDXData::ReadSample(void * buffer, int size)
{
	// The executable takes the buffer in EDX and the size on the stack
	// (ret 4); the order of the parameters here is the caller's meaning.
	if (CurrentSampleFile == nullptr) {
		return 0;
	}
	if (size > CurrentSampleSize) {
		size = CurrentSampleSize;
	}
	int read = 0;
	if (size > 0) {
		read = CurrentSampleFile->ReadBytes(buffer, size); // slot 9
		if (read < 0) {
			read = 0;
		}
	}
	CurrentSampleSize -= read;
	return read;
}

// gamemd 0x4015C0 AudioIDXData::FindSampleIndex(const char*)
int AudioIDXData::FindSampleIndex(char const * name) const
{
	// bsearch with _stricmp itself as the comparison: the key string
	// against each entry, whose first bytes are its name. The names are
	// unique, so the midpoint rule cannot matter and the C library's
	// search stands in. The index is the byte distance divided by the
	// entry size (the multiply by 0x38E38E39 in the executable).
	void const * const found = std::bsearch(name, Samples, static_cast<std::size_t>(SampleCount), sizeof(AudioIDXEntry),
		[](void const * key, void const * entry) {
			return Platform_Stricmp(static_cast<char const *>(key), static_cast<char const *>(entry));
		});
	if (found == nullptr) {
		return -1;
	}
	return static_cast<int>(static_cast<AudioIDXEntry const *>(found) - Samples);
}

// gamemd 0x401600 AudioIDXData::GetSampleName(int)
char const * AudioIDXData::GetSampleName(int index) const
{
	if (index >= 0 && index < SampleCount) {
		return Samples[index].Name;
	}
	return "Invalid";
}

// gamemd 0x401620 AudioIDXData::GetSampleSize(int)
int AudioIDXData::GetSampleSize(int index) const
{
	if (index >= 0 && index < SampleCount) {
		return Samples[index].Size;
	}
	return 0;
}

// gamemd 0x401640 AudioIDXData::GetSampleInformation(int, AudioSampleData*)
void AudioIDXData::GetSampleInformation(int index, AudioSampleData * result) const
{
	AudioIDXEntry const & entry = Samples[index];
	result->Data = 4;
	result->SampleRate = entry.SampleRate;
	result->NumChannels = (entry.Flags & 1) != 0 ? 2 : 1;
	result->BlockAlign = entry.ChunkSize;
	if ((entry.Flags & 8) != 0) {
		result->Format = 1;
		result->BytesPerSample = 2;
		return;
	}
	result->Format = 0;
	result->BytesPerSample = (entry.Flags & 4) != 0 ? 2 : 1;
}

// gamemd 0x4016B0 AudioIDXData::SetSampleInformation(int, AudioSampleData const *) (?)
void AudioIDXData::SetSampleInformation(int index, AudioSampleData const * info)
{
	// The index arrives in EDX, `info` on the stack (ret 4).
	AudioIDXEntry & entry = Samples[index];
	entry.Flags = 0;
	entry.SampleRate = info->SampleRate; // +0x08
	if (info->NumChannels == 2) { // +0x0C
		entry.Flags = 1;
	}
	if (info->BytesPerSample == 2) { // +0x10
		entry.Flags |= 4;
	}
}

// gamemd 0x4085A0 AudioSampleData::Clear() (?)
void AudioSampleData::Clear()
{
	*this = AudioSampleData{};
}

// gamemd 0x4085B0 AudioSampleData::UpdateByteRate() (?)
void AudioSampleData::UpdateByteRate()
{
	int const rate = static_cast<int>(BytesPerSample * NumChannels * SampleRate);
	ByteRate = static_cast<unsigned>(rate);
	if (Format == 1 || Format == 2) {
		ByteRate = static_cast<unsigned>(rate >> 2);
	}
}

// gamemd 0x408540 AudioSampleData::BytesForTime(long long) const (?)
int AudioSampleData::BytesForTime(long long ticks) const
{
	// Only the low half of the 64-bit argument is read.
	int const product = static_cast<int>(ByteRate * static_cast<unsigned>(ticks));
	return product / 1000;
}

// gamemd 0x408560 AudioSampleData::TimeForBytes(int) const (?)
unsigned long long AudioSampleData::TimeForBytes(int bytes) const
{
	if (ByteRate == 0) {
		return 0;
	}
	long long const product = static_cast<long long>(bytes) * 1000;
	return static_cast<unsigned long long>(product) / static_cast<unsigned long long>(static_cast<long long>(static_cast<int>(ByteRate)));
}
