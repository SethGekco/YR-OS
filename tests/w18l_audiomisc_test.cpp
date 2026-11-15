// The primary buffer held and let go, and a stream cursor stepping over
// one piece (wave 18, lower range).
//
// Expected values by hand from the disassembly: the primary buffer is a
// fake that records its calls; the cursor walks a ring of a 4-byte and an
// 8-byte item as w10y_buffer_test sets it up.
// VERIFIES 0x407020
// VERIFIES 0x407040
// VERIFIES 0x4092F0
#include "audio/audiobuffer.h"
#include "audio/audiocontroller.h"
#include "platform/dsound.h"

#include <cstdio>
#include <string>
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

struct FakeBuffer : Platform::IDirectSoundBuffer
{
	std::vector<std::string> Calls;
	unsigned Status = 0;

	unsigned Release() override { return 0; }
	int GetStatus(unsigned * status) override
	{
		Calls.push_back("status");
		*status = Status;
		return 0;
	}
	int Play(unsigned, unsigned, unsigned) override
	{
		Calls.push_back("play");
		return 0;
	}
	int SetFormat(Platform::WaveFormatEx const *) override { return 0; }
	int SetVolume(int) override { return 0; }
	int SetPan(int) override { return 0; }
	int SetFrequency(unsigned) override { return 0; }
	int Stop() override
	{
		Calls.push_back("stop");
		return 0;
	}
	int Restore() override
	{
		Calls.push_back("restore");
		return 0;
	}
};

void TestHolds()
{
	FakeBuffer primary;
	Platform::IDirectSoundBuffer * const saved = Platform::PrimaryBuffer;
	Platform::PrimaryBuffer = &primary;
	Audio::PrimaryHolds = 0;

	// A release without a hold: nothing, the count stays at 0.
	Audio::ReleasePrimary();
	Check("release: no hold", primary.Calls.empty() && Audio::PrimaryHolds == 0);
	// The first hold stops the buffer, the second does not.
	Audio::HoldPrimary();
	Check("hold: the first stops", primary.Calls == std::vector<std::string>{"stop"} && Audio::PrimaryHolds == 1);
	Audio::HoldPrimary();
	Check("hold: the second", primary.Calls.size() == 1 && Audio::PrimaryHolds == 2);
	// The first release only counts; the last services (status 0: played).
	Audio::ReleasePrimary();
	Check("release: one left", primary.Calls.size() == 1 && Audio::PrimaryHolds == 1);
	Audio::ReleasePrimary();
	Check("release: the last services", primary.Calls == std::vector<std::string>{"stop", "status", "play"}
		&& Audio::PrimaryHolds == 0);
	// Without a primary buffer: only the count.
	Platform::PrimaryBuffer = nullptr;
	Audio::HoldPrimary();
	Audio::ReleasePrimary();
	Check("no buffer: counted only", Audio::PrimaryHolds == 0 && primary.Calls.size() == 3);
	Platform::PrimaryBuffer = saved;
}

void TestSkipPiece()
{
	AudioBufferTag * const buffer = AudioBufferTag::Create();
	AudioBufferItemTag * const a = AudioBufferItemTag::Create(8, 0);
	AudioBufferItemTag * const b = AudioBufferItemTag::Create(4, 0);
	buffer->AddItem(a);
	buffer->AddItem(b); // the ring: b (4 bytes), then a (8)
	buffer->Rewind();
	AudioBufferCursorTag & in = buffer->Cursors[0];
	AudioBufferCursorTag & out = buffer->Cursors[1];

	// Nothing to take out: Run 0, no step, the answer all the same.
	Check("skip: nothing", out.SkipPiece() == static_cast<int>(0x80040000u) && out.Run == 0 && out.Position == b->Data
		&& out.Done == AudioBufferTag::Base);
	// Cursor 0: the 4 bytes of b in one piece, then on into a. Committed
	// at once: Done and cursor 1's Limit gain 4; 8 bytes lie in one piece.
	Check("skip: the first piece", in.SkipPiece() == static_cast<int>(0x80040000u));
	Check("skip: stands in a", in.Current == a && in.Position == a->Data && in.Run == 8 && in.Offset == 4
		&& in.Done == AudioBufferTag::Base + 4 && out.Limit == AudioBufferTag::Base + 4);
	// Cursor 1 over what was put in: b's 4 bytes, then nothing left.
	Check("skip: taken out", out.SkipPiece() == static_cast<int>(0x80040000u) && out.Position == a->Data && out.Run == 0
		&& out.Done == AudioBufferTag::Base + 4);
	buffer->Destroy();
}

} // namespace

int main()
{
	TestHolds();
	TestSkipPiece();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w18l_audiomisc: all passed\n");
	return 0;
}
