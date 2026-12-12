// VERIFIES 0x401F90 (AudioSampleTag::Release)
// VERIFIES 0x4025B0 (AudioChannelTag::Halt)
// VERIFIES 0x4026A0 (AudioChannelTag::Lock)
// VERIFIES 0x4026B0 (AudioChannelTag::Unlock)
// VERIFIES 0x4026F0 (AudioChannelTag::ClearFlag10)
// VERIFIES 0x405C00 (AudioController::~AudioController)
// VERIFIES 0x405D40 (AudioController::Stop)
// VERIFIES 0x405FD0 (AudioController::End)
// Expected values by hand: the driver entries write a letter each into a
// log (L lock, S stop, U unlock, C the channel's callback), so the order of
// the calls of each function can be read off: Halt of a playing channel is
// "LSUC", of an idle one "LUC"; Stop of an event with flag 2 halts and then
// clears flag 0x10: "LSUC" + "LU".
#include "audio/audiocontroller.h"

#include <cstdint>
#include <cstdio>
#include <new>
#include <string>

namespace
{

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

std::string calls;
AudioChannelTag * lastChannel = nullptr;

void DriverStop(AudioChannelTag * channel)
{
	calls += 'S';
	lastChannel = channel;
}

void DriverLock(AudioChannelTag * channel)
{
	calls += 'L';
	lastChannel = channel;
}

void DriverUnlock(AudioChannelTag * channel)
{
	calls += 'U';
	lastChannel = channel;
}

void ChannelDone(AudioChannelTag * channel)
{
	calls += 'C';
	lastChannel = channel;
}

AudioDriverTag MakeDriver()
{
	AudioDriverTag made;
	made.Stop = DriverStop;
	made.Lock = DriverLock;
	made.Unlock = DriverUnlock;
	return made;
}

AudioDriverTag driver = MakeDriver();

AudioEventClassTag * Sound(std::uintptr_t which)
{
	// Never read: only compared.
	return reinterpret_cast<AudioEventClassTag *>(which * 0x100);
}

// An event that plays `type` through `channel` with two samples, and a
// handle holding it.
struct Scene
{
	AudioChannelTag Channel;
	AudioSampleTag First;
	AudioSampleTag Second;
	AudioEventTag Event;
	AudioController Handle;

	explicit Scene(unsigned eventFlags)
	{
		Channel.Driver = &driver;
		Channel.Event = &Event;
		Channel.Callback = ChannelDone;
		Channel.Flags = 0x11;
		Channel.unknown_90 = 1;
		Channel.unknown_98 = 2;
		Channel.unknown_9C = 3;
		Channel.unknown_B4 = 4;
		Channel.unknown_B8 = 5;
		Channel.unknown_168 = 6;
		First.UseCount = 2;
		Second.UseCount = 1;
		Event.Flags = eventFlags;
		Event.State = 1;
		Event.Type = Sound(1);
		Event.Samples[0] = &First;
		Event.Samples[1] = &Second;
		Event.SampleCount = 2;
		Event.Channel = &Channel;
		Event.Stamp = 77;
		Handle.SetEvent(&Event, nullptr);
		calls.clear();
		lastChannel = nullptr;
	}

	bool EventStopped() const
	{
		return (Event.Flags & 1) != 0 && Event.State == 4 && Event.Stamp == 0 && Event.Controller == nullptr
			&& Event.SampleCount == 0 && Event.Samples[0] == nullptr && Event.Samples[1] == nullptr
			&& First.UseCount == 1 && Second.UseCount == 0;
	}

	bool EventUntouched(unsigned flags) const
	{
		return Event.Flags == flags && Event.State == 1 && Event.Stamp == 77 && Event.SampleCount == 2
			&& Event.Samples[0] == &First && Event.Samples[1] == &Second && First.UseCount == 2
			&& Second.UseCount == 1 && Event.Channel == &Channel;
	}

	bool ChannelFreed() const
	{
		return Channel.Event == nullptr && Channel.Callback == nullptr && Channel.unknown_90 == 0
			&& Channel.unknown_98 == 0 && Channel.unknown_9C == 0 && Channel.unknown_B4 == 0
			&& Channel.unknown_B8 == 0 && (Channel.Flags & 0x10) == 0 && Event.Channel == nullptr;
	}

	bool ChannelUntouched() const
	{
		return Channel.Callback == ChannelDone && Channel.unknown_90 == 1 && Channel.unknown_98 == 2
			&& Channel.unknown_9C == 3 && Channel.unknown_B4 == 4 && Channel.unknown_B8 == 5
			&& Channel.Flags == 0x11 && Channel.unknown_168 == 6;
	}
};

void TestSampleAndChannel()
{
	AudioSampleTag sample;
	sample.UseCount = 2;
	sample.Release();
	Check("Release: one user less", sample.UseCount == 1);
	sample.Release();
	Check("Release: the last user", sample.UseCount == 0);
	sample.Release();
	Check("Release: not below zero", sample.UseCount == 0);
	sample.UseCount = -5;
	sample.Release();
	Check("Release: a negative count becomes zero", sample.UseCount == 0);

	AudioChannelTag channel;
	channel.Driver = &driver;

	calls.clear();
	channel.Lock();
	Check("Lock: the driver's entry, with the channel", calls == "L" && lastChannel == &channel);
	calls.clear();
	lastChannel = nullptr;
	channel.Unlock();
	Check("Unlock: the driver's entry, with the channel", calls == "U" && lastChannel == &channel);

	calls.clear();
	channel.Flags = 0xFFFFFFFFu;
	channel.ClearFlag10();
	Check("ClearFlag10: between lock and unlock", calls == "LU");
	Check("ClearFlag10: only that flag", channel.Flags == 0xFFFFFFEFu);
	channel.ClearFlag10();
	Check("ClearFlag10: again changes nothing", channel.Flags == 0xFFFFFFEFu);

	// Halt: the device is stopped only with flag 1 or 4.
	channel.Flags = 0;
	channel.unknown_168 = 9;
	calls.clear();
	channel.Halt();
	Check("Halt: an idle channel without a callback", calls == "LU" && channel.unknown_168 == 0);
	channel.Callback = ChannelDone;
	channel.unknown_168 = 9;
	calls.clear();
	channel.Halt();
	Check("Halt: an idle channel with a callback", calls == "LUC" && channel.unknown_168 == 0);
	Check("Halt: the callback stays", channel.Callback == ChannelDone);
	channel.Flags = 1;
	calls.clear();
	lastChannel = nullptr;
	channel.Halt();
	Check("Halt: flag 1 stops the device", calls == "LSUC" && lastChannel == &channel);
	channel.Flags = 4;
	calls.clear();
	channel.Halt();
	Check("Halt: flag 4 stops the device", calls == "LSUC");
	channel.Flags = 0xFFFFFFFAu; // every flag but 1 and 4
	calls.clear();
	channel.Halt();
	Check("Halt: other flags do not", calls == "LUC" && channel.Flags == 0xFFFFFFFAu);
}

void TestStop()
{
	AudioController::SystemStarted = 1;
	{
		// An event with flag 2: its channel is halted, then released.
		Scene scene(2);
		scene.Handle.Stop();
		Check("Stop: halt, then the flag", calls == "LSUCLU");
		Check("Stop: the event is stopped", scene.EventStopped() && (scene.Event.Flags & 2) != 0);
		Check("Stop: the channel is free", scene.ChannelFreed() && scene.Channel.unknown_168 == 0);
		Check("Stop: the handle forgets", scene.Handle.Event == nullptr && scene.Handle.EventType == nullptr);
		Check("Stop: the handle keeps the index and the stamp",
			scene.Handle.AudioIndex == &AudioIDXData::Instance && scene.Handle.Stamp == 77);
		calls.clear();
		scene.Handle.Stop();
		Check("Stop: a second time does nothing", calls.empty());
	}
	{
		// Without flag 2 the channel is not halted (its callback is not
		// called, +0x168 stays).
		Scene scene(0);
		scene.Handle.Stop();
		Check("Stop: no halt without flag 2", calls == "LU");
		Check("Stop: the event is stopped all the same", scene.EventStopped());
		Check("Stop: the channel is free all the same", scene.ChannelFreed() && scene.Channel.unknown_168 == 6);
	}
	{
		// The channel plays another event by now: left alone, and the
		// event keeps pointing at it.
		Scene scene(2);
		AudioEventTag other;
		scene.Channel.Event = &other;
		scene.Handle.Stop();
		Check("Stop: a channel that has moved on", calls.empty() && scene.ChannelUntouched());
		Check("Stop: the event keeps the channel", scene.Event.Channel == &scene.Channel
			&& scene.Channel.Event == &other);
		Check("Stop: the event is stopped", scene.EventStopped());
	}
	{
		// An event without a channel.
		Scene scene(2);
		scene.Event.Channel = nullptr;
		scene.Handle.Stop();
		Check("Stop: no channel", calls.empty() && scene.EventStopped() && scene.ChannelUntouched());
	}
	{
		// The event has changed hands (another stamp): only the handle
		// forgets.
		Scene scene(2);
		scene.Event.Stamp = 78;
		scene.Handle.Stop();
		scene.Event.Stamp = 77;
		Check("Stop: another stamp", calls.empty() && scene.EventUntouched(2) && scene.ChannelUntouched());
		Check("Stop: the handle forgets", scene.Handle.Event == nullptr && scene.Handle.EventType == nullptr);
	}
	{
		// Another type.
		Scene scene(2);
		scene.Event.Type = Sound(2);
		scene.Handle.Stop();
		Check("Stop: another type", calls.empty() && scene.EventUntouched(2) && scene.ChannelUntouched());
		Check("Stop: the handle forgets", scene.Handle.Event == nullptr && scene.Handle.EventType == nullptr);
	}
	{
		// Stopped already.
		Scene scene(3);
		scene.Handle.Stop();
		Check("Stop: an event that is stopped", calls.empty() && scene.EventUntouched(3) && scene.ChannelUntouched());
		Check("Stop: the handle forgets", scene.Handle.Event == nullptr && scene.Handle.EventType == nullptr);
	}
	{
		// The sound system is down: the type is forgotten, the event is
		// kept.
		Scene scene(2);
		AudioController::SystemStarted = 0;
		scene.Handle.Stop();
		AudioController::SystemStarted = 1;
		Check("Stop: system down", calls.empty() && scene.EventUntouched(2) && scene.ChannelUntouched());
		Check("Stop: the handle keeps the event, not the type",
			scene.Handle.Event == &scene.Event && scene.Handle.EventType == nullptr);
	}
	{
		// A handle that points at another index.
		Scene scene(2);
		AudioIDXData * elsewhere = nullptr;
		scene.Handle.AudioIndex = &elsewhere;
		scene.Handle.Stop();
		Check("Stop: a foreign handle", calls.empty() && scene.EventUntouched(2) && scene.ChannelUntouched());
		Check("Stop: keeps the event, not the type",
			scene.Handle.Event == &scene.Event && scene.Handle.EventType == nullptr
			&& scene.Handle.AudioIndex == &elsewhere);
		scene.Handle.Event = nullptr;
	}
	{
		// A handle without an event.
		AudioController handle;
		handle.EventType = Sound(3);
		calls.clear();
		handle.Stop();
		Check("Stop: no event", calls.empty() && handle.Event == nullptr && handle.EventType == nullptr);
	}
	AudioController::SystemStarted = 0;
}

void TestEnd()
{
	AudioController::SystemStarted = 1;
	{
		// The channel still plays the event: the flags are set between
		// its lock and unlock. Nothing else is touched.
		Scene scene(2);
		scene.Handle.End();
		Check("End: between lock and unlock", calls == "LU" && lastChannel == &scene.Channel);
		Check("End: flags 0x60", scene.Event.Flags == 0x62);
		scene.Event.Flags = 2;
		Check("End: nothing else", scene.EventUntouched(2) && scene.ChannelUntouched()
			&& scene.Channel.Event == &scene.Event && scene.Event.Controller == &scene.Handle);
		Check("End: the handle forgets", scene.Handle.Event == nullptr && scene.Handle.EventType == nullptr);
		calls.clear();
		scene.Handle.End();
		Check("End: a second time does nothing", calls.empty() && scene.Event.Flags == 2);
	}
	{
		// A channel that has moved on, and no channel: the flags without
		// the lock.
		Scene scene(0);
		AudioEventTag other;
		scene.Channel.Event = &other;
		scene.Handle.End();
		Check("End: a channel that has moved on", calls.empty() && scene.Event.Flags == 0x60);
		Scene bare(1);
		bare.Event.Channel = nullptr;
		bare.Handle.End();
		Check("End: no channel", calls.empty() && bare.Event.Flags == 0x61);
	}
	{
		// Ending already (flag 0x20): left alone. Flag 0x40 alone does
		// not count.
		Scene scene(0x20);
		scene.Handle.End();
		Check("End: an event that is ending", calls.empty() && scene.Event.Flags == 0x20);
		Check("End: the handle forgets", scene.Handle.Event == nullptr && scene.Handle.EventType == nullptr);
		Scene half(0x40);
		half.Handle.End();
		Check("End: flag 0x40 alone", calls == "LU" && half.Event.Flags == 0x60);
	}
	{
		// A stopped event (flag 1) is not spared by End.
		Scene scene(1);
		scene.Handle.End();
		Check("End: a stopped event", calls == "LU" && scene.Event.Flags == 0x61);
	}
	{
		Scene scene(0);
		scene.Event.Stamp = 5;
		scene.Handle.End();
		Check("End: another stamp", calls.empty() && scene.Event.Flags == 0);
		Check("End: the handle forgets", scene.Handle.Event == nullptr && scene.Handle.EventType == nullptr);
	}
	{
		Scene scene(0);
		scene.Event.Type = Sound(9);
		scene.Handle.End();
		Check("End: another type", calls.empty() && scene.Event.Flags == 0);
	}
	{
		Scene scene(0);
		AudioController::SystemStarted = 0;
		scene.Handle.End();
		AudioController::SystemStarted = 1;
		Check("End: system down", calls.empty() && scene.Event.Flags == 0);
		Check("End: the handle keeps the event, not the type",
			scene.Handle.Event == &scene.Event && scene.Handle.EventType == nullptr);
	}
	{
		Scene scene(0);
		AudioIDXData * elsewhere = nullptr;
		scene.Handle.AudioIndex = &elsewhere;
		scene.Handle.End();
		Check("End: a foreign handle", calls.empty() && scene.Event.Flags == 0
			&& scene.Handle.Event == &scene.Event && scene.Handle.EventType == nullptr);
		scene.Handle.Event = nullptr;
	}
	AudioController::SystemStarted = 0;
}

void TestDestructor()
{
	AudioController::SystemStarted = 1;
	{
		// As Stop, and the handle lets go of the index. The handle lives
		// in a buffer so that it can be read after it has died.
		Scene scene(2);
		alignas(AudioController) unsigned char room[sizeof(AudioController)];
		AudioController * const handle = new (room) AudioController();
		handle->SetEvent(&scene.Event, nullptr);
		Check("destructor: the event knows the handle", scene.Event.Controller == handle);
		calls.clear();
		handle->~AudioController();
		Check("destructor: halt, then the flag", calls == "LSUCLU");
		Check("destructor: the event is stopped", scene.EventStopped());
		Check("destructor: the channel is free", scene.ChannelFreed());
		Check("destructor: the handle is empty",
			handle->Event == nullptr && handle->EventType == nullptr && handle->AudioIndex == nullptr);
		// The scene's own handle still holds the (now stopped) event: its
		// Stop finds flag 1 and only forgets.
		calls.clear();
		scene.Handle.Stop();
		Check("destructor: the other handle only forgets", calls.empty());
	}
	{
		// Without flag 2: no halt.
		Scene scene(0);
		alignas(AudioController) unsigned char room[sizeof(AudioController)];
		AudioController * const handle = new (room) AudioController();
		handle->SetEvent(&scene.Event, nullptr);
		calls.clear();
		handle->~AudioController();
		Check("destructor: no halt without flag 2", calls == "LU" && scene.EventStopped() && scene.ChannelFreed());
		scene.Handle.Event = nullptr;
	}
	{
		// The sound system is down: the event is kept (and left alone),
		// the type and the index go.
		Scene scene(2);
		alignas(AudioController) unsigned char room[sizeof(AudioController)];
		AudioController * const handle = new (room) AudioController();
		handle->SetEvent(&scene.Event, nullptr);
		calls.clear();
		AudioController::SystemStarted = 0;
		handle->~AudioController();
		AudioController::SystemStarted = 1;
		Check("destructor: system down", calls.empty() && scene.EventUntouched(2) && scene.ChannelUntouched());
		Check("destructor: keeps the event, not the type nor the index",
			handle->Event == &scene.Event && handle->EventType == nullptr && handle->AudioIndex == nullptr);
		scene.Handle.Event = nullptr;
	}
	{
		// An event that has changed hands.
		Scene scene(2);
		alignas(AudioController) unsigned char room[sizeof(AudioController)];
		AudioController * const handle = new (room) AudioController();
		handle->SetEvent(&scene.Event, nullptr);
		scene.Event.Stamp = 3;
		calls.clear();
		handle->~AudioController();
		scene.Event.Stamp = 77;
		Check("destructor: another stamp", calls.empty() && scene.EventUntouched(2) && scene.ChannelUntouched());
		Check("destructor: the handle is empty",
			handle->Event == nullptr && handle->EventType == nullptr && handle->AudioIndex == nullptr);
		scene.Handle.Event = nullptr;
	}
	{
		// A handle that never held anything.
		alignas(AudioController) unsigned char room[sizeof(AudioController)];
		AudioController * const handle = new (room) AudioController();
		calls.clear();
		handle->~AudioController();
		Check("destructor: an empty handle", calls.empty() && handle->AudioIndex == nullptr);
	}
	AudioController::SystemStarted = 0;
}

} // namespace

int main()
{
	TestSampleAndChannel();
	TestStop();
	TestEnd();
	TestDestructor();
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
