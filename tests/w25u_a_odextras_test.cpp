// OwnerDraw's small getters and messages no call in the executable
// reaches (wave 25b, the code between the functions, in ui/odextras):
// 0x602D70 (false), 0x602FE0 (12) and 0x603810 (null), each after a
// lookup and an id read it does not use; the owner-draw messages 0x4E7
// asked 0x603DF0 and 0x4E8 sent 0x603E10; TooltipVariant read 0x603EA0.
// Expected values by hand from the disassembly. Dialogs is a four-bucket
// dictionary of the test's, as tests/w13u_tooltip_test.cpp stages it.
// VERIFIES 0x602D70
// VERIFIES 0x602FE0
// VERIFIES 0x603810
// VERIFIES 0x603DF0
// VERIFIES 0x603E10
// VERIFIES 0x603EA0
#include "platform/dialogcontrol.h"
#include "platform/window.h"
#include "ui/odextras.h"
#include "ui/ownerdraw.h"

#include <cstdint>
#include <cstdio>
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

using Dict = Dictionary<void *, OwnerDrawDialogElement>;

unsigned Hash(void * const & key)
{
	return static_cast<unsigned>(reinterpret_cast<std::uintptr_t>(key) >> 4);
}

alignas(16) char Windows[16 * 16];

void * Window(int index)
{
	return &Windows[index * 16];
}

Dict::Node Nodes[4];
Dict::Node * Buckets[4];
int NodesUsed = 0;

OwnerDrawDialogElement & Add(void * window)
{
	Dict::Node & node = Nodes[NodesUsed++];
	node.Key = window;
	unsigned const bucket = Hash(window) & 3u;
	node.Next = Buckets[bucket];
	Buckets[bucket] = &node;
	++OwnerDraw::Dialogs.Count;
	return node.Value;
}

int IdsAsked = 0;

int ControlId(void *)
{
	++IdsAsked;
	return 0x71C;
}

struct Sent
{
	void * Window;
	unsigned Message;
	std::uintptr_t WParam;
	std::intptr_t LParam;
};

std::vector<Sent> Calls;
std::intptr_t Answer = 0;

std::intptr_t On_Send(void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	Calls.push_back(Sent{window, message, wParam, lParam});
	return Answer;
}

} // namespace

int main()
{
	Dict & dialogs = OwnerDraw::Dialogs;
	dialogs.Table = Buckets;
	dialogs.TableSize = 4;
	dialogs.TableBits = 2;
	dialogs.HashFunction = &Hash;
	Platform::DialogControlIdHandler = &ControlId;
	Platform::SendMessageHandler = &On_Send;

	void * const dialog = Window(0);
	void * const other = Window(5);
	void * const control = Window(8);
	OwnerDrawDialogElement & element = Add(dialog);
	element.DialogID = 0x94;
	element.SetTooltipVariant(3);

	// The three constant answers, each after the id read.
	IdsAsked = 0;
	Check("none control: false", !OwnerDraw::IsNoneControl(dialog, control)
		&& !OwnerDraw::IsNoneControl(other, control));
	Check("fixed twelve: 12", OwnerDraw::GetFixedTwelve(dialog, control) == 12
		&& OwnerDraw::GetFixedTwelve(other, control) == 12);
	Check("picture shape: null", OwnerDraw::GetPictureShape(dialog, control) == nullptr);
	Check("the control's id asked each time", IdsAsked == 5);

	// 0x4E7 asked: the answer against 0.
	Answer = 0;
	Check("query 4E7: 0 is false", !OwnerDraw::Query4E7(control));
	Answer = 2;
	Check("query 4E7: other answers true", OwnerDraw::Query4E7(control));
	Check("query 4E7: the message", Calls.size() == 2 && Calls[0].Window == control && Calls[0].Message == 0x4E7
		&& Calls[0].WParam == 0 && Calls[0].LParam == 0);

	// 0x4E8 sent: high above low, each cut to a word.
	Calls.clear();
	Answer = 77;
	Check("send 4E8: the answer", OwnerDraw::Send4E8(control, 0x12345, 0x7ABCD) == 77);
	Check("send 4E8: the two words", Calls.size() == 1 && Calls[0].Message == 0x4E8 && Calls[0].WParam == 0
		&& static_cast<unsigned>(Calls[0].LParam) == 0xABCD2345u);

	// TooltipVariant: the entry's, -1 without one.
	Check("tooltip variant: the entry's", OwnerDraw::GetTooltipVariant(dialog) == 3);
	Check("tooltip variant: no entry, -1", OwnerDraw::GetTooltipVariant(other) == -1);

	Platform::SendMessageHandler = nullptr;
	Platform::DialogControlIdHandler = nullptr;
	// The staged nodes are the test's own: no table and no size left for
	// the dictionary's destructor at exit.
	dialogs.Table = nullptr;
	dialogs.TableSize = 0;
	dialogs.Count = 0;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w25u_a_odextras: all checks passed\n");
	return 0;
}
