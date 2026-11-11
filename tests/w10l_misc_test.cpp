// Sound shutdown and the gadgets' colour scheme (wave 10b, lower range).
// VERIFIES 0x404E70 (AudioEventTag::DestroyAll)
// VERIFIES 0x406E80 (Audio::StopEffects)
// VERIFIES 0x406EE0 (Audio::StopAll)
// VERIFIES 0x4E12D0 (GadgetClass::GetColorScheme)
//
// Expected values by hand from the pseudocode and the disassembly.
#include "audio/audiocontroller.h"
#include "audio/audiostream.h"
#include "convert/colorscheme.h"
#include "ui/gadgetclass.h"

#include <cstdio>
#include <cstdlib>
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

void Start_System(unsigned blocks)
{
	AudioController::SystemStarted = 1;
	AudioEventTag::Enabled = 1;
	AudioEventTag::Ready = 1;
	AudioEventTag::List.InitHead();
	AudioEventTag::Pool = AudioPoolTag::Create(blocks, sizeof(AudioEventTag));
	AudioEventTag::Count = 0;
	AudioEventTag::Peak = 0;
	AudioEventTag::NextStamp = 1;
}

void Stop_System()
{
	AudioPoolTag::Destroy(AudioEventTag::Pool);
	AudioEventTag::Pool = nullptr;
	AudioEventTag::List.InitHead();
	AudioEventTag::Count = 0;
	AudioEventTag::Ready = 0;
	AudioController::SystemStarted = 0;
}

// Two events from the pool (the second one stopped already) and one from
// the heap.
void Make_Events(AudioEventClassTag & type)
{
	AudioEventTag * const first = AudioEventTag::Create(&type);
	AudioEventTag * const second = AudioEventTag::Create(&type);
	second->Flags = 1;
	AudioEventTag * const heap = new (::operator new(sizeof(AudioEventTag))) AudioEventTag{};
	heap->InitNode();
	heap->Flags = 0x80;
	heap->Stamp = 99;
	AudioEventTag::List.AddTail(heap);
	++AudioEventTag::Count;
	Check("setup: three events", first != nullptr && second != nullptr && AudioEventTag::Count == 3
		&& AudioEventTag::List.Count() == 3);
}

// How many blocks the pool hands out now (all are given back).
int Free_Blocks()
{
	void * taken[8];
	int n = 0;
	while (n < 8) {
		void * const block = AudioEventTag::Pool->Take();
		if (block == nullptr) {
			break;
		}
		taken[n++] = block;
	}
	for (int i = 0; i < n; ++i) {
		AudioEventTag::Pool->Give(taken[i]);
	}
	return n;
}

void Test_DestroyAll()
{
	Start_System(2);
	AudioEventClassTag type;
	type.SamplesOK = 1;
	Make_Events(type);
	Check("setup: the pool is empty", Free_Blocks() == 0);

	// Nothing while the sound system is not started.
	AudioController::SystemStarted = 0;
	AudioEventTag::DestroyAll();
	Check("DestroyAll: not started", AudioEventTag::Count == 3 && AudioEventTag::List.Count() == 3);
	AudioController::SystemStarted = 1;

	AudioEventTag::DestroyAll();
	Check("DestroyAll: the list is empty", AudioEventTag::List.Next == &AudioEventTag::List
		&& AudioEventTag::List.Count() == 0);
	Check("DestroyAll: none counted", AudioEventTag::Count == 0);
	Check("DestroyAll: the pool has its blocks back, the heap event went to the heap", Free_Blocks() == 2);
	// Again with nothing listed.
	AudioEventTag::DestroyAll();
	Check("DestroyAll: empty list", AudioEventTag::Count == 0);

	// StopEffects without a device: the events only.
	AudioDeviceTag * const savedDevice = Audio::Device;
	Audio::Device = nullptr;
	Make_Events(type);
	Audio::StopEffects();
	Check("StopEffects: no device", AudioEventTag::Count == 0 && AudioEventTag::List.Count() == 0 && Free_Blocks() == 2);

	// With a device its channels of group 1 are halted first.
	static AudioDriverTag driver;
	driver.Stop = [](AudioChannelTag * channel) { channel->Flags &= ~5u; }; // what the device does
	driver.Lock = [](AudioChannelTag *) {};
	driver.Unlock = [](AudioChannelTag *) {};
	static AudioDeviceTag device;
	device.Channels.InitHead();
	static AudioChannelTag effect;
	static AudioChannelTag music;
	effect.InitNode();
	music.InitNode();
	effect.Driver = &driver;
	music.Driver = &driver;
	effect.Group = 1;
	music.Group = 0x1000;
	// Flag 1: playing; a halted channel loses it.
	effect.Flags = 1;
	music.Flags = 1;
	device.Channels.AddTail(&effect);
	device.Channels.AddTail(&music);
	Audio::Device = &device;
	Make_Events(type);
	Audio::StopEffects();
	Check("StopEffects: the events", AudioEventTag::Count == 0 && AudioEventTag::List.Count() == 0);
	Check("StopEffects: group 1 is halted, the others are not", (effect.Flags & 1) == 0 && (music.Flags & 1) != 0);

	// StopAll halts the streams as well: with the stream list not ready
	// that part does nothing.
	effect.Flags = 1;
	int const savedReady = AudioStream::ListReady;
	AudioStream::ListReady = 0;
	Make_Events(type);
	Audio::StopAll();
	Check("StopAll: the events and the channels", AudioEventTag::Count == 0 && (effect.Flags & 1) == 0
		&& (music.Flags & 1) != 0);
	AudioStream::ListReady = savedReady;

	effect.Remove();
	music.Remove();
	Audio::Device = savedDevice;
	Stop_System();
}

void Test_ColorScheme()
{
	Check("GetColorScheme: the name", std::strcmp(GadgetClass::ColorSchemeName, "Grey") == 0);
	Check("GetColorScheme: no scheme", GadgetClass::GetColorScheme() == 0);
	// A scheme of that name with another shade count does not count.
	ColorScheme * const shaded = new ColorScheme;
	shaded->ID = static_cast<char *>(std::malloc(5));
	std::strcpy(shaded->ID, "Grey");
	shaded->ShadeCount = 53;
	Check("GetColorScheme: another shade count", GadgetClass::GetColorScheme() == 0);
	ColorScheme * const other = new ColorScheme;
	other->ID = static_cast<char *>(std::malloc(4));
	std::strcpy(other->ID, "Red");
	Check("GetColorScheme: another name", GadgetClass::GetColorScheme() == 0);
	// The name is compared without case; the answer is the scheme's
	// ArrayIndex, one more than its index.
	ColorScheme * const grey = new ColorScheme;
	grey->ID = static_cast<char *>(std::malloc(5));
	std::strcpy(grey->ID, "grey");
	Check("GetColorScheme: found", GadgetClass::GetColorScheme() == grey->ArrayIndex
		&& grey->ArrayIndex == ColorScheme::Array.Count);
	delete grey;
	delete other;
	delete shaded;
	Check("GetColorScheme: gone again", GadgetClass::GetColorScheme() == 0);
}

} // namespace

int main()
{
	Test_DestroyAll();
	Test_ColorScheme();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
