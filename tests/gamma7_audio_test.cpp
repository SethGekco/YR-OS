// Library Gamma 7 (Ares 0.A): sounds. An extra bag's index merged into
// audio.idx's (same names replaced, new ones added in order, a later bag
// over an earlier one) and its samples read from their own bag; a loose
// IMA ADPCM WAV described as such. Add_Extra_Bags (CCFileClass finding
// audio01.idx to audio99.idx) and the hooks (AudioIDXData::StartSample,
// Gamma1's loose samples) are checked by the code review.

#include "w12n_common.h"

#include "audio/audioidxdata.h"
#include "library/gamma7.h"
#include "library/library.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <new>

using namespace W12n;

namespace {

AudioIDXEntry Entry(char const * name, int offset)
{
	AudioIDXEntry entry{};
	std::strncpy(entry.Name, name, sizeof entry.Name - 1);
	entry.Offset = offset;
	entry.Size = 100;
	entry.SampleRate = 22050;
	entry.Flags = 6;
	return entry;
}

void Fill(AudioIDXData & index, std::initializer_list<AudioIDXEntry> entries)
{
	index.SampleCount = static_cast<int>(entries.size());
	index.Samples = static_cast<AudioIDXEntry *>(::operator new(sizeof(AudioIDXEntry) * entries.size()));
	int i = 0;
	for (AudioIDXEntry const & entry : entries) {
		index.Samples[i++] = entry;
	}
}

void TestBags()
{
	FileClass * const first = reinterpret_cast<FileClass *>(std::uintptr_t{0x1000}); // never opened
	FileClass * const second = reinterpret_cast<FileClass *>(std::uintptr_t{0x2000});
	AudioIDXData * const index = new AudioIDXData;   // kept: its destructor would close the bags
	AudioIDXData * const audio01 = new AudioIDXData; // kept
	AudioIDXData * const audio02 = new AudioIDXData; // kept
	Fill(*index, {Entry("g7aboom", 0), Entry("g7ahit", 100), Entry("g7azap", 200)});
	Fill(*audio01, {Entry("g7ahit", 0), Entry("g7anew", 100)});
	Fill(*audio02, {Entry("G7ANEW", 50), Entry("g7aaah", 150)});
	audio01->BagFile = first;
	audio02->BagFile = second;

	Library::Clear();
	Library::Select(Library::Id::Gamma7);
	Library::Gamma7::Merge_Extra(index, audio01);
	Library::Gamma7::Merge_Extra(index, audio02);
	CheckIs("gamma7: five names", index->SampleCount, 5);
	Check("gamma7: sorted", std::strcmp(index->Samples[0].Name, "g7aaah") == 0
		&& std::strcmp(index->Samples[4].Name, "g7azap") == 0);
	int const hit = index->FindSampleIndex("G7AHIT");
	Check("gamma7: the bag's sample replaced", hit >= 0 && index->Samples[hit].Offset == 0);
	int const fresh = index->FindSampleIndex("g7anew");
	Check("gamma7: a later bag over an earlier one", fresh >= 0 && index->Samples[fresh].Offset == 50);
	Check("gamma7: read from its own bag", Library::Gamma7::Sample_Bag("g7ahit") == first
		&& Library::Gamma7::Sample_Bag("g7anew") == second && Library::Gamma7::Sample_Bag("G7AAAH") == second);
	Check("gamma7: audio.idx's from audio.bag", Library::Gamma7::Sample_Bag("g7aboom") == nullptr);
	Library::Clear();
	Library::Select(Library::Id::Gamma6);
	Check("gamma6: audio.bag", Library::Gamma7::Sample_Bag("g7ahit") == nullptr);
	Library::Clear();
	audio01->BagFile = nullptr;
	audio02->BagFile = nullptr;
}

void TestWav()
{
	AudioSampleData adpcm;
	adpcm.Clear();
	adpcm.Format = 1;
	adpcm.NumChannels = 2;
	adpcm.BlockAlign = 1024;
	adpcm.BytesPerSample = 2;
	AudioIDXEntry entry = Entry("g7awav", 0);
	entry.Flags = 7; // as the PCM branch wrote it
	Library::Clear();
	Library::Select(Library::Id::Gamma6);
	Library::Gamma7::Wav_Format(adpcm, entry);
	Check("gamma6: read as PCM", entry.Flags == 7 && entry.ChunkSize == 0);
	Library::Clear();
	Library::Select(Library::Id::Gamma7);
	Library::Gamma7::Wav_Format(adpcm, entry);
	Check("gamma7: IMA ADPCM, stereo", entry.Flags == (8u | 4u | 1u) && entry.ChunkSize == 1024);
	AudioSampleData pcm = adpcm;
	pcm.Format = 0;
	entry.Flags = 6;
	entry.ChunkSize = 0;
	Library::Gamma7::Wav_Format(pcm, entry);
	Check("gamma7: PCM as it was", entry.Flags == 6 && entry.ChunkSize == 0);
	Library::Clear();
}

} // namespace

int main()
{
	static World world;
	world.Reset();
	TestBags();
	TestWav();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
