// The cache of loaded samples (wave 18, lower range): made with its two
// pools, a sample given back, and the whole cache destroyed.
//
// Expected values by hand from the disassembly. The pools are counted by
// taking blocks until none is left. The samples and fragments the
// teardown gives back come from a pool of the test's, which outlives the
// cache, so that what was done to them can be read afterwards.
// VERIFIES 0x4019E0
// VERIFIES 0x401B00
// VERIFIES 0x401FC0
#include "audio/audiobuffer.h"
#include "audio/audiocontroller.h"
#include "runtime/fixes.h"

#include <algorithm>
#include <cstdio>
#include <new>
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

int Drain(AudioPoolTag * pool, std::vector<void *> & taken)
{
	int count = 0;
	for (void * block = pool->Take(); block != nullptr; block = pool->Take()) {
		taken.push_back(block);
		++count;
	}
	return count;
}

void GiveAll(AudioPoolTag * pool, std::vector<void *> & taken)
{
	for (void * block : taken) {
		pool->Give(block);
	}
	taken.clear();
}

char sound[4][16];
int owner = 5;

AudioSampleTag * MakeSample(void * block, AudioSampleCacheTag * cache)
{
	AudioSampleTag * const sample = new (block) AudioSampleTag;
	sample->InitNode();
	sample->Sound.Init();
	sample->Cache = cache;
	return sample;
}

AudioSoundFragmentTag * MakeFragment(void * block, AudioSampleTag * sample, int which)
{
	AudioSoundFragmentTag * const fragment = new (block) AudioSoundFragmentTag;
	fragment->Init(sound[which], 16);
	sample->Sound.AddFragment(fragment);
	return fragment;
}

void TestCreate()
{
	// 1,000 bytes of 100-byte fragments: 1,000 / 128 = 7; three samples.
	AudioSampleCacheTag * const cache = AudioSampleCacheTag::Create(&owner, 1000, 3, 100);
	Check("create: made", cache != nullptr);
	if (cache == nullptr) {
		return;
	}
	Check("create: the words", cache->Owner == &owner && cache->FragmentSize == 100 && cache->FragmentPool != nullptr
		&& cache->SamplePool != nullptr);
	Check("create: the ring an empty head", cache->Samples.Next == &cache->Samples
		&& cache->Samples.Key == reinterpret_cast<std::uintptr_t>(&cache->Samples));
	std::vector<void *> fragments;
	std::vector<void *> samples;
	Check("create: seven fragments", Drain(cache->FragmentPool, fragments) == 7);
	Check("create: three samples", Drain(cache->SamplePool, samples) == 3);
	// A fragment block holds the header and the 100 bytes; a sample block
	// a sample.
	std::fill_n(static_cast<unsigned char *>(fragments[0]), sizeof(AudioSoundFragmentTag) + 100, 0xAB);
	new (samples[0]) AudioSampleTag;
	GiveAll(cache->FragmentPool, fragments);
	GiveAll(cache->SamplePool, samples);

	// Free: a sample of the ring with two fragments.
	AudioSampleTag * const sample = MakeSample(cache->SamplePool->Take(), cache);
	AudioSoundFragmentTag * const first = MakeFragment(cache->FragmentPool->Take(), sample, 0);
	AudioSoundFragmentTag * const second = MakeFragment(cache->FragmentPool->Take(), sample, 1);
	cache->Samples.AddTail(sample);
	Check("free: set up", sample->Sound.Size == 32 && first->Owner == &sample->Sound && cache->Samples.Count() == 1);
	sample->Free();
	Check("free: out of the ring", cache->Samples.Count() == 0);
	Check("free: the chain emptied, owners forgotten", sample->Sound.Fragments.Next == &sample->Sound.Fragments
		&& first->Owner == nullptr && second->Owner == nullptr);
	// Given back in chain order: the second is handed out first.
	Check("free: the fragments back", cache->FragmentPool->Take() == second && cache->FragmentPool->Take() == first);
	Check("free: the sample back", cache->SamplePool->Take() == sample);
	cache->FragmentPool->Give(first);
	cache->FragmentPool->Give(second);
	// A sample in no ring (linked to itself) and without fragments.
	sample->InitNode();
	sample->Sound.Init();
	sample->Free();
	Check("free: in no ring", cache->SamplePool->Take() == sample && cache->FragmentPool->Take() == second);
	cache->FragmentPool->Give(second);
	cache->SamplePool->Give(sample);

	cache->Destroy(); // an empty cache: the pools and the cache freed
}

void TestDestroy()
{
	AudioPoolTag * const mine = AudioPoolTag::Create(6, 256);
	// A pool of no blocks links 0xFFFFFFFF items in the executable (a
	// fault): the cache has one fragment block and one sample block by
	// default, none only with FIX AudioPoolEmptyCount.
	AudioSampleCacheTag * cache = nullptr;
	if constexpr (Fixes::Enabled) {
		// FIX AudioPoolEmptyCount
		cache = AudioSampleCacheTag::Create(nullptr, 0, 0, 64);
		Check("destroy: made with no blocks", cache != nullptr && cache->FragmentPool->Take() == nullptr
			&& cache->SamplePool->Take() == nullptr);
	} else {
		cache = AudioSampleCacheTag::Create(nullptr, 64 + 0x1C, 1, 64);
		Check("destroy: made with one block each", cache != nullptr);
	}
	if (cache == nullptr || mine == nullptr) {
		return;
	}
	AudioSampleTag * const a = MakeSample(mine->Take(), cache);
	AudioSampleTag * const b = MakeSample(mine->Take(), cache);
	AudioSoundFragmentTag * const a1 = MakeFragment(mine->Take(), a, 0);
	AudioSoundFragmentTag * const b1 = MakeFragment(mine->Take(), b, 2);
	AudioSoundFragmentTag * const b2 = MakeFragment(mine->Take(), b, 3);
	cache->Samples.AddTail(a);
	cache->Samples.AddTail(b);
	cache->Destroy();
	Check("destroy: each sample out of the ring", a->Prev == a && b->Prev == b);
	Check("destroy: each fragment out, its owner forgotten", a1->Prev == a1 && b1->Prev == b1 && b2->Prev == b2
		&& a1->Owner == nullptr && b1->Owner == nullptr && b2->Owner == nullptr);
	Check("destroy: the chains empty", a->Sound.Fragments.Next == &a->Sound.Fragments
		&& b->Sound.Fragments.Next == &b->Sound.Fragments);
	AudioPoolTag::Destroy(mine);
}

} // namespace

int main()
{
	TestCreate();
	TestDestroy();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w18l_samplecache: all passed\n");
	return 0;
}
