// The VQA library's custom chunk events (0x7BE830), the stepper that draws
// as it steps (0x7BF140) and its presenter that only hands the palette on
// (0x7BF190) (movie/vqaplay.cpp), wave 27, batch b23. Expected values by
// hand from the disassembly:
// - ChunkEvents (handle in ECX, frame in EDX): for each of the ChunkTypeCount
//   (+0x724) types, in order, each buffer of its slot (+0x738, 0xC apart:
//   the count, the buffers at +8; buffers 0xC apart: data, size, frame)
//   whose frame is `frame` goes to the event handler (+0x48) as (handle,
//   the type's id (+0x734, 0x10 apart), data, size); then the same for the
//   StreamTypeCount (+0x73C) types (+0x744, +0x748). The answers are not
//   read. The handler is not checked (a FIX checks it).
// - StepAndDraw: AdvanceFrame's (0x7BEA80) answer when it is not -1;
//   otherwise UnpackFrame (0x7BEFE0), DrawFrame (0x7BE940) of DrawNode
//   (+0x1A0), Presented (+0x6DC) that node, DrawNode its Next unless
//   DrawFlags2 (+0x1A4) bit 8 holds it; -1.
// - PresentPalette: with the presented frame's own palette (flags 4) the
//   handler, when there is one, gets (2, its palette +0x08, its size
//   +0x28); else with DrawFlags2 bit 1 the bit is cleared (alone, the
//   handler or not) and the handler gets (2, the handle's palette +0x1C4,
//   its size +0x1C0). Then the frame callback (+0x4C), when there is one,
//   with (handle, the frame +0x1C): -2 when it answers non-zero, else -1.
// The draw test opens the fixture's plain movie (tests/w16m_vqafixture.h)
// with DrawFlags 1, which Open answers with these two.
#include "movie/vqalibrary.h"
#include "runtime/fixes.h"

#include "w16m_vqafixture.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <memory>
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

struct Call
{
	VQAHandle * Handle;
	int Command;
	void * Data;
	int Size;
};
std::vector<Call> calls;

void * Recorder(VQAHandle * handle, int command, void * data, int size)
{
	calls.push_back(Call{handle, command, data, size});
	return reinterpret_cast<void *>(0x1234); // not read
}

bool Is(Call const & call, VQAHandle * handle, int command, void const * data, int size)
{
	return call.Handle == handle && call.Command == command && call.Data == data && call.Size == size;
}

std::vector<int> callbackFrames;
int callbackAnswer = 0;

int Callback(VQAHandle * handle, int frame)
{
	(void)handle;
	callbackFrames.push_back(frame);
	return callbackAnswer;
}

unsigned char block[64];
unsigned char * At(int i)
{
	return block + i;
}

// VERIFIES 0x7BE830
void TestChunkEvents()
{
	auto const handle = std::make_unique<VQAHandle>();
	VQAChunkType chunkTypes[3] = {{0x41414141u, 0, 0, 0}, {0x42424242u, 0, 0, 0}, {0x43434343u, 0, 0, 0}};
	VQAChunkBuffer a[3] = {{At(0), 4, 7}, {At(4), 5, 8}, {At(9), 6, 7}};
	VQAChunkBuffer c[2] = {{At(20), 9, 7}, {At(30), 1, -1}};
	VQAChunkSlot chunkSlots[3] = {{3, 0, a}, {0, 0, nullptr}, {2, 1, c}};
	VQAChunkType streamTypes[1] = {{0x53535353u, 0, 0, 0}};
	VQAChunkBuffer s[2] = {{At(40), 2, 8}, {At(50), 3, 7}};
	VQAChunkSlot streamSlots[1] = {{2, 0, s}};
	handle->ChunkTypeCount = 3;
	handle->ChunkTypes = chunkTypes;
	handle->ChunkSlots = chunkSlots;
	handle->StreamTypeCount = 1;
	handle->StreamTypes = streamTypes;
	handle->StreamSlots = streamSlots;
	handle->Config.EventHandler = &Recorder;

	calls.clear();
	VQA::ChunkEvents(handle.get(), 7);
	Check("chunk events 7: four buffers", calls.size() == 4);
	if (calls.size() == 4) {
		Check("chunk events 7: the chunk types in order, then the stream type",
			Is(calls[0], handle.get(), 0x41414141, At(0), 4) && Is(calls[1], handle.get(), 0x41414141, At(9), 6)
				&& Is(calls[2], handle.get(), 0x43434343, At(20), 9)
				&& Is(calls[3], handle.get(), 0x53535353, At(50), 3));
	}
	calls.clear();
	VQA::ChunkEvents(handle.get(), 8);
	Check("chunk events 8: one chunk, one stream buffer", calls.size() == 2
		&& Is(calls[0], handle.get(), 0x41414141, At(4), 5) && Is(calls[1], handle.get(), 0x53535353, At(40), 2));
	calls.clear();
	VQA::ChunkEvents(handle.get(), -1);
	Check("chunk events -1: the unread buffer's frame -1 matches", calls.size() == 1
		&& Is(calls[0], handle.get(), 0x43434343, At(30), 1));
	calls.clear();
	VQA::ChunkEvents(handle.get(), 9);
	Check("chunk events 9: none", calls.empty());

	// No types: nothing read.
	handle->ChunkTypeCount = 0;
	handle->StreamTypeCount = 0;
	calls.clear();
	VQA::ChunkEvents(handle.get(), 7);
	Check("chunk events: no types, nothing", calls.empty());

	if constexpr (Fixes::Enabled) {
		// The executable faults here (a null handler called).
		handle->ChunkTypeCount = 3;
		handle->Config.EventHandler = nullptr;
		VQA::ChunkEvents(handle.get(), 7);
		Check("chunk events (fix): no handler, nothing", calls.empty());
	}
	handle->ChunkTypes = nullptr;
	handle->ChunkSlots = nullptr;
	handle->StreamTypes = nullptr;
	handle->StreamSlots = nullptr;
}

// VERIFIES 0x7BF190
void TestPresentPalette()
{
	auto const handle = std::make_unique<VQAHandle>();
	VQAFrameNode node;
	unsigned char own[6] = {};
	node.Palette = own;
	node.PaletteSize = 6;
	node.Frame = 11;
	handle->Presented = &node;
	handle->PaletteSize = 0x300;

	// The frame's own palette, a handler: handed on; DrawFlags2 untouched.
	node.Flags = 4 | 1;
	handle->DrawFlags2 = 1 | 8;
	handle->Config.EventHandler = &Recorder;
	calls.clear();
	callbackFrames.clear();
	Check("present: -1 without a callback", VQA::PresentPalette(handle.get()) == -1);
	Check("present: the frame's palette", calls.size() == 1 && Is(calls[0], handle.get(), 2, own, 6));
	Check("present: DrawFlags2 kept", handle->DrawFlags2 == (1 | 8));

	// The frame's own palette, no handler: nothing, the flags kept.
	handle->Config.EventHandler = nullptr;
	calls.clear();
	VQA::PresentPalette(handle.get());
	Check("present: no handler, the new-palette bit kept", calls.empty() && handle->DrawFlags2 == (1 | 8));

	// No own palette, the handle's new: bit 1 cleared alone, handed on.
	node.Flags = 1;
	handle->DrawFlags2 = 1 | 2 | 0x10;
	handle->Config.EventHandler = &Recorder;
	calls.clear();
	VQA::PresentPalette(handle.get());
	Check("present: the handle's palette", calls.size() == 1
		&& Is(calls[0], handle.get(), 2, handle->Palette, 0x300));
	Check("present: bit 1 cleared, the rest kept", handle->DrawFlags2 == (2 | 0x10));
	calls.clear();
	VQA::PresentPalette(handle.get());
	Check("present: not new again, nothing", calls.empty());

	// The handle's new, no handler: the bit is cleared anyway.
	handle->DrawFlags2 = 1 | 4;
	handle->Config.EventHandler = nullptr;
	VQA::PresentPalette(handle.get());
	Check("present: no handler, the bit cleared still", handle->DrawFlags2 == 4);

	// The callback: asked with the presented frame; non-zero stops (-2).
	handle->Config.Unknown0C = &Callback;
	callbackFrames.clear();
	callbackAnswer = 0;
	Check("present: callback 0, -1", VQA::PresentPalette(handle.get()) == -1);
	callbackAnswer = 3;
	Check("present: callback non-zero, -2", VQA::PresentPalette(handle.get()) == -2);
	Check("present: the callback asked with frame 11 twice", callbackFrames == std::vector<int>{11, 11});
	callbackAnswer = 0;
	handle->Presented = nullptr;
}

// VERIFIES 0x7BF140
void TestStepAndDraw()
{
	W16m::Use(W16m::Plain(5).Build());
	VQAConfig config = W16m::Config();
	config.DrawFlags |= 1;
	VQAHandle * handle = nullptr;
	if (VQA::Open("PLAIN.VQA", &config, &handle) != -1 || handle == nullptr) {
		Check("step and draw: opened", false);
		return;
	}
	Check("step and draw: DrawFlags 1 picks the pair", handle->Loader == &VQA::StepAndDraw
		&& handle->Presenter == &VQA::PresentPalette);
	unsigned char buffer[32] = {};
	VQA::SetDrawBuffer(handle, buffer, 8, 4, 0, 0);
	// The first play step: frame 0 drawn by the stepper (the presenter does
	// not draw).
	Check("step and draw: frame 0 through Play", VQA::Play(handle, 1, 0) == 0
		&& std::memcmp(buffer, W16m::PlainPicture(0).data(), 32) == 0);

	// Tick 0: frame 1 (due at tick 4) too early: AdvanceFrame's -10, no
	// unpack, no draw, nothing moved.
	VQAFrameNode * const node1 = handle->DrawNode;
	VQAFrameNode * const presented0 = handle->Presented;
	std::memset(buffer, 0xEE, sizeof buffer);
	Check("step and draw: too early, -10", VQA::StepAndDraw(handle) == -10);
	Check("step and draw: too early, nothing drawn or moved", buffer[0] == 0xEE && buffer[31] == 0xEE
		&& handle->DrawNode == node1 && handle->Presented == presented0);

	// Tick 4: frame 1 unpacked and drawn now; presented; DrawNode on.
	W16m::Ticks = 4;
	Check("step and draw: frame 1, -1", VQA::StepAndDraw(handle) == -1);
	Check("step and draw: frame 1 drawn", std::memcmp(buffer, W16m::PlainPicture(1).data(), 32) == 0);
	Check("step and draw: presented, DrawNode the next", node1->Frame == 1 && handle->Presented == node1
		&& handle->DrawNode == node1->Next);

	// A hold asked (DrawFlags2 0x10): AdvanceFrame sets 8; frame 2 drawn and
	// presented, DrawNode stays on it.
	VQAFrameNode * const node2 = handle->DrawNode;
	handle->DrawFlags2 |= 0x10;
	Check("step and draw: held, -1", VQA::StepAndDraw(handle) == -1);
	Check("step and draw: frame 2 drawn", std::memcmp(buffer, W16m::PlainPicture(2).data(), 32) == 0);
	Check("step and draw: held, DrawNode kept", node2->Frame == 2 && handle->Presented == node2
		&& handle->DrawNode == node2 && (handle->DrawFlags2 & 8) != 0);
	handle->DrawFlags2 &= ~0x18u;
	VQA::Close(handle);
}

} // namespace

int main()
{
	TestChunkEvents();
	TestPresentPalette();
	TestStepAndDraw();
	if (failures == 0) {
		std::printf("w27b23 vqa play: all passed\n");
	}
	return failures == 0 ? 0 : 1;
}
