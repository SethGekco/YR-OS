// Library Gamma 7 (Ares 0.A): sounds (new/misc/bagfiles,
// looseaudiofiles): audio01.idx to audio99.idx with their bags after
// audio.idx, later ones overriding; loose WAV files of any format the
// game plays (IMA ADPCM as well as PCM); gamma7.h.

#include "library/gamma7.h"

#include "audio/audioidxdata.h"
#include "platform/stricmp.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <new>
#include <string>
#include <vector>

namespace Library {
namespace Gamma7 {

namespace {

std::vector<AudioIDXData *> Extras;              // audio01 to audio99, kept for the session
// Sample names, upper case: the bag each is read from. Not reset with the
// library: the sound index is made once, when the sound system starts.
std::map<std::string, FileClass *> Sample_Bags;

std::string Upper(char const * text, std::size_t limit)
{
	std::string out;
	for (std::size_t i = 0; i < limit && text[i] != '\0'; ++i) {
		char const c = text[i];
		out.push_back(c >= 'a' && c <= 'z' ? static_cast<char>(c - 'a' + 'A') : c);
	}
	return out;
}

} // namespace

void Merge_Extra(AudioIDXData * index, AudioIDXData const * extra)
{
	if (index == nullptr || extra == nullptr || extra->Samples == nullptr) {
		return;
	}
	std::vector<AudioIDXEntry> added;
	for (int i = 0; i < extra->SampleCount; ++i) {
		AudioIDXEntry const & sample = extra->Samples[i];
		Sample_Bags[Upper(sample.Name, sizeof sample.Name)] = extra->BagFile;
		int const at = index->FindSampleIndex(sample.Name);
		if (at >= 0) {
			index->Samples[at] = sample; // the later bag's
			continue;
		}
		bool known = false;
		for (AudioIDXEntry & other : added) {
			if (Upper(other.Name, sizeof other.Name) == Upper(sample.Name, sizeof sample.Name)) {
				other = sample;
				known = true;
			}
		}
		if (!known) {
			added.push_back(sample);
		}
	}
	if (added.empty()) {
		return;
	}
	// The new names among the index's, sorted again (its binary search).
	int const count = index->SampleCount + static_cast<int>(added.size());
	AudioIDXEntry * const made =
		static_cast<AudioIDXEntry *>(::operator new(sizeof(AudioIDXEntry) * static_cast<std::size_t>(count)));
	if (index->SampleCount > 0 && index->Samples != nullptr) {
		std::memcpy(made, index->Samples, sizeof(AudioIDXEntry) * static_cast<std::size_t>(index->SampleCount));
	}
	std::memcpy(made + index->SampleCount, added.data(), sizeof(AudioIDXEntry) * added.size());
	std::qsort(made, static_cast<std::size_t>(count), sizeof(AudioIDXEntry), [](void const * left, void const * right) {
		return Platform_Stricmp(static_cast<AudioIDXEntry const *>(left)->Name, static_cast<AudioIDXEntry const *>(right)->Name);
	});
	if (index->Samples != nullptr) {
		::operator delete(static_cast<void *>(index->Samples));
	}
	index->Samples = made;
	index->SampleCount = count;
}

void Add_Extra_Bags(AudioIDXData * index)
{
	if (!In_Series() || index == nullptr) {
		return;
	}
	for (int n = 1; n <= 99; ++n) {
		char name[0x10];
		std::snprintf(name, sizeof name, "audio%02d", n);
		AudioIDXData * const extra = AudioIDXData::Create(name, nullptr);
		if (extra == nullptr) {
			continue;
		}
		Extras.push_back(extra);
		Merge_Extra(index, extra);
	}
}

FileClass * Sample_Bag(char const * name)
{
	if (!In_Series() || name == nullptr || Sample_Bags.empty()) {
		return nullptr;
	}
	auto const found = Sample_Bags.find(Upper(name, sizeof(AudioIDXEntry::Name)));
	return found != Sample_Bags.end() ? found->second : nullptr;
}

void Wav_Format(AudioSampleData const & format, AudioIDXEntry & entry)
{
	if (!In_Series() || format.Format != 1) {
		return;
	}
	// IMA ADPCM: 16-bit, the block alignment as the chunk size.
	entry.Flags = 8u | 4u | (format.NumChannels == 2 ? 1u : 0u);
	entry.ChunkSize = format.BlockAlign;
}

} // namespace Gamma7
} // namespace Library
