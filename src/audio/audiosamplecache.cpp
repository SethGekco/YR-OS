// The cache of loaded samples (wave 18, lower range): made, a sample given
// back, and destroyed.

#include "audio/audiobuffer.h"
#include "audio/audiocontroller.h"

#include <algorithm>
#include <cstring>
#include <new>

namespace {

// The samples' and the fragments' blocks on the host: no smaller than the
// executable's, and large enough for the host's structures.
unsigned SampleBlockSize()
{
	return static_cast<unsigned>(std::max<std::size_t>(0x64, sizeof(AudioSampleTag)));
}

unsigned FragmentBlockSize(int fragmentSize)
{
	return static_cast<unsigned>(fragmentSize) + static_cast<unsigned>(std::max<std::size_t>(0x1C, sizeof(AudioSoundFragmentTag)));
}

// The steps AudioSampleTag::Free and the cache's teardown share (in line
// three times in the executable): the sound's fragments back to the
// fragment pool, the sound forgotten, the sample back to the sample pool.
void GiveBack(AudioSampleTag * sample)
{
	AudioListNode * const chain = &sample->Sound.Fragments; // +0x24
	for (AudioListNode * node = chain->GetFirst(); node != nullptr; node = chain->GetFirst()) { // 0x407470
		AudioSoundFragmentTag * const fragment = static_cast<AudioSoundFragmentTag *>(node);
		fragment->Remove();     // 0x407450
		fragment->ClearOwner(); // 0x408600
		sample->Cache->FragmentPool->Give(fragment); // +0x3C, +0x04; 0x407530
	}
	sample->Sound.Forget(); // +0x1C; 0x408530
	sample->Cache->SamplePool->Give(sample); // +0x08
}

} // namespace

// gamemd 0x401FC0 AudioSampleTag::Free() (?)
void AudioSampleTag::Free()
{
	if (Prev != this) { // +0x04: in a ring
		Remove();
	}
	GiveBack(this); // the pool's Give a tail jump
}

AudioSampleCacheTag * AudioSampleCacheTag::Instance = nullptr; // 0x87E298

// gamemd 0x4019E0 AudioSampleCacheTag::Create(int, int, int, int) (?)
AudioSampleCacheTag * AudioSampleCacheTag::Create(void * owner, int bytes, int samples, int fragmentSize)
{
	// The owner arrives in ECX, `bytes` in EDX; `samples` and
	// `fragmentSize` on the stack (ret 8).
	AudioSampleCacheTag * const cache = new AudioSampleCacheTag{}; // 0x7C8E17, 0xE8 bytes zero-filled
	cache->Owner = owner;
	cache->FragmentSize = fragmentSize; // +0x18
	int const stride = fragmentSize + 0x1C;
	cache->FragmentPool = AudioPoolTag::Create(static_cast<unsigned>(bytes / stride), FragmentBlockSize(fragmentSize)); // 0x4074D0
	cache->SamplePool = AudioPoolTag::Create(static_cast<unsigned>(samples), SampleBlockSize());
	cache->Samples.InitHead(); // +0x0C; 0x4072C0
	if (cache->FragmentPool != nullptr && cache->SamplePool != nullptr) {
		return cache;
	}
	cache->Destroy(); // the same steps, in line
	return nullptr;
}

// gamemd 0x401B00 AudioSampleCacheTag::Destroy() (?)
void AudioSampleCacheTag::Destroy()
{
	for (AudioListNode * node = Samples.GetFirst(); node != nullptr; node = Samples.GetFirst()) {
		AudioSampleTag * const sample = static_cast<AudioSampleTag *>(node);
		if (sample->Prev != sample) {
			sample->Remove();
		}
		GiveBack(sample);
	}
	if (FragmentPool != nullptr) {
		AudioPoolTag::Destroy(FragmentPool); // 0x407510
	}
	if (SamplePool != nullptr) {
		AudioPoolTag::Destroy(SamplePool);
	}
	delete this; // 0x7C8B3D
}

// gamemd 0x401BB0 AudioSampleCacheTag::Find(int) (?)
AudioSampleTag * AudioSampleCacheTag::Find(int id)
{
	// The cache arrives in ECX, `id` in EDX.
	for (AudioListNode * node = Samples.Next; node != &Samples; node = node->Next) { // +0x0C
		AudioSampleTag * const sample = static_cast<AudioSampleTag *>(node);
		if (sample->ID == id && sample->Loaded != 0) { // +0x14, +0x18
			return sample;
		}
	}
	return nullptr;
}

// gamemd 0x401BE0 AudioSampleCacheTag::ForgetLoaded() (?)
void AudioSampleCacheTag::ForgetLoaded()
{
	for (AudioListNode * node = Samples.Next; node != &Samples; node = node->Next) {
		static_cast<AudioSampleTag *>(node)->Loaded = 0; // +0x18
	}
}

// gamemd 0x401EF0 AudioSampleCacheTag::FreeLastUnused() (?)
int AudioSampleCacheTag::FreeLastUnused()
{
	AudioListNode * node = Samples.GetLast(); // +0x0C; 0x407480
	while (node != nullptr && static_cast<AudioSampleTag *>(node)->UseCount != 0) { // +0x0C
		node = node->GetLast(); // the entry before it, null at the head
	}
	if (node == nullptr) {
		return 0;
	}
	static_cast<AudioSampleTag *>(node)->Free(); // 0x401FC0's steps, in line
	return 1;
}
