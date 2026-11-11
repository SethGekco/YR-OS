#include "audio/audioidxdata.h"

#include "file/fileclass.h"
#include "platform/stricmp.h"

#include <cstdlib>

AudioIDXData * AudioIDXData::Instance = nullptr;

// gamemd 0x401580 AudioIDXData::~AudioIDXData()
AudioIDXData::~AudioIDXData()
{
	// Each file goes through its vtable's deleting destructor (slot 0 with
	// the delete flag); the entries block goes back to operator delete.
	// The original then frees the object itself.
	if (BagFile != nullptr) {
		delete BagFile;
	}
	if (CurrentSampleFile != nullptr) {
		delete CurrentSampleFile;
	}
	if (Samples != nullptr) {
		::operator delete(static_cast<void *>(Samples));
	}
}

// gamemd 0x401910 AudioIDXData::ClearCurrentSample()
void AudioIDXData::ClearCurrentSample()
{
	CurrentSampleSize = 0;
	if (CurrentSampleFile != nullptr) {
		delete CurrentSampleFile;
		CurrentSampleFile = nullptr;
	}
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
