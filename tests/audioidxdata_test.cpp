// VERIFIES 0x401580 (AudioIDXData::~AudioIDXData), VERIFIES 0x401910
// (ClearCurrentSample), VERIFIES 0x4015C0 (FindSampleIndex), VERIFIES 0x401600
// (GetSampleName), VERIFIES 0x401620 (GetSampleSize) and VERIFIES 0x401640
// (GetSampleInformation). Expected values worked out by hand from the
// pseudocode and the disassembly of the two degraded functions.
#include "audio/audioidxdata.h"

#include "file/rawfileclass.h"

#include <cstdio>
#include <cstring>
#include <new>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

int destroyed = 0;

class CountedFile : public RawFileClass
{
public:
	CountedFile() : RawFileClass(nullptr) {}
	~CountedFile() override { ++destroyed; }
};

void Name(AudioIDXEntry & entry, char const * name)
{
	std::memset(entry.Name, 0, sizeof(entry.Name));
	std::strcpy(entry.Name, name);
}

} // namespace

int main()
{
	AudioIDXEntry entries[3] = {};
	Name(entries[0], "alpha");
	Name(entries[1], "Bravo");
	Name(entries[2], "charlie");
	entries[0].Size = 100;
	entries[1].Size = 200;
	entries[2].Size = 300;
	entries[0].SampleRate = 22050;
	entries[0].Flags = 0;
	entries[0].ChunkSize = 1024;
	entries[1].SampleRate = 44100;
	entries[1].Flags = 1 | 4;
	entries[1].ChunkSize = 2048;
	entries[2].SampleRate = 11025;
	entries[2].Flags = 8;
	entries[2].ChunkSize = 512;

	AudioIDXData data;
	data.Samples = entries;
	data.SampleCount = 3;

	Check("find, case-insensitive", data.FindSampleIndex("ALPHA") == 0 && data.FindSampleIndex("bravo") == 1
		&& data.FindSampleIndex("charlie") == 2);
	Check("find missing", data.FindSampleIndex("delta") == -1);
	Check("name", std::strcmp(data.GetSampleName(1), "Bravo") == 0);
	Check("name out of range", std::strcmp(data.GetSampleName(3), "Invalid") == 0 && std::strcmp(data.GetSampleName(-1), "Invalid") == 0);
	Check("size", data.GetSampleSize(2) == 300 && data.GetSampleSize(3) == 0 && data.GetSampleSize(-1) == 0);

	AudioSampleData info;
	info.ByteRate = 77;
	info.Flags = 99;
	data.GetSampleInformation(0, &info);
	Check("mono 8-bit pcm", info.Data == 4 && info.Format == 0 && info.SampleRate == 22050 && info.NumChannels == 1
		&& info.BytesPerSample == 1 && info.BlockAlign == 1024 && info.ByteRate == 77 && info.Flags == 99);
	data.GetSampleInformation(1, &info);
	Check("stereo 16-bit pcm", info.Format == 0 && info.SampleRate == 44100 && info.NumChannels == 2 && info.BytesPerSample == 2
		&& info.BlockAlign == 2048);
	data.GetSampleInformation(2, &info);
	Check("adpcm is 16-bit mono", info.Format == 1 && info.NumChannels == 1 && info.BytesPerSample == 2 && info.BlockAlign == 512);

	// The sample's own file is deleted; the file it is read from (+0x118)
	// is forgotten; the size left (+0x11C) stays.
	data.ExternalFile = new CountedFile;
	data.CurrentSampleFile = data.ExternalFile;
	data.CurrentSampleSize = 50;
	destroyed = 0;
	data.ClearCurrentSample();
	Check("clear current sample", destroyed == 1 && data.ExternalFile == nullptr && data.CurrentSampleFile == nullptr
		&& data.CurrentSampleSize == 50);
	data.ClearCurrentSample();
	Check("clear again is harmless", destroyed == 1);
	data.Samples = nullptr; // not ours to free

	// The destructor
	{
		AudioIDXData * owned = new AudioIDXData;
		owned->BagFile = new CountedFile;
		owned->ExternalFile = new CountedFile;
		owned->Samples = static_cast<AudioIDXEntry *>(::operator new(sizeof(AudioIDXEntry) * 2));
		destroyed = 0;
		delete owned;
		Check("destructor deletes both files", destroyed == 2);
	}

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
