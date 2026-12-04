// VQAClass's code between the functions (wave 25b): the buffer stream
// handler and its trampoline, the memory handler, the option toggles, the
// palette, version and lock helpers and the one-message pump, none of
// which the executable calls. Expected values by hand from the
// disassembly.
// VERIFIES 0x759200
// VERIFIES 0x759670
// VERIFIES 0x759790
// VERIFIES 0x759810
// VERIFIES 0x759F90
// VERIFIES 0x759FA0
// VERIFIES 0x75A2D0
// VERIFIES 0x75A2F0
// VERIFIES 0x75A7F0
// VERIFIES 0x75A830
// VERIFIES 0x7BF220
// VERIFIES 0x7BF230
#include "convert/palettefade.h"
#include "movie/vqaclass.h"
#include "movie/vqalibrary.h"
#include "ui/inputmanagerclass.h"

#include "w15a_peek.h"

#include <cstdint>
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

int Locks = 0;
int Unlocks = 0;
unsigned char LockTarget[4];

void * LockStub()
{
	++Locks;
	return LockTarget;
}

void UnlockStub()
{
	++Unlocks;
}

void TestOptions()
{
	unsigned char saved[3];
	std::memcpy(saved, VQAClass::Options, sizeof(saved));
	VQAClass::ClearOptions(); // only 6
	Check("toggle: a set option cleared", !VQAClass::ToggleOption(6) && !VQAClass::Option(6)
		&& VQAClass::Options[0] == 0);
	Check("toggle: a clear option set", VQAClass::ToggleOption(6) && VQAClass::Option(6) && VQAClass::Options[0] == 0x40);
	Check("toggle: option 17 in the third byte", VQAClass::ToggleOption(17) && VQAClass::Options[2] == 0x02);
	VQAClass::SetOption(16);
	VQAClass::ClearOption(17);
	Check("clear: only that bit", VQAClass::Options[2] == 0x01 && VQAClass::Options[0] == 0x40);
	VQAClass::ClearOption(17);
	Check("clear: a clear bit stays clear", VQAClass::Options[2] == 0x01);
	std::memcpy(VQAClass::Options, saved, sizeof(saved));
}

void TestMemory()
{
	void * const block = VQAClass::Memory(nullptr, 2, nullptr, 64);
	Check("memory 2: a block", block != nullptr);
	int word = 5;
	Check("memory 4 and 5: the block back", VQAClass::Memory(nullptr, 4, &word, 0) == &word
		&& VQAClass::Memory(nullptr, 5, &word, 0) == &word);
	Check("memory 6: -1 written, null", VQAClass::Memory(nullptr, 6, &word, 0) == nullptr && word == -1);
	word = 5;
	Check("memory 1 and 7: null, nothing written", VQAClass::Memory(nullptr, 1, &word, 0) == nullptr
		&& VQAClass::Memory(nullptr, 7, &word, 0) == nullptr && word == 5);
	Check("memory 3: freed, null", VQAClass::Memory(nullptr, 3, block, 0) == nullptr);
}

void TestBuffer()
{
	VQAClass movie("W25U.VQA", 0, &LockStub, &UnlockStub, nullptr, -1, -1);
	char stream[10] = {'0', '1', '2', '3', '4', '5', '6', '7', '8', '9'};
	movie.StreamBuffer = stream;
	movie.StreamSize = 10;
	movie.StreamRead = 0;
	char out[12];
	std::memset(out, 'x', sizeof(out));
	Check("buffer 5: four bytes read", movie.BufferHandler(5, out, 4) == 0 && std::memcmp(out, "0123", 4) == 0
		&& out[4] == 'x' && movie.StreamRead == 4);
	Check("buffer 5: past the end refused", movie.BufferHandler(5, out, 7) == 1 && movie.StreamRead == 4);
	Check("buffer 5: up to the end", movie.BufferHandler(5, out, 6) == 0 && std::memcmp(out, "456789", 6) == 0
		&& movie.StreamRead == 10);
	auto const mode = [](int value) { return reinterpret_cast<void *>(static_cast<std::intptr_t>(value)); };
	Check("buffer 7: from the start", movie.BufferHandler(7, mode(0), 2) == 0 && movie.StreamRead == 2);
	Check("buffer 7: from here", movie.BufferHandler(7, mode(1), 3) == 0 && movie.StreamRead == 5);
	Check("buffer 7: from the end, one short", movie.BufferHandler(7, mode(2), 3) == 0 && movie.StreamRead == 6);
	Check("buffer 7: another mode refused", movie.BufferHandler(7, mode(3), 1) == 1 && movie.StreamRead == 6);
	Check("buffer 1 .. 4: 0", movie.BufferHandler(1, nullptr, 0) == 0 && movie.BufferHandler(2, nullptr, 0) == 0
		&& movie.BufferHandler(3, nullptr, 0) == 0 && movie.BufferHandler(4, nullptr, 0) == 0);
	Check("buffer 6, 0 and 8: 1", movie.BufferHandler(6, nullptr, 0) == 1 && movie.BufferHandler(0, nullptr, 0) == 1
		&& movie.BufferHandler(8, nullptr, 0) == 1);

	// The trampoline: the movie is the handle's UserData.
	VQAHandle handle;
	handle.Config.UserData = &movie;
	std::memset(out, 'x', sizeof(out));
	Check("stream: through the handle", VQAClass::BufferStream(&handle, 5, out, 2) == 0
		&& std::memcmp(out, "67", 2) == 0 && movie.StreamRead == 8);
	movie.StreamBuffer = nullptr;

	// The version: the handle's first word, zero-extended; -1 without one.
	Check("version: no handle", movie.GetVersion() == -1);
	handle.Version = 0x8123;
	movie.Handle = &handle;
	Check("version: the handle's", movie.GetVersion() == 0x8123);
	movie.Handle = nullptr;

	// The callbacks.
	Locks = 0;
	Unlocks = 0;
	Check("lock: the callback's answer", movie.LockBuffer() == LockTarget && Locks == 1);
	movie.UnlockBuffer();
	Check("unlock: the callback run", Unlocks == 1 && Locks == 1);

	// The palette: made the screen's (no DirectDraw here: copied only).
	BytePalette const saved = CurrentPalette;
	for (int i = 0; i < 0x300; ++i) {
		movie.Palette[i] = static_cast<unsigned char>(i * 7);
	}
	movie.ApplyPalette();
	Check("palette: the screen's", std::memcmp(&CurrentPalette, movie.Palette, 0x300) == 0);
	CurrentPalette = saved;
}

void TestPump()
{
	int const before = MessagePumpCount;
	Check("pump: no message, true", VQAClass::PumpMessage() && MessagePumpCount == before + 1);

	int asked = 0;
	unsigned id = 0x100;
	{
		W15aPeek::Queue queue([&](Platform::Message * message, void *, unsigned, unsigned, unsigned) {
			++asked;
			message->Id = id;
			return 1;
		});
		Check("pump: a message taken, true", VQAClass::PumpMessage() && MessagePumpCount == before + 2 && asked == 2);
		id = 0x12;
		asked = 0;
		Check("pump: WM_QUIT, false", !VQAClass::PumpMessage() && MessagePumpCount == before + 3 && asked == 2);
	}
}

void TestNoOps()
{
	unsigned char buffer[4] = {1, 2, 3, 4};
	VQA::NoDrawer(nullptr, nullptr, buffer, 1, 1, 4);
	Check("no drawer: nothing drawn", buffer[0] == 1 && buffer[3] == 4);
	VQAHandle handle;
	Check("no presenter: -1", VQA::NoPresenter(&handle) == -1);
}

} // namespace

int main()
{
	TestOptions();
	TestMemory();
	TestBuffer();
	TestPump();
	TestNoOps();
	if (failures != 0) {
		std::printf("%d failures\n", failures);
		return 1;
	}
	std::printf("w25u_vqaclass_test: all passed\n");
	return 0;
}
