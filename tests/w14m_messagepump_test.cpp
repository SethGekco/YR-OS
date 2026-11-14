// VERIFIES 0x5D4D50
// VERIFIES 0x53E730
// VERIFIES 0x5D4CD0
//
// The Windows message pump and its GetMessage (wave 14b, middle range)
// over the platform's user32 stand-ins. The input recorder's PeekMessage
// (Peek_Message 0x53E770, converted in wave 15a) asks PeekMessageA, put in
// through tests/w15a_peek.h: the handler here serves a scripted queue
// (a peek copies the first message, a removing read takes it). Expected
// values by hand from the disassembly.

#include "ui/inputmanagerclass.h"
#include "w15a_peek.h"

#include "game/globals.h"
#include "platform/com.h"
#include "runtime/pending.h"
#include "ui/tooltipmanager.h"
#include "ui/ui.h"

#include <cstdint>
#include <cstdio>
#include <deque>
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

void * Handle(std::uintptr_t value)
{
	return reinterpret_cast<void *>(value);
}

Platform::Message Make(unsigned id)
{
	Platform::Message message;
	message.Window = Handle(0x1000 + id);
	message.Id = id;
	message.WParam = id * 2;
	message.LParam = static_cast<std::intptr_t>(id * 3);
	return message;
}

std::deque<Platform::Message> queue;
int peeks = 0;
int reads = 0;

int Serve(Platform::Message * message, void * window, unsigned first, unsigned last, unsigned remove)
{
	Check("reader: any window, all messages", window == nullptr && first == 0 && last == 0);
	if (remove == 0) {
		++peeks;
		if (queue.empty()) {
			return 0;
		}
		*message = queue.front();
		return 1;
	}
	++reads;
	Check("reader: removes with PM_REMOVE", remove == 1);
	if (queue.empty()) {
		return 0;
	}
	*message = queue.front();
	queue.pop_front();
	return 1;
}

struct Asked
{
	void * Handle;
	unsigned Id;
};
std::vector<Asked> dialogs;
std::vector<Asked> accelerators;
std::vector<unsigned> filtered;

bool Filter(Platform::Message * message)
{
	filtered.push_back(message->Id);
	return message->Id == 0x102;
}

void TestAcceleratorsStart()
{
	// The static constructor's empty vector: no storage, initialized, a
	// growth of 10.
	Check("accelerators: empty at start", Accelerators.Count == 0 && Accelerators.Items == nullptr
		&& Accelerators.Capacity == 0 && Accelerators.IsInitialized && !Accelerators.IsAllocated
		&& Accelerators.CapacityIncrement == 10);
	Check("pump: no filter at start", MessageFilter == nullptr);
}

void TestGetMessage()
{
	// Busy until the reader answers, removing each time; the answer is the
	// reader's, 0 for WM_QUIT.
	int asked = 0;
	unsigned answerId = 0x200;
	{
		W15aPeek::Queue reader([&](Platform::Message * message, void * window, unsigned first, unsigned last,
			unsigned remove) {
			++asked;
			Check("get: the window and range passed on", window == Handle(0x44) && first == 5 && last == 9 && remove == 1);
			if (asked < 3) {
				return 0;
			}
			message->Id = answerId;
			return 7;
		});
		Platform::Message message;
		Check("get: the reader's answer", Get_Message(&message, Handle(0x44), 5, 9) == 7 && asked == 3
			&& message.Id == 0x200);
		asked = 0;
		answerId = 0x12;
		Check("get: WM_QUIT answers 0", Get_Message(&message, Handle(0x44), 5, 9) == 0 && asked == 3);
	}
}

void TestPump()
{
	W15aPeek::Queue reader(Serve);
	void * const savedWindow = Game::hWnd;
	int const startCount = MessagePumpCount;

	// No window: nothing at all.
	Game::hWnd = nullptr;
	queue.push_back(Make(0x200));
	Message_Pump();
	Check("no window: nothing read, not counted", peeks == 0 && reads == 0 && MessagePumpCount == startCount
		&& queue.size() == 1);
	queue.clear();

	// An empty queue: counted, one peek.
	Game::hWnd = Handle(0x99);
	Message_Pump();
	Check("empty: counted, one peek", MessagePumpCount == startCount + 1 && peeks == 1 && reads == 0);

	UI::ModelessDialogs.AddItem(Handle(0xD1));
	UI::ModelessDialogs.AddItem(Handle(0xD2));
	Accelerators.AddItem(AcceleratorTracker{Handle(0xA1), Handle(0xB1)});
	MessageFilter = Filter;
	Platform_IsDialogMessageHandler = [](void * dialog, Platform::Message * message) {
		dialogs.push_back(Asked{dialog, message->Id});
		return dialog == Handle(0xD2) && message->Id == 0x100 ? 1 : 0;
	};
	Platform_TranslateAcceleratorHandler = [](void * window, void * accelerator, Platform::Message * message) {
		Check("accelerator: window and table", window == Handle(0xB1) && accelerator == Handle(0xA1));
		accelerators.push_back(Asked{window, message->Id});
		return message->Id == 0x101 ? 1 : 0;
	};
	Platform_TranslatedMessages().clear();
	Platform_DispatchedMessages().clear();
	peeks = 0;
	reads = 0;
	for (unsigned id : {0x100u, 0x101u, 0x102u, 0x200u, 0x12u, 0x300u}) {
		queue.push_back(Make(id));
	}
	Message_Pump();
	Check("pump: counted again", MessagePumpCount == startCount + 2);
	Check("pump: WM_QUIT ends it, taken; the rest waits", queue.size() == 1 && queue.front().Id == 0x300
		&& reads == 5 && peeks == 5);
	Check("pump: the dialogs asked in order until one takes it", dialogs.size() == 8
		&& dialogs[0].Handle == Handle(0xD1) && dialogs[0].Id == 0x100 && dialogs[1].Handle == Handle(0xD2)
		&& dialogs[1].Id == 0x100 && dialogs[2].Id == 0x101 && dialogs[3].Id == 0x101 && dialogs[4].Id == 0x102
		&& dialogs[6].Id == 0x200 && dialogs[7].Handle == Handle(0xD2));
	Check("pump: the accelerators after the dialogs", accelerators.size() == 3 && accelerators[0].Id == 0x101
		&& accelerators[1].Id == 0x102 && accelerators[2].Id == 0x200);
	Check("pump: the filter last", filtered.size() == 2 && filtered[0] == 0x102 && filtered[1] == 0x200);
	Check("pump: only the untaken message translated and dispatched", Platform_TranslatedMessages().size() == 1
		&& Platform_DispatchedMessages().size() == 1 && Platform_DispatchedMessages()[0].Id == 0x200
		&& Platform_DispatchedMessages()[0].Window == Handle(0x1200) && Platform_DispatchedMessages()[0].WParam == 0x400
		&& Platform_TranslatedMessages()[0].LParam == 0x600);

	// No filter: dispatched straight after the accelerators.
	MessageFilter = nullptr;
	queue.clear();
	queue.push_back(Make(0x102));
	Message_Pump();
	Check("no filter: dispatched", Platform_DispatchedMessages().size() == 2
		&& Platform_DispatchedMessages()[1].Id == 0x102 && queue.empty());

	Platform_IsDialogMessageHandler = nullptr;
	Platform_TranslateAcceleratorHandler = nullptr;
	Platform_TranslatedMessages().clear();
	Platform_DispatchedMessages().clear();
	UI::ModelessDialogs.Clear();
	Accelerators.Clear();
	queue.clear();
	Game::hWnd = savedWindow;
}

} // namespace

int main()
{
	TestAcceleratorsStart();
	TestGetMessage();
	TestPump();
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
