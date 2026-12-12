// The compiled-out functions of 0x401000..0x4FFFFF (wave 25b, lower
// range): the lone `ret` copies nothing references, the true and zero
// answers, the one-word `ret 4` true, the object answered, the two-word
// `ret 8`, the video description stub that clears its buffer's first
// byte; the small audio members (the volume's Immediate, the stream's
// name, busy count and fade-in, the volume's motion test, the buffer's full test,
// its items' ring step and its cursors' other one, the buffer cursor's
// Hold, Which, Error and Offset, the list's wrapping walks and the pool's
// free count; the channel's taken bit, the sample's use count and ID, the
// event's pause count and the events' switch, the device's format copy
// and channel counts, the primary buffer, the index's entry, the failure
// code), the animation
// file's first page, the fading tables' size and the credits line's
// scroll. Expected values by hand
// from the disassembly.
// VERIFIES 0x420360
// VERIFIES 0x438E60
// VERIFIES 0x4503E0
// VERIFIES 0x48C8A0
// VERIFIES 0x4A3650
// VERIFIES 0x4A5090
// VERIFIES 0x4C5EC0
// VERIFIES 0x4C5ED0
// VERIFIES 0x4C6170
// VERIFIES 0x4CAEF0
// VERIFIES 0x4CAF00
// VERIFIES 0x4CAF10
// VERIFIES 0x4C91B0
// VERIFIES 0x4A3B30
// VERIFIES 0x414A10
// VERIFIES 0x4A3C00
// VERIFIES 0x42E6C0
// VERIFIES 0x4A8410
// VERIFIES 0x465D80
// VERIFIES 0x4C2C30
// VERIFIES 0x4C38D0
// VERIFIES 0x426740
// VERIFIES 0x407160
// VERIFIES 0x4080A0
// VERIFIES 0x408EB0
// VERIFIES 0x408EC0
// VERIFIES 0x408ED0
// VERIFIES 0x4090F0
// VERIFIES 0x409330
// VERIFIES 0x407090
// VERIFIES 0x407F80
// VERIFIES 0x408D60
// VERIFIES 0x408E50
// VERIFIES 0x409340
// VERIFIES 0x407490
// VERIFIES 0x4074B0
// VERIFIES 0x407540
// VERIFIES 0x402430
// VERIFIES 0x401FB0
// VERIFIES 0x402020
// VERIFIES 0x405490
// VERIFIES 0x406730
// VERIFIES 0x406740
// VERIFIES 0x406750
// VERIFIES 0x4031B0
// VERIFIES 0x403490
// VERIFIES 0x4034A0
// VERIFIES 0x40A7B0
// VERIFIES 0x4011B0
// VERIFIES 0x403460
// VERIFIES 0x4080B0
// VERIFIES 0x4C3CE0
#include "audio/audiobuffer.h"
#include "audio/audioidxdata.h"
#include "audio/audiocontroller.h"
#include "audio/audiolist.h"
#include "audio/audiostream.h"
#include "audio/volumestruct.h"
#include "convert/fadingtable.h"
#include "drawing/videomodeset.h"
#include "ego/egoclass.h"
#include "movie/animfile.h"
#include "platform/dsound.h"
#include "runtime/emptystubs.h"

#include <cstdio>
#include <cstring>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

} // namespace

int main()
{
	EmptyStubs::Nothing();
	EmptyStubs::Ignore2(1, 2);
	Check("true", EmptyStubs::True());
	Check("zero", EmptyStubs::Zero() == 0);

	char buffer[8] = "abcdefg";
	Video_Description_Stub(buffer);
	Check("video description: the first byte cleared, the rest kept", buffer[0] == '\0' && buffer[1] == 'b'
		&& std::memcmp(buffer + 1, "bcdefg", 7) == 0);

	Check("true, one word", EmptyStubs::True1(5));
	int object = 0;
	Check("the object answered", EmptyStubs::Self(&object) == &object);

	Check("fading tables' size", Remap_Fading_Tables_Size(0) == 0x100 && Remap_Fading_Tables_Size(3) == 0x400
		&& Remap_Fading_Tables_Size(-1) == 0);
	Check("animation file: page 0 at 0xB00", AnimFile::FirstPage() == 0xB00);

	VolumeStruct volume;
	volume.Flags = VolumeStruct::Changed;
	volume.Target = 77;
	volume.SetImmediate();
	Check("volume: Immediate set, the rest kept", volume.Flags == (VolumeStruct::Changed | VolumeStruct::Immediate)
		&& volume.Target == 77);

	static AudioStream stream;
	stream.SetName("Intro");
	Check("stream: its name", stream.GetName() == stream.Name && std::strcmp(stream.GetName(), "Intro") == 0);

	AudioBufferCursorTag cursor;
	cursor.Which = 1;
	cursor.Error = 0x80040000u;
	cursor.Offset = 0x1234;
	Check("cursor: SetHold answers 0", cursor.SetHold(9) == 0 && cursor.Hold == 9 && cursor.GetHold() == 9);
	Check("cursor: the reads", cursor.GetWhich() == 1 && cursor.GetError() == static_cast<int>(0x80040000u)
		&& cursor.GetOffset() == 0x1234);

	volume.Current = 5;
	volume.Target = 5;
	Check("volume: at rest", !volume.IsMoving());
	volume.Target = 6;
	Check("volume: moving", volume.IsMoving());

	static AudioChannelTag fading;
	stream.Channel = &fading;
	fading.Levels.Volume.Flags = VolumeStruct::Immediate;
	fading.Levels.Volume.Current = 0x1000;
	fading.Levels.Volume.Target = 0x2000;
	stream.FadeIn();
	Check("stream: fading in to 0x4000", fading.Levels.Volume.Target == 0x40000000
		&& (fading.Levels.Volume.Flags & VolumeStruct::Immediate) == 0);
	stream.Channel = nullptr;

	stream.Busy = 0;
	stream.AddBusy();
	stream.AddBusy();
	Check("stream: busy twice", stream.Busy == 2);
	stream.Busy = 0;

	AudioBufferTag * const ring = AudioBufferTag::Create();
	if (ring != nullptr) {
		Check("buffer: the other cursor", ring->Cursors[0].Other() == &ring->Cursors[1]
			&& ring->Cursors[1].Other() == &ring->Cursors[0]);
		ring->Cursors[0].Limit = 10;
		ring->Cursors[0].Done = 4;
		Check("buffer: room left", !ring->IsFull());
		ring->Cursors[0].Done = 10;
		Check("buffer: full", ring->IsFull());

		static AudioBufferItemTag first;
		static AudioBufferItemTag second;
		first.InitNode();
		second.InitNode();
		ring->Items.AddTail(&first);
		first.Owner = ring;
		Check("items: one, its own next over the head", first.NextInRing() == &first);
		ring->Items.AddTail(&second);
		second.Owner = ring;
		Check("items: the next, then round past the head", first.NextInRing() == &second
			&& second.NextInRing() == &first);
		first.Remove();
		second.Remove();
		ring->Destroy();
	} else {
		Check("buffer: made", false);
	}

	AudioListNode head;
	head.InitHead();
	AudioListNode a;
	AudioListNode b;
	a.InitNode();
	b.InitNode();
	Check("list: an empty ring, null", head.NextWrapped() == nullptr && head.PrevWrapped() == nullptr);
	head.AddTail(&a);
	head.AddTail(&b);
	Check("list: from the head, the ends", head.NextWrapped() == &a && head.PrevWrapped() == &b);
	Check("list: past the head, round", b.NextWrapped() == &a && a.PrevWrapped() == &b);
	Check("list: the neighbours", a.NextWrapped() == &b && b.PrevWrapped() == &a);
	a.Remove();
	b.Remove();

	AudioPoolTag * const pool = AudioPoolTag::Create(3, 8);
	if (pool != nullptr) {
		Check("pool: three free", pool->FreeCount() == 3);
		void * const block = pool->Take();
		Check("pool: two free", pool->FreeCount() == 2);
		pool->Give(block);
		Check("pool: three again", pool->FreeCount() == 3);
		AudioPoolTag::Destroy(pool);
	} else {
		Check("pool: made", false);
	}

	static AudioChannelTag channel;
	channel.Flags = 0x1D;
	Check("channel: taken, the bit itself", channel.IsTaken() == 8);
	channel.Flags = 0x17;
	Check("channel: not taken", channel.IsTaken() == 0);
	channel.Flags = 0;

	static AudioSampleTag sample;
	sample.UseCount = 3;
	sample.ID = 41;
	Check("sample: use count and ID", sample.GetUseCount() == 3 && sample.GetID() == 41);

	static AudioEventTag event;
	event.PauseCount = 2;
	Check("event: pause count", event.GetPauseCount() == 2);
	event.PauseCount = 0;
	int const enabled = AudioEventTag::Enabled;
	AudioEventTag::Disable();
	Check("events: disabled", AudioEventTag::Enabled == 0 && AudioEventTag::IsEnabled() == 0);
	AudioEventTag::Enable();
	Check("events: enabled", AudioEventTag::Enabled == 1 && AudioEventTag::IsEnabled() == 1);
	AudioEventTag::Enabled = enabled;

	static AudioDeviceTag device;
	AudioSampleData format{};
	format.SampleRate = 22050;
	format.NumChannels = 2;
	format.Flags = 7;
	device.SetFormat(&format);
	Check("device: the format copied", device.Format.SampleRate == 22050 && device.Format.NumChannels == 2
		&& device.Format.Flags == 7);
	device.unknown_F4 = 100;
	device.ChannelCount = 6;
	Check("device: the channel counts", device.GetMostChannels() == 100 && device.GetChannelCount() == 6);

	AudioIDXEntry entries[3] = {};
	AudioIDXData index;
	index.Samples = entries;
	Check("index: an entry by number", index.GetEntry(0) == &entries[0] && index.GetEntry(2) == &entries[2]);
	index.Samples = nullptr;
	Check("failure code", EmptyStubs::Failure() == static_cast<int>(0x80040000u));

	EgoClass line;
	line.Y = -10;
	Check("credits line: 2 up, still on", !line.Scroll(2) && line.Y == -12);
	line.Y = -19;
	Check("credits line: 2 up, gone", line.Scroll(2) && line.Y == -21);
	line.Y = -18;
	Check("credits line: at -20, still on", !line.Scroll(2) && line.Y == -20);
	Check("credits line: down again", !line.Scroll(-30) && line.Y == 10);

	Check("the primary buffer", Audio::PrimaryBuffer() == static_cast<void *>(Platform::PrimaryBuffer));

	if (failures == 0) {
		std::printf("w25l_stubs: all passed\n");
	}
	return failures == 0 ? 0 : 1;
}
